/*
  Q Light Controller Plus - Unit test
  preshowcheck_test.cpp

  Before the house opens (docs/features/dress-rehearsal.md), offscreen.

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

#include <QtTest>
#include <QCheckBox>
#include <QMenu>
#include <QTreeWidget>
#include <QPushButton>
#include <QLabel>
#include <QDir>
#include <QGuiApplication>
#include <QScreen>

#include "preshowcheck_test.h"
#include "../common/shotdark.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "showstatusdialog.h"
#include "showreviewpanel.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "preshowcheck.h"
#include "showsettingsdialog.h"
#include "programmercontroller.h"
#include "outputrulekeeper.h"
#include "scenevalue.h"
#include "deskrecord.h"
#include "scene.h"
#include "../../../engine/test/iopluginstub/iopluginstub.h"
#include "showoperate.h"
#include "controlmap.h"
#include "padrun.h"
#include "cuerunner.h"
#include "showstatus.h"
#include "readylight.h"
#include "systemtuning.h"
#include "showreview.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "scenery.h"
#include "qlcfile.h"
#include "video.h"
#include "fixture.h"
#include "doc.h"

namespace
{
Fixture *dimmer(Doc *doc, const QString &name, quint32 address)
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
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

/* What this computer says, by hand: a Mac on mains with nothing wrong. */
SystemTuning::Probe goodMac()
{
    SystemTuning::Probe p;
    p.os = SystemTuning::OsMac;
    p.scheduling = MasterTimer::SchedulingNormal;
    p.fullSpeedSupported = true;
    p.fullSpeedInOperate = true;
    p.keepDisplayAwake = true;
    p.onBattery = 0;
    p.thermal = 0;
    return p;
}

/* The I/O stub (the engine's test plugin: sends nowhere) as universe 1's output. */
bool patchStubOutput(Doc *doc)
{
    IOPluginCache *cache = doc->ioPluginCache();
    if (cache->plugin(QStringLiteral("I/O Plugin Stub")) == nullptr)
    {
        QDir stubDir(QStringLiteral("../../../engine/test/iopluginstub"));
        stubDir.setFilter(QDir::Files);
        stubDir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        cache->load(stubDir);
    }
    if (cache->plugin(QStringLiteral("I/O Plugin Stub")) == nullptr)
        return false;
    return doc->inputOutputMap()->setOutputPatch(0, QStringLiteral("I/O Plugin Stub"), QString(), 0);
}

const QList<QPair<QString, QSize>> kSizes {
    { "1024x768", QSize(1024, 768) }, { "1280x800", QSize(1280, 800) }, { "1920x1080", QSize(1920, 1080) } };

struct Calls
{
    int performance = 0;
    int quickFocus = 0;
    bool autosaveOn = true;
    QString autosaveFailure;
    QList<InputDeviceNotices::Device> pads;
    QString gamePad;
    SystemTuning::Probe probe = goodMac();
};
Calls s_calls;

void stubHooks()
{
    s_calls = Calls();
    PreshowCheck::Hooks h;
    h.probe = []() { return s_calls.probe; };
    h.pads = []() { return s_calls.pads; };
    h.autosaveOn = []() { return s_calls.autosaveOn; };
    h.autosaveMinutes = []() { return 5; };
    h.autosaveFailure = []() { return s_calls.autosaveFailure; };
    h.turnAutosaveOn = []() { s_calls.autosaveOn = true; };
    h.openPerformance = [](QWidget *) { s_calls.performance++; };
    h.quickFocus = [](QWidget *) { s_calls.quickFocus++; };
    h.gamePad = []() { return s_calls.gamePad; };
    PreshowCheck::setHooks(h);
}
}

void PreshowCheck_Test::init()
{
    m_doc = new Doc(this);
    // A blocker: two lamps on the same channels.
    dimmer(m_doc, "Lamp 1", 0);
    Fixture *b = dimmer(m_doc, "Lamp 2", 5);
    b->setAddress(0);
    stubHooks();
}

void PreshowCheck_Test::cleanup()
{
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        ShowStatus::instance()->clearStatus(e.key);
    PreshowCheck::setHooks(PreshowCheck::Hooks());
    // The test's fixes captured its locals: none outlives it.
    for (const char *key : { "connections.universe", "outputs.problems" })
        ShowStatus::instance()->setAction(key, "Open Connections", [](QWidget *, const QVariantList &) {});
    delete m_doc;
    m_doc = nullptr;
}

