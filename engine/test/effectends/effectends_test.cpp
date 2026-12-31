/*
  Q Light Controller Plus - Unit test
  effectends_test.cpp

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

#include "effectends_test.h"
#include "chaser.h"
#include "doc.h"
#include "effectruns.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "function.h"
#include "inputoutputmap.h"
#include "outputrulekeeper.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"
#include "showcontrol.h"
#include "showtreecontroller.h"

namespace
{
const QString resources() { return QStringLiteral(QLC_TEST_RESOURCE_ROOT); }

QString said(const QList<QPair<int, int> > &levels)
{
    QStringList out;
    for (const auto &l : levels)
        out << QStringLiteral("%1/%2").arg(l.first).arg(l.second);
    return out.join(QLatin1Char(' '));
}
}

void EffectEnds_Test::initTestCase()
{
    EffectScriptCache::setSystemDirectoriesOverride(resources() + "effectscripts", resources() + "rgbscripts");
}

void EffectEnds_Test::init()
{
    m_doc = new Doc(this);
    // A par: dimmer, red, green, blue.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Par");
    def->setType(QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("4ch");
    const QList<QPair<QString, QLCChannel::PrimaryColour> > chans = {
        { "Dimmer", QLCChannel::NoColour }, { "Red", QLCChannel::Red },
        { "Green", QLCChannel::Green }, { "Blue", QLCChannel::Blue } };
    for (int i = 0; i < chans.size(); ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans.at(i).first);
        ch->setGroup(QLCChannel::Intensity);
        ch->setColour(chans.at(i).second);
        ch->addCapability(new QLCCapability(0, 255, "Level"));
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(i));
    }
    mode->cacheHeads();
    def->addMode(mode);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));

    FixtureGroup *both = new FixtureGroup(m_doc);
    both->setName("Both");
    m_doc->addFixtureGroup(both);
    m_both = both->id();
    for (int i = 0; i < 2; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QStringLiteral("Par %1").arg(i + 1));
        f->setFixtureDefinition(def, mode);
        f->setUniverse(0);
        f->setAddress(quint32(i * 10));
        QVERIFY(m_doc->addFixture(f));
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(f->name());
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        both->assignFixture(f->id());
        m_groups[i] = g->id();
    }
    // A strip: red, green, blue, and no dimmer.
    Fixture *strip = new Fixture(m_doc);
    strip->setName("Strip");
    QLCFixtureDef *rgb = strip->genericRGBPanelDef(1, Fixture::RGB, false);
    strip->setFixtureDefinition(rgb, strip->genericRGBPanelMode(rgb, Fixture::RGB, false, 100, 100));
    strip->setUniverse(0);
    strip->setAddress(20);
    QVERIFY(m_doc->addFixture(strip));
    FixtureGroup *strips = new FixtureGroup(m_doc);
    strips->setName("Strips");
    m_doc->addFixtureGroup(strips);
    strips->assignFixture(strip->id());
    m_strips = strips->id();
    m_full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    m_full->setName("Full");
    m_full->setValue(255);
    m_doc->addPalette(m_full);

    ShowTreeController *st = m_doc->showTree();
    m_list = st->addCueList(st->addProduction("Show"), "Main");
    m_doc->inputOutputMap()->setBlackout(false);
    /* Each frame as it was sent, not the universe's values after it: a stop
       puts every light at rest between two frames, on its own thread, and a
       read that came after that saw one dark frame that never went out. */
    m_sent = QByteArray(512, char(0));
    connect(m_doc->inputOutputMap()->universe(0), &Universe::universeWritten, this,
            [this](quint32, const QByteArray &frame) { m_sent.replace(0, frame.size(), frame); },
            Qt::DirectConnection);      // on the tick's thread, where it is read
    m_show = std::make_unique<SteppedShow>(m_doc, [this](const QList<Universe *> &) {
        QMutexLocker locker(&m_framesMutex);
        m_frames << Level{ int(uchar(m_sent.at(0))), int(uchar(m_sent.at(10))), int(uchar(m_sent.at(20))) };
    });
}

