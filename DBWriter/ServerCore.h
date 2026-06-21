#ifndef SERVERCORE_H
#define SERVERCORE_H

#include <QObject>
#include "SocketServer.h"
#include "MessageType.h"

class ServerCore : public QObject
{
    Q_OBJECT

public:
    explicit ServerCore(QObject *parent = nullptr);
    ~ServerCore();

    bool startServer(quint16 port);
    void stopServer();

private slots:
    void onClientConnected(int clientId, const QString &address);
    void onClientDisconnected(int clientId);
    void onDataReceived(int clientId, const QByteArray &data);

private:
    void processMessage(int clientId, const QByteArray &data);
    void handleListTables(int clientId);
    void handleExport(int clientId, const QString &tableName);
    void handleLoad(int clientId, const QJsonObject &request);

    SocketServer *m_server;
    QMap<int, QByteArray> m_buffers;
};

#endif // SERVERCORE_H