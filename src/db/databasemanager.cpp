#include "db/databasemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QFile>
#include <QUuid>
#include <vector>
#include <initializer_list>

namespace {

struct Migration {
    int version;
    bool disableForeignKeys;
    std::expected<void, QString> (*apply)(QSqlDatabase &database);
};

std::expected<void, QString> execSql(QSqlDatabase &database, const QString &sql)
{
    QSqlQuery query(database);
    if (!query.exec(sql))
    {
        return std::unexpected(query.lastError().text());
    }
    return {};
}

std::expected<void, QString> execStatements(QSqlDatabase &database, std::initializer_list<QString> statements)
{
    for (const QString &statement : statements)
    {
        if (auto result = execSql(database, statement); !result)
        {
            return result;
        }
    }
    return {};
}

std::expected<void, QString> migrateToVersion1(QSqlDatabase &)
{
    // Version 1 is the original schema; nothing to transform.
    return {};
}

std::expected<void, QString> migrateToVersion2(QSqlDatabase &database)
{
    return execStatements(database, {
        QStringLiteral(R"(ALTER TABLE objects ADD COLUMN comments TEXT)"),
    });
}

std::expected<void, QString> migrateToVersion3(QSqlDatabase &database)
{
    return execStatements(database, {
        QString(R"(
            CREATE TABLE "objects_new" (
                "id"       INTEGER PRIMARY KEY AUTOINCREMENT,
                "name"     TEXT NOT NULL,
                "ra"       REAL,
                "dec"      REAL,
                "comments" TEXT
            )
        )"),
        QString(R"(
            INSERT INTO "objects_new" ("id", "name", "ra", "dec", "comments")
            SELECT "id", "name", "ra", "dec", "comments"
            FROM "objects"
        )"),
        QStringLiteral(R"(DROP TABLE "objects")"),
        QStringLiteral(R"(ALTER TABLE "objects_new" RENAME TO "objects")"),
        QString(R"(
            CREATE UNIQUE INDEX "idx_objects_name_comments"
            ON "objects" ("name", IFNULL("comments", ''))
        )"),
    });
}

std::expected<void, QString> migrateToVersion4(QSqlDatabase &database)
{
    return execStatements(database, {
        QString(R"(
            CREATE TABLE "filters_new" (
                "id" INTEGER PRIMARY KEY AUTOINCREMENT,
                "name" TEXT NOT NULL UNIQUE,
                "filter_type_id" INTEGER NOT NULL,
                FOREIGN KEY("filter_type_id") REFERENCES "filter_types"("id") ON DELETE CASCADE
            )
        )"),
        QString(R"(
            INSERT INTO "filters_new" ("id", "name", "filter_type_id")
            SELECT "id", "name", "filter_type_id" FROM "filters"
            WHERE "filter_type_id" IN (SELECT "id" FROM "filter_types")
        )"),
        QStringLiteral(R"(DROP TABLE "filters")"),
        QStringLiteral(R"(ALTER TABLE "filters_new" RENAME TO "filters")"),
        QString(R"(
            CREATE TABLE "observations_new" (
                "id" INTEGER PRIMARY KEY AUTOINCREMENT,
                "image_count" INTEGER NOT NULL,
                "exposure_length" INTEGER NOT NULL,
                "total_exposure" INTEGER NOT NULL,
                "comments" TEXT,
                "session_id" INTEGER NOT NULL,
                "object_id" INTEGER NOT NULL,
                "camera_id" INTEGER NOT NULL,
                "telescope_id" INTEGER NOT NULL,
                "filter_id" INTEGER NOT NULL,
                FOREIGN KEY("session_id") REFERENCES "sessions"("id") ON DELETE CASCADE,
                FOREIGN KEY("object_id") REFERENCES "objects"("id") ON DELETE CASCADE,
                FOREIGN KEY("camera_id") REFERENCES "cameras"("id") ON DELETE CASCADE,
                FOREIGN KEY("telescope_id") REFERENCES "telescopes"("id") ON DELETE CASCADE,
                FOREIGN KEY("filter_id") REFERENCES "filters"("id") ON DELETE CASCADE
            )
        )"),
        QString(R"(
            INSERT INTO "observations_new" ("id", "image_count", "exposure_length", "total_exposure", "comments",
                "session_id", "object_id", "camera_id", "telescope_id", "filter_id")
            SELECT "id", "image_count", "exposure_length", "total_exposure", "comments",
                "session_id", "object_id", "camera_id", "telescope_id", "filter_id" FROM "observations"
            WHERE "session_id" IN (SELECT "id" FROM "sessions")
              AND "object_id" IN (SELECT "id" FROM "objects")
              AND "camera_id" IN (SELECT "id" FROM "cameras")
              AND "telescope_id" IN (SELECT "id" FROM "telescopes")
              AND "filter_id" IN (SELECT "id" FROM "filters")
        )"),
        QStringLiteral(R"(DROP TABLE "observations")"),
        QStringLiteral(R"(ALTER TABLE "observations_new" RENAME TO "observations")"),
    });
}

const std::vector<Migration> &migrations()
{
    static const std::vector<Migration> list = {
        {1, false, &migrateToVersion1},
        {2, false, &migrateToVersion2},
        {3, true, &migrateToVersion3},
        {4, true, &migrateToVersion4},
    };
    return list;
}

const Migration *findMigration(int version)
{
    for (const Migration &migration : migrations())
    {
        if (migration.version == version)
        {
            return &migration;
        }
    }
    return nullptr;
}

std::expected<void, QString> updateDbVersion(QSqlDatabase &database, int version)
{
    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(R"(UPDATE internal SET value = :version WHERE key = 'DBVERSION')")))
    {
        return std::unexpected(query.lastError().text());
    }
    query.bindValue(QStringLiteral(":version"), version);
    if (!query.exec())
    {
        return std::unexpected(query.lastError().text());
    }
    if (query.numRowsAffected() != 1)
    {
        return std::unexpected(QStringLiteral("DBVERSION record was not updated"));
    }
    return {};
}

