/*
  Q Light Controller Plus
  hazardviz_test.cpp

  Copyright (C) Branson Matheson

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

#include <QApplication>
#include <QImage>
#include <QTemporaryDir>
#include <QDir>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "structurestudioview.h"
#include "monitorgraphicsview.h"
#include "monitorfixtureitem.h"
#undef protected
#undef private
#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "universe.h"
#include "showtreecontroller.h"
#include "fixturevisualtraits.h"
#include "monitorproperties.h"
#include "showcontrol.h"
#include "controlmap.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "hazardviz.h"
#include "statecolours.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

#include "hazardviz_test.h"
#include "../rainbowmovers/plotplacement.h"

namespace
{
void settle()
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}
const QColor kYellow(255, 204, 0), kRed(230, 32, 32);
}

void HazardViz_Test::init()
{
    m_doc = new Doc(this);
    quint32 address = 0;
    QMap<QString, quint32> groups;
    auto add = [&](const QString &name, int behaviour) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address++);
        QVERIFY(m_doc->addFixture(f));
        f->setBehaviourSetting(behaviour);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        groups.insert(name, g->id());
    };
    add(QStringLiteral("Wash"), Fixture::LightBehaviour);
    add(QStringLiteral("CO2 jet"), Fixture::HazardBurstBehaviour);
    add(QStringLiteral("Hazer"), Fixture::HazardRunningBehaviour);
    {
        using namespace PlotPlacement;
        MonitorProperties *mp = m_doc->monitorProperties();
        standOnDeck(mp, m_doc->fixture(id("Wash")), 0.0f, 6.0f * kFoot);
        standOnDeck(mp, m_doc->fixture(id("CO2 jet")), -6.0f * kFoot, 2.0f * kFoot);
        standOnDeck(mp, m_doc->fixture(id("Hazer")), 8.0f * kFoot, 8.0f * kFoot);
    }
    auto level = [&](const QString &name, int v) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
        p->setName(name);
        p->setValue(v);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 full = level(QStringLiteral("Full"), 255), out = level(QStringLiteral("Out"), 0);
    ShowTreeController *st = m_doc->showTree();
    auto set = [&](quint32 cue, const char *who, quint32 palette) {
        ShowTree::Target t;
        t.groups << groups.value(QString::fromLatin1(who));
        QVERIFY(st->setTargetLook(cue, t, st->lookForPalette(palette)));
    };
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    const quint32 c1 = st->addCue(list, -1, QStringLiteral("Preset"));
    set(c1, "Wash", full);
    set(c1, "CO2 jet", out);
    set(c1, "Hazer", out);
    const quint32 c2 = st->addCue(list, 0, QStringLiteral("CO2 hit"));
    set(c2, "CO2 jet", full);
    const quint32 c3 = st->addCue(list, 1, QStringLiteral("Haze on"));
    set(c3, "CO2 jet", out);
    set(c3, "Hazer", full);
    const quint32 c4 = st->addCue(list, 2, QStringLiteral("Haze off"));
    set(c4, "Hazer", out);
    const ShowTree::CueList *l = st->cueList(list);
    QVERIFY(l != nullptr);
    m_chaser = qobject_cast<Chaser *>(m_doc->function(l->chaser));
    QVERIFY(m_chaser != nullptr);
    m_doc->controlMap()->setRunTabList(list);
    m_doc->outputRuleKeeper()->rebuild();
    m_doc->masterTimer()->start();
    m_doc->setMode(Doc::Operate);
}

void HazardViz_Test::cleanup()
{
    m_doc->masterTimer()->stopAllFunctions();
    m_doc->setMode(Doc::Design);
    m_doc->masterTimer()->stop();
    settle();
    delete m_doc;
    m_doc = nullptr;
}

quint32 HazardViz_Test::id(const char *name) const
{
    for (Fixture *f : m_doc->fixtures())
        if (f->name() == QLatin1String(name))
            return f->id();
    return Fixture::invalidId();
}

void HazardViz_Test::tick(int n)
{
    QTest::qWait(n * int(MasterTimer::tick()) + 40);
}

void HazardViz_Test::go()
{
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = m_chaser->id();
    m_doc->showControl()->setMainCueList(m_chaser->id());
    m_doc->showControl()->execute(r);
    tick(10);                                   // the hazard check's own frames too
}

int HazardViz_Test::ringHits(const QImage &img, const QPointF &c, qreal radius, const QColor &colour) const
{
    const qreal dpr = img.devicePixelRatio() > 0 ? img.devicePixelRatio() : 1.0;
    int hits = 0;
    for (int a = 0; a < 360; a += 10)
    {
        const QPointF at = (c + QPointF(radius * std::cos(qDegreesToRadians(qreal(a))),
                                        radius * std::sin(qDegreesToRadians(qreal(a))))) * dpr;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
            {
                const QPoint px(int(at.x()) + dx, int(at.y()) + dy);
                if (!img.rect().contains(px))
                    continue;
                const QColor p = img.pixelColor(px);
                if (qAbs(p.red() - colour.red()) < 28 && qAbs(p.green() - colour.green()) < 28
                    && qAbs(p.blue() - colour.blue()) < 28)
                {
                    ++hits;
                    dy = 2;
                    break;
                }
            }
    }
    return hits;
}

/****************************************************************************
 * Tests
 ****************************************************************************/

