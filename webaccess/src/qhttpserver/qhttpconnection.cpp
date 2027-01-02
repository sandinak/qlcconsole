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

#include "qhttpconnection.h"

#include <QWebSocketServer>
#include <QWebSocket>
#include <QTcpSocket>
#include <QHostAddress>
#include <QTimer>
#include <QDebug>

#include <atomic>
#include <climits>

#include "http_parser.h"
#include "qhttprequest.h"
#include "qhttpresponse.h"
#include "qhttpserver.h"

/// @cond nodoc

/* The most a request body may hold: a show or a fixture definition. A
   larger Content-Length is refused before a byte of it is kept (one
   client must not fill the memory of the computer running the show). */
static const quint64 kMaxRequestBody = 64ull * 1024 * 1024;
/* ...and any other request's: a form's few fields. */
static const quint64 kMaxFormBody = 64ull * 1024;
/* The bodies still arriving, every page's together */
static const quint64 kMaxBodiesArriving = 2 * kMaxRequestBody;
/* One message of a page, and one frame of it: its commands are short, the
   longest a note typed on a phone. */
static const quint64 kMaxWebSocketText = 64ull * 1024;
/* What must have moved since the last look (slotStalled()) for a page to be
   waited for longer */
static const qint64 kLeastMoved = 16 * 1024;
/* A refused request's sender is heard out, a look at a time, until it has been
   quiet for one: this long each (ms), this many at most */
static const int kHearOutMs = 2000;
static const int kMostHearOuts = 15;
/* Requests of one page not answered yet: a browser waits for each */
static const int kMaxUnanswered = 8;

/* Connection ids: never reused in a run, so a late word for a page that is
   gone can never reach another (a phone's hold is keyed by it). */
static quint64 nextConnectionId()
{
    static std::atomic<quint64> next { 1 };
    return next.fetch_add(1, std::memory_order_relaxed);
}

QHttpSocketConnection::QHttpSocketConnection(QTcpSocket *socket, QHttpServer *server, QObject *parent)
    : QObject(parent),
      m_id(nextConnectionId()),
      m_server(server),
      m_socket(socket),
      m_parser(0),
      m_parserSettings(0),
      m_request(0),
      m_websocketServer(nullptr),
      m_webSocket(nullptr),
      m_isWebSocket(false),
      m_pollTimer(NULL)
{
    m_parser = (http_parser *)malloc(sizeof(http_parser));
    http_parser_init(m_parser, HTTP_REQUEST);

    m_parserSettings = new http_parser_settings();
    m_parserSettings->on_message_begin = MessageBegin;
    m_parserSettings->on_url = Url;
    m_parserSettings->on_header_field = HeaderField;
    m_parserSettings->on_header_value = HeaderValue;
    m_parserSettings->on_headers_complete = HeadersComplete;
    m_parserSettings->on_body = Body;
    m_parserSettings->on_message_complete = MessageComplete;

    m_parser->data = this;

    connect(socket, SIGNAL(readyRead()), this, SLOT(parseRequest()));
    connect(socket, SIGNAL(disconnected()), this, SLOT(socketDisconnected()));
    connect(socket, &QTcpSocket::bytesWritten, this, [this](qint64 n) { m_moved += n; });

    m_stallTimer = new QTimer(this);
    m_stallTimer->setSingleShot(true);
    connect(m_stallTimer, &QTimer::timeout, this, &QHttpSocketConnection::slotStalled);
    waitForPage();

    qDebug() << "HTTP connection created!";
}

QHttpSocketConnection::~QHttpSocketConnection()
{
    // Its WebSocket's close, in what follows, is no news to anyone.
    if (m_webSocket != nullptr)
        m_webSocket->disconnect(this);
    if (m_socket != nullptr)
        m_socket->disconnect(this);
    if (m_pollTimer != nullptr)
        m_pollTimer->stop();
    m_stallTimer->stop();

    invalidateRequest();

    /* The WebSocket (its server's child) before the socket it was made
       from, which it may still use as it goes; that socket, if Qt has not
       taken it with the WebSocket, after. */
    if (m_websocketServer != nullptr)
    {
        m_websocketServer->disconnect(this);
        delete m_websocketServer;
        m_websocketServer = nullptr;
        m_webSocket = nullptr;
    }
    delete m_socket;
    m_socket = 0;

    free(m_parser);
    m_parser = 0;

    delete m_parserSettings;
    m_parserSettings = 0;

    qDebug() << "HTTP connection destroyed!";
}