void PreshowCheck_Test::outputsReachTheirNodes()
{
    QVariantList opened;
    ShowStatus::instance()->setAction("connections.universe", "Show in Connections",
        [&opened](QWidget *, const QVariantList &items) { opened = items; });
    ShowStatus::instance()->setAction("outputs.problems", "Open Connections",
        [&opened](QWidget *, const QVariantList &items) { opened = items; opened << QStringLiteral("problems"); });

    // Fixtures on universe 1, no output anywhere: red.
    {
        PreshowCheck page(m_doc);
        QCOMPARE(page.line("outputs").state, PreshowCheck::NotReady);
        QVERIFY2(page.line("outputs").text.contains("No universe has an output"),
                 qPrintable(page.line("outputs").text));
        QVERIFY(page.fixButton("outputs") != nullptr);
        page.fixButton("outputs")->click();
        QCOMPARE(opened, QVariantList() << 0u);
    }

    // An output: green.
    QVERIFY2(patchStubOutput(m_doc), "the I/O plugin stub did not load");
    {
        PreshowCheck page(m_doc);
        QCOMPARE(page.line("outputs").state, PreshowCheck::Ready);
        QVERIFY(page.fixButton("outputs") == nullptr);
        QVERIFY(page.stateLabel("outputs")->text().contains("Ready"));

        // A node that stopped answering (the footer's entry): red, its fix.
        ShowStatus::instance()->setStatus("outputs.problems", ShowStatus::Warning, "1 network output problem",
                                          QString(), QStringList() << "Art-Net to 10.0.0.9: not answering (universe 1)",
                                          QVariantList() << 0u);
        QTRY_COMPARE(page.line("outputs").state, PreshowCheck::NotReady);
        QVERIFY(page.line("outputs").items.first().contains("not answering"));
        QCOMPARE(page.fixButton("outputs")->text(), QString("Open Connections"));
        opened.clear();
        page.fixButton("outputs")->click();
        QCOMPARE(opened, QVariantList() << 0u << QStringLiteral("problems"));
        // Gone again: green again.
        ShowStatus::instance()->clearStatus("outputs.problems");
        QTRY_COMPARE(page.line("outputs").state, PreshowCheck::Ready);
    }
}

void PreshowCheck_Test::anAnsweredUniverseIsReady()
{
    QVERIFY2(patchStubOutput(m_doc), "the I/O plugin stub did not load");       // universe 1
    while (m_doc->inputOutputMap()->universesCount() < 2)
        QVERIFY(m_doc->inputOutputMap()->addUniverse());
    Fixture *spare = dimmer(m_doc, "Spare", 20);
    spare->setUniverse(1);
    // As the footer lists it (AppUtil).
    ShowStatus::instance()->setStatus("universes.nooutput", ShowStatus::Warning,
                                      "1 universe with fixtures but no output", QString(),
                                      QStringList() << "Universe 2 — 1 fixture(s)", QVariantList() << 1u);
    ReadyLight light(m_doc);
    QCOMPARE(ReadyLight::instance(), &light);
    auto outputs = [this]() {
        for (const PreshowCheck::Line &l : PreshowCheck::gather(m_doc, PreshowCheck::hooks(), SystemTuning::Probe()))
            if (l.key == QLatin1String("outputs"))
                return l;
        return PreshowCheck::Line();
    };
    QCOMPARE(outputs().state, PreshowCheck::NotReady);
    QCOMPARE(ReadyLight::toCheckCount(false), 1);

    ShowReview *sr = m_doc->showReview();
    ShowReview::Options o;
    o.checks << "PAT-06";
    const QList<ReviewFinding> f = sr->run(o).findings;
    QCOMPARE(f.count(), 1);
    QSignalSpy said(ShowStatus::instance(), SIGNAL(changed()));   // by name: ShowStatus isn't exported
    QVERIFY(sr->accept(f.first(), "Next week's lights", "Ava"));
    QCOMPARE(said.count(), 1);              // the footer and the lists look again
    PreshowCheck::Line l = outputs();
    QCOMPARE(l.state, PreshowCheck::Ready);
    QVERIFY2(l.items.join('|').contains("Not a Problem") && l.items.join('|').contains("no output"),
             qPrintable(l.items.join('|')));
    QCOMPARE(ReadyLight::toCheckCount(false), 0);
    QVERIFY(sr->reopen(f.first()));
    QCOMPARE(said.count(), 2);
    QCOMPARE(outputs().state, PreshowCheck::NotReady);
    QCOMPARE(ReadyLight::toCheckCount(false), 1);
}

void PreshowCheck_Test::showReviewBlockers()
{
    QWidget host;
    ShowReviewPanel::setShared(m_doc, &host);
    {
        PreshowCheck page(m_doc);
        QVERIFY(m_doc->showReview()->lastResult().ran);            // opened: checked
        QCOMPARE(page.line("review").state, PreshowCheck::NotReady);
        QVERIFY(page.line("review").items.first().startsWith("PAT-01"));
        QCOMPARE(page.fixButton("review")->text(), QString("Open Show Review"));
        page.fixButton("review")->click();
        QVERIFY(ShowReviewPanel::shared() != nullptr);
        QVERIFY(ShowReviewPanel::shared()->isVisible());
        QCOMPARE(ShowReviewPanel::shared()->selectedFindings().count(), 1);
        QCOMPARE(ShowReviewPanel::shared()->selectedFindings().first().check, QString("PAT-01"));
        ShowReviewPanel::shared()->close();
    }
    ShowReviewPanel::setShared(nullptr, nullptr);

    // The overlap moved: no blocker or warning left.
    m_doc->fixtures().last()->setAddress(10);
    PreshowCheck page(m_doc);
    QVERIFY2(page.line("review").state == PreshowCheck::Ready, qPrintable(page.line("review").text));
    QVERIFY(page.fixButton("review") == nullptr);
}

