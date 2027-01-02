/*
  Q Light Controller Plus
  olanodecheck_test.cpp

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

#include <QJsonDocument>
#include <QJsonArray>
#include <QTcpServer>
#include <QTcpSocket>
#include <QLineEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QTimer>
#include <QFile>
#include <QDir>
#include <QtTest>

#include "olanodecheck_test.h"
#include "connectioneditor.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "outputpatch.h"
#include "universe.h"
#include "olanodecheck.h"
#include "qlcioplugin.h"
#include "showstatus.h"
#include "doc.h"

namespace
{
/* olad on this computer for the tests (no network in the gate): it answers
   GETs of the paths it holds with what a real olad 0.10.9 said
   (olad-0.10.9.json), "Universe doesn't exist" (500) for a universe it does
   not have, as olad does, and keeps every request line. */
class FakeOlad : public QTcpServer
{
public:
    QHash<QString, QByteArray> answers;     ///< "/json/server_stats" -> body
    QStringList requests;                   ///< "GET /json/server_stats"
    /** Answer as some other web server on that port would (not OLA). */
    bool notOla = false;
    /** Each answer takes this long, as on a busy Raspberry Pi. */
    int delayMs = 0;

    FakeOlad()
    {
        connect(this, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s]() {
                    if (delayMs > 0)
                        QTimer::singleShot(delayMs, s, [this, s]() { serve(s); });
                    else
                        serve(s);
                });
        });
    }

    /** Hold what the real one said: every endpoint, each universe_info. */
    void seed(const QJsonObject &capture)
    {
        answers.clear();
        answers.insert("/json/server_stats",
                       QJsonDocument(capture.value("server_stats").toObject()).toJson());
        answers.insert("/json/universe_plugin_list",
                       QJsonDocument(capture.value("universe_plugin_list").toObject()).toJson());
        const QJsonObject infos = capture.value("universe_info").toObject();
        for (auto it = infos.begin(); it != infos.end(); ++it)
            answers.insert("/json/universe_info?id=" + it.key(),
                           QJsonDocument(it.value().toObject()).toJson());
    }

private:
    void serve(QTcpSocket *s)
    {
        const QByteArray req = s->readAll();
        const QList<QByteArray> line = req.left(req.indexOf("\r\n")).split(' ');
        const QString method = line.value(0), path = QString::fromLatin1(line.value(1));
        requests << method + " " + path;
        QByteArray status = "200 OK", type = "application/json", body;
        if (notOla)
        {
            status = "404 Not Found";
            type = "text/html";
            body = "<html><body>Not found</body></html>";
        }
        else if (answers.contains(path))
            body = answers.value(path);
        else
        {
            status = "500 Internal Server Error";
            type = "text/html";
            body = "<b>500 Server Error</b><p>Universe doesn't exist</p>";
        }
        s->write("HTTP/1.1 " + status + "\r\nContent-Type: " + type + "\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        s->flush();
        s->disconnectFromHost();
    }
};

QJsonObject capture()
{
    QFile f(QStringLiteral(OLAD_ANSWERS));
    if (f.open(QIODevice::ReadOnly) == false)
        return QJsonObject();
    return QJsonDocument::fromJson(f.readAll()).object();
}

OlaNodeCheck::Node realNode(const QJsonObject &cap)
{
    QList<QJsonObject> unis;
    const QJsonObject infos = cap.value("universe_info").toObject();
    for (auto it = infos.begin(); it != infos.end(); ++it)
        unis << it.value().toObject();
    return OlaNodeCheck::parseNode("172.18.2.218", cap.value("server_stats").toObject(),
                                   cap.value("universe_plugin_list").toObject(), unis);
}

OlaNodeCheck::Target target(OlaNodeCheck::Protocol p, quint32 address)
{
    OlaNodeCheck::Target t;
    t.protocol = p;
    t.address = address;
    t.ip = "172.18.2.218";
    return t;
}

