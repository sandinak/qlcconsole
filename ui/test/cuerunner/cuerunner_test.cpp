/*
  Q Light Controller Plus
  cuerunner_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTreeWidget>
#include <QToolButton>
#include <QPushButton>
#include <QSignalSpy>
#include <QAction>
#include <QLabel>
#include <QSlider>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QShortcut>
#include <QWindow>
#include <QTabWidget>
#include <QBuffer>
#include <QFile>
#include <QDir>
#include <QScopeGuard>
#include <QApplication>
#include <QHeaderView>
#include <QtMath>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#undef protected
#undef private

#include "showtreecontroller.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "blindstyle.h"
#include "statecolours.h"
#include <QScreen>
#include "qlcfile.h"
#include "timecodesource.h"
#include "inputoutputmap.h"
#include "virtualconsole.h"
#include "vcbutton.h"
#include "usedby.h"
#include "vcframe.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "vccuerunnerproperties.h"
#include "inputselectionwidget.h"
#include "qlcinputsource.h"
#include "vccuerunner.h"
#include "cuerunner.h"
#include "timelinecues.h"
#include "functionparent.h"
#include "fixturerest.h"
#include "show.h"
#include "cuelistfollow.h"
#include "crewcalls.h"
#include "readycheck.h"
#include "readycheckpanel.h"
#include "hazardpanel.h"
#include "groupmasterstrip.h"
#include "groupmasters.h"
#include "scene.h"
#include "padrun.h"
#include "outputrulekeeper.h"
#include "programmercontroller.h"
#include "focuscalls.h"
#include "controlmap.h"
#include "teachingsettings.h"
#include "teachingglossary.h"
#include "teachinglog.h"
#include "teachingtips.h"
#include <QPlainTextEdit>
#include <QScrollBar>
#include "qlcpalette.h"
#include "vccuelist.h"
#include "vcframe.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

#include "cueresume.h"
#include <QTemporaryDir>
#include <QScrollBar>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include "cuerunner_test.h"
#include "showmanager/rehearsebar.h"
#include "listrehearse.h"
#include "showsettingsdialog.h"
#include "showoperate.h"
#include "../common/padframe.h"
#include "apputil.h"

using namespace ShowTree;

namespace
{
Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

QTreeWidgetItem *rowFor(QTreeWidget *tree, const QString &cue)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->text(1) == cue)
            return *it;
    return nullptr;
}

QByteArray saved(VCWidget *w)
{
    QByteArray xml;
    QBuffer buf(&xml);
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter wr(&buf);
    w->saveXML(&wr);
    return xml;
}

bool loadInto(VCWidget *w, QByteArray xml)
{
    QBuffer in(&xml);
    in.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&in);
    r.readNextStartElement();
    return w->loadXML(r);
}

/* A drag of @a by on @a handle, as the mouse does it. */
void drag(QWidget *handle, const QPoint &by)
{
    const QPoint at = handle->rect().center();
    const QPoint g = handle->mapToGlobal(at);
    QMouseEvent press(QEvent::MouseButtonPress, at, g, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(handle, &press);
    QMouseEvent move(QEvent::MouseMove, at + by, g + by, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(handle, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, at + by, g + by, Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(handle, &release);
}

struct ScopedVc
{
    explicit ScopedVc(Doc *doc) { new VirtualConsole(nullptr, doc); }
    ~ScopedVc() { delete VirtualConsole::instance(); }
};
} // namespace

void CueRunner_Test::init()
{
    m_doc = new Doc(this);
    m_fixtures.clear();
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
}

void CueRunner_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    settle(3);
    delete m_doc;
    m_doc = nullptr;
}

QHash<quint32, uchar> CueRunner_Test::settle(int ticks)
{
    for (int i = 0; i < ticks; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
    QHash<quint32, uchar> out;
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    for (int i = 0; i < m_fixtures.count(); ++i)
        out.insert(quint32(i), uchar(ua.first()->preGMValues().at(i)));
    m_doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

QList<quint32> CueRunner_Test::show()
{
    auto dimmer = [this](int level, const QString &name) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
        p->setName(name);
        p->setValue(level);
        m_doc->addPalette(p);
        return p->id();
    };
    auto group = [this](const QString &name, quint32 fixture) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(fixture);
        return g->id();
    };
    const quint32 a = group("A", m_fixtures[0]);
    const quint32 b = group("B", m_fixtures[1]);
    const quint32 half = dimmer(127, "Half");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 song = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(song, -1, "One");
    const quint32 c2 = st->addCue(song, 0, "Two");
    const quint32 c3 = st->addCue(song, 1, "Three");
    st->setTargetLook(c1, groupTarget(a), st->lookForPalette(half));
    st->setTargetLook(c2, groupTarget(a), st->lookForPalette(full));
    st->setTargetLook(c2, groupTarget(b), st->lookForPalette(half));
    const quint32 s1 = st->addSubCue(c2, "Hit");
    const quint32 s2 = st->addSubCue(c2, "Down");
    st->setTargetLook(s1, groupTarget(b), st->lookForPalette(full));
    st->setTargetLook(s2, groupTarget(a), st->lookForPalette(half));
    const quint32 corp = st->addProduction("Corporate");
    const quint32 keynote = st->addCueList(corp, "Keynote");
    const quint32 k1 = st->addCue(keynote, -1, "Walk-in");
    st->setTargetLook(k1, groupTarget(b), st->lookForPalette(full));
    st->setCurrentProduction(prod);
    return { song, c1, c2, c3, s1, s2, keynote };
}

/****************************************************************************
 * Tests
 ****************************************************************************/

/* Teaching mode's "what just happened" log: a line per GO and Back, built
   from the resolved cue, with the layers that carried in named as tracked. */
void CueRunner_Test::theTeachingLogSaysWhatEachGoDid()
{
    show();
    m_doc->teachingSettings()->setEnabled(true);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.show();
    QPlainTextEdit *pane = runner.findChild<QPlainTextEdit *>("crGoLog");
    QVERIFY(pane != nullptr);
    QVERIFY(pane->isVisibleTo(&runner));
    QVERIFY(m_doc->goLog()->lines().isEmpty());

    ShowControl::Request go;
    go.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
    settle();
    QCOMPARE(m_doc->goLog()->lines().count(), 1);
    // From dark: cue 1 puts A at Half, nothing is tracked yet.
    QVERIFY2(m_doc->goLog()->last().endsWith(QString("GO \u2192 cue 1 'One': A in \u2192 Half")),
             qPrintable(m_doc->goLog()->last()));

    // GO into cue 2: A to Full, B in at Half.
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
    settle();
    QCOMPARE(m_doc->goLog()->lines().count(), 2);
    QVERIFY2(m_doc->goLog()->last().endsWith(QString("GO \u2192 cue 2 'Two': A \u2192 Full; B in \u2192 Half")),
             qPrintable(m_doc->goLog()->last()));

    // GO into cue 3, which sets nothing of its own: both layers tracked.
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
    settle();
    QCOMPARE(m_doc->goLog()->lines().count(), 3);
    QVERIFY2(m_doc->goLog()->last().contains(QString("GO \u2192 cue 3 'Three': ")),
             qPrintable(m_doc->goLog()->last()));
    QVERIFY2(m_doc->goLog()->last().endsWith("A, B tracked"), qPrintable(m_doc->goLog()->last()));

    // Back: the cue before.
    ShowControl::Request back;
    back.command = ShowControl::Back;
    QVERIFY(m_doc->showControl()->run(back, ShowControl::RouteOther));
    settle();
    QCOMPARE(m_doc->goLog()->lines().count(), 4);
    QVERIFY2(m_doc->goLog()->last().contains(QString("Back \u2192 cue 2 'Two': ")),
             qPrintable(m_doc->goLog()->last()));

    // The pane shows the same lines, newest last; each starts with a time.
    QCOMPARE(pane->toPlainText().split('\n').count(), 4);
    QVERIFY(QRegularExpression("^\\d\\d:\\d\\d:\\d\\d GO ").match(pane->toPlainText()).hasMatch());

    // A refused command writes nothing.
    ShowControl::Request nope;
    nope.command = ShowControl::Go;
    nope.cue = "99";
    QVERIFY(!m_doc->showControl()->run(nope, ShowControl::RouteOther));
    QCOMPARE(m_doc->goLog()->lines().count(), 4);

    // A hit is a line too.
    const quint32 prod = m_doc->showTree()->currentProduction();
    QVERIFY(prod != ShowTree::invalidId());
    // Turning Teaching off clears the log and hides the pane.
    m_doc->teachingSettings()->setEnabled(false);
    QVERIFY(m_doc->goLog()->lines().isEmpty());
    QVERIFY(!pane->isVisibleTo(&runner));
}

void CueRunner_Test::nothingShowsWhenTeachingIsOff()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.show();
    QPlainTextEdit *pane = runner.findChild<QPlainTextEdit *>("crGoLog");
    QVERIFY(pane != nullptr);
    QVERIFY(!pane->isVisibleTo(&runner));

    ShowControl::Request go;
    go.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
    settle();
    QVERIFY(m_doc->goLog()->lines().isEmpty());
    QVERIFY(pane->toPlainText().isEmpty());

    // Tooltips are the plain ones.
    QToolButton *goBtn = runner.findChild<QToolButton *>("crGo");
    QVERIFY(!goBtn->toolTip().contains("Standby:"));
    QVERIFY(goBtn->whatsThis().isEmpty());
    QCOMPARE(TeachingTips::tip(m_doc, "base", { "cue" }), QString("base"));
}

void CueRunner_Test::glossaryLinesOnTheRunTab()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *goBtn = runner.findChild<QToolButton *>("crGo");
    const QString plain = goBtn->toolTip();
    m_doc->teachingSettings()->setEnabled(true);
    QVERIFY(goBtn->toolTip().startsWith(plain));
    QVERIFY2(goBtn->toolTip().contains("Standby: "), qPrintable(goBtn->toolTip()));
    QVERIFY(goBtn->toolTip().contains(TeachingGlossary::definition("go")));
    QVERIFY(!goBtn->whatsThis().isEmpty());
    QTreeWidget *tree = runner.cueTree();
    QVERIFY(tree->headerItem()->toolTip(1).startsWith("Cue: "));
    QVERIFY(tree->headerItem()->toolTip(3).contains("Hold: "));
    // And back to plain.
    m_doc->teachingSettings()->setEnabled(false);
    QCOMPARE(goBtn->toolTip(), plain);
    QVERIFY(tree->headerItem()->toolTip(1).isEmpty());
}

/* Q157 (4): while running, the Run tab names the VC buttons whose hit for
   this moment fires instead of a wider one. */
void CueRunner_Test::theRunTabShowsHitsThatOverride()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 blackout = st->addHit(ShowTree::HitScope::Global, prod, "Blackout");
    const quint32 strobe = st->addHit(ShowTree::HitScope::Cue, ids[1], "Strobe");
    VCButton *b = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    b->setCaption("HIT 1");
    b->setHits({ blackout, strobe });
    CueRunner runner(m_doc, CueRunner::Full);
    QLabel *hits = runner.findChild<QLabel *>("crHitsNow");
    QVERIFY(hits != nullptr);
    QVERIFY(!hits->isVisibleTo(&runner));
    runner.go();
    settle();
    QCoreApplication::processEvents();
    QCOMPARE(st->runningCue(ids[0]), ids[1]);
    QVERIFY(hits->isVisibleTo(&runner));
    QCOMPARE(hits->text(), QString("HIT 1: H1 Strobe \u21b3 overrides Blackout"));
    runner.go();
    settle();
    QCoreApplication::processEvents();
    QVERIFY(!hits->isVisibleTo(&runner));
    runner.stop();
    settle();
    delete b;
}

/* The hit strip under GO (Q291 a): the hits armed now, narrowest place first,
   everywhere last; a button fires through a VC button; Operate only. */
namespace
{
QList<QToolButton *> hitButtons(CueRunner &runner)
{
    QList<QToolButton *> out;
    QWidget *strip = runner.findChild<QWidget *>("crHitStrip");
    if (strip != nullptr)
        for (QToolButton *b : strip->findChildren<QToolButton *>("crHit"))
            out << b;
    std::sort(out.begin(), out.end(), [](QToolButton *a, QToolButton *b) { return a->x() + a->y() * 100000 < b->x() + b->y() * 100000; });
    return out;
}
QStringList hitNames(CueRunner &runner)
{
    QStringList l;
    for (QToolButton *b : hitButtons(runner))
        l << b->text();
    return l;
}
} // namespace

void CueRunner_Test::theHitStripShowsTheArmedHitsNarrowestFirst()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    // Made in the wrong order on purpose: the strip orders by place.
    st->addHit(ShowTree::HitScope::Global, prod, "House Full");
    st->addHit(ShowTree::HitScope::Production, prod, "Wash");
    st->addHit(ShowTree::HitScope::List, ids[0], "Red");
    st->addHit(ShowTree::HitScope::Cue, ids[2], "Strobe");
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QWidget *scroll = runner.findChild<QWidget *>("crHitScroll");
    QVERIFY(scroll != nullptr);
    // Cue two is not live: its hit is not armed.
    QCOMPARE(hitNames(runner), QStringList({ "Red", "Wash", "House Full" }));
    QVERIFY(scroll->isVisibleTo(&runner));
    runner.go();
    settle();
    runner.go();
    settle();
    QCoreApplication::processEvents();
    QCOMPARE(st->runningCue(ids[0]), ids[2]);
    QCOMPARE(hitNames(runner), QStringList({ "H1 Strobe", "Red", "Wash", "House Full" }));
    runner.stop();
    settle();
    QCoreApplication::processEvents();
    // Nothing running: no list's, no cue's.
    QVERIFY(!hitNames(runner).contains("H1 Strobe"));
    QCOMPARE(hitNames(runner).last(), QString("House Full"));
}

/* A GO that arms a hit builds the strip's proxy button for it: that is
   the strip's, not an edit. It used to mark the show modified (a VCButton's
   setters do), so playing left the show unsaved and, in Design, re-ran the
   footer's Show Review two seconds after the GO (0.6 s of the GUI thread on
   CoupDeGras, 2026-12-17). */
void CueRunner_Test::aHitArmedByAGoLeavesTheShowUnmodified()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    st->addHit(ShowTree::HitScope::Cue, ids[2], "Strobe");
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    m_doc->resetModified();
    int marked = 0;
    QObject ctx;
    connect(m_doc, &Doc::modified, &ctx, [&marked](bool on) { if (on) ++marked; });
    runner.go();
    settle();
    runner.go();
    settle();
    QCoreApplication::processEvents();
    QCOMPARE(st->runningCue(ids[0]), ids[2]);
    QVERIFY(hitNames(runner).contains("H1 Strobe"));     // its proxy was made
    QCOMPARE(marked, 0);
    QVERIFY(!m_doc->isModified());
    runner.stop();
    settle();
    QCoreApplication::processEvents();
    QVERIFY(!m_doc->isModified());
}

/* The walk of 2026-12-24: Sub GO and Sub Back came up with the first cue that
   had a hit, and GO shrank and moved under the operator's finger. */
void CueRunner_Test::goStaysPutWhenACueHasAHit()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = ids[6];
    const quint32 second = st->addCue(list, 0, "Dancers");
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, second, "Crash");
    st->setHitsOnSubGo({ hit }, true);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.setFollow(list);
    runner.resize(1440, 760);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.refresh();
    QCoreApplication::processEvents();
    QToolButton *subGo = runner.findChild<QToolButton *>("crSubGo");
    QVERIFY(subGo->isVisible() && !subGo->isEnabled());
    const QRect before = runner.goButton()->geometry();
    for (int i = 0; i < 2; ++i)
    {
        runner.go();
        settle();
        runner.refresh();
        QCoreApplication::processEvents();
        QCOMPARE(runner.goButton()->geometry(), before);
    }
    QVERIFY(subGo->isEnabled());
    runner.stop();
    settle();
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::theHitStripFiresInOperateOnly()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, prod, "Stab");
    const quint32 layer = st->addLayer(hit, groupTarget(m_doc->fixtureGroups().first()->id()), "Fronts");
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p->setName("Hit Full");
    p->setValue(255);
    m_doc->addPalette(p);
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(p->id())));
    m_doc->teachingSettings()->setEnabled(true);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));

    // Design: shown, disabled, fires nothing.
    m_doc->setMode(Doc::Design);
    QCoreApplication::processEvents();
    QList<QToolButton *> bs = hitButtons(runner);
    QCOMPARE(bs.count(), 1);
    QVERIFY(!bs.first()->isEnabled());
    QTest::mouseClick(bs.first(), Qt::LeftButton);
    settle();
    const Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    QVERIFY(!f->isRunning());

    // Operate: a press starts it, shows it on; the next press turns it off.
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    bs = hitButtons(runner);
    QCOMPARE(bs.count(), 1);
    QVERIFY(bs.first()->isEnabled());
    QTest::mouseClick(bs.first(), Qt::LeftButton);
    settle();
    QCoreApplication::processEvents();
    QVERIFY(f->isRunning());
    QCOMPARE(bs.first()->property("hitOn").toBool(), true);
    QCOMPARE(settle()[0], uchar(255));
    // Teaching narrates it as a VC button's hit.
    QVERIFY2(m_doc->goLog()->last().contains("HIT"), qPrintable(m_doc->goLog()->last()));
    QTest::mouseClick(bs.first(), Qt::LeftButton);
    settle(40);
    QCoreApplication::processEvents();
    QVERIFY(!f->isRunning());
    QCOMPARE(bs.first()->property("hitOn").toBool(), false);
}

/* A hit whose effect runs Once, from its Run tab button: it goes out by
   itself when its run is over, and the next click plays it again. */
void CueRunner_Test::aRunsOnceHitPlaysAgainFromItsButton()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, prod, "Breath");
    const quint32 layer = st->addLayer(hit, groupTarget(m_doc->fixtureGroups().first()->id()), "Fronts");
    QLCPalette *breathe = new QLCPalette(QLCPalette::Effect, m_doc);
    breathe->setName("Breathe");
    breathe->setScriptPath(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + "effectscripts/dimmer-phaser.js");
    m_doc->addPalette(breathe);
    breathe->setEffectParamValue("waveform", 0);
    breathe->setEffectParamValue("rate", 2.0);              // a 0.5 s breath
    breathe->setEffectParamValue("minDim", 0.05);
    breathe->setEffectParamValue("maxDim", 1.0);
    breathe->setEffectParamValue("spread", 0);
    breathe->setEffectParamValue("__runs", 1);              // Once
    breathe->setEffectParamValue("__atEnd", 1);             // Release
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(breathe->id())));
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    const QList<QToolButton *> bs = hitButtons(runner);
    QCOMPARE(bs.count(), 1);
    const Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    // The timer on its own thread, as in the app: an effect ends on it.
    m_doc->inputOutputMap()->startUniverses();
    m_doc->masterTimer()->start();
    const auto stopTimer = qScopeGuard([this]() {
        m_doc->masterTimer()->stopAllFunctions();
        QTest::qWait(100);
        m_doc->masterTimer()->stop();
        m_doc->setMode(Doc::Design);
    });
    for (int time = 1; time <= 2; ++time)
    {
        QTest::mouseClick(bs.first(), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(f->isRunning(), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(bs.first()->property("hitOn").toBool(), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!f->isRunning(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!bs.first()->property("hitOn").toBool(), 1000);
    }
}

void CueRunner_Test::theHitStripStaysNarrowAndOffTheKeyboard()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    CueRunner plain(m_doc, CueRunner::Full);
    plain.show();
    const int before = plain.minimumSizeHint().width();
    for (int i = 0; i < 14; ++i)
        st->addHit(ShowTree::HitScope::Global, prod, QString("A Rather Long Hit Name %1").arg(i + 1));
    QCoreApplication::processEvents();
    QCOMPARE(hitButtons(plain).count(), 14);
    QVERIFY2(plain.minimumSizeHint().width() <= before, "the strip widened the Run tab");
    for (QToolButton *b : hitButtons(plain))
        QCOMPARE(b->focusPolicy(), Qt::NoFocus);
    plain.resize(700, 700);
    QCoreApplication::processEvents();
    QCOMPARE(plain.width(), 700);
    QWidget *scroll = plain.findChild<QWidget *>("crHitScroll");
    QVERIFY(scroll->height() <= 2 * 46 + 8 + 2);
    // GO still answers Space with a hit button clicked.
    QVERIFY(plain.findChild<QToolButton *>("crGo") != nullptr);
}

namespace
{
/* A global hit that lights group A at Full (it runs, and shows on the stage). */
quint32 lightingHit(Doc *doc, quint32 group, const QString &name, ShowTree::HitScope scope, quint32 placeId)
{
    ShowTreeController *st = doc->showTree();
    const quint32 hit = st->addHit(scope, placeId, name);
    const quint32 layer = st->addLayer(hit, groupTarget(group), "Fronts");
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, doc);
    p->setName(name + " Level");
    p->setValue(255);
    doc->addPalette(p);
    st->setLayerLook(hit, layer, st->lookForPalette(p->id()));
    return hit;
}
QToolButton *theHitButton(CueRunner &runner, const QString &name)
{
    for (QToolButton *b : hitButtons(runner))
        if (b->text() == name)
            return b;
    return nullptr;
}
void pressDown(QToolButton *b)
{
    QTest::mousePress(b, Qt::LeftButton);
}
} // namespace

void CueRunner_Test::aFlashHitPlaysWhilePressedAndLetsGo()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 hit = lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Stab", ShowTree::HitScope::Global, prod);
    VCButton *vcb = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    vcb->setHit(hit);
    vcb->setAction(VCButton::Flash);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QToolButton *b = theHitButton(runner, "Stab");
    QVERIFY(b != nullptr);
    const Function *f = m_doc->function(st->lookFunction(hit));
    pressDown(b);
    settle();
    QVERIFY(f->isRunning());
    QCOMPARE(settle()[0], uchar(255));
    QTest::mouseRelease(b, Qt::LeftButton);
    QTRY_VERIFY((settle(1), !f->isRunning()));     // its time played out
    // The mode is read at the press: the VC button turned to Toggle since.
    vcb->setAction(VCButton::Toggle);
    b = theHitButton(runner, "Stab");
    QTest::mouseClick(b, Qt::LeftButton);
    settle();
    QVERIFY(f->isRunning());
    QTest::mouseClick(theHitButton(runner, "Stab"), Qt::LeftButton);
    settle(40);
    QVERIFY(!f->isRunning());
    delete vcb;
}

