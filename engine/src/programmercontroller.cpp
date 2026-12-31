/*
  Q Light Controller Plus
  programmercontroller.cpp

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#include <QtAlgorithms>
#include <QDebug>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>

#include "monitorproperties.h"

#include <QMutexLocker>
#include <QVariant>
#include <QTimer>
#include <QScopeGuard>

#include "programmercontroller.h"
#include "controllerjobs.h"
#include "padrun.h"
#include "controlmap.h"
#include "controllerkeepalive.h"
#include "venuecorrections.h"
#include "refinesession.h"
#include "boardcueedit.h"
#include "boardtransport.h"
#include "focussession.h"
#include "focuscalls.h"
#include "fixturegroupusage.h"
#include "lightsasgroup.h"
#include "focuscallcue.h"
#include "gamepadrole.h"

#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "measurementunits.h"
#include "righeads.h"
#include "aimsolver.h"
#include "paletteops.h"
#include "function.h"
#include "scene.h"
#include "scenevalue.h"
#include "chaser.h"
#include "chaseraction.h"
#include "showcontrol.h"
#include "collection.h"
#include "show.h"
#include "track.h"
#include "showfunction.h"
#include "qlcpalette.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "qlccapability.h"
#include "qlcfixturemode.h"
#include "mastertimer.h"
#include "programmerflasher.h"
#include "highlighteffect.h"
#include "parkeffect.h"
#include "fixturerest.h"
#include "outputrulekeeper.h"
#include "markeffect.h"
#include "markplanner.h"
#include "capturemanager.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "patchundo.h"
#include "inputpatch.h"
#include "qlcioplugin.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "universe.h"
#include "monitorproperties.h"
#include "blocking.h"
#include "stagetarget.h"
#include "showtreecontroller.h"
#include "truss.h"
#include "followspotmover.h"
#include "effectscriptrunner.h"
#include <QtMath>
#include <QLocale>
#include <QVector3D>

ProgrammerController::ProgrammerController(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    qDebug() << "[PC] ProgrammerController constructed";
    m_programmerFlasher = new ProgrammerFlasher(m_doc);
    m_highlightEffect = new HighlightEffect(m_doc);
    m_parkEffect = new ParkEffect(m_doc);
    m_markEffect = new MarkEffect(m_doc);
    m_followMover = new FollowSpotMover(m_doc);
    m_lightsAsGroup = new LightsAsGroup(m_doc);
    connect(m_doc, &Doc::clearing, this, [this]() { m_lightsAsGroup->forget(); });
    /* The scene the follow spot moves is going: let go of it first (the
       MasterTimer thread steps the mover with that scene in hand). */
    connect(m_doc, &Doc::functionRemoved, this, [this](quint32 id) { m_followMover->sceneGone(id); });
    /* A new show: where the last one's beam was left, and which of its
       subjects a follow was holding or gliding back, are that show's. Kept,
       the new show's first follow-spot cue (Hold Last Position) put its
       subject where the old show's beam had been, and a glide or restore
       moved whichever new target took the old one's id. */
    connect(m_doc, &Doc::clearing, this, [this]() {
        m_followMover->follow(UINT_MAX, UINT_MAX);
        m_flightTarget = UINT_MAX;
        m_strays.clear();
        m_flights.clear();
        m_glide.active = false;
        m_liveFollowSceneId = Function::invalidId();
        m_liveFollowPalette = UINT_MAX;
        m_liveFollowTarget = UINT_MAX;
        m_liveFollowScanResult = Function::invalidId();
        m_liveFollowScanTicks = 0;
        m_stageAimValid = false;
    });
    // The mark set auto-releases fixtures on reveal; surface that to the monitor.
    connect(m_markEffect, &MarkEffect::fixtureRevealed,
            this, &ProgrammerController::markChanged);
    m_focusSession = new FocusSession(m_doc, this);
    /* Focus calls and per-venue corrections (docs/design/FOCUS_REFINE_DESIGN.md): the
       show's calls, the venue's corrections beside the show file, and
       Refine -- the same controller on a cue's own values. */
    m_venues = new VenueCorrections(m_doc, this);
    m_focusSession->setVenues(m_venues);
    /* Where the follow-spot operator stands is the stick's and the venue's:
       another of either, and the stick turns to it. A venue renamed takes
       its operators with it. */
    connect(m_venues, &VenueCorrections::venueRenamed, this, [this](const QString &from, const QString &to) {
        QMap<QPair<QString, QString>, FollowSpotOperator> moved;
        for (auto it = m_operators.constBegin(); it != m_operators.constEnd(); ++it)
            moved.insert(it.key().first == from ? qMakePair(to, it.key().second) : it.key(), it.value());
        if (moved != m_operators)
        {
            m_operators = moved;
            m_doc->setModified();
        }
    });
    connect(m_venues, &VenueCorrections::activeVenueChanged, this, [this]() { applyFollowSpotOperator(); });
    connect(this, &ProgrammerController::axisBindingChanged, this, [this]() {
        /* A pad that sleeps or is unplugged keeps its operator: the stick
           there was stays whose it is until another is bound (a DualSense
           asleep is not front of house). */
        const QString stick = followSpotStickName();
        if (!stick.isEmpty())
            m_lastStickName = stick;
        applyFollowSpotOperator();
    });
    m_focusCalls = new FocusCalls(m_doc, this);
    m_controllerJobs = new ControllerJobs(m_doc, this);
    m_refineSession = new RefineSession(m_doc, this);
    // The light itself, from the walk (Q192): its corrections go where Focus mode's do.
    m_refineSession->setVenues(m_venues);
    m_boardCueEdit = new BoardCueEdit(m_doc, this);
    // Its Record / Update keys are lit while a press would keep something.
    connect(m_boardCueEdit, &BoardCueEdit::changed, this, [this]() {
        if (ControlMap *cm = m_doc->controlMap())
            cm->refreshLamps();
    });
    m_padRun = new PadRun(m_doc, this, this);
    /* A job taken away while in use lets go (CONTROLLER_JOBS.md 10): the
       runner disarms, the focus's pad lets the tool go to another, the
       follow spot's stick is found again on a pad that has the job. */
    connect(m_controllerJobs, &ControllerJobs::jobsChanged, this, [this]() {
        m_padRun->jobsChanged();
        if (m_ownerUniverse != 0xFFFFFFFF && !m_controllerJobs->has(m_ownerUniverse, ControllerJobs::Focus))
        {
            m_ownerUniverse = 0xFFFFFFFF;
            emit focusControllerChanged();
        }
        /* A pad that lost the Follow spot job leaves nothing pushed: its
           events are dropped from now on, so its last push (a stick held
           as the job went) would drive the spot on by itself (review
           0.4.10, H2). A stick bound by hand stays bound, and still. */
        if ((m_panBound && !m_controllerJobs->has(m_panUniverse, ControllerJobs::FollowSpot))
            || (m_tiltBound && !m_controllerJobs->has(m_tiltUniverse, ControllerJobs::FollowSpot)))
            letGoOfFollowSpotInputs(m_panBound ? m_panUniverse : m_tiltUniverse, true);
        /* Each pad's own fine stick and facing push: only the pads that
           lost the job let go (review 0.4.10 verify, H-A). */
        {
            QList<quint32> lost;
            for (auto it = m_finePads.constBegin(); it != m_finePads.constEnd(); ++it)
                if (!m_controllerJobs->has(it.key(), ControllerJobs::FollowSpot))
                    lost << it.key();
            if (m_recalUniverse != UINT_MAX && !lost.contains(m_recalUniverse)
                && !m_controllerJobs->has(m_recalUniverse, ControllerJobs::FollowSpot))
                lost << m_recalUniverse;
            for (quint32 u : std::as_const(lost))
                letGoOfFollowSpotInputs(u, false);
        }
        refreshStickBinding();
        emit axisBindingChanged();      // the follow spot's set-up says it
        refreshPadLight();
    });
    /* The emergency stop is every pad's, in any role, with no tool or
       follow spot on: until the full reader below is connected (it is
       connected when anything needs the controller) this one watches the
       four and nothing else. */
    if (m_doc->inputOutputMap() != nullptr)
        connect(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged, this,
                [this](quint32 universe, quint32 channel, uchar value, const QString &) {
            if (m_controllerInputConnected || m_padRun == nullptr)
                return;
            const quint32 wasActing = m_actingUniverse;
            m_actingUniverse = universe;
            const auto acting = qScopeGuard([this, wasActing]() { m_actingUniverse = wasActing; });
            m_padRun->watchStop(universe, GamepadRole::Role(controllerRole(universe, channel)), value);
        });
    // The Run role reads the controller even with no tool or follow spot on.
    connect(m_padRun, &PadRun::enabledChanged, this, [this](bool on) {
        if (on)
            connectControllerInput();
        refreshControllerKeepAlive();
    });
    /* The Controller Test opened or closed: a button held across it is not
       held after (its release may have gone to the test), so a View held
       as it opened cannot make a later Menu the role chord. */
    connect(m_padRun, &PadRun::testingChanged, this, [this]() {
        m_heldRoles.clear();
        m_viewChord = false;
        m_centreChord = false;
    });
    connect(this, &ProgrammerController::controllerLost, m_padRun, [this](bool lost) {
        if (lost)
            m_padRun->controllerLost();
    });
    m_focusCallCue = new FocusCallCue(m_doc, m_focusSession, m_focusCalls, this);
    /* Gap 5: one controller tool at a time, and a start never throws away
       another's (or its own) unsaved work: it is refused, saying what to
       do first. */
    auto busy = [this](QString *why) {
        QString reason;
        if (m_focusSession->isActive() && m_focusSession->hasUnsaved())
        {
            const int n = m_focusSession->unsavedFixtures().size();
            const QString tool = m_focusSession->isRunningCalls() ? tr("Venue focus") : tr("Quick focus");
            reason = (n == 1 ? tr("%1 has 1 light not saved").arg(tool) : tr("%1 has %2 lights not saved").arg(tool).arg(n))
                     + padText(tr(": save it ({A}) or put it back ({B}) first."));
        }
        else if (m_refineSession->isActive() && m_refineSession->hasPending())
        {
            const int n = m_refineSession->pendingCount();
            const QString tool = m_refineSession->isSceneMode() ? tr("Focus this look") : tr("Focus this cue");
            reason = (n == 1 ? tr("%1 has 1 change not kept").arg(tool) : tr("%1 has %2 changes not kept").arg(tool).arg(n))
                     + padText(tr(": keep it ({A}) or go back to the cue ({B}) first."));
        }
        else if (m_boardCueEdit->hasPending())
        {
            // A board's turns on a cue: kept or dropped there first (never thrown away).
            reason = tr("A board has %1 on cue %2 not kept: Record into Cue or Drop them first.")
                         .arg(BoardCueEdit::changes(m_boardCueEdit->pendingCount()),
                              m_boardCueEdit->cueText(m_boardCueEdit->pendingCue()));
        }
        if (reason.isEmpty())
            return true;
        if (why != nullptr)
            *why = reason;
        return false;
    };
    m_focusSession->setStartGuard(busy);
    m_refineSession->setStartGuard(busy);
    /* The board's own start: never over a pad's Focus this cue or Quick
       focus at work (the same rule the other way: unkept work is never
       thrown away, and two tools never drive one rig). */
    m_boardCueEdit->setStartGuard([this](QString *why) {
        QString reason;
        if (m_refineSession->isActive())
            reason = tr("The pad is focusing cue %1: finish there first.").arg(m_refineSession->cueId() != UINT_MAX
                         ? m_boardCueEdit->cueText(m_refineSession->cueId()) : QString());
        else if (m_focusSession->isActive())
            reason = tr("The pad is in Quick focus or Venue focus: finish there first.");
        if (reason.isEmpty())
            return true;
        if (why != nullptr)
            *why = reason;
        return false;
    });
    /* Spoken unless the operator chose lights only -- except what is
       important, which is always said (Q131). */
    connect(m_focusCallCue, &FocusCallCue::announce, this, [this](const QString &text, int priority) {
        tellOperator(padText(text), priority);      // {A} in the pad's own names
    });
    /* The Run role (PadRun rule 6): the calls start with LT + Menu, armed,
       the pad is in FOCUS while they run, and RT past the last call says
       how to finish rather than finishing. */
    m_focusCallCue->setRunRole(m_padRun->isEnabled());
    // How it starts from a pad: one source (PadRun::focusStart()).
    m_focusCallCue->setStartProbe([this]() { return int(m_padRun->focusStart()); });
    connect(m_padRun, &PadRun::enabledChanged, m_focusCallCue, &FocusCallCue::setRunRole);
    m_focusSession->setLastCallHold([this]() { return m_padRun->lastCallHold(); });
    connect(m_focusCallCue, &FocusCallCue::stateChanged, this, [this]() {
        // A new FOCUS (or none): LT's step starts afresh.
        m_focusLt.reset();
        m_focusLtChord = false;
        m_padRun->focusCueChanged();
        if (m_focusCallCue->state() != FocusCallCue::NamingVenue)
            m_holdVenueA.reset();
        // Armed: the controller is read for Start, even with nothing else on.
        if (m_focusCallCue->isArmed())
            connectControllerInput();
        /* Waiting again (the start given up): the owner the start claimed
           goes once the press that gave it up is done. */
        if (m_focusCallCue->isArmed())
            releaseControllerSoon();
        else
            releaseOwnerIfIdle();
    });
    connect(m_focusSession, &FocusSession::announce, this, &ProgrammerController::tellOperator);
    connect(m_refineSession, &RefineSession::announce, this, &ProgrammerController::tellOperator);
    /* The pad (Q126): its light bar follows the status lamp, and it buzzes
       on a keep -- twice when another light is still unsaved. */
    connect(m_focusSession, &FocusSession::unsavedChanged, this, &ProgrammerController::refreshPadLight);
    connect(m_focusSession, &FocusSession::currentChanged, this, &ProgrammerController::refreshPadLight);
    connect(m_focusSession, &FocusSession::started, this, &ProgrammerController::refreshPadLight);
    connect(m_focusSession, &FocusSession::stopped, this, &ProgrammerController::refreshPadLight);
    connect(m_focusSession, &FocusSession::headSaved, this, [this]() {
        padRumble(m_focusSession->saveStatus() == FocusSession::AllSaved ? 1 : 2);
    });
    connect(m_refineSession, &RefineSession::changed, this, &ProgrammerController::refreshPadLight);
    connect(m_refineSession, &RefineSession::started, this, &ProgrammerController::refreshPadLight);
    connect(m_refineSession, &RefineSession::stopped, this, &ProgrammerController::refreshPadLight);
    connect(m_refineSession, &RefineSession::kept, this, [this]() { padRumble(1); });
    // A tool that ends while holding (Q140) leaves nothing held for the next.
    auto letGo = [this]() {
        if (m_holding && !m_focusSession->isActive() && !m_refineSession->isActive())
        {
            m_holding = false;
            m_focusSession->setHolding(false);
            m_refineSession->setHolding(false);
            emit holdingChanged(false);
        }
        /* Nor its sticks (the emergency stop ending it too, E9): only the
           tools read them, and a pad steering the follow spot beside it
           keeps its own (Q253). */
        if (!m_focusSession->isActive() && !m_refineSession->isActive())
            centreToolSticks();
    };
    connect(m_focusSession, &FocusSession::stopped, this, letGo);
    connect(m_refineSession, &RefineSession::stopped, this, letGo);
    /* Nothing reaching the rig (Blackout, the Grand Master at zero, a
       universe with no output): said, not a cheerful "fixture 3 of 8". */
    connect(m_focusSession, &FocusSession::started, this, [this]() {
        m_lastRigProblem.clear();
        checkRigOutput(m_focusSession->currentFixture());
    });
    connect(m_focusSession, &FocusSession::currentChanged, this, [this](quint32 fid) { checkRigOutput(fid); });
    connect(m_refineSession, &RefineSession::started, this, [this]() {
        m_lastRigProblem.clear();
        checkRigOutput(m_refineSession->scopeFixtures().value(0, 0xFFFFFFFF));
    });
    connect(m_refineSession, &RefineSession::changed, this, [this]() {
        if (m_refineSession->isActive())
            checkRigOutput(m_refineSession->scopeFixtures().value(0, 0xFFFFFFFF));
    });
    // Say the light: asked for, so always said.
    connect(m_focusSession, &FocusSession::sayLight, this, [this](const QString &text) {
        emit operatorAnnounce(text, ControllerScheme::ConfirmPriority);
    });
    connect(m_refineSession, &RefineSession::sayLight, this, [this](const QString &text) {
        emit operatorAnnounce(text, ControllerScheme::ConfirmPriority);
    });
    connect(m_doc, &Doc::clearing, this, [this]() {
        m_refineSession->stop();
        m_venues->reset();
        m_focusCalls->clear();
    });
    connect(m_refineSession, &RefineSession::started, this, [this]() {
        if (m_focusSession->isActive())
            m_focusSession->stop();
        connectControllerInput();
        /* The tool's sticks only (centreToolSticks(), below): a pad steering
           the follow spot beside it keeps its fine stick, through a walk's
           every cue step too (Q253). */
        m_touch.reset();
        refreshPadFamily();
        m_refineSession->setStick(RefineSession::Coarse, 0.5f, 0.5f);
        m_refineSession->setStick(RefineSession::Fine, 0.5f, 0.5f);
        m_joyTickClock.invalidate();
        refreshControllerKeepAlive();
        m_padPresent = focusController().present;
        m_padLost = false;
        sayNoController();
    });
    connect(m_refineSession, &RefineSession::stopped, this, [this]() {
        refreshControllerKeepAlive();
        /* A walk's cue step stops Focus this cue to start it on the next
           cue: no end, so the walker keeps the walk (review of Q253). */
        if (m_padRun == nullptr || !m_padRun->isRestarting())
            releaseOwnerIfIdle();
    });
    // Its sticks start centred; the follow spot's stay its own (Q253).
    connect(m_refineSession, &RefineSession::started, this, [this]() {
        centreToolSticks();
        ++m_toolGeneration;
        syncSpotToolPad();
    });
    /* Focus mode takes the stick from the follow spot's data channel while it
       runs (a free-flying follow spot must not fly while its stick is
       aligning the rig), and gives it back as it stands when it stops. */
    connect(m_focusSession, &FocusSession::started, this, [this]() {
        // One tool owns the controller at a time.
        if (m_refineSession != nullptr && m_refineSession->isActive())
            m_refineSession->stop();
        connectControllerInput();    // even with no follow-spot axes bound
        /* The tool's sticks start centred; the follow spot's are its own
           (board Q253: another pad may steer it beside the tool -- the
           tool's pad lets go of it, syncSpotToolPad()). */
        centreToolSticks();
        ++m_toolGeneration;
        m_focusSession->setStick(FocusSession::Coarse, m_toolPanNorm, m_toolTiltNorm);
        syncSpotToolPad();
        emit joystickUpdated(0.5f, 0.5f);
        m_joyTickClock.invalidate();
        refreshControllerKeepAlive();
        m_padPresent = focusController().present;
        m_padLost = false;
    });
    /* Said before the first where line, so "fixture 1 of 8" (or the call)
       is the last thing heard. */
    connect(m_focusSession, &FocusSession::starting, this, [this]() {
        // Its lines name the controls as the pad in hand does (Q170).
        refreshPadFamily();
        m_touch.reset();
    });
    connect(m_focusSession, &FocusSession::starting, this, &ProgrammerController::sayNoController);
    connect(m_focusSession, &FocusSession::stopped, this, [this]() {
        emit joystickUpdated(m_panNorm, m_tiltNorm);
        refreshControllerKeepAlive();
        releaseOwnerIfIdle();
    });
    /* While Focus mode or the follow spot reads a controller, keep the app
       out of App Nap and say when the controller is paused. */
    m_keepAlive = new ControllerKeepAlive(this);
    m_keepAliveTimer = new QTimer(this);
    m_keepAliveTimer->setInterval(2000);
    connect(m_keepAliveTimer, &QTimer::timeout,
            this, &ProgrammerController::refreshControllerKeepAlive);
    connect(this, &ProgrammerController::focusControllerChanged,
            this, &ProgrammerController::refreshControllerKeepAlive);
    connect(this, &ProgrammerController::focusControllerChanged,
            this, &ProgrammerController::checkControllerPresence);
    connect(this, &ProgrammerController::focusControllerChanged,
            this, &ProgrammerController::refreshPadFamily);
    // Who has the venue focus: FOCUS names it, its light, the runner's arm.
    connect(this, &ProgrammerController::focusControllerChanged,
            m_padRun, &PadRun::focusOwnerChanged);
    connect(this, &ProgrammerController::axisBindingChanged,
            this, &ProgrammerController::refreshControllerKeepAlive);
    m_markPlanner = new MarkPlanner(m_doc, m_markEffect, this);
    connect(m_markPlanner, &MarkPlanner::enabledChanged,
            this, &ProgrammerController::autoMoveInBlackChanged);
    connect(m_markPlanner, &MarkPlanner::dangleFixturesChanged,
            this, &ProgrammerController::dangleFixturesChanged);
    connect(m_markPlanner, &MarkPlanner::plannedChanged,
            this, &ProgrammerController::moveInBlackPresetsChanged);

    connect(this, &ProgrammerController::programmerSelectionChanged,
            this, &ProgrammerController::slotSyncEffectFixtures);
    connect(m_doc, &Doc::modeChanged,
            this, &ProgrammerController::slotDocModeChanged);
    if (m_doc->monitorProperties())
        connect(m_doc->monitorProperties(), &MonitorProperties::rigPropsChanged,
                this, &ProgrammerController::slotRigPropsChanged);

    /* The follow spot's stick is whatever controller the show has patched
       as an input: found when the show is loaded and again whenever a
       controller comes, goes or is patched elsewhere -- not only when the
       Build tab is shown, which was the only time before (a show run from
       the Show Tree or Run never got a stick). */
    m_stickRefreshTimer = new QTimer(this);
    m_stickRefreshTimer->setSingleShot(true);
    m_stickRefreshTimer->setInterval(0);
    connect(m_stickRefreshTimer, &QTimer::timeout, this, &ProgrammerController::refreshStickBinding);
    connect(m_doc, &Doc::loaded, this, &ProgrammerController::scheduleStickRefresh);
    connect(m_doc, &Doc::clearing, this, [this]() {
        m_lastStickName.clear();        // a new show: its own pads
        m_padDevices.clear();
        m_noDeviceId.clear();
        m_seenDown.clear();
        m_roleMaps.clear();
        if (m_boundFromProfile)
        {
            m_panBound = m_tiltBound = m_boundFromProfile = false;
            m_panNorm = m_tiltNorm = 0.5f;
            emit axisBindingChanged();
        }
    });
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        connect(iom, &InputOutputMap::inputSlotChanged, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::inputPatchChanged, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::inputDeviceConnected, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::profileChanged, this, &ProgrammerController::scheduleStickRefresh);
        // Another profile: the controls' roles are learnt again.
        connect(iom, &InputOutputMap::profileChanged, this, [this](quint32 universe) { forgetRoles(universe); });
        connect(iom, &InputOutputMap::inputSlotChanged, this, [this](quint32 universe) { forgetRoles(universe); });
        connect(iom, &InputOutputMap::pluginConfigurationChanged, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::offlinePatchesChanged, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::universeAdded, this, &ProgrammerController::scheduleStickRefresh);
        connect(iom, &InputOutputMap::universeRemoved, this, &ProgrammerController::scheduleStickRefresh);
    }

    // Drive joystick aim at a steady 50 Hz so a HELD stick keeps moving (velocity
    // ∝ deflection) — input events only fire while the value is changing, so
    // integrating in the event handler made it move only while the stick moved.
    m_designJoyTimer = new QTimer(this);
    m_designJoyTimer->setInterval(20);   // 50 Hz, matches the dt used in the math
    connect(m_designJoyTimer, &QTimer::timeout,
            this, &ProgrammerController::applyDesignJoystick);
    m_designJoyTimer->start();
}

/*****************************************************************************
 * Programmer selection
 *****************************************************************************/

QList<quint32> ProgrammerController::programmerSelection() const
{
    // Read from the DMX thread (VCSlider::writeDMXParameter).
    QMutexLocker locker(&m_stateMutex);
    return m_programmerSelection;
}

ProgrammerController::PickPlace ProgrammerController::pickPlace() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_pickPlace;
}

QList<quint32> ProgrammerController::markedSelection() const
{
    const bool designing = m_doc->mode() == Doc::Design;
    QMutexLocker locker(&m_stateMutex);
    const bool marked = designing ? m_pickPlace == PickedOnPlot || m_pickPlace == PickedInRigView
                                  : m_pickPlace != PickedInTree;
    return marked ? m_programmerSelection : QList<quint32>();
}

void ProgrammerController::setProgrammerSelection(const QList<quint32>& fixtureIds, PickPlace place)
{
    QList<quint32> deduped;
    QSet<quint32> seen;
    for (quint32 fid : fixtureIds)
    {
        if (seen.contains(fid))
            continue;
        deduped.append(fid);
        seen.insert(fid);
    }

    {
        QMutexLocker locker(&m_stateMutex);
        if (deduped.isEmpty())
            place = PickedElsewhere;
        // What follows a pick sets the same lights again: still picked there.
        if (deduped == m_programmerSelection && (place == PickedElsewhere || place == m_pickPlace))
            return;
        m_programmerSelection = deduped;
        m_programmerSelectionLookup = seen;
        m_pickPlace = place;
    }
    emit programmerSelectionChanged();
}

void ProgrammerController::addToProgrammerSelection(const QList<quint32>& fixtureIds)
{
    bool changed = false;
    {
        QMutexLocker locker(&m_stateMutex);
        for (quint32 fid : fixtureIds)
        {
            if (m_programmerSelectionLookup.contains(fid))
                continue;
            m_programmerSelection.append(fid);
            m_programmerSelectionLookup.insert(fid);
            m_pickPlace = PickedElsewhere;
            changed = true;
        }
    }
    if (changed)
        emit programmerSelectionChanged();
}

void ProgrammerController::removeFromProgrammerSelection(const QList<quint32>& fixtureIds)
{
    bool changed = false;
    {
        QMutexLocker locker(&m_stateMutex);
        for (quint32 fid : fixtureIds)
        {
            if (!m_programmerSelectionLookup.contains(fid))
                continue;
            m_programmerSelection.removeAll(fid);
            m_programmerSelectionLookup.remove(fid);
            m_pickPlace = PickedElsewhere;
            changed = true;
        }
    }
    if (changed)
        emit programmerSelectionChanged();
}

void ProgrammerController::toggleInProgrammerSelection(const QList<quint32>& fixtureIds)
{
    bool changed = false;
    {
        QMutexLocker locker(&m_stateMutex);
        for (quint32 fid : fixtureIds)
        {
            if (m_programmerSelectionLookup.contains(fid))
            {
                m_programmerSelection.removeAll(fid);
                m_programmerSelectionLookup.remove(fid);
            }
            else
            {
                m_programmerSelection.append(fid);
                m_programmerSelectionLookup.insert(fid);
            }
            m_pickPlace = PickedElsewhere;
            changed = true;
        }
    }
    if (changed)
        emit programmerSelectionChanged();
}

void ProgrammerController::clearProgrammerSelection()
{
    {
        QMutexLocker locker(&m_stateMutex);
        if (m_programmerSelection.isEmpty())
            return;
        m_programmerSelection.clear();
        m_programmerSelectionLookup.clear();
        m_pickPlace = PickedElsewhere;
    }
    emit programmerSelectionChanged();
}

bool ProgrammerController::isInProgrammerSelection(quint32 fixtureId) const
{
    QMutexLocker locker(&m_stateMutex);
    return m_programmerSelectionLookup.contains(fixtureId);
}

bool ProgrammerController::allInProgrammerSelection(const QList<quint32>& fixtureIds) const
{
    if (fixtureIds.isEmpty())
        return false;
    QMutexLocker locker(&m_stateMutex);
    for (quint32 fid : fixtureIds)
    {
        if (!m_programmerSelectionLookup.contains(fid))
            return false;
    }
    return true;
}

QColor ProgrammerController::programmerColor() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_programmerColor;
}

void ProgrammerController::setProgrammerColorComponent(int qlcPrimaryColour, uchar value)
{
    // Written from the DMX thread (VCSlider colour-component sliders).
    QMutexLocker locker(&m_stateMutex);
    if (!m_programmerColor.isValid())
        m_programmerColor = QColor(0, 0, 0, 0);
    switch (qlcPrimaryColour)
    {
    case QLCChannel::Red:   m_programmerColor.setRed(value); break;
    case QLCChannel::Green: m_programmerColor.setGreen(value); break;
    case QLCChannel::Blue:  m_programmerColor.setBlue(value); break;
    // White rides in alpha — VCSlider's wheel-match consumer uses RGB
    // only, but stashing W here lets a future white-aware match use it.
    case QLCChannel::White: m_programmerColor.setAlpha(value); break;
    default: break;
    }
}

/*****************************************************************************
 * Programmer Values
 *****************************************************************************/

void ProgrammerController::setProgrammerValue(quint32 fixtureId, quint32 channel, uchar value)
{
    // Written from the DMX thread (VCSlider::writeDMXParameter).
    bool wasEmpty = false;
    {
        QMutexLocker locker(&m_stateMutex);
        wasEmpty = m_programmerValues.isEmpty();
        m_programmerValues[fixtureId][channel] = value;
    }
    if (wasEmpty)
        emit programmerDirtyChanged(true);
}

void ProgrammerController::clearProgrammerValues()
{
    {
        QMutexLocker locker(&m_stateMutex);
        if (m_programmerValues.isEmpty() && m_editedScenes.isEmpty())
            return;
        // Caller (Save) has persisted everything elsewhere — drop the
        // values map AND the in-memory edited-scenes tracking. Snapshots
        // are no longer needed because the post-save scenes ARE the new
        // baseline.
        m_programmerValues.clear();
        m_editedScenes.clear();
        m_sceneSnapshots.clear();
    }
    emit programmerDirtyChanged(false);
}

bool ProgrammerController::isProgrammerDirty() const
{
    QMutexLocker locker(&m_stateMutex);
    return !m_programmerValues.isEmpty() || !m_editedScenes.isEmpty();
}

quint32 ProgrammerController::saveProgrammerAsScene(const QString &name)
{
    const QHash<quint32, QHash<quint32, uchar>> values = programmerValues();
    if (values.isEmpty())
        return Function::invalidId();

    Scene *scene = new Scene(m_doc);
    scene->setName(name.isEmpty() ? tr("Programmer scene") : name);

    for (auto fixIt = values.constBegin();
         fixIt != values.constEnd(); ++fixIt)
    {
        const quint32 fid = fixIt.key();
        const QHash<quint32, uchar> &channels = fixIt.value();
        for (auto chIt = channels.constBegin();
             chIt != channels.constEnd(); ++chIt)
        {
            scene->setValue(fid, chIt.key(), chIt.value());
        }
    }

    if (!m_doc->addFunction(scene))
    {
        delete scene;
        return Function::invalidId();
    }
    m_doc->setModified();
    return scene->id();
}

void ProgrammerController::slotProgrammerFunctionStarted(quint32 fid)
{
    Function *f = m_doc->function(fid);
    if (f == NULL)
        return;
    // qDebug, not qCritical: this runs on the MasterTimer thread (DirectConnection)
    // while the function-list mutex is held, and a chaser stepping fires it on
    // every step — unconditional stderr writes there cost tick budget.
    qDebug() << "[PC] functionStarted:" << fid << f->name()
             << "type=" << f->type()
             << "mode=" << (m_doc->mode() == Doc::Design ? "Design" : "Operate");
    // Pure container work only: this slot runs on the MasterTimer thread with
    // MasterTimer::m_functionListMutex already held, so it must not call out
    // to anything that could take another engine lock while holding this one.
    const Function::Type type = f->type();
    QMutexLocker locker(&m_stateMutex);
    if (type == Function::SceneType)
    {
        // Re-running an already-tracked scene: bump it to most-recent.
        m_runningScenes.removeAll(fid);
        m_runningScenes.append(fid);
    }
    else if (type == Function::ChaserType)
    {
        m_runningChasers.removeAll(fid);
        m_runningChasers.append(fid);
    }
    else if (type == Function::CollectionType)
    {
        m_runningCollections.removeAll(fid);
        m_runningCollections.append(fid);
    }
}

void ProgrammerController::slotProgrammerFunctionStopped(quint32 fid)
{
    Function *f = m_doc->function(fid);
    qDebug() << "[PC] functionStopped:" << fid
             << (f ? f->name() : "(null)")
             << "mode=" << (m_doc->mode() == Doc::Design ? "Design" : "Operate");

    // As in slotProgrammerFunctionStarted: DMX thread, container work only.
    QMutexLocker locker(&m_stateMutex);
    m_runningScenes.removeAll(fid);
    m_runningChasers.removeAll(fid);
    m_runningCollections.removeAll(fid);
}

namespace {

/** Collect the Scenes that are *actively contributing to the stage*
    under a running function, appending newest-relevant first.
      - Scene:      itself.
      - Chaser:     only its current running step's scene (that's what's
                    visible and what the user is editing). Recurses so a
                    chaser-of-chasers still resolves to a leaf scene.
      - Collection: all member functions run at once, so recurse into
                    every member.
    Only top-level running functions are tracked in Doc's running lists;
    member scenes/chasers inside a chaser or collection are started
    directly (bypassing the MasterTimer), so they never appear there.
    Recursing from the tracked top-level function is how we reach them. */
void collectActiveScenes(Doc *doc, Function *f, QList<Scene*>& out)
{
    if (f == NULL)
        return;
    if (Scene *s = qobject_cast<Scene*>(f))
    {
        if (!out.contains(s))
            out.append(s);
    }
    else if (Chaser *c = qobject_cast<Chaser*>(f))
    {
        ChaserRunnerStep step = c->currentRunningStep();
        collectActiveScenes(doc, step.m_function, out);
    }
    else if (Collection *coll = qobject_cast<Collection*>(f))
    {
        const QList<quint32> members = coll->functions();
        for (quint32 mid : members)
            collectActiveScenes(doc, doc->function(mid), out);
    }
}

} // namespace