void PreshowCheck_Test::localNetwork()
{
    // Refused: a Mac whose every Art-Net output fails.
    s_calls.probe.networkOutputs = 2;
    s_calls.probe.failingOutputs = 2;
    PreshowCheck page(m_doc);
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::NotReady);
    QVERIFY(page.line("localnetwork").text.contains("Local Network"));
    QVERIFY(page.stateLabel("localnetwork")->text().contains("✕"));
    page.fixButton("localnetwork")->click();
    QCOMPARE(s_calls.performance, 1);

    // Allowed: one sending.
    s_calls.probe.failingOutputs = 1;
    page.refresh();
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::Ready);
    QCOMPARE(page.line("localnetwork").text, QString("Allowed: 1 of 2 network outputs are sending."));
    QVERIFY(page.fixButton("localnetwork") == nullptr);

    // All sending.
    s_calls.probe.failingOutputs = 0;
    page.refresh();
    QCOMPARE(page.line("localnetwork").text, QString("Allowed: the network outputs are sending."));

    // Every output waits for a network that isn't here: nothing is sent, so
    // the page must not say it is.
    s_calls.probe.waitingOutputs = 2;
    page.refresh();
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::Check);
    QVERIFY(page.line("localnetwork").text.contains("no network output is sending"));
    QVERIFY(!page.line("localnetwork").text.contains("Allowed"));

    // One waits, the other is refused: still the permission.
    s_calls.probe.waitingOutputs = 1;
    s_calls.probe.failingOutputs = 1;
    page.refresh();
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::NotReady);
    s_calls.probe.waitingOutputs = 0;

    // No network output, or not a Mac: nothing to allow.
    s_calls.probe.networkOutputs = 0;
    page.refresh();
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::NotUsed);
    s_calls.probe.os = SystemTuning::OsLinux;
    s_calls.probe.networkOutputs = 2;
    page.refresh();
    QCOMPARE(page.line("localnetwork").state, PreshowCheck::NotUsed);
}

void PreshowCheck_Test::padsPresent()
{
    QVariantList opened;
    ShowStatus::instance()->setAction("connections.universe", "Show in Connections",
        [&opened](QWidget *, const QVariantList &items) { opened = items; });
    PreshowCheck page(m_doc);
    QCOMPARE(page.line("pads").state, PreshowCheck::NotUsed);

    InputDeviceNotices::Device pad;
    pad.universe = 2;
    pad.plugin = "HID";
    pad.name = "DualSense Wireless Controller";
    pad.connected = false;
    s_calls.pads << pad;
    page.refresh();
    QCOMPARE(page.line("pads").state, PreshowCheck::NotReady);
    QVERIFY(page.line("pads").items.first().contains("DualSense"));
    QVERIFY(page.line("pads").items.first().contains("universe 3"));
    page.fixButton("pads")->click();
    QCOMPARE(opened, QVariantList() << 2u);

    s_calls.pads.first().connected = true;
    page.refresh();
    QCOMPARE(page.line("pads").state, PreshowCheck::Ready);
    QVERIFY(page.fixButton("pads") == nullptr);

    // The X-Touch at home, another desk's: named, and never the stage at risk.
    InputDeviceNotices::Device home;
    home.universe = 4;
    home.plugin = "MIDI";
    home.name = "X-Touch INT";
    home.otherDesk = true;
    s_calls.pads << home;
    page.refresh();
    QCOMPARE(page.line("pads").state, PreshowCheck::Ready);
    QCOMPARE(page.line("pads").text, QString("1 connected."));
    QVERIFY(page.line("pads").items.last().contains("X-Touch INT (universe 5): another desk's"));
    QVERIFY(page.fixButton("pads") == nullptr);
    // Only that one: this computer uses none. One of its own missing still counts.
    s_calls.pads.removeFirst();
    page.refresh();
    QCOMPARE(page.line("pads").state, PreshowCheck::NotUsed);
    pad.connected = false;
    s_calls.pads << pad;
    page.refresh();
    QCOMPARE(page.line("pads").state, PreshowCheck::NotReady);
    QCOMPARE(page.line("pads").items.count(), 1);
}

