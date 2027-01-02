/*
  Q Light Controller Plus
  followspotfeel_test.cpp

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

#include <QtTest>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include <QMutex>
#include <QThread>
#include <cmath>
#include <functional>

#include "followspotfeel_test.h"
// Review 0.4.10: the stub pad and the jobs (before the define below).
#include <QDir>
#include <QScopeGuard>
#include "../iopluginstub/iopluginstub.h"
#include "ioplugincache.h"
#include "controllerjobs.h"
#include "qlcfile.h"
#include "../common/stdprelude.h"       // every std header, before the define
#define private public                  // MasterTimer::timerTick(), the controller's state
#define protected public                // Universe::processFaders()
#include "mastertimer.h"
#include "universe.h"
#include "programmercontroller.h"
#include "effectscriptrunner.h"
#undef protected
#undef private
#include "monitorproperties.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "qlcphysical.h"
#include "stagetarget.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "dmxsource.h"
#include "followspotmover.h"
#include "followspotdrive.h"
#include "followspotoperator.h"
#include "venuecorrections.h"
#include "effectinstance.h"
#include "effectscript.h"
#include "aimsolver.h"
#include "panturn.h"
#include "stageplatform.h"
#include "fixture.h"
#include "truss.h"
#include "scene.h"
#include "doc.h"
#include "focussession.h"
#include "refinesession.h"
#include "padrun.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"

/* How the follow spot feels, measured on the real path: the stick's value
   as the controller's input slot gets it, ProgrammerController's tick, the
   MasterTimer writing the scene, DMX out -- and from that DMX, where each
   beam lands on the stage. Two heads on a pipe 6 m up, 4 m apart: one with
   16-bit pan and tilt, one with 8-bit only. */

namespace
{

const quint32 kStickUniverse = 9;

struct Rig
{
    Fixture *fine = nullptr;     ///< 16-bit pan/tilt
    Fixture *coarse = nullptr;   ///< 8-bit pan/tilt
    StageTarget *subject = nullptr;
    QLCPalette *aim = nullptr;
    QLCPalette *follow = nullptr;
    Scene *targetScene = nullptr;   ///< Aim + Followspot: the stick moves the subject
    Scene *freeScene = nullptr;     ///< Followspot alone: the stick flies the heads
    QVector3D home;

    /** Where the spots have it: flown, the show still has it at home. */
    QVector3D now() const { return subject->positionIn(0); }
};

QLCFixtureDef *moverDef(bool sixteenBit)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(sixteenBit ? "Spot 16bit" : "Spot 8bit");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    struct Ch { const char *name; QLCChannel::Group group; QLCChannel::ControlByte byte; };
    QList<Ch> chans;
    if (sixteenBit)
        chans = { { "Pan", QLCChannel::Pan, QLCChannel::MSB }, { "Pan fine", QLCChannel::Pan, QLCChannel::LSB },
                  { "Tilt", QLCChannel::Tilt, QLCChannel::MSB }, { "Tilt fine", QLCChannel::Tilt, QLCChannel::LSB },
                  { "Dimmer", QLCChannel::Intensity, QLCChannel::MSB } };
    else
        chans = { { "Pan", QLCChannel::Pan, QLCChannel::MSB }, { "Tilt", QLCChannel::Tilt, QLCChannel::MSB },
                  { "Dimmer", QLCChannel::Intensity, QLCChannel::MSB } };
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans[k].name);
        ch->setGroup(chans[k].group);
        ch->setControlByte(chans[k].byte);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        if (chans[k].group != QLCChannel::Intensity)
            head.addChannel(quint32(k));
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    return def;
}

Rig makeRig(Doc *doc)
{
    Rig rig;
    MonitorProperties *props = doc->monitorProperties();
    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    for (int i = 0; i < 2; ++i)
    {
        QLCFixtureDef *def = moverDef(i == 0);
        Fixture *f = new Fixture(doc);
        f->setName(i == 0 ? "Spot 16" : "Spot 8");
        f->setFixtureDefinition(def, def->modes().first());
        f->setUniverse(0);
        f->setAddress(100 + 10 * quint32(i));
        doc->addFixture(f);
        FixtureRigProps rp;
        rp.trussId = pipe->id();
        rp.trussOffset = i == 0 ? 1.0f : 5.0f;      // x = -2 m and +2 m
        rp.mountingType = Truss::TopHung;
        props->setFixtureRigProps(f->id(), rp);
        (i == 0 ? rig.fine : rig.coarse) = f;
    }

    rig.home = QVector3D(0.0f, 3.0f, 0.0f);
    rig.subject = props->addStageTarget();
    rig.subject->setName("Soloist");
    rig.subject->setPosition(rig.home);

    rig.aim = new QLCPalette(QLCPalette::Aim, doc);
    rig.aim->setName("On Soloist");
    rig.aim->setStageTargetId(rig.subject->id());
    doc->addPalette(rig.aim);
    rig.follow = new QLCPalette(QLCPalette::Effect, doc);
    rig.follow->setName("Followspot");
    rig.follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    doc->addPalette(rig.follow);

    rig.targetScene = new Scene(doc);
    rig.targetScene->setName("Follow Soloist");
    doc->addFunction(rig.targetScene);
    rig.freeScene = new Scene(doc);
    rig.freeScene->setName("Fly");
    doc->addFunction(rig.freeScene);
    for (Scene *s : { rig.targetScene, rig.freeScene })
    {
        s->addFixture(rig.fine->id());
        s->addFixture(rig.coarse->id());
    }
    rig.targetScene->addPalette(rig.aim->id());
    rig.targetScene->addPalette(rig.follow->id());
    rig.freeScene->addPalette(rig.follow->id());
    return rig;
}

QByteArray dmx(Doc *doc)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    const QByteArray out = ua.first()->preGMValues();
    doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

/* Where a head's beam lands on the plane z = @p planeZ, from its DMX. */
bool landing(Doc *doc, Fixture *f, const QByteArray &d, float planeZ, QVector3D &at)
{
    const QByteArray values = d.mid(int(f->address()), int(f->channels()));
    AimSolver::Frame frame;
    if (!AimSolver::frameFor(doc, f->id(), frame))
        return false;
    QVector3D dir;
    if (!AimSolver::headDirection(f, values, 0, doc->monitorProperties()->fixtureRigProps(f->id()), dir))
        return false;
    if (std::abs(dir.z()) < 1e-6f)
        return false;
    const float t = (planeZ - frame.position.z()) / dir.z();
    if (t <= 0)
        return false;
    at = frame.position + dir * t;
    return true;
}

double mean(const QVector<double> &v)
{
    double s = 0;
    for (double x : v)
        s += x;
    return v.isEmpty() ? 0 : s / v.size();
}

double stdev(const QVector<double> &v)
{
    const double m = mean(v);
    double s = 0;
    for (double x : v)
        s += (x - m) * (x - m);
    return v.size() < 2 ? 0 : std::sqrt(s / (v.size() - 1));
}

/* One run: a stick value held for @p ticks, each tick the controller's
   joystick tick then a MasterTimer frame. */
struct Run
{
    double speed16 = 0;     ///< m/s on the floor, the 16-bit head, steady part
    double speed8 = 0;      ///< the 8-bit head
    double targetSpeed = 0; ///< the subject (target mode)
    double cov16 = 0;       ///< per-frame floor step: stdev / mean (smoothness; 0 = even)
    double cov8 = 0;
    double zeros8 = 0;      ///< share of frames the 8-bit head did not move at all
    double maxStep8 = 0;    ///< its largest single-frame jump, metres
    int dmxSteps16 = 0;     ///< distinct 16-bit pan values seen
    int dmxSteps8 = 0;      ///< distinct 8-bit pan values seen
    double panRate16 = 0;   ///< degrees a second, from DMX
    double panRate8 = 0;
    QVector<double> steps16;
};

struct Harness
{
    Doc *doc;
    Rig rig;
    MasterTimer *timer;
    ProgrammerController *pc;

    void frame()
    {
        timer->timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    }

    /* One tick of each clock, in turn: the controller's joystick tick,
       the effect runner's (both main-thread timers in the app) and a
       MasterTimer frame. */
    /* Free-fly: the effect integrates over its own clock (real time), so
       its ticks are spaced as the app spaces them. */
    int spacingMs = 0;

    void tick()
    {
        if (spacingMs > 0)
            QThread::msleep(ulong(spacingMs));
        pc->applyDesignJoystick();
        doc->effectScriptRunner()->slotTick();
        frame();
    }

    void stick(uchar x, uchar y = 127)
    {
        pc->slotControllerInputChanged(kStickUniverse, 0, x, QString());
        pc->slotControllerInputChanged(kStickUniverse, 1, y, QString());
    }

    void bind()
    {
        // A DMX frame is 20 ms here (the real clocks: realTimers()).
        if (FollowSpotMover *m = pc->followSpotMover())
            m->setFixedDt(MasterTimer::tick() / 1000.0);
        pc->bindPanAxis();
        pc->slotControllerInputChanged(kStickUniverse, 0, 127, QString());
        pc->bindTiltAxis();
        pc->slotControllerInputChanged(kStickUniverse, 1, 127, QString());
    }

    void use(Scene *scene)
    {
        for (Scene *s : { rig.targetScene, rig.freeScene })
            if (s != scene && s->isRunning())
                s->stop(FunctionParent::master());
        for (int i = 0; i < 3; ++i)
        {
            frame();
            QCoreApplication::processEvents();
        }
        rig.subject->setPosition(rig.home);
        pc->m_focusedSceneId = scene->id();
        pc->m_stageAimValid = false;
        if (!scene->isRunning())
            scene->start(timer, FunctionParent::master());
        for (int i = 0; i < 10; ++i)
        {
            tick();
            QCoreApplication::processEvents();
        }
    }

    /* Hold the stick at @p x for @p ticks frames and measure the steady
       part (after @p settle frames). */
    Run hold(uchar x, int ticks = 150, int settle = 30, float planeZ = 0.0f)
    {
        Run r;
        stick(x);
        QVector<double> s16, s8;
        QSet<int> pans16, pans8;
        QVector3D prev16, prev8, prevT;
        bool have = false;
        double dist16 = 0, dist8 = 0, distT = 0;
        double pan16First = -1, pan16Last = 0, pan8First = -1, pan8Last = 0;
        int counted = 0;
        for (int i = 0; i < ticks; ++i)
        {
            tick();
            const QByteArray d = dmx(doc);
            QVector3D a16, a8;
            const bool ok = landing(doc, rig.fine, d, planeZ, a16) && landing(doc, rig.coarse, d, planeZ, a8);
            const QVector3D t = rig.now();
            if (i >= settle && ok && have)
            {
                const double d16 = (a16 - prev16).length(), d8 = (a8 - prev8).length();
                s16 << d16;
                s8 << d8;
                dist16 += d16;
                dist8 += d8;
                distT += (t - prevT).length();
                ++counted;
                const int a = int(rig.fine->address());
                const int p16 = (uchar(d.at(a)) << 8) | uchar(d.at(a + 1));
                const int p8 = uchar(d.at(int(rig.coarse->address())));
                pans16.insert(p16);
                pans8.insert(p8);
                pan16Last = 540.0 * p16 / 65535.0;
                pan8Last = 540.0 * p8 / 255.0;
                if (pan16First < 0)
                {
                    pan16First = pan16Last;
                    pan8First = pan8Last;
                }
            }
            if (ok)
            {
                prev16 = a16;
                prev8 = a8;
                prevT = t;
                have = true;
            }
        }
        stick(127);
        const double secs = counted * (MasterTimer::tick() / 1000.0);
        if (secs > 0)
        {
            r.speed16 = dist16 / secs;
            r.speed8 = dist8 / secs;
            r.targetSpeed = distT / secs;
            r.panRate16 = (pan16Last - pan16First) / secs;
            r.panRate8 = (pan8Last - pan8First) / secs;
        }
        r.cov16 = mean(s16) > 0 ? stdev(s16) / mean(s16) : 0;
        r.cov8 = mean(s8) > 0 ? stdev(s8) / mean(s8) : 0;
        int z = 0;
        for (double v : s8)
        {
            if (v < 1e-6)
                ++z;
            r.maxStep8 = qMax(r.maxStep8, v);
        }
        r.zeros8 = s8.isEmpty() ? 0 : double(z) / s8.size();
        r.dmxSteps16 = pans16.size();
        r.dmxSteps8 = pans8.size();
        r.steps16 = s16;
        return r;
    }
};

QString line(const QString &what, const Run &r)
{
    return QString("%1 | floor m/s 16b %2  8b %3  subject %4 | step CoV 16b %5  8b %6 | 8b frames still %7% "
                   "max jump %8 m | DMX pan values 16b %9  8b %10 | pan deg/s 16b %11  8b %12")
        .arg(what, -26)
        .arg(r.speed16, 0, 'f', 3).arg(r.speed8, 0, 'f', 3).arg(r.targetSpeed, 0, 'f', 3)
        .arg(r.cov16, 0, 'f', 3).arg(r.cov8, 0, 'f', 3)
        .arg(r.zeros8 * 100, 0, 'f', 0).arg(r.maxStep8, 0, 'f', 3)
        .arg(r.dmxSteps16).arg(r.dmxSteps8)
        .arg(r.panRate16, 0, 'f', 1).arg(r.panRate8, 0, 'f', 1);
}

}