quint32 ProgrammerController::routeProgrammerEdit(quint32 fid, quint32 ch, uchar value)
{
    // Build the set of running scenes that could own this channel,
    // newest → oldest. A scene counts whether it's running on its own,
    // as the active step of a running chaser, or as a member of a
    // running collection (including a collection that runs a chaser,
    // which is the common "play a look" structure).
    // Copy the running lists under the lock (they are mutated from the same
    // DMX thread by the functionStarted/Stopped slots, and read here), then
    // walk them unlocked — collectActiveScenes() calls into Doc.
    QList<quint32> scenes, chasers, collections;
    {
        QMutexLocker locker(&m_stateMutex);
        scenes = m_runningScenes;
        chasers = m_runningChasers;
        collections = m_runningCollections;
    }

    QList<Scene*> candidates;
    for (int i = scenes.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(scenes.at(i)), candidates);
    for (int i = chasers.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(chasers.at(i)), candidates);
    for (int i = collections.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(collections.at(i)), candidates);

    // Palette-aware routing first: editing a whole group scene live
    // updates the palette (so the group follows) instead of writing a
    // per-channel override. Falls through only for pad sub-selections
    // or partial group selections.
    const quint32 paletteRouted = tryRoutePaletteEdit(fid, ch, value, candidates);
    if (paletteRouted != Function::invalidId())
        return paletteRouted;

    // LTP: route to the first (newest) running Scene that already has
    // this (fid, ch) set.
    const auto &const_candidates = candidates;
    for (Scene *scene : const_candidates)
    {
        SceneValue probe(fid, ch);
        if (!scene->checkValue(probe))
            continue;

        const quint32 sid = scene->id();
        // First time this scene becomes edited this round: snapshot it so
        // Revert can restore it.
        beginSceneEdit(scene);
        // checkHTP=false → the running fader REPLACES the channel
        // value with ours rather than HTP-stacking. Without this,
        // intensity-grouped channels (R/G/B/W/Dimmer) ignore lowered
        // values — the existing higher target wins HTP, the user
        // sees their slider tweak briefly then revert on the next tick.
        scene->setValue(SceneValue(fid, ch, value),
                        /*blind=*/false, /*checkHTP=*/false);
        return sid;
    }
    return Function::invalidId();
}

bool ProgrammerController::selectionCoversGroups(const QList<quint32> &groups) const
{
    if (groups.isEmpty())
        return false;
    const QList<quint32> selection = programmerSelection();   // locked copy
    QSet<quint32> sel(selection.begin(), selection.end());
    QSet<quint32> grp;
    for (quint32 gid : groups)
    {
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g == NULL)
            continue;
        const QList<quint32> fl = g->fixtureList();
        grp.unite(QSet<quint32>(fl.begin(), fl.end()));
    }
    return !grp.isEmpty() && sel == grp;
}

ProgrammerController::PaletteEditOutcome
ProgrammerController::updatePaletteForEdit(QLCPalette *pal, uchar value)
{
    switch (pal->type())
    {
    case QLCPalette::Color:
    {
        // Use the composite programmer color (RGB). White/amber/uv live
        // edits aren't represented by an RGB-only Color palette and
        // simply don't match its expansion (so they never reach here).
        const QColor c(m_programmerColor.red(),
                       m_programmerColor.green(),
                       m_programmerColor.blue());
        const QString nv = c.name(); // "#rrggbb"
        if (pal->value().toString() == nv)
            return PaletteUnchanged;
        pal->setValue(nv);
        return PaletteChanged;
    }
    case QLCPalette::Dimmer:
    case QLCPalette::Gobo:
    case QLCPalette::Shutter:
        if (pal->intValue1() == int(value))
            return PaletteUnchanged;
        pal->setValue(int(value));
        return PaletteChanged;
    default:
        // Pan/Tilt and anything else: a single channel edit can't be
        // cleanly back-derived to the palette value.
        return PaletteCantDerive;
    }
}

quint32 ProgrammerController::tryRoutePaletteEdit(quint32 fid, quint32 ch,
                                                 uchar value,
                                                 const QList<Scene*> &candidates)
{
    // Only when editing the whole group — a pad sub-selection means the
    // user wants to deviate individual fixtures, so keep per-channel.
    if (!m_programmerSubSelection.isEmpty())
        return Function::invalidId();

    for (Scene *scene : candidates)
    {
        const QList<quint32> pids = scene->palettes();
        if (pids.isEmpty())
            continue;
        const QList<quint32> groups = scene->fixtureGroups();
        if (!selectionCoversGroups(groups))
            continue;

        for (quint32 pid : pids)
        {
            QLCPalette *pal = m_doc->palette(pid);
            if (pal == NULL)
                continue;

            // Does this palette currently drive (fid, ch)? Pass the owning
            // scene: this runs on the DMX thread, where the Doc-wide function
            // scan in the Aim branch would be a race. Honour the colour-set offset
            // so a stacked colour look is matched against the set it actually drives.
            bool drives = false;
            const int cOff = QLCPalette::colorSetOffset(m_doc, pids, pid);
            const QList<SceneValue> exp =
                pal->valuesFromFixtureGroups(m_doc, groups, scene, cOff);
            for (const SceneValue &sv : exp)
            {
                if (sv.fxi == fid && sv.channel == ch)
                {
                    drives = true;
                    break;
                }
            }
            if (!drives)
                continue;

            // Snapshot BEFORE touching the palette: updatePaletteForEdit
            // mutates the shared QLCPalette in place, so a snapshot taken
            // afterwards would capture the already-edited value and Revert
            // would be a no-op.
            bool wasEdited = false;
            {
                QMutexLocker locker(&m_stateMutex);
                wasEdited = m_editedScenes.contains(scene->id());
            }
            beginSceneEdit(scene);

            PaletteEditOutcome outcome = updatePaletteForEdit(pal, value);
            if (outcome == PaletteCantDerive)
            {
                // updatePaletteForEdit can't back-derive this palette type
                // from a raw DMX value alone (e.g. PanTilt). Try the
                // channel-group-aware path so we update the palette rather
                // than writing a raw baked value into the scene alongside it.
                Fixture *fxi = m_doc->fixture(fid);
                const QLCChannel *qch = fxi ? fxi->channel(ch) : nullptr;
                if (qch)
                    outcome = updatePaletteForChannelType(pal, qch->group(), 0, value, fxi);
                if (outcome == PaletteCantDerive)
                {
                    // Nothing was mutated after all — undo the speculative
                    // snapshot so we don't leave the scene falsely dirty.
                    if (!wasEdited)
                    {
                        bool nowClean = false;
                        {
                            QMutexLocker locker(&m_stateMutex);
                            m_sceneSnapshots.remove(scene->id());
                            m_editedScenes.remove(scene->id());
                            nowClean = m_programmerValues.isEmpty() &&
                                       m_editedScenes.isEmpty();
                        }
                        if (nowClean)
                            emit programmerDirtyChanged(false);
                    }
                    return Function::invalidId(); // genuinely can't route
                }
            }

            const quint32 sid = scene->id();
            if (outcome == PaletteChanged)
            {
                // Re-expand the palette into the LIVE faders on the next write
                // tick — the whole group follows the edit with no scene/engine
                // change. In-place, not resetRuntime(): this is the DMX thread
                // and it runs on every tick of a slider drag.
                scene->requestPaletteRefresh();
                m_doc->setModified();
            }
            return sid; // took the edit (changed or already-matching)
        }
    }
    return Function::invalidId();
}

int ProgrammerController::rerouteProgrammerValues()
{
    int routed = 0;
    // Snapshot first — routeProgrammerEdit() mutates m_programmerValues
    // indirectly only via our removals below, but iterate a copy to be
    // safe against any reentrancy (and against the DMX thread inserting).
    const QHash<quint32, QHash<quint32, uchar>> snapshot = programmerValues();
    for (auto fixIt = snapshot.constBegin(); fixIt != snapshot.constEnd(); ++fixIt)
    {
        const quint32 fid = fixIt.key();
        const QHash<quint32, uchar>& chans = fixIt.value();
        for (auto chIt = chans.constBegin(); chIt != chans.constEnd(); ++chIt)
        {
            const quint32 ch = chIt.key();
            const uchar val = chIt.value();
            if (routeProgrammerEdit(fid, ch, val) != Function::invalidId())
            {
                // Now owned by a running scene → drop from the raw map
                // so Save doesn't also bundle it into a new scene.
                QMutexLocker locker(&m_stateMutex);
                m_programmerValues[fid].remove(ch);
                if (m_programmerValues[fid].isEmpty())
                    m_programmerValues.remove(fid);
                ++routed;
            }
        }
    }
    return routed;
}

QSet<quint32> ProgrammerController::editedSceneIds() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_editedScenes;
}

bool ProgrammerController::hasProgrammerValues() const
{
    QMutexLocker locker(&m_stateMutex);
    return !m_programmerValues.isEmpty();
}

QHash<quint32, QHash<quint32, uchar>> ProgrammerController::programmerValues() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_programmerValues;
}

namespace {

/** Classify a fixture's channel into the smart-save category that
    determines which folder the resulting scene lands in. */
Doc::SaveCategory categorizeChannel(const QLCChannel *qch)
{
    if (qch == NULL)
        return Doc::SaveCatUnknown;
    switch (qch->group())
    {
    case QLCChannel::Pan:
    case QLCChannel::Tilt:
        return Doc::SaveCatPosition;
    case QLCChannel::Colour:
        return Doc::SaveCatColor;
    case QLCChannel::Intensity:
        return (qch->colour() == QLCChannel::NoColour)
                ? Doc::SaveCatIntensity
                : Doc::SaveCatColor;
    case QLCChannel::Gobo:
    case QLCChannel::Speed:
    case QLCChannel::Shutter:
    case QLCChannel::Prism:
    case QLCChannel::Beam:
    case QLCChannel::Effect:
    case QLCChannel::Maintenance:
        return Doc::SaveCatSpecial;
    default:
        return Doc::SaveCatUnknown;
    }
}

QString categoryFolderName(Doc::SaveCategory cat)
{
    switch (cat)
    {
    case Doc::SaveCatPosition:  return QStringLiteral("Positions");
    case Doc::SaveCatColor:     return QStringLiteral("Colors");
    case Doc::SaveCatSpecial:   return QStringLiteral("Specials");
    case Doc::SaveCatIntensity: return QStringLiteral("Intensity");
    default:                    return QStringLiteral("Programmer");
    }
}

/** Best-effort named-color guess from RGBW values. The Save dialog
    shows this as the default scene name; the user can rename. */
QString guessColorName(int r, int g, int b, int w)
{
    // Treat any value >= 32 as "on enough to count" for category checks.
    const bool anyRGB = (r >= 32 || g >= 32 || b >= 32);
    if (!anyRGB && w >= 32)
        return QStringLiteral("White");
    if (!anyRGB && w == 0)
        return QStringLiteral("Black");

    struct NamedColor { const char *name; int r, g, b; };
    static const NamedColor palette[] = {
        {"Red",        255,   0,   0},
        {"Orange",     255, 128,   0},
        {"Yellow",     255, 255,   0},
        {"Lime",       128, 255,   0},
        {"Green",        0, 255,   0},
        {"Teal",         0, 255, 128},
        {"Cyan",         0, 255, 255},
        {"Sky",          0, 128, 255},
        {"Blue",         0,   0, 255},
        {"Indigo",     128,   0, 255},
        {"Magenta",    255,   0, 255},
        {"Pink",       255,   0, 128},
        {"White",      255, 255, 255},
        {"Pale",       180, 180, 180},
        {"Amber",      255, 160,  40},
    };
    int best = 0;
    int bestDist = INT_MAX;
    for (size_t i = 0; i < sizeof(palette) / sizeof(palette[0]); ++i)
    {
        const int dr = palette[i].r - r;
        const int dg = palette[i].g - g;
        const int db = palette[i].b - b;
        const int d = dr * dr + dg * dg + db * db;
        if (d < bestDist)
        {
            bestDist = d;
            best = int(i);
        }
    }
    QString base = QString::fromLatin1(palette[best].name);
    if (w >= 96 && base != QStringLiteral("White"))
        base += QStringLiteral(" + W");
    return base;
}

/** Read a fixture's color-wheel capability name at the given DMX
    value, if the fixture has one. Returns empty if not applicable. */
QString readColorWheelName(Fixture *fxi, const QHash<quint32, uchar> &values)
{
    if (fxi == NULL || fxi->fixtureMode() == NULL)
        return QString();
    quint32 wheelCh = fxi->fixtureMode()->channelNumber(
        QLCChannel::Colour, QLCChannel::MSB);
    if (wheelCh == QLCChannel::invalid())
        return QString();
    if (!values.contains(wheelCh))
        return QString();
    const QLCChannel *qch = fxi->channel(wheelCh);
    if (qch == NULL)
        return QString();
    const uchar v = values.value(wheelCh);
    for (QLCCapability *cap : qch->capabilities())
    {
        if (cap == NULL)
            continue;
        if (v >= cap->min() && v <= cap->max())
            return cap->name();
    }
    return QString();
}

} // anonymous namespace

QList<Doc::SaveBucket> ProgrammerController::proposedSaveBuckets() const
{
    QList<Doc::SaveBucket> out;
    if (m_programmerValues.isEmpty())
        return out;

    // Phase A: bin every programmer value by category, tracking the
    // (fid → ch → val) values and the fixture set per category.
    QHash<Doc::SaveCategory, QHash<quint32, QHash<quint32, uchar>>> byCat;
    for (auto fxIt = m_programmerValues.constBegin();
         fxIt != m_programmerValues.constEnd(); ++fxIt)
    {
        const quint32 fid = fxIt.key();
        Fixture *fxi = m_doc->fixture(fid);
        if (fxi == NULL)
            continue;
        for (auto chIt = fxIt.value().constBegin();
             chIt != fxIt.value().constEnd(); ++chIt)
        {
            const Doc::SaveCategory cat = categorizeChannel(fxi->channel(chIt.key()));
            byCat[cat][fid][chIt.key()] = chIt.value();
        }
    }

    // Phase B: per category, pick the *most inclusive* grouping — the
    // single largest fixture group that contains every edited fixture
    // in that category. If one exists, the whole category collapses to
    // one bucket. Otherwise fall back to one bucket per smallest group
    // containing each fixture (the same split the UI can request later).
    QHash<QPair<quint32, Doc::SaveCategory>, Doc::SaveBucket> map;
    for (auto catIt = byCat.constBegin(); catIt != byCat.constEnd(); ++catIt)
    {
        const Doc::SaveCategory cat = catIt.key();
        const QHash<quint32, QHash<quint32, uchar>> &vals = catIt.value();
        const QList<quint32> catFix = vals.keys();

        // Largest group covering ALL of catFix.
        quint32 incId = Function::invalidId();
        QString incName;
        int incSize = -1;
        for (FixtureGroup *g : m_doc->fixtureGroups())
        {
            if (g == NULL)
                continue;
            const QList<quint32> flist = g->fixtureList();
            bool coversAll = true;
            for (quint32 fid : catFix)
            {
                if (!flist.contains(fid)) { coversAll = false; break; }
            }
            if (coversAll && flist.size() > incSize)
            {
                incSize = flist.size();
                incId = g->id();
                incName = g->name();
            }
        }

        if (incId != Function::invalidId())
        {
            Doc::SaveBucket &b = map[qMakePair(incId, cat)];
            b.category = cat;
            b.fixtureGroupId = incId;
            b.groupName = incName;
            for (auto fxIt = vals.constBegin(); fxIt != vals.constEnd(); ++fxIt)
                for (auto chIt = fxIt.value().constBegin();
                     chIt != fxIt.value().constEnd(); ++chIt)
                    b.values[fxIt.key()][chIt.key()] = chIt.value();
        }
        else
        {
            // No single covering group → per-fixture smallest group.
            for (auto fxIt = vals.constBegin(); fxIt != vals.constEnd(); ++fxIt)
            {
                const quint32 fid = fxIt.key();
                quint32 fgId = Function::invalidId();
                QString fgName;
                int bestSize = INT_MAX;
                for (FixtureGroup *g : m_doc->fixtureGroups())
                {
                    if (g == NULL)
                        continue;
                    const QList<quint32> flist = g->fixtureList();
                    if (!flist.contains(fid))
                        continue;
                    if (flist.size() < bestSize)
                    {
                        bestSize = flist.size();
                        fgId = g->id();
                        fgName = g->name();
                    }
                }
                if (fgName.isEmpty())
                    fgName = QStringLiteral("Custom");
                Doc::SaveBucket &b = map[qMakePair(fgId, cat)];
                b.category = cat;
                b.fixtureGroupId = fgId;
                b.groupName = fgName;
                for (auto chIt = fxIt.value().constBegin();
                     chIt != fxIt.value().constEnd(); ++chIt)
                    b.values[fid][chIt.key()] = chIt.value();
            }
        }
    }

    for (auto it = map.begin(); it != map.end(); ++it)
        out.append(it.value());
    finalizeSaveBuckets(out);

    // Stable order: Position, Color, Special, Intensity by group name.
    std::sort(out.begin(), out.end(),
              [](const Doc::SaveBucket &a, const Doc::SaveBucket &c) {
                  if (a.category != c.category)
                      return a.category < c.category;
                  return a.groupName < c.groupName;
              });
    return out;
}

QList<Doc::SaveBucket> ProgrammerController::splitBucketByGroup(const Doc::SaveBucket &bucket) const
{
    // Re-bin the bucket's fixtures by their smallest containing group,
    // producing one sub-bucket per group (category preserved).
    QHash<quint32, Doc::SaveBucket> map; // groupId → bucket
    for (auto fxIt = bucket.values.constBegin();
         fxIt != bucket.values.constEnd(); ++fxIt)
    {
        const quint32 fid = fxIt.key();
        quint32 fgId = Function::invalidId();
        QString fgName;
        int bestSize = INT_MAX;
        for (FixtureGroup *g : m_doc->fixtureGroups())
        {
            if (g == NULL)
                continue;
            const QList<quint32> flist = g->fixtureList();
            if (!flist.contains(fid))
                continue;
            if (flist.size() < bestSize)
            {
                bestSize = flist.size();
                fgId = g->id();
                fgName = g->name();
            }
        }
        if (fgName.isEmpty())
            fgName = QStringLiteral("Custom");
        Doc::SaveBucket &b = map[fgId];
        b.category = bucket.category;
        b.fixtureGroupId = fgId;
        b.groupName = fgName;
        for (auto chIt = fxIt.value().constBegin();
             chIt != fxIt.value().constEnd(); ++chIt)
            b.values[fid][chIt.key()] = chIt.value();
    }

    QList<Doc::SaveBucket> out = map.values();
    finalizeSaveBuckets(out);
    std::sort(out.begin(), out.end(),
              [](const Doc::SaveBucket &a, const Doc::SaveBucket &c) {
                  return a.groupName < c.groupName;
              });
    return out;
}

void ProgrammerController::finalizeSaveBuckets(QList<Doc::SaveBucket> &buckets) const
{
    // Generate default name + path per bucket.
    for (auto it = buckets.begin(); it != buckets.end(); ++it)
    {
        Doc::SaveBucket &b = *it;
        b.defaultPath = QStringLiteral("%1/%2")
                            .arg(categoryFolderName(b.category))
                            .arg(b.groupName);

        switch (b.category)
        {
        case Doc::SaveCatColor:
        {
            // Aggregate RGBW across the bucket's fixtures (avg).
            int rsum = 0, gsum = 0, bsum = 0, wsum = 0;
            int rN = 0, gN = 0, bN = 0, wN = 0;
            QString wheelName;
            for (auto fxIt2 = b.values.constBegin();
                 fxIt2 != b.values.constEnd(); ++fxIt2)
            {
                Fixture *fxi = m_doc->fixture(fxIt2.key());
                if (fxi == NULL)
                    continue;
                if (wheelName.isEmpty())
                    wheelName = readColorWheelName(fxi, fxIt2.value());
                for (auto chIt = fxIt2.value().constBegin();
                     chIt != fxIt2.value().constEnd(); ++chIt)
                {
                    const QLCChannel *qch = fxi->channel(chIt.key());
                    if (qch == NULL)
                        continue;
                    if (qch->group() != QLCChannel::Intensity)
                        continue;
                    switch (qch->colour())
                    {
                    case QLCChannel::Red:   rsum += chIt.value(); ++rN; break;
                    case QLCChannel::Green: gsum += chIt.value(); ++gN; break;
                    case QLCChannel::Blue:  bsum += chIt.value(); ++bN; break;
                    case QLCChannel::White: wsum += chIt.value(); ++wN; break;
                    default: break;
                    }
                }
            }
            int r = rN ? rsum / rN : 0;
            int g = gN ? gsum / gN : 0;
            int blu = bN ? bsum / bN : 0;
            int w = wN ? wsum / wN : 0;
            QString colorName = guessColorName(r, g, blu, w);
            if (rN == 0 && gN == 0 && bN == 0 && !wheelName.isEmpty())
                colorName = wheelName;
            b.defaultName = colorName;
        }
        break;

        case Doc::SaveCatPosition:
            b.defaultName = QStringLiteral("Pos");
            break;

        case Doc::SaveCatIntensity:
        {
            // Average dimmer to derive an "Int 75%" style label.
            int sum = 0, n = 0;
            for (auto fxIt2 = b.values.constBegin();
                 fxIt2 != b.values.constEnd(); ++fxIt2)
            {
                for (auto chIt = fxIt2.value().constBegin();
                     chIt != fxIt2.value().constEnd(); ++chIt)
                {
                    sum += chIt.value();
                    ++n;
                }
            }
            const int pct = n ? int((sum / n) * 100.0 / 255.0 + 0.5) : 0;
            b.defaultName = QStringLiteral("Int %1%").arg(pct);
        }
        break;

        case Doc::SaveCatSpecial:
            b.defaultName = QStringLiteral("Special");
            break;

        default:
            b.defaultName = QStringLiteral("Programmer");
            break;
        }

        // Append a number if a function with that name already exists.
        QString candidate = b.defaultName;
        int suffix = 2;
        while (true)
        {
            bool collision = false;
            for (Function *fn : m_doc->functions())
            {
                if (fn != NULL && fn->name() == candidate
                    && fn->path() == b.defaultPath)
                {
                    collision = true;
                    break;
                }
            }
            if (!collision)
                break;
            candidate = QStringLiteral("%1 %2").arg(b.defaultName).arg(suffix++);
        }
        b.defaultName = candidate;
    }
}

/* The list a chaser is played under: itself, or -- started by another
   function (a list's step, a collection's member) -- the one that started
   that, up to a function something else started. */
static Function *rootFunctionOf(Doc *doc, Function *f, int depth = 0)
{
    if (f == nullptr || depth > 16)
        return f;
    const QList<FunctionParent> sources = f->sources();
    bool child = sources.isEmpty() == false;
    quint32 parent = Function::invalidId();
    for (const FunctionParent &p : sources)
    {
        if (p.type() != FunctionParent::Function || p.id() == f->id())
        {
            child = false;
            break;
        }
        parent = p.id();
    }
    if (!child)
        return f;
    return rootFunctionOf(doc, doc->function(parent), depth + 1);
}

/* Played as the show (Show only): something that is the show started it
   -- not only previews, editors' Tests or the Workbench. */
static bool playedByTheShow(const Function *f)
{
    if (f == nullptr)
        return false;
    for (const FunctionParent &p : f->sources())
        if (!p.isNotTheShow() && p.type() != FunctionParent::Function)
            return true;
    return false;
}

void ProgrammerController::stepCurrentChaser(int direction)
{
    if (direction == 0)
        return;
    QList<quint32> running;
    {
        QMutexLocker locker(&m_stateMutex);
        running = m_runningChasers;
    }
    if (running.isEmpty())
        return;
    ShowControl *sc = m_doc->showControl();
    const bool operate = m_doc->mode() == Doc::Operate;
    Chaser *chaser = nullptr;
    Function *claimRoot = nullptr;
    if (!operate)
    {
        chaser = qobject_cast<Chaser*>(m_doc->function(running.last()));
    }
    else
    {
        /* Operate: the step button steps the show -- the most recent list
           played as the show, never a preview, an editor's Test or the
           Workbench; a list nested in another is stepped as that one. */
        for (int i = int(running.size()) - 1; i >= 0 && chaser == nullptr; --i)
        {
            Chaser *own = qobject_cast<Chaser*>(m_doc->function(running.at(i)));
            Function *root = rootFunctionOf(m_doc, own);
            if (root == nullptr || !root->isRunning() || !playedByTheShow(root))
                continue;
            if (Chaser *c = qobject_cast<Chaser*>(root))
            {
                chaser = c;             // a list, or a list inside a list: the root
            }
            else if (own != nullptr && own->isRunning())
            {
                /* A chaser inside a Show's timeline (or a collection): it is
                   stepped itself and follows its root's gate; the root is
                   claimed (the GO is the show's). */
                chaser = own;
                claimRoot = root;
            }
        }
        if (chaser == nullptr)
        {
            if (sc != NULL)
                sc->say(tr("Step: no cue list is playing as the show"), false);
            return;
        }
    }
    if (chaser == NULL)
        return;
    const quint32 cid = chaser->id();
    // A Show Tree cue list is run like any other GO / Back (the preview
    // hold, the guards); any other chaser steps directly, as in QLC+ 4.
    if (sc != NULL && sc->isTreeGoList(cid))
    {
        ShowControl::Request r;
        r.command = direction > 0 ? ShowControl::Go : ShowControl::Back;
        r.chaser = cid;
        sc->run(r, ShowControl::RouteVcCueList);
        return;
    }
    // The double-GO guard holds this step as it would a GO through run().
    if (sc != NULL && !sc->admitDirect(cid, direction > 0 ? ShowControl::Go : ShowControl::Back,
                                       ShowControl::RouteVcCueList))
        return;
    ChaserAction action;
    action.m_action = (direction > 0) ? ChaserNextStep : ChaserPreviousStep;
    // Every field: ChaserAction has no defaults, and a step played at
    // whatever intensity was on the stack came out dark (found by the
    // Show only review's test, in Release).
    action.m_stepIndex = 0;
    action.m_masterIntensity = chaser->getAttributeValue(Function::Intensity);
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    chaser->setAction(action);
    // In Operate the VC's step button is a GO: the list is the show.
    if (operate && claimRoot != nullptr)
        claimRoot->start(m_doc->masterTimer(), FunctionParent::master());   // renewed, nothing restarts
    else if (operate && sc != NULL)
        sc->claim(chaser);
}

quint32 ProgrammerController::findMatchingScene(
    const QHash<quint32, QHash<quint32, uchar>> &values,
    quint32 excludeSceneId) const
{
    if (values.isEmpty())
        return Function::invalidId();

    // Flatten our values into a sorted list for quick exact-compare.
    auto flatten = [](const QHash<quint32, QHash<quint32, uchar>> &v) {
        QList<QPair<QPair<quint32, quint32>, uchar>> out;
        for (auto fxIt = v.constBegin(); fxIt != v.constEnd(); ++fxIt)
            for (auto chIt = fxIt.value().constBegin();
                 chIt != fxIt.value().constEnd(); ++chIt)
                out.append({{fxIt.key(), chIt.key()}, chIt.value()});
        std::sort(out.begin(), out.end());
        return out;
    };
    const auto target = flatten(values);

    for (Function *fn : m_doc->functions())
    {
        if (fn == NULL || fn->type() != Function::SceneType)
            continue;
        if (fn->id() == excludeSceneId)
            continue;
        Scene *scene = qobject_cast<Scene*>(fn);
        if (scene == NULL)
            continue;

        QHash<quint32, QHash<quint32, uchar>> sceneVals;
        for (const SceneValue &sv : scene->values())
            sceneVals[sv.fxi][sv.channel] = sv.value;

        if (flatten(sceneVals) == target)
            return scene->id();
    }
    return Function::invalidId();
}

QList<quint32> ProgrammerController::collectionsContaining(quint32 sceneId) const
{
    QList<quint32> out;
    for (Function *fn : m_doc->functions())
    {
        if (fn == NULL || fn->type() != Function::CollectionType)
            continue;
        Collection *coll = qobject_cast<Collection*>(fn);
        if (coll == NULL)
            continue;
        if (coll->functions().contains(sceneId))
            out.append(coll->id());
    }
    return out;
}

bool ProgrammerController::replaceSceneInCollection(quint32 collectionId,
                                                    quint32 oldSceneId,
                                                    quint32 newSceneId)
{
    Collection *coll = qobject_cast<Collection*>(m_doc->function(collectionId));
    if (coll == NULL)
        return false;
    const QList<quint32> children = coll->functions();
    const int idx = children.indexOf(oldSceneId);
    if (idx < 0)
        return false;
    coll->removeFunction(oldSceneId);
    coll->addFunction(newSceneId, idx);
    m_doc->setModified();
    return true;
}

void ProgrammerController::revertSceneFromSnapshot(quint32 sceneId)
{
    SceneSnapshot snap;
    {
        QMutexLocker locker(&m_stateMutex);
        if (!m_sceneSnapshots.contains(sceneId))
            return;
        snap = m_sceneSnapshots.value(sceneId);
    }

    Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneId));
    if (scene == NULL)
        return;
    restoreSceneFromSnapshot(scene, snap);   // calls out — not under the lock

    bool nowClean = false;
    {
        QMutexLocker locker(&m_stateMutex);
        m_sceneSnapshots.remove(sceneId);
        m_editedScenes.remove(sceneId);
        nowClean = m_programmerValues.isEmpty() && m_editedScenes.isEmpty();
    }
    if (nowClean)
        emit programmerDirtyChanged(false);
}

quint32 ProgrammerController::singleRunningCollection() const
{
    QMutexLocker locker(&m_stateMutex);
    if (m_runningCollections.size() == 1)
        return m_runningCollections.first();
    return Function::invalidId();
}

void ProgrammerController::flashFixture(quint32 fixtureId, int durationMs)
{
    if (m_programmerFlasher != nullptr)
        m_programmerFlasher->flashFixture(fixtureId, durationMs);
}

/*****************************************************************************
 * Highlight mode
 *****************************************************************************/

bool ProgrammerController::isHighlightActive() const
{
    return m_highlightActive;
}

void ProgrammerController::setHighlightActive(bool active, uint fadeMs)
{
    if (m_highlightActive == active)
        return;
    m_highlightActive = active;
    // HighlightEffect requests/dismisses universe faders (their own locks),
    // so take the locked copy of the selection FIRST and call out with no
    // lock held.
    const QList<quint32> selection = programmerSelection();
    if (m_highlightEffect && !active && fadeMs > 0)
        m_highlightEffect->fadeOut(fadeMs);
    else if (m_highlightEffect)
        m_highlightEffect->setFixtures(active ? selection : QList<quint32>());
    emit highlightActiveChanged(active);
}

/*****************************************************************************
 * Park
 *****************************************************************************/

void ProgrammerController::parkFixtures(const QList<quint32> &fixtureIds)
{
    if (fixtureIds.isEmpty() || m_parkEffect == nullptr)
        return;

    // Capture each fixture's current pre-Grand-Master output so a parked
    // fixture freezes exactly where it sits. claimUniverses() shares the
    // MasterTimer write mutex; release read-only (changed=false).
    QList<Universe*> universes = m_doc->inputOutputMap()->claimUniverses();

    bool changed = false;
    for (quint32 fid : fixtureIds)
    {
        Fixture *fxi = m_doc->fixture(fid);
        if (fxi == NULL || fxi->fixtureMode() == NULL || !fxi->isPatched())
            continue;

        const int uni = (int)fxi->universe();
        const bool hazard = FixtureRest::isHazard(fxi);
        QHash<quint32, uchar> values;
        const quint32 nCh = fxi->channels();
        for (quint32 c = 0; c < nCh; c++)
        {
            const int absAddr = (int)fxi->address() + (int)c;
            if (absAddr >= UNIVERSE_SIZE)
                break;
            uchar v = 0;
            /* A hazard (fog, flame, a 3R+ laser) parks at off, whatever it
               is doing: parked means safe (board Q351). */
            if (hazard)
                v = OutputRuleKeeper::safeValue(fxi, c);
            else if (uni >= 0 && uni < universes.size() && universes[uni] != NULL)
                v = universes[uni]->preGMValue(absAddr);
            values.insert(c, v);
        }

        if (!values.isEmpty())
        {
            m_parkEffect->parkFixture(fid, values);
            changed = true;
        }
    }

    m_doc->inputOutputMap()->releaseUniverses(false);

    if (changed)
    {
        m_doc->setModified();
        emit parkChanged();
    }
}

void ProgrammerController::unparkFixtures(const QList<quint32> &fixtureIds)
{
    if (m_parkEffect == nullptr)
        return;

    bool changed = false;
    for (quint32 fid : fixtureIds)
    {
        if (m_parkEffect->isParked(fid))
        {
            m_parkEffect->unparkFixture(fid);
            changed = true;
        }
    }

    if (changed)
    {
        m_doc->setModified();
        emit parkChanged();
    }
}

QHash<quint32, uchar> ProgrammerController::parkedValues(quint32 fixtureId) const
{
    return m_parkEffect != nullptr ? m_parkEffect->values(fixtureId) : QHash<quint32, uchar>();
}

void ProgrammerController::parkFixtureAt(quint32 fixtureId, const QHash<quint32, uchar> &values)
{
    if (m_parkEffect == nullptr || values.isEmpty() || m_doc->fixture(fixtureId) == nullptr)
        return;
    m_parkEffect->parkFixture(fixtureId, values);
    m_doc->setModified();
    emit parkChanged();
}

void ProgrammerController::unparkAllFixtures()
{
    if (m_parkEffect == nullptr || m_parkEffect->isEmpty())
        return;
    m_parkEffect->unparkAll();
    m_doc->setModified();
    emit parkChanged();
}

bool ProgrammerController::isFixtureParked(quint32 fixtureId) const
{
    return m_parkEffect != nullptr && m_parkEffect->isParked(fixtureId);
}

QList<quint32> ProgrammerController::parkedFixtures() const
{
    return m_parkEffect != nullptr ? m_parkEffect->parkedFixtures() : QList<quint32>();
}

bool ProgrammerController::hasParkedFixtures() const
{
    return m_parkEffect != nullptr && !m_parkEffect->isEmpty();
}

void ProgrammerController::setOperatorFeedback(ControllerScheme::Feedback feedback)
{
    const bool lights = feedback != ControllerScheme::VoiceFeedback;
    m_focusSession->setLightsFeedback(lights);
    m_focusSession->setRigFeedback(lights);     // the save blink; the lamp stays
    m_refineSession->setLightsFeedback(lights);
    if (feedback == m_feedback)
        return;
    m_feedback = feedback;
    emit operatorFeedbackChanged(feedback);
}

void ProgrammerController::setVoiceDetail(ControllerScheme::VoiceDetail detail)
{
    m_focusSession->setVoiceDetail(detail);
    m_refineSession->setVoiceDetail(detail);
    if (detail == m_voiceDetail)
        return;
    m_voiceDetail = detail;
    emit voiceDetailChanged(detail);
}

void ProgrammerController::refreshPadLight()
{
    // The lamp's colours: blue all saved, yellow this light, orange another.
    QColor c;
    // After the Run role's emergency stop: red, over a tool's lamp too.
    if (m_padRun != nullptr && m_padRun->state() == PadRun::Stopped)
        c = PadRun::stoppedColour();
    // FOCUS (PadRun rule 6): the one state's colour, over the focus lamp.
    else if (m_padRun != nullptr && m_padRun->state() == PadRun::Focus)
        c = PadRun::focusColour();
    else if (m_focusSession->isActive())
    {
        switch (m_focusSession->saveStatus())
        {
            case FocusSession::AllSaved:      c = ControllerScheme::savedColour(); break;
            case FocusSession::ThisUnsaved:   c = ControllerScheme::thisUnsavedColour(); break;
            case FocusSession::OthersUnsaved:
            case FocusSession::BothUnsaved:   c = ControllerScheme::othersUnsavedColour(); break;
        }
    }
    else if (m_refineSession->isActive())
        c = !m_refineSession->hasPending() ? ControllerScheme::savedColour()
            : m_refineSession->hasPendingHere() ? ControllerScheme::thisUnsavedColour()
                                                : ControllerScheme::othersUnsavedColour();
    /* No tool: the light is the Run role's state (rule 2) -- a tool or a
       walk that ends with the pad STOPPED leaves it red, not its own. */
    else if (m_padRun != nullptr)
        c = m_padRun->lightColour();
    setPadLight(c);
}

