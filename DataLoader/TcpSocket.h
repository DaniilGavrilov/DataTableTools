#ifndef TCPSOCKET_H
#define TCPSOCKET_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include "MessageType.h"

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#endif

class SocketClient : public QObject
{
    Q_OBJECT

public:
    explicit SocketClient(QObject *parent = nullptr);
    ~SocketClient();

    bool connectToHost(const QString &host, quint16 port);
    void disconnect();
    bool isConnected() const;

    void sendMessage(MessageType type, const QByteArray &data = QByteArray());

signals:
    void connected();
    void disconnected();
    void messageReceived(MessageType type, const QByteArray &data);
    void errorOccurred(const QString &error);

private:
    void readData();
    void processBuffer();

#ifdef Q_OS_WIN
    SOCKET m_socket;
#else
    int m_socket;
#endif
    bool m_connected;
    QByteArray m_buffer;
};

#endif