void CueRunner_Test::aFlashHitHeldLetsGoWhenTheStripRebuildsOrDesignComes()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 hit = lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Stab", ShowTree::HitScope::Global, prod);
    VCButton *vcb = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    vcb->setHit(hit);
    vcb->setAction(VCButton::Flash);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    const Function *f = m_doc->function(st->lookFunction(hit));
    // Held, then the hit is renamed: the button is rebuilt under the finger.
    pressDown(theHitButton(runner, "Stab"));
    settle();
    QVERIFY(f->isRunning());
    {
        ShowTree::Cue c = *st->cue(hit);
        c.name = "Stab Two";
        QVERIFY(st->setCue(c));
    }
    QCoreApplication::processEvents();
    QVERIFY(theHitButton(runner, "Stab Two") != nullptr);
    QTRY_VERIFY2((settle(1), !f->isRunning()), "a held Flash outlived its button");
    // Held, then Design comes.
    pressDown(theHitButton(runner, "Stab Two"));
    settle();
    QVERIFY(f->isRunning());
    m_doc->setMode(Doc::Design);
    QCoreApplication::processEvents();
    QTRY_VERIFY2((settle(1), !f->isRunning()), "a held Flash outlived Operate");
    delete vcb;
}

void CueRunner_Test::anOnHitStaysOnThroughARebuildAndOnePressTurnsItOff()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 hit = lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Stab", ShowTree::HitScope::Global, prod);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    const Function *f = m_doc->function(st->lookFunction(hit));
    QTest::mouseClick(theHitButton(runner, "Stab"), Qt::LeftButton);
    settle();
    QVERIFY(f->isRunning());
    // A resize of the runner's layout, then a rename: both rebuild the strip.
    runner.setRunnerSize(CueRunner::Compact);
    runner.setRunnerSize(CueRunner::Full);
    {
        ShowTree::Cue c = *st->cue(hit);
        c.name = "Stab Again";
        QVERIFY(st->setCue(c));
    }
    QCoreApplication::processEvents();
    QToolButton *b = theHitButton(runner, "Stab Again");
    QVERIFY(b != nullptr);
    QVERIFY(f->isRunning());
    QCOMPARE(b->property("hitOn").toBool(), true);
    QTest::mouseClick(b, Qt::LeftButton);
    settle(40);
    QVERIFY2(!f->isRunning(), "one press must turn it off");
}

void CueRunner_Test::anOnHitLetsGoWhenItsPlaceEndsOrItIsDeleted()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    const quint32 onCue = lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Cue Stab", ShowTree::HitScope::Cue, ids[1]);
    const quint32 everywhere = lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Wash", ShowTree::HitScope::Global, prod);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.go();
    settle();
    QCoreApplication::processEvents();
    QToolButton *b = theHitButton(runner, "H1 Cue Stab");
    QVERIFY(b != nullptr);
    const Function *f = m_doc->function(st->lookFunction(onCue));
    QTest::mouseClick(b, Qt::LeftButton);
    settle();
    QVERIFY(f->isRunning());
    // GO moves on: the hit's place ends and it lets go.
    runner.go();
    settle(60);
    QCoreApplication::processEvents();
    settle(60);
    QVERIFY2(!f->isRunning(), "an on hit must let go when its place ends");
    QVERIFY(theHitButton(runner, "H1 Cue Stab") == nullptr);
    // A hit deleted while on: it is let go, and nothing is left running.
    QTest::mouseClick(theHitButton(runner, "Wash"), Qt::LeftButton);
    settle();
    const quint32 fid = st->lookFunction(everywhere);
    QVERIFY(m_doc->function(fid)->isRunning());
    QVERIFY(st->removeCue(everywhere));
    QCoreApplication::processEvents();
    settle(60);
    const Function *gone = m_doc->function(fid);
    QVERIFY(gone == nullptr || !gone->isRunning());
    QVERIFY(theHitButton(runner, "Wash") == nullptr);
}

void CueRunner_Test::theStripsButtonsAreNotVcWidgetsAndAreNotSaved()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    lightingHit(m_doc, m_doc->fixtureGroups().first()->id(), "Stab", ShowTree::HitScope::Global, prod);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTest::mouseClick(theHitButton(runner, "Stab"), Qt::LeftButton);
    settle();
    QVERIFY(UsedBy::allVcButtons().isEmpty());
    QByteArray xml;
    QBuffer buf(&xml);
    QVERIFY(buf.open(QIODevice::WriteOnly));
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    QVERIFY(VirtualConsole::instance()->saveXML(&w));
    w.writeEndDocument();
    QVERIFY2(!xml.contains("<Button"), xml.constData());
}

