/*
  Q Light Controller Plus - Unit test
  outputtape_test.cpp

  Rewind, Freeze, Stutter and Echo (docs/design/REWIND.md): the last seconds
  of the show's light, kept while the show has one of them (OutputTape), and
  what the four make of it on stage.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <functional>

#include "outputtape_test.h"
#include "../common/steppedshow.h"
#include "effectscriptrunner.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "effectinstance.h"
#include "qlccapability.h"
#include "effectscript.h"
#include "qlcfixturedef.h"
#include "genericfader.h"
#include "blindeffects.h"
#include "mastertimer.h"
#include "grandmaster.h"
#include "fadechannel.h"
#include "effectruns.h"
#include "outputtape.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "dmxsource.h"
#include "universe.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

/* The show: what it has on each address at a moment, by hand, as a scene's
   faders have it. An address it does not say is not written. */
class Player final : public DMXSource
{
public:
    using Look = std::function<QHash<int, uchar>(qint64 ms)>;

    explicit Player(Doc *doc) : m_doc(doc) { m_doc->masterTimer()->registerDMXSource(this); }
    ~Player() override { m_doc->masterTimer()->unregisterDMXSource(this); }

    void play(const Look &look) { m_look = look; }

    void writeDMX(MasterTimer *, QList<Universe *> universes) override
    {
        Universe *u = universes.value(0);
        if (u == nullptr)
            return;
        if (m_fader.isNull())
            m_fader = u->requestFader(Universe::Auto);
        const QHash<int, uchar> now = m_look ? m_look(ShowClock::nowMs()) : QHash<int, uchar>();
        QList<FadeChannel> channels;
        for (auto it = now.constBegin(); it != now.constEnd(); ++it)
        {
            const quint32 fid = m_doc->fixtureForAddress(quint32(it.key()));
            const Fixture *fx = m_doc->fixture(fid);
            if (fx == nullptr)
                continue;
            FadeChannel fc(m_doc, fid, quint32(it.key()) - fx->address());
            fc.setTarget(it.value());
            fc.setCurrent(it.value());
            fc.setFadeTime(0);
            channels << fc;
        }
        m_fader->replaceAll(channels);
    }

private:
    Doc *m_doc;
    Look m_look;
    QSharedPointer<GenericFader> m_fader;
};

namespace
{
const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";

struct Ch
{
    const char *name;
    QLCChannel::Group group;
    QLCChannel::PrimaryColour colour = QLCChannel::NoColour;
    QLCChannel::ControlByte byte = QLCChannel::MSB;
};

const Ch kDim{ "Dimmer", QLCChannel::Intensity };
const Ch kRed{ "Red", QLCChannel::Intensity, QLCChannel::Red };
const Ch kGreen{ "Green", QLCChannel::Intensity, QLCChannel::Green };
const Ch kBlue{ "Blue", QLCChannel::Intensity, QLCChannel::Blue };
const Ch kPan{ "Pan", QLCChannel::Pan }, kPanFine{ "Pan fine", QLCChannel::Pan, QLCChannel::NoColour, QLCChannel::LSB };
const Ch kTilt{ "Tilt", QLCChannel::Tilt };
const Ch kGobo{ "Gobo", QLCChannel::Gobo }, kShutter{ "Shutter", QLCChannel::Shutter };

Fixture *add(Doc *doc, const QString &model, const QList<Ch> &chans, quint32 address, int cells = 0,
             QLCFixtureDef::FixtureType type = QLCFixtureDef::ColorChanger)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    QList<Ch> all = chans;
    for (int c = 0; c < cells; ++c)
        all << kRed << kGreen << kBlue;
    for (int k = 0; k < all.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(k < chans.size() ? QString(all[k].name) : QString("%1 %2").arg(all[k].name).arg(k));
        ch->setGroup(all[k].group);
        ch->setColour(all[k].colour);
        ch->setControlByte(all[k].byte);
        if (all[k].group == QLCChannel::Shutter)
        {
            ch->addCapability(new QLCCapability(0, 9, "Closed"));
            ch->addCapability(new QLCCapability(10, 255, "Open"));
        }
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    for (int c = 0; c < cells; ++c)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
            head.addChannel(quint32(chans.size() + c * 3 + k));
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *f = new Fixture(doc);
    f->setName(model);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

Fixture *par(Doc *doc, quint32 address) { return add(doc, QString("Par %1").arg(address), { kDim, kRed, kGreen, kBlue }, address); }
Fixture *led(Doc *doc, quint32 address) { return add(doc, QString("Led %1").arg(address), { kRed, kGreen, kBlue }, address); }
Fixture *mover(Doc *doc, quint32 address)
{
    return add(doc, QString("Mover %1").arg(address), { kPan, kPanFine, kTilt, kDim, kGobo }, address, 0,
               QLCFixtureDef::MovingHead);
}

QLCPalette *effect(Doc *doc, const QString &script, const QHash<QString, double> &params = {})
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName(script);
    p->setScriptPath(kScripts + script);
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        p->setEffectParamValue(it.key(), it.value());
    doc->addPalette(p);
    return p;
}

Scene *layer(Doc *doc, const QList<Fixture *> &fixtures, const QList<QLCPalette *> &palettes)
{
    Scene *s = new Scene(doc);
    s->setName("Layer");
    doc->addFunction(s);
    for (Fixture *f : fixtures)
        s->addFixture(f->id());
    for (QLCPalette *p : palettes)
        s->addPalette(p->id());
    return s;
}

/* What went out on @p f's channel @p ch in the last frame. */
int out(Doc *doc, const Fixture *f, int ch)
{
    return uchar(doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch));
}

