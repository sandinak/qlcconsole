/*
  Q Light Controller Plus
  followspotmover.cpp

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

#include <QtMath>
#include <cmath>

#include "followspotmover.h"
#include "followspotoperator.h"
#include "monitorproperties.h"
#include "aimsolver.h"
#include "fixture.h"
#include "mastertimer.h"
#include "stagetarget.h"
#include "scene.h"
#include "doc.h"

FollowSpotMover::FollowSpotMover(Doc *doc)
    : m_doc(doc)
    , m_clock(MasterTimer::tick() / 1000.0)
{
}

FollowSpotMover::~FollowSpotMover()
{
    if (m_registered && m_doc != nullptr && m_doc->masterTimer() != nullptr)
        m_doc->masterTimer()->unregisterDMXSource(this);
}

void FollowSpotMover::follow(quint32 sceneId, quint32 targetId, bool flies)
{
    bool reg = false, unreg = false;
    {
        QMutexLocker l(&m_mutex);
        m_flies = flies;
        if (sceneId == m_sceneId && targetId == m_targetId)
            return;
        // Another subject (or none): it starts from rest, not with the last one's speed.
        if (targetId != m_targetId || sceneId == UINT_MAX)
        {
            m_drive.stop();
            m_startSeen = false;
        }
        m_sceneId = sceneId;
        m_cueScene = nullptr;
        m_scene = sceneId == UINT_MAX ? nullptr : qobject_cast<Scene *>(m_doc->function(sceneId));
        m_targetId = sceneId == UINT_MAX ? UINT_MAX : targetId;
        if (sceneId != UINT_MAX && !m_registered)
        {
            m_registered = reg = true;
            m_clock.reset();
        }
        else if (sceneId == UINT_MAX && m_registered)
        {
            m_registered = false;
            unreg = true;
        }
    }
    // Outside the lock: the MasterTimer holds its list's while it ticks this.
    MasterTimer *mt = m_doc->masterTimer();
    if (mt == nullptr)
        return;
    if (reg)
        mt->registerDMXSource(this);
    else if (unreg)
        mt->unregisterDMXSource(this);
}

void FollowSpotMover::cueStarts(quint32 targetId, Scene *scene)
{
    QMutexLocker l(&m_mutex);
    if (m_sceneId != UINT_MAX && targetId == m_targetId)
        m_cueScene = scene;
}

void FollowSpotMover::sceneGone(quint32 sceneId)
{
    {
        QMutexLocker l(&m_mutex);
        if (m_cueScene != nullptr && m_cueScene->id() == sceneId)
            m_cueScene = nullptr;
        if (m_sceneId != sceneId)
            return;
    }
    follow(UINT_MAX, UINT_MAX);
}

quint32 FollowSpotMover::sceneId() const
{
    QMutexLocker l(&m_mutex);
    return m_sceneId;
}

quint32 FollowSpotMover::targetId() const
{
    QMutexLocker l(&m_mutex);
    return m_targetId;
}

bool FollowSpotMover::isOn() const
{
    QMutexLocker l(&m_mutex);
    return m_sceneId != UINT_MAX;
}

void FollowSpotMover::setSettings(const FollowSpotDrive::Settings &s)
{
    QMutexLocker l(&m_mutex);
    m_drive.setSettings(s);
}

FollowSpotDrive::Settings FollowSpotMover::settings() const
{
    QMutexLocker l(&m_mutex);
    return m_drive.settings();
}

void FollowSpotMover::setSticks(double coarseX, double coarseY, double fineX, double fineY)
{
    QMutexLocker l(&m_mutex);
    m_drive.setCoarse(coarseX, coarseY);
    m_drive.setFine(fineX, fineY);
}

void FollowSpotMover::setFacing(int degrees)
{
    const int f = FollowSpotOperator::snapFacing(degrees);
    const double r = f * M_PI / 180.0;
    QMutexLocker l(&m_mutex);
    m_facing = f;
    m_facingCos = std::cos(r);
    m_facingSin = std::sin(r);
}

int FollowSpotMover::facing() const
{
    QMutexLocker l(&m_mutex);
    return m_facing;
}

bool FollowSpotMover::stepMultiplier(int dir)
{
    QMutexLocker l(&m_mutex);
    return m_drive.stepMultiplier(dir);
}

double FollowSpotMover::multiplier() const
{
    QMutexLocker l(&m_mutex);
    return m_drive.multiplier();
}

void FollowSpotMover::setMultiplier(double m)
{
    QMutexLocker l(&m_mutex);
    m_drive.setMultiplier(m);
}

QPointF FollowSpotMover::velocity() const
{
    QMutexLocker l(&m_mutex);
    return m_drive.velocity();
}

bool FollowSpotMover::isActive() const
{
    QMutexLocker l(&m_mutex);
    return m_drive.isActive();
}

void FollowSpotMover::setMovesHome(bool on)
{
    QMutexLocker l(&m_mutex);
    m_movesHome = on;
}

void FollowSpotMover::stop()
{
    QMutexLocker l(&m_mutex);
    m_drive.stop();
}

int FollowSpotMover::takeMoves()
{
    QMutexLocker l(&m_mutex);
    const int n = m_moves;
    m_moves = 0;
    return n;
}

void FollowSpotMover::setFixedDt(double dt)
{
    QMutexLocker l(&m_mutex);
    m_clock.setFixed(dt);
}

void FollowSpotMover::startAgain(int flight)
{
    m_startSeen = true;
    m_flight = flight;
    m_drive.stop();
    m_heldStick = m_drive.wanted();
    m_waits = !m_heldStick.isNull();
    m_took = false;
    m_easeMs = 0.0;
}

bool FollowSpotMover::handHasIt(StageTarget *t)
{
    if (!m_startSeen || t->flight() != m_flight)
    {
        m_settle = m_startSeen ? 3 : 0;
        startAgain(t->flight());
    }
    if (m_settle > 0)
    {
        --m_settle;
        return false;
    }
    if (!m_waits)
        return true;
    /* Held through a GO that moves the lights, the stick would cut the cue's
       move short; the cue goes on, and a push takes over at once. */
    const QPointF now = m_drive.wanted();
    const QPointF by = now - m_heldStick;
    m_waits = !now.isNull() && std::hypot(by.x(), by.y()) < 0.2 * m_drive.settings().topSpeed
              && lit() != nullptr && lit()->isAimUnderWay();
    return !m_waits;
}

