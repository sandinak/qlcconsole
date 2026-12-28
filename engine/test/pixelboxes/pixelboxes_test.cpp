/*
  Q Light Controller Plus
  pixelboxes_test.cpp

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

#include <QRegularExpression>
#include <QElapsedTimer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QScopeGuard>
#include <QtTest>
#include <thread>
#include <QFile>
#include <QDir>

#include "pixelboxes_test.h"
#include "showtreecontroller.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "showcontrol.h"
#include "showtreemodel.h"
#include "qlcpalette.h"
#include "spreadlayer.h"
#include "effectruns.h"
#include "effectscriptrunner.h"
#include "effectinstance.h"
#include "universe.h"
#include "qlcfile.h"
#include "fixture.h"
#include "collection.h"
#include "scene.h"
#include "doc.h"

#include "resource_paths.h"

using namespace ShowTree;

namespace
{
const QString kClassroom = QStringLiteral(COURSE_DIR) + QStringLiteral("/shows/ShowChoir-Classroom.qlcc");
const QString kScripts = QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("effectscripts/");
/* At most this many samples of what plays: a test stops sampling once it
   has seen what it looks for, so a loaded machine just takes longer. */
const int kSamples = 50;

Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

} // namespace

void PixelBoxes_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));

    // The show's own definitions (the XL-450, the two-arm beam ...), as the
    // app reads them from it -- in memory only, nothing written anywhere.
    QFile f(kClassroom);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    static const QRegularExpression cdata(QStringLiteral("<FixtureDefinition [^>]*><!\\[CDATA\\[(.*?)\\]\\]>"),
                                          QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator it = cdata.globalMatch(text);
    int defs = 0;
    while (it.hasNext())
    {
        QLCFixtureDef *def = new QLCFixtureDef();
        QVERIFY(def->loadXMLData(it.next().captured(1).toUtf8()));
        m_doc->fixtureDefCache()->addFixtureDef(def);
        ++defs;
    }
    QCOMPARE(defs, 5);

    // Its thirteen universes (the app reads them before the engine).
    while (m_doc->inputOutputMap()->universesCount() < 13)
        QVERIFY(m_doc->inputOutputMap()->addUniverse());

    QXmlStreamReader *xml = QLCFile::getXMLReader(kClassroom);
    QVERIFY(xml != nullptr);
    while (!xml->atEnd())
        if (xml->readNext() == QXmlStreamReader::DTD)
            break;
    QVERIFY(xml->readNextStartElement());
    while (xml->readNextStartElement())
    {
        if (xml->name() == QLatin1String("Engine"))
            m_doc->loadXML(*xml, false);
        else
            xml->skipCurrentElement();
    }
    QLCFile::releaseXMLReader(xml);
    QVERIFY(fixture("SR Truss Wash 1") != nullptr);
    m_doc->inputOutputMap()->startUniverses();
    m_doc->masterTimer()->start();
}

void PixelBoxes_Test::cleanup()
{
    if (m_byHand)                   // centreOutBreathe() took the frames over
        m_doc->masterTimer()->start();
    m_byHand = false;
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    run(40);
    m_doc->masterTimer()->stop();
    delete m_doc;
    m_doc = nullptr;
}

quint32 PixelBoxes_Test::group(const QString &name) const
{
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == name)
            return g->id();
    return FixtureGroup::invalidId();
}

Fixture *PixelBoxes_Test::fixture(const QString &name) const
{
    for (Fixture *fx : m_doc->fixtures())
        if (fx->name() == name)
            return fx;
    return nullptr;
}

quint32 PixelBoxes_Test::palette(const QString &name) const
{
    for (QLCPalette *p : m_doc->palettes())
        if (p->name() == name)
            return p->id();
    return QLCPalette::invalidId();
}

quint32 PixelBoxes_Test::effect(const QString &script, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, m_doc);
    p->setName(name);
    p->setScriptPath(kScripts + script);
    m_doc->addPalette(p);
    return p->id();
}

quint32 PixelBoxes_Test::oneCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Course"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Main"));
    st->setCurrentProduction(prod);
    return m_cue = st->addCue(list, -1, QStringLiteral("One"));
}

void PixelBoxes_Test::go()
{
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
}

bool PixelBoxes_Test::reopenTree()
{
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        m_doc->showTree()->saveXML(&w);
        w.writeEndDocument();
    }
    QXmlStreamReader r(xml);
    while (!r.atEnd())
        if (r.readNextStartElement() && r.name() == KXMLQLCShowTree)
            return m_doc->showTree()->loadXML(r);
    return false;
}

/* @a ms of show time: the master timer on its own thread and the
   effects on the event loop, as the app runs them. */
void PixelBoxes_Test::run(int ms)
{
    QTest::qWait(ms);
}

void PixelBoxes_Test::frame()
{
    m_doc->masterTimer()->timerTick();
    QList<Universe *> us = m_doc->inputOutputMap()->claimUniverses();
    for (Universe *u : us)
        u->processFaders();
    m_doc->inputOutputMap()->releaseUniverses(false);
}

/* The instance's clock is pinned with setOffStageClock(), the one hook on
   it: off the stage it plays as if its scene were up, which it is here
   (no fade, no transition), so what it writes is what the stage plays. */
void PixelBoxes_Test::frameAt(EffectInstance *inst, qint64 ms)
{
    inst->setOffStageClock(ms);
    m_doc->effectScriptRunner()->slotTick();
    frame();
}

QByteArray PixelBoxes_Test::sends(const QString &name, int from, int n) const
{
    Fixture *fx = fixture(name);
    if (fx == nullptr)
        return QByteArray();
    QList<Universe *> us = m_doc->inputOutputMap()->claimUniverses();
    const QByteArray v = us.at(int(fx->universe()))->preGMValues().mid(int(fx->address()) + from, n);
    m_doc->inputOutputMap()->releaseUniverses(false);
    return v;
}

/****************************************************************************
 * Scoped hits (sch, Q154): a one-shot in a hit under a cue
 ****************************************************************************/

/* Branson's use: a Breathe, Runs: Once, in a hit that lives under a cue,
   fired from a VC button while that cue is live. Each fire breathes from
   its floor afresh -- Toggle on again after it finished, and after the
   cue was left (the hit let go as its place ended) and come back to. The
   button starts and stops the hit's Collection; that is done here. */
