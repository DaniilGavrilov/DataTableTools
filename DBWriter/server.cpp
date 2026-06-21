#include "server.h"
#include "databasemanager.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>
#include <QRegularExpression>

Server::Server(QObject *parent)
    : QObject(parent)
    , m_server(new QLocalServer(this))
{
    connect(m_server, &QLocalServer::newConnection, this, &Server::onNewConnection);
}

Server::~Server()
{
    stop();
}

bool Server::start(quint16 port)
{
    QString serverName = QString("tcp_localhost_%1").arg(port);
    QLocalServer::removeServer(serverName);

    if (!m_server->listen(serverName)) {
        qCritical() << "Failed to start server:" << m_server->errorString();
        emit logMessage("Ошибка запуска сервера: " + m_server->errorString(), true);
        return false;
    }

    qDebug() << "Server started on" << serverName;
    emit logMessage("Сервер запущен на порту " + QString::number(port));
    return true;
}

void Server::stop()
{
    for (QLocalSocket *socket : m_buffers.keys()) {
        socket->disconnectFromServer();
        socket->deleteLater();
    }
    m_buffers.clear();
    m_server->close();
    qDebug() << "Server stopped";
    emit logMessage("Сервер остановлен");
}

void Server::onNewConnection()
{
    QLocalSocket *socket = m_server->nextPendingConnection();
    m_buffers[socket] = QByteArray();

    connect(socket, &QLocalSocket::readyRead, this, &Server::onReadyRead);
    connect(socket, &QLocalSocket::disconnected, this, &Server::onDisconnected);

    qDebug() << "Client connected";
    emit logMessage("Клиент подключился");
}

void Server::onReadyRead()
{
    QLocalSocket *socket = qobject_cast<QLocalSocket*>(sender());
    if (!socket) return;

    m_buffers[socket].append(socket->readAll());

    while (m_buffers[socket].size() >= 8) {
        qint32 typeInt;
        memcpy(&typeInt, m_buffers[socket].constData(), 4);
        MessageType type = static_cast<MessageType>(typeInt);

        quint32 msgSize;
        memcpy(&msgSize, m_buffers[socket].constData() + 4, 4);

        if (m_buffers[socket].size() < static_cast<int>(8 + msgSize)) break;

        QByteArray data = m_buffers[socket].mid(8, msgSize);
        m_buffers[socket].remove(0, 8 + msgSize);

        processMessage(socket, type, data);
    }
}

void Server::onDisconnected()
{
    QLocalSocket *socket = qobject_cast<QLocalSocket*>(sender());
    if (!socket) return;

    m_buffers.remove(socket);
    socket->deleteLater();
    qDebug() << "Client disconnected";
    emit logMessage("Клиент отключился");
}

void Server::processMessage(QLocalSocket *client, MessageType type, const QByteArray &data)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    QJsonObject obj = doc.object();

    switch (type) {
    case MessageType::ListTables:
        handleListTables(client);
        break;
    case MessageType::ExportTable:
        handleExport(client, obj["table"].toString());
        break;
    case MessageType::LoadCsv:
        handleLoad(client, obj);
        break;
    default:
        emit logMessage("Неизвестный тип сообщения", true);
        sendError(client, OperationStatus::UnknownError, "Неизвестный тип сообщения");
    }
}

void Server::handleListTables(QLocalSocket *client)
{
    QStringList tables = DatabaseManager::instance().getAllTableNames();

    QJsonObject response;
    QJsonArray arr;
    for (const QString &t : tables) {
        arr.append(t);
    }
    response["tables"] = arr;

    sendResponse(client, MessageType::TableList, QJsonDocument(response).toJson());
    emit logMessage(QString("Отправлен список таблиц: %1 шт.").arg(tables.size()));
}

