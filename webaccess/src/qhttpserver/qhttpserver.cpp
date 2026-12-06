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

#include "qhttpconnection.h"

QHash<int, QString> STATUS_CODES;

QHttpServer::QHttpServer(QObject *parent) : QObject(parent), m_tcpServer(0)
{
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
}

bool QHttpServer::listen(const QHostAddress &address, quint16 port)
{
    Q_ASSERT(!m_tcpServer);
    m_tcpServer = new CustomTcpServer(this);

    connect(m_tcpServer, SIGNAL(newRequest(QHttpRequest *, QHttpResponse *)), this,
            SIGNAL(newRequest(QHttpRequest *, QHttpResponse *)));
    connect(m_tcpServer, SIGNAL(webSocketDataReady(QHttpConnection*,QString)),
            this, SIGNAL(webSocketDataReady(QHttpConnection*,QString)));
    connect(m_tcpServer, SIGNAL(webSocketConnectionClose(QHttpConnection*)),
            this, SIGNAL(webSocketConnectionClose(QHttpConnection*)));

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
    connect(also, SIGNAL(newRequest(QHttpRequest *, QHttpResponse *)), this,
            SIGNAL(newRequest(QHttpRequest *, QHttpResponse *)));
    connect(also, SIGNAL(webSocketDataReady(QHttpConnection*,QString)),
            this, SIGNAL(webSocketDataReady(QHttpConnection*,QString)));
    connect(also, SIGNAL(webSocketConnectionClose(QHttpConnection*)),
            this, SIGNAL(webSocketConnectionClose(QHttpConnection*)));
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
       accepted (its children) stay open. The same objects listen again. */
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

QList<QHttpConnection *> QHttpServer::connectionsNotOn(const QList<QHostAddress> &addresses) const
{
    QList<const CustomTcpServer *> servers;
    if (const CustomTcpServer *first = qobject_cast<const CustomTcpServer *>(m_tcpServer))
        servers << first;
    for (const QTcpServer *s : std::as_const(m_alsoServers))
        if (const CustomTcpServer *c = qobject_cast<const CustomTcpServer *>(s))
            servers << c;
    QList<QHttpConnection *> out;
    for (const CustomTcpServer *s : std::as_const(servers))
        for (QHttpConnection *conn : s->connections())
        {
            const QHostAddress local = conn->localAddress();
            if (local.isNull() || local.isLoopback() || conn->isDropped())
                continue;
            // From outside the networks it serves (in through another interface): goes too.
            if (!peerAllowed(conn->peerAddress(), m_peerNetworks))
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
    return out;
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
    if (m_phoneOnly.isEmpty())
        return false;
    bool ok = false;
    const quint32 v4 = peer.toIPv4Address(&ok);
    if (!ok)
        return !peer.isLoopback();
    const QHostAddress ip(v4);
    if (ip.isLoopback())
        return false;
    for (const QPair<QHostAddress, int> &net : m_phoneOnlyExempt)
        if (net.second >= 0 && ip.isInSubnet(net))
            return false;
    for (const QPair<QHostAddress, int> &net : m_phoneOnly)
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

CustomTcpServer::CustomTcpServer(QObject *parent)
    : QTcpServer(parent)
{
}

QList<QHttpConnection *> CustomTcpServer::connections() const
{
    QList<QHttpConnection *> out;
    for (const QPointer<QHttpConnection> &c : m_connections)
        if (!c.isNull())
            out << c.data();
    return out;
}

void CustomTcpServer::incomingConnection(qintptr handle)
{
    QTcpSocket *socket = new QTcpSocket(this);
    socket->setSocketDescriptor(handle);

    // Only from the networks it serves (QHttpServer::setPeerNetworks()).
    const QHttpServer *owner = qobject_cast<const QHttpServer *>(parent());
    if (owner != nullptr && !QHttpServer::peerAllowed(socket->peerAddress(), owner->peerNetworks()))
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

    QHttpConnection *connection = new QHttpConnection(socket);
    m_connections.removeAll(QPointer<QHttpConnection>());
    m_connections << connection;
    connect(connection, SIGNAL(newRequest(QHttpRequest*, QHttpResponse*)),
            this, SIGNAL(newRequest(QHttpRequest*, QHttpResponse*)));
    connect(connection, SIGNAL(webSocketDataReady(QHttpConnection*,QString)),
            this, SIGNAL(webSocketDataReady(QHttpConnection*,QString)));
    connect(connection, SIGNAL(webSocketConnectionClose(QHttpConnection*)),
            this, SIGNAL(webSocketConnectionClose(QHttpConnection*)));
}