void EffectEnds_Test::cleanup()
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

QList<EffectEnds_Test::Level> EffectEnds_Test::frames()
{
    QMutexLocker locker(&m_framesMutex);
    return std::exchange(m_frames, QList<Level>());
}

quint32 EffectEnds_Test::go()
{
    ShowTreeController *st = m_doc->showTree();
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = st->cueList(m_list)->chaser;
    m_doc->showControl()->execute(r);
    m_show->wait(200);
    return st->runningCue(m_list);
}

quint32 EffectEnds_Test::run(int command)
{
    ShowTreeController *st = m_doc->showTree();
    ShowControl::Request r;
    r.command = ShowControl::Command(command);
    r.chaser = st->cueList(m_list)->chaser;
    m_doc->showControl()->run(r, ShowControl::RouteKey);
    m_show->wait(200);
    return st->runningCue(m_list);
}

QLCPalette *EffectEnds_Test::breathe(int runs, double low, double high, double rate)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, m_doc);
    p->setName("Breathe");
    p->setScriptPath(resources() + "effectscripts/dimmer-phaser.js");
    m_doc->addPalette(p);
    p->setEffectParamValue("waveform", 0);
    p->setEffectParamValue("rate", rate);
    p->setEffectParamValue("minDim", low);
    p->setEffectParamValue("maxDim", high);
    p->setEffectParamValue("spread", 0);
    p->setEffectParamValue(EffectRuns::runsKey(), runs);
    return p;
}

quint32 EffectEnds_Test::layer(quint32 cue, int par, const QLCPalette *look)
{
    ShowTreeController *st = m_doc->showTree();
    ShowTree::Target t;
    t.groups << (par < 0 ? m_both : m_groups[par]);
    const quint32 id = st->addLayer(cue, t);
    st->setLayerLook(cue, id, st->lookForPalette(look->id()));
    return id;
}

/*****************************************************************************
 * A layer's own fade
 *****************************************************************************/

void EffectEnds_Test::aLayersOwnFadeNeverLeavesItLit_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("GO past it") << "go";
    QTest::newRow("Stop") << "stop";
    QTest::newRow("let go of in Design") << "design";
}

/* The review of 0.7 (2026-12-29): "DS3f colour #a4b727 dimmer 50 fade 2" on
   bars with no dimmer channel, the cue's Out 0. */
void EffectEnds_Test::aLayersOwnFadeNeverLeavesItLit()
{
    QFETCH(QString, how);
    ShowTreeController *st = m_doc->showTree();
    QLCPalette *green = new QLCPalette(QLCPalette::Color, m_doc);
    green->setValue(QStringLiteral("#ffffff"));
    m_doc->addPalette(green);
    const quint32 cue = st->addCue(m_list, -1, "Bars"), next = st->addCue(m_list, 0, "Next");
    ShowTree::Target t;
    t.groups << m_strips;
    const quint32 bars = st->addLayer(cue, t);
    st->setLayerLook(cue, bars, st->lookForPalette(green->id()));
    ShowTree::Look level = st->lookForPalette(m_full->id());
    level.fadeIn = level.fadeOut = 2000;
    st->setLayerLook(cue, bars, level);
    layer(next, 0, m_full);
    const quint32 off = st->addLayer(next, t);
    for (const QLCPalette *p : { green, m_full })
    {
        ShowTree::Look none = st->lookForPalette(p->id());
        none.palettes.clear();
        none.none = true;
        st->setLayerLook(next, off, none);
    }

    if (how == QLatin1String("design"))
    {
        st->previewCue(cue);
        m_show->wait(300);
    }
    else
    {
        m_doc->setMode(Doc::Operate);
        QCOMPARE(go(), cue);
    }
    QList<Level> now = frames();
    QVERIFY(!now.isEmpty());
    QCOMPARE(now.last().strip, 255);

    if (how == QLatin1String("design"))
        st->previewCue(Function::invalidId());
    else if (how == QLatin1String("go"))
        QCOMPARE(go(), next);
    else
    {
        ShowControl::Request r;
        r.command = ShowControl::Stop;
        r.chaser = st->cueList(m_list)->chaser;
        QVERIFY(m_doc->showControl()->execute(r));
    }
    m_show->wait(2400);
    now = frames();
    QCOMPARE(now.last().strip, 0);
}