void PixelBoxes_Test::aOnceBreatheInACuesHitBreathesEachFire()
{
    const int topRed = 0;               // the step tops' first pixel (White lights its RGB)
    const int twenty = 51;              // 20%: the breathe's floor is 5% of it
    ShowTreeController *st = m_doc->showTree();
    QLCPalette *p20 = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p20->setName(QStringLiteral("Sch 20%"));
    p20->setValue(twenty);
    m_doc->addPalette(p20);
    const quint32 fx = effect(QStringLiteral("dimmer-phaser.js"), QStringLiteral("Sch Breathe"));
    QLCPalette *b = m_doc->palette(fx);
    b->setEffectParamValue(QStringLiteral("waveform"), 0);
    b->setEffectParamValue(QStringLiteral("rate"), 1.0);            // one 1 s breath
    b->setEffectParamValue(QStringLiteral("minDim"), 0.05);
    b->setEffectParamValue(QStringLiteral("maxDim"), 1.0);
    b->setEffectParamValue(QStringLiteral("spread"), 0);
    b->setEffectParamValue(QStringLiteral("__runs"), 1);            // Runs: Once
    const quint32 cue = oneCue();
    const quint32 list = st->listOfCue(cue)->id;
    st->addCue(list, 0, QStringLiteral("Two"));
    const quint32 hit = st->addHit(HitScope::Cue, cue, QStringLiteral("Breathe hit"));
    QVERIFY(hit != invalidId());
    const quint32 layer = st->addLayer(hit, groupTarget(group("StepTops")));
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(palette("White"))));
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(p20->id())));
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(fx)));
    Function *coll = m_doc->function(st->lookFunction(hit));
    QVERIFY(coll != nullptr);
    auto top = [&]() { return int(uchar(sends("US Step 1 Top SR", topRed, 1).at(0))); };
    /* One fire: where it is at the start, mid-breath and after its breath.
       Mid-breath is waited for (the breath rising past half of 20%), and
       "after" is read a full breath past that, not at set times: the
       universe is written a frame or more after the effect plays, and
       GitHub's coverage runner (2026-11-29) read the second fire's hit
       still on its floor at 100 ms (0 33 3 against 3 50 3). A hit that
       doesn't breathe again never rises; a hit that never lets go isn't
       on its floor after. */
    auto fire = [&]() {
        QList<int> v;
        coll->start(m_doc->masterTimer(), FunctionParent::master());
        v << top();
        QElapsedTimer since;
        since.start();
        int mid = 0;
        while (mid <= twenty / 2 && since.elapsed() < 20000)
        {
            run(20);
            mid = qMax(mid, top());
        }
        v << mid;
        run(1100);                                  // the one breath (1 s) is over
        v << top();
        coll->stop(FunctionParent::master());
        run(150);
        return v;
    };
    // Each fire breathes as the first did: none starts "done". After the breath,
    // give or take the timer's jitter under load.
    auto same = [](const QList<int> &a, const QList<int> &b) {
        return b.at(1) > twenty / 2 && qAbs(a.at(2) - b.at(2)) <= 16;
    };
    go();                                           // cue One live: armed
    run(200);
    QVERIFY(st->isHitArmed(hit));
    const QList<int> first = fire();
    auto text = [](const QList<int> &v) {
        QStringList t;
        for (int x : v)
            t << QString::number(x);
        return t.join(QLatin1Char(' '));
    };
    // It breathes: up mid-breath from where it started.
    QVERIFY2(first.at(1) > twenty / 2 && first.at(1) > first.at(0), qPrintable(text(first)));
    const QList<int> again = fire();
    QVERIFY2(same(first, again), qPrintable(text(first) + " / again " + text(again)));
    // The cue left (disarmed: the button lets it go) and come back to.
    go();
    run(200);
    QVERIFY(!st->isHitArmed(hit));
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Back, QString(), QString() }));
    run(200);
    QVERIFY(st->isHitArmed(hit));
    const QList<int> rearmed = fire();
    QVERIFY2(same(first, rearmed), qPrintable(text(first) + " / re-armed " + text(rearmed)));
}

/****************************************************************************
 * #15: the truss boxes' white pixels
 ****************************************************************************/

/* The XL-450's 30 white pixels (channels 135-164) light from a look on
   TrussW-W, on the whole Trusses group, with or without a dimmer, scaled
   by it -- and a colour with no white in it leaves them dark. */
void PixelBoxes_Test::whitePixelsLightFromALook_data()
{
    QTest::addColumn<QString>("group");
    QTest::addColumn<QStringList>("looks");
    QTest::addColumn<int>("white");
    QTest::addColumn<int>("red");       // pixel 1's red: the RGB pixels
    QTest::newRow("White and Full") << "TrussW-W" << QStringList({ "White", "Full" }) << 255 << 0;
    QTest::newRow("White and Half") << "TrussW-W" << QStringList({ "White", "Half" }) << 128 << 0;
    QTest::newRow("Trusses colour White") << "Trusses" << QStringList({ "White" }) << 255 << 255;
    QTest::newRow("Warm White") << "TrussW-W" << QStringList({ "Warm White", "Full" }) << 0x82 << 0;
    QTest::newRow("Red") << "Trusses" << QStringList({ "Red", "Full" }) << 0 << 255;
    // decided: no dimmer, so the colour is the light -- as on the RGB pixels.
    QTest::newRow("Full alone") << "Trusses" << QStringList({ "Full" }) << 0 << 0;
}

void PixelBoxes_Test::whitePixelsLightFromALook()
{
    QFETCH(QString, group);
    QFETCH(QStringList, looks);
    QFETCH(int, white);
    QFETCH(int, red);
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = oneCue();
    const quint32 layer = st->addLayer(cue, groupTarget(this->group(group)));
    for (const QString &l : looks)
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette(l))));
    go();
    run(200);
    const QByteArray w = sends("SR Truss Wash 1", 135, 30);
    for (char c : w)
        QCOMPARE(int(uchar(c)), white);
    QCOMPARE(int(uchar(sends("SR Truss Wash 1", 0, 1).at(0))), red);
}

/****************************************************************************
 * #17: effects on the truss pixel boxes
 ****************************************************************************/

/* What one channel of each named fixture does over @a ms: how many
   different values it took. */
static int distinct(const QList<QByteArray> &samples, int at)
{
    QSet<int> seen;
    for (const QByteArray &s : samples)
        if (at < s.size())
            seen.insert(uchar(s.at(at)));
    return seen.size();
}

void PixelBoxes_Test::dimmerEffectsMoveThePixelBoxes_data()
{
    QTest::addColumn<QString>("script");
    QTest::addColumn<QString>("group");
    QTest::addColumn<QString>("fixture");
    QTest::newRow("Sparkle") << QStringLiteral("sparkle.js") << "TrussW-RGB" << "SR Truss Wash 1";
    QTest::newRow("Dimmer Phaser") << QStringLiteral("dimmer-phaser.js") << "TrussW-RGB" << "SR Truss Wash 1";
    QTest::newRow("Phaser on the step tops") << QStringLiteral("dimmer-phaser.js") << "StepTops" << "US Step 1 Top SR";
}

void PixelBoxes_Test::dimmerEffectsMoveThePixelBoxes()
{
    QFETCH(QString, script);
    QFETCH(QString, group);
    QFETCH(QString, fixture);
    ShowTreeController *st = m_doc->showTree();
    const quint32 fx = effect(script, script);
    const quint32 cue = oneCue();
    const quint32 layer = st->addLayer(cue, groupTarget(this->group(group)));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Blue"))));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Full"))));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(fx)));
    go();
    // Sampled until enough has moved (a loaded machine ticks less often).
    QList<QByteArray> samples;
    int moving = 0;
    for (int i = 0; i < kSamples && moving < 3; ++i)
    {
        run(60);
        samples << sends(fixture, 0, 135);
        moving = 0;
        for (int px = 0; px < 45; ++px)
            if (distinct(samples, px * 3 + 2) > 2)
                ++moving;
    }
    QVERIFY2(moving >= 3, qPrintable(QString("%1 blue pixels moved; last %2")
                                     .arg(moving).arg(QString::fromLatin1(samples.last().toHex(' ')))));
    // Never another colour: only the blue moves.
    for (const QByteArray &s : samples)
        QCOMPARE(int(uchar(s.at(0))), 0);
}

/* Two layers, the same effect palette on each, or one effect on the cue:
   the boxes and the step tops both move. */