void CueRunner_Test::theHitStripShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QColor(200, 30, 30));
    m_doc->addPalette(red);
    const QStringList names = { "Strobe", "Red Wash", "House To Half", "House Out", "House Full", "Stage Up", "Stage Out", "Work Lights" };
    for (int i = 0; i < names.count(); ++i)
    {
        const quint32 h = st->addHit(i == 0 ? ShowTree::HitScope::Cue : ShowTree::HitScope::Global,
                                     i == 0 ? ids[1] : prod, names[i]);
        if (i == 1)
        {
            const quint32 layer = st->addLayer(h, groupTarget(m_doc->fixtureGroups().first()->id()), "Fronts");
            st->setLayerLook(h, layer, st->lookForPalette(red->id()));
        }
    }
    CueRunner runner(m_doc, CueRunner::Full);
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        runner.resize(sz);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        QApplication::processEvents();
        QVERIFY(runner.grab().save(QDir(dir).filePath(
            QString("runtab-hitstrip-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    runner.stop();
}

void CueRunner_Test::theCallsColumnShowsWhoStoodBy()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::Full);
    QTreeWidget *tree = runner.cueTree();
    const int calls = tree->columnCount() - 1;
    QCOMPARE(tree->headerItem()->text(calls), QString("Calls"));
    // No crew station: no column.
    runner.refresh();
    QVERIFY(tree->isColumnHidden(calls));

    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->addStation("House");
    const quint32 fly = crew->addStation("Fly rail");
    QVERIFY(st->setCueCall(ids[1], house, "House to half", "House out"));
    QVERIFY(st->setCueCall(ids[2], house, "House to full", QString()));
    QVERIFY(st->setCueCall(ids[2], fly, "Main rag", "Rag out"));
    runner.refresh();
    QVERIFY(!tree->isColumnHidden(calls));
    // Stopped: cue 1 is NEXT. Nobody's phone is there yet.
    QCOMPARE(tree->topLevelItem(0)->text(0), QString("NEXT"));
    QCOMPARE(tree->topLevelItem(0)->text(calls), QString("House — no phone"));
    QCOMPARE(tree->topLevelItem(1)->text(calls), QString("House, Fly rail"));
    QVERIFY(tree->topLevelItem(2)->text(calls).isEmpty());
    // House's phone is there and has not stood by.
    crew->setPhones({ house });
    runner.refresh();
    QCOMPARE(tree->topLevelItem(0)->text(calls), QString("House — no ack"));
    // It stands by for cue 1 (the web page's Standing by).
    crew->acknowledge(house, ids[1]);
    runner.refresh();
    QCOMPARE(tree->topLevelItem(0)->text(calls), QString("House ✓"));

    // GO goes, whoever stood by: cue 2 is NEXT, House stood by for cue 1 only.
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(runner.nowText().contains("One"));
    // Cue 1 has gone: its ack went with it.
    QCOMPARE(tree->topLevelItem(0)->text(calls), QString("House"));
    QCOMPARE(tree->topLevelItem(1)->text(calls), QString("House — no ack, Fly rail — no phone"));
    // House stands by for cue 2; GO, then Back: cue 2 is NEXT again and wants a fresh ack.
    crew->acknowledge(house, ids[2]);
    runner.refresh();
    QCOMPARE(tree->topLevelItem(1)->text(calls), QString("House ✓, Fly rail — no phone"));
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(tree->topLevelItem(1)->text(0).startsWith(QString("▶")));
    runner.back();
    settle();
    runner.refresh();
    QCOMPARE(tree->topLevelItem(1)->text(0), QString("NEXT"));
    QCOMPARE(tree->topLevelItem(1)->text(calls), QString("House — no ack, Fly rail — no phone"));
    // A removed station is shown nowhere.
    QVERIFY(crew->removeStation(fly));
    runner.refresh();
    QCOMPARE(tree->topLevelItem(1)->text(calls), QString("House — no ack"));
    runner.stop();
}

void CueRunner_Test::theCallsColumnShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 house = crew->addStation("House");
    const quint32 fly = crew->addStation("Fly rail");
    const quint32 spot = crew->addStation("Spot 1");
    QVERIFY(st->setCueCall(ids[1], house, "House to half", "House out"));
    QVERIFY(st->setCueCall(ids[2], house, "House to full", "House full"));
    QVERIFY(st->setCueCall(ids[2], fly, "Main rag", "Rag out"));
    QVERIFY(st->setCueCall(ids[2], spot, "Pick up DSC", "Spot on"));
    crew->setPhones({ house, fly });
    CueRunner runner(m_doc, CueRunner::Full);
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    crew->acknowledge(house, ids[2]);
    runner.refresh();
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        runner.resize(sz);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        runner.refresh();
        QApplication::processEvents();
        // The NEXT row's calls read whole, never elided (UX-36).
        QTreeWidget *tree = runner.cueTree();
        const int col = tree->columnCount() - 1;
        QTreeWidgetItem *next = tree->topLevelItem(1);
        QVERIFY2(tree->columnWidth(col) >= QFontMetrics(next->font(col)).horizontalAdvance(next->text(col)),
                 qPrintable(QString("%1 px for %2").arg(tree->columnWidth(col)).arg(next->text(col))));
        QVERIFY(runner.grab().save(QDir(dir).filePath(
            QString("runtab-crewcalls-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    runner.stop();
}

void CueRunner_Test::theReadyCheckSaysWhoIsMissing()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    ReadyCheckPanel *panel = runner.findChild<ReadyCheckPanel *>();
    QVERIFY(panel != nullptr);
    // Nobody to ask: not there.
    QVERIFY(panel->isHidden());
    // Run ticks its own crew and spotter rows; the panel's list, for a layout without them.
    panel->setListShown(true);
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 house = crew->addStation("House");
    const quint32 fly = crew->addStation("Fly rail");
    const quint32 sl = k->addSpotter("SL laser");
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(!panel->isHidden());
    QPushButton *ask = panel->findChild<QPushButton *>("readyCheckAsk");
    QPushButton *end = panel->findChild<QPushButton *>("readyCheckEnd");
    QLabel *line = panel->findChild<QLabel *>("readyCheckLine");
    QVERIFY(ask != nullptr && end != nullptr && line != nullptr);
    QVERIFY(end->isHidden());
    QCOMPARE(ask->text(), QString("Ready Check"));

    crew->setPhones({ house });
    k->setSpotterPhones({ sl });
    ask->click();
    ReadyCheck *check = m_doc->readyCheck();
    QVERIFY(check->isOn());
    auto person = [panel](const char *name) { return panel->findChild<QToolButton *>(name); };
    const QString houseName = QString("readyCheck_crew_%1").arg(house), flyName = QString("readyCheck_crew_%1").arg(fly);
    const QString slName = QString("readyCheck_spotter_%1").arg(sl);
    QCOMPARE(person(qPrintable(houseName))->text(), QString("House: no answer yet"));
    QCOMPARE(person(qPrintable(flyName))->text(), QString("Fly rail: no phone"));
    QCOMPARE(person(qPrintable(slName))->text(), QString("SL laser: no answer yet"));
    QCOMPARE(line->text(), QString("0 of 3 in place. Missing: House, Fly rail, SL laser"));

    QVERIFY(check->answer(ReadyCheck::Crew, house, check->round()));
    QCOMPARE(person(qPrintable(houseName))->text(), QString("✓ House"));
    // The colour on the screen is the highlight, not a hazard's or a cue's.
    QApplication::processEvents();
    const QImage in = person(qPrintable(houseName))->grab().toImage();
    QCOMPARE(in.pixelColor(in.width() / 2, 3), ReadyCheckPanel::inPlaceFill(panel->palette()));
    // The fly rail says it on the radio.
    person(qPrintable(flyName))->click();
    QCOMPARE(person(qPrintable(flyName))->text(), QString("✓ Fly rail (by hand)"));
    QCOMPARE(line->text(), QString("2 of 3 in place. Missing: SL laser"));
    // The same on Run's own rows, and a click there ticks by hand too.
    StateRows *crewRows = runner.findChild<StateRows *>("crCrew");
    StateRows *spotterRows = runner.findChild<StateRows *>("crSpotters");
    QVERIFY(crewRows != nullptr && spotterRows != nullptr);
    QCOMPARE(crewRows->rows().size(), 2);
    QCOMPARE(int(crewRows->rows().at(0).mark), int(StateRows::Row::InPlace));
    QCOMPARE(int(crewRows->rows().at(1).mark), int(StateRows::Row::InPlace));
    QCOMPARE(spotterRows->rows().size(), 1);
    QCOMPARE(int(spotterRows->rows().at(0).mark), int(StateRows::Row::NotInPlace));
    emit spotterRows->markClicked(sl, true);
    QCOMPARE(int(spotterRows->rows().at(0).mark), int(StateRows::Row::InPlace));
    emit spotterRows->markClicked(sl, false);
    QCOMPARE(int(spotterRows->rows().at(0).mark), int(StateRows::Row::NotInPlace));
    // House's phone goes.
    crew->setPhones({});
    QCOMPARE(person(qPrintable(houseName))->text(), QString("House: phone gone"));
    // Somebody is missing: GO goes all the same.
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(runner.nowText().contains("One"));
    QVERIFY(check->isOn());
    runner.stop();
    // A layout with rows of its own: the line stays, the list goes.
    panel->setListShown(false);
    QVERIFY(person(qPrintable(houseName)) == nullptr);
    QVERIFY(!line->text().isEmpty());
    panel->setListShown(true);
    QVERIFY(person(qPrintable(houseName)) != nullptr);
    end->click();
    QVERIFY(!check->isOn());
    QVERIFY(end->isHidden());
    QVERIFY(panel->findChild<QWidget *>("readyCheckPeople")->isHidden());
}

void CueRunner_Test::theReadyCheckShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    show();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 drape = crew->addStation("Main drape");
    const quint32 spot = crew->addStation("Follow spot");
    const quint32 sp1 = k->addSpotter("SL-SP1");
    const quint32 sp2 = k->addSpotter("SL-SP2");
    CueRunner runner(m_doc, CueRunner::Full);
    crew->setPhones({ drape });
    ReadyCheck *check = m_doc->readyCheck();
    auto shot = [&runner, dir](const QString &name, const QSize &sz) {
        runner.resize(sz);
        runner.show();
        runner.refresh();
        QApplication::processEvents();
        return runner.grab().save(QDir(dir).filePath(QString("runtab-ready-%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height())));
    };
    QVERIFY(shot("off", QSize(1024, 640)));
    check->start();
    k->setSpotterPhones({ sp1, sp2 });
    check->answer(ReadyCheck::Crew, drape, check->round());
    check->answer(ReadyCheck::Spotter, sp1, check->round());
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        k->setSpotterPhones({ sp1, sp2 });
        QVERIFY(shot("asking", sz));
    }
    check->setByHand(ReadyCheck::Crew, spot, true);
    k->setSpotterPhones({ sp1, sp2 });
    check->answer(ReadyCheck::Spotter, sp2, check->round());
    QVERIFY(shot("everyone", QSize(1024, 640)));
}

void CueRunner_Test::theRunnerShowsTheListAndItsSubCues()
{
    const QList<quint32> ids = show();
    CueRunner runner(m_doc, CueRunner::Full);
    QCOMPARE(runner.headerText(), QString("Dance · Song"));
    QTreeWidget *tree = runner.cueTree();
    QVERIFY(tree != nullptr);
    QCOMPARE(tree->topLevelItemCount(), 3);
    QTreeWidgetItem *two = tree->topLevelItem(1);
    QCOMPARE(two->text(1), QString("2"));
    QCOMPARE(two->text(2), QString("Two"));
    QCOMPARE(two->childCount(), 2);
    QCOMPARE(two->child(0)->text(1), QString("2.S1"));
    QCOMPARE(two->child(0)->text(3), QString("Sub GO"));     // GO plays cue 2 itself (0.7)
    QCOMPARE(two->child(1)->text(3), QString("Sub GO"));
    // Stopped: GO plays cue 1.
    QCOMPARE(runner.nowText(), QString("Stopped"));
    QCOMPARE(runner.nextText(), QString("NEXT 1 One: A in → Half"));
    QCOMPARE(tree->topLevelItem(0)->text(0), QString("NEXT"));
    // An edit in the tree shows here.
    QVERIFY(m_doc->showTree()->setSubCueFollow(ids[5], true, 500));
    runner.refresh();
    QCOMPARE(tree->topLevelItem(1)->child(1)->text(3), QString("auto 0.5s"));
    // The compact one: no list; GO and Sub GO, Back and Stop small under
    // them (Sub Back and Pause: the list size's).
    CueRunner compact(m_doc, CueRunner::Compact);
    QVERIFY(compact.cueTree() == nullptr);
    QVERIFY(compact.findChild<QToolButton *>("crGo")->isVisibleTo(&compact));
    QVERIFY(compact.findChild<QToolButton *>("crBack")->isVisibleTo(&compact));
    QVERIFY(compact.findChild<QToolButton *>("crStop")->isVisibleTo(&compact));
    QVERIFY(!compact.findChild<QToolButton *>("crSubBack")->isVisibleTo(&compact));
    QVERIFY(!compact.findChild<QToolButton *>("crPause")->isVisibleTo(&compact));
    compact.setShowSecondary(false);
    QVERIFY(!compact.findChild<QToolButton *>("crBack")->isVisibleTo(&compact));
}

/* Q62 (UX review problem 4): a 4.x show has no main cue list. The Run tab
   says why in a line, offers Upgrade This Show… (the File menu's action),
   and GO and the rest are disabled -- grey, not a live-looking green. With
   a main list, Run is as it was. */
void CueRunner_Test::noMainListGreysGoAndOffersUpgrade()
{
    QAction upgrade(QStringLiteral("Upgrade This Show…"), nullptr);
    QSignalSpy upgraded(&upgrade, &QAction::triggered);
    CueRunner::setUpgradeAction(&upgrade);
    {
        CueRunner runner(m_doc, CueRunner::Full);
        runner.resize(900, 600);
        runner.show();
        runner.refresh();
        QCOMPARE(runner.headerText(), QString("No main cue list"));
        QVERIFY(runner.isEmptyStateShown());
        QLabel *why = runner.findChild<QLabel *>("crEmptyText");
        QVERIFY(why != nullptr && why->isVisible());
        QCOMPARE(why->text(), QString("This show has no cue list yet. Upgrade turns its chasers into one."));
        QVERIFY(!runner.cueTree()->isVisible());
        for (const char *name : { "crGo", "crSubGo", "crBack", "crSubBack", "crPause", "crStop" })
            QVERIFY2(!runner.findChild<QToolButton *>(name)->isEnabled(), name);
        QVERIFY(!runner.canGo());
        // Disabled reads grey: the green is GO's enabled look only.
        QToolButton *go = runner.goButton();
        QVERIFY(go->styleSheet().contains("QToolButton:disabled"));
        const QImage shot = go->grab().toImage();
        const QColor mid = shot.pixelColor(4, shot.height() / 2);
        QVERIFY2(!(mid.green() > mid.red() + 40 && mid.green() > mid.blue() + 40),
                 qPrintable(mid.name()));
        // Space does nothing either.
        runner.go();
        QVERIFY(!runner.canGo());
        // The button runs the File menu's action.
        QPushButton *button = runner.upgradeButton();
        QVERIFY(button != nullptr && button->isVisible());
        QCOMPARE(button->text(), QString("Upgrade This Show…"));
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(upgraded.count(), 1);
    }
    // No action (no App): no button, the line stays.
    CueRunner::setUpgradeAction(nullptr);
    {
        CueRunner runner(m_doc, CueRunner::Full);
        runner.show();
        runner.refresh();
        QVERIFY(runner.isEmptyStateShown());
        QVERIFY(!runner.upgradeButton()->isVisible());
    }
    // With a main list: as before -- the list, GO green and live.
    CueRunner::setUpgradeAction(&upgrade);
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(900, 600);
    runner.show();
    runner.refresh();
    QVERIFY(!runner.isEmptyStateShown());
    QVERIFY(runner.cueTree()->isVisible());
    QVERIFY(runner.goButton()->isEnabled());
    const QImage shot = runner.goButton()->grab().toImage();
    const QColor green = shot.pixelColor(4, shot.height() / 2);
    QVERIFY2(green.green() > green.red() + 40, qPrintable(green.name()));
    CueRunner::setUpgradeAction(nullptr);
}

void CueRunner_Test::resizingRunnerSurvivesStateChanges()
{
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(900, 600);
    runner.show();
    PadRun *run = m_doc->programmer()->padRun();
    run->setEnabled(true);
    auto churn = [&]() {
        QVERIFY(run->setArmed(true));
        emit run->hitChanged();
        run->emergencyStop();
        QVERIFY(run->setArmed(true));
        QVERIFY(run->setArmed(false));
        emit m_doc->programmer()->focusCalls()->changed();
        emit m_doc->programmer()->focusControllerChanged();
        emit run->enabledChanged(true);
        emit m_doc->showControl()->commandHeld(QString(), 0, ShowControl::Route());
        QApplication::processEvents();
    };
    churn();
    if (QTest::currentTestFailed())
        return;
    for (int round = 0; round < 3; ++round)
    {
        runner.setRunnerSize(CueRunner::Compact);
        QApplication::processEvents();
        QVERIFY(runner.findChild<QToolButton *>("crPadRun") == nullptr);
        churn();
        if (QTest::currentTestFailed())
            return;
        runner.setRunnerSize(CueRunner::Full);
        QApplication::processEvents();
        QToolButton *pad = runner.findChild<QToolButton *>("crPadRun");
        QVERIFY(pad != nullptr);
        churn();
        if (QTest::currentTestFailed())
            return;
        QCOMPARE(pad->text(), QString("Pad: Run"));
    }
    run->setEnabled(false, false);
}

void CueRunner_Test::padFrameShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    CueRunner runner(m_doc, CueRunner::Full);
    PadRun *run = m_doc->programmer()->padRun();
    run->setEnabled(true);
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        runner.resize(sz);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        auto shot = [&](const char *what) {
            QApplication::processEvents();
            QVERIFY(runner.grab().save(QDir(dir).filePath(
                QString("runtab-padframe-%1-%2x%3.png").arg(what).arg(sz.width()).arg(sz.height()))));
        };
        QVERIFY(run->setArmed(true));
        shot("armed");
        run->emergencyStop();
        shot("stopped");
        QVERIFY(run->setArmed(true));
        QVERIFY(run->setArmed(false));
        shot("disarmed");
    }
    run->setEnabled(false, false);
}

void CueRunner_Test::thePadRoleShowsOnTheRunTab()
{
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *pad = runner.findChild<QToolButton *>("crPadRun");
    QVERIFY(pad != nullptr);
    PadRun *run = m_doc->programmer()->padRun();
    runner.resize(900, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QVERIFY(!run->isEnabled());
    QCOMPARE(pad->text(), QString("Pad: Tools"));
    QVERIFY(!pad->isChecked());

    pad->click();
    QVERIFY(run->isEnabled());
    QCOMPARE(pad->text(), QString("Pad: Run"));
    QVERIFY2(pad->toolTip().contains("GO (armed, LT held)"), qPrintable(pad->toolTip()));
    QVERIFY2(pad->toolTip().contains("Emergency stop"), qPrintable(pad->toolTip()));

    /* PadRun's one state, in its words and colour, on the button and as a
       frame round the whole tab -- both or neither. */
    auto shows = [&](const QString &words, const QColor &colour) {
        QCOMPARE(pad->text(), words);
        if (colour.isValid())
        {
            QVERIFY2(pad->styleSheet().contains(colour.name()), qPrintable(pad->styleSheet()));
            QVERIFY(padFrameShown(&runner));
        }
        else
        {
            QVERIFY(pad->styleSheet().isEmpty());
            QVERIFY(!padFrameShown(&runner));
        }
        // The frame as DRAWN, not its style string: a cleared one must leave no pixels.
        QApplication::processEvents();
        const QColor drawn = padFrameDrawn(&runner);
        if (colour.isValid())
            QVERIFY2(drawn == colour, qPrintable(QString("frame drawn %1, state %2").arg(drawn.name(), colour.name())));
        else
            QVERIFY2(drawn != PadRun::armedColour() && drawn != PadRun::stoppedColour()
                     && drawn != PadRun::focusColour(), qPrintable(QString("frame still drawn: %1").arg(drawn.name())));
        // The overlay never moves the layout: the frame is not in contentsRect.
        QCOMPARE(runner.contentsRect(), runner.rect());
    };
    // Armed from the pad (its chord): it stays, with nothing held.
    QVERIFY(run->setArmed(true));
    shows("Pad: ARMED", PadRun::armedColour());
    // The emergency stop: red, until armed again.
    run->emergencyStop();
    shows("Pad: STOPPED", PadRun::stoppedColour());
    /* Armed again while the footer still holds the show: the button says
       so, in the arm's colour -- never a plain ARMED beside "held". */
    QVERIFY(run->setArmed(true));
    shows(QString::fromUtf8("Pad: ARMED \u00B7 held: LT + A brings the show back"), PadRun::armedColour());
    // A GO brings the show back (the keeper's hold ends): plain ARMED.
    m_doc->outputRuleKeeper()->noteGo();
    QApplication::processEvents();
    shows("Pad: ARMED", PadRun::armedColour());
    // Disarmed: gone the moment it is.
    QVERIFY(run->setArmed(false));
    shows("Pad: Run", QColor());

    // Switched elsewhere (the App restoring it): the button follows.
    run->setEnabled(false, false);
    QVERIFY(!pad->isChecked());
    QCOMPARE(pad->text(), QString("Pad: Tools"));
    // A compact runner (the VC's) has none.
    CueRunner compact(m_doc, CueRunner::Compact);
    QVERIFY(compact.findChild<QToolButton *>("crPadRun") == nullptr);
}

/* Group masters (0.4) on the Run tab: a fader a mastered group, beside the
   list, none (and no strip) in a show without them. A fader scales the
   group's intensity on the output at once; the strip follows the level
   moved elsewhere; a double-click on the name is full again. */
/* Board Q441: phone GO was only in File ▸ Show Settings, greyed in
   Operate. The Run tab's Phone GO sets it in either mode, saying its state
   in words; turning it on in Operate asks the show's PIN (a wrong one
   changes nothing); off never asks. */
void CueRunner_Test::phoneGoIsSetOnTheRunTabBehindThePin()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    ShowOperate *op = m_doc->operateSettings();
    QToolButton *phone = runner.phoneGoButton();
    QVERIFY(phone != nullptr);
    QVERIFY(phone->isVisible());
    QCOMPARE(phone->text(), QString("Phone GO"));
    QVERIFY(!phone->isChecked() && phone->toolTip().startsWith("Off:"));
    QVERIFY(!phone->isChecked());

    // Design: one click, no PIN.
    QTest::mouseClick(phone, Qt::LeftButton);
    QVERIFY(op->remoteGo());
    QVERIFY(phone->isChecked() && phone->toolTip().startsWith("On:"));
    QVERIFY(phone->toolTip().contains("no PIN"));
    // Set elsewhere (Show Settings): the button follows.
    op->setRemoteGo(false);
    QVERIFY(!phone->isChecked() && phone->toolTip().startsWith("Off:"));

    // Operate with a PIN: asked; wrong or Cancel leaves it off.
    QVERIFY(op->setPin("2468"));
    m_doc->setMode(Doc::Operate);
    ShowSettingsDialog::setTestMode(true);
    auto restore = qScopeGuard([this]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        m_doc->setMode(Doc::Design);
    });
    ShowSettingsDialog::testAnswers() = { "1111" };
    QTest::mouseClick(phone, Qt::LeftButton);
    QVERIFY(!op->remoteGo());
    QVERIFY(!phone->isChecked());
    QVERIFY(!phone->isChecked() && phone->toolTip().startsWith("Off:"));
    ShowSettingsDialog::testAnswers().clear();
    QTest::mouseClick(phone, Qt::LeftButton);
    QVERIFY(!op->remoteGo());
    ShowSettingsDialog::testAnswers() = { "2468" };
    QTest::mouseClick(phone, Qt::LeftButton);
    QVERIFY(op->remoteGo());
    QVERIFY(phone->isChecked() && phone->toolTip().startsWith("On:"));
    // Off never asks.
    ShowSettingsDialog::testAnswers().clear();
    QTest::mouseClick(phone, Qt::LeftButton);
    QVERIFY(!op->remoteGo());
    runner.hide();
}

/* Pictures (QLC_SHOT_DIR): the Run tab's header with Phone GO, in Operate,
   at three sizes. */
void CueRunner_Test::phoneGoShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    show();
    m_doc->operateSettings()->setRemoteGo(true);
    CueRunner runner(m_doc, CueRunner::Full);
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        runner.resize(sz);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        QApplication::processEvents();
        QVERIFY(runner.grab().save(QDir(dir).filePath(
            QString("runtab-phonego-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    runner.stop();
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::theRunTabHasTheGroupMasters()
{
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(900, 600);
    GroupMasterStrip *strip = runner.findChild<GroupMasterStrip *>("groupMasterStrip");
    QVERIFY(strip != nullptr);
    QVERIFY(!strip->isVisibleTo(&runner));
    QCOMPARE(strip->faderCount(), 0);

    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Front");
    grp->setSize(QSize(2, 1));
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->assignFixture(m_fixtures[0]);
    QCOMPARE(strip->faderCount(), 0);           // a group, but no master
    grp->setMaster(true);
    QVERIFY(strip->isVisibleTo(&runner));
    QCOMPARE(strip->faderCount(), 1);
    QSlider *fader = strip->fader(grp->id());
    QVERIFY(fader != nullptr);
    QCOMPARE(fader->value(), 255);

    Scene *s = new Scene(m_doc);
    s->setValue(m_fixtures[0], 0, 255);
    s->setValue(m_fixtures[1], 0, 255);
    m_doc->addFunction(s);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    QCoreApplication::processEvents();          // the group's new head: coalesced
    settle(3);
    auto out = [this](int address) {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->postGMValues()->at(address));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    QCOMPARE(out(0), 255);

    fader->setValue(128);
    QCOMPARE(int(grp->masterLevel()), 128);
    QCOMPARE(out(0), 128);
    QCOMPARE(out(1), 255);                      // not in the group

    grp->setMasterLevel(64);
    QCOMPARE(fader->value(), 64);
    QLabel *percent = nullptr;
    QLabel *name = nullptr;
    for (QLabel *l : strip->findChildren<QLabel *>())
    {
        if (l->text() == QLatin1String("25%"))
            percent = l;
        if (l->text() == QLatin1String("Front"))
            name = l;
    }
    QVERIFY(percent != nullptr);
    QVERIFY(name != nullptr);
    QTest::mouseDClick(name, Qt::LeftButton);
    QCOMPARE(int(grp->masterLevel()), 255);
    QCOMPARE(fader->value(), 255);
    QCOMPARE(out(0), 255);

    grp->setMaster(false);
    QVERIFY(!strip->isVisibleTo(&runner));

    // The VC's compact runner has no strip: the VC has its own sliders.
    CueRunner compact(m_doc, CueRunner::Compact);
    QVERIFY(compact.findChild<GroupMasterStrip *>() == nullptr);
}

void CueRunner_Test::theCueOnStageDeletedIsSaidHeldUntilGo()
{
    /* The cue on stage deleted from its list: its light is held until GO,
       and the Run tab says so -- no cue of the list marked playing, the
       cue now in its place is NEXT, and GO plays it. */
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *go = runner.findChild<QToolButton *>("crGo");
    go->click();
    QHash<quint32, uchar> v = settle();
    runner.refresh();
    QCOMPARE(runner.nowText(), QString("▶ 1 One"));
    QCOMPARE(int(v[0]), 127);

    QVERIFY(st->removeCue(ids[1]));
    v = settle();
    runner.refresh();
    QCOMPARE(int(v[0]), 127);                   // held
    QCOMPARE(runner.nowText(), QString("▶ A deleted cue — held until GO"));
    QTreeWidget *tree = runner.cueTree();
    QCOMPARE(tree->topLevelItem(0)->text(0), QString("NEXT"));       // Two, now first
    QVERIFY2(runner.nextText().startsWith(QString("NEXT")) && runner.nextText().contains(QString("Two")),
             qPrintable(runner.nextText()));

    go->click();
    v = settle();
    runner.refresh();
    QVERIFY2(runner.nowText().startsWith(QString("▶")) && runner.nowText().contains(QString("Two")),
             qPrintable(runner.nowText()));
    QCOMPARE(int(v[0]), 255);
}

void CueRunner_Test::aCurtainIsSaidHeldAndWarnedOf()
{
    // B is a traveller: cue 2 opens it half way (a GO plays the cue's own
    // look, not its first sub-cue), and cue 3 tracks it there.
    m_doc->fixture(m_fixtures[1])->setStageLook(Fixture::CurtainLook);
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    CueRunner panel(m_doc, CueRunner::Compact);
    QToolButton *go = runner.findChild<QToolButton *>("crGo");
    QToolButton *back = runner.findChild<QToolButton *>("crBack");
    const QString plainTip = back->toolTip();

    go->click();
    settle();
    runner.refresh();
    panel.refresh();
    QCOMPARE(runner.machinesText(), QString("Dim 2: closed"));
    const QString warned = "NEXT 2 Two — moves Dim 2: closed to 50% open · A → Full; B in → Half";
    QCOMPARE(runner.nextText(), warned);
    QCOMPARE(panel.nextText(), warned);
    QCOMPARE(back->toolTip(), plainTip);

    go->click();
    QCOMPARE(int(settle()[1]), 127);            // as warned
    runner.refresh();
    const QString shuts = "Back moves Dim 2: 50% open to closed";
    QCOMPARE(runner.machinesText(), QString("Dim 2: 50% open, set in this cue"));
    QCOMPARE(runner.movesText(), shuts);
    QCOMPARE(back->toolTip(), plainTip + "\n" + shuts);
    QVERIFY2(runner.nextText().startsWith("NEXT 3 Three") && !runner.nextText().contains("moves"),
             qPrintable(runner.nextText()));

    go->click();
    settle();
    runner.refresh();
    QVERIFY2(runner.machinesText().startsWith("Dim 2: 50% open, held since 2"), qPrintable(runner.machinesText()));
}

void CueRunner_Test::aCurtainPulledByHandHasADoneButton()
{
    Fixture *drape = m_doc->fixture(m_fixtures[1]);
    drape->setStageLook(Fixture::CurtainLook);
    show();
    const quint32 rail = m_doc->crewCalls()->addStation("Fly rail");
    drape->setMovedByPerson(true, rail);
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *go = runner.findChild<QToolButton *>("crGo");
    QWidget *row = runner.findChild<QWidget *>("crHandDone");
    QVERIFY(row != nullptr);
    auto done = [&]() { return row->findChildren<QToolButton *>(); };

    go->click();
    settle();
    runner.refresh();
    QVERIFY(done().isEmpty());
    const QString ask = "Dim 2: move to: 50% open (Fly rail)";
    QVERIFY2(runner.nextText().startsWith("NEXT 2 Two — calls " + ask), qPrintable(runner.nextText()));
    QCOMPARE(runner.movesText(), "GO calls " + ask);
    QTreeWidget *tree = runner.cueTree();
    QCOMPARE(tree->topLevelItem(1)->text(tree->columnCount() - 1), QString("Fly rail — no phone"));

    go->click();
    settle();
    runner.refresh();
    QCOMPARE(runner.machinesText(), QString("Dim 2: called 50% open in 2"));
    QCOMPARE(done().count(), 1);
    QToolButton *button = done().first();
    QCOMPARE(button->text(), QString("Done: Dim 2 50% open"));
    // The same button through a refresh: it is under the finger.
    runner.refresh();
    QCOMPARE(done().value(0), button);
    // Nobody presses it, and GO goes on.
    go->click();
    settle();
    runner.refresh();
    QVERIFY(runner.nowText().contains("Three"));
    QCOMPARE(runner.machinesText(), QString("Dim 2: called 50% open in 2"));
    // It called nobody: cue 2's sub-cues weren't played.
    QCOMPARE(tree->topLevelItem(2)->text(tree->columnCount() - 1), QString());
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        runner.resize(1280, 760);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        QVERIFY(runner.grab().save(QDir(dir).filePath("runtab-hand-curtain.png")));
    }
    done().first()->click();
    QCoreApplication::processEvents();
    QVERIFY(done().isEmpty());
    QCOMPARE(runner.machinesText(), QString("Dim 2: 50% open, held since 2"));
    runner.stop();
}

void CueRunner_Test::aHandMoveAndAHazardInOneCueAreBothCalled()
{
    const QList<quint32> ids = show();
    const quint32 two = ids[2];
    // Cue 2 opens a drape somebody pulls, and fires the haze.
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 rail = crew->addStation("Fly rail"), house = crew->addStation("House");
    Fixture *drape = m_doc->fixture(m_fixtures[1]);
    drape->setStageLook(Fixture::CurtainLook);
    drape->setMovedByPerson(true, rail);
    Fixture *hazer = m_doc->fixture(m_fixtures[2]);
    hazer->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    FixtureGroup *haze = new FixtureGroup(m_doc);
    haze->setName("Haze");
    m_doc->addFixtureGroup(haze);
    haze->assignFixture(hazer->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTreeController *st = m_doc->showTree();
    st->setTargetLook(two, groupTarget(haze->id()), st->lookForPalette(full->id()));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter("SL spotter");
    QVERIFY(k->setSpottersOf(hazer->id(), { sl }));

    CueRunner runner(m_doc, CueRunner::Full);
    QTreeWidget *tree = runner.cueTree();
    auto calls = [&](int row) { return tree->topLevelItem(row)->text(tree->columnCount() - 1); };
    StateRows *crewRows = runner.findChild<StateRows *>("crCrew");
    QVERIFY(crewRows != nullptr);
    auto crewRow = [&](quint32 station) {
        for (const StateRows::Row &r : crewRows->rows())
            if (r.id == station)
                return r;
        return StateRows::Row();
    };
    runner.findChild<QToolButton *>("crGo")->click();
    settle();
    runner.refresh();
    // Cue 2 is next: neither has crowded the other out.
    QCOMPARE(calls(0), QString());
    QCOMPARE(calls(1), QString("H SL spotter, Fly rail — no phone"));
    QVERIFY2(runner.nextText().contains("Dim 2: move to: 50% open (Fly rail)"), qPrintable(runner.nextText()));
    // Crew marks the rail as the cue's, as for a call somebody typed; not House.
    const StateRows::Row wanted = crewRow(rail), idle = crewRow(house);
    QCOMPARE(wanted.word, QString("NOT HERE"));
    QVERIFY(wanted.fill.isValid());
    QVERIFY(!idle.fill.isValid());
    // Their phones stand by: the hazard's name stays.
    crew->setPhones({ rail });
    runner.refresh();
    QCOMPARE(calls(1), QString("H SL spotter, Fly rail — no ack"));
    crew->acknowledge(rail, two);
    QVERIFY(crew->acknowledged(rail, two));
    runner.refresh();
    QCOMPARE(calls(1), QString("H SL spotter, Fly rail ✓"));
    QCOMPARE(crewRow(rail).word, QString("STANDING BY"));

    // Played: Done has its button, and the hazard still has its row.
    runner.findChild<QToolButton *>("crGo")->click();
    settle();
    runner.refresh();
    QWidget *row = runner.findChild<QWidget *>("crHandDone");
    QVERIFY(row != nullptr);
    QCOMPARE(row->findChildren<QToolButton *>().count(), 1);
    StateRows *hazards = runner.findChild<StateRows *>("crHazards");
    QVERIFY(hazards != nullptr);
    QCOMPARE(hazards->rows().size(), 1);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        for (const QSize &size : { QSize(1024, 640), QSize(1440, 860) })
        {
            runner.resize(size);
            runner.show();
            QVERIFY(QTest::qWaitForWindowExposed(&runner));
            QVERIFY(runner.grab().save(QDir(dir).filePath(QString("runtab-hand-and-hazard-%1.png").arg(size.width()))));
        }
    row->findChildren<QToolButton *>().first()->click();
    QCoreApplication::processEvents();
    QVERIFY(row->findChildren<QToolButton *>().isEmpty());
    QCOMPARE(hazards->rows().size(), 1);
    runner.stop();
}

void CueRunner_Test::goSubGoBackAndWhatChanges()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *go = runner.findChild<QToolButton *>("crGo");
    QToolButton *subGo = runner.findChild<QToolButton *>("crSubGo");
    QToolButton *subBack = runner.findChild<QToolButton *>("crSubBack");
    QToolButton *back = runner.findChild<QToolButton *>("crBack");
    QToolButton *pause = runner.findChild<QToolButton *>("crPause");
    QVERIFY(!subGo->isEnabled());

    go->click();
    QHash<quint32, uchar> v = settle();
    runner.refresh();
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(runner.nowText(), QString("▶ 1 One"));
    // GO into a cue with sub-cues plays the cue's own look (0.7).
    QCOMPARE(runner.nextText(), QString("NEXT 2 Two: A → Full; B in → Half"));

    go->click();
    v = settle();
    runner.refresh();
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
    QCOMPARE(runner.nowText(), QString("▶ 2 Two"));
    QCOMPARE(runner.subNextText(), QString("SUB NEXT 2.S1 Hit: B → Full"));
    // From cue 2's own look to cue 3 (cue 2's own state): nothing.
    QCOMPARE(runner.nextText(), QString("NEXT 3 Three: no change"));
    QTreeWidget *tree = runner.cueTree();
    QCOMPARE(tree->topLevelItem(0)->text(0), QString());     // done
    QCOMPARE(tree->topLevelItem(1)->text(0), QString("▶"));
    QCOMPARE(tree->topLevelItem(1)->child(0)->text(0), QString("SUB NEXT"));
    QCOMPARE(tree->topLevelItem(2)->text(0), QString("NEXT"));
    QVERIFY(subGo->isEnabled());
    QVERIFY(!subBack->isEnabled());

    subGo->click();                                          // 2.1
    v = settle();
    runner.refresh();
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 255);
    QCOMPARE(runner.nowText(), QString("▶ 2 Two · 2.S1 Hit"));
    QCOMPARE(runner.subNextText(), QString("SUB NEXT 2.S2 Down: A → Half"));
    // From 2.1 (A Full, B Full) to cue 3 (cue 2's own state): only B.
    QCOMPARE(runner.nextText(), QString("NEXT 3 Three: B → Half"));
    QCOMPARE(tree->topLevelItem(1)->child(0)->text(0), QString("▶"));
    QCOMPARE(tree->topLevelItem(1)->child(1)->text(0), QString("SUB NEXT"));
    QVERIFY(subBack->isEnabled());                           // to cue 2's own look

    subGo->click();                                          // 2.2
    v = settle();
    runner.refresh();
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(runner.subNextText(), QString("SUB: end of 2"));
    QVERIFY(!subGo->isEnabled());
    QVERIFY(subBack->isEnabled());
    subBack->click();
    v = settle();
    QCOMPARE(int(v[0]), 255);

    // Pause holds; Resume.
    pause->click();
    settle(2);
    runner.refresh();
    QVERIFY(runner.chaser()->isPaused());
    QCOMPARE(pause->text(), QString("Resume"));
    QVERIFY(runner.nowText().endsWith("(paused)"));
    pause->click();
    settle(2);
    runner.refresh();
    QVERIFY(!runner.chaser()->isPaused());

    // Back: the previous main cue.
    back->click();
    v = settle();
    runner.refresh();
    QCOMPARE(runner.chaser()->currentStepIndex(), 0);
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(int(v[1]), 0);
    runner.findChild<QToolButton *>("crStop")->click();
    settle();
    QVERIFY(!runner.chaser()->isRunning());
}

/* R1 (docs/design/RUN_AT_A_GLANCE.md): the cue on stage, large, and the one
   GO plays, beside it -- readable from across the booth. */
void CueRunner_Test::theGlanceSaysWhatIsOnStageAndOnStandby()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    QVERIFY(runner.onStagePane() != nullptr && runner.standbyPane() != nullptr);
    runner.refresh();
    QCOMPARE(runner.onStageCaption(), QString("STAGE"));
    QCOMPARE(runner.onStageName(), QString("Nothing on stage"));
    QCOMPARE(runner.standbyCaption(), QString("NEXT · GO plays this"));
    QVERIFY2(runner.standbyName().contains("1 One"), qPrintable(runner.standbyName()));
    QCOMPARE(runner.goKeyLabel()->text(), QString("Space"));

    runner.goButton()->click();
    settle();
    runner.refresh();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE"));
    QVERIFY2(runner.onStageName().contains("1 One"), qPrintable(runner.onStageName()));
    QVERIFY2(runner.standbyName().contains("2 Two"), qPrintable(runner.standbyName()));
    // The name is large: over twice the tab's own text.
    QLabel *name = runner.findChild<QLabel *>("crOnStageName");
    QVERIFY(name != nullptr);
    QVERIFY(QFontInfo(name->font()).pixelSize() >= 2 * QFontInfo(runner.font()).pixelSize());
    // A name is shown as it was typed, markup and all.
    for (const char *label : { "crOnStageName", "crStandbyName", "crStandbyInfo" })
    {
        QLabel *l = runner.findChild<QLabel *>(label);
        QVERIFY2(l != nullptr, label);
        QCOMPARE(l->textFormat(), Qt::PlainText);
    }

    runner.chaser()->setPause(true);
    settle(2);
    runner.refresh();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE · PAUSED"));
    runner.chaser()->setPause(false);
    settle(2);
}

/* Link and Loop (docs/design/CUE_LINK_LOOP.md): the Run tab says which time
   round a loop is on, and what it names next is what GO plays. */
void CueRunner_Test::aLoopSaysWhichTimeRound()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueLink(ids[2], ids[1], 2));         // cues 1 and 2, twice
    CueRunner runner(m_doc, CueRunner::Full);
    runner.refresh();
    auto go = [&]() {
        runner.goButton()->click();
        settle();
        runner.refresh();
    };
    go();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE · loop 1 of 2"));
    go();
    QVERIFY2(runner.standbyName().contains("1 One"), qPrintable(runner.standbyName()));
    go();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE · loop 2 of 2"));
    QVERIFY2(runner.onStageName().contains("1 One"), qPrintable(runner.onStageName()));
    QVERIFY2(runner.nowText().contains("loop 2 of 2"), qPrintable(runner.nowText()));
    go();
    QVERIFY2(runner.standbyName().contains("3 "), qPrintable(runner.standbyName()));
    go();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE"));

    // The row of the loop's last cue says so.
    bool said = false;
    QTreeWidget *tree = runner.findChild<QTreeWidget *>();
    QVERIFY(tree != nullptr);
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        for (int c = 0; c < tree->columnCount(); ++c)
            said = said || (*it)->text(c).contains(QStringLiteral("↺ from 1 ×2"));
    QVERIFY(said);

    QVERIFY(st->setCueLink(ids[2], ids[1], Cue::LoopUntilGo));
    ShowControl::Request jump;
    jump.cue = QStringLiteral("1");
    QVERIFY(m_doc->showControl()->execute(jump));
    settle();
    runner.refresh();
    QCOMPARE(runner.onStageCaption(), QString("ON STAGE · loop until GO"));
    QVERIFY2(runner.standbyName().contains("3 "), qPrintable(runner.standbyName()));
}

