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
#include <QSignalSpy>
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
#include "layerrides.h"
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
    const Fixture *f = m_doc->fixtures().first();
    int redCh = -1, whiteCh = -1;
    for (quint32 c = 0; c < f->channels(); ++c)
    {
        const QLCChannel *ch = f->channel(c);
        if (ch != nullptr && ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::Red && redCh < 0)
            redCh = int(f->address() + c);
        if (ch != nullptr && ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::White && whiteCh < 0)
            whiteCh = int(f->address() + c);
    }
    m_show = std::make_unique<SteppedShow>(m_doc, [this, redCh, whiteCh](const QList<Universe *> &unis) {
        const QByteArray out = unis.at(0)->preGMValues();
        QMutexLocker locker(&m_framesMutex);
        m_frames << Level{ int(uchar(out.at(redCh))), int(uchar(out.at(whiteCh))) };
    });
    /* The engine ticks when it likes: here, right between an effect's end and
       the hit it ends with (connected before the app's own let go). */
    connect(m_doc->effectScriptRunner(), &EffectScriptRunner::runsEnded, this, [this]() {
        if (m_show)
            m_show->frame();
    });
}

void HitRuns_Test::cleanup()
{
    if (m_show)
    {
        m_show->ticking([this]() { m_doc->masterTimer()->stopAllFunctions(); });
        m_show->wait(100);
        m_show.reset();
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
    m_show->wait(ms);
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
        QVERIFY(m_show->until([&]() { return st->runningCue(m_list) == m_cue; }, 3000));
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
        m_show->wait(60);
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

    for (int time = 1; time <= 2; ++time)
    {
        const QByteArray which = "press " + QByteArray::number(time);
        frames();
        press();
        if (mode != ControlMap::Momentary)
            letGo();
        QVERIFY2(m_show->until([&]() { return hit->isRunning(); }, 1000), which.constData());
        // Its run over, it lets go by itself: the button and the key are free.
        QVERIFY2(m_show->until([&]() { return !hit->isRunning(); }, kRunMs * 5), which.constData());
        m_show->wait(150);
        letGo();

        // One pulse: up from the floor to the top and down again, all red...
        const QList<Level> f = frames();
        int first = -1, top = -1, last = -1;
        for (int i = 0; i < f.size(); ++i)
        {
            if (f.at(i).white >= 60)
                continue;                                   // the cue, not the hit
            if (first < 0)
                first = i;
            if (top < 0 || f.at(i).red > f.at(top).red)
                top = i;
            last = i;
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
    QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, kRunMs * 3));
    int top = 0;
    const QList<Level> tapped = frames();
    for (const Level &l : tapped)
        top = qMax(top, l.red);
    QVERIFY2(top > 200, qPrintable(QString::number(top)));
    m_show->wait(200);
    redOver(200, &low, &high);
    QCOMPARE(low, kCueWhite);
    QCOMPARE(high, kCueWhite);

    press();
    QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
    m_show->wait(kRunMs * 2);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY(hit->isRunning());
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));
    letGo();
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 500));
    m_show->wait(200);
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
        QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
        QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, qMax(holdMs, 200) + 500));
        m_show->wait(fadeMs + 200);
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
    QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
    m_show->wait(holdMs + 500);
    redOver(200, &low, &high);
    QCOMPARE(low, 255);                 // held: up
    letGo();
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 500));
    m_show->wait(fadeMs + 200);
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
        QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
        if (held)
            m_show->wait(900);
        else
            m_show->wait(200);
        QVERIFY(hit->isRunning());
        m_doc->showControl()->subGoRelease(ShowControl::RouteControlMap);
        QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 1000));
    }

    /* A hit's Hold holds back no GO: the cue goes at once, the hit on over
       it still (someone behind has to catch up). */
    const quint32 next = st->addCue(m_list, 0, "Next");
    c.hold = 2000;
    QVERIFY(st->setCue(c));
    st->holdHit(id, "a key");
    hit->start(m_doc->masterTimer(), FunctionParent::controlMap());
    QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
    sub.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(sub, ShowControl::RouteKey));
    QVERIFY(m_show->until([&]() { return st->runningCue(m_list) == next; }, 500));
    QVERIFY(hit->isRunning());
    st->letHit(id, "a key");
    hit->stop(FunctionParent::master());
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 500));
    c.hold = 500;
    QVERIFY(st->setCue(c));

    for (bool held : { false, true })
    {
        hit->flash(m_doc->masterTimer(), false, false);
        QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 1000));
        m_show->wait(held ? 900 : 100);
        hit->unFlash(m_doc->masterTimer());
        m_show->wait(150);
        QCOMPARE(hit->isRunning(), !held);      // tapped: its Hold is not over
        QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 1000));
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
    m_show->wait(300);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));

    second->start(m_doc->masterTimer(), FunctionParent::controlMap());
    m_show->wait(300);
    redOver(kRunMs * 2, &low, &high);
    QCOMPARE(high, 0);

    second->stop(FunctionParent::controlMap());
    m_show->wait(300);
    redOver(kRunMs * 2, &low, &high);
    QVERIFY2(low < 60 && high > 200, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));

    first->stop(FunctionParent::controlMap());
    m_show->wait(300);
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
    m_show->wait(300);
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
                m_show->wait(100);
                QVERIFY(st->replay(id));
            }
        }
        m_show->wait(900);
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
    m_show->wait(300);
    redOver(300, &low, &high);
    QCOMPARE(low, 255);
    st->setPreviewSolo(id, st->cue(id)->layers.first().id);
    m_show->wait(300);
    redOver(300, &low, &high);
    QCOMPARE(low, 255);
}