ShowStatus::Entry footer(const QString &key)
{
    foreach (const ShowStatus::Entry &e, ShowStatus::instance()->allEntries())
        if (e.key == key)
            return e;
    return ShowStatus::Entry();
}

/* An Art-Net line that is not this computer's loopback: on that one,
   127.0.0.1 is the line's own broadcast address, and the plugin takes a
   target there as "broadcast" (it drops the outputIP). -1: none here. */
int artNetLine(Doc *doc)
{
    QLCIOPlugin *p = doc->ioPluginCache()->plugin("ArtNet");
    const QStringList lines = p != nullptr ? p->outputs() : QStringList();
    for (int i = 0; i < lines.size(); i++)
        if (lines.at(i).startsWith("127.") == false)
            return i;
    return -1;
}

bool loadPlugins(Doc *doc)
{
    doc->ioPluginCache()->load(QDir(TEST_PLUGINS_DIR, "*artnet*"));
    doc->ioPluginCache()->load(QDir(TEST_PLUGINS_DIR, "*e131*"));
    return doc->ioPluginCache()->plugin("ArtNet") != nullptr
           && doc->ioPluginCache()->plugin("E1.31") != nullptr;
}
}

void OlaNodeCheck_Test::init()
{
    m_doc = new Doc(this);
}

void OlaNodeCheck_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
    ShowStatus::instance()->clearStatus("ola.config");
}

void OlaNodeCheck_Test::inputPortsReadAsWhatTheyListenFor_data()
{
    QTest::addColumn<QString>("description");
    QTest::addColumn<bool>("listens");
    QTest::addColumn<int>("protocol");
    QTest::addColumn<uint>("address");

    QTest::newRow("Art-Net 0:0:2") << "ArtNet Universe 0:0:2" << true << int(OlaNodeCheck::ArtNet) << 2u;
    QTest::newRow("Art-Net 1:2:12") << "ArtNet Universe 1:2:12" << true << int(OlaNodeCheck::ArtNet) << 300u;
    QTest::newRow("Art-Net 127:15:15") << "ArtNet Universe 127:15:15" << true << int(OlaNodeCheck::ArtNet) << 32767u;
    QTest::newRow("sACN 5") << "E1.31 Universe 5" << true << int(OlaNodeCheck::Sacn) << 5u;
    QTest::newRow("sACN 63999") << "E1.31 Universe 63999" << true << int(OlaNodeCheck::Sacn) << 63999u;
    QTest::newRow("a net out of range") << "ArtNet Universe 128:0:0" << false << 0 << 0u;
    QTest::newRow("a widget") << "Dummy Port" << false << 0 << 0u;
    QTest::newRow("ESP Net") << "EspNet universe 7" << false << 0 << 0u;
    QTest::newRow("not patched yet") << "" << false << 0 << 0u;
}

void OlaNodeCheck_Test::inputPortsReadAsWhatTheyListenFor()
{
    QFETCH(QString, description);
    QFETCH(bool, listens);
    QFETCH(int, protocol);
    QFETCH(uint, address);
    OlaNodeCheck::Protocol p = OlaNodeCheck::Sacn;
    quint32 a = 99999;
    QCOMPARE(OlaNodeCheck::parseListen(description, &p, &a), listens);
    if (listens)
    {
        QCOMPARE(int(p), protocol);
        QCOMPARE(uint(a), address);
    }
}

