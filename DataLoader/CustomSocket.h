#ifndef CUSTOMSOCKET_H
#define CUSTOMSOCKET_H

#include <QObject>
#include <QByteArray>
#include <QString>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#endif

class CustomSocket : public QObject
{
    Q_OBJECT
public:
    enum State {
        UnconnectedState,
        HostLookupState,
        ConnectingState,
        ConnectedState,
        ClosingState
    };

    explicit CustomSocket(QObject *parent = nullptr);
    ~CustomSocket();

    void connectToHost(const QString &host, quint16 port);
    void disconnectFromHost();
    State state() const;
    QString errorString() const;

    qint64 write(const QByteArray &data);

signals:
    void connected();
    void disconnected();
    void readyRead();
    void errorOccurred();

private slots:
    void onReadActivity();
    void onWriteActivity();
    void onErrorActivity();

private:
    void setState(State s);
    void closeSocket();
    bool createSocket();

#ifdef Q_OS_WIN
    SOCKET m_socket;
#else
    int m_socket;
#endif
    State m_state;
    QString m_errorString;
    QByteArray m_readBuffer;
    QByteArray m_writeBuffer;
    QString m_host;
    quint16 m_port;
    bool m_connecting;
};

#endif // CUSTOMSOCKET_H