/* STOP ALL in Design lasts: a hit about to play again, or an edit's refire,
   brings nothing back. Replay is asking for the stage, and so is a pick. */
void HitRuns_Test::stopAllHoldsReplayAndHitsBack()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = addHit("Bump", m_red->id(), Function::invalidId());
    showCue(false);
    const auto brightest = [this](int ms) {
        frames();
        m_show->wait(ms);
        int most = 0;
        const QList<Level> all = frames();
        for (const Level &l : all)
            most = qMax(most, qMax(l.red, l.white));
        return most;
    };

    QVERIFY(st->replay(id));
    m_show->wait(100);
    QVERIFY(st->replay(id));                // out, then in again...
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));   // ...but for this
    QVERIFY(st->stopHeld());
    m_show->wait(150);
    QCOMPARE(brightest(600), 0);

    QVERIFY(ShowTreeController::autoReplay());
    QSignalSpy replayed(st, &ShowTreeController::replayed);
    ShowTree::Cue hit = *st->cue(id);
    hit.fadeIn = 200;
    QVERIFY(st->setCue(hit));
    st->previewCue(id);                     // the page's own refresh
    QCOMPARE(brightest(ShowTreeController::kAutoReplayMs + 400), 0);
    QCOMPARE(replayed.count(), 0);

    QVERIFY(st->replay(id));
    QVERIFY(!st->stopHeld());
    QCOMPARE(brightest(900), 255);

    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    m_show->wait(150);
    QCOMPARE(brightest(200), 0);
    QVERIFY(st->replay(m_cue));
    QCOMPARE(brightest(1200), kCueWhite);

    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    m_show->wait(150);
    QCOMPARE(brightest(200), 0);
    st->pickCue(m_cue);
    QCOMPARE(brightest(400), kCueWhite);
}

/* Rehearsal: a click never takes the stage, Replay does (as Play), a hit
   not picked before too. */
void HitRuns_Test::replayInRehearsalFiresAHit()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = addHit("Bump", m_red->id(), Function::invalidId());
    m_doc->setRehearsalMode(true);
    st->pickCue(m_cue);
    int low = 0, high = 0;
    redOver(300, &low, &high);
    QCOMPARE(high, 0);
    QVERIFY(st->replay(id));
    redOver(900, &low, &high);
    QCOMPARE(high, 255);
    m_doc->setRehearsalMode(false);
}

void HitRuns_Test::aHitWithNoIntensityLeavesADarkLightDark_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<bool>("wins");
    for (bool operate : { false, true })
        for (bool wins : { false, true })
            QTest::addRow("%s%s", operate ? "Operate" : "Design", wins ? ", Override" : "") << operate << wins;
}