/* Green is only ever "nothing can come out", yellow cleared to fire, and
   every word reads on its badge, in every theme. */
void HazardViz_Test::oneColourAWord()
{
    const int was = StateColours::theme();
    for (int theme = 0; theme < 4; ++theme)
    {
        StateColours::setTheme(theme);
        QStringList words;
        for (int i = 0; i < HazardViz::LookCount; ++i)
        {
            const HazardViz::Look look = HazardViz::Look(i);
            const QString word = HazardViz::lookWord(look);
            QVERIFY2(!word.isEmpty() && !words.contains(word), qPrintable(word));
            words << word;
            const QColor fill = HazardViz::lookFill(look);
            QCOMPARE(fill == HazardViz::safeFill(), look == HazardViz::LookSafe || look == HazardViz::LookLockedOut);
            QCOMPARE(fill == HazardViz::armedFill(), look == HazardViz::LookArmed || look == HazardViz::LookReady
                                                         || look == HazardViz::LookHoldDown);
            if (fill.isValid())
                QVERIFY2(StateColours::contrast(HazardViz::lookInk(look), fill) >= 4.5, qPrintable(word));
        }
    }
    StateColours::setTheme(was);
}

void HazardViz_Test::statesFollowTheKeeperAndTheNextCue()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    HazardViz viz(m_doc);
    viz.refresh();
    const quint32 jet = id("CO2 jet"), hazer = id("Hazer"), wash = id("Wash");
    QCOMPARE(viz.hazards().size(), 2);
    QVERIFY(!viz.hazards().contains(wash));            // a light is no hazard
    QVERIFY(viz.isBurst(jet) && !viz.isBurst(hazer));

    // Before the first GO: the next cue is the preset, which fires nothing.
    QCOMPARE(viz.state(jet), HazardViz::Idle);
    QCOMPARE(viz.state(hazer), HazardViz::Idle);
    go();                                              // Preset; next is CO2 hit
    viz.refresh();
    QVERIFY2(HazardViz::nextCueHazards(m_doc) == QSet<quint32>({ jet }),
             qPrintable(QStringLiteral("running %1 current %2 standby %3")
                        .arg(m_chaser->isRunning()).arg(m_chaser->currentStepIndex())
                        .arg(m_doc->showControl()->standbyStep(m_chaser))));
    // The next cue fires the jet: its standby call is up, the Hold is not
    // down -- STANDBY, not ready, idle.
    k->updateHazardCall();
    QCOMPARE(int(k->hazardHoldCall(jet)), int(OutputRuleKeeper::CallStandby));
    QCOMPARE(viz.state(jet), HazardViz::Idle);
    // Hold pressed after the call: READY, the next cue fires it -> yellow.
    k->setHazardHold(true);
    k->updateHazardCall();
    QCOMPARE(int(k->hazardHoldCall(jet)), int(OutputRuleKeeper::CallReady));
    QVERIFY(HazardViz::readyToFire(k, jet));
    viz.refresh();
    QCOMPARE(viz.state(jet), HazardViz::Next);
    QCOMPARE(viz.state(hazer), HazardViz::Idle);
    // The cue goes: out now -> red.
    go();
    viz.refresh();
    QVERIFY(k->hazardLive(jet));
    QCOMPARE(viz.state(jet), HazardViz::Firing);
    QVERIFY(viz.age(jet) >= 0.0);
    QVERIFY(viz.animating());
    // Let go of the Hold: back to idle (the next cue, Haze on, sets it out).
    k->setHazardHold(false);
    tick(3);
    viz.refresh();
    QCOMPARE(viz.state(jet), HazardViz::Idle);
    QVERIFY(viz.age(jet) < 0.0);
    QVERIFY(!viz.animating());
}

