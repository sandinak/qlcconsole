/*
  Q Light Controller Plus
  webaccessbase.h

  Copyright (c) Massimo Callegari

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef WEBACCESSBASE_H
#define WEBACCESSBASE_H

#include <QObject>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QMutex>
#include <QQueue>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <memory>

#include "webaccessauth.h"

#if defined(Q_WS_X11) || defined(Q_OS_LINUX)
class WebAccessNetwork;
#endif

class VirtualConsole;
class SimpleDesk;
class Doc;
class OutputRuleKeeper;

class QThread;
class QHttpServer;
class QHttpServerThread;
class QHttpLink;
class QHttpRequest;
class QHttpResponse;
class QHttpConnection;

class WebAccessBase : public QObject
{
    Q_OBJECT
public:
    virtual ~WebAccessBase();

    /** The address web access listens on when not told otherwise: this
     *  computer only (RC8; upstream listened on every interface). */
    static QHostAddress defaultBindAddress();

    /** Where it listens (--web-bind), and on which port; a null address and
     *  port 0 when it could not listen. */
    QHostAddress listenAddress() const;
    quint16 listenPort() const;
    /** Listen on @p address too, on the same port (ShowNetworkOnly: this
     *  computer's 127.0.0.1 beside the show network's address). */
    bool listenAlso(const QHostAddress &address);
    /** Listen on @p addresses instead, on the same port, keeping every open
     *  connection (the show network came or went); false: it could not,
     *  and listens nowhere now. */
    bool relisten(const QList<QHostAddress> &addresses);
    /** Close the open pages that did not arrive on one of @p addresses (or
     *  loopback): they join again where it listens now. How many. */
    int dropConnectionsNotOn(const QList<QHostAddress> &addresses);
    /** Pages only from these networks and this computer; empty: from
     *  anywhere (QHttpServer::setPeerNetworks()). */
    void setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks);
    /** The same, and who gets the phone pages only (the crew network, never
     *  @p exempt): one call (QHttpServer::setPeerNetworks()). */
    void setPeerNetworks(const QList<QPair<QHostAddress, int>> &networks,
                         const QList<QPair<QHostAddress, int>> &phoneOnly,
                         const QList<QPair<QHostAddress, int>> &exempt);
    QList<QPair<QHostAddress, int>> peerNetworks() const;
    QList<QPair<QHostAddress, int>> phoneOnlyNetworks() const;
    /** A page from @p peer gets the crew and spotter pages only
     *  (QHttpServer::phoneOnlyPeer()) */
    bool phoneOnlyPeer(const QHostAddress &peer) const;
    /** The thread web access listens and talks on (its own: the sockets,
     *  the HTTP and WebSocket traffic, and the phones' fast path -- a
     *  spotter's heartbeat, let-go, disarm and KILL reach the keeper there,
     *  however busy this thread is). Everything else is answered here. */
    QThread *networkThread() const;
    /** Whether the system gave that thread the raised service level */
    bool networkThreadElevated() const;

    /** Whether a phone holds or arms a spotter through this server now. */
    virtual bool phoneHoldsOrArms() const { return false; }

    /** The URL to open, e.g. http://127.0.0.1:9999/ */
    QString url() const;

    /** Text for an HTML page: <, >, & and quotes escaped */
    static QString htmlEscaped(const QString &text);
    /** A JavaScript string literal, quotes included, safe inside a <script>
     *  and inside an HTML attribute */
    static QString jsString(const QString &text);
    /** Only the file name of an uploaded fixture definition, and only a
     *  .qxf: an empty string when the name is not one (../, a folder,
     *  another kind of file) */
    static QString sanitizedFixtureFileName(const QString &name);