QHostAddress QHttpSocketConnection::localAddress() const
{
    if (m_webSocket != nullptr)
        return m_webSocket->localAddress();
    if (m_socket != nullptr)
        return m_socket->localAddress();
    return QHostAddress();
}

QHostAddress QHttpSocketConnection::peerAddress() const
{
    if (m_webSocket != nullptr)
        return m_webSocket->peerAddress();
    if (m_socket != nullptr)
        return m_socket->peerAddress();
    return QHostAddress();
}

void QHttpSocketConnection::drop()
{
    m_dropped = true;
    if (m_webSocket != nullptr)
    {
        QPointer<QWebSocket> ws(m_webSocket);
        ws->close(QWebSocketProtocol::CloseCodeGoingAway,
                  QStringLiteral("Web access answers on the show network only now"));
        // A phone that left the network never answers the close: cut it.
        QTimer::singleShot(1000, this, [ws]() {
            if (!ws.isNull())
                ws->abort();
        });
        return;
    }
    if (m_socket != nullptr)
        m_socket->disconnectFromHost();
}

void QHttpSocketConnection::socketDisconnected()
{
    deleteLater();
    invalidateRequest();
}

void QHttpSocketConnection::invalidateRequest()
{
    // A request only half read when the page went: nobody will answer it.
    delete m_request;
    m_request = NULL;
    bodyArrived();
}

void QHttpSocketConnection::bodyArrived()
{
    if (m_server != nullptr)
        m_server->m_bodiesArriving -= m_bodyHeld;
    m_bodyHeld = 0;
}

void QHttpSocketConnection::waitForPage()
{
    m_moved = 0;
    m_stallTimer->start(m_server != nullptr ? m_server->m_stallMs : QHttpServer::kStallMs);
}

int QHttpSocketConnection::hearOutMs() const
{
    return m_server != nullptr ? qMin(kHearOutMs, m_server->m_stallMs) : kHearOutMs;
}

void QHttpSocketConnection::slotStalled()
{
    if (!m_socket || m_isWebSocket)
        return;
    if (m_refused)
    {
        if (m_heardMore && --m_looksLeft > 0)
        {
            m_heardMore = false;
            m_stallTimer->start(hearOutMs());
        }
        else if (m_heardMore || m_socket->bytesToWrite() > 0)
            m_socket->abort();
        else
            m_socket->disconnectFromHost();
        return;
    }
    // Slow, but on its way (a big show over a weak network): waited for.
    if (m_moved >= kLeastMoved)
    {
        m_moved = 0;
        m_stallTimer->start();
        return;
    }
    m_socket->abort();
}