void HazardViz_Test::aHoldDownBeforeTheCallIsNotYellow()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    HazardViz viz(m_doc);
    const quint32 jet = id("CO2 jet");
    // Taped down: the Hold is down before the call comes.
    k->setHazardHold(true);
    go();                                              // Preset; next: CO2 hit, called
    k->updateHazardCall();
    viz.refresh();
    QVERIFY(HazardViz::nextCueHazards(m_doc).contains(jet));
    QVERIFY(k->hazardHeld());
    QCOMPARE(int(k->hazardHoldCall(jet)), int(OutputRuleKeeper::CallRefused));
    QVERIFY(!HazardViz::readyToFire(k, jet));
    QCOMPARE(viz.state(jet), HazardViz::Idle);         // held, but REFUSED: no yellow
    // Let go and press again: READY -> yellow.
    k->setHazardHold(false);
    k->updateHazardCall();
    k->setHazardHold(true);
    k->updateHazardCall();
    QCOMPARE(int(k->hazardHoldCall(jet)), int(OutputRuleKeeper::CallReady));
    viz.refresh();
    QCOMPARE(viz.state(jet), HazardViz::Next);
    k->setHazardHold(false);
}

void HazardViz_Test::aRunningHazardIsYellowOnlyWhileArmed()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    HazardViz viz(m_doc);
    const quint32 hazer = id("Hazer");
    go();                                              // Preset
    k->setHazardHold(true);
    go();                                              // CO2 hit (held)
    k->setHazardHold(false);
    tick(3);
    viz.refresh();                                     // next: Haze on
    QVERIFY(HazardViz::nextCueHazards(m_doc).contains(hazer));
    QCOMPARE(viz.state(hazer), HazardViz::Idle);       // not armed
    k->armHazards();
    viz.refresh();
    QCOMPARE(viz.state(hazer), HazardViz::Next);
    go();                                              // Haze on
    viz.refresh();
    QCOMPARE(viz.state(hazer), HazardViz::Firing);
    k->killHazards();
    tick(3);
    viz.refresh();
    QCOMPARE(viz.state(hazer), HazardViz::Idle);
}

void HazardViz_Test::oneArmOfTwoIsNotYellow()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 hazer = id("Hazer");
    const quint32 one = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 two = k->addSpotter(QStringLiteral("Spotter 2"));
    QVERIFY(k->setSpottersOf(hazer, { one, two }));
    QVERIFY(k->setSpotterArmed(one, true));
    QVERIFY(!HazardViz::readyToFire(k, hazer));
    QVERIFY(k->setSpotterArmed(two, true));
    QVERIFY(HazardViz::readyToFire(k, hazer));
}