void PixelBoxes_Test::oneEffectOverSeveralLayersMovesThePixelBoxes()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 fx = effect(QStringLiteral("dimmer-phaser.js"), QStringLiteral("Phaser"));
    const quint32 cue = oneCue();
    for (const QString &g : { QStringLiteral("TrussW-RGB"), QStringLiteral("StepTops") })
    {
        const quint32 layer = st->addLayer(cue, groupTarget(group(g)));
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Blue"))));
        // Each layer's own level: the boxes at Full, the step tops at 25%.
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette(g == "StepTops" ? "25%" : "Full"))));
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(fx)));
    }
    go();
    QList<QByteArray> box, top;
    int topMoving = 0;
    for (int i = 0; i < kSamples && (topMoving == 0 || distinct(box, 2) <= 2 || i < 12); ++i)
    {
        run(60);
        box << sends("SR Truss Wash 1", 0, 3);
        top << sends("US Step 1 Top SR", 0, 64);
        topMoving = 0;
        for (int c = 0; c < 64; ++c)
            if (distinct(top, c) > 2)
                ++topMoving;
    }
    QVERIFY2(distinct(box, 2) > 2, qPrintable(QString::fromLatin1(box.last().toHex(' '))));
    QVERIFY2(topMoving > 0, qPrintable(QString::fromLatin1(top.last().toHex(' '))));
    // Each dimmed from its own layer's level.
    int boxTop = 0, stepTop = 0;
    for (const QByteArray &b : box)
        boxTop = qMax(boxTop, int(uchar(b.at(2))));
    for (const QByteArray &t : top)
        stepTop = qMax(stepTop, int(uchar(t.at(2))));
    QVERIFY2(boxTop > 200, qPrintable(QString::number(boxTop)));
    QVERIFY2(stepTop > 0 && stepTop <= 70, qPrintable(QString::number(stepTop)));
}

void PixelBoxes_Test::aCueWideEffectMovesThePixelBoxes()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 fx = effect(QStringLiteral("dimmer-phaser.js"), QStringLiteral("Phaser"));
    const quint32 cue = oneCue();
    for (const QString &g : { QStringLiteral("TrussW-RGB"), QStringLiteral("StepTops") })
    {
        const quint32 layer = st->addLayer(cue, groupTarget(group(g)));
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Blue"))));
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Full"))));
    }
    QVERIFY(st->setCueLook(cue, st->lookForPalette(fx)));
    go();
    QList<QByteArray> box, top;
    int topMoving = 0;
    for (int i = 0; i < kSamples && (topMoving == 0 || distinct(box, 2) <= 2 || i < 12); ++i)
    {
        run(60);
        box << sends("SR Truss Wash 1", 0, 3);
        top << sends("US Step 1 Top SR", 0, 64);
        topMoving = 0;
        for (int c = 0; c < 64; ++c)
            if (distinct(top, c) > 2)
                ++topMoving;
    }
    QVERIFY2(distinct(box, 2) > 2, qPrintable(QString::fromLatin1(box.last().toHex(' '))));
    QVERIFY2(topMoving > 0, qPrintable(QString::fromLatin1(top.last().toHex(' '))));
}

/* A Colour Chase's speed is in fixtures a second: over the four truss
   boxes (180 pixels) at 3 a second, the band is on another box within
   a second -- not a pixel or two further on. */
void PixelBoxes_Test::aColourChaseRunsAtItsSpeedOverPixelBoxes()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 fx = effect(QStringLiteral("color-chase.js"), QStringLiteral("Chase"));
    const quint32 cue = oneCue();
    const quint32 layer = st->addLayer(cue, groupTarget(group("TrussW-RGB")));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(fx)));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Full"))));
    go();
    const QStringList boxes = { "SR Truss Wash 1", "SR Truss Wash 2", "SL Truss Wash 1", "SL Truss Wash 2" };
    QSet<QString> lead;
    for (int i = 0; i < kSamples && lead.size() < 3; ++i)
    {
        run(100);
        QString best;
        int bestSum = 0;
        for (const QString &b : boxes)
        {
            int sum = 0;
            for (char c : sends(b, 0, 135))
                sum += uchar(c);
            if (sum > bestSum)
            {
                bestSum = sum;
                best = b;
            }
        }
        if (!best.isEmpty())
            lead.insert(best);
    }
    QVERIFY2(lead.size() >= 3, qPrintable(QStringList(lead.values()).join(", ")));
}

/****************************************************************************
 * #20: the upstage beams on a line
 ****************************************************************************/

/* Aimed at the Riser Line (on the risers, lower than the beams' heads)
   the eight two-arm beams standing on the deck tilt up to the people on
   it: neither arm is left at tilt 0, level, out over the house -- and they
   fan, each to its own point. */
void PixelBoxes_Test::beamsAimedAtALineTiltUp()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = oneCue();
    const quint32 layer = st->addLayer(cue, groupTarget(group("USTs")));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Aim Riser Line"))));
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(palette("Full"))));
    go();
    run(200);
    QSet<int> pans;
    for (int i = 1; i <= 8; ++i)
    {
        const QByteArray v = sends(QStringLiteral("UST %1").arg(i), 0, 5);
        QVERIFY2(uchar(v.at(2)) != 0 && uchar(v.at(3)) != 0,
                 qPrintable(QString("UST %1: %2").arg(i).arg(QString::fromLatin1(v.toHex(' ')))));
        pans.insert(uchar(v.at(0)));
    }
    QVERIFY2(pans.size() >= 4, qPrintable(QString::number(pans.size())));
}

/****************************************************************************
 * A Breathe on the step tops (build 2593): White, 20%, Breathe, Once
 ****************************************************************************/

/* The step tops' white pixels (channels 48-63) and the 20% they are at:
   the breathe's floor is its minDim of that, 5% of 51. */
static const int kTopWhite = 48;
static const int kTwentyPercent = 51;

bool PixelBoxes_Test::breatheOnTheStepTops(double rate, int runs)
{
    ShowTreeController *st = m_doc->showTree();
    QLCPalette *twenty = new QLCPalette(QLCPalette::Dimmer, m_doc);
    twenty->setName(QStringLiteral("20%"));
    twenty->setValue(kTwentyPercent);
    m_doc->addPalette(twenty);
    const quint32 fx = effect(QStringLiteral("dimmer-phaser.js"), QStringLiteral("Breathe"));
    QLCPalette *b = m_doc->palette(fx);
    // resources/effectpresets/Breathe.json
    b->setEffectParamValue(QStringLiteral("waveform"), 0);
    b->setEffectParamValue(QStringLiteral("rate"), rate);
    b->setEffectParamValue(QStringLiteral("minDim"), 0.05);
    b->setEffectParamValue(QStringLiteral("maxDim"), 1.0);
    b->setEffectParamValue(QStringLiteral("spread"), 0);
    if (runs > 0)
        b->setEffectParamValue(EffectRuns::runsKey(), runs);
    const quint32 cue = oneCue();
    const quint32 layer = st->addLayer(cue, groupTarget(group("StepTops")));
    return st->setLayerLook(cue, layer, st->lookForPalette(palette("White")))
        && st->setLayerLook(cue, layer, st->lookForPalette(twenty->id()))
        && st->setLayerLook(cue, layer, st->lookForPalette(fx));
}

/* From the first frame it lights, the breathe is at its floor and rises:
   the look's 20% never shows on its own first (it flashed bright, then
   started the cycle). Sampled as fast as the event loop turns. */