void FollowSpotFeel_Test::initTestCase()
{
    m_doc = new Doc(this);
    /* The effect runner hears of starts and stops queued, as it does in
       the app (there the MasterTimer is another thread): here a direct
       call would come while the tick holds the universes it claims. */
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    MasterTimer *mt = m_doc->masterTimer();
    QObject::disconnect(mt, SIGNAL(functionStarted(quint32)), runner, SLOT(slotFunctionStarted(quint32)));
    QObject::disconnect(mt, SIGNAL(functionStopped(quint32)), runner, SLOT(slotFunctionStopped(quint32)));
    QObject::connect(mt, SIGNAL(functionStarted(quint32)), runner, SLOT(slotFunctionStarted(quint32)),
                     Qt::QueuedConnection);
    QObject::connect(mt, SIGNAL(functionStopped(quint32)), runner, SLOT(slotFunctionStopped(quint32)),
                     Qt::QueuedConnection);
}

void FollowSpotFeel_Test::cleanupTestCase()
{
    delete m_doc;
}

void FollowSpotFeel_Test::cleanup()
{
    MasterTimer *timer = m_doc->masterTimer();
    timer->m_stopAllFunctions = true;
    timer->timerTick();
    timer->timerTick();
    timer->m_stopAllFunctions = false;
    QCoreApplication::processEvents();
    m_doc->programmer()->clearAxisBindings();
    m_doc->clearContents();
}

/****************************************************************************
 * The feel, on its own
 ****************************************************************************/

/* The same stick throw left and right is the same speed, at every throw;
   inside the deadzone nothing, and no jump at its edge. */
void FollowSpotFeel_Test::theStickIsTheSameBothWays()
{
    for (double expo : { 0.0, 0.4, 1.0 })
    {
        double last = 0.0;
        for (int i = 0; i <= 100; ++i)
        {
            const double d = i / 100.0;
            const double right = FollowSpotDrive::shape(d, 0.1, expo);
            QCOMPARE(FollowSpotDrive::shape(-d, 0.1, expo), -right);
            QVERIFY2(right >= last, qPrintable(QString("not monotonic at %1").arg(d)));
            // Out of the deadzone it starts from nothing: no step at its edge.
            if (d > 0.1 && d < 0.12)
                QVERIFY2(right < 0.03, qPrintable(QString("jumps at the deadzone edge: %1").arg(right)));
            last = right;
        }
        QCOMPARE(FollowSpotDrive::shape(1.0, 0.1, expo), 1.0);
        QCOMPARE(FollowSpotDrive::shape(0.05, 0.1, expo), 0.0);
    }
    // Expo: fine near the centre (half throw well under half speed).
    QVERIFY(FollowSpotDrive::shape(0.55, 0.1, 0.4) < 0.5 * 0.85);

    FollowSpotDrive drive;
    drive.setCoarse(0.6, 0);
    const double r = drive.wanted().x();
    drive.setCoarse(-0.6, 0);
    QCOMPARE(drive.wanted().x(), -r);
}

/* From rest to full and back: the velocity rises and falls smoothly, never
   past what the stick asks (no overshoot), and never reverses on a stop. */
void FollowSpotFeel_Test::startsAndStopsAreEased()
{
    FollowSpotDrive drive;
    const double top = drive.settings().topSpeed;
    const double dt = 0.02;
    drive.setCoarse(1.0, 0);
    double v = 0, maxJump = 0;
    QVector<double> rise;
    for (int i = 0; i < 50; ++i)
    {
        drive.step(dt);
        const double nv = drive.velocity().x();
        QVERIFY2(nv >= v - 1e-12, qPrintable(QString("slowed while speeding up at %1").arg(i)));
        QVERIFY2(nv <= top + 1e-9, qPrintable(QString("overshot: %1 > %2").arg(nv).arg(top)));
        maxJump = qMax(maxJump, nv - v);
        rise << nv;
        v = nv;
    }
    // 95% of the way there within a quarter of a second, and no step bigger
    // than a quarter of Top Speed between two 20 ms frames (it was all of it).
    QVERIFY2(rise.at(12) > 0.95 * top, qPrintable(QString::number(rise.at(12))));
    QVERIFY2(maxJump < 0.25 * top, qPrintable(QString::number(maxJump)));
    QVERIFY(rise.first() > 0.0);        // it starts at once

    drive.setCoarse(0, 0);
    double stopJump = 0;
    for (int i = 0; i < 60; ++i)
    {
        drive.step(dt);
        const double nv = drive.velocity().x();
        QVERIFY2(nv <= v + 1e-12, qPrintable(QString("sped up while stopping at %1").arg(i)));
        QVERIFY2(nv >= 0.0, qPrintable(QString("reversed: %1").arg(nv)));
        stopJump = qMax(stopJump, v - nv);
        v = nv;
    }
    QVERIFY2(stopJump < 0.25 * top, qPrintable(QString::number(stopJump)));
    QCOMPARE(drive.velocity().x(), 0.0);   // stopped, not creeping
    QVERIFY(!drive.isActive());

    // Reversing hard: through zero once, no ringing.
    drive.setCoarse(1.0, 0);
    for (int i = 0; i < 50; ++i)
        drive.step(dt);
    drive.setCoarse(-1.0, 0);
    int signChanges = 0;
    double prev = drive.velocity().x();
    for (int i = 0; i < 80; ++i)
    {
        drive.step(dt);
        const double nv = drive.velocity().x();
        if ((nv < 0) != (prev < 0))
            ++signChanges;
        QVERIFY2(nv >= -top - 1e-9, qPrintable(QString("overshot the other way: %1").arg(nv)));
        prev = nv;
    }
    QCOMPARE(signChanges, 1);
}

/* How far it goes is the time the ticks took, however they are cut up: a
   second of 10 ms ticks, of 20 ms, of 33 ms, or a mixture, all the same. */
void FollowSpotFeel_Test::theTimeATickTookIsTheTimeMoved()
{
    auto travel = [](const QVector<double> &dts) {
        FollowSpotDrive d;
        d.setCoarse(1.0, 0);
        double x = 0, t = 0;
        int i = 0;
        while (t < 2.0 - 1e-9)
        {
            const double dt = qMin(dts.at(i++ % dts.size()), 2.0 - t);
            x += d.step(dt).x();
            t += dt;
        }
        return x;
    };
    const double ref = travel({ 0.02 });
    for (const QVector<double> &dts : { QVector<double>{ 0.01 }, QVector<double>{ 1.0 / 30 },
                                        QVector<double>{ 0.004, 0.036, 0.02, 0.031, 0.009 } })
    {
        const double x = travel(dts);
        QVERIFY2(qAbs(x - ref) < 1e-6 * ref, qPrintable(QString("%1 vs %2").arg(x, 0, 'f', 9).arg(ref, 0, 'f', 9)));
    }
    // Two seconds from rest at full: Top Speed for all but the ease in.
    const double top = FollowSpotDrive::kDefaultTopSpeed;
    // (the ease in costs 2 / kResponse seconds of Top Speed)
    const double eased = 2.0 * top - 2.0 / FollowSpotDrive::kResponse * top;
    QVERIFY2(qAbs(ref - eased) < 0.001, qPrintable(QString("%1, want %2").arg(ref).arg(eased)));

    // A stall is not one big jump; a burst of ticks at once is no time.
    TickClock clock(0.02);
    QCOMPARE(clock.next(), 0.02);       // the first tick: nominal
    QVERIFY(clock.next() < 0.02);       // straight after: next to nothing
    clock.setFixed(0.05);
    QCOMPARE(clock.next(), 0.05);
}

/* The D-pad's steps: x0.25, x0.5, x1, x1.5, x2, held at the ends. */
void FollowSpotFeel_Test::speedSteps()
{
    FollowSpotDrive d;
    QCOMPARE(d.multiplier(), 1.0);
    QVERIFY(d.stepMultiplier(1));
    QCOMPARE(d.multiplier(), 1.5);
    QVERIFY(d.stepMultiplier(1));
    QCOMPARE(d.multiplier(), 2.0);
    QVERIFY(!d.stepMultiplier(1));
    QCOMPARE(d.multiplier(), 2.0);
    for (double want : { 1.5, 1.0, 0.5, 0.25 })
    {
        QVERIFY(d.stepMultiplier(-1));
        QCOMPARE(d.multiplier(), want);
    }
    QVERIFY(!d.stepMultiplier(-1));
    d.setCoarse(1.0, 0);
    QCOMPARE(d.wanted().x(), 0.25 * d.settings().topSpeed);
    QCOMPARE(ProgrammerController::followSpotSpeedText(1.5), QString::fromUtf8("Speed ×1.5"));
    QCOMPARE(ProgrammerController::followSpotSpeedText(0.25), QString::fromUtf8("Speed ×0.25"));
}

/* followspot.js declares the same defaults the host uses when its look
   sets none (Top Speed a brisk walk, 6 ft/s). */
void FollowSpotFeel_Test::theScriptAndTheHostAgree()
{
    EffectScript script;
    QVERIFY(script.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js"));
    QHash<QString, EffectScript::ParamDef> defs;
    for (const EffectScript::ParamDef &d : script.paramDefs())
        defs.insert(d.name, d);
    QVERIFY(defs.contains("topSpeed") && defs.contains("fineStick") && defs.contains("responseCurve"));
    QCOMPARE(defs.value("topSpeed").unit, QString("cm/s"));
    QVERIFY(qAbs(defs.value("topSpeed").defaultValue / 100.0 - FollowSpotDrive::kDefaultTopSpeed) < 1e-6);
    QVERIFY(qAbs(defs.value("fineStick").defaultValue / 100.0 - FollowSpotDrive::kDefaultFineShare) < 1e-6);
    QVERIFY(qAbs(defs.value("responseCurve").defaultValue / 100.0 - FollowSpotDrive::kDefaultExpo) < 1e-6);
    // 6 ft/s, a brisk walk.
    QVERIFY(qAbs(FollowSpotDrive::kDefaultTopSpeed - 6 * 0.3048) < 1e-9);
    // Title Case where the Show Tree names them (the description up to "(").
    for (const char *name : { "topSpeed", "fineStick", "responseCurve" })
    {
        const QString label = defs.value(name).description.section(QLatin1Char('('), 0, 0).trimmed();
        for (const QString &w : label.split(QLatin1Char(' ')))
            QVERIFY2(w.at(0).isUpper(), qPrintable(label));
    }
}

/****************************************************************************
 * On the real path
 ****************************************************************************/

/* The left stick at full throw: the subject walks at Top Speed (a brisk
   walk), and every DMX frame moves it the same distance. */
void FollowSpotFeel_Test::theSubjectWalksAtTopSpeedEvenly()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.use(h.rig.targetScene);
    const Run r = h.hold(255, 100, 20);
    const double top = FollowSpotDrive::kDefaultTopSpeed;
    QVERIFY2(qAbs(r.targetSpeed - top) < 0.01 * top, qPrintable(QString::number(r.targetSpeed)));
    QVERIFY2(r.cov16 < 0.03, qPrintable(QString("16-bit head's floor steps uneven: CoV %1").arg(r.cov16)));
}

/* The controller's tick and the MasterTimer are two clocks; whichever runs
   more often, or late, every DMX frame moves the subject once by one
   frame's time (it was: frames with no move, frames with two). */
void FollowSpotFeel_Test::everyFrameMovesOnceWhateverTheClocks()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.use(h.rig.targetScene);
    h.stick(255);
    // The controller ticks 0, 1, 2 or 3 times between frames, as two
    // drifting 50 Hz clocks (and a busy main thread) do.
    const int pattern[] = { 1, 1, 0, 2, 1, 3, 0, 1, 2, 0, 1, 1 };
    for (int i = 0; i < 40; ++i)            // up to speed
        h.tick();
    QVector<double> steps;
    QVector3D prev = h.rig.now();
    for (int i = 0; i < 120; ++i)
    {
        for (int k = 0; k < pattern[i % 12]; ++k)
            h.pc->applyDesignJoystick();
        h.frame();
        const QVector3D now = h.rig.now();
        steps << double((now - prev).length());
        prev = now;
    }
    h.stick(127);
    const double m = mean(steps), cov = stdev(steps) / m;
    QVERIFY2(cov < 0.01, qPrintable(QString("per-frame step CoV %1 (mean %2 mm)").arg(cov).arg(m * 1000)));
    QVERIFY2(qAbs(m - FollowSpotDrive::kDefaultTopSpeed * 0.02) < 0.001, qPrintable(QString::number(m)));
}

/* Left and right, the same throw: the same speed on the stage, at full,
   half and light throw (within 1%). */
void FollowSpotFeel_Test::leftAndRightAtTheSameSpeed()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    for (const QPair<uchar, uchar> &lr : { qMakePair(uchar(0), uchar(255)), qMakePair(uchar(64), uchar(191)),
                                          qMakePair(uchar(100), uchar(155)) })
    {
        h.use(h.rig.targetScene);
        const Run l = h.hold(lr.first, 80, 20);
        h.use(h.rig.targetScene);
        const Run r = h.hold(lr.second, 80, 20);
        QVERIFY2(l.targetSpeed > 0.05, qPrintable(QString::number(l.targetSpeed)));
        QVERIFY2(qAbs(l.targetSpeed - r.targetSpeed) < 0.01 * l.targetSpeed,
                 qPrintable(QString("%1 / %2: %3 vs %4 m/s").arg(lr.first).arg(lr.second)
                            .arg(l.targetSpeed).arg(r.targetSpeed)));
        // The 16-bit head's beam on the floor too.
        QVERIFY2(qAbs(l.speed16 - r.speed16) < 0.02 * l.speed16,
                 qPrintable(QString("floor %1 vs %2").arg(l.speed16).arg(r.speed16)));
    }
}

/* The right stick is fine (a fifth of Top Speed at full throw), the two
   sticks add, and the D-pad's step scales them both. */