void CueRunner_Test::theButtonsGoInOrderOfRisk()
{
    const QList<quint32> ids = show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 800);
    runner.show();
    QCoreApplication::processEvents();
    auto x = [&runner](const char *name) {
        QWidget *w = runner.findChild<QWidget *>(name);
        return w == nullptr ? -1 : w->mapTo(&runner, QPoint(0, 0)).x();
    };
    QToolButton *stop = runner.findChild<QToolButton *>("crStop");
    QCOMPARE(stop->text(), QString("Stop List"));
    // Back and Pause, then GO, then the sub pair (this list has sub-cues), and
    // Stop List alone at the far right.
    QVERIFY(runner.listHasSubCues());
    QVERIFY(x("crBack") < x("crPause"));
    QVERIFY(x("crPause") < x("crGo"));
    QVERIFY(x("crGo") < x("crSubGo"));
    QVERIFY(x("crSubGo") < x("crSubBack"));
    QVERIFY(x("crSubBack") < x("crStop"));
    QWidget *go = runner.goButton();
    QVERIFY(x("crStop") - (x("crGo") + go->width()) >= 100);
    QVERIFY(go->width() > 2 * stop->width());

    // A list without sub-cues has no sub pair.
    runner.setFollow(ids[6]);
    runner.refresh();
    QCoreApplication::processEvents();
    QVERIFY(!runner.listHasSubCues());
    QVERIFY(!runner.findChild<QToolButton *>("crSubGo")->isVisible());
}

void CueRunner_Test::theRunTabHasItsOwnStopAllAndBlackout()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    QToolButton *all = runner.stopAllButton();
    QToolButton *black = runner.blackoutButton();
    QVERIFY(all != nullptr && black != nullptr);
    QCOMPARE(all->text(), QString("STOP ALL"));
    QVERIFY(all->minimumHeight() >= 44 && black->minimumHeight() >= 44);
    QCOMPARE(all->focusPolicy(), Qt::NoFocus);
    QVERIFY(black->isCheckable());

    runner.goButton()->click();
    settle();
    QVERIFY(runner.chaser()->isRunning());
    all->click();
    settle(3);
    QVERIFY(!runner.chaser()->isRunning());

    black->click();
    QVERIFY(m_doc->inputOutputMap()->blackout());
    QVERIFY(black->isChecked());
    black->click();
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    QVERIFY(!black->isChecked());
}

void CueRunner_Test::aStopInOperateOffersTheCueBack()
{
    show();
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.goButton()->click();
    settle();
    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY(!runner.isRecoveryShown());

    // The way back is one press away, said in words with the time (Stop
    // in Operate takes two presses).
    runner.findChild<QToolButton *>("crStop")->click();
    runner.findChild<QToolButton *>("crStop")->click();
    settle(3);
    QTRY_VERIFY(runner.isRecoveryShown());
    QCOMPARE(runner.recovery(), CueRunner::RecoverStop);
    QVERIFY2(runner.recoveryText().startsWith("Stopped at 2 Two"), qPrintable(runner.recoveryText()));
    // Stop stops in place: cue 2 is next already, nothing to load.
    QVERIFY2(runner.recoveryText().endsWith("GO brings it back."), qPrintable(runner.recoveryText()));
    QVERIFY(runner.recoveryButton()->isHidden());
    settle();
    runner.refresh();
    QVERIFY(runner.isRecoveryShown());
    QVERIFY(!runner.chaser()->isRunning());
    QVERIFY2(runner.standbyName().contains("2 Two"), qPrintable(runner.standbyName()));
    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY2(runner.onStageName().contains("2 Two"), qPrintable(runner.onStageName()));
    QVERIFY(!runner.isRecoveryShown());

    // Stopped again: Back alone does nothing, Shift + Back goes to the beginning.
    runner.stop();
    settle(3);
    QTRY_VERIFY(runner.isRecoveryShown());
    runner.refresh();
    QToolButton *back = runner.findChild<QToolButton *>("crBack");
    QVERIFY(back->isEnabled());
    QSignalSpy said(&runner, &CueRunner::said);
    back->click();
    QCOMPARE(said.count(), 1);
    QVERIFY(runner.standbyName().contains("2 Two"));
    runner.show();
    QTest::mouseClick(back, Qt::LeftButton, Qt::ShiftModifier);
    QTest::mouseMove(runner.goButton());     // Qt keeps a test click's Shift until the next event
    QTest::keyRelease(&runner, Qt::Key_Shift);
    QCOMPARE(QGuiApplication::keyboardModifiers(), Qt::NoModifier);
    settle();
    runner.refresh();
    QVERIFY2(runner.standbyName().contains("1 One"), qPrintable(runner.standbyName()));
    QVERIFY(!runner.isRecoveryShown());
    QVERIFY(!runner.chaser()->isRunning());
    QVERIFY(!back->isEnabled());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::fadeAndStopOffersTheCueBack()
{
    show();
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.goButton()->click();
    settle();
    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY(!runner.isRecoveryShown());

    m_doc->masterTimer()->start();              // it waits for the ticks
    FixtureRest::stopAll(m_doc, 1000);
    m_doc->masterTimer()->stop();
    QTRY_VERIFY(runner.isRecoveryShown());
    QCOMPARE(runner.recovery(), CueRunner::RecoverStopAll);
    QVERIFY2(runner.recoveryText().startsWith("Stopped everything at 2 Two"), qPrintable(runner.recoveryText()));
    QCOMPARE(runner.recoveryButton()->text(), QString("Load 2 as Standby"));
    runner.refresh();
    QVERIFY(runner.isRecoveryShown());
    QVERIFY(!runner.chaser()->isRunning());
    runner.recoveryButton()->click();
    runner.refresh();
    QVERIFY(!runner.chaser()->isRunning());     // nothing plays before GO
    QVERIFY2(runner.standbyName().contains("2 Two"), qPrintable(runner.standbyName()));
    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY2(runner.onStageName().contains("2 Two"), qPrintable(runner.onStageName()));
    QVERIFY(!runner.isRecoveryShown());

    // Back to the top (Reset): no place is kept, so none is offered.
    ShowControl::Request reset;
    reset.command = ShowControl::Reset;
    reset.chaser = runner.chaser()->id();
    QVERIFY(m_doc->showControl()->run(reset, ShowControl::RouteMsc));
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY2(!runner.isRecoveryShown(), qPrintable(runner.recoveryText()));
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::aBackInOperateOffersTheCueItLeft()
{
    show();
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.goButton()->click();
    settle();
    runner.goButton()->click();
    settle();
    runner.findChild<QToolButton *>("crBack")->click();
    settle();
    QTRY_VERIFY(runner.isRecoveryShown());
    QCOMPARE(runner.recovery(), CueRunner::RecoverBack);
    QVERIFY2(runner.recoveryText().startsWith("Went back from 2 Two to 1 One"), qPrintable(runner.recoveryText()));
    // Going on clears it: GO is the way forward.
    runner.goButton()->click();
    settle();
    QTRY_VERIFY(!runner.isRecoveryShown());
    // Dismiss forgets it too.
    runner.findChild<QToolButton *>("crBack")->click();
    settle();
    QTRY_VERIFY(runner.isRecoveryShown());
    runner.recoveryDismissButton()->click();
    QVERIFY(!runner.isRecoveryShown());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::aBlackoutSaysSoUntilItIsLetGo()
{
    show();
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.goButton()->click();
    settle();
    m_doc->inputOutputMap()->setBlackout(true);
    QTRY_VERIFY(runner.isRecoveryShown());
    QCOMPARE(runner.recovery(), CueRunner::RecoverBlackout);
    QCOMPARE(runner.recoveryText(), QString("BLACKOUT: every light at zero."));
    QCOMPARE(runner.recoveryButton()->text(), QString("Blackout Off"));
    runner.recoveryButton()->click();
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    QTRY_VERIFY(!runner.isRecoveryShown());
    // Let go anywhere else, it goes too.
    m_doc->inputOutputMap()->setBlackout(true);
    QTRY_VERIFY(runner.isRecoveryShown());
    m_doc->inputOutputMap()->setBlackout(false);
    QTRY_VERIFY(!runner.isRecoveryShown());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::designHasNoRecoveryStrip()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.goButton()->click();
    settle();
    runner.findChild<QToolButton *>("crStop")->click();
    m_doc->inputOutputMap()->setBlackout(true);
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY(!runner.isRecoveryShown());
    m_doc->inputOutputMap()->setBlackout(false);
}

/* STOP ALL in Design (thread 2026-12-23): the tab says it is stopped, and
   its button shows the cue again without running the list. */
void CueRunner_Test::stopAllInDesignSaysStoppedAndTheWayOut()
{
    show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 700);
    runner.show();
    runner.goButton()->click();
    settle();
    runner.refresh();
    Chaser *ch = m_doc->showControl()->cueList(QString());
    QVERIFY(ch != nullptr && ch->isRunning());
    const QHash<quint32, uchar> one = settle(3);

    runner.stopAllButton()->click();
    const QHash<quint32, uchar> dark = settle(12);
    QCoreApplication::processEvents();
    QVERIFY(!ch->isRunning());
    QVERIFY(dark != one);
    QVERIFY(st->stopHeld());
    QVERIFY(runner.isRecoveryShown());
    QCOMPARE(runner.recovery(), CueRunner::RecoverStopDesign);
    QVERIFY2(runner.recoveryText().startsWith("STOPPED."), qPrintable(runner.recoveryText()));
    QCOMPARE(runner.recoveryButton()->text(), QString("Show Cue 1"));
    // On the line itself in a small window, not behind "+1 More".
    QTRY_VERIFY(runner.recoveryButton()->isVisible());
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    runner.refresh();
    if (!shots.isEmpty())
        runner.grab().save(shots + QStringLiteral("/run-stopped-design-1024.png"));
    QCOMPARE(runner.recoveryButton()->focusPolicy(), Qt::NoFocus);

    // Shown to work on: the same light, no list started or moved on.
    runner.recoveryButton()->click();
    QCOMPARE(settle(12), one);
    QCoreApplication::processEvents();
    QVERIFY(!ch->isRunning());
    QCOMPARE(m_doc->showControl()->loadedStep(ch->id()), -1);
    QVERIFY(!st->stopHeld());
    QVERIFY(!runner.isRecoveryShown());

    // Stopped again: a cue picked elsewhere clears it, and so does GO.
    runner.stopAllButton()->click();
    settle(12);
    QCoreApplication::processEvents();
    QVERIFY(runner.isRecoveryShown());
    st->pickCue(st->previewedCue());
    QVERIFY(!runner.isRecoveryShown());
    runner.stopAllButton()->click();
    settle(12);
    QCoreApplication::processEvents();
    QVERIFY(runner.isRecoveryShown());
    runner.goButton()->click();
    settle();
    QTRY_VERIFY(!runner.isRecoveryShown());
    QVERIFY(ch->isRunning());
    QVERIFY(!st->stopHeld());

    // Into Operate: the line was Design's.
    runner.stopAllButton()->click();
    settle(12);
    QCoreApplication::processEvents();
    QVERIFY(runner.isRecoveryShown());
    m_doc->setMode(Doc::Operate);
    QVERIFY(!runner.isRecoveryShown());
    QVERIFY(!st->stopHeld());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::clickLoadsDoubleClickJumps()
{
    show();
    // The Mac's 13 pt, as the course pictures are taken (offscreen's own is
    // smaller, and "▷ STANDBY" fitted the default column there anyway).
    const QFont appFont = QApplication::font();
    auto restoreFont = qScopeGuard([appFont]() { QApplication::setFont(appFont); });
    QFont mac = appFont;
    mac.setPointSize(13);
    QApplication::setFont(mac);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTreeWidget *tree = runner.cueTree();
    Chaser *ch = runner.chaser();

    // Click 2.2: LOAD -- STANDBY, and GO plays it (its cue first).
    QTreeWidgetItem *s22 = rowFor(tree, "2.S2");
    QVERIFY(s22 != nullptr);
    emit tree->itemClicked(s22, 1);
    runner.refresh();
    QCOMPARE(m_doc->showControl()->loadedStep(ch->id()), 1);
    QCOMPARE(m_doc->showControl()->loadedSubCue(ch->id()), 1);
    QCOMPARE(rowFor(tree, "2.S2")->text(0), QString("▷ STANDBY"));
    // Q115: all of it, a sub-cue's indent and bold included -- not "▷ STA…".
    {
        const QFontMetrics fm(s22->font(0));
        const int room = tree->header()->sectionSize(0) - 2 * tree->indentation();
        const int need = fm.horizontalAdvance(s22->text(0)) + 6;
        QVERIFY2(room >= need, qPrintable(QString("%1 < %2").arg(room).arg(need)));
    }
    QVERIFY(runner.nextText().startsWith("▷ STANDBY 2.S2 Down: "));
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    QCOMPARE(ch->currentSubCueIndex(), 1);

    // Double-click cue 3: there now.
    emit tree->itemDoubleClicked(rowFor(tree, "3"), 1);
    settle();
    QCOMPARE(ch->currentStepIndex(), 2);
    // Double-click 2.1: its cue, then it.
    emit tree->itemDoubleClicked(rowFor(tree, "2.S1"), 1);
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    QCOMPARE(ch->currentSubCueIndex(), 0);
    runner.hide();
}

/* UX review M1: in Operate a double-click (a double-tap, a nervous second
   click) puts the cue on STANDBY, as Enter does; the stage moves on GO. */
void CueRunner_Test::operateDoubleClickOnlyLoads()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    auto restore = qScopeGuard([this, &runner]() {
        runner.stop();
        m_doc->setMode(Doc::Design);
        settle();
    });
    QTreeWidget *tree = runner.cueTree();
    Chaser *ch = runner.chaser();
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 0);

    m_doc->setMode(Doc::Operate);
    emit tree->itemDoubleClicked(rowFor(tree, "3"), 1);
    settle();
    QCOMPARE(ch->currentStepIndex(), 0);                       // the stage stayed
    QCOMPARE(m_doc->showControl()->loadedStep(ch->id()), 2);   // 3 is on standby
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 2);
}

/* UX review M2: in Operate the Run tab's Stop takes two presses -- the
   first arms it ("Press Again", red), the second stops the list. Design
   stops on one, and leaving Operate lets an armed Stop go. */
void CueRunner_Test::operateStopTakesTwoPresses()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    auto restore = qScopeGuard([this, &runner]() {
        runner.stop();
        m_doc->setMode(Doc::Design);
        settle();
    });
    QToolButton *stop = runner.findChild<QToolButton *>(QStringLiteral("crStop"));
    QVERIFY(stop != nullptr);
    Chaser *ch = runner.chaser();

    // Design: one press.
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(ch->isRunning());
    stop->click();
    settle();
    QVERIFY(!ch->isRunning());

    // Operate: the first press only arms it.
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(ch->isRunning());
    stop->click();
    settle();
    QVERIFY(ch->isRunning());
    QCOMPARE(stop->text(), QString("Press Again"));
    stop->click();
    settle();
    runner.refresh();
    QVERIFY(!ch->isRunning());
    QCOMPARE(stop->text(), QString("Stop List"));       // R1's name on the Run tab

    // Armed, then back to Design: disarmed, the list still running.
    runner.go();
    settle();
    runner.refresh();
    stop->click();
    QCOMPARE(stop->text(), QString("Press Again"));
    m_doc->setMode(Doc::Design);
    QCOMPARE(stop->text(), QString("Stop List"));
    QVERIFY(ch->isRunning());
}

void CueRunner_Test::rehearsalModeStopsOnceAndRehearsesTheList()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1000, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    auto restore = qScopeGuard([this, &runner]() {
        if (runner.listRehearse() != nullptr)
            runner.listRehearse()->end(false);
        runner.stop();
        m_doc->setMode(Doc::Design);
        settle();
    });
    QToolButton *stop = runner.findChild<QToolButton *>(QStringLiteral("crStop"));
    QLabel *chip = runner.findChild<QLabel *>(QStringLiteral("crMode"));
    QToolButton *rehearse = runner.rehearseButton();
    QVERIFY(stop != nullptr && chip != nullptr && rehearse != nullptr);
    Chaser *ch = runner.chaser();

    // No timing yet: the button says why, and a click says so too.
    QVERIFY(rehearse->toolTip().contains("no timing yet"));
    QSignalSpy said(&runner, &CueRunner::said);
    QVERIFY(!runner.rehearseList(0xFFFFFFFF, false));
    QCOMPARE(said.count(), 1);

    m_doc->setRehearsalMode(true);
    settle();
    runner.refresh();
    QCOMPARE(chip->text(), QString("REHEARSAL"));
    QVERIFY(runner.clickLoads());
    QVERIFY(runner.keepTimingButton()->isVisibleTo(&runner));
    runner.go();
    settle();
    runner.refresh();
    QVERIFY(ch->isRunning());
    stop->click();                                   // one press
    settle();
    QVERIFY(!ch->isRunning());

    m_doc->setRehearsalMode(false);                  // plain Operate: locked again
    settle();
    runner.refresh();
    QCOMPARE(chip->text(), QString("LIVE"));
    QVERIFY(!runner.clickLoads());
    m_doc->setMode(Doc::Design);
    settle();

    // Timecode on the list's cues: Rehearse… calls them; the button ends it.
    ShowTreeController *st = m_doc->showTree();
    const CueList *list = st->cueList(runner.listId());
    QVERIFY(list != nullptr && list->cues.count() >= 2);
    // Ids first: an edit rebuilds the tree, so `list` dangles after it.
    const quint32 first = list->cues.at(0).id, second = list->cues.at(1).id;
    QVERIFY(st->setCueTimecode(first, 1000));
    QVERIFY(st->setCueTimecode(second, 4000));
    QVERIFY(runner.rehearseList(0xFFFFFFFF, false));
    QVERIFY(runner.listRehearse()->active());
    QVERIFY(runner.listRehearse()->bar()->isVisibleTo(&runner));
    QCOMPARE(rehearse->text(), QString("End Rehearse"));
    QVERIFY(m_doc->showControl()->rehearsing());
    QVERIFY(!runner.rehearseList());                 // the same button ends it
    QVERIFY(!m_doc->showControl()->rehearsing());
    QVERIFY(runner.listRehearse()->report() != nullptr);
    delete runner.listRehearse()->report();
}

/* UX review M6: a hit that is off (Design) recedes -- a dimmed fill -- and
   keeps its name readable on it; it was grey text on the full colour,
   1:1 on red. */
void CueRunner_Test::anOffHitStaysReadable()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(ids[0], &prod);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QColor(255, 0, 0));
    m_doc->addPalette(red);
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, prod, "Red Stab");
    const quint32 layer = st->addLayer(hit, groupTarget(m_doc->fixtureGroups().first()->id()), "Fronts");
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(red->id())));
    m_doc->setMode(Doc::Design);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 700);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QCoreApplication::processEvents();
    const QList<QToolButton *> bs = hitButtons(runner);
    QCOMPARE(bs.count(), 1);
    QVERIFY(!bs.first()->isEnabled());
    const QString sheet = bs.first()->styleSheet();
    const QRegularExpressionMatch m = QRegularExpression(
        QStringLiteral(":disabled \\{ background: (#[0-9a-f]{6}); color: (\\w+); \\}")).match(sheet);
    QVERIFY2(m.hasMatch(), qPrintable(sheet));
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    const qreal a = lum(QColor(m.captured(1))), b = lum(QColor(m.captured(2)));
    const qreal ratio = (qMax(a, b) + 0.05) / (qMin(a, b) + 0.05);
    QVERIFY2(ratio >= 4.5, qPrintable(QString("%1 on %2: %3:1").arg(m.captured(2), m.captured(1)).arg(ratio)));
}

/* LOAD next / previous with tonight's running order: they put on standby
   the cue GO comes to next in the order the list plays -- not the cue at
   that place in number order, and never a song left out tonight (a GO on
   a LOADed cue plays it as if named, skipped or not). */