void OlaNodeCheck_Test::aTargetIsCheckedAgainstARealOladsPatch()
{
    const QJsonObject cap = capture();
    QVERIFY2(cap.isEmpty() == false, OLAD_ANSWERS " did not load");
    const OlaNodeCheck::Node node = realNode(cap);
    QCOMPARE(node.version, QString("0.10.9"));
    QCOMPARE(node.universes.size(), 5);
    QCOMPARE(node.universes.first().name, QString("Stage L"));

    // Art-Net 0:0:2 into universe 2, out on the Dummy port: fine.
    OlaNodeCheck::Finding f = OlaNodeCheck::evaluate(target(OlaNodeCheck::ArtNet, 2), node);
    QVERIFY2(f.problems.isEmpty(), qPrintable(f.problems.join("; ")));
    QVERIFY2(f.ok.contains("OLA universe 2") && f.ok.contains("Dummy Port")
             && f.ok.contains("Art-Net 0:0:2"), qPrintable(f.ok));
    QVERIFY(f.notes.isEmpty());

    // sACN 1 into "Stage L", out again as Art-Net 0:0:1 (OLA as a bridge): fine.
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::Sacn, 1), node);
    QVERIFY2(f.problems.isEmpty(), qPrintable(f.problems.join("; ")));
    QVERIFY2(f.ok.contains("\"Stage L\"") && f.ok.contains("ArtNet Universe 0:0:1"), qPrintable(f.ok));

    // Art-Net 0:0:3 and sACN 5 are taken but go nowhere.
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::ArtNet, 3), node);
    QCOMPARE(f.problems.size(), 1);
    QVERIFY2(f.problems.first().contains("OLA universe 3") && f.problems.first().contains("no output"),
             qPrintable(f.problems.first()));
    QVERIFY(f.ok.isEmpty());
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::Sacn, 5), node);
    QCOMPARE(f.problems.size(), 1);
    QVERIFY2(f.problems.first().contains("no output"), qPrintable(f.problems.first()));

    // Nothing listens: what it does listen for, so an off-by-one is plain.
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::ArtNet, 5), node);
    QCOMPARE(f.problems.size(), 1);
    QCOMPARE(f.problems.first(), QString("nothing on OLA at 172.18.2.218 listens for Art-Net 0:0:5 "
                                         "(it listens for Art-Net 0:0:2, 0:0:3)"));
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::Sacn, 9), node);
    QCOMPARE(f.problems.size(), 1);
    QVERIFY2(f.problems.first().contains("sACN universe 9") && f.problems.first().contains("1, 5"),
             qPrintable(f.problems.first()));

    // Its Art-Net plugin turned off: said, not the ports it has.
    OlaNodeCheck::Node off = node;
    off.plugins["ArtNet"] = false;
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::ArtNet, 5), off);
    QVERIFY2(f.problems.value(0).contains("its ArtNet plugin is off"), qPrintable(f.problems.value(0)));

    // No sACN input at all.
    OlaNodeCheck::Node bare = node;
    bare.universes.clear();
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::Sacn, 1), bare);
    QVERIFY2(f.problems.value(0).contains("it has no sACN input patched"), qPrintable(f.problems.value(0)));

    // Another source into the same OLA universe: fine, and noted.
    OlaNodeCheck::Node merged = node;
    OlaNodeCheck::Port other;
    other.description = "E1.31 Universe 2";
    merged.universes[1].inputs << other;
    f = OlaNodeCheck::evaluate(target(OlaNodeCheck::ArtNet, 2), merged);
    QVERIFY(f.problems.isEmpty());
    QCOMPARE(f.notes.size(), 1);
    QVERIFY2(f.notes.first().contains("E1.31 Universe 2") && f.notes.first().contains("LTP"),
             qPrintable(f.notes.first()));
}

