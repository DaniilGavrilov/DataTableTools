#include "databasemanager.h"
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QDebug>
#include <QThread>

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager inst;
    return inst;
}

DatabaseManager::DatabaseManager() : m_connected(false)
{
}

DatabaseManager::~DatabaseManager()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

bool DatabaseManager::init(const QString &host, int port, const QString &dbName,
                           const QString &user, const QString &password)
{
    {
        QSqlDatabase tempDb = QSqlDatabase::addDatabase("QPSQL", "temp_connection");
        tempDb.setHostName(host);
        tempDb.setPort(port);
        tempDb.setDatabaseName("postgres");
        tempDb.setUserName(user);
        tempDb.setPassword(password);

        if (!tempDb.open()) {
            qCritical() << "Не удалось подключиться к PostgreSQL:" << tempDb.lastError().text();
            return false;
        }

        qDebug() << "Подключение к postgres успешно";

        QSqlQuery checkQuery(tempDb);
        checkQuery.prepare("SELECT 1 FROM pg_database WHERE datname = :dbname");
        checkQuery.bindValue(":dbname", dbName);

        if (!checkQuery.exec()) {
            qCritical() << "Ошибка проверки БД:" << checkQuery.lastError().text();
            tempDb.close();
            return false;
        }

        if (!checkQuery.next()) {
            qDebug() << "Создаём базу данных:" << dbName;
            QString createSql = QString("CREATE DATABASE \"%1\" ENCODING 'UTF8'").arg(dbName);
            QSqlQuery createQuery(tempDb);
            if (!createQuery.exec(createSql)) {
                qCritical() << "Ошибка создания БД:" << createQuery.lastError().text();
                tempDb.close();
                return false;
            }
            qDebug() << "База данных создана:" << dbName;
        } else {
            qDebug() << "База данных уже существует:" << dbName;
        }

        tempDb.close();
    }

    QSqlDatabase::removeDatabase("temp_connection");

    QThread::msleep(100);

    qDebug() << "Подключение к:" << dbName;

    if (QSqlDatabase::contains("main_connection")) {
        m_db = QSqlDatabase::database("main_connection");
        if (m_db.isOpen()) {
            m_db.close();
        }
        QSqlDatabase::removeDatabase("main_connection");
    }

    m_db = QSqlDatabase::addDatabase("QPSQL", "main_connection");
    m_db.setHostName(host);
    m_db.setPort(port);
    m_db.setDatabaseName(dbName);
    m_db.setUserName(user);
    m_db.setPassword(password);

    m_connected = m_db.open();

    if (!m_connected) {
        qCritical() << "Ошибка подключения к БД:" << m_db.lastError().text();
        qCritical() << "Код ошибки:" << m_db.lastError().nativeErrorCode();
        return false;
    }

    qDebug() << "=== Подключение успешно ===";
    return true;
}