void FollowSpotFeel_Test::fineStickAndSpeedStepAdd()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    const double top = FollowSpotDrive::kDefaultTopSpeed;
    auto speed = [&](float fine, uchar coarse) {
        h.use(h.rig.targetScene);
        h.pc->m_fineNormX = fine;
        const Run r = h.hold(coarse, 80, 25);
        h.pc->m_fineNormX = 0.5f;
        return r.targetSpeed;
    };
    const double fineOnly = speed(1.0f, 127);
    QVERIFY2(qAbs(fineOnly - 0.2 * top) < 0.01 * top, qPrintable(QString::number(fineOnly)));
    const double both = speed(1.0f, 255);
    QVERIFY2(qAbs(both - 1.2 * top) < 0.01 * top, qPrintable(QString::number(both)));
    const double against = speed(0.0f, 255);
    QVERIFY2(qAbs(against - 0.8 * top) < 0.01 * top, qPrintable(QString::number(against)));

    h.pc->followSpotMover()->setMultiplier(2.0);
    const double doubled = speed(0.5f, 255);
    QVERIFY2(qAbs(doubled - 2.0 * top) < 0.02 * top, qPrintable(QString::number(doubled)));
    h.pc->followSpotMover()->setMultiplier(0.25);
    const double quarter = speed(0.5f, 255);
    QVERIFY2(qAbs(quarter - 0.25 * top) < 0.01 * top, qPrintable(QString::number(quarter)));
    h.pc->followSpotMover()->setMultiplier(1.0);
}

/* Top Speed, Fine Stick and Response Curve are the follow spot look's. */
void FollowSpotFeel_Test::topSpeedIsTheLooks()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.rig.follow->setEffectParamValue("topSpeed", 300.0);     // cm/s
    h.rig.follow->setEffectParamValue("responseCurve", 0.0);
    h.bind();
    h.use(h.rig.targetScene);
    const Run full = h.hold(255, 80, 25);
    QVERIFY2(qAbs(full.targetSpeed - 3.0) < 0.03, qPrintable(QString::number(full.targetSpeed)));
    QCOMPARE(h.pc->followSpotMover()->settings().expo, 0.0);
    // Straight response: half the throw past the deadzone is half the speed.
    h.use(h.rig.targetScene);
    const double dz = h.pc->followSpotMover()->settings().deadzone;
    const uchar half = uchar(qRound(127.5 + 127.5 * (dz + (1 - dz) / 2)));
    const Run r = h.hold(half, 80, 25);
    QVERIFY2(qAbs(r.targetSpeed - 1.5) < 0.05, qPrintable(QString::number(r.targetSpeed)));
}

/* A 16-bit head's beam moves every frame by an even step; an 8-bit one
   can only move by its DMX step, whatever the software does. */
void FollowSpotFeel_Test::aSixteenBitHeadGlides()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.use(h.rig.targetScene);
    const Run r = h.hold(255, 100, 20);
    QVERIFY2(r.cov16 < 0.03, qPrintable(QString::number(r.cov16)));
    QVERIFY2(r.dmxSteps16 >= 75, qPrintable(QString::number(r.dmxSteps16)));   // a new value nearly every frame
    QVERIFY2(r.zeros8 > 0.3, qPrintable(QString::number(r.zeros8)));          // the 8-bit head holds, then jumps
}

/* Free-fly (no Aim look): the effect pans each head at the host's speed
   over its throw -- Top Speed at full throw, the same both ways -- over
   the time its ticks really took. */
void FollowSpotFeel_Test::freeFlyPansAtTopSpeedBothWays()
{
    Rig rig = makeRig(m_doc);
    EffectInstance inst(m_doc, rig.freeScene->id(), rig.follow->id());
    QVERIFY(inst.isValid());
    const QVector3D centre = m_doc->monitorProperties()->stageCentre();
    auto panRate = [&](double vx) {
        QHash<QString, QVariantMap> ch;
        QVariantMap jd;
        jd["pan"] = 0.5;
        jd["tilt"] = 0.5;
        jd["vx"] = vx;
        jd["vy"] = 0.0;
        jd["cx"] = double(centre.x());
        jd["cy"] = double(centre.y());
        jd["cz"] = double(centre.z());
        ch.insert("joystick", jd);
        inst.setDataChannels(ch);
        qint64 ms = 1000;
        inst.setOffStageClock(ms);
        inst.runTick();
        const double from = inst.lastIntentDegrees().value(rig.fine->id()).x();
        const qint64 start = ms;
        for (int i = 0; i < 25; ++i)
        {
            ms += (i % 3 == 0) ? 30 : 15;       // uneven ticks
            inst.setOffStageClock(ms);
            inst.runTick();
        }
        return (inst.lastIntentDegrees().value(rig.fine->id()).x() - from) / ((ms - start) / 1000.0);
    };
    const double top = FollowSpotDrive::kDefaultTopSpeed;
    const double right = panRate(top);
    const double left = panRate(-top);
    AimSolver::Frame frame;
    QVERIFY(AimSolver::frameFor(m_doc, rig.fine->id(), frame));
    const double throwM = double((frame.position - centre).length());
    const double want = qRadiansToDegrees(top / throwM);
    QVERIFY2(qAbs(right - want) < 0.02 * want, qPrintable(QString("%1 deg/s, want %2").arg(right).arg(want)));
    QVERIFY2(qAbs(left + right) < 0.01 * want, qPrintable(QString("%1 vs %2").arg(left).arg(right)));
}


/****************************************************************************
 * Where the operator stands
 ****************************************************************************/

namespace
{
/* The subject's floor point after the stick is held at (@p x, @p y) for
   @p ticks frames, from the rig's home. */
QVector3D pushed(Harness &h, uchar x, uchar y, int ticks = 40)
{
    h.use(h.rig.targetScene);
    const QVector3D from = h.rig.now();
    h.stick(x, y);
    for (int i = 0; i < ticks; ++i)
        h.tick();
    h.stick(127, 127);
    return h.rig.now() - from;
}

QString str(const QVector3D &v)
{
    return QString("(%1, %2)").arg(double(v.x()), 0, 'f', 3).arg(double(v.y()), 0, 'f', 3);
}
}

/* From every preset the stick pushed up sends the subject the way the
   operator faces -- away from where they stand -- and right is their right. */
void FollowSpotFeel_Test::stickUpGoesAwayFromTheOperator()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    MonitorProperties *mp = m_doc->monitorProperties();
    for (FollowSpotOperator::Preset p : FollowSpotOperator::presets())
    {
        const FollowSpotOperator op = FollowSpotOperator::fromPreset(p);
        h.pc->setFollowSpotOperator(op);
        QCOMPARE(h.pc->followSpotOperator(), op);
        QCOMPARE(h.pc->followSpotMover()->facing(), op.facing);
        const double r = qDegreesToRadians(double(op.facing));
        const QVector3D fwd(float(std::sin(r)), float(-std::cos(r)), 0.0f);
        const QVector3D right(float(std::cos(r)), float(std::sin(r)), 0.0f);
        const QPointF at = op.position(mp);
        const QVector3D stands(float(at.x()), float(at.y()), 0.0f);

        const QVector3D home = h.rig.home;
        const QVector3D up = pushed(h, 127, 0);
        const QString name = FollowSpotOperator::presetName(p);
        QVERIFY2(up.length() > 0.2f, qPrintable(name + " " + str(up)));
        QVERIFY2(QVector3D::dotProduct(up.normalized(), fwd) > 0.99f, qPrintable(name + " up " + str(up)));
        // Away from them: further from where they stand.
        QVERIFY2((home + up - stands).length() > (home - stands).length() + 0.2f,
                 qPrintable(name + " up " + str(up) + " from " + str(stands)));
        QVERIFY2(qAbs(up.z()) < 1e-5f, qPrintable(name));

        const QVector3D toRight = pushed(h, 255, 127);
        QVERIFY2(QVector3D::dotProduct(toRight.normalized(), right) > 0.99f,
                 qPrintable(name + " right " + str(toRight)));
    }
    h.pc->setFollowSpotOperator(FollowSpotOperator());
}

/* Front of house -- every show that never sets one -- is as it was across
   (right is stage left, +X) and the stick pushed up goes upstage (-Y),
   away from the house. */
void FollowSpotFeel_Test::frontOfHouseKeepsItsRightAndGoesUpstage()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    QVERIFY(h.pc->followSpotOperator().isFrontOfHouse());
    QCOMPARE(h.pc->followSpotMover()->facing(), 0);
    QVERIFY(h.pc->followSpotOperator().viewpointText().isEmpty());
    const QVector3D right = pushed(h, 255, 127);
    QVERIFY2(right.x() > 0.2f && qAbs(right.y()) < 0.01f * right.x(), qPrintable(str(right)));
    const QVector3D left = pushed(h, 0, 127);
    QVERIFY2(qAbs(left.x() + right.x()) < 0.01f * right.x(), qPrintable(str(left) + str(right)));
    const QVector3D up = pushed(h, 127, 0);
    QVERIFY2(up.y() < -0.2f && qAbs(up.x()) < 0.01f * -up.y(), qPrintable(str(up)));   // the last push's glide aside
    // The same speed as across: only the direction is the operator's.
    QVERIFY2(qAbs(up.length() - right.length()) < 0.01f * right.length(), qPrintable(str(up) + str(right)));

    // The turn is the sticks', worked out once: the same as onFloor().
    const QPointF w = FollowSpotOperator::onFloor(0.3, 0.7, 270);
    QVERIFY(qAbs(w.x() - (-0.7)) < 1e-9 && qAbs(w.y() - (-0.3)) < 1e-9);
}

/* Free-fly (no Aim look: each head flown from the stick) is the head's own
   pan and tilt, from wherever it is seen: not turned. */
void FollowSpotFeel_Test::freeFlyIsNotTurned()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.pc->setFollowSpotOperator(FollowSpotOperator::fromPreset(FollowSpotOperator::StageLeftTower));
    h.use(h.rig.freeScene);
    h.stick(255, 127);
    for (int i = 0; i < 30; ++i)
        h.tick();
    const QPointF v = h.pc->followSpotMover()->velocity();
    h.stick(127, 127);
    QVERIFY2(v.x() > 0.5 && qAbs(v.y()) < 1e-6, qPrintable(QString("%1, %2").arg(v.x()).arg(v.y())));
    h.pc->setFollowSpotOperator(FollowSpotOperator());
}

namespace
{
QByteArray saveShow(Doc *doc)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    w.writeStartElement("Workspace");
    doc->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
    return xml;
}

bool loadShow(Doc *doc, const QByteArray &xml)
{
    doc->clearContents();
    QXmlStreamReader r(xml);
    r.readNextStartElement();       // Workspace
    r.readNextStartElement();       // Engine
    return doc->loadXML(r, false);
}
}

/* Kept per controller and per venue, with the show: through a save and a
   load each comes back where it was set, and a venue renamed takes its own. */
void FollowSpotFeel_Test::theOperatorIsKeptPerStickAndVenue()
{
    ProgrammerController *pc = m_doc->programmer();
    FollowSpotOperator sl = FollowSpotOperator::fromPreset(FollowSpotOperator::StageLeftTower);
    sl.facing = 255;
    sl.eyeMm = 4572;
    const FollowSpotOperator boh = FollowSpotOperator::fromPreset(FollowSpotOperator::BackOfHouse);
    const FollowSpotOperator us = FollowSpotOperator::fromPreset(FollowSpotOperator::Upstage);
    pc->setFollowSpotOperatorFor("Hall", "DUALSHOCK 4", sl);
    pc->setFollowSpotOperatorFor("Hall", QString(), boh);
    pc->setFollowSpotOperatorFor(QString(), "DualSense", us);
    // The venue's for any stick stands in for a stick it has none for.
    QCOMPARE(pc->followSpotOperatorFor("Hall", "Xbox"), boh);
    QVERIFY(pc->followSpotOperatorFor("Barn", "DUALSHOCK 4").isFrontOfHouse());
    // Front of house set where nothing else was is not kept (the show saves as before).
    pc->setFollowSpotOperatorFor("Barn", "Xbox", FollowSpotOperator());
    QCOMPARE(pc->followSpotOperators().size(), 3);

    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("<FollowSpotOperators>"), xml.constData());
    QVERIFY(xml.contains("Venue=\"Hall\""));
    QVERIFY(xml.contains("Eye=\"4572\""));      // millimetres
    QVERIFY(loadShow(m_doc, xml));
    QCOMPARE(pc->followSpotOperators().size(), 3);
    QCOMPARE(pc->followSpotOperatorFor("Hall", "DUALSHOCK 4"), sl);
    QCOMPARE(pc->followSpotOperatorFor("Hall", QString()), boh);
    QCOMPARE(pc->followSpotOperatorFor(QString(), "DualSense"), us);
    QCOMPARE(pc->followSpotOperatorFor("Hall", "DUALSHOCK 4").viewpointText(),
             QString::fromUtf8("from SL tower, facing 255°"));

    // A venue renamed keeps its operators.
    VenueCorrections *vc = pc->venueCorrections();
    QCOMPARE(vc->addVenue("Hall"), QStringLiteral("Hall"));
    QVERIFY(vc->renameVenue("Hall", "Main Hall"));
    QCOMPARE(pc->followSpotOperatorFor("Main Hall", "DUALSHOCK 4"), sl);
    QVERIFY(pc->followSpotOperatorFor("Hall", "DUALSHOCK 4").isFrontOfHouse());
    QVERIFY(vc->removeVenue("Main Hall"));

    // A new show has none.
    m_doc->clearContents();
    QVERIFY(pc->followSpotOperators().isEmpty());
}

/* A show from before any of this: no <FollowSpotOperators>, nothing new
   written, front of house. */