void QHttpSocketConnection::parseRequest()
{
    Q_ASSERT(m_parser);
    if (m_dropped || m_awaitingUpgrade)
        return;
    // Hung up on already (refused, or answered for the last time)
    if (m_socket && m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    if (m_refused)
    {
        if (m_socket && m_socket->skip(m_socket->bytesAvailable()) > 0)
            m_heardMore = true;
        return;
    }

    while (m_socket && m_socket->bytesAvailable())
    {
        m_socket->startTransaction();
        QByteArray data = m_socket->readAll();
        http_parser_execute(m_parser, m_parserSettings, data.constData(), data.size());

        if (HTTP_PARSER_ERRNO(m_parser) != HPE_OK)
        {
            // A request it can't (or won't) take: say so, and hang up once
            // it has stopped sending. Never an assert.
            m_socket->commitTransaction();
            invalidateRequest();
            const QByteArray reply = m_tooLarge
                    ? QByteArray("HTTP/1.1 413 Request Entity Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")
                    : QByteArray("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
            m_socket->write(reply);
            m_refused = true;
            m_looksLeft = kMostHearOuts;
            m_stallTimer->start(hearOutMs());
            break;
        }

        if (m_parser->upgrade)
        {
            /* A WebSocket asked for: the bytes stay unread (the transaction
               open) for the handshake, should the answer be yes, and nothing
               more is read until it comes (enableWebSocket(), deliver()). */
            m_awaitingUpgrade = true;
            break;
        }
        m_socket->commitTransaction();
    }
}

void QHttpSocketConnection::write(const QByteArray &data)
{
    if (!m_socket)
        return;
    m_socket->write(data);
}

void QHttpSocketConnection::flush()
{
    if (m_socket)
        m_socket->flush();
}

void QHttpSocketConnection::deliver(const QByteArray &bytes, bool last)
{
    if (!m_socket || m_isWebSocket || m_refused)
        return;
    m_unanswered = qMax(0, m_unanswered - 1);
    waitForPage();
    if (m_awaitingUpgrade)
    {
        // Refused (a 401, a 403): it can't go on as a page either.
        m_socket->commitTransaction();
        last = true;
    }
    if (!bytes.isEmpty())
        m_socket->write(bytes);
    if (last)
        m_socket->disconnectFromHost();
}

/* URL Utilities */
#define HAS_URL_FIELD(info, field) (info.field_set &(1 << (field)))

#define GET_FIELD(data, info, field)                                                               \
    QString::fromLatin1(data + info.field_data[field].off, info.field_data[field].len)

#define CHECK_AND_GET_FIELD(data, info, field)                                                     \
    (HAS_URL_FIELD(info, field) ? GET_FIELD(data, info, field) : QString())

QUrl createUrl(const char *urlData, const http_parser_url &urlInfo)
{
    QUrl url;
    url.setScheme(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_SCHEMA));
    url.setHost(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_HOST));
    // Port is dealt with separately since it is available as an integer.
    url.setPath(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_PATH));
    url.setQuery(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_QUERY));
    url.setFragment(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_FRAGMENT));
    url.setUserInfo(CHECK_AND_GET_FIELD(urlData, urlInfo, UF_USERINFO));

    if (HAS_URL_FIELD(urlInfo, UF_PORT))
        url.setPort(urlInfo.port);

    return url;
}

#undef CHECK_AND_SET_FIELD
#undef GET_FIELD
#undef HAS_URL_FIELD

/********************
 * Static Callbacks *
 *******************/

int QHttpSocketConnection::MessageBegin(http_parser *parser)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    if (theConnection->m_unanswered >= kMaxUnanswered)
        return -1;
    theConnection->waitForPage();
    theConnection->m_currentHeaders.clear();
    theConnection->m_currentUrl.clear();
    theConnection->m_currentUrl.reserve(128);
    theConnection->m_currentHeaderField.clear();
    theConnection->m_currentHeaderValue.clear();

    // Handed on whole at MessageComplete(); until then it is ours.
    theConnection->invalidateRequest();
    theConnection->m_request = new QHttpRequest(theConnection);

    return 0;
}

int QHttpSocketConnection::HeadersComplete(http_parser *parser)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    /** set method **/
    theConnection->m_request->setMethod(static_cast<QHttpRequest::HttpMethod>(parser->method));

    /** set version **/
    theConnection->m_request->setVersion(
        QString("%1.%2").arg(parser->http_major).arg(parser->http_minor));

    /** get parsed url **/
    struct http_parser_url urlInfo;
    int r = http_parser_parse_url(theConnection->m_currentUrl.constData(),
                                  theConnection->m_currentUrl.size(),
                                  parser->method == HTTP_CONNECT, &urlInfo);
    // a URL it cannot parse ("http://[") ends the request: a 400, not an
    // assert (which a stranger's one line turned into a crash)
    if (r != 0)
        return -1;      // not 1: that is "no body" to http_parser, and the request went on

    theConnection->m_request->setUrl(createUrl(theConnection->m_currentUrl.constData(), urlInfo));

    // a body too big for us is refused before any of it is kept
    const QString path = theConnection->m_request->url().path();
    theConnection->m_bodyLimit = path == QLatin1String("/loadProject") || path == QLatin1String("/loadFixture")
            ? kMaxRequestBody : kMaxFormBody;
    if ((parser->flags & F_CHUNKED) == 0 && parser->content_length != ULLONG_MAX
        && quint64(parser->content_length) > theConnection->m_bodyLimit)
    {
        theConnection->m_tooLarge = true;
        return -1;
    }

    // Insert last remaining header
    theConnection->m_currentHeaders[theConnection->m_currentHeaderField.toLower()] =
        theConnection->m_currentHeaderValue;
    theConnection->m_request->setHeaders(theConnection->m_currentHeaders);

    /** set client information **/
    theConnection->m_request->m_remoteAddress = theConnection->m_socket->peerAddress().toString();
    theConnection->m_request->m_remotePort = theConnection->m_socket->peerPort();
    theConnection->m_request->m_localAddress = theConnection->m_socket->localAddress();

    theConnection->m_keepAlive = !(parser->http_major < 1 || parser->http_minor < 1);

    return 0;
}

