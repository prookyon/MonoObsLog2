#include "db/databasemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QFile>
#include <QUuid>
#include <vector>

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
        if (!createTables())
        {
            return std::unexpected(ER::Critical(QString("Failed to create database tables: %1").arg(m_database.lastError().text()) ));
        }
    }

    const auto result = getActualDbVersion();

    if ( !result) {
        return std::unexpected(ER::Critical(result.error().errorMessage ));
    }

    int actual = result.value();

    if (actual < getSupportedDbVersion()) {
        if (auto migResult = runMigrations(actual, getSupportedDbVersion()); !migResult) {
            return std::unexpected(migResult.error());
        }
        // Update the database version
        QSqlQuery query(m_database);
        query.prepare(R"(UPDATE internal SET value = :version WHERE key = "DBVERSION")");
        query.bindValue(":version", getSupportedDbVersion());
        if (!query.exec()) {
            return std::unexpected(ER::Critical(QString("Failed to update DB version: %1").arg(query.lastError().text())));
        }
    }

    if (actual > getSupportedDbVersion()) {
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

bool DatabaseManager::createTables() const {
    QSqlQuery query(m_database);

    // Create internal table
    QString sql = R"(
        CREATE TABLE internal (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            key TEXT NOT NULL UNIQUE,
            value TEXT
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create internal table:" << query.lastError().text();
        return false;
    }

    query.prepare(R"(INSERT INTO internal (key, value) VALUES ("DBVERSION", :version))");
    query.bindValue(":version", OBSLOGDBVERSION);

    if (!query.exec())
    {
        qDebug() << "Failed to set DB version:" << query.lastError().text();
        return false;
    }

    query.clear();

    // Create filter_types table first (referenced by filters)
    sql = R"(
        CREATE TABLE filter_types (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            priority INTEGER DEFAULT 0
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create filter_types table:" << query.lastError().text();
        return false;
    }

    // Create cameras table
    sql = R"(
        CREATE TABLE cameras (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            sensor TEXT NOT NULL,
            pixel_size REAL NOT NULL,
            width INTEGER NOT NULL,
            height INTEGER NOT NULL
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create cameras table:" << query.lastError().text();
        return false;
    }

    // Create telescopes table
    sql = R"(
        CREATE TABLE telescopes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            aperture INTEGER NOT NULL,
            f_ratio REAL NOT NULL,
            focal_length INTEGER NOT NULL
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create telescopes table:" << query.lastError().text();
        return false;
    }

    // Create objects table
    sql = R"(
        CREATE TABLE objects (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            ra REAL,
            dec REAL,
            comments TEXT
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create objects table:" << query.lastError().text();
        return false;
    }

    // Create the "Smart" Unique Index
    // "IFNULL(comments, '')" treats a NULL comment effectively as an empty string.
    // This prevents duplicates like ('Star', NULL) vs ('Star', NULL).
    sql = R"(
            CREATE UNIQUE INDEX "idx_objects_name_comments"
            ON "objects" ("name", IFNULL("comments", ''));
            )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create objects table:" << query.lastError().text();
        return false;
    }

    // Create sessions table
    sql = R"(
        CREATE TABLE sessions (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            start_date TEXT NOT NULL,
            moon_illumination REAL,
            moon_ra REAL,
            moon_dec REAL,
            comments TEXT
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create sessions table:" << query.lastError().text();
        return false;
    }

    // Create filters table (depends on filter_types)
    sql = R"(
        CREATE TABLE filters (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            filter_type_id INTEGER NOT NULL,
            FOREIGN KEY(filter_type_id) REFERENCES filter_types(id) ON DELETE CASCADE
        )
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create filters table:" << query.lastError().text();
        return false;
    }

    // Create observations table (depends on multiple tables)
    sql = R"(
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
    )";

    if (!query.exec(sql))
    {
        qDebug() << "Failed to create observations table:" << query.lastError().text();
        return false;
    }

    qDebug() << "All database tables created successfully";
    return true;
}

bool DatabaseManager::tableExists(const QString &tableName) const {
    return m_database.tables().contains(tableName);
}