/*****************************************************************************
 * The last cue's own time
 *****************************************************************************/

void EffectEnds_Test::theLastCueStaysUpWithAnAutoFollow_data()
{
    QTest::addColumn<bool>("skipped");
    QTest::newRow("the list's last cue") << false;
    QTest::newRow("the cue after it skipped") << true;
}

/* The review of 0.7 (2026-12-29): the time over with no next cue, the list
   ended -- the stage dark by itself, and the next GO its first cue. */
void EffectEnds_Test::theLastCueStaysUpWithAnAutoFollow()
{
    QFETCH(bool, skipped);
    ShowTreeController *st = m_doc->showTree();
    const quint32 first = st->addCue(m_list, -1, "First"), last = st->addCue(m_list, 0, "Last");
    layer(first, 0, m_full);
    layer(last, 1, m_full);
    quint32 after = Function::invalidId();
    if (skipped)
    {
        after = st->addCue(m_list, 1, "Skipped");
        layer(after, 0, m_full);
        QVERIFY(st->setCuesSkipped({ after }, true));
    }
    ShowTree::Cue c = *st->cue(last);
    c.hold = 600;
    QVERIFY(st->setCue(c));

    m_doc->setMode(Doc::Operate);
    QCOMPARE(go(), first);
    QCOMPARE(go(), last);
    m_show->wait(1500);
    QCOMPARE(st->runningCue(m_list), last);
    QCOMPARE(frames().last().b, 255);

    if (!skipped)
    {
        // Nowhere to go: a GO leaves it as it is, as on any last cue.
        QCOMPARE(run(ShowControl::Go), last);
        QCOMPARE(frames().last().b, 255);
        return;
    }
    // Back in, once its time is long over: only a GO plays it.
    QVERIFY(st->setCuesSkipped({ after }, false));
    m_show->wait(1000);
    QCOMPARE(st->runningCue(m_list), last);
    QCOMPARE(run(ShowControl::Go), after);
}

/*****************************************************************************
 * An effect that has run once
 *****************************************************************************/

void EffectEnds_Test::backNeverPlaysAFinishedEffectAgain_data()
{
    QTest::addColumn<bool>("release");
    QTest::addColumn<int>("rest");
    QTest::newRow("holds its last frame") << false << 102;
    QTest::newRow("let go of at its end") << true << 0;
}

/* The review of 0.7 (2026-12-29): a breath of cue 1 that cue 2 only tracks,
   gone in cue 3. Back from 3 to 2 made it a new engine, which played. */