void FollowSpotFeel_Test::anOldShowIsFrontOfHouse()
{
    ProgrammerController *pc = m_doc->programmer();
    pc->setFollowSpotOperator(FollowSpotOperator::fromPreset(FollowSpotOperator::Upstage));
    QCOMPARE(pc->followSpotMover()->facing(), 180);
    m_doc->clearContents();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY(!xml.contains("FollowSpotOperators"));
    QVERIFY(loadShow(m_doc, xml));
    QVERIFY(pc->followSpotOperators().isEmpty());
    QVERIFY(pc->followSpotOperator().isFrontOfHouse());
    QCOMPARE(pc->followSpotMover()->facing(), 0);
}

/* Hold LS and push toward centre stage: the facing is set from the push,
   to the nearest 15 degrees, and the subject holds while it is. */
void FollowSpotFeel_Test::recalibratingSnapsTo15Degrees()
{
    // The arithmetic.
    QCOMPARE(FollowSpotOperator::snapFacing(7.4), 0);
    QCOMPARE(FollowSpotOperator::snapFacing(7.6), 15);
    QCOMPARE(FollowSpotOperator::snapFacing(-20.0), 345);
    QCOMPARE(FollowSpotOperator::snapFacing(367.0), 0);
    const QPointF centre(5.0, 4.0);
    // Facing centre: pushed straight up.
    QCOMPARE(FollowSpotOperator::facingFromPush(QPointF(5.0, 20.0), centre, 0.0, 1.0), 0);
    QCOMPARE(FollowSpotOperator::facingFromPush(QPointF(12.0, 4.0), centre, 0.0, 1.0), 270);
    // Centre on their right: they face a quarter turn left of it.
    QCOMPARE(FollowSpotOperator::facingFromPush(QPointF(12.0, 4.0), centre, 1.0, 0.0), 180);
    // 20 degrees off up snaps to the next step.
    QCOMPARE(FollowSpotOperator::facingFromPush(QPointF(5.0, 20.0), centre,
                                                std::sin(qDegreesToRadians(20.0)),
                                                std::cos(qDegreesToRadians(20.0))), 345);
    // Too little push says nothing.
    QCOMPARE(FollowSpotOperator::facingFromPush(QPointF(5.0, 20.0), centre, 0.1, 0.2), -1);

    // On the controller: the SL tower, LS held, the stick pushed up and a
    // little left (centre stage ahead, a touch to their left), released.
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.pc->setFollowSpotOperator(FollowSpotOperator::fromPreset(FollowSpotOperator::StageLeftTower));
    h.use(h.rig.targetScene);
    const QVector3D from = h.rig.now();
    h.pc->m_recalHeld = true;
    h.pc->m_recalX = h.pc->m_recalY = 0.0;
    const double a = qDegreesToRadians(-25.0);       // 25 degrees left of up
    h.stick(uchar(qRound(127.5 + 127.5 * std::sin(a))), uchar(qRound(127.5 - 127.5 * std::cos(a))));
    for (int i = 0; i < 20; ++i)
        h.tick();
    QVERIFY2((h.rig.now() - from).length() < 1e-4f, "the subject moved while recalibrating");
    h.stick(127, 127);
    for (int i = 0; i < 3; ++i)
        h.tick();
    h.pc->finishFacingRecalibration();
    QVERIFY(!h.pc->isRecalibratingFacing());
    // 270 + 25 = 295, the nearest step 300 (25 / 15 = 1.67: two steps).
    QCOMPARE(h.pc->followSpotOperator().facing, 300);
    QCOMPARE(h.pc->followSpotOperator().preset, FollowSpotOperator::StageLeftTower);
    QCOMPARE(h.pc->followSpotMover()->facing(), 300);
    // Said on the screen as well as by the voice (the footer reads it).
    QCOMPARE(h.pc->m_facingSaid, QString::fromUtf8("Facing 300°"));

    // The same push again: kept, and said so -- not nothing.
    h.pc->m_recalHeld = true;
    h.pc->m_recalX = std::sin(a);
    h.pc->m_recalY = std::cos(a);
    h.pc->finishFacingRecalibration();
    QCOMPARE(h.pc->followSpotOperator().facing, 300);
    QCOMPARE(h.pc->m_facingSaid, QString::fromUtf8("Facing 300°, as it was"));
    // Too small a push: unchanged, and how.
    h.pc->m_recalHeld = true;
    h.pc->m_recalX = 0.1;
    h.pc->m_recalY = 0.1;
    h.pc->finishFacingRecalibration();
    QCOMPARE(h.pc->followSpotOperator().facing, 300);
    QVERIFY2(h.pc->m_facingSaid.startsWith("Facing unchanged"), qPrintable(h.pc->m_facingSaid));
    h.pc->setFollowSpotOperator(FollowSpotOperator());
}

/* The rig view from the operator: the angled view swung to look the way
   they face, looking down from their eye; the plan turned so they are at
   its bottom. */
void FollowSpotFeel_Test::theOperatorViewsTurnTheRigView()
{
    QCOMPARE(FollowSpotOperator::viewAzimuth(0), 0.0);       // from the audience
    QCOMPARE(FollowSpotOperator::viewAzimuth(270), 90.0);    // from stage left
    QCOMPARE(FollowSpotOperator::viewAzimuth(90), -90.0);
    QCOMPARE(FollowSpotOperator::viewAzimuth(180), 180.0);
    QCOMPARE(FollowSpotOperator::planTurns(0), 0);
    QCOMPARE(FollowSpotOperator::planTurns(270), 1);
    QCOMPARE(FollowSpotOperator::planTurns(180), 2);
    QCOMPARE(FollowSpotOperator::planTurns(90), 3);
    MonitorProperties *mp = m_doc->monitorProperties();
    const FollowSpotOperator foh = FollowSpotOperator::fromPreset(FollowSpotOperator::FrontOfHouse);
    const FollowSpotOperator boh = FollowSpotOperator::fromPreset(FollowSpotOperator::BackOfHouse);
    const FollowSpotOperator tower = FollowSpotOperator::fromPreset(FollowSpotOperator::StageLeftTower);
    QVERIFY(foh.viewElevation(mp) >= 5.0 && foh.viewElevation(mp) < tower.viewElevation(mp));
    QVERIFY(boh.viewElevation(mp) > 5.0);
    FollowSpotOperator high = tower;
    high.eyeMm = 9000;
    QVERIFY(high.viewElevation(mp) > tower.viewElevation(mp));
}

/* The scene being followed is deleted mid-move: the motion lets go of it
   before it goes (the MasterTimer thread holds it), and nothing ticks on
   into a deleted scene. */
void FollowSpotFeel_Test::deletingTheSceneLetsGo()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.use(h.rig.targetScene);
    h.stick(255);
    for (int i = 0; i < 10; ++i)
        h.tick();
    FollowSpotMover *mover = h.pc->followSpotMover();
    QCOMPARE(mover->sceneId(), h.rig.targetScene->id());
    const quint32 id = h.rig.targetScene->id();
    h.rig.targetScene->stop(FunctionParent::master());
    h.frame();
    QCoreApplication::processEvents();
    QVERIFY(m_doc->deleteFunction(id));
    QVERIFY(!mover->isOn());
    for (int i = 0; i < 10; ++i)
        h.tick();
    h.stick(127);
    QVERIFY(!mover->isOn());
}

/* Each head faces upstage (pan zero 180) over a stage deck that is
   downstage of it, so the stage sits across the seam of turn 0: walked
   across, the pan ran to a channel end and swung round to the other ("ran
   up against the start and end of the channel .. and it had to rotate").
   Centred on the stage (the Fixture Properties action), it moves smoothly. */
void FollowSpotFeel_Test::aWalkAcrossTheSeamNeverSwingsRound()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    MonitorProperties *props = m_doc->monitorProperties();
    props->setGridUnits(MonitorProperties::Meters);
    props->setGridSize(QVector3D(4.0f, 3.0f, 6.0f));        // centre line x = 2
    // The deck the soloist walks: x -4..4, y 1..6, under both heads' throw.
    StagePlatform *deck = props->addPlatform();
    deck->setOriginX(-4.0f);
    deck->setOriginY(1.0f);
    deck->setWidth(8.0f);
    deck->setDepth(5.0f);
    deck->setHeight(0.2f);
    QVERIFY(!props->stageDecks().isEmpty());
    for (Fixture *f : { h.rig.fine, h.rig.coarse })
    {
        FixtureRigProps rp = props->fixtureRigProps(f->id());
        rp.panZeroDir = 180.0f;
        props->setFixtureRigProps(f->id(), rp);
        QVERIFY2(PanTurn::info(m_doc, f->id()).fixable(), qPrintable(f->name()));
        QVERIFY(PanTurn::centre(m_doc, f->id()));
        QVERIFY(!PanTurn::info(m_doc, f->id()).crossesSeam());
    }
    h.bind();
    h.use(h.rig.targetScene);

    const int a16 = int(h.rig.fine->address()), a8 = int(h.rig.coarse->address());
    double prev16 = -1, prev8 = -1, step16 = 0, step8 = 0;
    double lo16 = 540, hi16 = 0, lo8 = 540, hi8 = 0;
    float minX = 0, maxX = 0;
    // Across one way, all the way back past where it started, and home.
    const struct { uchar x; int ticks; } legs[] = { { 255, 85 }, { 0, 170 }, { 255, 85 } };
    for (const auto &leg : legs)
    {
        h.stick(leg.x);
        for (int i = 0; i < leg.ticks; ++i)
        {
            h.tick();
            const QByteArray d = dmx(m_doc);
            const double p16 = 540.0 * ((uchar(d.at(a16)) << 8) | uchar(d.at(a16 + 1))) / 65535.0;
            const double p8 = 540.0 * uchar(d.at(a8)) / 255.0;
            if (prev16 >= 0)
            {
                step16 = qMax(step16, std::abs(p16 - prev16));
                step8 = qMax(step8, std::abs(p8 - prev8));
            }
            prev16 = p16;
            prev8 = p8;
            lo16 = qMin(lo16, p16); hi16 = qMax(hi16, p16);
            lo8 = qMin(lo8, p8);    hi8 = qMax(hi8, p8);
            minX = qMin(minX, h.rig.now().x());
            maxX = qMax(maxX, h.rig.now().x());
        }
    }
    h.stick(127);
    // The subject crossed the line straight downstage of each head (x = -2, +2).
    QVERIFY2(minX < -2.3f && maxX > 2.3f, qPrintable(QString("walked %1..%2").arg(minX).arg(maxX)));
    const double edge = 10.0;
    const double dmxStep8 = 540.0 / 255.0;
    QVERIFY2(step16 < 3.0, qPrintable(QString("16-bit head: a %1 degree step in one frame (pan %2..%3)")
                                      .arg(step16).arg(lo16).arg(hi16)));
    QVERIFY2(step8 < 2.0 * dmxStep8 + 0.01,
             qPrintable(QString("8-bit head: a %1 degree step in one frame (pan %2..%3)")
                        .arg(step8).arg(lo8).arg(hi8)));
    QVERIFY2(lo16 >= edge && hi16 <= 540.0 - edge,
             qPrintable(QString("16-bit head's pan ran %1..%2").arg(lo16).arg(hi16)));
    QVERIFY2(lo8 >= edge - dmxStep8 && hi8 <= 540.0 - edge + dmxStep8,
             qPrintable(QString("8-bit head's pan ran %1..%2").arg(lo8).arg(hi8)));
}

namespace
{
IOPluginStub *loadPadStub(Doc *doc)
{
    if (doc->ioPluginCache()->plugins().isEmpty())
    {
        QDir dir("../iopluginstub");
        dir.setFilter(QDir::Files);
        dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        doc->ioPluginCache()->load(dir);
    }
    if (doc->ioPluginCache()->plugins().isEmpty())
        return nullptr;
    return static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
}

/* Ticks until any glide has settled, then how far the subject goes in 20
   more frames with nothing pushed. */
double driftAfter(Harness &h)
{
    for (int i = 0; i < 40; ++i)
        h.tick();
    const QVector3D at = h.rig.now();
    for (int i = 0; i < 20; ++i)
        h.tick();
    return double((h.rig.now() - at).length());
}
}

void FollowSpotFeel_Test::reviewAHandBoundStickHeldAsItsJobGoes()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    auto restore = qScopeGuard([&]() {
        jobs->resetAll();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    });
    // The follow spot's Bind: the pad's left stick, bound by hand.
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->bindPanAxis();
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    h.pc->bindTiltAxis();
    h.pc->slotControllerInputChanged(0, 1, 127, QString());
    h.use(h.rig.targetScene);
    const QString pad = jobs->identityOfUniverse(0);
    QVERIFY(!pad.isEmpty());

    // Control: pushed and let go, the subject stops.
    h.pc->slotControllerInputChanged(0, 0, 200, QString());
    for (int i = 0; i < 10; ++i)
        h.tick();
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    const double control = driftAfter(h);
    QVERIFY2(control < 0.005, qPrintable(QString("control drift %1 m").arg(control)));

    // Pushed; this pad's Follow spot job taken away (Controller Test);
    // the operator lets go.
    h.pc->slotControllerInputChanged(0, 0, 200, QString());
    for (int i = 0; i < 10; ++i)
        h.tick();
    jobs->setJob(pad, ControllerJobs::FollowSpot, false);
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("no stick held, yet the subject (and every head on it) moved "
                                           "%1 m in 20 frames: the last push stays in m_panNorm").arg(d)));
}

/* Q309, the one dispatch point: a control this computer's desk has is the
   desk's alone. The pad's reader listened to the raw input, so a desk role
   on a pad control also did that control's pad job. */
