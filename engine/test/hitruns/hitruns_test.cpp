/*
  Q Light Controller Plus - Unit test
  hitruns_test.cpp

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

#include "../common/stdprelude.h"       // every std header, before the define

#include <QtTest>
#include <QFile>

#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#undef private
#undef protected

#include "controlmap.h"
#include "doc.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "function.h"
#include "hitruns_test.h"
#include "inputoutputmap.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"
#include "scene.h"
#include "showcontrol.h"
#include "showtreecontroller.h"

namespace
{
const quint32 kKey = 215;               // DROP, on his desk
const int kCueWhite = 120;              // the cue's own look on the bars
const int kRunMs = 400;                 // one breath

const QString resources() { return QStringLiteral(QLC_TEST_RESOURCE_ROOT); }
}

void HitRuns_Test::initTestCase()
{
    EffectScriptCache::setSystemDirectoriesOverride(resources() + "effectscripts", resources() + "rgbscripts");
}

void HitRuns_Test::init()
{
    m_doc = new Doc(this);
    QLCFixtureDef *def = new QLCFixtureDef();
    QCOMPARE(def->loadXML(resources() + "fixtures/Oppsk/Oppsk-Wall-Washer-Light-Bar.qxf"), QFile::NoError);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));
    // RGBW with no dimmer, as the bars on his steps: the effect works on the colour.
    QLCFixtureMode *mode = nullptr;
    for (QLCFixtureMode *m : def->modes())
        if (m->masterIntensityChannel() == QLCChannel::invalid()
            && (mode == nullptr || m->channels().size() < mode->channels().size()))
            mode = m;
    QVERIFY(mode != nullptr);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Steps");
    m_doc->addFixtureGroup(g);
    m_group = g->id();
    int address = 0;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QStringLiteral("Bar %1").arg(i + 1));
        f->setFixtureDefinition(def, mode);
        f->setUniverse(0);
        f->setAddress(quint32(address));
        address += int(f->channels());
        QVERIFY(m_doc->addFixture(f));
        g->assignFixture(f->id());
    }

    const auto colour = [this](const char *name, const QColor &rgb, const QColor &wauv) {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(name);
        p->setValue(QLCPalette::colorToString(rgb, wauv));
        m_doc->addPalette(p);
        return p;
    };
    QLCPalette *white = colour("White", QColor(kCueWhite, kCueWhite, kCueWhite), QColor(kCueWhite, 0, 0));
    m_red = colour("Red", QColor(255, 0, 0), QColor(0, 0, 0));
    m_blue = colour("Blue", QColor(0, 0, 255), QColor(0, 0, 0));
    m_breathe = new QLCPalette(QLCPalette::Effect, m_doc);
    m_breathe->setName("Breathe");
    m_breathe->setScriptPath(resources() + "effectscripts/dimmer-phaser.js");
    m_doc->addPalette(m_breathe);
    m_breathe->setEffectParamValue("waveform", 0);
    m_breathe->setEffectParamValue("rate", 1000.0 / kRunMs);
    m_breathe->setEffectParamValue("minDim", 0.05);
    m_breathe->setEffectParamValue("maxDim", 1.0);
    m_breathe->setEffectParamValue("spread", 0);
    m_breathe->setEffectParamValue("__runs", 1);            // Once
    m_breathe->setEffectParamValue("__atEnd", 1);           // Release

    ShowTreeController *st = m_doc->showTree();
    m_list = st->addCueList(st->addProduction("Show"), "Main");
    m_cue = st->addCue(m_list, -1, "Bars white");
    ShowTree::Target t;
    t.groups << m_group;
    st->setLayerLook(m_cue, st->addLayer(m_cue, t), st->lookForPalette(white->id()));
    m_hit = addHit("Hit", m_red->id(), m_breathe->id());

    m_doc->inputOutputMap()->setBlackout(false);
    m_stop = false;
    // Off the main thread, as in the app: the effect runner deadlocks else.
    m_timer = std::make_unique<std::thread>([this]() {
        const Fixture *f = m_doc->fixtures().first();
        int red = -1, white = -1;
        for (quint32 c = 0; c < f->channels(); ++c)
        {
            const QLCChannel *ch = f->channel(c);
            if (ch != nullptr && ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::Red && red < 0)
                red = int(f->address() + c);
            if (ch != nullptr && ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::White && white < 0)
                white = int(f->address() + c);
        }
        while (!m_stop)
        {
            m_doc->masterTimer()->timerTick();
            const QList<Universe *> unis = m_doc->inputOutputMap()->claimUniverses();
            for (Universe *u : unis)
                u->processFaders();
            const QByteArray out = unis.at(0)->preGMValues();
            m_doc->inputOutputMap()->releaseUniverses(false);
            {
                QMutexLocker locker(&m_framesMutex);
                m_frames << Level{ int(uchar(out.at(red))), int(uchar(out.at(white))) };
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    });
}

void HitRuns_Test::cleanup()
{
    if (m_timer)
    {
        m_doc->masterTimer()->stopAllFunctions();
        QTest::qWait(100);
        m_stop = true;
        m_timer->join();
        m_timer.reset();
    }
    m_doc->setMode(Doc::Design);
    delete m_doc;
    m_doc = nullptr;
    m_frames.clear();
}

quint32 HitRuns_Test::addHit(const QString &name, quint32 colour, quint32 effect)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, m_cue, name);
    ShowTree::Target t;
    t.groups << m_group;
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(colour));
    if (effect != Function::invalidId())
        st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(effect));
    return hit;
}

QList<HitRuns_Test::Level> HitRuns_Test::frames()
{
    QMutexLocker locker(&m_framesMutex);
    return std::exchange(m_frames, QList<Level>());
}

void HitRuns_Test::redOver(int ms, int *low, int *high)
{
    frames();
    QTest::qWait(ms);
    *low = 255;
    *high = 0;
    const QList<Level> all = frames();
    for (const Level &l : all)
    {
        *low = qMin(*low, l.red);
        *high = qMax(*high, l.red);
    }
}

void HitRuns_Test::press() { m_doc->controlMap()->handleInput(0, kKey, 127); }
void HitRuns_Test::letGo() { m_doc->controlMap()->handleInput(0, kKey, 0); }

void HitRuns_Test::showCue(bool operate)
{
    ShowTreeController *st = m_doc->showTree();
    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        ShowControl::Request go;
        go.command = ShowControl::Go;
        go.chaser = st->cueList(m_list)->chaser;
        QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
        QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(m_list), m_cue, 3000);
    }
    else
    {
        st->pickCue(m_cue);
        m_doc->controlMap()->setSelectedTargets({ ControlMap::cue(m_cue) });
    }
    // Until the cue's white is on them.
    Level now{ -1, -1 };
    for (int i = 0; i < 50 && now.white != kCueWhite; ++i)
    {
        QTest::qWait(60);
        const QList<Level> f = frames();
        if (!f.isEmpty())
            now = f.last();
    }
    QCOMPARE(now.white, kCueWhite);
}

void HitRuns_Test::aRunsOnceHitPlaysAtEveryPress_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<int>("mode");
    QTest::addColumn<bool>("wins");
    const QList<QPair<const char *, int> > modes = { { "Start only", ControlMap::StartOnly },
                                                     { "Momentary", ControlMap::Momentary },
                                                     { "Toggle", ControlMap::Toggle } };
    // Every mode in Design; in Operate, where the key does the same, one.
    for (const auto &m : modes)
        for (bool wins : { false, true })
            QTest::addRow("Design, %s%s", m.first, wins ? ", Override" : "") << false << m.second << wins;
    for (bool wins : { false, true })
        QTest::addRow("Operate, Start only%s", wins ? ", Override" : "") << true << int(ControlMap::StartOnly) << wins;
}

/* His DROP (2026-12-23): Start only, on a red Breathe set to run Once and
   Release, over a cue with the bars white. In Design it played once; its
   button stayed lit and no press played it again. With Override ticked it
   was solid red: the hit's colour covered its own Breathe. */
