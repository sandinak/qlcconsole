/*
  Q Light Controller Plus - qlcconsole
  outputcauses_test.cpp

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

#include <QXmlStreamReader>
#include <QHostAddress>
#include <QTreeWidget>
#include <QTextLayout>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#include <QDir>

#include "outputcauses_test.h"
#include "outputrulekeeper.h"
#include "showstatusdialog.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "outputcauses.h"
#include "preshowcheck.h"
#include "networkroute.h"
#include "../../../engine/test/iopluginstub/iopluginstub.h"
#include "../common/shotdark.h"
#include "showstatus.h"
#include "readylight.h"
#include "qlcchannel.h"
#include "qlcfile.h"
#include "qlci18n.h"
#include "fixture.h"
#include "apputil.h"
#include "scene.h"
#include "doc.h"

namespace
{
const char kShowNet[] = "172.18.2.0/24";

struct Out
{
    QString target;                             ///< empty: broadcast
    QString uid = QStringLiteral("172.18.2.219");
    QString network = QStringLiteral("172.18.2.0/24");
    QString plugin = QStringLiteral("ArtNet");
    QString feedback = QString();               ///< a plugin's, with it
};

NetworkRoute::LocalAddress local(const QString &iface, const QString &ip, int prefix = 24)
{
    NetworkRoute::LocalAddress la;
    la.iface = iface;
    la.ip = QHostAddress(ip);
    la.prefix = prefix;
    return la;
}

/** This computer's connections, and the plugin's lines with them: what isn't
 *  on one of them goes out the first (the default route). As ArtNetPlugin has
 *  them, a line keeps its number while the app runs: new ones come after,
 *  and one whose address went stays */
void computerIsOn(IOPluginStub *stub, const QList<NetworkRoute::LocalAddress> &at,
                  const QStringList &moreLines = QStringList())
{
    NetworkRoute::setResolverForTest(
        [at]() { return QList<NetworkRoute::LocalAddress>() << local("lo0", "127.0.0.1", 8) << at; },
        [at](const QHostAddress &to) {
            for (const NetworkRoute::LocalAddress &la : at)
                if (to.isInSubnet(la.ip, la.prefix))
                    return la.ip;
            return at.isEmpty() ? QHostAddress() : at.first().ip;
        });
    QStringList lines(moreLines);
    for (const NetworkRoute::LocalAddress &la : at)
        lines << la.ip.toString();
    for (const QString &line : std::as_const(lines))
        if (!stub->m_lineNames.contains(line))
            stub->m_lineNames << line;
}
/** The computer moved: what the app does when its networks change */
void follow(Doc *doc)
{
    doc->inputOutputMap()->applyTransmitGate();
    doc->inputOutputMap()->retryOfflinePatches();
}
const QList<NetworkRoute::LocalAddress> kHome { local("en0", "10.4.12.7") };
const QList<NetworkRoute::LocalAddress> kShow { local("en5", "172.18.2.219") };

bool load(Doc *doc, const QList<Out> &outs)
{
    QString xml = QStringLiteral("<InputOutputMap>");
    for (int u = 0; u < outs.size(); ++u)
    {
        const Out &o = outs.at(u);
        xml += QStringLiteral("<Universe Name=\"Universe %1\" ID=\"%2\">").arg(u + 1).arg(u);
        if (!o.plugin.isEmpty())
            xml += QStringLiteral("<Output Plugin=\"%1\" UID=\"%2\" Line=\"1\"%3>%4</Output>")
                       .arg(o.plugin, o.uid,
                            o.network.isEmpty() ? QString() : QStringLiteral(" Network=\"%1\"").arg(o.network),
                            o.target.isEmpty() ? QString()
                                : QStringLiteral("<PluginParameters outputIP=\"%1\"/>").arg(o.target));
        if (!o.feedback.isEmpty())
            xml += QStringLiteral("<Feedback Plugin=\"%1\" UID=\"A board\" Line=\"0\"/>").arg(o.feedback);
        xml += QStringLiteral("</Universe>");
    }
    xml += QStringLiteral("</InputOutputMap>");
    QXmlStreamReader reader(xml);
    reader.readNextStartElement();
    // The show's networks are in the file too: loading takes the last show's away.
    const QStringList rig = doc->inputOutputMap()->rigNetworks();
    const bool ok = doc->inputOutputMap()->loadXML(reader);
    doc->inputOutputMap()->setRigNetworks(rig);
    return ok;
}