void OlaNodeCheck_Test::onlyUnicastOutputsAreChecked()
{
    QVERIFY2(loadPlugins(m_doc), "the Art-Net and E1.31 plugins did not load");
    InputOutputMap *io = m_doc->inputOutputMap();
    while (io->universesCount() < 4)
        io->addUniverse();

    QVERIFY(io->setOutputPatch(0, "ArtNet", "", 0, false, 0,
                               { { "outputIP", "172.18.2.218" }, { "outputUni", 2 } }));
    QVERIFY(io->setOutputPatch(1, "ArtNet", "", 0));                       // broadcast
    QVERIFY(io->setOutputPatch(2, "E1.31", "", 0));                        // multicast
    QVERIFY(io->setOutputPatch(3, "E1.31", "", 0, false, 0,
                               { { "multicast", 0 }, { "ucastIP", "172.18.2.218" }, { "universe", 9 } }));

    const QList<OlaNodeCheck::Target> t = OlaNodeCheck::targets(m_doc);
    QCOMPARE(t.size(), 2);
    QCOMPARE(t.at(0).universe, quint32(0));
    QCOMPARE(int(t.at(0).protocol), int(OlaNodeCheck::ArtNet));
    QCOMPARE(t.at(0).ip, QString("172.18.2.218"));
    QCOMPARE(t.at(0).address, quint32(2));
    QCOMPARE(t.at(1).universe, quint32(3));
    QCOMPARE(int(t.at(1).protocol), int(OlaNodeCheck::Sacn));
    QCOMPARE(t.at(1).address, quint32(9));

    // A unicast Art-Net with no universe set sends the universe's own number.
    io->outputPatch(0)->setPluginParameters({}, { "outputUni" });
    QCOMPARE(OlaNodeCheck::targets(m_doc).value(0).address, quint32(0));
}

void OlaNodeCheck_Test::aNodeIsReadAndWhatIsWrongIsInTheFooter()
{
    QVERIFY2(loadPlugins(m_doc), "the Art-Net and E1.31 plugins did not load");
    FakeOlad olad;
    olad.seed(capture());
    QVERIFY(olad.listen(QHostAddress::LocalHost));

    const int line = artNetLine(m_doc);
    if (line < 0)
        QSKIP("no Art-Net line here but the loopback");
    InputOutputMap *io = m_doc->inputOutputMap();
    while (io->universesCount() < 3)
        io->addUniverse();
    io->universe(0)->setName("Stage");
    io->universe(1)->setName("FOH");
    // Taken and out; taken but going nowhere.
    QVERIFY(io->setOutputPatch(0, "ArtNet", "", line, false, 0,
                               { { "outputIP", "127.0.0.1" }, { "outputUni", 2 } }));
    QVERIFY(io->setOutputPatch(1, "ArtNet", "", line, false, 0,
                               { { "outputIP", "127.0.0.1" }, { "outputUni", 3 } }));
    QCOMPARE(OlaNodeCheck::targets(m_doc).size(), 2);

    OlaNodeCheck check(m_doc);
    QCOMPARE(OlaNodeCheck::instance(), &check);
    check.setWebPort(olad.serverPort());
    QSignalSpy changed(&check, &OlaNodeCheck::changed);
    check.checkNow();
    QTRY_VERIFY(check.node("127.0.0.1"));
    QTRY_COMPARE(check.findings().size(), 1);
    QCOMPARE(check.findings().first().target.universe, quint32(1));
    QCOMPARE(check.findingsFor(0).size(), 1);
    QVERIFY(check.findingsFor(0).first().problems.isEmpty());
    QVERIFY(changed.count() >= 1);
    // Read, never written: GETs only.
    foreach (const QString &r, olad.requests)
        QVERIFY2(r.startsWith("GET "), qPrintable(r));
    QVERIFY(olad.requests.contains("GET /json/universe_info?id=3"));

    ShowStatus::Entry e = footer("ola.config");
    QCOMPARE(e.severity, ShowStatus::Warning);
    QCOMPARE(e.items.size(), 1);
    QVERIFY2(e.items.first().startsWith("FOH — ") && e.items.first().contains("no output"),
             qPrintable(e.items.first()));
    QCOMPARE(e.itemData.value(0).toString(), QString("127.0.0.1"));

    // The same patch read again changes nothing on screen.
    const int before = changed.count();
    const int asked = olad.requests.size();
    check.checkNow();
    QTRY_VERIFY(olad.requests.size() >= asked + 7);    // stats, list, five universes
    QTest::qWait(50);
    QCOMPARE(changed.count(), before);

    // Patched on the node (an output on universe 3): cleared.
    QJsonObject cap = capture();
    QJsonObject infos = cap.value("universe_info").toObject();
    QJsonObject three = infos.value("3").toObject();
    three["output_ports"] = QJsonArray{ QJsonObject{ { "description", "" }, { "device", "Enttec USB Pro" },
                                                     { "id", "5-O-0" }, { "is_output", true } } };
    infos["3"] = three;
    cap["universe_info"] = infos;
    olad.seed(cap);
    check.checkNow();
    QTRY_VERIFY(check.findings().isEmpty());
    QVERIFY(footer("ola.config").key.isEmpty());
    QVERIFY2(check.findingsFor(1).value(0).ok.contains("Enttec USB Pro"),
             qPrintable(check.findingsFor(1).value(0).ok));

    // Something else on that port: not an OLA node, nothing said.
    olad.seed(capture());
    olad.notOla = true;
    check.checkNow();
    QTRY_VERIFY(check.isNotOla("127.0.0.1"));
    QVERIFY(check.node("127.0.0.1") == false);
    QVERIFY(check.findingsFor(0).isEmpty() && check.findingsFor(1).isEmpty());
    QVERIFY(footer("ola.config").key.isEmpty());
}

