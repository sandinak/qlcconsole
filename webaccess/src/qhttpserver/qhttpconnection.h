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

#ifndef Q_HTTP_CONNECTION
#define Q_HTTP_CONNECTION

//#include "qhttpserverapi.h"
#include "qhttpserverfwd.h"
#include "qhttprequest.h"
#include "qhttpresponse.h"

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QHostAddress>
#include <QTcpSocket>

#include <memory>

/// @cond nodoc

class QTimer;
class QWebSocket;
class QWebSocketServer;

/// One connection's socket, HTTP parser and WebSocket, on the server's own
/// thread (qlcconsole: QHttpServerThread). Nothing outside that thread
/// holds a pointer to it: the thread that answers knows it by id().
class QHttpSocketConnection final : public QObject
{
    Q_OBJECT

public:
    QHttpSocketConnection(QTcpSocket *socket, QHttpServer *server, QObject *parent = 0);
    virtual ~QHttpSocketConnection();

    /// Never the same twice in a run of the program (0 is no connection)
    quint64 id() const { return m_id; }

    void write(const QByteArray &data);
    void flush();
    /// A response, whole: written, and closed after it when @p last (or when
    /// it refused a WebSocket it was asked for)
    void deliver(const QByteArray &bytes, bool last);

    /// The address of this computer it arrived on (the WebSocket's, once
    /// upgraded); null once closed.
    QHostAddress localAddress() const;
    /// The address of the other end; null once closed.
    QHostAddress peerAddress() const;
    /// Close it from this end: a WebSocket says why (going away), then is
    /// cut a moment later if the other end never answers. From then on
    /// nothing it sends is read (isDropped()).
    void drop();
    bool isDropped() const { return m_dropped; }
    bool isWebSocket() const { return m_isWebSocket; }

Q_SIGNALS:
    /// A request, whole (body included), its connection's id; whoever
    /// answers owns @p request
    void requestReady(QHttpRequest *request, quint64 connection, bool keepAlive);

private Q_SLOTS:
    void parseRequest();
    void slotStalled();
    void socketDisconnected();
    void invalidateRequest();

private:
    static int MessageBegin(http_parser *parser);
    static int Url(http_parser *parser, const char *at, size_t length);
    static int HeaderField(http_parser *parser, const char *at, size_t length);
    static int HeaderValue(http_parser *parser, const char *at, size_t length);
    static int HeadersComplete(http_parser *parser);
    static int Body(http_parser *parser, const char *at, size_t length);
    static int MessageComplete(http_parser *parser);

private:
    const quint64 m_id;
    QHttpServer *m_server;
    /* The server owns the socket too (its parent): when the server goes
       first, this must not delete it again. */
    QPointer<QTcpSocket> m_socket;
    http_parser *m_parser;
    http_parser_settings *m_parserSettings;

    // Since there can only be one request at any time even with pipelining.
    QHttpRequest *m_request;

    QByteArray m_currentUrl;
    // The ones we are reading in from the parser
    HeaderHash m_currentHeaders;
    QString m_currentHeaderField;
    QString m_currentHeaderValue;
    bool m_keepAlive = true;

    /** A page has QHttpServer::kStallMs to ask, and as long again to take its
     *  answer or ask something else; what moves meanwhile buys it more time
     *  (slotStalled()). Not for a WebSocket. */
    void waitForPage();
    QTimer *m_stallTimer = nullptr;
    qint64 m_moved = 0;             ///< body and answer bytes since the last look
    int m_unanswered = 0;           ///< requests handed on, their answers not here yet
    /** Refused, and told so: what it still sends is read and dropped, then
     *  this end closes (slotStalled()). Closed on while it sends, it may
     *  never see the answer, only a broken connection. */
    bool m_refused = false;
    int hearOutMs() const;          ///< how long a look is
    bool m_heardMore = false;       ///< it sent more since the last look
    int m_looksLeft = 0;            ///< and is cut off after this many
    /** The body of the request being read: what it may hold, what it holds */
    quint64 m_bodyLimit = 0;
    quint64 m_bodyHeld = 0;
    /** The body is here, or never will be: off the server's count */
    void bodyArrived();

    /*************************************************************************
     * WebSocket methods
     *************************************************************************/
public:
    /// The upgrade asked for is accepted (the answering thread said so):
    /// the request's bytes, kept unread, go to the WebSocket handshake.
    /// False: no upgrade waits here (none asked, or it was cut).
    bool enableWebSocket();
    /// The most that waits for a page that takes nothing (bytes)
    static const qint64 kMostUnsent = 8 * 1024 * 1024;
    /// The server goes first (its destructor): nothing is told it from here.
    void forgetServer() { m_server = nullptr; }
    void webSocketWrite(const QString &message);

private Q_SLOTS:
    void slotWebSocketNewConnection();
    void slotWebSocketDisconnected();
    void slotWebSocketTextMessage(const QString &message);
    void slotWebSocketPollTimeout();

private:
    /// The server hears once that this page's WebSocket is gone (closed,
    /// or its handshake never finished), then this goes.
    void tellClosed();

    QWebSocketServer *m_websocketServer;
    /** The request was refused for its size (413, not 400) */
    bool m_tooLarge = false;
    /** A WebSocket was asked for: its request's bytes are kept unread (no
     *  transaction committed) until the answer comes, and nothing more is
     *  read meanwhile */
    bool m_awaitingUpgrade = false;
    QWebSocket *m_webSocket;
    bool m_isWebSocket;
    QTimer *m_pollTimer;
    bool m_dropped = false;
    bool m_closeTold = false;
};

/// A page's WebSocket as the thread that answers it sees it (qlcconsole):
/// its id, where it came from, and what is sent to it -- posted to the
/// server's thread, which writes it if the page is still there. Lives and
/// dies on the answering thread; the socket is never touched from here.
class QHttpConnection final : public QObject
{
    Q_OBJECT

public:
    QHttpConnection(std::shared_ptr<QHttpLink> link, quint64 id, const QHostAddress &local,
                    const QHostAddress &peer, QObject *parent = nullptr);

    quint64 id() const { return m_id; }
    void webSocketWrite(const QString &message);
    /// Where it arrived and from where, as it was accepted
    QHostAddress localAddress() const { return m_local; }
    QHostAddress peerAddress() const { return m_peer; }
    /// Close it from this end (see QHttpSocketConnection::drop())
    void drop();
    bool isDropped() const { return m_dropped; }
    /// Dropped by the server already: nothing more from it counts
    void markDropped() { m_dropped = true; }

private:
    std::shared_ptr<QHttpLink> m_link;
    const quint64 m_id;
    QHostAddress m_local;
    QHostAddress m_peer;
    bool m_dropped = false;

public:
    void *userData;
};

/// @endcond

#endif