Fixture *dimmer(Doc *doc, const QString &name, quint32 universe, quint32 address = 0)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Lamp");
    def->setType(QLCFixtureDef::Dimmer);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setPreset(QLCChannel::IntensityDimmer);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Mode");
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setFixtureDefinition(def, mode);
    fx->setUniverse(universe);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

/** The output entries as the footer has them, and nothing else */
QList<ShowStatus::Entry> problems()
{
    QList<ShowStatus::Entry> list;
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        if (OutputCauses::isKey(e.key))
            list << e;
    return list;
}
ShowStatus::Entry problem(const QString &key)
{
    for (const ShowStatus::Entry &e : problems())
        if (e.key == key)
            return e;
    return ShowStatus::Entry();
}
QByteArray said()
{
    QStringList list;
    for (const ShowStatus::Entry &e : problems())
        list << QStringLiteral("%1 = %2 | %3").arg(e.key, e.summary, e.items.join(QStringLiteral(" / ")));
    return list.join(QLatin1Char('\n')).toUtf8();
}

QTreeWidgetItem *child(QTreeWidgetItem *of, const QString &text)
{
    for (int i = 0; i < of->childCount(); ++i)
        if (of->child(i)->text(0).startsWith(text))
            return of->child(i);
    return nullptr;
}

PreshowCheck::Line lineOf(const QList<PreshowCheck::Line> &lines, const char *key)
{
    for (const PreshowCheck::Line &l : lines)
        if (l.key == QLatin1String(key))
            return l;
    return PreshowCheck::Line();
}
}

IOPluginStub *OutputCauses_Test::stub() const
{
    return static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
}

void OutputCauses_Test::initTestCase()
{
    QLCi18n::installPlurals();      // as the app does: "1 fixture", not "1 fixture(s)"
}

void OutputCauses_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(m_doc->ioPluginCache()->plugins().size() > 0);
    stub()->m_nameOverride = QStringLiteral("ArtNet");
    stub()->m_lineNames = QStringList("127.0.0.1");
    computerIsOn(stub(), kHome);
}

void OutputCauses_Test::cleanup()
{
    OutputCauses::instance()->forget();
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        ShowStatus::instance()->clearStatus(e.key);
    NetworkRoute::setResolverForTest(nullptr, nullptr);
    delete m_doc;
    m_doc = nullptr;
}

