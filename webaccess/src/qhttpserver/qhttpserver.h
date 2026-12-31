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
#include "qhttprequest.h"

#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QHostAddress>
#include <QMutex>
#include <QSemaphore>
#include <QThread>

#include <atomic>
#include <functional>
#include <memory>
#include <type_traits>

/// Maps status codes to string reason phrases
extern QHash<int, QString> STATUS_CODES;

class CustomTcpServer final : public QTcpServer
{
    Q_OBJECT

public:
    CustomTcpServer(QHttpServer *owner);

protected:
    void incomingConnection(qintptr handle) override;

private:
    QHttpServer *m_owner;
};

/// How the thread that answers the pages reaches the server's own thread
/// (qlcconsole: the server runs on a thread of its own, QHttpServerThread).
/// Anything posted after the server is gone is dropped: the answering side
/// never holds a pointer into the server's thread.
class QHttpLink
{
public:
    /// Run @p fn on the server's thread, later, with the server; nothing
    /// when it is gone. Any thread.
    void post(std::function<void(QHttpServer *)> fn);

private:
    friend class QHttpServer;
    QMutex m_mutex;
    QHttpServer *m_server = nullptr;
};

/// The QHttpServer class forms the basis of the %QHttpServer
/// project. It is a fast, non-blocking HTTP server.
/** qlcconsole: it lives on its own thread (QHttpServerThread), and every
    one of its methods is that thread's. Its sockets and connections never
    leave it: what it hears goes out by signals with a connection id
    (newRequest(), webSocketDataReady(), webSocketConnectionClose()), sent on
    this thread, and what is answered comes back through link() by that id
    (QHttpResponse, QHttpConnection). The phones' fast path
    (setFastHandler()) is the one thing answered on this thread itself. */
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

    /// Where the first listener listens, and on which port (null and 0: nowhere)
    QHostAddress listenAddress() const;
    quint16 listenPort() const;

    /// The open connections (pages, WebSockets) that did not arrive on one
    /// of @p addresses or on loopback and are not dropped already, dropped
    /// now: nothing they send is read from here on, and a phone's hold or
    /// arm is let go at once (the gone handler). Their ids.
    QList<quint64> dropConnectionsNotOn(const QList<QHostAddress> &addresses);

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
    /// Locked: the network thread (the fast path) and a caller elsewhere both read it.
    bool phoneOnlyPeer(const QHostAddress &peer) const;
    /// The rule itself, under the given lists (WebAccessBase keeps its own copy).
    static bool phoneOnlyPeer(const QHostAddress &peer, const QList<QPair<QHostAddress, int>> &phoneOnly,
                              const QList<QPair<QHostAddress, int>> &exempt);
    /// What a phone-only peer's WebSocket may send: the spotter's and crew
    /// page's own commands (QLC+SPOT|, QLC+CREW|), nothing else -- checked on
    /// this thread before the fast path, and again where it is answered.
    static bool phonePageText(const QString &text);
    /// Whether a page from @p peer may be served under @p networks (loopback always).
    static bool peerAllowed(const QHostAddress &peer, const QList<QPair<QHostAddress, int>> &networks);

    /// Stop the server and listening for new connections.
    void close();

    /// What the answering thread uses to reach this server
    std::shared_ptr<QHttpLink> link() const { return m_link; }
    /// The thread the requests are answered on (their QHttpRequest moves there)
    void setAnswerThread(QThread *thread) { m_answerThread = thread; }

    /// The phones' fast path, on this thread (qlcconsole): each WebSocket
    /// text first, with its connection's id; what it returns goes out with
    /// webSocketDataReady(), and a reply it fills in is sent at once.
    using FastHandler = std::function<int(quint64 connection, const QString &text, QString *reply)>;
    void setFastHandler(FastHandler handler) { m_fast = std::move(handler); }
    /// A WebSocket gone (closed, lost, dropped, or the server going): on
    /// this thread, before anything is queued.
    void setGoneHandler(std::function<void(quint64 connection)> handler) { m_gone = std::move(handler); }

    /// From the answering thread (by link()), by connection id: a response's
    /// bytes (@p last: closed after them), a WebSocket accepted, a message
    /// to a page, a page dropped (@p why goes to the log). Nothing for a
    /// connection that is gone.
    void deliver(quint64 connection, const QByteArray &bytes, bool last);
    void upgrade(quint64 connection);
    void webSocketWrite(quint64 connection, const QString &message);
    void drop(quint64 connection, const QString &why = QString());

    /// How many connections are open (tests)
    int connectionCount() const;

    /// The most open at once: far more than a show's phones and boards need
    static constexpr int kMaxConnections = 128;
    /// ...and from one address other than this computer's own
    static constexpr int kMaxConnectionsOnePeer = 64;
    /// How long a page that sends (or takes) next to nothing is waited for
    static constexpr int kStallMs = 20000;
    /// The same, for the connections from now on (tests)
    void setStallMs(int ms) { m_stallMs = ms; }

