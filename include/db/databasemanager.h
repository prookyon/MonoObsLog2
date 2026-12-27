#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include "ER.h"
#include <expected>

#define OBSLOGDBVERSION 4

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    std::expected<void, ER> initialize(const QString &dbPath = "observations.db");
    [[nodiscard]] bool isOpen() const;
    QSqlDatabase &database();

    static int getSupportedDbVersion();
    [[nodiscard]] std::expected<int, ER> getActualDbVersion() const;


signals:
    void errorOccurred(const QString &error);
    void databaseInitialized();

private:
    void cleanup();
    [[nodiscard]] std::expected<void, ER> createTables();
    [[nodiscard]] bool tableExists(const QString &tableName) const;
    std::expected<void, ER> runMigrations(int fromVersion, int toVersion);


    QString m_connectionName;
    QSqlDatabase m_database;
    QString m_dbPath;
    bool m_initialized;
};

#endif // DATABASEMANAGER_H