/* A value that goes up by one a tick and says when it is: 0 at @p from. */
uchar ramp(qint64 ms, qint64 from) { return uchar(qBound(qint64(0), (ms - from) / 20, qint64(255))); }
}

OutputTape_Test::OutputTape_Test() = default;
OutputTape_Test::~OutputTape_Test() = default;

void OutputTape_Test::init()
{
    m_doc = new Doc(this);
    m_doc->setMode(Doc::Operate);
    m_player.reset(new Player(m_doc));
    m_show.reset(new SteppedShow(m_doc));
}

void OutputTape_Test::cleanup()
{
    m_show->ticking([this]() { m_doc->masterTimer()->stopAllFunctions(); });
    m_show->wait(100);
    m_show.reset();
    m_player.reset();
    delete m_doc;
    m_doc = nullptr;
}

/*****************************************************************************
 * The tape itself
 *****************************************************************************/

void OutputTape_Test::aFrameIsKeptOnceAndTheOldGo()
{
    UniverseTape tape;
    QByteArray v(UNIVERSE_SIZE, char(0));
    const auto rec = [&](uchar a, uchar b, qint64 ms) {
        v[0] = char(a);
        v[1] = char(b);
        tape.record(reinterpret_cast<const uchar *>(v.constData()), int(v.size()), ms);
    };
    rec(1, 1, 0);
    QVERIFY(tape.frames().isEmpty());               // nothing may be kept yet

    QByteArray mask(UNIVERSE_SIZE, char(0));
    mask[0] = char(0xFF);
    tape.setAllowed(mask);
    for (int i = 0; i < 100; ++i)
        rec(uchar(10 + i / 50), uchar(i), i * 20);
    QCOMPARE(tape.frames().size(), 2);              // two looks, however long each stood
    QCOMPARE(uchar(tape.at(999).at(0)), uchar(10));
    QCOMPARE(uchar(tape.at(1000).at(0)), uchar(11));
    QCOMPARE(uchar(tape.at(-5000).at(0)), uchar(10));   // before all of it: the oldest
    QCOMPARE(uchar(tape.at(1500).at(1)), uchar(0)); // never let on

    for (int i = 0; i < 2000; ++i)
        rec(uchar(i), 0, 2000 + i * 20);
    const QList<TapeFrame> kept = tape.frames();
    const qint64 now = 2000 + 1999 * 20;
    QVERIFY(kept.constFirst().from <= now - UniverseTape::kLengthMs);
    QVERIFY(kept.constFirst().from >= now - UniverseTape::kKeptMs - 20);
    tape.erase();
    QVERIFY(tape.at(now).isEmpty());
}

void OutputTape_Test::onlyLightIsOnTheTape()
{
    const Ch fog{ "Fog", QLCChannel::Effect }, lamp{ "Lamp control", QLCChannel::Effect },
        reset{ "Special", QLCChannel::Maintenance }, laser{ "Laser", QLCChannel::Shutter },
        none{ "Unused", QLCChannel::Nothing };
    Fixture *f = add(m_doc, "All in one", { kPan, kPanFine, kDim, kRed, kGobo, kShutter, fog, lamp, reset, laser, none },
                     0, 0, QLCFixtureDef::MovingHead);
    const TapeLight light = OutputTape::lightOf(f);
    QCOMPARE(light.heads.size(), 1);
    QList<quint32> kept;
    for (const TapeChannel &c : light.heads.at(0))
        kept << c.channel;
    QCOMPARE(kept, QList<quint32>() << 0 << 1 << 2 << 3 << 4 << 5);
    QVERIFY(light.heads.at(0).at(1).fine);
    QCOMPARE(light.heads.at(0).at(4).kind, TapeChannel::Step);
    QVERIFY(light.heads.at(0).at(5).closed.at(0) != 0 && light.heads.at(0).at(5).closed.at(200) == 0);

    // A light somebody marks as something else is off it from then on.
    for (int b : { Fixture::MachineryBehaviour, Fixture::OneShotBehaviour, Fixture::SwitchBehaviour,
                   Fixture::HazardBurstBehaviour, Fixture::HazardRunningBehaviour })
    {
        f->setBehaviourSetting(b);
        QVERIFY2(OutputTape::lightOf(f).isEmpty(), qPrintable(QString::number(b)));
    }
    f->setBehaviourSetting(Fixture::LightBehaviour);
    QVERIFY(!OutputTape::lightOf(f).isEmpty());
    f->setOutputRules(Fixture::ShowOnly);
    QVERIFY(OutputTape::lightOf(f).isEmpty());
    f->setOutputRules(Fixture::Switch);
    QVERIFY(OutputTape::lightOf(f).isEmpty());
    QVERIFY(OutputTape::lightOf(nullptr).isEmpty());
}

void OutputTape_Test::nothingIsRecordedWithoutOne()
{
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64 ms) { return QHash<int, uchar>{ { 0, 255 }, { 1, uchar(ms / 20) } }; });
    // Every other effect there is: none of them starts it.
    Scene *other = layer(m_doc, { p }, { effect(m_doc, "strobe.js"), effect(m_doc, "sparkle.js"), effect(m_doc, "catch.js") });
    other->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(3000);
    const Universe *u = m_doc->inputOutputMap()->universe(0);
    QVERIFY(!m_doc->effectScriptRunner()->tape().isRunning());
    QVERIFY(u->tape().isNull());

    // With one in the show it runs, whether that is playing or not...
    QLCPalette *rewind = effect(m_doc, "rewind.js");
    QVERIFY(m_doc->effectScriptRunner()->tape().isRunning());
    m_show->step(50);
    QVERIFY(!u->tape().isNull());
    QVERIFY(u->tape()->frames().size() > 40);
    // ... on a universe added since, too...
    m_doc->inputOutputMap()->addUniverse();
    m_show->step(2);
    QVERIFY(!m_doc->inputOutputMap()->universe(m_doc->inputOutputMap()->universesCount() - 1)->tape().isNull());
    // ... and no longer than that.
    m_doc->deletePalette(rewind->id());
    m_show->wait(1200);
    QVERIFY(!m_doc->effectScriptRunner()->tape().isRunning());
    QVERIFY(m_doc->inputOutputMap()->universe(0)->tape().isNull());
    other->stop(FunctionParent::master());
    m_show->step(3);
}