void PreshowCheck_Test::runListPadAndPhoneGo()
{
    ShowTreeController *st = m_doc->showTree();
    {
        PreshowCheck page(m_doc);
        // Nothing to run yet, no pad, phone GO off.
        QCOMPARE(page.line("runlist").state, PreshowCheck::NotUsed);
        QVERIFY(page.fixButton("runlist") == nullptr);
        QCOMPARE(page.line("padrole").state, PreshowCheck::NotUsed);
        QCOMPARE(page.line("phonego").state, PreshowCheck::NotUsed);
        QCOMPARE(page.fixButton("phonego")->text(), QString("Allow Phone GO"));
    }

    // Two productions, a list each: Run plays the current one's; Change… picks.
    const quint32 dance = st->addProduction("Dance");
    const quint32 song = st->addCueList(dance, "Song");
    st->addCue(song, -1, "One");
    st->addCue(song, 0, "Two");
    const quint32 corp = st->addProduction("Corporate");
    const quint32 keynote = st->addCueList(corp, "Keynote");
    st->addCue(keynote, -1, "Walk-in");
    st->setCurrentProduction(dance);
    PreshowCheck page(m_doc);
    page.show();
    QCOMPARE(page.line("runlist").state, PreshowCheck::Ready);
    QVERIFY2(page.line("runlist").text.startsWith("Dance · Song, 2 cues."), qPrintable(page.line("runlist").text));
    QCOMPARE(page.fixButton("runlist")->text(), QString("Change…"));
    page.fixButton("runlist")->click();
    QMenu *menu = page.findChild<QMenu *>("preshowRunListMenu");
    QVERIFY(menu != nullptr);
    QAction *pick = nullptr;
    for (QAction *a : menu->actions())
        if (a->text() == QString("Corporate · Keynote"))
            pick = a;
    QVERIFY(pick != nullptr);
    pick->trigger();
    menu->close();
    QCOMPARE(m_doc->controlMap()->runTabList(), keynote);
    QTRY_VERIFY(page.line("runlist").text.startsWith("Corporate · Keynote, 1 cue."));

    // A pad on Tools: a check; Use for Running puts it on the Run role.
    PadRun *run = m_doc->programmer()->padRun();
    run->setEnabled(false, false);
    auto padOff = qScopeGuard([run]() { run->setEnabled(false, false); });
    s_calls.gamePad = "Xbox Wireless Controller";
    page.refresh();
    QCOMPARE(page.line("padrole").state, PreshowCheck::Check);
    QVERIFY(page.line("padrole").text.contains("Xbox Wireless Controller is on Tools"));
    QCOMPARE(page.fixButton("padrole")->text(), QString("Use for Running"));
    page.fixButton("padrole")->click();
    QVERIFY(run->isEnabled());
    QTRY_COMPARE(page.line("padrole").state, PreshowCheck::Ready);
    QVERIFY(page.fixButton("padrole") == nullptr);

    // Phone GO: one click in Design; said, with whether a PIN guards it.
    page.fixButton("phonego")->click();
    QVERIFY(m_doc->operateSettings()->remoteGo());
    // On with no PIN: any phone can GO -- a check, never green, and one click turns it off.
    QTRY_COMPARE(page.line("phonego").state, PreshowCheck::Check);
    QVERIFY(page.line("phonego").text.contains("no PIN"));
    QCOMPARE(page.fixButton("phonego")->text(), QString("Turn Phone GO Off"));
    page.fixButton("phonego")->click();
    QVERIFY(!m_doc->operateSettings()->remoteGo());
    // In Operate with a PIN, the PIN first: a wrong one changes nothing.
    m_doc->operateSettings()->setRemoteGo(false);
    QVERIFY(m_doc->operateSettings()->setPin("2468"));
    m_doc->setMode(Doc::Operate);
    ShowSettingsDialog::setTestMode(true);
    auto answers = qScopeGuard([this]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        m_doc->setMode(Doc::Design);
    });
    page.refresh();
    ShowSettingsDialog::testAnswers() = { "1111" };
    page.fixButton("phonego")->click();
    QVERIFY(!m_doc->operateSettings()->remoteGo());
    page.refresh();
    ShowSettingsDialog::testAnswers() = { "2468" };
    page.fixButton("phonego")->click();
    QVERIFY(m_doc->operateSettings()->remoteGo());
    QTRY_VERIFY(page.line("phonego").text.contains("show's PIN"));
    QCOMPARE(page.line("phonego").state, PreshowCheck::Ready);

    // A list with no cues: GO has nothing to play, said.
    const quint32 empty = st->addCueList(corp, "Empty");
    m_doc->controlMap()->setRunTabList(empty);
    page.refresh();
    if (CueRunner::runTabChaser(m_doc) != nullptr)
    {
        QCOMPARE(page.line("runlist").state, PreshowCheck::NotReady);
        QVERIFY2(page.line("runlist").text.contains("no cues"), qPrintable(page.line("runlist").text));
    }
    // The chosen list deleted: gone, said.
    st->removeCueList(empty);
    page.refresh();
    QCOMPARE(page.line("runlist").state, PreshowCheck::NotReady);
    QVERIFY2(page.line("runlist").text.contains("gone"), qPrintable(page.line("runlist").text));
}

void PreshowCheck_Test::theOperateOffer()
{
    PreshowCheck page(m_doc);
    page.show();
    // Opened by hand: no Go to Operate; the show's choice is there to change.
    QVERIFY(!page.isOfferingOperate());
    QVERIFY(!page.goOperateButton()->isVisible());
    QVERIFY(page.dontOfferBox()->isVisible());
    QVERIFY(!page.dontOfferBox()->isChecked());

    int went = 0;
    page.offerOperate([&went]() { went++; });
    QVERIFY(page.isOfferingOperate());
    QVERIFY(page.goOperateButton()->isVisible());
    // (which button Return presses: returnStaysInDesignWhileSomethingIsNotReady())
    QVERIFY(page.dontOfferBox()->isVisible());
    QVERIFY(!page.dontOfferBox()->isChecked());
    // Go to Operate: closes, goes on; the show still offers it.
    page.goOperateButton()->click();
    QCOMPARE(went, 1);
    QVERIFY(!page.isVisible());
    QVERIFY(!page.isOfferingOperate());
    QVERIFY(m_doc->operateSettings()->preshowFirst());

    // Ticked: the show stops offering it (saved with it) -- also when Stay
    // in Design follows; unticked, it is back.
    page.show();
    page.offerOperate([&went]() { went++; });
    page.dontOfferBox()->setChecked(true);
    QVERIFY(!m_doc->operateSettings()->preshowFirst());
    QVERIFY(m_doc->isModified());
    page.reject();
    QCOMPARE(went, 1);
    QVERIFY(!m_doc->operateSettings()->preshowFirst());
    page.show();
    QVERIFY(page.dontOfferBox()->isChecked());
    page.dontOfferBox()->setChecked(false);
    QVERIFY(m_doc->operateSettings()->preshowFirst());
    page.offerOperate([&went]() { went++; });
    page.dontOfferBox()->setChecked(true);
    page.goOperateButton()->click();
    QCOMPARE(went, 2);
    QVERIFY(!m_doc->operateSettings()->preshowFirst());

    // In Operate by another way: the offer goes.
    page.show();
    page.offerOperate([&went]() { went++; });
    m_doc->setMode(Doc::Operate);
    QVERIFY(!page.isOfferingOperate());
    QVERIFY(!page.goOperateButton()->isVisible());
    QCOMPARE(went, 2);
    m_doc->setMode(Doc::Design);
}

