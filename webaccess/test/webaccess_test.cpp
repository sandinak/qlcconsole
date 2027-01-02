/*
  Q Light Controller Plus - qlcconsole
  webaccess_test.cpp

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

/* Everything here talks to 127.0.0.1 only. */

#include <QtTest>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTcpSocket>
#include <QTcpServer>
#include <QWebSocket>
#include <QSignalSpy>
#include <QFile>
#include <QDir>
#include <QHostInfo>
#include <QNetworkRequest>
#include <functional>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <memory>
#include <climits>
#include <type_traits>
#include <QMutex>
#include <QSemaphore>
#include <QRegularExpression>
#include <QColor>
#include <QThread>
#include <QPointer>
#if defined(Q_OS_UNIX)
#include <time.h>
#endif

#include "hostilecase.h"
#include "webaccess_test.h"
#include "fixturegroup.h"

#define private public
#define protected public
#include "webaccess.h"
#include "webaccessbase.h"
#include "qhttpconnection.h"
#include "webaccesscontroller.h"
#include "webaccessrun.h"
#include "webaccessspotter.h"
#include "webaccesscrew.h"
#include "webaccesscalls.h"
#include "webaccessfocus.h"
#include "webaccesshome.h"
#include "crewcalls.h"
#include "readycheck.h"
#include "mastertimer.h"
#include "webaccessauth.h"
#if defined(Q_OS_LINUX)
#include "webaccessnetwork.h"
#endif
#include "qhttprequest.h"
#include "qhttpserver.h"
#include "qhttpresponse.h"
#undef private
#undef protected
#include "virtualconsole.h"
#include "vcframe.h"
#include "vcbutton.h"
#include "vccuelist.h"
#include "vcslider.h"
#include <QLabel>
#include "vclabel.h"
#include "simpledesk.h"
#include "function.h"
#include "scene.h"
#include "doc.h"
#include "chaser.h"
#include "showcontrol.h"
#include "outputrulekeeper.h"
#include "showoperate.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "controlmap.h"
#include "padrun.h"
#include "hitbuttons.h"
#include "showwebaccess.h"
#include "networkroute.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "fixturegroup.h"
#include "universe.h"
#include "mastertimer.h"
#include "fixture.h"
#include "groupmasters.h"
#include "inputoutputmap.h"
#include "qlcconfig.h"

static int freePort()
{
    QTcpServer probe;
    probe.listen(QHostAddress::LocalHost, 0);
    return probe.serverPort();
}

void WebAccess_Test::initTestCase()
{
    /* A HOME of our own: the fixture upload and the password file land here,
       never in the user's real folders. */
    qputenv("HOME", m_home.path().toLocal8Bit());
    qputenv("USERPROFILE", m_home.path().toLocal8Bit());
}

void WebAccess_Test::init()
{
    m_doc = new Doc(this);
    m_vc = new VirtualConsole(nullptr, m_doc);
    m_sd = new SimpleDesk(nullptr, m_doc);
}

void WebAccess_Test::cleanup()
{
    /* A test that failed half-way never dropped its pages: what they hear
       from here on would land in that test's locals, gone with its stack
       (a CI run's late reply did: std::bad_alloc, exit 134). Deaf now. */
    for (QWebSocket *ws : findChildren<QWebSocket *>(QString(), Qt::FindDirectChildrenOnly))
    {
        ws->setProperty("deaf", true);
        beatOff(ws);
        ws->disconnect(this);
    }
    m_pageLagMs = 0;
    /* Let any WebSocket close land (deleteLater of the connection) before the
       server is torn down: see shutdownWithALiveClientIsClean, which pins the
       re-entrant-delete crash in WebAccessBase::~WebAccessBase. */
    if (m_web != nullptr)
    {
        QTest::qWait(600);
        delete m_web;
        m_web = nullptr;
        QTest::qWait(50);
    }
    delete m_sd;
    m_sd = nullptr;
    delete m_vc;
    m_vc = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

void WebAccess_Test::startWeb(bool auth, const QString &passwdFile)
{
    /* A port the OS says is free (0 would mean web access's 9999), read
       back off the listening socket: the gate's legs run this at the same
       time, and the developer's own console may hold 9999. */
    m_port = 0;
    for (int i = 0; i < 10 && m_port == 0; ++i)
    {
        if (i > 0)
            delete m_web;       // that port was taken meanwhile: another one
        m_web = new WebAccess(m_doc, m_vc, m_sd, freePort(), auth, passwdFile);
        // Its sockets are its network thread's: read back as it says.
        m_port = m_web->listenPort();
    }
    QVERIFY2(m_port != 0, "web server did not listen");
}

QByteArray WebAccess_Test::http(const QByteArray &request, int timeoutMs)
{
    /* The server runs in this thread: wait with the event loop running
       (QTest::qWait), never with the blocking waitFor*(), or it can't answer
       until the client has given up. */
    QTcpSocket s;
    QElapsedTimer t;
    t.start();
    s.connectToHost(QHostAddress::LocalHost, m_port);
    while (s.state() != QAbstractSocket::ConnectedState && t.elapsed() < timeoutMs)
    {
        if (s.state() == QAbstractSocket::UnconnectedState)
            return QByteArray();
        QTest::qWait(5);
    }
    if (s.state() != QAbstractSocket::ConnectedState)
        return QByteArray();
    s.write(request);
    s.flush();
    QByteArray reply;
    while (t.elapsed() < timeoutMs)
    {
        QTest::qWait(10);
        reply += s.readAll();
        // the server hangs up after its answer, or keeps the connection
        // (HTTP/1.1): either way a whole answer is the end
        if (s.state() != QAbstractSocket::ConnectedState)
            break;
        const int headEnd = reply.indexOf("\r\n\r\n");
        if (headEnd >= 0)
        {
            const QByteArray head = reply.left(headEnd).toLower();
            const int cl = head.indexOf("content-length:");
            if (cl >= 0)
            {
                const int eol = head.indexOf("\r\n", cl);
                const int len = head.mid(cl + 15, eol < 0 ? -1 : eol - cl - 15).trimmed().toInt();
                if (reply.size() - (headEnd + 4) >= len)
                    break;
            }
        }
    }
    reply += s.readAll();
    return reply;
}

QString WebAccess_Test::wsRoundTrip(const QStringList &commands, const QByteArray &origin)
{
    QWebSocket ws;
    QString err;
    connect(&ws, &QWebSocket::errorOccurred, [&](QAbstractSocket::SocketError) { err = ws.errorString(); });
    QNetworkRequest req(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    if (!origin.isEmpty())
        req.setRawHeader("Origin", origin);
    QSignalSpy connectedSpy(&ws, &QWebSocket::connected);
    QSignalSpy closedSpy(&ws, &QWebSocket::disconnected);
    ws.open(req);
    // a refusal (401, 403) ends it at once: don't sit out the timeout
    QElapsedTimer t;
    t.start();
    while (connectedSpy.isEmpty() && closedSpy.isEmpty() && err.isEmpty() && t.elapsed() < 5000)
        QTest::qWait(10);
    if (connectedSpy.isEmpty())
        return QStringLiteral("connect failed: %1").arg(err);
    for (const QString &c : commands)
        ws.sendTextMessage(c);
    QTest::qWait(300);
    ws.close();
    return QString();
}

/*****************************************************************************
 * Who can reach it
 *****************************************************************************/

/* FINDING: WebAccessBase binds the HTTP/WebSocket server to QHostAddress::Any
   (webaccessbase.cpp:78), so -w exposes the show to the whole LAN. This test
   wants loopback by default; it FAILS today and documents the finding. */
void WebAccess_Test::itListensOnlyOnLoopbackByDefault()
{
    startWeb(false);
    const QHostAddress bound = m_web->listenAddress();
    QVERIFY2(bound == QHostAddress(QHostAddress::LocalHost) || bound == QHostAddress(QHostAddress::LocalHostIPv6),
             qPrintable(QStringLiteral("web access bound to %1 -- reachable from the LAN").arg(bound.toString())));
}

/* With no -wa, there is no auth object, so /loadProject (SUPER_ADMIN) is let
   through: an unauthenticated client can replace the running show. This test
   expects a refusal and FAILS today (the finding).
   RC8: -w alone lets this computer change the show and a visitor from the
   network only look. Loopback is all a test can reach, so the test turns
   off "loopback is this computer" to stand in for that visitor. */
void WebAccess_Test::withoutAuthAProjectCannotBeLoaded()
{
    startWeb(false);
    m_web->m_trustLoopback = false;
    QSignalSpy spy(m_web, SIGNAL(loadProject(QString)));
    const QByteArray body = "\n\r\n<Workspace/>\n\r\n";
    const QByteArray req = "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    http(req);
    QTest::qWait(300);
    QCOMPARE(spy.count(), 0);
}

/* Same for an unauthenticated fixture upload (writes a .qxf under HOME). */
void WebAccess_Test::withoutAuthAFixtureCannotBeStored()
{
    startWeb(false);
    m_web->m_trustLoopback = false;
    const QByteArray body = "filename=\"evil.qxf\"\n\r\n<FixtureDefinition/>\n\r\n";
    const QByteArray req = "POST /loadFixture HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    http(req);
    QTest::qWait(300);
    const QDir udir = QLCFixtureDefCache::userDefinitionDirectory();
    QVERIFY2(!QFile::exists(udir.absoluteFilePath(QStringLiteral("evil.qxf"))),
             "an unauthenticated client wrote a fixture definition to disk");
}

/* With -wa but no admin users yet, authenticateRequest returns
   NOT_PROVIDED_LEVEL (== SUPER_ADMIN), so the very first visitor is admin.
   This test expects that an empty password file does not grant admin, and
   FAILS today (the finding). */
void WebAccess_Test::authWithNoUsersIsNotOpenToEveryone()
{
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_empty"));
    QVERIFY(QFile(pf).open(QIODevice::WriteOnly));   // exists, empty
    startWeb(true, pf);
    QSignalSpy spy(m_web, SIGNAL(loadProject(QString)));
    const QByteArray body = "\n\r\n<Workspace/>\n\r\n";
    const QByteArray req = "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    const QByteArray reply = http(req);
    QTest::qWait(300);
    QVERIFY2(spy.count() == 0 && reply.contains("401"),
             "with no admin accounts, an anonymous client was treated as admin");
}

/* A client that has not authenticated must not be able to add themselves as
   an admin over the WebSocket (QLC+AUTH ADD_USER). RC8: only this computer
   may create the first admin (theFirstAdminComesFromThisComputer); this one
   stands in for a visitor from the network. */
void WebAccess_Test::theFirstVisitorCannotMakeThemselvesAdmin()
{
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_noadmin"));
    QVERIFY(QFile(pf).open(QIODevice::WriteOnly));
    startWeb(true, pf);
    m_web->m_trustLoopback = false;
    wsRoundTrip({ QStringLiteral("QLC+AUTH|ADD_USER|attacker|pw|100") });
    QVERIFY2(!m_web->m_auth->hasAtLeastOneAdmin(),
             "an unauthenticated WebSocket client created an admin account");
}

/* A guest (logged in, low level) must not be able to toggle operate mode or
   drive the grand master to 0 (a blackout). */
void WebAccess_Test::aLoggedInGuestCannotBlackOutTheShow()
{
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_guest"));
    {
        WebAccessAuth auth(QStringLiteral("t"));
        auth.loadPasswordsFile(pf);
        auth.addUser(QStringLiteral("admin"), QStringLiteral("pw"), SUPER_ADMIN_LEVEL);
        auth.addUser(QStringLiteral("guest"), QStringLiteral("pw"), VC_ONLY_LEVEL);
        auth.savePasswordsFile();
    }
    startWeb(true, pf);
    /* GM_VALUE has no level check at all in slotHandleWebSocketRequest, so a
       guest (indeed any connected socket) can black out the show. Expect the
       GM to be untouched -- FAILS today (the finding). */
    QWebSocket ws;
    QSignalSpy connectedSpy(&ws, &QWebSocket::connected);
    ws.open(QUrl(QStringLiteral("ws://guest:pw@127.0.0.1:%1/qlcplusWS").arg(m_port)));
    if (connectedSpy.wait(5000))
    {
        ws.sendTextMessage(QStringLiteral("GM_VALUE|0"));
        QTest::qWait(300);
        ws.close();
    }
    QVERIFY2(m_doc->inputOutputMap()->grandMasterValue() == 255,
             "a low-level client set the grand master (blackout)");
}

/* A page on another origin opens a WebSocket and drives the show: there is
   no Origin check, so a browser visiting a hostile page on the same network
   blacks out the console (classic CSWSH). Expect the command to be refused
   when the Origin is not the console -- FAILS today (the finding). */
void WebAccess_Test::aPageOnAnotherSiteCannotDriveTheShow()
{
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    startWeb(false);
    wsRoundTrip({ QStringLiteral("GM_VALUE|0") }, QByteArray("http://evil.example"));
    QVERIFY2(m_doc->inputOutputMap()->grandMasterValue() == 255,
             "a WebSocket from a foreign Origin drove the grand master");
}

/*****************************************************************************
 * What it serves
 *****************************************************************************/

/* A path-traversal GET must not read files outside the web resource folder. */
void WebAccess_Test::filesOutsideTheWebFolderAreNotServed()
{
    startWeb(false);
    QFile secret(m_home.filePath(QStringLiteral("secret.css")));
    QVERIFY(secret.open(QIODevice::WriteOnly));
    secret.write("SECRET-MARKER");
    secret.close();
    const QByteArray abs = m_home.filePath(QStringLiteral("secret.css")).toUtf8();
    const QByteArray reply = http("GET " + abs + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(!reply.contains("SECRET-MARKER"),
             "an absolute path outside the web folder was served");
    const QByteArray trav = http("GET /../../../../etc/hosts HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(!trav.contains("localhost\t") && !trav.contains("127.0.0.1\tlocalhost"),
             "../ traversal reached a system file");
}

/* An uploaded fixture name must not escape the fixture folder (it is passed
   to QDir::absoluteFilePath without sanitising; see webaccessbase.cpp:289). */
void WebAccess_Test::anUploadedFixtureStaysInTheFixtureFolder()
{
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_admin"));
    {
        WebAccessAuth auth(QStringLiteral("t"));
        auth.loadPasswordsFile(pf);
        auth.addUser(QStringLiteral("admin"), QStringLiteral("pw"), SUPER_ADMIN_LEVEL);
        auth.savePasswordsFile();
    }
    startWeb(true, pf);
    const QByteArray cred = QByteArray("admin:pw").toBase64();
    const QByteArray body = "filename=\"../escaped.qxf\"\n\r\n<FixtureDefinition/>\n\r\n";
    const QByteArray req = "POST /loadFixture HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           "Authorization: Basic " + cred + "\r\n"
                           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    http(req);
    QTest::qWait(300);
    const QDir udir = QLCFixtureDefCache::userDefinitionDirectory();
    QDir parent = udir;
    parent.cdUp();
    QVERIFY2(!QFile::exists(parent.absoluteFilePath(QStringLiteral("escaped.qxf"))),
             "an uploaded fixture escaped the fixture folder via ../ in its name");
}

/* A function named with HTML/script must be escaped where the page prints it,
   or a crew member's show name becomes stored XSS in the web UI. The cue list
   HTML writes function->name() straight out (webaccess.cpp:1338). */
void WebAccess_Test::namesFromTheShowAreEscapedInThePage()
{
    startWeb(false);
    VCFrame *contents = m_vc->contents();
    QVERIFY(contents != nullptr);
    /* Drive the widget's own HTML builder directly: a crew member's caption,
       rendered straight into the page with no toHtmlEscaped (webaccess.cpp
       :947 button, :1079 label, :1338 cue-list function name), is stored XSS
       against anyone who opens the web UI. FAILS today. */
    VCLabel *label = new VCLabel(contents, m_doc);
    label->setCaption(QStringLiteral("<img src=x onerror=alert(2)>"));
    const QString labelHtml = m_web->getLabelHTML(label);
    QVERIFY2(!labelHtml.contains("<img src=x onerror=alert(2)>"),
             "a widget caption was emitted as live HTML (XSS)");
}

/*****************************************************************************
 * Malformed input
 *****************************************************************************/

/* GM_VALUE / CH and friends read cmdList[1] (or [2]) without checking the
   count, so a frame of just "GM_VALUE" is an out-of-range QList access: an
   abort in Debug, an unchecked read in Release -- from one unauthenticated
   WebSocket frame. Child-isolated; FAILS today. */
void WebAccess_Test::shortCommandsDoNotCrash()
{
    HOSTILE_CASE(15000);
    startWeb(false);
    wsRoundTrip({
        QStringLiteral("QLC+API"),
        QStringLiteral("QLC+API|getFunctionType"),
        QStringLiteral("QLC+CMD"),
        QStringLiteral("CH"),
        QStringLiteral("CH|1"),
        QStringLiteral("QLC+IO|INPUT"),
        QStringLiteral("GM_VALUE"),
        QStringLiteral("|"),
        QString(),
    });
    delete m_web;       // tear down cleanly so the dtor bug isn't blamed
    m_web = nullptr;
    QTest::qWait(100);
}

void WebAccess_Test::unknownWidgetIdsDoNotCrash()
{
    HOSTILE_CASE(15000);
    startWeb(false);
    wsRoundTrip({
        QStringLiteral("QLC+API|getWidgetType|999999"),
        QStringLiteral("QLC+API|getWidgetStatus|999999"),
        QStringLiteral("QLC+API|getWidgetSubIdList|999999"),
        QStringLiteral("999999|1"),
    });
    delete m_web;
    m_web = nullptr;
    QTest::qWait(100);
}

void WebAccess_Test::whatIsNotThereChangesNothing()
{
    VCSlider *slider = new VCSlider(m_vc->contents(), m_doc);
    slider->setID(0);
    m_vc->addWidgetInMap(slider);
    QCOMPARE(m_vc->widget(0), slider);
    slider->setSliderMode(VCSlider::Level);
    slider->setSliderValue(10);
    const int universe = m_sd->getCurrentUniverseIndex();
    startWeb(false);
    QCOMPARE(wsRoundTrip({ QStringLiteral("x|200"), QStringLiteral("|200"), QStringLiteral("QLC+NEWER|200"),
                           QStringLiteral("-1|200") }), QString());
    QCOMPARE(slider->sliderValue(), 10);
    QCOMPARE(wsRoundTrip({ QStringLiteral("QLC+API|sdResetUniverse|0"), QStringLiteral("QLC+API|sdResetUniverse|99999"),
                           QStringLiteral("QLC+API|sdResetUniverse|x") }), QString());
    QCOMPARE(m_sd->getCurrentUniverseIndex(), universe);
    // The slider is there to be moved, by its number.
    QCOMPARE(wsRoundTrip({ QStringLiteral("0|200") }), QString());
    QCOMPARE(slider->sliderValue(), 200);
}

void WebAccess_Test::aMalformedUrlDoesNotAbort()
{
    HOSTILE_CASE(15000);
    startWeb(false);
    /* HeadersComplete asserts http_parser_parse_url() == 0; a URL it cannot
       parse should 404, not abort the process. */
    const QByteArray reply = http("GET http://[ HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    Q_UNUSED(reply);
    // still alive -> serve a normal request
    const QByteArray ok = http("GET /nope.css HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(ok.contains("404") || ok.isEmpty(), "server did not survive a malformed URL");
    delete m_web;
    m_web = nullptr;
    QTest::qWait(100);
}

void WebAccess_Test::aHugeUploadIsRefusedEarly()
{
    HOSTILE_CASE(15000);
    startWeb(false);
    /* Content-Length far past what the server should buffer. We only send a
       little, then drop: the server must not have pre-allocated gigabytes or
       hung. This is a smoke test that the connection is handled and the
       process stays alive. */
    const QByteArray req = "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           "Content-Length: 2000000000\r\n\r\nxxxx";
    http(req, 2000);
    const QByteArray ok = http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(!ok.isEmpty(), "server did not survive a huge Content-Length");
    delete m_web;
    m_web = nullptr;
    QTest::qWait(100);
}

void WebAccess_Test::onlyAnUploadMayBeBig()
{
    startWeb(false);
    auto post = [this](const QByteArray &path, int size, bool chunked) {
        const QByteArray body(size, 'x');
        QByteArray req = "POST " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\n";
        if (chunked)
            req += "Transfer-Encoding: chunked\r\n\r\n" + QByteArray::number(size, 16) + "\r\n" + body + "\r\n0\r\n\r\n";
        else
            req += "Content-Length: " + QByteArray::number(size) + "\r\n\r\n" + body;
        return http(req).left(12);
    };
    for (const bool chunked : { false, true })
    {
        QCOMPARE(post("/", 1000, chunked), QByteArray("HTTP/1.1 200"));
        QCOMPARE(post("/", 100000, chunked), QByteArray("HTTP/1.1 413"));
        QCOMPARE(post("/noSuchPage", 100000, chunked), QByteArray("HTTP/1.1 413"));
        QCOMPARE(post("/loadProject", 100000, chunked), QByteArray("HTTP/1.1 200"));
    }
    // Nothing of them is still counted.
    QTRY_COMPARE(m_web->m_net->call([](QHttpServer *s) { return s->m_bodiesArriving; }), quint64(0));

    // Three big ones begun and never ended: the third is one too many.
    m_web->m_net->call([](QHttpServer *s) { s->m_bodiesArriving = 128ull * 1024 * 1024 - 1000; });
    QCOMPARE(post("/loadProject", 500, false), QByteArray("HTTP/1.1 200"));
    QCOMPARE(post("/loadProject", 2000, false), QByteArray("HTTP/1.1 413"));
    m_web->m_net->call([](QHttpServer *s) { s->m_bodiesArriving = 0; });
}

void WebAccess_Test::aRefusedUploadHearsWhy()
{
    startWeb(false);
    const QByteArray piece(5000, 'x');
    auto begin = [this, &piece](QTcpSocket &s, const QByteArray &length) {
        s.connectToHost(QHostAddress::LocalHost, m_port);
        if (!QTest::qWaitFor([&s]() { return s.state() == QAbstractSocket::ConnectedState; }))
            return false;
        s.write("POST / HTTP/1.1\r\nHost: 127.0.0.1\r\n" + length + "\r\n\r\n" + piece);
        return QTest::qWaitFor([&s]() { return s.bytesAvailable() > 0; });
    };
    // Too big by its own word: told at once, with most of it still to come.
    QTcpSocket upload;
    QVERIFY(begin(upload, "Content-Length: 100000"));
    QCOMPARE(upload.peek(12), QByteArray("HTTP/1.1 413"));
    for (int i = 0; i < 19; ++i)
    {
        QCOMPARE(upload.state(), QAbstractSocket::ConnectedState);
        upload.write(piece);
        QTest::qWait(20);
    }
    QTRY_COMPARE(upload.bytesToWrite(), qint64(0));
    QCOMPARE(upload.state(), QAbstractSocket::ConnectedState);
    // All sent: closed from this end, and the answer is there to read.
    QTRY_COMPARE_WITH_TIMEOUT(upload.state(), QAbstractSocket::UnconnectedState, 15000);
    QVERIFY(upload.readAll().startsWith("HTTP/1.1 413"));

    // One that never stops is cut all the same (looked at every 50 ms here,
    // once it has its answer: a slow computer needs longer to ask).
    QTcpSocket endless;
    QVERIFY(begin(endless, "Content-Length: 2000000000"));
    m_web->m_net->call([](QHttpServer *s) { s->setStallMs(50); });
    QElapsedTimer t;
    t.start();
    while (endless.state() == QAbstractSocket::ConnectedState && t.elapsed() < 20000)
    {
        endless.write(piece);
        QTest::qWait(10);
    }
    QVERIFY(endless.state() != QAbstractSocket::ConnectedState);
    m_web->m_net->call([](QHttpServer *s) { s->setStallMs(QHttpServer::kStallMs); });
    QTRY_COMPARE(m_web->m_net->call([](QHttpServer *s) { return s->connectionCount(); }), 0);
    QCOMPARE(m_web->m_net->call([](QHttpServer *s) { return s->m_bodiesArriving; }), quint64(0));
    // Anyone else is answered as ever.
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));
}

void WebAccess_Test::aPageThatStallsIsHungUpOn()
{
    startWeb(false);
    const int stall = 400;
    m_web->m_net->call([stall](QHttpServer *s) { s->setStallMs(stall); });
    auto begin = [this](QTcpSocket &s, const QByteArray &bytes) {
        s.connectToHost(QHostAddress::LocalHost, m_port);
        if (!QTest::qWaitFor([&s]() { return s.state() == QAbstractSocket::ConnectedState; }))
            return false;
        s.write(bytes);
        return true;
    };
    // Nothing asked; half a request; a body that never comes; an answer and then nothing.
    QTcpSocket silent, half, bodyless, idle;
    QVERIFY(begin(silent, QByteArray()));
    QVERIFY(begin(half, "GET / HTTP/1.1\r\nHost: 127.0"));
    QVERIFY(begin(bodyless, "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 5000\r\n\r\nxx"));
    QVERIFY(begin(idle, "GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n"));
    // An open page: nothing said for as long as this takes.
    QWebSocket page;
    page.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    QTRY_COMPARE(page.state(), QAbstractSocket::ConnectedState);
    // A show over a slow network: longer than the limit in all, never still.
    const QByteArray body(12 * 20000, ' ');
    QTcpSocket slow;
    QVERIFY(begin(slow, "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: "
                        + QByteArray::number(body.size()) + "\r\n\r\n"));
    QByteArray slowReply;
    for (int at = 0; at < body.size(); at += 20000)
    {
        QTest::qWait(stall / 4);
        slow.write(body.mid(at, 20000));
    }
    QTRY_VERIFY2((slowReply += slow.readAll()).startsWith("HTTP/1.1 200"), slowReply.left(100).constData());

    for (QTcpSocket *s : { &silent, &half, &bodyless, &idle })
        QTRY_COMPARE(s->state(), QAbstractSocket::UnconnectedState);
    QVERIFY(idle.readAll().startsWith("HTTP/1.1 200"));
    QCOMPARE(page.state(), QAbstractSocket::ConnectedState);
    page.close();
    QTRY_COMPARE(m_web->m_net->call([](QHttpServer *s) { return s->m_bodiesArriving; }), quint64(0));
}

void WebAccess_Test::aMessageTooLongClosesThePage()
{
    startWeb(false);
    QWebSocket ws;
    ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    QTRY_COMPARE(ws.state(), QAbstractSocket::ConnectedState);
    // As long as anything a page says, and more
    ws.sendTextMessage(QStringLiteral("QLC+RUN|note|1|") + QString(20000, QLatin1Char('n')));
    QTest::qWait(200);
    QCOMPARE(ws.state(), QAbstractSocket::ConnectedState);
    ws.sendTextMessage(QString(1024 * 1024, QLatin1Char('n')));
    QTRY_COMPARE(ws.state(), QAbstractSocket::UnconnectedState);
    QTRY_COMPARE(int(m_web->m_webSocketsList.size()), 0);
}

void WebAccess_Test::connectionsHaveALimit()
{
    startWeb(false);
    QWebSocket page;
    page.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    QTRY_COMPARE(page.state(), QAbstractSocket::ConnectedState);
    std::vector<std::unique_ptr<QTcpSocket>> many;
    for (int i = 0; i < QHttpServer::kMaxConnections + 30; ++i)
    {
        many.push_back(std::make_unique<QTcpSocket>());
        many.back()->connectToHost(QHostAddress::LocalHost, m_port);
        QTRY_VERIFY(many.back()->state() == QAbstractSocket::ConnectedState);
    }
    QTRY_VERIFY(m_web->m_net->call([](QHttpServer *s) { return s->connectionCount(); }) <= QHttpServer::kMaxConnections);
    // The open page stays, and one more is still answered.
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));
    QCOMPARE(page.state(), QAbstractSocket::ConnectedState);
    page.close();
}

/* Tearing down web access while a WebSocket client is still connected re-enters
   the connection delete (WebAccessBase::~WebAccessBase foreach-deletes each
   conn; the socket's disconnected() drives slotHandleWebSocketClose, which
   deleteLater()s the same conn and mutates m_webSocketsList mid-iteration).
   That happens on every app quit with web access on and a browser open. Runs
   in a child so the crash does not take the suite down; FAILS today. */
void WebAccess_Test::shutdownWithALiveClientIsClean()
{
    HOSTILE_CASE(15000);
    startWeb(false);
    QWebSocket ws;
    QSignalSpy connectedSpy(&ws, &QWebSocket::connected);
    ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    connectedSpy.wait(5000);
    ws.sendTextMessage(QStringLiteral("POLL"));
    QTest::qWait(300);
    /* client still open -- tear the server down under it */
    delete m_web;
    m_web = nullptr;
    QTest::qWait(300);
}

/*****************************************************************************
 * RC8: what this computer may still do, and the new ways in that stay shut
 *****************************************************************************/

static QByteArray loadProjectRequest(const QByteArray &extraHeaders = QByteArray())
{
    const QByteArray body = "\n\r\n<Workspace/>\n\r\n";
    return "POST /loadProject HTTP/1.1\r\nHost: 127.0.0.1\r\n" + extraHeaders +
           "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

/* -w alone (the preference recorded in RC8): the operator at this computer
   still loads a show, runs the console, and so on. */
void WebAccess_Test::withoutAuthThisComputerStillHasFullAccess()
{
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    startWeb(false);
    QSignalSpy spy(m_web, SIGNAL(loadProject(QString)));
    http(loadProjectRequest());
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(wsRoundTrip({ QStringLiteral("GM_VALUE|100") }), QString());
    QTRY_COMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 100);
}

/* A visitor from the network, -w alone: the page and its WebSocket, to look;
   no Grand Master, no channel, no widget. */
void WebAccess_Test::withoutAuthTheNetworkCanLookButNotTouch()
{
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    startWeb(false);
    m_web->m_trustLoopback = false;
    const QByteArray page = http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(page.contains("200"), page.left(200).constData());
    QCOMPARE(wsRoundTrip({ QStringLiteral("GM_VALUE|0"), QStringLiteral("CH|1|255"),
                           QStringLiteral("QLC+CMD|opMode") }), QString());
    QCOMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 255);
}

/* A page on some other site whose name resolves to 127.0.0.1 (DNS
   rebinding) reaches us from loopback, under its own name: it is not this
   computer's operator. */
void WebAccess_Test::aRebindingNameIsNotThisComputer()
{
    startWeb(false);
    QSignalSpy spy(m_web, SIGNAL(loadProject(QString)));
    const QByteArray body = "\n\r\n<Workspace/>\n\r\n";
    http("POST /loadProject HTTP/1.1\r\nHost: evil.example:9999\r\n"
         "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    QTest::qWait(300);
    QCOMPARE(spy.count(), 0);
}

/* A form on another site posting to the console (CSRF) is refused even from
   this computer: its Origin is not ours. */
void WebAccess_Test::aFormOnAnotherSiteCannotLoadAProject()
{
    startWeb(false);
    QSignalSpy spy(m_web, SIGNAL(loadProject(QString)));
    const QByteArray reply = http(loadProjectRequest("Origin: http://evil.example\r\n"));
    QTest::qWait(300);
    QCOMPARE(spy.count(), 0);
    QVERIFY2(reply.contains("403"), reply.left(200).constData());
    // the console's own page (same origin) may
    http(loadProjectRequest(QByteArray("Origin: http://127.0.0.1:") + QByteArray::number(m_port) + "\r\n"));
    QTRY_COMPARE(spy.count(), 1);
}

void WebAccess_Test::aConsoleIsKnownByItsOwnNames()
{
    startWeb(false);
    // A page asking for its WebSocket: its Origin and Host are one name.
    auto open = [this](const QByteArray &name) {
        return http("GET /qlcplusWS HTTP/1.1\r\nHost: " + name + "\r\nOrigin: http://" + name + "\r\n"
                    "Connection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\n"
                    "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n", 1500).left(12);
    };
    const QByteArray port = ":" + QByteArray::number(m_port);
    for (const QByteArray &own : { QByteArray("127.0.0.1"), QByteArray("192.168.1.5"), QByteArray("[fe80::1]"),
                                   QByteArray("localhost"), QByteArray("show-mac"), QByteArray("show-mac.local"),
                                   QByteArray("lights.lan"), QHostInfo::localHostName().toLatin1() })
        QVERIFY2(open(own + port) == "HTTP/1.1 101", own.constData());
    for (const QByteArray &other : { QByteArray("evil.example"), QByteArray("local.example"), QByteArray("127.0.0.1.example"),
                                     QHostInfo::localHostName().toLatin1() + ".example" })
        QVERIFY2(open(other + port) == "HTTP/1.1 403", other.constData());
    // No page of another site may hold this one's in a frame.
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").contains("X-Frame-Options: DENY"));
    QVERIFY(http("GET /config HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").contains("X-Frame-Options: DENY"));
}

/* -wa and no admin yet: this computer creates the first admin -- an admin,
   and nothing else. */
void WebAccess_Test::theFirstAdminComesFromThisComputer()
{
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_first"));
    QVERIFY(QFile(pf).open(QIODevice::WriteOnly));
    startWeb(true, pf);
    // not a lesser account, and nothing else
    QCOMPARE(wsRoundTrip({ QStringLiteral("QLC+AUTH|ADD_USER|vc|pw|10"),
                           QStringLiteral("GM_VALUE|0") }), QString());
    QVERIFY(m_web->m_auth->getUsers().isEmpty());
    QCOMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 255);
    // a name that would be markup in the page is refused
    QCOMPARE(wsRoundTrip({ QStringLiteral("QLC+AUTH|ADD_USER|<b>x</b>|pw|100") }), QString());
    QVERIFY(m_web->m_auth->getUsers().isEmpty());
    // the Users page opens for it (and nothing else would)
    const QByteArray config = http("GET /config HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(config.contains("200") && config.contains("auth-new-username"), config.left(200).constData());
    const QByteArray desk = http("GET /simpleDesk HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QVERIFY2(desk.contains("401"), desk.left(200).constData());
    QCOMPARE(wsRoundTrip({ QStringLiteral("QLC+AUTH|ADD_USER|boss|pw|100") }), QString());
    QTRY_VERIFY(m_web->m_auth->hasAtLeastOneAdmin());
    // from then on, everyone logs in: an anonymous request is a 401
    const QByteArray reply = http(loadProjectRequest());
    QVERIFY2(reply.contains("401"), reply.left(200).constData());
}

/* --web-bind: another address when asked (still loopback here), and the URL
   to give out names it. */
void WebAccess_Test::itListensWhereItIsTold()
{
    m_web = new WebAccess(m_doc, m_vc, m_sd, freePort(), false, QString(), QHostAddress(QStringLiteral("127.0.0.2")));
    if (m_web->listenPort() == 0)
        QSKIP("127.0.0.2 is not a loopback address on this computer");
    QCOMPARE(m_web->listenAddress(), QHostAddress(QStringLiteral("127.0.0.2")));
    QVERIFY2(m_web->url().startsWith(QStringLiteral("http://127.0.0.2:")), qPrintable(m_web->url()));
}

/* QLC+SYS (reboot, halt, network, hotspot, autostart) needs an admin. The
   only one a test can run safely is AUTOSTART none, which deletes the
   autostart show: a VC-only user must not. */
void WebAccess_Test::systemCommandsNeedAnAdmin()
{
#if defined(Q_OS_LINUX)
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_sys"));
    {
        WebAccessAuth auth(QStringLiteral("t"));
        auth.loadPasswordsFile(pf);
        auth.addUser(QStringLiteral("admin"), QStringLiteral("pw"), SUPER_ADMIN_LEVEL);
        auth.addUser(QStringLiteral("vc"), QStringLiteral("pw"), SIMPLE_DESK_AND_VC_LEVEL);
        auth.savePasswordsFile();
    }
    QDir(m_home.path()).mkpath(QStringLiteral(USERQLCPLUSDIR));
    const QString as = m_home.path() + QStringLiteral("/" USERQLCPLUSDIR "/autostart.qxw");
    QFile f(as);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.close();
    startWeb(true, pf);
    WebAccessUser vc(SIMPLE_DESK_AND_VC_LEVEL);
    m_web->handleCommonWebSocketCommand(nullptr, &vc, { QStringLiteral("QLC+SYS"), QStringLiteral("AUTOSTART"),
                                                        QStringLiteral("none") }, QStringLiteral("[t]"), false);
    QVERIFY2(QFile::exists(as), "a non-admin removed the autostart show");
    WebAccessUser none(GUEST_LEVEL);
    m_web->handleCommonWebSocketCommand(nullptr, &none, { QStringLiteral("QLC+SYS"), QStringLiteral("NETWORK") },
                                        QStringLiteral("[t]"), false);
    QVERIFY(QFile::exists(as));
#else
    // QLC+SYS is the Linux/Pi build's only; elsewhere it is not a command.
    startWeb(false);
    WebAccessUser none(GUEST_LEVEL);
    QVERIFY(!m_web->handleCommonWebSocketCommand(nullptr, &none, { QStringLiteral("QLC+SYS"), QStringLiteral("REBOOT") },
                                                 QStringLiteral("[t]"), false));
#endif
}

void WebAccess_Test::aChangedAccountsPagesClose()
{
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_changed"));
    {
        WebAccessAuth auth(QStringLiteral("t"));
        auth.loadPasswordsFile(pf);
        for (const char *name : { "admin", "one", "two", "three" })
            auth.addUser(QLatin1String(name), QStringLiteral("pw"), SUPER_ADMIN_LEVEL);
        auth.savePasswordsFile();
    }
#if defined(Q_OS_UNIX)
    QCOMPARE(int(QFileInfo(pf).permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther)), 0);
#endif
    startWeb(true, pf);
    auto page = [this](const QString &user, QWebSocket &ws) {
        QNetworkRequest req(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
        req.setRawHeader("Authorization", "Basic " + (user.toLatin1() + ":pw").toBase64());
        ws.open(req);
        return QTest::qWaitFor([&ws]() { return ws.state() == QAbstractSocket::ConnectedState; });
    };
    QWebSocket admin, one, two, three;
    QVERIFY(page(QStringLiteral("admin"), admin));
    QVERIFY(page(QStringLiteral("one"), one));
    QVERIFY(page(QStringLiteral("two"), two));
    QVERIFY(page(QStringLiteral("three"), three));
    QTRY_COMPARE(int(m_web->m_webSocketsList.size()), 4);

    admin.sendTextMessage(QStringLiteral("QLC+AUTH|DEL_USER|one"));
    admin.sendTextMessage(QStringLiteral("QLC+AUTH|SET_USER_LEVEL|two|1"));
    admin.sendTextMessage(QStringLiteral("QLC+AUTH|ADD_USER|three|new|100"));
    QTRY_VERIFY(!m_web->m_auth->m_passwords.contains(QStringLiteral("one")));
    for (QWebSocket *ws : { &one, &two, &three })
    {
        ws->sendTextMessage(QStringLiteral("GM_VALUE|0"));
        QTRY_COMPARE(ws->state(), QAbstractSocket::UnconnectedState);
    }
    QCOMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 255);
    // The one who did it is still in.
    admin.sendTextMessage(QStringLiteral("GM_VALUE|100"));
    QTRY_COMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 100);
    admin.close();
}

void WebAccess_Test::wrongPasswordsAreCounted()
{
    const QString pf = m_home.filePath(QStringLiteral("web_passwd_tries"));
    {
        WebAccessAuth auth(QStringLiteral("t"));
        auth.loadPasswordsFile(pf);
        auth.addUser(QStringLiteral("admin"), QStringLiteral("pw"), SUPER_ADMIN_LEVEL);
        auth.savePasswordsFile();
    }
    startWeb(true, pf);
    auto ask = [this](const QByteArray &user) {
        return http("GET /run HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Basic " + user.toBase64() + "\r\n\r\n").left(12);
    };
    // No password at all is a page's first ask, not a guess.
    for (int i = 0; i < WebAccessAuth::kMaxTries + 5; ++i)
        m_web->m_auth->wrongTry(QStringLiteral("192.0.2.7"));       // another computer's are its own
    QCOMPARE(ask("admin:pw"), QByteArray("HTTP/1.1 200"));
    for (int i = 0; i < WebAccessAuth::kMaxTries; ++i)
        QCOMPARE(ask(i % 2 ? "admin:guess" : "nobody:guess"), QByteArray("HTTP/1.1 401"));
    QCOMPARE(ask("admin:pw"), QByteArray("HTTP/1.1 401"));
    m_web->m_auth->m_tries.clear();     // a minute later
    QCOMPARE(ask("admin:pw"), QByteArray("HTTP/1.1 200"));
}

void WebAccess_Test::passwordsAreNotLogged()
{
    static QStringList logged;
    static QMutex loggedLock;
    static QtMessageHandler before = nullptr;
    startWeb(false);
    before = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &msg) {
        QMutexLocker locker(&loggedLock);
        logged << msg;
    });
    const QString failed = wsRoundTrip({ QStringLiteral("QLC+AUTH|ADD_USER|ann|sesame1|100"),
                                         QStringLiteral("QLC+SYS|NOTHING|wlan0|dhcp||||stage|sesame2") });
    qInstallMessageHandler(before);
    QCOMPARE(failed, QString());
    QMutexLocker locker(&loggedLock);
    QVERIFY(!logged.filter(QStringLiteral("QLC+AUTH|ADD_USER")).isEmpty());
    QVERIFY(logged.filter(QStringLiteral("sesame")).isEmpty());
}

/* The upload name is only ever a plain .qxf file name. */
void WebAccess_Test::uploadNamesAreSanitised()
{
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("Par.qxf")), QStringLiteral("Par.qxf"));
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("../../x.qxf")), QStringLiteral("x.qxf"));
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("..\\..\\x.qxf")), QStringLiteral("x.qxf"));
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("/etc/passwd")), QString());
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("../")), QString());
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral(".qxf")), QString());
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("C:x.qxf")), QString());
    QCOMPARE(WebAccessBase::sanitizedFixtureFileName(QStringLiteral("evil.sh")), QString());
}

void WebAccess_Test::networkSettingsAreSingleArguments()
{
#if defined(Q_OS_LINUX)
    InterfaceInfo wlan;
    wlan.devName = QStringLiteral("wlan0");
    wlan.isWireless = true;
    const QString ssid = QStringLiteral("My Show Net");
    const QString pass = QStringLiteral("x y ipv4.method manual");
    const QList<QStringList> cmds = WebAccessNetwork::connectionCommands(
        wlan, true, QStringLiteral("10.0.0.5"), 24, QStringLiteral("10.0.0.1"), ssid, pass);
    QCOMPARE(cmds.count(), 3);
    QCOMPARE(cmds.at(0), QStringList({ "con", "add", "con-name", "qlcpluswlan0", "ifname", "wlan0",
                                        "type", "wifi", "ssid", ssid,
                                        "ip4", "10.0.0.5/24", "gw4", "10.0.0.1" }));
    QCOMPARE(cmds.at(1).last(), pass);
    QCOMPARE(cmds.at(1).count(), 7);
    QCOMPARE(cmds.at(2), QStringList({ "con", "up", "qlcpluswlan0" }));

    const QList<QStringList> hot = WebAccessNetwork::hotspotCommands(ssid, pass);
    for (const QStringList &args : hot)
    {
        QVERIFY2(!args.contains(QStringLiteral("manual")), qPrintable(args.join(' ')));
        QVERIFY2(!args.contains(QStringLiteral("\"My")), qPrintable(args.join(' ')));
    }
    QVERIFY(hot.at(1).endsWith(ssid));
    bool psk = false;
    for (const QStringList &args : hot)
        psk = psk || (args.contains(QStringLiteral("802-11-wireless-security.psk")) && args.last() == pass);
    QVERIFY(psk);
#else
    QSKIP("the Pi's network page (nmcli) is Linux only");
#endif
}


/*****************************************************************************
 * Many clients (docs/performance.md, "Keeping it fast": the "web" point)
 *****************************************************************************/

QList<QWebSocket *> WebAccess_Test::openClients(int n, QVector<int> *got)
{
    QList<QWebSocket *> clients;
    got->fill(0, n);
    for (int i = 0; i < n; ++i)
    {
        QWebSocket *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
        connect(ws, &QWebSocket::textMessageReceived, this, [got, i](const QString &m) {
            if (m.startsWith(QLatin1String("FUNCTION|")))
                ++(*got)[i];
        });
        ws->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
        clients << ws;
    }
    QElapsedTimer t;
    t.start();
    auto allOpen = [&clients]() {
        for (QWebSocket *ws : clients)
            if (ws->state() != QAbstractSocket::ConnectedState)
                return false;
        return true;
    };
    while (!allOpen() && t.elapsed() < 10000)
        QTest::qWait(10);
    // ...and the server has every one of them (its side of the upgrade)
    while (m_web->m_webSocketsList.size() < n && t.elapsed() < 10000)
        QTest::qWait(10);
    return clients;
}

/* Fifty phones on the show's page: a cue that starts and stops functions
   reaches every one of them, every change, in order. */
void WebAccess_Test::fiftyClientsGetEveryChange()
{
    startWeb(false);
    const int n = 50, changes = 40;
    QVector<int> got;
    QList<QWebSocket *> clients = openClients(n, &got);
    QCOMPARE(int(m_web->m_webSocketsList.size()), n);
    for (int i = 0; i < changes; ++i)
    {
        if (i % 2)
            m_web->slotFunctionStopped(quint32(i / 2));
        else
            m_web->slotFunctionStarted(quint32(i / 2));
    }
    QTRY_VERIFY_WITH_TIMEOUT(std::all_of(got.cbegin(), got.cend(), [changes](int g) { return g >= changes; }), 10000);
    for (int g : got)
        QCOMPARE(g, changes);
    for (QWebSocket *ws : clients)
    {
        ws->close();
        ws->deleteLater();
    }
}

/* One text message as a page sends it (RFC 6455: masked), under 126 bytes */
static QByteArray maskedTextFrame(const QByteArray &text)
{
    const QByteArray mask = QByteArrayLiteral("\x01\x02\x03\x04");
    QByteArray frame = QByteArrayLiteral("\x81");
    frame += char(0x80 | text.size());
    frame += mask;
    for (int i = 0; i < text.size(); ++i)
        frame += char(text.at(i) ^ mask.at(i & 3));
    return frame;
}

/* Pages stuck in a loop, asking without waiting for an answer: everything
   queued for this thread is delivered before its timers and keys, so GO had
   no turn for as long as they went on, and for as long again after. */
void WebAccess_Test::pagesThatNeverPauseLeaveTheConsoleAlive()
{
    for (int i = 0; i < 10; ++i)
        m_doc->addFunction(new Scene(m_doc));
    startWeb(false);
    QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));
    const auto rules = qScopeGuard([]() { QLoggingCategory::setFilterRules(QString()); });

    const QByteArray asks = maskedTextFrame(QByteArrayLiteral("QLC+API|getFunctionsList")).repeated(20);

    const int forMs = 1500;
    std::atomic<int> on { 2 };
    std::atomic<int> opened { 0 };
    std::vector<std::thread> pages;
    for (int i = 0; i < 2; ++i)
        pages.emplace_back([&, port = m_port]() {
            QElapsedTimer t;
            t.start();
            // One too far behind is closed, and opens again as a page does.
            while (t.elapsed() < forMs)
            {
                QTcpSocket page;
                page.connectToHost(QHostAddress::LocalHost, port);
                page.write("GET /qlcplusWS HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                           "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
                if (page.waitForReadyRead(5000) && page.readAll().startsWith("HTTP/1.1 101"))
                    ++opened;
                while (t.elapsed() < forMs && page.state() == QAbstractSocket::ConnectedState)
                {
                    page.write(asks);
                    while (page.bytesToWrite() > 0 && t.elapsed() < forMs && page.waitForBytesWritten(50)) {}
                    page.readAll();
                }
                page.abort();
            }
            --on;
        });
    int turns = 0;
    qint64 longest = 0;
    QElapsedTimer all, since;
    all.start();
    since.start();
    QEventLoop loop;
    QTimer tick;
    connect(&tick, &QTimer::timeout, &loop, [&]() {
        longest = qMax(longest, since.restart());
        ++turns;
        if (on.load() == 0)
            loop.quit();
    });
    tick.start(10);
    loop.exec();
    const qint64 took = all.elapsed();
    for (std::thread &p : pages)
        p.join();
    const QString what = QString("%1 turns in %2 ms, the longest wait %3 ms, %4 pages opened")
                                 .arg(turns).arg(took).arg(longest).arg(opened.load());
    if (qEnvironmentVariableIsSet("QLC_WEB_TURNS"))
        qInfo().noquote() << what;
    QVERIFY2(opened.load() >= 2, qPrintable(what));
    // A third of what a free thread has. (6 in 1.5 s before; some 140 now.)
    QVERIFY2(turns >= forMs / 30, qPrintable(what));
}

/* Each message was an event of its own to this thread, all of them delivered
   before a key: on a slower computer that alone kept GO waiting, whatever
   was answered. It is woken once, and finds them in line. */
void WebAccess_Test::whatPagesSendWhileTheConsoleIsBusyWakesItOnce()
{
    const int n = 3000;
    startWeb(false);
    QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));
    const auto rules = qScopeGuard([]() { QLoggingCategory::setFilterRules(QString()); });
    QTcpSocket page;
    page.connectToHost(QHostAddress::LocalHost, m_port);
    QTRY_COMPARE_WITH_TIMEOUT(page.state(), QAbstractSocket::ConnectedState, 5000);
    page.write("GET /qlcplusWS HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
    QTRY_VERIFY_WITH_TIMEOUT(page.bytesAvailable() > 0, 5000);
    QVERIFY(page.readAll().startsWith("HTTP/1.1 101"));

    struct Wakes : QObject
    {
        int n = 0;
        bool eventFilter(QObject *, QEvent *e) override
        {
            n += e->type() == QEvent::MetaCall ? 1 : 0;
            return false;
        }
    } wakes;
    m_web->installEventFilter(&wakes);

    // Busy from here: no event of this thread's is delivered until they are all in.
    page.write(maskedTextFrame(QByteArrayLiteral("QLC+API|getFunctionType|999999")).repeated(n));
    while (page.bytesToWrite() > 0)
        QVERIFY(page.waitForBytesWritten(5000));
    QThread::msleep(500);
    QCOMPARE(wakes.n, 0);

    const QByteArray answer = QByteArrayLiteral("QLC+API|getFunctionType|Undefined");
    int answered = 0;
    QByteArray got;
    connect(&page, &QTcpSocket::readyRead, this, [&]() {
        got += page.readAll();
        answered = got.count(answer);
    });
    QTRY_COMPARE_WITH_TIMEOUT(answered, n, 20000);
    // More only where some came in after the first were answered.
    QVERIFY2(wakes.n >= 1 && wakes.n < 100, qPrintable(QString("woken %1 times for %2").arg(wakes.n).arg(n)));
    m_web->removeEventFilter(&wakes);
}

/* More than one turn's worth at once: all of it answered, in the order it
   was sent, and the page's close after it. */
void WebAccess_Test::whatAPageSendsIsAnsweredInOrder()
{
    const int n = 3000;
    QList<quint32> ids;
    for (int i = 0; i < 20; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->setName(QString("Scene %1").arg(i));
        m_doc->addFunction(s);
        ids << s->id();
    }
    startWeb(false);
    QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));
    const auto rules = qScopeGuard([]() { QLoggingCategory::setFilterRules(QString()); });
    QVector<int> none;
    QWebSocket *ws = openClients(1, &none).first();
    QStringList got;
    connect(ws, &QWebSocket::textMessageReceived, this, [&got](const QString &m) { got << m; });
    for (int i = 0; i < n; ++i)
        ws->sendTextMessage(QStringLiteral("QLC+API|getFunctionType|%1").arg(i % 3 == 0 ? ids.at(i % 20) : 999999));
    QTRY_COMPARE_WITH_TIMEOUT(int(got.size()), n, 20000);
    for (int i = 0; i < n; ++i)
        QCOMPARE(got.at(i), QStringLiteral("QLC+API|getFunctionType|%1").arg(i % 3 == 0 ? "Scene" : "Undefined"));
    ws->close();
    QTRY_COMPARE_WITH_TIMEOUT(int(m_web->m_webSocketsList.size()), 0, 5000);
    ws->deleteLater();
}

/* A phone out of the Wi-Fi's reach closes nothing and takes nothing: what
   was sent to it piled up in memory until the system gave it up. */
void WebAccess_Test::aPhoneThatTakesNothingIsLetGo()
{
    startWeb(false);
    QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));
    const auto rules = qScopeGuard([]() { QLoggingCategory::setFilterRules(QString()); });
    QTcpSocket phone;
    phone.setReadBufferSize(1024);
    phone.connectToHost(QHostAddress::LocalHost, m_port);
    QTRY_COMPARE_WITH_TIMEOUT(phone.state(), QAbstractSocket::ConnectedState, 5000);
    phone.write("GET /qlcplusWS HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
    QTRY_COMPARE_WITH_TIMEOUT(int(m_web->m_webSocketsList.size()), 1, 5000);
    QVector<int> none;
    QWebSocket *other = nullptr;
    {
        // One that does read stays, whatever is sent.
        QUrl url(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port));
        other = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
        other->open(url);
        QTRY_COMPARE_WITH_TIMEOUT(int(m_web->m_webSocketsList.size()), 2, 5000);
    }
    const QString big(512 * 1024, QLatin1Char('x'));
    for (int i = 0; i < 80 && m_web->m_webSocketsList.size() > 1; ++i)
    {
        for (QHttpConnection *conn : std::as_const(m_web->m_webSocketsList))
            conn->webSocketWrite(big);
        QTest::qWait(10);
    }
    QTRY_COMPARE_WITH_TIMEOUT(int(m_web->m_webSocketsList.size()), 1, 2000);
    QCOMPARE(other->state(), QAbstractSocket::ConnectedState);
    other->close();
    other->deleteLater();
}

/* Report only (QLC_PERF_REPORT, as engine/test/hotpath): this thread's CPU
   for one change sent to 50 clients -- what a function starting costs the
   show's own thread with a crew's phones watching. */
void WebAccess_Test::cpuPerBroadcast()
{
    startWeb(false);
    const int n = 50;
    QVector<int> got;
    QList<QWebSocket *> clients = openClients(n, &got);
    QCOMPARE(int(m_web->m_webSocketsList.size()), n);
    const bool reporting = !qEnvironmentVariableIsEmpty("QLC_PERF_REPORT");
    const int scale = qMax(1, qEnvironmentVariableIntValue("QLC_PERF_REPS"));
    const int reps = reporting ? 200 * scale : 1;
    auto cpu = []() -> qint64 {
#if defined(Q_OS_UNIX) && defined(CLOCK_THREAD_CPUTIME_ID)
        struct timespec ts;
        if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
            return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
        static QElapsedTimer wall;
        if (!wall.isValid())
            wall.start();
        return wall.nsecsElapsed();
    };
    double best = -1;
    quint32 fid = 0;
    for (int b = 0; b < (reporting ? 5 : 1); ++b)
    {
        const qint64 from = cpu();
        for (int i = 0; i < reps; ++i)
            m_web->slotFunctionStarted(fid++ % 64);
        const double per = double(cpu() - from) / reps;
        if (best < 0 || per < best)
            best = per;
        QTest::qWait(50);                   // let the clients read it
    }
    qInfo().noquote() << QString("web_broadcast_50clients %1 ns").arg(best, 0, 'f', 0);
    const QString report = qEnvironmentVariable("QLC_PERF_REPORT");
    if (!report.isEmpty())
    {
        QFile f(report);
        QVERIFY2(f.open(QIODevice::Append | QIODevice::Text), qPrintable(report));
        QTextStream out(&f);
        out << "web_broadcast_50clients," << QString::number(best, 'f', 1) << "\n";
    }
    for (QWebSocket *ws : clients)
    {
        ws->close();
        ws->deleteLater();
    }
}

QTEST_MAIN(WebAccess_Test)

/*****************************************************************************
 * WebAccessAuth on its own
 *****************************************************************************/

static QString sha(QCryptographicHash::Algorithm a, const QString &text)
{
    return QCryptographicHash::hash(text.toUtf8(), a).toHex();
}

void WebAccess_Test::passwordFileFormats()
{
    /* username:passwordHash[:level[:hashType[:salt]]]: a bare name and
       hash is an admin with an unsalted SHA-256 (htpasswd-like files
       written by hand), the rest as given. */
    const QString path = m_home.filePath("formats_passwd");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    f.write(QString("alice:%1\n"
                    "not a line\n"
                    "\n"
                    "bob:%2:10\n"
                    "carol:%3:20:sha1:pepper\n"
                    "dave:%4:1:md5:s\n"
                    "erin:%5:1:whirlpool:s\n"
                    "bob:%6:1\n")
            .arg(sha(QCryptographicHash::Sha256, "a-pass"),
                 sha(QCryptographicHash::Sha256, "b-pass"),
                 sha(QCryptographicHash::Sha1, "c-passpepper"),
                 sha(QCryptographicHash::Md5, "d-passs"),
                 sha(QCryptographicHash::Sha1, "e-passs"),
                 sha(QCryptographicHash::Sha256, "b-new")).toUtf8());
    f.close();

    WebAccessAuth auth("QLC+");
    QVERIFY(!auth.loadPasswordsFile(m_home.filePath("no_such_passwd")));
    QVERIFY(auth.getUsers().isEmpty());
    QVERIFY(!auth.hasAtLeastOneAdmin());

    QVERIFY(auth.loadPasswordsFile(path));
    QMap<QString, WebAccessUser> users;
    for (const WebAccessUser &u : auth.getUsers())
        users.insert(u.username, u);
    QCOMPARE(users.keys(), QStringList({ "alice", "bob", "carol", "dave", "erin" }));
    QCOMPARE(int(users["alice"].level), int(SUPER_ADMIN_LEVEL));
    QCOMPARE(users["alice"].hashType, QString("sha256"));
    QVERIFY(users["alice"].passwordSalt.isEmpty());
    QCOMPARE(int(users["bob"].level), 1);                  // the later line wins
    QCOMPARE(int(users["carol"].level), 20);
    QCOMPARE(users["carol"].passwordSalt, QString("pepper"));
    QVERIFY(auth.hasAtLeastOneAdmin());

    QVERIFY(auth.verifyPassword("a-pass", users["alice"]));
    QVERIFY(!auth.verifyPassword("a-pas", users["alice"]));
    QVERIFY(auth.verifyPassword("b-new", users["bob"]));
    QVERIFY(!auth.verifyPassword("b-pass", users["bob"]));
    QVERIFY(auth.verifyPassword("c-pass", users["carol"]));
    QVERIFY(auth.verifyPassword("d-pass", users["dave"]));
    // An unknown hash type is taken as SHA-1
    QVERIFY(auth.verifyPassword("e-pass", users["erin"]));

    // Only an admin is an admin
    auth.deleteUser("alice");
    QVERIFY(!auth.hasAtLeastOneAdmin());
    QVERIFY(auth.setUserLevel("dave", SUPER_ADMIN_LEVEL));
    QVERIFY(auth.hasAtLeastOneAdmin());
}

void WebAccess_Test::passwordFileRoundTrip()
{
    const QString path = m_home.filePath("roundtrip_passwd");
    QFile::remove(path);

    WebAccessAuth auth("QLC+");
    QVERIFY(!auth.loadPasswordsFile(path));         // not there yet: remembered
    auth.addUser("admin", "s3cret:with:colons", SUPER_ADMIN_LEVEL);
    auth.addUser("desk", "deskpw", SIMPLE_DESK_AND_VC_LEVEL);
    auth.addUser("gone", "x", VC_ONLY_LEVEL);
    auth.deleteUser("gone");
    auth.deleteUser("never-was");
    QVERIFY(!auth.setUserLevel("never-was", VC_ONLY_LEVEL));
    QVERIFY(auth.setUserLevel("desk", VC_ONLY_LEVEL));
    QVERIFY(auth.savePasswordsFile());
#ifdef Q_OS_UNIX
    // Its owner's only: a new file, and one that others could read
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup
                                          | QFileDevice::ReadOther | QFileDevice::WriteOther;
    QCOMPARE(QFile::permissions(path) & others, QFileDevice::Permissions());
    QVERIFY(QFile::setPermissions(path, QFile::permissions(path) | QFileDevice::ReadGroup | QFileDevice::ReadOther));
    QVERIFY(auth.savePasswordsFile());
    QCOMPARE(QFile::permissions(path) & others, QFileDevice::Permissions());
#endif

    // Salted per user: one password, two users, two hashes
    auth.addUser("twin1", "same", VC_ONLY_LEVEL);
    auth.addUser("twin2", "same", VC_ONLY_LEVEL);
    WebAccessUser t1, t2;
    for (const WebAccessUser &u : auth.getUsers())
    {
        if (u.username == "twin1") t1 = u;
        if (u.username == "twin2") t2 = u;
    }
    QCOMPARE(t1.passwordSalt.size(), 32);
    QVERIFY(QRegularExpression("^[0-9a-f]{32}$").match(t1.passwordSalt).hasMatch());
    QVERIFY(t1.passwordSalt != t2.passwordSalt);
    QVERIFY(t1.passwordHash != t2.passwordHash);
    QCOMPARE(t1.hashType, QString("sha256"));

    WebAccessAuth again("QLC+");
    QVERIFY(again.loadPasswordsFile(path));
    QMap<QString, WebAccessUser> users;
    for (const WebAccessUser &u : again.getUsers())
        users.insert(u.username, u);
    QCOMPARE(users.keys(), QStringList({ "admin", "desk" }));
    QCOMPARE(int(users["admin"].level), int(SUPER_ADMIN_LEVEL));
    QCOMPARE(int(users["desk"].level), int(VC_ONLY_LEVEL));
    QVERIFY(again.verifyPassword("s3cret:with:colons", users["admin"]));
    QVERIFY(again.verifyPassword("deskpw", users["desk"]));
    QVERIFY(!again.verifyPassword("deskpw", users["admin"]));

    // Nowhere to write
    WebAccessAuth nowhere("QLC+");
    nowhere.loadPasswordsFile(m_home.filePath("no/such/dir/passwd"));
    nowhere.addUser("admin", "x", SUPER_ADMIN_LEVEL);
    QVERIFY(!nowhere.savePasswordsFile());
    QVERIFY(!QFile::exists(m_home.filePath("no/such/dir/passwd")));
}

void WebAccess_Test::basicAuthChecksTheCredentials()
{
    WebAccessAuth auth("QLC+ test");
    QHttpRequest req(nullptr);
    QHttpResponse res(nullptr, 0, true);   // no server: nothing is written

    auto ask = [&](const QByteArray &authorization) {
        HeaderHash h;
        if (!authorization.isNull())
            h.insert("authorization", authorization);
        req.m_headers = h;
        res.m_headers.clear();
        return auth.authenticateRequest(&req, &res);
    };
    auto basic = [](const QString &userPass) {
        return QByteArray("Basic ") + userPass.toUtf8().toBase64();
    };

    // No admin yet: nobody is anybody, whatever they send
    auth.addUser("guest", "pw", VC_ONLY_LEVEL);
    WebAccessUser u = ask(basic("guest:pw"));
    QVERIFY(u.username.isEmpty());
    QCOMPARE(int(u.level), int(GUEST_LEVEL));

    auth.addUser("admin", "pa:ss", SUPER_ADMIN_LEVEL);

    // Asked for, with the realm
    u = ask(QByteArray());
    QVERIFY(u.username.isEmpty());
    QCOMPARE(int(u.level), int(GUEST_LEVEL));
    QCOMPARE(res.m_headers.value("WWW-Authenticate"), QString("Basic realm=\"QLC+ test\""));

    QVERIFY(ask("Bearer abc").username.isEmpty());
    QVERIFY(ask(basic("admin")).username.isEmpty());          // no colon
    QVERIFY(ask(basic("admin:pa")).username.isEmpty());       // wrong
    QVERIFY(ask(basic("admin:pa:sss")).username.isEmpty());
    QVERIFY(ask(basic("nobody:pa:ss")).username.isEmpty());
    QVERIFY(ask(basic(":pa:ss")).username.isEmpty());
    QVERIFY(ask(basic("guest:")).username.isEmpty());

    // The password is everything after the first colon
    u = ask(basic("admin:pa:ss"));
    QCOMPARE(u.username, QString("admin"));
    QCOMPARE(int(u.level), int(SUPER_ADMIN_LEVEL));
    u = ask(basic("guest:pw"));
    QCOMPARE(u.username, QString("guest"));
    QCOMPARE(int(u.level), int(VC_ONLY_LEVEL));
}

/*****************************************************************************
 * The show's own web access
 *****************************************************************************/

static QByteArray saveEngine(Doc *doc)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    w.writeStartDocument();
    doc->saveXML(&w);
    w.writeEndDocument();
    return xml;
}

static bool loadEngine(Doc *doc, const QByteArray &xml)
{
    doc->clearContents();
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    return doc->loadXML(r, false);
}

void WebAccess_Test::theShowSettingRoundTrips()
{
    ShowWebAccess *web = m_doc->webAccess();
    QVERIFY(web != nullptr);
    QVERIFY(!web->isEnabled());
    QCOMPARE(web->port(), 9999);

    m_doc->resetModified();
    web->setEnabled(true);
    QVERIFY(m_doc->isModified());
    web->setPort(8123);
    web->setNetwork(true);
    web->setLogin(true);

    const QByteArray xml = saveEngine(m_doc);
    QVERIFY2(xml.contains("<WebAccess Enabled=\"1\" Port=\"8123\" Network=\"1\" Login=\"1\"/>"), xml.constData());

    QVERIFY(loadEngine(m_doc, xml));
    QVERIFY(web->isEnabled());
    QCOMPARE(web->port(), 8123);
    QVERIFY(web->network());
    QVERIFY(web->login());

    // Off but on another port: kept, so turning it back on finds the port.
    web->setEnabled(false);
    web->setNetwork(false);
    web->setLogin(false);
    const QByteArray off = saveEngine(m_doc);
    QVERIFY2(off.contains("<WebAccess Enabled=\"0\" Port=\"8123\"/>"), off.constData());
    QVERIFY(loadEngine(m_doc, off));
    QVERIFY(!web->isEnabled());
    QCOMPARE(web->port(), 8123);
}

void WebAccess_Test::anOldShowLoadsWithItOff()
{
    ShowWebAccess *web = m_doc->webAccess();

    // A new show saves nothing: an old show's file is what it was.
    const QByteArray fresh = saveEngine(m_doc);
    QVERIFY2(!fresh.contains("<WebAccess"), fresh.constData());

    // A show that had it on, then one (QLC+ 4, or older) without it.
    web->setEnabled(true);
    web->setPort(8124);
    const QByteArray old("<?xml version=\"1.0\"?><Engine><InputOutputMap/></Engine>");
    QVERIFY(loadEngine(m_doc, old));
    QVERIFY(!web->isEnabled());
    QCOMPARE(web->port(), 9999);
    QVERIFY(!web->network());
    QVERIFY(!web->login());

    // Its element among others: the rest of the show still loads after it.
    const QByteArray mixed("<?xml version=\"1.0\"?><Engine><WebAccess Enabled=\"1\" Port=\"8125\"/>"
                           "<Bus ID=\"0\"><Name>X</Name></Bus><ShutterAutoOpen Enabled=\"0\"/></Engine>");
    QVERIFY(loadEngine(m_doc, mixed));
    QVERIFY(web->isEnabled());
    QCOMPARE(web->port(), 8125);
}

void WebAccess_Test::phonesGetUsableAddressesShowNetworkFirst()
{
    using LA = NetworkRoute::LocalAddress;
    // dink's interfaces, as the bench found them.
    const QList<LA> list = {
        { QStringLiteral("lo0"), QHostAddress(QStringLiteral("127.0.0.1")), 8 },
        { QStringLiteral("en7"), QHostAddress(QStringLiteral("192.168.11.17")), 32 },
        { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.17")), 24 },
        { QStringLiteral("en1"), QHostAddress(QStringLiteral("192.168.20.103")), 24 },
        { QStringLiteral("en9"), QHostAddress(QStringLiteral("169.254.3.4")), 16 },
        { QStringLiteral("utun3"), QHostAddress(QStringLiteral("10.8.0.2")), 24, true },
        { QStringLiteral("vlan0"), QHostAddress(QStringLiteral("172.18.2.17")), 24 },
    };
    NetworkRoute::setResolverForTest([list]() { return list; }, [](const QHostAddress &) {
        return QHostAddress(QStringLiteral("192.168.1.17"));      // the default route
    });
    auto restore = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    ShowWebAccess *web = m_doc->webAccess();
    // No show network: the default route's first.
    QCOMPARE(web->usableAddresses(), QStringList({ QStringLiteral("192.168.1.17"), QStringLiteral("192.168.20.103"),
                                                   QStringLiteral("172.18.2.17") }));
    // The rig network set (Connections ▸ Devices): it first.
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    QCOMPARE(web->usableAddresses(), QStringList({ QStringLiteral("172.18.2.17"), QStringLiteral("192.168.1.17"),
                                                   QStringLiteral("192.168.20.103") }));
    QCOMPARE(web->phoneHost(), QStringLiteral("172.18.2.17"));
    // Picked by hand, kept with the show; an unusable pick is not used.
    web->setPhoneAddress(QStringLiteral("192.168.20.103"));
    QCOMPARE(web->phoneHost(), QStringLiteral("192.168.20.103"));
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    const QByteArray xml = saveEngine(m_doc);
    QVERIFY(xml.contains("PhoneAddress=\"192.168.20.103\""));
    QVERIFY(xml.contains("Reach=\"Show\""));
    QVERIFY(loadEngine(m_doc, xml));
    QCOMPARE(web->phoneAddress(), QStringLiteral("192.168.20.103"));
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkOnly);
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    web->setPhoneAddress(QStringLiteral("192.168.11.17"));              // a /32: not usable
    web->setReach(ShowWebAccess::AllNetworks);
    QCOMPARE(web->phoneHost(), QStringLiteral("172.18.2.17"));
    // Where it listens.
    web->setNetwork(false);
    QCOMPARE(web->bindHost(), QStringLiteral("127.0.0.1"));
    web->setNetwork(true);
    QCOMPARE(web->bindHost(), QStringLiteral("0.0.0.0"));
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QCOMPARE(web->bindHost(), QStringLiteral("172.18.2.17"));
    QCOMPARE(web->phoneHost(), QStringLiteral("172.18.2.17"));        // the phones go where it listens
    // No address on the show network: it cannot listen there (said, not widened).
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("10.40.0.0/16") });
    QVERIFY(web->bindHost().isEmpty());
    WebAccessController ctl(m_doc, m_vc, m_sd);
    web->setPort(freePort());
    QTRY_COMPARE(web->state(), ShowWebAccess::Failed);
    QVERIFY(ctl.server() == nullptr);
    QVERIFY2(web->message().contains(QStringLiteral("show network")), qPrintable(web->message()));
    m_doc->inputOutputMap()->setRigNetworks(QStringList());
    web->setEnabled(false);
}

void WebAccess_Test::aCrewNetworkIsSavedAsItsSubnetAndFoundHere()
{
    using LA = NetworkRoute::LocalAddress;
    // The show host: house Wi-Fi, the rig (Art-Net) and the crew VLAN on a NIC of its own.
    QList<LA> list = {
        { QStringLiteral("lo0"), QHostAddress(QStringLiteral("127.0.0.1")), 8 },
        { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.17")), 24 },
        { QStringLiteral("vlan0"), QHostAddress(QStringLiteral("172.18.2.17")), 24 },
        { QStringLiteral("en7"), QHostAddress(QStringLiteral("10.20.0.1")), 24 },
        { QStringLiteral("utun3"), QHostAddress(QStringLiteral("10.8.0.2")), 24, true },
    };
    NetworkRoute::setResolverForTest([&list]() { return list; }, [](const QHostAddress &) {
        return QHostAddress(QStringLiteral("192.168.1.17"));      // the default route
    });
    auto restore = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    ShowWebAccess *web = m_doc->webAccess();

    // The picker's list: every interface a phone could reach, with its address and subnet.
    const QList<ShowWebAccess::Interface> ifs = ShowWebAccess::networkInterfaces();
    QCOMPARE(ifs.count(), 3);
    QCOMPARE(ifs.at(2).name, QStringLiteral("en7"));
    QCOMPARE(ifs.at(2).ip, QStringLiteral("10.20.0.1"));
    QCOMPARE(ifs.at(2).prefix, 24);
    QCOMPARE(ifs.at(2).network, QStringLiteral("10.20.0.0/24"));

    // Automatic (a new show): as before -- nothing saved, the QRs on the default route's address.
    QVERIFY(web->crewNetwork().isEmpty());
    QVERIFY(!web->crewNetworkMissing());
    QVERIFY(web->crewNetworkSentence().isEmpty());
    QCOMPARE(web->qrHost(), QStringLiteral("192.168.1.17"));
    QCOMPARE(web->phoneBaseUrl(), QStringLiteral("http://192.168.1.17:9999"));
    web->turnOnForPhones();
    QCOMPARE(web->bindHost(), QStringLiteral("0.0.0.0"));       // no show network: every network, testing
    QVERIFY(web->crewListenHost().isEmpty());
    // ... and every phone gets every page then: the Crew tab says so.
    QVERIFY2(web->everyPhoneSentence().contains(QStringLiteral("every phone on any network gets every page")),
             qPrintable(web->everyPhoneSentence()));
    QVERIFY(!saveEngine(m_doc).contains("CrewNetwork"));
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    QCOMPARE(web->bindHost(), QStringLiteral("172.18.2.17"));
    QCOMPARE(web->phoneBaseUrl(), QStringLiteral("http://172.18.2.17:9999"));
    QVERIFY(web->everyPhoneSentence().isEmpty());

    // Picked: kept as the subnet, whatever address of it was given; a bad one changes nothing.
    web->setCrewNetwork(QStringLiteral("10.20.0.1/24"));
    QCOMPARE(web->crewNetwork(), QStringLiteral("10.20.0.0/24"));
    web->setCrewNetwork(QStringLiteral("not a network"));
    web->setCrewNetwork(QStringLiteral("10.20.0.1"));           // no prefix: not a subnet
    QCOMPARE(web->crewNetwork(), QStringLiteral("10.20.0.0/24"));
    QCOMPARE(web->crewNetworkHost(), QStringLiteral("10.20.0.1"));
    QVERIFY(!web->crewNetworkMissing());
    // The QRs (crew and spotters) use its address; the server listens there too, phone pages only.
    QCOMPARE(web->qrHost(), QStringLiteral("10.20.0.1"));
    QCOMPARE(web->phoneBaseUrl(), QStringLiteral("http://10.20.0.1:9999"));
    QVERIFY(!web->phoneHostOffShowNetwork());
    QCOMPARE(web->bindHost(), QStringLiteral("172.18.2.17"));    // the other pages: where they were
    QCOMPARE(web->crewListenHost(), QStringLiteral("10.20.0.1"));
    QCOMPARE(web->phoneOnlyNetwork(), QStringLiteral("10.20.0.0/24"));
    QVERIFY2(web->reachSentence().contains(QStringLiteral("also from the crew network (10.20.0.0/24)")),
             qPrintable(web->reachSentence()));
    // Off the rig: the crew network's address alone, never every network.
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("192.0.2.0/24") });
    QCOMPARE(web->bindHost(), QStringLiteral("10.20.0.1"));
    QVERIFY(web->crewListenHost().isEmpty());
    QVERIFY(!web->testingOnAllNetworks());
    QVERIFY(web->everyPhoneSentence().isEmpty());              // the crew phones are kept to their pages
    // A crew network inside a show network (or equal to it) is a conflict too: its phones would be
    // show peers with every page (VC, /config, DMX) while the tabs said "phone pages only". Not used:
    // said in red, no QR, nothing listened on, no rule -- as when the show network sits inside it.
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("10.0.0.0/8") });
    QCOMPARE(web->crewNetworkConflict(), QStringLiteral("10.0.0.0/8"));
    QVERIFY(web->crewNetworkUnusable());
    QVERIFY(web->phoneOnlyNetwork().isEmpty());
    QVERIFY(web->qrHost().isEmpty());
    QVERIFY(web->crewListenHost().isEmpty());
    QVERIFY(web->crewNoQrReason().startsWith(QStringLiteral("No QR")));
    QVERIFY2(web->crewNetworkSentence().contains(QStringLiteral("overlaps the show network 10.0.0.0/8")),
             qPrintable(web->crewNetworkSentence()));
    QVERIFY2(!web->crewNetworkSentence().contains(QStringLiteral("crew and spotter pages only")),
             qPrintable(web->crewNetworkSentence()));
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("10.20.0.0/24") });   // equal
    QCOMPARE(web->crewNetworkConflict(), QStringLiteral("10.20.0.0/24"));
    QVERIFY(web->crewNetworkUnusable());
    QVERIFY(web->qrHost().isEmpty());
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    QVERIFY(!web->crewNetworkUnusable());
    // Refused at entry, whichever way round: the show network inside it, it inside the show network, equal.
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.16.0.0/12")));
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.18.2.0/25")));
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.18.2.0/24")));
    QCOMPARE(web->crewNetwork(), QStringLiteral("10.20.0.0/24"));
    QCOMPARE(web->showNetworkOverlapping(QStringLiteral("172.16.0.0/12")), QStringLiteral("172.18.2.0/24"));
    QCOMPARE(web->showNetworkOverlapping(QStringLiteral("172.18.2.128/25")), QStringLiteral("172.18.2.0/24"));
    QVERIFY(web->showNetworkOverlapping(QStringLiteral("172.18.3.0/24")).isEmpty());
    // And one the show networks grew into since is not used: said, no QR, nothing listened on, no rule.
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("10.20.0.0/25") });
    QCOMPARE(web->crewNetworkConflict(), QStringLiteral("10.20.0.0/25"));
    QVERIFY(web->crewNetworkUnusable());
    QVERIFY(!web->crewNetworkMissing());
    QVERIFY(web->qrHost().isEmpty());
    QVERIFY(web->phoneBaseUrl().isEmpty());
    QVERIFY(web->crewListenHost().isEmpty());
    QVERIFY(web->phoneOnlyNetwork().isEmpty());
    QVERIFY2(web->crewNetworkSentence().contains(QStringLiteral("overlaps the show network 10.20.0.0/25")),
             qPrintable(web->crewNetworkSentence()));
    QVERIFY(web->crewNoQrReason().startsWith(QStringLiteral("No QR")));
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    QVERIFY(!web->crewNetworkUnusable());

    // Saved with the show as the subnet, not the interface's name.
    const QByteArray xml = saveEngine(m_doc);
    QVERIFY2(xml.contains("CrewNetwork=\"10.20.0.0/24\""), xml.constData());
    QVERIFY(!xml.contains("en7"));
    web->setCrewNetwork(QString());
    QVERIFY(web->crewNetwork().isEmpty());

    // Opened on another computer: its crew NIC has another name and address, on the same subnet.
    list = {
        { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.30")), 24 },
        { QStringLiteral("en12"), QHostAddress(QStringLiteral("10.20.0.50")), 24 },
    };
    QVERIFY(loadEngine(m_doc, xml));
    QCOMPARE(web->crewNetwork(), QStringLiteral("10.20.0.0/24"));
    QCOMPARE(web->crewNetworkHost(), QStringLiteral("10.20.0.50"));
    QCOMPARE(web->phoneBaseUrl(), QStringLiteral("http://10.20.0.50:9999"));

    // Opened where there is no crew network (or its cable is out): said, and no address for a QR.
    list = { { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.30")), 24 } };
    QSignalSpy status(web, SIGNAL(statusChanged()));
    web->checkCrewNetwork();
    QCOMPARE(status.count(), 1);                    // gone: the tabs are told
    web->checkCrewNetwork();
    QCOMPARE(status.count(), 1);                    // once
    QVERIFY(web->crewNetworkMissing());
    QVERIFY(web->crewNetworkHost().isEmpty());
    QVERIFY(web->qrHost().isEmpty());
    QVERIFY(web->phoneBaseUrl().isEmpty());
    QCOMPARE(web->crewNetworkSentence(), QStringLiteral("The crew network 10.20.0.0/24 is not on this computer: phones "
                                                        "cannot reach their pages, and no QR is shown."));
    // Away from both: Automatic's testing fallback, as before.
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("192.0.2.0/24") });
    QCOMPARE(web->bindHost(), QStringLiteral("0.0.0.0"));
    m_doc->inputOutputMap()->setRigNetworks(QStringList());
    web->setEnabled(false);
}

void WebAccess_Test::showNetworkOnlyListensThereAndOnThisComputer()
{
    // A real, usable address of this computer, and its network as the show's.
    QString address;
    int prefix = -1;
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
        if (a.ip.protocol() == QAbstractSocket::IPv4Protocol && !a.ip.isLoopback() && !a.ip.isLinkLocal()
            && !a.tunnel && a.prefix > 0 && a.prefix < 32)
        {
            address = a.ip.toString();
            prefix = a.prefix;
            break;
        }
    if (address.isEmpty())
        QSKIP("No usable network address on this computer");
    m_doc->inputOutputMap()->setRigNetworks({ NetworkRoute::networkOf(QHostAddress(address), prefix) });
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(50);        // All networks again is a widening: two looks
    const int port = freePort();
    web->setPort(port);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    web->setEnabled(true);
    QTRY_VERIFY(ctl.server() != nullptr);
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    QCOMPARE(web->bindHost(), address);
    // This computer still reaches it on 127.0.0.1.
    m_port = quint16(port);
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));
    // All networks again: every address.
    web->setReach(ShowWebAccess::AllNetworks);
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->listenAddress() == QHostAddress(QHostAddress::AnyIPv4));
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
    m_doc->inputOutputMap()->setRigNetworks(QStringList());
}

/* Re-binding in place keeps the open pages: a closed listener's port binds
   again with its connections still open. Should a platform refuse that bind,
   the controller restarts the server (every page closed) and these checks
   say so; asserted everywhere, Windows included (its CI is the proof). */
static const bool kRebindsInPlace = true;

/* A test binary that cannot open its own computer's network address: macOS's
   Local Network privacy holds an unsigned program's connections there (a
   gate host, brm, 2026-12-05: still connecting after 5 s), or a firewall. */
static const char *kOwnAddressUnreachable =
    "This computer cannot reach its own network address (Local Network privacy or a firewall)";

/* This computer's first usable network address (not loopback, link-local,
   a VPN or a /32), with its prefix; empty when it has none. */
static QString firstUsableAddress(int *prefix)
{
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
        if (a.ip.protocol() == QAbstractSocket::IPv4Protocol && !a.ip.isLoopback() && !a.ip.isLinkLocal()
            && !a.tunnel && a.prefix > 0 && a.prefix < 32)
        {
            *prefix = a.prefix;
            return a.ip.toString();
        }
    return QString();
}

void WebAccess_Test::autoReachIsTheShowNetworkWhenThere()
{
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    ShowWebAccess *web = m_doc->webAccess();
    const QString house = QStringLiteral("192.168.1.20");
    const QString show = QStringLiteral("172.18.2.10");
    const QStringList rig { QStringLiteral("172.18.2.0/24") };
    const QString any = QStringLiteral("0.0.0.0");

    // At home: the house Wi-Fi only, the show's rig network known.
    ShowWebAccess::setTestNetworks({ house }, rig);
    // Phones on (Hazards, crew stations): on, reachable, the show network when there.
    web->turnOnForPhones();
    QVERIFY(web->isEnabled() && web->network());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QCOMPARE(web->bindHost(), any);
    QVERIFY(web->testingOnAllNetworks());
    QVERIFY(!web->showNetworkOnlyNow());
    QCOMPARE(web->reachSentence(), QStringLiteral("No show network: reachable from every network, for testing."));
    QCOMPARE(web->phoneHost(), house);

    // Plugged into the show network: there only.
    ShowWebAccess::setTestNetworks({ house, show }, rig);
    QCOMPARE(web->bindHost(), show);
    QVERIFY(web->showNetworkOnlyNow());
    QVERIFY(!web->testingOnAllNetworks());
    QCOMPARE(web->reachSentence(), QStringLiteral("Reachable from the show network only (172.18.2.0/24)."));
    QCOMPARE(web->phoneHost(), show);
    // A pick on the house Wi-Fi never takes it off the show network.
    web->setPhoneAddress(house);
    QCOMPARE(web->bindHost(), show);
    QCOMPARE(web->phoneHost(), show);
    web->setPhoneAddress(QString());

    // Unplugged again: every network again.
    ShowWebAccess::setTestNetworks({ house }, rig);
    QCOMPARE(web->bindHost(), any);

    // A show set to the show network only keeps it: Phones on never widens it.
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    web->turnOnForPhones();
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkOnly);
    QVERIFY(web->bindHost().isEmpty());
    QVERIFY(web->reachSentence().contains(QStringLiteral("no address on it")));
    // All networks: Phones on narrows it to the show network when there.
    web->setReach(ShowWebAccess::AllNetworks);
    web->turnOnForPhones();
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);

    // Saved with the show as Reach="Auto", and read back.
    const QByteArray xml = saveEngine(m_doc);
    QVERIFY2(xml.contains("Reach=\"Auto\""), xml.constData());
    web->setReach(ShowWebAccess::AllNetworks);
    QVERIFY(loadEngine(m_doc, xml));
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    /* Files of other builds: none (older): all networks; "Show": the show network only; a value this
       build does not know (a later build's): its default, all networks -- what a build before "Auto"
       makes of this one's. */
    const QList<QPair<QByteArray, ShowWebAccess::Reach>> files {
        { QByteArray(), ShowWebAccess::AllNetworks },
        { QByteArray(" Reach=\"Show\""), ShowWebAccess::ShowNetworkOnly },
        { QByteArray(" Reach=\"Auto\""), ShowWebAccess::ShowNetworkWhenThere },
        { QByteArray(" Reach=\"Later\""), ShowWebAccess::AllNetworks },
    };
    for (const auto &f : files)
    {
        const QByteArray file = "<?xml version=\"1.0\"?><Engine><WebAccess Enabled=\"1\" Port=\"9999\" Network=\"1\""
                                + f.first + "/></Engine>";
        QVERIFY(loadEngine(m_doc, file));
        QCOMPARE(web->reach(), f.second);
    }

    // Every network for testing while phones are on: the footer is told, once each time.
    QSignalSpy said(web, SIGNAL(notice(QString)));
    const QString anyUrl = QStringLiteral("http://<this computer's address>:9999/");
    web->setReach(ShowWebAccess::ShowNetworkWhenThere);
    web->setStatus(ShowWebAccess::Running, anyUrl);
    QCOMPARE(said.count(), 0);                      // phones off: nothing to say
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    QVERIFY(web->phonesOn());
    web->setStatus(ShowWebAccess::Running, anyUrl);
    QCOMPARE(said.count(), 1);
    QVERIFY(said.first().first().toString().contains(QStringLiteral("every network, for testing")));
    web->setStatus(ShowWebAccess::Running, anyUrl);
    QCOMPARE(said.count(), 1);                      // once
    ShowWebAccess::setTestNetworks({ house, show }, rig);
    web->setStatus(ShowWebAccess::Running, QStringLiteral("http://172.18.2.10:9999/"));
    QCOMPARE(said.count(), 1);                      // on the show network: nothing
    ShowWebAccess::setTestNetworks({ house }, rig);
    web->setStatus(ShowWebAccess::Running, anyUrl);
    QCOMPARE(said.count(), 2);                      // fell back again: said again
    web->setStatus(ShowWebAccess::Off, QString());
}

void WebAccess_Test::aShowWithPhonesOnNeverAnswersFromEveryNetwork()
{
    ShowWebAccess *web = m_doc->webAccess();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    // Built at home: phones on, web access on All networks.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != OutputRuleKeeper::kNoSpotter);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::AllNetworks);
    const QByteArray atHome = saveEngine(m_doc);
    QVERIFY2(!atHome.contains("Reach="), atHome.constData());

    // Opened at the venue: the show network when there, said once in the footer.
    QSignalSpy said(web, SIGNAL(notice(QString)));
    QVERIFY(loadEngine(m_doc, atHome));
    QVERIFY(web->phonesOn());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QCOMPARE(said.count(), 1);
    QVERIFY2(said.first().first().toString().contains(QStringLiteral("Phones are on")),
             qPrintable(said.first().first().toString()));
    // Moved again by hand: the next Apply (followPhones) moves it back, and says so.
    web->setReach(ShowWebAccess::AllNetworks);
    QVERIFY(web->followPhones());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QCOMPARE(said.count(), 2);

    // Show network only is never touched.
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY(loadEngine(m_doc, saveEngine(m_doc)));
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkOnly);
    QVERIFY(!web->followPhones());
    QCOMPARE(said.count(), 2);

    // Phones off: All networks stays what it was.
    plan = k->spotterPlan();
    plan.phones = false;
    QVERIFY(k->setSpotterPlan(plan));
    web->setReach(ShowWebAccess::AllNetworks);
    QVERIFY(loadEngine(m_doc, saveEngine(m_doc)));
    QVERIFY(!web->phonesOn());
    QCOMPARE(web->reach(), ShowWebAccess::AllNetworks);
    QCOMPARE(said.count(), 2);
}

void WebAccess_Test::autoReachMovesTheServerWithTheShowNetwork()
{
    int prefix = -1;
    const QString address = firstUsableAddress(&prefix);
    if (address.isEmpty())
        QSKIP("No usable network address on this computer");
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    // A rig network this computer is not on (TEST-NET-1): testing at home.
    const QStringList away { QStringLiteral("192.0.2.0/24") };
    ShowWebAccess::setTestNetworks({ address }, away);
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(50);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr);
    QCOMPARE(ctl.server()->listenAddress(), QHostAddress(QHostAddress::AnyIPv4));
    QCOMPARE(web->state(), ShowWebAccess::Running);
    WebAccess *server = ctl.server();
    // A spotter's phone already on what becomes the show network, at this computer's real address.
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    QWebSocket *onShow = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    onShow->open(QUrl(QStringLiteral("ws://%1:%2/qlcplusWS").arg(address).arg(port)));
    (void)QTest::qWaitFor([onShow]() { return onShow->state() == QAbstractSocket::ConnectedState; }, 5000);
    if (onShow->state() != QAbstractSocket::ConnectedState)
        QSKIP(kOwnAddressUnreachable);
    onShow->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    onShow->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    onShow->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    beatOn(onShow, false);
    QTRY_VERIFY(k->spotterPhoneHere(sl));

    // Plugged into the show network: there only (and this computer), the same server.
    ShowWebAccess::setTestNetworks({ address }, { NetworkRoute::networkOf(QHostAddress(address), prefix) });
    QTRY_COMPARE(ctl.server() != nullptr ? ctl.server()->listenAddress().toString() : QString(), address);
    if (!kRebindsInPlace)
        server = ctl.server();
    QCOMPARE(ctl.server(), server);
    QCOMPARE(web->url(), QStringLiteral("http://%1:%2/").arg(address).arg(port));
    QCOMPARE(int(server->listenPort()), port);
    m_port = quint16(port);
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));
    qInfo("Q437 re-bind on this platform: %s", ctl.server() == server ? "in place" : "restarted");
    // The page that came in on the show network's address stays, still there.
    if (kRebindsInPlace)
    {
        QCOMPARE(onShow->state(), QAbstractSocket::ConnectedState);
        QTest::qWait(2 * int(WebAccessSpotter::PresenceMs));
        QVERIFY(k->spotterPhoneHere(sl));
    }

    /* Unplugged. Nothing widens it at once: not apply() (a setting changed, a show loaded) and not
       the first look; the second look running does. */
    ctl.setNetworkCheckInterval(3600 * 1000);
    ShowWebAccess::setTestNetworks({ address }, away);
    ctl.apply();
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    ctl.checkNetworks();
    QTest::qWait(50);
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    // Back before the second look (a blip): nothing changes.
    ShowWebAccess::setTestNetworks({ address }, { NetworkRoute::networkOf(QHostAddress(address), prefix) });
    ctl.checkNetworks();
    ShowWebAccess::setTestNetworks({ address }, away);
    ctl.checkNetworks();
    QTest::qWait(50);
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    ctl.checkNetworks();
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->listenAddress() == QHostAddress(QHostAddress::AnyIPv4));
    if (kRebindsInPlace)
    {
        QCOMPARE(ctl.server(), server);
        QCOMPARE(onShow->state(), QAbstractSocket::ConnectedState);
    }
    QCOMPARE(web->state(), ShowWebAccess::Running);
    dropPage(onShow);

    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aPageFromAnotherNetworkIsClosedWhenTheShowNetworkComes()
{
    int prefix = -1;
    const QString address = firstUsableAddress(&prefix);
    if (address.isEmpty())
        QSKIP("No usable network address on this computer");
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    // A CO2 jet that SL pyro holds from their phone, fired by the second cue.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    QVERIFY(m_doc->addFixture(jet));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("CO2 jet"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(jet->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    runShow();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList list = st->productions().first().lists.first();
    ShowTree::Target t;
    t.groups << g->id();
    QVERIFY(st->setTargetLook(list.cues.at(1).id, t, st->lookForPalette(full->id())));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->setSpotterOf(jet->id(), QStringLiteral("SL pyro")));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(sr != OutputRuleKeeper::kNoSpotter);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));

    // Testing at home: the rig network is not here, so every network. The looks are made by hand.
    ShowWebAccess::setTestNetworks({ address }, { QStringLiteral("192.0.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(3600 * 1000);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr);
    QCOMPARE(ctl.server()->listenAddress(), QHostAddress(QHostAddress::AnyIPv4));

    // A spotter's phone page at @p host, on @p spotter, PIN given.
    auto phone = [this, port](const QString &host, const QString &spotter, QStringList *heard) {
        QWebSocket *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
        connect(ws, &QWebSocket::textMessageReceived, this, [heard](const QString &m) { heard->append(m); });
        ws->open(QUrl(QStringLiteral("ws://%1:%2/qlcplusWS").arg(host).arg(port)));
        QElapsedTimer t;
        t.start();
        while (ws->state() != QAbstractSocket::ConnectedState && t.elapsed() < 5000)
            QTest::qWait(10);
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
        ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|") + spotter);
        return ws;
    };
    QStringList heardHouse, heardDesk;
    QWebSocket *houseWifi = phone(address, QStringLiteral("SL pyro"), &heardHouse);
    if (houseWifi->state() != QAbstractSocket::ConnectedState)
        QSKIP(kOwnAddressUnreachable);
    QWebSocket *onShow = phone(QStringLiteral("127.0.0.1"), QStringLiteral("SR pyro"), &heardDesk);
    QCOMPARE(onShow->state(), QAbstractSocket::ConnectedState);
    QTRY_VERIFY(heardAn(heardHouse, QStringLiteral("RUN|pin|ok")));
    // SL pyro holds from the house Wi-Fi; SR pyro's page beats.
    houseWifi->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(houseWifi, true);
    beatOn(onShow, false);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    QTRY_VERIFY(k->spotterPhoneHere(sr));
    // A plain page request from the house Wi-Fi, still open (its headers not finished).
    QTcpSocket plain;
    plain.connectToHost(QHostAddress(address), quint16(port));
    QTRY_COMPARE(plain.state(), QAbstractSocket::ConnectedState);
    plain.write("GET / HTTP/1.1\r\nHost: show\r\n");
    QTest::qWait(50);
    WebAccess *server = ctl.server();

    /* The show network appears. Here it is loopback's -- the one second address every computer has --
       so the pages that came in on this computer's network address are the ones from another network. */
    ShowWebAccess::setTestNetworks({ QStringLiteral("127.0.0.1") }, { QStringLiteral("127.0.0.0/8") });
    ctl.apply();
    QVERIFY(ctl.server() != nullptr && ctl.server()->listenAddress().isLoopback());
    // Let go of at once, before any close handshake: no hold is left on a page from another network.
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // Whatever it still says is not read: its hold and beats change nothing.
    houseWifi->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTest::qWait(300);
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // Both closed: it joins again on the show network.
    QTRY_COMPARE(houseWifi->state(), QAbstractSocket::UnconnectedState);
    QTRY_COMPARE(plain.state(), QAbstractSocket::UnconnectedState);
    if (kRebindsInPlace)
    {
        QCOMPARE(ctl.server(), server);
        QVERIFY2(web->message().contains(QStringLiteral("another network")), qPrintable(web->message()));
        // The page on the show network stays, still there.
        QCOMPARE(onShow->state(), QAbstractSocket::ConnectedState);
        QTest::qWait(2 * int(WebAccessSpotter::PresenceMs));
        QVERIFY(k->spotterPhoneHere(sr));
    }
    /* Nothing answers on that other network now: a page asked for there gets no reply. (Refused here;
       CI's macOS runner has something that takes the connection and then drops it, so "connected"
       alone proves nothing: the reply is what counts.) */
    QTcpSocket again;
    QByteArray reply;
    connect(&again, &QTcpSocket::connected, &again, [&again]() {
        again.write("GET / HTTP/1.1\r\nHost: show\r\n\r\n");
    });
    connect(&again, &QTcpSocket::readyRead, &again, [&again, &reply]() { reply += again.readAll(); });
    again.connectToHost(QHostAddress(address), quint16(port));
    (void)QTest::qWaitFor([&again]() { return again.state() == QAbstractSocket::UnconnectedState; }, 3000);
    QTest::qWait(200);
    QVERIFY2(!reply.contains("HTTP/"), reply.constData());

    dropPage(houseWifi);
    dropPage(onShow);
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aFailedStartIsTriedAgain()
{
    QTcpServer holder;
    QVERIFY(holder.listen(QHostAddress::LocalHost, 0));
    const int port = holder.serverPort();
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(50);
    web->setPort(port);
    web->setEnabled(true);
    QTRY_COMPARE(web->state(), ShowWebAccess::Failed);
    // Said in the status line, with the retry.
    QVERIFY2(web->message().contains(QStringLiteral("Trying again")), qPrintable(web->message()));
    // The port freed: it starts by itself, no setting changed.
    holder.close();
    QTRY_COMPARE(web->state(), ShowWebAccess::Running);
    QVERIFY(ctl.server() != nullptr);
    QCOMPARE(int(ctl.server()->listenPort()), port);
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aLeftOverWideningIsForgotten()
{
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    // The show network is loopback's here (every computer has it); "away" is TEST-NET-1.
    const QStringList here { QStringLiteral("127.0.0.1") };
    const QStringList show { QStringLiteral("127.0.0.0/8") };
    const QStringList away { QStringLiteral("192.0.2.0/24") };
    ShowWebAccess::setTestNetworks(here, show);
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(3600 * 1000);
    web->setPort(freePort());
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->listenAddress().isLoopback());

    /* The show network goes; two looks confirm the widening, but a show is loaded through the web
       page first (that apply() keeps the server as it is and returns early). */
    ShowWebAccess::setTestNetworks(here, away);
    ctl.checkNetworks();
    ctl.checkNetworks();
    emit ctl.server()->loadProject(QString());
    QTest::qWait(50);
    QVERIFY(ctl.server()->listenAddress().isLoopback());

    // Back on the show network (a blip): nothing to do, nothing applied.
    ShowWebAccess::setTestNetworks(here, show);
    // The show network goes; a setting or a show load applies: nothing widens it without two looks.
    ShowWebAccess::setTestNetworks(here, away);
    ctl.apply();
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    ctl.checkNetworks();
    QTest::qWait(50);
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    ctl.checkNetworks();
    QTRY_VERIFY(ctl.server()->listenAddress() == QHostAddress(QHostAddress::AnyIPv4));

    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aSpottersHoldKeepsItOffEveryNetwork()
{
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    // A CO2 jet that SL pyro holds from their phone, fired by the second cue.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    QVERIFY(m_doc->addFixture(jet));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("CO2 jet"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(jet->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    runShow();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList list = st->productions().first().lists.first();
    ShowTree::Target t;
    t.groups << g->id();
    QVERIFY(st->setTargetLook(list.cues.at(1).id, t, st->lookForPalette(full->id())));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->setSpotterOf(jet->id(), QStringLiteral("SL pyro")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));

    // On the show network (loopback's here); "away" is TEST-NET-1.
    const QStringList here { QStringLiteral("127.0.0.1") };
    const QStringList away { QStringLiteral("192.0.2.0/24") };
    ShowWebAccess::setTestNetworks(here, { QStringLiteral("127.0.0.0/8") });
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(3600 * 1000);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->listenAddress().isLoopback());

    // SL pyro holds from their phone.
    QStringList heard;
    QWebSocket *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(ws, &QWebSocket::textMessageReceived, this, [&heard](const QString &m) { heard.append(m); });
    ws->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(port)));
    QTRY_COMPARE(ws->state(), QAbstractSocket::ConnectedState);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(ws, true);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));

    // The show network goes while it holds: look after look, never wider; the status says why.
    ShowWebAccess::setTestNetworks(here, away);
    for (int i = 0; i < 4; ++i)
    {
        ctl.checkNetworks();
        QTest::qWait(20);
    }
    ctl.apply();
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    QVERIFY2(web->message().contains(QStringLiteral("spotter's phone")), qPrintable(web->message()));

    // Let go: still not for a while (their hold may have lapsed only because their Wi-Fi went).
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    beatOn(ws, false);
    QTRY_VERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    ctl.checkNetworks();
    ctl.checkNetworks();
    QTest::qWait(50);
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    // That while over: two looks running widen it.
    ctl.setHoldQuietMs(0);
    ctl.checkNetworks();
    QTest::qWait(50);
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    ctl.checkNetworks();
    QTRY_VERIFY(ctl.server()->listenAddress() == QHostAddress(QHostAddress::AnyIPv4));

    // Held again, then web access turned off: let go of at once, not a lease later.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(ws, true);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    web->setEnabled(false);
    ctl.apply();
    QVERIFY(ctl.server() == nullptr);
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    dropPage(ws);
}

void WebAccess_Test::aPageFromOutsideTheShowNetworkIsRefused()
{
    // Whom a page is served to: the show networks and this computer, or anyone.
    const QList<QPair<QHostAddress, int>> rig { QHostAddress::parseSubnet(QStringLiteral("172.18.2.0/24")) };
    QVERIFY(QHttpServer::peerAllowed(QHostAddress(QStringLiteral("172.18.2.40")), rig));
    QVERIFY(QHttpServer::peerAllowed(QHostAddress(QStringLiteral("::ffff:172.18.2.40")), rig));
    QVERIFY(QHttpServer::peerAllowed(QHostAddress(QStringLiteral("127.0.0.1")), rig));
    QVERIFY(QHttpServer::peerAllowed(QHostAddress(QStringLiteral("::1")), rig));
    QVERIFY(!QHttpServer::peerAllowed(QHostAddress(QStringLiteral("192.168.1.30")), rig));
    QVERIFY(!QHttpServer::peerAllowed(QHostAddress(QStringLiteral("172.18.3.40")), rig));
    QVERIFY(QHttpServer::peerAllowed(QHostAddress(QStringLiteral("192.168.1.30")), {}));

    int prefix = -1;
    const QString address = firstUsableAddress(&prefix);
    if (address.isEmpty())
        QSKIP("No usable network address on this computer");
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    const QString net = NetworkRoute::networkOf(QHostAddress(address), prefix);
    // Two show networks at first (no rig network set: the patches' networks, a house WLED's too).
    const QString other = QStringLiteral("192.0.2.0/24");
    ShowWebAccess::setTestNetworks({ address }, { net, other });
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(3600 * 1000);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr);
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    WebAccess *server = ctl.server();
    // On the show network's address: pages from the show networks only.
    QCOMPARE(ctl.server()->peerNetworks().count(), 2);
    // The rig network set to the one: where it listens is the same, whom it serves follows.
    ShowWebAccess::setTestNetworks({ address }, { net });
    ctl.checkNetworks();
    QCOMPARE(ctl.server(), server);
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    const QList<QPair<QHostAddress, int>> served = ctl.server()->peerNetworks();
    QCOMPARE(served.count(), 1);
    QVERIFY(served.first() == QHostAddress::parseSubnet(net));
    // And on apply() too (a setting changed): the other network back, then gone again.
    ShowWebAccess::setTestNetworks({ address }, { net, other });
    ctl.apply();
    QCOMPARE(ctl.server()->peerNetworks().count(), 2);
    ShowWebAccess::setTestNetworks({ address }, { net });
    ctl.apply();
    QCOMPARE(ctl.server()->peerNetworks().count(), 1);

    // A page here (this computer's own address: on the show network).
    QWebSocket *page = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    page->open(QUrl(QStringLiteral("ws://%1:%2/qlcplusWS").arg(address).arg(port)));
    (void)QTest::qWaitFor([page]() { return page->state() == QAbstractSocket::ConnectedState; }, 5000);
    if (page->state() != QAbstractSocket::ConnectedState)
        QSKIP(kOwnAddressUnreachable);
    QTest::qWait(200);
    QCOMPARE(page->state(), QAbstractSocket::ConnectedState);

    /* The show network is another one now (as a page from the house Wi-Fi sees it): the open page
       goes, and a new one gets no reply. */
    ctl.server()->setPeerNetworks({ QHostAddress::parseSubnet(QStringLiteral("192.0.2.0/24")) });
    QVERIFY(ctl.server()->dropConnectionsNotOn({ QHostAddress(address) }) >= 1);
    QTRY_COMPARE(page->state(), QAbstractSocket::UnconnectedState);
    QTcpSocket again;
    QByteArray reply;
    connect(&again, &QTcpSocket::connected, &again, [&again]() {
        again.write("GET / HTTP/1.1\r\nHost: show\r\n\r\n");
    });
    connect(&again, &QTcpSocket::readyRead, &again, [&again, &reply]() { reply += again.readAll(); });
    again.connectToHost(QHostAddress(address), quint16(port));
    (void)QTest::qWaitFor([&again]() { return again.state() == QAbstractSocket::UnconnectedState; }, 3000);
    QTest::qWait(200);
    QVERIFY2(!reply.contains("HTTP/"), reply.constData());
    // This computer itself always may.
    m_port = quint16(port);
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));

    page->deleteLater();
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aPageFromTheCrewNetworkGetsThePhonePagesOnly()
{
    // What a page on the crew network may send: its own page's commands, the spotter's PIN among them.
    QVERIFY(WebAccess::phonePageCommand(QStringLiteral("QLC+SPOT|hold|1")));
    QVERIFY(WebAccess::phonePageCommand(QStringLiteral("QLC+SPOT|pin|4321")));
    QVERIFY(WebAccess::phonePageCommand(QStringLiteral("QLC+CREW|ack|12")));
    // Never the Run page's PIN: its tries and lockout are the operator's.
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("QLC+RUN|pin|4321")));
    // What the log may show of a command: never the secret in it.
    for (const char *secret : { "QLC+RUN|pin|4321", "QLC+RUN|at|120|pin|4321", "QLC+SPOT|pin|4321",
                                "QLC+SPOT|pair|a|1|4321", "QLC+AUTH|ADD_USER|me|4321|3" })
        QVERIFY2(!WebAccess::loggable(QString::fromLatin1(secret)).contains(QStringLiteral("4321")), secret);
    QCOMPARE(WebAccess::loggable(QStringLiteral("QLC+RUN|at|120|go")), QStringLiteral("QLC+RUN|at|120|go"));
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("QLC+RUN|go")));
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("QLC+CMD|opMode")));
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("QLC+FOCUS|hello")));
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("12|255")));           // a VC slider
    QVERIFY(!WebAccess::phonePageCommand(QStringLiteral("GM_VALUE|0")));

    // Who is a phone: the crew network, never a show network, this computer or loopback; IPv6 fails closed.
    {
        auto net = [](const char *cidr) { return QHostAddress::parseSubnet(QString::fromLatin1(cidr)); };
        auto ip = [](const char *a) { return QHostAddress(QString::fromLatin1(a)); };
        QHttpServer srv;
        QVERIFY(!srv.phoneOnlyPeer(ip("10.20.0.50")));
        QVERIFY(!srv.phoneOnlyPeer(ip("2001:db8::5")));            // no crew network: nobody
        srv.setPeerNetworks({ net("172.18.2.0/24"), net("10.20.0.0/24") }, { net("10.20.0.0/24") },
                            { net("172.18.2.0/24"), net("10.20.0.1/32") });
        QVERIFY(srv.phoneOnlyPeer(ip("10.20.0.50")));
        QVERIFY(srv.phoneOnlyPeer(ip("::ffff:10.20.0.50")));
        QVERIFY(!srv.phoneOnlyPeer(ip("10.20.0.1")));               // this computer's own crew address
        QVERIFY(!srv.phoneOnlyPeer(ip("127.0.0.1")));
        QVERIFY(!srv.phoneOnlyPeer(ip("::1")));
        QVERIFY(!srv.phoneOnlyPeer(ip("172.18.2.40")));
        QVERIFY(!srv.phoneOnlyPeer(ip("192.168.1.30")));
        QVERIFY(srv.phoneOnlyPeer(ip("2001:db8::5")));             // cannot be placed: phone pages only
        QVERIFY(srv.phoneOnlyPeer(ip("fe80::1")));
        QCOMPARE(srv.peerNetworks().count(), 2);
        QCOMPARE(srv.phoneOnlyNetworks().count(), 1);
        // A crew network holding a show network: the show network's pages are checked first.
        srv.setPeerNetworks({}, { net("10.0.0.0/8") }, { net("10.1.2.0/24") });
        QVERIFY(!srv.phoneOnlyPeer(ip("10.1.2.5")));
        QVERIFY(srv.phoneOnlyPeer(ip("10.9.9.9")));
        // The rule the network thread's fast path checks first: a phone page's own commands only.
        QVERIFY(QHttpServer::phoneOnlyPeer(ip("10.9.9.9"), { net("10.0.0.0/8") }, { net("10.1.2.0/24") }));
        QVERIFY(!QHttpServer::phoneOnlyPeer(ip("10.1.2.5"), { net("10.0.0.0/8") }, { net("10.1.2.0/24") }));
        QVERIFY(QHttpServer::phonePageText(QStringLiteral("QLC+SPOT|beat|1")));
        QVERIFY(QHttpServer::phonePageText(QStringLiteral("QLC+CREW|beat")));
        QVERIFY(!QHttpServer::phonePageText(QStringLiteral("QLC+RUN|pin|4321")));
        QVERIFY(!QHttpServer::phonePageText(QStringLiteral("QLC+CMD|opMode")));
        QVERIFY(!QHttpServer::phonePageText(QStringLiteral("SPOT|beat|1")));
    }

    int prefix = -1;
    const QString address = firstUsableAddress(&prefix);
    if (address.isEmpty())
        QSKIP("No usable network address on this computer");
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    const QString crewNet = NetworkRoute::networkOf(QHostAddress(address), prefix);
    // The rig network is elsewhere; this computer's real address is on the crew network.
    ShowWebAccess::setTestNetworks({ address }, { QStringLiteral("192.0.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    QVERIFY(web->setCrewNetwork(crewNet));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(3600 * 1000);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr);
    // On the crew network's address, never every network; the crew network served, phone pages only.
    QCOMPARE(ctl.server()->listenAddress().toString(), address);
    QCOMPARE(ctl.server()->phoneOnlyNetworks().count(), 1);
    QVERIFY(ctl.server()->phoneOnlyNetworks().first() == QHostAddress::parseSubnet(crewNet));
    bool served = false;
    for (const QPair<QHostAddress, int> &n : ctl.server()->peerNetworks())
        served = served || n == QHostAddress::parseSubnet(crewNet);
    QVERIFY(served);
    // This computer's own address on it is this computer: every page.
    QVERIFY(!ctl.server()->phoneOnlyPeer(QHostAddress(address)));

    auto ask = [&address, port](const QByteArray &request) {
        QTcpSocket s;
        QByteArray reply;
        connect(&s, &QTcpSocket::connected, &s, [&s, &request]() { s.write(request); });
        connect(&s, &QTcpSocket::readyRead, &s, [&s, &reply]() { reply += s.readAll(); });
        s.connectToHost(QHostAddress(address), quint16(port));
        (void)QTest::qWaitFor([&reply]() { return reply.contains("\r\n\r\n"); }, 5000);
        return reply;
    };
    auto get = [&ask](const QByteArray &path) { return ask("GET " + path + " HTTP/1.1\r\nHost: show\r\n\r\n"); };
    const QByteArray own = get("/");
    if (own.isEmpty())
        QSKIP(kOwnAddressUnreachable);
    QVERIFY2(own.startsWith("HTTP/1.1 200"), own.left(200).constData());

    // A phone on the crew network (this computer's address no longer exempt, as a phone's is not).
    ctl.server()->setPeerNetworks(ctl.server()->peerNetworks(), { QHostAddress::parseSubnet(crewNet) }, {});
    QVERIFY(ctl.server()->phoneOnlyPeer(QHostAddress(address)));
    for (const QByteArray &path : { QByteArray("/crew"), QByteArray("/spotter"), QByteArray("/crew?w=x&c=1&t=y"),
                                    QByteArray("/calls"), QByteArray("/calls?w=x") })
    {
        const QByteArray reply = get(path);
        QVERIFY2(reply.startsWith("HTTP/1.1 200"), (path + ": " + reply.left(200)).constData());
    }
    // The plain address: a button for each of those, and no way to the others.
    {
        const QByteArray plain = get("/");
        QVERIFY2(plain.startsWith("HTTP/1.1 200"), plain.left(200).constData());
        const QString page = WebAccessHome::html(WebAccessHome::CrewNetwork);
        for (const char *there : { "href=\"/crew\"", "href=\"/spotter\"", "href=\"/calls\"" })
            QVERIFY2(page.contains(QLatin1String(there)), there);
        QCOMPARE(page.count(QStringLiteral("href=")), 3);
        QVERIFY(plain.contains("Content-Length: " + QByteArray::number(page.toUtf8().size())));
    }
    // Nothing else: the VC, the Run page, the rest, and the same in disguise.
    for (const QByteArray &path : { QByteArray("/virtualConsole"), QByteArray("/run"), QByteArray("/simpleDesk"),
                                    QByteArray("/focus"), QByteArray("/config"), QByteArray("/crew/../config"),
                                    QByteArray("/qlcplusWS?x"), QByteArray("/CREW"), QByteArray("/%2e%2e/config"),
                                    QByteArray("/%63onfig"), QByteArray("/spotter/x"), QByteArray("/calls/x") })
    {
        const QByteArray reply = get(path);
        QVERIFY2(reply.startsWith("HTTP/1.1 403"), (path + ": " + reply.left(200)).constData());
    }
    const QByteArray post = ask("POST /crew HTTP/1.1\r\nHost: show\r\nContent-Length: 0\r\n\r\n");
    QVERIFY2(post.startsWith("HTTP/1.1 403"), post.left(200).constData());
    // This computer itself still gets everything.
    m_port = quint16(port);
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));

    // Its socket: the phone pages' own commands only, in order.
    QStringList heard;
    QWebSocket *phone = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(phone, &QWebSocket::textMessageReceived, this, [&heard](const QString &m) { heard.append(m); });
    phone->open(QUrl(QStringLiteral("ws://%1:%2/qlcplusWS").arg(address).arg(port)));
    QTRY_COMPARE(phone->state(), QAbstractSocket::ConnectedState);
    QSignalSpy mode(ctl.server(), SIGNAL(toggleDocMode()));
    phone->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    phone->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    phone->sendTextMessage(QStringLiteral("QLC+CMD|opMode"));
    phone->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    phone->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    // Each read in order: once the spotter page's hello is answered, the others were not.
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|")));
    QVERIFY2(!heardAn(heard, QStringLiteral("RUN|")), qPrintable(heard.join(QLatin1Char('\n'))));
    QCOMPARE(mode.count(), 0);
    // The operator's Run page, on this computer, hears its hello.
    QStringList operatorHeard;
    QWebSocket *board = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(board, &QWebSocket::textMessageReceived, this, [&operatorHeard](const QString &m) { operatorHeard.append(m); });
    board->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(port)));
    QTRY_COMPARE(board->state(), QAbstractSocket::ConnectedState);
    board->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(operatorHeard, QStringLiteral("RUN|state|")));

    /* The spotter's PIN from the crew network: its own count. Five wrong lock that phone out; the
       operator's PIN still works on the Run page, and the right PIN from the phone is refused until
       the lockout ends. */
    auto pinAnswers = [&heard]() {
        QStringList out;
        for (const QString &m : heard)
            if (m.startsWith(QLatin1String("RUN|pin|")))
                out << m.mid(8);
        return out;
    };
    /* The spotter's PIN is a secret: never in the -d log (safety review N3), now that the spotter page
       sends it as QLC+SPOT|pin| (train 053zze). */
    /* The handler runs on whichever thread logs, and web access's network thread logs each
       WebSocket write while this one logs too: the list is appended under a lock. Without it the
       two threads appended at once (main's Windows run of f87308028: the heap corrupted, the
       program gone with exit 127 in this test). */
    static QStringList logged;
    static QMutex loggedLock;
    static QtMessageHandler before = nullptr;
    {
        QMutexLocker locker(&loggedLock);
        logged.clear();
    }
    before = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
        {
            QMutexLocker locker(&loggedLock);
            logged << msg;
        }
        if (before != nullptr)
            before(type, ctx, msg);
    });
    auto unhook = qScopeGuard([]() { qInstallMessageHandler(before); });
    for (int i = 0; i < int(CrewPinGate::kTries); ++i)
        phone->sendTextMessage(QStringLiteral("QLC+SPOT|pin|0000"));
    QTRY_COMPARE(pinAnswers().count(), int(CrewPinGate::kTries));
    unhook.dismiss();
    qInstallMessageHandler(before);
    QStringList seen;
    {
        QMutexLocker locker(&loggedLock);
        seen = logged;
    }
    QVERIFY2(seen.filter(QStringLiteral("SPOT|pin|0000")).isEmpty(), qPrintable(seen.join(QLatin1Char('\n'))));
    QCOMPARE(pinAnswers().last(), QStringLiteral("locked"));
    QCOMPARE(pinAnswers().first(), QStringLiteral("bad"));
    board->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(operatorHeard, QStringLiteral("RUN|pin|ok")));
    phone->sendTextMessage(QStringLiteral("QLC+SPOT|pin|4321"));
    QTRY_COMPARE(pinAnswers().count(), int(CrewPinGate::kTries) + 1);
    QCOMPARE(pinAnswers().last(), QStringLiteral("locked"));
    // Five wrong from the crew network locked it: the operator is told (footer, Show Status).
    QVERIFY2(web->crewPinAlert().contains(QStringLiteral("Wrong PINs from the crew network")),
             qPrintable(web->crewPinAlert()));

    /* The crew PIN from the crew network: a count of its own too, so five wrong there never lock out
       a crew page on the show network (here this computer's) giving the right one. */
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("2468")));
    auto crewAnswers = [](const QStringList &from) {
        QStringList out;
        for (const QString &m : from)
            if (m.startsWith(QLatin1String("CREW|pin|")))
                out << m.mid(9);
        return out;
    };
    for (int i = 0; i < int(CrewPinGate::kTries); ++i)
        phone->sendTextMessage(QStringLiteral("QLC+CREW|pin|0000"));
    QTRY_COMPARE(crewAnswers(heard).count(), int(CrewPinGate::kTries));
    QCOMPARE(crewAnswers(heard).last(), QStringLiteral("locked"));
    phone->sendTextMessage(QStringLiteral("QLC+CREW|pin|2468"));
    QTRY_COMPARE(crewAnswers(heard).count(), int(CrewPinGate::kTries) + 1);
    QCOMPARE(crewAnswers(heard).last(), QStringLiteral("locked"));
    board->sendTextMessage(QStringLiteral("QLC+CREW|pin|2468"));
    QTRY_COMPARE(crewAnswers(operatorHeard).count(), 1);
    QCOMPARE(crewAnswers(operatorHeard).first(), QStringLiteral("ok"));
    QVERIFY(m_doc->crewCalls()->setPin(QString()));
    dropPage(phone);
    dropPage(board);

    // A card is made known by the right PIN only: never by its address, and never in a show with no
    // PIN (nothing to give), nor counted there.
    {
        WebAccess *srv = ctl.server();
        const QHostAddress crewPhone(QStringLiteral("10.250.0.9"));
        const QString card = QStringLiteral("show|7|card-token");
        srv->m_spotterPinGate = CrewPinGate();       // the network's lockout above, over
        const int known = 0;
        QCOMPARE(srv->checkCrewPin(crewPhone, QString(), QStringLiteral("4321")), QStringLiteral("ok"));
        QCOMPARE(srv->m_spotterPinGate.knownCount(), known);           // unpaired: not known
        QVERIFY(m_doc->operateSettings()->setPin(QString()));
        QCOMPARE(srv->checkCrewPin(crewPhone, card, QStringLiteral("0000")), QStringLiteral("ok"));
        QCOMPARE(srv->m_spotterPinGate.knownCount(), known);           // no PIN: nobody made known
        QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
        QCOMPARE(srv->checkCrewPin(crewPhone, card, QStringLiteral("4321")), QStringLiteral("ok"));
        QCOMPARE(srv->m_spotterPinGate.knownCount(), known + 1);       // paired and right: known
    }

    // Back to Automatic: no phone-only rule, and every network for testing (no show network here).
    ctl.setNetworkCheckInterval(50);
    QVERIFY(web->setCrewNetwork(QString()));
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->listenAddress() == QHostAddress(QHostAddress::AnyIPv4));
    QVERIFY(ctl.server()->phoneOnlyNetworks().isEmpty());
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::theCrewNetworksPinGateCountsAndDoubles()
{
    const quint32 a = 0x0A140032, b = 0x0A140033, honest = 0x0A140034;
    const QString card = QStringLiteral("show|3|token-of-spotter-3");
    int verified = 0;
    auto right = [&verified]() { ++verified; return true; };
    auto wrong = [&verified]() { ++verified; return false; };
    CrewPinGate g;
    qint64 t = 1000;
    bool tripped = false;

    // Never more than the Run page: five wrong, then 30 s; locked tries are not even checked.
    QCOMPARE(int(CrewPinGate::kTries), 5);
    QVERIFY(CrewPinGate::kLockoutMs >= 30000);
    QCOMPARE(g.attempt(honest, card, t, right), CrewPinGate::Ok);      // a paired spotter who got in earlier
    for (int i = 0; i < 4; ++i)
        QCOMPARE(g.attempt(a, QString(), t, wrong, &tripped), CrewPinGate::Bad);
    QVERIFY(!tripped);
    QCOMPARE(g.attempt(a, QString(), t, wrong, &tripped), CrewPinGate::Locked);
    QVERIFY(tripped);                                                  // five on the network: the alert
    QCOMPARE(g.networkLockedUntil(), t + 30000);
    verified = 0;
    QCOMPARE(g.attempt(a, QString(), t + 1000, right), CrewPinGate::Locked);
    // A new phone waits with the network; the spotter's card is heard, from any address.
    QCOMPARE(g.attempt(b, QString(), t + 1000, right), CrewPinGate::Locked);
    QCOMPARE(verified, 0);
    QCOMPARE(g.attempt(b, card, t + 1000, right), CrewPinGate::Ok);
    QCOMPARE(verified, 1);
    // The spotter's address without its card is nobody: a phone taking it over waits.
    QCOMPARE(g.attempt(honest, QString(), t + 1000, right), CrewPinGate::Locked);
    QCOMPARE(g.attempt(honest, QStringLiteral("show|3|a-guessed-token"), t + 1000, right), CrewPinGate::Locked);
    QCOMPARE(verified, 1);

    // After the lockout: five more wrong lock it again for twice as long (the phone and the network).
    t += 30000;
    for (int i = 0; i < 4; ++i)
        QCOMPARE(g.attempt(a, QString(), t, wrong), CrewPinGate::Bad);
    QCOMPARE(g.attempt(a, QString(), t, wrong, &tripped), CrewPinGate::Locked);
    QVERIFY(tripped);
    QCOMPARE(g.networkLockedUntil(), t + 60000);
    QCOMPARE(g.attempt(a, QString(), t + 59999, right), CrewPinGate::Locked);
    QCOMPARE(CrewPinGate::lockout(2), qint64(120000));
    QCOMPARE(CrewPinGate::lockout(30), qint64(CrewPinGate::kMaxLockoutMs));
    // A known card's wrong tries still count for the network: the alert fires.
    {
        CrewPinGate k;
        QCOMPARE(k.attempt(honest, card, 0, right), CrewPinGate::Ok);
        for (int i = 0; i < 4; ++i)
            k.attempt(quint32(200 + i), card, 1000, wrong, &tripped);
        QVERIFY(!tripped);
        k.attempt(204, card, 1000, wrong, &tripped);
        QVERIFY(tripped);
    }
    // Over an hour, at most kTries guesses per lockout: far under the old 20 a minute.
    {
        CrewPinGate h;
        int guesses = 0;
        for (qint64 now = 0; now < 3600 * 1000; now += 1000)
            for (quint32 p = 1; p <= 10; ++p)                      // ten phones guessing every second
                h.attempt(p, QString(), now, [&guesses]() { ++guesses; return false; });
        QVERIFY2(guesses < 60, qPrintable(QString::number(guesses)));
    }
    // Slow guessing from ever new addresses (4 a minute: never 5 in a minute) trips on the total and
    // escalates: the operator is told, and a day of it gets a fraction of the 5,760 it would.
    {
        CrewPinGate slow;
        int guesses = 0, trips = 0;
        quint32 addr = 0x0A150000;
        for (qint64 now = 0; now < 24LL * 3600 * 1000; now += 15000)
        {
            bool tr = false;
            slow.attempt(++addr, QString(), now, [&guesses]() { ++guesses; return false; }, &tr);
            trips += tr ? 1 : 0;
        }
        QVERIFY2(trips > 0, "slow guessing never tripped");
        QVERIFY2(guesses < 5760 / 3, qPrintable(QString::number(guesses)));
    }

    // A right PIN clears its own phone's count only: the network's wrong ones still add up.
    t += 60000;
    for (int i = 0; i < 4; ++i)
        QCOMPARE(g.attempt(b, QString(), t, wrong), CrewPinGate::Bad);
    QCOMPARE(g.attempt(b, QString(), t, right), CrewPinGate::Ok);
    QCOMPARE(g.attempt(b, QString(), t, wrong, &tripped), CrewPinGate::Locked);   // the network's fifth
    QVERIFY(tripped);
    QCOMPARE(g.attempt(b, card, t, wrong), CrewPinGate::Bad);   // b's own count started afresh: 2nd

    // Wrong ones far apart never add up as a burst; quiet, the levels and entries lapse.
    CrewPinGate spread;
    for (int i = 0; i < 12; ++i)
    {
        QCOMPARE(spread.attempt(quint32(100 + i), QString(), qint64(i) * CrewPinGate::kWindowMs, wrong, &tripped),
                 CrewPinGate::Bad);
        QVERIFY(!tripped);
    }
    QCOMPARE(spread.peerCount(), 10);         // ten minutes' worth: the two oldest lapsed
    const qint64 later = g.networkLockedUntil() + CrewPinGate::kForgetMs;
    QCOMPARE(g.attempt(a, QString(), later, wrong), CrewPinGate::Bad);
    QCOMPARE(g.peerCount(), 1);               // b and honest gone, a counted afresh
    for (int i = 0; i < 3; ++i)
        g.attempt(a, QString(), later, wrong);
    QCOMPARE(g.attempt(a, QString(), later, wrong), CrewPinGate::Locked);
    QCOMPARE(g.networkLockedUntil(), later + 30000);   // back to the first lockout's length
    // A card is known for a show's length, then lapses.
    QCOMPARE(g.knownCount(), 1);
    QCOMPARE(g.attempt(honest, card, later + 1000, right), CrewPinGate::Ok);
    g.attempt(a, QString(), later + 1000 + CrewPinGate::kKnownMs, wrong);
    QCOMPARE(g.knownCount(), 0);
}

void WebAccess_Test::theCrewAddressIsListenedOnBesideTheShowNetworks()
{
    // Two real addresses of this computer on two networks: the show's and the crew's.
    QString show, crew;
    int showPrefix = -1, crewPrefix = -1;
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        if (a.ip.protocol() != QAbstractSocket::IPv4Protocol || a.ip.isLoopback() || a.ip.isLinkLocal() || a.tunnel
            || a.prefix <= 0 || a.prefix >= 32)
            continue;
        if (show.isEmpty())
        {
            show = a.ip.toString();
            showPrefix = a.prefix;
        }
        else if (!a.ip.isInSubnet(QHostAddress(show), showPrefix) && crew.isEmpty())
        {
            crew = a.ip.toString();
            crewPrefix = a.prefix;
        }
    }
    if (crew.isEmpty())
        QSKIP("This computer is not on two networks");
    auto restore = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    const QStringList rig { NetworkRoute::networkOf(QHostAddress(show), showPrefix) };
    ShowWebAccess::setTestNetworks({ show, crew }, rig);
    ShowWebAccess *web = m_doc->webAccess();
    QVERIFY(web->setCrewNetwork(NetworkRoute::networkOf(QHostAddress(crew), crewPrefix)));
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.setNetworkCheckInterval(50);
    const int port = freePort();
    web->setPort(port);
    web->turnOnForPhones();
    QTRY_VERIFY(ctl.server() != nullptr && ctl.crewListenAddress() == QHostAddress(crew));
    QCOMPARE(ctl.server()->listenAddress().toString(), show);
    WebAccess *server = ctl.server();
    // The crew interface gone: no longer listened on, the same server, the show network's pages kept.
    ShowWebAccess::setTestNetworks({ show }, rig);
    QTRY_VERIFY(ctl.crewListenAddress().isNull());
    QCOMPARE(ctl.server(), server);
    QCOMPARE(ctl.server()->listenAddress().toString(), show);
    // Back: listened on again (within a few looks), the same server.
    ShowWebAccess::setTestNetworks({ show, crew }, rig);
    QTRY_VERIFY(ctl.crewListenAddress() == QHostAddress(crew));
    QCOMPARE(ctl.server(), server);
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

void WebAccess_Test::aBadPortInTheFileFallsBack()
{
    ShowWebAccess *web = m_doc->webAccess();
    for (const char *port : { "0", "70000", "-1", "abc", "" })
    {
        const QByteArray xml = QByteArray("<?xml version=\"1.0\"?><Engine><WebAccess Enabled=\"1\" Port=\"")
                               + port + "\"/></Engine>";
        QVERIFY(loadEngine(m_doc, xml));
        QVERIFY(web->isEnabled());
        QCOMPARE(web->port(), 9999);
    }
    web->setPort(0);
    web->setPort(65536);
    QCOMPARE(web->port(), 9999);
}

void WebAccess_Test::openingAShowStartsAndStopsIt()
{
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    ctl.apply();
    // Off: nothing built, nothing listening.
    QVERIFY(ctl.server() == nullptr);
    QCOMPARE(web->state(), ShowWebAccess::Off);

    const int port = freePort();
    web->setEnabled(true);
    web->setPort(port);
    // Applied a moment later, by itself.
    QTRY_VERIFY(ctl.server() != nullptr);
    QCOMPARE(int(ctl.server()->listenPort()), port);
    QVERIFY(ctl.server()->listenAddress().isLoopback());
    QCOMPARE(web->state(), ShowWebAccess::Running);
    QCOMPARE(web->url(), QString("http://127.0.0.1:%1/").arg(port));
    m_port = quint16(port);
    QVERIFY(http("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n").startsWith("HTTP/1.1 200"));

    // Another show, saved with it on the same port: the same server.
    WebAccess *same = ctl.server();
    const QByteArray xml = saveEngine(m_doc);
    QVERIFY(loadEngine(m_doc, xml));
    QTest::qWait(20);
    QCOMPARE(ctl.server(), same);

    // A new show (or one without it): stopped, the port free again.
    m_doc->clearContents();
    QTRY_VERIFY(ctl.server() == nullptr);
    QCOMPARE(web->state(), ShowWebAccess::Off);
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, quint16(port)));
}

void WebAccess_Test::aNewPortRestartsIt()
{
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    web->setEnabled(true);
    web->setPort(freePort());
    QTRY_VERIFY(ctl.server() != nullptr);

    const int other = freePort();
    web->setPort(other);
    QTRY_COMPARE(ctl.server() ? int(ctl.server()->listenPort()) : 0, other);
    QCOMPARE(web->url(), QString("http://127.0.0.1:%1/").arg(other));

    // Logins on: restarted with them.
    web->setLogin(true);
    QTRY_VERIFY(ctl.server() != nullptr && ctl.server()->m_auth != nullptr);
}

void WebAccess_Test::aPortInUseIsAStatusNotACrash()
{
    QTcpServer holder;
    QVERIFY(holder.listen(QHostAddress::LocalHost, 0));
    const int port = holder.serverPort();

    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    web->setEnabled(true);
    web->setPort(port);
    QTRY_COMPARE(web->state(), ShowWebAccess::Failed);
    QVERIFY(ctl.server() == nullptr);
    QVERIFY2(web->message().contains(QString::number(port)), qPrintable(web->message()));
    QVERIFY(web->url().isEmpty());

    // Freed and asked again: it runs.
    holder.close();
    const int free = freePort();
    web->setPort(free);
    QTRY_COMPARE(web->state(), ShowWebAccess::Running);
    QCOMPARE(int(ctl.server()->listenPort()), free);
}

void WebAccess_Test::theCommandLineWins()
{
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    const int port = freePort();
    ctl.setCommandLine(port, false, QString(), QHostAddress());
    QVERIFY(ctl.server() != nullptr);
    QCOMPARE(int(ctl.server()->listenPort()), port);
    QCOMPARE(web->state(), ShowWebAccess::CommandLine);

    // The show says off, or another port: -w's server stays as it is.
    WebAccess *server = ctl.server();
    web->setEnabled(true);
    web->setPort(freePort());
    QTest::qWait(20);
    web->setEnabled(false);
    m_doc->clearContents();
    QTest::qWait(20);
    QCOMPARE(ctl.server(), server);
    QCOMPARE(int(server->listenPort()), port);
    QCOMPARE(web->state(), ShowWebAccess::CommandLine);
}

void WebAccess_Test::aShowLoadedFromTheWebKeepsItRunning()
{
    ShowWebAccess *web = m_doc->webAccess();
    WebAccessController ctl(m_doc, m_vc, m_sd);
    // By name: a signal of the webaccess DLL (engine/test/dllsignals).
    QSignalSpy relayed(&ctl, SIGNAL(loadProject(QString)));
    web->setEnabled(true);
    web->setPort(freePort());
    QTRY_VERIFY(ctl.server() != nullptr);
    WebAccess *server = ctl.server();

    // The web page loads a show that doesn't ask for web access (what the
    // App does with loadProject: a new show's contents).
    emit server->loadProject(QStringLiteral("<x/>"));
    QCOMPARE(relayed.count(), 1);
    m_doc->clearContents();
    QTest::qWait(20);
    QCOMPARE(ctl.server(), server);
    QCOMPARE(web->state(), ShowWebAccess::Running);

    // The next show opened here, without it: stopped.
    web->setEnabled(true);
    web->setEnabled(false);
    QTRY_VERIFY(ctl.server() == nullptr);
}

/*****************************************************************************
 * The phone Run page
 *****************************************************************************/

Chaser *WebAccess_Test::runShow(const char *)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Tonight"));
    const quint32 listId = st->addCueList(prod, QStringLiteral("Act One"), ShowTree::ListMode::NonTracking);
    st->addCue(listId, -1, QStringLiteral("Open"));
    st->addCue(listId, 0, QStringLiteral("Verse"));
    st->addCue(listId, 1, QStringLiteral("Chorus"));
    Chaser *list = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    m_doc->showControl()->setMainCueList(list->id());
    return list;
}

QWebSocket *WebAccess_Test::runPage(QStringList *heard)
{
    QWebSocket *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    const int lag = m_pageLagMs;
    /* A lagging page still hears in order, as a WebSocket does: one queue and
       one timer per page, not a timer per message. Windows fires timers that
       come due in the same ~15 ms tick in no set order, so a timer each let a
       later state land before an earlier one there (main b98293e77's Windows
       run: "known":false heard last, after the pick's "known":true). */
    struct Late { qint64 due; QString m; };
    auto queue = std::make_shared<QList<Late>>();
    auto clock = std::make_shared<QElapsedTimer>();
    clock->start();
    QTimer *late = new QTimer(ws);
    late->setSingleShot(true);
    late->setTimerType(Qt::PreciseTimer);
    connect(late, &QTimer::timeout, ws, [heard, ws, late, queue, clock]() {
        while (!queue->isEmpty() && queue->first().due <= clock->elapsed())
        {
            const QString m = queue->takeFirst().m;
            if (!ws->property("deaf").toBool())
                heard->append(m);
        }
        if (!queue->isEmpty())
            late->start(int(qMax<qint64>(0, queue->first().due - clock->elapsed())));
    });
    connect(ws, &QWebSocket::textMessageReceived, this, [heard, lag, late, queue, clock](const QString &m) {
        if (lag <= 0)
        {
            heard->append(m);
            return;
        }
        queue->append({ clock->elapsed() + lag, m });
        if (!late->isActive())
            late->start(int(qMax<qint64>(0, queue->first().due - clock->elapsed())));
    });
    ws->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_port)));
    QElapsedTimer t;
    t.start();
    while (ws->state() != QAbstractSocket::ConnectedState && t.elapsed() < 5000)
        QTest::qWait(10);
    while (m_web->m_webSocketsList.isEmpty() && t.elapsed() < 5000)
        QTest::qWait(10);
    return ws;
}

void WebAccess_Test::dropPage(QWebSocket *ws)
{
    // what it still hears goes nowhere: the lists it fills are the test's locals
    ws->setProperty("deaf", true);
    beatOff(ws);
    ws->disconnect(this);
    ws->close();
    ws->deleteLater();
}

void WebAccess_Test::beatOn(QWebSocket *ws, bool down)
{
    beatOff(ws);
    QTimer *heart = new QTimer(ws);
    heart->setObjectName(QStringLiteral("heart"));
    const int beatMs = OutputRuleKeeper::kSpotterBeatMs;
    heart->setInterval(beatMs);
    const QString beat = down ? QStringLiteral("QLC+SPOT|beat|1") : QStringLiteral("QLC+SPOT|beat|0");
    connect(heart, &QTimer::timeout, ws, [ws, beat]() { ws->sendTextMessage(beat); });
    heart->start();
    ws->sendTextMessage(beat);
}

void WebAccess_Test::beatOff(QWebSocket *ws)
{
    delete ws->findChild<QTimer *>(QStringLiteral("heart"), Qt::FindDirectChildrenOnly);
}

void WebAccess_Test::crewBeatOn(QWebSocket *ws)
{
    beatOff(ws);
    QTimer *heart = new QTimer(ws);
    heart->setObjectName(QStringLiteral("heart"));
    heart->setInterval(int(OutputRuleKeeper::kSpotterBeatMs));
    connect(heart, &QTimer::timeout, ws, [ws]() { ws->sendTextMessage(QStringLiteral("QLC+CREW|beat")); });
    heart->start();
    ws->sendTextMessage(QStringLiteral("QLC+CREW|beat"));
}

bool WebAccess_Test::heardAn(const QStringList &heard, const QString &prefix)
{
    for (const QString &m : heard)
        if (m.startsWith(prefix))
            return true;
    return false;
}

void WebAccess_Test::theRunPageIsServed()
{
    startWeb(false);
    const QByteArray reply = http("GET /run HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QVERIFY(reply.contains("QLC+RUN|hello"));
    QVERIFY(reply.contains("width=device-width"));
    QVERIFY(reply.contains(">GO</button>"));
    // names go in as text, never as markup
    QVERIFY(!reply.contains("innerHTML"));
}

void WebAccess_Test::goFromThePageIsTheWebRoute()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::Route> routes;
    QList<ShowControl::Command> commands;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        routes << route;
        commands << r.command;
        return true;
    });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));

    const QStringList all = { QStringLiteral("go"), QStringLiteral("back"), QStringLiteral("stop"),
                              QStringLiteral("subgo"), QStringLiteral("subback") };
    for (const QString &c : all)
        ws->sendTextMessage(QStringLiteral("QLC+RUN|") + c);
    QTRY_COMPARE(routes.count(), 5);
    for (ShowControl::Route r : routes)
        QCOMPARE(r, ShowControl::RouteWeb);
    QCOMPARE(commands, (QList<ShowControl::Command>{ ShowControl::Go, ShowControl::Back, ShowControl::Stop,
                                                    ShowControl::SubGo, ShowControl::SubBack }));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|ok")));
    // not a command of the page's: nothing
    ws->sendTextMessage(QStringLiteral("QLC+RUN|allOff"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|load"));
    QTest::qWait(200);
    QCOMPARE(routes.count(), 5);
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::remoteGoIsOffByDefault()
{
    runShow();
    ShowControl *sc = m_doc->showControl();
    QVERIFY(!m_doc->operateSettings()->remoteGo());
    int calls = 0;
    sc->setRunHandler([&](const ShowControl::Request &, ShowControl::Route) { ++calls; return true; });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(heard.first().contains(QStringLiteral("\"remote\":false")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|refused")));
    QCOMPARE(calls, 0);

    // On in Show Settings: the next GO goes; off again: refused again, and
    // the page is told, so it greys its buttons
    m_doc->operateSettings()->setRemoteGo(true);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|{\"")) && heard.last().contains(QStringLiteral("\"remote\":true")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_COMPARE(calls, 1);
    m_doc->operateSettings()->setRemoteGo(false);
    QTRY_VERIFY(heard.last().contains(QStringLiteral("\"remote\":false")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_COMPARE(heard.last(), QStringLiteral("RUN|ack|go|refused"));
    QCOMPARE(calls, 1);

    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::holdAndResumeAreWebCommands()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::Command> commands;
    QList<ShowControl::Route> routes;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        commands << r.command;
        routes << route;
        return true;
    });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pause"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|resume"));
    QTRY_COMPARE(commands.count(), 2);
    QCOMPARE(commands, (QList<ShowControl::Command>{ ShowControl::Pause, ShowControl::Resume }));
    QCOMPARE(routes.first(), ShowControl::RouteWeb);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|pause|ok")));
    // the page has the button
    QVERIFY(WebAccessRun::html().contains(QStringLiteral("id=\"hold\"")));

    // off in Show Settings: refused like GO
    m_doc->operateSettings()->setRemoteGo(false);
    commands.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pause"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|pause|refused")));
    QVERIFY(commands.isEmpty());
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::groupMastersMoveFromThePage()
{
    // the newest state the page heard (an ack may come after it)
    auto lastState = [](const QStringList &h) {
        for (int i = h.count() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QStringLiteral("RUN|state|")))
                return h.at(i);
        return QString();
    };
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(QStringLiteral("Backs"));
    m_doc->addFixtureGroup(grp);
    grp->setMaster(true);
    FixtureGroup *plain = new FixtureGroup(m_doc);
    plain->setName(QStringLiteral("Plain"));
    m_doc->addFixtureGroup(plain);

    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    // only a group with a master is on the page, at its level
    QVERIFY(heard.first().contains(QStringLiteral("\"name\":\"Backs\"")));
    QVERIFY(heard.first().contains(QStringLiteral("\"level\":100")));
    QVERIFY(!heard.first().contains(QStringLiteral("Plain")));

    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|50").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), 128);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|master|ok")));
    QTRY_VERIFY(lastState(heard).contains(QStringLiteral("\"level\":50")));
    // moved elsewhere (the desk): the page hears it
    grp->setMasterLevel(0);
    QTRY_VERIFY(lastState(heard).contains(QStringLiteral("\"level\":0")));
    // a level out of range is held to 0..100; a group without a master does nothing
    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|900").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), 255);
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|10").arg(plain->id()));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|master|nothing")));
    QCOMPARE(int(plain->masterLevel()), 255);
    dropPage(ws);
}

void WebAccess_Test::groupMastersFollowTheRemoteGoAndPinRules()
{
    runShow();
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(QStringLiteral("Backs"));
    m_doc->addFixtureGroup(grp);
    grp->setMaster(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));

    // remote GO off: refused
    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|40").arg(grp->id()));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|master|refused")));
    QCOMPARE(int(grp->masterLevel()), 255);

    // on, with a PIN: refused until the session gave it
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QTRY_VERIFY(heard.last().contains(QStringLiteral("\"pin\":true")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|40").arg(grp->id()));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|master|needpin")));
    QCOMPARE(int(grp->masterLevel()), 255);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|master|%1|40").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), 102);
    dropPage(ws);
}

/*****************************************************************************
 * The Companion / Stream Deck surface
 *****************************************************************************/

namespace {
uchar percentLevel(int p) { return uchar(qRound(p * 255.0 / 100.0)); }
/** The newest state a page heard (an ack may come after it). */
QString newestState(const QStringList &h)
{
    for (int i = h.count() - 1; i >= 0; --i)
        if (h.at(i).startsWith(QStringLiteral("RUN|state|")))
            return h.at(i);
    return QString();
}

QJsonObject stateObject(const QStringList &h)
{
    return QJsonDocument::fromJson(newestState(h).mid(10).toUtf8()).object();
}

/** A one-channel dimmer, for a hit with a look to run. */
Fixture *dimmer(Doc *doc, const QString &name)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Dim " + name);
    def->setType(QLCFixtureDef::Dimmer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("1ch");
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    QLCFixtureHead head;
    head.addChannel(0);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(doc->fixtures().size()));
    doc->addFixture(fxi);
    return fxi;
}
}

void WebAccess_Test::goToACueOnAListIsOneRun()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::Request> got;
    QList<ShowControl::Route> routes;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        got << r;
        routes << route;
        return true;
    });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(stateObject(heard).value(QStringLiteral("api")).toInt() >= 1);

    // a plain GO names no cue; a GO with a cue names it
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_COMPARE(got.count(), 1);
    QVERIFY(got.at(0).cue.isEmpty());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go|3"));
    QTRY_COMPARE(got.count(), 2);
    QCOMPARE(got.at(1).command, ShowControl::Go);
    QCOMPARE(got.at(1).cue, QStringLiteral("3"));
    QCOMPARE(routes.last(), ShowControl::RouteWeb);
    // a list that isn't there: nothing runs
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go|1|99"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|nothing")));
    QCOMPARE(got.count(), 2);
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::blackoutAndGrandMasterFromTheSocket()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(!stateObject(heard).value(QStringLiteral("blackout")).toBool());
    QCOMPARE(stateObject(heard).value(QStringLiteral("grand")).toInt(), 100);

    ws->sendTextMessage(QStringLiteral("QLC+RUN|blackout|toggle"));
    QTRY_VERIFY(m_doc->inputOutputMap()->blackout());
    QTRY_VERIFY(stateObject(heard).value(QStringLiteral("blackout")).toBool());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blackout|off"));
    QTRY_VERIFY(!m_doc->inputOutputMap()->blackout());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blackout|on"));
    QTRY_VERIFY(m_doc->inputOutputMap()->blackout());
    m_doc->inputOutputMap()->setBlackout(false);

    ws->sendTextMessage(QStringLiteral("QLC+RUN|grand|50"));
    QTRY_COMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 128);
    QTRY_COMPARE(stateObject(heard).value(QStringLiteral("grand")).toInt(), 50);
    dropPage(ws);
}

void WebAccess_Test::dialTurnsAddUpAndClampAtTheEnds()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(QStringLiteral("Backs"));
    m_doc->addFixtureGroup(grp);
    grp->setMaster(true);
    grp->setMasterLevel(percentLevel(50));
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));

    // relative: two nudges add up, none is lost
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|%1|10").arg(grp->id()));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|%1|-3").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), int(percentLevel(57)));
    // clamped at 100 and at 0
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|%1|500").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), 255);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|%1|-900").arg(grp->id()));
    QTRY_COMPARE(int(grp->masterLevel()), 0);
    // the Grand Master the same
    m_doc->inputOutputMap()->setGrandMasterValue(percentLevel(95));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|grand|10"));
    QTRY_COMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 255);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|grand|-1000"));
    QTRY_COMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 0);
    // not a number, a missing group: nothing moves
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|x|5"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|nudge|master|99999|5"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|nudge|nothing")));
    dropPage(ws);
}

void WebAccess_Test::aDialWalksTheStandbyCue()
{
    Chaser *list = runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QVERIFY(sc->standbyStep(list) <= 0);
    QList<ShowControl::Request> got;
    QList<ShowControl::Route> routes;
    // the real LOAD, noted
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        got << r;
        routes << route;
        return sc->execute(r);
    });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));

    ws->sendTextMessage(QStringLiteral("QLC+RUN|standby|next"));
    QTRY_COMPARE(got.count(), 1);
    QCOMPARE(got.at(0).command, ShowControl::Load);      // standby only, never a GO
    QCOMPARE(routes.at(0), ShowControl::RouteWeb);
    const int first = sc->standbyStep(list);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|standby|next"));
    QTRY_COMPARE(sc->standbyStep(list), first + 1);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|standby|prev"));
    QTRY_COMPARE(sc->standbyStep(list), first);
    QVERIFY(!list->isRunning());
    for (const ShowControl::Request &r : got)
        QCOMPARE(r.command, ShowControl::Load);
    // off the ends: nothing
    for (int i = 0; i < 6; ++i)
        ws->sendTextMessage(QStringLiteral("QLC+RUN|standby|next"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|standby|nothing")));
    QVERIFY(sc->standbyStep(list) < list->stepsCount());
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::aHitFiresAtTheNarrowestArmedPlace()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowTreeController *st = m_doc->showTree();
    Fixture *fx = dimmer(m_doc, QStringLiteral("D1"));
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTree::Target target;
    target.fixtures = { fx->id() };
    const quint32 prod = st->productions().first().id;
    auto makeHit = [&](ShowTree::HitScope scope, quint32 place, const QString &name) {
        const quint32 h = st->addHit(scope, place, name);
        const quint32 layer = st->addLayer(h, target, name);
        ShowTree::Look look;
        look.key = ShowTree::KeyDimmer;
        look.palettes = { full->id() };
        st->setLayerLook(h, layer, look);
        return h;
    };
    const quint32 wide = makeHit(ShowTree::HitScope::Global, ShowTree::invalidId(), QStringLiteral("Wide"));
    const quint32 narrow = makeHit(ShowTree::HitScope::Production, prod, QStringLiteral("Narrow"));
    QVERIFY(wide != ShowTree::invalidId() && narrow != ShowTree::invalidId());

    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    // both are on the page, the narrowest one armed
    QJsonArray hits = stateObject(heard).value(QStringLiteral("hits")).toArray();
    QCOMPARE(hits.count(), 2);
    for (const QJsonValue &v : hits)
    {
        const QJsonObject o = v.toObject();
        QCOMPARE(o.value(QStringLiteral("armed")).toBool(), o.value(QStringLiteral("id")).toInt() == int(narrow));
        QVERIFY(!o.value(QStringLiteral("on")).toBool());
    }

    // in Design a hit doesn't fire (a button doesn't)
    m_doc->setMode(Doc::Design);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|hit|design")));
    // ...and the page says why, never a tap that seems to do nothing
    QVERIFY(WebAccessRun::html().contains(QStringLiteral("p[3]==='design'")));
    QVERIFY(WebAccessRun::html().contains(QStringLiteral("Hits fire in Operate")));
    m_doc->setMode(Doc::Operate);

    // the wide one isn't armed while a narrower one is, and here no button is its own
    HitButtons::Changes noUp;
    noUp.insert({ HitButtons::padBoard(), quint32(GamepadRole::DpadUp) }, HitButtons::Nothing);
    m_doc->hitButtons()->setChanges(noUp, QStringList());
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(wide));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|hit|nothing")));
    Function *fn = m_doc->function(st->lookFunction(narrow));
    QVERIFY(fn != nullptr);
    QVERIFY(!fn->isRunning());

    // its own button on the game controller always plays it
    m_doc->hitButtons()->reset();
    Function *wideFn = m_doc->function(st->lookFunction(wide));
    QVERIFY(wideFn != nullptr);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(wide));
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), wideFn->isRunning()));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(wide));
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), !wideFn->isRunning()));

    // no id: the H1 of the cue that is on, and no cue has one here
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|hit|nothing")));
    // the armed one, and the second press lets it go
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(narrow));
    // the master timer is not running in a test: tick it by hand
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), fn->isRunning()));
    auto onOf = [&](quint32 id) {
        for (const QJsonValue &v : stateObject(heard).value(QStringLiteral("hits")).toArray())
            if (v.toObject().value(QStringLiteral("id")).toInt() == int(id))
                return v.toObject().value(QStringLiteral("on")).toBool();
        return false;
    };
    QTRY_VERIFY(onOf(narrow));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(narrow));
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), !fn->isRunning()));
    QTRY_VERIFY(!onOf(narrow));
    dropPage(ws);
}

/* A curtain's hit has no time of its own (a relay's and a hazard's neither):
   fired from a phone it stayed on after GO, and the phone could not turn it
   off again once its cue was gone. */
void WebAccess_Test::aHitFiredFromThePageEndsWithItsPlace()
{
    Chaser *list = runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowTreeController *st = m_doc->showTree();
    Fixture *relay = dimmer(m_doc, QStringLiteral("Relay"));
    relay->setBehaviourSetting(Fixture::SwitchBehaviour);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    quint32 listId = ShowTree::invalidId();
    st->productionOfChaser(list->id(), &listId);
    auto makeHit = [&](ShowTree::HitScope scope, quint32 place, const QString &name) {
        const quint32 h = st->addHit(scope, place, name);
        ShowTree::Target target;
        target.fixtures = { relay->id() };
        const quint32 layer = st->addLayer(h, target, name);
        ShowTree::Look look;
        look.key = ShowTree::KeyDimmer;
        look.palettes = { full->id() };
        st->setLayerLook(h, layer, look);
        return h;
    };
    const quint32 here = makeHit(ShowTree::HitScope::Cue, st->cueList(listId)->cues.at(0).id, QStringLiteral("Drop"));
    Function *fn = m_doc->function(st->lookFunction(here));
    QVERIFY(fn != nullptr);
    QVERIFY(st->hitStopsAtRelease(here));       // nothing else ends it
    auto tick = [this]() { for (int i = 0; i < 4; ++i) m_doc->masterTimer()->timerTick(); };
    m_doc->setMode(Doc::Operate);
    ShowControl *sc = m_doc->showControl();
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_VERIFY(st->isHitArmed(here));

    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(here));
    QTRY_VERIFY((tick(), fn->isRunning()));
    // It stays while its cue is on, and goes with it.
    QTest::qWait(100);
    tick();
    QVERIFY(fn->isRunning());
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QTRY_VERIFY((tick(), !fn->isRunning()));

    /* One still on with its place gone (started elsewhere): the page's button
       lets it go, and starts nothing there. */
    fn->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    QVERIFY(fn->isRunning());
    QVERIFY(!st->isHitArmed(here));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(here));
    QTRY_VERIFY((tick(), !fn->isRunning()));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hit|%1").arg(here));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|hit|nothing")));
    tick();
    QVERIFY(!fn->isRunning());
    dropPage(ws);
    list->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::thePageNamesTheHitTheConsolePadFires()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowTreeController *st = m_doc->showTree();
    Fixture *fx = dimmer(m_doc, QStringLiteral("D1"));
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTree::Target target;
    target.fixtures = { fx->id() };
    const quint32 prod = st->productions().first().id;
    auto makeHit = [&](const QString &name) {
        const quint32 h = st->addHit(ShowTree::HitScope::Production, prod, name);
        const quint32 layer = st->addLayer(h, target, name);
        ShowTree::Look look;
        look.key = ShowTree::KeyDimmer;
        look.palettes = { full->id() };
        st->setLayerLook(h, layer, look);
        return h;
    };
    WebAccessRun run(m_doc);
    PadRun *pad = m_doc->programmer()->padRun();
    MasterTimer *timer = m_doc->masterTimer();
    auto state = [&]() { return QJsonDocument::fromJson(run.stateJson()).object(); };
    auto said = [&]() { return state().value(QStringLiteral("hit")).toString(); };
    // The pad button the page's own pad fires @p id from.
    auto button = [&](quint32 id) {
        for (const QJsonValue &v : state().value(QStringLiteral("hits")).toArray())
            if (v.toObject().value(QStringLiteral("id")).toInt() == int(id))
                return v.toObject().value(QStringLiteral("pad")).toString();
        return QString();
    };
    auto runs = [&](quint32 id) {
        timer->timerTick();
        return m_doc->function(st->lookFunction(id))->isRunning();
    };
    const QString hold = QString::fromUtf8("Hits \u25b8 hold RT: ");

    // No hits: nothing to say.
    m_doc->setMode(Doc::Operate);
    QVERIFY(!state().contains(QStringLiteral("hit")));
    const quint32 red = makeHit(QStringLiteral("Red"));
    const quint32 blue = makeHit(QStringLiteral("Blue"));
    // The show's hits, on the D-pad, each with a button of its own.
    QCOMPARE(said(), hold + QString::fromUtf8("\u25b2 Red \u00b7 \u25b6 Blue"));
    QCOMPARE(said(), pad->hitText());
    QCOMPARE(button(red), QStringLiteral("dpad_up"));
    QCOMPARE(button(blue), QStringLiteral("dpad_right"));

    // No id is the cue's H1, here none: never "the next one".
    QCOMPARE(run.hit(UINT_MAX, true), WebAccessRun::NothingToDo);
    QCOMPARE(run.hit(blue, true), WebAccessRun::Done);
    QVERIFY(runs(blue));
    QVERIFY(!runs(red));
    QCOMPARE(said(), hold + QString::fromUtf8("\u25b2 Red \u00b7 \u25b6 Blue (on)"));
    QCOMPARE(run.hit(red, true), WebAccessRun::Done);
    QVERIFY(runs(red));
    QCOMPARE(run.hit(blue, true), WebAccessRun::Done);      // again: let go
    QVERIFY(!runs(blue));
    QCOMPARE(run.hit(red, true), WebAccessRun::Done);
    QVERIFY(!runs(red));
    // One deleted: the other's button does not move.
    QVERIFY(st->removeCue(red));
    QCOMPARE(button(blue), QStringLiteral("dpad_right"));
    QCOMPARE(said(), hold + QString::fromUtf8("\u25b6 Blue"));

    // Show Settings moves it: the page follows.
    HitButtons::Changes changes;
    changes.insert({ HitButtons::padBoard(), quint32(GamepadRole::A) }, HitButtons::showHit(2));
    changes.insert({ HitButtons::padBoard(), quint32(GamepadRole::DpadRight) }, HitButtons::Nothing);
    m_doc->hitButtons()->setChanges(changes, QStringList());
    QCOMPARE(button(blue), QStringLiteral("a"));
    QCOMPARE(said(), hold + QStringLiteral("A Blue"));
    m_doc->hitButtons()->reset();

    // Design: the page fires no hits, so it names none.
    m_doc->setMode(Doc::Design);
    QVERIFY(!state().contains(QStringLiteral("hit")));
}

void WebAccess_Test::thePagePlaysTheListTheConsolePadPlays()
{
    Chaser *mainList = runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->productions().first().id;
    const quint32 act2 = st->addCueList(prod, QStringLiteral("Act Two"), ShowTree::ListMode::NonTracking);
    st->addCue(act2, -1, QStringLiteral("Storm"));
    st->addCue(act2, 0, QStringLiteral("Calm"));
    Chaser *other = qobject_cast<Chaser *>(m_doc->function(st->cueList(act2)->chaser));
    QVERIFY(other != nullptr && other != mainList);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::Request> seen;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route) {
        seen << r;
        return true;
    });
    auto cleanup = qScopeGuard([&]() { sc->setRunHandler(nullptr); });
    WebAccessRun run(m_doc);
    PadRun *pad = m_doc->programmer()->padRun();
    auto state = [&]() { return QJsonDocument::fromJson(run.stateJson()).object(); };

    // Nothing picked on the Run tab: the main list, for the console pad and the page.
    QCOMPARE(pad->listChaser(), UINT_MAX);
    QCOMPARE(state().value(QStringLiteral("list")).toString(), QStringLiteral("Act One"));
    QCOMPARE(run.command(QStringLiteral("go"), true), WebAccessRun::Done);
    QCOMPARE(seen.last().chaser, mainList->id());

    // Another list picked on the Run tab: the page's GO, Back and Stop, its
    // standby dial and its cues are that list's -- the console pad's.
    m_doc->controlMap()->setRunTabList(act2);
    QCOMPARE(pad->listChaser(), other->id());
    QCOMPARE(state().value(QStringLiteral("list")).toString(), QStringLiteral("Act Two"));
    QCOMPARE(state().value(QStringLiteral("next")).toObject().value(QStringLiteral("name")).toString(),
             QStringLiteral("Storm"));
    for (const char *word : { "go", "back", "stop", "subgo" })
    {
        QCOMPARE(run.command(QLatin1String(word), true), WebAccessRun::Done);
        QCOMPARE(seen.last().chaser, pad->listChaser());
    }
    QCOMPARE(run.standby(+1, true), WebAccessRun::Done);
    QCOMPARE(seen.last().command, ShowControl::Load);
    QCOMPARE(seen.last().chaser, other->id());

    // A caller that names a list (OSC, Companion) gets that list.
    if (!mainList->cueListNumber().isEmpty())
    {
        QCOMPARE(run.command(QStringLiteral("go"), true, QString(), mainList->cueListNumber()), WebAccessRun::Done);
        QCOMPARE(seen.last().chaser, mainList->id());
    }

    // The pick gone: the main list again, on both.
    QVERIFY(st->removeCueList(act2));
    QCOMPARE(pad->listChaser(), UINT_MAX);
    QCOMPARE(state().value(QStringLiteral("list")).toString(), QStringLiteral("Act One"));
    QCOMPARE(run.command(QStringLiteral("go"), true), WebAccessRun::Done);
    QCOMPARE(seen.last().chaser, mainList->id());
}

void WebAccess_Test::aNoteFromThePhoneGoesOnTheWalkedCue()
{
    runShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->productions().first().lists.first().id;
    quint32 verse = ShowTree::invalidId(), opening = ShowTree::invalidId();
    for (const ShowTree::Cue &c : st->cueList(listId)->cues)
    {
        if (c.name == QLatin1String("Verse"))
            verse = c.id;
        else if (c.name == QLatin1String("Open"))
            opening = c.id;
    }
    QVERIFY(verse != ShowTree::invalidId() && opening != ShowTree::invalidId());
    // A layer on a light, so the pad can walk the cue.
    Fixture *fx = dimmer(m_doc, QStringLiteral("D1"));
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTree::Target target;
    target.fixtures = { fx->id() };
    const quint32 layer = st->addLayer(verse, target, QStringLiteral("Wash"));
    ShowTree::Look look;
    look.key = ShowTree::KeyDimmer;
    look.palettes = { full->id() };
    QVERIFY(st->setLayerLook(verse, layer, look));
    // GO from the phone stays off: a note does not need it.
    QVERIFY(!m_doc->operateSettings()->remoteGo());
    PadRun *pad = m_doc->programmer()->padRun();
    auto cleanup = qScopeGuard([pad]() { pad->stopWalk(); });
    WebAccessRun run(m_doc);
    auto state = [&]() { return QJsonDocument::fromJson(run.stateJson()).object(); };

    // Not walking: the page offers no note, and one sent is not kept.
    QVERIFY(!state().contains(QStringLiteral("walk")));
    QCOMPARE(run.walkNote(verse, QStringLiteral("Wash too blue"), true), WebAccessRun::NoPin);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QCOMPARE(run.walkNote(verse, QStringLiteral("Wash too blue"), true), WebAccessRun::NothingToDo);
    m_doc->operateSettings()->setPinHash(QString());
    QVERIFY(!m_doc->operateSettings()->hasPin());

    // No show PIN: a note changes the show, so it needs one set.
    pad->setEnabled(true, false);
    QVERIFY(pad->startWalk(verse));
    QCOMPARE(run.walkNote(verse, QStringLiteral("Wash too blue"), true), WebAccessRun::NoPin);
    QVERIFY(st->notes(ShowTree::NoteKind::Cue, verse).isEmpty());
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    // Not given by the page: asked.
    QCOMPARE(run.walkNote(verse, QStringLiteral("Wash too blue"), false), WebAccessRun::NeedPin);
    // About another cue than the walk is on now (it followed a GO): not kept.
    QCOMPARE(run.walkNote(opening, QStringLiteral("Wash too blue"), true), WebAccessRun::Moved);
    QVERIFY(st->notes(ShowTree::NoteKind::Cue, verse).isEmpty());
    QVERIFY(st->notes(ShowTree::NoteKind::Cue, opening).isEmpty());
    // An empty one is nothing.
    QCOMPARE(run.walkNote(verse, QStringLiteral("   "), true), WebAccessRun::NothingToDo);

    // The page is told the cue walked, by id.
    const QJsonObject walk = state().value(QStringLiteral("walk")).toObject();
    QCOMPARE(walk.value(QStringLiteral("name")).toString(), QStringLiteral("Verse"));
    QCOMPARE(quint32(walk.value(QStringLiteral("id")).toDouble()), verse);

    // From the socket, as the page sends it: the cue id, then the text (a
    // '|' of its own kept), with GO from the phone off all along.
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(stateObject(heard).contains(QStringLiteral("walk")));
    const QString note = QStringLiteral("QLC+RUN|note|%1|").arg(verse);
    ws->sendTextMessage(note + QStringLiteral("Before the PIN"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|note|needpin")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(note + QStringLiteral("Wash | too blue"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|note|ok")));
    QList<ShowTree::Note> notes = st->notes(ShowTree::NoteKind::Cue, verse);
    QCOMPARE(notes.size(), 1);
    QCOMPARE(notes.first().text, QStringLiteral("Wash | too blue"));
    QCOMPARE(notes.first().author, QStringLiteral("Phone"));
    QVERIFY(st->isCueNeedsWork(verse));
    QVERIFY(!m_doc->operateSettings()->remoteGo());
    QCOMPARE(run.command(QStringLiteral("go"), true), WebAccessRun::Refused);

    // One a second from a page: the next at once is refused, later kept.
    ws->sendTextMessage(note + QStringLiteral("Too quick"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|note|toosoon")));
    QCOMPARE(st->notes(ShowTree::NoteKind::Cue, verse).size(), 1);
    QTest::qWait(WebAccessRun::kNoteGapMs + 100);
    ws->sendTextMessage(note + QString(600, QLatin1Char('x')));
    QTRY_COMPARE(heard.count(QStringLiteral("RUN|ack|note|ok")), 2);
    notes = st->notes(ShowTree::NoteKind::Cue, verse);
    QCOMPARE(notes.size(), 2);
    // Cut at 500.
    QCOMPARE(int(notes.first().text.size()), 500);
    // A cue the walk has left, from the socket.
    QTest::qWait(WebAccessRun::kNoteGapMs + 100);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|note|%1|Late").arg(opening));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|note|moved")));
    QCOMPARE(st->notes(ShowTree::NoteKind::Cue, verse).size(), 2);
    dropPage(ws);
}

void WebAccess_Test::companionWordsFollowRemoteGoPinAndMode()
{
    Chaser *list = runShow();
    Q_UNUSED(list);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(QStringLiteral("Backs"));
    m_doc->addFixtureGroup(grp);
    grp->setMaster(true);
    ShowControl *sc = m_doc->showControl();
    int runs = 0;
    sc->setRunHandler([&](const ShowControl::Request &, ShowControl::Route) { ++runs; return true; });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));

    const QStringList words = {
        QStringLiteral("go|2"), QStringLiteral("standby|next"), QStringLiteral("hit"),
        QStringLiteral("blackout|on"), QStringLiteral("grand|10"), QStringLiteral("nudge|grand|-5"),
        QStringLiteral("nudge|master|%1|-5").arg(grp->id()) };
    // remote GO off (the default): every one refused, nothing moves
    for (const QString &w : words)
        ws->sendTextMessage(QStringLiteral("QLC+RUN|") + w);
    QTRY_COMPARE(heard.count(QStringLiteral("RUN|ack|go|refused")), 1);
    QTRY_COMPARE(heard.count(QStringLiteral("RUN|ack|nudge|refused")), 2);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|blackout|refused")));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|hit|refused")));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|grand|refused")));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|standby|refused")));
    QCOMPARE(runs, 0);
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    QCOMPARE(int(m_doc->inputOutputMap()->grandMasterValue()), 255);
    QCOMPARE(int(grp->masterLevel()), 255);

    // on, with a PIN: needpin until the session gave it
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QTRY_VERIFY(stateObject(heard).value(QStringLiteral("pin")).toBool());
    heard.clear();
    for (const QString &w : words)
        ws->sendTextMessage(QStringLiteral("QLC+RUN|") + w);
    QTRY_COMPARE(heard.count(QStringLiteral("RUN|ack|nudge|needpin")), 2);
    QCOMPARE(runs, 0);
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go|2"));
    QTRY_COMPARE(runs, 1);
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::aSpinIsOneNudge()
{
    // The module sends one nudge for a whole spin (tools/companion-module
    // coalesces them); the app adds a big delta in one step, so a flood
    // of small ones and one big one end in the same place.
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(QStringLiteral("Backs"));
    m_doc->addFixtureGroup(grp);
    grp->setMaster(true);
    grp->setMasterLevel(percentLevel(20));
    WebAccessRun run(m_doc);
    for (int i = 0; i < 30; ++i)
        QCOMPARE(run.nudgeMaster(grp->id(), 1, true), WebAccessRun::Done);
    QCOMPARE(int(grp->masterLevel()), int(percentLevel(50)));
    grp->setMasterLevel(percentLevel(20));
    QCOMPARE(run.nudgeMaster(grp->id(), 30, true), WebAccessRun::Done);
    QCOMPARE(int(grp->masterLevel()), int(percentLevel(50)));
}

void WebAccess_Test::thePinIsAskedOncePerSession()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    ShowControl *sc = m_doc->showControl();
    int calls = 0;
    sc->setRunHandler([&](const ShowControl::Request &, ShowControl::Route route) {
        if (route == ShowControl::RouteWeb)
            ++calls;
        return true;
    });
    startWeb(false);
    QStringList heard, heard2;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(heard.first().contains(QStringLiteral("\"pin\":true")));

    // before the PIN: nothing goes
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|needpin")));
    QCOMPARE(calls, 0);
    // a wrong PIN does not open it
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|1111"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|bad")));
    heard.clear();   // a state broadcast may follow the ack, so ask by content
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|needpin")));
    QCOMPARE(calls, 0);
    // the right one opens the session: every GO after it goes, no more asking
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|back"));
    QTRY_COMPARE(calls, 2);

    // another phone is its own session
    QWebSocket *other = runPage(&heard2);
    other->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("RUN|ack|go|needpin")));
    QCOMPARE(calls, 2);
    dropPage(ws);
    dropPage(other);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::aLateGoFromThePageIsNotPlayed()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::Command> played;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        if (route == ShowControl::RouteWeb)
            played << r.command;
        return true;
    });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    auto stamp = [&]() {
        heard.clear();
        ws->sendTextMessage(QStringLiteral("QLC+RUN|beat"));
        if (!QTest::qWaitFor([&]() { return heardAn(heard, QStringLiteral("RUN|beat|")); }))
            return QString();
        return heard.filter(QStringLiteral("RUN|beat|")).last().section(QLatin1Char('|'), 2);
    };
    const QString now = stamp();
    QVERIFY(!now.isEmpty());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|at|%1|go").arg(now));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|ok")));
    QCOMPARE(played, QList<ShowControl::Command>{ ShowControl::Go });
    // The same press, arriving after a stall: refused, and said.
    QTest::qWait(WebAccessRun::kLateMs + 100);
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|at|%1|go").arg(now));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|late")));
    // Nonsense for a stamp, or one from the future (another run of the console), plays nothing.
    for (const char *bad : { "x", "99999999999" })
    {
        heard.clear();
        ws->sendTextMessage(QStringLiteral("QLC+RUN|at|%1|back").arg(QLatin1String(bad)));
        QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|back|late")));
    }
    // One inside another is no press at all, however many: nothing said, nothing played.
    {
        const QString again = stamp();
        heard.clear();
        ws->sendTextMessage(QStringLiteral("QLC+RUN|") + QStringLiteral("at|%1|").arg(again).repeated(5000)
                            + QStringLiteral("back"));
        ws->sendTextMessage(QStringLiteral("QLC+RUN|beat"));
        QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|beat|")));
        QVERIFY(!heardAn(heard, QStringLiteral("RUN|ack|")));
    }
    QCOMPARE(played.size(), 1);
    // Companion and a wired remote send no stamp: as ever.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|back"));
    QTRY_COMPARE(played.size(), 2);
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::aNewPinIsAskedOfAPageThatWasIn()
{
    runShow();
    ShowOperate *op = m_doc->operateSettings();
    op->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    int calls = 0;
    sc->setRunHandler([&](const ShowControl::Request &, ShowControl::Route) { ++calls; return true; });
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    auto go = [&](const QString &answer) {
        heard.clear();
        ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
        return QTest::qWaitFor([&]() { return heardAn(heard, QStringLiteral("RUN|ack|go|") + answer); });
    };
    auto pin = [&](const QString &p, const QString &answer) {
        heard.clear();
        ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|") + p);
        return QTest::qWaitFor([&]() { return heardAn(heard, QStringLiteral("RUN|pin|") + answer); });
    };

    // No PIN in the show: any answer is right, and a GO goes.
    QVERIFY(pin(QStringLiteral("0000"), QStringLiteral("ok")));
    QVERIFY(go(QStringLiteral("ok")));
    // One is set: the page is asked for it.
    QVERIFY(op->setPin(QStringLiteral("4321")));
    QVERIFY(go(QStringLiteral("needpin")));
    QVERIFY(pin(QStringLiteral("4321"), QStringLiteral("ok")));
    QVERIFY(go(QStringLiteral("ok")));
    // Changed: asked again, on the Focus page's commands too.
    QVERIFY(op->setPin(QStringLiteral("8765")));
    QVERIFY(go(QStringLiteral("needpin")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|rb"));
    QTRY_VERIFY2(heardAn(heard, QStringLiteral("FOCUS|ack|press|needpin")), qPrintable(heard.join(QLatin1Char('\n'))));
    QCOMPARE(calls, 2);
    QVERIFY(pin(QStringLiteral("8765"), QStringLiteral("ok")));
    QVERIFY(go(QStringLiteral("ok")));
    QCOMPARE(calls, 3);
    dropPage(ws);
    sc->setRunHandler(nullptr);
}

void WebAccess_Test::twoPhonesClearTwoLasersThroughTheShow()
{
    ShowTreeController *st = m_doc->showTree();
    quint32 address = 0;
    auto add = [&](const QString &name) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address++);
        if (name.endsWith(QLatin1String("LASER")))
        {
            // His lasers' own: the definition says Laser, class 3R.
            QLCFixtureDef *def = new QLCFixtureDef();
            def->setManufacturer(QStringLiteral("Starry"));
            def->setModel(name);
            def->setType(QLCFixtureDef::Laser);
            QLCChannel *ch = new QLCChannel();
            ch->setName(QStringLiteral("Output"));
            ch->setGroup(QLCChannel::Intensity);
            def->addChannel(ch);
            QLCFixtureMode *mode = new QLCFixtureMode(def);
            mode->setName(QStringLiteral("1ch"));
            mode->insertChannel(ch, 0);
            QLCPhysical ph;
            ph.setLaserClass(QLCPhysical::LaserClass3R);
            mode->setPhysical(ph);
            def->addMode(mode);
            f->setFixtureDefinition(def, mode);
        }
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        return qMakePair(f, g->id());
    };
    const auto wash = add(QStringLiteral("Wash")), sl = add(QStringLiteral("SL-LASER")),
               sr = add(QStringLiteral("SR-LASER"));
    auto level = [this](const QString &name, int v) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
        p->setName(name);
        p->setValue(v);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 full = level(QStringLiteral("Full"), 255), out = level(QStringLiteral("Out"), 0);
    auto set = [st](quint32 cue, quint32 group, quint32 palette) {
        ShowTree::Target t;
        t.groups << group;
        return st->setTargetLook(cue, t, st->lookForPalette(palette));
    };
    const quint32 listId = st->addCueList(st->addProduction(QStringLiteral("Feb")), QStringLiteral("Main"));
    const quint32 preset = st->addCue(listId, -1, QStringLiteral("Preset"));
    const quint32 setup = st->addCue(listId, 0, QStringLiteral("Setup"));
    const quint32 verse = st->addCue(listId, 1, QStringLiteral("Verse"));
    const quint32 chorus = st->addCue(listId, 2, QStringLiteral("Chorus"));
    const quint32 dark = st->addCue(listId, 3, QStringLiteral("Lasers out"));
    for (quint32 laser : { sl.second, sr.second })
    {
        QVERIFY(set(preset, laser, out));
        QVERIFY(set(setup, laser, full));
        QVERIFY(set(dark, laser, out));
    }
    QVERIFY(set(preset, wash.second, full));
    QVERIFY(set(verse, wash.second, out));      // the lasers track on
    QVERIFY(set(chorus, wash.second, full));
    Chaser *list = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(list != nullptr);
    m_doc->showControl()->setMainCueList(list->id());

    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 one = k->addSpotter(QStringLiteral("SL-SP1")), two = k->addSpotter(QStringLiteral("SL-SP2"));
    for (const Fixture *f : { sl.first, sr.first })
    {
        QVERIFY2(k->hazards().contains(f->id()) && !k->isBurstHazard(f->id()), qPrintable(f->name()));
        QVERIFY(k->setSpottersOf(f->id(), { one, two }));
    }
    m_doc->setMode(Doc::Operate);

    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    auto state = [](const QStringList &h) {
        const QStringList all = h.filter(QStringLiteral("SPOT|state|"));
        return all.isEmpty() ? QJsonObject()
                             : QJsonDocument::fromJson(all.last().section(QLatin1Char('|'), 2).toUtf8()).object();
    };
    QStringList heard1, heard2;
    auto phone = [&](QStringList *heard, const QString &name) {
        QWebSocket *ws = runPage(heard);
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
        ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|") + name);
        beatOn(ws, false);
        return ws;
    };
    QWebSocket *p1 = phone(&heard1, QStringLiteral("SL-SP1")), *p2 = phone(&heard2, QStringLiteral("SL-SP2"));
    QTRY_VERIFY(state(heard1).value("known").toBool() && state(heard2).value("known").toBool());

    // What the universe's own thread does each tick; there is none here.
    struct Faders : Universe
    {
        using Universe::processFaders;
    };
    auto run = [this](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms)
        {
            m_doc->masterTimer()->timerTick();
            const QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            for (Universe *u : ua)
                (u->*&Faders::processFaders)();
            m_doc->inputOutputMap()->releaseUniverses(false);
            QTest::qWait(int(MasterTimer::tick()));
        }
    };
    auto lasers = [&]() {
        const QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray now = *ua.first()->postGMValues();
        m_doc->inputOutputMap()->releaseUniverses(false);
        return qMakePair(int(uchar(now.at(int(sl.first->address())))), int(uchar(now.at(int(sr.first->address())))));
    };
    const auto ON = qMakePair(255, 255), OFF = qMakePair(0, 0);
    // Long enough between two GOs that neither is taken for a double press.
    auto play = [&](ShowControl::Command c) {
        ShowControl::Request r;
        r.command = c;
        r.chaser = list->id();
        m_doc->showControl()->execute(r);
        run(500);
    };
    auto cue = [&]() { return list->currentStepIndex(); };
    auto arm = [&](QWebSocket *ws, const QStringList &heard) {
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1|%1").arg(qint64(state(heard).value("seen").toDouble())));
    };

    // 1. Both arm on the preset, then GO, GO, GO: on from Setup, and nothing disarms.
    play(ShowControl::Go);
    QCOMPARE(cue(), 0);
    arm(p1, heard1);
    arm(p2, heard2);
    QTRY_VERIFY(k->armedFor(sl.first->id()) && k->armedFor(sr.first->id()));
    QCOMPARE(lasers(), OFF);
    for (int step = 1; step <= 3; ++step)
    {
        play(ShowControl::Go);
        QCOMPARE(cue(), step);
        QCOMPARE(lasers(), ON);
        QVERIFY(k->isSpotterArmed(one) && k->isSpotterArmed(two));
        QTRY_COMPARE(state(heard1).value("call").toString(), state(heard2).value("call").toString());
        QVERIFY2(QStringList({ "ON", "GO" }).contains(state(heard1).value("call").toString()),
                 qPrintable(state(heard1).value("call").toString()));
    }
    // 2. The cue that puts them out does; still armed, and Back lights them again.
    play(ShowControl::Go);
    QCOMPARE(cue(), 4);
    QCOMPARE(lasers(), OFF);
    QVERIFY(k->armedFor(sl.first->id()));
    // 3. Back to Setup, only one phone armed: dark. The second arms late: still dark.
    p2->sendTextMessage(QStringLiteral("QLC+SPOT|arm|0"));
    QTRY_VERIFY(!k->isSpotterArmed(two));
    play(ShowControl::Back);
    play(ShowControl::Back);
    play(ShowControl::Back);
    QCOMPARE(cue(), 1);
    QCOMPARE(lasers(), OFF);
    arm(p2, heard2);
    QTRY_VERIFY(k->armedFor(sl.first->id()));
    run(300);
    QCOMPARE(lasers(), OFF);
    // GO, then Back into Setup: on, with no more taps on a phone.
    play(ShowControl::Go);
    play(ShowControl::Back);
    QCOMPARE(cue(), 1);
    QCOMPARE(lasers(), ON);
    // 4. One phone falls silent (asleep, out of the Wi-Fi): both dark within its lease.
    beatOff(p1);
    run(OutputRuleKeeper::kSpotterLeaseMs + 400);
    QCOMPARE(lasers(), OFF);
    QVERIFY(!k->armedFor(sr.first->id()));
    // Back and armed again: dark until the next cue that sets them, then on.
    beatOn(p1, false);
    QTRY_VERIFY(!state(heard1).value("armMine").toBool());
    arm(p1, heard1);
    QTRY_VERIFY(k->armedFor(sr.first->id()));
    run(300);
    QCOMPARE(lasers(), OFF);
    play(ShowControl::Go);
    QCOMPARE(lasers(), ON);
    // Locked out at the board: dark, and both phones say so, not ARMED.
    k->setHazardLockout(true);
    run(100);
    QCOMPARE(lasers(), OFF);
    QTRY_COMPARE(state(heard1).value("call").toString(), QStringLiteral("LOCKED OUT"));
    QTRY_COMPARE(state(heard2).value("call").toString(), QStringLiteral("LOCKED OUT"));
    k->setHazardLockout(false);
    QTRY_COMPARE(state(heard1).value("call").toString(), QStringLiteral("SAFE"));
    QVERIFY(!k->isSpotterArmed(one) && !k->isSpotterArmed(two));
    arm(p1, heard1);
    arm(p2, heard2);
    QTRY_VERIFY(k->armedFor(sr.first->id()));
    play(ShowControl::Back);
    QCOMPARE(lasers(), ON);
    // 5. Either phone's KILL: dark at once, and it stays dark on the next GO.
    p2->sendTextMessage(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(!k->armedFor(sl.first->id()));
    run(100);
    QCOMPARE(lasers(), OFF);
    play(ShowControl::Go);
    QCOMPARE(lasers(), OFF);
    m_doc->setMode(Doc::Design);
    dropPage(p1);
    dropPage(p2);
}

void WebAccess_Test::tooManyWrongPinsLockTheGate()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    for (int i = 0; i < 6; ++i)
        ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|000%1").arg(i));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|locked")));
    // even the right PIN waits out the lockout
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_COMPARE(heard.last(), QStringLiteral("RUN|pin|locked"));
    dropPage(ws);
}

void WebAccess_Test::stateReachesThePage()
{
    Chaser *list = runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    // stopped: the production and list, and the cue on standby as next
    const QString first = heard.first();
    QVERIFY2(first.contains(QStringLiteral("\"production\":\"Tonight\"")), qPrintable(first));
    QVERIFY(first.contains(QStringLiteral("\"list\":\"Act One\"")));
    QVERIFY(first.contains(QStringLiteral("\"running\":false")));
    QVERIFY(first.contains(QStringLiteral("\"name\":\"Open\"")));
    QVERIFY(!first.contains(QStringLiteral("\"now\"")));

    // a GO from the page (no App here: ShowControl plays it) comes back
    // as the cue on now and the one after it
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|ok")));
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QTRY_VERIFY_WITH_TIMEOUT(heard.last().contains(QStringLiteral("\"running\":true"))
                             && heard.last().contains(QStringLiteral("\"now\":{\"name\":\"Open\"")), 5000);
    QVERIFY(heard.last().contains(QStringLiteral("\"name\":\"Verse\"")));

    // ...and so does a GO from anywhere else (a key, the pad, OSC)
    QVERIFY(m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QTRY_VERIFY_WITH_TIMEOUT(heard.last().contains(QStringLiteral("\"now\":{\"name\":\"Verse\"")), 5000);

    // a page that has gone stops the polling
    dropPage(ws);
    QTRY_COMPARE(m_web->m_runClients.count(), 0);
    QVERIFY(!m_web->m_run->m_timer.isActive());
    list->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
}

void WebAccess_Test::aPageNeedsAnAccountWithAccounts()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    int calls = 0;
    m_doc->showControl()->setRunHandler([&](const ShowControl::Request &, ShowControl::Route) { ++calls; return true; });
    // -wa, no accounts yet, and a visitor from the "network": no page, no GO
    const QString passwd = m_home.filePath(QStringLiteral("run_passwd"));
    startWeb(true, passwd);
    m_web->m_trustLoopback = false;
    const QByteArray reply = http("GET /run HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(!reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QCOMPARE(calls, 0);
    m_doc->showControl()->setRunHandler(nullptr);
}

// Changelog (One GO path): the web page's Play / Next / Previous on a VC Cue List
// that holds a Show Tree list send GO / Back through the Show Control path.
void WebAccess_Test::thePageDrivesAShowTreeCueListThroughTheOneGoPath()
{
    Chaser *tree = runShow();
    ShowControl *sc = m_doc->showControl();
    QVERIFY(sc->isTreeGoList(tree->id()));
    QList<QPair<ShowControl::Command, ShowControl::Route>> seen;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        seen << qMakePair(r.command, route);
        return sc->execute(r);
    });
    auto cleanup = qScopeGuard([&]() {
        sc->setRunHandler(nullptr);
        m_doc->masterTimer()->stopAllFunctions();
        m_doc->setMode(Doc::Design);
    });
    m_doc->setMode(Doc::Operate);
    VCCueList *cl = new VCCueList(m_vc->contents(), m_doc);
    m_vc->addWidgetInMap(cl);
    cl->setChaser(tree->id());
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    const QString id = QString::number(cl->id());
    MasterTimer *timer = m_doc->masterTimer();

    // Play on a stopped list: a GO
    ws->sendTextMessage(id + QStringLiteral("|PLAY"));
    QTRY_VERIFY(!seen.isEmpty());
    QCOMPARE(seen.last(), qMakePair(ShowControl::Go, ShowControl::RouteVcCueList));
    timer->timerTick();
    timer->timerTick();
    QVERIFY(tree->isRunning());

    // Next and Previous on the running list: GO and Back, same route
    seen.clear();
    ws->sendTextMessage(id + QStringLiteral("|NEXT"));
    QTRY_COMPARE(seen.size(), 1);
    QCOMPARE(seen.last(), qMakePair(ShowControl::Go, ShowControl::RouteVcCueList));
    ws->sendTextMessage(id + QStringLiteral("|PREV"));
    QTRY_COMPARE(seen.size(), 2);
    QCOMPARE(seen.last(), qMakePair(ShowControl::Back, ShowControl::RouteVcCueList));

    // Stop: the list ends
    ws->sendTextMessage(id + QStringLiteral("|STOP"));
    QTRY_VERIFY(seen.size() >= 3);
    for (int i = 0; i < 4; ++i)
        timer->timerTick();
    QVERIFY(!tree->isRunning());
    dropPage(ws);
}

// Changelog (4.14.4): the upload pickers take only what they can store.
void WebAccess_Test::theUploadPickersTakeOnlyFixtureFiles()
{
    startWeb(false);
    const QByteArray reply = http("GET /config HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    // the fixture picker: .qxf and .d4, posting to /loadFixture
    const int form = reply.indexOf("action=\"/loadFixture\"");
    QVERIFY(form >= 0);
    const QByteArray after = reply.mid(form, 400);
    QVERIFY(after.contains("accept=\".qxf,.d4\""));
    QVERIFY(after.contains("name=\"qlcfxi\""));
    // the project picker on the Virtual Console's page takes a show, not a fixture
    const QByteArray main = http("GET /virtualConsole HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY(main.contains("accept=\".qxw\""));
    QVERIFY(!main.contains("accept=\".qxf"));
}

/* A phone at the plain address got QLC+'s old page (Load project, Simple Desk,
   Configuration, "Widget not supported"), with no way to the pages made for
   it. A button for each of those now; the old page is a link down, and what
   goes back to it finds it. */
void WebAccess_Test::thePlainAddressHasAButtonForEachPhonePage()
{
    startWeb(false);
    auto get = [this](const QByteArray &path) {
        return http("GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    };
    const QByteArray page = get("/");
    QVERIFY2(page.startsWith("HTTP/1.1 200"), page.left(60).constData());
    QVERIFY(page.contains("width=device-width"));            // sized for a phone
    QVERIFY(!page.contains("/loadProject"));
    QStringList names;
    int from = 0;
    const QRegularExpression button(QStringLiteral("<a class=\"page\" href=\"([^\"]+)\"><b>([^<]+)</b><span>([^<]+)</span>"));
    const QString text = QString::fromUtf8(page);
    for (QRegularExpressionMatch m = button.match(text, from); m.hasMatch(); m = button.match(text, from))
    {
        names << m.captured(2);
        from = int(m.capturedEnd());
        // Each opens its page, and not the old one.
        const QByteArray there = get(m.captured(1).toLatin1());
        QVERIFY2(there.startsWith("HTTP/1.1 200"), qPrintable(m.captured(1)));
        QVERIFY2(!there.contains("/loadProject"), qPrintable(m.captured(1)));
    }
    QCOMPARE(names, QStringList({ "Run", "Crew", "Spotter", "Stage manager", "Focus" }));

    // The old page, one link down; Simple Desk and Configuration go back to it.
    QVERIFY(page.contains("href=\"/virtualConsole\""));
    const QByteArray old = get("/virtualConsole");
    QVERIFY(old.contains("/loadProject"));
    QVERIFY(old.contains("href=\"/simpleDesk\""));
    QVERIFY(old.contains("href=\"/config\""));
    for (const QByteArray &path : { QByteArray("/simpleDesk"), QByteArray("/config") })
        QVERIFY2(get(path).contains("href=\"/virtualConsole\""), path.constData());

    // Before anybody has an account only Configuration opens: the page says so.
    const QString first = WebAccessHome::html(WebAccessHome::FirstAdmin);
    QCOMPARE(first.count(QStringLiteral("href=")), 1);
    QVERIFY(first.contains(QStringLiteral("href=\"/config\"")));
}

/* LIVE on the phone pages was red, the colour of their STOP: green, as in
   the app. */
void WebAccess_Test::liveIsGreenOnEveryPhonePage()
{
    const QMap<QString, QString> pages = { { "run", WebAccessRun::html() }, { "crew", WebAccessCrew::html() },
                                           { "spotter", WebAccessSpotter::html() }, { "calls", WebAccessCalls::html() },
                                           { "focus", WebAccessFocus::html() } };
    const QRegularExpression chip(QStringLiteral("\\.chip\\.live\\{background:(#[0-9a-f]{6});color:(#[0-9a-f]{3,6})\\}"));
    for (auto it = pages.constBegin(); it != pages.constEnd(); ++it)
    {
        const QRegularExpressionMatch m = chip.match(it.value());
        QVERIFY2(m.hasMatch(), qPrintable(it.key()));
        const QColor c(m.captured(1));
        QVERIFY2(c.green() > c.red() && c.green() > c.blue(), qPrintable(it.key() + ' ' + m.captured(1)));
    }
}

// Changelog (4.14.4): the keypad page has Enter and Clear, and what its Enter sends
// ("CH|channel|value") sets the Simple Desk channel.
void WebAccess_Test::theKeypadPageSendsChannelsToTheDesk()
{
    startWeb(false);
    // the page as shipped (the web folder is not installed beside a test)
    // __FILE__ is relative on some builds (the Linux leg): also look up from
    // the working directory for the source tree's webaccess/res.
    QString path = QFileInfo(QStringLiteral(__FILE__)).dir().filePath(QStringLiteral("../res/keypad.html"));
    for (QDir up = QDir::current(); !QFileInfo::exists(path); )
    {
        const QString here = up.filePath(QStringLiteral("webaccess/res/keypad.html"));
        if (QFileInfo::exists(here))
            path = here;
        else if (!up.cdUp())
            break;
    }
    QFile page(path);
    QVERIFY2(page.open(QIODevice::ReadOnly), "webaccess/res/keypad.html not found");
    const QByteArray reply = page.readAll();
    QVERIFY(reply.contains("commInput"));
    QVERIFY(reply.contains("event.key === 'Enter'"));
    QVERIFY(reply.contains("\"CH|\" + c + \"|\" + v"));
    QVERIFY(reply.contains(">CLR<"));

    QCOMPARE(int(m_sd->getAbsoluteChannelValue(4)), 0);
    QVERIFY(wsRoundTrip({ QStringLiteral("CH|5|200"), QStringLiteral("CH|6|90") }).isEmpty());
    QCOMPARE(int(m_sd->getAbsoluteChannelValue(4)), 200);
    QCOMPARE(int(m_sd->getAbsoluteChannelValue(5)), 90);
}

// Changelog (4.14.4): the slider's top label is escaped in the page.
void WebAccess_Test::aSliderTopLabelIsEscapedInThePage()
{
    startWeb(false);
    VCSlider *slider = new VCSlider(m_vc->contents(), m_doc);
    const QList<QLabel *> labels = slider->findChildren<QLabel *>();
    QVERIFY(!labels.isEmpty());
    const QString bad = QStringLiteral("<img src=x onerror=alert(3)>&");
    QLabel *top = nullptr;
    for (QLabel *l : labels)
        if (l->text() == slider->topLabelText())
        {
            top = l;
            break;
        }
    QVERIFY(top != nullptr);
    top->setText(bad);
    QCOMPARE(slider->topLabelText(), bad);
    const QString html = m_web->getSliderHTML(slider);
    QVERIFY2(!html.contains(QLatin1String("<img src=x")), "the slider's top label was emitted as live HTML");
    QVERIFY(html.contains(QLatin1String("&lt;img src=x onerror=alert(3)&gt;&amp;")));
}

/*****************************************************************************
 * The focus remote and the gamepad (Steam Deck, phone)
 *****************************************************************************/

#include "webaccessfocus.h"
#include "webaccessgamepad.h"
#include "programmercontroller.h"
#include "controllerscheme.h"
#include "monitorproperties.h"
#include "focussession.h"
#include "focuscalls.h"
#include "stagetarget.h"
#include "qlcphysical.h"
#include "qlcfixturehead.h"
#include "showstatus.h"
#include "padrun.h"
#include "teachingsettings.h"

namespace {
/* A 540/270 spot: pan, tilt, dimmer, placed at (x, y) metres, hung at 5 m
   (as focuscalls_test's). */
Fixture *focusSpot(Doc *doc, const QString &name, float x, float y)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Web Spot " + name);
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    const char *names[] = { "Pan", "Tilt", "Dimmer" };
    QLCFixtureHead head;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(doc->fixtures().size() * 3));
    doc->addFixture(fxi);
    doc->monitorProperties()->setFixturePosition(fxi->id(), 0, 0, QVector3D(x * 1000.0f, y * 1000.0f, 5.0f));
    return fxi;
}

FixtureGroup *focusGroup(Doc *doc, const QString &name, const QList<Fixture *> &members)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    g->setSize(QSize(int(members.size()), 1));
    for (int i = 0; i < members.size(); ++i)
        g->assignFixture(members.at(i)->id(), QLCPoint(i, 0));
    doc->addFixtureGroup(g);
    return g;
}

/* Two focus calls running on the console: "DH" (A, B -> DSC) and "AT"
   (C -> Solo). Returns the three spots. */
QList<Fixture *> startFocusCalls(Doc *doc)
{
    Fixture *a = focusSpot(doc, "Spot A", 2.0f, 2.0f);
    Fixture *b = focusSpot(doc, "Spot B", 4.0f, 2.0f);
    Fixture *c = focusSpot(doc, "Spot C", 6.0f, 2.0f);
    FixtureGroup *dh = focusGroup(doc, "DH", { a, b });
    FixtureGroup *at = focusGroup(doc, "AT", { c });
    StageTarget *dsc = doc->monitorProperties()->addStageTarget();
    dsc->setName("DSC");
    dsc->setPosition(QVector3D(5.0f, 6.0f, 0.0f));
    StageTarget *solo = doc->monitorProperties()->addStageTarget();
    solo->setName("Solo");
    solo->setPosition(QVector3D(1.0f, 7.0f, 0.0f));
    FocusSession::Reference r1, r2;
    r1.kind = r2.kind = FocusSession::Reference::Target;
    r1.id = dsc->id();
    r2.id = solo->id();
    FocusCall c1, c2;
    c1.groups << dh->id();
    c1.target = r1;
    c2.groups << at->id();
    c2.target = r2;
    FocusCalls *calls = doc->programmer()->focusCalls();
    calls->setCalls({ c1, c2 });
    FocusSession *s = doc->programmer()->focusSession();
    s->setFlashEnabled(false);
    FocusSession::Options o;
    o.calls = calls->sessionCalls();
    o.order = FocusSession::AsGiven;
    QString why;
    if (!s->start(o, &why))
        qWarning() << "focus did not start:" << why;
    return { a, b, c };
}

QJsonObject newestFocusState(const QStringList &h)
{
    for (int i = h.count() - 1; i >= 0; --i)
        if (h.at(i).startsWith(QStringLiteral("FOCUS|state|")))
            return QJsonDocument::fromJson(h.at(i).mid(12).toUtf8()).object();
    return QJsonObject();
}
}

void WebAccess_Test::theSpotterPageIsServed()
{
    startWeb(false);
    const QByteArray reply = http("GET /spotter HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QVERIFY(reply.contains("QLC+SPOT|hello"));
    QVERIFY(reply.contains("QLC+SPOT|beat|"));
    QVERIFY(reply.contains("width=device-width"));
    QVERIFY(reply.contains(">HOLD</button>"));
    // names go in as text, never as markup
    QVERIFY(!reply.contains("innerHTML"));
}

void WebAccess_Test::aSpottersPhoneHoldsAndLetsGo()
{
    // A CO2 jet (guessed a Burst hazard) fired by the second cue.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    QVERIFY(m_doc->addFixture(jet));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("CO2 jet"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(jet->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    runShow();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList list = st->productions().first().lists.first();
    ShowTree::Target t;
    t.groups << g->id();
    QVERIFY(st->setTargetLook(list.cues.at(1).id, t, st->lookForPalette(full->id())));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->isBurstHazard(jet->id()));
    QVERIFY(k->setSpotterOf(jet->id(), QStringLiteral("SL pyro")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    // The page hears everything late, as CI's slow runner's did (2026-12-04).
    m_pageLagMs = 300;
    startWeb(false);

    QStringList heard, heard2;
    // The last state a page heard (an ack may come after it).
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|state|")));
    QVERIFY2(state(heard).contains(QStringLiteral("\"spotters\":[\"SL pyro\"]")), qPrintable(state(heard)));
    QVERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    QVERIFY2(state(heard).contains(QStringLiteral("\"pin\":true")), qPrintable(state(heard)));
    // The next cue that fires the jet, by number and name.
    QVERIFY2(state(heard).contains(QStringLiteral("\"name\":\"Verse\"")), qPrintable(state(heard)));

    // Before the PIN: no hold.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|needpin")));
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    // A finger on the glass: the page beats (down) for as long as it holds.
    beatOn(ws, true);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"mine\":true")));

    // A second phone on the same spotter only watches.
    QWebSocket *other = runPage(&heard2);
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    other->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("RUN|pin|ok")));
    QTRY_VERIFY(state(heard2).contains(QStringLiteral("\"elsewhere\":true")));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|ack|elsewhere")));
    // ... and its up, or its beat saying up, lets nothing go.
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|beat|0"));
    QTest::qWait(200);
    QVERIFY(k->spotterHeld(QStringLiteral("SL pyro")));

    // The holder's beats keep it past a lease; its up lets go.
    QTest::qWait(2 * OutputRuleKeeper::kSpotterLeaseMs);
    QVERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    beatOff(ws);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    QTRY_VERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // Held again, then the page closed: let go at once.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(ws, true);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    dropPage(ws);
    QTRY_VERIFY_WITH_TIMEOUT(!k->spotterHeld(QStringLiteral("SL pyro")), OutputRuleKeeper::kSpotterLeaseMs / 2);
    // The other phone may hold now.
    heard2.clear();
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(other, true);
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|ack|ok")));
    QVERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    // A phone that stops beating lets go when its lease runs out.
    beatOff(other);
    QTRY_VERIFY_WITH_TIMEOUT(!k->spotterHeld(QStringLiteral("SL pyro")), OutputRuleKeeper::kSpotterLeaseMs * 3);
    QVERIFY(k->spotterNeedsRelease(QStringLiteral("SL pyro")));
    QTRY_VERIFY(state(heard2).contains(QStringLiteral("\"release\":true")));
    dropPage(other);
}

void WebAccess_Test::aSpotterPhoneIsCheapAndKeptHonest()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    QVERIFY(m_doc->addFixture(jet));
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->setSpotterOf(jet->id(), QStringLiteral("SL pyro")));
    QVERIFY(k->setSpotterOf(5001, QStringLiteral("SR pyro")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard, heard2;
    QWebSocket *ws = runPage(&heard);
    QWebSocket *other = runPage(&heard2);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    other->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    QTRY_VERIFY(state(heard2).contains(QStringLiteral("\"known\":true")));

    // S1: a second of polls with nothing moving works out no cue again.
    const int before = m_web->m_spotter->cueLookups();
    QTest::qWait(1200);
    QCOMPARE(m_web->m_spotter->cueLookups(), before);
    // The show moves (a GO): worked out again, once.
    m_doc->showControl()->setMainCueList(qobject_cast<Chaser *>(
        m_doc->function(m_doc->showTree()->productions().first().lists.first().chaser))->id());
    emit m_doc->showControl()->commandHandled(QStringLiteral("go"), true);
    QTRY_VERIFY(m_web->m_spotter->cueLookups() > before);

    // S4e: the holder goes quiet; the other phone's beats keep nothing.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    for (int i = 0; i < 8; ++i)
    {
        other->sendTextMessage(QStringLiteral("QLC+SPOT|beat|1"));
        QTest::qWait(OutputRuleKeeper::kSpotterLeaseMs / 4);
    }
    QTRY_VERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    QTRY_VERIFY(!k->spotterNeedsRelease(QStringLiteral("SL pyro")));

    // N5: another PIN set while a phone holds: the hold let go, the phone locked.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    QTRY_VERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"pin\":true")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|needpin")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|2468"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));

    // S2: a change of spotters while a press is on its way: not a fresh one.
    QVERIFY(k->setSpotterOf(5002, QStringLiteral("AA pyro")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|release")));
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // The lift, then a press: held.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    dropPage(ws);
    dropPage(other);
}

void WebAccess_Test::aReopenedShowWantsEachPhoneLifted()
{
    auto addJet = [this]() {
        Fixture *jet = new Fixture(m_doc);
        jet->setName(QStringLiteral("CO2 jet"));
        jet->setChannels(1);
        jet->setUniverse(0);
        jet->setAddress(20);
        m_doc->addFixture(jet);
        OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        k->rebuild();
        k->setSpotterOf(jet->id(), QStringLiteral("SL pyro"));
        return jet;
    };
    /* The pages hear everything late, as the CI macOS runner's did: a reply
       to a press before the reopen must not pass for the answer to the one
       after it (it did: a stale "ack|ok", 2026-12-04). */
    m_pageLagMs = 150;
    addJet();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    QStringList heard, heard2;
    QWebSocket *ws = runPage(&heard);
    QWebSocket *other = runPage(&heard2);
    for (QWebSocket *w : { ws, other })
    {
        w->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
        w->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
        w->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    }
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    // Its finger stays down across the reopen (the taped-down hold): it beats.
    beatOn(ws, true);
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    /* Every answer to the presses before the reopen heard first (the hold's
       ack is the last of them), so the one heard after it is its own. */
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|ok")));
    QTRY_VERIFY(heard2.join(QLatin1Char('\n')).contains(QStringLiteral("\"known\":true")));
    // The show opened again, the same spotter: all in one turn of the loop.
    m_doc->clearContents();
    addJet();
    QCOMPARE(k->spotters(), QStringList{ QStringLiteral("SL pyro") });
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    /* Before the event loop turns once more (no queued signal, no poll):
       every page that had picked refuses its next press. */
    QCOMPARE(m_web->m_webSocketsList.size(), 2);
    // With the PIN given again: what refuses it is the finger that never lifted.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    for (const auto *conn : m_web->m_webSocketsList)
        m_web->m_spotter->setUnlocked(conn);
    for (const auto *conn : m_web->m_webSocketsList)
        QCOMPARE(m_web->m_spotter->hold(conn, true), WebAccessSpotter::NeedsRelease);
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // The holder's press in flight: refused until it lifts.
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|")));
    QVERIFY2(heardAn(heard, QStringLiteral("SPOT|ack|release")), qPrintable(heard.join('\n')));
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    // The other phone is not stuck on "held elsewhere": a lift, a press, held.
    heard2.clear();
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|ack|")));
    QVERIFY2(!heardAn(heard2, QStringLiteral("SPOT|ack|elsewhere")), qPrintable(heard2.join('\n')));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    other->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    dropPage(ws);
    dropPage(other);
}

void WebAccess_Test::aSpotterPhoneArmsKillsAndFollowsARename()
{
    auto add = [this](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *jet = add(QStringLiteral("CO2 jet"), 20);
    Fixture *hazer = add(QStringLiteral("Hazer"), 21);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->hazards().contains(hazer->id()) && !k->isBurstHazard(hazer->id()));
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(lso != OutputRuleKeeper::kNoSpotter);
    QVERIFY(k->setSpottersOf(hazer->id(), { lso }));
    QVERIFY(k->setSpottersOf(jet->id(), { OutputRuleKeeper::kBoardOperator, lso }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    // The page hears everything late, as CI's slow runner's did (2026-12-04).
    m_pageLagMs = 300;
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|LSO"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    // A Running hazard on their list: the page offers ARM; the jet's list is shared.
    QVERIFY2(state(heard).contains(QStringLiteral("\"arms\":true")), qPrintable(state(heard)));
    QVERIFY2(state(heard).contains(QStringLiteral("\"armed\":false")), qPrintable(state(heard)));
    QVERIFY2(state(heard).contains(QStringLiteral("\"kind\":\"Running\"")), qPrintable(state(heard)));
    QVERIFY2(state(heard).contains(QStringLiteral("\"with\":[\"Board operator\"]")), qPrintable(state(heard)));

    // ARM before the PIN: refused.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|needpin")));
    QVERIFY(!k->isSpotterArmed(lso));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    // Armed, the page beats (no hold down) from here to its close.
    beatOn(ws, false);
    QTRY_VERIFY(k->isSpotterArmed(lso));
    QVERIFY(k->armedFor(hazer->id()));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"armMine\":true")));
    // Its beats keep the arm past a lease (no hold down).
    QTest::qWait(2 * OutputRuleKeeper::kSpotterLeaseMs);
    QVERIFY(k->isSpotterArmed(lso));

    // Renamed on the console: the phone stays on its spotter, still armed.
    QVERIFY(k->renameSpotter(lso, QStringLiteral("Laser safety")));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotter\":\"Laser safety\"")));
    QVERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    QVERIFY(k->isSpotterArmed(lso));

    // DISARM, ARM again.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|0"));
    QTRY_VERIFY(!k->isSpotterArmed(lso));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(k->isSpotterArmed(lso));

    // KILL from the phone: every hazard off and disarmed, the desk's arm too.
    k->armHazards();
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|killack|ok")));
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->isSpotterArmed(lso));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("Kill from the Laser safety phone")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));

    // Armed, then the page closed: disarmed at once.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(k->isSpotterArmed(lso));
    dropPage(ws);
    QTRY_VERIFY_WITH_TIMEOUT(!k->isSpotterArmed(lso), OutputRuleKeeper::kSpotterLeaseMs / 2);
}

/* Hazard workflow H4: a spotter's phone is "there" for the status lamps only
   while its page beats (four times a second); a page that goes quiet for
   1.5 s lapses to NO PHONE without closing, and a closed page is gone. */
void WebAccess_Test::aPhoneIsThereOnlyWhileItBeats()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(sl != OutputRuleKeeper::kNoSpotter);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *page = this;
    QVERIFY(!k->spotterPhoneHere(sl));
    sp->addClient(page);
    QVERIFY(!k->spotterPhoneHere(sl));      // saying hello is not being a spotter
    sp->pick(page, QStringLiteral("SL pyro"));
    QVERIFY(!k->spotterPhoneHere(sl));      // nor is a page without the PIN
    sp->setUnlocked(page);
    QVERIFY(k->spotterPhoneHere(sl));
    // Quiet for longer than the lapse: not there, though its socket is open.
    sp->setHeardAgo(page, int(WebAccessSpotter::PresenceMs) + 100);
    QVERIFY(!k->spotterPhoneHere(sl));
    QTest::qWait(600);                       // the poll runs: it stays lapsed
    QVERIFY(!k->spotterPhoneHere(sl));
    // A beat is the page saying it is there.
    sp->beat(page, false);
    QTRY_VERIFY(k->spotterPhoneHere(sl));
    // The page closing is gone at once.
    sp->removeClient(page);
    QVERIFY(!k->spotterPhoneHere(sl));
}

/* With no PIN nothing says who a phone is: it holds and arms nothing, a
   paired one neither. KILL only makes things safer. */
void WebAccess_Test::noPinNoPhoneHoldsOrArms()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(20);
    m_doc->addFixture(jet);
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("Hazer"));
    hazer->setChannels(1);
    hazer->setAddress(21);
    m_doc->addFixture(hazer);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet->id(), { sl }));
    QVERIFY(k->setSpottersOf(hazer->id(), { sl }));
    startWeb(false);
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *byName = this, *paired = &hazer;
    sp->addClient(byName);
    sp->addClient(paired);
    sp->pick(byName, QStringLiteral("SL pyro"));
    QCOMPARE(sp->pair(paired, k->spotterShowId(), sl, k->spotterToken(sl)), WebAccessSpotter::Done);
    auto now = [sp](const void *page) { return QJsonDocument::fromJson(sp->stateJson(page)).object(); };
    for (const void *page : { byName, paired })
    {
        QVERIFY(now(page).value("nopin").toBool());
        QVERIFY(now(page).value("kill").toBool());
        QCOMPARE(sp->hold(page, true), WebAccessSpotter::NeedPin);
        QCOMPARE(sp->arm(page, true, qint64(now(page).value("seen").toDouble())), WebAccessSpotter::NeedPin);
        QVERIFY(!k->isSpotterHeld(sl) && !k->isSpotterArmed(sl));
        QCOMPARE(sp->hold(page, false), WebAccessSpotter::Done);
        QCOMPARE(sp->kill(page), WebAccessSpotter::Done);
    }
    QVERIFY(!k->spotterPhoneHere(sl));

    // A PIN, given: they do.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QCOMPARE(sp->hold(byName, true), WebAccessSpotter::NeedPin);
    sp->setUnlocked(byName);
    QVERIFY(!now(byName).value("nopin").toBool() && !now(byName).value("pin").toBool());
    QVERIFY(k->spotterPhoneHere(sl));
    sp->hold(byName, false);
    QCOMPARE(sp->hold(byName, true), WebAccessSpotter::Done);
    QCOMPARE(sp->arm(byName, true, qint64(now(byName).value("seen").toDouble())), WebAccessSpotter::Done);
    QVERIFY(k->isSpotterHeld(sl) && k->isSpotterArmed(sl));
    // The PIN taken away: let go of, and no more.
    QVERIFY(m_doc->operateSettings()->setPin(QString()));
    QVERIFY(!k->isSpotterHeld(sl) && !k->isSpotterArmed(sl));
    sp->hold(byName, false);
    QCOMPARE(sp->hold(byName, true), WebAccessSpotter::NeedPin);
    sp->removeClient(byName);
    sp->removeClient(paired);
}

/* Safety review B1 (H4): web access torn down (off, a port or network change)
   never leaves the keeper saying a phone is there; a new server starts empty. */
void WebAccess_Test::webAccessGoneTakesItsPhonesWithIt()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    const void *page = this;
    m_web->m_spotter->addClient(page);
    m_web->m_spotter->pick(page, QStringLiteral("SL pyro"));
    m_web->m_spotter->setUnlocked(page);
    QVERIFY(k->spotterPhoneHere(sl));
    // The server is deleted with its page still connected: removeClient() never runs.
    delete m_web;
    m_web = nullptr;
    QVERIFY(!k->spotterPhoneHere(sl));
    // Said by a publisher that is then gone: it lapses by itself in the keeper.
    k->setSpotterPhones({ sl });
    QVERIFY(k->spotterPhoneHere(sl));
    // A server started later begins empty, whatever the keeper held.
    startWeb(false);
    QVERIFY(!k->spotterPhoneHere(sl));
}

/* Safety review N2 (H4): a page that has not given the show's PIN cannot hold
   anything yet, so it is NO PHONE (not SAFE) until it does. */
void WebAccess_Test::aPageWithoutThePinIsNoPhone()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    startWeb(false);
    const void *page = this;
    m_web->m_spotter->addClient(page);
    m_web->m_spotter->pick(page, QStringLiteral("SL pyro"));
    QVERIFY(!k->spotterPhoneHere(sl));
    m_web->m_spotter->setUnlocked(page);
    QVERIFY(k->spotterPhoneHere(sl));
}

void WebAccess_Test::aQrPairsAPhoneToItsSpotterAlone()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    m_doc->addFixture(jet);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(lso != OutputRuleKeeper::kNoSpotter && sr != OutputRuleKeeper::kNoSpotter);
    QVERIFY(k->setSpottersOf(jet->id(), { lso }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    // The page hears everything late, as CI's slow runner's did (2026-12-04).
    m_pageLagMs = 300;
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    auto pairMsg = [k](quint32 id, const QString &token) {
        return QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(id).arg(token);
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    // A guess, another spotter's secret, the right secret with another's id, no secret: nothing pairs.
    for (const QString &m : { pairMsg(lso, QStringLiteral("0123456789abcdef0123456789abcdef")),
                              pairMsg(lso, k->spotterToken(sr)), pairMsg(sr, k->spotterToken(lso)),
                              pairMsg(lso, QString()), pairMsg(OutputRuleKeeper::kBoardOperator, QString()),
                              pairMsg(777, k->spotterToken(lso)),
                              QStringLiteral("QLC+SPOT|pair|%1|LSO|%2").arg(k->spotterShowId(), k->spotterToken(lso)),
                              // Right spotter and secret, but another show's id (a copy, an old show).
                              QStringLiteral("QLC+SPOT|pair|0123456789abcdef|%1|%2").arg(lso).arg(k->spotterToken(lso)),
                              QStringLiteral("QLC+SPOT|pair||%1|%2").arg(lso).arg(k->spotterToken(lso)) })
    {
        heard.clear();
        ws->sendTextMessage(m);
        QTRY_VERIFY2(heardAn(heard, QStringLiteral("SPOT|pairack|bad")), qPrintable(m));
        QVERIFY2(state(heard).isEmpty() || state(heard).contains(QStringLiteral("\"known\":false")),
                 qPrintable(state(heard)));
    }
    // The right pair: that spotter, and no names to pick from.
    heard.clear();
    ws->sendTextMessage(pairMsg(lso, k->spotterToken(lso)));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|ok")));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotter\":\"LSO\"")));
    QVERIFY2(state(heard).contains(QStringLiteral("\"paired\":true")), qPrintable(state(heard)));
    QVERIFY2(state(heard).contains(QStringLiteral("\"spotters\":[]")), qPrintable(state(heard)));
    // A paired phone cannot pick someone else's name (nor back to the list).
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SR pyro"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|"));
    QTest::qWait(300);
    QVERIFY2(state(heard).contains(QStringLiteral("\"spotter\":\"LSO\"")), qPrintable(state(heard)));
    // Pairing is no PIN: the hold is still asked for it.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|needpin")));
    QVERIFY(!k->isSpotterHeld(lso));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(ws, true);
    QTRY_VERIFY(k->isSpotterHeld(lso));
    // Renamed on the console: still paired, still holding (the token is the id's).
    QVERIFY(k->renameSpotter(lso, QStringLiteral("Laser safety")));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotter\":\"Laser safety\"")));
    QVERIFY(state(heard).contains(QStringLiteral("\"paired\":true")));
    QVERIFY(k->isSpotterHeld(lso));
    // A new QR (a lost card): this phone is let go, and the old card pairs nobody.
    const QString oldToken = k->spotterToken(lso);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    QVERIFY(plan.reissueToken(lso));
    QVERIFY(k->setSpotterPlan(plan));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    QVERIFY(!k->isSpotterHeld(lso));
    heard.clear();
    ws->sendTextMessage(pairMsg(lso, oldToken));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|bad")));
    ws->sendTextMessage(pairMsg(lso, k->spotterToken(lso)));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    // The spotter removed: the phone is let go, and the card pairs nobody.
    const QString token = k->spotterToken(lso);
    QVERIFY(k->removeSpotter(lso));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    heard.clear();
    ws->sendTextMessage(pairMsg(lso, token));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|bad")));
    dropPage(ws);
}

void WebAccess_Test::theCrewPinLetsASpottersPhoneInAndNoFurther()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    m_doc->addFixture(jet);
    // A Running one too, to arm.
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("Hazer"));
    hazer->setChannels(1);
    hazer->setUniverse(0);
    hazer->setAddress(21);
    m_doc->addFixture(hazer);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet->id(), { lso }));
    QVERIFY(k->setSpottersOf(hazer->id(), { lso }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("4321")));
    m_doc->operateSettings()->setRemoteGo(true);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    startWeb(false);

    // As the page does on opening: the PIN first, then its card.
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    // No card yet: nobody to hold for.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|nospotter")));
    QVERIFY(!k->isSpotterHeld(lso));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(lso).arg(k->spotterToken(lso)));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(ws, true);
    QTRY_VERIFY(k->isSpotterHeld(lso));
    // Its page alone: GO on the same connection still wants the show's PIN.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|needpin")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|bad")));
    // Another crew PIN: the hold is let go and the page is locked again.
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("9753")));
    QTRY_VERIFY(!k->isSpotterHeld(lso));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|needpin")));
    // Armed with the new one, then the crew PIN cleared: disarmed, and locked again.
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pin|9753"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(k->isSpotterArmed(lso));
    QVERIFY(m_doc->crewCalls()->setPin(QString()));
    QTRY_VERIFY(!k->isSpotterArmed(lso));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|needpin")));
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("9753")));
    // Too many wrong ones: the right crew PIN is refused too, until the lockout ends.
    for (int i = 0; i < 6; ++i)
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|pin|0000"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|locked")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pin|9753"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|locked")));
    // From the crew network, by its own count: the crew PIN is right there as well.
    {
        WebAccess *srv = m_web;
        const QHostAddress phone(QStringLiteral("10.250.0.9"));
        bool crewPin = false;
        QCOMPARE(srv->checkCrewPin(phone, QStringLiteral("card"), QStringLiteral("9753"), &crewPin), QStringLiteral("ok"));
        QVERIFY(crewPin);
        QCOMPARE(srv->checkCrewPin(phone, QStringLiteral("card"), QStringLiteral("9753")), QStringLiteral("bad"));
        // While its tries are locked out the crew PIN is not looked at either: right or wrong, the same answer.
        const QHostAddress other(QStringLiteral("10.250.0.10"));
        for (int i = 0; i < 6; ++i)
            srv->checkCrewPin(other, QString(), QStringLiteral("0000"), &crewPin);
        crewPin = false;
        QCOMPARE(srv->checkCrewPin(other, QString(), QStringLiteral("9753"), &crewPin), QStringLiteral("locked"));
        QVERIFY(!crewPin);
    }
    // With the phones off a name picks a spotter: the crew PIN is then no spotter's.
    plan = k->spotterPlan();
    plan.phones = false;
    QVERIFY(k->setSpotterPlan(plan));
    QVERIFY(!m_web->m_spotter->crewPinOpens(QStringLiteral("9753")));
    dropPage(ws);
}

void WebAccess_Test::phonesOnMeansQrOnlyAndNeedsAPin()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    m_doc->addFixture(jet);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet->id(), { lso }));
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    // Before phones are on: a name picks (as in H1), the names are sent.
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotters\":[\"LSO\"]")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|LSO"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    // Phones on (with a PIN): the phone that picked by name is let go, and no name picks again.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    QVERIFY2(state(heard).contains(QStringLiteral("\"spotters\":[]")), qPrintable(state(heard)));
    QVERIFY(state(heard).contains(QStringLiteral("\"phones\":true")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|LSO"));
    QTest::qWait(300);
    QVERIFY2(state(heard).contains(QStringLiteral("\"known\":false")), qPrintable(state(heard)));
    // A second phone: the QR pairs it; the PIN unlocks it.
    QStringList heard2;
    QWebSocket *ws2 = runPage(&heard2);
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(lso)
                             .arg(k->spotterToken(lso)));
    QTRY_VERIFY(state(heard2).contains(QStringLiteral("\"known\":true")));
    ws2->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("RUN|pin|ok")));
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->isSpotterHeld(lso));
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    QTRY_VERIFY(!k->isSpotterHeld(lso));
    // The PIN taken off while phones stay on: nothing a phone sends holds, arms or kills.
    m_doc->operateSettings()->setPin(QString());
    QTRY_VERIFY(state(heard2).contains(QStringLiteral("\"nopin\":true")));
    QVERIFY(state(heard2).contains(QStringLiteral("\"pin\":true")));
    heard2.clear();
    ws2->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    ws2->sendTextMessage(QStringLiteral("QLC+RUN|pin|"));
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|ack|needpin")));
    QVERIFY(!k->isSpotterHeld(lso));
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|armack|needpin")));
    // Its KILL still works (board Q443 A): paired by its QR is enough, and a KILL only makes it safer.
    ws2->sendTextMessage(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("SPOT|killack|ok")));
    dropPage(ws2);
    dropPage(ws);
}

void WebAccess_Test::aCopyOfTheShowAndANewQrLetGoOfHoldAndArm()
{
    auto add = [this](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *jet = add(QStringLiteral("CO2 jet"), 20);
    Fixture *hazer = add(QStringLiteral("Hazer"), 21);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet->id(), { lso }));
    QVERIFY(k->setSpottersOf(hazer->id(), { lso }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    auto pair = [&]() {
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(lso)
                                .arg(k->spotterToken(lso)));
    };
    const QString oldShow = k->spotterShowId(), oldToken = k->spotterToken(lso);
    pair();
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(k->isSpotterHeld(lso) && k->isSpotterArmed(lso));
    // A new QR: the phone's hold AND arm are closed by the keeper itself, at once (safety review N1, N7).
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    QVERIFY(plan.reissueToken(lso));
    QVERIFY(k->setSpotterPlan(plan));
    QVERIFY(!k->isSpotterHeld(lso));
    QVERIFY(!k->isSpotterArmed(lso));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    // The same spotter id and the card's own secret, in the show a copy of this one is (another
    // show id): never pairs. The copy's cards are no good here either (safety review S2).
    pair();
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    QVERIFY(k->renewSpotterIdentity());
    QVERIFY(k->spotterShowId() != oldShow);
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":false")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(oldShow).arg(lso).arg(oldToken));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|bad")));
    // Nor does a card with this show's id and a token another show had for the id (heard
    // afresh: the refusal above must not answer for this one).
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(lso).arg(oldToken));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|bad")));
    dropPage(ws);
}

/* One tap arms, whatever changed since (the owner's first test with a phone,
   2026-12-23: a laser's spotter has no HOLD to lift first) -- but a tap
   already on its way when the show's spotters changed arms nothing. */
void WebAccess_Test::armAfterASpotterChangeIsOneTap()
{
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("Hazer"));
    hazer->setChannels(1);
    hazer->setUniverse(0);
    hazer->setAddress(21);
    m_doc->addFixture(hazer);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(hazer->id(), { lso }));
    // The page hears everything late, as CI's slow runner's did (2026-12-04).
    m_pageLagMs = 300;
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    QStringList heard;
    auto state = [&heard]() {
        for (int i = heard.size() - 1; i >= 0; --i)
            if (heard.at(i).startsWith(QLatin1String("SPOT|state|")))
                return QJsonDocument::fromJson(heard.at(i).mid(11).toUtf8()).object();
        return QJsonObject();
    };
    auto tapArm = [&state](QWebSocket *ws) {
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1|%1").arg(qint64(state().value("seen").toDouble(-1))));
    };
    // Forget the answers only: the last state stays what the page shows.
    auto noAcks = [&heard]() {
        heard.erase(std::remove_if(heard.begin(), heard.end(),
                                   [](const QString &t) { return t.contains(QStringLiteral("SPOT|armack")); }),
                    heard.end());
    };
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|LSO"));
    QTRY_VERIFY(state().value("known").toBool() && !state().value("pin").toBool());
    // Nothing to hold on their list: the page offers no HOLD.
    QCOMPARE(state().value("holds"), QJsonValue(false));
    const qint64 before = qint64(state().value("seen").toDouble(-1));
    tapArm(ws);
    beatOn(ws, false);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|ok")));
    QVERIFY(k->isSpotterArmed(lso));
    // A spotter is added in Show Settings: every phone's arm is let go.
    QVERIFY(k->addSpotter(QStringLiteral("SR pyro")) != OutputRuleKeeper::kNoSpotter);
    QTRY_VERIFY(!k->isSpotterArmed(lso));
    // A tap from before the change, still on its way: refused, armed nothing.
    noAcks();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1|%1").arg(before));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|release")));
    QVERIFY(!k->isSpotterArmed(lso));
    // An older page, which says nothing about what it saw: as before, one lift first.
    noAcks();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|release")));
    QVERIFY(!k->isSpotterArmed(lso));
    // The page as it is now: one tap.
    QTRY_VERIFY(qint64(state().value("seen").toDouble(-1)) > before);
    QVERIFY(!state().value("armed").toBool());
    noAcks();
    tapArm(ws);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|ok")));
    QVERIFY(k->isSpotterArmed(lso));
    dropPage(ws);
}

/* What the page says of a laser's or haze's spotter, from ARM to on: whom it
   waits for, too late for this cue, ACTIVE. Never "armed" for a hazard
   that still waits for somebody (2026-12-23). */
void WebAccess_Test::aRunningHazardsPhoneSaysWhatItIsDoing()
{
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("Hazer"));
    hazer->setChannels(1);
    hazer->setUniverse(0);
    hazer->setAddress(21);
    m_doc->addFixture(hazer);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 one = k->addSpotter(QStringLiteral("SL-SP1"));
    const quint32 two = k->addSpotter(QStringLiteral("SL-SP2"));
    QVERIFY(k->setSpottersOf(hazer->id(), { one, two }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *page = this;
    const void *other = &hazer;
    sp->addClient(page);
    sp->addClient(other);
    sp->pick(page, QStringLiteral("SL-SP1"));
    sp->pick(other, QStringLiteral("SL-SP2"));
    sp->setUnlocked(page);
    sp->setUnlocked(other);
    auto now = [&]() { return QJsonDocument::fromJson(sp->stateJson(page)).object(); };
    QCOMPARE(now().value("call").toString(), QStringLiteral("SAFE"));
    QVERIFY(now().value("say").toString().contains(QStringLiteral("tap ARM once")));
    const qint64 seen = qint64(now().value("seen").toDouble());
    QCOMPARE(sp->arm(page, true, seen), WebAccessSpotter::Done);
    QCOMPARE(now().value("call").toString(), QStringLiteral("WAITING"));
    QVERIFY2(now().value("say").toString().contains(QStringLiteral("Waiting for SL-SP2 to arm: Hazer")),
             qPrintable(now().value("say").toString()));
    QCOMPARE(now().value("hazards").toArray().first().toObject().value("state").toString(), QStringLiteral("WAITING"));
    QCOMPARE(sp->arm(other, true, seen), WebAccessSpotter::Done);
    QCOMPARE(now().value("call").toString(), QStringLiteral("ARMED"));
    QVERIFY(now().value("say").toString().contains(QStringLiteral("Nothing to hold")));
    // HOLD changes nothing for it, and the console never reads HELD for it.
    QVERIFY(!k->hazardChipText().contains(QStringLiteral("HOLD DOWN")));
    sp->hold(page, true);
    QVERIFY2(k->hazardChipText().contains(QStringLiteral("ARMED")), qPrintable(k->hazardChipText()));
    QVERIFY2(!k->hazardChipText().contains(QStringLiteral("HOLD DOWN")), qPrintable(k->hazardChipText()));
    sp->hold(page, false);
    // Set to Must Hold: HOLD is offered, asked for, and waits for the other's too.
    QVERIFY(!now().value("holds").toBool());
    QVERIFY(k->setMustHold(hazer->id(), true));
    QVERIFY(now().value("holds").toBool());
    sp->hold(page, false);                      // (the change wants each phone lifted once)
    sp->hold(other, false);
    QCOMPARE(sp->arm(page, true, qint64(now().value("seen").toDouble())), WebAccessSpotter::Done);
    QCOMPARE(sp->arm(other, true, qint64(now().value("seen").toDouble())), WebAccessSpotter::Done);
    QCOMPARE(now().value("call").toString(), QStringLiteral("HOLD"));
    QCOMPARE(sp->hold(page, true), WebAccessSpotter::Done);
    QCOMPARE(now().value("call").toString(), QStringLiteral("WAITING"));
    QVERIFY2(now().value("say").toString().contains(QStringLiteral("Waiting for SL-SP2 to hold")),
             qPrintable(now().value("say").toString()));
    QCOMPARE(sp->hold(other, true), WebAccessSpotter::Done);
    QCOMPARE(now().value("call").toString(), QStringLiteral("READY"));
    QVERIFY(k->hazardChipText().contains(QStringLiteral("HOLD DOWN")));
    sp->removeClient(page);
    sp->removeClient(other);
}

void WebAccess_Test::aWaitingPairingCanPickInAPhonesOffShow()
{
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(20);
    m_doc->addFixture(jet);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet->id(), { lso }));
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(lso)
                            .arg(k->spotterToken(lso)));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"paired\":true")));
    // The spotter is removed: the pairing waits for them, the page may pick a name (phones are off).
    QVERIFY(k->removeSpotter(lso));
    const quint32 other = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(other != OutputRuleKeeper::kNoSpotter);
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotters\":[\"SR pyro\"]")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SR pyro"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotter\":\"SR pyro\"")));
    QVERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    dropPage(ws);
}

void WebAccess_Test::aPageFromTheShowBeforeIsNoSpotterInAPhonesOnShow()
{
    auto addHazer = [this]() {
        Fixture *f = new Fixture(m_doc);
        f->setName(QStringLiteral("Hazer"));
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(21);
        m_doc->addFixture(f);
        OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        k->rebuild();
        return f->id();
    };
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 first = addHazer();
    QVERIFY(k->setSpotterOf(first, QStringLiteral("LSO")));
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|LSO"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    // Another show opens, with phones on and a spotter of the same name: the page that picked "LSO"
    // by name in the show before is nobody there (safety review S1), whatever PIN it gives.
    heard.clear();
    m_doc->clearContents();
    const quint32 hazer = addHazer();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    // The show as it opens: its spotter, their hazard and the phones all at once.
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    const quint32 lso = plan.add(QStringLiteral("LSO"));
    plan.lists.insert(hazer, { lso });
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    m_web->m_spotter->poll();
    QTRY_VERIFY2(state(heard).contains(QStringLiteral("\"known\":false")), qPrintable(state(heard)));
    // Not even for a moment: no state said it was a spotter (the old order found it by name first).
    for (const QString &h : std::as_const(heard))
        QVERIFY2(!(h.startsWith(QLatin1String("SPOT|state|")) && h.contains(QStringLiteral("\"known\":true"))),
                 qPrintable(h));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|armack|nospotter")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|nospotter")));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|killack|nospotter")));
    QVERIFY(!k->isSpotterArmed(lso) && !k->isSpotterHeld(lso));
    dropPage(ws);
}

void WebAccess_Test::eachPhoneKeepsOnlyItsOwnLease()
{
    auto add = [this](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *jet = add(QStringLiteral("CO2 jet"), 20);
    Fixture *hazer = add(QStringLiteral("Hazer"), 21);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet->id(), { sl }));
    QVERIFY(k->setSpottersOf(hazer->id(), { sl }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));   // no PIN: no phone holds
    startWeb(false);
    QStringList heardA, heardB;
    QWebSocket *a = runPage(&heardA);
    QWebSocket *b = runPage(&heardB);
    for (QWebSocket *w : { a, b })
    {
        w->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
        w->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
        w->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    }
    // A holds, B arms: one spotter, two phones.
    a->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(k->isSpotterHeld(sl));
    b->sendTextMessage(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(k->isSpotterArmed(sl));
    // A goes quiet; B keeps beating: A's hold lapses all the same.
    beatOn(b, false);
    QTRY_VERIFY_WITH_TIMEOUT(!k->isSpotterHeld(sl), 3 * OutputRuleKeeper::kSpotterLeaseMs);
    QVERIFY2(!k->isSpotterHeld(sl), "another phone's beats kept a quiet phone's hold");
    QVERIFY(k->spotterMustLetGo(sl));
    QVERIFY(k->isSpotterArmed(sl));          // B's own arm: still there
    // A lifts and holds again; now B goes quiet while A beats: B's arm lapses.
    a->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    a->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    beatOn(a, true);
    QTRY_VERIFY(k->isSpotterHeld(sl));
    beatOff(b);
    QTRY_VERIFY_WITH_TIMEOUT(!k->isSpotterArmed(sl), 3 * OutputRuleKeeper::kSpotterLeaseMs);
    QVERIFY2(!k->isSpotterArmed(sl), "another phone's beats kept a quiet phone's arm");
    QVERIFY(k->isSpotterHeld(sl));          // A's own hold: still there
    beatOff(a);
    a->sendTextMessage(QStringLiteral("QLC+SPOT|hold|0"));
    dropPage(a);
    dropPage(b);
}

namespace
{
/* A spotter's phone on a thread of its own (feat/053-phone-thread): it keeps
   beating while a test holds the main thread busy, as a real phone does
   while the console loads a show. What it hears is kept, with when. */
class ThreadPhone
{
public:
    explicit ThreadPhone(quint16 port)
    {
        m_clock.start();
        m_ctx.moveToThread(&m_thread);
        m_thread.start();
        QMetaObject::invokeMethod(&m_ctx, [this, port]() {
            m_ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, &m_ctx);
            QObject::connect(m_ws, &QWebSocket::textMessageReceived, &m_ctx, [this](const QString &m) {
                QMutexLocker locker(&m_mutex);
                m_heard << qMakePair(m_clock.elapsed(), m);
            });
            QObject::connect(m_ws, &QWebSocket::connected, &m_ctx, [this]() { m_connected = true; });
            m_heart = new QTimer(&m_ctx);
            m_heart->setTimerType(Qt::PreciseTimer);
            m_heart->setInterval(OutputRuleKeeper::kSpotterBeatMs);
            QObject::connect(m_heart, &QTimer::timeout, &m_ctx, [this]() { m_ws->sendTextMessage(m_beat); });
            m_ws->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(port)));
        }, Qt::BlockingQueuedConnection);
    }
    ~ThreadPhone() { close(); }
    void close()
    {
        if (!m_thread.isRunning())
            return;
        QMetaObject::invokeMethod(&m_ctx, [this]() {
            delete m_heart;
            m_heart = nullptr;
            m_ws->abort();
            delete m_ws;
            m_ws = nullptr;
        }, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
    bool connected() const { return m_connected.load(); }
    /** Sent from its own thread, @p afterMs from now */
    void send(const QString &text, int afterMs = 0)
    {
        QMetaObject::invokeMethod(&m_ctx, [this, text, afterMs]() {
            QTimer::singleShot(afterMs, Qt::PreciseTimer, &m_ctx, [this, text]() {
                if (m_ws != nullptr)
                    m_ws->sendTextMessage(text);
            });
        }, Qt::QueuedConnection);
    }
    /** From @p afterMs on, its beats say the finger is @p down */
    void beatAfter(int afterMs, bool down)
    {
        QMetaObject::invokeMethod(&m_ctx, [this, afterMs, down]() {
            QTimer::singleShot(afterMs, Qt::PreciseTimer, &m_ctx, [this, down]() {
                m_beat = down ? QStringLiteral("QLC+SPOT|beat|1") : QStringLiteral("QLC+SPOT|beat|0");
                if (m_ws != nullptr)
                    m_ws->sendTextMessage(m_beat);
            });
        }, Qt::QueuedConnection);
    }
    /** Beats as a real page does (every kSpotterBeatMs, finger @p down), or stops */
    void beat(bool on, bool down = true)
    {
        QMetaObject::invokeMethod(&m_ctx, [this, on, down]() {
            m_beat = down ? QStringLiteral("QLC+SPOT|beat|1") : QStringLiteral("QLC+SPOT|beat|0");
            if (!on)
            {
                m_heart->stop();
                return;
            }
            m_ws->sendTextMessage(m_beat);
            m_heart->start();
        }, Qt::BlockingQueuedConnection);
    }
    /** When (ms on this phone's clock) it first heard a message starting
     *  with @p prefix at or after @p since; -1: not yet */
    qint64 heardAt(const QString &prefix, qint64 since = 0) const
    {
        QMutexLocker locker(&m_mutex);
        for (const QPair<qint64, QString> &h : m_heard)
            if (h.first >= since && h.second.startsWith(prefix))
                return h.first;
        return -1;
    }
    qint64 now() const { return m_clock.elapsed(); }

private:
    QElapsedTimer m_clock;
    QThread m_thread;
    QObject m_ctx;
    QWebSocket *m_ws = nullptr;
    QTimer *m_heart = nullptr;
    QString m_beat;
    std::atomic<bool> m_connected { false };
    mutable QMutex m_mutex;
    QList<QPair<qint64, QString>> m_heard;
};

/* The output's thread's view of a phone's hold and arm, sampled every few
   ms on a thread of its own while the main thread is stalled: when each
   first closed (ms since start), -1 if never. */
class GateWatch
{
public:
    GateWatch(const OutputRuleKeeper *k, int hold)
    {
        m_clock.start();
        m_thread = std::thread([this, k, hold]() {
            while (!m_stop.load())
            {
                const qint64 t = m_clock.elapsed();
                if (!k->holdLineOpenForTest(hold, false) && m_holdShut.load() < 0)
                    m_holdShut.store(t);
                if (!k->holdLineOpenForTest(hold, true) && m_armShut.load() < 0)
                    m_armShut.store(t);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });
    }
    ~GateWatch() { stop(); }
    void stop()
    {
        m_stop.store(true);
        if (m_thread.joinable())
            m_thread.join();
    }
    qint64 holdShut() const { return m_holdShut.load(); }
    qint64 armShut() const { return m_armShut.load(); }
    qint64 elapsed() const { return m_clock.elapsed(); }

private:
    QElapsedTimer m_clock;
    std::atomic<bool> m_stop { false };
    std::atomic<qint64> m_holdShut { -1 };
    std::atomic<qint64> m_armShut { -1 };
    std::thread m_thread;
};

/* The main thread stalled (a show loading, a heavy dialog): no event of it runs */
void stallMainThread(int ms)
{
    QThread::msleep(ms);
}
}

void WebAccess_Test::thePhoneSaysDryAndLive()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *page = this;
    sp->addClient(page);
    sp->pick(page, k->spotterName(sl));
    auto state = [&]() { return QJsonDocument::fromJson(sp->stateJson(page)).object(); };
    auto said = [&](const char *what) { return state().value(QLatin1String(what)).toString(); };
    m_doc->setMode(Doc::Design);
    QVERIFY(said("dry").isEmpty() && said("real").isEmpty());
    m_doc->setRehearsalMode(true);
    QCOMPARE(said("mode"), QStringLiteral("REHEARSAL"));
    QCOMPARE(said("dry"), QStringLiteral("DRY RUN: CO2 jet. Nothing comes out."));
    QVERIFY(said("real").isEmpty());
    quint32 jet = Fixture::invalidId();
    for (const Fixture *f : m_doc->fixtures())
        if (f->name() == QLatin1String("CO2 jet"))
            jet = f->id();
    QVERIFY(k->setFiringNow(jet, OutputRuleKeeper::Firing::Live));
    QVERIFY(said("dry").isEmpty());
    QCOMPARE(said("real"), QStringLiteral("FIRES FOR REAL: CO2 jet"));
    m_doc->setMode(Doc::Operate);
    QCOMPARE(said("mode"), QStringLiteral("LIVE"));
    QVERIFY(said("dry").isEmpty() && said("real").isEmpty());

    /* Armed for a dry run, then made real at the desk: the arm stays, so its
       phone is told at once, unasked, with no GO and no touch. */
    m_doc->setRehearsalMode(true);
    quint32 hazer = Fixture::invalidId();
    for (const Fixture *f : m_doc->fixtures())
        if (f->name() == QLatin1String("Hazer"))
            hazer = f->id();
    QVERIFY(k->setFiringNow(hazer, OutputRuleKeeper::Firing::Dry));
    QVERIFY(k->setSpotterArmed(sl, true));
    QCoreApplication::processEvents();
    // By name: the class isn't exported from its DLL.
    QSignalSpy spy(sp, SIGNAL(stateChanged(const void*,QByteArray)));
    auto pushed = [&]() {
        return spy.isEmpty() ? QString()
                             : QJsonDocument::fromJson(spy.last().at(1).toByteArray()).object()
                                   .value(QLatin1String("real")).toString();
    };
    QVERIFY(k->setFiringNow(hazer, OutputRuleKeeper::Firing::Live));
    QCoreApplication::processEvents();
    QVERIFY(k->armedFor(hazer));
    QCOMPARE(pushed(), QStringLiteral("FIRES FOR REAL: Hazer"));
    // The same in the show; and a new mode starts over.
    m_doc->setMode(Doc::Operate);
    QVERIFY(said("real").isEmpty());
    QVERIFY(k->setFiringNow(hazer, OutputRuleKeeper::Firing::Dry));
    spy.clear();
    QCOMPARE(said("dry"), QStringLiteral("DRY RUN: Hazer. Nothing comes out."));
    QVERIFY(k->setFiringNow(hazer, OutputRuleKeeper::Firing::Live));
    QCoreApplication::processEvents();
    QCOMPARE(pushed(), QStringLiteral("FIRES FOR REAL: Hazer"));
    sp->removeClient(page);
    m_doc->setMode(Doc::Design);
}

quint32 WebAccess_Test::phoneHazardShow()
{
    auto add = [this](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *jet = add(QStringLiteral("CO2 jet"), 20);
    Fixture *hazer = add(QStringLiteral("Hazer"), 21);
    runShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    k->setSpottersOf(jet->id(), { sl });
    k->setSpottersOf(hazer->id(), { sl });
    m_doc->operateSettings()->setPin(QStringLiteral("4321"));
    startWeb(false);
    return sl;
}

/* The phone picks SL pyro, gives the PIN, arms and holds, and beats. */
static bool holdAndArm(ThreadPhone &phone, OutputRuleKeeper *k, quint32 sl)
{
    QElapsedTimer t;
    t.start();
    while (!phone.connected() && t.elapsed() < 5000)
        QTest::qWait(10);
    if (!phone.connected())
        return false;
    phone.send(QStringLiteral("QLC+SPOT|hello"));
    phone.send(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    phone.send(QStringLiteral("QLC+RUN|pin|4321"));
    while (phone.heardAt(QStringLiteral("RUN|pin|ok")) < 0 && t.elapsed() < 5000)
        QTest::qWait(10);
    phone.send(QStringLiteral("QLC+SPOT|arm|1"));
    phone.send(QStringLiteral("QLC+SPOT|hold|1"));
    phone.beat(true, true);
    while (!(k->isSpotterHeld(sl) && k->isSpotterArmed(sl)) && t.elapsed() < 5000)
        QTest::qWait(10);
    return k->isSpotterHeld(sl) && k->isSpotterArmed(sl);
}

void WebAccess_Test::webAccessTalksOnItsOwnThread()
{
    startWeb(false);
    QVERIFY(m_web->networkThread() != nullptr);
    QVERIFY(m_web->networkThread() != QThread::currentThread());
    QVERIFY(m_web->networkThread()->isRunning());
#if defined(Q_OS_MACOS)
    QVERIFY2(m_web->networkThreadElevated(), "the network thread is not user-interactive");
#endif
    // A page is still served, a WebSocket still answered, through it.
    const QByteArray reply = http("GET /spotter HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QThread *net = m_web->networkThread();
    delete m_web;
    m_web = nullptr;
    // Joined with the server: nothing of it runs on.
    Q_UNUSED(net)
}

void WebAccess_Test::aHoldOutlastsABusyMainThread()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const int hold = k->spotterHoldLine(sl);
    ThreadPhone phone(m_port);
    QVERIFY(holdAndArm(phone, k, sl));
    QTest::qWait(2 * OutputRuleKeeper::kSpotterBeatMs);
    QVERIFY(k->holdLineOpenForTest(hold, false));
    QVERIFY(k->holdLineOpenForTest(hold, true));

    GateWatch watch(k, hold);
    stallMainThread(3000);
    watch.stop();
    QVERIFY2(watch.holdShut() < 0, qPrintable(QStringLiteral("the hold shut %1 ms into a 3 s stall: its beats "
                                                             "waited for the main thread").arg(watch.holdShut())));
    QVERIFY2(watch.armShut() < 0, qPrintable(QStringLiteral("the arm shut %1 ms into a 3 s stall")
                                                 .arg(watch.armShut())));
    // And nothing after the stall calls it a lapse.
    QTest::qWait(2 * OutputRuleKeeper::kSpotterBeatMs);
    QVERIFY(k->isSpotterHeld(sl));
    QVERIFY(k->isSpotterArmed(sl));
    QVERIFY(!k->spotterMustLetGo(sl));
    QVERIFY2(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("lost")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    phone.beat(false);
    phone.send(QStringLiteral("QLC+SPOT|hold|0"));
    QTRY_VERIFY(!k->isSpotterHeld(sl));
    phone.close();
}

void WebAccess_Test::aQuietPhoneLapsesWhileTheMainThreadIsBusy()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const int hold = k->spotterHoldLine(sl);
    ThreadPhone phone(m_port);
    QVERIFY(holdAndArm(phone, k, sl));
    QTest::qWait(OutputRuleKeeper::kSpotterBeatMs);
    // The phone goes quiet (asleep, off the Wi-Fi) as the main thread stalls.
    phone.beat(false);
    GateWatch watch(k, hold);
    stallMainThread(3000);
    watch.stop();
    const qint64 most = OutputRuleKeeper::kSpotterLeaseMs + 300;
    QVERIFY2(watch.holdShut() >= 0 && watch.holdShut() <= most,
             qPrintable(QStringLiteral("a quiet phone's hold shut at %1 ms (lease %2 ms)")
                            .arg(watch.holdShut()).arg(OutputRuleKeeper::kSpotterLeaseMs)));
    QVERIFY2(watch.armShut() >= 0 && watch.armShut() <= most,
             qPrintable(QStringLiteral("a quiet phone's arm shut at %1 ms").arg(watch.armShut())));
    // The main thread back: a lapse, and a fresh press is wanted.
    QTRY_VERIFY(!k->isSpotterHeld(sl));
    QTRY_VERIFY(!k->isSpotterArmed(sl));
    QVERIFY(k->spotterMustLetGo(sl));
    QVERIFY(!k->holdLineOpenForTest(hold, false));
    phone.close();
}

void WebAccess_Test::aPhoneKillActsWhileTheMainThreadIsBusy()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const int hold = k->spotterHoldLine(sl);
    ThreadPhone phone(m_port);
    QVERIFY(holdAndArm(phone, k, sl));
    // The page has said who it is: it may KILL (the main thread said so).
    QTest::qWait(2 * OutputRuleKeeper::kSpotterBeatMs);
    k->armHazards();
    /* KILL 200 ms into the stall, the finger still down and beating: shut
       at once -- well before the lease could have run out (>= 750 ms). */
    const qint64 sent = phone.now();
    phone.send(QStringLiteral("QLC+SPOT|kill"), 200);
    GateWatch watch(k, hold);
    stallMainThread(3000);
    const qint64 stallEnd = phone.now();
    watch.stop();
    QVERIFY2(watch.holdShut() >= 0 && watch.holdShut() < 600,
             qPrintable(QStringLiteral("the KILL shut the hold at %1 ms (sent at 200)").arg(watch.holdShut())));
    QVERIFY2(watch.armShut() >= 0 && watch.armShut() < 600,
             qPrintable(QStringLiteral("the KILL shut the arm at %1 ms").arg(watch.armShut())));
    // Answered during the stall, not after it.
    const qint64 acked = phone.heardAt(QStringLiteral("SPOT|killack|ok"), sent);
    QVERIFY2(acked >= 0 && acked < stallEnd, qPrintable(QStringLiteral("killack at %1, stall ended %2")
                                                            .arg(acked).arg(stallEnd)));
    // Finished on the main thread: everything off and disarmed, the desk's arm too, logged once.
    QTRY_VERIFY(!k->killPending());
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->isSpotterArmed(sl));
    QVERIFY(!k->isSpotterHeld(sl));
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Kill from the SL pyro phone")), qPrintable(log));
    QCOMPARE(log.count(QStringLiteral("Kill from")) + log.count(QStringLiteral("Kill pressed on")), 1);
    // Its finger still down: it lifts before its next press counts.
    QVERIFY(k->spotterMustLetGo(sl));
    phone.close();
}

/* Board Q443 A, on the main thread's path (no connection id, so the network
   thread never takes it): a phone paired by its QR may KILL before the show's
   PIN, its log line naming the station; hold and arm still want the PIN; a
   bad card, a page that paired nothing and a name picked without the PIN
   kill nothing. */
void WebAccess_Test::aPairedPhoneKillsBeforeItsPin()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *page = this;
    const void *guess = &m_port;
    sp->addClient(page);
    sp->addClient(guess);
    // A wrong card pairs nothing, and its page kills nothing.
    QCOMPARE(sp->pair(guess, k->spotterShowId(), sl, QStringLiteral("0123456789abcdef0123456789abcdef")),
             WebAccessSpotter::BadPair);
    k->armHazards();
    QCOMPARE(sp->kill(guess), WebAccessSpotter::NoSpotter);
    QVERIFY(k->hazardsArmed());
    QVERIFY(sp->stateJson(guess).contains("\"kill\":false"));
    // The right card, no PIN: KILL is live, hold and arm are not.
    QCOMPARE(sp->pair(page, k->spotterShowId(), sl, k->spotterToken(sl)), WebAccessSpotter::Done);
    const QByteArray st = sp->stateJson(page);
    QVERIFY2(st.contains("\"pin\":true") && st.contains("\"kill\":true"), st.constData());
    QCOMPARE(sp->hold(page, true), WebAccessSpotter::NeedPin);
    QCOMPARE(sp->arm(page, true), WebAccessSpotter::NeedPin);
    QVERIFY(!k->isSpotterHeld(sl));
    QVERIFY(!k->isSpotterArmed(sl));
    QCOMPARE(sp->kill(page), WebAccessSpotter::Done);
    QVERIFY(!k->hazardsArmed());
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Kill from the SL pyro phone (paired, no PIN yet)")), qPrintable(log));
    // Unlocked, the log says the station alone.
    sp->setUnlocked(page);
    k->armHazards();
    QCOMPARE(sp->kill(page), WebAccessSpotter::Done);
    QVERIFY(!k->hazardsArmed());
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("Kill from the SL pyro phone: ")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    // Phones off: a name picked without the PIN is not paired, and kills nothing.
    plan = k->spotterPlan();
    plan.phones = false;
    QVERIFY(k->setSpotterPlan(plan));
    const void *named = &m_pageLagMs;
    sp->addClient(named);
    sp->pick(named, QStringLiteral("SL pyro"));
    QVERIFY(sp->stateJson(named).contains("\"known\":true"));
    QVERIFY(sp->stateJson(named).contains("\"kill\":false"));
    k->armHazards();
    QCOMPARE(sp->kill(named), WebAccessSpotter::NeedPin);
    QVERIFY(k->hazardsArmed());
    k->disarmHazards(QString());
    sp->removeClient(named);
    sp->removeClient(guess);
    sp->removeClient(page);
}

/* Board Q443 A, on the network thread's path: a phone paired by its QR and
   without the PIN KILLs while the main thread is stalled (answered then,
   finished after, logged with its station); its hold and arm are refused;
   a page with a bad card, a page that picked by name without the PIN, and a
   crew page kill nothing. */
void WebAccess_Test::aPairedPhonesKillTakesTheFastPathBeforeItsPin()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    auto connectAndWait = [](ThreadPhone &p) {
        QElapsedTimer t;
        t.start();
        while (!p.connected() && t.elapsed() < 5000)
            QTest::qWait(10);
        return p.connected();
    };
    ThreadPhone paired(m_port), named(m_port), guess(m_port), crew(m_port);
    QVERIFY(connectAndWait(paired) && connectAndWait(named) && connectAndWait(guess) && connectAndWait(crew));
    crew.send(QStringLiteral("QLC+CREW|hello"));
    paired.send(QStringLiteral("QLC+SPOT|hello"));
    paired.send(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(sl).arg(k->spotterToken(sl)));
    named.send(QStringLiteral("QLC+SPOT|hello"));
    named.send(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    guess.send(QStringLiteral("QLC+SPOT|hello"));
    guess.send(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(sl)
                   .arg(QStringLiteral("0123456789abcdef0123456789abcdef")));
    QTRY_VERIFY(paired.heardAt(QStringLiteral("SPOT|pairack|ok")) >= 0);
    QTRY_VERIFY(guess.heardAt(QStringLiteral("SPOT|pairack|bad")) >= 0);
    // No PIN given: the paired phone's hold and arm are refused.
    paired.send(QStringLiteral("QLC+SPOT|hold|1"));
    paired.send(QStringLiteral("QLC+SPOT|arm|1"));
    QTRY_VERIFY(paired.heardAt(QStringLiteral("SPOT|ack|needpin")) >= 0);
    QTRY_VERIFY(paired.heardAt(QStringLiteral("SPOT|armack|needpin")) >= 0);
    QVERIFY(!k->isSpotterHeld(sl));
    QVERIFY(!k->isSpotterArmed(sl));
    // The others' KILL: nothing.
    k->armHazards();
    named.send(QStringLiteral("QLC+SPOT|kill"));
    guess.send(QStringLiteral("QLC+SPOT|kill"));
    crew.send(QStringLiteral("QLC+CREW|kill"));
    crew.send(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(named.heardAt(QStringLiteral("SPOT|killack|needpin")) >= 0);
    QTRY_VERIFY(guess.heardAt(QStringLiteral("SPOT|killack|nospotter")) >= 0);
    QTest::qWait(200);
    QVERIFY(k->hazardsArmed());
    QVERIFY(named.heardAt(QStringLiteral("SPOT|killack|ok")) < 0);
    QVERIFY(guess.heardAt(QStringLiteral("SPOT|killack|ok")) < 0);
    // A crew station's page (it said its CREW hello, it picked no spotter) kills nothing either.
    QTRY_VERIFY(crew.heardAt(QStringLiteral("SPOT|killack|")) >= 0);
    QVERIFY(crew.heardAt(QStringLiteral("SPOT|killack|ok")) < 0);
    QVERIFY(k->hazardsArmed());
    // The paired phone's KILL, 200 ms into a stall: taken and answered there.
    const qint64 sent = paired.now();
    paired.send(QStringLiteral("QLC+SPOT|kill"), 200);
    stallMainThread(1500);
    const qint64 stallEnd = paired.now();
    const qint64 acked = paired.heardAt(QStringLiteral("SPOT|killack|ok"), sent);
    QVERIFY2(acked >= 0 && acked < stallEnd, qPrintable(QStringLiteral("killack at %1, stall ended %2")
                                                            .arg(acked).arg(stallEnd)));
    QTRY_VERIFY(!k->killPending());
    QVERIFY(!k->hazardsArmed());
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Kill from the SL pyro phone (paired, no PIN yet)")), qPrintable(log));
    paired.close();
    named.close();
    guess.close();
    crew.close();
}

/* Board Q443 A: a PIN lockout -- the Run page's count, and the crew
   network's (CrewPinGate, a burst and the slow total) -- never takes a
   paired phone's KILL away. */
void WebAccess_Test::aPinLockoutNeverStopsAPairedKill()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pair|%1|%2|%3").arg(k->spotterShowId()).arg(sl)
                            .arg(k->spotterToken(sl)));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|pairack|ok")));
    // Wrong PINs until it is locked out.
    for (int i = 0; i < 6; ++i)
        ws->sendTextMessage(QStringLiteral("QLC+SPOT|pin|0000"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|locked")));
    // The crew network locked too: a burst from one phone, then slow guesses from many.
    WebAccess *srv = m_web;
    for (int i = 0; i < int(CrewPinGate::kTotalTries) + 1; ++i)
        srv->checkCrewPin(QHostAddress(0x0A140000 + quint32(i)), QString(), QStringLiteral("0000"));
    QVERIFY(srv->m_spotterPinGate.networkLockedUntil() > srv->crewPinNow());
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hold|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|ack|needpin")));
    // Its KILL goes all the same.
    k->armHazards();
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|kill"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("SPOT|killack|ok")));
    QTRY_VERIFY(!k->killPending());
    QVERIFY(!k->hazardsArmed());
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Kill from the SL pyro phone (paired, no PIN yet)")), qPrintable(log));
    dropPage(ws);
}

/* Safety review of 89219e3fb (SHOULD 1): a spotter given a new QR, or
   removed, has no phone that may KILL from the network thread from the
   moment the plan changes -- not from the web layer's next poll. Another
   spotter's phone keeps its KILL; a phone of a renamed one too. */
void WebAccess_Test::aReissuedOrRemovedSpotterStopsItsPhonesKillAtOnce()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(sl != OutputRuleKeeper::kNoSpotter && sr != OutputRuleKeeper::kNoSpotter
            && lso != OutputRuleKeeper::kNoSpotter);
    const quint64 slPhone = 41, srPhone = 42, lsoPhone = 43;
    k->setPhoneKillers({ { slPhone, sl }, { srPhone, sr }, { lsoPhone, lso } }, { slPhone });
    // SL pyro's QR reissued: their phone may not KILL, right after the change.
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    QVERIFY(plan.reissueToken(sl));
    QVERIFY(k->setSpotterPlan(plan));
    QVERIFY(!k->phoneKill(slPhone));
    // SR pyro removed: neither.
    QVERIFY(k->removeSpotter(sr));
    QVERIFY(!k->phoneKill(srPhone));
    // A rename keeps the card, so its phone's KILL.
    QVERIFY(k->renameSpotter(lso, QStringLiteral("Laser safety")));
    QVERIFY(k->phoneKill(lsoPhone));
    QTRY_VERIFY(!k->killPending());
    // The phones on or off (or another show's id): every phone asks again.
    k->setPhoneKillers({ { lsoPhone, lso } });
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    QVERIFY(!k->phoneKill(lsoPhone));
}

void WebAccess_Test::aPhoneLiftActsWhileTheMainThreadIsBusy()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const int hold = k->spotterHoldLine(sl);
    ThreadPhone phone(m_port);
    QVERIFY(holdAndArm(phone, k, sl));
    QTest::qWait(2 * OutputRuleKeeper::kSpotterBeatMs);
    /* 200 ms into the stall the finger lifts (the page sends up, then beats
       up) and the spotter DISARMs: both shut at once, long before a lease
       could have run out (>= 750 ms). */
    phone.send(QStringLiteral("QLC+SPOT|hold|0"), 200);
    phone.send(QStringLiteral("QLC+SPOT|arm|0"), 200);
    phone.beatAfter(200, false);
    GateWatch watch(k, hold);
    stallMainThread(3000);
    watch.stop();
    QVERIFY2(watch.holdShut() >= 0 && watch.holdShut() < 600,
             qPrintable(QStringLiteral("the lift shut the hold at %1 ms (sent at 200)").arg(watch.holdShut())));
    QVERIFY2(watch.armShut() >= 0 && watch.armShut() < 600,
             qPrintable(QStringLiteral("the DISARM shut the arm at %1 ms").arg(watch.armShut())));
    // Finished as a let-go and a disarm, never a lapse; the next press counts.
    QTRY_VERIFY(!k->isSpotterHeld(sl));
    QTRY_VERIFY(!k->isSpotterArmed(sl));
    /* The atomics say so at once; the log is the main thread's, once it
       has caught up with what the network thread posted and the phone sent. */
    auto log = [k]() { return k->hazardLog().join(QLatin1Char('\n')); };
    // (A hold's let-go is an outputs line, not in the hazard log: a lapse would be.)
    QTRY_VERIFY2(log().contains(QStringLiteral("SL pyro phone disarmed")), qPrintable(log()));
    QTest::qWait(OutputRuleKeeper::kSpotterBeatMs);
    QVERIFY2(!log().contains(QStringLiteral("lost")), qPrintable(log()));
    QVERIFY(!k->spotterMustLetGo(sl));
    phone.send(QStringLiteral("QLC+SPOT|hold|1"));
    phone.beat(true, true);
    QTRY_VERIFY(k->isSpotterHeld(sl));
    QTRY_VERIFY(k->holdLineOpenForTest(hold, false));
    phone.beat(false);
    phone.close();
}

void WebAccess_Test::aPhoneLosesItsHoldWhenTheSpottersChange()
{
    /* The show's spotters change while a phone holds and arms (safety
       review S2): every hold changes hands, so that phone's beats -- now
       answered on the network thread -- keep neither alive; both lapse
       with their lease. */
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const int hold = k->spotterHoldLine(sl);
    ThreadPhone phone(m_port);
    QVERIFY(holdAndArm(phone, k, sl));
    QTest::qWait(2 * OutputRuleKeeper::kSpotterBeatMs);
    QVERIFY(k->holdLineOpenForTest(hold, false));
    QVERIFY(k->addSpotter(QStringLiteral("SR pyro")) != OutputRuleKeeper::kNoSpotter);
    // Still beating, finger down: the lease alone decides now.
    GateWatch watch(k, hold);
    QTest::qWait(OutputRuleKeeper::kSpotterLeaseMs + 4 * OutputRuleKeeper::kSpotterBeatMs);
    watch.stop();
    QVERIFY2(watch.holdShut() >= 0, "a phone the console no longer counts as the holder kept the hold alive");
    QVERIFY2(watch.armShut() >= 0, "a phone the console no longer counts as the armer kept the arm alive");
    QVERIFY(!k->isSpotterHeld(sl));
    QVERIFY(!k->isSpotterArmed(sl));
    phone.close();
}

void WebAccess_Test::tearDownWithPhonesTalkingIsClean()
{
    const quint32 sl = phoneHazardShow();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    for (int round = 0; round < 3; ++round)
    {
        ThreadPhone holder(m_port);
        ThreadPhone watcher(m_port);
        QVERIFY(holdAndArm(holder, k, sl));
        QTRY_VERIFY(watcher.connected());
        watcher.send(QStringLiteral("QLC+SPOT|hello"));
        watcher.send(QStringLiteral("QLC+SPOT|pick|SL pyro"));
        watcher.beat(true, false);
        // Hammered while it goes: what a phone can send, from both.
        for (int i = 0; i < 50; ++i)
        {
            holder.send(QStringLiteral("QLC+SPOT|beat|1"));
            watcher.send(QStringLiteral("QLC+SPOT|hold|1"));
            watcher.send(QStringLiteral("QLC+CREW|beat"));
        }
        if (round == 2)
        {
            // A show closed under them: everything let go, the server stays.
            m_doc->clearContents();
            QTRY_VERIFY(!k->isSpotterHeld(sl));
            QVERIFY(!k->isSpotterArmed(sl));
        }
        delete m_web;
        m_web = nullptr;
        // Joined: what the phones held let go of at once, and no phone may kill.
        QVERIFY(!k->isSpotterHeld(sl));
        QVERIFY(!k->isSpotterArmed(sl));
        for (quint64 id = 1; id < 200000; ++id)
            QVERIFY2(!k->phoneKill(id), "a phone of a server gone may still kill");
        holder.close();
        watcher.close();
        QTest::qWait(50);
        if (round < 2)
            startWeb(false);
    }
}

void WebAccess_Test::aReopenedPhoneFindsOnlyTheExactName()
{
    auto addJet = [this](const QString &spotter) {
        Fixture *jet = new Fixture(m_doc);
        jet->setName(QStringLiteral("CO2 jet"));
        jet->setChannels(1);
        jet->setUniverse(0);
        jet->setAddress(20);
        m_doc->addFixture(jet);
        OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        k->rebuild();
        k->setSpotterOf(jet->id(), spotter);
    };
    addJet(QStringLiteral("SL Pyro"));
    startWeb(false);
    auto state = [](const QStringList &h) {
        for (int i = h.size() - 1; i >= 0; --i)
            if (h.at(i).startsWith(QLatin1String("SPOT|state|")))
                return h.at(i);
        return QString();
    };
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL Pyro"));
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    // Another show, whose spotter is spelled "SL pyro": another person.
    m_doc->clearContents();
    addJet(QStringLiteral("SL pyro"));
    m_web->m_spotter->poll();
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"spotters\":[\"SL pyro\"]")));
    QVERIFY2(state(heard).contains(QStringLiteral("\"known\":false")), qPrintable(state(heard)));
    // Spelled as picked: found again.
    m_doc->clearContents();
    addJet(QStringLiteral("SL Pyro"));
    m_web->m_spotter->poll();
    QTRY_VERIFY(state(heard).contains(QStringLiteral("\"known\":true")));
    dropPage(ws);
}

void WebAccess_Test::theCrewPageIsServed()
{
    startWeb(false);
    const QByteArray reply = http("GET /crew HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QVERIFY(reply.contains("QLC+CREW|hello"));
    QVERIFY(reply.contains("QLC+CREW|beat"));
    QVERIFY(reply.contains("QLC+CREW|ack|"));
    QVERIFY(reply.contains("width=device-width"));
    QVERIFY(reply.contains("Standing by"));
    // the show's words go in as text, never as markup
    QVERIFY(!reply.contains("innerHTML"));
}

namespace {
/* The last crew state a page heard (an ack may come after it). */
QString crewState(const QStringList &h)
{
    for (int i = h.size() - 1; i >= 0; --i)
        if (h.at(i).startsWith(QLatin1String("CREW|state|")))
            return h.at(i);
    return QString();
}

QJsonObject crewStateObject(const QStringList &h)
{
    const QString s = crewState(h);
    return s.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(s.mid(11).toUtf8()).object();
}

/* "pair|<show>|<id>|<token>" for station @a id's QR */
QString crewPair(CrewCalls *crew, quint32 id)
{
    const CrewCalls::Plan p = crew->plan();
    return QStringLiteral("QLC+CREW|pair|%1|%2|%3").arg(p.showId).arg(id).arg(p.stations.at(p.indexOf(id)).token);
}
}

void WebAccess_Test::aCrewStationGetsItsStandbyThenItsGo()
{
    // Open, Verse, Chorus; House is called in Verse and Chorus, the fly rail in Chorus.
    Chaser *list = runShow();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    quint32 listId = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &listId);
    const ShowTree::CueList cues = *st->cueList(listId);
    const quint32 verse = cues.cues.at(1).id, chorus = cues.cues.at(2).id;
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->addStation(QStringLiteral("House"));
    const quint32 fly = crew->addStation(QStringLiteral("Fly rail"));
    QVERIFY(st->setCueCall(verse, house, QStringLiteral("House to half"), QStringLiteral("House out")));
    QVERIFY(st->setCueCall(chorus, house, QStringLiteral("House to full"), QStringLiteral("Full now")));
    QVERIFY(st->setCueCall(chorus, fly, QStringLiteral("Main rag"), QStringLiteral("Rag out")));
    // The crew PIN, the crew's own; the show's PIN is another.
    QVERIFY(crew->setPin(QStringLiteral("4321")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    WebAccessCrew::setGoShowMs(1500);
    auto restore = qScopeGuard([]() { WebAccessCrew::setGoShowMs(0); });
    // The page hears everything late, as CI's slow runner's does.
    m_pageLagMs = 300;
    startWeb(false);

    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    ws->sendTextMessage(crewPair(crew, house));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    crewBeatOn(ws);
    QTRY_COMPARE(crewStateObject(heard).value("station").toString(), QStringLiteral("House"));
    QTRY_VERIFY(crew->hasPhone(house));
    QVERIFY(!crew->hasPhone(fly));
    // Stopped: GO plays Open, which calls nobody: no call yet, Verse's coming.
    QJsonObject o = crewStateObject(heard);
    QCOMPARE(o.value("call").toString(), QString());
    QJsonArray up = o.value("upcoming").toArray();
    QVERIFY2(!up.isEmpty(), qPrintable(crewState(heard)));
    QCOMPARE(up.first().toObject().value("standby").toString(), QStringLiteral("House to half"));
    QCOMPARE(up.first().toObject().value("name").toString(), QStringLiteral("Verse"));
    // Too early to stand by for it.
    ws->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(verse));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|ackack|nocall")));
    QVERIFY(!crew->acknowledged(house, verse));

    // GO: Open plays, Verse is next -- STANDBY.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("call").toString(), QStringLiteral("STANDBY"));
    o = crewStateObject(heard);
    QCOMPARE(o.value("text").toString(), QStringLiteral("House to half"));
    QCOMPARE(o.value("cue").toObject().value("name").toString(), QStringLiteral("Verse"));
    QCOMPARE(quint32(o.value("cue").toObject().value("id").toDouble()), verse);
    QVERIFY(!o.value("acked").toBool());
    // Chorus is still to come after it.
    up = o.value("upcoming").toArray();
    QCOMPARE(up.size(), 1);
    QCOMPARE(up.first().toObject().value("standby").toString(), QStringLiteral("House to full"));

    // Standing by for another cue lands nowhere; for Verse, it reaches the console.
    ws->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(chorus));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(verse));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|ackack|ok")));
    QVERIFY(crew->acknowledged(house, verse));
    QVERIFY(!crew->acknowledged(house, chorus));
    QVERIFY(!crew->acknowledged(fly, chorus));
    QTRY_VERIFY(crewStateObject(heard).value("acked").toBool());

    // GO: Verse fires -- GO with its words; then the next standby, Chorus.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("call").toString(), QStringLiteral("GO"));
    o = crewStateObject(heard);
    QCOMPARE(o.value("text").toString(), QStringLiteral("House out"));
    QCOMPARE(o.value("cue").toObject().value("name").toString(), QStringLiteral("Verse"));
    QTRY_COMPARE_WITH_TIMEOUT(crewStateObject(heard).value("call").toString(), QStringLiteral("STANDBY"),
                              WebAccessCrew::goShowMs() + 3000);
    o = crewStateObject(heard);
    QCOMPARE(o.value("text").toString(), QStringLiteral("House to full"));
    QCOMPARE(o.value("cue").toObject().value("name").toString(), QStringLiteral("Chorus"));
    QVERIFY(!o.value("acked").toBool());

    // The page gone: no phone for House any more.
    dropPage(ws);
    QTRY_VERIFY(!crew->hasPhone(house));
    list->stop(FunctionParent::master());
    tick();
}

/* A show with House called on the very next cue (Open), the crew PIN 4321 (the show's: 2468), the
   server up: a page that could see would be on STANDBY "Secret standby". */
quint32 WebAccess_Test::crewShow()
{
    Chaser *list = runShow();
    ShowTreeController *st = m_doc->showTree();
    quint32 listId = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &listId);
    const quint32 open = st->cueList(listId)->cues.at(0).id;
    const quint32 house = m_doc->crewCalls()->addStation(QStringLiteral("House"));
    if (!st->setCueCall(open, house, QStringLiteral("Secret standby"), QStringLiteral("Secret go")))
        qWarning() << "crewShow: the call was not set";
    // The crew PIN, and a different show PIN (the Run page's and the spotters').
    if (!m_doc->crewCalls()->setPin(QStringLiteral("4321")) || !m_doc->operateSettings()->setPin(QStringLiteral("2468")))
        qWarning() << "crewShow: no PIN";
    m_pageLagMs = 300;
    startWeb(false);
    return open;
}

void WebAccess_Test::theReadyCheckAsksCrewAndSpotters()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ReadyCheck *check = m_doc->readyCheck();
    const quint32 house = crew->stations().first().id;
    const quint32 sl = k->addSpotter(QStringLiteral("SL laser"));

    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(crewPair(crew, house));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    crewBeatOn(ws);
    check->start();
    // No PIN yet: not asked, and its answer counts for nothing.
    ws->sendTextMessage(QStringLiteral("QLC+CREW|place|%1").arg(check->round()));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|placeack|needpin")));
    QVERIFY(!crewState(heard).contains(QStringLiteral("check")));
    QCOMPARE(check->state(ReadyCheck::Crew, house), ReadyCheck::NoPhone);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(!crewStateObject(heard).value("check").toObject().isEmpty());
    QVERIFY(!crewStateObject(heard).value("check").toObject().value("in").toBool());
    QTRY_COMPARE(check->state(ReadyCheck::Crew, house), ReadyCheck::NoAnswer);
    // A tap for another check is none for this one.
    ws->sendTextMessage(QStringLiteral("QLC+CREW|place|%1").arg(check->round() + 1));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|placeack|over")));
    QCOMPARE(check->state(ReadyCheck::Crew, house), ReadyCheck::NoAnswer);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|place|%1").arg(check->round()));
    QTRY_COMPARE(check->state(ReadyCheck::Crew, house), ReadyCheck::InPlace);
    QTRY_VERIFY(crewStateObject(heard).value("check").toObject().value("in").toBool());
    // It stood by for nothing.
    QVERIFY(!crew->acknowledged(house, crew->nextCue()));

    // The spotter, on their own page.
    WebAccessSpotter *sp = m_web->m_spotter;
    const void *page = this;
    sp->addClient(page);
    sp->pick(page, QStringLiteral("SL laser"));
    QVERIFY(!sp->stateJson(page).contains("\"check\""));
    QCOMPARE(sp->inPlace(page, check->round()), WebAccessSpotter::NeedPin);
    sp->setUnlocked(page);
    QVERIFY(sp->stateJson(page).contains("\"in\":false"));
    QCOMPARE(sp->inPlace(page, check->round() + 1), WebAccessSpotter::NotAsked);
    QCOMPARE(sp->inPlace(page, check->round()), WebAccessSpotter::Done);
    QVERIFY(sp->stateJson(page).contains("\"in\":true"));
    QCOMPARE(check->summary(), QStringLiteral("Everyone's in place (2)"));
    QVERIFY(!k->isSpotterArmed(sl));
    QVERIFY(!k->isSpotterHeld(sl));

    // Each page gone: its person has left, and the line says who.
    sp->removeClient(page);
    QTRY_COMPARE(check->state(ReadyCheck::Spotter, sl), ReadyCheck::Left);
    dropPage(ws);
    QTRY_COMPARE(check->state(ReadyCheck::Crew, house), ReadyCheck::Left);
    QCOMPARE(check->summary(), QStringLiteral("0 of 2 in place. Missing: House, SL laser"));
}

void WebAccess_Test::aCrewPhoneSaysTheCurtainIsDone()
{
    crewShow();
    ShowTreeController *st = m_doc->showTree();
    StageMachines *machines = m_doc->stageMachines();
    CrewCalls *crew = m_doc->crewCalls();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    const quint32 house = crew->stations().first().id, rail = crew->addStation(QStringLiteral("Fly rail"));
    Fixture *drape = new Fixture(m_doc);
    drape->setName(QStringLiteral("Main drape"));
    drape->setChannels(1);
    drape->setAddress(400);
    drape->setStageLook(Fixture::CurtainLook);
    drape->setMovedByPerson(true, rail);
    QVERIFY(m_doc->addFixture(drape));
    Scene *open = new Scene(m_doc);
    open->setValue(drape->id(), 0, 255);
    QVERIFY(m_doc->addFunction(open));
    ShowTree::Target layer;
    layer.function = open->id();
    Chaser *list = PadRun::playedList(m_doc);
    QVERIFY(list != nullptr);
    quint32 lid = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &lid);
    QVERIFY(st->addLayer(st->cueOfStep(lid, 1), layer) != ShowTree::invalidId());

    auto page = [&](quint32 station, QStringList *heard) {
        QWebSocket *ws = runPage(heard);
        ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
        ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
        ws->sendTextMessage(crewPair(crew, station));
        crewBeatOn(ws);
        return ws;
    };
    QStringList heard, other;
    QWebSocket *ws = page(rail, &heard), *houseWs = page(house, &other);
    // GO plays Open; Verse is next, and calls the rail with nothing typed.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("call").toString(), QStringLiteral("STANDBY"));
    QCOMPARE(crewStateObject(heard).value("text").toString(), QStringLiteral("Main drape: pull open"));
    QVERIFY(!crewStateObject(heard).contains("moves"));
    // GO: to be moved, until it says so.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("moves").toArray().size(), 1);
    const QJsonObject move = crewStateObject(heard).value("moves").toArray().first().toObject();
    QCOMPARE(move.value("text").toString(), QStringLiteral("Main drape: pull open"));
    QVERIFY(!machines->handCalls().first().done);
    const quint32 serial = quint32(move.value("serial").toDouble());
    const QString done = QStringLiteral("QLC+CREW|done|%1|%2").arg(drape->id());
    // Another station's phone, or a call that isn't this one: nothing.
    houseWs->sendTextMessage(done.arg(serial));
    QTRY_VERIFY(heardAn(other, QStringLiteral("CREW|doneack|nocall")));
    QVERIFY(!crewStateObject(other).contains("moves"));
    ws->sendTextMessage(done.arg(serial + 1));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|doneack|nocall")));
    QVERIFY(!machines->handCalls().first().done);
    ws->sendTextMessage(done.arg(serial));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|doneack|ok")));
    QVERIFY(machines->handCalls().first().done);
    QTRY_VERIFY(!crewStateObject(heard).contains("moves"));
    dropPage(houseWs);
    dropPage(ws);
    list->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::aHandMoveAndAHazardInOneCueOnTheCrewPhone()
{
    crewShow();
    ShowTreeController *st = m_doc->showTree();
    StageMachines *machines = m_doc->stageMachines();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ReadyCheck *check = m_doc->readyCheck();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    const quint32 rail = crew->addStation(QStringLiteral("Fly rail"));
    auto unit = [&](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *drape = unit(QStringLiteral("Main drape"), 400), *laser = unit(QStringLiteral("SL-LASER"), 401);
    drape->setStageLook(Fixture::CurtainLook);
    drape->setMovedByPerson(true, rail);
    laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    const quint32 sl = k->addSpotter(QStringLiteral("SL laser"));
    QVERIFY(k->setSpottersOf(laser->id(), { sl }));
    // One cue, Verse: the drape opens and the laser goes.
    Scene *look = new Scene(m_doc);
    look->setValue(drape->id(), 0, 255);
    look->setValue(laser->id(), 0, 255);
    QVERIFY(m_doc->addFunction(look));
    ShowTree::Target layer;
    layer.function = look->id();
    Chaser *list = PadRun::playedList(m_doc);
    QVERIFY(list != nullptr);
    quint32 lid = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &lid);
    QVERIFY(st->addLayer(st->cueOfStep(lid, 1), layer) != ShowTree::invalidId());

    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    ws->sendTextMessage(crewPair(crew, rail));
    crewBeatOn(ws);
    // The laser's spotter, on their own page.
    QStringList spotHeard;
    QWebSocket *spotter = runPage(&spotHeard);
    spotter->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    spotter->sendTextMessage(QStringLiteral("QLC+SPOT|pin|2468"));
    spotter->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL laser"));
    beatOn(spotter, false);
    auto spot = [&spotHeard]() {
        const QStringList all = spotHeard.filter(QStringLiteral("SPOT|state|"));
        return all.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(all.last().section(QLatin1Char('|'), 2).toUtf8()).object();
    };
    QTRY_COMPARE(spot().value("spotter").toString(), QStringLiteral("SL laser"));
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("text").toString(), QStringLiteral("Main drape: pull open"));
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(crewStateObject(heard).value("moves").toArray().size(), 1);
    const QJsonObject move = crewStateObject(heard).value("moves").toArray().first().toObject();
    QCOMPARE(move.value("text").toString(), QStringLiteral("Main drape: pull open"));

    // Asked too whether it is in place, with the move not yet made.
    check->start();
    QTRY_VERIFY(!crewStateObject(heard).value("check").toObject().isEmpty());
    QCOMPARE(crewStateObject(heard).value("moves").toArray().size(), 1);
    // The spotter is asked as well, though a laser's page never has an empty call: it reads SAFE.
    QTRY_VERIFY(!spot().value("check").toObject().isEmpty());
    QCOMPARE(spot().value("call").toString(), QStringLiteral("SAFE"));
    QTRY_COMPARE(check->state(ReadyCheck::Spotter, sl), ReadyCheck::NoAnswer);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|place|%1").arg(check->round()));
    QTRY_COMPARE(check->state(ReadyCheck::Crew, rail), ReadyCheck::InPlace);
    QCOMPARE(check->state(ReadyCheck::Spotter, sl), ReadyCheck::NoAnswer);     // its own answer only
    spotter->sendTextMessage(QStringLiteral("QLC+SPOT|place|%1").arg(check->round()));
    QTRY_COMPARE(check->state(ReadyCheck::Spotter, sl), ReadyCheck::InPlace);
    QTRY_VERIFY(spot().value("check").toObject().value("in").toBool());
    // In place isn't done, nor armed...
    QVERIFY(!k->isSpotterArmed(sl));
    QVERIFY(!machines->handCalls().first().done);
    QCOMPARE(crewStateObject(heard).value("moves").toArray().size(), 1);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|done|%1|%2").arg(drape->id()).arg(quint32(move.value("serial").toDouble())));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|doneack|ok")));
    QVERIFY(machines->handCalls().first().done);
    QTRY_VERIFY(!crewStateObject(heard).contains("moves"));
    // ... and done takes nobody out of place, nor clears the hazard.
    QCOMPARE(check->state(ReadyCheck::Crew, rail), ReadyCheck::InPlace);
    QVERIFY(!k->isSpotterArmed(sl));
    for (const QString &m : std::as_const(heard))
        if (m.startsWith(QStringLiteral("CREW|")))
            QVERIFY2(!m.contains(QStringLiteral("SL-LASER")), qPrintable(m));
    dropPage(spotter);
    dropPage(ws);
    list->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::aCrewCardOfAnotherShowPairsNothing()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->stations().first().id;
    const CrewCalls::Plan p = crew->plan();
    const QString token = p.stations.first().token;
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pin|ok")));
    // The right station and token, another show's id.
    QString otherShow = p.showId;
    otherShow[0] = otherShow.at(0) == QLatin1Char('0') ? QLatin1Char('1') : QLatin1Char('0');
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pair|%1|%2|%3").arg(otherShow).arg(house).arg(token));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|")));
    QVERIFY2(heardAn(heard, QStringLiteral("CREW|pairack|bad")), qPrintable(heard.join('\n')));
    // This show, the station, a token that is not its own.
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pair|%1|%2|%3").arg(p.showId).arg(house).arg(QString(32, QChar('0'))));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|")));
    QVERIFY2(heardAn(heard, QStringLiteral("CREW|pairack|bad")), qPrintable(heard.join('\n')));
    QTest::qWait(400);
    QVERIFY(!crewState(heard).contains(QStringLiteral("Secret")));
    QVERIFY(crewState(heard).contains(QStringLiteral("\"known\":false")));
    // The real card pairs (the test above can fail).
    ws->sendTextMessage(crewPair(crew, house));
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    dropPage(ws);
}

void WebAccess_Test::aCrewPageWithoutThePinSeesNothing()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->stations().first().id;
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(crewPair(crew, house));
    crewBeatOn(ws);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|state|")));
    QTest::qWait(600);
    // Locked: one word, nothing of the show -- not its station, mode, cue or call.
    for (const QString &m : std::as_const(heard))
        if (m.startsWith(QLatin1String("CREW|state|")))
            QCOMPARE(m, QStringLiteral("CREW|state|{\"locked\":true}"));
    // A wrong PIN changes nothing.
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|1111"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pin|bad")));
    QTest::qWait(400);
    QCOMPARE(crewState(heard), QStringLiteral("CREW|state|{\"locked\":true}"));
    // The right one: now it sees its call (the test above can fail).
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    // The crew PIN taken away: nobody can give one, every page is blind again.
    QVERIFY(crew->setPin(QString()));
    QTRY_COMPARE(crewState(heard), QStringLiteral("CREW|state|{\"locked\":true}"));
    dropPage(ws);
}

void WebAccess_Test::aLockedCrewPageCannotStandBy()
{
    const quint32 open = crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->stations().first().id;
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(crewPair(crew, house));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(open));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|ackack|")));
    QVERIFY2(heardAn(heard, QStringLiteral("CREW|ackack|needpin")), qPrintable(heard.join('\n')));
    QVERIFY(!crew->acknowledged(house, open));
    // With the PIN it can (the test above can fail).
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(open));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|ackack|ok")));
    QVERIFY(crew->acknowledged(house, open));
    dropPage(ws);
}

void WebAccess_Test::aLockedCrewPageIsNoPhone()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->stations().first().id;
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(crewPair(crew, house));
    crewBeatOn(ws);
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|alive")));
    // Paired and beating, but locked: the Run tab and Show Settings say no phone.
    QTest::qWait(800);
    QVERIFY(!crew->hasPhone(house));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(crew->hasPhone(house));
    dropPage(ws);
    QTRY_VERIFY(!crew->hasPhone(house));
}

void WebAccess_Test::aNewPinLocksCrewPagesAgain()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->stations().first().id;
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    ws->sendTextMessage(crewPair(crew, house));
    crewBeatOn(ws);
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    QTRY_VERIFY(crew->hasPhone(house));
    // The console changes the crew PIN: the old one's unlock is gone.
    QVERIFY(crew->setPin(QStringLiteral("5678")));
    QTRY_COMPARE(crewState(heard), QStringLiteral("CREW|state|{\"locked\":true}"));
    QTRY_VERIFY(!crew->hasPhone(house));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|5678"));
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    dropPage(ws);
}

void WebAccess_Test::aCrewUnlockedPageCannotGo()
{
    Chaser *list = runShow();
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("4321")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    m_doc->operateSettings()->setRemoteGo(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pin|ok")));
    // Unlocked for crew calls only: GO, the grand master and stop need the show's PIN.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|")));
    QVERIFY2(heardAn(heard, QStringLiteral("RUN|ack|go|needpin")), qPrintable(heard.join('\n')));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|grand|10"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|grand|")));
    QVERIFY2(heardAn(heard, QStringLiteral("RUN|ack|grand|needpin")), qPrintable(heard.join('\n')));
    QTest::qWait(300);
    QVERIFY(!list->isRunning());
    // The show's PIN on the same page lets GO go (the test above can fail).
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|2468"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|")));
    QVERIFY2(!heardAn(heard, QStringLiteral("RUN|ack|go|needpin")), qPrintable(heard.join('\n')));
    dropPage(ws);
    list->stop(FunctionParent::master());
}

void WebAccess_Test::theShowPinDoesNotUnlockACrewPage()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(crewPair(crew, crew->stations().first().id));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pairack|ok")));
    // The show's PIN, given to the Run page on this socket and to the crew page: neither unlocks it.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|2468"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|2468"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pin|")));
    QVERIFY2(heardAn(heard, QStringLiteral("CREW|pin|bad")), qPrintable(heard.join('\n')));
    QTest::qWait(400);
    QCOMPARE(crewState(heard), QStringLiteral("CREW|state|{\"locked\":true}"));
    // The crew PIN does (the test above can fail).
    ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_VERIFY(crewState(heard).contains(QStringLiteral("Secret standby")));
    dropPage(ws);
}

void WebAccess_Test::theCrewPinDoesNotUnlockTheRunPage()
{
    Chaser *list = runShow();
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("4321")));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    m_doc->operateSettings()->setRemoteGo(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|")));
    QVERIFY2(heardAn(heard, QStringLiteral("RUN|pin|bad")), qPrintable(heard.join('\n')));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|go|needpin")));
    QTest::qWait(300);
    QVERIFY(!list->isRunning());
    dropPage(ws);
}

/****************************************************************************
 * The stage manager's view
 ****************************************************************************/

void WebAccess_Test::theCallsPageIsServed()
{
    startWeb(false);
    const QByteArray reply = http("GET /calls?w=0123456789abcdef HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QVERIFY(reply.contains("QLC+CREW|calls|"));
    QVERIFY(reply.contains("QLC+CREW|beat"));
    QVERIFY(reply.contains("width=device-width"));
    // It only looks: no word of its own that answers, holds or plays anything.
    for (const char *word : { "QLC+CREW|ack", "QLC+CREW|done", "QLC+CREW|place", "QLC+CREW|pair", "QLC+RUN", "QLC+SPOT" })
        QVERIFY2(!reply.contains(word), word);
    // the show's words go in as text, never as markup
    QVERIFY(!reply.contains("innerHTML"));
}

namespace {
/* The last of what a stage manager's view heard: "state" or "book" */
QJsonObject callsHeard(const QStringList &heard, const QString &what = QStringLiteral("state"))
{
    const QStringList all = heard.filter(QStringLiteral("CREW|%1|").arg(what));
    return all.isEmpty() ? QJsonObject()
                         : QJsonDocument::fromJson(all.last().section(QLatin1Char('|'), 2).toUtf8()).object();
}

/* "House: House to half [wait Not yet]", a line per row of the next cue */
QStringList callsRows(const QStringList &heard)
{
    QStringList out;
    const QJsonArray rows = callsHeard(heard).value("next").toObject().value("rows").toArray();
    for (const QJsonValue &v : rows)
    {
        const QJsonObject r = v.toObject();
        out << QStringLiteral("%1: %2 [%3 %4]").arg(r.value("who").toString(), r.value("say").toString(),
                                                   r.value("st").toString(), r.value("word").toString());
    }
    return out;
}

QString callsNext(const QStringList &heard)
{
    return callsHeard(heard).value("next").toObject().value("name").toString();
}
}

QWebSocket *WebAccess_Test::callsPage(QStringList *heard, const QString &pin)
{
    QWebSocket *ws = runPage(heard);
    ws->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    ws->sendTextMessage(QStringLiteral("QLC+CREW|calls|%1").arg(m_doc->crewCalls()->showId()));
    if (!pin.isEmpty())
        ws->sendTextMessage(QStringLiteral("QLC+CREW|pin|%1").arg(pin));
    crewBeatOn(ws);
    return ws;
}

void WebAccess_Test::theStageManagerSeesEveryCallAsItComesUp()
{
    // Open calls House; Verse House and the fly rail; Chorus follows Verse by itself, and calls the rail.
    const quint32 open = crewShow();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    CrewCalls *crew = m_doc->crewCalls();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    quint32 prod = 0xFFFFFFFF;
    const ShowTree::CueList cues = *st->cueList(st->listOfCue(open)->id, &prod);
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));     // songs, by number
    const quint32 verse = cues.cues.at(1).id, chorus = cues.cues.at(2).id;
    const quint32 house = crew->stations().first().id, fly = crew->addStation(QStringLiteral("Fly rail"));
    QVERIFY(st->setCueCall(verse, house, QStringLiteral("House to half"), QStringLiteral("House out")));
    QVERIFY(st->setCueCall(verse, fly, QStringLiteral("Main rag"), QStringLiteral("Rag out")));
    QVERIFY(st->setCueCall(chorus, fly, QString(), QStringLiteral("Border in")));
    ShowTree::Cue edit = *st->cue(verse);
    edit.note = QStringLiteral("Wait for quiet");
    edit.hold = 4000;
    QVERIFY(st->setCue(edit));

    QStringList heard;
    QWebSocket *sm = callsPage(&heard);
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Open"));
    QTRY_VERIFY(crew->hasPhone(CrewCalls::kStageManager));
    QJsonObject o = callsHeard(heard);
    QCOMPARE(o.value("mode").toString(), QStringLiteral("DESIGN"));
    QVERIFY(!o.contains("on"));                         // nothing on stage yet
    QCOMPARE(callsRows(heard), QStringList({ "House, call it on headset: Secret standby [none No phone]" }));
    QCOMPARE(o.value("wait").toString(), QStringLiteral("Waiting for House"));
    // What comes after, in the Run's order, with who is called and what comes by itself.
    QJsonArray later = o.value("later").toArray();
    QCOMPARE(later.size(), 2);
    QCOMPARE(later.at(0).toObject().value("name").toString(), QStringLiteral("Verse"));
    QCOMPARE(later.at(0).toObject().value("line").toString(), QStringLiteral("House: House to half · Fly rail: Main rag"));
    QCOMPARE(later.at(0).toObject().value("note").toString(), QStringLiteral("Wait for quiet"));
    QVERIFY(!later.at(0).toObject().contains("auto"));
    QCOMPARE(later.at(1).toObject().value("line").toString(), QStringLiteral("Fly rail: Border in"));
    QCOMPARE(later.at(1).toObject().value("auto").toString(), QStringLiteral("by itself, after 4 s"));
    // The song by its name, and none where nobody named one (its number is the cue's already).
    QVERIFY2(!o.contains("song") && !later.at(0).toObject().contains("song"), qPrintable(o.value("song").toString()));
    const QList<ShowTree::Section> songs = st->sections(cues.id);
    QVERIFY(!songs.isEmpty());
    QVERIFY(st->setSectionName(cues.id, songs.first(), QStringLiteral("Act One")));
    QTRY_COMPARE(callsHeard(heard).value("song").toString(), QStringLiteral("Act One"));

    // GO: Open is on, Verse is next, and both its stations are waited for.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Verse"));
    o = callsHeard(heard);
    QCOMPARE(o.value("on").toObject().value("name").toString(), QStringLiteral("Open"));
    QCOMPARE(o.value("on").toObject().value("did").toArray().at(0).toObject().value("say").toString(),
             QStringLiteral("Secret go"));
    QVERIFY(o.contains("age"));
    QVERIFY2(o.value("age").toDouble() < 5000, qPrintable(QString::number(o.value("age").toDouble())));
    QCOMPARE(o.value("next").toObject().value("note").toString(), QStringLiteral("Wait for quiet"));
    QCOMPARE(o.value("wait").toString(), QStringLiteral("Waiting for 2 of 2"));

    // House's phone comes, then stands by: the view says each as it happens.
    QStringList houseHeard;
    QWebSocket *phone = runPage(&houseHeard);
    phone->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    phone->sendTextMessage(crewPair(crew, house));
    phone->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    crewBeatOn(phone);
    QTRY_COMPARE(callsRows(heard), QStringList({ "House: House to half [wait Not yet]",
                                                 "Fly rail, call it on headset: Main rag [none No phone]" }));
    phone->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(verse));
    QTRY_COMPARE(callsRows(heard).value(0), QStringLiteral("House: House to half [ok Standing by ✓]"));
    QCOMPARE(callsHeard(heard).value("wait").toString(), QStringLiteral("Waiting for Fly rail"));
    crew->acknowledge(fly, verse);
    QTRY_COMPARE(callsHeard(heard).value("wait").toString(), QStringLiteral("Everyone has answered"));

    /* It only looks: the crew page's own words from it stand nobody by, and
       the Run page's play nothing. */
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Chorus"));
    QCOMPARE(callsHeard(heard).value("next").toObject().value("auto").toString(), QStringLiteral("by itself, after 4 s"));
    sm->sendTextMessage(QStringLiteral("QLC+CREW|ack|%1").arg(chorus));
    sm->sendTextMessage(QStringLiteral("QLC+RUN|go"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|ackack|nostation")));
    QVERIFY(!crew->acknowledged(fly, chorus));
    QVERIFY(!crew->acknowledged(CrewCalls::kStageManager, chorus));
    QCOMPARE(callsNext(heard), QStringLiteral("Chorus"));
    // The last one on: the list has nothing more.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_VERIFY(!callsHeard(heard).contains("next"));
    QCOMPARE(callsHeard(heard).value("on").toObject().value("name").toString(), QStringLiteral("Chorus"));

    dropPage(phone);
    dropPage(sm);
    QTRY_VERIFY(!crew->hasPhone(CrewCalls::kStageManager));
    qobject_cast<Chaser *>(m_doc->function(cues.chaser))->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::theStageManagerSeesMovesAndHazards()
{
    crewShow();
    ShowTreeController *st = m_doc->showTree();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    const quint32 rail = crew->addStation(QStringLiteral("Fly rail"));
    auto unit = [&](const QString &name, quint32 address) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *drape = unit(QStringLiteral("Main drape"), 400), *laser = unit(QStringLiteral("SL-LASER"), 401),
            *jet = unit(QStringLiteral("CO2 jet"), 402);
    drape->setStageLook(Fixture::CurtainLook);
    drape->setMovedByPerson(true, rail);
    laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    jet->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    const quint32 sl = k->addSpotter(QStringLiteral("SL laser"));
    QVERIFY(k->setSpottersOf(laser->id(), { sl }));
    QVERIFY(k->setSpottersOf(jet->id(), {}));
    Scene *look = new Scene(m_doc);
    for (const Fixture *f : { drape, laser, jet })
        look->setValue(f->id(), 0, 255);
    QVERIFY(m_doc->addFunction(look));
    ShowTree::Target layer;
    layer.function = look->id();
    Chaser *list = PadRun::playedList(m_doc);
    quint32 lid = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &lid);
    QVERIFY(st->addLayer(st->cueOfStep(lid, 1), layer) != ShowTree::invalidId());

    QStringList heard;
    QWebSocket *sm = callsPage(&heard);
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Open"));
    // Coming: the move, which nobody typed, and who clears each hazard.
    QTRY_COMPARE(callsHeard(heard).value("later").toArray().at(0).toObject().value("line").toString(),
                 QStringLiteral("Fly rail: Main drape: pull open · SL-LASER: SL laser · CO2 jet: no spotter"));
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsRows(heard), QStringList({ "Fly rail, call it on headset: Main drape: pull open [none No phone]",
                                                 "SL laser, hazard spotter: SL-LASER [wait Not armed]",
                                                 "No spotter: CO2 jet [bad Never fires]" }));
    // Armed, and taken back: each said as it happens.
    QVERIFY(k->setSpotterArmed(sl, true));
    QTRY_COMPARE(callsRows(heard).value(1), QStringLiteral("SL laser, hazard spotter: SL-LASER [armed Armed ✓]"));
    QVERIFY(k->setSpotterArmed(sl, false));
    QTRY_COMPARE(callsRows(heard).value(1), QStringLiteral("SL laser, hazard spotter: SL-LASER [wait Not armed]"));
    // Every hazard locked out at the desk is said, whoever armed.
    k->setHazardLockout(true);
    auto unlock = qScopeGuard([k]() { k->setHazardLockout(false); });
    QTRY_COMPARE(callsRows(heard).value(1), QStringLiteral("SL laser, hazard spotter: SL-LASER [safe Locked out]"));

    // GO: the drape is moving until somebody says it is done.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsHeard(heard).value("on").toObject().value("name").toString(), QStringLiteral("Verse"));
    auto did = [&heard]() { return callsHeard(heard).value("on").toObject().value("did").toArray().at(0).toObject(); };
    QTRY_COMPARE(did().value("move").toInt(), 1);
    QCOMPARE(did().value("who").toString(), QStringLiteral("Fly rail"));
    // Still not done when the next cue goes: it stays, with the cue that called it.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsHeard(heard).value("moves").toArray().size(), 1);
    const QJsonObject left = callsHeard(heard).value("moves").toArray().at(0).toObject();
    QCOMPARE(left.value("say").toString(), QStringLiteral("Main drape: pull open"));
    QVERIFY(!left.value("cue").toString().isEmpty());
    const StageMachines::HandCall call = m_doc->stageMachines()->handCalls().first();
    QVERIFY(m_doc->stageMachines()->confirmHandMove(drape->id(), call.serial));
    QTRY_VERIFY(!callsHeard(heard).contains("moves"));
    dropPage(sm);
    list->stop(FunctionParent::master());
    tick();
}

/* Verse fires nothing itself: its first sub-cue fires a laser (armed once),
   its second a jet (held). Both spotters are on the stage manager's page and
   see the sub-cue on their own phones, while it is still to come and once
   Verse is on. */
void WebAccess_Test::hazardsInSubCuesReachTheirSpotters()
{
    const quint32 open = crewShow();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    auto unit = [&](const QString &name, quint32 address, Fixture::Behaviour kind) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setAddress(address);
        m_doc->addFixture(f);
        f->setBehaviourSetting(kind);
        return f->id();
    };
    const quint32 laser = unit(QStringLiteral("SL-LASER"), 401, Fixture::HazardRunningBehaviour);
    const quint32 jet = unit(QStringLiteral("CO2 jet"), 402, Fixture::HazardBurstBehaviour);
    const quint32 sl = k->addSpotter(QStringLiteral("SL laser")), pyro = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(laser, { sl }));
    QVERIFY(k->setSpottersOf(jet, { pyro }));
    auto fire = [&](quint32 cueId, quint32 fixture) {
        Scene *look = new Scene(m_doc);
        look->setValue(fixture, 0, 255);
        ShowTree::Target layer;
        if (m_doc->addFunction(look))
            layer.function = look->id();
        return st->addLayer(cueId, layer) != ShowTree::invalidId();
    };
    const quint32 verse = st->listOfCue(open)->cues.at(1).id;
    const quint32 first = st->addSubCue(verse, QStringLiteral("Beams")), second = st->addSubCue(verse, QStringLiteral("Blast"));
    QVERIFY(fire(first, laser));
    QVERIFY(fire(second, jet));
    k->rebuild();
    const ShowTree::CueList subs = *st->cueList(st->subCueList(verse));
    const QString one = st->cueNumber(subs, 0), two = st->cueNumber(subs, 1);
    Chaser *list = PadRun::playedList(m_doc);

    QStringList heard, phoneHeard;
    QWebSocket *sm = callsPage(&heard);
    QWebSocket *phone = runPage(&phoneHeard);
    phone->sendTextMessage(QStringLiteral("QLC+SPOT|hello"));
    phone->sendTextMessage(QStringLiteral("QLC+SPOT|pick|SL pyro"));
    /* The sub-cues the spotter's phone lists for their hazard */
    auto phoneCues = [&phoneHeard]() {
        const QStringList all = phoneHeard.filter(QStringLiteral("SPOT|state|"));
        const QJsonObject o = all.isEmpty() ? QJsonObject()
                                            : QJsonDocument::fromJson(all.last().section(QLatin1Char('|'), 2).toUtf8()).object();
        QStringList out;
        for (const QJsonValue &c : o.value("hazards").toArray().at(0).toObject().value("cues").toArray())
            out << c.toObject().value("num").toString() + QLatin1Char(' ') + c.toObject().value("name").toString();
        return out;
    };
    QTRY_COMPARE(phoneCues(), QStringList{ two + QStringLiteral(" Blast") });

    // Coming: who clears each, and in which sub-cue.
    QTRY_COMPARE(callsHeard(heard).value("later").toArray().at(0).toObject().value("line").toString(),
                 QStringLiteral("SL-LASER, in %1: SL laser · CO2 jet, in %2: SL pyro").arg(one, two));
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    /* Next: the laser's spotter arms before this GO. The jet's holds at its
       own Sub GO: nothing waits for them yet. */
    const QString atSubGo = QStringLiteral("SL pyro, hazard spotter: CO2 jet, in %1 [later Holds at Sub GO]").arg(two);
    QTRY_COMPARE(callsRows(heard), QStringList({ QStringLiteral("SL laser, hazard spotter: SL-LASER, in %1 [wait Not armed]").arg(one),
                                                 atSubGo }));
    QCOMPARE(callsHeard(heard).value("wait").toString(), QStringLiteral("Waiting for SL laser"));
    QVERIFY(k->setSpotterArmed(sl, true));
    QTRY_COMPARE(callsRows(heard).value(0),
                 QStringLiteral("SL laser, hazard spotter: SL-LASER, in %1 [armed Armed ✓]").arg(one));
    QCOMPARE(callsHeard(heard).value("wait").toString(), QStringLiteral("Everyone has answered"));

    // GO: Verse is on, and the page says what Sub GO plays next and who clears it.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    auto sub = [&heard]() { return callsHeard(heard).value("on").toObject().value("sub").toObject(); };
    auto subRow = [&sub]() { return sub().value("rows").toArray().at(0).toObject(); };
    QTRY_COMPARE(sub().value("name").toString(), QStringLiteral("Beams"));
    QCOMPARE(sub().value("num").toString(), one);
    QCOMPARE(subRow().value("st").toString(), QStringLiteral("armed"));
    QTRY_COMPARE(phoneCues(), QStringList{ two + QStringLiteral(" Blast") });       // still theirs to come
    ShowControl::Request subGo;
    subGo.command = ShowControl::SubGo;
    subGo.chaser = list->id();
    QVERIFY(sc->execute(subGo));
    tick();
    QTRY_COMPARE(sub().value("name").toString(), QStringLiteral("Blast"));
    QCOMPARE(subRow().value("say").toString(), QStringLiteral("CO2 jet"));
    QCOMPARE(subRow().value("word").toString(), QStringLiteral("Not holding"));
    QCOMPARE(subRow().value("st").toString(), QStringLiteral("wait"));
    // Both gone: nothing more for Sub GO, and nothing more on their phone.
    QVERIFY(sc->execute(subGo));
    tick();
    QTRY_VERIFY(!callsHeard(heard).value("on").toObject().contains("sub"));
    QTRY_COMPARE(phoneCues(), QStringList());

    dropPage(phone);
    dropPage(sm);
    list->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::theStageManagerGetsTheScriptAndEveryCue()
{
    const quint32 open = crewShow();
    ShowTreeController *st = m_doc->showTree();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    quint32 prod = 0xFFFFFFFF;
    const ShowTree::CueList list = *st->cueList(st->listOfCue(open)->id, &prod);
    const quint32 verse = list.cues.at(1).id;

    QStringList heard;
    QWebSocket *sm = callsPage(&heard);
    QTRY_COMPARE(callsHeard(heard, "book").value("cues").toArray().size(), 3);
    QVERIFY(!callsHeard(heard, "book").contains("script"));         // it has none: the page says so
    QCOMPARE(callsHeard(heard, "book").value("cues").toArray().at(0).toObject().value("line").toString(),
             QStringLiteral("House: Secret standby"));

    // A script, and Verse called on its second line: sent once the show is left alone.
    QVERIFY(st->setScriptText(prod, QStringLiteral("# Act One\nHello <b>there</b>\nGood night")));
    QVERIFY(st->anchorCue(prod, verse, 11, ShowTreeController::ScriptMark::Standby));
    QVERIFY(st->anchorCue(prod, verse, 33, ShowTreeController::ScriptMark::Go));
    QTRY_COMPARE(callsHeard(heard, "book").value("script").toObject().value("lines").toArray().size(), 3);
    QTRY_COMPARE(callsHeard(heard, "book").value("script").toObject().value("lines").toArray().at(2).toArray()
                     .at(2).toArray().size(), 1);
    const QJsonArray lines = callsHeard(heard, "book").value("script").toObject().value("lines").toArray();
    QCOMPARE(lines.at(0).toArray().at(1).toInt(), 1);               // a heading
    QCOMPARE(lines.at(1).toArray().at(0).toString(), QStringLiteral("Hello <b>there</b>"));
    const QJsonArray standby = lines.at(1).toArray().at(2).toArray().at(0).toArray();
    const QJsonArray go = lines.at(2).toArray().at(2).toArray().at(0).toArray();
    QCOMPARE(quint32(standby.at(0).toDouble()), verse);
    QCOMPARE(standby.at(1).toInt(), 0);
    QCOMPARE(go.at(1).toInt(), 1);
    QCOMPARE(go.at(3).toString(), QStringLiteral("Verse"));

    // A GO is no news for it: only what is on changes.
    const int books = heard.filter(QStringLiteral("CREW|book|")).size();
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QTRY_COMPARE(callsHeard(heard).value("on").toObject().value("name").toString(), QStringLiteral("Open"));
    QTest::qWait(WebAccessCalls::kBookQuietMs + 600);
    QCOMPARE(heard.filter(QStringLiteral("CREW|book|")).size(), books);
    // A cue renamed is; so is another list picked for GO to play.
    ShowTree::Cue renamed = *st->cue(verse);
    renamed.name = QStringLiteral("Verse one");
    QVERIFY(st->setCue(renamed));
    QTRY_COMPARE(callsHeard(heard, "book").value("cues").toArray().at(1).toObject().value("name").toString(),
                 QStringLiteral("Verse one"));
    m_doc->function(list.chaser)->stop(FunctionParent::master());
    tick();
    const quint32 band = st->addCueList(prod, QStringLiteral("Band"));
    st->addCue(band, -1, QStringLiteral("Count in"));
    m_doc->controlMap()->setRunTabList(band);
    QTRY_COMPARE(callsHeard(heard, "book").value("cues").toArray().at(0).toObject().value("name").toString(),
                 QStringLiteral("Count in"));
    QTRY_COMPARE(callsHeard(heard).value("list").toString(), QStringLiteral("Band"));
    QVERIFY(!callsHeard(heard, "book").contains("script"));         // each list has its own
    dropPage(sm);
}

void WebAccess_Test::theStageManagersViewNeedsTheCrewPin()
{
    crewShow();
    CrewCalls *crew = m_doc->crewCalls();
    QStringList heard;
    // No PIN: {locked:true}, and not a word of the show.
    QWebSocket *sm = callsPage(&heard, QString());
    QTRY_VERIFY(!callsHeard(heard).isEmpty());
    // The show's own PIN is not the crew's.
    sm->sendTextMessage(QStringLiteral("QLC+CREW|pin|2468"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|pin|bad")));
    QTest::qWait(600);
    for (const QString &m : std::as_const(heard))
        QVERIFY2(!m.startsWith(QLatin1String("CREW|book|")) && !m.contains(QStringLiteral("Secret"))
                     && !m.contains(QStringLiteral("Open")), qPrintable(m));
    QCOMPARE(callsHeard(heard), QJsonObject({ { "locked", true } }));
    QVERIFY(!crew->hasPhone(CrewCalls::kStageManager));
    sm->sendTextMessage(QStringLiteral("QLC+CREW|pin|4321"));
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Open"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("CREW|book|")));
    // The crew's PIN works nothing but this.
    QVERIFY(!crew->hasPhone(crew->stations().first().id));
    QVERIFY(crew->setPin(QStringLiteral("9876")));
    QTRY_COMPARE(callsHeard(heard), QJsonObject({ { "locked", true } }));
    sm->sendTextMessage(QStringLiteral("QLC+CREW|pin|9876"));
    QTRY_COMPARE(callsNext(heard), QStringLiteral("Open"));
    dropPage(sm);
    // Typed by hand, with no show id: the PIN alone lets it in.
    QStringList typed;
    QWebSocket *other = runPage(&typed);
    other->sendTextMessage(QStringLiteral("QLC+CREW|hello"));
    other->sendTextMessage(QStringLiteral("QLC+CREW|calls|"));
    other->sendTextMessage(QStringLiteral("QLC+CREW|pin|9876"));
    QTRY_COMPARE(callsNext(typed), QStringLiteral("Open"));
    dropPage(other);
}

void WebAccess_Test::theStageManagersViewSaysThereIsNoCueList()
{
    QVERIFY(m_doc->crewCalls()->setPin(QStringLiteral("4321")));
    startWeb(false);
    QStringList heard;
    QWebSocket *sm = callsPage(&heard);
    QTRY_COMPARE(callsHeard(heard).value("none").toString(), QStringLiteral("This show has no cue list yet."));
    dropPage(sm);
}

void WebAccess_Test::theFocusPageIsServed()
{
    startWeb(false);
    const QByteArray reply = http("GET /focus HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY2(reply.startsWith("HTTP/1.1 200"), reply.left(40).constData());
    QVERIFY(reply.contains("QLC+FOCUS|hello"));
    QVERIFY(reply.contains("width=device-width"));
    QVERIFY(reply.contains("navigator.getGamepads"));
    QVERIFY(reply.contains("id=\"qpadtest\""));
    QVERIFY(!reply.contains("innerHTML"));
    // The Run page reads the controller too, and has the same test panel.
    const QByteArray run = http("GET /run HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QVERIFY(run.contains("navigator.getGamepads"));
    QVERIFY(run.contains("id=\"qpadtest\""));
    QVERIFY(!run.contains("innerHTML"));
}

void WebAccess_Test::theGamepadTablesAreTheConsoles()
{
    using namespace GamepadRole;
    // The W3C standard layout, index by index.
    const QList<Role> std = WebAccessGamepad::standardButtons();
    QCOMPARE(std.count(), 17);
    QCOMPARE(std.at(0), A);
    QCOMPARE(std.at(1), B);
    QCOMPARE(std.at(4), LB);
    QCOMPARE(std.at(6), LeftTrigger);
    QCOMPARE(std.at(7), RightTrigger);
    QCOMPARE(std.at(8), Back);
    QCOMPARE(std.at(9), Start);
    QCOMPARE(std.at(12), DpadUp);
    QCOMPARE(std.at(15), DpadRight);
    QCOMPARE(std.at(16), Guide);
    QCOMPARE(WebAccessGamepad::standardAxes(), (QList<Role>{ LeftX, LeftY, RightX, RightY }));

    // The keys a Steam Input layout binds the back grips to: the console's
    // own Focus mode keys, doing what the console's controller does.
    QHash<QString, Role> keys;
    for (const WebAccessGamepad::Key &k : WebAccessGamepad::keys())
        keys.insert(QLatin1String(k.key), k.role);
    QCOMPARE(ControllerScheme::verbFor(keys.value("PageUp")), ControllerScheme::PreviousGroup);
    QCOMPARE(ControllerScheme::verbFor(keys.value("PageDown")), ControllerScheme::NextGroup);
    QCOMPARE(ControllerScheme::verbFor(keys.value("[")), ControllerScheme::PreviousItem);
    QCOMPARE(ControllerScheme::verbFor(keys.value("]")), ControllerScheme::NextItem);
    QCOMPARE(ControllerScheme::verbFor(keys.value("Enter")), ControllerScheme::Keep);
    QCOMPARE(ControllerScheme::verbFor(keys.value("Backspace")), ControllerScheme::Revert);
    // Every key and button the pages read is a role with a key word.
    for (Role r : keys)
        QVERIFY(!GamepadRole::key(r).isEmpty());

    // The script is made from the tables, not typed again.
    const QString js = WebAccessGamepad::script();
    QVERIFY(js.contains(QLatin1String("[\"a\",\"b\",\"x\",\"y\",\"lb\",\"rb\",\"lt\",\"rt\",\"back\",\"start\",\"ls\",\"rs\","
                                      "\"dpad_up\",\"dpad_down\",\"dpad_left\",\"dpad_right\",\"guide\"]")));
    QVERIFY(js.contains(QLatin1String("\"PageDown\":\"rt\"")));
    QVERIFY(js.contains(QLatin1String("\"]\":\"rb\"")));
    QVERIFY(!js.contains(QLatin1Char('@')));

    /* A Steam Deck's (or any browser pad's) worn stick: where it rests as
       the pad is first seen is learnt and taken out, as the HID plugin does
       for a pad on the console (StickFilter) -- full travel still reaches
       both ends, and a push made later is kept. */
    QJSEngine engine;
    const QJSValue ran = engine.evaluate(QStringLiteral(
        "var document={addEventListener:function(){},getElementById:function(){return null}};"
        "var window={addEventListener:function(){}};var navigator={};"
        "function requestAnimationFrame(){}\n") + js);
    QVERIFY2(!ran.isError(), qPrintable(ran.toString()));
    QJSValue pad = engine.globalObject().property(QStringLiteral("QPad"));
    QVERIFY(pad.property(QStringLiteral("track")).isCallable());
    pad.property(QStringLiteral("reset")).call({ 0 });
    auto track = [&](int t, double x, double y) {
        QJSValue raw = engine.newArray(4);
        raw.setProperty(0, x);
        raw.setProperty(1, y);
        raw.setProperty(2, 0.0);
        raw.setProperty(3, 0.0);
        return pad.property(QStringLiteral("track")).call({ t, raw });
    };
    QJSValue out;
    for (int t = 0; t <= 500; t += 16)
        out = track(t, 0.10, -0.07);
    QVERIFY(qAbs(out.property(0).toNumber()) < 1e-9);
    QVERIFY(qAbs(out.property(1).toNumber()) < 1e-9);
    QCOMPARE(track(600, 1.0, -1.0).property(0).toNumber(), 1.0);
    QCOMPARE(track(616, -1.0, 1.0).property(0).toNumber(), -1.0);
    // Pushed and held after it has settled in: kept, not learnt.
    for (int t = 2100; t <= 4000; t += 16)
        out = track(t, 0.30, -0.07);
    QVERIFY(out.property(0).toNumber() > 0.2);
}

void WebAccess_Test::theRunPageMapIsPadRun()
{
    const QJsonObject map = WebAccessRun::padMap();
    QCOMPARE(map.value("lb").toObject().value("do").toString(), QString("arm"));
    QCOMPARE(map.value("a").toObject().value("do").toString(), QString("go"));
    QCOMPARE(map.value("b").toObject().value("do").toString(), QString("back"));
    QCOMPARE(map.value("x").toObject().value("do").toString(), QString("subgo"));
    QCOMPARE(map.value("y").toObject().value("do").toString(), QString("subback"));
    // Each with the safety (LT) held beside it, as on the console's pad.
    for (const char *k : { "a", "b", "x", "y" })
        QCOMPARE(map.value(QLatin1String(k)).toObject().value("guard").toString(), QString("lt"));
    QCOMPARE(map.value("lt").toObject().value("do").toString(), QString("hold"));
    // RT held turns the others into the hit buttons, with no safety of its own.
    QCOMPARE(map.value("rt").toObject().value("do").toString(), QString("hits"));
    QVERIFY(!map.value("rt").toObject().contains("guard"));
    // The bumpers are the mode only: the arm, the two held.
    QCOMPARE(map.value("rb").toObject().value("do").toString(), QString("arm"));
    QCOMPARE(map.value("lb").toObject().value("hold").toInt(), PadRun::armChordMs());
    // The four together: ALL OFF.
    QCOMPARE(map.value("estop").toObject().value("do").toString(), QString("alloff"));
    // No word stops a list or picks one, and what the page cannot do (the
    // walk, the voice) is not mapped.
    for (const QString &role : map.keys())
        QVERIFY2(map.value(role).toObject().value("do").toString() != QLatin1String("stop"), qPrintable(role));
    QVERIFY(!map.contains("start"));
    QVERIFY(!map.contains("rs"));
    // The console's words, its {LT} written out.
    QVERIFY(map.value("a").toObject().value("label").toString().contains(QLatin1String("LT")));
    QVERIFY(!map.value("a").toObject().value("label").toString().contains(QLatin1Char('{')));
    // The remote's own Blind and Solo (Q229): never over a control of the
    // console's Run role, each with the word it sends.
    QCOMPARE(map.value("back").toObject().value("cmd").toString(), QString("solo|toggle"));
    QCOMPARE(map.value("dpad_right").toObject().value("cmd").toString(), QString("solo|next"));
    QCOMPARE(map.value("dpad_left").toObject().value("cmd").toString(), QString("solo|prev"));
    QCOMPARE(map.value("ls").toObject().value("cmd").toString(), QString("blind|toggle"));
    QVERIFY(map.value("ls").toObject().value("label").toString().contains(QLatin1String("LT")));
    QCOMPARE(map.value("ls").toObject().value("guard").toString(), QString("lt"));
    for (const QString &role : map.keys())
    {
        if (role == QLatin1String("estop"))
            continue;       // four controls: no one role's
        const bool remote = map.value(role).toObject().value("remote").toBool();
        QCOMPARE(PadRun::actionFor(GamepadRole::fromProfile(role, QString())) == PadRun::NoAction, remote);
    }
}

void WebAccess_Test::theFocusRemoteWorksTheRunningSession()
{
    m_doc->operateSettings()->setRemoteGo(true);
    const QList<Fixture *> spots = startFocusCalls(m_doc);
    FocusSession *s = m_doc->programmer()->focusSession();
    QVERIFY(s->isActive());
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|state|")));
    QJsonObject st = newestFocusState(heard);
    QVERIFY(st.value("active").toBool());
    QCOMPARE(st.value("calls").toArray().count(), 2);
    QCOMPARE(st.value("call").toInt(), 0);
    QCOMPARE(st.value("target").toString(), QString("DSC"));
    QCOMPARE(st.value("fixture").toObject().value("name").toString(), QString("Spot A"));
    QCOMPARE(st.value("fixture").toObject().value("count").toInt(), 2);
    QCOMPARE(st.value("fixtures").toArray().count(), 2);
    QCOMPARE(st.value("total").toInt(), 3);
    // The console's words for each control; no Exit (that is the console's).
    QCOMPARE(st.value("labels").toObject().value("a").toString(),
             ControllerScheme::label(ControllerScheme::FocusCallsTool, ControllerScheme::Keep));
    QVERIFY(!st.value("labels").toObject().contains("start"));

    // A stick move: a nudge, through FocusSession::nudge().
    const quint32 a = spots.at(0)->id();
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1.5|-0.25"));
    QTRY_COMPARE(s->liveOffset(a).pan, 1.5f);
    QCOMPARE(s->liveOffset(a).tilt, -0.25f);
    QVERIFY(s->isDirty(a));
    QTRY_VERIFY(newestFocusState(heard).value("fixture").toObject().value("unsaved").toBool());
    // A: kept for this venue (the console's save).
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|a"));
    QTRY_VERIFY(s->isChecked(a));
    QVERIFY(!s->isDirty(a));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|press|ok")));
    // RB: the next fixture; RT: the next call; LT back.
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|rb"));
    QTRY_COMPARE(s->currentFixture(), spots.at(1)->id());
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|rt"));
    QTRY_COMPARE(s->callIndex(), 1);
    QCOMPARE(s->currentFixture(), spots.at(2)->id());
    QTRY_COMPARE(newestFocusState(heard).value("target").toString(), QString("Solo"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|lt"));
    QTRY_COMPARE(s->callIndex(), 0);
    // Picking from the lists: a call, then a fixture (Locate).
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|call|1"));
    QTRY_COMPARE(s->callIndex(), 1);
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|fixture|%1").arg(spots.at(1)->id()));
    QTRY_COMPARE(s->currentFixture(), spots.at(1)->id());
    QCOMPARE(s->callIndex(), 0);
    // B: back to its last save.
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|2|0"));
    QTRY_VERIFY(s->isDirty(spots.at(1)->id()));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|b"));
    QTRY_VERIFY(!s->isDirty(spots.at(1)->id()));
    // The page answers in order: once the marker's answer is in, every
    // earlier ack (the B press's too) is heard, and none can land after the
    // clear below.
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|call|8"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|call|nothing")));
    // Menu (Exit), an unknown role, a call out of range: nothing.
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|start"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|lx"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|nonsense"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|nan|1"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1"));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|call|7"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|call|nothing")));
    QVERIFY(s->isActive());
    QVERIFY(!heardAn(heard, QStringLiteral("FOCUS|ack|press")));
    QCOMPARE(s->liveOffset(spots.at(1)->id()).pan, s->savedOffset(spots.at(1)->id()).pan);

    // Stopped on the console: the page says so, and moves do nothing.
    s->stop();
    QTRY_VERIFY(!newestFocusState(heard).value("active").toBool());
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|nudge|nothing")));
    dropPage(ws);
}

void WebAccess_Test::focusFollowsTheRemoteGoAndPinRules()
{
    const QList<Fixture *> spots = startFocusCalls(m_doc);
    FocusSession *s = m_doc->programmer()->focusSession();
    const quint32 a = spots.at(0)->id();
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|state|")));
    QVERIFY(!newestFocusState(heard).value("remote").toBool());

    // Remote GO off (the default): refused, nothing moves.
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|nudge|refused")));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|press|rb"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|press|refused")));
    QCOMPARE(s->liveOffset(a).pan, 0.0f);
    QCOMPARE(s->currentFixture(), a);

    // On, with a PIN: not until this page gave it.
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QTRY_VERIFY(newestFocusState(heard).value("pin").toBool());
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|nudge|needpin")));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|call|1"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|ack|call|needpin")));
    QCOMPARE(s->liveOffset(a).pan, 0.0f);
    QCOMPARE(s->callIndex(), 0);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|pin|4321"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|pin|ok")));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|1|1"));
    QTRY_COMPARE(s->liveOffset(a).pan, 1.0f);

    // Another page without the PIN still can't.
    QStringList heard2;
    QWebSocket *ws2 = runPage(&heard2);
    ws2->sendTextMessage(QStringLiteral("QLC+FOCUS|press|rb"));
    QTRY_VERIFY(heardAn(heard2, QStringLiteral("FOCUS|ack|press|needpin")));
    QCOMPARE(s->currentFixture(), a);
    dropPage(ws2);
    dropPage(ws);
    s->stop();
}

void WebAccess_Test::aBurstOfNudgesIsOneMove()
{
    m_doc->operateSettings()->setRemoteGo(true);
    const QList<Fixture *> spots = startFocusCalls(m_doc);
    FocusSession *s = m_doc->programmer()->focusSession();
    const quint32 a = spots.at(0)->id();
    WebAccessRun run(m_doc);
    WebAccessFocus focus(m_doc, &run);

    // Forty small moves at once (a Wi-Fi hiccup delivering a second of
    // stick): they add up exactly, in a handful of moves, not forty.
    for (int i = 0; i < 40; ++i)
        QCOMPARE(focus.nudge(0.05, -0.025, true), WebAccessRun::Done);
    QTRY_COMPARE(s->liveOffset(a).pan, 2.0f);
    QCOMPARE(s->liveOffset(a).tilt, -1.0f);
    QVERIFY2(focus.appliedMoves() <= 3, qPrintable(QString::number(focus.appliedMoves())));

    // What rounds below a hundredth is carried, not lost.
    const int before = focus.appliedMoves();
    for (int i = 0; i < 10; ++i)
    {
        focus.nudge(0.003, 0.0, true);
        QTest::qWait(WebAccessFocus::kApplyMs + 5);
    }
    QTRY_COMPARE(s->liveOffset(a).pan, 2.03f);
    QVERIFY(focus.appliedMoves() > before);

    // One message can't fling a light: each is held to kMaxStep.
    focus.nudge(90.0, 0.0, true);
    QTRY_COMPARE(s->liveOffset(a).pan, float(2.03 + WebAccessFocus::kMaxStep));
    s->stop();
}

void WebAccess_Test::focusRoundTripOnLoopback()
{
    /* Not a pass mark for speed (the gate runs loaded): the numbers, for
       docs/features/gamepad-remote.md, and a bound no working page misses. */
    m_doc->operateSettings()->setRemoteGo(true);
    const QList<Fixture *> spots = startFocusCalls(m_doc);
    FocusSession *s = m_doc->programmer()->focusSession();
    const quint32 a = spots.at(0)->id();
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("FOCUS|state|")));

    QList<qint64> applied, seen;
    for (int i = 1; i <= 10; ++i)
    {
        QTest::qWait(60);     // past the coalescing window: each one alone
        heard.clear();
        QElapsedTimer t;
        t.start();
        ws->sendTextMessage(QStringLiteral("QLC+FOCUS|nudge|0.1|0"));
        while (qAbs(s->liveOffset(a).pan - 0.1f * i) > 0.001f && t.elapsed() < 2000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
        applied << t.nsecsElapsed() / 1000;
        while (!heardAn(heard, QStringLiteral("FOCUS|state|")) && t.elapsed() < 2000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
        seen << t.nsecsElapsed() / 1000;
    }
    std::sort(applied.begin(), applied.end());
    std::sort(seen.begin(), seen.end());
    qInfo("focus remote on loopback: stick message -> light moved median %lld us (max %lld); "
          "-> state back on the page median %lld us (max %lld)",
          applied.at(5), applied.last(), seen.at(5), seen.last());
    QVERIFY2(applied.at(5) < 500000, "a nudge took half a second to land");

    // The page's own clock, echoed: its round trip readout.
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|ping|1234.5"));
    QTRY_VERIFY(heard.contains(QStringLiteral("FOCUS|pong|1234.5")));
    ws->sendTextMessage(QStringLiteral("QLC+FOCUS|ping|<b>"));
    QTest::qWait(100);
    QVERIFY(!heardAn(heard, QStringLiteral("FOCUS|pong|<")));
    dropPage(ws);
    s->stop();
}

void WebAccess_Test::theRunPageSaysADeletedCueIsHeld()
{
    /* The cue on stage deleted from its list: held until GO. The page says
       what the Run tab says -- not the cue before it as "on now" -- NEXT is
       the cue now in its place, and the GO is logged from no cue. */
    Chaser *list = runShow();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 4; ++i) timer->timerTick(); };
    WebAccessRun run(m_doc);
    auto state = [&]() { return QJsonDocument::fromJson(run.stateJson()).object(); };
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(state().value("now").toObject().value("name").toString(), QStringLiteral("Verse"));

    quint32 listId = 0xFFFFFFFF;
    st->productionOfChaser(list->id(), &listId);
    const ShowTree::CueList *l = st->cueList(listId);
    QVERIFY(l != nullptr && l->cues.count() == 3);
    QVERIFY(st->removeCue(l->cues.at(1).id));
    tick();
    QJsonObject now = state().value("now").toObject();
    QCOMPARE(now.value("name").toString(), QStringLiteral("A deleted cue — held until GO"));
    QVERIFY(!now.contains("num"));
    QCOMPARE(state().value("next").toObject().value("name").toString(), QStringLiteral("Chorus"));

    int from = -99;
    QObject counting;
    connect(sc, &ShowControl::cueTaken, &counting,
            [&from](ShowControl::Command, quint32, int fromStep) { from = fromStep; });
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(from, -1);
    QCOMPARE(state().value("now").toObject().value("name").toString(), QStringLiteral("Chorus"));
    list->stop(FunctionParent::master());
    tick();
}

void WebAccess_Test::theRunStateCarriesEveryNoteOfTheCue()
{
    runShow();
    ShowTreeController *st = m_doc->showTree();
    WebAccessRun run(m_doc);
    // Each cue of the list holds a note, a second entry and a ticked one.
    QList<quint32> ids;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            for (const ShowTree::Cue &c : l.cues)
                ids << c.id;
    for (quint32 id : ids)
    {
        QVERIFY(st->addNote(ShowTree::NoteKind::Cue, id, QStringLiteral("Call the spot")) != 0xFFFFFFFF);
        const quint32 done = st->addNote(ShowTree::NoteKind::Cue, id, QStringLiteral("Dim the house"));
        QVERIFY(st->setNoteDone(done, true));
    }
    const QJsonObject state = QJsonDocument::fromJson(run.stateJson()).object();
    QJsonObject cue = state.value("next").toObject();
    if (cue.isEmpty())
        cue = state.value("now").toObject();
    const QJsonArray notes = cue.value("notes").toArray();
    QCOMPARE(notes.count(), 2);
    QCOMPARE(notes.at(0).toObject().value("kind").toString(), QStringLiteral("Note"));
    QStringList texts;
    for (const QJsonValue &v : notes)
        texts << v.toObject().value("text").toString();
    QVERIFY(texts.contains(QStringLiteral("Call the spot")));
    QVERIFY(texts.contains(QStringLiteral("Dim the house")));
    bool anyDone = false;
    for (const QJsonValue &v : notes)
        anyDone = anyDone || v.toObject().value("done").toBool();
    QVERIFY(anyDone);
}

void WebAccess_Test::theRunStateCarriesShowStatusAndFocus()
{
    runShow();
    WebAccessRun run(m_doc);
    ShowStatus::instance()->setStatus(QStringLiteral("test.deckremote"), ShowStatus::Warning,
                                      QStringLiteral("Universe 2 has no output"),
                                      QStringLiteral("detail stays on the console"));
    QJsonObject st = QJsonDocument::fromJson(run.stateJson()).object();
    bool found = false;
    for (const QJsonValue &v : st.value("status").toArray())
        if (v.toObject().value("text").toString() == QLatin1String("Universe 2 has no output"))
            found = v.toObject().value("level").toString() == QLatin1String("warning");
    QVERIFY(found);
    QVERIFY(!run.stateJson().contains("detail stays"));
    // Marked Not a Problem in Show Review: no phone lists it.
    ShowStatus::instance()->setAcceptedTest([](const ShowStatus::Entry &e) {
        return e.key == QLatin1String("test.deckremote");
    });
    QVERIFY(!run.stateJson().contains("Universe 2 has no output"));
    ShowStatus::instance()->setAcceptedTest(ShowStatus::AcceptedTest());
    QVERIFY(run.stateJson().contains("Universe 2 has no output"));
    ShowStatus::instance()->clearStatus(QStringLiteral("test.deckremote"));
    QVERIFY(!st.value("focus").toBool());
    QVERIFY(st.contains("pad"));

    startFocusCalls(m_doc);
    st = QJsonDocument::fromJson(run.stateJson()).object();
    QVERIFY(st.value("focus").toBool());
    m_doc->programmer()->focusSession()->stop();
}

/*****************************************************************************
 * Blind and Solo from the remote (Q229), Teaching's instructor flags
 *****************************************************************************/

void WebAccess_Test::blindFromTheRemoteIsDesignsMute()
{
    runShow();
    InputOutputMap *io = m_doc->inputOutputMap();
    QCOMPARE(m_doc->mode(), Doc::Design);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(!stateObject(heard).value(QStringLiteral("blind")).toBool());

    // The show's switch first, as GO.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|toggle"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|blind|refused")));
    QVERIFY(!io->outputInhibited());
    m_doc->operateSettings()->setRemoteGo(true);

    // Design: the console's Blind -- the rig muted -- and the page is told.
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|toggle"));
    QTRY_VERIFY(io->outputInhibited());
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|blind|ok")));
    QTRY_VERIFY(stateObject(heard).value(QStringLiteral("blind")).toBool());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|off"));
    QTRY_VERIFY(!io->outputInhibited());
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|on"));
    QTRY_VERIFY(io->outputInhibited());
    // Blind set at the console shows on the page too.
    io->setOutputInhibited(false);
    QTRY_VERIFY(!stateObject(heard).value(QStringLiteral("blind")).toBool());

    // Operate: the console's Blind is its screens' view, never a mute.
    m_doc->setMode(Doc::Operate);
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|on"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|blind|operate")));
    QVERIFY(!io->outputInhibited());
    m_doc->setMode(Doc::Design);

    // The PIN, as for GO; a word it doesn't know: nothing.
    m_doc->operateSettings()->setPin(QStringLiteral("2468"));
    heard.clear();
    ws->sendTextMessage(QStringLiteral("QLC+RUN|blind|on"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|blind|needpin")));
    QVERIFY(!io->outputInhibited());
    WebAccessRun run(m_doc);
    QCOMPARE(run.blind(QStringLiteral("sideways"), true), WebAccessRun::Unknown);
    QCOMPARE(run.blind(QStringLiteral("on"), true), WebAccessRun::Done);
    QVERIFY(io->outputInhibited());
    io->setOutputInhibited(false);
    dropPage(ws);
}

/* The remote pad's emergency stop stops everything even in a show with no
   main cue list (one run from hits and buttons): it needs no list. */
void WebAccess_Test::theRemoteEmergencyStopNeedsNoCueList()
{
    m_doc->operateSettings()->setRemoteGo(true);
    QVERIFY(m_doc->showControl()->cueList(QString()) == nullptr);
    WebAccessRun run(m_doc);
    QCOMPARE(run.command(QStringLiteral("alloff"), true, QString(), QString()), WebAccessRun::Done);
    // GO in the same show still has nothing to play.
    QCOMPARE(run.command(QStringLiteral("go"), true, QString(), QString()), WebAccessRun::NothingToDo);
    m_doc->outputRuleKeeper()->noteGo();
    m_doc->operateSettings()->setRemoteGo(false);
}

/* Board Q256 (answered): the page's emergency stop needs only the PIN,
   when the show has one -- never GO from the phone. Every other command
   still needs both. The page is told the same rule the server checks. */
/* Board Q256 and Q323: the page's emergency stop never needs remote GO,
   and neither it nor a list's STOP needs the show's PIN -- a locked phone
   or Companion can always stop the show. Everything else keeps the PIN. */
void WebAccess_Test::theRemoteStopsNeedNoPin()
{
    WebAccessRun run(m_doc);
    auto tidy = qScopeGuard([&]() {
        m_doc->operateSettings()->setPin(QString());
        m_doc->operateSettings()->setRemoteGo(false);
        m_doc->outputRuleKeeper()->noteGo();
    });
    const QJsonObject state = QJsonDocument::fromJson(run.stateJson()).object();
    QCOMPARE(state.value(QStringLiteral("stopNeedsRemote")).toBool(true), false);
    QCOMPARE(state.value(QStringLiteral("stopNeedsPin")).toBool(true), false);
    QCOMPARE(state.value(QStringLiteral("listStopNeedsPin")).toBool(true), false);
    QVERIFY(ShowControl::webNeedsPin(ShowControl::Go));
    QVERIFY(ShowControl::webNeedsPin(ShowControl::Back));
    QVERIFY(!ShowControl::webNeedsPin(ShowControl::Stop));
    QVERIFY(!ShowControl::webNeedsPin(ShowControl::AllOff));

    auto stop = [&](bool pinGiven) {
        m_doc->outputRuleKeeper()->noteGo();      // the last stop's mark gone, to see the next one
        return run.command(QStringLiteral("alloff"), pinGiven, QString(), QString());
    };
    // A PIN set: remote GO on/off x the PIN given/missing -- every one stops.
    m_doc->operateSettings()->setPin(QStringLiteral("2468"));
    struct Case { bool remote; bool pinGiven; };
    const Case cases[] = { { true, true }, { true, false }, { false, true }, { false, false } };
    for (const Case &c : cases)
    {
        m_doc->operateSettings()->setRemoteGo(c.remote);
        const WebAccessRun::Result got = stop(c.pinGiven);
        QVERIFY2(got == WebAccessRun::Done,
                 qPrintable(QString("alloff, remote GO %1, PIN %2: answer %3, wanted Done")
                                .arg(c.remote ? "on" : "off", c.pinGiven ? "given" : "missing")
                                .arg(int(got))));
        QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    }
    // No PIN set, remote GO off: the stop goes through.
    m_doc->operateSettings()->setPin(QString());
    m_doc->operateSettings()->setRemoteGo(false);
    QCOMPARE(stop(false), WebAccessRun::Done);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    // GO is still refused with remote GO off, PIN or not.
    QCOMPARE(run.command(QStringLiteral("go"), true, QString(), QString()), WebAccessRun::Refused);
    m_doc->operateSettings()->setPin(QStringLiteral("2468"));
    QCOMPARE(run.command(QStringLiteral("go"), true, QString(), QString()), WebAccessRun::Refused);
    m_doc->operateSettings()->setRemoteGo(true);
    QCOMPARE(run.command(QStringLiteral("go"), false, QString(), QString()), WebAccessRun::NeedPin);
    QCOMPARE(run.blackout(QStringLiteral("toggle"), false), WebAccessRun::NeedPin);
}

/* Q323 with a list playing: the PIN locked (not given), the phone's or
   Companion's STOP stops the list; GO and Back still ask for the PIN. */
void WebAccess_Test::aLockedPageStopsThePlayingList()
{
    Chaser *list = runShow();
    QVERIFY(list != nullptr);
    WebAccessRun run(m_doc);
    auto tidy = qScopeGuard([&]() {
        m_doc->operateSettings()->setPin(QString());
        m_doc->operateSettings()->setRemoteGo(false);
        list->stop(FunctionParent::master());
        m_doc->masterTimer()->timerTick();
    });
    m_doc->operateSettings()->setRemoteGo(true);
    QCOMPARE(run.command(QStringLiteral("go"), true, QString(), QString()), WebAccessRun::Done);
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), list->isRunning()));

    m_doc->operateSettings()->setPin(QStringLiteral("2468"));
    QCOMPARE(run.command(QStringLiteral("go"), false, QString(), QString()), WebAccessRun::NeedPin);
    QCOMPARE(run.command(QStringLiteral("back"), false, QString(), QString()), WebAccessRun::NeedPin);
    // Past the double-GO guard's window (the GO above opened it on this list).
    m_doc->showControl()->setGoGuardMs(0);
    QCOMPARE(run.command(QStringLiteral("stop"), false, QString(), QString()), WebAccessRun::Done);
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), !list->isRunning()));
}

void WebAccess_Test::soloFromTheRemotePlaysOneLayerOfThePreview()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    ShowTreeController *st = m_doc->showTree();
    Fixture *a = dimmer(m_doc, QStringLiteral("SoloA"));
    Fixture *b = dimmer(m_doc, QStringLiteral("SoloB"));
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 cueId = st->cueOfStep(st->productions().first().lists.first().id, 0, -1);
    QVERIFY(cueId != ShowTree::invalidId());
    auto layer = [&](Fixture *fx, const QString &name) {
        ShowTree::Target t;
        t.fixtures = { fx->id() };
        const quint32 id = st->addLayer(cueId, t, name);
        st->setLayerLook(cueId, id, st->lookForPalette(full->id()));
        return id;
    };
    const quint32 towers = layer(a, QStringLiteral("Towers"));
    const quint32 usts = layer(b, QStringLiteral("USTs"));

    WebAccessRun run(m_doc);
    // Nothing in the preview: nothing to solo, and the state offers none.
    QCOMPARE(run.solo(QStringLiteral("toggle"), true), WebAccessRun::NothingToDo);
    QVERIFY(!QJsonDocument::fromJson(run.stateJson()).object().contains(QStringLiteral("preview")));

    // The cue in the preview: its layers, by name, none soloed.
    st->pickCue(cueId);
    QJsonObject pv = QJsonDocument::fromJson(run.stateJson()).object().value(QStringLiteral("preview")).toObject();
    const QJsonArray layers = pv.value(QStringLiteral("layers")).toArray();
    QCOMPARE(layers.count(), 2);
    QCOMPARE(layers.at(0).toObject().value(QStringLiteral("name")).toString(), QStringLiteral("Towers"));
    QCOMPARE(pv.value(QStringLiteral("solo")).toInt(), -1);
    QCOMPARE(pv.value(QStringLiteral("name")).toString(), QStringLiteral("Open"));

    // Toggle: the first layer, by the Show Tree's own Solo; next / prev walk.
    QCOMPARE(run.solo(QStringLiteral("toggle"), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), towers);
    QCOMPARE(run.solo(QStringLiteral("next"), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), usts);
    QCOMPARE(run.solo(QStringLiteral("next"), true), WebAccessRun::Done);     // wraps
    QCOMPARE(st->previewSoloLayer(), towers);
    QCOMPARE(run.solo(QStringLiteral("prev"), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), usts);
    pv = QJsonDocument::fromJson(run.stateJson()).object().value(QStringLiteral("preview")).toObject();
    QCOMPARE(quint32(pv.value(QStringLiteral("solo")).toInt()), usts);
    QCOMPARE(run.solo(QStringLiteral("toggle"), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    // By id; a layer not of this cue is nothing.
    QCOMPARE(run.solo(QString::number(towers), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), towers);
    QCOMPARE(run.solo(QStringLiteral("99999"), true), WebAccessRun::NothingToDo);
    QCOMPARE(run.solo(QStringLiteral("off"), true), WebAccessRun::Done);
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    QCOMPARE(run.solo(QStringLiteral("loud"), true), WebAccessRun::Unknown);

    // Over the socket, under the same rules as GO; Operate: refused, as the tree's.
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    ws->sendTextMessage(QStringLiteral("QLC+RUN|solo|next"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|solo|ok")));
    QCOMPARE(st->previewSoloLayer(), towers);
    m_doc->operateSettings()->setRemoteGo(false);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|solo|next"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|solo|refused")));
    QCOMPARE(st->previewSoloLayer(), towers);
    m_doc->operateSettings()->setRemoteGo(true);
    st->setPreviewSolo(ShowTree::invalidId(), ShowTree::invalidId());
    m_doc->setMode(Doc::Operate);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|solo|toggle"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|ack|solo|operate")));
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    QVERIFY(run.soloLayers().isEmpty());
    m_doc->setMode(Doc::Design);
    dropPage(ws);
    st->stopPreview();
}

void WebAccess_Test::teachingFlagsHoldTheRemotesGoAsTheConsoles()
{
    /* Teaching's instructor flags act where every GO goes through
       (ShowControl::sendOut()): a GO from the remote is held exactly as the
       console's own, Blind from the remote included, and the page is told
       what and why. */
    Chaser *list = runShow();
    // Five GOs below, each to a cue of its own: GO on the last one is held.
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->productions().first().lists.first().id;
    st->addCue(listId, 2, QStringLiteral("Bridge"));
    st->addCue(listId, 3, QStringLiteral("Bows"));
    QCOMPARE(list->stepsCount(), 5);
    m_doc->operateSettings()->setRemoteGo(true);
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::OutMessage> out;
    sc->setOutSender([&out](const ShowControl::OutMessage &m) { out << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = QStringLiteral("127.0.0.1");
    sc->setOutSettings(o);
    TeachingSettings *t = m_doc->teachingSettings();
    WebAccessRun run(m_doc);
    auto state = [&]() { return QJsonDocument::fromJson(run.stateJson()).object(); };
    auto go = [&]() {
        for (int i = 0; i < 3; ++i)
            m_doc->masterTimer()->timerTick();
        return run.command(QStringLiteral("go"), true);
    };

    // Not a Teaching show: a remote GO sends, and nothing is said of holding.
    QCOMPARE(go(), WebAccessRun::Done);
    QCOMPARE(out.count(), 1);
    QVERIFY(!state().contains(QStringLiteral("held")));

    // Teaching, the defaults: output and show control held; the GO plays, its
    // trigger does not go out, and the page says which cue.
    t->setEnabled(true);
    QVERIFY(m_doc->inputOutputMap()->teachingHold());
    QJsonObject held = state().value(QStringLiteral("held")).toObject();
    QVERIFY(held.value(QStringLiteral("output")).toBool());
    QCOMPARE(held.value(QStringLiteral("showControl")).toString(), QStringLiteral("Teaching"));
    QCOMPARE(go(), WebAccessRun::Done);
    QCOMPARE(out.count(), 1);
    QVERIFY(list->isRunning());
    held = state().value(QStringLiteral("held")).toObject();
    QVERIFY2(held.value(QStringLiteral("last")).toString().contains(QStringLiteral("not sent")),
             qPrintable(held.value(QStringLiteral("last")).toString()));

    // The instructor lets show control through: the remote's next GO sends.
    t->setAllowShowControl(true);
    QCOMPARE(state().value(QStringLiteral("held")).toObject().value(QStringLiteral("last")).toString(), QString());
    QCOMPARE(go(), WebAccessRun::Done);
    QCOMPARE(out.count(), 2);

    // ... and holds it in Blind: Blind from the remote, then a remote GO -- held.
    t->setHoldShowControlInBlind(true);
    QCOMPARE(run.blind(QStringLiteral("on"), true), WebAccessRun::Done);
    QCOMPARE(state().value(QStringLiteral("held")).toObject().value(QStringLiteral("showControl")).toString(),
             QStringLiteral("Blind (Teaching)"));
    QCOMPARE(go(), WebAccessRun::Done);
    QCOMPARE(out.count(), 2);
    QCOMPARE(run.blind(QStringLiteral("off"), true), WebAccessRun::Done);
    QCOMPARE(go(), WebAccessRun::Done);
    QCOMPARE(out.count(), 3);

    // Nothing of Teaching locks Blind or Solo on the console, so nothing does
    // on the remote: both answer as in any show.
    QCOMPARE(run.blind(QStringLiteral("toggle"), true), WebAccessRun::Done);
    QCOMPARE(run.blind(QStringLiteral("toggle"), true), WebAccessRun::Done);
    QCOMPARE(run.solo(QStringLiteral("off"), true), WebAccessRun::Done);

    t->setEnabled(false);
    QVERIFY(!state().contains(QStringLiteral("held")));
    sc->setOutSender(nullptr);
    list->stop(FunctionParent::master());
}

void WebAccess_Test::theRemoteCannotChangeWhatTeachingHolds()
{
    runShow();
    m_doc->operateSettings()->setRemoteGo(true);
    TeachingSettings *t = m_doc->teachingSettings();
    t->setEnabled(true);
    startWeb(false);
    QStringList heard;
    QWebSocket *ws = runPage(&heard);
    ws->sendTextMessage(QStringLiteral("QLC+RUN|hello"));
    QTRY_VERIFY(heardAn(heard, QStringLiteral("RUN|state|")));
    QVERIFY(stateObject(heard).value(QStringLiteral("teaching")).toBool());
    // No word of the page's turns a flag: they are the instructor's, behind the PIN.
    for (const char *w : { "QLC+RUN|teaching|off", "QLC+RUN|allowOutput|1", "QLC+RUN|showControl|allow",
                           "QLC+FOCUS|teaching|off", "QLC+RUN|held|off" })
        ws->sendTextMessage(QLatin1String(w));
    QTest::qWait(200);
    QVERIFY(t->enabled());
    QVERIFY(!t->allowOutput());
    QVERIFY(!t->allowShowControl());
    QVERIFY(m_doc->inputOutputMap()->teachingHold());
    t->setEnabled(false);
    dropPage(ws);
}