/*****************************************************************************
 * On stage
 *****************************************************************************/

void OutputTape_Test::rewindPlaysItBackwardsThenLetsGo()
{
    Fixture *p = par(m_doc, 0), *m = mover(m_doc, 10);
    QLCPalette *fx = effect(m_doc, "rewind.js", { { "howFar", 2.0 }, { "speed", 1.0 } });
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) {
        const uchar v = ramp(ms, from);
        return QHash<int, uchar>{ { 0, 200 }, { 1, v }, { 10, v }, { 11, uchar(v * 7) }, { 12, 90 }, { 13, 180 },
                                  { 14, uchar(v < 100 ? 20 : 60) } };
    });
    m_show->wait(3000);
    const int press = out(m_doc, p, 1);
    QVERIFY(press > 145);
    Scene *hit = layer(m_doc, { p, m }, { fx });
    hit->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->until([&]() { return out(m_doc, p, 1) < press; }, 200);
    QVERIFY(out(m_doc, p, 1) < press);

    // One back for each one it went forward, all of a light's channels of one moment.
    int was = out(m_doc, p, 1);
    for (int i = 0; i < 90; ++i)
    {
        m_show->step();
        const int v = out(m_doc, p, 1);
        QVERIFY2(v == was - 1, qPrintable(QString("%1 after %2, frame %3").arg(v).arg(was).arg(i)));
        QCOMPARE(out(m_doc, p, 0), 200);
        QCOMPARE(out(m_doc, m, 0), v);
        QCOMPARE(out(m_doc, m, 1), int(uchar(v * 7)));
        QCOMPARE(out(m_doc, m, 4), v < 100 ? 20 : 60);
        was = v;
    }
    // Two seconds back, then the show, where it is by now.
    QVERIFY(m_show->until([&]() { return out(m_doc, p, 1) > press; }, 400));
    QVERIFY(was - 12 <= press - 100);
    QCOMPARE(out(m_doc, p, 1), int(ramp(m_show->now(), from)));
    QCOMPARE(out(m_doc, m, 0), int(ramp(m_show->now(), from)));
    m_show->step();
    QCOMPARE(out(m_doc, p, 1), int(ramp(m_show->now(), from)));
    hit->stop(FunctionParent::master());
}

void OutputTape_Test::rewindIsAsLongAsItSays()
{
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64 ms) { return QHash<int, uchar>{ { 0, 255 }, { 1, uchar(ms / 50) } }; });
    // How far at that speed; a Length of its own wins, and plays as far back in it.
    const struct { double howFar, speed, length; int ms; } runs[] = {
        { 4.0, 2.0, 0.0, 2000 }, { 1.0, 0.5, 0.0, 2000 }, { 4.0, 1.0, 500.0, 500 } };
    QList<Scene *> hits;
    for (const auto &r : runs)
        hits << layer(m_doc, { p }, { effect(m_doc, "rewind.js", { { "howFar", r.howFar }, { "speed", r.speed },
                                                                   { "__durationMs", r.length } }) });
    m_show->wait(5000);
    for (int k = 0; k < hits.size(); ++k)
    {
        const auto &r = runs[k];
        Scene *hit = hits.at(k);
        hit->start(m_doc->masterTimer(), FunctionParent::master());
        const auto live = [&]() { return out(m_doc, p, 1) == int(uchar(m_show->now() / 50)); };
        QVERIFY(m_show->until([&]() { return !live(); }, 200));
        const qint64 began = m_show->now();
        QVERIFY(m_show->until(live, 6000));
        const int took = int(m_show->now() - began);
        QVERIFY2(qAbs(took - r.ms) <= 60, qPrintable(QString("%1 ms, not %2").arg(took).arg(r.ms)));
        hit->stop(FunctionParent::master());
        m_show->wait(300);
    }
}

void OutputTape_Test::aCueThatRewindsDoesNotRewindItself()
{
    // The new cue is red; the old one was green. Its Rewind never shows red.
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 2, 255 } }; });
    Scene *cue = layer(m_doc, { p }, { effect(m_doc, "rewind.js", { { "howFar", 1.0 }, { "speed", 1.0 } }) });
    cue->setValue(p->id(), 1, 255);
    m_show->wait(2000);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 } }; });
    cue->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(4);
    for (int i = 0; i < 40; ++i)
    {
        m_show->step();
        QCOMPARE(out(m_doc, p, 1), 0);
        QCOMPARE(out(m_doc, p, 2), 255);
    }
    m_show->wait(400);
    QCOMPARE(out(m_doc, p, 1), 255);                // and there is the cue
    QCOMPARE(out(m_doc, p, 2), 0);
    cue->stop(FunctionParent::master());
}

