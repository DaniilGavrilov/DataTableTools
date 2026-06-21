#include "ServerCore.h"
#include "DatabaseManager.h"
#include "TableRegistry.h"
#include "CsvProcessor.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

ServerCore::ServerCore(QObject *parent)
    : QObject(parent)
    , m_server(new SocketServer(this))
{
    connect(m_server, &SocketServer::clientConnected, this, &ServerCore::onClientConnected);
    connect(m_server, &SocketServer::clientDisconnected, this, &ServerCore::onClientDisconnected);
    connect(m_server, &SocketServer::dataReceived, this, &ServerCore::onDataReceived);
    connect(m_server, &SocketServer::logMessage, [](const QString &msg, bool isError) {
        qDebug() << (isError ? "ERROR:" : "INFO:") << msg;
    });
}

ServerCore::~ServerCore()
{
    stopServer();
}

bool ServerCore::startServer(quint16 port)
{
    return m_server->start(port);
}

void ServerCore::stopServer()
{
    m_server->stop();
}

void ServerCore::onClientConnected(int clientId, const QString &address)
{
    qDebug() << "Client connected:" << clientId << address;
}

void ServerCore::onClientDisconnected(int clientId)
{
    qDebug() << "Client disconnected:" << clientId;
    m_buffers.remove(clientId);
}

void ServerCore::onDataReceived(int clientId, const QByteArray &data)
{
    m_buffers[clientId].append(data);

    while (m_buffers[clientId].size() >= 4) {
        quint32 msgSize;
        memcpy(&msgSize, m_buffers[clientId].constData(), sizeof(quint32));

        if (m_buffers[clientId].size() < static_cast<int>(4 + msgSize)) {
            break;
        }

        QByteArray jsonData = m_buffers[clientId].mid(4, msgSize);
        m_buffers[clientId].remove(0, 4 + msgSize);

        processMessage(clientId, jsonData);
    }
}

void ServerCore::processMessage(int clientId, const QByteArray &data)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        qDebug() << "Received invalid JSON";
        return;
    }

    QJsonObject obj = doc.object();
    MessageType type = static_cast<MessageType>(obj["type"].toInt());

    switch (type) {
    case MessageType::ListTables:
        qDebug() << "Request: ListTables";
        handleListTables(clientId);
        break;

    case MessageType::Export:
        qDebug() << "Request: Export table" << obj["table"].toString();
        handleExport(clientId, obj["table"].toString());
        break;

    case MessageType::Load:
        qDebug() << "Request: Load data";
        handleLoad(clientId, obj);
        break;

    default:
        qDebug() << "Unknown message type:" << static_cast<int>(type);
        QJsonObject response;
        response["success"] = false;
        response["error"] = QString("Unknown message type: %1").arg(static_cast<int>(type));
        m_server->sendData(clientId, QJsonDocument(response).toJson());
        break;
    }
}

void ServerCore::handleListTables(int clientId)
{
    QStringList tables = DatabaseManager::instance().getAllTableNames();

    QJsonObject response;
    QJsonArray tablesArray;
    for (const QString &table : tables) {
        tablesArray.append(table);
    }
    response["tables"] = tablesArray;

    m_server->sendData(clientId, QJsonDocument(response).toJson());
    qDebug() << "Sent list of" << tables.size() << "tables";
}

void ServerCore::handleExport(int clientId, const QString &tableName)
{
    if (!DatabaseManager::instance().tableExists(tableName)) {
        QJsonObject response;
        response["success"] = false;
        response["error"] = QString("Table '%1' does not exist").arg(tableName);
        m_server->sendData(clientId, QJsonDocument(response).toJson());
        qDebug() << "Export error: table not found" << tableName;
        return;
    }

    QString csvData = DatabaseManager::instance().exportToCsv(tableName);
    if (csvData.isEmpty()) {
        QJsonObject response;
        response["success"] = false;
        response["error"] = "Failed to export data or table is empty";
        m_server->sendData(clientId, QJsonDocument(response).toJson());
        qDebug() << "Export error: failed to export" << tableName;
        return;
    }

    QJsonObject response;
    response["csv_data"] = csvData;
    m_server->sendData(clientId, QJsonDocument(response).toJson());
    qDebug() << "Export complete:" << tableName << "size:" << csvData.size();
}

void ServerCore::handleLoad(int clientId, const QJsonObject &request)
{
    QString tableName = request["table"].toString();
    QJsonArray columnsArray = request["columns"].toArray();
    QJsonArray rowsArray = request["rows"].toArray();

    QStringList columns;
    for (const QJsonValue &v : columnsArray) {
        columns.append(v.toString());
    }

    QList<QStringList> rows;
    for (const QJsonValue &rowVal : rowsArray) {
        QJsonArray rowArray = rowVal.toArray();
        QStringList row;
        for (const QJsonValue &v : rowArray) {
            row.append(v.toString());
        }
        rows.append(row);
    }

    qDebug() << "Loading data: table=" << tableName << "columns=" << columns.size() << "rows=" << rows.size();

    bool tableExists = DatabaseManager::instance().tableExists(tableName);

    if (!tableExists) {
        TableRegistry::instance().createTableIfNeeded(tableName);
        tableExists = DatabaseManager::instance().tableExists(tableName);

        if (!tableExists) {
            QList<QString> columnTypes = CsvProcessor::detectColumnTypes(rows);
            if (!DatabaseManager::instance().createTable(tableName, columns, columnTypes)) {
                QJsonObject response;
                response["success"] = false;
                response["error"] = QString("Failed to create table '%1'").arg(tableName);
                m_server->sendData(clientId, QJsonDocument(response).toJson());
                qDebug() << "Load error: failed to create table" << tableName;
                return;
            }
            qDebug() << "Auto-created table:" << tableName;
            tableExists = true;
        }
    }

    QStringList dbColumns = DatabaseManager::instance().getTableColumns(tableName);

    for (const QString &col : columns) {
        if (!dbColumns.contains(col)) {
            QJsonObject response;
            response["success"] = false;
            response["error"] = QString("Column '%1' does not exist in table '%2'. Available: %3")
                                    .arg(col).arg(tableName).arg(dbColumns.join(", "));
            m_server->sendData(clientId, QJsonDocument(response).toJson());
            qDebug() << "Load error: column not found" << col;
            return;
        }
    }

    if (DatabaseManager::instance().insertData(tableName, columns, rows)) {
        QJsonObject response;
        response["success"] = true;
        response["message"] = QString("Successfully loaded %1 rows into table '%2'").arg(rows.size()).arg(tableName);
        m_server->sendData(clientId, QJsonDocument(response).toJson());
        qDebug() << "Load success:" << rows.size() << "rows into" << tableName;
    } else {
        QJsonObject response;
        response["success"] = false;
        response["error"] = "Data insertion error - transaction rolled back";
        m_server->sendData(clientId, QJsonDocument(response).toJson());
        qDebug() << "Load error: insertion failed";
    }
}