/* His 1.1.2.H1 (2026-12-24): Red on the step tops, no intensity, in a cue that
   has them out: "should be no intensity or color at all". They have no dimmer
   of their own, and a colour alone was full there. With an intensity the hit
   is at it at once and out in its own time, whatever the cue's fades are. */
void HitRuns_Test::aHitWithNoIntensityLeavesADarkLightDark()
{
    QFETCH(bool, operate);
    QFETCH(bool, wins);
    ShowTreeController *st = m_doc->showTree();
    // The cue says nothing of the bars, and fades slowly.
    ShowTree::Cue cue = *st->cue(m_cue);
    st->removeLayer(m_cue, cue.layers.first().id);
    cue = *st->cue(m_cue);
    cue.fadeIn = cue.fadeOut = 3000;
    st->setCue(cue);
    const quint32 hitId = addHit("Red only", m_red->id(), Function::invalidId());
    if (wins)
        st->setHitsOverride({ hitId }, true);
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(hitId), ControlMap::StartOnly });
    const Function *hit = m_doc->function(st->lookFunction(hitId));
    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        ShowControl::Request go;
        go.command = ShowControl::Go;
        go.chaser = st->cueList(m_list)->chaser;
        QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
        QVERIFY(m_show->until([&]() { return st->runningCue(m_list) == m_cue; }, 3000));
    }
    else
        st->pickCue(m_cue);

    int low = 0, high = 0;
    press();
    QVERIFY(m_show->until([&]() { return hit->isRunning(); }, 5000));
    redOver(300, &low, &high);
    QCOMPARE(high, 0);
    // Something lights them while it is held: they take its colour.
    Scene *lights = new Scene(m_doc);
    for (const Fixture *f : m_doc->fixtures())
        for (quint32 c = 0; c < f->channels(); ++c)
            if (f->channel(c)->group() == QLCChannel::Intensity && f->channel(c)->colour() == QLCChannel::White)
                lights->setValue(f->id(), c, 60);
    m_doc->addFunction(lights);
    lights->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(150);
    redOver(100, &low, &high);
    QCOMPARE(low, 255);
    lights->stop(FunctionParent::master());
    letGo();
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 2000));
    m_show->wait(150);

    // With an intensity: at its level in the first frame it shows in, and gone.
    if (operate)
    {
        // The list from its start again: a GO past its only cue ends it.
        m_doc->showControl()->allOff(ShowControl::RouteKey);
        QVERIFY(m_show->until([&]() { return st->runningCue(m_list) == ShowTree::invalidId(); }, 5000));
        m_doc->setMode(Doc::Design);
    }
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
    half->setValue(121);
    m_doc->addPalette(half);
    QVERIFY(st->setLayerLook(hitId, st->cue(hitId)->layers.first().id, st->lookForPalette(half->id())));
    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        ShowControl::Request go;
        go.command = ShowControl::Go;
        go.chaser = st->cueList(m_list)->chaser;
        QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
        QVERIFY(m_show->until([&]() { return st->runningCue(m_list) == m_cue; }, 3000));
    }
    else
    {
        st->stopPreview();
        st->pickCue(m_cue);
    }
    m_show->wait(150);          // well inside the cue's 3 s
    frames();
    QSignalSpy played(hit, &Function::running);     // over in a tick or two
    press();
    letGo();
    QVERIFY(m_show->until([&]() { return played.count() == 1; }, 5000));
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 2000));
    m_show->wait(150);
    const QList<Level> f = frames();
    QList<int> lit;
    for (const Level &l : f)
        if (l.red > 0)
            lit << l.red;
    QVERIFY(!lit.isEmpty());
    QCOMPARE(lit.first(), 121);
    QCOMPARE(lit.last(), 121);
    QCOMPARE(f.last().red, 0);
}

void HitRuns_Test::aHeldHitGoesAtItsRelease_data()
{
    QTest::addColumn<bool>("operate");
    QTest::newRow("Design") << false;
    QTest::newRow("Operate") << true;
}

/* A hit held past its time goes when the key comes up. In Operate it stayed
   on another 0.2 s, a tap's shortest time counted from the release (timed on
   build 7088, 2026-12-24). */