void PixelBoxes_Test::aBreatheStartsAtItsFloor()
{
    QVERIFY(breatheOnTheStepTops(0.2, 0));
    go();
    QElapsedTimer t;
    t.start();
    QList<int> seen;
    // A breath of 5 s: in its first 400 ms it is under 10% of its swing.
    while (t.elapsed() < 400)
    {
        QTest::qWait(2);
        // its white pixel and its first RGB pixel's red: both breathe
        seen << int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)))
             << int(uchar(sends("US Step 1 Top SR", 0, 1).at(0)));
    }
    int most = 0;
    for (int v : seen)
        most = qMax(most, v);
    QString all;
    for (int v : seen)
        all += QString::number(v) + QLatin1Char(' ');
    QVERIFY2(most <= kTwentyPercent / 4, qPrintable(all));
    // Lit, white and red both: its floor is 5% of the 20%, not black
    QVERIFY2(seen.at(seen.size() - 2) > 0 && seen.last() > 0, qPrintable(all));
}

void PixelBoxes_Test::aBreatheOnceEndsOnItsFloor_data()
{
    QTest::addColumn<double>("rate");
    QTest::addColumn<int>("runs");
    // 1.25 s a breath: the old run (the effect's own 2 s) ended mid-breath
    QTest::newRow("Once, 1.25 s") << 0.8 << 1;
    QTest::newRow("3 times, 0.6 s") << 1.0 / 0.6 << 3;
}

/* Once (or N times) is whole breaths: it ends where a breath ends, on
   its floor, and holds there -- not wherever a set time cut it off. */
void PixelBoxes_Test::aBreatheOnceEndsOnItsFloor()
{
    QFETCH(double, rate);
    QFETCH(int, runs);
    QVERIFY(breatheOnTheStepTops(rate, runs));
    go();
    const int ms = int(1000.0 * runs / rate);
    QElapsedTimer t;
    t.start();
    int top = 0;
    while (t.elapsed() < ms - 100)
    {
        QTest::qWait(10);
        top = qMax(top, int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0))));
    }
    // It breathed: up to the look's 20%
    QVERIFY2(top >= kTwentyPercent - 3, qPrintable(QString::number(top)));
    run(ms / 2 + 300);
    const int floor = qRound(kTwentyPercent * 0.05);
    const int end = int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)));
    QVERIFY2(qAbs(end - floor) <= 1, qPrintable(QString("ended on %1, floor %2").arg(end).arg(floor)));
    // ...and holds there
    run(300);
    QCOMPARE(int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0))), end);
}

/* Looping, then set to Once while it plays (the Look Editor's Runs): the
   run starts again, one breath from its floor, and holds there. Played on
   a clock of the test's, frame by frame (the master timer stopped, its
   ticks by hand): a read at a set wall time trailed the breath on a busy
   host -- the universe is written a frame or more after the effect plays,
   and a slow runner (GitHub's macOS, 2026-11-14) read the floor the new
   breath starts on as the one it ends on. */
void PixelBoxes_Test::aBreatheSetToOncePlaysItAgain()
{
    m_doc->masterTimer()->stop();                   // frames by hand from here
    const auto timerAgain = qScopeGuard([this]() { m_doc->masterTimer()->start(); });
    QVERIFY(breatheOnTheStepTops(1.0, 0));
    const quint32 fx = palette(QStringLiteral("Breathe"));
    QLCPalette *b = m_doc->palette(fx);
    QVERIFY(b != nullptr);
    go();
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    EffectInstance *inst = nullptr;
    for (int i = 0; i < 50 && inst == nullptr; ++i)
    {
        frame();
        inst = runner->instanceForPalette(fx);
    }
    QVERIFY(inst != nullptr);
    const auto now = [this]() { return int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0))); };
    const int floor = qRound(kTwentyPercent * 0.05);

    // Well into its second breath (1 s each), on its way down
    for (qint64 ms = 0; ms <= 1700; ms += 20)
        frameAt(inst, ms);
    const int atEdit = now();
    QVERIFY2(atEdit > floor + 3 && atEdit < kTwentyPercent - 3, qPrintable(QString::number(atEdit)));

    b->setEffectParamValue(EffectRuns::runsKey(), 1);
    runner->updateEffectParams(b->id());
    QCOMPARE(runner->instanceForPalette(fx), inst);  // the same run, played again
    // The edit started its run again, its clock with it: 0 is that start
    frameAt(inst, 0);
    QVERIFY2(qAbs(now() - floor) <= 1, qPrintable(QString::number(now())));

    // Not cut off: a whole breath again, up to the look's 20% (at the edit
    // it was on its way down, and a cut-off run froze there or dropped)
    int top = 0;
    for (qint64 ms = 20; ms <= 1000; ms += 20)
    {
        frameAt(inst, ms);
        top = qMax(top, now());
    }
    QVERIFY2(top >= kTwentyPercent - 3, qPrintable(QString::number(top)));
    // ...ending on its floor
    QVERIFY2(qAbs(now() - floor) <= 1, qPrintable(QString::number(now())));
    // ...and holding there: a loop would be well up its next breath by now
    for (qint64 ms = 1020; ms <= 1600; ms += 20)
        frameAt(inst, ms);
    QVERIFY2(qAbs(now() - floor) <= 1, qPrintable(QString::number(now())));
}

/* The same Once breathe in three cues in a row, the cue copied in place
   (one effect palette, one engine): each GO breathes again -- not only the
   first, the others left on the first's held floor. */
void PixelBoxes_Test::aOnceBreatheInEachOfThreeCopiedCues()
{
    QVERIFY(breatheOnTheStepTops(1.0, 1));          // one 1 s breath
    ShowTreeController *st = m_doc->showTree();
    const quint32 first = m_cue;
    QVERIFY(st->duplicateCue(first) != 0);
    QVERIFY(st->duplicateCue(first) != 0);
    for (int cue = 1; cue <= 3; ++cue)
    {
        go();
        run(500);                                   // mid-breath: near its top
        const int mid = int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)));
        QVERIFY2(mid > kTwentyPercent / 2, qPrintable(QString("cue %1: %2").arg(cue).arg(mid)));
        run(900);                                   // done: on its floor
        const int end = int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)));
        QVERIFY2(qAbs(end - qRound(kTwentyPercent * 0.05)) <= 1,
                 qPrintable(QString("cue %1 ended on %2").arg(cue).arg(end)));
    }
}

/* A hit (a collection fired from a button) carrying the same Once breathe
   as the running cue: started, stopped and started again, it breathes
   each time -- though the cue's scene keeps the effect's engine going. */
void PixelBoxes_Test::aOnceBreatheInAHitFiredAgain()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(breatheOnTheStepTops(1.0, 1));
    quint32 breathe = palette(QStringLiteral("Breathe"));
    // The cue's layer: the truss boxes, with the breathe
    const quint32 layer = st->addLayer(m_cue, groupTarget(group("TrussW-RGB")));
    QVERIFY(st->setLayerLook(m_cue, layer, st->lookForPalette(palette("White"))));
    QVERIFY(st->setLayerLook(m_cue, layer, st->lookForPalette(breathe)));
    // The hit: the step tops, White, 20%, the same breathe
    Scene *hitScene = new Scene(m_doc);
    hitScene->setName(QStringLiteral("Hit"));
    QVERIFY(m_doc->addFunction(hitScene));
    hitScene->addFixtureGroup(group("StepTops"));
    hitScene->addPalette(palette("White"));
    hitScene->addPalette(palette("20%"));
    hitScene->addPalette(breathe);
    Collection *hit = new Collection(m_doc);
    QVERIFY(m_doc->addFunction(hit));
    QVERIFY(hit->addFunction(hitScene->id()));

    go();
    run(1400);                                      // the cue's breath is done
    for (int fire = 1; fire <= 2; ++fire)
    {
        hit->start(m_doc->masterTimer(), FunctionParent::master());
        /* Its breath rises past half the 20% within the second it lasts;
           waited for, not read at a set time: the universe is written a
           frame or more after the effect plays, and GitHub's coverage
           runner (2026-11-22) read 23 of 51 at 500 ms. A hit that doesn't
           breathe again stays on its floor (3) the whole second. */
        QElapsedTimer since;
        since.start();
        int mid = 0;
        while (mid <= kTwentyPercent / 2 && since.elapsed() < 1000)
        {
            run(20);
            mid = qMax(mid, int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0))));
        }
        QVERIFY2(mid > kTwentyPercent / 2, qPrintable(QString("fire %1: %2").arg(fire).arg(mid)));
        run(int(qMax<qint64>(0, 1400 - since.elapsed())));
        hit->stop(FunctionParent::master());
        run(100);
    }
}