void OutputTape_Test::freezeHoldsWhileTheShowGoesOn()
{
    Fixture *p = par(m_doc, 0), *m = mover(m_doc, 10), *other = par(m_doc, 30);
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) {
        const uchar v = ramp(ms, from);
        return QHash<int, uchar>{ { 0, 255 }, { 1, v }, { 10, v }, { 13, 200 }, { 30, 255 }, { 31, v } };
    });
    Scene *freeze = layer(m_doc, { p, m }, { effect(m_doc, "freeze.js") });
    m_show->wait(2000);
    const int press = out(m_doc, p, 1);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(3);
    for (int i = 0; i < 80; ++i)
    {
        m_show->step();
        QCOMPARE(out(m_doc, p, 1), press);
        QCOMPARE(out(m_doc, m, 0), press);
        QCOMPARE(out(m_doc, other, 1), int(ramp(m_show->now(), from)));     // not in the layer
    }
    freeze->stop(FunctionParent::master());
    m_show->step(3);
    QCOMPARE(out(m_doc, p, 1), int(ramp(m_show->now(), from)));
    QCOMPARE(out(m_doc, m, 0), int(ramp(m_show->now(), from)));
}

void OutputTape_Test::freezeRidesBackAndForth()
{
    Fixture *p = par(m_doc, 0);
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) { return QHash<int, uchar>{ { 0, 255 }, { 1, ramp(ms, from) } }; });
    m_show->wait(4000);
    QLCPalette *fx = effect(m_doc, "freeze.js");
    // (The tape starts with the effect: what is before that is not on it.)
    m_show->wait(1000);
    Scene *freeze = layer(m_doc, { p }, { fx });
    const int press = out(m_doc, p, 1);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(3);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    const QList<QPair<double, int> > ride = { { 0.5, 25 }, { 0.2, 10 }, { 0.0, 0 }, { 0.8, 40 } };
    for (const auto &at : ride)
    {
        runner->setParamOverride(fx->id(), "ago", at.first);
        m_show->step(3);
        QVERIFY2(qAbs(out(m_doc, p, 1) - (press - at.second)) <= 1, qPrintable(QString::number(at.first)));
    }
    runner->setParamOverride(fx->id(), "ago", 8.0);
    m_show->step(3);
    const int oldest = out(m_doc, p, 1);
    QVERIFY2(oldest <= press - 45 && oldest >= press - 55, qPrintable(QString::number(press - oldest)));
    freeze->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::aFollowSpotStaysWithItsPerson()
{
    Fixture *spot = mover(m_doc, 0), *wash = mover(m_doc, 10), *p = par(m_doc, 20);
    const auto run = [&](double movers) {
        const qint64 from = m_show->now();
        m_player->play([from](qint64 ms) {
            const uchar v = ramp(ms, from);
            return QHash<int, uchar>{ { 0, v }, { 3, 200 }, { 10, v }, { 13, 200 }, { 20, v } };
        });
        m_show->wait(1000);
        EffectInstance inst(m_doc, layer(m_doc, { spot, wash, p }, {})->id(),
                            effect(m_doc, "freeze.js", { { "movers", movers } })->id());
        m_show->wait(200);
        inst.setTape(const_cast<OutputTape *>(&m_doc->effectScriptRunner()->tape()));
        inst.setFollowed({ spot->id() });
        inst.runTick();
        QSet<quint32> held;
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            held.insert(w.fixtureId);
        return held;
    };
    QCOMPARE(run(0), (QSet<quint32>{ wash->id(), p->id() }));               // follow spots stay live
    QCOMPARE(run(1), (QSet<quint32>{ spot->id(), wash->id(), p->id() }));   // all on the tape
    QCOMPARE(run(2), (QSet<quint32>{ p->id() }));                           // all stay live
}

void OutputTape_Test::stutterRepeatsTheLastMoment()
{
    Fixture *p = par(m_doc, 0);
    QLCPalette *fx = effect(m_doc, "stutter.js", { { "rate", 2.0 }, { EffectRuns::runsKey(), 3 } });
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) { return QHash<int, uchar>{ { 0, 255 }, { 1, ramp(ms, from) } }; });
    m_show->wait(2000);
    const int press = out(m_doc, p, 1);
    Scene *hit = layer(m_doc, { p }, { fx });
    hit->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(3);
    // Up through the last half second, and back to the start of it.
    int starts = 0, was = out(m_doc, p, 1), low = 255, high = 0;
    for (int i = 0; i < 70; ++i)
    {
        m_show->step();
        const int v = out(m_doc, p, 1);
        starts += v < was;
        low = qMin(low, v);
        high = qMax(high, v);
        was = v;
    }
    QCOMPARE(starts, 2);                            // three times through it
    QVERIFY2(qAbs(low - (press - 25)) <= 1, qPrintable(QString::number(press - low)));
    QVERIFY2(high <= press && high >= press - 1, qPrintable(QString::number(press - high)));
    hit->stop(FunctionParent::master());
    m_show->step(3);
    QCOMPARE(out(m_doc, p, 1), int(ramp(m_show->now(), from)));
}

void OutputTape_Test::aFlashComesAgainDimmerToTheDark()
{
    Fixture *l = led(m_doc, 0), *d = add(m_doc, "Dimmer only", { kDim }, 10);
    Scene *echo = layer(m_doc, { l, d }, { effect(m_doc, "echo.js", { { "rate", 2.0 }, { "keeps", 50 } }) });
    echo->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(500);
    const qint64 at = m_show->now();
    m_player->play([at](qint64 ms) {
        const bool lit = ms > at && ms <= at + 100;
        return QHash<int, uchar>{ { 0, uchar(lit ? 255 : 0) }, { 2, uchar(lit ? 100 : 0) }, { 10, uchar(lit ? 200 : 0) } };
    });
    QList<int> red, dimmer, blue;
    for (int i = 0; i < 300; ++i)
    {
        m_show->step();
        const int r = out(m_doc, l, 0);
        if (r > 0 && (red.isEmpty() || red.constLast() != r))
        {
            red << r;
            blue << out(m_doc, l, 2);
            dimmer << out(m_doc, d, 0);
        }
    }
    QCOMPARE(red, QList<int>() << 255 << 127 << 63 << 31 << 15 << 7 << 3 << 1);
    QCOMPARE(blue, QList<int>() << 100 << 50 << 25 << 12 << 6 << 3 << 1 << 0);
    QCOMPARE(dimmer, QList<int>() << 200 << 100 << 50 << 25 << 12 << 6 << 3 << 1);
    QCOMPARE(out(m_doc, l, 0), 0);
    QCOMPARE(out(m_doc, d, 0), 0);
    echo->stop(FunctionParent::master());
}