void PreshowCheck_Test::returnStaysInDesignWhileSomethingIsNotReady()
{
    // Two lamps apart, a list with cues, an output: nothing Not ready.
    m_doc->fixtures().at(1)->setAddress(5);
    QVERIFY(patchStubOutput(m_doc));
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring");
    const quint32 list = st->addCueList(prod, "Main");
    st->addCue(list, -1, "Setup");
    st->setCurrentProduction(prod);
    PreshowCheck page(m_doc);
    page.show();
    page.refresh();
    auto notReady = [&page]() {
        QStringList out;
        for (const PreshowCheck::Line &l : page.lines())
            if (l.state == PreshowCheck::NotReady)
            {
                out << l.key;
                qInfo("Not ready: %s %s %s", qPrintable(l.key), qPrintable(l.text), qPrintable(l.items.join("; ")));
            }
        return out.join(' ');
    };
    QCOMPARE(notReady(), QString());
    int went = 0;
    auto offer = [&]() {
        page.show();
        page.offerOperate([&went]() { went++; });
        page.activateWindow();
        QCoreApplication::processEvents();
    };
    // A key where the keyboard is, as a person's Return.
    auto pressReturn = [&page]() {
        QWidget *w = page.focusWidget() != nullptr ? page.focusWidget() : &page;
        QTest::keyClick(w, Qt::Key_Return);
        QCoreApplication::processEvents();
    };
    offer();
    pressReturn();
    QCOMPARE(went, 1);

    // The list Run plays is gone: Not ready, and Return stays.
    const quint32 empty = st->addCueList(prod, "Empty");
    m_doc->controlMap()->setRunTabList(empty);
    st->removeCueList(empty);
    page.refresh();
    QCOMPARE(notReady(), QString("runlist"));
    QVERIFY(page.summary()->text().contains("Not ready"));
    offer();
    QVERIFY(!page.goOperateButton()->isDefault());
    pressReturn();
    QCOMPARE(went, 1);
    QVERIFY(!page.isVisible());
    QCOMPARE(m_doc->mode(), Doc::Design);

    // Go to Operate is there beside it, by the mouse or with the keyboard on it.
    offer();
    QVERIFY(page.goOperateButton()->isVisible() && page.goOperateButton()->isEnabled());
    page.goOperateButton()->setFocus();
    pressReturn();
    QCOMPARE(went, 2);

    // Put right while the page is open: Return goes on again.
    offer();
    m_doc->controlMap()->setRunTabList(list);
    QTRY_COMPARE(notReady(), QString());
    QVERIFY(page.goOperateButton()->isDefault());
    pressReturn();
    QCOMPARE(went, 3);
}

/* Pictures (QLC_SHOT_DIR): the page as the Operate switch offers it, with
   the three Q441 lines, at three sizes. */
void PreshowCheck_Test::theOperateOfferShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance Hysteria");
    const quint32 list = st->addCueList(prod, "Main");
    st->addCue(list, -1, "Setup");
    st->addCue(list, 0, "Curtain");
    const quint32 other = st->addProduction("Rehearsal");
    st->addCue(st->addCueList(other, "Walk"), -1, "Walk-in");
    st->setCurrentProduction(prod);
    s_calls.gamePad = "DualSense Wireless Controller";
    m_doc->programmer()->padRun()->setEnabled(false, false);
    PreshowCheck page(m_doc);
    page.offerOperate([]() {});
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        page.resize(sz);
        page.show();
        QTest::qWait(40);
        QVERIFY(page.grab().save(QStringLiteral("%1/preshow-before-operate-%2x%3.png")
                                 .arg(dir).arg(sz.width()).arg(sz.height())));
    }
    page.offerOperate(nullptr);
}

void PreshowCheck_Test::autosave()
{
    s_calls.autosaveOn = false;
    PreshowCheck page(m_doc);
    QCOMPARE(page.line("autosave").state, PreshowCheck::Check);
    QCOMPARE(page.fixButton("autosave")->text(), QString("Turn It On"));
    page.fixButton("autosave")->click();
    QVERIFY(s_calls.autosaveOn);                    // the app's own setting
    QTRY_COMPARE(page.line("autosave").state, PreshowCheck::Ready);
    QVERIFY(page.line("autosave").text.contains("every 5 minutes"));

    s_calls.autosaveFailure = "couldn't write /Volumes/Show/show.qxw.autosave";
    page.refresh();
    QCOMPARE(page.line("autosave").state, PreshowCheck::NotReady);
    QVERIFY(page.line("autosave").text.contains("couldn't write"));
}