void OutputCauses_Test::offTheShowNetworkIsOneProblem()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    // 36 in a row by broadcast or to a node, one more after a gap.
    QList<Out> outs;
    for (int u = 0; u < 36; ++u)
        outs << Out{ u % 2 ? QString() : QStringLiteral("172.18.2.%1").arg(10 + u) };
    for (int u = 36; u < 39; ++u)
        outs << Out{ QString(), QString(), QString(), QString() };       // no output, no fixtures
    outs << Out{ QStringLiteral("172.18.2.60") };
    QVERIFY(load(m_doc, outs));
    OutputCauses::update(m_doc);

    QVERIFY2(problems().size() == 1, said());
    const ShowStatus::Entry e = problems().first();
    QCOMPARE(e.key, QString("output.offnetwork"));
    QCOMPARE(e.summary, QString("Off the show's network (172.18.2.0/24): 37 universes are waiting for it"));
    QVERIFY2(e.detail.contains("Connected now: en0 (10.4.12.7)"), qPrintable(e.detail));
    QVERIFY(e.items.isEmpty());
    QCOMPARE(e.parts.size(), 1);
    QCOMPARE(e.parts.first().title, QString("37 universes: 1 to 36 and 40"));
    QCOMPARE(e.parts.first().items.size(), 37);
    QCOMPARE(e.parts.first().items.at(0), QString::fromUtf8("Universe 1 — Art-Net to 172.18.2.10"));
    QCOMPARE(e.parts.first().items.at(1), QString::fromUtf8("Universe 2 — Art-Net, broadcast"));
    QCOMPARE(e.parts.first().itemData.last().toUInt(), 39u);

    // The footer counts one, and Before the House Opens says it in one line.
    QCOMPARE(ReadyLight::toCheckCount(false), 1);
    dimmer(m_doc, "Lamp", 0);
    SystemTuning::Probe probe;
    probe.os = SystemTuning::OsMac;
    probe.networkOutputs = probe.waitingOutputs = 37;
    const QList<PreshowCheck::Line> lines = PreshowCheck::gather(m_doc, PreshowCheck::Hooks(), probe);
    const PreshowCheck::Line line = lineOf(lines, "outputs");
    QCOMPARE(line.state, PreshowCheck::NotReady);
    QCOMPARE(line.text, e.summary + '.');
    QCOMPARE(line.items, QStringList("37 universes: 1 to 36 and 40"));
    // Whether macOS lets it out can't be told for the same reason: no second thing to check.
    QCOMPARE(lineOf(lines, "localnetwork").state, PreshowCheck::Check);
    QVERIFY(lineOf(lines, "localnetwork").explained);
    int checks = 0;
    QCOMPARE(ReadyLight::verdictOf({ lineOf(lines, "localnetwork") }, &checks), ReadyLight::Check);
    QCOMPARE(checks, 0);
    QCOMPARE(ReadyLight::verdictOf({ line }, &checks), ReadyLight::AtRisk);

    ShowStatusDialog dlg;
    QCOMPARE(dlg.tree()->topLevelItemCount(), 1);
    QTreeWidgetItem *part = child(dlg.tree()->topLevelItem(0), "37 universes");
    QVERIFY(part != nullptr);
    QVERIFY(dlg.tree()->topLevelItem(0)->isExpanded());
    QVERIFY(!part->isExpanded());
    QCOMPARE(part->childCount(), 37);
}

void OutputCauses_Test::aShowWithoutNetworksIsToo()
{
    QVERIFY(load(m_doc, { Out(), Out{ QStringLiteral("172.18.2.60") }, Out() }));
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().summary,
             QString("Off the show's network (172.18.2.0/24): 3 universes are waiting for it"));
    // An old show that never saved its network: the address's own.
    QVERIFY(load(m_doc, { Out{ QString(), QStringLiteral("172.18.2.219"), QString() }, Out() }));
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QVERIFY2(problems().first().summary.startsWith("Off the show's network (172.18.2.0/24): 2 universes"), said());
}

void OutputCauses_Test::separateFaultsStay()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    Out lamps;
    lamps.feedback = QStringLiteral("SomeMidi");
    QVERIFY(load(m_doc, { lamps, Out(), Out(),
                          Out{ QString(), "Enttec DMX USB Pro", QString() },
                          Out{ QString(), "Enttec DMX USB Pro", QString() },
                          Out{ QString(), "Some dongle", QString(), "Peperoni" },
                          Out{ QString(), QString(), QString(), QString() },
                          Out{ QString(), "10.4.12.7", "10.4.12.0/24" } }));
    dimmer(m_doc, "On the dongle", 5);
    dimmer(m_doc, "On nothing", 6);
    OutputCauses::update(m_doc);

    QVERIFY2(problem("output.offnetwork").summary.endsWith("3 universes are waiting for it"), said());
    QCOMPARE(problem("output.device:ArtNet/Enttec DMX USB Pro").summary,
             QString("Enttec DMX USB Pro isn't connected: 2 universes are waiting for it"));
    const ShowStatus::Entry plugin = problem("output.plugin:Peperoni");
    QCOMPARE(plugin.summary, QString("The Peperoni plugin is not installed here: universe 6 goes nowhere"));
    // The lamp on it goes dark for that reason, and is under it.
    QCOMPARE(plugin.parts.size(), 2);
    QCOMPARE(plugin.parts.last().key, QString("universes.nooutput"));
    const ShowStatus::Entry none = problem("universes.nooutput");
    QCOMPARE(none.items.size(), 1);
    QVERIFY2(none.items.first().startsWith("Universe 7"), said());
    QVERIFY2(problem("output.othernetwork:en0 (10.4.12.7) is not on the show's network").summary
                 == "en0 (10.4.12.7) is not on the show's network: universe 8 is held", said());
    // Only a board's lamps on that one: universe 1's DMX isn't lost by it.
    QCOMPARE(problem("output.plugin:SomeMidi").summary,
             QString("The SomeMidi plugin is not installed here: universe 1 is without it"));
    QVERIFY2(problems().size() == 6, said());
    QCOMPARE(ReadyLight::toCheckCount(false), 6);
    // What explains the most is first, in every list.
    QCOMPARE(problems().first().key, QString("output.offnetwork"));

    // The interface plugged in: its problem goes, the others stay.
    computerIsOn(stub(), kHome, { "Enttec DMX USB Pro" });
    m_doc->inputOutputMap()->retryOfflinePatches();
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 5, said());
    QVERIFY(problem("output.device:ArtNet/Enttec DMX USB Pro").key.isEmpty());
    // Lines that go again without the patches following: nowhere to send.
    stub()->m_lineNames = QStringList("127.0.0.1");
    OutputCauses::update(m_doc);
    QVERIFY2(problem("output.noline:ArtNet").summary
                 == "ArtNet has one line here, and the show uses another: 2 universes go nowhere", said());
}