bool FollowSpotMover::beamOnItsWay(const StageTarget *t, QVector3D &at) const
{
    Scene::AimUnderWay light;
    AimSolver::Frame frame;
    if (lit() == nullptr || !lit()->isAimUnderWay(&light) || !AimSolver::frameFor(m_doc, light.fixture, frame))
        return false;
    const Fixture *fx = m_doc->fixture(light.fixture);
    const FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(light.fixture);
    const float down = AimSolver::aimPointFor(m_doc, light.fixture, t, true,
                                              AimSolver::sceneFramesSubject(m_doc, lit())).z() - frame.position.z();
    auto meets = [&](const QByteArray &values, QVector3D &p) {
        QVector3D dir;
        // Level, it meets that height nowhere; nearly so, far off the stage.
        if (fx == nullptr || !AimSolver::headDirection(fx, values, 0, rp, dir)
            || qAbs(dir.z()) < 0.05f || down / dir.z() <= 0.0f)
            return false;
        p = frame.position + dir * (down / dir.z());
        return true;
    };
    // By how far it has to go: what puts a beam off its subject (a framing,
    // a calibration) is in both.
    QVector3D now, going;
    if (!meets(light.now, now) || !meets(light.going, going))
        return false;
    at = now - going;
    return true;
}

void FollowSpotMover::step(double dt)
{
    QMutexLocker l(&m_mutex);
    if (m_sceneId == UINT_MAX)
        return;
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *t = m_targetId != UINT_MAX && mp != nullptr ? mp->stageTarget(m_targetId) : nullptr;
    if (m_flies && t != nullptr && !handHasIt(t))
        return;
    const QPointF d = m_drive.step(dt);
    if (t == nullptr || (d.x() == 0.0 && d.y() == 0.0))
        return;
    /* Across the floor at its own height, in the live cue's blocking (a
       person on a riser stays on it; Default stays where it was). */
    const quint32 blocking = m_movesHome ? MonitorProperties::defaultBlocking() : mp->liveBlocking();
    /* Not a subject when the live cue's blocking has them off stage. */
    if (!mp->targetOnStage(t, blocking))
        return;
    if (!m_flies)
        t->forget();        // placed in the show: from where the show has it
    QVector3D p = t->positionIn(blocking);
    /* The cue was still taking the lights to it: the spot goes on from where
       it is, not from where the cue had it going. */
    QVector3D at;               // from its subject
    if (m_flies && !m_took && beamOnItsWay(t, at))
    {
        p += QVector3D(at.x(), at.y(), 0.0f);
        m_easeMs = kTakeOverMs;
    }
    m_took = true;
    /* The stick as the operator stands: up is the way they face, right
       their right (a turn worked out once, in setFacing()). */
    const QPointF w = FollowSpotOperator::onFloor(d.x(), d.y(), m_facingCos, m_facingSin);
    p.setX(qBound(-kReach, p.x() + float(w.x()), kReach));
    p.setY(qBound(-kReach, p.y() + float(w.y()), kReach));
    if (m_flies)
    {
        t->fly(blocking, p);
        mp->noteSpotted(t->id());
    }
    else
        mp->setTargetPositionIn(t, blocking, p);
    /* Re-resolve only the position looks into the scene's faders, at 0
       time, on its next write (the next frame): the heads converge on the
       moved subject without the dimmer/colour faders being rebuilt. Taking
       over from a cue's move, they close in on it over a moment. */
    if (lit() != nullptr)
        lit()->requestReaim(uint(m_easeMs));
    m_easeMs = qMax(0.0, m_easeMs - dt * 1000.0);
    ++m_moves;
}

void FollowSpotMover::writeDMX(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer)
    Q_UNUSED(universes)
    double dt;
    {
        QMutexLocker l(&m_mutex);
        dt = m_clock.next();
        ++m_frames;
    }
    step(dt);
}

void FollowSpotMover::mainTick(double nominal)
{
    {
        QMutexLocker l(&m_mutex);
        if (m_sceneId == UINT_MAX || m_frames != m_framesSeen)
        {
            m_framesSeen = m_frames;
            m_idleTicks = 0;
            return;
        }
        if (++m_idleTicks < 3)
            return;
    }
    step(nominal);
}