void OutputTape_Test::anEchoHasNothingFromBeforeTheTape()
{
    /* On stage as the tape began: before that there is nothing to repeat, and
       the light is dark until its first echo is due. */
    Fixture *l = led(m_doc, 0);
    Scene *echo = layer(m_doc, { l }, { effect(m_doc, "echo.js", { { "rate", 2.0 }, { "keeps", 50 } }) });
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 } }; });
    m_show->wait(3000);
    m_doc->effectScriptRunner()->stopAtOnce();
    const qint64 at = m_show->now();
    m_player->play([at](qint64 ms) { return QHash<int, uchar>{ { 0, uchar(ms <= at + 100 ? 255 : 0) } }; });
    m_show->step(8);
    echo->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(4);
    int first = 0, most = 0;
    while (m_show->now() < at + 900)
    {
        m_show->step();
        const int r = out(m_doc, l, 0);
        if (r > 0 && first == 0)
            first = int(m_show->now() - at);
        most = qMax(most, r);
    }
    QVERIFY2(first >= 500 && first <= 580, qPrintable(QString::number(first)));
    QCOMPARE(most, 127);
}

void OutputTape_Test::anEchoKeepsItsColorAndNeverDimsTheLight()
{
    /* A par at full on its dimmer, blue at a third: a red flash comes back
       red, and never makes the blue one dimmer than it is. */
    Fixture *p = par(m_doc, 0);
    Scene *echo = layer(m_doc, { p }, { effect(m_doc, "echo.js", { { "rate", 2.0 }, { "keeps", 60 } }) });
    echo->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(500);
    const qint64 at = m_show->now();
    m_player->play([at](qint64 ms) {
        const bool flash = ms > at && ms <= at + 100;
        return QHash<int, uchar>{ { 0, 255 }, { 1, uchar(flash ? 255 : 0) }, { 3, uchar(flash ? 0 : 85) } };
    });
    m_show->step(12);
    QCOMPARE(out(m_doc, p, 1), 0);
    int echoes = 0;
    bool red = false;
    for (int i = 0; i < 200; ++i)
    {
        m_show->step();
        const int dim = out(m_doc, p, 0), r = out(m_doc, p, 1), b = out(m_doc, p, 3);
        QVERIFY2(r == 0 || b == 0, "two colors at once");
        QVERIFY2(dim * qMax(r, b) >= 84 * 255, qPrintable(QString("%1 x %2 %3").arg(dim).arg(r).arg(b)));
        if (r > 0 && !red)
        {
            ++echoes;
            QCOMPARE(r, 255);
            QCOMPARE(dim, echoes == 1 ? 153 : 91);
        }
        red = r > 0;
    }
    QCOMPARE(echoes, 2);                            // 60%, 36%; 22% is under what is there
    QCOMPARE(out(m_doc, p, 0), 255);
    QCOMPARE(out(m_doc, p, 3), 85);
    echo->stop(FunctionParent::master());
}

void OutputTape_Test::anEchoLeavesTheAimAlone()
{
    Fixture *m = mover(m_doc, 0);
    Scene *echo = layer(m_doc, { m }, { effect(m_doc, "echo.js") });
    echo->start(m_doc->masterTimer(), FunctionParent::master());
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) {
        const uchar v = ramp(ms, from);
        return QHash<int, uchar>{ { 0, v }, { 1, uchar(v * 3) }, { 2, v }, { 3, uchar(v % 20 < 4 ? 255 : 0) }, { 4, uchar(v / 2) } };
    });
    bool echoed = false;
    for (int i = 0; i < 200; ++i)
    {
        m_show->step();
        const int v = ramp(m_show->now(), from);
        QCOMPARE(out(m_doc, m, 0), v);
        QCOMPARE(out(m_doc, m, 1), int(uchar(v * 3)));
        QCOMPARE(out(m_doc, m, 4), v / 2);
        echoed = echoed || (out(m_doc, m, 3) > 0 && out(m_doc, m, 3) < 255);
    }
    QVERIFY(echoed);
    echo->stop(FunctionParent::master());
}

void OutputTape_Test::aBarEchoesCellByCell()
{
    // A master dimmer over four cells: one flashes, one is lit, two are dark.
    Fixture *bar = add(m_doc, "Bar", { kDim }, 0, 4);
    Scene *echo = layer(m_doc, { bar }, { effect(m_doc, "echo.js", { { "rate", 2.0 }, { "keeps", 50 } }) });
    echo->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(500);
    const qint64 at = m_show->now();
    // The master is down at the end: the lit cell must not come up with it.
    m_player->play([at](qint64 ms) {
        const bool flash = ms > at && ms <= at + 100;
        return QHash<int, uchar>{ { 0, uchar(flash ? 255 : 51) }, { 1, uchar(flash ? 200 : 0) }, { 6, 100 } };
    });
    m_show->wait(550);
    const auto light = [&](int cell, int c) { return out(m_doc, bar, 0) * out(m_doc, bar, 1 + cell * 3 + c) / 255; };
    // Half the flash, and half of the lit cell at the flash's master.
    QVERIFY2(qAbs(light(0, 0) - 100) <= 1, qPrintable(QString::number(light(0, 0))));
    QVERIFY2(qAbs(light(1, 2) - 50) <= 1, qPrintable(QString::number(light(1, 2))));
    QCOMPARE(light(2, 0), 0);
    QCOMPARE(light(3, 0), 0);
    m_show->wait(4000);
    QCOMPARE(out(m_doc, bar, 0), 51);
    QCOMPARE(out(m_doc, bar, 1), 0);
    QCOMPARE(out(m_doc, bar, 6), 100);
    echo->stop(FunctionParent::master());
}