/* decided: the next cue that only tracks the layer through (sets nothing
   of its own on it) leaves a done Once done: it doesn't breathe again. */
void PixelBoxes_Test::aOnceBreatheTrackedThroughStaysDone()
{
    QVERIFY(breatheOnTheStepTops(1.0, 1));
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->addCue(st->listOfCue(m_cue)->id, 0, QStringLiteral("Tracked")) != 0);
    go();
    run(1400);                                      // breathed, on its floor
    const int floor = qRound(kTwentyPercent * 0.05);
    go();                                           // the tracking cue
    for (int i = 0; i < 6; ++i)
    {
        run(100);
        const int v = int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)));
        QVERIFY2(qAbs(v - floor) <= 1, qPrintable(QString::number(v)));
    }
}

void PixelBoxes_Test::aOnceBreatheTrackedThroughStaysDoneInAShowJustOpened()
{
    QVERIFY(breatheOnTheStepTops(1.0, 1));
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->listOfCue(m_cue)->id;
    QVERIFY(st->addCue(listId, 0, QStringLiteral("Tracked")) != 0);
    QVERIFY(st->addCue(listId, 1, QStringLiteral("Tracked again")) != 0);
    QVERIFY(reopenTree());
    go();
    run(1400);                                      // breathed, on its floor
    const int floor = qRound(kTwentyPercent * 0.05);
    for (int cue = 2; cue <= 3; ++cue)
    {
        go();                                       // a tracking cue
        for (int i = 0; i < 6; ++i)
        {
            run(100);
            const int v = int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0)));
            QVERIFY2(qAbs(v - floor) <= 1, qPrintable(QString("cue %1: %2").arg(cue).arg(v)));
        }
    }
}

void PixelBoxes_Test::aPersistentOnceBreathesAgainOnTheNextRun()
{
    QVERIFY(breatheOnTheStepTops(1.0, 1));
    QLCPalette *b = m_doc->palette(palette(QStringLiteral("Breathe")));
    QVERIFY(b != nullptr);
    b->setPersistent(true);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->addCue(st->listOfCue(m_cue)->id, 0, QStringLiteral("Tracked")) != 0);
    for (int pass = 1; pass <= 2; ++pass)
    {
        go();                                       // the cue that sets it
        /* Waited for, not read at a set time (aOnceBreatheInAHitFiredAgain):
           one that doesn't breathe stays on its floor the whole second. */
        QElapsedTimer since;
        since.start();
        int mid = 0;
        while (mid <= kTwentyPercent / 2 && since.elapsed() < 1000)
        {
            run(20);
            mid = qMax(mid, int(uchar(sends("US Step 1 Top SR", kTopWhite, 1).at(0))));
        }
        QVERIFY2(mid > kTwentyPercent / 2, qPrintable(QString("run %1: %2").arg(pass).arg(mid)));
        run(int(qMax<qint64>(0, 1400 - since.elapsed())));
        go();                                       // tracked through
        run(200);
        QVERIFY(m_doc->showControl()->execute({ ShowControl::Stop, QString(), QString() }));
        // Stop keeps its place: back to the cue that sets it.
        QVERIFY(m_doc->showControl()->execute({ ShowControl::ToStart, QString(), QString() }));
        run(200);
    }
}

void PixelBoxes_Test::aOnceBreatheTrackedIntoANewColourStaysDone_data()
{
    QTest::addColumn<bool>("persist");
    QTest::newRow("Persist") << true;
    QTest::newRow("not Persist") << false;
}

void PixelBoxes_Test::aOnceBreatheTrackedIntoANewColourStaysDone()
{
    QFETCH(bool, persist);
    QVERIFY(breatheOnTheStepTops(1.0, 1));
    QLCPalette *b = m_doc->palette(palette(QStringLiteral("Breathe")));
    QVERIFY(b != nullptr);
    b->setPersistent(persist);
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->listOfCue(m_cue)->id;
    const quint32 red = st->addCue(listId, 0, QStringLiteral("Red"));
    QVERIFY(red != 0);
    const Target tops = groupTarget(group("StepTops"));
    const quint32 layer = st->addLayer(red, tops);
    QVERIFY(st->setLayerLook(red, layer, st->lookForPalette(palette("Red"))));
    // Another scene: the breathe's engine changes hands at the GO.
    QVERIFY(st->layerScene(m_cue, tops) != Function::invalidId());
    QVERIFY(st->layerScene(red, tops) != Function::invalidId());
    QVERIFY(st->layerScene(red, tops) != st->layerScene(m_cue, tops));

    // The whole fixture, whatever colour: the breath's floor is 5% of 20%.
    const auto level = [this]() {
        int most = 0;
        for (char c : sends("US Step 1 Top SR", 0, kTopWhite + 1))
            most = qMax(most, int(uchar(c)));
        return most;
    };
    go();
    int top = 0;
    QElapsedTimer since;
    since.start();
    while (since.elapsed() < 1400)
    {
        run(20);
        top = qMax(top, level());
    }
    QVERIFY2(top > kTwentyPercent / 2, qPrintable(QString("it breathed: %1").arg(top)));
    const int floor = level();
    QVERIFY2(floor <= 4, qPrintable(QString("done, on its floor: %1").arg(floor)));

    go();                                           // Red: tracks the breathe through
    int after = 0;
    for (int i = 0; i < 30; ++i)
    {
        run(20);
        after = qMax(after, level());
    }
    /* Known, not from this change (review NIT 5): a Once that does not
       Persist is let go with its scene and made afresh for the next one,
       so it breathes again. Pinned here: an XPASS says it was fixed. */
    if (!persist)
        QEXPECT_FAIL("", "a non-Persist Once is made afresh with the new scene and breathes again", Continue);
    QVERIFY2(after <= 4, qPrintable(QString("the 600 ms after the GO rose to %1").arg(after)));
}

QTEST_MAIN(PixelBoxes_Test)

/****************************************************************************
 * An early GO: the wave on its way finishes
 ****************************************************************************/

bool PixelBoxes_Test::centreOutBreathe(int runs, QLCPalette::EarlyGo early)
{
    m_doc->masterTimer()->stop();                   // frames by hand from here
    m_byHand = true;
    m_born.clear();
    m_own.clear();
    m_now = 0;
    if (!breatheOnTheStepTops(1.0, runs))
        return false;
    QLCPalette *b = m_doc->palette(palette(QStringLiteral("Breathe")));
    b->setEarlyGo(early);
    b->setEffectParamValue(QStringLiteral("minDim"), 0.0);
    b->setEffectParamValue(QStringLiteral("__spreadAmount"), 0.5);
    b->setEffectParamValue(QStringLiteral("__spreadAxis"), int(SpreadLayer::FromTarget));
    b->setEffectParamValue(QStringLiteral("__spreadDirection"), int(SpreadLayer::Reverse));
    return true;
}