int DatabaseManager::getSupportedDbVersion() {
    return OBSLOGDBVERSION;
}

std::expected<int, ER> DatabaseManager::getActualDbVersion() const {
    QSqlQuery query(m_database);
    if (const QString sql = R"(SELECT value FROM internal WHERE key = "DBVERSION")"; !query.exec(sql)) {
        qDebug() << "Failed to query DB version:" << query.lastError().text();
        return std::unexpected(ER::Critical(QString("Failed to create database tables: %1").arg(query.lastError().text()) ));
    }

    query.next();
    return query.value(0).toInt();
}

std::expected<void, ER> DatabaseManager::runMigrations(const int fromVersion, const int toVersion) const {
    const std::vector<std::vector<QString>> migrations = {
        {}, // index 0: no migration
        {}, // index 1: no migration (initial version)
        {R"(ALTER TABLE objects ADD COLUMN comments TEXT;)"},
        {R"(PRAGMA foreign_keys = OFF;
            BEGIN TRANSACTION;
            CREATE TABLE "objects_new" (
                "id"       INTEGER PRIMARY KEY AUTOINCREMENT,
                "name"     TEXT NOT NULL,
                "ra"       REAL,
                "dec"      REAL,
                "comments" TEXT
            );
            INSERT INTO "objects_new" ("id", "name", "ra", "dec", "comments")
            SELECT "id", "name", "ra", "dec", "comments"
            FROM "objects";
            DROP TABLE "objects";
            ALTER TABLE "objects_new" RENAME TO "objects";
            CREATE UNIQUE INDEX "idx_objects_name_comments"
            ON "objects" ("name", IFNULL("comments", ''));
            COMMIT;
            PRAGMA foreign_key_check;
            PRAGMA foreign_keys = ON;)"},
        {R"(PRAGMA foreign_keys = OFF;
            BEGIN TRANSACTION;
            CREATE TABLE "filters_new" (
                "id" INTEGER PRIMARY KEY AUTOINCREMENT,
                "name" TEXT NOT NULL UNIQUE,
                "filter_type_id" INTEGER NOT NULL,
                FOREIGN KEY("filter_type_id") REFERENCES "filter_types"("id") ON DELETE CASCADE
            );
            INSERT INTO "filters_new" ("id", "name", "filter_type_id")
            SELECT "id", "name", "filter_type_id" FROM "filters"
            WHERE "filter_type_id" IN (SELECT "id" FROM "filter_types");
            DROP TABLE "filters";
            ALTER TABLE "filters_new" RENAME TO "filters";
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
            );
            INSERT INTO "observations_new" ("id", "image_count", "exposure_length", "total_exposure", "comments",
                "session_id", "object_id", "camera_id", "telescope_id", "filter_id")
            SELECT "id", "image_count", "exposure_length", "total_exposure", "comments",
                "session_id", "object_id", "camera_id", "telescope_id", "filter_id" FROM "observations"
            WHERE "session_id" IN (SELECT "id" FROM "sessions")
              AND "object_id" IN (SELECT "id" FROM "objects")
              AND "camera_id" IN (SELECT "id" FROM "cameras")
              AND "telescope_id" IN (SELECT "id" FROM "telescopes")
              AND "filter_id" IN (SELECT "id" FROM "filters");
            DROP TABLE "observations";
            ALTER TABLE "observations_new" RENAME TO "observations";
            COMMIT;
            PRAGMA foreign_key_check;
            PRAGMA foreign_keys = ON;)"}
            };

    for (int v = fromVersion + 1; v <= toVersion; ++v) {
        for (const auto &sql: migrations[v]) {
            auto statements = sql.split(";");
            for (const auto &stmt: statements) {
                if (stmt.trimmed().isEmpty())
                    continue;

                if (QSqlQuery query(m_database); !query.exec(stmt)) {
                    return std::unexpected(
                        ER::Critical(
                            QString("Migration to version %1 failed: %2")
                            .arg(v)
                            .arg(query.lastError().text())
                        ));
                }
            }
        }
    }
    return {};
}