/*****************************************************************************
 * What it must never do
 *****************************************************************************/

void OutputTape_Test::hazardsAndMachinesStayLive()
{
    Fixture *p = par(m_doc, 0);
    const Ch out1{ "Output", QLCChannel::Intensity }, fog{ "Fog", QLCChannel::Effect };
    QList<Fixture *> others;
    others << add(m_doc, "Laser", { out1, { "Pattern", QLCChannel::Gobo } }, 20, 0, QLCFixtureDef::Laser)
           << add(m_doc, "Hazer", { out1 }, 30, 0, QLCFixtureDef::Hazer)
           << add(m_doc, "Smoke", { out1 }, 40, 0, QLCFixtureDef::Smoke);
    int address = 50;
    for (int b : { Fixture::MachineryBehaviour, Fixture::OneShotBehaviour, Fixture::SwitchBehaviour,
                   Fixture::HazardBurstBehaviour, Fixture::HazardRunningBehaviour })
    {
        others << add(m_doc, QString("Machine %1").arg(b), { out1 }, quint32(address));
        others.constLast()->setBehaviourSetting(b);
        address += 10;
    }
    Fixture *foggy = add(m_doc, "Fog and light", { kDim, fog }, 120);

    const QList<QPair<const char *, QHash<QString, double> > > effects = {
        { "freeze.js", {} }, { "freeze.js", { { "ago", 1.0 } } }, { "rewind.js", { { "howFar", 8.0 }, { "speed", 1.0 } } },
        { "stutter.js", {} }, { "echo.js", {} } };
    // They were on; they are off now, and stay off whatever is played back.
    for (const auto &e : effects)
    {
        QLCPalette *fx = effect(m_doc, e.first, e.second);
        const auto all = [others](uchar v) {
            QHash<int, uchar> look{ { 0, 255 }, { 1, v }, { 120, 255 }, { 121, v } };
            for (const Fixture *f : others)
                look.insert(int(f->address()), v);
            return look;
        };
        m_player->play([all](qint64) { return all(250); });
        m_show->wait(1500);
        m_player->play([all](qint64) { return all(0); });
        m_show->wait(100);
        QList<Fixture *> everything = others;
        everything << p << foggy;
        Scene *hit = layer(m_doc, everything, { fx });
        hit->start(m_doc->masterTimer(), FunctionParent::master());
        for (int i = 0; i < 100; ++i)
        {
            m_show->step();
            for (const Fixture *f : std::as_const(others))
                QVERIFY2(out(m_doc, f, 0) == 0, qPrintable(QString("%1 came on with %2").arg(f->name(), e.first)));
            QVERIFY2(out(m_doc, foggy, 1) == 0, e.first);
        }
        hit->stop(FunctionParent::master());
        m_show->wait(100);
    }
}

void OutputTape_Test::aMachineOnALightsAddressIsNoLight()
{
    // A relay for the curtain patched, by mistake, on a par's green.
    Fixture *p = par(m_doc, 0), *relay = add(m_doc, "Relay", { { "Output", QLCChannel::Intensity } }, 200);
    relay->setBehaviourSetting(Fixture::MachineryBehaviour);
    relay->setAddress(2);
    for (const char *script : { "freeze.js", "echo.js" })
    {
        Scene *hit = layer(m_doc, { p, relay }, { effect(m_doc, script) });
        m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 1, 200 }, { 2, 200 } }; });
        m_show->wait(1500);
        hit->start(m_doc->masterTimer(), FunctionParent::master());
        m_show->step(5);
        m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 1, 0 }, { 2, 90 } }; });
        m_show->step(3);
        for (int i = 0; i < 40; ++i)
        {
            m_show->step();
            QCOMPARE(out(m_doc, relay, 0), 90);
        }
        hit->stop(FunctionParent::master());
        m_show->step(3);
    }
}

void OutputTape_Test::stopAllAndOperateClearIt()
{
    Fixture *p = par(m_doc, 0);
    QLCPalette *fx = effect(m_doc, "freeze.js", { { "ago", 1.0 } });
    Scene *freeze = layer(m_doc, { p }, { fx });
    const auto play = [&]() {
        m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 1, 255 } }; });
        m_show->wait(1500);
        m_player->play({});
    };
    const auto lit = [&]() {
        freeze->start(m_doc->masterTimer(), FunctionParent::master());
        m_show->step(5);
        const bool on = out(m_doc, p, 0) > 0;
        freeze->stop(FunctionParent::master());
        m_show->step(3);
        return on;
    };
    play();
    m_show->step(2);
    QVERIFY(lit());                                 // a second ago it was

    play();
    m_doc->effectScriptRunner()->stopAtOnce();      // STOP ALL
    m_show->step(2);
    QVERIFY(!lit());

    play();
    m_show->ticking([this]() { m_doc->setMode(Doc::Design); });
    m_show->ticking([this]() { m_doc->setMode(Doc::Operate); });
    m_show->step(2);
    QVERIFY(!lit());

    // One playing at the time goes dark with all the rest.
    play();
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    QVERIFY(out(m_doc, p, 0) > 0);
    m_doc->effectScriptRunner()->stopAtOnce();
    freeze->stop(FunctionParent::master());
    m_show->step(2);
    QCOMPARE(out(m_doc, p, 0), 0);
}