void HazardViz_Test::theViewDrawsTheColoursAndTheBurstOnlyWhileLive()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    host.resize(640, 520);
    view->resize(640, 520);
    view->setBeams(false);
    view->setPlane(StructureStudioView::Top);
    view->reload();
    host.show();
    settle();
    const quint32 jet = id("CO2 jet");
    const QPointF c = view->worldToScreen(fixtureWorldCentre(m_doc, jet));
    auto frame = [&]() { view->hazardViz()->refresh(); return view->grab().toImage(); };

    go();                                              // Preset; next: CO2 hit
    QImage img = frame();
    QVERIFY(view->hazardViz()->active());
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Idle));
    QCOMPARE(ringHits(img, c, HazardViz::kRingRadius, kYellow), 0);
    QCOMPARE(ringHits(img, c, HazardViz::kRingRadius, kRed), 0);

    k->setHazardHold(true);                            // ready, next cue fires it
    img = frame();
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Next));
    QVERIFY2(ringHits(img, c, HazardViz::kRingRadius, kYellow) > 12, "no yellow ring");
    QCOMPARE(ringHits(img, c, HazardViz::kRingRadius, kRed), 0);

    go();                                              // firing
    img = frame();
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Firing) + 16);   // the effect too
    QVERIFY2(ringHits(img, c, HazardViz::kRingRadius, kRed) > 12, "no red ring");

    // The angled view draws its plume while it is live.
    view->setPlane(StructureStudioView::Angled);
    host.update();
    img = frame();
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Firing) + 16);

    // Let go mid-cue (no "Spotter may resume"): the output drops and it is
    // CUT for the rest of its cue -- no plume, no ring, and pressed again it
    // stays off and is not yellow.
    k->setHazardHold(false);
    tick(3);
    img = frame();
    QVERIFY(k->hazardCutBySpotter(jet));
    QCOMPARE(view->hazardsDrawn().value(jet) & 16, 0);
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Idle));
    k->setHazardHold(true);
    tick(3);
    img = frame();
    QVERIFY(!k->hazardLive(jet));
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Idle));
    k->setHazardHold(false);
}

void HazardViz_Test::fixtureNamesToggle()
{
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    host.resize(800, 600);
    view->resize(800, 600);
    view->setBeams(false);
    view->setPlane(StructureStudioView::Top);
    view->reload();
    host.show();
    settle();
    QVERIFY(!view->showNames());
    (void)view->grab();
    QCOMPARE(view->drawnNameLabels().size(), 0);       // the whole rig: names only for the selected
    view->setShowNames(true);
    (void)view->grab();
    QCOMPARE(view->drawnNameLabels().size(), 3);       // wash, jet and hazer
    view->setShowNames(false);
    (void)view->grab();
    QCOMPARE(view->drawnNameLabels().size(), 0);
}

void HazardViz_Test::nothingIsPolledWhileHidden()
{
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    QVERIFY(!view->hazardViz()->active());
    host.show();
    settle();
    QVERIFY(view->hazardViz()->active());
    host.hide();
    settle();
    QVERIFY(!view->hazardViz()->active());
}

void HazardViz_Test::thePlotAlsoKnowsTheStates()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QWidget host;
    MonitorGraphicsView *plot = new MonitorGraphicsView(m_doc, &host);
    host.resize(640, 480);
    plot->resize(640, 480);
    host.show();
    settle();
    QVERIFY(plot->hazardViz()->active());
    go();
    k->setHazardHold(true);
    plot->hazardViz()->refresh();
    QCOMPARE(plot->hazardViz()->state(id("CO2 jet")), HazardViz::Next);
    go();
    plot->hazardViz()->refresh();
    QCOMPARE(plot->hazardViz()->state(id("CO2 jet")), HazardViz::Firing);
    (void)plot->grab();                                 // the foreground draws without trouble
    host.hide();
    settle();
    QVERIFY(!plot->hazardViz()->active());
}