protected:
    enum class CommonRequestResult
    {
        NotHandled,
        Handled,
        ContentReady
    };

    explicit WebAccessBase(Doc *doc, VirtualConsole *vcInstance, SimpleDesk *sdInstance,
                           int portNumber, bool enableAuth, const QString &passwdFile,
                           const QHostAddress &bindAddress, QObject *parent = nullptr);

    /** Who may do what (RC8):
     *  - with -wa: the account's level; until an admin account exists, nobody,
     *    except a visitor on this computer, who may create the first admin;
     *  - with -w only: a visitor on this computer may do everything, anybody
     *    else may look but change nothing.
     *  @a user is filled in; false (and the response sent) when refused. */

    bool sendFile(QHttpResponse *response, QString filename, QString contentType) const;
    void sendWebSocketMessage(const QString &message);
    virtual QString webFilePath(const QString &relativePath) const;
    bool servePng(QHttpResponse *resp, const QString &reqUrl) const;
    bool serveWebFile(QHttpResponse *resp, const QString &reqUrl, const QString &contentType) const;
    /** True when @a path (as the page asks for it) is a picture the show
     *  puts on the page: only those are served from outside the web folder */
    virtual bool isShowImage(const QString &path) const;
    /** Serve the picture of the show that @a req asks for, by its path on
     *  this computer. False when the show doesn't use it. */
    bool serveShowImage(const QHttpRequest *req, QHttpResponse *resp, const QString &contentType) const;
    /** Close every open page signed in as @a username but @a except: the
     *  account's password or level changed, or it's gone. */
    void closePagesOf(const QString &username, const QHttpConnection *except = nullptr);
    bool authenticateRequest(QHttpRequest *req, QHttpResponse *resp, WebAccessUser &user);
    bool acceptWebSocket(QHttpResponse *resp, const WebAccessUser &user);
    QByteArray extractProjectXml(const QHttpRequest *req) const;
    void sendProjectLoadingResponse(QHttpResponse *resp) const;
    void sendNotFound(QHttpResponse *resp) const;
    void sendHtmlResponse(QHttpResponse *resp, const QString &content) const;
    bool requireAuthLevel(QHttpResponse *resp, const WebAccessUser &user, WebAccessUserLevel level) const;
    /** True when @a user may do what needs @a level */
    bool permits(const WebAccessUser *user, WebAccessUserLevel level) const;
    /** The request comes from this computer, by a loopback name (not a name
     *  some other site resolves to 127.0.0.1: DNS rebinding) */
    bool isLocalRequest(const QHttpRequest *req) const;
    /** A browser page on another site may not drive the console: the
     *  Origin, when there is one, is this console or this computer */
    bool originAllowed(const QHttpRequest *req) const;
    void sendForbidden(QHttpResponse *resp, const QString &why) const;
    /** What the network thread already did for the WebSocket text being
     *  handled now (slotHandleWebSocketRequest()): PhoneFast bits */
    enum PhoneFast
    {
        FastAnswered = 1,       //!< the page was answered there (alive, killack)
        FastLeaseDone = 2,      //!< a beat's leases renewed (or its up let go) there
        FastKillDone = 4        //!< a phone's KILL taken there (finished on the keeper)
    };
    int phoneFast() const { return m_phoneFast; }
    /** The network thread's half of the phone pages (any thread but this
     *  one's objects: only the keeper's atomics and its lock-guarded set):
     *  a spotter's beat renews the leases that connection holds, a beat or
     *  hold "up" and a DISARM let go at once, a KILL from a phone allowed
     *  to kill shuts every hazard, and the page's link check is answered.
     *  PhoneFast bits; @p reply: sent to the page at once. */
    static int phoneFastPath(OutputRuleKeeper *keeper, quint64 connection, const QString &text, QString *reply);

    bool handleCommonWebSocketCommand(QHttpConnection *conn, WebAccessUser *user,
                                      const QStringList &cmdList, const QString &logTag,
                                      bool logWarning);
    CommonRequestResult handleCommonHTTPRequest(QHttpRequest *req, QHttpResponse *resp,
                                                const WebAccessUser &user, const QString &reqUrl,
                                                QString &content);
    virtual void handleAutostartProject(const QString &path);
    virtual void handleProjectLoad(const QByteArray &projectXml) = 0;
    virtual bool storeFixtureDefinition(const QString &fxName, const QByteArray &fixtureXML) = 0;
    /** Forget a page that is going (closed, or dropped by
     *  dropConnectionsNotOn()): what it held is let go of. Safe to call
     *  twice; the connection itself is not deleted. */
    virtual void forgetConnection(QHttpConnection *conn);