void EffectEnds_Test::backNeverPlaysAFinishedEffectAgain()
{
    QFETCH(bool, release);
    QFETCH(int, rest);
    ShowTreeController *st = m_doc->showTree();
    QLCPalette *effect = breathe(1, 0.4, 1.0, 5.0);
    effect->setEffectParamValue(EffectRuns::atEndKey(), release ? 1 : 0);
    const quint32 one = st->addCue(m_list, -1, "Breath"), two = st->addCue(m_list, 0, "Tracks it"),
                  three = st->addCue(m_list, 1, "Without it");
    layer(one, 0, effect);
    layer(two, 1, m_full);
    ShowTree::Look none = st->lookForPalette(effect->id());
    none.palettes.clear();
    none.none = true;
    ShowTree::Target t;
    t.groups << m_groups[0];
    QVERIFY(st->setLayerLook(three, st->addLayer(three, t), none));

    m_doc->setMode(Doc::Operate);
    QCOMPARE(go(), one);
    m_show->wait(1000);
    int brightest = 0;
    for (const Level &l : frames())
        brightest = qMax(brightest, l.a);
    QVERIFY2(brightest > 200, "the breath never played");
    QCOMPARE(go(), two);
    QCOMPARE(frames().last().a, rest);
    QCOMPARE(go(), three);
    QCOMPARE(frames().last().a, 0);

    QCOMPARE(run(ShowControl::Back), two);
    m_show->wait(1000);
    QList<QPair<int, int> > after;
    brightest = 0;
    for (const Level &l : frames())
    {
        after << qMakePair(l.a, l.b);
        brightest = qMax(brightest, l.a);
    }
    QVERIFY2(brightest <= rest + 1, qPrintable(QStringLiteral("played again on Back: %1").arg(said(after))));
    QCOMPARE(after.last().first, rest);
    // Its own cue plays it.
    QCOMPARE(run(ShowControl::Back), one);
    m_show->wait(1000);
    brightest = 0;
    for (const Level &l : frames())
        brightest = qMax(brightest, l.a);
    QVERIFY(brightest > 200);
}

/*****************************************************************************
 * Fade and stop
 *****************************************************************************/

void EffectEnds_Test::fadeAndStopFadesWhatAnEffectHolds_data()
{
    QTest::addColumn<int>("out");
    QTest::addColumn<bool>("hit");
    QTest::newRow("an effect, the cue goes at once") << 0 << false;
    QTest::newRow("an effect, the cue takes 4 s") << 4000 << false;
    QTest::newRow("an override hit") << 0 << true;
}

/* The review of 0.7 (2026-12-29): the effect let go of at once (or over the
   cue's Out), and the look it held down shone through and faded from there.
   An override hit covers a look the same way. */
void EffectEnds_Test::fadeAndStopFadesWhatAnEffectHolds()
{
    QFETCH(int, out);
    QFETCH(bool, hit);
    ShowTreeController *st = m_doc->showTree();
    // A breath that has ended low, over a Full look on par 2.
    const QLCPalette *effect = breathe(1, 0.2, 1.0, 5.0);
    const quint32 cue = st->addCue(m_list, -1, "Held low");
    const quint32 full = layer(cue, 1, m_full);
    if (!hit)
        QVERIFY(st->setLayerLook(cue, full, st->lookForPalette(effect->id())));
    QLCPalette *low = new QLCPalette(QLCPalette::Dimmer, m_doc);
    low->setValue(50);
    m_doc->addPalette(low);
    const quint32 dip = st->addHit(ShowTree::HitScope::Cue, cue, "Dip");
    layer(dip, 1, low);
    QVERIFY(st->setHitsOverride({ dip }, true));
    // The strip: a plain look, on its own.
    ShowTree::Target t;
    t.groups << m_strips;
    QLCPalette *white = new QLCPalette(QLCPalette::Color, m_doc);
    white->setValue(QStringLiteral("#ffffff"));
    m_doc->addPalette(white);
    QVERIFY(st->setLayerLook(cue, st->addLayer(cue, t), st->lookForPalette(white->id())));
    ShowTree::Cue c = *st->cue(cue);
    c.fadeOut = uint(out);
    QVERIFY(st->setCue(c));

    m_doc->setMode(Doc::Operate);
    QCOMPARE(go(), cue);
    if (hit)
    {
        st->holdHit(dip, "test");
        m_doc->function(st->lookFunction(dip))->start(m_doc->masterTimer(), FunctionParent::controlMap());
    }
    m_show->wait(1000);
    const Level held = frames().last();
    QVERIFY2(held.b > 40 && held.b < 60, qPrintable(QString::number(held.b)));
    QCOMPARE(held.strip, 255);

    m_show->ticking([this]() { FixtureRest::stopAll(m_doc, 1000); });
    m_show->wait(1100);
    const QList<Level> fade = frames();
    QList<QPair<int, int> > sent;
    for (const Level &l : fade)
        sent << qMakePair(l.b, l.strip);
    const QByteArray levels = said(sent).toUtf8();
    int was = held.b, wasStrip = held.strip, between = 0;
    for (const Level &l : fade)
    {
        QVERIFY2(l.b <= was, levels);
        QVERIFY2(l.strip <= wasStrip, levels);
        between += l.b > 0 && l.b < held.b ? 1 : 0;
        was = l.b;
        wasStrip = l.strip;
    }
    // Out, both, and not at once.
    QVERIFY2(was == 0 && wasStrip == 0, levels);
    QVERIFY2(between > 30, levels);
    QVERIFY(!m_doc->effectScriptRunner()->isPlaying(effect->id()));
}