void PreshowCheck_Test::thisComputer()
{
    s_calls.probe.onBattery = 1;
    s_calls.probe.batteryPercent = 60;
    PreshowCheck page(m_doc);
    QCOMPARE(page.line("power").state, PreshowCheck::Check);
    QVERIFY(page.line("power").text.contains("60%"));
    s_calls.probe.batteryPercent = 15;
    page.refresh();
    QCOMPARE(page.line("power").state, PreshowCheck::NotReady);
    s_calls.probe.onBattery = 0;
    page.refresh();
    QCOMPARE(page.line("power").state, PreshowCheck::Ready);

    // The screen held awake during Operate: green. Off, and it locks: check.
    QCOMPARE(page.line("screen").state, PreshowCheck::Ready);
    s_calls.probe.keepDisplayAwake = false;
    s_calls.probe.screenLock = 1;
    s_calls.probe.idleMinutes = 5;
    page.refresh();
    QCOMPARE(page.line("screen").state, PreshowCheck::Check);
    page.fixButton("screen")->click();
    QCOMPARE(s_calls.performance, 1);

    // Wi-Fi up, DMX wired: fine. DMX over it: check.
    s_calls.probe.wirelessUp = QStringList() << "en0";
    s_calls.probe.wirelessAddresses = QStringList() << "192.168.1.20";
    page.refresh();
    QCOMPARE(page.line("wifi").state, PreshowCheck::Ready);
    s_calls.probe.dmxAddresses = QStringList() << "192.168.1.20";
    page.refresh();
    QCOMPARE(page.line("wifi").state, PreshowCheck::Check);
}

/* The hazards the show fires: their nodes, their spotters, the kill, the
   lockout -- and never in Operate's way. */
void PreshowCheck_Test::hazardsReady()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ShowStatus::instance()->setAction("connections.universe", "Show in Connections", [](QWidget *, const QVariantList &) {});
    PreshowCheck page(m_doc);
    auto hz = [&page]() { page.rebuild(); return page.line("hazards"); };
    QCOMPARE(hz().state, PreshowCheck::NotUsed);

    Fixture *laser = dimmer(m_doc, "SL-LASER", 40);
    laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    k->rebuild();
    QCOMPARE(k->hazards(), QList<quint32>() << laser->id());
    QCOMPARE(hz().state, PreshowCheck::NotUsed);            // nothing fires it
    Scene *look = new Scene(m_doc);
    look->setValue(laser->id(), 0, 255);
    QVERIFY(m_doc->addFunction(look));

    // Not sent anywhere.
    PreshowCheck::Line l = hz();
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.items.contains("SL-LASER: universe 1 has no output"), qPrintable(l.items.join('|')));
    QCOMPARE(l.fixLabel, QString("Show in Connections"));

    // A node that never answered: here, and not in the footer's outputs line.
    QVERIFY(patchStubOutput(m_doc));
    IOPluginStub *stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugin("I/O Plugin Stub"));
    stub->m_targetAnswer = QLCIOPlugin::AnswerNone;
    l = hz();
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.items.contains("SL-LASER: no answer yet from 10.0.0.7"), qPrintable(l.items.join('|')));
    QCOMPARE(page.line("outputs").state, PreshowCheck::Ready);
    stub->m_targetAnswer = QLCIOPlugin::AnswerHeard;

    // Nobody, then a spotter whose phone isn't here.
    QVERIFY(k->setSpottersOf(laser->id(), {}));
    l = hz();
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.items.contains("SL-LASER: NO SPOTTER, so it never fires"), qPrintable(l.items.join('|')));
    const quint32 sl = k->addSpotter("SL-SP1");
    QVERIFY(k->setSpottersOf(laser->id(), { sl }));
    l = hz();
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.items.join('|').contains("SL-SP1") && l.items.join('|').contains("SL-LASER won't fire"),
             qPrintable(l.items.join('|')));
    QCOMPARE(l.fixLabel, QString("Spotters…"));

    // Here: what is left is the kill, not set (their phones have one).
    k->setPhoneLapseMs(60000);
    k->setSpotterPhones({ sl });
    l = hz();
    QCOMPARE(l.state, PreshowCheck::Check);
    QCOMPARE(l.fixLabel, QString("Hazard Buttons…"));
    // Set on a device that isn't here: worse than none.
    DeskRecord::Binding b;
    b.identity = "midi:APC MINI";
    b.device = "APC MINI";
    b.plugin = "MIDI";
    b.channel = 5;
    b.control = "Note 5, MIDI ch 1";
    QVERIFY(m_doc->deskRecord()->setBinding(DeskRecord::HazardKill, b));
    QCOMPARE(hz().state, PreshowCheck::NotReady);
    m_doc->deskRecord()->setBinding(DeskRecord::HazardKill, DeskRecord::Binding());

    // Locked out: said over the rest, and unlocked from here, still disarmed.
    k->setHazardLockout(true);
    l = hz();
    QCOMPARE(l.state, PreshowCheck::NotReady);
    QVERIFY2(l.text.startsWith("LOCKED OUT"), qPrintable(l.text));
    page.fixButton("hazards")->click();
    QVERIFY(!k->hazardsLockedOut());
    QVERIFY(!k->anyHazardArmed());

    // The phone goes with the page open: said, without a Check Again.
    page.show();
    k->setSpotterPhones({});
    QTRY_COMPARE(page.line("hazards").state, PreshowCheck::NotReady);
    // It never keeps the show out of Operate.
    bool went = false;
    page.offerOperate([&went]() { went = true; });
    QVERIFY(page.goOperateButton()->isEnabled());
    page.goOperateButton()->click();
    QTRY_VERIFY(went);
    stub->m_targetAnswer = QLCIOPlugin::AnswerUnknown;
}