void ProgrammerController::setPadLight(const QColor &colour)
{
    /* Which pad shows it (CONTROLLER_JOBS.md 9), with more than one pad:
       the one that runs cues (or has the venue focus), every pad red after
       the stop, the others their own colour. One pad: that pad, as ever. */
    quint32 target = UINT_MAX;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (m_padRun != nullptr && iom != nullptr && m_padRun->padCount() > 1)
    {
        if (m_padRun->state() == PadRun::Stopped)
            target = kAllPads;
        else
            target = m_padRun->lightUniverse();
    }
    if (colour == m_padLight && target == m_padLightTarget)
        return;
    QList<quint32> pads;
    for (quint32 u = 0; iom != nullptr && u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->isPatched() && isPadUniverse(u))
            pads << u;
    }
    /* One pad seen on two universes (macOS lists some twice) is one
       controller: every line of it is told the same light, or it shows
       whichever came last (review 0.4.10, M1). */
    auto samePad = [this](quint32 a, quint32 b) {
        return a == b || (m_padRun != nullptr && m_padRun->sameController(a, b));
    };
    const quint32 was = m_padLightTarget;
    m_padLight = colour;
    m_padLightTarget = target;
    QVariantMap p;
    p.insert(QStringLiteral("gamepad"), QStringLiteral("light"));
    p.insert(QStringLiteral("rgb"), colour.isValid() ? colour.name() : QString());
    if (target == UINT_MAX)
    {
        // A pad that showed the state alone, or the stop, is its own again.
        if (was != UINT_MAX)
        {
            QVariantMap own = p;
            own.insert(QStringLiteral("rgb"), QString());
            for (quint32 u : std::as_const(pads))
                sendPadFeedback(own, u);
        }
        // The one controller: the line the tools read, and its twins.
        const FocusController pad = focusController();
        if (pad.present)
        {
            sendPadFeedback(p, pad.universe);
            for (quint32 u : std::as_const(pads))
                if (u != pad.universe && samePad(u, pad.universe))
                    sendPadFeedback(p, u);
        }
    }
    else
    {
        QVariantMap own = p;
        own.insert(QStringLiteral("rgb"), QString());
        for (quint32 u : std::as_const(pads))
            sendPadFeedback(target == kAllPads || samePad(u, target) ? p : own, u);
    }
    emit padLightChanged(colour);
}

void ProgrammerController::setPadTriggers(const PadTriggers::State &state, bool force)
{
    /* The pad the state is on (the runner armed): the arm's firm triggers
       are its own, never another pad's (review 1); every other pad's are
       off. One pad: that pad, as ever. */
    const quint32 target = statePad();
    if (m_padTriggersSent && state == m_padTriggers && target == m_padTriggersTarget && !force)
        return;
    const quint32 was = m_padTriggersTarget;
    m_padTriggers = state;
    m_padTriggersSent = true;
    m_padTriggersTarget = target;
    auto params = [](const PadTriggers::State &st) {
        QVariantMap p;
        p.insert(QStringLiteral("gamepad"), QStringLiteral("triggers"));
        p.insert(QStringLiteral("right"), QString::fromLatin1(PadTriggers::name(st.right)));
        p.insert(QStringLiteral("left"), QString::fromLatin1(PadTriggers::name(st.left)));
        return p;
    };
    const QVariantMap p = params(state), off = params(PadTriggers::State());
    if (target == UINT_MAX && was == UINT_MAX)
        sendPadFeedback(p);
    else
    {
        InputOutputMap *iom = m_doc->inputOutputMap();
        for (quint32 u = 0; iom != nullptr && u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip == nullptr || !ip->isPatched() || !isPadUniverse(u))
                continue;
            const bool on = target != UINT_MAX && (u == target || m_padRun->sameController(u, target));
            sendPadFeedback(on ? p : off, u);
        }
        if (target == UINT_MAX)
            sendPadFeedback(p);
    }
    emit padTriggersChanged();
}

FixtureGroupUsage *ProgrammerController::groupUsage()
{
    if (m_groupUsage == nullptr)
        m_groupUsage = new FixtureGroupUsage(m_doc);
    return m_groupUsage;
}

ProgrammerController::~ProgrammerController()
{
    // Quit: the pad's triggers go back to off (a pad keeps what it was told).
    if (m_padTriggersSent && m_padTriggers != PadTriggers::State())
        setPadTriggers(PadTriggers::State());
    delete m_followMover;
    m_followMover = nullptr;
    delete m_lightsAsGroup;
    m_lightsAsGroup = nullptr;
}

void ProgrammerController::padRumble(int pulses, int lengthMs, quint32 universe)
{
    if (pulses <= 0)
        return;
    /* A press on a board, not a pad (a MIDI or OSC input), buzzes no pad:
       feedback goes to the device that has the control, never another
       (build 4910: Back on the PMJ buzzed the DualShock). */
    if (universe == UINT_MAX && m_actingUniverse != UINT_MAX && !isPadUniverse(m_actingUniverse))
        return;
    ++m_padRumbles;
    QVariantMap p;
    p.insert(QStringLiteral("gamepad"), QStringLiteral("rumble"));
    p.insert(QStringLiteral("pulses"), pulses);
    p.insert(QStringLiteral("ms"), lengthMs);
    // The pad whose action it is (review 1), unless one was named.
    sendPadFeedback(p, universe == UINT_MAX ? feedbackPad() : universe);
    emit padRumbled(pulses, lengthMs);
}

void ProgrammerController::endToolsForStop()
{
    // The pad's stopped state first, then the tools: PadRun does both, in that order.
    m_padRun->stopStruck();
}

void ProgrammerController::tellOperator(const QString &text, int priority)
{
    if (priority >= ControllerScheme::ImportantPriority)
        warnOperator(text);
    else if (m_feedback != ControllerScheme::LightsFeedback)
        emit operatorAnnounce(text, priority);
}

void ProgrammerController::warnOperator(const QString &text)
{
    // Said whatever the feedback; the rig and the pad each say "listen".
    emit operatorAnnounce(text, ControllerScheme::ImportantPriority);
    if (m_focusSession->isActive())
        m_focusSession->flashWarning();
    else if (m_refineSession->isActive())
        m_refineSession->flashWarning();
    padRumble(1, ControllerScheme::rumbleLongMs());
}

void ProgrammerController::setHolding(bool on)
{
    if (on == m_holding)
        return;
    m_holding = on;
    /* Let go of the sticks and holds: nothing creeps on while held or
       after. The tool's sticks: a follow spot steered beside it from
       another pad is that pad's (Q253). */
    centreToolSticks();
    m_holdA.reset();
    m_holdB.reset();
    m_touch.reset();
    m_focusSession->releaseControls();
    m_refineSession->releaseControls();
    m_focusSession->setHolding(on);
    m_refineSession->setHolding(on);
    emit joystickUpdated(m_panNorm, m_tiltNorm);
    // Said whatever the feedback: the crew must know the rig will not move.
    emit operatorAnnounce(on ? tr("Holding.") : tr("Released."), ControllerScheme::ImportantPriority);
    padRumble(1, on ? ControllerScheme::rumbleLongMs() : 120);
    emit holdingChanged(on);
}

void ProgrammerController::sendPadFeedback(const QVariantMap &params, quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    if (universe == kAllPads)
    {
        // Every pad once (one listed twice is one pad).
        QList<quint32> sent;
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip == nullptr || !ip->isPatched() || !isPadUniverse(u))
                continue;
            bool twin = false;
            for (quint32 v : std::as_const(sent))
                twin = twin || m_padRun->sameController(u, v);
            if (twin)
                continue;
            sent << u;
            sendPadFeedback(params, u);
        }
        return;
    }
    if (universe == UINT_MAX)
        universe = statePad();
    if (universe == UINT_MAX)
    {
        // The controller the tools read: its own plugin, its own line.
        const FocusController pad = focusController();
        if (!pad.present)
            return;
        universe = pad.universe;
    }
    if (universe >= iom->universesCount() || !isPadUniverse(universe))
        return;
    InputPatch *ip = iom->inputPatch(universe);
    if (ip == nullptr || ip->plugin() == nullptr)
        return;
    ip->plugin()->sendFeedBack(universe, ip->input(), 0, 0, params);
}

quint32 ProgrammerController::feedbackPad() const
{
    // A MIDI or OSC input is no pad: its events are no pad's action.
    if (m_actingUniverse != UINT_MAX && isPadUniverse(m_actingUniverse))
        return m_actingUniverse;
    return statePad();
}

quint32 ProgrammerController::statePad() const
{
    if (m_padRun == nullptr || m_padRun->padCount() <= 1)
        return UINT_MAX;
    const quint32 u = m_padRun->lightUniverse();
    if (u != UINT_MAX)
        return u;
    return m_ownerUniverse != 0xFFFFFFFF ? m_ownerUniverse : UINT_MAX;
}

QString ProgrammerController::followSpotJobNote() const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr || m_controllerJobs == nullptr)
        return QString();
    bool anyPad = false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || !ip->isPatched() || !isPadUniverse(u))
            continue;
        if (m_controllerJobs->has(u, ControllerJobs::FollowSpot))
            return QString();
        anyPad = true;
    }
    return anyPad ? tr("No controller has the Follow spot job.") : QString();
}

void ProgrammerController::heldTick(double dt)
{
    if (m_holding)
        return;
    const bool refine = m_refineSession->isActive();
    if (m_holdA.due(dt))
    {
        if (refine)
        {
            /* Board Q132: a hold never answers a warning (a shared
               palette's "press A again"): only a fresh press does. */
            if (m_refineSession->hasWarningPending())
            {
                // Left waiting for that press.
            }
            // Everything pending is kept by A already: say it is.
            else if (m_refineSession->hasPending())
                m_refineSession->keep();
            else
                emit operatorAnnounce(tr("All kept."), ControllerScheme::ConfirmPriority);
        }
        else
            m_focusSession->saveAllHeld();
    }
    if (m_holdB.due(dt))
    {
        if (refine)
            m_refineSession->revert();
        else
            m_focusSession->revertAllHeld();   // Q139: every unsaved light
    }
}

void ProgrammerController::freezeController()
{
    m_panNorm = m_tiltNorm = 0.5f;
    centreFineSticks();
    centreToolSticks();
    m_holdA.reset();
    m_holdB.reset();
    m_holdVenueA.reset();
    m_sayHold.reset();
    m_heldRoles.clear();
    m_viewChord = false;
    m_rsChord = false;
    m_stickChord = false;
    m_bumperFrom = 0xFFFFFFFF;
    m_touch.reset();
    m_focusSession->releaseControls();
    m_refineSession->releaseControls();
    emit joystickUpdated(m_panNorm, m_tiltNorm);
}

QString ProgrammerController::rigOutputProblem(quint32 fid) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return QString();
    if (iom->blackout())
        return tr("Blackout is on: the rig shows nothing.");
    if (iom->grandMasterValue() == 0)
        return tr("The Grand Master is at zero: the rig shows nothing.");
    /* Its universe with no output, where others have one -- a laptop with
       no outputs at all is previewing, as the footer says, not a problem. */
    const Fixture *fx = fid != 0xFFFFFFFF ? m_doc->fixture(fid) : nullptr;
    bool anyOutput = false;
    for (quint32 u = 0; u < iom->universesCount() && !anyOutput; ++u)
        anyOutput = iom->outputPatchesCount(u) > 0;
    if (anyOutput && fx != nullptr && fx->universe() < iom->universesCount()
        && iom->outputPatchesCount(fx->universe()) == 0)
        return tr("%1's universe has no output: it shows nothing.").arg(fx->name());
    return QString();
}

void ProgrammerController::checkRigOutput(quint32 fid)
{
    if (!m_focusSession->isActive() && !m_refineSession->isActive())
    {
        m_lastRigProblem.clear();
        return;
    }
    const QString problem = rigOutputProblem(fid);
    if (problem == m_lastRigProblem)
        return;
    m_lastRigProblem = problem;
    if (!problem.isEmpty())
        warnOperator(problem);
}

QString ProgrammerController::controllerOwnerName() const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = (m_ownerUniverse != 0xFFFFFFFF && iom != nullptr) ? iom->inputPatch(m_ownerUniverse) : nullptr;
    return ip != nullptr && ip->plugin() != nullptr ? ip->inputName() : QString();
}

void ProgrammerController::claimController(quint32 universe)
{
    if (m_ownerUniverse != 0xFFFFFFFF)
        return;
    m_ownerUniverse = universe;
    m_ownerIdentity = m_controllerJobs->identityOfUniverse(universe);
    emit focusControllerChanged();     // the panels name it
}

void ProgrammerController::releaseOwnerIfIdle()
{
    /* A focus cue that only waits (Armed: its start given up or refused)
       holds no owner, as one that is gone (review 0.4.10, H1). */
    const FocusCallCue::State cue = m_focusCallCue->state();
    if (!m_focusSession->isActive() && !m_refineSession->isActive()
        && (cue == FocusCallCue::Idle || cue == FocusCallCue::Armed) && m_ownerUniverse != 0xFFFFFFFF)
    {
        m_ownerUniverse = 0xFFFFFFFF;
        emit focusControllerChanged();      // the panels and FOCUS name no pad now
    }
}

void ProgrammerController::releaseControllerSoon()
{
    QTimer::singleShot(0, this, [this]() { releaseOwnerIfIdle(); });
}

void ProgrammerController::checkControllerPresence()
{
    const bool present = focusController().present;
    const bool tool = m_focusSession->isActive() || m_refineSession->isActive();
    if (m_padPresent && !present)
    {
        /* Mid-move or mid-hold, the pad sends no "let go": everything it
           held is let go here, so no light drifts and no hold fires. */
        freezeController();
        // A pad that comes back starts with its triggers off.
        m_padTriggersSent = false;
        m_padTriggers = PadTriggers::State();
        // The owner gone: the next pad to press takes it.
        m_ownerUniverse = 0xFFFFFFFF;
        if (tool)
        {
            m_padLost = true;
            warnOperator(tr("Controller lost. Lights held."));
            emit controllerLost(true);
        }
    }
    /* Back -- or here at last, for a tool started with none (a pad asleep
       when Focus mode began): said either way, so a pad woken mid-session
       is never taken up in silence. */
    else if (!m_padPresent && present && (m_padLost || tool))
    {
        const bool wasLost = m_padLost;
        m_padLost = false;
        if (tool)
            warnOperator(tr("Controller back."));
        if (wasLost)
            emit controllerLost(false);
    }
    const bool cameBack = !m_padPresent && present;
    const bool wentAway = m_padPresent && !present;
    m_padPresent = present;
    // FOCUS needs the pad there (PadRun rule 6).
    if ((cameBack || wentAway) && m_padRun != nullptr)
        m_padRun->setPadPresent(present);
    if (cameBack && m_padRun != nullptr)
        m_padRun->updateTriggers(true);
}

void ProgrammerController::sayNoController()
{
    /* A tool started with no controller to read (asleep, switched off, not
       paired): said whatever the feedback, as the loss would be (Q131),
       not left to a grey label nobody reads. */
    if (!focusController().present)
        emit operatorAnnounce(tr("No controller connected. Using the keyboard."),
                              ControllerScheme::ImportantPriority);
}

void ProgrammerController::cycleOperatorFeedback()
{
    setOperatorFeedback(ControllerScheme::nextFeedback(m_feedback));
    // Said whatever it now is: it was asked for.
    emit operatorAnnounce(tr("Feedback: %1.").arg(ControllerScheme::feedbackName(m_feedback)),
                          ControllerScheme::ConfirmPriority);
}

bool ProgrammerController::saveFocusCallsXML(QXmlStreamWriter *doc) const
{
    return m_focusCalls != nullptr ? m_focusCalls->saveXML(doc) : true;
}

bool ProgrammerController::loadFocusCallsXML(QXmlStreamReader &root)
{
    if (m_focusCalls == nullptr)
    {
        root.skipCurrentElement();
        return false;
    }
    return m_focusCalls->loadXML(root);
}

bool ProgrammerController::saveParkXML(QXmlStreamWriter *doc) const
{
    return m_parkEffect != nullptr ? m_parkEffect->saveXML(doc) : true;
}

bool ProgrammerController::loadParkXML(QXmlStreamReader &root)
{
    if (m_parkEffect == nullptr)
        return false;
    const bool ok = m_parkEffect->loadXML(root);
    emit parkChanged();
    return ok;
}

/*********************************************************************
 * Mark / move-in-black
 *********************************************************************/

void ProgrammerController::markFixtures(const QList<quint32> &fixtureIds)
{
    if (fixtureIds.isEmpty() || m_markEffect == nullptr)
        return;

    // Capture each fixture's current pre-Grand-Master output, EXCLUDING the
    // master intensity so the mark holds only where the beam points / its colour,
    // and the fixture stays as dark as the show leaves it.
    QList<Universe*> universes = m_doc->inputOutputMap()->claimUniverses();

    bool changed = false;
    for (quint32 fid : fixtureIds)
    {
        Fixture *fxi = m_doc->fixture(fid);
        if (fxi == NULL || fxi->fixtureMode() == NULL || !fxi->isPatched())
            continue;

        const int uni = (int)fxi->universe();
        const quint32 masterCh = fxi->masterIntensityChannel();
        QHash<quint32, uchar> values;
        const quint32 nCh = fxi->channels();
        for (quint32 c = 0; c < nCh; c++)
        {
            if (c == masterCh)
                continue;   // never hold intensity — a mark is dark
            const int absAddr = (int)fxi->address() + (int)c;
            if (absAddr >= UNIVERSE_SIZE)
                break;
            uchar v = 0;
            if (uni >= 0 && uni < universes.size() && universes[uni] != NULL)
                v = universes[uni]->preGMValue(absAddr);
            values.insert(c, v);
        }

        if (!values.isEmpty())
        {
            m_markEffect->markFixture(fid, values);
            changed = true;
        }
    }

    m_doc->inputOutputMap()->releaseUniverses(false);

    if (changed)
    {
        m_doc->setModified();
        emit markChanged();
    }
}

void ProgrammerController::unmarkFixtures(const QList<quint32> &fixtureIds)
{
    if (m_markEffect == nullptr)
        return;

    bool changed = false;
    for (quint32 fid : fixtureIds)
    {
        if (m_markEffect->isMarked(fid))
        {
            m_markEffect->unmarkFixture(fid);
            changed = true;
        }
    }

    if (changed)
    {
        m_doc->setModified();
        emit markChanged();
    }
}

void ProgrammerController::unmarkAllFixtures()
{
    if (m_markEffect == nullptr || m_markEffect->isEmpty())
        return;
    m_markEffect->unmarkAll();
    m_doc->setModified();
    emit markChanged();
}

bool ProgrammerController::isFixtureMarked(quint32 fixtureId) const
{
    return m_markEffect != nullptr && m_markEffect->isMarked(fixtureId);
}

QList<quint32> ProgrammerController::markedFixtures() const
{
    return m_markEffect != nullptr ? m_markEffect->markedFixtures() : QList<quint32>();
}

bool ProgrammerController::hasMarkedFixtures() const
{
    return m_markEffect != nullptr && !m_markEffect->isEmpty();
}

bool ProgrammerController::saveMarkXML(QXmlStreamWriter *doc) const
{
    return m_markEffect != nullptr ? m_markEffect->saveXML(doc) : true;
}

bool ProgrammerController::loadMarkXML(QXmlStreamReader &root)
{
    if (m_markEffect == nullptr)
        return false;
    const bool ok = m_markEffect->loadXML(root);
    emit markChanged();
    return ok;
}

void ProgrammerController::setAutoMoveInBlack(bool enable)
{
    if (m_markPlanner == nullptr || m_markPlanner->isEnabled() == enable)
        return;
    m_markPlanner->setEnabled(enable);      // emits autoMoveInBlackChanged
    m_doc->setModified();                   // saved with the show
}

bool ProgrammerController::isAutoMoveInBlack() const
{
    return m_markPlanner != nullptr && m_markPlanner->isEnabled();
}

void ProgrammerController::setMoveInBlackDarkGapMs(int ms)
{
    if (m_markPlanner == nullptr || m_markPlanner->darkGapMs() == ms)
        return;
    m_markPlanner->setDarkGapMs(ms);
    m_doc->setModified();
    // Every view shows the lead time beside the switch: tell them all.
    emit autoMoveInBlackChanged(m_markPlanner->isEnabled());
}

void ProgrammerController::resetMoveInBlack()
{
    if (m_markPlanner == nullptr)
        return;
    m_markPlanner->setDarkGapMs(MarkPlanner::defaultDarkGapMs());
    m_markPlanner->setEnabled(false);
    emit autoMoveInBlackChanged(false);
}

void ProgrammerController::letGoOfMoveInBlack()
{
    if (m_markPlanner != nullptr)
        m_markPlanner->letGo();
}

int ProgrammerController::moveInBlackPresetCount() const
{
    return m_markPlanner != nullptr ? m_markPlanner->plannedCount() : 0;
}

int ProgrammerController::moveInBlackDarkGapMs() const
{
    return m_markPlanner != nullptr ? m_markPlanner->darkGapMs() : 800;
}

bool ProgrammerController::saveMoveInBlackXML(QXmlStreamWriter *doc) const
{
    if (m_markPlanner == nullptr)
        return true;
    doc->writeStartElement(KXMLQLCMoveInBlack);
    doc->writeAttribute(QStringLiteral("Auto"), m_markPlanner->isEnabled() ? "1" : "0");
    doc->writeAttribute(QStringLiteral("DarkGapMs"),
                        QString::number(m_markPlanner->darkGapMs()));
    doc->writeEndElement();
    return true;
}

bool ProgrammerController::loadMoveInBlackXML(QXmlStreamReader &root)
{
    if (m_markPlanner == nullptr)
    {
        root.skipCurrentElement();
        return false;
    }
    const QXmlStreamAttributes attrs = root.attributes();
    const int gap = attrs.value(QStringLiteral("DarkGapMs")).toString().toInt();
    if (gap > 0)
        m_markPlanner->setDarkGapMs(gap);
    const bool en = attrs.value(QStringLiteral("Auto")).toString().toInt() != 0;
    root.skipCurrentElement();      // self-closing element, no children
    // Enable last so the planner starts from the loaded gap.
    m_markPlanner->setEnabled(en);
    emit autoMoveInBlackChanged(en);
    return true;
}

/*****************************************************************************
 * Follow spot: where the operator stands
 *****************************************************************************/

FollowSpotOperator ProgrammerController::followSpotOperatorFor(const QString &venue, const QString &stick) const
{
    auto it = m_operators.constFind(qMakePair(venue, stick));
    if (it != m_operators.constEnd())
        return it.value();
    // This venue's for any stick, else as it always was.
    it = m_operators.constFind(qMakePair(venue, QString()));
    return it != m_operators.constEnd() ? it.value() : FollowSpotOperator();
}

void ProgrammerController::setFollowSpotOperatorFor(const QString &venue, const QString &stick,
                                                    const FollowSpotOperator &op)
{
    FollowSpotOperator o = op;
    o.facing = FollowSpotOperator::snapFacing(o.facing);
    o.eyeMm = qBound(0, o.eyeMm, 100000);
    const QPair<QString, QString> key(venue, stick);
    const FollowSpotOperator was = followSpotOperatorFor(venue, stick);
    /* Kept only when it says something the fallback doesn't: a show that
       never moves its operator saves as it always did. */
    m_operators.remove(key);
    if (followSpotOperatorFor(venue, stick) != o)
        m_operators.insert(key, o);
    if (was != o)
        m_doc->setModified();
    applyFollowSpotOperator();
}

QString ProgrammerController::followSpotOperatorStick() const
{
    const QString stick = followSpotStickName();
    return stick.isEmpty() ? m_lastStickName : stick;
}

FollowSpotOperator ProgrammerController::followSpotOperator() const
{
    return followSpotOperatorFor(m_venues != nullptr ? m_venues->activeVenue() : QString(),
                                 followSpotOperatorStick());
}

void ProgrammerController::setFollowSpotOperator(const FollowSpotOperator &op)
{
    setFollowSpotOperatorFor(m_venues != nullptr ? m_venues->activeVenue() : QString(),
                             followSpotOperatorStick(), op);
}

QPointF ProgrammerController::followSpotOperatorPosition() const
{
    return followSpotOperator().position(m_doc->monitorProperties());
}

void ProgrammerController::applyFollowSpotOperator()
{
    const FollowSpotOperator op = followSpotOperator();
    m_followMover->setFacing(op.facing);
    if (op == m_operatorApplied)
        return;
    m_operatorApplied = op;
    emit followSpotOperatorChanged();
}

void ProgrammerController::resetFollowSpotOperators()
{
    m_operators.clear();
    applyFollowSpotOperator();
}

void ProgrammerController::finishFacingRecalibration()
{
    m_recalHeld = false;
    m_recalUniverse = UINT_MAX;
    const MonitorProperties *mp = m_doc->monitorProperties();
    const QPointF centre = mp != nullptr ? QPointF(mp->stageCentre().x(), mp->stageCentre().y()) : QPointF();
    FollowSpotOperator op = followSpotOperator();
    const int f = FollowSpotOperator::facingFromPush(op.position(mp), centre, m_recalX, m_recalY);
    m_recalX = m_recalY = 0.0;
    applyFollowSpotSticks();
    /* Said on the screen too (the footer, the follow-spot look's line), not
       only by the voice: with the voice off or the feedback lights only,
       nothing else showed that anything happened. */
    m_facingSaidClock.restart();
    if (f < 0)
    {
        m_facingSaid = padText(tr("Facing unchanged: push a stick further while you hold {LS}"));
        m_facingShort = tr("Facing unchanged: push further");
        tellOperator(padText(tr("Facing unchanged: hold {LS} and push a stick toward centre stage.")),
                     ControllerScheme::ConfirmPriority);
    }
    else if (f == op.facing)
    {
        // Pushed the way they already face: kept, and said so.
        m_facingSaid = tr("Facing %1, as it was").arg(FollowSpotOperator::facingName(f));
        m_facingShort = tr("Facing %1°, as it was").arg(f);
        tellOperator(m_facingSaid, ControllerScheme::ConfirmPriority);
    }
    else
    {
        op.facing = f;
        setFollowSpotOperator(op);
        m_facingSaid = tr("Facing %1").arg(FollowSpotOperator::facingName(f));
        m_facingShort = tr("Facing %1°").arg(f);
        tellOperator(m_facingSaid, ControllerScheme::ConfirmPriority);
    }
    updateFollowSpotStatus(joystickScene());
}

bool ProgrammerController::saveFollowSpotOperatorsXML(QXmlStreamWriter *doc) const
{
    if (m_operators.isEmpty())
        return true;
    doc->writeStartElement(KXMLQLCFollowSpotOperators);
    for (auto it = m_operators.constBegin(); it != m_operators.constEnd(); ++it)
    {
        doc->writeStartElement(QStringLiteral("Operator"));
        if (!it.key().first.isEmpty())
            doc->writeAttribute(QStringLiteral("Venue"), it.key().first);
        if (!it.key().second.isEmpty())
            doc->writeAttribute(QStringLiteral("Stick"), it.key().second);
        doc->writeAttribute(QStringLiteral("Preset"), FollowSpotOperator::presetKey(it.value().preset));
        doc->writeAttribute(QStringLiteral("Facing"), QString::number(it.value().facing));
        doc->writeAttribute(QStringLiteral("Eye"), QString::number(it.value().eyeMm));   // millimetres
        doc->writeEndElement();
    }
    doc->writeEndElement();
    return true;
}

bool ProgrammerController::loadFollowSpotOperatorsXML(QXmlStreamReader &root)
{
    m_operators.clear();
    while (root.readNextStartElement())
    {
        if (root.name() == QLatin1String("Operator"))
        {
            const QXmlStreamAttributes a = root.attributes();
            FollowSpotOperator op = FollowSpotOperator::fromPreset(
                FollowSpotOperator::presetFromKey(a.value(QStringLiteral("Preset")).toString()));
            bool ok = false;
            const int facing = a.value(QStringLiteral("Facing")).toInt(&ok);
            if (ok)
                op.facing = FollowSpotOperator::snapFacing(facing);
            const int eye = a.value(QStringLiteral("Eye")).toInt(&ok);
            if (ok && eye >= 0)
                op.eyeMm = eye;
            m_operators.insert(qMakePair(a.value(QStringLiteral("Venue")).toString(),
                                         a.value(QStringLiteral("Stick")).toString()), op);
        }
        root.skipCurrentElement();
    }
    applyFollowSpotOperator();
    return true;
}

/*****************************************************************************
 * Followspot effect
 *****************************************************************************/

/*********************************************************************
 * Controller axis binding
 *********************************************************************/

void ProgrammerController::bindPanAxis()
{
    m_boundFromProfile = false; // switching to manual mode
    connectControllerInput();
    m_capturingPan  = true;
    m_capturingTilt = false;
}

void ProgrammerController::bindTiltAxis()
{
    m_boundFromProfile = false; // switching to manual mode
    connectControllerInput();
    m_capturingPan  = false;
    m_capturingTilt = true;
}

void ProgrammerController::clearAxisBindings()
{
    m_panBound  = false;
    m_tiltBound = false;
    m_boundFromProfile = false;
    m_capturingPan  = false;
    m_capturingTilt = false;
    // No stick bound: nothing it pushed stays pushed (H2).
    letGoOfFollowSpotInputs(UINT_MAX, true);
    emit axisBindingChanged();
}

void ProgrammerController::combineFineSticks()
{
    double x = 0.0, y = 0.0;
    for (auto it = m_finePads.constBegin(); it != m_finePads.constEnd(); ++it)
    {
        if (!m_controllerJobs->has(it.key(), ControllerJobs::FollowSpot))
            continue;
        x += 2.0 * it.value().x() - 1.0;
        y += 2.0 * it.value().y() - 1.0;
    }
    m_fineNormX = float((qBound(-1.0, x, 1.0) + 1.0) / 2.0);
    m_fineNormY = float((qBound(-1.0, y, 1.0) + 1.0) / 2.0);
}

void ProgrammerController::centreFineSticks()
{
    m_finePads.clear();
    m_fineNormX = m_fineNormY = 0.5f;
}

void ProgrammerController::letGoOfFollowSpotInputs(quint32 universe, bool stick)
{
    bool changed = false;
    if (stick && (m_panNorm != 0.5f || m_tiltNorm != 0.5f))
    {
        m_panNorm = m_tiltNorm = 0.5f;
        changed = true;
    }
    // That pad's own fine stick only; the others' pushes stand (H-A).
    if (universe == UINT_MAX ? !m_finePads.isEmpty() : m_finePads.contains(universe))
    {
        const float wasX = m_fineNormX, wasY = m_fineNormY;
        if (universe == UINT_MAX)
            m_finePads.clear();
        else
            m_finePads.remove(universe);
        combineFineSticks();
        changed = changed || wasX != m_fineNormX || wasY != m_fineNormY;
    }
    else if (universe == UINT_MAX && (m_fineNormX != 0.5f || m_fineNormY != 0.5f))
    {
        m_fineNormX = m_fineNormY = 0.5f;
        changed = true;
    }
    // An unfinished facing push from that pad sets no facing: it is dropped.
    if (m_recalHeld && (universe == UINT_MAX || universe == m_recalUniverse))
    {
        m_recalHeld = false;
        m_recalUniverse = UINT_MAX;
        m_recalX = m_recalY = 0.0;
        changed = true;
    }
    if (!changed)
        return;
    // The mover and the free-fly script hear it now, not at the next push.
    if (m_followMover != nullptr)
        applyFollowSpotSticks();
    emit joystickUpdated(m_panNorm, m_tiltNorm);
}

/*********************************************************************
 * The follow spot beside a tool (board Q253)
 *********************************************************************/

QString ProgrammerController::followSpotHeldText(const QString &tool)
{
    return tr("Follow spot holds: %1 is working on its lights").arg(tool);
}

QString ProgrammerController::toolName() const
{
    const bool refine = m_refineSession != nullptr && m_refineSession->isActive();
    if (!refine && (m_focusSession == nullptr || !m_focusSession->isActive()))
        return QString();
    if (refine && m_padRun != nullptr && m_padRun->isWalking())
        return tr("the walk");
    // The Run tab's and the footer's names for it (PadRun::holder()).
    return m_padRun != nullptr ? m_padRun->holder() : QString();
}

bool ProgrammerController::isToolsPad(quint32 universe) const
{
    if (m_ownerUniverse != 0xFFFFFFFF)
        return m_padRun->sameController(universe, m_ownerUniverse);
    /* No pad has taken the tool yet (it began on the laptop): one
       controller is the tool's, as it always was; with more, the first
       press of a pad with Focus takes it (Q135) and the follow spot's pad
       keeps steering until then. */
    return m_controllerJobs->has(universe, ControllerJobs::Focus) && m_padRun->padCount() <= 1;
}

quint32 ProgrammerController::fineSlot(quint32 universe) const
{
    if (m_finePads.contains(universe))
        return universe;
    for (auto it = m_finePads.constBegin(); it != m_finePads.constEnd(); ++it)
        if (m_padRun->sameController(it.key(), universe))
            return it.key();
    return universe;
}

void ProgrammerController::centreToolSticks()
{
    m_toolPanNorm = m_toolTiltNorm = 0.5f;
    m_toolFineX = m_toolFineY = 0.5f;
}

bool ProgrammerController::spotStickCentred(float norm) const
{
    const double dz = m_followMover != nullptr ? m_followMover->settings().deadzone : 0.10;
    return FollowSpotDrive::shape(2.0 * double(norm) - 1.0, dz, 0.0) == 0.0;
}

void ProgrammerController::noteSpotAxis(quint32 universe, int role, bool pan, bool tilt, float norm)
{
    const bool deflected = !spotStickCentred(norm);
    if (pan || tilt)
    {
        (pan ? m_panLatched : m_tiltLatched) = deflected;
        return;
    }
    if ((role != GamepadRole::RightX && role != GamepadRole::RightY)
        || !m_controllerJobs->has(universe, ControllerJobs::FollowSpot))
        return;
    const quint64 key = (quint64(fineSlot(universe)) << 1) | (role == GamepadRole::RightX ? 0u : 1u);
    if (deflected)
        m_fineLatched.insert(key);
    else
        m_fineLatched.remove(key);
}