QList<int> PixelBoxes_Test::tops() const
{
    QList<int> out;
    for (quint32 fid : m_doc->fixtureGroup(group(QStringLiteral("StepTops")))->fixtureList())
        out << int(uchar(sends(m_doc->fixture(fid)->name(), kTopWhite, 1).at(0)));
    return out;
}

QList<QList<int> > PixelBoxes_Test::play(int ms)
{
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QList<QList<int> > out;
    /* Off the main thread, as the app ticks: what a tick says of its
       functions is queued, never handled while it holds the universes. */
    const auto tick = [this]()
    {
        std::thread(&PixelBoxes_Test::frame, this).join();
        QCoreApplication::sendPostedEvents();
    };
    for (int t = 0; t < ms; t += 20)
    {
        m_now += 20;
        tick();                                     // the cues: scenes start and stop
        for (EffectInstance *inst : std::as_const(runner->m_instances))
        {
            // Its own clock, to see it start its run over (restartRun())
            inst->setOffStageClock(-1);
            const qint64 own = inst->runMs();
            if (!m_born.contains(inst) || own < m_own.value(inst))
                m_born.insert(inst, m_now);
            m_own.insert(inst, own);
            inst->setOffStageClock(m_now - m_born.value(inst));
            // ... and its fade's: by the wall, a fast machine never saw one end
            inst->setDepthClock(inst->depthClockMs() + 20);
        }
        runner->slotTick();
        tick();
        for (auto it = m_born.begin(); it != m_born.end();)
            it = runner->m_instances.contains(const_cast<EffectInstance *>(it.key())) ? std::next(it) : m_born.erase(it);
        out << tops();
    }
    return out;
}

/* The most any one head moves from one frame to the next: a 1 s breath to
   20% moves under 4 in 20 ms; a wave cut or started over, tens. */
static int biggestStep(const QList<QList<int> > &frames)
{
    int most = 0;
    for (int i = 1; i < frames.size(); ++i)
        for (int h = 0; h < frames.at(i).size(); ++h)
            most = qMax(most, qAbs(frames.at(i).at(h) - frames.at(i - 1).at(h)));
    return most;
}

/* How many times head @p h rises past half of 20% in @p frames. */
static int breaths(const QList<QList<int> > &frames, int h)
{
    int n = 0;
    for (int i = 1; i < frames.size(); ++i)
        if (frames.at(i).at(h) > kTwentyPercent / 2 && frames.at(i - 1).at(h) <= kTwentyPercent / 2)
            ++n;
    return n;
}

static int lastOf(const QList<QList<int> > &frames)
{
    int most = 0;
    for (int v : frames.last())
        most = qMax(most, v);
    return most;
}

/* The heads the wave gets to first and last: which peaks when, in one run. */
static QPair<int, int> firstAndLast(const QList<QList<int> > &frames)
{
    QPair<int, int> r(0, 0);
    QList<int> peak;
    for (int h = 0; h < frames.first().size(); ++h)
    {
        int at = 0;
        for (int i = 0; i < frames.size(); ++i)
            if (frames.at(i).at(h) > frames.at(at).at(h))
                at = i;
        peak << at;
        if (at < peak.at(r.first))
            r.first = h;
        if (at > peak.at(r.second))
            r.second = h;
    }
    return r;
}

void PixelBoxes_Test::anEarlyGoLetsTheWaveFinish_data()
{
    QTest::addColumn<int>("early");
    QTest::addColumn<bool>("ownCopy");
    QTest::addColumn<bool>("persist");
    QTest::newRow("the cue copied") << int(QLCPalette::EarlyGoAuto) << false << false;
    QTest::newRow("the cue copied, Persist") << int(QLCPalette::EarlyGoAuto) << false << true;
    QTest::newRow("its own copy of the effect") << int(QLCPalette::EarlyGoAuto) << true << false;
    QTest::newRow("starts over") << int(QLCPalette::EarlyGoStartOver) << false << false;
}

void PixelBoxes_Test::anEarlyGoLetsTheWaveFinish()
{
    QFETCH(int, early);
    QFETCH(bool, ownCopy);
    QFETCH(bool, persist);
    QVERIFY(centreOutBreathe(1, QLCPalette::EarlyGo(early)));
    QLCPalette *b = m_doc->palette(palette(QStringLiteral("Breathe")));
    b->setPersistent(persist);
    ShowTreeController *st = m_doc->showTree();
    const quint32 two = st->duplicateCue(m_cue);
    QVERIFY(two != 0);
    if (ownCopy)
    {
        QLCPalette *own = b->createCopy();
        own->setName(QStringLiteral("Own"));
        QVERIFY(m_doc->addPalette(own));
        QVERIFY(st->setLayerLook(two, st->cue(two)->layers.first().id, st->lookForPalette(own->id())));
    }
    go();
    QList<QList<int> > before = play(900);          // the last head at 40% of its way down... still lit
    go();
    const QList<QList<int> > after = play(1800);
    const QPair<int, int> ends = firstAndLast(before + after.mid(0, 1));
    QVERIFY2(before.last().at(ends.second) > kTwentyPercent / 2, qPrintable(QString::number(before.last().at(ends.second))));
    if (early == QLCPalette::EarlyGoStartOver)
    {
        QVERIFY(biggestStep(QList<QList<int> >() << before.last() << after) > 20);
        return;
    }
    // Nothing jumps, at the GO or when the first wave is done
    const int step = biggestStep(QList<QList<int> >() << before.last() << after);
    QVERIFY2(step <= 5, qPrintable(QString::number(step)));
    // The new wave starts at the GO: its first head at its top half a breath on
    QVERIFY2(after.at(25).at(ends.first) >= kTwentyPercent - 4, qPrintable(QString::number(after.at(25).at(ends.first))));
    // ...and gets to the last head, which breathes once more, then all is dark
    QCOMPARE(breaths(after, ends.second), 1);
    QVERIFY2(lastOf(after) <= 1, qPrintable(QString::number(lastOf(after))));
    // One engine is left, the new wave's
    QCOMPARE(m_doc->effectScriptRunner()->m_instances.size(), 1);
}

void PixelBoxes_Test::anEarlyGoOnOtherLightsLeavesTheFirstWaveAlone()
{
    QVERIFY(centreOutBreathe(1, QLCPalette::EarlyGoAuto));
    ShowTreeController *st = m_doc->showTree();
    const quint32 two = st->addCue(st->listOfCue(m_cue)->id, 0, QStringLiteral("Two"));
    const quint32 layer = st->addLayer(two, groupTarget(group("TrussW-RGB")));
    for (const QString &l : { QStringLiteral("White"), QStringLiteral("20%"), QStringLiteral("Breathe") })
        QVERIFY(st->setLayerLook(two, layer, st->lookForPalette(palette(l))));
    go();
    const QList<QList<int> > before = play(900);
    go();
    int box = 0;
    QList<QList<int> > after;
    for (int i = 0; i < 80; ++i)
    {
        after << play(20);
        box = qMax(box, int(uchar(sends("SR Truss Wash 1", 0, 1).at(0))));
    }
    const int step = biggestStep(QList<QList<int> >() << before.last() << after);
    QVERIFY2(step <= 5, qPrintable(QString::number(step)));
    for (int h = 0; h < after.first().size(); ++h)
        QCOMPARE(breaths(after, h), 0);             // none breathes again
    QVERIFY2(lastOf(after) <= 1, qPrintable(QString::number(lastOf(after))));
    QVERIFY2(box > kTwentyPercent - 4, qPrintable(QString::number(box)));   // the boxes did
}