void OlaNodeCheck_Test::aNodeIsAskedOnlySoMuch()
{
    FakeOlad olad;
    olad.seed(capture());
    QVERIFY(olad.listen(QHostAddress::LocalHost));
    OlaNodeCheck check(m_doc);
    check.setWebPort(olad.serverPort());

    QJsonObject list = capture().value("universe_plugin_list").toObject();
    QJsonArray unis;
    for (int i = 1; i <= 3000; ++i)
    {
        unis << QJsonObject{ { "id", i }, { "name", "u" } };
        olad.answers.insert(QStringLiteral("/json/universe_info?id=%1").arg(i),
                            QJsonDocument(QJsonObject{ { "id", i }, { "name", "u" } }).toJson());
    }
    list["universes"] = unis;
    olad.answers["/json/universe_plugin_list"] = QJsonDocument(list).toJson();
    QCOMPARE(check.m_mostUniverses, 512);
    check.m_mostUniverses = 50;         // the same, sooner
    check.probe("127.0.0.1");
    QTRY_VERIFY_WITH_TIMEOUT(check.node("127.0.0.1"), 20000);
    QCOMPARE(olad.requests.filter("universe_info").size(), 50);

    // Far too long for a node's answer: given up, so it is not one.
    FakeOlad other;
    QJsonObject stats = capture().value("server_stats").toObject();
    stats["more"] = QString(3 * 1024 * 1024, QLatin1Char('x'));
    other.seed(capture());
    other.answers["/json/server_stats"] = QJsonDocument(stats).toJson();
    QVERIFY(other.listen(QHostAddress::LocalHost));
    OlaNodeCheck again(m_doc);
    again.setWebPort(other.serverPort());
    again.probe("127.0.0.1");
    QTRY_VERIFY(again.isNotOla("127.0.0.1"));
}

void OlaNodeCheck_Test::aSlowNodeWithManyUniversesIsRead()
{
    FakeOlad olad;
    olad.seed(capture());
    QVERIFY(olad.listen(QHostAddress::LocalHost));
    OlaNodeCheck check(m_doc);
    check.setWebPort(olad.serverPort());

    QJsonObject list = capture().value("universe_plugin_list").toObject();
    QJsonArray unis;
    for (int i = 1; i <= 120; ++i)
    {
        unis << QJsonObject{ { "id", i }, { "name", "u" } };
        olad.answers.insert(QStringLiteral("/json/universe_info?id=%1").arg(i),
                            QJsonDocument(QJsonObject{ { "id", i }, { "name", "u" } }).toJson());
    }
    list["universes"] = unis;
    olad.answers["/json/universe_plugin_list"] = QJsonDocument(list).toJson();
    // All of them take over 4 s, each one a fifth: none is late.
    olad.delayMs = 200;
    check.probe("127.0.0.1");
    QTRY_VERIFY_WITH_TIMEOUT(check.node("127.0.0.1") || check.isNotOla("127.0.0.1"), 60000);
    QVERIFY(check.node("127.0.0.1"));
    QCOMPARE(olad.requests.filter("universe_info").size(), 120);
}