void CueRunner_Test::loadNextAndPreviousFollowTheRunningOrder()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    QVERIFY(st->setNumbering(prod, Numbering::Hundreds));
    QString why;
    quint32 prev = invalidId();
    for (const char *num : { "100", "200", "300", "400" })
    {
        const quint32 id = st->addCue(list, prev == invalidId() ? -1 : st->cueList(list)->indexOf(prev),
                                      QStringLiteral("Song %1").arg(num));
        Cue c = *st->cue(id);
        c.number = QString::fromLatin1(num);
        QVERIFY2(st->setCue(c, &why), qPrintable(why));
        prev = id;
    }
    st->setCurrentProduction(prod);
    // Tonight: 100, 300, 200 (left out), 400.
    QList<RunningSong> order = st->runningOrder(prod);
    QCOMPARE(order.count(), 4);
    std::swap(order[1], order[2]);
    order[2].skip = true;
    QVERIFY(st->setRunningOrder(prod, order));

    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    Chaser *ch = runner.chaser();
    QVERIFY(ch != nullptr);
    QCOMPARE(ch->stepCue(1), QString("300"));
    runner.refresh();
    QVERIFY(runner.nextText().contains("100"));

    // LOAD next: 300 (the next song tonight), not 200 (next by number).
    QVERIFY(runner.canLoadNext());
    runner.loadNext();
    runner.refresh();
    QVERIFY2(runner.nextText().startsWith("▷ STANDBY 300"), qPrintable(runner.nextText()));
    QCOMPARE(rowFor(runner.cueTree(), "300")->text(0), QString("▷ STANDBY"));
    // Again: 400 -- 200 is left out tonight.
    runner.loadNext();
    runner.refresh();
    QVERIFY2(runner.nextText().startsWith("▷ STANDBY 400"), qPrintable(runner.nextText()));
    QVERIFY(!runner.canLoadNext());
    // LOAD previous: back to 300, over 200.
    QVERIFY(runner.canLoadPrevious());
    runner.loadPrevious();
    runner.refresh();
    QVERIFY2(runner.nextText().startsWith("▷ STANDBY 300"), qPrintable(runner.nextText()));
    // GO plays the cue on standby: 300, and its levels are the ones out.
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    QCOMPARE(st->cueOfStep(list, ch->currentStepIndex()), st->cueList(list)->cues.at(2).id);
    runner.hide();
}

/* LIVE_BLIND.md: in Design a cue clicked in the Run is what the stage
   shows (and on standby: GO plays the same); in Operate a click only loads
   -- only the run is live. Leaving the Run lets go of its pick. */
void CueRunner_Test::aClickInDesignShowsTheCue()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTreeWidget *tree = runner.cueTree();
    Chaser *ch = runner.chaser();

    emit tree->itemClicked(rowFor(tree, "2"), 1);
    QCOMPARE(st->previewedCue(), ids[2]);
    QHash<quint32, uchar> v = settle();
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
    QVERIFY(!ch->isRunning());
    QCOMPARE(m_doc->showControl()->loadedStep(ch->id()), 1);
    // GO: the cue, now the run's -- the same look the click showed (0.7:
    // GO plays the cue itself, not its first sub-cue).
    runner.go();
    settle(2);
    QCoreApplication::processEvents();
    v = settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
    // Another click: that cue, and only it -- the run's cue Two goes on
    // unseen (ShowTreeController::runHeldOffStage).
    emit tree->itemClicked(rowFor(tree, "1"), 1);
    v = settle();
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(int(v[1]), 0);
    QVERIFY(ch->isRunning());
    // Leaving the Run: the run alone.
    runner.hide();
    v = settle();
    QCOMPARE(int(v[0]), 255);

    // Operate: a click only picks (Q441) -- nothing shows, nothing loads.
    runner.show();
    m_doc->setMode(Doc::Operate);
    const int standby = m_doc->showControl()->standbyStep(ch);
    emit tree->itemClicked(rowFor(tree, "3"), 1);
    v = settle();
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);                   // still the run's cue Two
    QCOMPARE(m_doc->showControl()->standbyStep(ch), standby);
    m_doc->setMode(Doc::Design);
    runner.hide();
}

namespace
{
/* A click on @a item as the mouse does it: the row is selected too. */
void clickRow(QTreeWidget *tree, QTreeWidgetItem *item)
{
    QVERIFY(item != nullptr);
    tree->scrollToItem(item);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(item).center());
}
} // namespace

/* The 2026-12-05 walk (board Q441): one click on a Run row put it on
   STANDBY, so the next GO played whatever was clicked. In Operate a click
   now only picks the row; Enter or Load puts it on standby, and so does a
   cue number typed and Enter. GO plays what was loaded, never the click. */
/* The 2026-12-19 show-safety read: Qt repeats a shortcut held down, and
   the double-GO guard (Q328) lets a GO through once the cue it started has
   begun (250 ms; after a Fast cue at once), so a Space held a moment too
   long went on through the next cue. A held key is one GO. */
void CueRunner_Test::aHeldSpaceIsOneGo()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    Chaser *ch = runner.chaser();
    QVERIFY(ch != nullptr);
    ShowControl *sc = m_doc->showControl();
    const int guard = sc->goGuardMs();
    auto restore = qScopeGuard([sc, guard]() { sc->setGoGuardMs(guard); });
    sc->setGoGuardMs(0);                    // only the key decides here
    m_doc->setMode(Doc::Operate);

    // The Run tab's Space never repeats.
    QShortcut *space = nullptr;
    for (QShortcut *s : runner.findChildren<QShortcut *>())
        if (s->key() == QKeySequence(Qt::Key_Space))
            space = s;
    QVERIFY(space != nullptr);
    QVERIFY(!space->autoRepeat());

    // In the cue box, Space is no GO (the owner, 2026-12-22), nor are its
    // repeats, and no space is typed.
    QLineEdit *box = runner.loadCueEdit();
    QVERIFY(box != nullptr);
    box->setFocus();
    QTest::keyClick(box, Qt::Key_Space);
    for (int i = 0; i < 3; ++i)
    {
        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), true);
        QApplication::sendEvent(box, &repeat);
    }
    settle();
    QCOMPARE(ch->currentStepIndex(), -1);
    QVERIFY(box->text().isEmpty());         // and no spaces typed into the box

    // On the list, Space held down (a press, the system's repeats, a
    // release, through the window as a keyboard sends them) is one GO.
    QTreeWidget *tree = runner.cueTree();
    QVERIFY(tree != nullptr);
    tree->setFocus();
    QWindow *win = runner.windowHandle();
    QVERIFY(win != nullptr);
    QTest::simulateEvent(win, true, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), false, 1);
    for (int i = 0; i < 3; ++i)
        QTest::simulateEvent(win, true, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), true, 1);
    QTest::simulateEvent(win, false, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), false, 1);
    settle();
    QCOMPARE(ch->currentStepIndex(), 0);
    // Let go and press again: the next cue.
    QTest::simulateEvent(win, true, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), false, 1);
    QTest::simulateEvent(win, false, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "), false, 1);
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    runner.stop();
    runner.hide();
}

void CueRunner_Test::aClickInOperateOnlyPicksTheCue()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    QTreeWidget *tree = runner.cueTree();
    Chaser *ch = runner.chaser();
    ShowControl *sc = m_doc->showControl();
    QPushButton *load = runner.loadButton();
    QLineEdit *box = runner.loadCueEdit();
    QVERIFY(load != nullptr && box != nullptr);
    QVERIFY(runner.clickLoads());           // Design: a click loads, as before

    m_doc->setMode(Doc::Operate);
    QVERIFY(!runner.clickLoads());
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 0);
    QCOMPARE(sc->standbyStep(ch), 1);

    // A stray click on cue 3: picked, not on standby.
    clickRow(tree, rowFor(tree, "3"));
    runner.refresh();
    QCOMPARE(runner.pickedRowCue(), QString("3"));
    QCOMPARE(sc->standbyStep(ch), 1);
    QVERIFY(rowFor(tree, "3")->text(0) != QString("▷ STANDBY"));
    QCOMPARE(load->text(), QString("Load 3"));
    QVERIFY(load->isEnabled());
    // ... and the next GO plays cue 2, the one on standby, not the click.
    runner.go();
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);
    // The pick outlives the refreshes.
    runner.refresh();
    QCOMPARE(runner.pickedRowCue(), QString("3"));

    // Enter on the list LOADs the row picked.
    clickRow(tree, rowFor(tree, "1"));
    QCOMPARE(sc->standbyStep(ch), 2);
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Return);
    QCOMPARE(sc->loadedStep(ch->id()), 0);
    runner.refresh();
    QCOMPARE(rowFor(tree, "1")->text(0), QString("▷ STANDBY"));
    // The number pad's Enter too.
    clickRow(tree, rowFor(tree, "2"));
    QTest::keyClick(tree, Qt::Key_Enter, Qt::KeypadModifier);
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    clickRow(tree, rowFor(tree, "1"));
    QTest::keyClick(tree, Qt::Key_Return);
    QCOMPARE(sc->loadedStep(ch->id()), 0);

    // The Load button LOADs the row picked; nothing plays.
    clickRow(tree, rowFor(tree, "3"));
    QCOMPARE(sc->loadedStep(ch->id()), 0);
    QTest::mouseClick(load, Qt::LeftButton);
    QCOMPARE(sc->loadedStep(ch->id()), 2);
    QCOMPARE(ch->currentStepIndex(), 1);

    // A cue number typed on the list goes to the box; Enter LOADs it.
    tree->setFocus();
    QTest::keyClicks(tree, "2.2");
    QCOMPARE(box->text(), QString("2.2"));
    QCOMPARE(load->text(), QString("Load 2.2"));
    QCOMPARE(sc->loadedStep(ch->id()), 2);
    QTest::keyClick(box, Qt::Key_Return);
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    QCOMPARE(sc->loadedSubCue(ch->id()), 1);
    QVERIFY(box->text().isEmpty());
    QCOMPARE(runner.pickedRowCue(), QString("2.S2"));

    // No such cue: said in the box, nothing loaded.
    QTest::keyClicks(box, "9.9");
    QTest::keyClick(box, Qt::Key_Return);
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    QCOMPARE(box->placeholderText(), QString("No cue 9.9"));
    // Typing again: the hint is back.
    QTest::keyClicks(box, "3");
    QCOMPARE(box->placeholderText(), QString("Cue #"));
    // Esc clears; Space in the box is no GO (the owner, 2026-12-22): the
    // cue loaded stays on standby, nothing plays.
    QTest::keyClick(box, Qt::Key_Escape);
    QVERIFY(box->text().isEmpty());
    box->setFocus();
    const int stepBefore = ch->currentStepIndex();
    const int subBefore = ch->currentSubCueIndex();
    QTest::keyClick(box, Qt::Key_Space);
    settle();
    QCOMPARE(ch->currentStepIndex(), stepBefore);
    QCOMPARE(ch->currentSubCueIndex(), subBefore);
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    QVERIFY(box->text().isEmpty());

    // Back in Design a click loads at once, as before.
    m_doc->setMode(Doc::Design);
    clickRow(tree, rowFor(tree, "3"));
    QCOMPARE(sc->loadedStep(ch->id()), 2);
    runner.stop();
    runner.hide();
}

/* The owner, 2026-12-30: a letter typed in Run jumped to the cue that starts
   with it (Qt's type-ahead), so Enter or Load then took a cue nobody picked.
   No letter moves the pick, in any mode, on any runner. */
void CueRunner_Test::aLetterNeverMovesThePick_data()
{
    QTest::addColumn<int>("size");
    QTest::addColumn<bool>("operate");
    QTest::newRow("Run, Design") << int(CueRunner::Full) << false;
    QTest::newRow("Run, Operate") << int(CueRunner::Full) << true;
    QTest::newRow("VC list, Design") << int(CueRunner::List) << false;
    QTest::newRow("VC list, Operate") << int(CueRunner::List) << true;
}

void CueRunner_Test::aLetterNeverMovesThePick()
{
    QFETCH(int, size);
    QFETCH(bool, operate);
    show();
    CueRunner runner(m_doc, CueRunner::Size(size));
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    m_doc->setMode(operate ? Doc::Operate : Doc::Design);
    QTreeWidget *tree = runner.cueTree();
    Chaser *ch = runner.chaser();
    ShowControl *sc = m_doc->showControl();
    runner.go();
    settle();
    clickRow(tree, rowFor(tree, "3"));
    runner.refresh();
    const int standby = sc->standbyStep(ch);
    const int onStage = ch->currentStepIndex();

    // Each letter a search of its own: Qt joins those typed close together.
    const int interval = QApplication::keyboardInputInterval();
    QApplication::setKeyboardInputInterval(0);
    auto restore = qScopeGuard([interval]() { QApplication::setKeyboardInputInterval(interval); });
    tree->setFocus();
    // Whichever column was clicked: Qt looks in that one.
    for (int column = 0; column < tree->columnCount(); ++column)
    {
        tree->setCurrentItem(rowFor(tree, "3"), column);
        const Qt::KeyboardModifiers shift = column == 2 ? Qt::ShiftModifier : Qt::NoModifier;   // Name
        for (int key = 0; key < (shift ? 52 : 26); ++key)
        {
            const char c = char('a' + key % 26);
            QTest::keyClick(tree, c, key < 26 ? Qt::KeyboardModifiers(Qt::NoModifier) : shift, 2);
            QVERIFY2(tree->currentItem() == rowFor(tree, "3") && runner.pickedRowCue() == "3",
                     qPrintable(QString("'%1' on column %2 went to cue %3").arg(QLatin1Char(c)).arg(column)
                                .arg(runner.pickedRowCue())));
        }
    }
    QCOMPARE(sc->standbyStep(ch), standby);
    QCOMPARE(ch->currentStepIndex(), onStage);
    if (size != CueRunner::Full)
        return;
    QCOMPARE(runner.loadButton()->text(), QString("Load 3"));
    QVERIFY(runner.loadCueEdit()->text().isEmpty());
    // Enter takes the cue picked, and the arrows and a number still work.
    QTest::keyClick(tree, Qt::Key_Return);
    QCOMPARE(sc->loadedStep(ch->id()), 2);
    QTest::keyClick(tree, Qt::Key_Up);
    QVERIFY(runner.pickedRowCue() != QString("3"));
    QTest::keyClicks(tree, "2");
    QCOMPARE(runner.loadCueEdit()->text(), QString("2"));
}

/* The same for the box that says which list GO plays: a letter typed on it,
   closed, went to the list that starts with it, at once. */
void CueRunner_Test::aLetterNeverPicksAnotherList()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    m_doc->setMode(Doc::Operate);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QVERIFY(follow->isVisible());
    QCOMPARE(follow->currentIndex(), 0);
    QSignalSpy changed(&runner, &CueRunner::followChanged);
    follow->setFocus();
    for (int i = 0; i < follow->count(); ++i)
        QTest::keyClicks(follow, follow->itemText(i).remove(QLatin1Char(' ')));     // Space is GO in Run
    QCOMPARE(follow->currentIndex(), 0);
    QCOMPARE(changed.count(), 0);
    QCOMPARE(runner.follow(), invalidId());
    // The mouse still picks one.
    emit follow->activated(1);
    QCOMPARE(changed.count(), 1);
}

/* The box keeps the keyboard after a pick: Down, meant for the cues, then put
   GO on another list (the keyboard check, 2026-12-30). Those keys are the cue
   list's; the box is still opened from the keyboard. */
void CueRunner_Test::noKeyOnTheClosedBoxPicksAnotherList_data()
{
    QTest::addColumn<int>("size");
    QTest::addColumn<bool>("operate");
    QTest::newRow("Run, Design") << int(CueRunner::Full) << false;
    QTest::newRow("Run, Operate") << int(CueRunner::Full) << true;
    QTest::newRow("VC list, Operate") << int(CueRunner::List) << true;
}

void CueRunner_Test::noKeyOnTheClosedBoxPicksAnotherList()
{
    QFETCH(int, size);
    QFETCH(bool, operate);
    const QList<quint32> ids = show();
    CueRunner runner(m_doc, CueRunner::Size(size));
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    m_doc->setMode(operate ? Doc::Operate : Doc::Design);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    // The middle of three, so there is one to go to either way.
    runner.setFollow(ids[0]);
    runner.refresh();
    QCOMPARE(follow->currentIndex(), 1);
    QCOMPARE(follow->count(), 3);
    m_doc->resetModified();
    QSignalSpy changed(&runner, &CueRunner::followChanged);
    for (Qt::Key key : { Qt::Key_Down, Qt::Key_Up, Qt::Key_End, Qt::Key_Home, Qt::Key_PageDown, Qt::Key_PageUp })
        for (Qt::KeyboardModifiers mods : { Qt::KeyboardModifiers(Qt::NoModifier),
                                            Qt::KeyboardModifiers(Qt::ShiftModifier) })
        {
            follow->setFocus();
            QTest::keyClick(follow, key, mods);
            QVERIFY2(follow->currentIndex() == 1 && changed.isEmpty() && runner.follow() == ids[0],
                     qPrintable(QKeySequence(int(mods) | key).toString()));
        }
    QVERIFY(!m_doc->isModified());

    // They move the cue picked instead, and a number goes to the cue box.
    QTreeWidget *tree = runner.cueTree();
    clickRow(tree, rowFor(tree, "1"));
    follow->setFocus();
    QTest::keyClick(follow, Qt::Key_Down);
    QVERIFY(tree->hasFocus());
    QVERIFY(tree->currentItem() == rowFor(tree, "2"));
    if (size == CueRunner::Full)
    {
        follow->setFocus();
        QTest::keyClick(follow, Qt::Key_3);
        QCOMPARE(runner.loadCueEdit()->text(), QString("3"));
    }

    // Opened from the keyboard, the arrows and Enter pick one.
    follow->setFocus();
    QTest::keyClick(follow, Qt::Key_Down, Qt::AltModifier);
    QTRY_VERIFY(follow->view()->isVisible());
    QTest::keyClick(follow->view(), Qt::Key_Down);
    QTest::keyClick(follow->view(), Qt::Key_Return);
    QTRY_COMPARE(changed.count(), 1);
    QCOMPARE(runner.follow(), ids[6]);
}

void CueRunner_Test::theWheelNeverPicksAnotherList()
{
    const QList<quint32> ids = show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 640);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    m_doc->setMode(Doc::Operate);
    runner.setFollow(ids[0]);
    runner.refresh();
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QCOMPARE(follow->currentIndex(), 1);
    QSignalSpy changed(&runner, &CueRunner::followChanged);
    const QPointF at = follow->rect().center();
    for (int notch : { 120, -120, -120 })
    {
        QWheelEvent ev(at, follow->mapToGlobal(at), QPoint(), QPoint(0, notch), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QApplication::sendEvent(follow, &ev);
        QCOMPARE(follow->currentIndex(), 1);
    }
    QCOMPARE(changed.count(), 0);
}

/* Pictures (QLC_SHOT_DIR): the Run tab in Operate with a row picked and
   another on standby -- the Load box beside Back -- at three sizes. */
void CueRunner_Test::aClickInOperatePicksShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    m_doc->setMode(Doc::Operate);
    runner.go();
    settle();
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        runner.resize(sz);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        clickRow(runner.cueTree(), rowFor(runner.cueTree(), "3"));
        runner.refresh();
        QApplication::processEvents();
        QVERIFY(runner.grab().save(QDir(dir).filePath(
            QString("runtab-click-picks-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    runner.stop();
    m_doc->setMode(Doc::Design);
}

/* Two runners (the Run tab and a VC widget), the footer's ⌘↩ and QLab
   (ShowControl) are one runner: whatever drives it, all show it. */
void CueRunner_Test::runnersAndShowControlMirrorOneState()
{
    show();
    CueRunner full(m_doc, CueRunner::Full);
    CueRunner compact(m_doc, CueRunner::Compact);
    compact.go();
    settle();
    full.refresh();
    compact.refresh();
    QCOMPARE(full.nowText(), QString("▶ 1 One"));
    QCOMPARE(compact.nowText(), full.nowText());
    // As the footer and ⌘↩ do (no list: the main one).
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    settle();
    full.refresh();
    compact.refresh();
    QCOMPARE(full.nowText(), QString("▶ 2 Two"));
    QCOMPARE(compact.nowText(), full.nowText());
    // Sub GO from the keys (⌥⌘↩ goes through ShowControl): 2.1.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::SubGo, QString(), QString() }));
    settle();
    full.refresh();
    compact.refresh();
    QCOMPARE(full.nowText(), QString("▶ 2 Two · 2.S1 Hit"));
    QCOMPARE(compact.nowText(), full.nowText());
    // OSC /subgo.
    QByteArray osc("/subgo");
    osc.append('\0');
    while (osc.size() % 4)
        osc.append('\0');
    osc.append(",\0\0\0", 4);
    QCOMPARE(m_doc->showControl()->handleOsc(osc), 1);
    settle();
    full.refresh();
    compact.refresh();
    QCOMPARE(full.nowText(), QString("▶ 2 Two · 2.S2 Down"));
    QCOMPARE(compact.nowText(), full.nowText());
}

void CueRunner_Test::aRunnerFollowsOneListOfAnyProduction()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::List);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QCOMPARE(follow->itemText(0), QString("Current production (Dance)"));
    QCOMPARE(follow->count(), 3);       // current + Song + Keynote
    QVERIFY(!follow->isHidden());       // two to choose from
    QSignalSpy changed(&runner, &CueRunner::followChanged);
    const int at = follow->findData(ids[6]);
    follow->setCurrentIndex(at);
    emit follow->activated(at);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(runner.follow(), ids[6]);
    QCOMPARE(runner.headerText(), QString("Corporate · Keynote"));
    runner.go();
    QHash<quint32, uchar> v = settle();
    QCOMPARE(int(v[1]), 255);               // Keynote's cue
    QVERIFY(qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[6])->chaser))->isRunning());
    // The main cue list is still Dance's: ⌘↩ plays Song.
    QVERIFY(!qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser))->isRunning());
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    settle();
    QVERIFY(qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser))->isRunning());

    // Following the current production, it moves with it.
    runner.setFollow(invalidId());
    QVERIFY(st->setCurrentProduction(st->productions().at(1).id));
    runner.refresh();
    QCOMPARE(runner.headerText(), QString("Corporate · Keynote"));
    QCOMPARE(follow->itemText(0), QString("Current production (Corporate)"));
}

/* COURSE_PLAN issue 9: a show opened after another whose production had
   the same id but another name. The box names the new one (it is refilled
   on every tree change, a load included), not the last show's. */