void HazardViz_Test::designDrawsTheCueMarkedSafe()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Design);
    const quint32 jet = id("CO2 jet"), hazer = id("Hazer");
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    MonitorGraphicsView *plot = new MonitorGraphicsView(m_doc, &host);
    host.resize(1280, 520);
    view->resize(640, 520);
    plot->setGeometry(640, 0, 640, 520);
    view->setBeams(false);
    view->setPlane(StructureStudioView::Top);
    view->reload();
    host.show();
    settle();
    k->armHazards();                                   // armed, and still only a picture
    k->setHazardHold(true);
    go();                                              // Preset
    go();                                              // CO2 hit
    k->updateHazardPicture();
    view->hazardViz()->refresh();
    plot->hazardViz()->refresh();
    QVERIFY(!k->hazardLive(jet));
    QCOMPARE(int(uchar(m_doc->fixture(jet)->channelValues().at(0))), 0);
    QCOMPARE(view->hazardViz()->state(jet), HazardViz::Preview);
    QCOMPARE(plot->hazardViz()->state(jet), HazardViz::Preview);
    QCOMPARE(view->hazardViz()->state(hazer), HazardViz::Idle);
    QVERIFY(!view->hazardViz()->animating());          // a still picture
    for (int plane : { int(StructureStudioView::Top), int(StructureStudioView::Angled) })
    {
        view->setPlane(StructureStudioView::Plane(plane));
        view->reload();
        const QImage img = view->grab().toImage();
        QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Preview));
        const QPointF c = view->worldToScreen(fixtureWorldCentre(m_doc, jet));
        QCOMPARE(ringHits(img, c, HazardViz::kRingRadius, kRed), 0);
    }
    // The same rig a picture goes by the cue's values, and only the hazard's.
    QCOMPARE(int(uchar(view->pictureValues(m_doc->fixture(jet)).at(0))), 255);
    (void)plot->grab();
    // Its item hidden (behind a structure's count): still marked; its layer hidden: not.
    plot->addFixture(jet);
    MonitorFixtureItem *item = plot->m_fixtures.value(jet);
    QVERIFY(item != nullptr);
    item->setVisible(false);
    QVERIFY(plot->hazardMarkedWhileHidden(jet));
    QVERIFY(!plot->hazardMarkedWhileHidden(hazer));    // the cue sets it out: nothing to say
    MonitorProperties *mp = m_doc->monitorProperties();
    mp->setLayerVisible(mp->fixtureLayer(jet), false);
    QVERIFY(!plot->hazardMarkedWhileHidden(jet));
    k->setHazardHold(false);
}

void HazardViz_Test::rehearsalOutlinesWhatWasHeld()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    m_doc->setRehearsalMode(true);
    const quint32 jet = id("CO2 jet");
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    host.resize(640, 520);
    view->resize(640, 520);
    view->reload();
    host.show();
    settle();
    go();                                              // Preset
    go();                                              // CO2 hit, nobody holding
    k->updateHazardPicture();
    view->hazardViz()->refresh();
    QVERIFY(!k->hazardLive(jet));
    QCOMPARE(view->hazardViz()->state(jet), HazardViz::Skipped);
    (void)view->grab();
    QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Skipped));
    QCOMPARE(int(uchar(view->pictureValues(m_doc->fixture(jet)).at(0))), 0);
    // Operate shows only what goes out.
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Operate);
    k->updateHazardPicture();
    view->hazardViz()->refresh();
    QVERIFY(view->hazardViz()->state(jet) != HazardViz::Skipped);
}

void HazardViz_Test::aDryRunIsDrawn()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 jet = id("CO2 jet");
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    host.resize(640, 520);
    view->resize(640, 520);
    view->reload();
    host.show();
    settle();
    for (const bool rehearsal : { true, false })
    {
        if (rehearsal)
            m_doc->setRehearsalMode(true);
        else
        {
            m_doc->setMode(Doc::Operate);
            QVERIFY(k->setFiringNow(jet, OutputRuleKeeper::Firing::Dry));
        }
        go();                                          // Preset
        k->updateHazardCall();
        k->setHazardHold(true);
        go();                                          // CO2 hit, held
        view->hazardViz()->refresh();
        QVERIFY(!k->hazardLive(jet) && k->hazardDryRunning(jet));
        QCOMPARE(view->hazardViz()->state(jet), HazardViz::Dry);
        QVERIFY(view->hazardViz()->age(jet) >= 0.0);   // it moves, as a real one's
        (void)view->grab();
        QCOMPARE(view->hazardsDrawn().value(jet), int(HazardViz::Dry));
        QVERIFY(uchar(view->pictureValues(m_doc->fixture(jet)).at(0)) > 0);
        QCOMPARE(int(uchar(m_doc->fixture(jet)->channelValues().at(0))), 0);
        k->setHazardHold(false);
        view->hazardViz()->refresh();
        QVERIFY(view->hazardViz()->state(jet) != HazardViz::Dry);
        m_doc->setMode(Doc::Design);
        m_chaser->stop(FunctionParent::master());
        settle();
    }
}