void PixelBoxes_Test::aFinishingWaveGivesWayToAnotherLookAndToStop()
{
    QVERIFY(centreOutBreathe(1, QLCPalette::EarlyGoAuto));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->listOfCue(m_cue)->id;
    QVERIFY(st->duplicateCue(m_cue) != 0);
    const quint32 dark = st->addCue(list, 1, QStringLiteral("Dark"));
    const quint32 layer = st->addLayer(dark, groupTarget(group("StepTops")));
    QLCPalette *off = new QLCPalette(QLCPalette::Dimmer, m_doc);
    off->setName(QStringLiteral("Off"));
    off->setValue(0);
    m_doc->addPalette(off);
    QVERIFY(st->setLayerLook(dark, layer, st->lookForPalette(off->id())));
    Look none;
    for (const Look &l : st->cue(m_cue)->layers.first().looks)
        if (isEffectKey(l.key))
            none.key = l.key;
    none.none = true;
    QVERIFY(st->setLayerLook(dark, layer, none));
    go();
    play(900);
    go();                                           // two waves at once
    play(200);
    QCOMPARE(m_doc->effectScriptRunner()->m_instances.size(), 2);
    go();                                           // Dark, no fade: both gone
    QVERIFY(lastOf(play(160)) <= 1);
    QCOMPARE(m_doc->effectScriptRunner()->m_instances.size(), 0);

    // From the top again, two at once, then a Stop
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    play(100);
    go();
    play(900);
    go();
    play(200);
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    QVERIFY(lastOf(play(160)) <= 1);
    QCOMPARE(m_doc->effectScriptRunner()->m_instances.size(), 0);
}

void PixelBoxes_Test::aLoopSetToFinishRunsItsLastWaveOut_data()
{
    QTest::addColumn<int>("early");
    QTest::newRow("finish") << int(QLCPalette::EarlyGoFinish);
    QTest::newRow("a new effect's loop stops") << int(QLCPalette::EarlyGoAuto);
}

void PixelBoxes_Test::aLoopSetToFinishRunsItsLastWaveOut()
{
    QFETCH(int, early);
    QVERIFY(centreOutBreathe(0, QLCPalette::EarlyGo(early)));
    ShowTreeController *st = m_doc->showTree();
    // The next cue lets the step tops go and lights the boxes
    const quint32 two = st->addCue(st->listOfCue(m_cue)->id, 0, QStringLiteral("Two"));
    QVERIFY(st->setCueMode(two, CueMode::Block));
    const quint32 layer = st->addLayer(two, groupTarget(group("TrussW-RGB")));
    QVERIFY(st->setLayerLook(two, layer, st->lookForPalette(palette("White"))));
    go();
    const QList<QList<int> > before = play(1300);
    go();
    const QList<QList<int> > after = play(1700);
    if (early == QLCPalette::EarlyGoAuto)
    {
        QVERIFY(lastOf(after.mid(0, 8)) <= 1);
        return;
    }
    const int step = biggestStep(QList<QList<int> >() << before.last() << after);
    QVERIFY2(step <= 5, qPrintable(QString::number(step)));
    for (int h = 0; h < after.first().size(); ++h)
        QVERIFY(breaths(after, h) <= 1);
    // Over within the breath on its way and the spread behind it
    QVERIFY2(lastOf(after.mid(0, 78)) <= 1, qPrintable(QString::number(lastOf(after.mid(0, 78)))));
    QCOMPARE(m_doc->effectScriptRunner()->m_instances.size(), 0);
}

/* Replay takes a cue off to play it from its start (Scene::setSnap()): the
   wave it was on is cut, not run out over the replay -- nor kept, Persist. */
void PixelBoxes_Test::aReplayLeavesNoWaveBehind_data()
{
    QTest::addColumn<bool>("persist");
    QTest::newRow("a wave") << false;
    QTest::newRow("Persist") << true;
}

void PixelBoxes_Test::aReplayLeavesNoWaveBehind()
{
    QFETCH(bool, persist);
    QVERIFY(centreOutBreathe(1, QLCPalette::EarlyGoAuto));
    m_doc->palette(palette(QStringLiteral("Breathe")))->setPersistent(persist);
    QVERIFY(m_doc->showTree()->duplicateCue(m_cue) != 0);
    go();
    play(900);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QCOMPARE(runner->m_instances.size(), 1);
    QVERIFY(runner->m_instances.first()->hasTail());
    Scene *scene = qobject_cast<Scene *>(m_doc->function(runner->m_instances.first()->sceneId()));
    QVERIFY(scene != nullptr);
    scene->setSnap(true);
    scene->stop(FunctionParent::master(), true);
    for (const FunctionParent &p : scene->sources())
        scene->stop(p);
    play(40);
    QVERIFY(!scene->isRunning());
    QCOMPARE(runner->m_instances.size(), 0);
    QCOMPARE(runner->m_parked.size(), 0);
    scene->setSnap(false);
}

void PixelBoxes_Test::anEarlyGoDropsTheWavesNotBegun()
{
    QVERIFY(centreOutBreathe(5, QLCPalette::EarlyGoAuto));
    QVERIFY(m_doc->showTree()->duplicateCue(m_cue) != 0);
    go();
    play(1300);                                     // the first head in its second breath
    go();
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    play(1100);                                     // 2 cycles + half: 2.5 s
    QCOMPARE(runner->m_instances.size(), 2);
    play(300);
    QCOMPARE(runner->m_instances.size(), 1);
}

/* A head with a dimmer of its own: the wave plays the dimmer and the colour
   is the look's, which goes with its cue. It stays under the wave till that
   is over (it faded away on the cue's fade, and the wave ran out dark), and
   nothing glows up again behind it. */
void PixelBoxes_Test::aFinishingWaveKeepsItsColourToTheEnd()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = oneCue();
    const quint32 washes = group("AT-W-ALL");
    const quint32 layer = st->addLayer(cue, groupTarget(washes));
    const quint32 fx = effect("dimmer-phaser.js", "Breathe");
    QLCPalette *b = m_doc->palette(fx);
    b->setEffectParamValue("waveform", 0);
    b->setEffectParamValue("rate", 0.5);
    b->setEffectParamValue("minDim", 0.0);
    b->setEffectParamValue("spread", 0);
    b->setEffectParamValue(EffectRuns::runsKey(), 1);
    for (quint32 p : { palette("Red"), palette("Full"), fx })
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(p)));
    // The next cue leaves the washes alone
    const quint32 two = st->addCue(st->listOfCue(cue)->id, 0, QStringLiteral("Two"));
    QVERIFY(st->setCueMode(two, CueMode::Block));
    const quint32 tops = st->addLayer(two, groupTarget(group("StepTops")));
    QVERIFY(st->setLayerLook(two, tops, st->lookForPalette(palette("White"))));
    for (quint32 c : { cue, two })
    {
        Cue q = *st->cue(c);
        q.fadeIn = q.fadeOut = c == cue ? 200 : 300;
        QVERIFY(st->setCue(q));
    }

    const Fixture *wash = fixture("SR AT Wash 1");
    QVERIFY(wash != nullptr);
    const int red = int(wash->channelNumber(QLCChannel::Red, QLCChannel::MSB));
    const int dimmer = int(wash->channelNumber(QLCChannel::Intensity, QLCChannel::MSB, 0));
    QCOMPARE(wash->channel(quint32(dimmer))->colour(), QLCChannel::NoColour);
    const auto at = [&](int c) { return int(uchar(sends(wash->name(), c, 1).at(0))); };
    /* Frame by frame: on a loaded machine the main thread came to the GO
       120 ms late, and the red had gone part way down the cue's fade. */
    m_doc->masterTimer()->stop();
    m_byHand = true;
    m_born.clear();
    m_own.clear();
    m_now = 0;
    go();
    for (int ms = 0; at(dimmer) <= 150 && ms < 5000; ms += 20)
        play(20);
    QVERIFY(at(dimmer) > 150);
    QCOMPARE(at(red), 255);
    go();
    // Out from there, on its own red, however long the cue's fade is over
    int low = 255, seen = 0, ms = 0;
    for (; ms < 8000 && !m_doc->effectScriptRunner()->m_instances.isEmpty(); ms += 20)
    {
        play(20);
        const int d = at(dimmer);
        if (d < 40)
            low = qMin(low, d);
        if (d > 40)
        {
            QVERIFY2(low == 255, qPrintable(QString("back up at %1 ms: %2").arg(ms).arg(d)));
            QVERIFY2(at(red) > 250, qPrintable(QString("red %1 at %2 ms").arg(at(red)).arg(ms)));
            seen += ms > 600 ? 1 : 0;
        }
    }
    QVERIFY(ms < 8000);
    QVERIFY(seen > 0);                              // it did outlive the fade
    play(400);
    QCOMPARE(at(dimmer), 0);
    QCOMPARE(at(red), 0);
}