void HitRuns_Test::aRunsOnceHitPlaysAtEveryPress()
{
    QFETCH(bool, operate);
    QFETCH(int, mode);
    QFETCH(bool, wins);
    ShowTreeController *st = m_doc->showTree();
    if (wins)
        st->setHitsOverride({ m_hit }, true);
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(m_hit), ControlMap::Mode(mode) });
    showCue(operate);
    const Function *hit = m_doc->function(st->lookFunction(m_hit));
    QVERIFY(hit != nullptr);

    int stalls = 0;
    for (int time = 1; time <= 2; ++time)
    {
        const QByteArray which = "press " + QByteArray::number(time);
        frames();
        press();
        if (mode != ControlMap::Momentary)
            letGo();
        QTRY_VERIFY2_WITH_TIMEOUT(hit->isRunning(), which.constData(), 1000);
        // Its run over, it lets go by itself: the button and the key are free.
        QTRY_VERIFY2_WITH_TIMEOUT(!hit->isRunning(), which.constData(), kRunMs * 5);
        QTest::qWait(150);
        letGo();

        // One pulse: up from the floor to the top and down again, all red...
        const QList<Level> f = frames();
        int first = -1, top = -1, last = -1, seen = 0;
        for (int i = 0; i < f.size(); ++i)
        {
            if (f.at(i).white >= 60)
                continue;                                   // the cue, not the hit
            ++seen;
            if (first < 0)
                first = i;
            if (top < 0 || f.at(i).red > f.at(top).red)
                top = i;
            last = i;
        }
        /* The run is on the wall clock. A machine that stood still through
           half of it did not see the pulse: press again, three times at most. */
        if (seen < kRunMs / 20 / 2 && stalls < 3)
        {
            ++stalls;
            --time;
            continue;
        }
        QVERIFY2(top >= 0, which.constData());
        const QByteArray levels = which + ": from " + QByteArray::number(f.at(first).red) + " to "
                                  + QByteArray::number(f.at(top).red) + ", ends at " + QByteArray::number(f.at(last).red);
        QVERIFY2(f.at(top).red > 200, levels.constData());
        QVERIFY2(f.at(first).red < 100, levels.constData());
        // ...with no flash of solid red as it ends.
        QVERIFY2(f.at(last).red < 100, levels.constData());
        // And the cue is back.
        QCOMPARE(f.last().white, kCueWhite);
        QCOMPARE(f.last().red, kCueWhite);
    }
}

