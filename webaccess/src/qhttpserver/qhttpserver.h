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

#ifndef Q_HTTP_SERVER
#define Q_HTTP_SERVER

#define QHTTPSERVER_VERSION_MAJOR 0
#define QHTTPSERVER_VERSION_MINOR 1
#define QHTTPSERVER_VERSION_PATCH 0

//#include "qhttpserverapi.h"
#include "qhttpserverfwd.h"

#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QHostAddress>
#include <QMutex>

/// Maps status codes to string reason phrases
extern QHash<int, QString> STATUS_CODES;

class CustomTcpServer final : public QTcpServer
{
    Q_OBJECT

public:
    CustomTcpServer(QObject *parent);

    /** The connections it accepted that are still open. */
    QList<QHttpConnection *> connections() const;

protected:
    void incomingConnection(qintptr handle) override;

private:
    QList<QPointer<QHttpConnection>> m_connections;

Q_SIGNALS:
    void newRequest(QHttpRequest *request, QHttpResponse *response);
    void webSocketDataReady(QHttpConnection *conn, QString data);
    void webSocketConnectionClose(QHttpConnection *conn);
};

/// The QHttpServer class forms the basis of the %QHttpServer
/// project. It is a fast, non-blocking HTTP server.
/** These are the steps to create a server, handle and respond to requests:
    <ol>
        <li>Create an instance of QHttpServer.</li>
        <li>Connect a slot to the newRequest() signal.</li>
        <li>Create a QCoreApplication to drive the server event loop.</li>
        <li>Respond to clients by writing out to the QHttpResponse object.</li>
    </ol>

    <b>Here is a simple sample application on how to use this library</b>

    helloworld.cpp
    @include helloworld/helloworld.cpp

    helloworld.h
    @include helloworld/helloworld.h */
class QHttpServer final : public QObject
{
    Q_OBJECT

public:
    /// Construct a new HTTP Server.
    /** @param parent Parent QObject for the server. */
    QHttpServer(QObject *parent = 0);

    virtual ~QHttpServer();

    /// Start the server by bounding to the given @c address and @c port.
    /** @note This function returns immediately, it does not block.
        @param address Address on which to listen to. Default is to listen on
        all interfaces which means the server can be accessed from anywhere.
        @param port Port number on which the server should run.
        @return True if the server was started successfully, false otherwise.
        @sa listen(quint16) */
    bool listen(const QHostAddress &address = QHostAddress::Any, quint16 port = 80);

    /// Starts the server on @c port listening on all interfaces.
    /** @param port Port number on which the server should run.
        @return True if the server was started successfully, false otherwise.
        @sa listen(const QHostAddress&, quint16) */
    bool listen(quint16 port);

    /// Listen on a second address too (after listen(), on the same port):
    /// the show network's address and this computer's 127.0.0.1.
    bool listenAlso(const QHostAddress &address, quint16 port);

    /// Listen on @p addresses instead (the first in place of listen()'s,
    /// the rest as listenAlso()), on @p port, without closing a connection
    /// already open: the show network came or went (WebAccessController).
    /// False when the first could not be had: then it listens nowhere.
    bool relisten(const QList<QHostAddress> &addresses, quint16 port);

    /// The open connections (pages, WebSockets) that did not arrive on one
    /// of @p addresses or on loopback and are not dropped already.
    QList<QHttpConnection *> connectionsNotOn(const QList<QHostAddress> &addresses) const;

    /// Pages only from these networks (and this computer): a connection from
    /// any other address is closed as it comes in, whatever address of this
    /// computer it reached (macOS and Linux take a packet for one interface's
    /// address on another, so where it listens alone does not keep the house
    /// network out). Empty: from anywhere.
    void setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks);
    /// The same, with who gets the phone pages only (the crew network,
    /// WebAccess): a peer in @p phoneOnly and not in @p exempt (the show
    /// networks, this computer's own addresses). One call under one lock,
    /// the phone-only rule first, so no page is served between the two.
    /// (qlcconsole crew network; the threading itself is the phone-thread
    /// branch's.)
    void setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks,
                         const QList<QPair<QHostAddress, int>> &phoneOnly,
                         const QList<QPair<QHostAddress, int>> &exempt);
    QList<QPair<QHostAddress, int>> peerNetworks() const;
    QList<QPair<QHostAddress, int>> phoneOnlyNetworks() const;
    /// Whether a page from @p peer gets the phone pages only: in a phone-only
    /// network and not exempt; never loopback. A native IPv6 peer while a
    /// phone-only network is set: yes (it cannot be placed, so it fails closed).
    bool phoneOnlyPeer(const QHostAddress &peer) const;
    /// Whether a page from @p peer may be served under @p networks (loopback always).
    static bool peerAllowed(const QHostAddress &peer, const QList<QPair<QHostAddress, int>> &networks);

    /// Stop the server and listening for new connections.
    void close();
Q_SIGNALS:
    /// Emitted when a client makes a new request to the server.
    /** The slot should use the given @c request and @c response
        objects to communicate with the client.
        @param request New incoming request.
        @param response Response object to the request. */
    void newRequest(QHttpRequest *request, QHttpResponse *response);

    void webSocketDataReady(QHttpConnection *conn, QString data);
    void webSocketConnectionClose(QHttpConnection *conn);

private:
    QTcpServer *m_tcpServer;
    QList<QTcpServer *> m_alsoServers;
    QList<QPair<QHostAddress, int>> m_peerNetworks;
    QList<QPair<QHostAddress, int>> m_phoneOnly;
    QList<QPair<QHostAddress, int>> m_phoneOnlyExempt;
    mutable QMutex m_filterLock;
};

#endif