std::expected<bool, QString> readForeignKeysEnabled(QSqlDatabase &database)
{
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("PRAGMA foreign_keys")))
    {
        return std::unexpected(query.lastError().text());
    }
    if (!query.next())
    {
        return std::unexpected(QStringLiteral("PRAGMA foreign_keys returned no row"));
    }
    return query.value(0).toInt() != 0;
}

std::expected<void, QString> applyMigration(QSqlDatabase &database, const Migration &migration)
{
    bool foreignKeysEnabled = false;
    if (migration.disableForeignKeys)
    {
        const auto foreignKeysResult = readForeignKeysEnabled(database);
        if (!foreignKeysResult)
        {
            return std::unexpected(QStringLiteral("Failed to read foreign key state before migration to version %1: %2")
                .arg(migration.version)
                .arg(foreignKeysResult.error()));
        }
        foreignKeysEnabled = foreignKeysResult.value();
        if (foreignKeysEnabled)
        {
            if (auto result = execSql(database, QStringLiteral("PRAGMA foreign_keys = OFF")); !result)
            {
                return std::unexpected(QStringLiteral("Failed to disable foreign keys before migration to version %1: %2")
                    .arg(migration.version)
                    .arg(result.error()));
            }
        }
    }

    const auto restoreForeignKeys = [&]() -> std::expected<void, QString> {
        if (!migration.disableForeignKeys || !foreignKeysEnabled)
        {
            return {};
        }
        if (auto result = execSql(database, QStringLiteral("PRAGMA foreign_keys = ON")); !result)
        {
            return std::unexpected(QStringLiteral("Failed to re-enable foreign keys after migration to version %1: %2")
                .arg(migration.version)
                .arg(result.error()));
        }
        return {};
    };

    const auto migrationResult = [&]() -> std::expected<void, QString> {
        if (!database.transaction())
        {
            return std::unexpected(QStringLiteral("Migration to version %1 failed: could not start transaction: %2")
                .arg(migration.version)
                .arg(database.lastError().text()));
        }

        const auto rollbackWith = [&](const QString &message) -> std::expected<void, QString> {
            QString fullMessage = QStringLiteral("Migration to version %1 failed: %2")
                .arg(migration.version)
                .arg(message);
            if (!database.rollback())
            {
                fullMessage += QStringLiteral(" (rollback failed: %1)").arg(database.lastError().text());
            }
            return std::unexpected(fullMessage);
        };

        if (auto result = migration.apply(database); !result)
        {
            return rollbackWith(result.error());
        }

        if (migration.disableForeignKeys)
        {
            QSqlQuery checkQuery(database);
            if (!checkQuery.exec(QStringLiteral("PRAGMA foreign_key_check")))
            {
                return rollbackWith(QStringLiteral("foreign key check failed: %1").arg(checkQuery.lastError().text()));
            }
            if (checkQuery.next())
            {
                return rollbackWith(QStringLiteral("foreign key violation in table '%1' for rowid %2")
                    .arg(checkQuery.value(0).toString())
                    .arg(checkQuery.value(1).toString()));
            }
        }

        if (auto result = updateDbVersion(database, migration.version); !result)
        {
            return rollbackWith(QStringLiteral("failed to update DB version: %1").arg(result.error()));
        }

        if (!database.commit())
        {
            const QString commitError = database.lastError().text();
            if (!database.rollback())
            {
                return std::unexpected(QStringLiteral("Migration to version %1 failed to commit: %2 (rollback failed: %3)")
                    .arg(migration.version)
                    .arg(commitError)
                    .arg(database.lastError().text()));
            }
            return std::unexpected(QStringLiteral("Migration to version %1 failed to commit: %2")
                .arg(migration.version)
                .arg(commitError));
        }

        return {};
    }();

    const auto restoreResult = restoreForeignKeys();
    if (!restoreResult)
    {
        if (!migrationResult)
        {
            return std::unexpected(QStringLiteral("%1; %2")
                .arg(migrationResult.error())
                .arg(restoreResult.error()));
        }
        return restoreResult;
    }

    return migrationResult;
}

} // namespace

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent),
      m_connectionName(QStringLiteral("obslog_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces))),
      m_initialized(false)
{
}

DatabaseManager::~DatabaseManager()
{
    cleanup();
}

void DatabaseManager::cleanup()
{
    if (m_database.isValid())
    {
        if (m_database.isOpen())
        {
            m_database.close();
        }
        m_database = QSqlDatabase();
    }

    if (!m_connectionName.isEmpty() && QSqlDatabase::contains(m_connectionName))
    {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

std::expected<void, ER> DatabaseManager::initialize(const QString &dbPath)
{
    cleanup();
    m_dbPath = dbPath;

    // Check if database file exists
    const bool dbExists = QFile::exists(m_dbPath);

    // Open/create the database
    m_database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_database.setDatabaseName(m_dbPath);

    if (!m_database.open())
    {
        return std::unexpected(ER::Critical(QString("Failed to open database: %1").arg(m_database.lastError().text()) ));
    }

    // SQLite foreign key enforcement (and ON DELETE CASCADE) is per-connection and off by default
    QSqlQuery fkQuery(m_database);
    if (!fkQuery.exec("PRAGMA foreign_keys = ON"))
    {
        return std::unexpected(ER::Critical(QString("Failed to enable foreign keys: %1").arg(fkQuery.lastError().text()) ));
    }

    // If database didn't exist, create tables
    if (!dbExists)
    {
        if (auto result = createTables(); !result)
        {
            return std::unexpected(result.error());
        }
    }

    const auto versionResult = getActualDbVersion();

    if (!versionResult)
    {
        return std::unexpected(ER::Critical(versionResult.error().errorMessage));
    }

    const int actual = versionResult.value();

    if (actual < getSupportedDbVersion())
    {
        if (auto migResult = runMigrations(actual, getSupportedDbVersion()); !migResult)
        {
            return std::unexpected(migResult.error());
        }
    }

    if (actual > getSupportedDbVersion())
    {
        m_initialized = true;
        emit databaseInitialized();
        return std::unexpected(ER::Error(QString("Database is from newer version of application. This can have unknown consequences.") ));
    }

    m_initialized = true;
    emit databaseInitialized();
    return {};
}

bool DatabaseManager::isOpen() const
{
    return m_database.isOpen();
}

QSqlDatabase &DatabaseManager::database()
{
    return m_database;
}

std::expected<void, ER> DatabaseManager::createTables()
{
    if (!m_database.transaction())
    {
        return std::unexpected(ER::Critical(QString("Failed to start database schema transaction: %1")
            .arg(m_database.lastError().text())));
    }

    const auto rollbackWith = [this](const QString &message) -> std::expected<void, ER> {
        QString fullMessage = message;
        if (!m_database.rollback())
        {
            fullMessage += QString(" (rollback failed: %1)").arg(m_database.lastError().text());
        }
        return std::unexpected(ER::Critical(fullMessage));
    };

    // Create tables in foreign key dependency order.
    if (auto result = execStatements(m_database, {
        // Create internal table
        QString(R"(
            CREATE TABLE internal (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                key TEXT NOT NULL UNIQUE,
                value TEXT
            )
        )"),
        // Create filter_types table first (referenced by filters)
        QString(R"(
            CREATE TABLE filter_types (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                priority INTEGER DEFAULT 0
            )
        )"),
        // Create cameras table
        QString(R"(
            CREATE TABLE cameras (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                sensor TEXT NOT NULL,
                pixel_size REAL NOT NULL,
                width INTEGER NOT NULL,
                height INTEGER NOT NULL
            )
        )"),
        // Create telescopes table
        QString(R"(
            CREATE TABLE telescopes (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                aperture INTEGER NOT NULL,
                f_ratio REAL NOT NULL,
                focal_length INTEGER NOT NULL
            )
        )"),
        // Create objects table
        QString(R"(
            CREATE TABLE objects (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL,
                ra REAL,
                dec REAL,
                comments TEXT
            )
        )"),
        // "IFNULL(comments, '')" treats a NULL comment effectively as an empty string.
        // This prevents duplicates like ('Star', NULL) vs ('Star', NULL).
        QString(R"(
            CREATE UNIQUE INDEX "idx_objects_name_comments"
            ON "objects" ("name", IFNULL("comments", ''))
        )"),
        // Create sessions table
        QString(R"(
            CREATE TABLE sessions (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                start_date TEXT NOT NULL,
                moon_illumination REAL,
                moon_ra REAL,
                moon_dec REAL,
                comments TEXT
            )
        )"),
        // Create filters table (depends on filter_types)
        QString(R"(
            CREATE TABLE filters (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                filter_type_id INTEGER NOT NULL,
                FOREIGN KEY(filter_type_id) REFERENCES filter_types(id) ON DELETE CASCADE
            )
        )"),
        // Create observations table (depends on multiple tables)
        QString(R"(
            CREATE TABLE observations (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                image_count INTEGER NOT NULL,
                exposure_length INTEGER NOT NULL,
                total_exposure INTEGER NOT NULL,
                comments TEXT,
                session_id INTEGER NOT NULL,
                object_id INTEGER NOT NULL,
                camera_id INTEGER NOT NULL,
                telescope_id INTEGER NOT NULL,
                filter_id INTEGER NOT NULL,
                FOREIGN KEY(session_id) REFERENCES sessions(id) ON DELETE CASCADE,
                FOREIGN KEY(object_id) REFERENCES objects(id) ON DELETE CASCADE,
                FOREIGN KEY(camera_id) REFERENCES cameras(id) ON DELETE CASCADE,
                FOREIGN KEY(telescope_id) REFERENCES telescopes(id) ON DELETE CASCADE,
                FOREIGN KEY(filter_id) REFERENCES filters(id) ON DELETE CASCADE
            )
        )"),
    }); !result)
    {
        return rollbackWith(QString("Failed to create database tables: %1").arg(result.error()));
    }

    QSqlQuery versionQuery(m_database);
    if (!versionQuery.prepare(QStringLiteral(R"(INSERT INTO internal (key, value) VALUES ('DBVERSION', :version))")))
    {
        return rollbackWith(QString("Failed to set DB version: %1").arg(versionQuery.lastError().text()));
    }
    versionQuery.bindValue(QStringLiteral(":version"), getSupportedDbVersion());
    if (!versionQuery.exec())
    {
        return rollbackWith(QString("Failed to set DB version: %1").arg(versionQuery.lastError().text()));
    }

    if (!m_database.commit())
    {
        const QString commitError = m_database.lastError().text();
        if (!m_database.rollback())
        {
            return std::unexpected(ER::Critical(QString("Failed to create database tables: commit failed: %1 (rollback failed: %2)")
                .arg(commitError)
                .arg(m_database.lastError().text())));
        }
        return std::unexpected(ER::Critical(QString("Failed to create database tables: commit failed: %1").arg(commitError)));
    }

    qDebug() << "All database tables created successfully";
    return {};
}

bool DatabaseManager::tableExists(const QString &tableName) const {
    return m_database.tables().contains(tableName);
}

int DatabaseManager::getSupportedDbVersion() {
    return OBSLOGDBVERSION;
}

std::expected<int, ER> DatabaseManager::getActualDbVersion() const {
    QSqlQuery query(m_database);
    if (const QString sql = R"(SELECT value FROM internal WHERE key = 'DBVERSION')"; !query.exec(sql)) {
        qDebug() << "Failed to query DB version:" << query.lastError().text();
        return std::unexpected(ER::Critical(QString("Failed to query DB version: %1").arg(query.lastError().text()) ));
    }

    if (!query.next()) {
        return std::unexpected(ER::Critical(QString("Failed to read DB version: DBVERSION record is missing")));
    }

    const QVariant value = query.value(0);
    bool ok = false;
    const int version = value.toInt(&ok);
    if (value.isNull() || !ok) {
        return std::unexpected(ER::Critical(QString("Failed to read DB version: invalid value '%1'").arg(value.toString())));
    }
    return version;
}

std::expected<void, ER> DatabaseManager::runMigrations(const int fromVersion, const int toVersion) {
    if (fromVersion < 0 || toVersion < fromVersion) {
        return std::unexpected(ER::Critical(QString("Invalid database version range: %1 to %2")
            .arg(fromVersion)
            .arg(toVersion)));
    }

    for (int version = fromVersion + 1; version <= toVersion; ++version) {
        const Migration *migration = findMigration(version);
        if (!migration) {
            return std::unexpected(ER::Critical(QString("No database migration defined for version %1").arg(version)));
        }

        if (auto result = applyMigration(m_database, *migration); !result) {
            return std::unexpected(ER::Critical(result.error()));
        }
    }
    return {};
}