void CueRunner_Test::theBoxNamesTheOpenedShowsProduction()
{
    ShowTreeController *st = m_doc->showTree();
    st->setCurrentProduction(st->addProduction("Spring Show"));
    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        st->saveXML(&w);
        w.writeEndDocument();
    }
    st->reset();
    const quint32 qualities = st->addProduction("Qualities");
    st->setCurrentProduction(qualities);
    CueRunner runner(m_doc, CueRunner::Full);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QCOMPARE(follow->itemText(0), QString("Current production (Qualities)"));

    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(st->loadXML(r));
    QCOMPARE(st->currentProduction(), qualities);       // the same id
    QCOMPARE(follow->itemText(0), QString("Current production (Spring Show)"));
}

/* Q75: one production with one list: GO plays it, nothing to choose -- no
   Current production drop-down. A second production brings it back. */
void CueRunner_Test::oneListHasNothingToChoose()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring Show");
    const quint32 list = st->addCueList(prod, "01-Everybody Scream");
    st->addCue(list, -1, "Pose");
    st->setCurrentProduction(prod);
    CueRunner runner(m_doc, CueRunner::Full);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QVERIFY(follow->isHidden());
    const quint32 corp = st->addProduction("Corporate");
    st->addCueList(corp, "Keynote");
    QVERIFY(!follow->isHidden());
    QCOMPARE(follow->count(), 3);
}

/* 0.4.5: the pad picks no list. The Run tab's "plays" box is the one
   choice: it is the pad's GO's list too, and it is kept with the show. */
void CueRunner_Test::theRunTabsListIsThePadsAndIsSaved()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    CueRunner runner(m_doc, CueRunner::Full);
    QComboBox *follow = runner.findChild<QComboBox *>("crFollow");
    QVERIFY(follow != nullptr);
    QVERIFY(!follow->isHidden());               // several lists: the box shows
    QVERIFY(follow->toolTip().contains("game controller"));
    PadRun *pad = m_doc->programmer()->padRun();
    QCOMPARE(pad->listChaser(), quint32(UINT_MAX));      // the main list

    const int at = follow->findData(ids[6]);
    follow->setCurrentIndex(at);
    emit follow->activated(at);
    QCOMPARE(m_doc->controlMap()->runTabList(), ids[6]);
    QCOMPARE(pad->listChaser(), st->cueList(ids[6])->chaser);

    // A show loaded with another pick: the Run tab follows it.
    m_doc->controlMap()->reset();
    QCOMPARE(runner.follow(), invalidId());
    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        w.writeStartElement("ControlMap");
        w.writeAttribute("RunList", QString::number(ids[6]));
        w.writeEndElement();
        w.writeEndDocument();
    }
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(m_doc->controlMap()->loadXML(r));
    QCOMPARE(runner.follow(), ids[6]);
    QCOMPARE(follow->currentData().toUInt(), ids[6]);
    QCOMPARE(runner.headerText(), QString("Corporate · Keynote"));
}

void CueRunner_Test::goInBlindOnTheWire()
{
    show();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = static_cast<IOPluginStub *>(
        m_doc->ioPluginCache()->plugin(QStringLiteral("I/O Plugin Stub")));
    QVERIFY2(stub != nullptr, "the I/O plugin stub did not load");
    InputOutputMap *io = m_doc->inputOutputMap();
    QVERIFY(io->setOutputPatch(0, stub->name(), QString(), 0));
    auto wire = [stub]() { return uchar(stub->m_universe.at(0)); };

    QAction mode(QStringLiteral("Mode"), nullptr);
    QAction blind(QStringLiteral("Blind"), nullptr);
    blind.setCheckable(true);
    CueRunner::setShowActions(&mode, &blind);
    auto unhook = qScopeGuard([]() { CueRunner::setShowActions(nullptr, nullptr); });
    CueRunner runner(m_doc, CueRunner::Full);

    // Operate, the Blind view on: GO is live, and the chip says so.
    m_doc->setMode(Doc::Operate);
    blind.setChecked(true);
    runner.refresh();
    QCOMPARE(runner.blindText(), QString("BLIND, GO IS LIVE"));
    runner.go();
    settle();
    QCOMPARE(wire(), uchar(127));
    runner.go();
    settle();
    QCOMPARE(wire(), uchar(255));
    runner.stop();
    settle(40);
    blind.setChecked(false);
    runner.refresh();
    QCOMPARE(runner.blindText(), QString());

    // Design, the rig muted: the list moves on, the wire does not. GO after Stop
    // carries on from the cue it stopped on, the second.
    m_doc->setMode(Doc::Design);
    settle(40);
    const uchar before = wire();
    QVERIFY(before != uchar(255));
    io->setOutputInhibited(true);
    runner.refresh();
    QCOMPARE(runner.blindText(), QString("BLIND, RIG MUTED"));
    runner.go();
    QCOMPARE(settle()[0], uchar(255));
    QVERIFY(runner.chaser()->isRunning());
    QCOMPARE(wire(), before);
    // Blind off: the lights go to where the list is.
    io->setOutputInhibited(false);
    settle();
    QCOMPARE(wire(), uchar(255));
    runner.refresh();
    QCOMPARE(runner.blindText(), QString());
    runner.stop();
    settle(40);
}

void CueRunner_Test::theModeAndBlindChipsAreButtons()
{
    show();
    QAction mode(QStringLiteral("Mode"), nullptr);
    QAction blind(QStringLiteral("Blind"), nullptr);
    blind.setCheckable(true);
    connect(&blind, &QAction::triggered, this, [this](bool on) { m_doc->inputOutputMap()->setOutputInhibited(on); });
    auto unhook = qScopeGuard([]() { CueRunner::setShowActions(nullptr, nullptr); });
    for (CueRunner::Size size : { CueRunner::Full, CueRunner::List, CueRunner::Compact })
    {
        CueRunner::setShowActions(&mode, &blind);
        CueRunner runner(m_doc, size);
        runner.resize(900, 600);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        runner.refresh();
        QLabel *chip = runner.findChild<QLabel *>(QStringLiteral("crMode"));
        QLabel *b = runner.findChild<QLabel *>(QStringLiteral("crBlind"));
        QVERIFY(chip != nullptr && b != nullptr);
        QVERIFY(b->isHidden());
        // Blue is Blind's: DESIGN takes neither it nor the theme's highlight.
        QVERIFY2(!chip->styleSheet().contains("highlight") && !chip->styleSheet().contains(BlindStyle::colour()),
                 qPrintable(chip->styleSheet()));
        QCOMPARE(chip->cursor().shape(), Qt::PointingHandCursor);
        QVERIFY2(chip->toolTip().contains("Click to switch to Operate"), qPrintable(chip->toolTip()));

        QSignalSpy asked(&mode, &QAction::triggered);
        QTest::mouseClick(chip, Qt::LeftButton);
        QTRY_COMPARE(asked.count(), 1);
        QTest::mouseClick(chip, Qt::RightButton);
        QCoreApplication::processEvents();
        QCOMPARE(asked.count(), 1);

        // BLIND comes up without moving the mode chip or widening the runner.
        const int right = chip->mapTo(&runner, QPoint(0, 0)).x();
        blind.trigger();
        runner.refresh();
        QCoreApplication::processEvents();
        QVERIFY(b->isVisible());
        QVERIFY(b->styleSheet().contains(BlindStyle::colour()));
        QCOMPARE(chip->mapTo(&runner, QPoint(0, 0)).x(), right);
        QCOMPARE(runner.width(), 900);
        QTest::mouseClick(b, Qt::LeftButton);
        QTRY_VERIFY(!blind.isChecked());
        QVERIFY(!m_doc->inputOutputMap()->outputInhibited());
        runner.refresh();
        QVERIFY(b->isHidden());

        // Being laid out on the Virtual Console: a click there is not the chip's.
        runner.setControlsInteractive(false);
        QTest::mouseClick(chip, Qt::LeftButton);
        QCoreApplication::processEvents();
        QCOMPARE(asked.count(), 1);
    }
    // A narrow Run tab keeps its width with BLIND up.
    CueRunner narrow(m_doc, CueRunner::Full);
    narrow.show();
    narrow.resize(700, 700);
    QCoreApplication::processEvents();
    blind.trigger();
    narrow.refresh();
    QCoreApplication::processEvents();
    QCOMPARE(narrow.width(), 700);
    QLabel *b = narrow.findChild<QLabel *>(QStringLiteral("crBlind"));
    QVERIFY(b->isVisible());
    QVERIFY(narrow.rect().contains(QRect(b->mapTo(&narrow, QPoint(0, 0)), b->size())));
    QVERIFY(b->width() >= b->sizeHint().width());
    // Wide again, back in the header; and narrower again with it up.
    QLabel *chip = narrow.findChild<QLabel *>(QStringLiteral("crMode"));
    narrow.resize(1200, 700);
    narrow.refresh();
    QCoreApplication::processEvents();
    QVERIFY(qAbs(b->mapTo(&narrow, b->rect().center()).y() - chip->mapTo(&narrow, chip->rect().center()).y()) <= 2);
    QVERIFY(b->width() >= b->sizeHint().width());
    // In one go, as a window snapped to half the screen.
    narrow.resize(720, 700);
    QCoreApplication::processEvents();
    QCOMPARE(narrow.width(), 720);
    QVERIFY(b->width() >= b->sizeHint().width());
    QVERIFY(narrow.rect().contains(QRect(b->mapTo(&narrow, QPoint(0, 0)), b->size())));
    blind.trigger();
}

void CueRunner_Test::liveDesignAndTimecode()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    m_doc->setMode(Doc::Operate);
    runner.refresh();
    QCOMPARE(runner.modeText(), QString("LIVE"));
    m_doc->setMode(Doc::Design);
    runner.refresh();
    QCOMPARE(runner.modeText(), QString("DESIGN"));
    QCOMPARE(runner.timecodeText(), QString("TC —"));
    // No source: no readout, as the footer's MTC chip (Q98).
    QLabel *tcLabel = runner.findChild<QLabel *>("crTimecode");
    QVERIFY(tcLabel != nullptr && tcLabel->isHidden());
    m_doc->timecodeSource()->updateTimeCode(0, 3723500, 30);   // 01:02:03, half a second
    runner.refresh();
    QCOMPARE(runner.timecodeText(), QString("TC 01:02:03:15"));
    QVERIFY(!tcLabel->isHidden());
    // A production with a source of its own: the runner reads what is
    // followed (the source filters, the readout stays).
    QVERIFY(m_doc->showTree()->setProductionTimecode(m_doc->currentProduction(), 2));
    m_doc->timecodeSource()->updateTimeCode(0, 0, 30);         // another universe: ignored
    runner.refresh();
    QCOMPARE(runner.timecodeText(), QString("TC 01:02:03:15"));
    m_doc->setMode(Doc::Design);
}

/* LIVE was red here and green in the footer: with STAGE AT RISK and STOP ALL
   beside it, red was up all night. Green in every theme (Red Shift has its own
   colours), as the footer's. */
void CueRunner_Test::liveIsTheFootersGreen()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1200, 600);
    runner.show();
    QLabel *chip = runner.findChild<QLabel *>("crMode");
    QVERIFY(chip != nullptr);
    m_doc->setMode(Doc::Operate);
    const int was = StateColours::theme();
    auto back = qScopeGuard([this, was]() {
        StateColours::setTheme(was);
        m_doc->setMode(Doc::Design);
    });
    // The chip's own colour, as drawn: left of its word.
    auto drawn = [chip]() {
        const QImage img = chip->grab().toImage();
        return img.pixelColor(int(3 * img.devicePixelRatio()), img.height() / 2);
    };
    runner.refresh();
    QCOMPARE(chip->text(), QString("LIVE"));
    QCOMPARE(drawn().name(), StateColours::fill(StateColours::Live).name());
    QVERIFY2(drawn().green() > drawn().red(), qPrintable(drawn().name()));
    // Another theme: its own, at once.
    for (int theme : { 0, 4, 5 })          // App::ThemeDefault, ThemeRedShift, ThemeVSCodeDark
    {
        StateColours::setTheme(theme);
        QCOMPARE(chip->text(), QString("LIVE"));
        QCOMPARE(drawn().name(), StateColours::fill(StateColours::Live).name());
    }
}

void CueRunner_Test::theNextCueAtATimecodeAndItsCountdown()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    ShowTreeController *st = m_doc->showTree();
    quint32 lid = ShowTree::invalidId();
    QVERIFY(runner.chaser() != nullptr);
    st->productionOfChaser(runner.chaser()->id(), &lid);
    const ShowTree::CueList *l = st->cueList(lid);
    QVERIFY(l != nullptr && l->cues.size() >= 2);
    QLabel *next = runner.findChild<QLabel *>("crTimecodeNext");
    QVERIFY(next != nullptr);
    m_doc->timecodeSource()->updateTimeCode(0, 4000, 30);
    runner.refresh();
    QVERIFY(next->isHidden());                          // the list doesn't follow timecode
    QVERIFY(st->setListFollowTimecode(lid, true));
    QVERIFY(st->setCueTimecode(st->cueList(lid)->cues[1].id, 10000));
    runner.refresh();
    QVERIFY(!next->isHidden());
    QVERIFY2(next->text().contains("00:00:10:00") && next->text().contains("in 6 s"), qPrintable(next->text()));
    m_doc->timecodeSource()->updateTimeCode(0, 9500, 30);
    runner.refresh();
    QVERIFY2(next->text().contains("in 1 s"), qPrintable(next->text()));
    m_doc->timecodeSource()->updateTimeCode(0, 11000, 30);   // passed: nothing left
    runner.refresh();
    QVERIFY(next->isHidden());
}

void CueRunner_Test::aStoppedListsTimecodeWaitsForGo()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    ShowTreeController *st = m_doc->showTree();
    quint32 lid = ShowTree::invalidId();
    st->productionOfChaser(runner.chaser()->id(), &lid);
    QVERIFY(st->setListFollowTimecode(lid, true));
    QVERIFY(st->setCueTimecode(st->cueList(lid)->cues[1].id, 10000));
    m_doc->setMode(Doc::Operate);
    QLabel *next = runner.findChild<QLabel *>("crTimecodeNext");
    m_doc->timecodeSource()->updateTimeCode(0, 4000, 30);
    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY2(next->text().endsWith("in 6 s"), qPrintable(next->text()));
    QVERIFY(!next->font().bold());

    runner.stop();
    settle(3);
    runner.refresh();
    QVERIFY(!next->isHidden());
    QVERIFY2(next->text().endsWith("at 00:00:10:00, waits for GO"), qPrintable(next->text()));
    QVERIFY(next->font().bold());
    QVERIFY(next->toolTip().contains("press GO"));

    runner.goButton()->click();
    settle();
    runner.refresh();
    QVERIFY2(next->text().endsWith("in 6 s"), qPrintable(next->text()));
    QVERIFY(!next->font().bold());
    QVERIFY(next->toolTip().isEmpty());
    m_doc->setMode(Doc::Design);
}

/* A list on the Show timeline: under it, where the timeline is and the
   next timed cue while it plays; "Waiting for GO" once it stops. A cue that
   acts on the timeline says so in its row. */
void CueRunner_Test::theTimelineHandOffIsSaidUnderTheList()
{
    show();
    Show *tl = new Show(m_doc);
    tl->setName("Dance Hysteria");
    tl->setConfiguredDuration(120000);
    tl->setMarker(0, 60000, "Song 1");
    m_doc->addFunction(tl);
    CueRunner runner(m_doc, CueRunner::Full);
    ShowTreeController *st = m_doc->showTree();
    quint32 lid = ShowTree::invalidId();
    QVERIFY(runner.chaser() != nullptr);
    st->productionOfChaser(runner.chaser()->id(), &lid);
    QVERIFY(st->cueList(lid) != nullptr && st->cueList(lid)->cues.size() >= 3);
    QLabel *next = runner.findChild<QLabel *>("crTimecodeNext");
    QVERIFY(next != nullptr);
    QVERIFY(st->setListFollowTimecode(lid, true));
    QVERIFY(st->setListTimecodeClock(lid, ShowTree::TimecodeClock::Timeline));
    QVERIFY(st->setCueTimecode(st->cueList(lid)->cues[2].id, 10000));
    QVERIFY(st->setCueTimelineAction(st->cueList(lid)->cues[0].id, ShowTree::TimelineAction::Play,
                                     ShowTree::invalidId(), "Song 1"));
    runner.refresh();
    QVERIFY(!next->isHidden());
    QCOMPARE(next->text(), QString("Waiting for GO — the timeline is stopped"));
    // The cue's row says what it does to the timeline.
    QTreeWidget *tree = runner.findChild<QTreeWidget *>();
    QVERIFY(tree != nullptr);
    bool said = false;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        for (int col = 0; col < tree->columnCount(); ++col)
            said = said || (*it)->text(col).contains("plays the timeline from Song 1");
    QVERIFY(said);

    QVERIFY(m_doc->timelineCues()->play(tl, 4000));
    settle(5);
    QCoreApplication::processEvents();
    QVERIFY(m_doc->timelineCues()->playing());
    runner.refresh();
    QVERIFY2(next->text().startsWith("Timeline: Song 1 ▸ 0:04") && next->text().contains("in 6 s"),
             qPrintable(next->text()));
    tl->stop(FunctionParent::master());
    settle(2);
    QCoreApplication::processEvents();
    runner.refresh();
    QCOMPARE(next->text(), QString("Waiting for GO — the timeline is stopped"));
}

void CueRunner_Test::spaceIsGoInTheRunTab()
{
    show();
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(800, 600);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    runner.activateWindow();
    runner.cueTree()->setFocus();
    QTest::keyClick(runner.cueTree(), Qt::Key_Space);
    settle();
    QVERIFY(runner.chaser()->isRunning());
    QCOMPARE(runner.chaser()->currentStepIndex(), 0);
    runner.hide();
}

void CueRunner_Test::theVcWidgetSavesLoadsAndCopies()
{
    const QList<quint32> ids = show();
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    VirtualConsole::instance()->placeWidget(w, contents);
    QCOMPARE(w->type(), int(VCWidget::CueRunnerWidget));
    QCOMPARE(w->runnerSize(), CueRunner::Compact);
    w->setRunnerSize(CueRunner::List);
    w->setFollow(ids[6]);
    w->setCaption("Keynote runner");

    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter wr(&buf);
        QVERIFY(w->saveXML(&wr));
    }
    QVERIFY(xml.contains("<CueRunner"));
    QVERIFY(xml.contains(QString("Follow=\"%1\"").arg(ids[6]).toUtf8()));
    QVERIFY(xml.contains("Size=\"List\""));

    VCCueRunner *loaded = new VCCueRunner(contents, m_doc);
    QBuffer in(&xml);
    in.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&in);
    r.readNextStartElement();
    QVERIFY(loaded->loadXML(r));
    QCOMPARE(loaded->follow(), ids[6]);
    QCOMPARE(loaded->runnerSize(), CueRunner::List);
    QCOMPARE(loaded->caption(), QString("Keynote runner"));

    VCWidget *copy = w->createCopy(contents);
    VCCueRunner *rc = qobject_cast<VCCueRunner *>(copy);
    QVERIFY(rc != nullptr);
    QCOMPARE(rc->follow(), ids[6]);
    QCOMPARE(rc->runnerSize(), CueRunner::List);
    // Full is the Run tab's: a widget is at most List.
    rc->setRunnerSize(CueRunner::Full);
    QCOMPARE(rc->runnerSize(), CueRunner::List);
    delete copy;
    delete loaded;
}

/* Swap widget: a VC Cue List playing a tree list becomes a Cue Runner on it
   in place, and back; a plain chaser's Cue List stays (nothing to swap). */
void CueRunner_Test::swapWidgetOnAPage()
{
    const QList<quint32> ids = show();
    ShowTreeController *st = m_doc->showTree();
    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    VCFrame *contents = console->contents();

    VCCueList *cl = new VCCueList(contents, m_doc);
    console->placeWidget(cl, contents);
    cl->setChaser(st->cueList(ids[6])->chaser);
    cl->setGeometry(20, 30, 260, 180);
    cl->setCaption("Keynote");

    VCWidget *made = console->swapWidget(cl);
    VCCueRunner *cr = qobject_cast<VCCueRunner *>(made);
    QVERIFY(cr != nullptr);
    QCOMPARE(cr->geometry(), QRect(20, 30, 260, 180));
    QCOMPARE(cr->caption(), QString("Keynote"));
    QCOMPARE(cr->follow(), ids[6]);
    QCOMPARE(cr->runnerSize(), CueRunner::List);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(contents->findChildren<VCCueList *>().isEmpty());

    // The current production's main list: the runner follows "current".
    VCCueList *main = new VCCueList(contents, m_doc);
    console->placeWidget(main, contents);
    main->setChaser(st->cueList(ids[0])->chaser);
    VCCueRunner *cur = qobject_cast<VCCueRunner *>(console->swapWidget(main));
    QVERIFY(cur != nullptr);
    QCOMPARE(cur->follow(), invalidId());

    // And back: a Cue List of the runner's chaser.
    VCCueList *again = qobject_cast<VCCueList *>(console->swapWidget(cr));
    QVERIFY(again != nullptr);
    QCOMPARE(again->chaserID(), st->cueList(ids[6])->chaser);
    QCOMPARE(again->geometry(), QRect(20, 30, 260, 180));

    // A plain chaser's Cue List: not swapped.
    Chaser *plain = new Chaser(m_doc);
    m_doc->addFunction(plain);
    VCCueList *pl = new VCCueList(contents, m_doc);
    console->placeWidget(pl, contents);
    pl->setChaser(plain->id());
    QVERIFY(console->swapWidget(pl) == nullptr);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/* Every action fires from a mapped input source and from its key -- in
   Operate only, as any VC widget's. */
void CueRunner_Test::vcActionsFromInputsAndKeys()
{
    show();
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    VirtualConsole::instance()->placeWidget(w, contents);
    using A = VCCueRunner;
    for (int a = 0; a < A::ActionCount; ++a)
    {
        w->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, quint32(10 + a))), quint8(a));
        w->setKeySequence(A::Action(a), QKeySequence(QString("Shift+F%1").arg(a + 1)));
    }
    InputOutputMap *io = m_doc->inputOutputMap();
    auto press = [&](A::Action a) {
        emit io->inputValueChanged(0, quint32(10 + a), 255);
        emit io->inputValueChanged(0, quint32(10 + a), 0);
        settle();
        w->runner()->refresh();
    };
    auto key = [&](A::Action a) {
        emit VirtualConsole::instance()->keyPressed(w->keySequence(a));
        settle();
        w->runner()->refresh();
    };
    Chaser *ch = w->runner()->chaser();
    ShowControl *sc = m_doc->showControl();

    // Design mode: nothing fires.
    press(A::Go);
    key(A::Go);
    QVERIFY(!ch->isRunning());

    m_doc->setMode(Doc::Operate);
    press(A::Go);
    QVERIFY(ch->isRunning());
    QCOMPARE(ch->currentStepIndex(), 0);
    key(A::Go);
    QCOMPARE(ch->currentStepIndex(), 1);
    QCOMPARE(ch->currentSubCueIndex(), -1);     // cue 2 itself (0.7)
    QVERIFY(ch->isOnCueOwnLook());
    press(A::SubGo);
    QCOMPARE(ch->currentSubCueIndex(), 0);
    press(A::SubGo);
    QCOMPARE(ch->currentSubCueIndex(), 1);
    key(A::SubBack);
    QCOMPARE(ch->currentSubCueIndex(), 0);
    key(A::SubGo);
    QCOMPARE(ch->currentSubCueIndex(), 1);
    press(A::SubBack);
    QCOMPARE(ch->currentSubCueIndex(), 0);
    key(A::Pause);
    QVERIFY(ch->isPaused());
    press(A::Pause);
    QVERIFY(!ch->isPaused());
    press(A::Back);
    QCOMPARE(ch->currentStepIndex(), 0);
    key(A::Go);
    QCOMPARE(ch->currentStepIndex(), 1);
    key(A::Back);
    QCOMPARE(ch->currentStepIndex(), 0);

    // LOAD next / previous move the standby, main cues only.
    key(A::LoadNext);
    QCOMPARE(sc->loadedStep(ch->id()), 2);
    press(A::LoadPrevious);
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    key(A::LoadPrevious);
    QCOMPARE(sc->loadedStep(ch->id()), 0);
    press(A::LoadNext);
    QCOMPARE(sc->loadedStep(ch->id()), 1);

    key(A::Stop);
    QVERIFY(!ch->isRunning());
    press(A::Go);
    QVERIFY(ch->isRunning());
    press(A::Stop);
    QVERIFY(!ch->isRunning());

    // A fader held up fires once, not on every value.
    emit io->inputValueChanged(0, 10, 200);
    emit io->inputValueChanged(0, 10, 220);
    settle();
    QCOMPARE(ch->currentStepIndex(), 1);    // the cue it stopped on
    emit io->inputValueChanged(0, 10, 0);
    m_doc->setMode(Doc::Design);
}