void PreshowCheck_Test::videoScreens()
{
    // No clip with a screen of its own: no line about it.
    Video *video = new Video(m_doc);
    video->setName("Backdrop");
    QVERIFY(m_doc->addFunction(video));
    PreshowCheck page(m_doc);
    const auto shown = [&page]() {
        for (const PreshowCheck::Line &l : page.lines())
            if (l.key == QLatin1String("videoscreens"))
                return true;
        return false;
    };
    QVERIFY(!shown());
    video->setScreen(QGuiApplication::screens().count());
    page.refresh();
    QVERIFY(shown());
    QCOMPARE(page.line("videoscreens").state, PreshowCheck::NotReady);
    QVERIFY(page.line("videoscreens").items.join(" ").contains("Backdrop: Screen"));
    m_doc->deleteFunction(video->id());
}

void PreshowCheck_Test::readinessFooter()
{
    PreshowCheck page(m_doc);
    QCOMPARE(page.line("readiness").state, PreshowCheck::Ready);
    ShowStatus::instance()->setStatus("simpledesk.held", ShowStatus::Error, "Simple Desk holds 3 channels");
    QTRY_COMPARE(page.line("readiness").state, PreshowCheck::NotReady);
    QCOMPARE(page.line("readiness").items, QStringList() << "Simple Desk holds 3 channels");
    page.fixButton("readiness")->click();
    QTRY_VERIFY(page.findChild<ShowStatusDialog *>() != nullptr);
    // Covered by its own line, not this one.
    ShowStatus::instance()->clearStatus("simpledesk.held");
    ShowStatus::instance()->setStatus("input.devices", ShowStatus::Warning, "A controller is away");
    QTRY_COMPARE(page.line("readiness").state, PreshowCheck::Ready);
}

void PreshowCheck_Test::neverColourAlone()
{
    s_calls.autosaveOn = false;
    PreshowCheck page(m_doc);
    QVERIFY(page.lines().count() >= 10);
    for (const PreshowCheck::Line &l : page.lines())
    {
        QLabel *state = page.stateLabel(l.key);
        QVERIFY(state != nullptr);
        QVERIFY2(state->text().contains(PreshowCheck::stateSymbol(l.state))
                 && state->text().contains(PreshowCheck::stateWord(l.state)), qPrintable(l.key));
        QVERIFY2(!l.text.isEmpty(), qPrintable(l.key + " says nothing"));
    }
    QVERIFY2(page.summary()->text().startsWith("✕ Not ready"), qPrintable(page.summary()->text()));
    QCOMPARE(page.line("walk").state, PreshowCheck::ByHand);
    page.fixButton("walk")->click();
    QCOMPARE(s_calls.quickFocus, 1);
    QVERIFY(page.checklistButton() != nullptr);
    QCOMPARE(page.property("helpTopic").toString(), QString("dress-rehearsal.md"));
}

void PreshowCheck_Test::reviewPanelOpensIt()
{
    ShowReviewPanel panel(m_doc);
    QPushButton *open = panel.findChild<QPushButton *>("showReviewPreshow");
    QVERIFY(open != nullptr);
    open->click();
    PreshowCheck *page = panel.findChild<PreshowCheck *>();
    QVERIFY(page != nullptr);
    QVERIFY(page->isVisible());
    page->close();
}

namespace
{
/* A front light thrown onto a cyc in two cues (PWR-12, whose Fix goes to
   the cue's layer). Returns the cue ids. */
QList<quint32> backwashShow(Doc *doc)
{
    MonitorProperties *mp = doc->monitorProperties();
    mp->setGridSize(QVector3D(10, 3, 14));
    Scenery *cyc = mp->addScenery();
    cyc->setName("Cyc");
    cyc->setOriginX(5.0f);
    cyc->setOriginY(2.0f);
    Fixture *front = dimmer(doc, "Front 1", 20);
    FixturePreviewItem item;
    item.m_baseItem.m_position = QVector3D(5000.0f, 12000.0f, 6.0f);
    mp->setFixtureProperties(front->id(), item);
    FixtureRigProps rp = mp->fixtureRigProps(front->id());
    rp.fixedAim = true;
    rp.panZeroDir = 180;
    rp.aimDown = 20;
    mp->setFixtureRigProps(front->id(), rp);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setValue(255);
    full->setName("Full");
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 lid = st->addCueList(st->addProduction("Show"), "Act 1");
    QList<quint32> cues { st->addCue(lid, -1, "One") };
    cues << st->addCue(lid, 0, "Two");
    for (quint32 c : cues)
    {
        ShowTree::Target t;
        t.fixtures = { front->id() };
        const quint32 layer = st->addLayer(c, t);
        ShowTree::Look d;
        d.key = ShowTree::KeyDimmer;
        d.palettes = { full->id() };
        st->setLayerLook(c, layer, d);
    }
    return cues;
}
}