void HitRuns_Test::aLoopingHitPlaysOneCycle_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<int>("mode");
    QTest::addColumn<bool>("wins");
    QTest::addRow("Design, Start only") << false << int(ControlMap::StartOnly) << false;
    QTest::addRow("Design, Momentary, Override") << false << int(ControlMap::Momentary) << true;
    QTest::addRow("Operate, Toggle, Override") << true << int(ControlMap::Toggle) << true;
}

/* A wave that loops has no end of its own, the hit does: tapped, it plays
   one cycle; held, it loops until the release. */
void HitRuns_Test::aLoopingHitPlaysOneCycle()
{
    QFETCH(bool, operate);
    QFETCH(int, mode);
    QFETCH(bool, wins);
    ShowTreeController *st = m_doc->showTree();
    m_breathe->setEffectParamValue("__runs", 0);            // Loop
    if (wins)
        st->setHitsOverride({ m_hit }, true);
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(m_hit), ControlMap::Mode(mode) });
    showCue(operate);
    Function *hit = m_doc->function(st->lookFunction(m_hit));
    int low = 0, high = 0;

    frames();
    press();
    letGo();
    QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
    QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), kRunMs * 3);
    int top = 0;
    const QList<Level> tapped = frames();
    for (const Level &l : tapped)
        top = qMax(top, l.red);
    QVERIFY2(top > 200, qPrintable(QString::number(top)));
    QTest::qWait(200);
    redOver(200, &low, &high);
    QCOMPARE(low, kCueWhite);
    QCOMPARE(high, kCueWhite);

    press();
    QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
    QTest::qWait(kRunMs * 2);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY(hit->isRunning());
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));
    letGo();
    QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), 500);
    QTest::qWait(200);
    redOver(200, &low, &high);
    QCOMPARE(low, kCueWhite);
    QCOMPARE(high, kCueWhite);
}

void HitRuns_Test::aHitEndsByItself_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<int>("mode");
    QTest::addColumn<int>("holdMs");
    QTest::addRow("Design, Start only") << false << int(ControlMap::StartOnly) << 0;
    QTest::addRow("Design, Start only, Hold") << false << int(ControlMap::StartOnly) << 500;
    QTest::addRow("Design, Momentary, Hold") << false << int(ControlMap::Momentary) << 500;
    QTest::addRow("Design, Toggle") << false << int(ControlMap::Toggle) << 0;
    QTest::addRow("Operate, Start only") << true << int(ControlMap::StartOnly) << 0;
    QTest::addRow("Operate, Toggle, Hold") << true << int(ControlMap::Toggle) << 500;
}