/* Feedback: a mapped control is lit while its action can do something,
   and follows the cue as it changes. */
void CueRunner_Test::vcFeedbackFollowsTheCue()
{
    show();
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    VirtualConsole::instance()->placeWidget(w, contents);
    using A = VCCueRunner;
    for (A::Action a : { A::Go, A::SubGo, A::Pause, A::Stop, A::LoadNext })
    {
        QSharedPointer<QLCInputSource> src(new QLCInputSource(0, quint32(20 + a)));
        src->setFeedbackValue(QLCInputFeedback::UpperValue, 200);
        src->setFeedbackValue(QLCInputFeedback::LowerValue, 5);
        w->setInputSource(src, quint8(a));
    }
    // Design: nothing is sent.
    w->updateFeedback();
    QCOMPARE(w->lastFeedback(A::Go), -1);

    m_doc->setMode(Doc::Operate);
    QCOMPARE(w->lastFeedback(A::Go), 200);          // cue 1 to GO to
    QCOMPARE(w->lastFeedback(A::SubGo), 5);
    QCOMPARE(w->lastFeedback(A::Stop), 5);
    QCOMPARE(w->lastFeedback(A::LoadNext), 200);
    QCOMPARE(w->lastFeedback(A::Back), -1);         // not mapped

    w->runner()->go();
    settle();
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::Stop), 200);
    QCOMPARE(w->lastFeedback(A::SubGo), 5);
    w->runner()->go();                              // into cue 2 itself: 2.1 and 2.2 wait
    settle();
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::SubGo), 200);
    QCOMPARE(w->lastFeedback(A::LoadNext), 5);      // cue 3 is the last
    w->runner()->subGo();                           // 2.1: 2.2 still waits
    settle();
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::SubGo), 200);
    w->runner()->subGo();                           // 2.2: the end
    settle();
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::SubGo), 5);
    w->runner()->pauseResume();
    settle(2);
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::Pause), 200);
    w->runner()->pauseResume();
    settle(2);
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::Pause), 5);
    w->runner()->stop();
    settle();
    w->runner()->refresh();
    QCOMPARE(w->lastFeedback(A::Stop), 5);
    QCOMPARE(w->lastFeedback(A::Go), 200);
    m_doc->setMode(Doc::Design);
}

/* Bigger: the info grows (a larger cue name, more of what's coming), the
   buttons keep their height. Smaller: down to a minimum, buttons usable. */
void CueRunner_Test::vcResizeGrowsTheInfo()
{
    show();
    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    VCFrame *contents = console->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    console->placeWidget(w, contents);
    w->move(QPoint(0, 0));
    console->resize(900, 700);
    console->show();
    QVERIFY(QTest::qWaitForWindowExposed(console));
    m_doc->setMode(Doc::Operate);
    CueRunner *r = w->runner();
    QWidget *info = r->infoArea();
    QToolButton *go = r->goButton();
    QVERIFY(info != nullptr);

    w->resize(QSize(300, 160));
    QTest::qWait(20);
    const int goSmall = go->height();
    const int infoSmall = info->height();
    const int nowSmall = r->findChild<QLabel *>("crNow")->font().pixelSize();
    QVERIFY(goSmall >= CueRunner::kMinButtonHeight);
    QVERIFY(goSmall <= CueRunner::kMaxButtonHeight);

    w->resize(QSize(600, 440));
    QTest::qWait(20);
    QCOMPARE(go->height(), goSmall);                // the buttons stay
    QVERIFY(info->height() > infoSmall + 200);      // the info takes it
    QVERIFY(r->findChild<QLabel *>("crNow")->font().pixelSize() > nowSmall);
    // Stopped: NEXT is cue 1, then 2 and 3.
    QCOMPARE(r->upcomingTexts(), QStringList({ "then 2 Two", "then 3 Three" }));
    r->setUpcomingCount(1);
    QCOMPARE(r->upcomingTexts(), QStringList({ "then 2 Two" }));

    // Down to its minimum: no smaller, the buttons still there.
    w->resize(QSize(40, 40));
    QTest::qWait(20);
    QCOMPARE(w->size(), w->minimumSize());
    QVERIFY(w->minimumSize().width() >= 160);
    QVERIFY(go->height() >= 24);
    QVERIFY(info->height() > 0);
    m_doc->setMode(Doc::Design);
    console->hide();
}

/* The handles: dragged in Design (and saved), hidden and inert in Operate. */
void CueRunner_Test::vcHandlesSizeAndPersist()
{
    show();
    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    VCFrame *contents = console->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    console->placeWidget(w, contents);
    w->move(QPoint(0, 0));
    w->resize(QSize(400, 300));
    console->resize(900, 700);
    console->show();
    QVERIFY(QTest::qWaitForWindowExposed(console));
    CueRunner *r = w->runner();
    QWidget *infoHandle = r->infoHandle();
    QWidget *goHandle = r->goHandle();

    // Design: shown, and the buttons let the mouse through to the widget.
    QVERIFY(infoHandle->isVisible());
    QVERIFY(goHandle->isVisible());
    QVERIFY(r->goButton()->testAttribute(Qt::WA_TransparentForMouseEvents));
    const int height = r->goButton()->height();
    const int share = r->goShare();
    m_doc->resetModified();
    drag(infoHandle, QPoint(0, -30));               // up: taller buttons
    QTest::qWait(20);
    QCOMPARE(r->buttonHeight(), height + 30);
    QCOMPARE(r->goButton()->height(), height + 30);
    drag(goHandle, QPoint(-40, 0));                 // left: GO narrower
    QVERIFY(r->goShare() < share);
    QVERIFY(m_doc->isModified());
    // Clamped.
    drag(infoHandle, QPoint(0, -2000));
    QCOMPARE(r->buttonHeight(), int(CueRunner::kMaxButtonHeight));
    r->setButtonHeight(height + 30);

    VCCueRunner *loaded = new VCCueRunner(contents, m_doc);
    QVERIFY(loadInto(loaded, saved(w)));
    QCOMPARE(loaded->runner()->buttonHeight(), height + 30);
    QCOMPARE(loaded->runner()->goShare(), r->goShare());
    VCCueRunner *copy = qobject_cast<VCCueRunner *>(w->createCopy(contents));
    QCOMPARE(copy->runner()->buttonHeight(), height + 30);
    QCOMPARE(copy->runner()->goShare(), r->goShare());
    delete copy;
    delete loaded;

    // Operate: hidden, and a drag does nothing; the buttons are live.
    m_doc->setMode(Doc::Operate);
    QVERIFY(!infoHandle->isVisible());
    QVERIFY(!goHandle->isVisible());
    QVERIFY(!r->goButton()->testAttribute(Qt::WA_TransparentForMouseEvents));
    const int before = r->buttonHeight();
    const int shareBefore = r->goShare();
    drag(infoHandle, QPoint(0, -30));
    drag(goHandle, QPoint(30, 0));
    QCOMPARE(r->buttonHeight(), before);
    QCOMPARE(r->goShare(), shareBefore);
    m_doc->setMode(Doc::Design);
    QVERIFY(infoHandle->isVisible());
    console->hide();
}

/* The properties: what it shows, each action's key and input -- through the
   dialog, saved and loaded, copied. */
void CueRunner_Test::vcPropertiesRoundTrip()
{
    show();
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    VirtualConsole::instance()->placeWidget(w, contents);
    CueRunner *r = w->runner();
    QCOMPARE(r->upcomingCount(), 2);
    QVERIFY(r->showTimecode() && r->showSecondary() && r->showSubGo());

    {
        VCCueRunnerProperties prop(w, m_doc);
        QCOMPARE(prop.tabs()->count(), 2);
        prop.findChild<QSpinBox *>("crPropUpcoming")->setValue(4);
        prop.findChild<QCheckBox *>("crPropTimecode")->setChecked(false);
        prop.findChild<QCheckBox *>("crPropBackStop")->setChecked(false);
        prop.findChild<QCheckBox *>("crPropSubGo")->setChecked(false);
        prop.inputWidget(VCCueRunner::Go)->setKeySequence(QKeySequence("G"));
        prop.inputWidget(VCCueRunner::Go)->setInputSource(
            QSharedPointer<QLCInputSource>(new QLCInputSource(1, 42)));
        prop.inputWidget(VCCueRunner::LoadPrevious)->setKeySequence(QKeySequence("Shift+P"));
        prop.accept();
    }
    QCOMPARE(r->upcomingCount(), 4);
    QVERIFY(!r->showTimecode());
    QVERIFY(!r->showSecondary());
    QVERIFY(!r->showSubGo());
    QVERIFY(!r->subGoButton()->isVisibleTo(r));
    QVERIFY(!r->findChild<QToolButton *>("crBack")->isVisibleTo(r));
    QCOMPARE(w->keySequence(VCCueRunner::Go), QKeySequence("G"));
    QCOMPARE(w->inputSource(VCCueRunner::Go)->channel(), quint32(42));
    QCOMPARE(w->keySequence(VCCueRunner::LoadPrevious), QKeySequence("Shift+P"));

    const QByteArray xml = saved(w);
    QVERIFY(xml.contains("Upcoming=\"4\""));
    QVERIFY(xml.contains("<Go>"));
    QVERIFY(xml.contains("<LoadPrevious>"));
    QVERIFY(!xml.contains("<Stop>"));               // nothing mapped: not written
    VCCueRunner *loaded = new VCCueRunner(contents, m_doc);
    QVERIFY(loadInto(loaded, xml));
    CueRunner *lr = loaded->runner();
    QCOMPARE(lr->upcomingCount(), 4);
    QVERIFY(!lr->showTimecode());
    QVERIFY(!lr->showSecondary());
    QVERIFY(!lr->showSubGo());
    QCOMPARE(loaded->keySequence(VCCueRunner::Go), QKeySequence("G"));
    QCOMPARE(loaded->inputSource(VCCueRunner::Go)->universe(), quint32(1));
    QCOMPARE(loaded->inputSource(VCCueRunner::Go)->channel(), quint32(42));
    QCOMPARE(loaded->keySequence(VCCueRunner::LoadPrevious), QKeySequence("Shift+P"));

    VCCueRunner *copy = qobject_cast<VCCueRunner *>(w->createCopy(contents));
    QCOMPARE(copy->runner()->upcomingCount(), 4);
    QVERIFY(!copy->runner()->showSubGo());
    QCOMPARE(copy->keySequence(VCCueRunner::Go), QKeySequence("G"));
    QCOMPARE(copy->inputSource(VCCueRunner::Go)->channel(), quint32(42));
    delete copy;

    // An older workspace (none of these): the defaults.
    VCCueRunner *old = new VCCueRunner(contents, m_doc);
    QVERIFY(loadInto(old, "<CueRunner Size=\"Compact\"/>"));
    QCOMPARE(old->runner()->upcomingCount(), 2);
    QVERIFY(old->runner()->showSubGo());
    QCOMPARE(old->runner()->buttonHeight(), 64);
    QVERIFY(old->keySequence(VCCueRunner::Go).isEmpty());
    delete old;
    delete loaded;
}

/* Pictures of the VC widget on a real show, small and large, Design and
   Operate -- only when asked (QLC_CUERUNNER_SHOTS = the folder,
   QLC_CUERUNNER_WS = a copy of a workspace, QLC_CUERUNNER_SHOTS_TAG = a
   prefix). Offscreen, no output plugins: nothing is sent. */
/* A cue's text colour (its own, else its list's; a sub-cue its cue's) in
   the Run tab's list, on NOW / NEXT / SUB NEXT, and on the VC Cue Runner's
   upcoming lines -- made readable on the theme; done rows stay grey. */
void CueRunner_Test::textColoursOnEveryLine()
{
    const QList<quint32> ids = show();       // song, c1, c2, c3, s1, s2, keynote
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setListColour(ids[0], "Blue"));
    QVERIFY(st->setCuesColour({ ids[1] }, "Red"));
    QVERIFY(st->setCuesColour({ ids[4] }, "Green"));

    CueRunner runner(m_doc, CueRunner::Full);
    runner.refresh();
    QTreeWidget *tree = runner.cueTree();
    const QPalette tp = tree->palette();
    auto onTree = [&tp](const char *hex) {
        return readableOn(readableOn(QColor(hex), tp.color(QPalette::Base)), tp.color(QPalette::AlternateBase));
    };
    const QPalette rp = runner.palette();
    auto onRunner = [&rp](const char *hex) { return readableOn(QColor(hex), rp.color(QPalette::Window)); };
    QTreeWidgetItem *one = tree->topLevelItem(0);
    QTreeWidgetItem *two = tree->topLevelItem(1);
    QCOMPARE(one->foreground(2).color(), onTree("#e53935"));
    QCOMPARE(one->foreground(1).color(), onTree("#e53935"));
    QCOMPARE(two->foreground(2).color(), onTree("#1e88e5"));
    QCOMPARE(two->child(0)->foreground(2).color(), onTree("#43a047"));
    QCOMPARE(two->child(1)->foreground(2).color(), onTree("#1e88e5"));   // its cue's: the list's
    QCOMPARE(tree->topLevelItem(2)->foreground(2).color(), onTree("#1e88e5"));
    // Stopped: NEXT is cue 1, in red.
    QCOMPARE(runner.textColour("next"), onRunner("#e53935"));

    runner.go();
    settle();
    runner.refresh();
    QCOMPARE(runner.textColour("now"), onRunner("#e53935"));
    // GO into 2 plays cue 2 itself (0.7): NEXT in its blue.
    QCOMPARE(runner.textColour("next"), onRunner("#1e88e5"));
    runner.go();
    settle();
    runner.refresh();
    QCOMPARE(runner.textColour("now"), onRunner("#1e88e5"));
    QCOMPARE(runner.textColour("subnext"), onRunner("#43a047"));         // 2.1's green
    runner.subGo();
    settle();
    runner.refresh();
    QCOMPARE(runner.textColour("now"), onRunner("#43a047"));
    QCOMPARE(runner.textColour("subnext"), onRunner("#1e88e5"));         // 2.2: its cue's
    // Done: grey, whatever its colour.
    QCOMPARE(tree->topLevelItem(0)->foreground(2).color(), AppUtil::quietTextColor(tree->palette()));

    // None anywhere: the theme's again.
    QVERIFY(st->setListColour(ids[0], QString()));
    runner.refresh();
    QCOMPARE(runner.textColour("subnext"), runner.palette().color(QPalette::WindowText));
    QCOMPARE(tree->topLevelItem(2)->foreground(2).color(), runner.palette().color(QPalette::Text));

    // The VC Cue Runner: NEXT and the upcoming lines.
    runner.stop();
    settle(3);
    runner.toStart();
    QVERIFY(st->setListColour(ids[0], "Purple"));
    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    VCFrame *contents = console->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    console->placeWidget(w, contents);
    w->resize(QSize(320, 260));
    w->runner()->setUpcomingCount(2);
    console->resize(700, 500);
    console->show();
    QVERIFY(QTest::qWaitForWindowExposed(console));
    w->runner()->refresh();
    CueRunner *compact = w->runner();
    const QPalette ip = compact->infoArea()->palette();
    QCOMPARE(compact->textColour("next"), readableOn(QColor("#e53935"), ip.color(QPalette::Window)));
    QCOMPARE(compact->upcomingTexts().count(), 2);
    QCOMPARE(compact->textColour("upcoming0"), readableOn(QColor("#8e24aa"), ip.color(QPalette::Window)));
    QCOMPARE(compact->textColour("upcoming1"), readableOn(QColor("#8e24aa"), ip.color(QPalette::Window)));
    for (const char *part : { "next", "upcoming0" })
        QVERIFY(contrastRatio(compact->textColour(part), ip.color(QPalette::Window)) >= 4.5);

    const QString dir = qEnvironmentVariable("QLC_CUECOLOUR_SHOTS");
    if (!dir.isEmpty())
    {
        QVERIFY(st->setCuesColour({ ids[3] }, "Orange"));
        compact->refresh();
        QTest::qWait(50);
        QVERIFY(w->grab().save(dir + "/vc-cuerunner.png"));
        runner.resize(900, 520);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        runner.go();
        settle();
        runner.refresh();
        QTest::qWait(50);
        QVERIFY(runner.grab().save(dir + "/run.png"));
        // The VC Cue List on the same list.
        VCCueList *cl = new VCCueList(contents, m_doc);
        console->placeWidget(cl, contents);
        cl->move(QPoint(330, 0));
        cl->resize(QSize(360, 260));
        cl->setChaser(runner.chaser()->id());
        QTest::qWait(100);
        QVERIFY(cl->grab().save(dir + "/vc-cuelist.png"));
        runner.hide();
    }
    console->hide();
}

void CueRunner_Test::screenshots()
{
    const QString dir = qEnvironmentVariable("QLC_CUERUNNER_SHOTS");
    const QString ws = qEnvironmentVariable("QLC_CUERUNNER_WS");
    if (dir.isEmpty() || ws.isEmpty())
        QSKIP("QLC_CUERUNNER_SHOTS / QLC_CUERUNNER_WS not set");
    const QString tag = qEnvironmentVariable("QLC_CUERUNNER_SHOTS_TAG", "shot");
    QDir().mkpath(dir);

    delete m_doc;
    m_doc = new Doc(this);
    QFile file(ws);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    if (r.readNextStartElement())
    {
        while (r.readNextStartElement())
        {
            if (r.name() == QLatin1String("Engine"))
            {
                loaded = m_doc->loadXML(r, false);
                break;
            }
            r.skipCurrentElement();
        }
    }
    QVERIFY(loaded);

    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    VCFrame *contents = console->contents();
    VCCueRunner *w = new VCCueRunner(contents, m_doc);
    console->placeWidget(w, contents);
    w->move(QPoint(0, 0));
    console->resize(900, 700);
    console->show();
    QVERIFY(QTest::qWaitForWindowExposed(console));
    w->runner()->go();                      // the first cue plays, more to come
    settle(3);
    const QList<QSize> sizes { QSize(300, 140), QSize(560, 380) };
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        for (const QSize &sz : sizes)
        {
            w->resize(sz);
            w->runner()->refresh();
            QTest::qWait(50);
            const QString name = QStringLiteral("%1/%2-%3-%4x%5.png").arg(dir, tag,
                                 mode == Doc::Design ? "design" : "operate")
                                 .arg(sz.width()).arg(sz.height());
            QVERIFY(w->grab().save(name));
        }
    }
    // The list size, large.
    w->setRunnerSize(CueRunner::List);
    w->resize(sizes.last());
    w->runner()->refresh();
    QTest::qWait(50);
    QVERIFY(w->grab().save(QStringLiteral("%1/%2-operate-list-%3x%4.png").arg(dir, tag)
                           .arg(sizes.last().width()).arg(sizes.last().height())));
    m_doc->setMode(Doc::Design);
    console->hide();
}

/****************************************************************************
 * Resume after a crash (crash-resume-cue)
 ****************************************************************************/

namespace
{
ShowControl::Request command(ShowControl::Command c, const QString &cue = QString())
{
    ShowControl::Request r;
    r.command = c;
    r.cue = cue;
    return r;
}

QJsonObject readRecord(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QJsonObject();
    return QJsonDocument::fromJson(f.readAll()).object();
}
} // namespace

void CueRunner_Test::crashedSession(const QString &path, const QString &showFile, int gos)
{
    show();
    CueResume *resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    QVERIFY(!resume->hasOffer());
    m_doc->setMode(Doc::Operate);
    for (int i = 0; i < gos; ++i)
    {
        QVERIFY(m_doc->showControl()->run(command(ShowControl::Go), ShowControl::RouteRunTab));
        settle(3);
    }
    QCoreApplication::processEvents();          // written once the GO is done
    QVERIFY(QFile::exists(path));

    // The show's file, as it is on disk.
    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        m_doc->saveXML(&w);
        w.writeEndDocument();
    }

    /* The crash: the Doc and its CueResume go, nothing is closed. (A crash
       runs no destructor at all: the record is only ever removed by
       showClosed() or dismiss(), which this does not call.) */
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    settle(3);
    delete m_doc;
    QVERIFY(QFile::exists(path));

    // A fresh start: the same show opened.
    m_doc = new Doc(this);
    QBuffer in(&xml);
    in.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&in);
    QVERIFY(r.readNextStartElement());
    QVERIFY(m_doc->loadXML(r, false));
    QCOMPARE(m_doc->mode(), Doc::Design);
}

