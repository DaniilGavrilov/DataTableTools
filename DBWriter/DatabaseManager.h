#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QtSql>

class DatabaseManager
{
public:
    static DatabaseManager& instance();

    bool init(const QString &host, int port, const QString &dbName,
              const QString &user, const QString &password);
    bool testConnection();
    bool tableExists(const QString &tableName);
    bool createTable(const QString &tableName, const QStringList &columns,
                     const QList<QString> &columnTypes);
    bool insertData(const QString &tableName, const QStringList &columns,
                    const QList<QStringList> &rows);
    QString exportToCsv(const QString &tableName);
    QStringList getTableColumns(const QString &tableName);
    QStringList getAllTableNames();
    QSqlDatabase& getDatabase() { return m_db; }

private:
    DatabaseManager();
    ~DatabaseManager();
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    QSqlDatabase m_db;
    bool m_connected;
};

#endif // DATABASEMANAGER_H