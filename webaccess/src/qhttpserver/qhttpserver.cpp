/*
 * Copyright 2011-2014 Nikhil Marathe <nsm.nikhil@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#include "qhttpserver.h"

#include <QTcpSocket>
#include <QDebug>
#include <QSet>
#include <QVariant>
#include <QCoreApplication>

#if defined(Q_OS_MACOS)
#include <pthread.h>
#include <sys/qos.h>
#endif

#include "qhttpconnection.h"
#include "qhttprequest.h"

QHash<int, QString> STATUS_CODES;

QHttpServer::QHttpServer(QObject *parent)
    : QObject(parent), m_tcpServer(0), m_link(std::make_shared<QHttpLink>())
{
    {
        QMutexLocker locker(&m_link->m_mutex);
        m_link->m_server = this;
    }
    // Filled once (read on the answering thread; a server made later writes nothing)
    if (!STATUS_CODES.isEmpty())
        return;
#define STATUS_CODE(num, reason) STATUS_CODES.insert(num, reason);
    // {{{
    STATUS_CODE(100, "Continue")
    STATUS_CODE(101, "Switching Protocols")
    STATUS_CODE(102, "Processing") // RFC 2518) obsoleted by RFC 4918
    STATUS_CODE(200, "OK")
    STATUS_CODE(201, "Created")
    STATUS_CODE(202, "Accepted")
    STATUS_CODE(203, "Non-Authoritative Information")
    STATUS_CODE(204, "No Content")
    STATUS_CODE(205, "Reset Content")
    STATUS_CODE(206, "Partial Content")
    STATUS_CODE(207, "Multi-Status") // RFC 4918
    STATUS_CODE(300, "Multiple Choices")
    STATUS_CODE(301, "Moved Permanently")
    STATUS_CODE(302, "Moved Temporarily")
    STATUS_CODE(303, "See Other")
    STATUS_CODE(304, "Not Modified")
    STATUS_CODE(305, "Use Proxy")
    STATUS_CODE(307, "Temporary Redirect")
    STATUS_CODE(400, "Bad Request")
    STATUS_CODE(401, "Unauthorized")
    STATUS_CODE(402, "Payment Required")
    STATUS_CODE(403, "Forbidden")
    STATUS_CODE(404, "Not Found")
    STATUS_CODE(405, "Method Not Allowed")
    STATUS_CODE(406, "Not Acceptable")
    STATUS_CODE(407, "Proxy Authentication Required")
    STATUS_CODE(408, "Request Time-out")
    STATUS_CODE(409, "Conflict")
    STATUS_CODE(410, "Gone")
    STATUS_CODE(411, "Length Required")
    STATUS_CODE(412, "Precondition Failed")
    STATUS_CODE(413, "Request Entity Too Large")
    STATUS_CODE(414, "Request-URI Too Large")
    STATUS_CODE(415, "Unsupported Media Type")
    STATUS_CODE(416, "Requested Range Not Satisfiable")
    STATUS_CODE(417, "Expectation Failed")
    STATUS_CODE(418, "I\"m a teapot")        // RFC 2324
    STATUS_CODE(422, "Unprocessable Entity") // RFC 4918
    STATUS_CODE(423, "Locked")               // RFC 4918
    STATUS_CODE(424, "Failed Dependency")    // RFC 4918
    STATUS_CODE(425, "Unordered Collection") // RFC 4918
    STATUS_CODE(426, "Upgrade Required")     // RFC 2817
    STATUS_CODE(500, "Internal Server Error")
    STATUS_CODE(501, "Not Implemented")
    STATUS_CODE(502, "Bad Gateway")
    STATUS_CODE(503, "Service Unavailable")
    STATUS_CODE(504, "Gateway Time-out")
    STATUS_CODE(505, "HTTP Version not supported")
    STATUS_CODE(506, "Variant Also Negotiates") // RFC 2295
    STATUS_CODE(507, "Insufficient Storage")    // RFC 4918
    STATUS_CODE(509, "Bandwidth Limit Exceeded")
    STATUS_CODE(510, "Not Extended") // RFC 2774
    // }}}
}

QHttpServer::~QHttpServer()
{
    // Nothing posted from the answering thread reaches us from here on.
    {
        QMutexLocker locker(&m_link->m_mutex);
        m_link->m_server = nullptr;
    }
    /* Every page goes with the server: a phone's hold and arm let go now
       (the gone handler), and each connection destroyed here, on its own
       thread -- nothing of it is left for another to touch. */
    const QList<QPointer<QHttpSocketConnection>> conns = m_connections.values();
    m_connections.clear();
    for (const QPointer<QHttpSocketConnection> &c : conns)
    {
        if (c.isNull())
            continue;
        c->disconnect(this);
        c->forgetServer();
        if (c->isWebSocket() && m_gone)
            m_gone(c->id());
        delete c.data();
    }
}