void ProgrammerController::takeSpotStick(bool pan, float norm)
{
    bool &latched = pan ? m_panLatched : m_tiltLatched;
    if (latched)
    {
        // Held through a hold or a tool: nothing until it has been centred.
        if (!spotStickCentred(norm))
            return;
        latched = false;
    }
    (pan ? m_panNorm : m_tiltNorm) = norm;
    if (m_recalHeld)
        applyFollowSpotSticks();    // the push that sets the facing
    emit joystickUpdated(m_panNorm, m_tiltNorm);
}

void ProgrammerController::zeroAndLatchSpot(quint32 universe, bool stick)
{
    if (stick)
    {
        m_panLatched = m_panLatched || !spotStickCentred(m_panNorm);
        m_tiltLatched = m_tiltLatched || !spotStickCentred(m_tiltNorm);
    }
    QList<quint32> shares;
    for (auto it = m_finePads.constBegin(); it != m_finePads.constEnd(); ++it)
    {
        if (universe != UINT_MAX && !m_padRun->sameController(it.key(), universe))
            continue;
        shares << it.key();
        if (!spotStickCentred(float(it.value().x())))
            m_fineLatched.insert(quint64(it.key()) << 1);
        if (!spotStickCentred(float(it.value().y())))
            m_fineLatched.insert((quint64(it.key()) << 1) | 1u);
    }
    letGoOfFollowSpotInputs(universe, stick);
    for (quint32 share : std::as_const(shares))
        if (universe != UINT_MAX && share != universe)
            letGoOfFollowSpotInputs(share, false);
}

bool ProgrammerController::refreshToolSets(bool tick)
{
    const bool focus = m_focusSession != nullptr && m_focusSession->isActive();
    const bool refine = !focus && m_refineSession != nullptr && m_refineSession->isActive();
    if (!focus && !refine)
        return false;

    /* The tool's lights, again only when what it works on changed: the
       venue focus's call, the walk's layer, another cue or session -- and
       once a second, for a cue or look edited meanwhile. */
    ToolLightsKey key;
    key.kind = focus ? 1 : 2;
    key.generation = m_toolGeneration;
    const bool walking = refine && m_padRun != nullptr && m_padRun->isWalking();
    if (focus)
    {
        key.index = m_focusSession->callIndex();
        key.count = m_focusSession->count();
    }
    else
    {
        key.id = m_refineSession->cueId();
        key.count = int(m_refineSession->layers().size());
        key.layer = walking ? m_refineSession->currentLayer() : UINT_MAX;
    }
    if (!(key == m_toolLightsKey) || (tick && --m_toolLightsTicks <= 0))
    {
        if (!(key == m_toolLightsKey))
            m_spotLightsTicks = 0;      // a new tool: the spot's own looked at again too
        m_toolLightsKey = key;
        m_toolLightsTicks = 50;
        m_toolLights.clear();
        m_toolTargets.clear();
        /* Venue focus: the call being focused; Quick Focus: its list; the
           walk: the layer walked; Focus This Cue / Look: every light of
           the cue (or the scenes) it can step to. */
        const QList<quint32> fids = focus ? m_focusSession->order()
                                    : walking ? m_refineSession->layerFixtures()
                                              : m_refineSession->cueFixtures();
        for (quint32 fid : fids)
            m_toolLights.insert(fid);
        /* The stage targets its lights aim at (review of Q253): a light
           aimed at the target the follow spot moves moves with it. */
        if (focus)
        {
            const FocusSession::Options &o = m_focusSession->options();
            for (const FocusSession::Reference &r : { o.first, o.second, m_focusSession->currentCall().target })
                if (r.kind == FocusSession::Reference::Target)
                    m_toolTargets.insert(r.id);
        }
        else
            m_toolTargets = m_refineSession->aimTargets(walking);
        m_toolNameCached = toolName();
    }
    return true;
}

QString ProgrammerController::toolOnSpotLights(quint32 sceneId, quint32 targetId, bool tick)
{
    if (sceneId == UINT_MAX || !refreshToolSets(tick))
        return QString();

    // The follow spot's own lights: its scene's fixtures and groups.
    if (sceneId != m_spotLightsScene || (tick && --m_spotLightsTicks <= 0))
    {
        m_spotLightsScene = sceneId;
        m_spotLightsTicks = 50;     // once a second, for a scene edited meanwhile
        m_spotLights.clear();
        if (const Scene *scene = qobject_cast<const Scene *>(m_doc->function(sceneId)))
        {
            for (quint32 fid : scene->fixtures())
                m_spotLights.insert(fid);
            for (quint32 gid : scene->fixtureGroups())
                if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                    for (quint32 fid : g->fixtureList())
                        m_spotLights.insert(fid);
        }
    }
    // Its subject: lights the tool aims at it move when the spot moves it.
    if (targetId != UINT_MAX && m_toolTargets.contains(targetId))
        return m_toolNameCached;
    const QSet<quint32> &few = m_spotLights.size() <= m_toolLights.size() ? m_spotLights : m_toolLights;
    const QSet<quint32> &many = &few == &m_spotLights ? m_toolLights : m_spotLights;
    for (quint32 fid : few)
        if (many.contains(fid))
            return m_toolNameCached;
    return QString();
}

void ProgrammerController::syncSpotHold(const QString &tool)
{
    if (tool == m_spotHeldBy)
        return;
    const bool begins = m_spotHeldBy.isEmpty();
    m_spotHeldBy = tool;
    if (!begins || tool.isEmpty())
        return;
    /* The hold begins: the subject stops now -- the mover first, so the
       free-fly script hears no speed (the data channel carries none once
       the mover is off) -- then nothing pushed on the spot stays pushed
       (no drift, no velocity kept for when it ends), and a stick held
       through it moves nothing until centred. The data channel is told
       whatever was pushed: sticks already centred, the spot still gliding,
       left the last speed in it. */
    if (m_followMover != nullptr)
        m_followMover->follow(UINT_MAX, UINT_MAX);
    m_followVelocitySent = false;
    zeroAndLatchSpot(UINT_MAX, true);
    emit joystickUpdated(m_panNorm, m_tiltNorm);
}

void ProgrammerController::syncSpotToolPad()
{
    const bool active = (m_focusSession != nullptr && m_focusSession->isActive())
                        || (m_refineSession != nullptr && m_refineSession->isActive());
    if (active == m_spotSeenActive && m_ownerUniverse == m_spotSeenOwner
        && m_toolGeneration == m_spotSeenGeneration)
        return;
    m_spotSeenActive = active;
    m_spotSeenOwner = m_ownerUniverse;
    m_spotSeenGeneration = m_toolGeneration;
    if (!active)
        return;
    /* A tool began, or a pad took it: what the tool's pad had pushed on
       the follow spot is let go (its sticks are the tool's now), and a
       stick it holds moves the spot again only once centred. */
    // The bound stick's pads: pan and tilt may be bound to two (by hand).
    if (m_panBound && isToolsPad(m_panUniverse))
        zeroAndLatchSpot(m_panUniverse, true);
    if (m_tiltBound && m_tiltUniverse != m_panUniverse && isToolsPad(m_tiltUniverse))
        zeroAndLatchSpot(m_tiltUniverse, true);
    QList<quint32> pads = m_finePads.keys();
    for (quint32 u : std::as_const(pads))
        if (m_finePads.contains(u) && isToolsPad(u))
            zeroAndLatchSpot(u, false);
}

QString ProgrammerController::axisLabel(quint32 universe, quint32 channel) const
{
    if (!m_doc->inputOutputMap())
        return QString("Universe %1, Ch %2").arg(universe + 1).arg(channel + 1);

    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    if (!ip)
        return QString("Universe %1, Ch %2").arg(universe + 1).arg(channel + 1);

    // Ask the plugin for a profile-derived channel name (e.g. "Left Stick X")
    const QString chanName = ip->plugin()
        ? ip->plugin()->inputChannelName(ip->input(), channel)
        : QString();

    const QString devName = ip->inputName(); // e.g. "Microsoft Controller"

    if (!chanName.isEmpty() && !devName.isEmpty())
        return QString("%1 — %2").arg(devName).arg(chanName);
    if (!chanName.isEmpty())
        return chanName;
    if (!devName.isEmpty())
        return QString("%1  axis %2").arg(devName).arg(channel + 1);
    return QString("Universe %1, Ch %2").arg(universe + 1).arg(channel + 1);
}

QString ProgrammerController::panAxisLabel() const
{
    if (!m_panBound) return tr("—");
    return axisLabel(m_panUniverse, m_panChannel);
}

QString ProgrammerController::tiltAxisLabel() const
{
    if (!m_tiltBound) return tr("—");
    return axisLabel(m_tiltUniverse, m_tiltChannel);
}

void ProgrammerController::autoBindFromProfile()
{
    refreshStickBinding();
    // Always connect input so we receive events even when no profile is assigned.
    // Without this, manual bind capture (bindPanAxis/bindTiltAxis) never fires.
    connectControllerInput();
}

ProgrammerController::Stick ProgrammerController::findStick() const
{
    /* Controls numbered past this are not a gamepad's (as focusController()). */
    const quint32 kMaxChannel = 128;

    Stick best;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return best;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr || !ip->isPatched())
            continue;
        // Its jobs (CONTROLLER_JOBS.md 7): a pad without Follow spot is skipped.
        if (!m_controllerJobs->has(u, ControllerJobs::FollowSpot))
            continue;
        QLCIOPlugin *plugin = ip->plugin();
        /* The device's own pan/tilt slots (its HID profile, matched by
           vendor and product)... */
        int panDev = plugin->inputAxisForSlot(ip->input(), QStringLiteral("pan"));
        int tiltDev = plugin->inputAxisForSlot(ip->input(), QStringLiteral("tilt"));
        /* ...else its left stick, by the roles its profile gives. */
        if (panDev < 0 && tiltDev < 0)
        {
            for (quint32 ch = 0; ch < kMaxChannel && (panDev < 0 || tiltDev < 0); ++ch)
            {
                const GamepadRole::Role role = GamepadRole::fromProfile(
                    plugin->inputChannelRole(ip->input(), ch), plugin->inputChannelName(ip->input(), ch));
                if (role == GamepadRole::LeftX && panDev < 0)
                    panDev = int(ch);
                else if (role == GamepadRole::LeftY && tiltDev < 0)
                    tiltDev = int(ch);
            }
        }
        if (panDev < 0 && tiltDev < 0)
            continue;
        Stick s;
        s.universe = u;
        /* The device's channels, as the show sees them: a controller slot's
           pad may have its controls moved onto the show's (InputPatch). */
        if (panDev >= 0)
        {
            s.pan = true;
            s.panChannel = ip->showChannel(quint32(panDev));
        }
        if (tiltDev >= 0)
        {
            s.tilt = true;
            s.tiltChannel = ip->showChannel(quint32(tiltDev));
        }
        s.deadzone = qBound(0.0f, float(plugin->inputProfileDeadzone(ip->input())), 0.4f);
        // The pad that owns the tools is the one; else the first found.
        if (!best.pan && !best.tilt)
            best = s;
        if (u == m_ownerUniverse)
            return s;
    }
    return best;
}

void ProgrammerController::refreshStickBinding()
{
    m_stickRetryClock.restart();
    // A stick bound by hand stays bound; one being bound is not taken from.
    if ((m_panBound || m_tiltBound) && !m_boundFromProfile)
    {
        connectControllerInput();
        return;
    }
    if (m_capturingPan || m_capturingTilt)
        return;

    const Stick s = findStick();
    const bool same = s.pan == m_panBound && s.tilt == m_tiltBound
                      && (!s.pan || (s.universe == m_panUniverse && s.panChannel == m_panChannel))
                      && (!s.tilt || (s.universe == m_tiltUniverse && s.tiltChannel == m_tiltChannel));
    if (same)
    {
        if (s.pan || s.tilt)
            connectControllerInput();
        return;
    }

    /* A stick that went leaves nothing deflected; a new one starts
       centred -- and the old pad's fine stick and facing push go with it
       (review 0.4.10, H2). */
    const quint32 was = m_panBound ? m_panUniverse : m_tiltBound ? m_tiltUniverse : UINT_MAX;
    if (was != UINT_MAX)
        letGoOfFollowSpotInputs(was, true);
    m_panBound = s.pan;
    m_tiltBound = s.tilt;
    m_panUniverse = m_tiltUniverse = s.universe;
    m_panChannel = s.panChannel;
    m_tiltChannel = s.tiltChannel;
    m_boundFromProfile = s.pan || s.tilt;
    m_panNorm = m_tiltNorm = 0.5f;
    m_panLatched = m_tiltLatched = false;   // another stick: none of the old one's latch
    qDebug() << "[Stick]" << (m_boundFromProfile ? "bound:" : "none")
             << "u=" << s.universe << "pan ch=" << (s.pan ? int(s.panChannel) : -1)
             << "tilt ch=" << (s.tilt ? int(s.tiltChannel) : -1) << followSpotStickName();
    if (m_boundFromProfile)
    {
        /* The device's deadzone reaches effect scripts (followspot.js) on
           the "joystick" data channel, so they honour the profile's. */
        m_joystickDeadzone = s.deadzone;
        updateFollowspotJsBindings();
        connectControllerInput();
    }
    emit axisBindingChanged();
}

bool ProgrammerController::stickPatched() const
{
    if (!m_panBound && !m_tiltBound)
        return false;
    // Bound by hand: as it was (no patch is asked for).
    if (!m_boundFromProfile)
        return true;
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 u = m_panBound ? m_panUniverse : m_tiltUniverse;
    InputPatch *ip = iom != nullptr && u < iom->universesCount() ? iom->inputPatch(u) : nullptr;
    return ip != nullptr && ip->isPatched();
}

void ProgrammerController::scheduleStickRefresh()
{
    if (m_stickRefreshTimer != nullptr && !m_stickRefreshTimer->isActive())
        m_stickRefreshTimer->start();
}

QString ProgrammerController::followSpotStickName() const
{
    if (!m_panBound && !m_tiltBound)
        return QString();
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(m_panBound ? m_panUniverse : m_tiltUniverse) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr || !ip->isPatched())
        return QString();
    return shortPadName(ip->inputName(), ip->plugin()->inputDeviceKind(ip->input()));
}

QString ProgrammerController::shortPadName(const QString &fullName, const QString &kind)
{
    /* "DUALSHOCK 4 Wireless Controller (DE:4C:09:77:77:93)" is a
       DUALSHOCK 4: no address, no "Wireless Controller". */
    QString name = fullName.trimmed();
    const int paren = name.lastIndexOf(QLatin1String(" ("));
    if (paren > 0 && name.endsWith(QLatin1Char(')')))
        name.truncate(paren);
    for (const QLatin1String tail : { QLatin1String(" Wireless Controller"), QLatin1String(" Controller") })
    {
        if (name.size() > tail.size() && name.endsWith(tail, Qt::CaseInsensitive))
        {
            name.chop(tail.size());
            break;
        }
    }
    // A wired PlayStation pad names its maker, not itself.
    if (name.startsWith(QLatin1String("Sony"), Qt::CaseInsensitive) || name.isEmpty())
    {
        if (kind == QLatin1String("dualsense"))
            return QStringLiteral("DualSense");
        if (kind == QLatin1String("dualshock4"))
            return QStringLiteral("DualShock 4");
    }
    return name.trimmed();
}

QList<ProgrammerController::UnpatchedPad> ProgrammerController::unpatchedPads() const
{
    QList<UnpatchedPad> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr || m_doc->ioPluginCache() == nullptr)
        return out;
    for (QLCIOPlugin *plugin : m_doc->ioPluginCache()->plugins())
    {
        if (plugin == nullptr || !(plugin->capabilities() & QLCIOPlugin::Input))
            continue;
        const QStringList lines = plugin->inputs();
        for (int l = 0; l < lines.size(); ++l)
        {
            // A pad the plugin knows (an Xbox, a DualShock 4, a DualSense, a Deck).
            const QString kind = plugin->inputDeviceKind(quint32(l));
            if (kind.isEmpty())
                continue;
            bool taken = !iom->universesWithInputOn(plugin->name(), quint32(l)).isEmpty();
            /* A universe waiting for this very device (kept offline, a
               controller slot) takes it back by itself: not offered. */
            for (quint32 u = 0; u < iom->universesCount() && !taken; ++u)
            {
                const Universe *uni = iom->universe(u);
                if (uni == nullptr)
                    continue;
                for (const Universe::OfflinePatch &op : uni->offlinePatches())
                    if (op.tag == Universe::InputPatchTag && op.plugin == plugin->name()
                        && op.uid.trimmed() == lines.at(l).trimmed())
                        taken = true;
            }
            if (taken)
                continue;
            UnpatchedPad pad;
            pad.plugin = plugin->name();
            pad.line = quint32(l);
            pad.name = lines.at(l);
            pad.kind = kind;
            out << pad;
        }
    }
    return out;
}

bool ProgrammerController::patchPad(const UnpatchedPad &pad, quint32 *universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return false;
    // Still here, still free.
    bool found = false;
    for (const UnpatchedPad &p : unpatchedPads())
        found = found || (p.plugin == pad.plugin && p.line == pad.line && p.name == pad.name);
    if (!found)
        return false;
    quint32 target = UINT_MAX;
    for (quint32 u = 0; u < iom->universesCount() && target == UINT_MAX; ++u)
    {
        const Universe *uni = iom->universe(u);
        InputPatch *ip = iom->inputPatch(u);
        if (uni == nullptr || (ip != nullptr && ip->plugin() != nullptr) || uni->hasInputSlot())
            continue;
        bool waiting = false;
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            waiting = waiting || op.tag == Universe::InputPatchTag;
        if (!waiting)
            target = u;
    }
    if (target == UINT_MAX)
    {
        if (!iom->addUniverse())
            return false;
        target = iom->universesCount() - 1;
    }
    if (iom->patchUndo() != nullptr)
        iom->patchUndo()->capture(QList<quint32>() << target,
                                  tr("patch %1 to universe %2").arg(shortPadName(pad.name, pad.kind)).arg(target + 1));
    if (!iom->setInputPatch(target, pad.plugin, pad.name, pad.line) && iom->inputPatch(target) == nullptr)
        return false;
    m_doc->setModified();
    if (universe != nullptr)
        *universe = target;
    return true;
}

void ProgrammerController::refreshControllerKeepAlive()
{
    const bool focus = m_focusSession->isActive()
                       || (m_refineSession != nullptr && m_refineSession->isActive());
    // The follow spot needs the controller while one is on, not always.
    const bool followSpot = m_followStatus.state != FollowSpotStatus::Off && hasFollowSpotInput();
    // The Run role needs the controller awake as a tool does.
    m_keepAlive->setFocusActive(focus || (m_padRun != nullptr && m_padRun->isEnabled()));
    m_keepAlive->setFollowSpotActive(followSpot);
    if (focus || followSpot || (m_padRun != nullptr && m_padRun->isEnabled()))
    {
        const FocusController fc = focusController();
        m_keepAlive->setController(fc.present, fc.problem);
        if (!m_keepAliveTimer->isActive())
            m_keepAliveTimer->start();
    }
    else
    {
        m_keepAliveTimer->stop();
    }
}

void ProgrammerController::connectControllerInput()
{
    if (m_controllerInputConnected || !m_doc->inputOutputMap())
        return;
    connect(m_doc->inputOutputMap(),
            SIGNAL(inputValueChanged(quint32, quint32, uchar, const QString&)),
            this,
            SLOT(slotControllerInputChanged(quint32, quint32, uchar, const QString&)));
    /* A controller unplugged or plugged back in is a plugin configuration
       change (HID rescans); a profile reassigned is a profile change. */
    connect(m_doc->inputOutputMap(), &InputOutputMap::pluginConfigurationChanged,
            this, &ProgrammerController::focusControllerChanged);
    connect(m_doc->inputOutputMap(), &InputOutputMap::profileChanged,
            this, &ProgrammerController::focusControllerChanged);
    /* Assign to Control… opened or closed: the pad hears nothing meanwhile,
       and on the close each control moved is heard where it ended up (an
       axis let go, a trigger at its last value). */
    connect(m_doc->inputOutputMap(), &InputOutputMap::assignListeningChanged, this, [this](bool on) {
        // A control read as steps (an encoder) is never sent again.
        const QVector<AssignInputGate::Replay> replays = m_assignGate.setListening(
                on, on ? QSet<quint64>() : m_doc->inputOutputMap()->assignDeltaControls());
        for (const AssignInputGate::Replay &r : replays)
            slotControllerInputChanged(quint32(r.key >> 32), quint32(r.key & 0xFFFFFFFFu), r.value, r.name);
    });
    /* A pad kept offline coming back (or going) on the retry tick. */
    connect(m_doc->inputOutputMap(), &InputOutputMap::offlinePatchesChanged,
            this, &ProgrammerController::focusControllerChanged);
    // A device gone or back (main 88409a2a7): at once, not at the next tick.
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputDeviceDisconnected,
            this, &ProgrammerController::focusControllerChanged);
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputDeviceConnected,
            this, &ProgrammerController::focusControllerChanged);
    /* A pad unplugged, swapped in its slot or back: the Run role forgets
       what it held (its releases never came) and drops an arm made on it;
       the pad now there starts in its own colour, so it is told the
       state's light again. */
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputPatchChanged, this, [this](quint32 universe) {
        /* The same device, moved to another line because one before it
           went (a Linux joystick with no location): nothing changed for it
           -- it keeps its arm, its held safety, its chord (board Q253's
           fourth review). Anything else is a pad lost. */
        forgetRoles(universe);      // another patch: its roles learnt afresh
        const QPair<QString, quint64> now = padDevice(universe);
        const QPair<QString, quint64> was = m_padDevices.value(universe);
        m_padDevices.insert(universe, now);
        m_noDeviceId.remove(universe);
        if (was.second != 0 && was == now)
            return;
        padLost(universe);
    });
    /* A device that changed behind a patch (replaced where it was, or
       another shifted onto its line): a pad lost and a new one plugged in
       (rule 3, "the pad lost disarms"). */
    connect(m_doc->inputOutputMap(), &InputOutputMap::pluginConfigurationChanged,
            this, &ProgrammerController::checkPadDevices);
    // Blackout or the Grand Master to zero mid-session: said.
    auto recheck = [this]() {
        checkRigOutput(m_focusSession->isActive() ? m_focusSession->currentFixture()
                       : m_refineSession->scopeFixtures().value(0, 0xFFFFFFFF));
    };
    connect(m_doc->inputOutputMap(), &InputOutputMap::blackoutChanged, this, recheck);
    connect(m_doc->inputOutputMap(), &InputOutputMap::grandMasterValueChanged, this, recheck);
    m_controllerInputConnected = true;
}

QPair<QString, quint64> ProgrammerController::padDevice(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr && universe < iom->universesCount() ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr || ip->input() == QLCIOPlugin::invalidLine())
        return qMakePair(QString(), quint64(0));
    return qMakePair(ip->plugin()->name(), ip->plugin()->inputDeviceId(ip->input()));
}

void ProgrammerController::checkPadDevices()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    m_noDeviceId.clear();       // a plugin may tell its devices apart now
    const QList<quint32> known = m_padDevices.keys();
    for (quint32 universe : known)
    {
        const QPair<QString, quint64> was = m_padDevices.value(universe);
        const QPair<QString, quint64> now = padDevice(universe);
        // An id that was not known, or a pad merely gone quiet: nothing to conclude.
        if (was.second == 0 || was == now)
        {
            m_padDevices.insert(universe, now);
            continue;
        }
        /* Another device behind this patch now. What the old one read and
           was not delivered yet goes out first, in order -- its stop press
           counts -- then the pad is lost (board Q253's fourth review). */
        if (InputPatch *ip = universe < iom->universesCount() ? iom->inputPatch(universe) : nullptr)
            ip->deliverNow();
        m_padDevices.insert(universe, now);
        padLost(universe);
    }
    // Delivered with the roles they were read with; now as the devices are.
    forgetRoles(UINT_MAX);
}

bool ProgrammerController::downOnTwinLine(quint32 universe, int role) const
{
    if (m_padRun == nullptr)
        return false;
    for (auto it = m_seenDown.constBegin(); it != m_seenDown.constEnd(); ++it)
        if (it.key() != universe && it.value().contains(role) && m_padRun->sameController(it.key(), universe))
            return true;
    return false;
}

quint32 ProgrammerController::twinLineOf(const QString &identity, quint32 except) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr || identity.isEmpty() || ControllerJobs::isNameOnly(identity))
        return 0xFFFFFFFF;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (u != except && ip != nullptr && ip->isPatched() && isPadUniverse(u)
            && m_controllerJobs->identityOfUniverse(u) == identity)
            return u;
    }
    return 0xFFFFFFFF;
}

void ProgrammerController::padLost(quint32 universe)
{
    /* As an unplug: nothing it held is held -- the chords made of it, the
       buttons seen down, the Run role's four and its stop latch, the walk's
       modifier -- an arm made on it drops (rule 3), a tool it owned runs on
       with no owner, what it pushed on the follow spot lets go. The device
       there now starts from nothing; its own readings are new input. */
    const bool owned = m_ownerUniverse == 0xFFFFFFFF
                       || (m_padRun != nullptr && m_padRun->sameController(universe, m_ownerUniverse));
    m_heldRoles.pads.remove(universe);
    m_seenDown.remove(universe);
    if (owned)
    {
        m_viewChord = false;
        m_centreChord = false;
        m_stickChord = false;
        m_rsChord = false;
        m_focusLt.reset();
        m_focusLtChord = false;
    }
    if (m_padRun != nullptr)
        m_padRun->forgetPad(universe);
    /* The pad that owns the tools went (unplugged, swapped in its slot):
       the tool runs on with no owner, the next pad with the Focus job to
       press takes it (review 12, as a job taken away). Only that line of
       a pad listed twice went: the pad is still here, on its twin line,
       and keeps the tools -- its sticks stay the tool's, never the follow
       spot's beside it. */
    if (m_ownerUniverse != 0xFFFFFFFF && m_ownerUniverse == universe)
    {
        m_ownerUniverse = twinLineOf(m_ownerIdentity, universe);
        emit focusControllerChanged();
    }
    // Its pushes went with it (no release comes): the follow spot lets go.
    const bool stick = (m_panBound && m_panUniverse == universe) || (m_tiltBound && m_tiltUniverse == universe);
    if (stick || m_finePads.contains(universe) || (m_recalHeld && m_recalUniverse == universe))
        letGoOfFollowSpotInputs(universe, stick);
    if (m_padLight.isValid() || m_padLightTarget != UINT_MAX)
    {
        const QColor light = m_padLight;
        m_padLight = QColor();
        m_padLightTarget = UINT_MAX - 2;     // not known: sent again
        if (light.isValid())
            setPadLight(light);
        else
            refreshPadLight();
    }
}

void ProgrammerController::updateFollowspotJsBindings()
{
    // Followspot ties to a joystick DEVICE, not to per-effect x/y axis settings:
    // pan/tilt arrive globally through the "joystick" data channel (fed from the
    // device's HID profile), so the effect palette must not carry its own x/y
    // input bindings.  Clear any stale per-effect axis bindings so the config
    // stays minimal and device-bound.  (Generic, non-joystick effects keep
    // their own input bindings — only followspot is device-bound here.)
    for (QLCPalette *pal : m_doc->palettes())
    {
        if (!pal->isFollowSpotEffect())
            continue;
        pal->clearEffectInputBindings();
    }
}

void ProgrammerController::slotControllerInputChanged(quint32 universe, quint32 channel,
                                                       uchar value, const QString &name)
{
    /* The emergency stop first (CONTROLLER_JOBS.md 4, review 0.4.10): the
       four together, from any pad, in every state -- before any capture,
       owner, tool, job, role or Controller Test check, so nothing can
       swallow it. Swallowed itself while all four are down. */
    int role = -1;      // worked out once an event (L2), when it is needed
    /* Feedback while this is handled -- a buzz, a control's name -- is
       this pad's (review 1): it is the pad whose action it is. */
    const quint32 wasActing = m_actingUniverse;
    m_actingUniverse = universe;
    const auto acting = qScopeGuard([this, wasActing]() { m_actingUniverse = wasActing; });
    if (m_padRun != nullptr)
    {
        role = controllerRole(universe, channel);
        if (m_padRun->watchStop(universe, GamepadRole::Role(role), value))
            return;
    }
    /* Q309: a control this computer's desk has (its GO, Back, Grand
       Master, STOP) is the desk's alone -- the emergency stop above still
       reads it, nothing else on the pad does. */
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->isStaticControl(universe, channel))
        return;
    /* An Assign to Control… window is open: a press finds the control in
       its list and fires nothing -- not a pad's GO, Back, hit or tool
       either (review 053-a). The stop above still reads it. */
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        const quint64 key = (quint64(universe) << 32) | channel;
        if (m_assignGate.listening()
            && !m_assignGate.pass(key, value, iom->controlKind(universe, channel), name))
            return;
        if (!m_assignGate.listening())
            m_assignGate.pass(key, value);
    }
    if (m_capturingPan)
    {
        // Bound by hand: what the old binding left pushed goes (H2).
        letGoOfFollowSpotInputs(UINT_MAX, true);
        m_panUniverse = universe;
        m_panChannel  = channel;
        m_panBound    = true;
        m_capturingPan = false;
        if (m_padRun != nullptr && !PadRun::padRunSupported() && isPadUniverse(universe))
            m_padRun->tellRefused(PadRun::notSupportedText());   // bound, but a pad's stick does nothing where it is turned off
        updateFollowspotJsBindings();
        emit axisBindingChanged();
        return;
    }
    if (m_capturingTilt)
    {
        letGoOfFollowSpotInputs(UINT_MAX, true);
        m_tiltUniverse = universe;
        m_tiltChannel  = channel;
        m_tiltBound    = true;
        m_capturingTilt = false;
        if (m_padRun != nullptr && !PadRun::padRunSupported() && isPadUniverse(universe))
            m_padRun->tellRefused(PadRun::notSupportedText());   // bound, but a pad's stick does nothing where it is turned off
        updateFollowspotJsBindings();
        emit axisBindingChanged();
        return;
    }

    // Something came in: a controller being found again after a sleep is.
    m_keepAlive->noteInput();

    /* The device behind this patch, as first known (padLost() on a
       change). Asked once a patch: a plugin that reports no ids (MIDI, OSC,
       Art-Net input) is not asked again on every value (round-5 review);
       a patch or configuration change asks again. */
    {
        const auto known = m_padDevices.constFind(universe);
        if ((known == m_padDevices.constEnd() || known->second == 0) && !m_noDeviceId.contains(universe))
        {
            const QPair<QString, quint64> now = padDevice(universe);
            m_padDevices.insert(universe, now);
            if (now.second == 0)
                m_noDeviceId.insert(universe);
        }
    }
    /* A button's release with no press seen since the pad was new (a pad
       lost and back, another device behind the patch, or held as the app
       started): the end of a hold that is not this one's -- never a click
       (View's undo, a stick click's page turn). */
    if (role < 0)
        role = controllerRole(universe, channel);
    if (role != GamepadRole::None && !GamepadRole::isAxis(GamepadRole::Role(role))
        && !GamepadRole::isTouch(GamepadRole::Role(role)))
    {
        if (value > 0)
            m_seenDown[universe].insert(role);
        else if (!m_seenDown[universe].remove(role))
            return;
    }

    /* Where it is turned off (board Q257, its follow-up; Windows until 0.7): a game controller does nothing
       but the emergency stop -- no venue focus, no walk or Quiet Refine,
       no follow spot, no tool, no profile action. Its bumpers and
       triggers still go to the Run map, which refuses the arm and the hit
       and keeps the stop (watchStop(), above); any other press is told
       why. A MIDI or OSC input is no pad and is not touched; the screen's
       own tools, by mouse or keyboard, are not either. */
    if (!PadRun::padRunSupported()
        && (role != GamepadRole::None || isPadUniverse(universe)))
    {
        const GamepadRole::Role r = GamepadRole::Role(role);
        if (r == GamepadRole::LB || r == GamepadRole::RB
            || r == GamepadRole::LeftTrigger || r == GamepadRole::RightTrigger)
        {
            if (m_padRun != nullptr)
                m_padRun->handle(universe, r, value);
        }
        else if (value > 0 && !GamepadRole::isAxis(r) && !GamepadRole::isTouch(r) && m_padRun != nullptr)
            m_padRun->tellRefused(PadRun::notSupportedText());
        return;
    }

    if (routeFocusInput(universe, channel, value, role))
        return;

    const float norm = value / 255.0f;

    // Trace every event so we can see incoming u/ch vs bound u/ch.
    // One-shot per (universe, channel) pair to avoid 50Hz flood.
    {
        static QSet<quint64> seen;
        const quint64 key = ((quint64)universe << 32) | channel;
        if (!seen.contains(key))
        {
            seen.insert(key);
            qDebug() << "[Input] first event: u=" << universe << "ch=" << channel
                        << "val=" << value
                        << " | panBound=" << m_panBound
                        << "(u=" << m_panUniverse << "ch=" << m_panChannel << ")"
                        << " | tiltBound=" << m_tiltBound
                        << "(u=" << m_tiltUniverse << "ch=" << m_tiltChannel << ")"
                        << " | mode=" << (m_doc->mode() == Doc::Design ? "Design" : "Operate");
        }
    }

    /* A stick bound to a pad without the Follow spot job (by hand, or the
       job taken away) moves nothing (CONTROLLER_JOBS.md 7). */
    if (((m_panBound && universe == m_panUniverse && channel == m_panChannel)
         || (m_tiltBound && universe == m_tiltUniverse && channel == m_tiltChannel))
        && !m_controllerJobs->has(universe, ControllerJobs::FollowSpot))
        return;

    // Input events only update the latest stick value; the 50 Hz timer
    // (m_designJoyTimer → applyDesignJoystick) integrates it continuously so a
    // held stick keeps moving at a rate set by its deflection.
    if (m_panBound && universe == m_panUniverse && channel == m_panChannel)
    {
        takeSpotStick(true, norm);
        return;
    }
    if (m_tiltBound && universe == m_tiltUniverse && channel == m_tiltChannel)
    {
        takeSpotStick(false, norm);
        return;
    }

    /* Button action dispatch: only on press (value > 0). A control the
     * Control Map fires something with is that, not also a profile's
     * button action. */
    if (value > 0 && m_doc->inputOutputMap() && !m_doc->controlMap()->isBound(universe, channel))
    {
        InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
        if (ip && ip->plugin())
        {
            const QString action = ip->plugin()->inputButtonAction(ip->input(),
                                                                   ip->deviceChannel(channel));
            // A follow spot action is the Follow spot job's (CONTROLLER_JOBS.md 7).
            if (action.startsWith(QLatin1String("followspot"))
                && !m_controllerJobs->has(universe, ControllerJobs::FollowSpot))
                tellOperator(tr("This controller doesn't run the follow spot."),
                             ControllerScheme::ConfirmPriority);
            else if (!action.isEmpty())
                emit buttonActionTriggered(action);
        }
    }
}