void FollowSpotFeel_Test::aDeskControlIsNotAlsoThePads()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    auto restore = qScopeGuard([&]() {
        jobs->resetAll();
        iom->setStaticControls({});
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    });
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->bindPanAxis();
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    h.pc->bindTiltAxis();
    h.pc->slotControllerInputChanged(0, 1, 127, QString());
    h.use(h.rig.targetScene);

    auto pushed = [&h]() {
        const QVector3D at = h.rig.now();
        h.pc->slotControllerInputChanged(0, 0, 220, QString());
        for (int i = 0; i < 20; ++i)
            h.tick();
        h.pc->slotControllerInputChanged(0, 0, 127, QString());
        for (int i = 0; i < 20; ++i)
            h.tick();
        return double((h.rig.now() - at).length());
    };
    // The control case: the stick moves the subject.
    const double moved = pushed();
    QVERIFY2(moved > 0.01, qPrintable(QString("control: the stick moved the subject %1 m").arg(moved)));
    // The stick's control is the desk's (its Grand Master, say): the pad does nothing with it.
    iom->setStaticControls({ (quint64(0) << 32) | 0u });
    const double d = pushed();
    QVERIFY2(d < 0.005, qPrintable(QString("a desk control also moved the follow spot %1 m").arg(d)));
}

void FollowSpotFeel_Test::windowsAPadsStickMovesNoSpot()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    const QMap<quint32, QString> roles = stub->m_channelRoles;
    stub->m_channelRoles = { { 0, "lx" }, { 1, "ly" } };     // a game controller's left stick
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    auto restore = qScopeGuard([&]() {
        PadRun::setPlatformForTest(PadRun::PlatformAuto);
        stub->m_channelRoles = roles;
        jobs->resetAll();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    });
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->bindPanAxis();
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    h.pc->bindTiltAxis();
    h.pc->slotControllerInputChanged(0, 1, 127, QString());
    h.use(h.rig.targetScene);

    // The 16-bit head's pan and tilt after a full push held 30 frames.
    const int a = int(h.rig.fine->address());
    auto panTilt = [&]() { return dmx(m_doc).mid(a, 4); };
    auto push = [&]() {
        for (int i = 0; i < 40; ++i)
            h.tick();
        const QByteArray before = panTilt();
        h.pc->slotControllerInputChanged(0, 0, 255, QString());
        h.pc->slotControllerInputChanged(0, 1, 0, QString());
        for (int i = 0; i < 30; ++i)
            h.tick();
        const QByteArray after = panTilt();
        h.pc->slotControllerInputChanged(0, 0, 127, QString());
        h.pc->slotControllerInputChanged(0, 1, 127, QString());
        return before != after;
    };

    PadRun::setPlatformForTest(PadRun::PlatformWindows);
    QVERIFY2(!push(), "a pad's follow spot stick moved the spot's pan/tilt on Windows");
    // Control: the same push moves it on macOS and Linux.
    PadRun::setPlatformForTest(PadRun::PlatformOther);
    QVERIFY2(push(), "the control push moved nothing: the test proves nothing");
}

void FollowSpotFeel_Test::reviewAFineStickHeldAsTheJobIsHandedOver()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    stub->m_channelRoles = { { 0, "lx" }, { 1, "ly" }, { 2, "rx" }, { 3, "ry" } };
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->setInputPatch(1, stub->name(), QString(), 1));
    auto restore = qScopeGuard([&]() {
        jobs->resetAll();
        stub->m_channelRoles.clear();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
        iom->setInputPatch(1, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QVERIFY(h.pc->m_panBound);
    QCOMPARE(h.pc->m_panUniverse, quint32(0));      // pad A steers
    h.use(h.rig.targetScene);
    const QString padA = jobs->identityOfUniverse(0), padB = jobs->identityOfUniverse(1);
    QVERIFY(!padA.isEmpty() && padA != padB);
    auto fineA = [&](uchar v) { h.pc->slotControllerInputChanged(0, 2, v, QString()); };

    // Control: A's fine stick pushed and let go, the subject stops.
    fineA(255);
    for (int i = 0; i < 10; ++i)
        h.tick();
    fineA(127);
    const double control = driftAfter(h);
    QVERIFY2(control < 0.005, qPrintable(QString("control drift %1 m").arg(control)));

    // A trimming with its fine stick; the job handed to B (A's taken away);
    // A lets go.
    fineA(255);
    for (int i = 0; i < 10; ++i)
        h.tick();
    jobs->setJob(padA, ControllerJobs::FollowSpot, false);
    QCOMPARE(h.pc->m_panUniverse, quint32(1));      // B steers now
    fineA(127);
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("nothing pushed on either pad, yet the subject moved %1 m in "
                                           "20 frames: A's last fine push stays in m_fineNormX").arg(d)));
}

void FollowSpotFeel_Test::aStickHeldAsItsPadGoesStops()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    stub->m_channelRoles = { { 0, "lx" }, { 1, "ly" }, { 2, "rx" }, { 3, "ry" } };
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    auto restore = qScopeGuard([&]() {
        stub->m_channelRoles.clear();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QVERIFY(h.pc->m_panBound);
    h.use(h.rig.targetScene);

    // Both sticks pushed; the pad unpatched mid-push (its releases never come).
    const QVector3D from = h.rig.now();
    h.pc->slotControllerInputChanged(0, 0, 255, QString());
    h.pc->slotControllerInputChanged(0, 2, 255, QString());
    for (int i = 0; i < 10; ++i)
        h.tick();
    QVERIFY2((h.rig.now() - from).length() > 0.01f, "the push moved nothing (no control)");
    QVERIFY(iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine()));
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("the pad is gone, yet the subject moved %1 m in 20 frames").arg(d)));
}

namespace
{
/* Two stub pads, A (universe 0, the bound stick) and B (universe 1), both
   with every job: B pushes its fine stick right and holds it, then A's
   fine stick sends one reading on the other axis (a touch, or a resting
   stick's noise). Then @p takeB takes B away; B's release is sent. */
double fineHeldOnBThen(Harness &h, Doc *doc, IOPluginStub *stub, const std::function<void()> &takeB)
{
    InputOutputMap *iom = doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    stub->m_channelRoles = { { 0, "lx" }, { 1, "ly" }, { 2, "rx" }, { 3, "ry" } };
    stub->m_lineLocations = { { 0, "USB 1" }, { 1, "USB 2" } };
    if (!iom->setInputPatch(0, stub->name(), QString(), 0)
        || !iom->setInputPatch(1, stub->name(), QString(), 1))
        return -1.0;
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    if (!h.pc->m_panBound || h.pc->m_panUniverse != 0)
        return -2.0;
    h.use(h.rig.targetScene);

    // B trims right with its fine stick, and holds it.
    h.pc->slotControllerInputChanged(1, 2, 255, QString());
    for (int i = 0; i < 10; ++i)
        h.tick();
    // A's fine stick, the other axis: one reading at rest.
    h.pc->slotControllerInputChanged(0, 3, 127, QString());
    takeB();
    // B lets go (dropped: B no longer feeds the follow spot).
    h.pc->slotControllerInputChanged(1, 2, 127, QString());
    return driftAfter(h);
}
}