void QHttpLink::post(std::function<void(QHttpServer *)> fn)
{
    QMutexLocker locker(&m_mutex);
    if (m_server == nullptr)
        return;
    QHttpServer *server = m_server;
    // Posted while the server is known alive: it is gone only under this lock.
    QMetaObject::invokeMethod(server, [server, fn = std::move(fn)]() { fn(server); }, Qt::QueuedConnection);
}

bool QHttpServer::listen(const QHostAddress &address, quint16 port)
{
    Q_ASSERT(!m_tcpServer);
    m_tcpServer = new CustomTcpServer(this);
    if (!m_tcpServer->listen(address, port))
    {
        delete m_tcpServer;
        m_tcpServer = NULL;
        return false;
    }
    return true;
}

bool QHttpServer::listen(quint16 port)
{
    return listen(QHostAddress::Any, port);
}

bool QHttpServer::listenAlso(const QHostAddress &address, quint16 port)
{
    if (m_tcpServer == NULL)
        return false;
    CustomTcpServer *also = new CustomTcpServer(this);
    if (!also->listen(address, port))
    {
        delete also;
        return false;
    }
    m_alsoServers << also;
    return true;
}

bool QHttpServer::relisten(const QList<QHostAddress> &addresses, quint16 port)
{
    if (m_tcpServer == NULL || addresses.isEmpty())
        return false;
    /* Closing a QTcpServer only stops it accepting: the connections it
       accepted stay open. The same objects listen again. */
    close();
    if (!m_tcpServer->listen(addresses.first(), port))
        return false;
    // Every one or none: a 127.0.0.1 not had is this computer cut off (the caller restarts).
    for (int i = 1; i < addresses.count(); ++i)
    {
        const bool ok = i - 1 < m_alsoServers.count() ? m_alsoServers.at(i - 1)->listen(addresses.at(i), port)
                                                      : listenAlso(addresses.at(i), port);
        if (!ok)
        {
            close();
            return false;
        }
    }
    return true;
}

QHostAddress QHttpServer::listenAddress() const
{
    return m_tcpServer != nullptr && m_tcpServer->isListening() ? m_tcpServer->serverAddress() : QHostAddress();
}

quint16 QHttpServer::listenPort() const
{
    return m_tcpServer != nullptr && m_tcpServer->isListening() ? m_tcpServer->serverPort() : 0;
}

QList<quint64> QHttpServer::dropConnectionsNotOn(const QList<QHostAddress> &addresses)
{
    QList<QHttpSocketConnection *> out;
    for (const QPointer<QHttpSocketConnection> &p : std::as_const(m_connections))
    {
        QHttpSocketConnection *conn = p.data();
        if (conn == nullptr)
            continue;
        const QHostAddress local = conn->localAddress();
        if (local.isNull() || local.isLoopback() || conn->isDropped())
            continue;
        // From outside the networks it serves (in through another interface): goes too.
        if (!peerAllowed(conn->peerAddress(), peerNetworks()))
        {
            out << conn;
            continue;
        }
        bool kept = false;
        for (const QHostAddress &a : addresses)
            kept = kept || a.isEqual(local, QHostAddress::ConvertV4MappedToIPv4);
        if (!kept)
            out << conn;
    }
    QList<quint64> ids;
    for (QHttpSocketConnection *conn : std::as_const(out))
    {
        /* Let go of first, here and now: a spotter's hold or arm is released
           before the close handshake, and nothing the page sends from here on
           is read (QHttpSocketConnection::isDropped()). */
        if (conn->isWebSocket() && m_gone)
            m_gone(conn->id());
        ids << conn->id();
        conn->drop();
    }
    return ids;
}

void QHttpServer::setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks)
{
    const QMutexLocker lock(&m_filterLock);
    m_peerNetworks = networks;
}

void QHttpServer::setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks,
                                  const QList<QPair<QHostAddress, int>> &phoneOnly,
                                  const QList<QPair<QHostAddress, int>> &exempt)
{
    const QMutexLocker lock(&m_filterLock);
    m_phoneOnly = phoneOnly;
    m_phoneOnlyExempt = exempt;
    m_peerNetworks = networks;
}

QList<QPair<QHostAddress, int>> QHttpServer::peerNetworks() const
{
    const QMutexLocker lock(&m_filterLock);
    return m_peerNetworks;
}