void PreshowCheck_Test::fixOnAGoneCueSaysSo()
{
    const QList<quint32> cues = backwashShow(m_doc);
    // The place is still there: not gone (a layer of the cue, here).
    QVERIFY(ShowReviewPanel::gonePlace(m_doc, "cue", QVariantList() << cues.first()).isEmpty());
    const quint32 layer = m_doc->showTree()->cue(cues.first())->layers.first().id;
    QVERIFY(ShowReviewPanel::gonePlace(m_doc, "cue", QVariantList() << layer).isEmpty());

    bool jumped = false;
    ShowReviewPanel::setJumper([&jumped](QWidget *, const QString &, const QVariantList &) {
        jumped = true;
        return true;
    });
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("PWR-12"));
    // Both cues deleted after the check: Fix ▸ says the cue is gone and
    // goes nowhere.
    for (quint32 c : cues)
        QVERIFY(m_doc->showTree()->removeCue(c));
    QVERIFY(panel.selectCheck("PWR-12"));               // still listed: not re-checked
    panel.fixButton()->click();
    QVERIFY(!jumped);
    QVERIFY2(panel.summary()->text().contains("That cue is gone"), qPrintable(panel.summary()->text()));
    QVERIFY(panel.summary()->text().contains("Re-check"));
    QVERIFY(!ShowReviewPanel::gonePlace(m_doc, "cue", QVariantList() << cues.first()).isEmpty());
    QVERIFY(!ShowReviewPanel::gonePlace(m_doc, "function", QVariantList() << 4242u).isEmpty());
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

/* QLC_SHOT_DIR (the gate's --shots): the Review panel and the readiness
   dialog, where a crew looks before a show, and the page, at three sizes. */
void PreshowCheck_Test::screenshots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString tag = qEnvironmentVariable("QLC_SHOT_TAG", "after");
    shotUseDarkTheme();
    ShowStatus::instance()->setAction("outputs.problems", "Open Connections", [](QWidget *, const QVariantList &) {});
    ShowStatus::instance()->setAction("connections.universe", "Show in Connections", [](QWidget *, const QVariantList &) {});
    ShowStatus::instance()->setStatus("outputs.problems", ShowStatus::Warning, "1 network output problem",
                                      "Art-Net nodes that stopped answering.",
                                      QStringList() << "Art-Net to 172.18.2.50: not answering (universe 1)",
                                      QVariantList() << 0u);
    // A show on the night: a pad away, on battery, autosave off.
    InputDeviceNotices::Device pad;
    pad.universe = 2;
    pad.name = "DualSense Wireless Controller";
    s_calls.pads << pad;
    pad.universe = 3;
    pad.name = "Xbox Wireless Controller";
    pad.connected = true;
    s_calls.pads << pad;
    s_calls.probe.onBattery = 1;
    s_calls.probe.batteryPercent = 62;
    s_calls.probe.networkOutputs = 2;
    s_calls.autosaveOn = false;
    m_doc->showReview()->run();
    ShowReviewPanel panel(m_doc);
    panel.setFilter(ShowReviewPanel::All);
    ShowStatusDialog status;
    PreshowCheck page(m_doc);
    for (const auto &sz : kSizes)
    {
        for (QWidget *w : { static_cast<QWidget *>(&panel), static_cast<QWidget *>(&status),
                            static_cast<QWidget *>(&page) })
        {
            w->resize(sz.second);
            w->show();
        }
        QTest::qWait(40);
        QVERIFY(panel.grab().save(QStringLiteral("%1/%2-review-%3.png").arg(dir, tag, sz.first)));
        QVERIFY(status.grab().save(QStringLiteral("%1/%2-readiness-%3.png").arg(dir, tag, sz.first)));
        QVERIFY(page.grab().save(QStringLiteral("%1/%2-preshow-%3.png").arg(dir, tag, sz.first)));
    }
    // Its own size, opened: what a crew sees first.
    page.resize(page.sizeHint().expandedTo(QSize(720, 620)));
    QTest::qWait(40);
    QVERIFY(page.grab().save(QStringLiteral("%1/%2-preshow-opened.png").arg(dir, tag)));

    // Everything well: the green page.
    ShowStatus::instance()->clearStatus("outputs.problems");
    m_doc->fixtures().at(1)->setAddress(10);
    QVERIFY(patchStubOutput(m_doc));
    s_calls.pads.removeFirst();
    s_calls.probe.onBattery = 0;
    s_calls.autosaveOn = true;
    page.refresh();
    QTest::qWait(200);
    QVERIFY(page.grab().save(QStringLiteral("%1/%2-preshow-ready.png").arg(dir, tag)));

    // Two lasers, two spotters, one phone here and a node still to answer.
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter("SL-SP1"), sr = k->addSpotter("SL-SP2");
    Scene *look = new Scene(m_doc);
    for (const char *name : { "SL-LASER", "SR-LASER" })
    {
        Fixture *laser = dimmer(m_doc, name, 40 + 10 * k->hazards().size());
        laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
        k->rebuild();
        look->setValue(laser->id(), 0, 255);
        QVERIFY(k->setSpottersOf(laser->id(), { sl, sr }));
    }
    QVERIFY(m_doc->addFunction(look));
    k->setPhoneLapseMs(60000);
    k->setSpotterPhones({ sl });
    IOPluginStub *stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugin("I/O Plugin Stub"));
    stub->m_targetAnswer = QLCIOPlugin::AnswerNone;
    page.refresh();
    QTest::qWait(200);
    QVERIFY(page.grab().save(QStringLiteral("%1/%2-preshow-hazards.png").arg(dir, tag)));
    stub->m_targetAnswer = QLCIOPlugin::AnswerUnknown;

    // The gone cue, said.
    const QList<quint32> cues = backwashShow(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("PWR-12"));
    for (quint32 c : cues)
        m_doc->showTree()->removeCue(c);
    panel.fixOrSay();
    panel.resize(1024, 768);
    QTest::qWait(40);
    QVERIFY(panel.grab().save(QStringLiteral("%1/%2-review-gonecue.png").arg(dir, tag)));
}

QTEST_MAIN(PreshowCheck_Test)