void FollowSpotFeel_Test::reviewBFineStickHeldAsItsJobGoesAfterATouch()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    auto restore = qScopeGuard([&]() {
        jobs->resetAll();
        stub->m_channelRoles.clear();
        stub->m_lineLocations.clear();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
        iom->setInputPatch(1, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    const double d = fineHeldOnBThen(h, m_doc, stub, [&]() {
        const QString padB = jobs->identityOfUniverse(1);
        QVERIFY(!padB.isEmpty() && padB != jobs->identityOfUniverse(0));
        jobs->setJob(padB, ControllerJobs::FollowSpot, false);
    });
    QVERIFY2(d >= 0.0, "set-up failed (patch or binding)");
    QVERIFY2(d < 0.005, qPrintable(QString("B lost the Follow spot job and let go, yet the subject moved %1 m in "
                                           "20 frames: m_fineUniverse named A (its last touch), so B's held "
                                           "fine push stays in m_fineNormX").arg(d)));
}

void FollowSpotFeel_Test::reviewBFineStickHeldAsItsPadGoesAfterATouch()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    auto restore = qScopeGuard([&]() {
        jobs->resetAll();
        stub->m_channelRoles.clear();
        stub->m_lineLocations.clear();
        iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
        iom->setInputPatch(1, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    const double d = fineHeldOnBThen(h, m_doc, stub, [&]() {
        QVERIFY(iom->setInputPatch(1, QString(), QString(), QLCIOPlugin::invalidLine()));
    });
    QVERIFY2(d >= 0.0, "set-up failed (patch or binding)");
    QVERIFY2(d < 0.005, qPrintable(QString("B is gone (no release ever comes), yet the subject moved %1 m in "
                                           "20 frames: B's held fine push stays in m_fineNormX").arg(d)));
}

namespace
{
/* Board Q253's bench: two stub pads with an Xbox pad's roles, told apart
   by their addresses (or one pad seen twice, @p twin). */
const quint32 kQRT = 5, kQA = 10, kQMenu = 17, kQRS = 19;

void q253Pads(IOPluginStub *stub, InputOutputMap *iom, bool twin)
{
    stub->m_channelRoles = { { 0, "lx" }, { 1, "ly" }, { 2, "rx" }, { 3, "ry" }, { 4, "lt" }, { kQRT, "rt" },
                             { kQA, "a" }, { 11, "b" }, { 12, "x" }, { 13, "y" }, { 14, "lb" }, { 15, "rb" },
                             { 16, "back" }, { kQMenu, "start" }, { 18, "ls" }, { kQRS, "rs" },
                             { 20, "dpad_up" }, { 21, "dpad_down" }, { 22, "dpad_left" }, { 23, "dpad_right" } };
    stub->m_lineNames = QStringList() << "Pad A (AA:BB:CC:00:00:01)"
                                      << (twin ? "Pad A (AA:BB:CC:00:00:01)" : "Pad B (AA:BB:CC:00:00:02)");
    iom->setInputPatch(0, stub->name(), QString(), 0);
    iom->setInputPatch(1, stub->name(), QString(), 1);
}

void q253Unpads(IOPluginStub *stub, InputOutputMap *iom)
{
    stub->m_channelRoles.clear();
    stub->m_lineNames.clear();
    iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    iom->setInputPatch(1, QString(), QString(), QLCIOPlugin::invalidLine());
}

/* How far the subject goes in @p ticks controller ticks and DMX frames. */
double travel(Harness &h, int ticks)
{
    const QVector3D at = h.rig.now();
    for (int i = 0; i < ticks; ++i)
        h.tick();
    return double((h.rig.now() - at).length());
}

/* The show the tools work on: a third head on the pipe (in neither follow
   spot scene); a list of three cues, each one layer on the lights (a
   Dimmer look, and with @p aimed an Aim look on the follow spot's
   subject); a look (a scene) on them; a stage target the spot never
   moves, for the focus tools' reference. */
struct Q253Show
{
    Fixture *other = nullptr;
    QList<quint32> lights;
    QList<quint32> cues;
    Scene *look = nullptr;
    StageTarget *elsewhere = nullptr;
};

Q253Show q253Show(Doc *doc, Harness &h, bool inside, bool aimed)
{
    Q253Show show;
    QLCFixtureDef *def = moverDef(false);
    show.other = new Fixture(doc);
    show.other->setName("Spot Other");
    show.other->setFixtureDefinition(def, def->modes().first());
    show.other->setUniverse(0);
    show.other->setAddress(130);
    doc->addFixture(show.other);
    MonitorProperties *props = doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(h.rig.fine->id());
    rp.trussOffset = 3.0f;
    props->setFixtureRigProps(show.other->id(), rp);
    show.lights = inside ? QList<quint32>{ h.rig.fine->id(), h.rig.coarse->id() }
                         : QList<quint32>{ show.other->id() };

    ShowTreeController *st = doc->showTree();
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName("Full");
    full->setValue(255);
    doc->addPalette(full);
    const quint32 list = st->addCueList(st->addProduction("Spring"), "Main", ShowTree::ListMode::NonTracking);
    ShowTree::Target t;
    t.fixtures = show.lights;
    for (int i = 0; i < 3; ++i)
    {
        const quint32 cue = st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
        const quint32 layer = st->addLayer(cue, t, "Spots");
        ShowTree::Look dimmer;
        dimmer.key = ShowTree::KeyDimmer;
        dimmer.palettes = { full->id() };
        st->setLayerLook(cue, layer, dimmer);
        if (aimed)
        {
            ShowTree::Look aim;
            aim.key = ShowTree::KeyPosition;
            aim.palettes = { h.rig.aim->id() };
            st->setLayerLook(cue, layer, aim);
        }
        show.cues << cue;
    }
    st->pickCue(show.cues.first());
    h.pc->refineSession()->setFlashEnabled(false);
    show.look = new Scene(doc);
    show.look->setName("Look");
    doc->addFunction(show.look);
    for (quint32 fid : show.lights)
        show.look->addFixture(fid);
    if (aimed)
        show.look->addPalette(h.rig.aim->id());
    show.elsewhere = props->addStageTarget();
    show.elsewhere->setName("DSC");
    show.elsewhere->setPosition(QVector3D(1.0f, 1.0f, 0.0f));
    return show;
}

void q253Press(Harness &h, quint32 u, quint32 ch)
{
    h.pc->slotControllerInputChanged(u, ch, 255, QString());
    h.pc->slotControllerInputChanged(u, ch, 0, QString());
}

/* @p tool started on the show's lights, as the operator does: the walk
   from pad A's Menu (A owns it from there), a laptop tool taken by A's
   first press (RS: say the light). The focus tools aim at @p reference. */
bool q253Start(Harness &h, const Q253Show &show, const QString &tool, quint32 reference, QString *why)
{
    FocusSession::Options o;
    o.order = FocusSession::AsGiven;
    FocusSession::Reference ref;
    ref.kind = FocusSession::Reference::Target;
    ref.id = reference;
    bool ok = false;
    if (tool == "quick")
    {
        o.fixtures = show.lights;
        o.first = ref;
        ok = h.pc->focusSession()->start(o, why);
    }
    else if (tool == "venue")
    {
        FocusSession::Call c;
        c.name = "Spots -> target";
        c.fixtures = show.lights;
        c.target = ref;
        o.calls = { c };
        ok = h.pc->focusSession()->start(o, why);
    }
    else if (tool == "cue")
        ok = h.pc->refineSession()->start(show.cues.first(), 0xFFFFFFFF, why);
    else if (tool == "look")
        ok = h.pc->refineSession()->startScene({ show.look->id() }, 0xFFFFFFFF, why);
    else
    {
        h.pc->padRun()->setEnabled(true, false);
        q253Press(h, 0, kQMenu);
        ok = h.pc->padRun()->isWalking();
        if (!ok && why != nullptr)
            *why = h.pc->padRun()->notice();
        return ok;
    }
    if (ok)
        q253Press(h, 0, kQRS);
    return ok;
}

void q253End(Harness &h, const QString &tool)
{
    if (tool == "quick" || tool == "venue")
        h.pc->focusSession()->stop();
    else if (tool == "walk")
    {
        // What A's stick changed on the walk goes back first.
        h.pc->refineSession()->revert();
        q253Press(h, 0, kQMenu);
    }
    else
        h.pc->refineSession()->stop();
}

QString q253Name(const QString &tool)
{
    return tool == "quick" ? "Quick Focus" : tool == "venue" ? "Venue Focus"
           : tool == "cue" ? "Focus This Cue" : tool == "look" ? "Focus This Look" : "the walk";
}

int q253Said(const QStringList &said, const QString &part)
{
    int n = 0;
    for (const QString &s : said)
        n += s.contains(part) ? 1 : 0;
    return n;
}
}

void FollowSpotFeel_Test::q253TheSpotBesideEveryTool_data()
{
    QTest::addColumn<QString>("tool");
    QTest::addColumn<bool>("inside");
    QTest::addColumn<bool>("ownersPad");
    for (const char *tool : { "quick", "venue", "cue", "look", "walk" })
        for (bool inside : { true, false })
            for (bool ownersPad : { true, false })
                QTest::newRow(qPrintable(QString("%1, %2 lights, spot on %3")
                                         .arg(tool, inside ? "its" : "other",
                                              ownersPad ? "the tool's pad" : "another pad")))
                    << QString(tool) << inside << ownersPad;
}

void FollowSpotFeel_Test::q253TheSpotBesideEveryTool()
{
    QFETCH(QString, tool);
    QFETCH(bool, inside);
    QFETCH(bool, ownersPad);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    PadRun *run = h.pc->padRun();
    QStringList said;
    const QMetaObject::Connection listen = connect(h.pc, &ProgrammerController::operatorAnnounce, this,
                                                   [&said](const QString &text) { said << text; });
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        disconnect(listen);
        h.pc->focusSession()->stop();
        h.pc->refineSession()->stop();
        run->setEnabled(false, false);
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    /* Pad A (line 0) works the tool. The follow spot is A's too, or pad
       B's (line 1), which can work the focus tools as well. */
    jobs->setJobs(jobs->identityOfUniverse(0), ownersPad ? CJ::Jobs(CJ::AllJobs) : CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), ownersPad ? CJ::Jobs(CJ::RunCues | CJ::Focus)
                                                        : CJ::Jobs(CJ::FollowSpot | CJ::Focus));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    const quint32 spot = ownersPad ? 0 : 1;
    QVERIFY(h.pc->m_panBound);
    QCOMPARE(h.pc->m_panUniverse, spot);
    const Q253Show show = q253Show(m_doc, h, inside, false);

    h.use(h.rig.targetScene);
    auto stick = [&](quint32 u, uchar v) { h.pc->slotControllerInputChanged(u, 0, v, QString()); };
    const QString name = q253Name(tool);
    const QString held = QString("Follow spot holds: %1 is working on its lights").arg(name);
    const bool steers = !ownersPad && !inside;

    // Control: the spot's pad steers it.
    stick(spot, 255);
    QVERIFY2(travel(h, 15) > 0.05, "the stick moved nothing before any tool (no control)");

    // The tool starts, the stick still held (no reading comes with the start).
    QString why;
    QVERIFY2(q253Start(h, show, tool, show.elsewhere->id(), &why), qPrintable(why));
    // A has it: its Menu began the walk, its first press took a laptop tool.
    QCOMPARE(h.pc->controllerOwner(), quint32(0));
    QCOMPARE(h.pc->toolName(), name);
    QCOMPARE(h.pc->isToolsPad(spot), ownersPad);
    // B, which can work it too, is told it is in use.
    const int inUse = q253Said(said, "Another controller is in use.");
    q253Press(h, 1, kQA);
    QCOMPARE(q253Said(said, "Another controller is in use."), inUse + 1);

    const QString text = QString("%1 lights, spot on %2").arg(inside ? "its" : "other", ownersPad ? "A" : "B");
    if (steers)
    {
        // Beside the tool, on other lights: it steers on, nothing said.
        const double d = travel(h, 20);
        QVERIFY2(d > 0.05, qPrintable(QString("%1: the spot stopped beside the tool (%2 m)").arg(text).arg(d)));
    }
    else
    {
        // It holds: nothing pushed on it is kept, it does not drift.
        const double d = driftAfter(h);
        QVERIFY2(d < 0.005, qPrintable(QString("%1: the spot moved %2 m while it should hold").arg(text).arg(d)));
        QCOMPARE(h.pc->m_panNorm, 0.5f);
    }
    QCOMPARE(h.pc->followSpotStatus().heldBy, inside ? name : QString());
    const QString status = h.pc->followSpotStatusText();
    QVERIFY2(status.contains(held) == inside, qPrintable(status));

    // Pushed again while the tool runs (never centred).
    stick(spot, 230);
    if (steers)
        QVERIFY2(travel(h, 20) > 0.05, qPrintable(text + ": a new push beside the tool moved nothing"));
    else
    {
        const double d = driftAfter(h);
        QVERIFY2(d < 0.005, qPrintable(QString("%1: a push during the tool moved the spot %2 m").arg(text).arg(d)));
    }

    // The tool ends with the stick still held.
    q253End(h, tool);
    QVERIFY2(!run->isWalking(), qPrintable(run->notice()));
    if (steers)
        QVERIFY2(travel(h, 20) > 0.05, qPrintable(text + ": the spot stopped as the tool ended"));
    else
    {
        // No jump, no velocity kept from before: still.
        const double d = driftAfter(h);
        QVERIFY2(d < 0.005, qPrintable(QString("%1: the spot moved %2 m as the tool ended, the stick "
                                               "held through it").arg(text).arg(d)));
        // Another reading of the held stick, never centred: still nothing.
        stick(spot, 240);
        const double e = driftAfter(h);
        QVERIFY2(e < 0.005, qPrintable(QString("%1: a stick held through the change jumped the spot %2 m")
                                       .arg(text).arg(e)));
    }
    // Nothing holds it now, and nothing says so.
    QCOMPARE(h.pc->followSpotStatus().heldBy, QString());
    QVERIFY2(!h.pc->followSpotStatusText().contains("Follow spot holds"), qPrintable(h.pc->followSpotStatusText()));
    // Centred, then pushed: it steers again, whoever had it.
    stick(spot, 127);
    driftAfter(h);
    stick(spot, 255);
    QVERIFY2(travel(h, 15) > 0.05, qPrintable(text + ": centred and pushed, the spot did not steer again"));
    stick(spot, 127);
    driftAfter(h);
}

void FollowSpotFeel_Test::q253TheStopEndsTheToolAndItsHold_data()
{
    QTest::addColumn<QString>("tool");
    for (const char *tool : { "quick", "venue", "cue", "look", "walk" })
        QTest::newRow(tool) << QString(tool);
}

void FollowSpotFeel_Test::q253TheStopEndsTheToolAndItsHold()
{
    /* Merge of board Q253 with the 0.4.13 emergency stop: pad A works a
       tool on the follow spot's own lights (the spot, pad B's, holds);
       A's four strike the stop. */
    QFETCH(QString, tool);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    PadRun *run = h.pc->padRun();
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        h.pc->refineSession()->stop();
        run->setEnabled(false, false);
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    jobs->setJobs(jobs->identityOfUniverse(0), CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), CJ::Jobs(CJ::FollowSpot));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, quint32(1));
    const Q253Show show = q253Show(m_doc, h, true, false);
    h.use(h.rig.targetScene);
    auto input = [&](quint32 u, quint32 ch, uchar v) { h.pc->slotControllerInputChanged(u, ch, v, QString()); };
    run->setEnabled(true, false);
    // Control: B steers the spot.
    input(1, 0, 255);
    QVERIFY2(travel(h, 15) > 0.05, "the stick moved nothing before any tool (no control)");
    QString why;
    QVERIFY2(q253Start(h, show, tool, show.elsewhere->id(), &why), qPrintable(why));
    QCOMPARE(h.pc->controllerOwner(), quint32(0));
    // B's stick pushed again through the hold; A's own stick is the tool's.
    input(1, 0, 230);
    input(0, 0, 255);
    QVERIFY(driftAfter(h) < 0.005);
    QCOMPARE(h.pc->followSpotStatus().heldBy, q253Name(tool));

    // A's four: the stop.
    for (quint32 ch : { 14u, 15u, 4u, kQRT })
        input(0, ch, 255);
    QCOMPARE(run->state(), PadRun::Stopped);
    QVERIFY2(!h.pc->focusSession()->isActive() && !h.pc->refineSession()->isActive(),
             qPrintable(tool + ": the tool ran on through the emergency stop"));
    QVERIFY(!run->isWalking());
    for (quint32 ch : { kQRT, 4u, 15u, 14u })
        input(0, ch, 0);
    input(0, 0, 127);
    driftAfter(h);
    // The hold went with the tool: nothing says the spot holds.
    QVERIFY2(h.pc->followSpotStatus().heldBy.isEmpty(),
             qPrintable(tool + ": still held by " + h.pc->followSpotStatus().heldBy));
    QVERIFY2(!h.pc->followSpotStatusText().contains("Follow spot holds"), qPrintable(h.pc->followSpotStatusText()));
    // The tool's sticks centred: nothing of A's push is kept for the next.
    QCOMPARE(h.pc->m_toolPanNorm, 0.5f);
    QCOMPARE(h.pc->m_toolTiltNorm, 0.5f);
    QCOMPARE(h.pc->m_toolFineX, 0.5f);
    QCOMPARE(h.pc->m_toolFineY, 0.5f);

    // The spot on again: B's stick, held through the stop, moves nothing...
    h.use(h.rig.targetScene);
    input(1, 0, 240);
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("%1: a stick held through the stop jumped the spot %2 m").arg(tool).arg(d)));
    // ...until centred and pushed.
    input(1, 0, 127);
    driftAfter(h);
    input(1, 0, 255);
    QVERIFY2(travel(h, 15) > 0.05, qPrintable(tool + ": centred and pushed after the stop, the spot did not steer"));
    input(1, 0, 127);
    driftAfter(h);
}

void FollowSpotFeel_Test::q253TargetTiedLightsHoldTheSpot_data()
{
    QTest::addColumn<QString>("tool");
    for (const char *tool : { "quick", "venue", "cue", "look", "walk" })
        QTest::newRow(tool) << QString(tool);
}

void FollowSpotFeel_Test::q253TargetTiedLightsHoldTheSpot()
{
    QFETCH(QString, tool);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        h.pc->refineSession()->stop();
        h.pc->padRun()->setEnabled(false, false);
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    jobs->setJobs(jobs->identityOfUniverse(0), CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), CJ::Jobs(CJ::FollowSpot));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, quint32(1));
    // Not the spot's lights, but aimed at its subject: moving it moves them.
    const Q253Show show = q253Show(m_doc, h, false, true);
    h.use(h.rig.targetScene);
    h.pc->slotControllerInputChanged(1, 0, 255, QString());
    QVERIFY2(travel(h, 15) > 0.05, "the stick moved nothing before any tool (no control)");
    QString why;
    QVERIFY2(q253Start(h, show, tool, h.rig.subject->id(), &why), qPrintable(why));
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("%1 aims lights at the spot's subject, yet the spot moved it %2 m")
                                   .arg(tool).arg(d)));
    QCOMPARE(h.pc->followSpotStatus().heldBy, q253Name(tool));
    QVERIFY2(h.pc->followSpotStatusText().contains(QString("Follow spot holds: %1 is working on its lights")
                                                   .arg(q253Name(tool))),
             qPrintable(h.pc->followSpotStatusText()));
    q253End(h, tool);
    driftAfter(h);
    QCOMPARE(h.pc->followSpotStatus().heldBy, QString());
    h.pc->slotControllerInputChanged(1, 0, 127, QString());
    driftAfter(h);
}

void FollowSpotFeel_Test::q253AFreeFlySpotHoldsStill_data()
{
    QTest::addColumn<QString>("tool");
    for (const char *tool : { "quick", "venue", "cue", "look", "walk" })
        QTest::newRow(tool) << QString(tool);
}