void OutputCauses_Test::backOnTheNetworkSaysWhatIsLeft()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    QVERIFY(load(m_doc, { Out(), Out(), Out{ "172.18.2.10" }, Out{ "172.18.2.10" }, Out{ "172.18.2.60" } }));
    OutputCauses::update(m_doc);
    QCOMPARE(problems().size(), 1);
    // By name: it isn't exported from the UI library, and has no address on Windows (dllsignals_test).
    QSignalSpy back(OutputCauses::instance(), SIGNAL(backAgain(QString)));

    computerIsOn(stub(), kShow);
    m_doc->inputOutputMap()->retryOfflinePatches();
    OutputCauses::update(m_doc);
    QVERIFY2(problems().isEmpty(), said());
    // Only when the nodes had time to answer: one is off.
    QCOMPARE(back.count(), 0);
    const QString dead("Art-Net node CR041R (172.18.2.10): stopped answering since 20:14");
    for (quint32 u : { 2u, 3u })
    {
        stub()->m_outputProblems[u] = QStringList(dead);
        stub()->m_goneAddress[u] = QStringLiteral("172.18.2.10");
    }
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().key, QString("outputs.problems"));
    QCOMPARE(problems().first().summary, dead + " (universes 3 and 4)");
    OutputCauses::instance()->settleNow();
    QCOMPARE(back.count(), 1);
    QCOMPARE(back.first().first().toString(),
             QString("3 universes are sending again (1, 2 and 5). Still to fix: %1 (universes 3 and 4).").arg(dead));

    // Once: nothing went since. And nothing is said of a show that closed.
    OutputCauses::instance()->settleNow();
    QCOMPARE(back.count(), 1);
    computerIsOn(stub(), kHome);
    follow(m_doc);
    OutputCauses::update(m_doc);
    OutputCauses::instance()->forget();
    m_doc->inputOutputMap()->resetUniverses();
    OutputCauses::update(m_doc);
    OutputCauses::instance()->settleNow();
    QCOMPARE(back.count(), 1);
}

void OutputCauses_Test::aCablePulledIsTheNetwork()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    computerIsOn(stub(), kShow);
    QVERIFY(load(m_doc, { Out(), Out{ "172.18.2.10" }, Out{ "172.18.2.11" } }));
    OutputCauses::update(m_doc);
    QVERIFY2(problems().isEmpty(), said());

    // The sends fail at once; the patches are still on the address that went.
    NetworkRoute::setResolverForTest([]() { return kHome; }, [](const QHostAddress &) { return QHostAddress("10.4.12.7"); });
    for (quint32 u : { 1u, 2u })
    {
        stub()->m_goneAddress[u] = QStringLiteral("172.18.2.%1").arg(9 + u);
        stub()->m_outputProblems[u] = QStringList(QStringLiteral("Art-Net to 172.18.2.%1: not reachable since 20:14").arg(9 + u));
    }
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().summary,
             QString("Off the show's network (172.18.2.0/24): 3 universes are waiting for it"));
    // Then they wait for it: the same one problem.
    stub()->m_outputProblems.clear();
    computerIsOn(stub(), kHome);
    follow(m_doc);
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QVERIFY2(problems().first().summary.startsWith("Off the show's network (172.18.2.0/24): "), said());
}