/* An effect that points its heads never outlives its cue, whatever it is set
   to: they go from where they are to the next cue's position on its fade. */
void PixelBoxes_Test::aMoverNeverFinishesPastItsCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = oneCue();
    const quint32 washes = group("AT-W-ALL");
    const quint32 fx = effect("pantilt-phaser.js", "Circle");
    m_doc->palette(fx)->setEarlyGo(QLCPalette::EarlyGoFinish);
    const quint32 layer = st->addLayer(cue, groupTarget(washes));
    for (quint32 p : { palette("Red"), palette("Full"), palette("Aim Center"), fx })
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(p)));
    const quint32 two = st->addCue(st->listOfCue(cue)->id, 0, QStringLiteral("Two"));
    QVERIFY(st->setCueMode(two, CueMode::Block));
    const quint32 next = st->addLayer(two, groupTarget(washes));
    for (quint32 p : { palette("Red"), palette("Full"), palette("Aim Soloist DS") })
        QVERIFY(st->setLayerLook(two, next, st->lookForPalette(p)));
    Cue q = *st->cue(two);
    q.fadeIn = q.fadeOut = 600;
    QVERIFY(st->setCue(q));

    const Fixture *wash = fixture("SR AT Wash 1");
    const int pan = int(wash->channelNumber(QLCChannel::Pan, QLCChannel::MSB));
    const auto at = [&]() { return int(uchar(sends(wash->name(), pan, 1).at(0))); };
    /* Frame by frame: a loaded Mac came back from a 40 ms wait with the whole
       fade behind it, and where the head ended up read as a jump. */
    m_doc->masterTimer()->stop();
    m_byHand = true;
    m_born.clear();
    m_own.clear();
    m_now = 0;
    go();
    play(900);
    const QList<EffectInstance *> &playing = m_doc->effectScriptRunner()->m_instances;
    QCOMPARE(playing.size(), 1);
    int last = at(), ms = 0;
    go();
    for (; ms < 3000 && !playing.isEmpty(); ms += 20)
    {
        play(20);
        for (const EffectInstance *inst : playing)
            QVERIFY(inst->leaving().isEmpty());
        const int now = at();                       // on the fade it moves 4 at most, a jump is 20 and more
        QVERIFY2(qAbs(now - last) < 10, qPrintable(QString("%1 -> %2 at %3 ms").arg(last).arg(now).arg(ms)));
        last = now;
    }
    QVERIFY2(ms <= 700, qPrintable(QString("still moving at %1 ms").arg(ms)));    // gone with the cue's fade
    play(200);
    const int there = at();
    play(300);
    QCOMPARE(at(), there);                          // still, at the next cue's position
}

void PixelBoxes_Test::aMoverGoesOnThePositionsOwnTime_data()
{
    QTest::addColumn<int>("own");           // the position's fade in; -2: the cue's
    QTest::addColumn<int>("wait");
    QTest::addColumn<int>("in");            // the cue's fades
    QTest::addColumn<int>("out");
    QTest::newRow("its own, longer than the cue's") << 1800 << 0 << 400 << 400;
    QTest::newRow("its own, in a cue that snaps") << 1200 << 0 << 0 << 0;
    QTest::newRow("it waits first") << 800 << 800 << 400 << 400;
    QTest::newRow("the cue's fade in, not its fade out") << -2 << 0 << 1500 << 200;
}

/* A movement effect lets go as the next cue's position comes in: on that
   look's own fade, wait and curve, else the cue's fade in. It let go on the
   cue's fade alone, so the head swung back to where it hung from before the
   slower position took it on. */
void PixelBoxes_Test::aMoverGoesOnThePositionsOwnTime()
{
    QFETCH(int, own);
    QFETCH(int, wait);
    QFETCH(int, in);
    QFETCH(int, out);
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = oneCue();
    const quint32 washes = group("AT-W-ALL");
    const quint32 fx = effect("pantilt-phaser.js", "Circle");
    const quint32 layer = st->addLayer(cue, groupTarget(washes));
    for (quint32 p : { palette("Red"), palette("Full"), palette("Aim Center"), fx })
        QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(p)));
    const quint32 two = st->addCue(st->listOfCue(cue)->id, 0, QStringLiteral("Two"));
    QVERIFY(st->setCueMode(two, CueMode::Block));
    const quint32 next = st->addLayer(two, groupTarget(washes));
    for (quint32 p : { palette("Red"), palette("Full") })
        QVERIFY(st->setLayerLook(two, next, st->lookForPalette(p)));
    Look aim = st->lookForPalette(palette("Aim Soloist DS"));
    aim.fadeIn = own;
    aim.delay = uint(wait);
    QVERIFY(st->setLayerLook(two, next, aim));
    Cue q = *st->cue(two);
    q.fadeIn = uint(in);
    q.fadeOut = uint(out);
    QVERIFY(st->setCue(q));

    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    const Fixture *wash = fixture("SR AT Wash 1");
    const quint32 pan = wash->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
    go();
    run(500);
    QCOMPARE(runner->m_instances.size(), 1);
    EffectInstance *inst = runner->m_instances.first();
    // On its own clock, held: nothing here waits on this machine's time
    const qint64 start = 1000000;
    inst->setDepthClock(start);
    go();
    QTRY_VERIFY_WITH_TIMEOUT(inst->isFadingOut(), 2000);
    const int fade = own >= 0 ? own : in;
    const auto depthAt = [&](qint64 ms) {
        inst->setDepthClock(start + ms);
        return double(inst->depthFor(wash->id(), pan));
    };
    if (wait > 0)
        QCOMPARE(depthAt(wait - 1), 1.0);
    QVERIFY(qAbs(depthAt(wait + fade / 2) - 0.5) < 0.01);
    QVERIFY(!inst->fadeOutDone());
    QCOMPARE(depthAt(wait + fade), 0.0);
    QVERIFY(inst->fadeOutDone());
    inst->setDepthClock(-1);
}