void OlaNodeCheck_Test::theConnectionSettingsSayItAsItIsTyped()
{
    QVERIFY2(loadPlugins(m_doc), "the Art-Net and E1.31 plugins did not load");
    FakeOlad olad;
    olad.seed(capture());
    QVERIFY(olad.listen(QHostAddress::LocalHost));
    OlaNodeCheck check(m_doc);
    check.setWebPort(olad.serverPort());

    const int line = artNetLine(m_doc);
    if (line < 0)
        QSKIP("no Art-Net line here but the loopback");
    InputOutputMap *io = m_doc->inputOutputMap();
    while (io->universesCount() < 2)
        io->addUniverse();
    QVERIFY(io->setOutputPatch(0, "ArtNet", "", line, false, 0,
                               { { "outputIP", "127.0.0.1" }, { "outputUni", 2 } }));
    QVERIFY(io->setOutputPatch(1, "E1.31", "", 0, false, 0,
                               { { "multicast", 0 }, { "ucastIP", "127.0.0.1" }, { "universe", 1 } }));

    {
        ConnectionEditor ed(m_doc, 0);
        QLabel *ola = ed.findChild<QLabel *>("connTargetOla");
        QLineEdit *port = ed.findChild<QLineEdit *>("connTargetPort");
        QVERIFY(ola != nullptr && port != nullptr);
        // Asked as it opens; said once the node answers.
        QTRY_VERIFY2(ola->text().contains("Dummy Port"), qPrintable(ola->text()));
        QVERIFY(ola->isVisibleTo(&ed));
        QVERIFY(ola->text().startsWith("OLA universe 2"));

        // Another universe typed: said at once, from what the node said.
        port->setText("0:0:5");
        QVERIFY2(ola->text().contains("listens for Art-Net 0:0:2, 0:0:3"), qPrintable(ola->text()));
        QVERIFY(ola->text().startsWith(QString::fromUtf8("⚠ Nothing on OLA")));
        port->setText("3");
        QVERIFY2(ola->text().contains("no output"), qPrintable(ola->text()));

        // An address that is not an OLA node: nothing.
        QLineEdit *ip = ed.findChild<QLineEdit *>("connTargetIP");
        QVERIFY(ip != nullptr);
        ip->setText("127.0.0.9");
        QVERIFY(ola->isVisibleTo(&ed) == false);
    }
    {
        ConnectionEditor ed(m_doc, 1);
        QLabel *ola = ed.findChild<QLabel *>("connSacnOla");
        QSpinBox *uni = ed.findChild<QSpinBox *>("connSacnUniverse");
        QCheckBox *multicast = ed.findChild<QCheckBox *>("connSacnMulticast");
        QVERIFY(ola != nullptr && uni != nullptr && multicast != nullptr);
        QTRY_VERIFY2(ola->text().contains("\"Stage L\""), qPrintable(ola->text()));
        uni->setValue(5);
        QVERIFY2(ola->text().contains("no output"), qPrintable(ola->text()));
        // Multicast names no node: nothing said.
        multicast->setChecked(true);
        QVERIFY(ola->isVisibleTo(&ed) == false);
    }
    foreach (const QString &r, olad.requests)
        QVERIFY2(r.startsWith("GET "), qPrintable(r));
}

QTEST_MAIN(OlaNodeCheck_Test)