void EffectEnds_Test::aFadeAndStopIsTakenOverOrCut_data()
{
    QTest::addColumn<bool>("go");
    QTest::newRow("GO") << true;
    QTest::newRow("STOP ALL") << false;
}

void EffectEnds_Test::aFadeAndStopIsTakenOverOrCut()
{
    QFETCH(bool, go);
    ShowTreeController *st = m_doc->showTree();
    const QLCPalette *effect = breathe(0, 0.4, 1.0, 1.0);
    const quint32 cue = st->addCue(m_list, -1, "Breathing");
    layer(cue, 0, effect);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(this->go(), cue);
    m_show->ticking([this]() { FixtureRest::stopAll(m_doc, 4000); });
    m_show->wait(400);
    int level = frames().last().a;
    QVERIFY2(level > 20, qPrintable(QString::number(level)));

    if (go)
    {
        // The same cue again, as after any stop: its effect plays.
        QCOMPARE(this->go(), cue);
        QVERIFY(m_doc->effectScriptRunner()->isPlaying(effect->id()));
        m_show->wait(4500);
        frames();
        m_show->wait(1000);
        int low = 255, high = 0;
        for (const Level &l : frames())
        {
            low = qMin(low, l.a);
            high = qMax(high, l.a);
        }
        QVERIFY2(low > 90 && low < 130 && high > 240, qPrintable(QStringLiteral("%1 to %2").arg(low).arg(high)));
        return;
    }
    m_doc->outputRuleKeeper()->emergencyStop();
    m_show->wait(40);
    frames();
    m_show->wait(200);
    for (const Level &l : frames())
        QCOMPARE(l.a, 0);
}

/*****************************************************************************
 * STOP ALL
 *****************************************************************************/

/*****************************************************************************
 * A finished production
 *****************************************************************************/

void EffectEnds_Test::aFinishedProductionLetsGo_data()
{
    QTest::addColumn<int>("left");          // cues A still has to go to
    QTest::addColumn<bool>("subCue");       // a sub-cue on Sub GO left in its last
    QTest::addColumn<bool>("under");        // B is under way already
    QTest::addColumn<bool>("goes");
    QTest::newRow("on its last cue") << 0 << false << false << true;
    QTest::newRow("a cue to go") << 1 << false << false << false;
    QTest::newRow("a sub-cue to go") << 0 << true << false << false;
    QTest::newRow("not the next one's first GO") << 0 << false << true << false;
}

/* The owner's pick (2026-12-30): production A held its last cue at full
   under production B, and Run showed only B. */
