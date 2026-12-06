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
#include <QHostAddress>
#include <QTcpSocket>

/// @cond nodoc

class QTimer;
class QWebSocket;
class QWebSocketServer;

class QHttpConnection final : public QObject
{
    Q_OBJECT

public:
    QHttpConnection(QTcpSocket *socket, QObject *parent = 0);
    virtual ~QHttpConnection();

    void write(const QByteArray &data);
    void flush();
    void waitForBytesWritten();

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

Q_SIGNALS:
    void newRequest(QHttpRequest *, QHttpResponse *);
    void allBytesWritten();

private Q_SLOTS:
    void parseRequest();
    void responseDone();
    void socketDisconnected();
    void invalidateRequest();
    void updateWriteCount(qint64);

private:
    static int MessageBegin(http_parser *parser);
    static int Url(http_parser *parser, const char *at, size_t length);
    static int HeaderField(http_parser *parser, const char *at, size_t length);
    static int HeaderValue(http_parser *parser, const char *at, size_t length);
    static int HeadersComplete(http_parser *parser);
    static int Body(http_parser *parser, const char *at, size_t length);
    static int MessageComplete(http_parser *parser);

private:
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

    // Keep track of transmit buffer status
    qint64 m_transmitLen;
    qint64 m_transmitPos;

    bool m_postPending;

    /*************************************************************************
     * WebSocket methods
     *************************************************************************/
public:
    QHttpConnection *enableWebSocket();
    void webSocketWrite(const QString &message);

Q_SIGNALS:
    void webSocketDataReady(QHttpConnection *conn, QString data);
    void webSocketConnectionClose(QHttpConnection *conn);

private Q_SLOTS:
    void slotWebSocketNewConnection();
    void slotWebSocketDisconnected();
    void slotWebSocketTextMessage(const QString &message);
    void slotWebSocketPollTimeout();

private:
    QWebSocketServer *m_websocketServer;
    /** The request was refused for its size (413, not 400) */
    bool m_tooLarge = false;
    /** m_request went out in newRequest(): its user owns it now */
    bool m_requestHandedOut = false;
    QWebSocket *m_webSocket;
    bool m_isWebSocket;
    QTimer *m_pollTimer;
    bool m_dropped = false;

public:
    void *userData;
};

/// @endcond

#endif