void HazardViz_Test::nobodyOnItsListIsSaid()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 jet = id("CO2 jet"), hazer = id("Hazer");
    QWidget host;
    StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
    host.resize(640, 520);
    view->resize(640, 520);
    view->reload();
    host.show();
    settle();
    QVERIFY(k->setSpottersOf(jet, {}));
    k->rebuild();
    for (bool design : { false, true })
    {
        m_doc->setMode(design ? Doc::Design : Doc::Operate);
        view->hazardViz()->refresh();
        (void)view->grab();
        QVERIFY(view->hazardViz()->hasNoSpotter(jet) && !view->hazardViz()->hasNoSpotter(hazer));
        QCOMPARE(view->hazardsDrawn().value(jet) & 32, 32);
        QCOMPARE(view->hazardsDrawn().value(hazer) & 32, 0);
    }
}

void HazardViz_Test::theTagKeepsItsSizeAndItsWord()
{
    auto ink = [](HazardViz::State s, qreal zoom, QRectF *where) {
        QImage img(400, 300, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.scale(zoom, zoom);
        *where = HazardViz::drawTag(p, QPointF(200, 100) / zoom, s, HazardViz::kRingRadius / zoom);
        p.end();
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                n += qAlpha(img.pixel(x, y)) > 0;
        return n;
    };
    QRectF one, four, held;
    QVERIFY(ink(HazardViz::Preview, 1.0, &one) > 100);
    QVERIFY(ink(HazardViz::Preview, 4.0, &four) > 100);
    QVERIFY2(qAbs(one.width() - four.width()) < 2 && qAbs(one.height() - four.height()) < 2,
             "the tag grows with the zoom");
    QVERIFY(one.top() > 100);                          // under the ring, not over the unit
    QVERIFY(ink(HazardViz::Skipped, 1.0, &held) > 50);
    QVERIFY(ink(HazardViz::Dry, 1.0, &held) > 50);
    // Green is for what can't come out; a skipped one is no such promise.
    QVERIFY(HazardViz::stateColour(HazardViz::Skipped) != HazardViz::stateColour(HazardViz::Dry));
    QCOMPARE(ink(HazardViz::Firing, 1.0, &held), 0);
    QCOMPARE(ink(HazardViz::Idle, 1.0, &held), 0);
}

/* The pool's --shots (QLC_SHOT_DIR): the rig with a hazard ready (yellow) and
   firing (red), flat and angled, at the three sizes. */
void HazardViz_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("no QLC_SHOT_DIR");
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        QWidget host;
        StructureStudioView *view = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &host);
        host.resize(sz);
        view->resize(sz);
        view->setShowNames(true);
        view->setAmbient(1.0);
        host.show();
        settle();
        for (int plane : { int(StructureStudioView::Top), int(StructureStudioView::Angled) })
        {
            view->setPlane(StructureStudioView::Plane(plane));
            view->reload();
            const QString base = QDir(dir).filePath(QStringLiteral("hazard-%1x%2-%3").arg(sz.width()).arg(sz.height()).arg(plane == StructureStudioView::Top ? "top" : "angled"));
            k->setHazardHold(false);
            k->killHazards();
            m_doc->masterTimer()->stopAllFunctions();
            tick(5);
            go();                                  // Preset
            view->hazardViz()->refresh();
            view->grab().save(base + "-idle.png");
            k->setHazardHold(true);
            view->hazardViz()->refresh();
            view->grab().save(base + "-next.png");
            go();                                  // CO2 hit
            view->hazardViz()->refresh();
            view->grab().save(base + "-firing.png");
            // The hazer: armed, then running.
            k->setHazardHold(false);
            tick(3);
            k->armHazards();
            view->hazardViz()->refresh();
            view->grab().save(base + "-haze-next.png");
            go();                                  // Haze on
            view->hazardViz()->refresh();
            view->grab().save(base + "-haze.png");
            k->killHazards();
        }
    }
}

int main(int argc, char **argv)
{
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    HazardViz_Test test;
    return QTest::qExec(&test, argc, argv);
}