int ProgrammerController::liveControllerRole(quint32 universe, quint32 channel) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr)
        return GamepadRole::None;
    // The show's channel is the live pad's own (a controller slot may move them).
    const quint32 device = ip->deviceChannel(channel);
    return GamepadRole::fromProfile(ip->plugin()->inputChannelRole(ip->input(), device),
                                    ip->plugin()->inputChannelName(ip->input(), device));
}

void ProgrammerController::learnRoles(quint32 universe) const
{
    /* Every control's role while the device behind the patch is known: a
       value it read and that is delivered after its plugin dropped it (an
       unplug, another model shifted onto its line) is read with ITS layout
       -- a stop press is still a stop press, never another pad's GO
       (round-6 review). Learnt again when the patch, the device or the
       plugin's configuration changes (after what was read is delivered). */
    QVector<int> &roles = m_roleMaps[universe];
    roles.resize(kRoleMapChannels);
    for (quint32 ch = 0; ch < kRoleMapChannels; ++ch)
        roles[int(ch)] = liveControllerRole(universe, ch);
}

void ProgrammerController::forgetRoles(quint32 universe)
{
    /* Learnt again at once, from the device there now (round-7 review): a
       value read meanwhile and delivered after that device went is read
       with its roles, not the next device's. */
    const QList<quint32> which = universe == UINT_MAX ? m_roleMaps.keys() : QList<quint32>{ universe };
    for (quint32 u : which)
        learnRoles(u);
}

int ProgrammerController::controllerRole(quint32 universe, quint32 channel) const
{
    if (channel >= kRoleMapChannels)
        return liveControllerRole(universe, channel);
    auto it = m_roleMaps.constFind(universe);
    if (it == m_roleMaps.constEnd())
    {
        learnRoles(universe);
        it = m_roleMaps.constFind(universe);
    }
    return it->at(int(channel));
}

ProgrammerController::FocusController ProgrammerController::focusController(quint32 only) const
{
    /* Controls numbered past this are not a gamepad's: HID channels are
       the axes, then the buttons, and no profile goes near it. */
    const quint32 kMaxChannel = 128;

    FocusController best;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return best;
    int bestScore = 0;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        if (only != UINT_MAX && u != only)
            continue;
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
            continue;
        QLCIOPlugin *plugin = ip->plugin();
        FocusController c;
        c.universe = u;
        c.name = ip->inputName();
        c.profile = ip->hidProfileName();
        int used = 0;
        for (quint32 ch = 0; ch < kMaxChannel; ++ch)
        {
            const QString name = plugin->inputChannelName(ip->input(), ch);
            const GamepadRole::Role role =
                GamepadRole::fromProfile(plugin->inputChannelRole(ip->input(), ch), name);
            if (role == GamepadRole::None || c.controls.contains(role))
                continue;
            c.controls.insert(role, name);
            if (FocusSession::controlFor(role) != FocusSession::NoControl
                || role == GamepadRole::LeftX || role == GamepadRole::LeftY
                || role == GamepadRole::RightX || role == GamepadRole::RightY)
                ++used;
        }
        /* The follow spot's stick bound by hand is the left stick here,
           named or not. (One found on the pad is its own left stick, or
           slot, already counted -- or gone with the pad.) */
        if (m_panBound && !m_boundFromProfile && m_panUniverse == u && !c.controls.contains(GamepadRole::LeftX))
        {
            c.controls.insert(GamepadRole::LeftX,
                              plugin->inputChannelName(ip->input(), ip->deviceChannel(m_panChannel)));
            ++used;
        }
        if (m_tiltBound && !m_boundFromProfile && m_tiltUniverse == u && !c.controls.contains(GamepadRole::LeftY))
        {
            c.controls.insert(GamepadRole::LeftY,
                              plugin->inputChannelName(ip->input(), ip->deviceChannel(m_tiltChannel)));
            ++used;
        }
        if (used == 0)
            continue;
        const QString kind = plugin->inputDeviceKind(ip->input());
        c.family = kind.isEmpty() ? PadNames::guess(c.profile, c.name, c.controls)
                                  : PadNames::familyFrom(kind);
        // Most of what Focus mode uses wins; the follow spot's breaks a tie.
        // The pad that owns the tools (Q135) is the one, though.
        /* A pad with the Focus job before one without (CONTROLLER_JOBS.md
           8): the focus tools never read, name or wait for a pad that
           cannot work them while one that can is here. */
        const bool focusJob = m_controllerJobs == nullptr || m_controllerJobs->has(u, ControllerJobs::Focus);
        const int score = used * 2 + ((m_panBound && m_panUniverse == u) ? 1 : 0)
                          + (focusJob ? 500 : 0) + (u == m_ownerUniverse ? 1000 : 0);
        if (score > bestScore)
        {
            bestScore = score;
            best = c;
            best.present = true;
            best.problem = plugin->inputProblem(ip->input());
        }
    }
    return best;
}

PadNames::Family ProgrammerController::padFamily() const
{
    // The pad whose action it is names its own controls (review 1).
    const quint32 u = feedbackPad();
    if (u != UINT_MAX)
    {
        const FocusController own = focusController(u);
        if (own.present)
            return own.family;
    }
    const FocusController fc = focusController();
    return fc.present ? fc.family : PadNames::Xbox;
}

bool ProgrammerController::isControllerRoleHeld(int role) const
{
    for (auto it = m_heldRoles.pads.constBegin(); it != m_heldRoles.pads.constEnd(); ++it)
        if (it.value().contains(role))
            return true;
    return false;
}

QString ProgrammerController::padText(const QString &text) const
{
    return PadNames::expand(text, padFamily());
}

void ProgrammerController::refreshPadFamily()
{
    const PadNames::Family family = padFamily();
    m_focusSession->setPadFamily(family);
    m_refineSession->setPadFamily(family);
}

void ProgrammerController::applyTouch()
{
    const TouchpadGesture::Motion m = m_touch.take();
    if (m.kind == TouchpadGesture::NoMotion || m_holding)
        return;
    const bool refine = m_refineSession->isActive();
    // Walking, one finger swipes (Q199); to aim, hold LB.
    if (refine && m.kind == TouchpadGesture::Drag && m_padRun->isEnabled()
        && m_padRun->isWalking() && !m_padRun->isModifierHeld())
        return;
    if (!refine && m_focusSession->inputDevice() == FocusSession::KeyboardInput)
        return;
    /* Carried until a step is big enough to send: the tools hold offsets
       to hundredths of a degree, a beam to tenths, focus to hundredths
       (Refine: whole DMX steps). */
    auto carry = [this](int i, float d, float unit) {
        m_touchCarry[i] += d;
        const float step = float(qRound(double(m_touchCarry[i] / unit))) * unit;
        m_touchCarry[i] -= step;
        return step;
    };
    if (m.kind == TouchpadGesture::Drag)
    {
        m_touchAxis = 0;
        // Right is more pan; up the pad (dy < 0) is more tilt, as a stick.
        const float scale = touchDegrees() * m_joystickSensitivity;
        const float dPan = carry(0, m.dx * scale, 0.01f);
        const float dTilt = carry(1, -m.dy * scale, 0.01f);
        if (dPan == 0.0f && dTilt == 0.0f)
            return;
        if (refine)
            m_refineSession->nudgePosition(dPan, dTilt);
        else
            m_focusSession->nudge(dPan, dTilt);
        return;
    }
    // Two fingers: up/down zooms, left/right focuses -- whichever moved first.
    if (m.started || m_touchAxis == 0)
    {
        m_touchAxis = qAbs(m.dy) >= qAbs(m.dx) ? 1 : 2;
        m_touchCarry[2] = m_touchCarry[3] = 0.0f;
        /* The crew's word, once a gesture (Q140), where the light has it:
           up is in ("Spot down."), right is sharper, as the D-pad. */
        const ControllerScheme::Verb verb = m_touchAxis == 1
            ? (m.dy < 0.0f ? ControllerScheme::ZoomNarrower : ControllerScheme::ZoomWider)
            : (m.dx > 0.0f ? ControllerScheme::FocusFarther : ControllerScheme::FocusNearer);
        bool has = true;
        if (!refine)
        {
            const quint32 fid = m_focusSession->currentFixture();
            double deg = 0.0, lo = 0.0, hi = 0.0, level = 0.0;
            has = m_touchAxis == 1 ? m_focusSession->beamAngle(fid, deg, lo, hi)
                                   : m_focusSession->focusLevel(fid, level);
        }
        if (has)
            tellOperator(ControllerScheme::crewWord(verb), ControllerScheme::WherePriority);
    }
    if (m_touchAxis == 1)
    {
        const float d = carry(2, m.dy * touchBeamDegrees(), 0.1f);
        if (d != 0.0f)
            refine ? void(m_refineSession->nudgeZoom(d)) : m_focusSession->nudgeBeam(d);
    }
    else
    {
        if (refine)
        {
            const float d = carry(3, m.dx * touchFocusSpan() * 255.0f, 1.0f);
            if (d != 0.0f)
                m_refineSession->nudgeFocus(int(d));
        }
        else
        {
            const float d = carry(3, m.dx * touchFocusSpan(), 0.01f);
            if (d != 0.0f)
                m_focusSession->nudgeFocus(d);
        }
    }
}

void ProgrammerController::centreSticks(quint32 universe)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr && universe < iom->universesCount() ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr || !ip->plugin()->centreInputSticks(ip->input()))
    {
        tellOperator(tr("This controller's sticks can't be centred here."), ControllerScheme::ConfirmPriority);
        return;
    }
    tellOperator(tr("Centring the sticks: let go of them."), ControllerScheme::ConfirmPriority);
}

int ProgrammerController::padRole(quint32 universe, quint32 channel) const
{
    if (!isPadUniverse(universe))
        return GamepadRole::None;
    // Asked live: a Learn's question never fills the input path's role cache.
    return liveControllerRole(universe, channel);
}

PadNames::Family ProgrammerController::padFamilyOf(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip != nullptr && ip->plugin() != nullptr)
    {
        const QString kind = ip->plugin()->inputDeviceKind(ip->input());
        if (!kind.isEmpty())
            return PadNames::familyFrom(kind);
    }
    const FocusController c = focusController(universe);
    return c.present ? c.family : PadNames::Xbox;
}

bool ProgrammerController::isPadUniverse(quint32 universe) const
{
    // A game controller's input: a HID profile, a pad kind, or any gamepad role.
    InputOutputMap *iom = m_doc->inputOutputMap();
    // No input universe there (a computer key's, the pad's RT trigger's): no lookup, no warning.
    InputPatch *ip = iom != nullptr && universe < iom->universesCount() ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr)
        return false;
    if (!ip->hidProfileName().isEmpty() || !ip->plugin()->inputDeviceKind(ip->input()).isEmpty())
        return true;
    for (quint32 ch = 0; ch < 128; ++ch)
        if (!ip->plugin()->inputChannelRole(ip->input(), ch).isEmpty())
            return true;
    return false;
}

bool ProgrammerController::routeFocusInput(quint32 universe, quint32 channel, uchar value, int knownRole)
{
    const float norm = value / 255.0f;
    const bool refine = m_refineSession->isActive();
    const bool active = m_focusSession->isActive() || refine;
    const bool isPan = m_panBound && universe == m_panUniverse && channel == m_panChannel;
    const bool isTilt = m_tiltBound && universe == m_tiltUniverse && channel == m_tiltChannel;
    /* The bound pan/tilt pair is the follow spot's stick: when Focus mode is
       off it stays theirs, untouched by any of this. */
    if (!active && (isPan || isTilt) && !boardAims(universe))
        return false;

    const GamepadRole::Role role = GamepadRole::Role(knownRole >= 0 ? knownRole : controllerRole(universe, channel));
    // What this pad holds (its chords are its own).
    m_heldRoles.pad = universe;
    /* The touchpad's swipes (Q199): kept here, read on the tick. A swipe
       walks the show, so only a pad with the Focus job's (CONTROLLER_JOBS.md 8). */
    const bool beside = m_padRun->isBesideTool(universe);
    const bool swipes = m_controllerJobs->has(universe, ControllerJobs::Focus) && !beside;
    /* Beside another pad's focus or walk a swipe is a press like the
       others: refused, said (second review 5). */
    if (beside && role == GamepadRole::TouchDown && value > 0)
        m_padRun->tellRefused(m_padRun->isBesideFocus(universe) ? m_padRun->focusBesideText()
                                                                : m_padRun->walkBesideText());
    if (GamepadRole::isTouch(role) && swipes)
        m_padRun->touchValue(role, norm, universe);
    else if (role == GamepadRole::TouchClick && swipes)
        m_padRun->touchClick(value > 0);
    /* The Controller Test is open and no tool has the pad: its buttons and
       triggers are being tried, so they do nothing here -- no GO, no hit,
       no profile action, no role chord, no focus-call start. That is every
       control of a game controller, a button with no gamepad role too (a
       DualSense's mute, an Edge paddle, a Deck grip: its profile action).
       The sticks stay the follow spot's. A button let go meanwhile is let
       go here too. */
    if (!active && m_padRun->isTesting() && !GamepadRole::isTouch(role)
        && role != GamepadRole::LeftX && role != GamepadRole::LeftY
        && role != GamepadRole::RightX && role != GamepadRole::RightY
        && (role != GamepadRole::None || isPadUniverse(universe)))
    {
        if (role != GamepadRole::None && !GamepadRole::isAxis(role) && value == 0)
            m_heldRoles.remove(role);
        return true;
    }
    /* What is held, kept before any early return (review 10): a View let
       go while another pad has the focus is let go, so a later Menu is
       never View + Menu. (Pressed, the chord checks below read it.) */
    if (role != GamepadRole::None && !GamepadRole::isAxis(role) && !GamepadRole::isTouch(role))
    {
        if (value > 0)
            m_heldRoles.insert(role);
        else
            m_heldRoles.remove(role);
    }
    if (role == GamepadRole::None && !active)
        return false;
    /* A board inside a layer (X-Touch ▼): the sticks aim its picked light,
       or the whole layer, as Focus this cue's do (the left stick coarse,
       the right fine); boardAimTick() moves it. Kept until the board
       leaves the layer, so a stick held through a pick does not jump. */
    if (!active && (isPan || isTilt || role == GamepadRole::LeftX || role == GamepadRole::LeftY
                    || role == GamepadRole::RightX || role == GamepadRole::RightY)
        && boardAims(universe))
    {
        const bool fine = role == GamepadRole::RightX || role == GamepadRole::RightY;
        const bool y = isTilt || role == GamepadRole::LeftY || role == GamepadRole::RightY;
        m_boardStick[fine ? 1 : 0][y ? 1 : 0] = qBound(0.0f, norm, 1.0f);
        return true;
    }
    /* Board Q253: the follow spot beside a tool. A pad with the Follow
       spot job that is not the tool's keeps steering the spot -- its
       bound stick, fine stick, D-pad speed and size, the facing push --
       unless the tool works on the spot's own lights: then it holds, what
       the pad sends moves nothing, and its status says why. The tool's
       own pad (the same pad with both jobs) is the tool's, as before. */
    if (active)
    {
        syncSpotToolPad();
        const bool spotControl = isPan || isTilt || role == GamepadRole::RightX || role == GamepadRole::RightY
                                 || role == GamepadRole::DpadUp || role == GamepadRole::DpadDown
                                 || role == GamepadRole::DpadLeft || role == GamepadRole::DpadRight
                                 || role == GamepadRole::LS;
        if (spotControl && m_followStatus.state != FollowSpotStatus::Off && !isToolsPad(universe)
            && m_controllerJobs->has(universe, ControllerJobs::FollowSpot))
        {
            syncSpotHold(toolOnSpotLights(m_followStatus.sceneId, m_followStatus.targetId, false));
            if (!m_spotHeldBy.isEmpty())
            {
                noteSpotAxis(universe, int(role), isPan, isTilt, norm);
                return true;
            }
            if (isPan || isTilt)
            {
                takeSpotStick(isPan, norm);
                return true;
            }
            if (followSpotTakes(universe, channel, int(role), value))
                return true;
        }
        // A follow spot stick the spot did not take: latched while deflected.
        if (isPan || isTilt || role == GamepadRole::RightX || role == GamepadRole::RightY)
            noteSpotAxis(universe, int(role), isPan, isTilt, norm);
    }
    /* Another pad's venue focus in the Run role (board Q250): this pad's
       buttons and triggers are the Run map's, which plays nothing until
       the focus ends and says so (the runner keeps its arm) -- never the
       focus tool's, never "doesn't do focus" for a GO. Its sticks stay as
       a tool leaves them. */
    if (active && m_padRun->isBesideTool(universe) && role != GamepadRole::None
        && !GamepadRole::isTouch(role) && !isPan && !isTilt
        && role != GamepadRole::LeftX && role != GamepadRole::LeftY
        && role != GamepadRole::RightX && role != GamepadRole::RightY)
    {
        m_padRun->handle(universe, role, value);
        return true;
    }
    /* Its jobs (CONTROLLER_JOBS.md 8): a pad without Focus works no tool
       -- Quick focus, Venue focus, Focus this cue -- its presses are told
       so and go nowhere (the stop, above, is every pad's). */
    if (active && !m_controllerJobs->has(universe, ControllerJobs::Focus))
    {
        if (value > 0 && role != GamepadRole::None && !GamepadRole::isAxis(role)
            && !GamepadRole::isTouch(role) && !isPan && !isTilt)
            tellOperator(PadRun::noFocusText(), ControllerScheme::ConfirmPriority);
        return true;
    }
    /* A follow spot on and no tool: the right stick is its fine stick, the
       D-pad's Up and Down its speed step, Left and Right its beam size
       (before the Run map, which has no use for them and would swallow
       them). */
    // RT held, armed for the hits: the D-pad is theirs (PadRun::takesHitButton()).
    if (!active && !isPan && !isTilt && !m_padRun->takesHitButton(universe, role, value)
        && followSpotTakes(universe, channel, int(role), value))
        return true;

    /* Board Q135, two pads: the first to press Start (a tool started on the
       laptop: any button) owns it; another is ignored, and told so. */
    if ((active || m_focusCallCue->isArmed()) && (role != GamepadRole::None || isPan || isTilt))
    {
        const bool press = value > 0 && !GamepadRole::isAxis(role) && !GamepadRole::isTouch(role)
                           && !isPan && !isTilt;
        if (m_ownerUniverse == 0xFFFFFFFF)
        {
            /* In the Run role the pad that starts the calls (LT + Menu:
               PadRun::startFocus()) claims it there: a Menu alone claims
               nothing. */
            if (press && m_controllerJobs->has(universe, ControllerJobs::Focus)
                && (active || (role == FocusCallCue::startRole() && !m_padRun->isEnabled())))
            {
                m_ownerUniverse = universe;
                m_ownerIdentity = m_controllerJobs->identityOfUniverse(universe);
                emit focusControllerChanged();     // the panels name it
            }
        }
        else if (!m_padRun->sameController(universe, m_ownerUniverse))
        {
            if (press)
                warnOperator(tr("Another controller is in use."));
            return true;
        }
    }

    /* One pad listed twice (one identity on two universes) sends each
       press on both lines. The tools and the walk keep one state for the
       whole pad (PadRun::handleWalk() reads only its triggers a line
       apart), so the pad's press is
       the first line's and its copy is nothing -- one Menu started the walk
       on one line and stopped it on the other. While a tool has the pad
       its release is the last line's to let go (one View, one undo). In
       the Run map PadRun reads LB and RB a line apart (padHeld(), the arm
       chord, the stop) and acts on no release: only the other presses'
       copies go here -- a press that stopped the walk on one line starts
       no walk on the other. */
    if (role != GamepadRole::None && !GamepadRole::isAxis(role) && !GamepadRole::isTouch(role)
        && (active || (role != GamepadRole::LB && role != GamepadRole::RB))
        && (value > 0 || active) && downOnTwinLine(universe, int(role)))
        return true;

    if (!GamepadRole::isAxis(role) && !GamepadRole::isTouch(role) && role != GamepadRole::None)
    {
        if (value > 0)
        {
            // Anything pressed with View held makes a chord: View then does not undo.
            if (role != GamepadRole::Back && m_heldRoles.contains(GamepadRole::Back))
                m_viewChord = true;
            m_heldRoles.insert(role);
            // Anything but View and Menu during their hold: no role chord.
            if (role != GamepadRole::Back && role != GamepadRole::Start)
                m_padRun->roleChordCancel();
        }
        else
            m_heldRoles.remove(role);
        /* View + LS (Create + L3 on a PlayStation pad): Centre Sticks -- a
           worn stick that does not come back to the middle is taken as
           resting where it rests. In every tool and role, Design or
           Operate: it moves nothing. LS's release is then its own. */
        if (role == GamepadRole::LS && value > 0 && m_heldRoles.contains(GamepadRole::Back))
        {
            m_viewChord = true;
            m_centreChord = true;
            centreSticks(universe);
            return true;
        }
        if (role == GamepadRole::LS && value == 0 && m_centreChord)
        {
            m_centreChord = false;
            return true;
        }
        /* The Run role, a venue focus begun (PadRun rule 6): Menu is the
           focus's way out with LT held, and nothing else -- never the
           tool's own Leave on one button, nor the role chord with View. */
        if (role == FocusCallCue::startRole() && m_padRun->isFocusing())
        {
            if (value > 0)
            {
                // LT held: the chord, not a step back on LT's release.
                if (m_focusLt.isDown())
                    m_focusLtChord = true;
                m_padRun->focusMenu(universe);
            }
            return true;
        }
        /* A focus-call cue armed: Start (Menu) begins the calls -- in the
           Tools role; in the Run role it is PadRun's (armed, LT + Menu). */
        if (!active && value > 0 && role == FocusCallCue::startRole() && m_focusCallCue->isArmed()
            && !m_padRun->isEnabled() && !m_heldRoles.contains(GamepadRole::Back))
        {
            if (!m_controllerJobs->has(universe, ControllerJobs::Focus))
                tellOperator(PadRun::noFocusText(), ControllerScheme::ConfirmPriority);
            else if (!m_focusCallCue->start())
                releaseControllerSoon();    // refused: the cue waits, owned by none
            return true;
        }
        /* "Still at <venue>?" asked (Menu began the calls): A held answers
           yes, same room (board Q230, reversing Q129's laptop-only); a tap
           does nothing, and no is the laptop's. Whatever the role. */
        if (!active && role == GamepadRole::A && m_focusCallCue->asksStill()
            && (m_ownerUniverse == 0xFFFFFFFF || m_padRun->sameController(universe, m_ownerUniverse))
            && m_controllerJobs->has(universe, ControllerJobs::Focus))
        {
            if (value > 0)
                m_holdVenueA.press();
            else if (m_holdVenueA.release())
                tellOperator(padText(tr("Hold {A} to say yes, same room.")), ControllerScheme::ConfirmPriority);
            return true;
        }
        /* View + Menu together. In Tools a tap (let go before the hold's
           time), on its release, asks for Focus mode as it always did.
           Held, nothing switches (board Q251: the hold put a wired
           PlayStation clone into its Xbox mode, off USB mid-show): Run /
           Tools is the computer's, and the hold says so. Neither does
           anything on its own before that, so a brush of both is nothing. */
        if (!active && (role == GamepadRole::Back || role == GamepadRole::Start))
        {
            const GamepadRole::Role other = role == GamepadRole::Back ? GamepadRole::Start : GamepadRole::Back;
            if (value > 0 && m_heldRoles.contains(other))
            {
                m_padRun->roleChordBegin();
                return true;
            }
            if (value == 0 && (m_padRun->isRoleChordPending() || m_padRun->roleChordFinished()))
            {
                const bool tap = m_padRun->roleChordEnd();
                const bool focus = m_controllerJobs->has(universe, ControllerJobs::Focus);
                if (tap && !m_padRun->isEnabled())
                {
                    if (focus)
                        emit focusModeRequested();
                    else
                        tellOperator(PadRun::noFocusText(), ControllerScheme::ConfirmPriority);
                }
                /* A tap in Run: nothing, as ever -- but a pad without Run
                   cues and with Focus is told where its Focus mode is. */
                else if (tap && focus && !m_controllerJobs->has(universe, ControllerJobs::RunCues))
                    m_padRun->tellRefused(tr("Focus mode is in the Tools role. %1.").arg(PadRun::roleSwitchText()));
                return true;
            }
        }
    }
    /* A board inside a layer: A keeps the aim in the cue (the board's
       ENTER), B lets the changes go -- while the pad is not armed to run
       cues (armed, they are the Run map's). */
    if (!active && (role == GamepadRole::A || role == GamepadRole::B) && !m_padRun->isArmed()
        && boardAims(universe))
    {
        if (value > 0)
        {
            if (role == GamepadRole::A)
            {
                // Its own line says what it kept ("Recorded ..."); a refusal is said here.
                QString why;
                if (!m_boardCueEdit->record(&why) && !why.isEmpty())
                    tellOperator(why, ControllerScheme::ConfirmPriority);
            }
            else
                m_boardCueEdit->drop();     // says what it let go
        }
        return true;
    }
    /* The Run role (0.4): while no tool has the pad, its buttons and
       triggers are the Run map's -- and nothing else's, so a profile's
       button action never fires beside a GO. A tool started on the laptop
       takes the pad until it ends. */
    if (!active && !isPan && !isTilt && m_padRun->handle(universe, role, value))
        return true;
    // Not another pad's venue focus or walk: the runner keeps its arm (Q250, Q252).
    if (active && m_padRun->isArmed() && !m_padRun->isFocusing() && !m_padRun->isWalking())
        m_padRun->reset();
    if (!active)
        return false;

    /* On the keyboard the controller is ignored -- but still kept from the
       follow spot and the rest -- so a resting stick cannot drift a head. */
    if (!refine && m_focusSession->inputDevice() == FocusSession::KeyboardInput)
        return true;

    // What the panel lights: the stick by its role even when it is only bound.
    const GamepadRole::Role shown = isPan ? GamepadRole::LeftX
                                  : isTilt ? GamepadRole::LeftY : role;
    if (shown != GamepadRole::None && (!GamepadRole::isTouch(shown) || shown == GamepadRole::TouchDown
                                       || shown == GamepadRole::Touch2Down))
        emit focusControllerInput(int(shown), GamepadRole::isAxis(shown) ? norm
                                                                        : (value > 0 ? 1.0f : 0.0f));

    /* Both stick clicks (Q140): the freeze chord. The second click down,
       with the other held, holds every light (or releases them); neither
       click then does its own thing on release. */
    if ((role == GamepadRole::LS || role == GamepadRole::RS) && value > 0
        && m_heldRoles.contains(role == GamepadRole::LS ? GamepadRole::RS : GamepadRole::LS))
    {
        m_stickChord = true;
        m_sayHold.reset();
        toggleHolding();
        return true;
    }
    if ((role == GamepadRole::LS || role == GamepadRole::RS) && value == 0 && m_stickChord)
    {
        if (!m_heldRoles.contains(GamepadRole::LS) && !m_heldRoles.contains(GamepadRole::RS))
            m_stickChord = false;
        if (role == GamepadRole::RS)
            m_sayHold.reset();
        return true;
    }
    // Holding: nothing on the controller moves anything until released.
    if (m_holding)
        return true;
    /* The touchpad (Q170): kept as it comes, read on the controller tick
       (applyTouch()); its click says the light (verbFor(), below). */
    if (GamepadRole::isTouch(role))
    {
        m_touch.setValue(role, norm);
        return true;
    }
    if (role == GamepadRole::TouchClick)
        m_touch.setClick(value > 0);
    /* LS acts on its release (so both clicks can make the freeze chord
       without LS's page turning first). */
    if (role == GamepadRole::LS)
    {
        if (value == 0)
        {
            if (refine)
            {
                m_refineSession->press(ControllerScheme::Alternate, true);
                m_refineSession->press(ControllerScheme::Alternate, false);
            }
            else
            {
                m_focusSession->press(FocusSession::ToggleReference, true);
                m_focusSession->press(FocusSession::ToggleReference, false);
            }
        }
        return true;
    }
    /* View + X (Q140): mark the light being worked dead in the venue, or
       not dead again (the focus tools; Refine says where it is done). */
    if (role == GamepadRole::X && value > 0 && m_heldRoles.contains(GamepadRole::Back))
    {
        m_viewChord = true;
        if (refine)
            tellOperator(tr("Dead lights are marked in the focus calls."), ControllerScheme::ConfirmPriority);
        else
            m_focusSession->toggleDead();
        return true;
    }
    /* Walking the show (Q192): View solos, so View + B is the undo. */
    if (refine && role == GamepadRole::B && value > 0 && m_heldRoles.contains(GamepadRole::Back)
        && m_padRun->isWalking())
    {
        m_viewChord = true;
        m_refineSession->apply(ControllerScheme::Undo);
        return true;
    }
    /* A and B held (Q126): the press does its own thing below; held to
       holdFor(), save all / back to the last save (heldTick()). */
    if (role == GamepadRole::A)
        value > 0 ? m_holdA.press() : void(m_holdA.release());
    else if (role == GamepadRole::B)
        value > 0 ? m_holdB.press() : void(m_holdB.release());

    /* Both bumpers (Q126): the second one down, with the first held, jumps
       to the next unsaved light (Refine: the next pending change). */
    if ((role == GamepadRole::LB || role == GamepadRole::RB) && value > 0
        && m_heldRoles.contains(role == GamepadRole::LB ? GamepadRole::RB : GamepadRole::LB))
    {
        // From where the first bumper of the pair stepped from.
        if (refine)
        {
            m_padRun->bumperChord();    // walking: LB was not a tap
            m_refineSession->nextPending();
        }
        else
            m_focusSession->nextUnsaved(m_bumperFrom);
        return true;
    }
    if ((role == GamepadRole::LB || role == GamepadRole::RB) && value > 0 && !refine)
        m_bumperFrom = m_focusSession->currentFixture();

    /* RS, in every tool: a tap says the light, a hold (the controller
       tick, LongPress::holdFor()) changes the feedback. */
    /* View (Back) is the same in every tool (the gaps review): it undoes on
       its RELEASE, unless another control was pressed while it was held --
       View + A (Refine: keep at the source), View + RS (how many are not
       saved). */
    if (role == GamepadRole::Back)
    {
        if (value > 0)
            m_viewChord = false;
        else if (!m_viewChord)
        {
            // Walking the show (Q192): View solos the layer; View + B undoes.
            if (refine && m_padRun->isWalking())
                m_padRun->setSolo(!m_padRun->isSolo());
            else if (refine)
                m_refineSession->apply(ControllerScheme::Undo);
            else
                m_focusSession->apply(FocusSession::UndoSave);
        }
        // A walk's follow waits for a View chord to be let go: it may go now.
        if (value == 0 && refine && m_padRun->isWalking())
            m_padRun->queueFollow();
        return true;
    }
    if (role == GamepadRole::RS && value > 0 && m_heldRoles.contains(GamepadRole::Back))
    {
        // View + RS: "2 not saved." -- asked for, so said whatever the feedback.
        m_viewChord = true;
        m_rsChord = true;
        emit operatorAnnounce(refine ? m_refineSession->pendingCountPhrase()
                                     : m_focusSession->unsavedCountPhrase(),
                              ControllerScheme::ConfirmPriority);
        return true;
    }
    if (role == GamepadRole::RS && value == 0 && m_rsChord)
    {
        m_rsChord = false;
        return true;
    }
    if (role == GamepadRole::RS)
    {
        if (value > 0)
            m_sayHold.press();
        else if (m_sayHold.release())
        {
            if (refine)
                m_refineSession->whereAmI();
            else
                m_focusSession->whereAmI();
        }
        return true;
    }

    // Refine: the same controller on the cue's own values (ControllerScheme).
    if (refine)
    {
        /* Walking the show (Q192): its own map for the triggers (cues),
           the bumpers (layers), Y (scope / hold: tag) and Menu (stop). */
        if (m_padRun->handleWalk(role, value, universe))
            return true;
        if (isPan || role == GamepadRole::LeftX)
            m_toolPanNorm = norm;
        else if (isTilt || role == GamepadRole::LeftY)
            m_toolTiltNorm = norm;
        else if (role == GamepadRole::RightX)
            m_toolFineX = norm;
        else if (role == GamepadRole::RightY)
            m_toolFineY = norm;
        else if (role == GamepadRole::LeftTrigger || role == GamepadRole::RightTrigger)
            m_refineSession->setTrigger(role == GamepadRole::LeftTrigger ? 0 : 1, norm);
        /* View + A (board Q118): keep at the source cue (View itself is
           handled above, on its release). */
        else if (role == GamepadRole::A && value > 0 && m_heldRoles.contains(GamepadRole::Back))
        {
            m_viewChord = true;
            m_refineSession->keepAtSource();
        }
        else if (ControllerScheme::verbFor(role) != ControllerScheme::NoVerb)
        {
            // Down applies (a held D-pad arm repeats); up stops it.
            m_refineSession->press(ControllerScheme::verbFor(role), value > 0);
        }
        m_refineSession->setStick(RefineSession::Coarse, m_toolPanNorm, m_toolTiltNorm);
        m_refineSession->setStick(RefineSession::Fine, m_toolFineX, m_toolFineY);
        return true;
    }

    // Focus mode owns the controller: everything stops here.
    /* FOCUS (PadRun rule 6): LT is also the safety of LT + Menu, which
       ends the focus -- so its step back goes on the release, and only
       when Menu was not pressed with it. The Tools role steps on the
       press, as it always has; RT is unchanged. */
    if (role == GamepadRole::LeftTrigger && m_padRun->isFocusing())
    {
        const bool was = m_focusLt.isDown();
        if (m_focusLt.update(qBound(0.0f, norm, 1.0f)))
            m_focusLtChord = m_heldRoles.contains(FocusCallCue::startRole());
        else if (was && !m_focusLt.isDown())
        {
            if (!m_focusLtChord && !m_heldRoles.contains(FocusCallCue::startRole()))
                m_focusSession->apply(FocusSession::PreviousCall);
            m_focusLtChord = false;
        }
    }
    else if (role == GamepadRole::LeftTrigger || role == GamepadRole::RightTrigger)
    {
        // The triggers step the focus calls.
        m_focusSession->setTrigger(role == GamepadRole::LeftTrigger ? 0 : 1, norm);
    }
    else if (isPan || role == GamepadRole::LeftX)
    {
        m_toolPanNorm = norm;
        m_focusSession->setStick(FocusSession::Coarse, m_toolPanNorm, m_toolTiltNorm);
    }
    else if (isTilt || role == GamepadRole::LeftY)
    {
        m_toolTiltNorm = norm;
        m_focusSession->setStick(FocusSession::Coarse, m_toolPanNorm, m_toolTiltNorm);
    }
    else if (role == GamepadRole::RightX || role == GamepadRole::RightY)
    {
        (role == GamepadRole::RightX ? m_toolFineX : m_toolFineY) = norm;
        m_focusSession->setStick(FocusSession::Fine, m_toolFineX, m_toolFineY);
    }
    else if (FocusSession::controlFor(role) != FocusSession::NoControl)
    {
        // Down applies (and a D-pad arm starts repeating); up stops it.
        m_focusSession->press(FocusSession::controlFor(role), value > 0);
    }
    return true;
}