void OutputTape_Test::aPatchChangeClearsIt()
{
    // What was a par's red is a machine's now: a Freeze on at the time lets go.
    Fixture *p = par(m_doc, 0);
    QLCPalette *fx = effect(m_doc, "freeze.js", { { "ago", 0.5 } });
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 1, 255 } }; });
    m_show->wait(1500);
    Scene *freeze = layer(m_doc, { p }, { fx });
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    m_player->play({});
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 255);

    p->setAddress(100);
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 0);
    Fixture *curtain = add(m_doc, "Curtain", { { "Open", QLCChannel::Intensity } }, 0);
    curtain->setBehaviourSetting(Fixture::MachineryBehaviour);
    m_show->step(50);
    QCOMPARE(out(m_doc, curtain, 0), 0);

    // Marked as a hazard while it is held: let go at once.
    m_player->play([](qint64) { return QHash<int, uchar>{ { 100, 255 }, { 101, 255 } }; });
    m_show->wait(1000);
    freeze->stop(FunctionParent::master());
    m_show->step(3);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    m_player->play({});
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 255);
    p->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    m_show->step(3);
    QCOMPARE(out(m_doc, p, 0), 0);
    freeze->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::aSecondPressHasTheShowNotTheFreeze()
{
    Fixture *p = par(m_doc, 0), *m = mover(m_doc, 10);
    QLCPalette *fx = effect(m_doc, "freeze.js");
    QLCPalette *back = effect(m_doc, "freeze.js", { { "ago", 0.5 }, { "movers", 1 } });
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) {
        const uchar v = ramp(ms, from);
        return QHash<int, uchar>{ { 0, 255 }, { 1, v }, { 10, v }, { 13, 255 } };
    });
    m_show->wait(1000);
    Scene *first = layer(m_doc, { p, m }, { fx }), *second = layer(m_doc, { p, m }, { back });
    first->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->wait(2000);
    first->stop(FunctionParent::master());
    m_show->step(2);
    const int now = ramp(m_show->now(), from);
    second->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(4);
    // Half a second ago the first one was on: the show under it was there.
    QVERIFY2(qAbs(out(m_doc, p, 1) - (now - 25)) <= 1, qPrintable(QString("%1 at %2").arg(out(m_doc, p, 1)).arg(now)));
    QCOMPARE(out(m_doc, m, 0), out(m_doc, p, 1));
    second->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::aHeadGoesBackToWhereItWasLeft()
{
    // The look that pointed it is over: nothing sets its pan, it just stands.
    Fixture *m = mover(m_doc, 0);
    QLCPalette *fx = effect(m_doc, "rewind.js", { { "howFar", 1.0 }, { "speed", 1.0 } });
    const qint64 from = m_show->now();
    m_player->play([from](qint64 ms) { return QHash<int, uchar>{ { 0, ramp(ms, from) }, { 4, 77 }, { 3, 255 } }; });
    m_show->wait(1500);
    m_player->play({});
    m_show->step(5);
    const int left = out(m_doc, m, 0);
    Scene *hit = layer(m_doc, { m }, { fx });
    for (int i = 0; i < 2; ++i)                     // the second as the first
    {
        hit->start(m_doc->masterTimer(), FunctionParent::master());
        m_show->wait(700);
        // Three quarters of the way back over what it did in that second.
        const int then = i == 0 ? left - 28 : left + 8;
        QVERIFY2(qAbs(out(m_doc, m, 0) - then) <= 4, qPrintable(QString("%1, not %2").arg(out(m_doc, m, 0)).arg(then)));
        m_show->wait(500);
        QCOMPARE(out(m_doc, m, 0), left);
        QCOMPARE(out(m_doc, m, 4), 77);
        QCOMPARE(out(m_doc, m, 3), 0);
        hit->stop(FunctionParent::master());
        m_show->step(3);
        QCOMPARE(out(m_doc, m, 0), left);
        m_player->play([from](qint64 ms) { return QHash<int, uchar>{ { 0, uchar(ramp(ms, from) / 2) }, { 3, 255 } }; });
        m_show->wait(1000);
        m_player->play([left](qint64) { return QHash<int, uchar>{ { 0, uchar(left) } }; });
        m_show->step(2);
        m_player->play({});
        m_show->step(2);
    }
}

void OutputTape_Test::aShutterNothingSetsStaysOpen()
{
    Fixture *f = add(m_doc, "Shuttered", { kDim, kShutter }, 0);
    QLCPalette *fx = effect(m_doc, "rewind.js", { { "howFar", 0.6 }, { "speed", 1.0 } });
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 } }; });
    m_show->wait(1000);
    const int open = out(m_doc, f, 1);            // the desk opens it (Universe::setAutoOpenRules())
    QVERIFY(open >= 10);
    Scene *hit = layer(m_doc, { f }, { fx });
    hit->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 60; ++i)                    // not one dark frame, on the way out either
    {
        m_show->step();
        QCOMPARE(out(m_doc, f, 1), open);
        QCOMPARE(out(m_doc, f, 0), 255);
    }
    hit->stop(FunctionParent::master());
    m_show->step(3);
    QCOMPARE(out(m_doc, f, 1), open);
}