bool DatabaseManager::testConnection()
{
    if (!m_db.isOpen()) {
        qDebug() << "testConnection: база данных не открыта, пробуем открыть...";
        if (!m_db.open()) {
            qDebug() << "Не удалось открыть:" << m_db.lastError().text();
            return false;
        }
    }

    QSqlQuery query(m_db);
    if (!query.exec("SELECT 1")) {
        qDebug() << "Ошибка тестового запроса:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::tableExists(const QString &tableName)
{
    if (!m_db.isOpen()) {
        qDebug() << "tableExists: база данных не открыта";
        return false;
    }

    QSqlQuery query(m_db);
    query.prepare("SELECT EXISTS (SELECT 1 FROM information_schema.tables "
                  "WHERE table_schema = 'public' AND table_name = :name)");
    query.bindValue(":name", tableName.toLower());

    if (query.exec() && query.next()) {
        return query.value(0).toBool();
    }

    qDebug() << "Ошибка проверки таблицы:" << query.lastError().text();
    return false;
}

QStringList DatabaseManager::getAllTableNames()
{
    QStringList tables;

    if (!m_db.isOpen()) {
        qDebug() << "getAllTableNames: база данных не открыта";
        return tables;
    }

    QSqlQuery query(m_db);
    if (!query.exec("SELECT table_name FROM information_schema.tables "
                    "WHERE table_schema = 'public' AND table_type = 'BASE TABLE' "
                    "ORDER BY table_name")) {
        qDebug() << "Ошибка получения таблиц:" << query.lastError().text();
        return tables;
    }

    while (query.next()) {
        tables.append(query.value(0).toString());
    }

    return tables;
}

QStringList DatabaseManager::getTableColumns(const QString &tableName)
{
    QStringList columns;

    if (!m_db.isOpen()) {
        qDebug() << "getTableColumns: база данных не открыта";
        return columns;
    }

    QSqlQuery query(m_db);
    query.prepare("SELECT column_name FROM information_schema.columns "
                  "WHERE table_schema = 'public' AND table_name = :name "
                  "ORDER BY ordinal_position");
    query.bindValue(":name", tableName.toLower());

    if (!query.exec()) {
        qDebug() << "Ошибка получения колонок:" << query.lastError().text();
        return columns;
    }

    while (query.next()) {
        columns.append(query.value(0).toString());
    }

    return columns;
}

bool DatabaseManager::createTable(const QString &tableName, const QStringList &columns,
                                  const QList<QString> &columnTypes)
{
    if (!m_db.isOpen()) {
        qDebug() << "createTable: база данных не открыта";
        if (!m_db.open()) {
            qDebug() << "Не удалось переоткрыть БД:" << m_db.lastError().text();
            return false;
        }
    }

    if (columns.isEmpty() || columns.size() != columnTypes.size()) {
        qDebug() << "createTable: несоответствие колонок и типов";
        return false;
    }

    QStringList columnDefs;
    for (int i = 0; i < columns.size(); ++i) {
        columnDefs.append(QString("\"%1\" %2").arg(columns[i].toLower(), columnTypes[i]));
    }

    QString sql = QString("CREATE TABLE IF NOT EXISTS \"%1\" (%2)")
                      .arg(tableName.toLower(), columnDefs.join(", "));

    qDebug() << "SQL создания таблицы:" << sql;

    QSqlQuery query(m_db);
    if (!query.exec(sql)) {
        qDebug() << "Ошибка создания таблицы:" << query.lastError().text();
        return false;
    }

    qDebug() << "Таблица создана:" << tableName.toLower();
    return true;
}

bool DatabaseManager::insertData(const QString &tableName, const QStringList &columns,
                                 const QList<QStringList> &rows)
{
    if (!m_db.isOpen()) {
        qDebug() << "insertData: база данных не открыта";
        if (!m_db.open()) {
            qDebug() << "Не удалось переоткрыть БД:" << m_db.lastError().text();
            return false;
        }
    }

    if (rows.isEmpty()) {
        qDebug() << "insertData: нет данных для вставки";
        return true;
    }

    qDebug() << "Начинаем вставку в таблицу:" << tableName.toLower();
    qDebug() << "Колонки:" << columns;
    qDebug() << "Количество строк:" << rows.size();

    if (!m_db.transaction()) {
        qDebug() << "Ошибка начала транзакции:" << m_db.lastError().text();
        return false;
    }

    QStringList quotedColumns;
    for (const QString &col : columns) {
        quotedColumns.append(QString("\"%1\"").arg(col.toLower()));
    }

    QStringList placeholders;
    for (int i = 0; i < columns.size(); ++i) {
        placeholders.append(QString("$%1").arg(i + 1));
    }

    QString sql = QString("INSERT INTO \"%1\" (%2) VALUES (%3)")
                      .arg(tableName.toLower(), quotedColumns.join(", "), placeholders.join(", "));

    qDebug() << "SQL вставки:" << sql;

    QSqlQuery query(m_db);
    if (!query.prepare(sql)) {
        qDebug() << "Ошибка подготовки:" << query.lastError().text();
        m_db.rollback();
        return false;
    }

    for (int rowIdx = 0; rowIdx < rows.size(); ++rowIdx) {
        const QStringList &row = rows[rowIdx];

        for (int colIdx = 0; colIdx < row.size(); ++colIdx) {
            query.bindValue(colIdx, row[colIdx]);
        }

        if (!query.exec()) {
            qDebug() << "Ошибка вставки строки" << rowIdx << ":" << query.lastError().text();
            qDebug() << "Данные строки:" << row;
            m_db.rollback();
            return false;
        }
    }

    if (!m_db.commit()) {
        qDebug() << "Ошибка коммита:" << m_db.lastError().text();
        m_db.rollback();
        return false;
    }

    qDebug() << "Успешно вставлено" << rows.size() << "строк";
    return true;
}

QString DatabaseManager::exportToCsv(const QString &tableName)
{
    if (!m_db.isOpen()) {
        qDebug() << "exportToCsv: база данных не открыта";
        return QString();
    }

    QStringList columns = getTableColumns(tableName);
    if (columns.isEmpty()) {
        qDebug() << "exportToCsv: таблица" << tableName << "не имеет колонок";
        return QString();
    }

    QSqlQuery query(m_db);
    if (!query.exec(QString("SELECT * FROM \"%1\"").arg(tableName.toLower()))) {
        qDebug() << "Ошибка запроса экспорта:" << query.lastError().text();
        return QString();
    }

    QStringList lines;

    QStringList escapedHeaders;
    for (const QString &col : columns) {
        QString escaped = col;
        if (escaped.contains(';') || escaped.contains('"') || escaped.contains('\n')) {
            escaped.replace("\"", "\"\"");
            escaped = QString("\"%1\"").arg(escaped);
        }
        escapedHeaders.append(escaped);
    }
    lines.append(escapedHeaders.join(';'));

    while (query.next()) {
        QStringList row;
        for (int i = 0; i < columns.size(); ++i) {
            QString value = query.value(i).toString();
            if (value.contains(';') || value.contains('"') || value.contains('\n')) {
                value.replace("\"", "\"\"");
                value = QString("\"%1\"").arg(value);
            }
            row.append(value);
        }
        lines.append(row.join(';'));
    }

    return lines.join('\n');
}