void HitRuns_Test::aHeldHitGoesAtItsRelease()
{
    QFETCH(bool, operate);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hitId = addHit("Plain", m_red->id(), Function::invalidId());
    m_doc->controlMap()->setBinding({ 0, kKey, ControlMap::hit(hitId), ControlMap::Momentary });
    const Function *hit = m_doc->function(st->lookFunction(hitId));
    showCue(operate);
    if (QTest::currentTestFailed())
        return;
    press();
    m_show->wait(500);
    QVERIFY(hit->isRunning());
    letGo();
    const qint64 up = m_show->now();
    QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, 1000));
    const qint64 after = m_show->now() - up;
    QVERIFY2(after < 100, qPrintable(QString("on %1 ms after the key was up").arg(after)));
}

/* "wasn't in ST .. was in CU .. it didn't fire" (2026-12-24): a cue clicked in
   the Run tab is what you see, but only the Show Tree tab's selection armed its
   hits' keys. */
void HitRuns_Test::aCueShownFromAnywhereArmsItsHits()
{
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    // Not in the list Run plays: that one's keys are live whatever is shown.
    const quint32 list = st->addCueList(st->addProduction("Next"), "Side");
    const quint32 shown = st->addCue(list, -1, "Shown");
    const quint32 other = st->addCue(list, -1, "Other");
    ShowTree::Target t;
    t.groups << m_group;
    const quint32 otherHit = st->addHit(ShowTree::HitScope::Cue, other, "Its own");
    st->setLayerLook(otherHit, st->addLayer(otherHit, t), st->lookForPalette(m_blue->id()));
    const quint32 shownHit = st->addHit(ShowTree::HitScope::Cue, shown, "Drop");
    st->setLayerLook(shownHit, st->addLayer(shownHit, t), st->lookForPalette(m_red->id()));
    cm->setBinding({ 0, kKey, ControlMap::hit(shownHit), ControlMap::StartOnly });
    const Function *hit = m_doc->function(st->lookFunction(shownHit));

    // Nothing selected in the tree, then still the other cue.
    for (bool selected : { false, true })
    {
        st->stopPreview();
        cm->setSelectedTargets(selected ? QList<ControlMap::Target>{ ControlMap::cue(other) }
                                        : QList<ControlMap::Target>());
        QCOMPARE(cm->isArmed(ControlMap::hit(shownHit)), false);
        QSignalSpy arming(cm, &ControlMap::armingChanged);
        st->pickCue(shown);
        QVERIFY(!arming.isEmpty());         // the key's light follows
        QVERIFY(cm->isArmed(ControlMap::hit(shownHit)));
        QVERIFY(!cm->isArmed(ControlMap::hit(otherHit)));
        QSignalSpy played(hit, &Function::running);
        press();
        letGo();
        QVERIFY(m_show->until([&]() { return played.count() == 1; }, 5000));
        QVERIFY(m_show->until([&]() { return !hit->isRunning(); }, kRunMs * 5));
    }
    // Back on the other one: dead again.
    st->pickCue(other);
    QVERIFY(!cm->isArmed(ControlMap::hit(shownHit)));
    press();
    letGo();
    m_show->wait(100);
    QVERIFY(!hit->isRunning());
}

/* "when firing the hit .. the Lanterns slider bounces" (2026-12-24): their
   candle flicker, read again at every refresh. */
void HitRuns_Test::aLayerUnderAFlickerKeepsItsFader()
{
    ShowTreeController *st = m_doc->showTree();
    Fixture *lantern = new Fixture(m_doc);      // a plain dimmer
    lantern->setName("Lantern");
    lantern->setChannels(1);
    lantern->setAddress(100);
    QVERIFY(m_doc->addFixture(lantern));
    ShowTree::Target t;
    t.fixtures << lantern->id();
    m_breathe->setEffectParamValue("__runs", 0);        // it loops
    const quint32 layer = st->addLayer(m_cue, t);
    QVERIFY(st->setLayerLook(m_cue, layer, st->lookForPalette(m_breathe->id())));
    st->pickCue(m_cue);
    m_show->wait(300);

    LayerRides *rides = m_doc->controlMap()->layerRides();
    const auto over = [&](QSet<int> *stage, QSet<int> *fader) {
        for (int i = 0; i < 12; ++i)
        {
            m_show->wait(35);
            *stage << uchar(m_doc->inputOutputMap()->universe(0)->preGMValues().at(100));
            *fader << rides->level(layer);
        }
    };
    QSet<int> stage, fader;
    over(&stage, &fader);
    QVERIFY(stage.size() > 3);
    QCOMPARE(fader, QSet<int>{ 255 });
    // With a Dimmer look, that one's level.
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
    half->setValue(121);
    m_doc->addPalette(half);
    QVERIFY(st->setLayerLook(m_cue, layer, st->lookForPalette(half->id())));
    m_show->wait(300);
    fader.clear();
    over(&stage, &fader);
    QCOMPARE(fader, QSet<int>{ 121 });
}