void FollowSpotFeel_Test::q253AFreeFlySpotHoldsStill()
{
    QFETCH(QString, tool);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        h.pc->refineSession()->stop();
        h.pc->padRun()->setEnabled(false, false);
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    jobs->setJobs(jobs->identityOfUniverse(0), CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), CJ::Jobs(CJ::FollowSpot));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, quint32(1));
    const Q253Show show = q253Show(m_doc, h, true, false);
    // Free-fly: the effect flies the heads on its own clock, as in the app.
    h.spacingMs = 20;
    h.use(h.rig.freeScene);
    auto pan = [&]() {
        const QByteArray d = dmx(m_doc);
        const int a = int(h.rig.fine->address());
        return (uchar(d.at(a)) * 256 + uchar(d.at(a + 1))) * 540.0 / 65535.0;
    };
    const double start = pan();
    h.pc->slotControllerInputChanged(1, 0, 255, QString());
    for (int i = 0; i < 15; ++i)
        h.tick();
    const double flown = pan();
    QVERIFY2(qAbs(flown - start) > 0.5, qPrintable(QString("the stick flew nothing (%1 to %2 deg)").arg(start).arg(flown)));

    // The tool on its lights, the stick still held: the effect hears no speed.
    QString why;
    QVERIFY2(q253Start(h, show, tool, show.elsewhere->id(), &why), qPrintable(why));
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    for (int i = 0; i < 25; ++i)
    {
        h.tick();
        const QVariantMap jd = runner->dataChannel(QStringLiteral("joystick"));
        QVERIFY2(jd.value("vx", 0.0).toDouble() == 0.0 && jd.value("vy", 0.0).toDouble() == 0.0
                     && jd.value("pan").toDouble() == 0.5,
                 qPrintable(QString("tick %1 of the hold: the effect still hears vx %2, vy %3, pan %4")
                            .arg(i).arg(jd.value("vx").toDouble()).arg(jd.value("vy").toDouble())
                            .arg(jd.value("pan").toDouble())));
    }
    QCOMPARE(h.pc->followSpotStatus().heldBy, q253Name(tool));
    // The tool ends (the stick still held): the heads are where they were.
    q253End(h, tool);
    for (int i = 0; i < 10; ++i)
        h.tick();
    const double after = pan();
    QVERIFY2(qAbs(after - flown) < 1.0, qPrintable(QString("the free-fly head moved %1 deg through the hold")
                                                   .arg(after - flown)));
    h.pc->slotControllerInputChanged(1, 0, 127, QString());
    h.spacingMs = 0;
}

void FollowSpotFeel_Test::q253AWalksCueStepsKeepItsOwnerAndTheSpot_data()
{
    QTest::addColumn<bool>("walkerSteers");
    QTest::newRow("another pad's fine stick through the steps") << false;
    QTest::newRow("the walker's own stick through the steps") << true;
}

void FollowSpotFeel_Test::q253AWalksCueStepsKeepItsOwnerAndTheSpot()
{
    QFETCH(bool, walkerSteers);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    PadRun *run = h.pc->padRun();
    QStringList said;
    const QMetaObject::Connection listen = connect(h.pc, &ProgrammerController::operatorAnnounce, this,
                                                   [&said](const QString &text) { said << text; });
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        disconnect(listen);
        h.pc->refineSession()->stop();
        run->setEnabled(false, false);
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    // A walks. The follow spot is B's (beside), or A's own.
    jobs->setJobs(jobs->identityOfUniverse(0), walkerSteers ? CJ::Jobs(CJ::AllJobs) : CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), walkerSteers ? CJ::Jobs(CJ::RunCues | CJ::Focus) : CJ::Jobs(CJ::FollowSpot));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, walkerSteers ? quint32(0) : quint32(1));
    const Q253Show show = q253Show(m_doc, h, false, false);
    h.use(h.rig.targetScene);
    if (!walkerSteers)
    {
        // B trims with its fine stick, and holds it.
        h.pc->slotControllerInputChanged(1, 2, 255, QString());
        QVERIFY2(travel(h, 15) > 0.01, "B's fine stick moved nothing (no control)");
    }
    QString why;
    QVERIFY2(q253Start(h, show, "walk", UINT_MAX, &why), qPrintable(why));
    QCOMPARE(h.pc->controllerOwner(), quint32(0));
    const quint32 first = run->walkCue();
    // A steps the walk on: RT (the next cue), then a swipe.
    for (int step = 0; step < 2; ++step)
    {
        if (step == 0)
            q253Press(h, 0, kQRT);
        else
            run->swipe(TouchSwipe::Right);
        QVERIFY(run->isWalking());
        QVERIFY2(run->walkCue() != first, "the walk did not step");
        QVERIFY2(h.pc->controllerOwner() == 0,
                 qPrintable(QString("after the %1 the walk has no owner").arg(step == 0 ? "RT" : "swipe")));
        if (!walkerSteers)
        {
            const double d = travel(h, 15);
            QVERIFY2(d > 0.01, qPrintable(QString("B's held fine stick stopped steering after the walk's %1 (%2 m)")
                                          .arg(step == 0 ? "RT" : "swipe").arg(d)));
        }
    }
    if (walkerSteers)
    {
        // The walker's stick is the walk's: the spot does not move.
        h.pc->slotControllerInputChanged(0, 0, 255, QString());
        const double d = driftAfter(h);
        QVERIFY2(d < 0.005, qPrintable(QString("the walker's stick steered the follow spot %1 m after a cue step")
                                       .arg(d)));
        h.pc->slotControllerInputChanged(0, 0, 127, QString());
        // Another pad with Focus does not take the walk.
        const int inUse = q253Said(said, "Another controller is in use.");
        q253Press(h, 1, kQA);
        QCOMPARE(q253Said(said, "Another controller is in use."), inUse + 1);
        QCOMPARE(h.pc->controllerOwner(), quint32(0));
    }
    else
        h.pc->slotControllerInputChanged(1, 2, 127, QString());
    q253End(h, "walk");
    QVERIFY(!run->isWalking());
}

void FollowSpotFeel_Test::q253TheRestoreGlideWaitsForTheTool_data()
{
    QTest::addColumn<bool>("dragged");
    QTest::newRow("left alone") << false;
    QTest::newRow("dragged on the plot meanwhile") << true;
}

void FollowSpotFeel_Test::q253TheRestoreGlideWaitsForTheTool()
{
    QFETCH(bool, dragged);
    using CJ = ControllerJobs;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    q253Pads(stub, iom, false);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    jobs->setJobs(jobs->identityOfUniverse(0), CJ::Jobs(CJ::RunCues | CJ::Focus));
    jobs->setJobs(jobs->identityOfUniverse(1), CJ::Jobs(CJ::FollowSpot));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    const Q253Show show = q253Show(m_doc, h, false, false);
    // A cue's follow spot playing (nothing open in the Workbench).
    h.use(h.rig.targetScene);
    h.pc->m_focusedSceneId = Function::invalidId();
    for (int i = 0; i < 12; ++i)
        h.tick();
    QCOMPARE(h.pc->m_liveFollowSceneId, h.rig.targetScene->id());
    // B moves the subject off where the show has it.
    h.pc->slotControllerInputChanged(1, 0, 255, QString());
    QVERIFY2(travel(h, 20) > 0.1, "the stick moved nothing (no control)");
    h.pc->slotControllerInputChanged(1, 0, 127, QString());
    driftAfter(h);
    const QVector3D away = h.rig.now();
    QVERIFY((away - h.rig.home).length() > 0.1f);

    // A venue focus aims its call at that subject (another light): the spot holds.
    QString why;
    QVERIFY2(q253Start(h, show, "venue", h.rig.subject->id(), &why), qPrintable(why));
    h.tick();
    QCOMPARE(h.pc->followSpotStatus().heldBy, QString("Venue Focus"));
    // The cue ends meanwhile: the subject would glide back -- not now.
    h.rig.targetScene->stop(FunctionParent::master());
    for (int i = 0; i < 60; ++i)
    {
        h.tick();
        QCoreApplication::processEvents();
    }
    QVERIFY2(h.pc->m_glide.active, "no glide back began when the cue ended");
    const double moved = double((h.rig.now() - away).length());
    QVERIFY2(moved < 1e-4, qPrintable(QString("the subject glided %1 m while the venue focus aimed at it").arg(moved)));
    if (dragged)
    {
        /* Moved in the show meanwhile (dragged on the plot): it is there,
           and there it stays. The glide used to take it back to where the
           show had it before, over the edit. */
        const QVector3D there = away + QVector3D(0.0f, 1.0f, 0.0f);
        h.rig.subject->setPosition(there);
        h.tick();
        q253End(h, "venue");
        for (int i = 0; i < 120; ++i)
            h.tick();
        QVERIFY(!h.pc->m_glide.active);
        QCOMPARE(h.rig.subject->position(), there);
        QCOMPARE(h.rig.now(), there);
        return;
    }
    // The focus ends: it glides home, from where the subject is.
    q253End(h, "venue");
    h.tick();
    const double step = double((h.rig.now() - away).length());
    const double way = double((away - h.rig.home).length());
    QVERIFY2(step < 0.2 * way, qPrintable(QString("the glide jumped %1 m of its %2 m on its first step after the "
                                                  "focus").arg(step).arg(way)));
    for (int i = 0; i < 120 && h.pc->m_glide.active; ++i)
        h.tick();
    QVERIFY2((h.rig.now() - h.rig.home).length() < 1e-3f,
             qPrintable(QString("not home after the focus: %1 m off")
                        .arg(double((h.rig.now() - h.rig.home).length()))));
    QCOMPARE(h.rig.subject->position(), h.rig.home);    // the show never moved
}

void FollowSpotFeel_Test::q253ATwinPadDoesNotDoubleSteer()
{
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    q253Pads(stub, iom, true);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        jobs->resetAll();
        q253Unpads(stub, iom);
        h.pc->refreshStickBinding();
    });
    QVERIFY(h.pc->padRun()->sameController(0, 1));
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QVERIFY(h.pc->m_panBound);
    QCOMPARE(h.pc->m_panUniverse, quint32(0));
    const Q253Show show = q253Show(m_doc, h, false, false);
    h.use(h.rig.targetScene);
    auto fine = [&](uchar v, bool both) {
        h.pc->slotControllerInputChanged(0, 2, v, QString());
        if (both)
            h.pc->slotControllerInputChanged(1, 2, v, QString());
    };

    // The fine stick half pushed, read on one line; then on both, as the
    // same pad listed twice sends it: the same speed, not twice it.
    fine(191, false);
    travel(h, 15);
    const double once = travel(h, 30);
    fine(127, false);
    driftAfter(h);
    fine(191, true);
    travel(h, 15);
    const double twice = travel(h, 30);
    fine(127, true);
    driftAfter(h);
    QVERIFY2(once > 0.01, qPrintable(QString("the fine stick moved nothing (%1 m)").arg(once)));
    QVERIFY2(qAbs(twice - once) < 0.1 * once,
             qPrintable(QString("one pad seen twice steered %1 m against %2 m on one line: its fine stick "
                                "counted twice").arg(twice).arg(once)));

    // The tool and the follow spot on that pad, the tool taken on its twin
    // line: the bound stick (line 0) is the tool's -- it moves the head
    // being focused -- and the spot holds still.
    FocusSession::Options o;
    o.fixtures = { show.other->id() };
    o.first.kind = FocusSession::Reference::Target;
    o.first.id = show.elsewhere->id();
    QString why;
    QVERIFY2(h.pc->focusSession()->start(o, &why), qPrintable(why));
    h.pc->claimController(1);
    QVERIFY(h.pc->isToolsPad(0));
    QSignalSpy nudged(h.pc->focusSession(), &FocusSession::offsetChanged);
    h.pc->slotControllerInputChanged(0, 0, 255, QString());
    h.pc->slotControllerInputChanged(0, 2, 255, QString());
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("the tool's pad, on its twin line, steered the follow spot %1 m "
                                           "beside its own tool").arg(d)));
    QVERIFY2(!nudged.isEmpty(), "the tool's own pad, on its twin line, moved nothing of the tool");
    h.pc->slotControllerInputChanged(0, 0, 127, QString());
    h.pc->slotControllerInputChanged(0, 2, 127, QString());
}

namespace
{
/* Pad A listed twice (universes 0 and 1, one address: q253Pads()'s twin)
   and pad B on universe 2, with Focus only. */
void twinAndAnother(IOPluginStub *stub, InputOutputMap *iom, ControllerJobs *jobs)
{
    q253Pads(stub, iom, true);
    stub->m_lineNames << "Pad B (AA:BB:CC:00:00:02)";
    iom->setInputPatch(2, stub->name(), QString(), 2);
    jobs->setJobs(jobs->identityOfUniverse(2), ControllerJobs::Jobs(ControllerJobs::Focus));
}
}