bool ProgrammerController::boardAims(quint32 universe) const
{
    if (m_doc == nullptr || m_doc->mode() != Doc::Design || m_boardCueEdit == nullptr)
        return false;
    if (m_focusSession->isActive() || m_refineSession->isActive() || m_holding)
        return false;
    // The follow spot keeps its sticks; the Controller Test is being tried.
    if (m_followStatus.state != FollowSpotStatus::Off || m_padRun->isTesting())
        return false;
    if (!isPadUniverse(universe) || !m_controllerJobs->has(universe, ControllerJobs::Focus))
        return false;
    const ControlMap *cm = m_doc->controlMap();
    return cm != nullptr && cm->transport() != nullptr && cm->transport()->aimTarget();
}

void ProgrammerController::boardAimTick(double dt)
{
    const ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    quint32 fid = 0xFFFFFFFF;
    const bool inLayer = cm != nullptr && cm->transport() != nullptr && cm->transport()->aimTarget(&fid);
    if (!inLayer || m_doc->mode() != Doc::Design)
    {
        // Out of the layer: a stick held now moves nothing when it comes back.
        for (int s = 0; s < 2; ++s)
            m_boardStick[s][0] = m_boardStick[s][1] = 0.5f;
        m_boardCarry[0] = m_boardCarry[1] = 0.0f;
        m_boardAimRefused = false;
        return;
    }
    float dPan = 0.0f, dTilt = 0.0f;
    for (int s = 0; s < 2; ++s)
    {
        const float rate = (s == 0 ? RefineSession::coarseRate() : RefineSession::fineRate())
                           * m_joystickSensitivity * float(dt);
        dPan += FocusSession::stickVelocity(m_boardStick[s][0], m_joystickDeadzone) * rate;
        // Pushed up reads low (0 = up): up is more tilt.
        dTilt -= FocusSession::stickVelocity(m_boardStick[s][1], m_joystickDeadzone) * rate;
    }
    if (dPan == 0.0f && dTilt == 0.0f)
    {
        m_boardCarry[0] = m_boardCarry[1] = 0.0f;
        m_boardAimRefused = false;
        return;
    }
    // Held to hundredths of a degree: a light touch on the fine stick is carried.
    m_boardCarry[0] += dPan;
    m_boardCarry[1] += dTilt;
    const float stepPan = float(qRound(double(m_boardCarry[0]) * 100.0) / 100.0);
    const float stepTilt = float(qRound(double(m_boardCarry[1]) * 100.0) / 100.0);
    m_boardCarry[0] -= stepPan;
    m_boardCarry[1] -= stepTilt;
    if (stepPan == 0.0f && stepTilt == 0.0f)
        return;
    QString why;
    if (!m_boardCueEdit->aim(fid, stepPan, stepTilt, &why) && !why.isEmpty() && !m_boardAimRefused)
    {
        m_boardAimRefused = true;
        tellOperator(why, ControllerScheme::ConfirmPriority);
    }
}

void ProgrammerController::applyDesignJoystick()
{
    // A stick's move recorded in a cue is one step, once the stick rests.
    if (m_stickMove.moved
        && ((m_stickMove.rest.isValid() && m_stickMove.rest.elapsed() >= 400 && !m_followMover->isActive())
            || m_doc->showTree()->movesCue() != m_stickMove.cue))
        commitStickMove();

    /* Focus mode is the follow spot's stick put to another use: the same
       bound axes, the same profile deadzone and sensitivity, this same tick --
       nudging the current head's calibration instead of moving a target. */
    /* "Still at <venue>?" answered from the pad: A held a full second (the
       same hold as Focus mode's keep all) is yes (board Q230). */
    if (m_focusCallCue != nullptr && m_focusCallCue->state() == FocusCallCue::NamingVenue
        && m_holdVenueA.due(m_designJoyTimer != nullptr ? m_designJoyTimer->interval() / 1000.0 : 0.02))
    {
        if (m_focusCallCue->answerStillFromPad())
            padRumble(1);
    }
    if (m_padRun != nullptr && (m_focusSession == nullptr || !m_focusSession->isActive()))
        m_padRun->swipeTick(m_designJoyTimer != nullptr ? m_designJoyTimer->interval() / 1000.0 : 0.02);
    bool tool = false;      // a controller tool ticked: the follow spot only beside it
    if (m_focusSession != nullptr && m_focusSession->isActive())
    {
        m_focusSession->setStickResponse(m_joystickDeadzone, m_joystickSensitivity);
        /* A late tick (a busy main thread, a throttled timer) moves the head
           as far as the stick was held for, not just the timer's nominal
           20 ms; never less than that, as before. Capped, so a stall of
           seconds is not one big jump. */
        const double nominal = m_designJoyTimer != nullptr
                               ? m_designJoyTimer->interval() / 1000.0 : 0.02;
        double dt = nominal;
        if (m_joyTickClock.isValid())
            dt = qBound(nominal, m_joyTickClock.restart() / 1000.0, qMax(nominal, 0.1));
        else
            m_joyTickClock.start();
        if (m_sayHold.due(dt))
            cycleOperatorFeedback();
        heldTick(dt);
        applyTouch();
        m_focusSession->tick(dt);
        tool = true;
    }
    else if (m_refineSession != nullptr && m_refineSession->isActive())
    {
        m_refineSession->setStickResponse(m_joystickDeadzone, m_joystickSensitivity);
        const double nominal = m_designJoyTimer != nullptr
                               ? m_designJoyTimer->interval() / 1000.0 : 0.02;
        double dt = nominal;
        if (m_joyTickClock.isValid())
            dt = qBound(nominal, m_joyTickClock.restart() / 1000.0, qMax(nominal, 0.1));
        else
            m_joyTickClock.start();
        if (m_sayHold.due(dt))
            cycleOperatorFeedback();
        heldTick(dt);
        m_padRun->walkTick(dt);     // walking: Y held tags the cue
        applyTouch();
        m_refineSession->tick(dt);
        tool = true;
    }
    else
    {
        const double nominal = m_designJoyTimer != nullptr
                               ? m_designJoyTimer->interval() / 1000.0 : 0.02;
        boardAimTick(nominal);
    }
    /* Board Q253: a tool on the pad no longer stops the follow spot. A pad
       that is not the tool's steers it on beside the tool (its inputs
       are its own: routeFocusInput()), unless the tool works on the
       spot's own lights -- then it holds, stopped at once, and its status
       says why (updateFollowSpotStatus()). The tool's pad lets go of it. */
    if (tool)
        syncSpotToolPad();

    // Run-mode joystick: for an Aim look, drag the stage target in floor space
    // (the scene re-resolves per-fixture pan/tilt from the moved target).  A
    // Standard Pan/Tilt look is fixed; a followspot.js effect, when present,
    // owns the joystick instead (this path yields to it below).
    //
    // The scene is the Workbench's, or -- nothing open there, as while a
    // Show Tree cue runs -- the running cue's follow spot. Before 0.4 only
    // the Workbench's counted, so a follow spot in a cue never moved.
    landOverruledFlights();
    advanceRestoreGlide();
    Scene *scene = joystickScene();
    updateFollowSpotStatus(scene);
    if (!scene)
    {
        m_followMover->follow(UINT_MAX, UINT_MAX);
        return;
    }
    /* Beside a tool, a follow spot only (no other Aim look is dragged
       while a tool has the pad), and not while the tool works on its
       lights. */
    if (tool && (m_followStatus.state == FollowSpotStatus::Off || !m_followStatus.heldBy.isEmpty()))
    {
        m_followMover->follow(UINT_MAX, UINT_MAX);
        return;
    }
    /* A follow spot on and no stick: look again, once a second, for a
       controller patched since (in Connections, or one that woke). */
    if (m_followStatus.state == FollowSpotStatus::NoStick
        && (!m_stickRetryClock.isValid() || m_stickRetryClock.elapsed() >= 1000))
        refreshStickBinding();
    if (!m_panBound && !m_tiltBound)
    {
        m_followMover->follow(UINT_MAX, UINT_MAX);
        return;
    }

    // The joystick drives the focused scene in BOTH modes now: it authors the
    // Aim target (Edit, persisted) or tracks it live (Operate).  Ownership, not
    // mode, decides who gets the stick — see the effect yield below.

    // A followspot JS effect in this scene OWNS the joystick.  Pan/tilt reach it
    // through the "joystick" data channel.  Decide who owns the stick:
    //  - Followspot + NO aim target = FREE-FLY: the effect flies each head's angle
    //    itself, so this C++ path yields and lets it be the sole driver.
    //  - Followspot + aim target = CONVERGED FOLLOW: the joystick instead moves
    //    the shared aim target below and the scene's Aim look re-aims every head
    //    at it (heads stay converged on the spot).  The effect defers (emits no
    //    pan/tilt when it has a target), so the two never fight.  Don't yield.
    {
        bool hasFollowspot = false, hasAimTarget = false;
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (!p) continue;
            if (p->isFollowSpotEffect())
                hasFollowspot = true;
            if (p->type() == QLCPalette::Aim)
                hasAimTarget = true;
        }
        if (hasFollowspot && !hasAimTarget)
        {
            /* Free-fly: the effect flies the heads; the motion here (the
               MasterTimer steps it) is how fast, on the stage, and the
               effect hears it each tick it moves. */
            applyFollowSpotSettings(scene);
            applyFollowSpotSticks();
            m_followMover->follow(scene->id(), UINT_MAX);
            m_followMover->mainTick(m_designJoyTimer != nullptr ? m_designJoyTimer->interval() / 1000.0 : 0.02);
            const QPointF w = m_followMover->velocity();
            if (m_followMover->isActive() && (w.x() != 0.0 || w.y() != 0.0))
                m_followMovedClock.restart();
            publishFollowSpotVelocity();
            return;
        }
    }

    // Working selection: programmer selection first, then all scene fixtures.
    QList<quint32> workingSelection = programmerSelection();   // locked copy
    if (workingSelection.isEmpty())
    {
        for (quint32 fid : scene->fixtures())
            workingSelection << fid;
        for (quint32 gid : scene->fixtureGroups())
        {
            FixtureGroup *g = m_doc->fixtureGroup(gid);
            if (g)
                for (quint32 fid : g->fixtureList())
                    if (!workingSelection.contains(fid)) workingSelection << fid;
        }
    }
    if (workingSelection.isEmpty())
    {
        m_followMover->follow(UINT_MAX, UINT_MAX);
        return;
    }

    // Find the controlling position palette (Aim or PanTilt, whichever is last in list).
    QLCPalette *panTiltPal = nullptr;
    QLCPalette *aimPal     = nullptr;
    if (m_focusedPaletteId != QLCPalette::invalidId())
    {
        QLCPalette *p = m_doc->palette(m_focusedPaletteId);
        if (p && p->type() == QLCPalette::PanTilt) panTiltPal = p;
        if (p && p->type() == QLCPalette::Aim)     aimPal     = p;
    }
    if (!panTiltPal && !aimPal)
    {
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (!p) continue;
            if (p->type() == QLCPalette::PanTilt) panTiltPal = p;
            if (p->type() == QLCPalette::Aim)     aimPal     = p;
        }
        if (panTiltPal && aimPal)
        {
            const QList<quint32> &order = scene->palettes();
            if (order.lastIndexOf(aimPal->id()) > order.lastIndexOf(panTiltPal->id()))
                panTiltPal = nullptr;
            else
                aimPal = nullptr;
        }
    }

    if (aimPal)
    {
        // Aim palette: move the stage target in XY space (metres) so the fixture
        // beam traces a straight line on the floor — avoids the circular arc that
        // pan/tilt angle accumulation produces (equal angle steps ≠ equal floor steps).
        MonitorProperties *mProps = m_doc->monitorProperties();
        StageTarget *tgt = mProps ? mProps->stageTarget(aimPal->stageTargetId()) : nullptr;
        if (tgt)
        {
            /* The subject moves on the MasterTimer, once a DMX frame, by the
               time that frame took (FollowSpotMover): moved here on this
               20 ms timer, it drifted against the DMX clock and a quarter
               of the frames held still while another quarter jumped two.
               This tick only keeps the sticks and settings current and
               says where it has got to. */
            applyFollowSpotSettings(scene);
            applyFollowSpotSticks();
            if (!stickMayMove(scene, tgt))
            {
                m_followMover->stop();
                m_followMover->follow(UINT_MAX, UINT_MAX);
                return;
            }
            const bool flies = stickFlies(scene);
            if (flies)
                takeUp(tgt->id());
            m_followMover->follow(scene->id(), tgt->id(), flies);
            m_followMover->mainTick(m_designJoyTimer != nullptr ? m_designJoyTimer->interval() / 1000.0 : 0.02);
            if (m_followMover->takeMoves() == 0)
                return;     // nothing moved: the heads hold, nothing churns
            m_stickMove.moved = m_stickMove.cue != Function::invalidId() || m_stickMove.toHome;
            m_stickMove.rest.restart();

            const QVector3D pos = tgt->positionIn(mProps->liveBlocking());
            m_stageAimX = pos.x();
            m_stageAimY = pos.y();
            m_stageAimValid = true;
            // Moving while a stick asks it to; the glide to a stop after is not.
            const FollowSpotDrive::Settings fs = m_followMover->settings();
            if (FollowSpotDrive::shape(2.0 * m_panNorm - 1.0, fs.deadzone, 0) != 0.0
                || FollowSpotDrive::shape(2.0 * m_tiltNorm - 1.0, fs.deadzone, 0) != 0.0
                || FollowSpotDrive::shape(2.0 * m_fineNormX - 1.0, fs.deadzone, 0) != 0.0
                || FollowSpotDrive::shape(2.0 * m_fineNormY - 1.0, fs.deadzone, 0) != 0.0)
                m_followMovedClock.restart();

            emit designPositionWritten();
            emit followSpotPinChanged(true, m_stageAimX, m_stageAimY);
            return;
        }
        // No stage target — fall through to baked path
    }
    m_followMover->follow(UINT_MAX, UINT_MAX);

    if (panTiltPal)
    {
        // Standard Pan/Tilt look (fixed angles): the joystick does not fly it.
        // Live position flying is the followspot.js effect (single engine); raw
        // P/T authoring will arrive with the Edit-mode gamepad map.  No-op here.
        emit followSpotPinChanged(false, 0.0f, 0.0f);  // PanTilt has no floor geometry
        return;
    }

    // No position palette — bake values directly into scene channels.
    //
    // Idle-stick guard (mirrors the aim branch above): applyDesignJoystick()
    // runs at 50 Hz whenever a joystick is bound.  A resting analog stick that
    // drifts slightly off-centre would otherwise re-bake identical pan/tilt and
    // call resetRuntime() every tick — tearing down the scene's whole fader map
    // 50×/s, which makes dimmer/colour faders re-fade and the rig visibly blink.
    // Within the centre deadzone → nothing has changed, hold and return before
    // any resetRuntime().  A followspot with an Aim look takes the guarded aim
    // branch instead, which is why applying an Aim target also stops the blink.
    {
        const float dz = 0.12f;   // ±6% per axis, matches the aim branch
        if (qAbs((m_panNorm  - 0.5f) * 2.0f) < dz &&
            qAbs((m_tiltNorm - 0.5f) * 2.0f) < dz)
            return;
    }

    bool firstEdit = false;
    {
        QMutexLocker locker(&m_stateMutex);
        firstEdit = !m_editedScenes.contains(m_focusedSceneId);
    }
    for (quint32 fid : workingSelection)
    {
        Fixture *f = m_doc->fixture(fid);
        if (!f || !f->fixtureMode()) continue;
        const QLCPhysical &phy = f->fixtureMode()->physical();
        // checkHTP=false → Scene::setValue REPLACES the channel in the live fader
        // instead of HTP-merging it. HTP would refuse to lower a pan/tilt value
        // (the existing higher target wins), which is the only reason this used to
        // need a resetRuntime() afterwards — and that tore the whole fader map down
        // 50×/s while the stick was deflected, re-fading every dimmer/colour
        // channel and making the rig blink. Replace-in-place needs no teardown.
        const Fixture::EffectiveBeam ebr = f->effectiveBeam();
        if (m_panBound)
        {
            float panMax = ebr.panMax > 0 ? float(ebr.panMax) : 360.0f;
            for (const SceneValue &sv : f->positionToValues(QLCChannel::Pan, m_panNorm * panMax))
                scene->setValue(SceneValue(sv.fxi, sv.channel, sv.value),
                                /*blind=*/false, /*checkHTP=*/false);
        }
        if (m_tiltBound)
        {
            float tiltMax = ebr.tiltMax > 0 ? float(ebr.tiltMax) : 270.0f;
            for (const SceneValue &sv : f->positionToValues(QLCChannel::Tilt, m_tiltNorm * tiltMax))
                scene->setValue(SceneValue(sv.fxi, sv.channel, sv.value),
                                /*blind=*/false, /*checkHTP=*/false);
        }
    }
    if (firstEdit)
        markSceneEdited(m_focusedSceneId);
    emit designPositionWritten();
}

void ProgrammerController::nudgeDesignPanTilt(quint32 paletteId, float dPanDeg, float dTiltDeg)
{
    if (paletteId == QLCPalette::invalidId())
        return;
    QLCPalette *panTiltPal = m_doc->palette(paletteId);
    if (!panTiltPal || panTiltPal->type() != QLCPalette::PanTilt)
        return;   // nothing to nudge — e.g. an Aim look, which the joystick's own path already drives

    // Same raw degree range LookEditor's XY pad authors this palette in
    // (lookeditor.cpp's PAN_DEG/TILT_DEG) — a palette's stored pan/tilt is
    // in this fixed space regardless of any one fixture's physical range.
    const int kPanDegMax = 540;
    const int kTiltDegMax = 270;

    int oldPan = panTiltPal->intValue1();
    int oldTilt = panTiltPal->intValue2();
    int pan  = qBound(0, oldPan + int(dPanDeg),  kPanDegMax);
    int tilt = qBound(0, oldTilt + int(dTiltDeg), kTiltDegMax);
    if (pan == oldPan && tilt == oldTilt)
        return;   // clamped to the same value (already at an edge) — nothing changed

    panTiltPal->setValue(pan, tilt);

    // Refresh every scene that actually USES this palette — not just
    // whichever one ProgrammerController happens to have "focused" (that
    // tracking only updates when a scene is freshly opened in the
    // Programming tab, and doesn't survive an app relaunch, so it can go
    // stale relative to what's actually on screen; a palette can also
    // legitimately be shared by more than one scene). Same live-refresh
    // path a Look Editor slider drag uses (see its other call site above)
    // — re-evaluates the palette into each running scene's faders every
    // call rather than resetRuntime()'s full teardown, so a string of
    // nudges doesn't restart the scene's fade-in or flash the LEDs.
    for (Function *f : m_doc->functions())
    {
        Scene *scene = qobject_cast<Scene*>(f);
        if (scene && scene->palettes().contains(paletteId))
            markSceneEdited(scene->id());
    }

    emit designPositionWritten();
}

void ProgrammerController::setDesignColorChannel(quint32 paletteId, int channelIndex, uchar value)
{
    if (paletteId == QLCPalette::invalidId())
        return;
    QLCPalette *pal = m_doc->palette(paletteId);
    if (!pal || pal->type() != QLCPalette::Color)
        return;

    QColor rgb = pal->rgbValue();
    QColor wauv = pal->wauvValue();
    if (!wauv.isValid())
        wauv = QColor(0, 0, 0);

    switch (channelIndex)
    {
    case 0: rgb.setRed(value); break;
    case 1: rgb.setGreen(value); break;
    case 2: rgb.setBlue(value); break;
    case 3: wauv.setRed(value); break;   // White
    case 4: wauv.setGreen(value); break; // Amber
    case 5: wauv.setBlue(value); break;  // UV
    default: return;
    }

    pal->setValue(QLCPalette::colorToString(rgb, wauv));

    for (Function *f : m_doc->functions())
    {
        Scene *scene = qobject_cast<Scene*>(f);
        if (scene && scene->palettes().contains(paletteId))
            markSceneEdited(scene->id());
    }

    emit designPositionWritten();
}

void ProgrammerController::setDesignDimmerValue(quint32 paletteId, uchar value)
{
    if (paletteId == QLCPalette::invalidId())
        return;
    QLCPalette *pal = m_doc->palette(paletteId);
    if (!pal || pal->type() != QLCPalette::Dimmer)
        return;

    pal->setValue(int(value));

    for (Function *f : m_doc->functions())
    {
        Scene *scene = qobject_cast<Scene*>(f);
        if (scene && scene->palettes().contains(paletteId))
            markSceneEdited(scene->id());
    }

    emit designPositionWritten();
}

void ProgrammerController::writeChannelLive(quint32 fixtureId, quint32 channel, uchar value)
{
    Fixture *fxi = m_doc->fixture(fixtureId);
    if (fxi == NULL || !fxi->isPatched())
        return;

    Universe *universe = m_doc->inputOutputMap()->universe(fxi->universe());
    if (universe == NULL)
        return;

    QSharedPointer<GenericFader> fader;
    {
        QMutexLocker locker(&m_stateMutex);
        fader = m_liveFadersMap.value(fxi->universe(), QSharedPointer<GenericFader>());
        if (fader.isNull())
        {
            fader = universe->requestFader();
            fader->setName(QStringLiteral("Programmer"));  // WhyOn names it
            // Building a look is not the show: a Show-only fixture stays safe.
            fader->setHoldsShowOnly(true);
            fader->setNotACommand(true);        // nor does it move a curtain
            m_liveFadersMap[fxi->universe()] = fader;
        }
    }

    GenericFader::ChannelRef fc = fader->getChannelFader(m_doc, universe, fixtureId, channel);
    if (fc->universe() == Universe::invalid())
    {
        fader->remove(fc.get());
        return;
    }

    // Non-intensity channels are LTP — auto-remove once this stops asserting
    // them so the rest of the show can take over cleanly (same reasoning as
    // VCSlider::writeDMXLevel).
    const QLCChannel *qch = fxi->channel(channel);
    // A curtain's stays: the output never gets it, but the plot draws it
    // (Universe::previewedValue()).
    if (qch != NULL && qch->group() != QLCChannel::Intensity && !FixtureRest::freezesOnStop(fxi))
        fc->addFlag(FadeChannel::AutoRemove);

    fc->setStart(fc->current());
    fc->setTarget(value);
    fc->setReady(false);
    fc->setElapsed(0);
    // routing the edit may ask a universe for a fader: not while holding this
    // one, which that universe's thread may be waiting on
    fc.release();

    // Edit-routing for Save, same as VCSlider: let an owning running Scene
    // absorb the edit if one exists, else stash it in the programmer values
    // map so Save can still bake it into a new scene.
    if (routeProgrammerEdit(fixtureId, channel, value) == Function::invalidId())
        setProgrammerValue(fixtureId, channel, value);
}

void ProgrammerController::commitDesignJoystick()
{
    // The beam size the pad set while following (the Workbench's follow
    // spot or a running cue's): into its look.
    keepFollowSpotSize();

    if (m_focusedSceneId == Function::invalidId()) return;
    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_focusedSceneId));
    if (!scene) return;

    // Aim palette: the target was already updated live on every joystick tick.
    // Just finalize (mark edited if not already) and reset stage-aim state.
    if (m_stageAimValid)
    {
        bool alreadyEdited = false;
        {
            QMutexLocker locker(&m_stateMutex);
            alreadyEdited = m_editedScenes.contains(m_focusedSceneId);
        }
        if (!alreadyEdited)
            markSceneEdited(m_focusedSceneId);
        m_stageAimValid = false;
    }
}

void ProgrammerController::slotSyncEffectFixtures()
{
    if (m_highlightActive && m_highlightEffect)
        m_highlightEffect->setFixtures(programmerSelection());
}

void ProgrammerController::slotDocModeChanged(Doc::Mode mode)
{
    Q_UNUSED(mode);
    // Centre the joystick on any mode switch: a deflection left over from Edit
    // (where the stick is read but the integrator is disabled) would otherwise
    // immediately walk the beam off the target the instant Run starts. The next
    // real stick event re-reads the live position.
    m_panNorm  = 0.5f;
    m_tiltNorm = 0.5f;
    centreFineSticks();
    // Push the centred value into the effect-script "joystick" data channel too
    // (followspot.js reads its velocity from there), else it keeps the stale
    // deflection and drifts.
    emit joystickUpdated(m_panNorm, m_tiltNorm);

    m_stageAimValid = false;
    // Not another frame of the stick as it was: placing a target in Design,
    // flying it in Operate. The next tick follows on as this mode does.
    m_followMover->follow(UINT_MAX, UINT_MAX);
    if (m_liveFollowSceneId == Function::invalidId())
        landFollowed();
    landLeftFlights();
    // Start the aim/pin on the scene's target so on entering Run the beam is
    // already on the target and the pin shows there — no jump, no need to nudge
    // the stick first.
    seedStageAimFromScene(m_focusedSceneId);
}

void ProgrammerController::slotRigPropsChanged(quint32 fid)
{
    Q_UNUSED(fid);
    // Mounting / pan-zero facing / truss changed.  Clear the fader map of the
    // focused (previewed/operate) scene and any running scenes so their Aim looks
    // re-resolve against the new geometry on the next tick — otherwise the change
    // only shows after a scene restart ("I changed it and nothing happened").
    auto reaim = [this](quint32 sceneId) {
        if (sceneId == Function::invalidId()) return;
        if (Scene *s = qobject_cast<Scene*>(m_doc->function(sceneId)))
            s->requestReaim();   // position-only; no LED flash
    };
    reaim(m_focusedSceneId);
    QList<quint32> running;
    {
        QMutexLocker locker(&m_stateMutex);
        running = m_runningScenes;
    }
    for (quint32 sid : running)
        if (sid != m_focusedSceneId)
            reaim(sid);
}

bool ProgrammerController::isShowLocked() const
{
    return m_showLocked;
}

void ProgrammerController::setShowLocked(bool locked)
{
    if (m_showLocked == locked)
        return;
    m_showLocked = locked;
    emit showLockedChanged(locked);
}

quint32 ProgrammerController::saveBucketAsScene(const Doc::SaveBucket &bucket,
                               const QString &name, const QString &path)
{
    if (bucket.values.isEmpty())
        return Function::invalidId();
    Scene *scene = new Scene(m_doc);
    scene->setName(name.isEmpty() ? bucket.defaultName : name);
    if (!path.isEmpty())
        scene->setPath(path);
    for (auto fxIt = bucket.values.constBegin();
         fxIt != bucket.values.constEnd(); ++fxIt)
    {
        for (auto chIt = fxIt.value().constBegin();
             chIt != fxIt.value().constEnd(); ++chIt)
        {
            scene->setValue(fxIt.key(), chIt.key(), chIt.value());
        }
    }
    if (!m_doc->addFunction(scene))
    {
        delete scene;
        return Function::invalidId();
    }
    m_doc->setModified();
    return scene->id();
}

QLCPalette *ProgrammerController::buildPaletteFromBucket(const Doc::SaveBucket &bucket) const
{
    switch (bucket.category)
    {
    case Doc::SaveCatColor:
    {
        // Average RGB + W/A/UV across the bucket's fixtures.
        int rs = 0, gs = 0, bs = 0, ws = 0, as = 0, us = 0;
        int rn = 0, gn = 0, bn = 0, wn = 0, an = 0, un = 0;
        for (auto fxIt = bucket.values.constBegin();
             fxIt != bucket.values.constEnd(); ++fxIt)
        {
            Fixture *fxi = m_doc->fixture(fxIt.key());
            if (fxi == NULL)
                continue;
            for (auto chIt = fxIt.value().constBegin();
                 chIt != fxIt.value().constEnd(); ++chIt)
            {
                const QLCChannel *qch = fxi->channel(chIt.key());
                if (qch == NULL || qch->group() != QLCChannel::Intensity)
                    continue;
                switch (qch->colour())
                {
                case QLCChannel::Red:   rs += chIt.value(); ++rn; break;
                case QLCChannel::Green: gs += chIt.value(); ++gn; break;
                case QLCChannel::Blue:  bs += chIt.value(); ++bn; break;
                case QLCChannel::White: ws += chIt.value(); ++wn; break;
                case QLCChannel::Amber: as += chIt.value(); ++an; break;
                case QLCChannel::UV:    us += chIt.value(); ++un; break;
                default: break;
                }
            }
        }
        // Need at least one mixable colour component to be a Color palette.
        if (rn + gn + bn + wn + an + un == 0)
            return NULL;
        QColor rgb(rn ? rs / rn : 0, gn ? gs / gn : 0, bn ? bs / bn : 0);
        QColor wauv(wn ? ws / wn : 0, an ? as / an : 0, un ? us / un : 0);
        QLCPalette *p = new QLCPalette(QLCPalette::Color);
        p->setValue(QLCPalette::colorToString(rgb, wauv));
        return p;
    }

    case Doc::SaveCatIntensity:
    {
        int sum = 0, n = 0;
        for (auto fxIt = bucket.values.constBegin();
             fxIt != bucket.values.constEnd(); ++fxIt)
            for (auto chIt = fxIt.value().constBegin();
                 chIt != fxIt.value().constEnd(); ++chIt)
            { sum += chIt.value(); ++n; }
        if (n == 0)
            return NULL;
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer);
        p->setValue(sum / n);
        return p;
    }

    case Doc::SaveCatPosition:
    {
        // Palettes store degrees; convert a representative fixture's
        // captured Pan/Tilt DMX back to degrees via its physical range.
        for (auto fxIt = bucket.values.constBegin();
             fxIt != bucket.values.constEnd(); ++fxIt)
        {
            Fixture *fxi = m_doc->fixture(fxIt.key());
            if (fxi == NULL || fxi->fixtureMode() == NULL)
                continue;
            const QLCPhysical phy = fxi->fixtureMode()->physical();
            const Fixture::EffectiveBeam ebr = fxi->effectiveBeam();
            qreal panMax = ebr.panMax;  if (panMax <= 0) panMax = 360;
            qreal tiltMax = ebr.tiltMax; if (tiltMax <= 0) tiltMax = 270;

            int panMSB = -1, panLSB = -1, tiltMSB = -1, tiltLSB = -1;
            for (auto chIt = fxIt.value().constBegin();
                 chIt != fxIt.value().constEnd(); ++chIt)
            {
                const QLCChannel *qch = fxi->channel(chIt.key());
                if (qch == NULL)
                    continue;
                const bool msb = (qch->controlByte() == QLCChannel::MSB);
                if (qch->group() == QLCChannel::Pan)
                    (msb ? panMSB : panLSB) = chIt.value();
                else if (qch->group() == QLCChannel::Tilt)
                    (msb ? tiltMSB : tiltLSB) = chIt.value();
            }
            if (panMSB < 0 && tiltMSB < 0)
                continue;

            const int panDmx16 = (qMax(panMSB, 0) << 8) | qMax(panLSB, 0);
            const int tiltDmx16 = (qMax(tiltMSB, 0) << 8) | qMax(tiltLSB, 0);
            const int panDeg = int(panDmx16 * panMax / 65535.0 + 0.5);
            const int tiltDeg = int(tiltDmx16 * tiltMax / 65535.0 + 0.5);
            QLCPalette *p = new QLCPalette(QLCPalette::PanTilt);
            p->setValue(panDeg, tiltDeg);
            return p;
        }
        return NULL;
    }

    case Doc::SaveCatSpecial:
    {
        // Only a *uniform* sub-type can be one palette. Detect whether
        // every channel is Gobo, or every channel is Shutter.
        bool allGobo = true, allShutter = true, any = false;
        int repValue = 0;
        for (auto fxIt = bucket.values.constBegin();
             fxIt != bucket.values.constEnd(); ++fxIt)
        {
            Fixture *fxi = m_doc->fixture(fxIt.key());
            if (fxi == NULL)
                continue;
            for (auto chIt = fxIt.value().constBegin();
                 chIt != fxIt.value().constEnd(); ++chIt)
            {
                const QLCChannel *qch = fxi->channel(chIt.key());
                if (qch == NULL)
                    continue;
                any = true;
                repValue = chIt.value();
                if (qch->group() != QLCChannel::Gobo)    allGobo = false;
                if (qch->group() != QLCChannel::Shutter) allShutter = false;
            }
        }
        if (!any || (!allGobo && !allShutter))
            return NULL;
        QLCPalette *p = new QLCPalette(allGobo ? QLCPalette::Gobo
                                               : QLCPalette::Shutter);
        p->setValue(repValue);
        return p;
    }

    default:
        return NULL;
    }
}

quint32 ProgrammerController::saveBucketAsGroupScene(const Doc::SaveBucket &bucket,
                                    const QString &name, const QString &path)
{
    if (bucket.values.isEmpty()
        || bucket.fixtureGroupId == Function::invalidId()
        || m_doc->fixtureGroup(bucket.fixtureGroupId) == NULL)
        return Function::invalidId();

    QLCPalette *palette = buildPaletteFromBucket(bucket);

    Scene *scene = new Scene(m_doc);
    scene->setName(name.isEmpty() ? bucket.defaultName : name);
    if (!path.isEmpty())
        scene->setPath(path);

    // (fid << 32 | ch) keys for channels the palette already drives, so
    // the per-fixture fallback below doesn't double-write them.
    auto key = [](quint32 fid, quint32 ch) -> quint64 {
        return (quint64(fid) << 32) | quint64(ch);
    };
    QSet<quint64> covered;

    if (palette != NULL)
    {
        if (m_doc->addPalette(palette))
        {
            scene->addPalette(palette->id());
            scene->addFixtureGroup(bucket.fixtureGroupId);
            const QList<SceneValue> driven =
                palette->valuesFromFixtureGroups(m_doc, { bucket.fixtureGroupId });
            for (const SceneValue &sv : driven)
                covered.insert(key(sv.fxi, sv.channel));
        }
        else
        {
            delete palette;
            palette = NULL;
        }
    }

    // Per-fixture fallback: bake every bucket channel the palette didn't
    // cover (e.g. colour-wheel channels under a Color palette, or whole
    // fixtures of a type the palette can't drive).
    bool baked = false;
    for (auto fxIt = bucket.values.constBegin();
         fxIt != bucket.values.constEnd(); ++fxIt)
    {
        for (auto chIt = fxIt.value().constBegin();
             chIt != fxIt.value().constEnd(); ++chIt)
        {
            if (covered.contains(key(fxIt.key(), chIt.key())))
                continue;
            scene->setValue(fxIt.key(), chIt.key(), chIt.value());
            baked = true;
        }
    }

    if (palette == NULL && !baked)
    {
        delete scene;
        return Function::invalidId();
    }

    if (!m_doc->addFunction(scene))
    {
        delete scene;
        if (palette != NULL)
            m_doc->deletePalette(palette->id());
        return Function::invalidId();
    }
    m_doc->setModified();
    return scene->id();
}

Doc::PadMode ProgrammerController::padMode() const
{
    return m_padMode;
}