QList<QPair<QHostAddress, int>> QHttpServer::phoneOnlyNetworks() const
{
    const QMutexLocker lock(&m_filterLock);
    return m_phoneOnly;
}

bool QHttpServer::phoneOnlyPeer(const QHostAddress &peer) const
{
    const QMutexLocker lock(&m_filterLock);
    return phoneOnlyPeer(peer, m_phoneOnly, m_phoneOnlyExempt);
}

bool QHttpServer::phonePageText(const QString &text)
{
    return text.startsWith(QLatin1String("QLC+SPOT|")) || text.startsWith(QLatin1String("QLC+CREW|"));
}

bool QHttpServer::phoneOnlyPeer(const QHostAddress &peer, const QList<QPair<QHostAddress, int>> &phoneOnly,
                                const QList<QPair<QHostAddress, int>> &exempt)
{
    if (phoneOnly.isEmpty())
        return false;
    bool ok = false;
    const quint32 v4 = peer.toIPv4Address(&ok);
    if (!ok)
        return !peer.isLoopback();
    const QHostAddress ip(v4);
    if (ip.isLoopback())
        return false;
    for (const QPair<QHostAddress, int> &net : exempt)
        if (net.second >= 0 && ip.isInSubnet(net))
            return false;
    for (const QPair<QHostAddress, int> &net : phoneOnly)
        if (net.second >= 0 && ip.isInSubnet(net))
            return true;
    return false;
}

bool QHttpServer::peerAllowed(const QHostAddress &peer, const QList<QPair<QHostAddress, int>> &networks)
{
    if (networks.isEmpty())
        return true;
    bool ok = false;
    const quint32 v4 = peer.toIPv4Address(&ok);
    const QHostAddress ip = ok ? QHostAddress(v4) : peer;
    if (ip.isLoopback())
        return true;
    for (const QPair<QHostAddress, int> &net : networks)
        if (net.second >= 0 && ip.isInSubnet(net))
            return true;
    return false;
}

void QHttpServer::close()
{
    if (m_tcpServer)
        m_tcpServer->close();
    for (QTcpServer *s : m_alsoServers)
        s->close();
}

void QHttpServer::adopt(QHttpSocketConnection *conn)
{
    m_connections.insert(conn->id(), conn);
    const quint64 id = conn->id();
    connect(conn, &QObject::destroyed, this, [this, id]() { m_connections.remove(id); });
    connect(conn, &QHttpSocketConnection::requestReady, this, &QHttpServer::newRequest);
}

bool QHttpServer::makeRoomFor(const QHostAddress &peer)
{
    int all = 0;
    int same = 0;
    QHttpSocketConnection *oldest = nullptr;
    for (const QPointer<QHttpSocketConnection> &p : std::as_const(m_connections))
    {
        QHttpSocketConnection *c = p.data();
        if (c == nullptr || c->isDropped())
            continue;
        ++all;
        if (c->peerAddress().isEqual(peer))
            ++same;
        if (!c->isWebSocket() && (oldest == nullptr || c->id() < oldest->id()))
            oldest = c;
    }
    if (same >= kMaxConnectionsOnePeer && !peer.isLoopback())
        return false;
    if (all < kMaxConnections)
        return true;
    if (oldest == nullptr)
        return false;
    oldest->drop();
    return true;
}

QHttpSocketConnection *QHttpServer::find(quint64 connection) const
{
    return m_connections.value(connection).data();
}

int QHttpServer::connectionCount() const
{
    int n = 0;
    for (const QPointer<QHttpSocketConnection> &p : m_connections)
        n += p.isNull() ? 0 : 1;
    return n;
}

void QHttpServer::deliver(quint64 connection, const QByteArray &bytes, bool last)
{
    if (QHttpSocketConnection *conn = find(connection))
        conn->deliver(bytes, last);
}

void QHttpServer::upgrade(quint64 connection)
{
    /* No upgrade waits on that connection (it closed first, or never
       asked for one): the page the answering side made for it is gone. */
    QHttpSocketConnection *conn = find(connection);
    if (conn != nullptr && conn->enableWebSocket())
        return;
    // A plain request for the WebSocket path: answered, not left hanging.
    if (conn != nullptr && !conn->isWebSocket() && !conn->isDropped())
        conn->deliver(QByteArrayLiteral("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n"
                                        "Connection: close\r\n\r\n"), true);
    Q_EMIT webSocketConnectionClose(connection);
}

void QHttpServer::webSocketWrite(quint64 connection, const QString &message)
{
    if (QHttpSocketConnection *conn = find(connection))
        conn->webSocketWrite(message);
}