/* The bench walk, 2027-01-02: pixels with an effect on them and no colour or
   Dimmer of the cue's own. Their strip said 0% under a moving meter, and the
   first touch of the fader put them out at any level. */
void HitRuns_Test::pixelsAnEffectAloneLightsRideFromItsLevel()
{
    ShowTreeController *st = m_doc->showTree();
    Fixture *pixel = new Fixture(m_doc);        // red, green, blue: no dimmer
    pixel->setName("Pixel");
    QLCFixtureDef *def = pixel->genericRGBPanelDef(1, Fixture::RGB, false);
    pixel->setFixtureDefinition(def, pixel->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
    pixel->setAddress(100);
    QVERIFY(m_doc->addFixture(pixel));
    QVERIFY(!pixel->hasDimmer());
    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setName("Rainbow");
    rainbow->setScriptPath(resources() + "effectscripts/rainbow.js");
    m_doc->addPalette(rainbow);
    ShowTree::Target t;
    t.fixtures << pixel->id();
    const quint32 layer = st->addLayer(m_cue, t);
    LayerRides *rides = m_doc->controlMap()->layerRides();
    st->pickCue(m_cue);
    m_show->wait(300);
    QCOMPARE(rides->level(layer), 0);           // nothing lights it: dark
    QVERIFY(st->setLayerLook(m_cue, layer, st->lookForPalette(rainbow->id())));
    // The brightest of its three, over a while: where the rainbow plays.
    const auto top = [&]() {
        int v = 0;
        for (int i = 0; i < 12; ++i)
        {
            m_show->wait(35);
            const QByteArray out = m_doc->inputOutputMap()->universe(0)->preGMValues();
            for (int c = 100; c < 103; ++c)
                v = qMax(v, int(uchar(out.at(c))));
        }
        return v;
    };
    m_show->wait(400);
    QVERIFY2(top() > 250, "the rainbow does not play");
    QCOMPARE(rides->level(layer), 255);
    // Half: the rainbow goes on, at half.
    QVERIFY(rides->ride(layer, 128));
    m_show->wait(100);
    int at = top();
    QVERIFY2(qAbs(at - 128) <= 3, qPrintable(QString::number(at)));
    // Stored as a Dimmer look: still at half, never scaled twice.
    QString why;
    QVERIFY2(rides->store(&why), qPrintable(why));
    const ShowTree::Layer *l = st->cue(m_cue)->layer(layer);
    QVERIFY(l != nullptr && l->look(ShowTree::KeyDimmer) != nullptr);
    m_show->wait(400);
    at = top();
    QVERIFY2(qAbs(at - 128) <= 3, qPrintable(QString::number(at)));
    QCOMPARE(rides->level(layer), 128);
    // Let go: the cue as it is stored now.
    rides->drop();
    m_show->wait(400);
    at = top();
    QVERIFY2(qAbs(at - 128) <= 3, qPrintable(QString::number(at)));
    QCOMPARE(rides->level(layer), 128);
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
        QVERIFY(m_show->until([&]() { return m_doc->effectScriptRunner()->oneShotState(look->id()) == 0; }, 1000));
        QVERIFY(m_show->until([&]() { return m_doc->effectScriptRunner()->oneShotState(look->id()) == 1; }, kRunMs * 5));
        QVERIFY(look->isRunning());
    }
}

QTEST_MAIN(HitRuns_Test)