void Server::handleExport(QLocalSocket *client, const QString &tableName)
{
    if (!DatabaseManager::instance().tableExists(tableName)) {
        emit logMessage(QString("Таблица '%1' не найдена").arg(tableName), true);
        sendError(client, OperationStatus::TableNotFound,
                  QString("Таблица '%1' не существует").arg(tableName));
        return;
    }

    QString csv = DatabaseManager::instance().exportToCsv(tableName);

    if (csv.isEmpty()) {
        emit logMessage(QString("Таблица '%1' пуста").arg(tableName));
        sendError(client, OperationStatus::DatabaseError,
                  "Таблица пуста или ошибка экспорта");
        return;
    }

    QJsonObject response;
    response["csv_data"] = csv;
    response["table"] = tableName;

    sendResponse(client, MessageType::CsvData, QJsonDocument(response).toJson());

    int rowCount = csv.split('\n').size() - 1;
    emit logMessage(QString("Экспорт таблицы '%1': %2 строк").arg(tableName).arg(rowCount));
}

void Server::handleLoad(QLocalSocket *client, const QJsonObject &request)
{
    QString tableName = request["table"].toString();
    QJsonArray colsArr = request["columns"].toArray();
    QJsonArray rowsArr = request["rows"].toArray();

    if (tableName.isEmpty() || colsArr.isEmpty() || rowsArr.isEmpty()) {
        emit logMessage("Ошибка: неполные данные в запросе", true);
        sendError(client, OperationStatus::InvalidData,
                  "Отсутствуют обязательные поля: table, columns, rows");
        return;
    }

    QStringList columns;
    for (const QJsonValue &v : colsArr) {
        columns.append(v.toString());
    }

    QList<QStringList> rows;
    for (const QJsonValue &rv : rowsArr) {
        QJsonArray ra = rv.toArray();
        QStringList row;
        for (const QJsonValue &v : ra) {
            row.append(v.toString());
        }
        rows.append(row);
    }

    QString normalizedTableName = tableName.toLower().trimmed();
    normalizedTableName.replace(QRegularExpression("[^a-z0-9_]"), "_");

    emit logMessage(QString("Загрузка в таблицу '%1': %2 колонок, %3 строк")
                        .arg(normalizedTableName).arg(columns.size()).arg(rows.size()));

    bool tableExists = DatabaseManager::instance().tableExists(normalizedTableName);

    if (!tableExists) {
        emit logMessage(QString("Создание таблицы '%1'...").arg(normalizedTableName));

        QList<QString> types;
        for (int i = 0; i < columns.size(); ++i) {
            types.append("TEXT");
        }

        if (!DatabaseManager::instance().createTable(normalizedTableName, columns, types)) {
            emit logMessage(QString("Ошибка создания таблицы '%1'").arg(normalizedTableName), true);
            sendError(client, OperationStatus::DatabaseError,
                      QString("Не удалось создать таблицу '%1'").arg(normalizedTableName));
            return;
        }

        emit logMessage(QString("Таблица '%1' создана").arg(normalizedTableName));
    } else {
        emit logMessage(QString("Таблица '%1' существует, добавление данных").arg(normalizedTableName));
    }

    if (DatabaseManager::instance().insertData(normalizedTableName, columns, rows)) {
        QJsonObject response;
        response["success"] = true;
        response["message"] = QString("Успешно загружено %1 строк в таблицу '%2'")
                                  .arg(rows.size()).arg(normalizedTableName);

        sendResponse(client, MessageType::Success, QJsonDocument(response).toJson());
        emit logMessage(QString("Загружено %1 строк в '%2'").arg(rows.size()).arg(normalizedTableName));
    } else {
        emit logMessage("Ошибка при сохранении данных", true);
        sendError(client, OperationStatus::DatabaseError,
                  "Ошибка вставки данных - транзакция отменена");
    }
}

void Server::sendResponse(QLocalSocket *client, MessageType type, const QByteArray &data)
{
    QByteArray message;
    qint32 typeInt = static_cast<qint32>(type);
    message.append(reinterpret_cast<const char*>(&typeInt), sizeof(qint32));

    quint32 size = data.size();
    message.append(reinterpret_cast<const char*>(&size), sizeof(quint32));
    message.append(data);

    client->write(message);
}

void Server::sendError(QLocalSocket *client, OperationStatus status, const QString &details)
{
    QJsonObject response;
    response["success"] = false;
    response["status"] = static_cast<int>(status);
    response["error"] = MessageProtocol::operationStatusToString(status);
    if (!details.isEmpty()) {
        response["details"] = details;
    }

    sendResponse(client, MessageType::Error, QJsonDocument(response).toJson());
    emit logMessage("Ошибка: " + MessageProtocol::operationStatusToString(status), true);
}