void ProgrammerController::setPadMode(Doc::PadMode mode)
{
    if (m_padMode == mode)
        return;
    m_padMode = mode;
    emit padModeChanged(mode);
}

quint32 ProgrammerController::activeProgrammerGroup() const
{
    const QList<quint32> selection = programmerSelection();   // locked copy
    if (selection.isEmpty())
        return Function::invalidId();
    QSet<quint32> selSet(selection.begin(), selection.end());
    for (FixtureGroup *g : m_doc->fixtureGroups())
    {
        if (g == NULL)
            continue;
        const QList<quint32> flist = g->fixtureList();
        if (flist.size() != selSet.size())
            continue;
        QSet<quint32> gSet(flist.begin(), flist.end());
        if (gSet == selSet)
            return g->id();
    }
    return Function::invalidId();
}

int ProgrammerController::rebuildCompositeGroup(quint32 destGid)
{
    FixtureGroup *dest = m_doc->fixtureGroup(destGid);
    if (dest == NULL)
        return 0;

    // Distinct source FixtureGroup ids from the composite's provenance tags,
    // plus each source's current left-to-right position (the fallback order).
    const QMap<QLCPoint, quint32> tags = dest->headSubGroupMap();
    /* A tag is the source's ID + 1 (FixtureGroup::subGroupTagFor()); a show
       from before that, or one rebuilt before this read it so, has the bare
       ID. Of the two groups, the one holding more of the block's heads is
       meant; as many in both, the tag as it is written now. */
    const QMap<QLCPoint, GroupHead> destHeads = dest->headsMap();
    QHash<quint32, QList<GroupHead>> blockHeads;
    for (auto it = tags.constBegin(); it != tags.constEnd(); ++it)
        if (it.value() != 0 && destHeads.contains(it.key()))
            blockHeads[it.value()] << destHeads.value(it.key());
    QHash<quint32, quint32> sourceOf;
    for (auto it = blockHeads.constBegin(); it != blockHeads.constEnd(); ++it)
    {
        int best = 0;
        for (quint32 gid : { it.key() - 1, it.key() })
        {
            const FixtureGroup *src = gid == destGid ? nullptr : m_doc->fixtureGroup(gid);
            if (src == nullptr)
                continue;
            const QList<GroupHead> have = src->headList();
            int held = 0;
            for (const GroupHead &gh : it.value())
                held += have.contains(gh) ? 1 : 0;
            if (held > best)
            {
                best = held;
                sourceOf.insert(it.key(), gid);
            }
        }
    }
    QMap<quint32, int> srcMinX;
    for (auto it = tags.constBegin(); it != tags.constEnd(); ++it)
    {
        if (!sourceOf.contains(it.value()))
            continue;
        const quint32 sid = sourceOf.value(it.value());
        if (!srcMinX.contains(sid) || it.key().x() < srcMinX.value(sid))
            srcMinX[sid] = it.key().x();
    }
    if (srcMinX.isEmpty())
        return 0;

    // Order the sources by studio geometry: the X of the studio group bound to
    // each source. Sources with a studio X sort first (ascending), then the
    // rest by their current position in the composite (stable fallback).
    MonitorProperties *mp = m_doc->monitorProperties();
    auto studioX = [mp](quint32 sid) -> float {
        if (mp != NULL)
        {
            foreach (const MonitorProperties::MonitorGroup &g, mp->groups())
                if (g.boundFxGroup == sid)
                    return g.origin.x();
        }
        return std::numeric_limits<float>::quiet_NaN();
    };
    QList<quint32> sources = srcMinX.keys();
    std::sort(sources.begin(), sources.end(), [&](quint32 a, quint32 b) {
        const float xa = studioX(a), xb = studioX(b);
        const bool na = std::isnan(xa), nb = std::isnan(xb);
        if (!na && !nb)
        {
            if (xa != xb)
                return xa < xb;
        }
        else if (na != nb)
        {
            return nb;   // a has a known X, b does not → a first
        }
        return srcMinX.value(a) < srcMinX.value(b);
    });

    // Re-block each source's CURRENT layout horizontally, adjacent, in order.
    QMap<QLCPoint, GroupHead> heads;
    QMap<QLCPoint, quint32>   subGroups;
    int curX = 0, maxY = 0, blocks = 0;
    foreach (quint32 sid, sources)
    {
        FixtureGroup *src = m_doc->fixtureGroup(sid);
        if (src == NULL)
            continue;
        const QMap<QLCPoint, GroupHead> sheads = src->headsMap();
        if (sheads.isEmpty())
            continue;

        int minX = INT_MAX, minY = INT_MAX;
        for (auto it = sheads.constBegin(); it != sheads.constEnd(); ++it)
        {
            minX = qMin(minX, it.key().x());
            minY = qMin(minY, it.key().y());
        }
        int blockMaxX = curX;
        for (auto it = sheads.constBegin(); it != sheads.constEnd(); ++it)
        {
            const int x = curX + (it.key().x() - minX);
            const int y = it.key().y() - minY;
            heads.insert(QLCPoint(x, y), it.value());
            subGroups.insert(QLCPoint(x, y), FixtureGroup::subGroupTagFor(sid));   // re-tag provenance
            blockMaxX = qMax(blockMaxX, x);
            maxY = qMax(maxY, y);
        }
        curX = blockMaxX + 1;
        ++blocks;
    }

    // Atomic swap (heads + provenance tags + size) → a single changed() signal.
    dest->restoreState(QSize(qMax(curX, 1), qMax(maxY + 1, 1)), heads, subGroups);
    m_doc->setModified();
    return blocks;
}

QSet<quint32> ProgrammerController::programmerSubSelection() const
{
    // Read from the DMX thread (VCSlider::writeDMXParameter).
    QMutexLocker locker(&m_stateMutex);
    return m_programmerSubSelection;
}

bool ProgrammerController::isInProgrammerSubSelection(quint32 fid) const
{
    QMutexLocker locker(&m_stateMutex);
    return m_programmerSubSelection.contains(fid);
}

void ProgrammerController::toggleInProgrammerSubSelection(quint32 fid)
{
    {
        QMutexLocker locker(&m_stateMutex);
        if (m_programmerSubSelection.contains(fid))
            m_programmerSubSelection.remove(fid);
        else
            m_programmerSubSelection.insert(fid);
    }
    emit programmerSubSelectionChanged();
}

void ProgrammerController::clearProgrammerSubSelection()
{
    {
        QMutexLocker locker(&m_stateMutex);
        if (m_programmerSubSelection.isEmpty())
            return;
        m_programmerSubSelection.clear();
    }
    emit programmerSubSelectionChanged();
}

void ProgrammerController::revertProgrammer()
{
    if (!isProgrammerDirty())
        return;

    // Snapshot the edit set under the lock, then restore outside it — the
    // restore calls into Scene/Doc and must not hold m_stateMutex.
    QHash<quint32, SceneSnapshot> snapshots;
    {
        QMutexLocker locker(&m_stateMutex);
        snapshots = m_sceneSnapshots;
        m_editedScenes.clear();
        m_sceneSnapshots.clear();
        m_programmerValues.clear();
    }

    for (auto it = snapshots.constBegin(); it != snapshots.constEnd(); ++it)
    {
        Scene *scene = qobject_cast<Scene*>(m_doc->function(it.key()));
        if (scene == NULL)
            continue;
        restoreSceneFromSnapshot(scene, it.value());
    }

    emit programmerDirtyChanged(false);
}

/*****************************************************************************
 * Look-level routing
 *****************************************************************************/

void ProgrammerController::setFocusedScene(quint32 sceneId)
{
    {
        // Guard the focus IDs: routeProgrammerEditByChannelType() reads them on
        // the DMX thread. Scope excludes seedStageAimFromScene() (it re-locks).
        QMutexLocker locker(&m_stateMutex);
        m_focusedSceneId = sceneId;
        m_focusedPaletteId = QLCPalette::invalidId();
    }
    m_stageAimValid = false;

    // A follow spot opened in the Workbench takes the stick from a running
    // cue's (Persist keeps its subject where it is; else it glides back).
    // Any other scene there leaves the cue's alone: the Workbench nearly
    // always holds some scene, and until 0.4.0 that alone kept the stick
    // from every cue's follow spot.
    if (sceneId != Function::invalidId() && hasFollowSpotLook(sceneId))
        endLiveFollow(Function::invalidId());

    // Entering a follow-spot scene that aims at an existing target: start the
    // beam pin AT the target so it never begins from a stale/centre position.
    seedStageAimFromScene(sceneId);
    m_liveFollowScanTicks = 0;
}

void ProgrammerController::seedStageAimFromScene(quint32 sceneId)
{
    // Nothing open, while a running cue's follow spot has the stick: its
    // subject stays where it is (endLiveFollow() decides when it goes back).
    if (m_liveFollowSceneId != Function::invalidId() && !hasFollowSpotLook(sceneId))
        return;
    seedStageAim(sceneId, m_doc->mode() == Doc::Operate);
}

void ProgrammerController::seedStageAim(quint32 sceneId, bool transient)
{
    // A target a previous Operate run left flown lands before we (re)seed.
    landFollowed();

    Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneId));
    MonitorProperties *mProps = m_doc->monitorProperties();
    if (scene != NULL && mProps != NULL)
    {
        foreach (quint32 pid, scene->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (p == NULL || p->type() != QLCPalette::Aim)
                continue;
            StageTarget *tgt = mProps->stageTarget(p->stageTargetId());
            if (tgt == NULL)
                continue;

            // Flown from here: it lands when this follow ends.
            const quint32 live = mProps->liveBlocking();
            if (transient)
                takeUp(tgt->id());
            /* Where it starts, a cue's start has settled (Blocking::startCue());
               a scene that no cue started gets the same here: where this
               subject was last follow spotted, or with Snap to Target where
               the show has it. */
            const Blocking::Follow follow = transient ? Blocking::followOf(m_doc, scene) : Blocking::Follow();
            if (follow.on() && !follow.snaps && tgt->takeBack(live))
                scene->requestReaim();
            else if (follow.snaps && tgt->isFlownIn(live))
            {
                tgt->forget();
                reaimLiveAt(tgt->id(), uint(liveCueFadeMs()));
            }
            const QVector3D pos = tgt->positionIn(live);
            m_stageAimX = pos.x();
            m_stageAimY = pos.y();
            m_stageAimValid = true;
            emit followSpotPinChanged(true, m_stageAimX, m_stageAimY);
            return;
        }
    }
    // No aim target in this scene → no pin.
    emit followSpotPinChanged(false, 0.0f, 0.0f);
}

bool ProgrammerController::stickFlies(const Scene *scene) const
{
    return m_doc->mode() != Doc::Design || (scene != nullptr && scene->id() == m_liveFollowSceneId);
}

void ProgrammerController::takeUp(quint32 target)
{
    if (m_flightTarget == target)
        return;
    landFollowed();             // one at a time
    setFlightTarget(target);
    m_flights.insert(target);
    m_flightMode = m_doc->mode();
}

void ProgrammerController::setFlightTarget(quint32 target)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (StageTarget *was = mp->stageTarget(m_flightTarget))
        was->setFollowed(false);
    m_flightTarget = target;
    if (StageTarget *now = mp->stageTarget(target))
        now->setFollowed(true);
}

void ProgrammerController::reaimLiveAt(quint32 target, uint fadeMs)
{
    for (Scene *sc : liveScenes())
        for (quint32 pid : sc->palettes())
        {
            const QLCPalette *p = m_doc->palette(pid);
            if (p != nullptr && p->type() == QLCPalette::Aim && p->stageTargetId() == target)
            {
                sc->requestReaim(fadeMs);
                break;
            }
        }
}

void ProgrammerController::landFollowed()
{
    const quint32 id = m_flightTarget;
    if (id == UINT_MAX)
        return;
    setFlightTarget(UINT_MAX);
    // Off first: a frame of the stick after the landing would take off again.
    if (m_followMover->targetId() == id)
        m_followMover->follow(UINT_MAX, UINT_MAX);
    m_flights.remove(id);
    MonitorProperties *mProps = m_doc->monitorProperties();
    StageTarget *tgt = mProps != nullptr ? mProps->stageTarget(id) : nullptr;
    if (tgt == nullptr)
        return;
    tgt->land();
    // Re-resolve only the position so heads return to the authored aim
    // without flashing the LEDs.
    if (Scene *scene = qobject_cast<Scene*>(m_doc->function(m_focusedSceneId)))
        scene->requestReaim();
    if (m_liveFollowSceneId != m_focusedSceneId)
        if (Scene *scene = qobject_cast<Scene*>(m_doc->function(m_liveFollowSceneId)))
            scene->requestReaim();
}

void ProgrammerController::landLeftFlights()
{
    MonitorProperties *mProps = m_doc->monitorProperties();
    for (quint32 id : m_flights.values())
    {
        if (id == m_flightTarget || (m_glide.active && id == m_glide.targetId))
            continue;
        m_flights.remove(id);
        if (StageTarget *t = mProps->stageTarget(id))
        {
            t->land();
            reaimLiveAt(id, 1000);
        }
    }
    // Nor does a follow spot in the new run start where one left off in the last.
    for (quint32 id : mProps->spottedTargets())
    {
        StageTarget *t = mProps->stageTarget(id);
        if (t != nullptr && !t->isFlownIn(mProps->liveBlocking()))
            t->forget();
    }
}

void ProgrammerController::landStrays()
{
    const MonitorProperties *mProps = m_doc->monitorProperties();
    QSet<quint32> now;
    for (quint32 id : mProps->spottedTargets())
    {
        StageTarget *t = mProps->stageTarget(id);
        if (t == nullptr || m_flights.contains(id) || !t->isFlownIn(mProps->liveBlocking()))
            continue;
        if (!m_strays.contains(id))
        {
            now.insert(id);
            continue;
        }
        t->land();
        reaimLiveAt(id, uint(liveCueFadeMs()));
    }
    m_strays = now;
}

void ProgrammerController::landOverruledFlights()
{
    if (m_flights.isEmpty())
        return;
    MonitorProperties *mProps = m_doc->monitorProperties();
    const quint32 live = mProps->liveBlocking();
    for (quint32 id : m_flights.values())
    {
        StageTarget *t = mProps->stageTarget(id);
        if (t != nullptr)
            t->landIfMovedIn(live);
        if (t != nullptr && id == m_liveFollowTarget && !t->isFlownIn(live))
        {
            // Followed on: the stick, and the pin, from where the show put it
            // (or a hand on the plot, which lands it itself).
            const QVector3D at = t->positionIn(live);
            if (qAbs(at.x() - m_stageAimX) > 1e-4f || qAbs(at.y() - m_stageAimY) > 1e-4f)
            {
                m_stageAimX = at.x();
                m_stageAimY = at.y();
                emit followSpotPinChanged(true, m_stageAimX, m_stageAimY);
            }
        }
        if (t == nullptr || (id != m_flightTarget && !t->isFlownIn(live)))
            m_flights.remove(id);
    }
}

bool ProgrammerController::isFollowSpotPalette(const QLCPalette *palette)
{
    return palette != nullptr && palette->isFollowSpotEffect();
}

QList<Scene *> ProgrammerController::liveScenes() const
{
    QList<quint32> scenes, chasers, collections;
    {
        QMutexLocker locker(&m_stateMutex);
        scenes = m_runningScenes;
        chasers = m_runningChasers;
        collections = m_runningCollections;
    }
    // Newest first, as routeProgrammerEdit() reads them.
    QList<Scene*> candidates;
    for (int i = scenes.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(scenes.at(i)), candidates);
    for (int i = chasers.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(chasers.at(i)), candidates);
    for (int i = collections.size() - 1; i >= 0; --i)
        collectActiveScenes(m_doc, m_doc->function(collections.at(i)), candidates);
    QList<Scene *> out;
    for (Scene *s : std::as_const(candidates))
        if (s->isRunning())
            out << s;
    return out;
}

void ProgrammerController::followOf(const Scene *scene, quint32 &palette, quint32 &target) const
{
    palette = UINT_MAX;
    target = UINT_MAX;
    if (scene == nullptr)
        return;
    for (quint32 pid : scene->palettes())
    {
        QLCPalette *p = m_doc->palette(pid);
        if (isFollowSpotPalette(p) && palette == UINT_MAX)
            palette = pid;
        else if (p != nullptr && p->type() == QLCPalette::Aim)
            target = p->stageTargetId();
    }
    if (palette == UINT_MAX)
        target = UINT_MAX;
}

quint32 ProgrammerController::liveFollowSpotScene() const
{
    for (Scene *s : liveScenes())
        for (quint32 pid : s->palettes())
            if (isFollowSpotPalette(m_doc->palette(pid)))
                return s->id();
    return Function::invalidId();
}

int ProgrammerController::liveCueFadeMs() const
{
    QList<quint32> chasers;
    {
        QMutexLocker locker(&m_stateMutex);
        chasers = m_runningChasers;
    }
    int ms = 1000;
    for (int i = chasers.size() - 1; i >= 0; --i)
        if (Chaser *c = qobject_cast<Chaser *>(m_doc->function(chasers.at(i))))
        {
            const ChaserRunnerStep step = c->currentRunningStep();
            if (step.m_function != nullptr)
            {
                ms = step.m_fadeIn > 600000 ? 1000 : int(step.m_fadeIn);
                break;
            }
        }
    return qMax(500, ms);
}

/* The stick on an Aim look in Design asks what a drag on the plot asks
   (BLOCKING.md, "Moves in a cue"): with Record Moves in Cue on, the move is
   the cue's; off, it is the target's home -- and a target the cue already
   moves stays put, with the reason said. In Operate, and for a playing cue's
   follow spot, the subject is only flown and goes back as ever. */
bool ProgrammerController::stickMayMove(const Scene *scene, StageTarget *target)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    ShowTreeController *st = m_doc->showTree();
    m_followMover->setMovesHome(false);
    if (stickFlies(scene) || st == nullptr)
        return true;
    const quint32 live = mp->liveBlocking();
    if (m_stickMove.moved && m_stickMove.target != target->id())
        commitStickMove();
    const bool record = st->isRecordingMoves() && st->cueBlocking(st->movesCue()) == live;
    if (record || !target->isMovedIn(live))
    {
        if (!m_stickMove.moved)
        {
            m_stickMove.cue = record ? st->movesCue() : Function::invalidId();
            m_stickMove.toHome = !record;
            m_stickMove.target = target->id();
            m_stickMove.set = live;
            m_stickMove.before = target->blocked(live);
            m_stickMove.home = target->position();
        }
        m_followMover->setMovesHome(!record);
        return true;
    }
    if (!m_stickMove.moved)
        m_stickMove = StickMove();
    const bool asks = FollowSpotDrive::shape(2.0 * m_panNorm - 1.0, m_followMover->settings().deadzone, 0) != 0.0
                      || FollowSpotDrive::shape(2.0 * m_tiltNorm - 1.0, m_followMover->settings().deadzone, 0) != 0.0;
    if (asks && !m_stickRefused)
        emit operatorAnnounce(tr("%1 is moved in this cue. To move it with the stick, turn on Record Moves in "
                                 "Cue in the Lighting Studio.").arg(target->name()),
                              ControllerScheme::ImportantPriority);
    m_stickRefused = asks;
    return false;
}

void ProgrammerController::commitStickMove()
{
    const StickMove was = m_stickMove;
    m_stickMove = StickMove();
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *t = mp != nullptr ? mp->stageTarget(was.target) : nullptr;
    if (!was.moved || t == nullptr || m_doc->showTree() == nullptr)
        return;
    if (was.toHome)
    {
        t->keepMovesFrom(was.home);
        mp->notifyStageTargetsChanged();
        return;
    }
    StageTarget::Blocked now = ShowTreeController::targetState(t, was.set);
    if (was.set == MonitorProperties::defaultBlocking())
    {
        now.hasOffset = true;
        now.offset = t->position() - was.home;
        t->setPosition(was.home);
    }
    else
        t->setBlocked(was.set, was.before);
    m_doc->showTree()->recordTargetMoves(was.cue, { { was.target, now } });
}

void ProgrammerController::startRestoreGlide()
{
    const quint32 id = m_flightTarget;
    setFlightTarget(UINT_MAX);
    MonitorProperties *mProps = m_doc->monitorProperties();
    StageTarget *tgt = mProps ? mProps->stageTarget(id) : nullptr;
    // Never flown off its place, or the cue that came puts it somewhere else.
    if (tgt == nullptr || !tgt->isFlownIn(mProps->liveBlocking()))
        return;
    m_flights.insert(id);
    m_glide.active = true;
    m_glide.targetId = id;
    m_glide.from = tgt->positionIn(mProps->liveBlocking());
    m_glide.flight = tgt->flight();
    m_glide.ms = liveCueFadeMs();
    m_glide.elapsedMs = 0;
}

void ProgrammerController::advanceRestoreGlide()
{
    if (!m_glide.active)
        return;
    MonitorProperties *mProps = m_doc->monitorProperties();
    StageTarget *tgt = mProps ? mProps->stageTarget(m_glide.targetId) : nullptr;
    const quint32 live = mProps ? mProps->liveBlocking() : 0;
    // Gone, or put somewhere else meanwhile (a cue, an edit, a move being
    // tried): it is there.
    if (tgt == nullptr || tgt->flight() != m_glide.flight || !tgt->isFlownIn(live) || tgt->isPreviewing())
    {
        // Another flight (a cue follows it again) is not this one's to end.
        if (tgt != nullptr && tgt->flight() == m_glide.flight)
            tgt->land();
        m_glide.active = false;
        return;
    }
    /* A tool works on lights aimed at the subject gliding back: it waits
       where it is until the tool ends or moves off them, then glides on
       (second review of Q253) -- never moved under the operator. */
    if (refreshToolSets(false) && m_toolTargets.contains(m_glide.targetId))
    {
        /* Where it is now is where it goes on from, the whole fade again
           (third review of Q253): never a jump from the old start. */
        m_glide.from = tgt->positionIn(live);
        m_glide.elapsedMs = 0;
        return;
    }
    m_glide.elapsedMs += m_designJoyTimer != nullptr ? m_designJoyTimer->interval() : 20;
    const double t = qMin(1.0, double(m_glide.elapsedMs) / double(qMax(1, m_glide.ms)));
    const double e = t * t * (3.0 - 2.0 * t);          // eased in and out
    if (t < 1.0)
        tgt->glide(live, m_glide.from + (tgt->recordedIn(live) - m_glide.from) * float(e), m_glide.flight);
    else
    {
        tgt->land();
        m_glide.active = false;
    }
    reaimLiveAt(m_glide.targetId);          // whatever still aims at it follows it back
}

bool ProgrammerController::endLiveFollow(quint32 next)
{
    if (m_liveFollowSceneId == Function::invalidId())
        return false;
    quint32 nextPalette = UINT_MAX, nextTarget = UINT_MAX;
    followOf(qobject_cast<Scene *>(m_doc->function(next)), nextPalette, nextTarget);
    if (nextPalette != UINT_MAX && nextTarget != UINT_MAX && nextTarget == m_liveFollowTarget)
    {
        // It tracks into the next cue (the same subject followed): it carries
        // on from where it is -- nothing moves, nothing is put back.
        m_liveFollowSceneId = next;
        m_liveFollowPalette = nextPalette;
        m_flightMode = m_doc->mode();
        return true;
    }
    QLCPalette *look = m_doc->palette(m_liveFollowPalette);
    // Persist: the subject stays where it was driven, for this run.
    if (look != nullptr && look->persistent() && m_flightMode == m_doc->mode())
        setFlightTarget(UINT_MAX);
    else
        startRestoreGlide();            // back where the show has it, over the cue's fade
    m_liveFollowSceneId = Function::invalidId();
    m_liveFollowPalette = UINT_MAX;
    m_liveFollowTarget = UINT_MAX;
    m_stageAimValid = false;
    return false;
}

bool ProgrammerController::showHasFollowSpot() const
{
    for (Function *f : m_doc->functionsByType(Function::SceneType))
        if (hasFollowSpotLook(f->id()))
            return true;
    return false;
}

bool ProgrammerController::hasFollowSpotLook(quint32 sceneId) const
{
    const Scene *scene = qobject_cast<const Scene *>(m_doc->function(sceneId));
    if (scene == nullptr)
        return false;
    for (quint32 pid : scene->palettes())
        if (isFollowSpotPalette(m_doc->palette(pid)))
            return true;
    return false;
}

Scene *ProgrammerController::joystickScene()
{
    /* Who has the stick: a follow spot open in the Workbench (it is being
       programmed), else the follow spot of a cue playing now, else the
       Workbench's scene (its Aim look is dragged). Before 0.4.0 any scene
       open in the Workbench won -- and one nearly always is, so a cue's
       follow spot never moved and nothing said it was following. */
    const bool benchFollows = m_focusedSceneId != Function::invalidId()
                              && hasFollowSpotLook(m_focusedSceneId);
    quint32 live = Function::invalidId();
    bool looked = false;
    if (!benchFollows)
    {
        // Look the running cues over ten times a second, not on every tick.
        if (m_liveFollowScanTicks <= 0)
        {
            m_liveFollowScanResult = liveFollowSpotScene();
            m_liveFollowScanTicks = 5;
            looked = true;
        }
        --m_liveFollowScanTicks;
        live = m_liveFollowScanResult;
    }

    if (live != m_liveFollowSceneId)
    {
        /* The cue's follow spot went, or another came. Following the same
           subject on (the layer tracks), it carries on untouched. Else a
           Persist look leaves its subject where it was driven, and any other
           glides back over the cue's fade -- the show is not edited by flying
           a spot in it, and no cue change makes the beam jump. */
        if (!endLiveFollow(live) && live != Function::invalidId())
        {
            m_liveFollowSceneId = live;
            followOf(qobject_cast<Scene *>(m_doc->function(live)), m_liveFollowPalette, m_liveFollowTarget);
            if (m_glide.active && m_glide.targetId == m_liveFollowTarget)
                m_glide.active = false;         // followed again: it stays where it is
            seedStageAim(live, true);
        }
    }
    if (looked)
        landStrays();

    const quint32 id = live != Function::invalidId() ? live : m_focusedSceneId;
    return id == Function::invalidId() ? nullptr : qobject_cast<Scene*>(m_doc->function(id));
}

void ProgrammerController::updateFollowSpotStatus(Scene *scene)
{
    FollowSpotStatus st;
    if (scene != nullptr)
    {
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (isFollowSpotPalette(p) && st.paletteId == UINT_MAX)
                st.paletteId = pid;
            else if (p != nullptr && p->type() == QLCPalette::Aim)
                st.targetId = p->stageTargetId();
        }
        if (st.paletteId != UINT_MAX)
        {
            st.sceneId = scene->id();
            st.live = scene->id() == m_liveFollowSceneId;
            st.speed = m_followMover->multiplier();
            st.speedShown = st.speed != 1.0
                            || (m_followSpeedClock.isValid() && m_followSpeedClock.elapsed() < 2000);
            /* The size: worked out again five times a second, or at once
               when the pad or Save Positions changed it (one runner look-up
               each time), else as it was. */
            if (st.paletteId != m_followStatus.paletteId || st.targetId != m_followStatus.targetId
                || m_followSizeDirty || --m_followSizeScanTicks <= 0)
            {
                fillFollowSpotSize(st);
                m_followSizeScanTicks = 10;
                m_followSizeDirty = false;
            }
            else
            {
                st.framing = m_followStatus.framing;
                st.scalePct = m_followStatus.scalePct;
                st.sizeCm = m_followStatus.sizeCm;
                st.beamDeg = m_followStatus.beamDeg;
                st.padSet = m_followStatus.padSet;
            }
            const bool stepped = m_followSizeClock.isValid() && m_followSizeClock.elapsed() < 2000;
            st.sizeShown = st.padSet || stepped;
            st.limit = stepped || st.padSet ? m_followLimit : 0;
            if (m_followSavedClock.isValid() && m_followSavedClock.elapsed() < 3000)
                st.saved = m_followSaved;
            st.settingFacing = m_recalHeld;
            if (!m_recalHeld && m_facingSaidClock.isValid() && m_facingSaidClock.elapsed() < 4000)
            {
                st.facingSaid = m_facingSaid;
                st.facingShort = m_facingShort;
            }
            /* A tool working on its lights holds it (Q253): said, and
               everything pushed on it let go. */
            st.heldBy = toolOnSpotLights(st.sceneId, st.targetId, true);
            if (!stickPatched())
                st.state = FollowSpotStatus::NoStick;
            else if (m_followMovedClock.isValid() && m_followMovedClock.elapsed() < 400)
                st.state = FollowSpotStatus::Moving;
            else
                st.state = FollowSpotStatus::Holding;
        }
        else
            st.targetId = UINT_MAX;
    }
    syncSpotHold(st.heldBy);
    if (st != m_followStatus)
    {
        const bool onOff = (st.state == FollowSpotStatus::Off) != (m_followStatus.state == FollowSpotStatus::Off);
        /* The follow spot gone: its fine stick lets go (a held right stick
           is not carried into the next one). */
        if (onOff && st.state == FollowSpotStatus::Off)
        {
            centreFineSticks();
            m_recalHeld = false;    // nor an unfinished facing push
            m_recalUniverse = UINT_MAX;
        }
        m_followStatus = st;
        if (onOff)
            refreshControllerKeepAlive();
        emit followSpotStatusChanged();
    }
}

QString ProgrammerController::followSpotSpeedText(double multiplier)
{
    return tr("Speed ×%1").arg(QLocale().toString(multiplier, 'g', 3));
}

QString ProgrammerController::followSpotSizeText(const FollowSpotStatus &st)
{
    QString text;
    if (st.framing != FollowSpotFraming::Custom)
        text = tr("%1 %2%").arg(FollowSpotFraming::framingName(st.framing),
                                QLocale().toString(qRound(st.scalePct)));
    else if (st.sizeCm > 0.0)
        text = tr("Width %1").arg(MeasurementUnits::formatLength(st.sizeCm * 10.0));
    else if (st.beamDeg > 0.0)
        text = tr("Beam %1°").arg(QLocale().toString(qRound(st.beamDeg)));
    else
        return QString();
    if (st.limit > 0)
        text += tr(" (widest)");
    else if (st.limit < 0)
        text += tr(" (narrowest)");
    return text;
}

QString ProgrammerController::followSpotSavedText(const FollowSpotStatus &st)
{
    if (st.framing != FollowSpotFraming::Custom)
        return tr("Saved: %1 at %2%").arg(FollowSpotFraming::framingName(st.framing),
                                          QLocale().toString(qRound(st.scalePct)));
    if (st.sizeCm > 0.0)
        return tr("Saved: Width %1").arg(MeasurementUnits::formatLength(st.sizeCm * 10.0));
    if (st.beamDeg > 0.0)
        return tr("Saved: Beam %1°").arg(QLocale().toString(qRound(st.beamDeg)));
    return QString();
}

bool ProgrammerController::followSpotLook(quint32 look, FollowSpotFraming::Look &l,
                                          FollowSpotFraming::Pad &pad) const
{
    /* What the effect plays now (a live control over the look's) and the
       pad's change for the run, one look-up; the look's own when it is not
       playing. */
    pad = FollowSpotFraming::Pad();
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (runner != nullptr && runner->followSpotSize(look, l, pad))
        return true;
    const QLCPalette *pal = m_doc->palette(look);
    l = pal != nullptr ? FollowSpotFraming::fromParams(pal->effectParamValues()) : FollowSpotFraming::Look();
    return false;
}

FollowSpotFraming::Mode ProgrammerController::followSpotMode(const FollowSpotFraming::Look &l,
                                                             quint32 targetId)
{
    // A size on the subject needs a subject (free-fly has no throw to it).
    if (targetId != UINT_MAX && l.framing != FollowSpotFraming::Custom)
        return FollowSpotFraming::ScaleMode;
    if (targetId != UINT_MAX && l.widthCm > 0.0)
        return FollowSpotFraming::WidthMode;
    return FollowSpotFraming::BeamMode;
}

void ProgrammerController::fillFollowSpotSize(FollowSpotStatus &st) const
{
    FollowSpotFraming::Look l;
    FollowSpotFraming::Pad pad;
    followSpotLook(st.paletteId, l, pad);
    st.framing = FollowSpotFraming::Custom;
    st.scalePct = 100.0;
    st.sizeCm = st.beamDeg = 0.0;
    switch (followSpotMode(l, st.targetId))
    {
    case FollowSpotFraming::ScaleMode:
        st.framing = l.framing;
        st.scalePct = l.scale * pad.scale * 100.0;
        break;
    case FollowSpotFraming::WidthMode:
        st.sizeCm = pad.widthCm > 0.0 ? pad.widthCm : l.widthCm;
        break;
    default:
        st.beamDeg = FollowSpotFraming::beamDeg(l, pad);
        break;
    }
    st.padSet = pad.isSet();
}

QList<Fixture *> ProgrammerController::followSpotZoomHeads(const Scene *scene) const
{
    QList<Fixture *> out;
    if (scene == nullptr)
        return out;
    QList<quint32> fids = scene->fixtures();
    for (quint32 gid : scene->fixtureGroups())
        if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
            fids << g->fixtureList();
    for (quint32 fid : fids)
    {
        Fixture *fx = m_doc->fixture(fid);
        double lo = 0.0, hi = 0.0;
        if (fx != nullptr && !out.contains(fx) && RigHeads::hasZoomChannel(fx) && RigHeads::lensRange(fx, lo, hi))
            out << fx;
    }
    return out;
}

int ProgrammerController::followSpotLensLimit(const Scene *scene, quint32 targetId,
                                              const FollowSpotFraming::Look &l,
                                              const FollowSpotFraming::Pad &pad, double beamDeg) const
{
    /* Where the heads' lenses are with this size: +1 every head is at its
       widest (it asks for wider), -1 every one at its narrowest, 0 one or
       more can still go either way -- each from its own throw (the same
       FollowSpotFraming the effect sizes it with). */
    const QList<Fixture *> heads = followSpotZoomHeads(scene);
    MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp != nullptr && targetId != UINT_MAX ? mp->stageTarget(targetId) : nullptr;
    int wide = 0, narrow = 0, counted = 0;
    for (Fixture *fx : heads)
    {
        double lo = 0.0, hi = 0.0;
        RigHeads::lensRange(fx, lo, hi);
        double want = beamDeg;
        if (beamDeg <= 0.0)
        {
            AimSolver::Frame frame;
            if (t == nullptr || !AimSolver::frameFor(m_doc, fx->id(), frame))
                continue;
            const QVector3D subject = mp->targetAimPoint(t, true);
            const QVector3D to = subject - frame.position;
            const double dist = double(to.length());
            const double level = dist > 0.01 ? std::hypot(double(to.x()), double(to.y())) / dist : 1.0;
            want = FollowSpotFraming::angleFor(
                       FollowSpotFraming::widthM(l, pad, double(mp->targetFigureHeight(t)), level), dist);
        }
        if (want <= 0.0)
            continue;
        ++counted;
        if (want >= hi - 1e-6)
            ++wide;
        if (want <= lo + 1e-6)
            ++narrow;
    }
    if (counted == 0)
        return 0;
    return wide == counted ? 1 : narrow == counted ? -1 : 0;
}