void FollowSpotFeel_Test::aToolKeepsItsTwinPadWhenOneLineGoes()
{
    /* Twin follow-ups (0.4.13): padLost() cleared the tools' owner when
       the exact owning line went, though the pad's twin line was still
       here. With two pads, isToolsPad() was then false for that pad until
       its next press -- and with the Follow spot job too, its stick
       steered the follow spot instead of the tool it was working. The
       twin line takes the tools on. */
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    twinAndAnother(stub, iom, jobs);
    auto restore = qScopeGuard([&]() {
        h.pc->focusSession()->stop();
        jobs->resetAll();
        q253Unpads(stub, iom);
        iom->setInputPatch(2, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    PadRun *run = h.pc->padRun();
    QVERIFY(run->sameController(0, 1));
    QVERIFY(!run->sameController(0, 2));
    QCOMPARE(run->padCount(), 2);
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, quint32(0));
    const Q253Show show = q253Show(m_doc, h, false, false);
    h.use(h.rig.targetScene);

    // A Quick Focus on another light (not the spot's), taken by A on line 0.
    FocusSession::Options o;
    o.fixtures = { show.other->id() };
    o.first.kind = FocusSession::Reference::Target;
    o.first.id = show.elsewhere->id();
    QString why;
    QVERIFY2(h.pc->focusSession()->start(o, &why), qPrintable(why));
    h.pc->claimController(0);
    QVERIFY(h.pc->isToolsPad(1));

    // Line 0 goes (one of the pad's two listings); line 1 is the same pad.
    QVERIFY(iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine()));
    h.pc->refreshStickBinding();
    QCOMPARE(h.pc->m_panUniverse, quint32(1));
    QVERIFY2(h.pc->controllerOwner() == 1,
             qPrintable(QString("the owning line went and the tools' owner is %1, not the pad's twin line")
                            .arg(int(h.pc->controllerOwner()))));
    QVERIFY(h.pc->isToolsPad(1));
    QVERIFY(!h.pc->isToolsPad(2));
    // The Focus panels' line names the pad.
    QCOMPARE(h.pc->controllerOwnerName(), QString("Pad A (AA:BB:CC:00:00:01)"));

    // Its stick is the tool's: the head being focused moves, the spot holds.
    QSignalSpy nudged(h.pc->focusSession(), &FocusSession::offsetChanged);
    h.pc->slotControllerInputChanged(1, 0, 255, QString());
    h.pc->slotControllerInputChanged(1, 2, 255, QString());
    const double d = driftAfter(h);
    QVERIFY2(d < 0.005, qPrintable(QString("the tool's pad, its owning line gone, steered the follow spot %1 m "
                                           "with its twin line").arg(d)));
    QVERIFY2(!nudged.isEmpty(), "the tool's pad, its owning line gone, moved nothing of the tool");
    h.pc->slotControllerInputChanged(1, 0, 127, QString());
    h.pc->slotControllerInputChanged(1, 2, 127, QString());
    // B's press is still another pad's: told so, the owner kept.
    QStringList said;
    const QMetaObject::Connection listen = connect(h.pc, &ProgrammerController::operatorAnnounce, this,
                                                   [&said](const QString &text) { said << text; });
    q253Press(h, 2, kQA);
    disconnect(listen);
    QCOMPARE(q253Said(said, "Another controller is in use."), 1);
    QCOMPARE(h.pc->controllerOwner(), quint32(1));
}

void FollowSpotFeel_Test::aTwinPadsDpadIsOneFollowSpotStep_data()
{
    QTest::addColumn<bool>("tool");
    QTest::newRow("no tool") << false;
    QTest::newRow("a tool on another pad") << true;
}

void FollowSpotFeel_Test::aTwinPadsDpadIsOneFollowSpotStep()
{
    /* Twin follow-ups (0.4.13): followSpotTakes() came before the twin
       filter (downOnTwinLine()), with a tool running on another pad and
       with none: a pad listed twice sends each D-pad press on both lines,
       and the follow spot's speed and size stepped twice a press. */
    QFETCH(bool, tool);
    const quint32 kUp = 20, kDown = 21, kLeft = 22, kRight = 23;
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    IOPluginStub *stub = loadPadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControllerJobs *jobs = h.pc->controllerJobs();
    jobs->resetAll();
    twinAndAnother(stub, iom, jobs);
    QStringList said;
    const QMetaObject::Connection listen = connect(h.pc, &ProgrammerController::operatorAnnounce, this,
                                                   [&said](const QString &text) { said << text; });
    auto restore = qScopeGuard([&]() {
        disconnect(listen);
        h.pc->focusSession()->stop();
        jobs->resetAll();
        q253Unpads(stub, iom);
        iom->setInputPatch(2, QString(), QString(), QLCIOPlugin::invalidLine());
        h.pc->refreshStickBinding();
    });
    QVERIFY(h.pc->padRun()->sameController(0, 1));
    FollowSpotMover *m = h.pc->followSpotMover();
    QVERIFY(m != nullptr);
    m->setFixedDt(MasterTimer::tick() / 1000.0);
    h.pc->refreshStickBinding();
    const Q253Show show = q253Show(m_doc, h, false, false);
    h.use(h.rig.targetScene);
    for (int i = 0; i < 5; ++i)
        h.tick();
    QVERIFY(h.pc->followSpotStatus().state != ProgrammerController::FollowSpotStatus::Off);
    if (tool)
    {
        // Pad B works a Quick Focus on another light; A steers the spot.
        FocusSession::Options o;
        o.fixtures = { show.other->id() };
        o.first.kind = FocusSession::Reference::Target;
        o.first.id = show.elsewhere->id();
        QString why;
        QVERIFY2(h.pc->focusSession()->start(o, &why), qPrintable(why));
        h.pc->claimController(2);
        QVERIFY(!h.pc->isToolsPad(0));
    }
    auto input = [&](quint32 u, quint32 ch, uchar v) { h.pc->slotControllerInputChanged(u, ch, v, QString()); };
    // One press as the pad sends it: on both lines.
    auto both = [&](quint32 ch) {
        input(0, ch, 255);
        input(1, ch, 255);
        input(0, ch, 0);
        input(1, ch, 0);
    };
    QCOMPARE(m->multiplier(), 1.0);
    both(kUp);
    QVERIFY2(m->multiplier() == 1.5,
             qPrintable(QString("one D-pad Up on the twin pad: speed x%1, not x1.5").arg(m->multiplier())));
    both(kDown);
    QCOMPARE(m->multiplier(), 1.0);
    // Either line alone is still the pad's.
    input(1, kUp, 255);
    input(1, kUp, 0);
    QCOMPARE(m->multiplier(), 1.5);
    input(0, kDown, 255);
    input(0, kDown, 0);
    QCOMPARE(m->multiplier(), 1.0);

    // Size: what one line's press says, the twin pad's press says once.
    said.clear();
    input(0, kRight, 255);
    input(0, kRight, 0);
    const int once = int(said.size());
    QVERIFY2(once >= 1, "D-pad Right on one line said nothing (no control)");
    said.clear();
    both(kLeft);
    QVERIFY2(said.size() == once, qPrintable(QString("one D-pad Left on the twin pad stepped the size %1 times: %2")
                                                 .arg(said.size()).arg(said.join(" | "))));
}

void FollowSpotFeel_Test::report()
{
    if (qEnvironmentVariableIsEmpty("QLC_FSPOT_REPORT"))
        QSKIP("QLC_FSPOT_REPORT=1 for the table");
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();

    struct Case { const char *name; uchar x; };
    /* Symmetric about the middle of the 0..255 reading (127.5); the DS4's
       half throw as the HID plugin reads it (63 / 191 before 0.4.2's
       rounding, 64 / 191 since) is in stickReadingIsSymmetric(). */
    const QList<Case> cases = { { "full left  (0)", 0 }, { "full right (255)", 255 },
                                { "half left  (64)", 64 }, { "half right (191)", 191 },
                                { "light left (100)", 100 }, { "light right (155)", 155 } };
    h.use(h.rig.targetScene);
    for (const Case &c : cases)
    {
        h.use(h.rig.targetScene);
        qInfo().noquote() << line(QString("target  ") + c.name, h.hold(c.x));
    }
    for (const Case &c : cases)
    {
        h.rig.freeScene->stop(FunctionParent::master());
        h.spacingMs = 20;
        h.use(h.rig.freeScene);
        // Tilted off straight down first, so a pan moves the beam on the floor.
        h.stick(127, 255);
        for (int i = 0; i < 60; ++i)
            h.tick();
        h.stick(127, 127);
        for (int i = 0; i < 25; ++i)
            h.tick();
        qInfo().noquote() << line(QString("freefly ") + c.name, h.hold(c.x, 60, 15));
    }
}

/* The real clocks: the MasterTimer thread at 50 Hz and the controller's
   own 20 ms QTimer on the main thread, as the app runs them. Where the
   subject is at each DMX frame (a probe source, ticked by the MasterTimer
   after the functions): how far it moved frame to frame. */
void FollowSpotFeel_Test::realTimers()
{
    if (qEnvironmentVariableIsEmpty("QLC_FSPOT_REPORT"))
        QSKIP("QLC_FSPOT_REPORT=1 to measure on the real clocks");
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.use(h.rig.targetScene);
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(0);       // the real clocks

    struct Probe : public DMXSource
    {
        StageTarget *t;
        QMutex lock;
        QVector<QPair<qint64, QVector3D>> at;
        QElapsedTimer clock;
        void writeDMX(MasterTimer *, QList<Universe *>) override
        {
            QMutexLocker l(&lock);
            at.append({ clock.nsecsElapsed(), t->positionIn(0) });
        }
    } probe;
    probe.t = h.rig.subject;
    probe.clock.start();

    MasterTimer *mt = m_doc->masterTimer();
    mt->start();
    mt->registerDMXSource(&probe);
    QTest::qWait(300);
    h.stick(255);
    QTest::qWait(500);
    {
        QMutexLocker l(&probe.lock);
        probe.at.clear();
    }
    QTest::qWait(3000);
    mt->unregisterDMXSource(&probe);
    h.stick(127);
    QVector<QPair<qint64, QVector3D>> at;
    {
        QMutexLocker l(&probe.lock);
        at = probe.at;
    }
    mt->stop();

    QVector<double> steps, gaps;
    int zeros = 0, doubles = 0;
    double total = 0;
    for (int i = 1; i < at.size(); ++i)
    {
        const double s = (at[i].second - at[i - 1].second).length();
        steps << s;
        gaps << (at[i].first - at[i - 1].first) / 1.0e6;
        total += s;
    }
    const double m = mean(steps);
    for (double s : steps)
    {
        if (s < m * 0.25)
            ++zeros;
        else if (s > m * 1.6)
            ++doubles;
    }
    const double secs = (at.last().first - at.first().first) / 1.0e9;
    qInfo().noquote() << QString("real clocks, full right: %1 frames in %2 s | MasterTimer frame %3 ms +- %4 | "
                                 "subject %5 m/s | per-frame step mean %6 mm CoV %7 | frames with no step %8 "
                                 "(%9%), with a double step %10")
                             .arg(at.size()).arg(secs, 0, 'f', 2).arg(mean(gaps), 0, 'f', 2)
                             .arg(stdev(gaps), 0, 'f', 2).arg(total / secs, 0, 'f', 3)
                             .arg(m * 1000, 0, 'f', 1).arg(stdev(steps) / m, 0, 'f', 3)
                             .arg(zeros).arg(100.0 * zeros / steps.size(), 0, 'f', 0).arg(doubles);
}

/* Free-fly on the real clocks: the effect runner ticks the script on its
   own 20 ms main-thread timer and the MasterTimer sends what it last
   published -- so a free-flying head's per-frame step is only as even as
   those two clocks are. Measured, not fixed here (every effect shares it). */
void FollowSpotFeel_Test::realTimersFreeFly()
{
    if (qEnvironmentVariableIsEmpty("QLC_FSPOT_REPORT"))
        QSKIP("QLC_FSPOT_REPORT=1 to measure on the real clocks");
    Harness h { m_doc, makeRig(m_doc), m_doc->masterTimer(), m_doc->programmer() };
    h.bind();
    h.spacingMs = 20;
    h.use(h.rig.freeScene);
    if (FollowSpotMover *m = h.pc->followSpotMover())
        m->setFixedDt(0);

    /* What the MasterTimer sends this frame: the runner's last published
       writes (its writeDMX() copies the same list). */
    struct Probe : public DMXSource
    {
        EffectScriptRunner *runner = nullptr;
        quint32 fixture = 0;
        QMutex lock;
        QVector<int> pans;
        void writeDMX(MasterTimer *, QList<Universe *>) override
        {
            QList<EffectInstance::DmxWrite> w;
            {
                QMutexLocker l(&runner->m_writesMutex);
                w = runner->m_publishedWrites;
            }
            int msb = -1, lsb = -1;
            for (const EffectInstance::DmxWrite &d : w)
                if (d.fixtureId == fixture && d.channel == 0)
                    msb = d.value;
                else if (d.fixtureId == fixture && d.channel == 1)
                    lsb = d.value;
            if (msb < 0 || lsb < 0)
                return;
            QMutexLocker l(&lock);
            pans << ((msb << 8) | lsb);
        }
    } probe;
    probe.runner = m_doc->effectScriptRunner();
    probe.fixture = h.rig.fine->id();
    MasterTimer *mt = m_doc->masterTimer();
    mt->start();
    QTest::qWait(200);
    h.stick(127, 255);          // off straight down first
    QTest::qWait(1500);
    h.stick(255, 127);
    QTest::qWait(500);
    mt->registerDMXSource(&probe);
    QTest::qWait(3000);
    mt->unregisterDMXSource(&probe);
    h.stick(127, 127);
    mt->stop();
    QVector<double> steps;
    int zeros = 0, doubles = 0;
    for (int i = 1; i < probe.pans.size(); ++i)
        steps << std::abs(probe.pans[i] - probe.pans[i - 1]);
    const double m = mean(steps);
    for (double st : steps)
    {
        if (st < m * 0.25)
            ++zeros;
        else if (st > m * 1.6)
            ++doubles;
    }
    qInfo().noquote() << QString("real clocks, free-fly full right: %1 frames | per-frame 16-bit pan step mean %2 "
                                 "CoV %3 | frames with no step %4, with a double step %5")
                             .arg(steps.size()).arg(m, 0, 'f', 1).arg(stdev(steps) / m, 0, 'f', 3)
                             .arg(zeros).arg(doubles);
}

QTEST_MAIN(FollowSpotFeel_Test)