Q_SIGNALS:
    /// A request, complete (its body too): answer it with a QHttpResponse on
    /// the answering thread, which owns @p request now.
    void newRequest(QHttpRequest *request, quint64 connection, bool keepAlive);
    void webSocketDataReady(quint64 connection, QString data, int fast);
    void webSocketConnectionClose(quint64 connection);

private:
    friend class CustomTcpServer;
    friend class QHttpSocketConnection;
    void adopt(QHttpSocketConnection *conn);
    /** Room for one more connection from @a peer. Full, the oldest that is
     *  no open page (no WebSocket) is hung up on to make it. */
    bool makeRoomFor(const QHostAddress &peer);
    QHttpSocketConnection *find(quint64 connection) const;
    void webSocketText(QHttpSocketConnection *conn, const QString &text);
    void webSocketClosed(QHttpSocketConnection *conn);

private:
    QTcpServer *m_tcpServer;
    QList<QTcpServer *> m_alsoServers;
    QList<QPair<QHostAddress, int>> m_peerNetworks;
    QList<QPair<QHostAddress, int>> m_phoneOnly;
    QList<QPair<QHostAddress, int>> m_phoneOnlyExempt;
    mutable QMutex m_filterLock;
    QHash<quint64, QPointer<QHttpSocketConnection>> m_connections;
    std::shared_ptr<QHttpLink> m_link;
    QThread *m_answerThread = nullptr;
    FastHandler m_fast;
    std::function<void(quint64)> m_gone;
    int m_stallMs = kStallMs;
    quint64 m_bodiesArriving = 0;   ///< bytes of the requests still being read
};

/// The thread web access listens and talks on (qlcconsole): the highest
/// service level the system gives a thread that is not the output's
/// (user-interactive on macOS), so a page's heartbeat is heard however busy
/// the main thread is. Its server is made, run and destroyed on it.
class QHttpServerThread final : public QThread
{
    Q_OBJECT

public:
    explicit QHttpServerThread(QObject *parent = nullptr);
    /// Stopped and joined
    ~QHttpServerThread() override;

    /// Started, its server made; returns once it is
    void startServer();
    /// The event loop ended, the server (and every connection) destroyed
    /// on its thread, the thread joined. Safe to call twice.
    void stopServer();

    /// The server (its thread's), or nullptr when not running
    QHttpServer *server() const { return m_server.load(std::memory_order_acquire); }

    /// Run @p fn with the server on its thread and wait for it (the caller
    /// is never that thread; it never waits for the caller's)
    template <typename F> auto call(F fn) -> decltype(fn(static_cast<QHttpServer *>(nullptr)))
    {
        using R = decltype(fn(static_cast<QHttpServer *>(nullptr)));
        if constexpr (std::is_void_v<R>)
        {
            runOnServer([&](QHttpServer *s) { fn(s); });
        }
        else
        {
            R result {};
            runOnServer([&](QHttpServer *s) { result = fn(s); });
            return result;
        }
    }

    /// Whether the system took the raised service level (tests, the log)
    bool elevated() const { return m_elevated.load(std::memory_order_acquire); }

protected:
    void run() override;

private:
    void runOnServer(const std::function<void(QHttpServer *)> &fn);

private:
    std::atomic<QHttpServer *> m_server { nullptr };
    QSemaphore m_ready;
    std::atomic<bool> m_elevated { false };
    bool m_running = false;
};

#endif
