#include "CustomSocket.h"
#include <QSocketNotifier>
#include <QThread>
#include <cstring>

#ifdef Q_OS_WIN
#define CLOSESOCKET closesocket
#define SOCKERR WSAGetLastError()
#define EWOULDBLOCK WSAEWOULDBLOCK
#define EINPROGRESS WSAEINPROGRESS
#define EISCONN WSAEISCONN
#else
#define CLOSESOCKET close
#define SOCKERR errno
#endif

static bool initWSA() {
#ifdef Q_OS_WIN
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2,2), &wsa) == 0;
#endif
    return true;
}

CustomSocket::CustomSocket(QObject *parent)
    : QObject(parent)
    , m_socket(-1)
    , m_state(UnconnectedState)
    , m_connecting(false)
{
    static bool wsaReady = initWSA();
    Q_UNUSED(wsaReady);
}

CustomSocket::~CustomSocket() {
    closeSocket();
}

bool CustomSocket::createSocket() {
    if (m_socket != -1) return true;

#ifdef Q_OS_WIN
    m_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_socket == INVALID_SOCKET) {
#else
    m_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_socket < 0) {
#endif
        m_errorString = "Failed to create socket";
        return false;
    }

#ifdef Q_OS_WIN
    u_long mode = 1;
    ioctlsocket(m_socket, FIONBIO, &mode);
#else
    int flags = fcntl(m_socket, F_GETFL, 0);
    fcntl(m_socket, F_SETFL, flags | O_NONBLOCK);
#endif

    return true;
}

void CustomSocket::connectToHost(const QString &host, quint16 port) {
    if (m_state == ConnectedState) return;

    m_host = host;
    m_port = port;

    if (!createSocket()) {
        setState(UnconnectedState);
        emit errorOccurred();
        return;
    }

    setState(HostLookupState);

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, host.toUtf8().constData(), &addr.sin_addr) <= 0) {
        m_errorString = "Invalid address";
        setState(UnconnectedState);
        emit errorOccurred();
        return;
    }

    setState(ConnectingState);
    m_connecting = true;

    int res = ::connect(m_socket, (sockaddr*)&addr, sizeof(addr));
    if (res == 0) {
        m_connecting = false;
        setState(ConnectedState);
        emit connected();
        return;
    }

#ifdef Q_OS_WIN
    if (SOCKERR != WSAEWOULDBLOCK) {
#else
    if (SOCKERR != EINPROGRESS) {
#endif
        m_connecting = false;
        m_errorString = "Connection failed";
        setState(UnconnectedState);
        emit errorOccurred();
        return;
    }

    // Будет завершено через уведомители
}

void CustomSocket::disconnectFromHost() {
    if (m_state == UnconnectedState) return;
    setState(ClosingState);
    closeSocket();
    setState(UnconnectedState);
    emit disconnected();
}

CustomSocket::State CustomSocket::state() const {
    return m_state;
}

QString CustomSocket::errorString() const {
    return m_errorString;
}

void CustomSocket::setState(State s) {
    if (m_state != s) {
        m_state = s;
    }
}

void CustomSocket::closeSocket() {
    if (m_socket != -1) {
        CLOSESOCKET(m_socket);
        m_socket = -1;
    }
    m_readBuffer.clear();
    m_writeBuffer.clear();
}

qint64 CustomSocket::write(const QByteArray &data) {
    if (m_state != ConnectedState) return -1;
    int sent = ::send(m_socket, data.constData(), data.size(), 0);
    return sent;
}

void CustomSocket::onReadActivity() {
    char buf[65536];
    int bytes = recv(m_socket, buf, sizeof(buf), 0);
    if (bytes > 0) {
        m_readBuffer.append(buf, bytes);
        emit readyRead();
    } else if (bytes == 0) {
        emit disconnected();
    } else {
#ifdef Q_OS_WIN
        if (WSAGetLastError() != WSAEWOULDBLOCK)
#else
        if (errno != EAGAIN && errno != EWOULDBLOCK)
#endif
            emit errorOccurred();
    }
}

void CustomSocket::onWriteActivity() {
    if (m_connecting) {
        int err = 0;
        socklen_t len = sizeof(err);
        getsockopt(m_socket, SOL_SOCKET, SO_ERROR, (char*)&err, &len);
        if (err == 0) {
            m_connecting = false;
            setState(ConnectedState);
            emit connected();
        } else {
            m_connecting = false;
            m_errorString = "Connection failed";
            setState(UnconnectedState);
            emit errorOccurred();
        }
    }
}

void CustomSocket::onErrorActivity() {
    emit errorOccurred();
}