private slots:
    /** What the network thread hears, on that thread: a request (answered
     *  by slotHandleHTTPRequest()), a WebSocket's text and its close, by id */
    void slotNetRequest(QHttpRequest *req, quint64 connection, bool keepAlive);
    void slotNetWebSocketText(quint64 connection, QString data, int fast);
    void slotNetWebSocketClose(quint64 connection);
    /** The next turn of the event loop: what waits is answered */
    void slotNextTurn();

protected slots:
    virtual void slotHandleHTTPRequest(QHttpRequest *req, QHttpResponse *resp) = 0;
    virtual void slotHandleWebSocketRequest(QHttpConnection *conn, QString data) = 0;
    virtual void slotHandleWebSocketClose(QHttpConnection *conn) = 0;
    virtual void slotFunctionStarted(quint32 fid) = 0;
    virtual void slotFunctionStopped(quint32 fid) = 0;

protected:
    Doc *m_doc;
    VirtualConsole *m_vc;
    SimpleDesk *m_sd;
    WebAccessAuth *m_auth;
#if defined(Q_WS_X11) || defined(Q_OS_LINUX)
    WebAccessNetwork *m_netConfig;
#endif
    QHttpServerThread *m_net;
    std::shared_ptr<QHttpLink> m_link;
    /** Where it listens, as last set (read here without asking the thread) */
    QHostAddress m_listenAddress;
    quint16 m_listenPort = 0;
    QList<QPair<QHostAddress, int>> m_peerNetworks;
    /** The crew network's phone-only rule, as last set (this thread's copy) */
    QList<QPair<QHostAddress, int>> m_phoneOnly;
    QList<QPair<QHostAddress, int>> m_phoneOnlyExempt;
    void readListening();
    QList<QHttpConnection *> m_webSocketsList;
    /** Every WebSocket accepted and not closed yet, by its id (dropped ones
     *  too, until their close comes) */
    QHash<quint64, QHttpConnection *> m_handles;
    int m_phoneFast = 0;

    /** What the network thread heard and is not answered yet, in order. The
        pages get kPagesTurnMs of each turn of the event loop and no more:
        everything queued for this thread is delivered before its timers and
        keys, so pages that ask without a pause would keep GO waiting. For
        the same reason it is put in line there, not sent here an event at a
        time: this thread is woken once, however much comes. */
    struct Heard
    {
        enum Kind { Request, Text, Close } kind;
        quint64 connection;
        QHttpRequest *req;      // Request
        bool keepAlive;         // Request
        QString text;           // Text
        int fast;               // Text
    };
    static const int kPagesTurnMs = 10;
    /** A page this many messages behind asks without waiting for an answer
        (a page stuck in a loop): it is let go, and opens again. */
    static const int kMostWaiting = 5000;
    QMutex m_heardMutex;                    // these three, on both threads
    QQueue<Heard> m_heard;
    /** By connection, how many of its texts are in m_heard; one more than
        kMostWaiting: it is being closed, and they are not answered */
    QHash<quint64, int> m_textsWaiting;
    bool m_awake = false;                   // slotNextTurn() is on its way
    QTimer m_turn;
    qint64 m_turnUsedNs = 0;
    void hear(const Heard &what);
    bool nextHeard(Heard *next);
    void answerHeard();
    void answerText(quint64 connection, const QString &data, int fast);
    bool m_pendingProjectLoaded;
    /** A loopback visitor is this computer's operator. The tests turn it off
     *  to stand in for a visitor from the network, which loopback can't. */
    bool m_trustLoopback = true;
};

#endif // WEBACCESSBASE_H