int QHttpSocketConnection::MessageComplete(http_parser *parser)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    QHttpRequest *request = theConnection->m_request;
    theConnection->m_request = NULL;
    theConnection->bodyArrived();
    // The console's to answer now, however long it takes (it may be opening a show).
    ++theConnection->m_unanswered;
    theConnection->m_stallTimer->stop();
    request->setSuccessful(true);
    Q_EMIT request->end();
    /* Whole now (its body too): handed to the thread that answers, which
       owns it from here. This thread never touches it again. */
    request->disconnect();
    request->m_connection = nullptr;
    QThread *answer = theConnection->m_server != nullptr ? theConnection->m_server->m_answerThread : nullptr;
    if (answer != nullptr && answer != request->thread())
        request->moveToThread(answer);
    Q_EMIT theConnection->requestReady(request, theConnection->m_id, theConnection->m_keepAlive);
    return 0;
}

int QHttpSocketConnection::Url(http_parser *parser, const char *at, size_t length)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    theConnection->m_currentUrl.append(at, length);
    return 0;
}

int QHttpSocketConnection::HeaderField(http_parser *parser, const char *at, size_t length)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    // insert the header we parsed previously
    // into the header map
    if (!theConnection->m_currentHeaderField.isEmpty() &&
        !theConnection->m_currentHeaderValue.isEmpty()) {
        // header names are always lower-cased
        theConnection->m_currentHeaders[theConnection->m_currentHeaderField.toLower()] =
            theConnection->m_currentHeaderValue;
        // clear header value. this sets up a nice
        // feedback loop where the next time
        // HeaderValue is called, it can simply append
        theConnection->m_currentHeaderField = QString();
        theConnection->m_currentHeaderValue = QString();
    }

    QString fieldSuffix = QString::fromLatin1(at, length);
    theConnection->m_currentHeaderField += fieldSuffix;
    return 0;
}

int QHttpSocketConnection::HeaderValue(http_parser *parser, const char *at, size_t length)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    QString valueSuffix = QString::fromLatin1(at, length);
    theConnection->m_currentHeaderValue += valueSuffix;
    return 0;
}

int QHttpSocketConnection::Body(http_parser *parser, const char *at, size_t length)
{
    QHttpSocketConnection *theConnection = static_cast<QHttpSocketConnection *>(parser->data);
    Q_ASSERT(theConnection->m_request);

    // chunked bodies have no Content-Length to refuse up front
    QHttpServer *server = theConnection->m_server;
    if (theConnection->m_bodyHeld + length > theConnection->m_bodyLimit
        || (server != nullptr && server->m_bodiesArriving + length > kMaxBodiesArriving))
    {
        theConnection->m_tooLarge = true;
        return 1;
    }

    theConnection->m_bodyHeld += length;
    if (server != nullptr)
        server->m_bodiesArriving += length;
    theConnection->m_moved += qint64(length);
    Q_EMIT theConnection->m_request->data(QByteArray(at, length));
    return 0;
}

/*************************************************************************
 * WebSocket methods
 *************************************************************************/

bool QHttpSocketConnection::enableWebSocket()
{
    // A socket already gone (its close came before the answer) never upgrades.
    if (!m_awaitingUpgrade || m_isWebSocket || m_socket == nullptr || m_dropped
        || m_socket->state() != QAbstractSocket::ConnectedState)
        return false;
    m_awaitingUpgrade = false;
    m_isWebSocket = true;
    m_stallTimer->stop();       // open for as long as the page is

    // Its own: gone with this connection, and the WebSocket with it.
    m_websocketServer = new QWebSocketServer("QLC+WSServer", QWebSocketServer::NonSecureMode, this);
    m_socket->disconnect();
    m_socket->rollbackTransaction();
    connect(m_websocketServer, SIGNAL(newConnection()),
            this, SLOT(slotWebSocketNewConnection()));
    /* A handshake that never finishes (refused, timed out, the page gone
       first): the answering side still holds a page for this id, told
       it is gone all the same. Once upgraded, the WebSocket says so. */
    QTcpSocket *socket = m_socket.data();
    connect(socket, &QAbstractSocket::disconnected, this, [this]() {
        if (m_webSocket == nullptr)
            tellClosed();
    });
    connect(socket, &QObject::destroyed, this, [this]() {
        if (m_webSocket == nullptr)
            tellClosed();
    });
    m_websocketServer->handleConnection(socket);
    return true;
}