void OutputCauses_Test::nothingAnsweringIsOneProblem()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    computerIsOn(stub(), kShow);
    stub()->m_targetAnswer = QLCIOPlugin::AnswerNone;
    QVERIFY(load(m_doc, { Out(), Out{ "172.18.2.10" }, Out{ "172.18.2.10" }, Out{ "172.18.2.11" } }));
    auto gone = [this](quint32 u, const QString &ip) {
        stub()->m_goneAddress[u] = ip;
        stub()->m_outputProblems[u] = QStringList(QStringLiteral("Art-Net node (%1): stopped answering since 20:14").arg(ip));
    };
    gone(1, "172.18.2.10");
    gone(2, "172.18.2.10");
    OutputCauses::update(m_doc);
    // One node is that node.
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().key, QString("outputs.problems"));
    QVERIFY2(problems().first().summary.endsWith("(universes 2 and 3)"), said());

    // Both: the network. Each node under it, to open.
    gone(3, "172.18.2.11");
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    const ShowStatus::Entry e = problems().first();
    QCOMPARE(e.summary, QString("Nothing answers on 172.18.2.0/24: 3 universes are waiting for it"));
    QCOMPARE(e.parts.size(), 2);
    QCOMPARE(e.parts.at(0).title, QString("3 universes: 2 to 4"));
    QCOMPARE(e.parts.at(1).title, QString("2 devices don't answer"));
    QCOMPARE(e.parts.at(1).key, QString("outputs.problems"));

    // One that does answer: then each dead node is its own fault.
    stub()->m_outputProblems.remove(3);
    stub()->m_targetAnswer = QLCIOPlugin::AnswerHeard;
    gone(1, "172.18.2.12");
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().key, QString("outputs.problems"));
    QCOMPARE(problems().first().items.size(), 2);
    QCOMPARE(problems().first().summary, AppUtil::outputSummary("outputs.problems", 2));

    // A port's own fault, reported by a node that answers: never folded.
    stub()->m_targetAnswer = QLCIOPlugin::AnswerNone;
    gone(3, "172.18.2.11");
    stub()->m_goneAddress.remove(3);
    stub()->m_outputProblems[3] = QStringList("Art-Net node CS1 (172.18.2.11), port 1: DMX output short since 20:15");
    gone(1, "172.18.2.12");
    OutputCauses::update(m_doc);
    bool port = false;
    for (const ShowStatus::Entry &p : problems())
        port = port || (p.key == "outputs.problems" && p.summary.contains("DMX output short"));
    QVERIFY2(port, said());
}

void OutputCauses_Test::oneOfTwoNetworks()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet, "10.1.0.0/24" });
    computerIsOn(stub(), kShow);
    QVERIFY(load(m_doc, { Out(), Out{ QString(), "10.1.0.5", "10.1.0.0/24" }, Out{ QString(), "10.1.0.5", "10.1.0.0/24" } }));
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().summary, QString("Not connected to 10.1.0.0/24: 2 universes are waiting for it"));
    // On neither: one cause, with both in its name.
    computerIsOn(stub(), kHome);
    follow(m_doc);
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QVERIFY2(problems().first().summary.startsWith("Off the show's networks (") &&
             problems().first().summary.endsWith("3 universes are waiting for it"), said());
}

void OutputCauses_Test::hazardsStayNotReady()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    QVERIFY(load(m_doc, { Out(), Out() }));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sp = k->addSpotter("SL-SP1");
    Scene *look = new Scene(m_doc);
    for (const char *name : { "SL-LASER", "SR-LASER" })
    {
        Fixture *laser = dimmer(m_doc, name, 1, 10 * k->hazards().size());
        laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
        k->rebuild();
        look->setValue(laser->id(), 0, 255);
        QVERIFY(k->setSpottersOf(laser->id(), { sp }));
    }
    QVERIFY(m_doc->addFunction(look));
    OutputCauses::update(m_doc);
    const PreshowCheck::Line l = lineOf(PreshowCheck::gather(m_doc, PreshowCheck::Hooks(), SystemTuning::Probe()), "hazards");
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.items.contains("SL-LASER, SR-LASER: Off the show's network (172.18.2.0/24)"), qPrintable(l.items.join('\n')));
    // Not one more thing to fix by itself, and still red by itself.
    if (l.explained)
        QCOMPARE(ReadyLight::verdictOf({ l }), ReadyLight::AtRisk);
}