/* His Hit 4 (2026-12-23, "stuck full"): a colour and a fade out, no effect,
   on a Start only key. Nothing ended it. Tapped, it goes to full, stays its
   Hold and fades out by itself; held past its Hold, it is up until the
   release. */
void HitRuns_Test::aHitEndsByItself()
{
    QFETCH(bool, operate);
    QFETCH(int, mode);
    QFETCH(int, holdMs);
    const int fadeMs = 400;
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = addHit("Bump", m_red->id(), Function::invalidId());
    st->setHitsOverride({ id }, true);
    ShowTree::Cue c = *st->cue(id);
    c.fadeOut = uint(fadeMs);
    if (holdMs > 0)
        c.hold = uint(holdMs);
    QVERIFY(st->setCue(c));
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(id), ControlMap::Mode(mode) });
    showCue(operate);
    const Function *hit = m_doc->function(st->lookFunction(id));
    int low = 0, high = 0;

    for (int time = 1; time <= 2; ++time)
    {
        frames();
        press();
        letGo();
        QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), qMax(holdMs, 200) + 500);
        QTest::qWait(fadeMs + 200);
        const QList<Level> f = frames();
        int full = 0, between = 0;
        for (const Level &l : f)
        {
            full += l.red == 255 ? 1 : 0;
            between += l.red > kCueWhite && l.red < 255 ? 1 : 0;
        }
        // At full for its Hold (20 ms a frame at the fastest), then a fade, not a cut.
        const QByteArray counts = QByteArray::number(full) + " at full, " + QByteArray::number(between) + " fading";
        QVERIFY2(full >= (holdMs > 0 ? holdMs / 30 : 3), counts.constData());
        QVERIFY2(between >= 5, counts.constData());
        QCOMPARE(f.last().red, kCueWhite);
        QCOMPARE(f.last().white, kCueWhite);
    }

    press();
    QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
    QTest::qWait(holdMs + 500);
    redOver(200, &low, &high);
    QCOMPARE(low, 255);                 // held: up
    letGo();
    QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), 500);
    QTest::qWait(fadeMs + 200);
    redOver(100, &low, &high);
    QCOMPARE(high, kCueWhite);
}

/* The same from the other ways to fire it: Sub GO, and a Flash button. */
void HitRuns_Test::subGoAndFlashPlayTheHitOut()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = addHit("Bump", m_red->id(), Function::invalidId());
    st->setHitsOverride({ id }, true);
    st->setHitsOnSubGo({ m_hit }, false);
    ShowTree::Cue c = *st->cue(id);
    c.hold = 500;
    QVERIFY(st->setCue(c));
    showCue(true);
    Function *hit = m_doc->function(st->lookFunction(id));

    ShowControl::Request sub;
    sub.command = ShowControl::SubGo;
    sub.chaser = st->cueList(m_list)->chaser;
    for (bool held : { false, true })
    {
        QVERIFY(m_doc->showControl()->run(sub, ShowControl::RouteControlMap));
        QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
        if (held)
            QTest::qWait(900);
        else
            QTest::qWait(200);
        QVERIFY(hit->isRunning());
        m_doc->showControl()->subGoRelease(ShowControl::RouteControlMap);
        QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), 1000);
    }

    /* A hit's Hold holds back no GO: the cue goes at once, the hit on over
       it still (someone behind has to catch up). */
    const quint32 next = st->addCue(m_list, 0, "Next");
    c.hold = 2000;
    QVERIFY(st->setCue(c));
    st->holdHit(id, "a key");
    hit->start(m_doc->masterTimer(), FunctionParent::controlMap());
    QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
    sub.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(sub, ShowControl::RouteKey));
    QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(m_list), next, 500);
    QVERIFY(hit->isRunning());
    st->letHit(id, "a key");
    hit->stop(FunctionParent::master());
    QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), 500);
    c.hold = 500;
    QVERIFY(st->setCue(c));

    for (bool held : { false, true })
    {
        hit->flash(m_doc->masterTimer(), false, false);
        QTRY_VERIFY_WITH_TIMEOUT(hit->isRunning(), 1000);
        QTest::qWait(held ? 900 : 100);
        hit->unFlash(m_doc->masterTimer());
        QTest::qWait(150);
        QCOMPARE(hit->isRunning(), !held);      // tapped: its Hold is not over
        QTRY_VERIFY_WITH_TIMEOUT(!hit->isRunning(), 1000);
    }
}