bool ProgrammerController::stepFollowSpotSize(int dir)
{
    const FollowSpotStatus &st = m_followStatus;
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (st.state == FollowSpotStatus::Off || st.paletteId == UINT_MAX || runner == nullptr
        || !runner->isPlaying(st.paletteId))
        return false;
    const Scene *scene = qobject_cast<const Scene *>(m_doc->function(st.sceneId));
    FollowSpotFraming::Look l;
    FollowSpotFraming::Pad pad;
    followSpotLook(st.paletteId, l, pad);
    const FollowSpotFraming::Mode mode = followSpotMode(l, st.targetId);
    const int dirSign = dir > 0 ? 1 : -1;
    FollowSpotFraming::Pad to = pad;
    if (mode == FollowSpotFraming::BeamMode)
    {
        // The angle: the pad's, the look's, else what the heads have now.
        double beam = FollowSpotFraming::beamDeg(l, pad);
        const QList<Fixture *> heads = followSpotZoomHeads(scene);
        if (heads.isEmpty())
            return false;       // nothing to zoom
        double lo = 1.0e9, hi = 0.0;
        for (Fixture *fx : heads)
        {
            double a = 0.0, b = 0.0;
            RigHeads::lensRange(fx, a, b);
            lo = qMin(lo, a);
            hi = qMax(hi, b);
            if (beam <= 0.0)
                beam = RigHeads::beamAngle(fx, fx->channelValues());
        }
        beam = qBound(lo, beam, hi);
        // A whole degree, at least one a step, and only as far as a lens goes.
        double next = std::round(beam * (dirSign > 0 ? kFollowSizeStep : 1.0 / kFollowSizeStep));
        if (dirSign > 0 && next < beam + 0.5)
            next = std::round(beam) + 1.0;
        else if (dirSign < 0 && next > beam - 0.5)
            next = std::round(beam) - 1.0;
        next = qBound(qMax(lo, kFollowBeamMinDeg), next, qMin(hi, kFollowBeamMaxDeg));
        m_followLimit = next >= hi - 1e-6 ? 1 : next <= lo + 1e-6 ? -1 : 0;
        if (qAbs(next - beam) < 0.01)
            return false;
        to.beamDeg = next;
    }
    else
    {
        // Nothing to zoom: no step that would change nothing.
        if (followSpotZoomHeads(scene).isEmpty())
            return false;
        // At the lens's limit for every head already: no further that way.
        const int now = followSpotLensLimit(scene, st.targetId, l, pad, 0.0);
        if (now == dirSign)
        {
            m_followLimit = now;
            return false;
        }
        if (mode == FollowSpotFraming::ScaleMode)
        {
            // Ten points of the Framing Size a step (on the look's own).
            // To the next ten up or down (105% -> 110% or 100%).
            const double total = l.scale * pad.scale * 100.0;
            double next = dirSign > 0 ? std::floor(total / 10.0 + 1e-6) * 10.0 + 10.0
                                      : std::ceil(total / 10.0 - 1e-6) * 10.0 - 10.0;
            next = qBound(kFollowScaleMinPct, next, kFollowScaleMaxPct);
            if (qAbs(next - total) < 0.01)
                return false;
            to.scale = next / (l.scale * 100.0);
        }
        else
        {
            /* To the unit's own grain (a whole inch in feet and inches, a
               whole centimetre in metric), at least one a step, and the
               limits on the grain too. */
            const double width = pad.widthCm > 0.0 ? pad.widthCm : l.widthCm;
            const MeasurementUnits::LengthUnit u = MeasurementUnits::preferredLength();
            const double grain = u == MeasurementUnits::Feet || u == MeasurementUnits::Inches ? 2.54 : 1.0;
            double next = std::round(width * (dirSign > 0 ? kFollowSizeStep : 1.0 / kFollowSizeStep) / grain) * grain;
            if (dirSign > 0 && next < width + grain * 0.5)
                next = std::round(width / grain) * grain + grain;
            else if (dirSign < 0 && next > width - grain * 0.5)
                next = std::round(width / grain) * grain - grain;
            next = qBound(std::ceil(kFollowSizeMinCm / grain) * grain, next,
                          std::floor(kFollowSizeMaxCm / grain) * grain);
            if (qAbs(next - width) < 0.01)
                return false;
            to.widthCm = next;
        }
        m_followLimit = followSpotLensLimit(scene, st.targetId, l, to, 0.0);
    }
    return runner->setFollowSpotPad(st.paletteId, to);
}

bool ProgrammerController::keepFollowSpotSize()
{
    /* The pad's change, into the look it was made on -- the follow spot the
       stick has (a running cue's or the Workbench's) and any in the
       Workbench's scene -- as one undo step. The Framing stays: its size is
       kept as the Framing Size. */
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (runner == nullptr)
        return false;
    QList<quint32> looks;
    if (m_followStatus.paletteId != UINT_MAX)
        looks << m_followStatus.paletteId;
    if (const Scene *bench = qobject_cast<const Scene *>(m_doc->function(m_focusedSceneId)))
        for (quint32 pid : bench->palettes())
            if (!looks.contains(pid) && isFollowSpotPalette(m_doc->palette(pid)))
                looks << pid;
    QList<quint32> kept;
    QString said;
    for (quint32 pid : looks)
    {
        FollowSpotFraming::Look l;
        FollowSpotFraming::Pad pad;
        if (!followSpotLook(pid, l, pad) || !pad.isSet())
            continue;
        kept << pid;
        FollowSpotStatus st;
        st.targetId = pid == m_followStatus.paletteId ? m_followStatus.targetId : UINT_MAX;
        if (pid != m_followStatus.paletteId)
            if (const Scene *bench = qobject_cast<const Scene *>(m_doc->function(m_focusedSceneId)))
                for (quint32 q : bench->palettes())
                    if (const QLCPalette *a = m_doc->palette(q))
                        if (a->type() == QLCPalette::Aim)
                            st.targetId = a->stageTargetId();
        st.paletteId = pid;
        fillFollowSpotSize(st);
        if (said.isEmpty())
            said = followSpotSavedText(st);
    }
    if (kept.isEmpty())
        return false;
    auto change = [this, runner, kept]() {
        for (quint32 pid : kept)
        {
            QLCPalette *look = m_doc->palette(pid);
            FollowSpotFraming::Look l;
            FollowSpotFraming::Pad pad;
            if (look == nullptr || !followSpotLook(pid, l, pad))
                continue;
            if (pad.scale != 1.0)
                look->setEffectParamValue(FollowSpotFraming::scaleKey(), std::round(l.scale * pad.scale * 100.0));
            if (pad.widthCm > 0.0)
                look->setEffectParamValue(FollowSpotFraming::widthKey(), pad.widthCm);
            if (pad.beamDeg > 0.0)
                look->setEffectParamValue(FollowSpotFraming::beamKey(), pad.beamDeg);
            runner->setFollowSpotPad(pid, FollowSpotFraming::Pad());
            runner->updateEffectParams(pid);
        }
    };
    if (m_doc->paletteOps() != nullptr)
        m_doc->paletteOps()->effectParamStep(tr("Keep the follow spot's size"), kept, change);
    else
    {
        change();
        m_doc->setModified();
    }
    m_followSaved = said;
    m_followSavedClock.restart();
    m_followSizeDirty = true;
    if (!said.isEmpty())
        tellOperator(said, ControllerScheme::ConfirmPriority);
    for (quint32 pid : kept)
        emit followSpotLookKept(pid);
    updateFollowSpotStatus(joystickScene());
    return true;
}

double ProgrammerController::followSpotTopSpeed() const
{
    return m_followMover->settings().topSpeed;
}

void ProgrammerController::applyFollowSpotSettings(Scene *scene)
{
    FollowSpotDrive::Settings s;
    /* The profile's deadzone is a share of half the travel (0.05 is 10% of
       the stick's -1..1); never less than the half step an 8-bit reading
       rests off the middle (127 of 0..255). */
    s.deadzone = qMax(0.02, 2.0 * double(m_joystickDeadzone));
    quint32 look = UINT_MAX;
    if (scene != nullptr)
        for (quint32 pid : scene->palettes())
            if (isFollowSpotPalette(m_doc->palette(pid)))
            {
                look = pid;
                break;
            }
    if (look == UINT_MAX)
    {
        // A plain Aim look dragged in the Workbench: Jog speed, straight.
        s.topSpeed = 2.0 * double(m_joystickSensitivity);
        s.expo = 0.0;
        m_followMover->setSettings(s);
        return;
    }
    /* The follow spot's own: what its effect plays now (a cue's own value,
       else the look's, else the script's), or the look's when it is not
       playing yet. */
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    const QLCPalette *pal = m_doc->palette(look);
    auto param = [&](const QString &name, double fallback) {
        bool ok = false;
        const double v = runner != nullptr ? runner->paramValue(look, name, &ok) : 0.0;
        if (ok)
            return v;
        return pal != nullptr ? pal->effectParamValues().value(name, fallback) : fallback;
    };
    s.topSpeed = param(QStringLiteral("topSpeed"), FollowSpotDrive::kDefaultTopSpeed * 100.0) / 100.0;
    s.fineShare = param(QStringLiteral("fineStick"), FollowSpotDrive::kDefaultFineShare * 100.0) / 100.0;
    s.expo = param(QStringLiteral("responseCurve"), FollowSpotDrive::kDefaultExpo * 100.0) / 100.0;
    m_followMover->setSettings(s);
}

void ProgrammerController::applyFollowSpotSticks()
{
    /* Deflection -1..1 from the 0..1 reading (0 and 255 are the ends,
       either way the same). Pushed up -- a HID stick's 0 -- moves the
       subject up the stage, as it always has. The HID plugin has already
       taken out a learnt rest point (Centre Sticks). */
    const double cx = 2.0 * m_panNorm - 1.0, cy = -(2.0 * m_tiltNorm - 1.0);
    const double fx = 2.0 * m_fineNormX - 1.0, fy = -(2.0 * m_fineNormY - 1.0);
    if (m_recalHeld)
    {
        /* LS held to set the facing: the furthest push of either stick is
           where centre stage is; the subject holds meanwhile. */
        for (const QPointF &p : { QPointF(cx, cy), QPointF(fx, fy) })
            if (std::hypot(p.x(), p.y()) > std::hypot(m_recalX, m_recalY))
            {
                m_recalX = p.x();
                m_recalY = p.y();
            }
        m_followMover->setSticks(0.0, 0.0, 0.0, 0.0);
        return;
    }
    /* The operator's right and up: the mover turns them by the way the
       operator faces (setFollowSpotOperator()). */
    m_followMover->setSticks(cx, cy, fx, fy);
}

QVariantMap ProgrammerController::joystickData() const
{
    QVariantMap jd;
    jd[QStringLiteral("pan")]  = double(m_panNorm);
    jd[QStringLiteral("tilt")] = double(m_tiltNorm);
    // Sensitivity and deadzone are global joystick settings (not per-effect).
    jd[QStringLiteral("sensitivity")] = double(m_joystickSensitivity);
    jd[QStringLiteral("deadzone")]    = double(m_joystickDeadzone);
    /* The follow spot's speed on the stage now (metres a second, x right,
       y up the stage), smoothed, Top Speed and the speed step in it: a
       free-flying followspot turns it into pan and tilt. */
    if (m_followMover != nullptr && m_followMover->isOn())
    {
        const QPointF v = m_followMover->velocity();
        jd[QStringLiteral("vx")] = v.x();
        jd[QStringLiteral("vy")] = v.y();
        if (MonitorProperties *mp = m_doc->monitorProperties())
        {
            const QVector3D c = mp->stageCentre();
            jd[QStringLiteral("cx")] = double(c.x());
            jd[QStringLiteral("cy")] = double(c.y());
            jd[QStringLiteral("cz")] = double(c.z());
        }
    }
    return jd;
}

void ProgrammerController::publishFollowSpotVelocity()
{
    // While it moves, every tick; once more when it has stopped.
    const bool active = m_followMover->isActive();
    if (!active && !m_followVelocitySent)
        return;
    m_followVelocitySent = active;
    if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
        runner->setDataChannel(QStringLiteral("joystick"), joystickData());
}

bool ProgrammerController::followSpotTakes(quint32 universe, quint32 channel, int role, uchar value)
{
    if (m_followStatus.state == FollowSpotStatus::Off)
        return false;
    // Not this pad's job (CONTROLLER_JOBS.md 7): its fine stick, speed and size do nothing.
    if (!m_controllerJobs->has(universe, ControllerJobs::FollowSpot))
        return false;
    // A control the Control Map fires something with is that, not this.
    if (m_doc->controlMap() != nullptr && m_doc->controlMap()->isBound(universe, channel))
        return false;
    if (role == GamepadRole::RightX || role == GamepadRole::RightY)
    {
        /* This pad's own share, by axis (H-A); a pad first heard is at
           rest. The same pad seen twice is one share (Q253). */
        const quint32 slot = fineSlot(universe);
        const quint64 key = (quint64(slot) << 1) | (role == GamepadRole::RightX ? 0u : 1u);
        if (m_fineLatched.contains(key))
        {
            // Held through a hold or a tool: nothing until it has been centred.
            if (!spotStickCentred(value / 255.0f))
                return true;
            m_fineLatched.remove(key);
        }
        QPointF &mine = m_finePads.insert(slot, m_finePads.value(slot, QPointF(0.5, 0.5))).value();
        (role == GamepadRole::RightX ? mine.rx() : mine.ry()) = value / 255.0;
        combineFineSticks();
        if (m_recalHeld)
            applyFollowSpotSticks();
        return true;
    }
    /* Hold LS (L3) and push a stick toward centre stage: on its release the
       facing is set from the push, to 15 degrees -- the operator turns the
       stick to where they really stand without leaving the pad. View + LS
       stays Centre Sticks. */
    if (role == GamepadRole::LS && !m_heldRoles.contains(GamepadRole::Back) && !m_centreChord)
    {
        if (value > 0 && !m_recalHeld)
        {
            m_recalHeld = true;
            m_recalUniverse = universe;
            m_recalX = m_recalY = 0.0;
            m_facingSaidClock.invalidate();
            applyFollowSpotSticks();
            tellOperator(tr("Push a stick toward centre stage, then let go of the stick click."),
                         ControllerScheme::ConfirmPriority);
            updateFollowSpotStatus(joystickScene());     // the footer says it at once
        }
        else if (value == 0 && m_recalHeld)
        {
            finishFacingRecalibration();
        }
        return true;
    }
    /* One pad listed twice sends each D-pad press on both lines: the
       first line's is the step, its copy nothing (one press, one step). */
    const bool dpad = role == GamepadRole::DpadUp || role == GamepadRole::DpadDown
                      || role == GamepadRole::DpadRight || role == GamepadRole::DpadLeft;
    const bool dpadCopy = dpad && value > 0 && downOnTwinLine(universe, role);
    if (role == GamepadRole::DpadUp || role == GamepadRole::DpadDown)
    {
        if (value > 0 && !dpadCopy)
        {
            m_followMover->stepMultiplier(role == GamepadRole::DpadUp ? 1 : -1);
            m_followSpeedClock.restart();
            tellOperator(followSpotSpeedText(m_followMover->multiplier()), ControllerScheme::ConfirmPriority);
            updateFollowSpotStatus(joystickScene());
        }
        return true;
    }
    /* D-pad Right and Left: open and close the beam, as a spot operator
       works the iris while following -- its size on the subject, or its
       beam angle with no size set. For the run; Save Positions keeps it. */
    if (role == GamepadRole::DpadRight || role == GamepadRole::DpadLeft)
    {
        if (value > 0 && !dpadCopy)
        {
            const bool changed = stepFollowSpotSize(role == GamepadRole::DpadRight ? 1 : -1);
            m_followSizeClock.restart();
            m_followSavedClock.invalidate();
            m_followSizeDirty = true;
            updateFollowSpotStatus(joystickScene());
            const bool zooms = !followSpotZoomHeads(qobject_cast<const Scene *>(
                                   m_doc->function(m_followStatus.sceneId))).isEmpty();
            const QString said = followSpotSizeText(m_followStatus);
            tellOperator(zooms && !said.isEmpty() ? said : tr("No zoom to size the beam with"),
                         ControllerScheme::ConfirmPriority);
            // Something for Save Positions to keep.
            if (changed)
                emit designPositionWritten();
        }
        return true;
    }
    return false;
}

QString ProgrammerController::followSpotStatusText() const
{
    const FollowSpotStatus &st = m_followStatus;
    if (st.state == FollowSpotStatus::Off)
        return tr("Follow spot off");
    // Persist: where it is driven is where it stays, after the cue too.
    const QLCPalette *look = m_doc->palette(st.paletteId);
    const QString persists = look != nullptr && look->persistent() ? tr(" · persists") : QString();
    QString who;
    if (st.targetId != UINT_MAX)
        if (MonitorProperties *mp = m_doc->monitorProperties())
            if (StageTarget *t = mp->stageTarget(st.targetId))
                who = t->name();
    switch (st.state)
    {
    case FollowSpotStatus::NoStick:
        return who.isEmpty()
            ? tr("Follow spot on, flown by hand -- but no controller with a stick is patched as an input, so it doesn't move")
            : tr("Following %1, which doesn't move -- patch a controller as an input (Connections) to move it").arg(who);
    default:
        break;
    }
    const QString stick = followSpotStickName();
    QString on = stick.isEmpty() ? QString() : tr(" · %1").arg(stick);
    // Where the operator stands, when it isn't front of house (the subject's moves only).
    const QString from = st.targetId != UINT_MAX ? followSpotOperator().viewpointText() : QString();
    if (!from.isEmpty())
        on += QStringLiteral(" · ") + from;
    if (st.settingFacing)
        on += QStringLiteral(" · ") + padText(tr("setting the facing: push a stick toward centre stage, "
                                                "then let go of {LS}"));
    else if (!st.facingSaid.isEmpty())
        on += QStringLiteral(" · ") + st.facingSaid;
    if (st.speedShown)
        on += QStringLiteral(" · ") + followSpotSpeedText(st.speed);
    if (!st.saved.isEmpty())
        on += QStringLiteral(" · ") + st.saved;
    else if (st.sizeShown && !followSpotSizeText(st).isEmpty())
        on += QStringLiteral(" · ") + followSpotSizeText(st);
    // A tool on its lights (Q253): it holds, and the line says why.
    if (!st.heldBy.isEmpty())
        return (who.isEmpty() ? tr("Follow spot") : tr("Following %1").arg(who)) + on
               + QStringLiteral(" · ") + followSpotHeldText(st.heldBy);
    // Setting the facing: the subject holds still, and the line says why.
    if (st.settingFacing)
        return (who.isEmpty() ? tr("Follow spot") : tr("Following %1").arg(who)) + on;
    if (st.state == FollowSpotStatus::Moving)
        return (who.isEmpty() ? tr("Follow spot · flying") : tr("Following %1 · moving").arg(who)) + on + persists;
    return who.isEmpty() ? tr("Follow spot%1 · holding%2 (move the stick to fly it)").arg(on, persists)
                         : tr("Following %1%2 · holding%3 (move the stick to move it)").arg(who, on, persists);
}

bool ProgrammerController::hasFollowSpotInput() const
{
    if (!m_controllerInputConnected || !stickPatched())
        return false;
    if (!m_boundFromProfile)
        return true;
    // Found on a pad: that pad still has it (its profile, its roles).
    const Stick s = findStick();
    return (s.pan || s.tilt) && s.universe == (m_panBound ? m_panUniverse : m_tiltUniverse);
}

void ProgrammerController::setJoystickSensitivity(float s)
{
    m_joystickSensitivity = qBound(0.1f, s, 10.0f);
    emit joystickSensitivityChanged(m_joystickSensitivity);
}

void ProgrammerController::setFocusedPalette(quint32 paletteId)
{
    // Guard the focus ID: routeProgrammerEditByChannelType() reads it on the DMX
    // thread (VCSlider::writeDMXParameter).
    QMutexLocker locker(&m_stateMutex);
    m_focusedPaletteId = paletteId;
}

QLCPalette::PaletteType ProgrammerController::channelGroupToPaletteType(int g)
{
    switch (g)
    {
    case QLCChannel::Intensity: return QLCPalette::Dimmer;
    case QLCChannel::Red:
    case QLCChannel::Green:
    case QLCChannel::Blue:
    case QLCChannel::White:
    case QLCChannel::Amber:
    case QLCChannel::UV:
    case QLCChannel::Cyan:
    case QLCChannel::Magenta:
    case QLCChannel::Yellow:
    case QLCChannel::Colour:    return QLCPalette::Color;
    case QLCChannel::Pan:       return QLCPalette::Pan;   // also accepts PanTilt
    case QLCChannel::Tilt:      return QLCPalette::Tilt;  // also accepts PanTilt
    case QLCChannel::Shutter:   return QLCPalette::Shutter;
    case QLCChannel::Gobo:      return QLCPalette::Gobo;
    case QLCChannel::Beam:      return QLCPalette::Beam;
    case QLCChannel::Effect:    return QLCPalette::Effect;
    default:                    return QLCPalette::Undefined;
    }
}

bool ProgrammerController::paletteTypeMatchesChannel(QLCPalette::PaletteType palType,
                                                     int qlcChannelGroup,
                                                     int /*groupIndex*/)
{
    QLCPalette::PaletteType wanted = channelGroupToPaletteType(qlcChannelGroup);
    if (wanted == QLCPalette::Undefined)
        return false;
    if (palType == wanted)
        return true;
    // Pan and Tilt channels can both be served by a combined PanTilt palette.
    if ((wanted == QLCPalette::Pan || wanted == QLCPalette::Tilt)
            && palType == QLCPalette::PanTilt)
        return true;
    return false;
}

int ProgrammerController::positionMaxDegrees(int qlcChannelGroup, const Fixture *ref)
{
    // Mirrors Fixture::positionToValues(), which is the consumer of the value
    // we are about to store.
    const int fallback = (qlcChannelGroup == QLCChannel::Pan) ? 360 : 270;
    if (ref == NULL || ref->fixtureMode() == NULL)
        return fallback;

    const Fixture::EffectiveBeam eb = ref->effectiveBeam();
    const int max = int((qlcChannelGroup == QLCChannel::Pan) ? eb.panMax : eb.tiltMax);
    return (max > 0) ? max : fallback;
}

ProgrammerController::PaletteEditOutcome
ProgrammerController::updatePaletteForChannelType(QLCPalette *pal,
                                                   int qlcChannelGroup,
                                                   int groupIndex,
                                                   uchar rawValue,
                                                   const Fixture *ref)
{
    switch (pal->type())
    {
    case QLCPalette::Color:
    {
        // Use the composite programmer color, same as updatePaletteForEdit.
        const QColor c(m_programmerColor.red(),
                       m_programmerColor.green(),
                       m_programmerColor.blue());
        const QString nv = c.name();
        if (pal->value().toString() == nv)
            return PaletteUnchanged;
        pal->setValue(nv);
        return PaletteChanged;
    }

    case QLCPalette::Gobo:
        // A gobo by name: the edit picks the slot for this fixture's type
        // only; the others keep finding theirs by the name.
        if (pal->isGoboByName() && ref != NULL && !QLCPalette::definitionKey(ref).isEmpty())
        {
            const QString def = QLCPalette::definitionKey(ref);
            if (pal->goboValueFor(ref) == int(rawValue) && pal->goboValues().contains(def))
                return PaletteUnchanged;
            pal->setGoboValue(def, int(rawValue));
            return PaletteChanged;
        }
        Q_FALLTHROUGH();
    case QLCPalette::Dimmer:
    case QLCPalette::Shutter:
        if (pal->intValue1() == int(rawValue))
            return PaletteUnchanged;
        pal->setValue(int(rawValue));
        return PaletteChanged;

    // Pan/Tilt palettes store DEGREES, not a percentage: valuesFromFixtures()
    // hands the stored value to Fixture::positionToValues() as degrees. Scaling
    // the raw slider value to 0-100 would aim a 540-degree mover at 100 degrees
    // (~18% of travel) at full-fader, and bake that wrong number into the file.
    case QLCPalette::Pan:
    case QLCPalette::Tilt:
    {
        const int maxDeg = positionMaxDegrees(qlcChannelGroup, ref);
        const int deg = int(rawValue) * maxDeg / 255;
        if (pal->intValue1() == deg)
            return PaletteUnchanged;
        pal->setValue(deg);
        return PaletteChanged;
    }

    case QLCPalette::PanTilt:
    {
        const int maxDeg = positionMaxDegrees(qlcChannelGroup, ref);
        const int deg = int(rawValue) * maxDeg / 255;
        if (qlcChannelGroup == QLCChannel::Pan)
        {
            if (pal->intValue1() == deg)
                return PaletteUnchanged;
            pal->setValue(deg, pal->intValue2());
        }
        else // Tilt
        {
            if (pal->intValue2() == deg)
                return PaletteUnchanged;
            pal->setValue(pal->intValue1(), deg);
        }
        return PaletteChanged;
    }

    case QLCPalette::Beam:
    {
        // Beam palette stores [focus, frost, iris] as intValue1/2/3.
        // groupIndex 0 = focus (primary Beam), 1 = zoom/secondary.
        const int idx = (groupIndex <= 0) ? 0 : 1;
        QVariantList vals = pal->values();
        while (vals.size() <= idx)
            vals.append(0);
        if (vals.at(idx).toInt() == int(rawValue))
            return PaletteUnchanged;
        vals[idx] = int(rawValue);
        pal->setValues(vals);
        return PaletteChanged;
    }

    default:
        return PaletteCantDerive;
    }
}

void ProgrammerController::beginSceneEdit(Scene *scene)
{
    if (scene == NULL)
        return;

    {
        QMutexLocker locker(&m_stateMutex);
        if (m_editedScenes.contains(scene->id()))
            return;
    }

    // Built OUTSIDE the lock: these are calls out into Scene and Doc, and
    // m_stateMutex must never be held across a call that could take another
    // engine lock (see the m_stateMutex comment in the header).
    SceneSnapshot snap;
    snap.values = scene->values();
    snap.fixtures = scene->fixtures();
    snap.fixtureGroups = scene->fixtureGroups();
    snap.palettes = scene->palettes();
    foreach (quint32 pid, snap.palettes)
    {
        QLCPalette *pal = m_doc->palette(pid);
        if (pal != NULL)
            snap.paletteValues.insert(pid, pal->values());
    }

    bool wasClean = false;
    {
        QMutexLocker locker(&m_stateMutex);
        // Re-check under the lock: another thread may have flagged this scene
        // while we were building the snapshot above.
        if (m_editedScenes.contains(scene->id()))
            return;
        wasClean = m_programmerValues.isEmpty() && m_editedScenes.isEmpty();
        m_sceneSnapshots.insert(scene->id(), snap);
        m_editedScenes.insert(scene->id());
    }
    if (wasClean)
        emit programmerDirtyChanged(true);
}

void ProgrammerController::restoreSceneFromSnapshot(Scene *scene, const SceneSnapshot &snap)
{
    if (scene == NULL)
        return;

    scene->clear();
    for (const SceneValue &sv : snap.values)
    {
        // checkHTP=false → replace semantics. HTP would otherwise refuse to
        // lower an intensity value back to its pre-edit level if the
        // post-edit one is higher.
        scene->setValue(SceneValue(sv.fxi, sv.channel, sv.value),
                        /*blind=*/false, /*checkHTP=*/false);
    }
    foreach (quint32 id, snap.fixtures)
        scene->addFixture(id);
    foreach (quint32 id, snap.fixtureGroups)
        scene->addFixtureGroup(id);
    foreach (quint32 pid, snap.palettes)
    {
        scene->addPalette(pid);
        QLCPalette *pal = m_doc->palette(pid);
        if (pal != NULL && snap.paletteValues.contains(pid))
            pal->setValues(snap.paletteValues.value(pid));
    }

    // Drop the running faders so the next tick re-initializes from the
    // now-restored values and palettes.
    scene->resetRuntime();
}

void ProgrammerController::markSceneEdited(quint32 sceneId)
{
    Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneId));
    if (!scene)
        return;
    // Refresh the palettes into the LIVE faders rather than resetRuntime()'ing
    // the fader map. This runs on the DMX thread once per tick for the whole
    // duration of a slider drag; a teardown would rebuild every baked value and
    // re-expand every palette from scratch, 50 times a second, and restart the
    // scene's fade-in each time.
    scene->requestPaletteRefresh();
    beginSceneEdit(scene);
    m_doc->setModified();
}

quint32 ProgrammerController::routeProgrammerEditByChannelType(int qlcChannelGroup,
                                                               int groupIndex,
                                                               uchar rawValue)
{
    // Determine which palette to target.
    QLCPalette *pal = nullptr;
    quint32 owningSceneId = Function::invalidId();

    // Snapshot the focus IDs once under the lock: the GUI thread mutates them via
    // setFocusedScene()/setFocusedPalette() while this runs on the DMX thread.
    quint32 focusedPaletteId, focusedSceneId;
    {
        QMutexLocker locker(&m_stateMutex);
        focusedPaletteId = m_focusedPaletteId;
        focusedSceneId = m_focusedSceneId;
    }

    if (focusedPaletteId != QLCPalette::invalidId())
    {
        // User has a specific look selected → use it if the type matches.
        pal = m_doc->palette(focusedPaletteId);
        if (!pal || !paletteTypeMatchesChannel(pal->type(), qlcChannelGroup, groupIndex))
            return Function::invalidId();

        // Find which scene owns this palette so we can mark it edited.
        if (focusedSceneId != Function::invalidId())
        {
            Scene *s = qobject_cast<Scene*>(m_doc->function(focusedSceneId));
            if (s && s->palettes().contains(focusedPaletteId))
                owningSceneId = focusedSceneId;
        }
        // Fallback: search running scenes.
        if (owningSceneId == Function::invalidId())
        {
            QList<Scene*> candidates;
            QList<quint32> runningScenes;
            {
                QMutexLocker locker(&m_stateMutex);
                runningScenes = m_runningScenes;
            }
            for (int i = runningScenes.size() - 1; i >= 0; --i)
                collectActiveScenes(m_doc, m_doc->function(runningScenes.at(i)), candidates);
            const auto &const_candidates = candidates;
            for (Scene *s : const_candidates)
            {
                if (s->palettes().contains(focusedPaletteId))
                {
                    owningSceneId = s->id();
                    break;
                }
            }
        }
    }
    else if (focusedSceneId != Function::invalidId())
    {
        // Scene selected but no specific look → find the first palette in
        // the scene whose type matches the channel group being edited.
        Scene *scene = qobject_cast<Scene*>(m_doc->function(focusedSceneId));
        if (!scene)
            return Function::invalidId();
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (p && paletteTypeMatchesChannel(p->type(), qlcChannelGroup, groupIndex))
            {
                pal = p;
                owningSceneId = focusedSceneId;
                break;
            }
        }
    }

    if (!pal)
        return Function::invalidId();

    // Pan/Tilt values are stored in degrees, so the conversion needs a fixture
    // to read the pan/tilt range from. Use the first fixture of the current
    // programmer selection as the reference — that is what the user is aiming.
    const Fixture *ref = nullptr;
    {
        const QList<quint32> selection = programmerSelection();
        if (!selection.isEmpty())
            ref = m_doc->fixture(selection.first());
    }

    const PaletteEditOutcome outcome =
        updatePaletteForChannelType(pal, qlcChannelGroup, groupIndex, rawValue, ref);

    if (outcome == PaletteCantDerive)
        return Function::invalidId();

    if (outcome == PaletteChanged && owningSceneId != Function::invalidId())
        markSceneEdited(owningSceneId);

    // Return a valid id so VCSlider knows the edit was taken.
    return (owningSceneId != Function::invalidId()) ? owningSceneId : pal->id();
}

/*****************************************************************************
 * Where is this used
 *****************************************************************************/

QList<ProgrammerController::Usage> ProgrammerController::paletteUsage(quint32 pid) const
{
    QList<Usage> uses;
    foreach (Function *f, m_doc->functions())
    {
        const Scene *s = qobject_cast<const Scene*>(f);
        if (s == NULL)
            continue;
        const QList<quint32> looks = s->palettes();
        for (int i = 0; i < looks.size(); i++)
            if (looks.at(i) == pid)
                uses << Usage{ Usage::SceneLook, s->id(), s->name(), i + 1, QString() };
    }
    foreach (QLCPalette *p, m_doc->palettes())
    {
        if (p == NULL || p->id() == pid)
            continue;
        const QMap<QString, quint32> binds = p->effectPaletteBindings();
        for (auto it = binds.constBegin(); it != binds.constEnd(); ++it)
            if (it.value() == pid)
                uses << Usage{ Usage::EffectBinding, p->id(), p->name(), 0, it.key() };
    }
    return uses;
}

QList<ProgrammerController::Usage> ProgrammerController::functionUsage(quint32 fid) const
{
    QList<Usage> uses;
    foreach (Function *f, m_doc->functions())
    {
        if (f == NULL || f->id() == fid)
            continue;
        if (const Collection *c = qobject_cast<const Collection*>(f))
        {
            if (c->functions().contains(fid))
                uses << Usage{ Usage::CollectionMember, c->id(), c->name(), 0, QString() };
        }
        else if (const Chaser *ch = qobject_cast<const Chaser*>(f))
        {
            const QList<ChaserStep> steps = ch->steps();
            for (int i = 0; i < steps.size(); i++)
                if (steps.at(i).fid == fid)
                    uses << Usage{ Usage::ChaserStep, ch->id(), ch->name(), i + 1, QString() };
        }
        else if (const Show *sh = qobject_cast<const Show*>(f))
        {
            foreach (Track *trk, sh->tracks())
            {
                if (trk == NULL)
                    continue;
                foreach (ShowFunction *sf, trk->showFunctions())
                    if (sf != NULL && sf->functionID() == fid)
                        uses << Usage{ Usage::ShowItem, sh->id(), sh->name(), 0, trk->name() };
            }
        }
    }
    return uses;
}

QStringList ProgrammerController::usageLines(const QList<Usage> &uses)
{
    QStringList lines;
    for (const Usage &u : uses)
    {
        switch (u.kind)
        {
        case Usage::SceneLook:
            lines << tr("Scene “%1” — look %2").arg(u.ownerName).arg(u.position);
            break;
        case Usage::EffectBinding:
            lines << tr("Effect look “%1” — its “%2” slot").arg(u.ownerName, u.slot);
            break;
        case Usage::CollectionMember:
            lines << tr("Collection “%1”").arg(u.ownerName);
            break;
        case Usage::ChaserStep:
            lines << tr("Chaser “%1” — step %2").arg(u.ownerName).arg(u.position);
            break;
        case Usage::ShowItem:
            lines << tr("Show “%1” — track “%2”").arg(u.ownerName, u.slot);
            break;
        }
    }
    return lines;
}