void EffectEnds_Test::aFinishedProductionLetsGo()
{
    QFETCH(int, left);
    QFETCH(bool, subCue);
    QFETCH(bool, under);
    QFETCH(bool, goes);
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    const quint32 listA = m_list;
    layer(st->addCue(listA, -1, "One"), 0, m_full);
    const quint32 two = st->addCue(listA, 0, "Two");
    layer(two, 0, m_full);
    if (subCue)
        QVERIFY(st->addSubCue(two, "Then") != ShowTree::invalidId());
    if (left > 0)
        layer(st->addCue(listA, 1, "Three"), 0, m_full);
    const quint32 listB = st->addCueList(st->addProduction("Next"), "Main");
    layer(st->addCue(listB, -1, "One"), 1, m_full);
    layer(st->addCue(listB, 0, "Two"), 1, m_full);
    layer(st->addCue(listB, 1, "Three"), 1, m_full);
    const Function *a = m_doc->function(st->cueList(listA)->chaser);
    const Function *b = m_doc->function(st->cueList(listB)->chaser);
    m_doc->setMode(Doc::Operate);
    if (under)
    {
        m_list = listB;
        go();
        m_list = listA;
    }
    go();
    go();
    QCOMPARE(st->runningCue(listA), two);
    QCOMPARE(frames().constLast().a, 255);

    QStringList lines;
    QList<quint32> stopped;
    connect(sc, &ShowControl::commandHandled, this, [&lines](const QString &line, bool) { lines << line; });
    connect(sc, &ShowControl::cueListStopped, this, [&stopped](quint32 id) { stopped << id; });
    m_list = listB;
    go();
    m_show->wait(500);
    const QList<Level> levels = frames();
    QCOMPARE(b->isRunning(), true);
    QCOMPARE(a->isRunning(), !goes);
    QCOMPARE(levels.constLast().a, goes ? 0 : 255);
    QCOMPARE(levels.constLast().b, 255);
    QCOMPARE(lines.constLast().contains("lets go"), goes);
    QCOMPARE(stopped, goes ? QList<quint32>{ a->id() } : QList<quint32>());
    if (!goes)
        return;
    // Over, not stopped part-way: played again it starts from the top, with
    // nothing for timecode to wait for.
    QCOMPARE(sc->standbyStep(qobject_cast<const Chaser *>(a)), 0);
    QVERIFY(!sc->timecodeWaits(a->id()));
}

void EffectEnds_Test::stopAllCutsAnEffectOnEveryLayer_data()
{
    QTest::addColumn<int>("layers");
    QTest::newRow("one layer") << 1;
    QTest::newRow("two layers") << 2;
}

/* The review of 0.7 (2026-12-29): one effect on two layers has one engine
   for both, and STOP ALL let go of the first layer only -- so the engine ran
   on over the cue's Out, the lights still breathing. */
void EffectEnds_Test::stopAllCutsAnEffectOnEveryLayer()
{
    QFETCH(int, layers);
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = st->addCue(m_list, -1, "Breathing");
    const QLCPalette *effect = breathe(0, 0.4, 1.0, 1.0);
    if (layers == 1)
        layer(cue, -1, effect);
    else
        for (int i = 0; i < layers; ++i)
            layer(cue, i, effect);
    ShowTree::Cue c = *st->cue(cue);
    c.fadeOut = 5000;
    QVERIFY(st->setCue(c));

    m_doc->setMode(Doc::Operate);
    QCOMPARE(go(), cue);
    m_show->wait(1000);
    const QList<Level> up = frames();
    QVERIFY2(!up.isEmpty() && up.last().a > 90 && up.last().b > 90, "the effect isn't on both lights");
    QVERIFY(m_doc->effectScriptRunner()->isPlaying(effect->id()));

    m_doc->outputRuleKeeper()->emergencyStop();
    QVERIFY2(!m_doc->effectScriptRunner()->isPlaying(effect->id()), "the effect plays on after STOP ALL");
    m_show->wait(40);
    frames();
    m_show->wait(1000);
    QList<QPair<int, int> > after;
    int brightest = 0;
    for (const Level &l : frames())
    {
        after << qMakePair(l.a, l.b);
        brightest = qMax(brightest, qMax(l.a, l.b));
    }
    QVERIFY2(brightest == 0, qPrintable(QStringLiteral("still lit after STOP ALL: %1").arg(said(after))));
}

QTEST_GUILESS_MAIN(EffectEnds_Test)