void OutputTape_Test::theMastersAndTheDeskAreOverIt()
{
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 200 }, { 1, 200 } }; });
    Scene *freeze = layer(m_doc, { p }, { effect(m_doc, "freeze.js", { { "ago", 0.5 } }) });
    m_show->wait(1000);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    m_player->play({});
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 200);
    InputOutputMap *io = m_doc->inputOutputMap();
    io->setGrandMasterValue(127);
    m_show->step(2);
    QVERIFY(qAbs(out(m_doc, p, 0) - 100) <= 1);
    io->setGrandMasterValue(255);
    m_show->step(2);
    QCOMPARE(out(m_doc, p, 0), 200);

    // What a person holds on the desk is over it, and is not on the tape.
    Universe *u = io->universe(0);
    QSharedPointer<GenericFader> desk = u->requestFader(Universe::SimpleDesk);
    FadeChannel fc(m_doc, p->id(), 0);
    fc.setTarget(33);
    fc.setCurrent(33);
    fc.addFlag(FadeChannel::Override);
    desk->replaceAll({ fc });
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 33);
    QCOMPARE(int(uchar(u->tape()->at(m_show->now()).at(0))), 0);
    u->dismissFader(desk);
    m_show->step(2);
    QCOMPARE(out(m_doc, p, 0), 200);
    freeze->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::otherEffectsDoNotScaleIt()
{
    // A strobe by level under it: frozen lit, it stays lit.
    Fixture *l = led(m_doc, 0), *p = par(m_doc, 10);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 240 }, { 10, 240 }, { 11, 240 } }; });
    Scene *strobe = layer(m_doc, { l, p }, { effect(m_doc, "strobe.js", { { "use", 1 }, { "rate", 2 }, { "length", 50 } }) });
    Scene *freeze = layer(m_doc, { l, p }, { effect(m_doc, "freeze.js") });
    m_show->wait(500);
    // The later cue first: what comes after it does not go over it either.
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(4);
    strobe->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 80; ++i)
    {
        m_show->step();
        QCOMPARE(out(m_doc, l, 0), 240);
        QCOMPARE(out(m_doc, p, 0), 240);
    }
    freeze->stop(FunctionParent::master());
    bool dark = false;
    for (int i = 0; i < 80; ++i)
    {
        m_show->step();
        dark = dark || out(m_doc, l, 0) == 0;
    }
    QVERIFY(dark);
    strobe->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::anOverrideHitGoesOverIt()
{
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 100 }, { 1, 100 } }; });
    Scene *freeze = layer(m_doc, { p }, { effect(m_doc, "freeze.js", { { "ago", 0.3 } }) });
    m_show->wait(1000);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    m_player->play({});

    Scene *flash = layer(m_doc, { p }, {});
    flash->setValue(p->id(), 0, 255);
    flash->setValue(p->id(), 1, 0);
    flash->setValue(p->id(), 3, 255);
    flash->setFadePriority(Universe::HitOverride);
    flash->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 255);
    QCOMPARE(out(m_doc, p, 1), 0);
    QCOMPARE(out(m_doc, p, 3), 255);
    // It was seen, so it is on the tape; what was held under it is not.
    const QByteArray kept = m_doc->inputOutputMap()->universe(0)->tape()->at(m_show->now());
    QCOMPARE(int(uchar(kept.at(0))), 255);
    QCOMPARE(int(uchar(kept.at(3))), 255);
    flash->stop(FunctionParent::master());
    m_show->step(5);
    QCOMPARE(out(m_doc, p, 0), 100);
    freeze->stop(FunctionParent::master());
    m_show->step(3);
}

void OutputTape_Test::aFadeOutMovesAHeadSmoothly()
{
    /* Let go of over a second: the head goes from where it was held to where
       the show has it, its two bytes as one number, and its gobo changes once. */
    Fixture *m = mover(m_doc, 0);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 40 }, { 1, 250 }, { 3, 255 }, { 4, 20 } }; });
    QLCPalette *fx = effect(m_doc, "freeze.js");
    Scene *freeze = layer(m_doc, { m }, { fx });
    freeze->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);     // as a cue's
    freeze->setFadeOutSpeed(1000);
    m_show->wait(500);
    freeze->start(m_doc->masterTimer(), FunctionParent::master());
    m_show->step(5);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 60 }, { 1, 10 }, { 3, 255 }, { 4, 120 } }; });
    m_show->step(5);
    const auto pan = [&]() { return out(m_doc, m, 0) * 256 + out(m_doc, m, 1); };
    QCOMPARE(pan(), 40 * 256 + 250);
    freeze->stop(FunctionParent::master());
    int was = pan(), gobos = 0, gobo = out(m_doc, m, 4), between = 0;
    for (int i = 0; i < 70; ++i)
    {
        m_show->step();
        QVERIFY2(pan() >= was, qPrintable(QString("back from %1 to %2").arg(was).arg(pan())));
        QVERIFY2(pan() - was < 600, qPrintable(QString("jumped from %1 to %2").arg(was).arg(pan())));
        between += pan() > 41 * 256 && pan() < 60 * 256;
        was = pan();
        gobos += out(m_doc, m, 4) != gobo;
        gobo = out(m_doc, m, 4);
        QVERIFY(gobo == 20 || gobo == 120);
        QCOMPARE(out(m_doc, m, 3), 255);
    }
    QVERIFY(between > 20);
    QCOMPARE(pan(), 60 * 256 + 10);
    QCOMPARE(gobos, 1);
}

void OutputTape_Test::blindHasNoTape()
{
    Fixture *p = par(m_doc, 0);
    m_player->play([](qint64) { return QHash<int, uchar>{ { 0, 255 }, { 1, 255 } }; });
    QLCPalette *fx = effect(m_doc, "freeze.js");
    m_show->wait(1000);
    // As BlindEffects makes one: by its own clock, off the stage.
    EffectInstance inst(m_doc, layer(m_doc, { p }, { fx })->id(), fx->id());
    inst.setOffStageClock(100);
    inst.runTick();
    QVERIFY(inst.isValid());
    QVERIFY(inst.dmxWrites().isEmpty());
}

QTEST_MAIN(OutputTape_Test)