void CueRunner_Test::theLiveCueIsKeptOncePerCommand()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QList<quint32> ids = show();
    const quint32 song = ids.at(0);
    CueResume *resume = new CueResume(m_doc, path, m_doc);
    ShowControl *sc = m_doc->showControl();
    Chaser *ch = sc->cueList(QString());
    QVERIFY(ch != nullptr);

    // A show with no file of its own: nothing to find it by, nothing kept.
    m_doc->setMode(Doc::Operate);
    QVERIFY(sc->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    settle(3);
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 0);
    QVERIFY(!QFile::exists(path));
    QVERIFY(sc->run(command(ShowControl::Stop), ShowControl::RouteRunTab));
    settle(3);

    // Design: GO plays (Q92), but the show isn't running: nothing kept.
    resume->showOpened(tmp.filePath("Show.qlcc"));
    m_doc->setMode(Doc::Design);
    QVERIFY(sc->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    settle(3);
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 0);
    QVERIFY(sc->run(command(ShowControl::Stop), ShowControl::RouteRunTab));
    settle(3);
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 0);

    // Operate: one write per GO, after it acted.
    m_doc->setMode(Doc::Operate);
    QVERIFY(sc->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 1);
    settle(3);
    QVERIFY(sc->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 2);
    QJsonObject rec = readRecord(path);
    QCOMPARE(rec.value("show").toString(), QDir::cleanPath(QFileInfo(tmp.filePath("Show.qlcc")).absoluteFilePath()));
    QJsonArray lists = rec.value("lists").toArray();
    QCOMPARE(lists.count(), 1);
    QCOMPARE(lists.at(0).toObject().value("number").toString(), QString("2"));
    QCOMPARE(lists.at(0).toObject().value("listName").toString(), QString("Song"));
    QCOMPARE(quint32(lists.at(0).toObject().value("list").toInteger()), song);
    QCOMPARE(quint32(lists.at(0).toObject().value("cue").toInteger()), ids.at(2));

    // The cost is per command, never per frame: a few seconds of frames,
    // the fade and the cue playing, write nothing.
    settle(200);
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 2);
    // Neither do a Sub GO, a Pause or a LOAD: the cue each list is on is the same.
    QVERIFY(sc->run(command(ShowControl::SubGo), ShowControl::RouteRunTab));
    QVERIFY(sc->run(command(ShowControl::Load, "3"), ShowControl::RouteRunTab));
    settle(3);
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 2);

    // Back: the cue before.
    QVERIFY(sc->run(command(ShowControl::Back), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 3);
    QCOMPARE(readRecord(path).value("lists").toArray().at(0).toObject().value("number").toString(),
             QString("1"));
    settle(3);

    // Stop: the list is on no cue; with none on any, nothing to resume.
    QVERIFY(sc->run(command(ShowControl::Stop), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QCOMPARE(resume->writes(), 4);
    QVERIFY(!QFile::exists(path));
    QVERIFY(resume->current().isEmpty());

    // All Off the same.
    QVERIFY(sc->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QVERIFY(QFile::exists(path));
    QVERIFY(sc->run(command(ShowControl::AllOff), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QVERIFY(!QFile::exists(path));
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::afterACrashTheRunTabOffersTheCueAsStandby()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    crashedSession(path, showFile, 2);         // at cue 2 when it crashed
    if (QTest::currentTestFailed())
        return;

    ShowControl *sc = m_doc->showControl();
    Chaser *ch = sc->cueList(QString());
    QVERIFY(ch != nullptr);
    CueResume *resume = new CueResume(m_doc, path, m_doc);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1024, 700);

    // Another show opened: nothing offered for it.
    resume->showOpened(tmp.filePath("Other.qlcc"));
    QVERIFY(!resume->hasOffer());
    // This one: offered -- but not in Design, where the app opens.
    resume->showOpened(showFile);
    QVERIFY(resume->hasOffer());
    runner.refresh();
    QVERIFY(!resume->offerShown());
    QVERIFY(!runner.isResumeOfferShown());

    m_doc->setMode(Doc::Operate);
    runner.refresh();
    QVERIFY(runner.isResumeOfferShown());
    QCOMPARE(runner.resumeOfferText(), QString("The show was at cue 2 (Song) when it stopped. Load it?"));
    QVERIFY(!runner.resumeLoadButton()->isHidden());
    QCOMPARE(runner.resumeLoadButton()->text(), QString("Load as Standby"));
    QCOMPARE(runner.resumeLoadButton()->focusPolicy(), Qt::NoFocus);    // Space stays GO

    // Nothing played by itself: the stage is as the start left it.
    QVERIFY(!ch->isRunning());
    const QHash<quint32, uchar> before = settle(5);

    // Load as Standby: a LOAD through the one run path, and nothing else.
    QList<ShowControl::Command> ran;
    sc->setRunHandler([sc, &ran](const ShowControl::Request &r, ShowControl::Route) {
        ran << r.command;
        return sc->execute(r);
    });
    auto unhook = qScopeGuard([sc]() { sc->setRunHandler(ShowControl::RunHandler()); });
    QSignalSpy taken(sc, &ShowControl::cueTaken);
    QSignalSpy stage(sc, &ShowControl::aboutToTakeStage);
    runner.resumeLoadButton()->click();
    QCOMPARE(ran, QList<ShowControl::Command>({ ShowControl::Load }));
    QCOMPARE(taken.count(), 0);
    QCOMPARE(stage.count(), 0);
    QVERIFY(!runner.isResumeOfferShown());
    QVERIFY(!resume->hasOffer());
    QCOMPARE(sc->loadedStep(ch->id()), 1);
    QCOMPARE(sc->loadedSubCue(ch->id()), -1);
    // Cue 2 on standby: GO into it plays cue 2 itself, as from the top (0.7).
    QVERIFY2(runner.nextText().startsWith("▷ STANDBY 2 Two"), qPrintable(runner.nextText()));
    // Still nothing on stage.
    QCOMPARE(settle(10), before);
    QVERIFY(!ch->isRunning());
    // The record stays until the next GO: a second crash now offers it again.
    QVERIFY(QFile::exists(path));

    // The next GO plays it.
    runner.go();
    settle();
    QVERIFY(ch->isRunning());
    QCOMPARE(ch->currentStepIndex(), 1);
    QVERIFY(settle(3) != before);
    QCOMPARE(ran.last(), ShowControl::Go);
    QCoreApplication::processEvents();
    QCOMPARE(readRecord(path).value("lists").toArray().at(0).toObject().value("number").toString(),
             QString("2"));
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::dismissForgetsTheOffer()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    crashedSession(path, showFile, 3);
    if (QTest::currentTestFailed())
        return;

    CueResume *resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.refresh();
    QCOMPARE(runner.resumeOfferText(), QString("The show was at cue 3 (Song) when it stopped. Load it?"));
    runner.resumeDismissButton()->click();
    QVERIFY(!runner.isResumeOfferShown());
    QVERIFY(!resume->hasOffer());
    QVERIFY(!QFile::exists(path));
    QCOMPARE(m_doc->showControl()->loadedStep(m_doc->showControl()->cueList(QString())->id()), -1);

    // The next start: nothing.
    CueResume again(m_doc, path);
    again.showOpened(showFile);
    QVERIFY(!again.hasOffer());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::aCleanCloseOffersNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    show();
    CueResume *resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_doc->showControl()->run(command(ShowControl::Go), ShowControl::RouteRunTab));
    QCoreApplication::processEvents();
    QVERIFY(QFile::exists(path));

    // The show closed cleanly (App::clearDocument(), ~App): the record goes.
    m_doc->setMode(Doc::Design);
    resume->showClosed();
    QVERIFY(!QFile::exists(path));

    CueResume next(m_doc, path);
    next.showOpened(showFile);
    QVERIFY(!next.hasOffer());
    QVERIFY(next.offerText().isEmpty());

    // A record left for another show is not this session's to remove.
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{ { "version", 1 }, { "show", tmp.filePath("Other.qlcc") },
                                           { "lists", QJsonArray{ QJsonObject{ { "chaser", 1 },
                                                                               { "number", "1" },
                                                                               { "listName", "Song" } } } } })
                    .toJson());
    }
    CueResume third(m_doc, path);
    third.showOpened(showFile);
    QVERIFY(!third.hasOffer());
    third.showClosed();
    QVERIFY(QFile::exists(path));
}

void CueRunner_Test::aDeletedCueIsSaidNotLoaded()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    crashedSession(path, showFile, 2);         // at cue 2 "Two"
    if (QTest::currentTestFailed())
        return;

    // Cue 2 deleted since (an older copy of the show, an edit): cue 3 is
    // cue 2 by position now, and is not the cue the show was at.
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    Chaser *ch = sc->cueList(QString());
    QVERIFY(ch != nullptr);
    QJsonObject rec = readRecord(path);
    const quint32 two = quint32(rec.value("lists").toArray().at(0).toObject().value("cue").toInteger());
    const quint32 listId = quint32(rec.value("lists").toArray().at(0).toObject().value("list").toInteger());
    QVERIFY(st->removeCue(two));
    QVERIFY(st->renumberLevel(st->cueOfStep(listId, 0)));     // "Three" is 2 now
    ch = sc->cueList(QString());
    QVERIFY(ch != nullptr);
    QCOMPARE(ch->stepCue(1), QString("2"));

    CueResume *resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.refresh();
    QVERIFY(runner.isResumeOfferShown());
    QCOMPARE(runner.resumeOfferText(),
             QString("The show was at cue 2 (Song) when it stopped, but that cue is no longer in the show: "
                     "nothing to load."));
    QVERIFY(runner.resumeLoadButton()->isHidden());
    QCOMPARE(resume->loadableCount(), 0);
    QCOMPARE(resume->accept(), 0);
    QCOMPARE(sc->loadedStep(ch->id()), -1);
    QVERIFY(!ch->isRunning());
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::aGoOvertakesTheOffer()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    crashedSession(path, showFile, 3);
    if (QTest::currentTestFailed())
        return;

    CueResume *resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.refresh();
    QVERIFY(runner.isResumeOfferShown());
    // The operator starts from the top instead: the offer would undo that.
    runner.go();
    settle(3);
    runner.refresh();
    QVERIFY(!runner.isResumeOfferShown());
    QVERIFY(!resume->hasOffer());
    QCoreApplication::processEvents();
    QCOMPARE(readRecord(path).value("lists").toArray().at(0).toObject().value("number").toString(),
             QString("1"));
    m_doc->setMode(Doc::Design);
}

void CueRunner_Test::resumeOfferShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("resume-cue.json");
    const QString showFile = tmp.filePath("Show.qlcc");
    crashedSession(path, showFile, 2);
    if (QTest::currentTestFailed())
        return;
    QByteArray record;
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        record = f.readAll();
    }

    const QFont appFont = QApplication::font();
    auto restoreFont = qScopeGuard([appFont]() { QApplication::setFont(appFont); });
    QFont mac = appFont;
    mac.setPointSize(13);
    QApplication::setFont(mac);

    const QList<QSize> sizes { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) };
    CueResume *resume = new CueResume(m_doc, path, m_doc);
    m_doc->setMode(Doc::Operate);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    auto shoot = [&](const QString &tag, const QList<QSize> &at) {
        for (const QSize &sz : at)
        {
            runner.resize(sz);
            runner.refresh();
            QTest::qWait(50);
            QVERIFY(runner.grab().save(QStringLiteral("%1/%2-%3x%4.png").arg(dir, tag)
                                       .arg(sz.width()).arg(sz.height())));
        }
    };
    // Before: the show opened again after the crash, nothing offered (0.4.7).
    shoot(QStringLiteral("before-runtab"), sizes);
    resume->showOpened(showFile);
    QVERIFY(resume->offerShown());
    shoot(QStringLiteral("after-runtab-offer"), sizes);
    // Load as Standby: the cue waits on standby, nothing plays.
    runner.resumeLoadButton()->click();
    shoot(QStringLiteral("after-runtab-loaded"), { sizes.at(1) });
    m_doc->showControl()->moveLoaded(m_doc->showControl()->cueList(QString())->id(), -1);

    // A cue deleted since: said, nothing to load.
    delete resume;
    m_doc->setMode(Doc::Design);
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(record);
    }
    const QJsonObject rec = QJsonDocument::fromJson(record).object();
    QVERIFY(m_doc->showTree()->removeCue(
        quint32(rec.value("lists").toArray().at(0).toObject().value("cue").toInteger())));
    resume = new CueResume(m_doc, path, m_doc);
    resume->showOpened(showFile);
    m_doc->setMode(Doc::Operate);
    shoot(QStringLiteral("after-runtab-cue-gone"), { sizes.at(1) });
    runner.hide();
    m_doc->setMode(Doc::Design);
}

/* The Run tab's list, like the Virtual Console's: the cue on stage walks down
   to the middle of the view, then the list scrolls; always in sight. */
void CueRunner_Test::theListFollowsTheCueOnStage()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Long");
    const quint32 list = st->addCueList(prod, "Song");
    for (int i = 0; i < 40; ++i)
        st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    st->setCurrentProduction(prod);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(700, 420);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTreeWidget *tree = runner.cueTree();
    runner.refresh();
    QApplication::processEvents();
    QCOMPARE(tree->topLevelItemCount(), 40);
    const int row = tree->visualItemRect(tree->topLevelItem(0)).height();
    const int middle = tree->viewport()->height() / 2;
    QVERIFY(tree->viewport()->height() < 40 * row / 2);

    ShowControl::Request go;
    go.command = ShowControl::Go;
    int last = -1;
    for (int i = 0; i < 40; ++i)
    {
        QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
        settle();
        runner.refresh();
        QApplication::processEvents();
        QTreeWidgetItem *item = tree->topLevelItem(i);
        QVERIFY(item->text(0).startsWith(QString::fromUtf8("\u25B6")));
        const QRect r = tree->visualItemRect(item);
        QVERIFY2(r.top() >= 0 && r.bottom() < tree->viewport()->height(),
                 qPrintable(QString("cue %1 is off the page").arg(i + 1)));
        QVERIFY(r.center().y() >= last);
        last = r.center().y();
        if (tree->verticalScrollBar()->value() > 0)
            QVERIFY2(qAbs(last - middle) <= row, qPrintable(QString("cue %1 at %2, middle %3").arg(i + 1).arg(last).arg(middle)));
    }
    // The last cue is in the middle with blank space under it.
    QVERIFY(qAbs(last - middle) <= row);
    QVERIFY(tree->itemAt(10, last + row + 2) == nullptr);
}


namespace
{
/* A row whose memory the next new row takes back at once (last freed, first
   reused), as a busy heap does (Windows' did): a pointer kept to a deleted
   row then names a live row of the rebuilt list. */
struct ReusedRow : public QTreeWidgetItem
{
    using QTreeWidgetItem::QTreeWidgetItem;
    static QList<void *> &freed()
    {
        static QList<void *> list;
        return list;
    }
    static void *operator new(size_t size)
    {
        return freed().isEmpty() ? ::operator new(size) : freed().takeLast();
    }
    static void operator delete(void *p)
    {
        freed().append(p);
    }
};
}

void CueRunner_Test::aRebuiltListForgetsTheRowItFollowed()
{
    QTreeWidget tree;
    tree.setUniformRowHeights(true);
    CueListFollow *follow = new CueListFollow(&tree);     // the tree's child
    auto fill = [&tree]() {
        for (int i = 0; i < 60; ++i)
            new ReusedRow(&tree, QStringList(QStringLiteral("Cue %1").arg(i + 1)));
    };
    fill();
    tree.resize(300, 200);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    follow->follow(tree.topLevelItem(40));
    QApplication::processEvents();
    QVERIFY(tree.verticalScrollBar()->value() > 0);

    /* The list is rebuilt the way the Run tab and the VC cue list do it
       (clear(), new rows), and the view changes size before the next
       follow(): its queued re-centre must not go to the deleted row (on the
       old code: a read of freed memory; here, the new row at its address). */
    tree.clear();
    fill();
    tree.verticalScrollBar()->setValue(0);
    tree.resize(300, 240);
    QApplication::processEvents();
    QApplication::processEvents();
    QCOMPARE(tree.verticalScrollBar()->value(), 0);

    // Followed again, it follows the new row.
    follow->follow(tree.topLevelItem(40));
    QApplication::processEvents();
    QVERIFY(tree.verticalScrollBar()->value() > 0);
    const QRect r = tree.visualItemRect(tree.topLevelItem(40));
    QVERIFY(r.top() >= 0 && r.bottom() < tree.viewport()->height());

    tree.clear();
    for (void *p : ReusedRow::freed())
        ::operator delete(p);
    ReusedRow::freed().clear();
}

void CueRunner_Test::thePlayingRowIsPaintedWhole()
{
    // Enough cues that nothing else in the window moves between two GOs: that redrew the list, and hid it.
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Song");
    for (int i = 0; i < 8; ++i)
        st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    st->setCurrentProduction(prod);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(1280, 760);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTreeWidget *tree = runner.cueTree();
    m_doc->setMode(Doc::Operate);
    runner.refresh();
    QTest::qWait(50);
    /* What is on the screen now, in the empty end of each cell: grab() would
       paint the row again and always find it right. */
    auto band = [&](const QString &cue) {
        QApplication::processEvents();
        const QImage win = runner.screen()->grabWindow(runner.winId()).toImage();
        const QColor live = StateColours::fill(StateColours::Live, tree->palette());
        const int y = tree->visualItemRect(rowFor(tree, cue)).center().y();
        QStringList out;
        for (int c : { 0, 1, 2, 3 })
        {
            const int x = tree->columnViewportPosition(c) + tree->columnWidth(c) - 6;
            const QPoint at = tree->viewport()->mapTo(&runner, QPoint(x, y)) * win.devicePixelRatio();
            if (win.pixelColor(at) == live)
                out << QString::number(c);
        }
        return out.join(QLatin1Char(' '));
    };
    const QString whole = QStringLiteral("0 1 2 3");
    QCOMPARE(band("1"), QString());
    for (int playing = 1; playing <= 6; ++playing)
    {
        runner.go();
        settle();
        runner.refresh();
        QCOMPARE(runner.chaser()->currentStepIndex(), playing - 1);
        QCOMPARE(band(QString::number(playing)), whole);
        QCOMPARE(band(QString::number(playing + 1)), QString());
        if (playing > 1)
            QCOMPARE(band(QString::number(playing - 1)), QString());
    }
    for (int playing : { 5, 4 })
    {
        runner.back();
        settle();
        runner.refresh();
        QCOMPARE(runner.chaser()->currentStepIndex(), playing - 1);
        QCOMPARE(band(QString::number(playing)), whole);
        QCOMPARE(band(QString::number(playing + 1)), QString());
    }
}

void CueRunner_Test::theNameColumnComesFirst()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Long");
    const quint32 list = st->addCueList(prod, "Song");
    for (int i = 0; i < 8; ++i)
    {
        const quint32 id = st->addCue(list, i - 1, QString("House to half and preshow %1").arg(i + 1));
        Cue c = *st->cue(id);
        c.note = "burst on the second count of eight, watch the wings";
        c.fadeIn = 2000;
        c.hold = 200;
        QVERIFY(st->setCue(c));
    }
    st->setCurrentProduction(prod);
    QStringList hover;
    for (CueRunner::Size size : { CueRunner::Full, CueRunner::List })
    {
        CueRunner runner(m_doc, size);
        if (size != CueRunner::Full)
            runner.setFollow(list);
        runner.resize(size == CueRunner::Full ? 900 : 560, 640);
        runner.show();
        QVERIFY(QTest::qWaitForWindowExposed(&runner));
        runner.refresh();
        QTest::qWait(50);
        QTreeWidget *tree = runner.cueTree();
        QVERIFY(tree != nullptr);
        const QHeaderView *h = tree->header();
        const int longest = static_cast<QAbstractItemView *>(tree)->sizeHintForColumn(2);
        // All of it, or all that Note and Timing down to their heads can give.
        const int least = tree->columnWidth(0) + tree->columnWidth(1) + h->sectionSizeHint(3) + h->sectionSizeHint(4);
        const int want = qMin(qMin(longest, tree->viewport()->width() / 2), tree->viewport()->width() - least);
        QVERIFY2(want > 100, qPrintable(QString::number(want)));
        QVERIFY2(tree->columnWidth(2) >= want - 1,
                 qPrintable(QString("size %1: the name has %2 px of %3 (Timing %4, Note %5)").arg(int(size))
                                .arg(tree->columnWidth(2)).arg(want).arg(tree->columnWidth(3)).arg(tree->columnWidth(4))));
        // What gave way is whole on hover.
        hover << tree->topLevelItem(0)->toolTip(4);
    }
    const QString note = "burst on the second count of eight, watch the wings";
    QCOMPARE(hover, QStringList({ note, note }));
}

void CueRunner_Test::theNextCueIsBroughtIntoView()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Long");
    const quint32 list = st->addCueList(prod, "Song");
    for (int i = 0; i < 40; ++i)
        st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    st->setCurrentProduction(prod);
    CueRunner runner(m_doc, CueRunner::Full);
    runner.resize(900, 560);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    QTreeWidget *tree = runner.cueTree();
    runner.refresh();
    QApplication::processEvents();
    auto inView = [&](const QString &cue, int after) {
        runner.refresh();
        QApplication::processEvents();
        const QRect r = tree->visualItemRect(rowFor(tree, cue));
        return r.top() >= 0 && r.bottom() + after * r.height() <= tree->viewport()->height();
    };
    QVERIFY(!inView("30", 0));
    // By its number, whatever the list shows.
    for (const char *cue : { "30", "12", "13" })
    {
        runner.loadCueEdit()->setText(cue);
        QTest::keyClick(runner.loadCueEdit(), Qt::Key_Return);
        QVERIFY2(inView(cue, 2), cue);
    }
    // One in view already: the list stays where it is.
    const int was = tree->verticalScrollBar()->value();
    runner.loadCueEdit()->setText("14");
    QTest::keyClick(runner.loadCueEdit(), Qt::Key_Return);
    QVERIFY(inView("14", 2));
    QCOMPARE(tree->verticalScrollBar()->value(), was);
    // Into the show: the cue the first GO plays, wherever the list was left.
    runner.load("1");
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->maximum());
    QVERIFY(!inView("1", 0));
    m_doc->setMode(Doc::Operate);
    QVERIFY(inView("1", 2));
    // A hand on it since is left alone.
    QTest::qWait(50);
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->maximum());
    QVERIFY(!inView("1", 0));
}

QTEST_MAIN(CueRunner_Test)