void OutputCauses_Test::whatHoldsOutputIsOneProblem()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    computerIsOn(stub(), kShow);
    QVERIFY(load(m_doc, { Out(), Out(), Out{ "172.18.2.10" } }));
    io->setTeachingHold(true);
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QCOMPARE(problems().first().key, QString("output.teaching"));
    QVERIFY2(problems().first().summary.startsWith("Teaching mode holds real output")
             && problems().first().summary.endsWith("3 universes are held"), said());
    io->setTeachingHold(false);
    io->setConnectionsOff({ "en5" });
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 1, said());
    QVERIFY2(problems().first().summary == "Send DMX is off for en5 (172.18.2.219) on this computer: 3 universes are held", said());
    io->setConnectionsOff(QStringList());
    OutputCauses::update(m_doc);
    QVERIFY2(problems().isEmpty(), said());
}

void OutputCauses_Test::fixturesOnADarkUniverseAreUnderIt()
{
    computerIsOn(stub(), kShow);
    QVERIFY(load(m_doc, { Out{ QString(), QString(), QString(), QString() }, Out{ "172.18.2.60" } }));
    auto network = [this](const char *name, quint32 u, const char *ip) {
        Fixture *fx = dimmer(m_doc, name, u);
        fx->setConnection(Fixture::Network);
        fx->setTransport(Fixture::ArtNetTransport);
        fx->setIPAddress(ip);
        return fx->id();
    };
    const quint32 dark = network("Panel SL", 0, "172.18.2.61");
    const quint32 astray = network("Panel SR", 1, "172.18.2.62");
    OutputCauses::update(m_doc);
    QVERIFY2(problems().size() == 2, said());
    const ShowStatus::Entry none = problem("universes.nooutput");
    QCOMPARE(none.summary, QString("1 universe with fixtures but no output"));
    QCOMPARE(none.items.size(), 1);
    QVERIFY2(none.items.first().endsWith(QStringLiteral("\u2014 1 fixture")), said());
    QCOMPARE(none.parts.size(), 1);
    QCOMPARE(none.parts.first().key, QString("network.route"));
    QCOMPARE(none.parts.first().itemData, QVariantList() << dark);
    // The other goes somewhere else: its own problem.
    QCOMPARE(problem("network.route").itemData, QVariantList() << astray);
}

void OutputCauses_Test::theListOpensAndStaysOpen()
{
    QVariantList opened;
    ShowStatus::instance()->setAction("output.offnetwork", "Network Settings",
                                      [&opened](QWidget *, const QVariantList &items) { opened = items; });
    auto noAction = qScopeGuard([]() { ShowStatus::instance()->setAction("output.offnetwork", QString(), nullptr); });
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet, "10.1.0.0/24" });
    computerIsOn(stub(), kShow);
    QVERIFY(load(m_doc, { Out{ QString(), "10.1.0.5", "10.1.0.0/24" }, Out{ QString(), "10.1.0.5", "10.1.0.0/24" }, Out() }));
    OutputCauses::update(m_doc);

    ShowStatusDialog dlg;
    QTreeWidget *tree = dlg.tree();
    QTreeWidgetItem *part = child(tree->topLevelItem(0), "2 universes: 1 and 2");
    QVERIFY(part != nullptr && !part->isExpanded());
    // A key for one network has the fixes of its kind.
    part->setSelected(true);
    QVariantList items;
    QCOMPARE(dlg.selectionKey(&items), QString("output.offnetwork:10.1.0.0/24"));
    QCOMPARE(items, (QVariantList{ 0u, 1u }));
    dlg.runAction(0);
    QCOMPARE(opened, items);
    part->setExpanded(true);
    // Something else changes the list: it is still open. Then its count does.
    ShowStatus::instance()->setStatus("test.other", ShowStatus::Warning, "Another");
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
        if (QTreeWidgetItem *now = child(tree->topLevelItem(i), "2 universes: 1 and 2"))
            part = now;
    QVERIFY(part->isExpanded());
    ShowStatus::instance()->clearStatus("test.other");
    QVERIFY(load(m_doc, { Out{ QString(), "10.1.0.5", "10.1.0.0/24" }, Out{ QString(), "10.1.0.5", "10.1.0.0/24" },
                          Out{ QString(), "10.1.0.5", "10.1.0.0/24" }, Out() }));
    OutputCauses::update(m_doc);
    part = child(tree->topLevelItem(0), "3 universes: 1 to 3");
    QVERIFY(part != nullptr);
    QVERIFY(part->isExpanded());
}

