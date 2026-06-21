#ifndef SERVER_H
#define SERVER_H

#include <QObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMap>
#include <QByteArray>
#include <QJsonObject>
#include "messageprotocol.h"

class Server : public QObject
{
    Q_OBJECT

public:
    explicit Server(QObject *parent = nullptr);
    ~Server();
    bool start(quint16 port = 50000);
    void stop();

signals:
    /**
     * @brief Обработчик нового подключения клиента
     */
    void logMessage(const QString &message, bool isError = false);

private slots:
    void onNewConnection();
    /**
     * @brief Обработчик получения данных от клиента
     */
    void onReadyRead();
    /**
     * @brief Обработчик отключения клиента
     */
    void onDisconnected();

private:
    /**
 * @brief Обработка входящего сообщения от клиента и маршрутизация по типу
 * @param client Указатель на сокет клиента
 * @param type Тип сообщения из перечисления MessageType
 * @param data JSON данные запроса
 */
    void processMessage(QLocalSocket *client, MessageType type, const QByteArray &data);
    /**
     * @brief Обработка запроса списка таблиц
     * @param client Указатель на сокет клиента
     */
    void handleListTables(QLocalSocket *client);
    /**
     * @brief Обработка запроса экспорта таблицы
     * @param client Указатель на сокет клиента
     * @param tableName Имя таблицы для экспорта
     */
    void handleExport(QLocalSocket *client, const QString &tableName);
    /**
     * @brief Обработка запроса загрузки CSV данных
     * @param client Указатель на сокет клиента
     * @param request JSON объект с данными запроса
     */
    void handleLoad(QLocalSocket *client, const QJsonObject &request);
    /**
     * @brief Отправка ответа клиенту
     * @param client Указатель на сокет клиента
     * @param type Тип сообщения
     * @param data JSON данные
     */
    void sendResponse(QLocalSocket *client, MessageType type, const QByteArray &data);
    void sendError(QLocalSocket *client, OperationStatus status, const QString &details = "");

    QLocalServer *m_server;
    QMap<QLocalSocket*, QByteArray> m_buffers;
};

#endif // SERVER_H