/* Two override hits on the same lights: the last fired wins, over the
   first one's effect too; let go, and the first is back. */
void HitRuns_Test::aLaterOverrideHitCoversTheFirstOnesEffect()
{
    ShowTreeController *st = m_doc->showTree();
    m_breathe->setEffectParamValue("__runs", 0);
    const quint32 blue = addHit("Blue", m_blue->id(), Function::invalidId());
    st->setHitsOverride({ m_hit, blue }, true);
    showCue(true);
    Function *first = m_doc->function(st->lookFunction(m_hit));
    Function *second = m_doc->function(st->lookFunction(blue));
    int low = 0, high = 0;

    // Both held up, as by two keys.
    st->holdHit(m_hit, "first");
    st->holdHit(blue, "second");
    first->start(m_doc->masterTimer(), FunctionParent::controlMap());
    QTest::qWait(300);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));

    second->start(m_doc->masterTimer(), FunctionParent::controlMap());
    QTest::qWait(300);
    redOver(kRunMs * 2, &low, &high);
    QCOMPARE(high, 0);

    second->stop(FunctionParent::controlMap());
    QTest::qWait(300);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));

    first->stop(FunctionParent::controlMap());
    QTest::qWait(300);
    redOver(200, &low, &high);
    QCOMPARE(low, kCueWhite);
    QCOMPARE(high, kCueWhite);
}

/* Picked in the tree to work on, the hit is not on: it hasn't been fired
   (owner, 2026-12-23). Its cue is. Its key, its HITS button and Replay each
   play it, to full and out by itself; Solo keeps it up to work on. */
void HitRuns_Test::theHitPickedInTheTreeIsNotOnUntilFired()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = addHit("Bump", m_red->id(), Function::invalidId());
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(id), ControlMap::StartOnly });
    showCue(false);
    st->pickCue(id);
    QTest::qWait(300);
    int low = 0, high = 0;
    redOver(200, &low, &high);
    QCOMPARE(low, kCueWhite);
    QCOMPARE(high, kCueWhite);
    QVERIFY(st->previewsUnfiredHit());

    for (int way = 0; way < 4; ++way)
    {
        const QByteArray name = QByteArray("way ") + QByteArray::number(way);
        frames();
        if (way == 0)
        {
            press();
            letGo();
        }
        else if (way == 1)
        {
            st->pressHit(id);
            st->releaseHit(id);
        }
        else
        {
            QVERIFY(st->replay(id));
            if (way == 3)               // again while it is on: from its start
            {
                QTest::qWait(100);
                QVERIFY(st->replay(id));
            }
        }
        QTest::qWait(900);
        const QList<Level> f = frames();
        high = 0;
        for (const Level &l : f)
            high = qMax(high, l.red);
        QVERIFY2(high == 255, name.constData());
        QVERIFY2(f.last().red == kCueWhite, name.constData());
        QVERIFY2(f.last().white == kCueWhite, name.constData());
        QVERIFY2(!st->isHitOn(id), name.constData());
    }

    st->setPreviewSolo(id, ShowTree::invalidId());
    QTest::qWait(300);
    redOver(300, &low, &high);
    QCOMPARE(low, 255);
    st->setPreviewSolo(id, st->cue(id)->layers.first().id);
    QTest::qWait(300);
    redOver(300, &low, &high);
    QCOMPARE(low, 255);
}

/* A key on a look itself (no hit) is on until it is stopped: its run over,
   Start only plays it again, as a Virtual Console button does. */
void HitRuns_Test::aStartOnlyKeyOnALookPlaysItsRunAgain()
{
    Scene *look = new Scene(m_doc);
    look->setName("Look");
    QVERIFY(m_doc->addFunction(look));
    look->addFixtureGroup(m_group);
    look->addPalette(m_red->id());
    look->addPalette(m_breathe->id());
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::function(look->id()), ControlMap::StartOnly });
    for (int time = 1; time <= 2; ++time)
    {
        press();
        letGo();
        QTRY_COMPARE_WITH_TIMEOUT(m_doc->effectScriptRunner()->oneShotState(look->id()), 0, 1000);
        QTRY_COMPARE_WITH_TIMEOUT(m_doc->effectScriptRunner()->oneShotState(look->id()), 1, kRunMs * 5);
        QVERIFY(look->isRunning());
    }
}

QTEST_MAIN(HitRuns_Test)