void OutputCauses_Test::theAdviceWrapsToTheWindow()
{
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    QVERIFY(load(m_doc, { Out(), Out() }));
    OutputCauses::update(m_doc);
    ShowStatusDialog dlg;
    dlg.resize(dlg.minimumSizeHint().width(), 400);
    dlg.show();
    QTreeWidget *tree = dlg.tree();
    QTreeWidgetItem *advice = tree->topLevelItem(0)->child(0);
    QCOMPARE(advice->text(0), problems().first().detail);
    auto height = [tree, advice]() { return tree->visualItemRect(advice).height(); };
    // The lines all of it takes at the row's width, in the row's own font:
    // every system has another one, so no width or height is a fixed number.
    auto lines = [tree, advice]() {
        const int margin = tree->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, tree) + 1;
        QTextLayout text(advice->text(0), advice->font(0));
        text.beginLayout();
        for (QTextLine line = text.createLine(); line.isValid(); line = text.createLine())
            line.setLineWidth(tree->visualItemRect(advice).width() - 2 * margin);
        text.endLayout();
        return text.lineCount();
    };
    const int one = QFontMetrics(advice->font(0)).height();
    QTRY_VERIFY(lines() > 1 && height() >= lines() * one);
    const int narrow = height();
    const int half = tree->width() / 2;
    dlg.resize(1900, 400);
    QTRY_VERIFY(lines() == 1 && height() < 2 * one);
    // Narrower than the window goes: its hint and its buttons hold it, at
    // another width in each font. The list itself can.
    tree->setFixedWidth(half);
    QTRY_VERIFY2(height() > narrow && height() >= lines() * one,
                 qPrintable(QStringLiteral("%1 high for %2 lines of %3; it was %4 in the narrowest window")
                                .arg(height()).arg(lines()).arg(one).arg(narrow)));
}

/* QLC_SHOT_DIR (the gate's --shots): Show readiness and Before the House
   Opens off the network, with a universe nobody gave an output too, shut and open. */
void OutputCauses_Test::screenshots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    shotUseDarkTheme();
    ShowStatus::instance()->setAction("output.offnetwork", "Network Settings\u2026", [](QWidget *, const QVariantList &) {});
    ShowStatus::instance()->setAction("universes.nooutput", "Open Connections", [](QWidget *, const QVariantList &) {});
    auto noActions = qScopeGuard([]() {
        for (const char *key : { "output.offnetwork", "universes.nooutput" })
            ShowStatus::instance()->setAction(key, QString(), nullptr);
    });
    m_doc->inputOutputMap()->setRigNetworks({ kShowNet });
    QList<Out> outs;
    for (int u = 0; u < 37; ++u)
        outs << Out{ u % 3 ? QStringLiteral("172.18.2.%1").arg(10 + u) : QString() };
    outs << Out{ QString(), QString(), QString(), QString() };
    QVERIFY(load(m_doc, outs));
    dimmer(m_doc, "House Left Haze", 37);
    OutputCauses::update(m_doc);

    ShowStatusDialog status;
    PreshowCheck page(m_doc);
    status.resize(760, 480);
    page.resize(760, 640);
    status.show();
    page.show();
    QTest::qWait(40);
    QVERIFY(status.grab().save(dir + "/readiness-off-network.png"));
    QVERIFY(page.grab().save(dir + "/preshow-off-network.png"));
    child(status.tree()->topLevelItem(0), "37 universes")->setExpanded(true);
    QTest::qWait(40);
    QVERIFY(status.grab().save(dir + "/readiness-off-network-open.png"));
}

QTEST_MAIN(OutputCauses_Test)