void QHttpServer::drop(quint64 connection, const QString &why)
{
    QHttpSocketConnection *conn = find(connection);
    if (conn == nullptr || conn->isDropped())
        return;
    if (!why.isEmpty())
        qWarning().noquote() << "Web access: the page at" << conn->peerAddress().toString() << why;
    if (conn->isWebSocket() && m_gone)
        m_gone(connection);
    conn->drop();
}

void QHttpServer::webSocketText(QHttpSocketConnection *conn, const QString &text)
{
    int fast = 0;
    QString reply;
    /* A page from the crew network (phone-only) reaches the fast path with its phone page's own
       commands alone, as the answering thread allows it (WebAccess::slotHandleWebSocketRequest()):
       checked here first, so nothing else of it is ever acted on on this thread. */
    const bool allowed = phonePageText(text) || !phoneOnlyPeer(conn->peerAddress());
    if (m_fast && allowed)
        fast = m_fast(conn->id(), text, &reply);
    if (!reply.isEmpty())
        conn->webSocketWrite(reply);
    Q_EMIT webSocketDataReady(conn->id(), text, fast);
}

void QHttpServer::webSocketClosed(QHttpSocketConnection *conn)
{
    // What the phone held, let go before anything else hears of it.
    if (m_gone)
        m_gone(conn->id());
    Q_EMIT webSocketConnectionClose(conn->id());
}

CustomTcpServer::CustomTcpServer(QHttpServer *owner)
    : QTcpServer(owner)
    , m_owner(owner)
{
}

void CustomTcpServer::incomingConnection(qintptr handle)
{
    QTcpSocket *socket = new QTcpSocket(this);
    socket->setSocketDescriptor(handle);

    // Only from the networks it serves (QHttpServer::setPeerNetworks()).
    if (!QHttpServer::peerAllowed(socket->peerAddress(), m_owner->peerNetworks()))
    {
        // Logged once a peer: a host on another network cannot flood the log.
        static QSet<QString> said;
        const QString peer = socket->peerAddress().toString();
        if (said.size() < 256 && !said.contains(peer))
        {
            said.insert(peer);
            qInfo().noquote() << "Web access: a page from" << peer << "refused (not the show network)";
        }
        socket->abort();
        socket->deleteLater();
        return;
    }

    if (!m_owner->makeRoomFor(socket->peerAddress()))
    {
        socket->abort();
        socket->deleteLater();
        return;
    }

    QHttpSocketConnection *connection = new QHttpSocketConnection(socket, m_owner);
    m_owner->adopt(connection);
}

/*****************************************************************************
 * The server's own thread (qlcconsole)
 *****************************************************************************/

QHttpServerThread::QHttpServerThread(QObject *parent)
    : QThread(parent)
{
    setObjectName(QStringLiteral("web access"));
}

QHttpServerThread::~QHttpServerThread()
{
    stopServer();
}

void QHttpServerThread::startServer()
{
    if (m_running)
        return;
    m_running = true;
    start();
    m_ready.acquire();
#if !defined(Q_OS_MACOS)
    /* Elsewhere the nearest thing Qt has: Windows honours it; Linux's
       ordinary scheduling has one level only, so it is the thread as ever. */
    setPriority(QThread::HighestPriority);
    m_elevated.store(true, std::memory_order_release);
#endif
}

void QHttpServerThread::stopServer()
{
    if (!m_running)
        return;
    m_running = false;
    quit();
    wait();
}

void QHttpServerThread::run()
{
#if defined(Q_OS_MACOS)
    // A page's heartbeat is time-critical: user-interactive, as the GUI's own.
    const int rc = pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    qos_class_t now = QOS_CLASS_UNSPECIFIED;
    int relative = 0;
    pthread_get_qos_class_np(pthread_self(), &now, &relative);
    m_elevated.store(rc == 0 && now == QOS_CLASS_USER_INTERACTIVE, std::memory_order_release);
    if (rc != 0)
        qWarning() << "Web access: the user-interactive service level was refused:" << rc;
#endif
    {
        QHttpServer server;
        m_server.store(&server, std::memory_order_release);
        m_ready.release();
        exec();
        /* Destroyed here, on its own thread: every socket, connection and
           WebSocket with it. Deferred deletes still waiting are run first. */
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        m_server.store(nullptr, std::memory_order_release);
    }
}

void QHttpServerThread::runOnServer(const std::function<void(QHttpServer *)> &fn)
{
    QHttpServer *s = m_server.load(std::memory_order_acquire);
    if (s == nullptr)
        return;
    if (QThread::currentThread() == this)
    {
        fn(s);
        return;
    }
    QMetaObject::invokeMethod(s, [s, &fn]() { fn(s); }, Qt::BlockingQueuedConnection);
}