void QHttpSocketConnection::tellClosed()
{
    if (m_closeTold)
        return;
    m_closeTold = true;
    if (m_server != nullptr)
        m_server->webSocketClosed(this);
    // Gone here, on its own thread; the answering side lets go of its id.
    deleteLater();
}

void QHttpSocketConnection::slotWebSocketNewConnection()
{
    qDebug() << "[WS] New connection";
    if (m_websocketServer->hasPendingConnections())
    {
        m_webSocket = m_websocketServer->nextPendingConnection();
        // Before a byte of the page's is read
        m_webSocket->setMaxAllowedIncomingFrameSize(kMaxWebSocketText);
        m_webSocket->setMaxAllowedIncomingMessageSize(kMaxWebSocketText);

        connect(m_webSocket, SIGNAL(textMessageReceived(const QString&)),
                this, SLOT(slotWebSocketTextMessage(const QString&)));
        connect(m_webSocket, SIGNAL(disconnected()),
                this, SLOT(slotWebSocketDisconnected()));
        connect(m_webSocket, &QObject::destroyed, this, [this](QObject *) { m_webSocket = nullptr; });

        // activate ping to WS
        m_pollTimer = new QTimer(this);
        m_pollTimer->setInterval(5000);

        connect(m_pollTimer, SIGNAL(timeout()),
                this, SLOT(slotWebSocketPollTimeout()));

        m_pollTimer->start();
    }
}

void QHttpSocketConnection::slotWebSocketDisconnected()
{
    // no more pings to a socket that has gone
    if (m_pollTimer != nullptr)
    {
        m_pollTimer->stop();
        m_pollTimer->deleteLater();
        m_pollTimer = nullptr;
    }
    if (m_webSocket != nullptr)
        m_webSocket->disconnect(this);

    tellClosed();
}

void QHttpSocketConnection::slotWebSocketTextMessage(const QString &message)
{
    // Dropped (another network): nothing more it says counts, close handshake or not.
    if (m_dropped)
        return;
    //qDebug() << "[WS] message received:" << message;
    if (m_server != nullptr)
        m_server->webSocketText(this, message);
}

void QHttpSocketConnection::slotWebSocketPollTimeout()
{
    if (m_webSocket)
        m_webSocket->ping();
}

void QHttpSocketConnection::webSocketWrite(const QString &message)
{
    qDebug() << "[webSocketWrite] message length:" << message.size() << "message:" << message;

    if (!m_webSocket || m_webSocket->state() != QAbstractSocket::ConnectedState)
        return;
    /* A phone out of the Wi-Fi's reach closes nothing: what is sent to it
       waits here, all of it, until the system gives the connection up (some
       15 minutes). One this far behind is let go; its page opens again. */
    if (m_webSocket->bytesToWrite() > kMostUnsent)
    {
        qWarning().noquote() << "Web access: the page at" << m_webSocket->peerAddress().toString()
                             << "no longer takes what it is sent, and is closed";
        m_webSocket->abort();
        return;
    }
    m_webSocket->sendTextMessage(message);
}

/*****************************************************************************
 * QHttpConnection: the answering thread's side
 *****************************************************************************/

QHttpConnection::QHttpConnection(std::shared_ptr<QHttpLink> link, quint64 id, const QHostAddress &local,
                                 const QHostAddress &peer, QObject *parent)
    : QObject(parent)
    , m_link(std::move(link))
    , m_id(id)
    , m_local(local)
    , m_peer(peer)
    , userData(nullptr)
{
}

void QHttpConnection::webSocketWrite(const QString &message)
{
    if (m_dropped || !m_link)
        return;
    const quint64 id = m_id;
    m_link->post([id, message](QHttpServer *s) { s->webSocketWrite(id, message); });
}

void QHttpConnection::drop()
{
    m_dropped = true;
    if (!m_link)
        return;
    const quint64 id = m_id;
    m_link->post([id](QHttpServer *s) { s->drop(id); });
}

/// @endcond
