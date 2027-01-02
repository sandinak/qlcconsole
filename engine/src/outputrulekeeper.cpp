/*
  Q Light Controller Plus
  outputrulekeeper.cpp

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

#include <QRandomGenerator>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSettings>
#include <QTimer>
#include <chrono>
#include <QThread>
#include <QHash>
#include <QMap>
#include <QSet>
#include <algorithm>

#include "outputrulekeeper.h"
#include "steadyclock.h"
#include "inputoutputmap.h"
#include "fixturerest.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturedefcache.h"
#include "universe.h"
#include "function.h"
#include "mastertimer.h"
#include "lastlookeffect.h"
#include "genericfader.h"
#include "outputlayer.h"
#include "fadechannel.h"
#include "scenery.h"
#include "programmercontroller.h"
#include "effectscriptrunner.h"
#include "venuecorrections.h"
#include "teachinglog.h"
#include "scene.h"
#include "qlcpalette.h"
#include "hazardfastpath.h"
#include "controllerkeepalive.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "showoperate.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "chaserstep.h"
#include "collection.h"
#include "chaser.h"
#include "functionparent.h"
#include "hazardsenttoday.h"
#include <QDateTime>
#include <climits>
#include <cmath>


#define KXMLQLCOutputRuleOnAtOpen QStringLiteral("OnAtOpen")
/** This computer's, never the show's (setHazardLockout()) */
#define SETTINGS_HAZARD_LOCKOUT "hazards/lockout"

OutputRuleKeeper::OutputRuleKeeper(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
    , m_machineLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("Curtain stopped")))
    , m_editLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("Curtain held while editing")))
    , m_backLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("One-shot held after Back")))
    , m_hazardLayer(new OutputLayer(doc, Universe::Safety, FadeChannel::Override | FadeChannel::PastGM,
                                    QStringLiteral("Hazard held safe")))
{
    m_sentToday = new HazardSentToday(doc, this);
    /* The hazards' hold over every Park and the Simple Desk
       (Universe::Safety); the fires over it, whichever was laid first. */
    m_hazardLayer->setOnTop(true);
    // A saved show has the QR it has: nothing is owed any more (safety re-check SF-3).
    connect(doc, &Doc::modified, this, [this](bool modified) {
        if (!modified)
            m_rotationUnsaved = false;
    });
    // Park wins over every hold here (board Q351).
    if (doc->programmer() != nullptr)
        connect(doc->programmer(), &ProgrammerController::parkChanged, this, &OutputRuleKeeper::parkChanged);
    /* H3: a hazard's pin in a venue's stored copy that could not be written
       beside the show: said in the hazard log, and the show left unsaved
       (marked again once a save that failed to write it is over), so
       closing it asks. Show Review says it too (FIX-22). */
    // A venue renamed: what a Clear recorded under its old name is found again (its undo).
    if (doc->programmer() != nullptr && doc->programmer()->venueCorrections() != nullptr)
        connect(doc->programmer()->venueCorrections(), &VenueCorrections::venueRenamed, this,
                [this](const QString &from, const QString &to) {
                    /* Each Clear's record still to be undone: its copy under the
                       old name is now under the new one (only renames made after
                       that Clear, in the order made). */
                    for (int i = 0; i < m_clearRecords.size(); ++i)
                    {
                        const std::shared_ptr<UnitKeep> r = m_clearRecords.at(i).lock();
                        if (!r)
                        {
                            m_clearRecords.removeAt(i--);
                            continue;
                        }
                        if (r->copies.contains(from))
                            r->copies.insert(to, r->copies.take(from));
                    }
                });
    if (doc->programmer() != nullptr && doc->programmer()->venueCorrections() != nullptr)
        connect(doc->programmer()->venueCorrections(), &VenueCorrections::storedCopiesUnsaved, this,
                [this](const QString &why) {
                    logHazard(tr("The venues file beside the show could not be written (%1): a hazard's kept "
                                 "protections in a venue's copy are not saved yet. Save the show where it can be "
                                 "written before closing it.").arg(why));
                    QTimer::singleShot(0, m_doc, [this]() { m_doc->setModified(); });
                    emitHazardsChanged();
                });
    /* A Show-only fixture added, moved or (re)patched -- mid-show too: its
       new address is held at once, not after the event loop comes round
       (one frame there could fire it). Anything else waits, coalesced. */
    auto changed = [this](quint32 id) {
        markNow(id);
        layHazardNow(id);       // a hazard held from this frame on
        scheduleRebuild();      // the rest, once, coalesced
    };
    connect(doc, &Doc::fixtureAdded, this, changed);
    connect(doc, &Doc::fixtureRemoved, this, [this](quint32 id) {
        layHazardNow(id);       // gone now: its id may come back as another fixture
        /* Its spotters stay (safety re-review S3): a venue switched away and
           back, or a sidecar imported, puts the same fixture back with the
           same id, and it must come back needing whom it needed -- never
           the Board operator alone. Saved only for fixtures in the show. */
        scheduleRebuild();
    });
    connect(doc, &Doc::fixtureChanged, this, [this, changed](quint32 id) {
        // H3: a unit that left its type's row (a new mode or definition) pinned first.
        if (m_typedKind.contains(id))
            pinTypeLeavers();
        changed(id);
    });
    connect(doc, &Doc::loaded, this, [this]() {
        // E2 (R6-7): a show loaded -- over the web while in Operate too --
        // starts a new session: nothing it brought in is the show.
        startSession();
        // Its hazards disarmed: a Hold already down counts once let go.
        disarmHazards(tr("the show was opened"));
        {
            QMutexLocker locker(&m_hazardMutex);
            m_firingNow.clear();
            m_madeLive.clear();
        }
        // A show id or token made at the open is owed to the file.
        noteIdentityMadeAtLoad();
        // Held now, before a startup function or Operate can write them.
        layHazards();
        scheduleRebuild();
    });
    // Another show: a new show's setting, and OnAtOperate waits for its
    // own first Operate.
    connect(doc, &Doc::clearing, this, [this]() {
        m_clearing = true;
        m_restDrawn.clear();
        m_machineIds.clear();       // until the next rebuild()
        QMutexLocker locker(&m_hazardMutex);
        m_runLists.clear();
    });
    // A list removed leaves the Run's lists before it is deleted.
    connect(doc, &Doc::functionRemoved, this, [this](quint32 id) {
        QMutexLocker locker(&m_hazardMutex);
        m_runLists.remove(id);
        for (auto it = m_runLists.begin(); it != m_runLists.end();)
            it = it.value() != nullptr && it.value()->id() == id ? m_runLists.erase(it) : std::next(it);
    });
    connect(doc, &Doc::cleared, this, [this]() {
        m_clearing = false;
        // Another show: its own start, no emergency stop carried over, no
        // automatic widget armed.
        const bool wasStopped = m_stopEpoch.exchange(0, std::memory_order_relaxed) != 0;
        releaseStageMachinery();
        releaseMachineryForEdit();
        {
            QMutexLocker locker(&m_machineMutex);
            m_backHeld.clear();
            ++m_backGen;
        }
        m_backLayer->clear();
        m_editLayer->clear();
        // Every show opens with its hazards disarmed (Q352/Q353).
        disarmHazards(tr("another show was opened"));
        // A Kill still to finish is finished, not carried into this show (F2).
        if (killPending())
            killHazards();
        m_hazardsSkipped.clear();
        m_hazardSkippedBurst.clear();
        m_hazardSkippedSaid.clear();
        m_sentToday->clear();
        Function::clearAutoSources();
        startSession();
        m_onAtOpenWhen = defaultOnAtOpenWhen();
        // Another show's spotters are its own (board Q403 A, H1).
        m_plan = SpotterPlan();
        m_spottersLost = false;
        m_spottersLostFor.clear();
        {
            // So is what its hazards start as.
            QMutexLocker locker(&m_hazardMutex);
            m_startsAs.clear();
            m_firingNow.clear();
            m_madeLive.clear();
        }
        forgetPhoneKillers(QSet<quint32>(), true);
        // And its hazard types (H3), and the away fixtures read for them.
        m_awayCache.clear();
        m_awayStale.clear();
        m_awayGrave.clear();
        m_clearRecords.clear();
        m_typedKind.clear();
        {
            QMutexLocker types(&m_typeMutex);
            m_types.clear();
            m_typeOrder.clear();
        }
        ++m_typesGen;
        m_rotationUnsaved = false;
        m_identityMadeAtLoad = false;
        m_plan.generation = ++m_planGen;
        assignHolds();
        m_seenOperate = m_doc->mode() == Doc::Operate;
        scheduleRebuild();
        if (wasStopped)
            emit emergencyStopEnded();
    });
    m_design.store(doc->mode() == Doc::Design, std::memory_order_release);
    m_showMode.store(int(doc->mode() == Doc::Design ? ShowMode::Design
                         : doc->isRehearsalMode() ? ShowMode::Rehearsal : ShowMode::Operate));
    connect(doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
        // Before anything else: from here on no step of a run fires a hazard in Design.
        m_design.store(mode == Doc::Design, std::memory_order_release);
        followShowMode();
        /* Show only, Operate starting: a new session -- what was started
           or set in Design is not the show until a GO in Operate -- with
           every running function's gate worked out now, and only then the
           universes live. Before anything else hears of Operate. */
        if (mode == Doc::Operate)
            startSession();
        /* No list carries a GO's stamp across a mode switch (R1): what plays
           on fires a hazard again only from the next GO. */
        for (Function *f : m_doc->functions())
            if (Chaser *c = qobject_cast<Chaser *>(f))
                c->clearRunStamp();
        /* Either way, nothing a run let fire stays out (an edit never fires
           a hazard; Operate's show starts from its own GO). Into Operate
           the arming goes too (disarmForShow()). */
        revokeHazards();
        if (!m_hazardsSkipped.isEmpty())
        {
            m_hazardsSkipped.clear();
            m_hazardSkippedBurst.clear();
            m_hazardSkippedSaid.clear();
            emitMachineryChanged();
        }
        // SAFE in Design: the footer's chip and the Run tab's rows say so.
        emitHazardsChanged();
        // Design calls no spotter; Operate calls the next cue's.
        scheduleHazardCall();
        scheduleHazardPicture();
        disarmForShow();
        pushShowOnlyLive();
        if (mode == Doc::Operate && m_seenOperate == false)
        {
            m_seenOperate = true;
            pushPolicy();
        }
    });
    /* Blackout takes back what a run let a hazard do, on and off: only a
       step reached after it fires one again. (The outputs are cut in the
       same frame, Universe::cutAfterBlackout().) The arming stays. */
    connect(doc->inputOutputMap(), &InputOutputMap::blackoutChanged, this, [this](bool) { revokeHazards(); });
    connect(doc->inputOutputMap(), &InputOutputMap::outputInhibitedChanged, this, [this](bool) {
        pushShowOnlyLive();     // Blind holds them: the chip says so
    });
    /* R7-4: Blind ending in Operate starts a new session, before anything
       is sent again: a GO taken in Blind was checked on screen, and fires
       only when GO'd again. */
    connect(doc->inputOutputMap(), &InputOutputMap::outputResuming, this, [this]() {
        if (m_doc->mode() == Doc::Operate)
            startSession();
    });
    connect(doc->inputOutputMap(), &InputOutputMap::universeAdded, this, [this](quint32) { scheduleRebuild(); });
    connect(doc->inputOutputMap(), &InputOutputMap::universeRemoved, this, [this](quint32) { scheduleRebuild(); });
    m_seenOperate = doc->mode() == Doc::Operate;

    /* Hazard arming's fire layers (board Q352/Q353, second review): on top
       of the safe hold, each writing only while its gate is open. */
    /* A gate per hold (board Q403 A): the Hazard hold's (the Board
       operator's), and each spotter's, each open only while its own hold
       is down. A phone's hold also keeps a lease: the output's thread
       closes it the moment the phone goes quiet. And a gate per arm (H1):
       the Board operator's is this computer's Hazard arm, each spotter's
       their phone's, with a lease of its own. The fire layers are one per
       kind and set of holds (gateSet()): a hazard with several spotters
       writes only while every one of their gates is open. */
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.gate.flag = &h.held;
        h.gate.grant = &m_hazardGrant;
        h.gate.epoch = &m_hazardStep;
        h.gate.deadline = &m_burstDeadline;
        h.gate.lease = i == 0 ? nullptr : &h.lease;
        h.keepGate = h.gate;
        h.keepGate.deadline = nullptr;
        h.keepGate.killsAsked = &m_killsAsked;
        h.keepGate.killsDone = &m_killsDone;
        h.armGate.flag = i == 0 ? &m_hazardArmed : &h.armed;
        h.armGate.grant = &m_hazardGrant;
        h.armGate.epoch = &m_hazardStep;
        h.armGate.lease = i == 0 ? nullptr : &h.armLease;
        // Shut while a Kill waits for the main thread to finish it.
        h.gate.killsAsked = &m_killsAsked;
        h.gate.killsDone = &m_killsDone;
        h.armGate.killsAsked = &m_killsAsked;
        h.armGate.killsDone = &m_killsDone;
        h.gate.lockout = &m_lockedOut;
        h.armGate.lockout = &m_lockedOut;
        h.keepGate.lockout = &m_lockedOut;
        // The hand's: the same hold or arm, the hand's own grant.
        h.handGate = h.gate;
        h.handGate.grant = &h.handGen;
        h.handGate.epoch = &h.letGoGen;
        h.handGate.deadline = nullptr;
        h.handArmGate = h.armGate;
        h.handArmGate.grant = &m_handGrant;
        h.handArmGate.epoch = &m_handStep;
    }
    for (FaderGate &g : m_handCommon)
    {
        g.flag = &m_handOpen;
        g.grant = &m_handGrant;
        g.epoch = &m_handStep;
        g.killsAsked = &m_killsAsked;
        g.killsDone = &m_killsDone;
        g.lockout = &m_lockedOut;
    }
    m_handCommon[1].deadline = &m_handDeadline;
    m_lockedOut.store(QSettings().value(QStringLiteral(SETTINGS_HAZARD_LOCKOUT), false).toBool());
    /* The hand's levels go with whatever closed them: said by every one of
       these, on the main thread, before anything can open them again. */
    connect(this, &OutputRuleKeeper::hazardsChanged, this, &OutputRuleKeeper::checkHands);
    connect(doc, &Doc::rehearsalModeChanged, this, [this](bool) { followShowMode(); });
    connect(doc, &Doc::rehearsalModeChanged, this, [this](bool) { updateHandOpen(); });
    connect(doc, &Doc::rehearsalModeChanged, this, [this](bool) {
        scheduleHazardPicture();
        // Rehearsal to Operate is no modeChanged(): the same mode, locked.
        disarmForShow();
    });
    connect(doc, &Doc::modeChanged, this, [this](Doc::Mode) { updateHandOpen(); });
    m_handOpen.store(doc->isRehearsalMode());
    /* Blind keeps the last frame on the rig, where no Kill, let-go hold or
       limit reaches it: a hazard goes to safe in that frame as it begins,
       whether a hand or its cue has it on. Blind over, a cue's comes back
       only if it is still armed (or held) then; a hand's never. */
    connect(doc->inputOutputMap(), &InputOutputMap::outputInhibiting, this, [this]() {
        const QMap<uint, uchar> up = handLevels();
        QSet<quint32> ids;
        for (auto it = up.constBegin(); it != up.constEnd(); ++it)
            ids.insert(hazardAt(it.key()));
        dropHands(ids, tr("Blind"));
    });
    connect(doc->inputOutputMap(), &InputOutputMap::outputInhibitedChanged, this, [this](bool blind) {
        if (!blind)
            return;
        QMap<int, QMap<int, uchar> > cut;
        {
            QMutexLocker locker(&m_hazardMutex);
            for (const Hazard &h : std::as_const(m_hazards))
                for (quint32 c = 0; c < h.channels; ++c)
                    cut[int((h.base + c) >> 9)].insert(int((h.base + c) & 0x1ff), uchar(h.off.at(int(c))));
        }
        const QList<Universe *> ua = m_doc->inputOutputMap()->universesSnapshot();
        for (auto it = cut.constBegin(); it != cut.constEnd(); ++it)
            if (it.key() < ua.size() && ua.at(it.key()) != nullptr)
                ua.at(it.key())->cutChannels(it.value());
    });
    /* No time limit on the Hold (board Q402 A, replacing N3's 15 s): it
       counts only when pressed after its standby call (updateHazardCall()),
       and fires for as long as the cue that fires the hazard is live. */
    // The standby call follows every command, step and edit of the show.
    if (ShowControl *sc = doc->showControl())
        connect(sc, &ShowControl::commandHandled, this, [this](const QString &, bool) { scheduleHazardCall(); },
                Qt::QueuedConnection);
    if (ShowTreeController *st = doc->showTree())
    {
        connect(st, &ShowTreeController::changed, this, [this]() { scheduleHazardCall(); });
        connect(st, &ShowTreeController::changed, this, [this]() { scheduleHazardPicture(); });
        connect(st, &ShowTreeController::previewChanged, this, [this]() { scheduleHazardPicture(); });
    }
    connect(doc, &Doc::functionChanged, this, [this](quint32) { scheduleHazardPicture(); });
    connect(doc->masterTimer(), &MasterTimer::functionListChanged, this, [this]() { scheduleHazardPicture(); });
    // This show's own (its InputOutputMap's): another Doc has its own.
    m_fast = doc->inputOutputMap()->hazardFastPath();
    m_fast->attach(&m_holds[0].held, &m_hazardArmed, &m_hazardStep, &m_holds[0].letGoGen, &m_killGen, &m_killsAsked,
                   [](void *keeper) {
                       // From the input thread: finished on the main thread (F2).
                       OutputRuleKeeper *k = static_cast<OutputRuleKeeper *>(keeper);
                       /* One queued however many Kills come first: on Windows a
                          pile of them kept Qt's timer thread looking through
                          the event queue, its lock held, for good. */
                       if (!k->m_inputKillQueued.exchange(true, std::memory_order_seq_cst))
                           QMetaObject::invokeMethod(k, [k]() { k->finishInputKill(); }, Qt::QueuedConnection);
                   }, this, &m_armedAtKill);
    // Every list's every step, whatever moves it.
    foreach (Function *f, doc->functions())
        watchChaser(qobject_cast<Chaser *>(f));
    connect(doc, &Doc::functionAdded, this, [this](quint32 id) {
        watchChaser(qobject_cast<Chaser *>(m_doc->function(id)));
    });
    refreshRunLists();
    // A laser class, a scenery, a symbol changed a guess: laid again now.
    Fixture::addGuessListener(this, [this](const void *context) {
        // Another show's plot is not this one's (a definition is every show's).
        if (context != nullptr && context != static_cast<const void *>(m_doc->monitorProperties()))
            return;
        if (thread() == QThread::currentThread())
            guessesChanged();
        else
            QMetaObject::invokeMethod(this, [this]() { guessesChanged(); }, Qt::QueuedConnection);
    });
    if (ProgrammerController *pc = doc->programmer())
    {
        // Sleep and wake disarm: the spotter's device was gone meanwhile.
        if (ControllerKeepAlive *ka = pc->controllerKeepAlive())
            connect(ka, &ControllerKeepAlive::systemStateChanged, this,
                    [this](ControllerKeepAlive::SystemState st) {
                        if (st == ControllerKeepAlive::Asleep)
                            disarmHazards(tr("the computer went to sleep"));
                        else if (st == ControllerKeepAlive::Waking)
                            disarmHazards(tr("the computer woke"));
                    });
        // A programmer edit after a Design run: what the run granted goes.
        connect(pc, &ProgrammerController::programmerDirtyChanged, this, [this](bool dirty) {
            if (dirty && m_doc->mode() == Doc::Design)
                revokeHazards();
        });
    }
}

std::function<void()> OutputRuleKeeper::s_testBetweenHoldReads;
std::function<void()> OutputRuleKeeper::s_testMidGrant;
std::function<void()> OutputRuleKeeper::s_testMidRenew;

OutputRuleKeeper::~OutputRuleKeeper()
{
    shutdownHazards();
    Fixture::removeGuessListener(this);
}

void OutputRuleKeeper::startSession()
{
    // E2: a new live session, with every running function's gate worked
    // out now, between two ticks.
    Function::startLiveSession();
    if (m_doc->masterTimer() != nullptr)
        m_doc->masterTimer()->refreshPreviewGates();
    // A stop from before is over with it (emergencyStopped() reads false now).
    if (m_stopEpoch.exchange(0, std::memory_order_relaxed) != 0)
        emit emergencyStopEnded();
}

void OutputRuleKeeper::markNow(quint32 id)
{
    /* A Show-only fixture added, moved, patched or given the rule -- mid-
       show too: its channels are held where it is now, at once, channel
       by channel (a move that changes universe and address is two changes:
       each is cheap, and the full rebuild runs once after). */
    const Fixture *fx = m_doc->fixture(id);
    const bool showOnly = fx != nullptr && fx->isPatched() && (fx->outputRules() & Fixture::ShowOnly);
    const auto was = m_showOnlyAt.constFind(id);
    if (!showOnly && was == m_showOnlyAt.constEnd())
        return;
    const QList<Universe *> ua = m_doc->inputOutputMap()->universes();
    /* The first Show-only fixture: every gate worked out for real before
       its channels are marked, so not even the first frame lets a preview
       drive it. */
    if (showOnly && m_showOnly.isEmpty() && m_showOnlyAt.isEmpty())
    {
        Function::setShowOnlyInUse(true);
        if (m_doc->masterTimer() != nullptr)
            m_doc->masterTimer()->refreshPreviewGates();
    }
    /* N2 (outputpatch.h): a hardware output of a universe this marks is
       held once every channel is marked -- its closing frame has them all
       at safe. */
    InputOutputMap::ShowOnlyMarks marks(m_doc->inputOutputMap());
    QSet<quint32> now;
    if (showOnly)
        for (quint32 i = 0; i < fx->channels(); i++)
            now.insert(fx->universeAddress() + i);
    if (was != m_showOnlyAt.constEnd())
    {
        for (quint32 i = 0; i < was.value().second; i++)
        {
            const quint32 abs = was.value().first + i;
            const int u = int(abs >> 9);
            if (!now.contains(abs) && u < ua.size() && ua.at(u) != nullptr)
            {
                ua.at(u)->markShowOnly(int(abs & 0x1ff), false, 0);
                ua.at(u)->setShowOnlyHoldsPosition(int(abs & 0x1ff), false);
            }
        }
    }
    if (showOnly)
    {
        /* R8-3: moved (by any number of channels) or re-moded: a fresh mark
           on all its channels, those that were Show only already too -- a
           writer from before the move counts nowhere it lands. */
        const bool moved = was != m_showOnlyAt.constEnd()
                           && (was.value().first != fx->universeAddress()
                               || was.value().second != fx->channels()
                               || m_showOnlyMode.value(id) != fx->fixtureMode());
        for (quint32 i = 0; i < fx->channels(); i++)
        {
            const quint32 abs = fx->universeAddress() + i;
            const int u = int(abs >> 9);
            if (u < ua.size() && ua.at(u) != nullptr)
            {
                ua.at(u)->markShowOnly(int(abs & 0x1ff), true, safeValue(fx, i), moved);
                ua.at(u)->setShowOnlyHoldsPosition(int(abs & 0x1ff), FixtureRest::holdsPosition(fx->channel(i))
                                                                       || FixtureRest::freezesOnStop(fx));
            }
        }
        m_showOnlyAt.insert(id, qMakePair(fx->universeAddress(), fx->channels()));
        m_showOnlyMode.insert(id, fx->fixtureMode());
    }
    else
    {
        m_showOnlyAt.remove(id);
        m_showOnlyMode.remove(id);
    }
}

void OutputRuleKeeper::scheduleRebuild()
{
    /* One timer, not a singleShot a call: a rebuild() run straight (a
       test, rebuildNow) used to leave its queued one behind, and the next
       change queued another -- several rebuilds for one change. */
    if (m_rebuildTimer == nullptr)
    {
        m_rebuildTimer = new QTimer(this);
        m_rebuildTimer->setSingleShot(true);
        m_rebuildTimer->setInterval(0);
        connect(m_rebuildTimer, &QTimer::timeout, this, [this]() { rebuild(); });
    }
    m_pending = true;
    if (!m_rebuildTimer->isActive())
        m_rebuildTimer->start();
}

void OutputRuleKeeper::setOnAtOpenWhen(OnAtOpenWhen when)
{
    if (when == m_onAtOpenWhen)
        return;
    m_onAtOpenWhen = when;
    m_doc->setModified();
    pushPolicy();
}

void OutputRuleKeeper::saveXML(QXmlStreamWriter *doc) const
{
    /* Each hazard with a list of its own (H1): the Board operator's alone
       is every hazard's by default and saved as nothing. */
    QList<quint32> listed;
    /* A house fixture of a venue switched away is out of the show but keeps
       its id (safety re-review R2): its list is saved too, so it comes back
       needing whom it needed, never the Board operator alone. */
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    for (auto it = m_plan.lists.constBegin(); it != m_plan.lists.constEnd(); ++it)
        if ((m_doc->fixture(it.key()) != nullptr || (venues != nullptr && venues->isReservedFixtureId(it.key())))
            && it.value() != QList<quint32>({ kBoardOperator }))
            listed << it.key();
    std::sort(listed.begin(), listed.end());
    // Those whose spotters must hold too: written even on the default list.
    QList<quint32> written = listed;
    for (quint32 id : m_plan.mustHold)
        if (!written.contains(id)
            && (m_doc->fixture(id) != nullptr || (venues != nullptr && venues->isReservedFixtureId(id))))
            written << id;
    // And those with a list of their own in Rehearsal.
    for (auto it = m_plan.rehearsalLists.constBegin(); it != m_plan.rehearsalLists.constEnd(); ++it)
        if (!written.contains(it.key())
            && (m_doc->fixture(it.key()) != nullptr || (venues != nullptr && venues->isReservedFixtureId(it.key()))))
            written << it.key();
    std::sort(written.begin(), written.end());
    // Only when it differs from a new show's: shows that never touched it
    // save as they always did.
    const QList<HazardType> types = hazardTypes();
    // What each hazard starts as, where it was set (a house fixture away too).
    QMap<quint32, StartsAs> starts;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_startsAs.constBegin(); it != m_startsAs.constEnd(); ++it)
            starts.insert(it.key(), it.value());
    }
    for (auto it = starts.begin(); it != starts.end();)
        it = m_doc->fixture(it.key()) != nullptr || (venues != nullptr && venues->isReservedFixtureId(it.key()))
                 ? std::next(it) : starts.erase(it);
    if (m_onAtOpenWhen == defaultOnAtOpenWhen() && written.isEmpty() && m_plan.people.isEmpty() && !m_plan.phones
        && types.isEmpty() && starts.isEmpty())
        return;
    doc->writeStartElement(KXMLQLCOutputRuleSettings);
    if (m_onAtOpenWhen != defaultOnAtOpenWhen())
        doc->writeAttribute(KXMLQLCOutputRuleOnAtOpen, m_onAtOpenWhen == OnAtShowOpen
                                                           ? QStringLiteral("ShowOpen")
                                                           : QStringLiteral("Operate"));
    // H1: the show's spotters, by id (a rename keeps every assignment).
    if (!m_plan.people.isEmpty() || !listed.isEmpty() || m_plan.phones)
    {
        doc->writeStartElement(QStringLiteral("Spotters"));
        doc->writeAttribute(QStringLiteral("Next"), QString::number(m_plan.nextId));
        // H2: the spotters hold from their phones (an older build skips it).
        if (m_plan.phones)
            doc->writeAttribute(QStringLiteral("Phones"), QStringLiteral("1"));
        const QString showId = m_copyShowId.isEmpty() ? m_plan.showId : m_copyShowId;
        if (!showId.isEmpty())
            doc->writeAttribute(QStringLiteral("Show"), showId);
        for (const Spotter &p : m_plan.people)
        {
            doc->writeStartElement(QStringLiteral("Person"));
            doc->writeAttribute(QStringLiteral("Id"), QString::number(p.id));
            doc->writeAttribute(QStringLiteral("Name"), p.name);
            const QString token = m_copyTokens.value(p.id, p.token);
            if (!token.isEmpty())
                doc->writeAttribute(QStringLiteral("Token"), token);
            doc->writeEndElement();
        }
        doc->writeEndElement();
    }
    for (quint32 id : std::as_const(written))
    {
        QStringList ids;
        for (quint32 s : m_plan.listOf(id))
            ids << QString::number(s);
        doc->writeStartElement(QStringLiteral("Hazard"));
        doc->writeAttribute(QStringLiteral("Fixture"), QString::number(id));
        doc->writeAttribute(QStringLiteral("Spotters"), ids.join(QLatin1Char(',')));
        if (m_plan.mustHold.contains(id))
            doc->writeAttribute(QStringLiteral("MustHold"), QStringLiteral("1"));
        // Rehearsal's own list; a build before it uses the one above in every mode.
        if (const auto own = m_plan.rehearsalLists.constFind(id); own != m_plan.rehearsalLists.constEnd())
        {
            QStringList rehearsal;
            for (quint32 s : own.value())
                rehearsal << QString::number(s);
            doc->writeAttribute(QStringLiteral("RehearsalSpotters"), rehearsal.join(QLatin1Char(',')));
        }
        doc->writeEndElement();
    }
    /* And the way a build before H1 reads it (board Q403 A): one spotter
       name per hazard, which it holds from a phone. A list of one named
       spotter is that name; a list of several, or none, is one name no
       spotter of this show has -- a build before H1 then needs a phone to
       hold that name on purpose, never this desk's Hazard hold alone. A
       hazard left to the Board operator writes nothing: such a build holds
       it with this desk's Hazard hold, as it always did. */
    for (quint32 id : std::as_const(listed))
    {
        const QList<quint32> list = m_plan.lists.value(id);
        QString name;
        if (list.size() == 1 && list.first() != kBoardOperator && m_plan.indexOf(list.first()) >= 0)
            name = m_plan.nameOf(list.first());
        else if (list.isEmpty())
            name = noSpotterWords();
        else
        {
            QStringList names;
            for (quint32 s : list)
                names << (s == kBoardOperator ? QStringLiteral("Board operator")
                                              : m_plan.indexOf(s) >= 0 ? m_plan.nameOf(s) : QStringLiteral("(gone)"));
            name = allOfWords() + names.join(QStringLiteral(" + "));
        }
        doc->writeStartElement(QStringLiteral("Spotter"));
        doc->writeAttribute(QStringLiteral("Fixture"), QString::number(id));
        doc->writeAttribute(QStringLiteral("Name"), name);
        doc->writeEndElement();
    }
    // Dry or Live, by mode (an older build skips it: Live once it is cleared).
    for (auto it = starts.constBegin(); it != starts.constEnd(); ++it)
    {
        auto word = [](Firing f) { return f == Firing::Live ? QStringLiteral("Live") : QStringLiteral("Dry"); };
        doc->writeStartElement(QStringLiteral("HazardStarts"));
        doc->writeAttribute(QStringLiteral("Fixture"), QString::number(it.key()));
        if (it.value().rehearsalSet)
            doc->writeAttribute(QStringLiteral("Rehearsal"), word(it.value().rehearsal));
        if (it.value().operateSet)
            doc->writeAttribute(QStringLiteral("Operate"), word(it.value().operate));
        doc->writeEndElement();
    }
    /* H3: the hazard types' rows (an older build skips them; a show whose
       rows make it stricter than such a build would be is kept from it by
       olderBuildsMustNotOpen()). The clearance in millimetres, written as
       a plain number whatever the units the show is shown in. */
    for (const HazardType &t : types)
    {
        doc->writeStartElement(QStringLiteral("HazardType"));
        doc->writeAttribute(QStringLiteral("Manufacturer"), t.manufacturer);
        doc->writeAttribute(QStringLiteral("Model"), t.model);
        doc->writeAttribute(QStringLiteral("Mode"), t.mode);
        doc->writeAttribute(QStringLiteral("Kind"), t.kind == int(Fixture::HazardRunningBehaviour)
                                                        ? QStringLiteral("Running") : QStringLiteral("Burst"));
        if (t.limitMs > 0)
            doc->writeAttribute(QStringLiteral("LimitMs"), QString::number(t.limitMs));
        if (t.clearanceMm > 0.0)
            doc->writeAttribute(QStringLiteral("ClearanceMm"), QString::number(t.clearanceMm, 'f', 1));
        if (t.needsLso)
            doc->writeAttribute(QStringLiteral("Lso"), QStringLiteral("1"));
        if (!t.notes.isEmpty())
            doc->writeCharacters(t.notes);
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void OutputRuleKeeper::loadXML(QXmlStreamReader &root)
{
    const QString v = root.attributes().value(KXMLQLCOutputRuleOnAtOpen).toString();
    QHash<quint32, QString> legacy;
    SpotterPlan plan;
    bool listsH1 = false;
    // A token or the show id made here, not read (owed to the file: noteIdentityMadeAtLoad()).
    bool made = false;
    QList<HazardType> types;
    QHash<quint32, StartsAs> starts;
    while (root.readNextStartElement())
    {
        if (root.name() == QLatin1String("HazardStarts"))
        {
            const QXmlStreamAttributes a = root.attributes();
            bool ok = false;
            const quint32 id = a.value(QStringLiteral("Fixture")).toUInt(&ok);
            // Anything but a plain Live is Dry: never read as firing what it did not say.
            auto firing = [&a](const QString &name) {
                return a.value(name).toString() == QLatin1String("Live") ? Firing::Live : Firing::Dry;
            };
            StartsAs s;
            s.rehearsalSet = a.hasAttribute(QStringLiteral("Rehearsal"));
            s.operateSet = a.hasAttribute(QStringLiteral("Operate"));
            s.rehearsal = firing(QStringLiteral("Rehearsal"));
            s.operate = firing(QStringLiteral("Operate"));
            if (ok && (s.rehearsalSet || s.operateSet))
                starts.insert(id, s);
            root.skipCurrentElement();
            continue;
        }
        if (root.name() == QLatin1String("HazardType"))
        {
            /* H3: a type's row. A value that cannot be read is never taken
               as a lower one: a kind unknown is a Burst (the stricter), a
               limit unreadable or below the shortest the shortest (one too
               long the longest), an Lso that is not plainly off (0, false,
               no, off) on, a clearance unreadable not said (Show Review then
               lists the type without one). */
            const QXmlStreamAttributes a = root.attributes();
            HazardType t;
            t.manufacturer = a.value(QStringLiteral("Manufacturer")).toString();
            t.model = a.value(QStringLiteral("Model")).toString();
            t.mode = a.value(QStringLiteral("Mode")).toString();
            t.kind = a.value(QStringLiteral("Kind")).toString() == QLatin1String("Running")
                         ? int(Fixture::HazardRunningBehaviour) : int(Fixture::HazardBurstBehaviour);
            bool ok = false;
            /* A fraction of a millisecond rounded DOWN, anything below the
               shortest (0 and unreadable too) the shortest: shorter is
               stricter. No attribute: none (the cue's own). */
            if (!a.hasAttribute(QStringLiteral("LimitMs")))
                t.limitMs = 0;
            else
            {
                const double limit = a.value(QStringLiteral("LimitMs")).toDouble(&ok);
                t.limitMs = !ok || !std::isfinite(limit) || limit < double(kTypeLimitMinMs)
                                ? kTypeLimitMinMs
                                : uint(qMin(std::floor(limit), double(kTypeLimitMaxMs)));
            }
            const double mm = a.value(QStringLiteral("ClearanceMm")).toDouble(&ok);
            t.clearanceMm = ok && std::isfinite(mm) && mm > 0.0 && mm <= kTypeClearanceMaxMm ? mm : 0.0;
            const QString lso = a.value(QStringLiteral("Lso")).toString().trimmed().toLower();
            t.needsLso = a.hasAttribute(QStringLiteral("Lso")) && lso != QLatin1String("0")
                         && lso != QLatin1String("false") && lso != QLatin1String("no")
                         && lso != QLatin1String("off");
            t.notes = root.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            bool dup = false;
            for (const HazardType &o : std::as_const(types))
                dup = dup || o.key() == t.key();
            if (!t.model.isEmpty() && !dup)
                types << t;
            continue;
        }
        if (root.name() == QLatin1String("Spotters"))
        {
            listsH1 = true;
            bool ok = false;
            const quint32 next = root.attributes().value(QStringLiteral("Next")).toUInt(&ok);
            plan.phones = root.attributes().value(QStringLiteral("Phones")).toString() == QLatin1String("1");
            const QString showId = root.attributes().value(QStringLiteral("Show")).toString().trimmed();
            if (validToken(showId + showId))       // 16 hex digits
                plan.showId = showId;
            while (root.readNextStartElement())
            {
                if (root.name() == QLatin1String("Person"))
                {
                    bool idOk = false;
                    const quint32 id = root.attributes().value(QStringLiteral("Id")).toUInt(&idOk);
                    const QString name = root.attributes().value(QStringLiteral("Name")).toString().simplified();
                    // Each id once, never the Board operator's; a name kept as it is.
                    if (idOk && id != kBoardOperator && id != kNoSpotter && !name.isEmpty()
                        && plan.indexOf(id) < 0)
                    {
                        // A show from before H2 has no token yet: one is made (kept on Save).
                        /* Exactly 32 hex digits and one spotter's alone: a hand-edited
                           or copied one is made new (the card is then dead). */
                        QString token = root.attributes().value(QStringLiteral("Token")).toString().trimmed();
                        bool taken = false;
                        for (const Spotter &o : std::as_const(plan.people))
                            taken = taken || o.token == token;
                        if (!validToken(token) || taken)
                        {
                            token = newSpotterToken();
                            made = true;
                        }
                        plan.people << Spotter { id, name, token };
                        plan.nextId = qMax(plan.nextId, id + 1);
                    }
                }
                root.skipCurrentElement();
            }
            if (ok)
                plan.nextId = qMax(plan.nextId, next);
            continue;
        }
        if (root.name() == QLatin1String("Hazard"))
        {
            listsH1 = true;
            bool ok = false;
            const quint32 id = root.attributes().value(QStringLiteral("Fixture")).toUInt(&ok);
            auto listIn = [&root](const QString &attribute) {
                QList<quint32> list;
                const QStringList parts = root.attributes().value(attribute).toString()
                                              .split(QLatin1Char(','), Qt::SkipEmptyParts);
                for (const QString &p : parts)
                {
                    bool sOk = false;
                    const quint32 s = p.trimmed().toUInt(&sOk);
                    /* A word that is no id is a spotter nobody is: kept as one,
                       so the hazard never fires (Show Review says so). */
                    const quint32 sid = sOk ? s : kNoSpotter;
                    if (!list.contains(sid))
                        list << sid;
                }
                return list;
            };
            if (ok)
                plan.lists.insert(id, listIn(QStringLiteral("Spotters")));
            // There but empty: nobody clears it in Rehearsal, so it never fires there.
            if (ok && root.attributes().hasAttribute(QStringLiteral("RehearsalSpotters")))
                plan.rehearsalLists.insert(id, listIn(QStringLiteral("RehearsalSpotters")));
            // Any word but a plain no is a must: never looser than written.
            const QString must = root.attributes().value(QStringLiteral("MustHold")).toString().trimmed();
            if (ok && !must.isEmpty() && must != QLatin1String("0"))
                plan.mustHold.insert(id);
        }
        else if (root.name() == QLatin1String("Spotter"))
        {
            bool ok = false;
            const quint32 id = root.attributes().value(QStringLiteral("Fixture")).toUInt(&ok);
            const QString name = root.attributes().value(QStringLiteral("Name")).toString().simplified();
            if (ok && !name.isEmpty())
                legacy.insert(id, name);
        }
        root.skipCurrentElement();
    }
    /* A show from before H1 (board Q403 A): one spotter name per hazard
       becomes a spotter each (in the order their holds had: by name) and
       a list of one; a hazard with none stays the Board operator's -- what
       "Hazard hold (this desk)" was. Every one kept, past kMaxSpotters
       too: such a hazard has no hold and never fires (Show Review says
       so) -- never this desk's Hazard hold (safety review S3). */
    if (!listsH1)
    {
        /* The words this build gives an older one for a list it cannot
           hold (saveXML()), read back as that list -- never as a person a
           phone could pick (safety re-review S1): "(no spotter: never
           fires)" is no spotter; "All of: Board operator + SL pyro" is
           those spotters, and with a part that is no one (gone) it is none. */
        QHash<quint32, QStringList> parts;
        for (auto it = legacy.constBegin(); it != legacy.constEnd(); ++it)
        {
            const QString n = it.value();
            if (n.compare(noSpotterWords(), Qt::CaseInsensitive) == 0
                || n.compare(tr("(no spotter: never fires)"), Qt::CaseInsensitive) == 0)
                parts.insert(it.key(), QStringList());
            else if (n.startsWith(allOfWords(), Qt::CaseInsensitive)
                     || n.startsWith(tr("All of: %1").arg(QString()), Qt::CaseInsensitive))
            {
                const int at = n.indexOf(QLatin1Char(':'));
                QStringList names;
                bool gone = false;
                for (const QString &part : n.mid(at + 1).split(QStringLiteral(" + ")))
                {
                    const QString one = part.simplified();
                    if (one.isEmpty() || one.startsWith(QLatin1Char('(')))
                        gone = true;
                    else
                        names << one;
                }
                parts.insert(it.key(), gone ? QStringList() : names);
            }
            else
                parts.insert(it.key(), { n });
        }
        QStringList names;
        for (const QStringList &list : std::as_const(parts))
            for (const QString &n : list)
                if (n.compare(boardOperatorName(), Qt::CaseInsensitive) != 0
                    && n.compare(QStringLiteral("Board operator"), Qt::CaseInsensitive) != 0 && !names.contains(n))
                    names << n;
        std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
            return QString::localeAwareCompare(a, b) < 0;
        });
        QHash<QString, quint32> ids;
        for (const QString &n : std::as_const(names))
        {
            const quint32 id = plan.nextId++;
            plan.people << Spotter { id, n, newSpotterToken() };
            ids.insert(n, id);
        }
        for (auto it = parts.constBegin(); it != parts.constEnd(); ++it)
        {
            QList<quint32> list;
            for (const QString &n : it.value())
            {
                const bool board = n.compare(boardOperatorName(), Qt::CaseInsensitive) == 0
                                   || n.compare(QStringLiteral("Board operator"), Qt::CaseInsensitive) == 0;
                const quint32 id = board ? kBoardOperator : ids.value(n, kNoSpotter);
                if (!list.contains(id))
                    list << id;
            }
            plan.lists.insert(it.key(), list);
        }
    }
    // Every name a person's own, in any case (S5).
    fixNames(plan);
    if (plan.showId.isEmpty())
    {
        plan.showId = newSpotterToken().left(16);
        made = true;
    }
    m_rotationUnsaved = false;
    /* Only for a show on phones: its printed cards carry what was in the
       file, and the ones printed from what was made here must not die at
       the next open (the show is then modified: Save is offered). */
    m_identityMadeAtLoad = made && plan.phones;
    m_onAtOpenWhen = v == QLatin1String("ShowOpen") ? OnAtShowOpen : OnAtOperate;
    pushPolicy();
    // Loaded as it is: every show opens disarmed (Doc::loaded).
    m_plan = plan;
    changeFiring([this, &starts]() { m_startsAs = starts; }, tr("the show was opened"));
    forgetPhoneKillers(QSet<quint32>(), true);
    m_plan.generation = ++m_planGen;
    assignHolds();
    // H3: the type rows, as saved (every show opens disarmed anyway; units keep theirs in their own XML).
    applyTypes(types, false, false, nullptr);
    // The hazards read with their holds when laid.
    scheduleRebuild();
}

void OutputRuleKeeper::spottersNotRead()
{
    m_spottersLost = true;
    foreach (const Fixture *fx, m_doc->fixtures())
        if (FixtureRest::isHazard(fx) && !m_spottersLostFor.contains(fx->id()))
        {
            m_spottersLostFor.insert(fx->id());
            m_plan.lists.insert(fx->id(), { kNoSpotter });
            m_plan.rehearsalLists.remove(fx->id());
        }
    m_plan.generation = ++m_planGen;
    assignHolds();
    scheduleRebuild();
}

QString OutputRuleKeeper::spottersLostText() const
{
    int n = 0;
    if (m_spottersLost)
    {
        foreach (const Fixture *fx, m_doc->fixtures())
            n += FixtureRest::isHazard(fx) ? 1 : 0;
    }
    return n == 0 ? QString()
                  : tr("Who spots the show's hazards is part of what is missing. None of them fires until it has its "
                       "spotters again (Settings ▸ Hazards).");
}

bool OutputRuleKeeper::onAtOpenArmed() const
{
    switch (m_onAtOpenWhen)
    {
        case OnAtOperate:   return m_seenOperate;
        case OnAtShowOpen:  return true;
    }
    return false;
}

void OutputRuleKeeper::setBlindHoldsExempt(bool hold)
{
    if (hold == m_blindHoldsExempt)
        return;
    m_blindHoldsExempt = hold;
    pushPolicy();
}

void OutputRuleKeeper::pushPolicy()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    const bool armed = onAtOpenArmed();
    QList<Universe *> ua = io->claimUniverses();
    foreach (Universe *u, ua)
    {
        if (u == nullptr)
            continue;
        u->setOnAtOpenArmed(armed);
        u->setBlindHoldsExempt(m_blindHoldsExempt);
    }
    io->releaseUniverses(false);
}

QList<quint32> OutputRuleKeeper::coveredChannels(const Fixture *fx, Fixture::OutputRule rule)
{
    QList<quint32> all, intensity;
    if (fx == nullptr)
        return all;
    for (quint32 i = 0; i < fx->channels(); i++)
    {
        all << i;
        const QLCChannel *ch = fx->channel(i);
        if (ch != nullptr && ch->group() == QLCChannel::Intensity)
            intensity << i;
    }
    if (rule == Fixture::ExemptBlackout || rule == Fixture::ExemptGrandMaster
        || rule == Fixture::ShowOnly)
        return all;
    return intensity.isEmpty() ? all : intensity;
}

QByteArray OutputRuleKeeper::bitsFor(quint32 universe) const
{
    QByteArray bits(UNIVERSE_SIZE, char(0));
    foreach (Fixture *fx, m_doc->fixtures())
    {
        const Fixture::OutputRules rules = fx->outputRules();
        if (rules == Fixture::OutputRules() || fx->isPatched() == false)
            continue;

        auto mark = [&bits, fx, universe](Fixture::OutputRule rule, char bit) {
            foreach (quint32 i, coveredChannels(fx, rule))
            {
                const quint32 abs = fx->universeAddress() + i;   // runs on past 512 when cross-universe
                if ((abs >> 9) == universe)
                    bits[int(abs & 0x1ff)] = char(bits.at(int(abs & 0x1ff)) | bit);
            }
        };
        if (rules & Fixture::ExemptGrandMaster)
            mark(Fixture::ExemptGrandMaster, char(Universe::GMExempt));
        // Blackout always wins over Show only: Ignore Blackout does not
        // apply to a Show-only fixture.
        if ((rules & Fixture::ExemptBlackout) && (rules & Fixture::ShowOnly) == 0)
            mark(Fixture::ExemptBlackout, char(Universe::BlackoutExempt));
        if (rules & Fixture::Switch)
            mark(Fixture::Switch, char(Universe::SwitchOutput));
        // Show only wins over On when not in use: "full when nothing sets
        // it" would drive a laser or a flame with no GO at all.
        if ((rules & Fixture::OnAtOpen) && (rules & Fixture::ShowOnly) == 0)
            mark(Fixture::OnAtOpen, char(Universe::OnAtOpenOutput));
        if (rules & Fixture::ShowOnly)
            mark(Fixture::ShowOnly, char(Universe::ShowOnlyOutput));
    }
    /* R8-2: a channel a Show-only fixture shares with another (patched over
       it): Show only wins there too -- never on when not in use, never past
       Blackout, whichever fixture asked. */
    for (int c = 0; c < UNIVERSE_SIZE; c++)
    {
        const uchar b = uchar(bits.at(c));
        if (b & Universe::ShowOnlyOutput)
            bits[c] = char(b & ~(Universe::OnAtOpenOutput | Universe::BlackoutExempt));
    }
    return bits;
}

uchar OutputRuleKeeper::safeValue(const Fixture *fx, quint32 channel)
{
    const QLCChannel *ch = fx != nullptr ? fx->channel(channel) : nullptr;
    if (ch == nullptr)
        return 0;
    // Dark: a relay open, a dimmer at 0, whatever its definition's default.
    if (ch->group() == QLCChannel::Intensity)
        return 0;
    // A fixture with no definition (a generic dimmer pack, a relay) has no
    // groups to go by: every channel of it is its output.
    if (fx->fixtureDef() == nullptr || fx->fixtureDef()->type() == QLCFixtureDef::Dimmer)
        return 0;
    return FixtureRest::restValue(fx, channel);
}

QByteArray OutputRuleKeeper::safeValuesFor(quint32 universe) const
{
    QByteArray safe(UNIVERSE_SIZE, char(0));
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if ((fx->outputRules() & Fixture::ShowOnly) == 0 || fx->isPatched() == false)
            continue;
        for (quint32 i = 0; i < fx->channels(); i++)
        {
            const quint32 abs = fx->universeAddress() + i;
            if ((abs >> 9) == universe)
                safe[int(abs & 0x1ff)] = char(safeValue(fx, i));
        }
    }
    return safe;
}

QByteArray OutputRuleKeeper::blackoutRulesFor(quint32 universe, QByteArray *safe,
                                              QVector<quint32> *units) const
{
    /* Blackout is about light. It hides every light (a dimmer to 0), turns
       every laser and hazard off whatever kind of channel fires it -- most
       lasers have no dimmer -- and never moves a machine. On an address two
       fixtures share, off wins. */
    QByteArray rules(UNIVERSE_SIZE, char(Universe::BlackoutAsLight));
    *safe = QByteArray(UNIVERSE_SIZE, char(0));
    *units = QVector<quint32>(UNIVERSE_SIZE, Fixture::invalidId());
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx->isPatched() == false)
            continue;
        const bool off = FixtureRest::isLaser(fx) || FixtureRest::isHazard(fx);
        if (!off && !FixtureRest::freezesOnStop(fx))
            continue;
        /* Ignore Blackout stands for a hazer left running, but never for a
           laser or a burst -- and not in Blind, where no hazard stays on. */
        const bool ignores = (fx->outputRules() & Fixture::ExemptBlackout)
                             && FixtureRest::isLaser(fx) == false
                             && FixtureRest::behaviour(fx) == Fixture::HazardRunningBehaviour;
        for (quint32 i = 0; i < fx->channels(); i++)
        {
            const quint32 abs = fx->universeAddress() + i;
            if ((abs >> 9) != universe)
                continue;
            const int c = int(abs & 0x1ff);
            if (off)
            {
                // Its aim stays: a head must not swing as it goes dark.
                if (FixtureRest::holdsPosition(fx->channel(i)))
                    continue;
                if (ignores && rules.at(c) == char(Universe::BlackoutToSafe))
                    continue;
                rules[c] = char(ignores ? Universe::BlindToSafe : Universe::BlackoutToSafe);
                (*safe)[c] = char(ignores ? FixtureRest::hazardOffValue(fx, i) : safeValue(fx, i));
                (*units)[c] = fx->id();
            }
            else if (rules.at(c) == char(Universe::BlackoutAsLight))
            {
                rules[c] = char(Universe::BlackoutLeaves);
            }
        }
    }
    return rules;
}

QByteArray OutputRuleKeeper::positionsFor(quint32 universe) const
{
    // Q326: the one rule the Simple Desk and the VC sliders keep too. A
    // curtain is held whole (FixtureRest::freezesOnStop()).
    QByteArray pos(UNIVERSE_SIZE, char(0));
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if ((fx->outputRules() & Fixture::ShowOnly) == 0 || fx->isPatched() == false)
            continue;
        const bool machine = FixtureRest::freezesOnStop(fx);
        for (quint32 i = 0; i < fx->channels(); i++)
        {
            const quint32 abs = fx->universeAddress() + i;
            if ((abs >> 9) == universe && (machine || FixtureRest::holdsPosition(fx->channel(i))))
                pos[int(abs & 0x1ff)] = char(1);
        }
    }
    return pos;
}

void OutputRuleKeeper::emergencyStop()
{
    /* Q326: a Show-only head stays where it is -- its pan and tilt held at
       what went out last, before the new session, so no frame between
       sends it to its safe value. Only the rest goes safe. A curtain
       stops where it is, mid-move too: it could be dragging a set piece. */
    FixtureRest::holdShowOnlyHeads(m_doc);
    noteStopAll();
    // Every hazard off and disarmed, before anything else (Q352/Q353).
    disarmHazards(tr("the emergency stop"));
    // E2: a new live session -- every stamp from before is old now, so
    // every writer is held from its next write on (a function's gate at
    // its next tick: the generation moved).
    Function::startLiveSession();
    // Read before the cut below, stamped in the new session.
    holdStageMachinery();
    const quint32 session = GenericFader::liveEpoch();
    m_stopEpoch.store(session, std::memory_order_relaxed);
    // E1: the cut first -- stored values to safe and a frame sent, now,
    // waiting on no function and no list.
    const QList<Universe *> ua = m_doc->inputOutputMap()->universesSnapshot();
    for (Universe *u : ua)
    {
        if (u == nullptr || u->showOnlyChannelCount() == 0)
            continue;
        u->cutShowOnly();
        // Always sent, Blind or not (R8-6): the Show-only channels at safe,
        // the rest as they are (frozen in Blind).
        u->sendHeld();
    }
    // Dark at once: no look's own fade out plays on. Fade and stop is the
    // soft one.
    for (Universe *u : ua)
        if (u != nullptr)
            u->cutFaderFadeOuts();
    // E1, E5: then every function stopped, queued ones too; each is held
    // at once (no source left), so its fade-out is kept off. The Doc's
    // function list is the main thread's: from another thread (an OSC or
    // MSC plugin's) this part is queued there -- the cut is already out.
    auto stopAll = [this]() {
        for (Function *f : m_doc->functions())
            if (f != nullptr && (f->isRunning() || f->sources().isEmpty() == false))
                f->stop(FunctionParent::master());
        // The gates of whatever is still running, worked out as a tick would.
        if (m_doc->masterTimer() != nullptr)
            m_doc->masterTimer()->refreshPreviewGates();
        // After the gates: that waited for the tick in progress, and a
        // timeline ending in a later one takes no look (Show::postRun()).
        FixtureRest::letGoOfHolds(m_doc);
        // And the effects, which would fade out with their looks.
        if (m_doc->effectScriptRunner() != nullptr)
            m_doc->effectScriptRunner()->stopAtOnce();
        // The Show Tree's cue in edit stays off too, until it is asked for.
        if (m_doc->showTree() != nullptr)
            m_doc->showTree()->holdForStop();
        /* Then every fixture at rest, as Stop all does (one path:
           FixtureRest::restAfterStop()): a fogger or a WLED effect not
           marked Show only kept the last value its cue sent (UX-70). Here,
           on the main thread; it takes the universes' frame locks as a patch
           does and never waits for the MasterTimer. */
        FixtureRest::restAfterStop(m_doc);
    };
    if (thread() == QThread::currentThread())
        stopAll();
    else
        QMetaObject::invokeMethod(this, stopAll, Qt::QueuedConnection);
    // E7: only the footer and the Simple Desk hear of it later; they check
    // the session they were told of.
    emit emergencyStopStruck(session);
    QMetaObject::invokeMethod(this, [this]() {
        m_lastHeldBy = showOnlyHeldBy();
        emit showOnlyChanged();
    }, thread() == QThread::currentThread() ? Qt::DirectConnection : Qt::QueuedConnection);
}

bool OutputRuleKeeper::emergencyStopped() const
{
    const quint32 stop = m_stopEpoch.load(std::memory_order_relaxed);
    return stop != 0 && stop == GenericFader::liveEpoch();
}

void OutputRuleKeeper::noteStopAll()
{
    m_stopAllCount.fetch_add(1, std::memory_order_relaxed);
}

quint32 OutputRuleKeeper::stopAllCount() const
{
    return m_stopAllCount.load(std::memory_order_relaxed);
}

QSet<quint32> OutputRuleKeeper::stageMachineryHeldIds() const
{
    QMutexLocker locker(&m_machineMutex);
    return QSet<quint32>(m_machineHeld.keyBegin(), m_machineHeld.keyEnd());
}

void OutputRuleKeeper::endBlackoutCut()
{
    // Not with a GO under it: letting Blackout go never fires a laser.
    InputOutputMap *io = m_doc->inputOutputMap();
    if (io->blackout())
        return;
    for (Universe *u : io->universesSnapshot())
        if (u != nullptr)
            u->noteGoAfterBlackout();
}

void OutputRuleKeeper::noteGo()
{
    /* What the footer says only: the first GO after the stop ends "held:
       emergency stop". It lets nothing go (E4) -- the rule holds what that
       GO does not drive. An automatic writer's (an audio bar stepping a cue
       list: a StampScope) is no GO at all. */
    if (GenericFader::stampOverridden())
        return;
    endBlackoutCut();
    /* The curtains a stop held carry on with what this GO plays. A few
       frames later, so the cue it starts writes first: let go before it,
       a curtain on a relay (intensity) would drop for a frame. A stop in
       between holds them again, and that hold stays. */
    quint32 gen = 0, backGen = 0;
    {
        QMutexLocker locker(&m_machineMutex);
        gen = m_machineHeld.isEmpty() ? 0 : m_machineGen;
        backGen = m_backHeld.isEmpty() || m_backFresh.load() ? 0 : m_backGen;
    }
    if (gen != 0)
        QMetaObject::invokeMethod(this, [this, gen]() {
            QTimer::singleShot(4 * int(MasterTimer::tick()), this, [this, gen]() {
                {
                    QMutexLocker locker(&m_machineMutex);
                    if (m_machineGen != gen)
                        return;
                }
                /* An edit's let-go still gliding when the stop came (the
                   053p review): the GO drops what is left of it, so the
                   cue owns the fixture from where the stop froze it --
                   not a glide fader still mixing over the cue. */
                if (!machineryHeldForEdit())
                    m_editLayer->dropGlides();
                releaseStageMachinery();
            });
        }, Qt::QueuedConnection);
    // A Back's one-shots: this GO plays them again (a Back's own noteGo()
    // comes before its noteBack(), which holds them anew).
    if (backGen != 0)
        QMetaObject::invokeMethod(this, [this, backGen]() {
            QTimer::singleShot(4 * int(MasterTimer::tick()), this, [this, backGen]() {
                {
                    QMutexLocker locker(&m_machineMutex);
                    if (m_backGen != backGen)
                        return;
                    m_backHeld.clear();
                    ++m_backGen;
                }
                m_backLayer->clear();
                emitMachineryChanged();
            });
        }, Qt::QueuedConnection);
    // The hazards: every step a list reaches is watched (watchChaser()).
    if (m_stopEpoch.exchange(0, std::memory_order_relaxed) != 0)
        QMetaObject::invokeMethod(this, [this]() {
            m_lastHeldBy = showOnlyHeldBy();
            emit showOnlyChanged();
            emit emergencyStopEnded();
        }, thread() == QThread::currentThread() ? Qt::DirectConnection : Qt::QueuedConnection);
}

/****************************************************************************
 * Stage machinery: a stop leaves a curtain where it is
 ****************************************************************************/

QVector<OutputRuleKeeper::Machine> OutputRuleKeeper::machinesNow() const
{
    QVector<Machine> out;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || !FixtureRest::freezesOnStop(fx) || isParked(fx->id()))
            continue;
        Machine m;
        m.fixture = fx->id();
        m.behaviour = FixtureRest::behaviour(fx);
        m.onAtOpen = (fx->outputRules() & Fixture::OnAtOpen) != 0;
        m.base = fx->universeAddress();
        m.channels = fx->channels();
        m.showOnly = (fx->outputRules() & Fixture::ShowOnly) != 0;
        m.intensity = QByteArray(int(m.channels), char(0));
        for (quint32 i = 0; i < m.channels; ++i)
        {
            const QLCChannel *ch = fx->channel(i);
            if (ch != nullptr && ch->group() == QLCChannel::Intensity)
                m.intensity[int(i)] = char(1);
        }
        out << m;
    }
    return out;
}

QHash<quint32, QByteArray> OutputRuleKeeper::capture(const QVector<Machine> &machines,
                                                     QList<OutputLayer::Level> *levels) const
{
    /* Where each one is now: what the faders built last frame (its cue's
       fade part way, a hold, or what it was left at). */
    const QList<Universe *> ua = m_doc->inputOutputMap()->universesSnapshot();
    QHash<int, QByteArray> pre, post;
    QHash<quint32, QByteArray> held;
    for (const Machine &m : machines)
    {
        QByteArray values(int(m.channels), char(0));
        for (quint32 i = 0; i < m.channels; ++i)
        {
            const quint32 abs = m.base + i;
            const int u = int(abs >> 9);
            if (u >= ua.size() || ua.at(u) == nullptr)
                continue;
            auto it = pre.find(u);
            if (it == pre.end())
                it = pre.insert(u, ua.at(u)->preGMValues());
            const int a = int(abs & 0x1ff);
            if (a < it.value().size())
                values[int(i)] = it.value().at(a);
            /* On when not in use and nothing sets it: at full on the wire,
               0 before the Grand Master -- held at what is sent. */
            if (m.onAtOpen)
            {
                auto pt = post.find(u);
                if (pt == post.end())
                    pt = post.insert(u, *ua.at(u)->postGMValues());
                if (a < pt.value().size() && uchar(pt.value().at(a)) > uchar(values.at(int(i))))
                    values[int(i)] = pt.value().at(a);
            }
            // Over everything that plays, a Show-only one too (held as its
            // pan and tilt are as well: Universe::holdShowOnlyPositions()).
            if (levels != nullptr)
                *levels << OutputLayer::Level { m.fixture, i, uchar(values.at(int(i))) };
        }
        held.insert(m.fixture, values);
    }
    return held;
}

QList<OutputLayer::Level> OutputRuleKeeper::levelsOf(const QHash<quint32, QByteArray> &held)
{
    QList<OutputLayer::Level> levels;
    for (auto it = held.constBegin(); it != held.constEnd(); ++it)
        for (int i = 0; i < it.value().size(); ++i)
            levels << OutputLayer::Level { it.key(), quint32(i), uchar(it.value().at(i)) };
    return levels;
}

bool OutputRuleKeeper::isParked(quint32 fixtureId) const
{
    const ProgrammerController *pc = m_doc->programmer();
    return pc != nullptr && pc->isFixtureParked(fixtureId);
}

void OutputRuleKeeper::holdStageMachinery()
{
    QVector<Machine> machines;
    {
        QMutexLocker locker(&m_machineMutex);
        // The rig as it is now, when the fixture list is ours to read.
        if (thread() == QThread::currentThread())
            m_machines = machinesNow();
        machines = m_machines;
    }
    // A stop: every hazard safe and disarmed (Q352/Q353).
    disarmHazards(tr("a stop"));
    // What the last GO's hazards skipped is history.
    if (thread() == QThread::currentThread() && !m_hazardsSkipped.isEmpty())
    {
        m_hazardsSkipped.clear();
        m_hazardSkippedBurst.clear();
        m_hazardSkippedSaid.clear();
        emitHazardsChanged();
        if (machines.isEmpty())
            emitMachineryChanged();
    }
    if (machines.isEmpty())
        return;

    // Before anything stops.
    QList<OutputLayer::Level> levels;
    const QHash<quint32, QByteArray> held = capture(machines, &levels);
    {
        QMutexLocker locker(&m_machineMutex);
        m_machineHeld = held;
        m_machinesHeld = machines;
        if (++m_machineGen == 0)
            ++m_machineGen;
    }
    /* Stamped now, in this session (the emergency stop calls this once its
       new session has started): the levels count on a Show-only curtain,
       so nothing played after the stop moves it either. */
    m_machineLayer->set(levels, [](const OutputLayer::Level &) { return true; });
    emitMachineryChanged();
}

void OutputRuleKeeper::releaseStageMachinery()
{
    QVector<Machine> machines;
    {
        QMutexLocker locker(&m_machineMutex);
        if (m_machineHeld.isEmpty())
            return;
        m_machineHeld.clear();
        machines = m_machinesHeld;
        m_machinesHeld.clear();
        if (++m_machineGen == 0)
            ++m_machineGen;
    }
    m_machineLayer->clear();
    /* A Show-only curtain's intensity (a relay given the Curtain symbol):
       the stop's hold there goes too -- the GO's cue at 0 writes nothing
       there, so it would never be let go. Its other channels go at the
       cue's first write there, as a head's pan and tilt do. */
    const QList<Universe *> ua = m_doc->inputOutputMap()->universesSnapshot();
    for (const Machine &m : std::as_const(machines))
    {
        if (!m.showOnly)
            continue;
        for (quint32 i = 0; i < m.channels; ++i)
        {
            const quint32 abs = m.base + i;
            const int u = int(abs >> 9);
            if (i >= quint32(m.intensity.size()) || m.intensity.at(int(i)) == 0
                || u >= ua.size() || ua.at(u) == nullptr)
                continue;
            ua.at(u)->setShowOnlyHoldsPosition(int(abs & 0x1ff), false);
            ua.at(u)->setShowOnlyHoldsPosition(int(abs & 0x1ff), true);
        }
    }
    emitMachineryChanged();
}

void OutputRuleKeeper::holdMachineryForEdit(const QHash<quint32, QByteArray> &drawn)
{
    // An edit pick never fires a hazard, armed or not (Q352/Q353).
    revokeHazards();
    m_restDrawn.clear();
    bool changed = false;
    bool take = false;
    QVector<Machine> machines;
    {
        QMutexLocker locker(&m_machineMutex);
        if (m_editHeld.isEmpty())
        {
            m_machines = machinesNow();
            for (const Machine &m : std::as_const(m_machines))
                if (!m.showOnly)            // Design holds a Show-only one already
                    machines << m;
            take = !machines.isEmpty();
        }
    }
    if (take)
    {
        /* Where each one is now, before the pick's scenes write: what the
           faders built last frame (a run's fade part way, a stop's hold,
           or what it was left at). */
        QList<OutputLayer::Level> levels;
        const QHash<quint32, QByteArray> held = capture(machines, &levels);
        {
            QMutexLocker locker(&m_machineMutex);
            m_editHeld = held;
        }
        m_editLayer->set(levels, [](const OutputLayer::Level &) { return true; });
        changed = true;
    }
    {
        QMutexLocker locker(&m_machineMutex);
        QHash<quint32, QByteArray> mine;
        for (auto it = drawn.constBegin(); it != drawn.constEnd(); ++it)
            if (m_editHeld.contains(it.key()))
                mine.insert(it.key(), it.value());
        if (mine != m_editDrawn)
        {
            m_editDrawn = mine;
            changed = true;
        }
    }
    if (changed)
        emitMachineryChanged();
}

void OutputRuleKeeper::releaseMachineryForEdit(uint glideMs, bool keepDrawn)
{
    if (!keepDrawn)
        forgetDrawnMachinery();
    QHash<quint32, QByteArray> motors;
    bool others = false;
    {
        QMutexLocker locker(&m_machineMutex);
        if (m_editHeld.isEmpty())
            return;
        /* Only a motor travels: a switch or a one-shot is let go of at
           once, never mixed through its switch point (or its trigger). */
        for (auto it = m_editHeld.constBegin(); it != m_editHeld.constEnd(); ++it)
        {
            bool motor = false;
            for (const Machine &m : std::as_const(m_machines))
                if (m.fixture == it.key())
                    motor = m.behaviour == Fixture::MachineryBehaviour;
            if (motor)
                motors.insert(it.key(), it.value());
            else
                others = true;
        }
        if (keepDrawn)
            for (auto it = m_editDrawn.constBegin(); it != m_editDrawn.constEnd(); ++it)
                if (it.value() != m_editHeld.value(it.key()))
                    m_restDrawn.insert(it.key(), qMakePair(it.value(), m_editHeld.value(it.key())));
        m_editHeld.clear();
        m_editDrawn.clear();
    }
    if (others)
        m_editLayer->set(levelsOf(motors), [](const OutputLayer::Level &) { return false; });
    m_editLayer->glideOut(glideMs);
    emitMachineryChanged();
}

bool OutputRuleKeeper::machineryHeldForEdit() const
{
    QMutexLocker locker(&m_machineMutex);
    return !m_editHeld.isEmpty();
}

bool OutputRuleKeeper::heldForEdit(quint32 fixtureId, QByteArray *drawn) const
{
    QMap<quint32, uchar> desk;
    const auto deskOver = [&desk](QByteArray *levels) {
        for (auto it = desk.constBegin(); it != desk.constEnd(); ++it)
            if (int(it.key()) < levels->size())
                (*levels)[int(it.key())] = char(it.value());
    };
    {
        QMutexLocker locker(&m_machineMutex);
        desk = m_deskMachines.value(fixtureId);
        if (m_editHeld.contains(fixtureId))
        {
            if (drawn != nullptr)
            {
                *drawn = m_editDrawn.value(fixtureId);
                /* The Simple Desk over the cue in edit, as on stage. (Empty:
                   drawn from the output, which has the desk's value.) */
                deskOver(drawn);
            }
            return true;
        }
    }
    // The show on stage: where it really is, whatever an editor still plays.
    const Fixture *fx = m_machineIds.contains(fixtureId) ? m_doc->fixture(fixtureId) : nullptr;
    if (fx == nullptr || !fx->isPatched() || m_doc->showTree() == nullptr || m_doc->showTree()->runHasStage())
        return false;
    const QByteArray now = machineLevels(fx);
    // What a preview would do with it now, over where a cue last had it.
    const auto rest = m_restDrawn.constFind(fixtureId);
    QByteArray at = rest != m_restDrawn.constEnd() && rest.value().second == now ? rest.value().first : now;
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    if (fx->universe() < quint32(universes.count()))
        for (int c = 0; c < at.size(); ++c)
        {
            uchar v = 0;
            if (universes.at(int(fx->universe()))->previewedValue(int(fx->address()) + c, &v))
                at[c] = char(v);
        }
    // Last: no preview draws over what the desk holds.
    deskOver(&at);
    if (at == now)
        return false;
    if (drawn != nullptr)
        *drawn = at;
    return true;
}

/****************************************************************************
 * The Simple Desk
 ****************************************************************************/

bool OutputRuleKeeper::retakeDeskLocked()
{
    QSet<quint32> off = m_deskZero;
    for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
        off.insert(it.key());
    if (off == m_deskOff)
        return false;
    for (quint32 id : (off | m_deskOff))
    {
        if (off.contains(id) && m_deskOff.contains(id))
            continue;
        // Taken or let go of: nothing reached by now fires it.
        m_deskOffSerial.insert(id, m_reachSerial);
        // Its burst is over: no span, no press carries it on.
        for (auto r = m_reach.begin(); r != m_reach.end(); ++r)
        {
            r.value().granted.remove(id);
            r.value().spanCarry.remove(id);
            r.value().press.remove(id);
        }
        m_press.remove(id);
    }
    m_deskOff = off;
    return true;
}

void OutputRuleKeeper::setDeskLevels(const QMap<uint, uchar> &levels, bool repatched)
{
    if (levels == m_deskLevels && !repatched)
        return;
    const QMap<uint, uchar> was = repatched ? QMap<uint, uchar>() : m_deskLevels;
    m_deskLevels = levels;

    // The hazards held off: any channel of one the desk has, it is at 0.
    bool hazards = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        QSet<quint32> off;
        for (quint32 id : std::as_const(m_hazardOrder))
        {
            const Hazard h = m_hazards.value(id);
            const auto it = levels.lowerBound(h.base);
            if (it != levels.constEnd() && it.key() < h.base + h.channels)
                off.insert(id);
        }
        m_deskZero = off;
        for (quint32 id : std::as_const(off))
            hazards = m_hand.remove(id) > 0 || hazards;     // held at 0: the hand's levels go
        hazards = retakeDeskLocked() || hazards;
    }
    if (hazards)
    {
        grantHazards(Function::invalidId());
        logHazardOutputs(tr("Simple Desk"));
        emitHazardsChanged();
    }

    // The machinery: only what changed.
    QList<uint> touched;
    for (auto it = was.constBegin(); it != was.constEnd(); ++it)
        if (!levels.contains(it.key()))
            touched << it.key();
    for (auto it = levels.constBegin(); it != levels.constEnd(); ++it)
        if (const auto old = was.constFind(it.key()); old == was.constEnd() || old.value() != it.value())
            touched << it.key();
    QSet<quint32> moved;
    QHash<quint32, QByteArray> stopHeld, editHeld, backHeld;
    bool stop = false, edit = false, back = false, machines = false;
    {
        QMutexLocker locker(&m_machineMutex);
        if (repatched)
        {
            machines = !m_deskMachines.isEmpty();
            m_deskMachines.clear();
        }
        for (uint abs : std::as_const(touched))
        {
            const Fixture *fx = m_doc->fixture(m_doc->fixtureForAddress(abs));
            if (fx == nullptr || !fx->isPatched() || !FixtureRest::freezesOnStop(fx))
                continue;
            const quint32 id = fx->id(), ch = abs - fx->universeAddress();
            machines = true;
            const auto now = levels.constFind(abs);
            if (now == levels.constEnd())
            {
                /* Let go of: a hold under it already has the hand's value,
                   so it stays; else what plays has it again. */
                auto d = m_deskMachines.find(id);
                if (d != m_deskMachines.end())
                {
                    d.value().remove(ch);
                    if (d.value().isEmpty())
                        m_deskMachines.erase(d);
                }
                continue;
            }
            m_deskMachines[id].insert(ch, now.value());
            auto follow = [&](QHash<quint32, QByteArray> &held, bool *any) {
                auto h = held.find(id);
                if (h == held.end() || int(ch) >= h.value().size() || uchar(h.value().at(int(ch))) == now.value())
                    return;
                h.value()[int(ch)] = char(now.value());
                *any = true;
                moved.insert(id);
            };
            follow(m_machineHeld, &stop);
            follow(m_editHeld, &edit);
            follow(m_backHeld, &back);
        }
        stopHeld = m_machineHeld;
        editHeld = m_editHeld;
        backHeld = m_backHeld;
    }
    // Set by hand now, in this session.
    const auto byHand = [&moved](const OutputLayer::Level &l) { return moved.contains(l.fixtureId); };
    if (stop)
        m_machineLayer->set(levelsOf(stopHeld), byHand);
    if (edit)
        m_editLayer->set(levelsOf(editHeld), byHand);
    if (back)
        m_backLayer->set(levelsOf(backHeld), byHand);
    if (machines)
        emitMachineryChanged();
    emit deskLevelsChanged();
}

bool OutputRuleKeeper::deskMovesMachine(quint32 fixtureId) const
{
    QMutexLocker locker(&m_machineMutex);
    return m_deskMachines.contains(fixtureId);
}

quint32 OutputRuleKeeper::hazardAt(quint32 abs) const
{
    QMutexLocker locker(&m_hazardMutex);
    for (auto it = m_hazards.constBegin(); it != m_hazards.constEnd(); ++it)
        if (abs >= it.value().base && abs < it.value().base + it.value().channels)
            return it.key();
    return Fixture::invalidId();
}

QString OutputRuleKeeper::hazardDeskReason(quint32 fixtureId) const
{
    bool burst = true, must = false;
    QString name;
    {
        QMutexLocker locker(&m_hazardMutex);
        const auto it = m_hazards.constFind(fixtureId);
        if (it == m_hazards.constEnd())
            return QString();
        burst = it.value().burst;
        must = it.value().mustHold;
        name = it.value().name;
    }
    if (hazardsLockedOut())
        return tr("%1 is a hazard, and hazards are locked out: nothing raises it until Hazard lockout is "
                  "turned off on the Run tab.").arg(name);
    if (m_doc->isRehearsalMode() && hazardDryNow(fixtureId))
        return tr("Locked: %1 is a hazard on a dry run, so nothing comes out. To work it here, switch it to fire "
                  "for real on the Run tab first.").arg(name);
    const QString how = burst
        ? tr("Its cue fires it, while its spotter holds Hazard hold.")
        : must ? tr("Its cue turns it on, once its spotter has armed it with Hazard arm and holds Hazard hold.")
               : tr("Its cue turns it on, once its spotter has armed it with Hazard arm.");
    const QString hand = burst
        ? tr("In Rehearsal these sliders work too, while Hazard hold is held.")
        : must ? tr("In Rehearsal these sliders work too, once it is armed and while Hazard hold is held.")
               : tr("In Rehearsal these sliders work too, once it is armed.");
    return tr("Locked: %1 is a hazard.").arg(name) + QLatin1Char(' ') + how + QLatin1Char(' ') + hand;
}

/*****************************************************************************
 * A hazard by hand, on the Simple Desk
 *****************************************************************************/

bool OutputRuleKeeper::holdsOn(GateKind kind, quint32 mask) const
{
    if (mask == 0)
        return false;
    static const std::atomic<quint32> same { 1 };
    for (int i = 0; i < kHolds; ++i)
    {
        if (!(mask & (1u << i)))
            continue;
        // The gate itself, whatever it was granted for.
        for (const bool arm : { true, false })
        {
            if (kind == (arm ? BurstGates : RunningGates))
                continue;
            FaderGate g = arm ? m_holds[i].armGate : m_holds[i].gate;
            g.grant = &same;
            g.epoch = &same;
            g.deadline = nullptr;
            if (!g.open())
                return false;
        }
    }
    return true;
}

bool OutputRuleKeeper::handGatesOpen(GateKind kind, quint32 mask) const
{
    if (mask == 0 || !m_handCommon[kind == BurstGates ? 1 : 0].open())
        return false;
    for (int i = 0; i < kHolds; ++i)
    {
        if (!(mask & (1u << i)))
            continue;
        if (!(kind == BurstGates ? m_holds[i].handGate : m_holds[i].handArmGate).open()
            || (kind == ArmAndHoldGates && !m_holds[i].handGate.open()))
            return false;
    }
    return true;
}

quint64 OutputRuleKeeper::pressCount(quint32 mask) const
{
    quint64 n = 0;
    for (int i = 0; i < kHolds; ++i)
        if (mask & (1u << i))
            n += m_holds[i].letGoGen.load(std::memory_order_acquire);
    return n;
}

uint OutputRuleKeeper::handLimitMs(quint32 fixtureId) const
{
    const uint any = burstLimitMs(ShowTree::invalidId());
    QMutexLocker locker(&m_hazardMutex);
    const uint type = m_hazards.value(fixtureId).typeLimitMs;
    return type > 0 ? qMin(any, type) : any;
}

bool OutputRuleKeeper::handMayRaise(quint32 fixtureId, QString *why) const
{
    auto no = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    Hazard h;
    bool zero = false;
    bool dry = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        const auto it = m_hazards.constFind(fixtureId);
        if (it == m_hazards.constEnd())
            return false;
        h = it.value();
        zero = m_deskZero.contains(fixtureId);
        dry = dryLocked(fixtureId);
    }
    if (m_shutDown || m_lockedOut.load(std::memory_order_acquire))
        return no(hazardDeskReason(fixtureId));
    if (!m_doc->isRehearsalMode())
        return no(hazardDeskReason(fixtureId));
    if (h.parked)
        return no(tr("%1 is parked: it stays off.").arg(h.name));
    if (dry)
        return no(tr("%1 is on a dry run: it stays off. Switch it to fire for real on the Run tab first.").arg(h.name));
    if (m_rehearsing.load(std::memory_order_acquire))
        return no(tr("Hazards are parked while Rehearse runs."));
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->outputInhibited())
        return no(tr("Blind is on: a hazard is never worked by hand in Blind."));
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->blackout())
        return no(tr("Blackout is on: a hazard is never worked by hand in Blackout."));
    if (zero)
        return no(tr("%1 is kept off here. Let go of it first (the X under its slider).").arg(h.name));
    if (!holdsOn(gateKind(h), h.holds))
        return no(hazardDeskReason(fixtureId));
    if (h.burst)
    {
        const HandBurst b = m_handBursts.value(fixtureId);
        const uint limit = handLimitMs(fixtureId);
        if (b.press == pressCount(h.holds) && b.usedMs >= qint64(limit))
            return no(tr("%1 reached its %2 limit. Let go of Hazard hold and press it again.")
                          .arg(h.name, limitText(limit)));
    }
    return true;
}

bool OutputRuleKeeper::setHandLevel(quint32 abs, uchar value, QString *why)
{
    // Whatever closed since goes first: nothing old is let out with this.
    checkHands();
    const quint32 id = hazardAt(abs);
    /* Read before what is checked: a stop, a disarm or a let-go from another
       thread after this leaves what is granted below out of date, shut. */
    const quint32 step = m_handStep.load(std::memory_order_acquire);
    quint32 gen[kHolds];
    for (int i = 0; i < kHolds; ++i)
        gen[i] = m_holds[i].letGoGen.load(std::memory_order_acquire);
    if (id == Fixture::invalidId() || !handMayRaise(id, why))
        return false;
    // Its cue's levels stay on the channels the hand does not touch.
    const QByteArray out = hazardOutput(id);
    quint32 mask = 0;
    bool taken = false;
    bool holds = true;
    {
        QMutexLocker locker(&m_hazardMutex);
        const Hazard h = m_hazards.value(id);
        mask = h.holds;
        holds = h.burst || h.mustHold;
        QByteArray v = m_hand.contains(id) ? m_hand.value(id) : out;
        if (v.size() != int(h.channels))
            v = h.off;
        // The bottom of the slider is off, where its definition says 0 is not.
        const int c = int(abs - h.base);
        v[c] = value == 0 ? h.off.at(c) : char(value);
        m_hand.insert(id, v);
        taken = retakeDeskLocked();
    }
    if (holds)
        for (int i = 0; i < kHolds; ++i)
            if (mask & (1u << i))
                m_holds[i].handGen.store(gen[i], std::memory_order_release);
    m_handGrant.store(step, std::memory_order_release);
    updateHandClock();
    // Taken: the cue's grant for it goes. Then only the level moves.
    if (taken)
        grantHazards(Function::invalidId());
    else
        applyHazards();
    logHazardOutputs(tr("by hand on the Simple Desk"));
    emitHazardsChanged();
    return true;
}

QMap<uint, uchar> OutputRuleKeeper::handLevels() const
{
    QMap<uint, uchar> out;
    QMutexLocker locker(&m_hazardMutex);
    for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
        for (int i = 0; i < it.value().size(); ++i)
            out.insert(m_hazards.value(it.key()).base + quint32(i), uchar(it.value().at(i)));
    return out;
}

void OutputRuleKeeper::releaseHand(quint32 fixtureId)
{
    dropHands({ fixtureId }, tr("let go of on the Simple Desk"));
}

void OutputRuleKeeper::dropHands(const QSet<quint32> &ids, const QString &why)
{
    {
        QMutexLocker locker(&m_hazardMutex);
        bool any = false;
        for (quint32 id : ids)
            any = m_hand.remove(id) > 0 || any;
        if (!any)
            return;
        retakeDeskLocked();
    }
    updateHandClock();
    // Its cue does not take it back: off until a later GO fires it.
    grantHazards(Function::invalidId());
    logHazardOutputs(why);
}

void OutputRuleKeeper::checkHands()
{
    QSet<quint32> gone;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
        {
            const Hazard h = m_hazards.value(it.key());
            if (h.parked || !handGatesOpen(gateKind(h), h.holds))
                gone.insert(it.key());
        }
    }
    if (!gone.isEmpty())
        dropHands(gone, tr("disarmed or let go of"));
}

void OutputRuleKeeper::updateHandOpen()
{
    m_handOpen.store(m_doc->isRehearsalMode(), std::memory_order_release);
    checkHands();
}

void OutputRuleKeeper::updateHandClock()
{
    const qint64 now = FaderGate::nowMs();
    QHash<quint32, quint32> up;         // Burst hazards up by hand -> their holds
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_hand.constBegin(); it != m_hand.constEnd(); ++it)
        {
            const Hazard h = m_hazards.value(it.key());
            const QByteArray v = it.value();
            if (h.burst && std::any_of(v.cbegin(), v.cend(), [](char c) { return c != 0; }))
                up.insert(it.key(), h.holds);
        }
    }
    for (auto it = m_handBursts.begin(); it != m_handBursts.end(); ++it)
        if (it.value().upSince >= 0 && !up.contains(it.key()))
        {
            it.value().usedMs += now - it.value().upSince;
            it.value().upSince = -1;
        }
    qint64 next = -1;
    for (auto it = up.constBegin(); it != up.constEnd(); ++it)
    {
        HandBurst &b = m_handBursts[it.key()];
        // Every hold let go of and pressed again starts it afresh.
        const quint64 press = pressCount(it.value());
        if (b.press != press)
        {
            b = HandBurst();
            b.press = press;
        }
        if (b.upSince < 0)
            b.upSince = now;
        const qint64 due = b.upSince + qint64(handLimitMs(it.key())) - b.usedMs;
        next = next < 0 ? due : qMin(next, due);
    }
    m_handDeadline.store(next, std::memory_order_release);
    if (m_handTimer == nullptr)
    {
        m_handTimer = new QTimer(this);
        m_handTimer->setTimerType(Qt::PreciseTimer);
        m_handTimer->setSingleShot(true);
        // At the limit the output has shut it: every Burst up by hand goes.
        connect(m_handTimer, &QTimer::timeout, this, [this]() {
            if (const qint64 due = m_handDeadline.load(); due >= 0 && FaderGate::nowMs() < due)
                m_handTimer->start(int(due - FaderGate::nowMs()) + 1);
            else
                checkHands();
        });
    }
    if (next >= 0)
        m_handTimer->start(int(qBound(qint64(0), next - now + 1, qint64(INT_MAX))));
    else
        m_handTimer->stop();
}

QByteArray OutputRuleKeeper::machineLevels(const Fixture *fixture) const
{
    QByteArray now(int(fixture->channels()), char(0));
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    if (fixture->universe() < quint32(universes.count()))
        for (int c = 0; c < now.size(); ++c)
            now[c] = char(universes.at(int(fixture->universe()))
                              ->channelSnapshot(int(fixture->address()) + c).preGM);
    return now;
}

void OutputRuleKeeper::forgetDrawnMachinery()
{
    const bool any = !m_restDrawn.isEmpty();
    m_restDrawn.clear();
    if (any)
        emitMachineryChanged();
}

void OutputRuleKeeper::checkPreviewedMachinery()
{
    size_t seen = 0;
    for (quint32 id : std::as_const(m_machineIds))
    {
        QByteArray drawn;
        if (heldForEdit(id, &drawn))
            seen ^= qHash(qMakePair(id, drawn), size_t(id) + 1);
    }
    if (seen == m_previewedSeen)
        return;
    m_previewedSeen = seen;
    emitMachineryChanged();
}

QMap<quint32, uchar> OutputRuleKeeper::deskMachineLevels(quint32 fixtureId) const
{
    QMutexLocker locker(&m_machineMutex);
    return m_deskMachines.value(fixtureId);
}

bool OutputRuleKeeper::stageMachineryHeld() const
{
    QMutexLocker locker(&m_machineMutex);
    return !m_machineHeld.isEmpty();
}

QString OutputRuleKeeper::stageMachineryHeldText() const
{
    QHash<quint32, QByteArray> held;
    {
        QMutexLocker locker(&m_machineMutex);
        held = m_machineHeld;
    }
    if (held.isEmpty())
        return QString();
    /* The curtains first -- the operator's next move depends on where
       they stopped -- then how many more (relays, drops, a turntable). */
    QList<quint32> curtains;
    for (auto it = held.constBegin(); it != held.constEnd(); ++it)
        if (Scenery::isCurtainFixture(m_doc->fixture(it.key())))
            curtains << it.key();
    const int others = int(held.size()) - int(curtains.size());
    QString what;
    if (curtains.size() == 1)
    {
        const Fixture *fx = m_doc->fixture(curtains.first());
        if (fx == nullptr || fx->fixtureMode() == nullptr)
            what = tr("Curtain stopped");
        else
            what = tr("Curtain stopped at %1%").arg(qRound(
                Scenery::poseFromValues(fx->fixtureMode(), held.value(curtains.first())).open * 100.0));
    }
    else if (curtains.size() > 1)
        what = tr("%n curtains stopped", "", int(curtains.size()));
    if (others > 0)
    {
        if (!what.isEmpty())
            what += tr(" · %n more held", "", others);
        else if (others == 1)
        {
            const Fixture *fx = m_doc->fixture(held.constBegin().key());
            what = tr("%1 held").arg(fx != nullptr ? fx->name() : tr("Stage machinery"));
        }
        else
            what = tr("%n held where they are", "", others);
    }
    return tr("%1 — GO to carry on").arg(what);
}

void OutputRuleKeeper::noteBack()
{
    if (GenericFader::stampOverridden())
        return;
    QVector<Machine> shots;
    {
        QMutexLocker locker(&m_machineMutex);
        m_machines = machinesNow();
        for (const Machine &m : std::as_const(m_machines))
            if (m.behaviour == Fixture::OneShotBehaviour)
                shots << m;
    }
    if (shots.isEmpty())
        return;
    // Where each is now, before the Back's cue writes (the action waits
    // for the next tick): dropped stays dropped.
    QList<OutputLayer::Level> levels;
    const QHash<quint32, QByteArray> held = capture(shots, &levels);
    {
        QMutexLocker locker(&m_machineMutex);
        m_backHeld = held;
        if (++m_backGen == 0)
            ++m_backGen;
    }
    m_backLayer->set(levels, [](const OutputLayer::Level &) { return true; });
    /* The Back's own GO (its claim, right after) is not the next GO: it
       must not let go of what this Back holds. Over once the event loop
       comes round. */
    m_backFresh = true;
    QTimer::singleShot(0, this, [this]() { m_backFresh = false; });
    emitMachineryChanged();
}

bool OutputRuleKeeper::oneShotsHeldForBack() const
{
    QMutexLocker locker(&m_machineMutex);
    return !m_backHeld.isEmpty();
}

OutputRuleKeeper::Hazard OutputRuleKeeper::hazardOf(const Fixture *fx) const
{
    Hazard h;
    h.base = fx->universeAddress();
    h.channels = fx->channels();
    h.burst = FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour;
    h.parked = isParked(fx->id());
    /* Every spotter on its list (H1): a Burst's holds, a Running one's
       arms. None, or one with no hold: never all held, never fires. */
    h.holds = 0;
    for (quint32 s : spottersNow(fx->id()))
        h.holds |= 1u << holdOfSpotter(s);
    if (h.holds == 0)
        h.holds = 1u << kNeverHold;
    /* H3: a Running hazard whose type needs a laser safety officer and
       whose list has nobody but the Board operator never fires: the hold
       nobody has is added to its holds, so no arm alone lets it on. */
    if (!h.burst && lacksLso(fx, showMode()))
        h.holds |= 1u << kNeverHold;
    h.mustHold = !h.burst && m_plan.mustHold.contains(fx->id());
    if (h.burst)
        h.typeLimitMs = effectiveLimitMs(fx);   // its row's and its own kept limit, the shorter
    h.name = fx->name();
    /* Off is 0, unless its definition says 0 is not and gives a value that is. */
    const HazardMarks marks = FixtureRest::declaredHazard(fx);
    h.off = QByteArray(int(h.channels), char(0));
    for (quint32 i = 0; i < h.channels; ++i)
        if (const QLCChannel *ch = fx->channel(i))
            h.off[int(i)] = char(marks.offValue(ch->name()));
    return h;
}

void OutputRuleKeeper::layHazards()
{
    pinTypeLeavers();
    QHash<quint32, Hazard> hazards;
    QList<quint32> order;
    QList<QPair<Fixture *, bool> > stays;
    QHash<quint32, Hazard> was;
    {
        QMutexLocker locker(&m_hazardMutex);
        was = m_hazards;
    }
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched())
            continue;
        /* Once a hazard, a hazard until set to something else by hand
           (second review, 8): a guess that changed keeps it one. */
        if (!FixtureRest::isHazard(fx) && was.contains(fx->id()) && !fx->behaviourOverridden())
            stays << qMakePair(fx, was.value(fx->id()).burst);
        else if (!FixtureRest::isHazard(fx))
            continue;
        Hazard h = hazardOf(fx);
        if (!FixtureRest::isHazard(fx))
            h.burst = was.value(fx->id()).burst;
        hazards.insert(fx->id(), h);
        order << fx->id();
    }
    for (const auto &st : std::as_const(stays))
    {
        st.first->setBehaviourSetting(st.second ? Fixture::HazardBurstBehaviour : Fixture::HazardRunningBehaviour);
        logHazard(tr("%1 stays a hazard (its name or definition no longer says so): set its "
                     "Behaves as by hand to change it").arg(st.first->name()));
    }
    bool changed = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        changed = order != m_hazardOrder;
        for (auto it = hazards.constBegin(); !changed && it != hazards.constEnd(); ++it)
        {
            const Hazard was = m_hazards.value(it.key());
            changed = was.burst != it.value().burst || was.mustHold != it.value().mustHold || was.channels != it.value().channels
                      || was.parked != it.value().parked || was.base != it.value().base
                      || was.name != it.value().name || was.holds != it.value().holds
                      || was.typeLimitMs != it.value().typeLimitMs || was.off != it.value().off;
        }
        const QSet<quint32> wasDry = dryOnesLocked();
        m_hazards = hazards;
        m_hazardOrder = order;
        settleFiringLocked(wasDry);      // of another kind now, it may start as the other
        // The rig changed under the hand: what it had up goes.
        if (changed && !m_hand.isEmpty())
        {
            m_hand.clear();
            m_handStep.fetch_add(1, std::memory_order_acq_rel);
            retakeDeskLocked();
        }
    }
    {
        // Every universe told again (one added since has none of it).
        QMutexLocker apply(&m_hazardApplyMutex);
        m_passForce = true;
    }
    // The rig changed under the grants: worked out again from the steps.
    if (changed)
        grantHazards(Function::invalidId());
    else
        applyHazards();
    if (changed)
        emitHazardsChanged();
    scheduleHazardCall();
}

void OutputRuleKeeper::layHazardNow(quint32 fixtureId)
{
    Fixture *fx = m_doc->fixture(fixtureId);
    bool hazard = fx != nullptr && fx->isPatched() && FixtureRest::isHazard(fx);
    bool was = false;
    Hazard old;
    {
        QMutexLocker locker(&m_hazardMutex);
        was = m_hazards.contains(fixtureId);
        old = m_hazards.value(fixtureId);
    }
    if (!hazard && !was)
        return;             // a light stays a light: nothing to lay
    /* Once a hazard, a hazard until someone sets it to something else by
       hand (the second review, 8): a rename ("CO2 jet" -> "DS Jet") or a
       definition's change that loses the guess keeps it one, set by hand
       to its kind now, said in the log and listed in Show Review. */
    if (!hazard && was && fx != nullptr && fx->isPatched() && !fx->behaviourOverridden())
    {
        fx->setBehaviourSetting(old.burst ? Fixture::HazardBurstBehaviour : Fixture::HazardRunningBehaviour);
        logHazard(tr("%1 stays a hazard (its name or definition no longer says so): set its "
                     "Behaves as by hand to change it").arg(fx->name()));
        return;             // its changed() comes back here as a hazard
    }
    bool changed = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        const QSet<quint32> wasDry = dryOnesLocked();
        if (hazard)
        {
            const Hazard h = hazardOf(fx);
            changed = !was || old.base != h.base || old.channels != h.channels || old.burst != h.burst
                      || old.mustHold != h.mustHold
                      || old.parked != h.parked || old.name != h.name || old.holds != h.holds
                      || old.off != h.off;
            m_hazards.insert(fixtureId, h);
            if (!was)
                m_hazardOrder << fixtureId;
        }
        else
        {
            m_hazards.remove(fixtureId);
            m_hazardOrder.removeAll(fixtureId);
            m_firingNow.remove(fixtureId);
            changed = true;
        }
        settleFiringLocked(wasDry);
        if (changed && m_hand.remove(fixtureId) > 0)
            retakeDeskLocked();
    }
    if (!changed)
        return;
    if (was && !hazard && fx != nullptr && fx->behaviourOverridden())
        logHazard(tr("%1 set to %2 by hand: no longer a hazard")
                      .arg(fx->name(), Fixture::behaviourName(Fixture::Behaviour(fx->behaviourSetting()))));
    // Moved, re-patched, of another kind, or new: what it was granted is gone.
    grantHazards(Function::invalidId());
    emitHazardsChanged();
}

void OutputRuleKeeper::guessesChanged()
{
    // The show going away (clearContents(), ~Doc): its definitions with it.
    if (m_clearing)
        return;
    // Many at once while a show loads: it is laid when the load ends.
    if (m_doc->loadStatus() == Doc::Loading)
    {
        scheduleRebuild();
        return;
    }
    layHazards();
}

void OutputRuleKeeper::applyHazards()
{
    QMutexLocker apply(&m_hazardApplyMutex);
    QList<OutputLayer::Level> safe;
    // Each kind's levels by the set of holds they need (H1).
    QMap<quint32, QList<OutputLayer::Level> > burst, running, held;
    // The hand's (setHandLevel()), by kind: its cue lays nothing meanwhile.
    QMap<GateKind, QMap<quint32, QList<OutputLayer::Level> > > hand;
    QSet<quint32> passHeld;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(m_hazardOrder))
        {
            const Hazard &h = m_hazards[id];
            // Off: 0, or what its definition says is off (FixtureRest::hazardOffValue()).
            for (quint32 i = 0; i < h.channels; ++i)
            {
                safe << OutputLayer::Level { id, i, uchar(int(i) < h.off.size() ? h.off.at(int(i)) : char(0)) };
                passHeld.insert(h.base + i);
            }
            if (h.parked)
                continue;           // Park wins: at 0
            if (dryLocked(id))
                continue;           // dry: nothing over the safe layer, a hand's or a cue's
            if (const auto by = m_hand.constFind(id); by != m_hand.constEnd())
                for (quint32 i = 0; i < h.channels && int(i) < by.value().size(); ++i)
                    hand[gateKind(h)][h.holds] << OutputLayer::Level { id, i, uchar(by.value().at(int(i))) };
            if (m_deskOff.contains(id))
                continue;           // the Simple Desk's: off, or by hand
            const QHash<quint32, QByteArray> &grant = h.burst ? m_burstGrant : m_runningGrant;
            auto g = grant.constFind(id);
            if (g == grant.constEnd())
                continue;
            /* A cue that sets it out is all zeros. Where zeros are not off,
               that is the safe layer's own values, not the cue's. */
            auto zeros = [](const QByteArray &v) {
                return std::all_of(v.cbegin(), v.cend(), [](char c) { return c == 0; });
            };
            if (!zeros(h.off) && zeros(g.value()))
                continue;
            /* A Burst snaps; a Running one follows its cue's fade (second
               review N7): from where it was, over the step's own time. */
            const QByteArray from = h.burst ? QByteArray() : m_runningFrom.value(id);
            const uint ms = h.burst ? 0 : m_runningFadeMs.value(id);
            for (quint32 i = 0; i < h.channels && int(i) < g.value().size(); ++i)
            {
                OutputLayer::Level l { id, i, uchar(g.value().at(int(i))) };
                if (!h.burst && int(i) < from.size())
                {
                    l.from = uchar(from.at(int(i)));
                    l.fadeMs = ms;
                }
                (h.burst ? burst : h.mustHold ? held : running)[h.holds] << l;
            }
        }
    }
    /* The input passthrough never reaches a hazard held safe (053p
       review): it merges over every fader. Held before the layers move
       (second review, 11): never a frame where it could leak. */
    if (passHeld != m_passHeld || m_passForce)
    {
        if (m_passForce)
            m_lastSafe.clear();     // a universe added: laid again there too
        m_passForce = false;
        const QList<Universe *> ua = m_doc->inputOutputMap()->universesSnapshot();
        auto mark = [&ua](quint32 abs, bool held) {
            const int u = int(abs >> 9);
            if (u < ua.size() && ua.at(u) != nullptr)
                ua.at(u)->setPassthroughHeld(int(abs & 0x1ff), held);
        };
        for (quint32 abs : std::as_const(passHeld))
            mark(abs, true);
        for (quint32 abs : std::as_const(m_passHeld))
            if (!passHeld.contains(abs))
                mark(abs, false);
        m_passHeld = passHeld;
    }
    bool newSafeFader = false;
    if (safe.isEmpty())
        m_hazardLayer->clear();
    else if (safe != m_lastSafe)
        newSafeFader = m_hazardLayer->set(safe, [](const OutputLayer::Level &) { return true; });
    m_lastSafe = safe;
    /* The fire layers sit over the safe one: a fader asked for later sits
       above (Universe::requestTopFader()). Laid in place -- a live hazard
       never drops for a frame (N8) -- and anew only when the safe layer
       had to take a new fader (a universe added). */
    if (newSafeFader)
        for (const std::unique_ptr<GateSet> &g : m_gateSets)
        {
            g->layer->clear();
            g->last.clear();
        }
    // A set first needed now gets its layer (and its gate) now.
    for (auto it = burst.constBegin(); it != burst.constEnd(); ++it)
        gateSet(BurstGates, it.key());
    for (auto it = running.constBegin(); it != running.constEnd(); ++it)
        gateSet(RunningGates, it.key());
    for (auto it = held.constBegin(); it != held.constEnd(); ++it)
        gateSet(ArmAndHoldGates, it.key());
    for (auto it = hand.constBegin(); it != hand.constEnd(); ++it)
        for (auto one = it.value().constBegin(); one != it.value().constEnd(); ++one)
            gateSet(it.key(), one.key(), true);
    for (const std::unique_ptr<GateSet> &g : m_gateSets)
    {
        const QList<OutputLayer::Level> want =
            (g->hand ? hand.value(g->kind) : g->kind == BurstGates ? burst : g->kind == RunningGates ? running : held)
                .value(g->mask);
        if (want == g->last)
            continue;
        if (want.isEmpty())
            g->layer->clear();
        else
            g->layer->set(want, [](const OutputLayer::Level &) { return true; });
        g->last = want;
    }
}

OutputRuleKeeper::GateSet *OutputRuleKeeper::gateSet(GateKind kind, quint32 mask, bool hand)
{
    for (const std::unique_ptr<GateSet> &g : m_gateSets)
        if (g->kind == kind && g->mask == mask && g->hand == hand)
            return g.get();
    std::unique_ptr<GateSet> g(new GateSet);
    g->kind = kind;
    g->mask = mask;
    g->hand = hand;
    /* The first hold's (arm's) gate, and every other one's beside it: the
       layer writes only while each of them is open. A set always has at
       least one hold (hazardOf() never lays an empty one): never a gate
       open by default. */
    int n = 0;
    for (int i = 0; i < kHolds; ++i)
    {
        if (!(mask & (1u << i)))
            continue;
        /* The hand's own gates are all beside the common one: every hold and
           every arm the kind needs. */
        const FaderGate &hold = hand ? m_holds[i].handGate : kind == BurstGates ? m_holds[i].gate : m_holds[i].keepGate;
        const FaderGate &arm = hand ? m_holds[i].handArmGate : m_holds[i].armGate;
        const FaderGate *of[2] = { kind == BurstGates ? &hold : &arm, kind == ArmAndHoldGates ? &hold : nullptr };
        for (const FaderGate *one : of)
        {
            if (one == nullptr)
                continue;
            if (hand)
                g->others[n] = one;
            else if (n == 0)
                g->gate = *one;
            else
                g->others[n - 1] = one;
            ++n;
        }
    }
    if (n == 0)
        g->gate = *closedFaderGate();
    else if (hand)
        g->gate = m_handCommon[kind == BurstGates ? 1 : 0];
    const int beside = hand ? n : qMax(0, n - 1);
    g->gate.also = beside > 0 ? g->others : nullptr;
    g->gate.alsoCount = beside;
    QStringList who;
    for (int i = 0; i < kHolds; ++i)
        if (mask & (1u << i))
            who << QString::number(i);
    g->layer.reset(new OutputLayer(m_doc, Universe::Safety, FadeChannel::Override | FadeChannel::PastGM,
                                   (hand ? QStringLiteral("Hazard by hand on the Simple Desk: %1, holds %2")
                                         : QStringLiteral("Hazard fired by its cue: %1, holds %2"))
                                       .arg(kind == BurstGates     ? QStringLiteral("Burst")
                                            : kind == RunningGates ? QStringLiteral("Running")
                                                                   : QStringLiteral("Running, held"),
                                            who.join(QLatin1Char('+')))));
    g->layer->setOnTop(true);
    g->layer->setGate(m_shutDown ? closedFaderGate() : &g->gate);
    m_gateSets.push_back(std::move(g));
    return m_gateSets.back().get();
}

bool OutputRuleKeeper::gatesOpen(GateKind kind, quint32 mask) const
{
    if (mask == 0)
        return false;
    for (int i = 0; i < kHolds; ++i)
    {
        if (!(mask & (1u << i)))
            continue;
        if (!(kind == BurstGates ? m_holds[i].gate : m_holds[i].armGate).open()
            || (kind == ArmAndHoldGates && !m_holds[i].keepGate.open()))
            return false;
    }
    return true;
}

QList<quint32> OutputRuleKeeper::hazards() const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_hazardOrder;
}

bool OutputRuleKeeper::isBurstHazard(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    auto it = m_hazards.constFind(fixtureId);
    return it != m_hazards.constEnd() && it.value().burst;
}

bool OutputRuleKeeper::mustHold(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    auto it = m_hazards.constFind(fixtureId);
    return it != m_hazards.constEnd() && it.value().mustHold;
}

bool OutputRuleKeeper::setMustHold(quint32 fixtureId, bool on)
{
    SpotterPlan p = m_plan;
    if (on)
        p.mustHold.insert(fixtureId);
    else
        p.mustHold.remove(fixtureId);
    return setSpotterPlan(p);
}

bool OutputRuleKeeper::heldFor(quint32 fixtureId) const
{
    quint32 holds = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        holds = holdsOf(fixtureId);
    }
    for (int i = 0; i < kHolds; ++i)
        if ((holds & (1u << i)) && !m_holds[i].held.load(std::memory_order_acquire))
            return false;
    return holds != 0;
}

bool OutputRuleKeeper::isSpotterHolding(quint32 id) const
{
    const int hold = holdOfSpotter(id);
    return id != kNoSpotter && hold != kNeverHold && m_holds[hold].held.load(std::memory_order_acquire);
}

bool OutputRuleKeeper::isParkedHazard(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_hazards.value(fixtureId).parked;
}

bool OutputRuleKeeper::hasNoSpotter(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return holdsOf(fixtureId) == (1u << kNeverHold);
}

QByteArray OutputRuleKeeper::grantedOutputLocked(quint32 fixtureId) const
{
    auto it = m_hazards.constFind(fixtureId);
    if (it == m_hazards.constEnd() || it.value().parked)
        return QByteArray();
    const bool burst = it.value().burst;
    const auto hand = m_hand.constFind(fixtureId);
    if (hand == m_hand.constEnd() && m_deskOff.contains(fixtureId))
        return QByteArray();
    if (hand != m_hand.constEnd() ? !handGatesOpen(gateKind(it.value()), it.value().holds)
                              : !gatesOpen(gateKind(it.value()), it.value().holds))
        return QByteArray();
    const QByteArray v = hand != m_hand.constEnd() ? hand.value()
                                                   : (burst ? m_burstGrant : m_runningGrant).value(fixtureId);
    if (v == it.value().off)
        return QByteArray();        // what its definition says is off
    for (char c : v)
        if (c != 0)
            return v;
    return QByteArray();
}

QByteArray OutputRuleKeeper::hazardOutput(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return dryLocked(fixtureId) ? QByteArray() : grantedOutputLocked(fixtureId);
}

QByteArray OutputRuleKeeper::hazardDryOutput(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return dryLocked(fixtureId) ? grantedOutputLocked(fixtureId) : QByteArray();
}

bool OutputRuleKeeper::hazardLive(quint32 fixtureId) const
{
    return !hazardOutput(fixtureId).isEmpty();
}

QList<quint32> OutputRuleKeeper::hazardsLive() const
{
    QList<quint32> out;
    for (quint32 id : hazards())
        if (hazardLive(id))
            out << id;
    return out;
}

bool OutputRuleKeeper::cueSetsHazard(quint32 chaserId, int step, quint32 fixtureId) const
{
    const QByteArray v = hazardStepLevels(chaserId, step).value(fixtureId);
    {
        QMutexLocker locker(&m_hazardMutex);
        if (v == m_hazards.value(fixtureId).off)
            return false;       // what its definition says is off
    }
    return std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; });
}

/*****************************************************************************
 * Dry or Live
 *****************************************************************************/

OutputRuleKeeper::Firing OutputRuleKeeper::defaultStartsAsLocked(quint32 fixtureId, ShowMode mode) const
{
    switch (mode)
    {
        case ShowMode::Design:
            break;
        case ShowMode::Rehearsal:
        {
            // A Burst costs something each time. One not known yet: as a Burst.
            const auto it = m_hazards.constFind(fixtureId);
            return it != m_hazards.constEnd() && !it.value().burst ? Firing::Live : Firing::Dry;
        }
        case ShowMode::Operate:
            return Firing::Live;
    }
    return Firing::Dry;
}

OutputRuleKeeper::Firing OutputRuleKeeper::startsAsLocked(quint32 fixtureId, ShowMode mode) const
{
    const auto it = m_startsAs.constFind(fixtureId);
    if (it != m_startsAs.constEnd())
    {
        if (mode == ShowMode::Rehearsal && it.value().rehearsalSet)
            return it.value().rehearsal;
        if (mode == ShowMode::Operate && it.value().operateSet)
            return it.value().operate;
    }
    return defaultStartsAsLocked(fixtureId, mode);
}

bool OutputRuleKeeper::dryLocked(quint32 fixtureId) const
{
    const ShowMode mode = showMode();
    if (mode == ShowMode::Design)
        return true;
    const auto now = m_firingNow.constFind(fixtureId);
    return (now != m_firingNow.constEnd() ? now.value() : startsAsLocked(fixtureId, mode)) == Firing::Dry;
}

QSet<quint32> OutputRuleKeeper::dryOnesLocked() const
{
    QSet<quint32> out;
    for (quint32 id : m_hazardOrder)
        if (dryLocked(id))
            out.insert(id);
    return out;
}

void OutputRuleKeeper::settleFiringLocked(const QSet<quint32> &wasDry)
{
    bool hands = false;
    for (quint32 id : std::as_const(m_hazardOrder))
        if (dryLocked(id))
            hands = m_hand.remove(id) > 0 || hands;
    if (hands)
        retakeDeskLocked();
    for (quint32 id : wasDry)
    {
        if (dryLocked(id))
            continue;
        /* Live from now: what its cue and its spotters did for the dry run
           fires nothing. No step reached by now lets it out, and a hold
           still down is called afresh (let go, and press again). */
        m_deskOffSerial.insert(id, m_reachSerial);
        for (auto r = m_reach.begin(); r != m_reach.end(); ++r)
        {
            r.value().granted.remove(id);
            r.value().spanCarry.remove(id);
            r.value().press.remove(id);
        }
        m_press.remove(id);
        m_burstGrant.remove(id);
        m_runningGrant.remove(id);
        m_runningFrom.remove(id);
        if (const auto h = m_holdStates.find(id); h != m_holdStates.end())
        {
            h.value().called = false;
            h.value().refused = 0;
            h.value().calledFor = ShowTree::invalidId();
            h.value().spanCue = ShowTree::invalidId();
        }
    }
}

void OutputRuleKeeper::changeFiring(const std::function<void()> &change, const QString &why)
{
    bool wet = false, any = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        const QSet<quint32> wasDry = dryOnesLocked();
        const ShowMode mode = showMode();
        change();
        settleFiringLocked(wasDry);
        const QSet<quint32> nowDry = dryOnesLocked();
        any = wasDry != nowDry;
        wet = !(wasDry - nowDry).isEmpty();
        // A new mode starts over: nothing in it was switched yet.
        const QSet<quint32> made = wasDry - nowDry;
        m_madeLive = mode == showMode() ? (m_madeLive | made) - nowDry : QSet<quint32>();
    }
    if (any)
    {
        // Off this frame, or worked out again without what the dry run left.
        updateHandClock();
        if (wet)
            grantHazards(Function::invalidId());
        else
            applyHazards();
        logHazardOutputs(why);
        scheduleHazardCall();
    }
    scheduleHazardPicture();
    emitHazardsChanged();
}

void OutputRuleKeeper::followShowMode()
{
    const ShowMode mode = m_doc->mode() == Doc::Design ? ShowMode::Design
                          : m_doc->isRehearsalMode() ? ShowMode::Rehearsal : ShowMode::Operate;
    if (mode == showMode())
        return;
    /* Another list to clear a hazard: what was armed, held or reached was for
       the list before. All of it goes first, so the cue that is up never
       comes on because fewer have to clear it now. */
    bool others = false;
    for (auto it = m_plan.rehearsalLists.constBegin(); it != m_plan.rehearsalLists.constEnd(); ++it)
        others = others || m_plan.listIn(it.key(), mode) != m_plan.listIn(it.key(), showMode());
    if (others)
        letGoOfPhones(tr("who must clear a hazard changes with the mode"));
    changeFiring([this, mode]() {
        m_showMode.store(int(mode), std::memory_order_release);
        m_firingNow.clear();
    }, mode == ShowMode::Design ? tr("into Design") : mode == ShowMode::Rehearsal ? tr("into Rehearsal")
                                                                                  : tr("into Operate"));
    if (others)
        layHazards();
}

OutputRuleKeeper::Firing OutputRuleKeeper::defaultStartsAs(quint32 fixtureId, ShowMode mode) const
{
    QMutexLocker locker(&m_hazardMutex);
    return defaultStartsAsLocked(fixtureId, mode);
}

OutputRuleKeeper::Firing OutputRuleKeeper::startsAs(quint32 fixtureId, ShowMode mode) const
{
    QMutexLocker locker(&m_hazardMutex);
    return startsAsLocked(fixtureId, mode);
}

void OutputRuleKeeper::setStartsAs(quint32 fixtureId, ShowMode mode, Firing firing)
{
    if (mode == ShowMode::Design || startsAs(fixtureId, mode) == firing)
        return;
    changeFiring([this, fixtureId, mode, firing]() {
        StartsAs &s = m_startsAs[fixtureId];
        (mode == ShowMode::Rehearsal ? s.rehearsalSet : s.operateSet) = true;
        (mode == ShowMode::Rehearsal ? s.rehearsal : s.operate) = firing;
    }, tr("Dry or Live set"));
    const Fixture *fx = m_doc->fixture(fixtureId);
    logHazard(tr("%1 starts %2 in %3 from now on")
                  .arg(fx != nullptr ? fx->name() : tr("A hazard"), firing == Firing::Dry ? tr("Dry") : tr("Live"),
                       mode == ShowMode::Rehearsal ? tr("Rehearsal") : tr("Operate")));
    m_doc->setModified();
}

bool OutputRuleKeeper::hazardDryNow(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_hazards.contains(fixtureId) && dryLocked(fixtureId);
}

bool OutputRuleKeeper::firingChangedNow(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    const auto it = m_firingNow.constFind(fixtureId);
    return it != m_firingNow.constEnd() && it.value() != startsAsLocked(fixtureId, showMode());
}

bool OutputRuleKeeper::setFiringNow(quint32 fixtureId, Firing firing)
{
    QString name;
    {
        QMutexLocker locker(&m_hazardMutex);
        if (showMode() == ShowMode::Design || !m_hazards.contains(fixtureId))
            return false;
        if (dryLocked(fixtureId) == (firing == Firing::Dry))
            return true;
        name = m_hazards.value(fixtureId).name;
    }
    logHazard(firing == Firing::Dry ? tr("%1 switched to a dry run: nothing comes out").arg(name)
                                    : tr("%1 switched to fire for real, from the next cue that sets it").arg(name));
    changeFiring([this, fixtureId, firing]() { m_firingNow.insert(fixtureId, firing); },
                 firing == Firing::Dry ? tr("switched to a dry run") : tr("switched to fire for real"));
    return true;
}

void OutputRuleKeeper::clearFiringNow(quint32 fixtureId)
{
    if (showMode() != ShowMode::Design && firingChangedNow(fixtureId))
        setFiringNow(fixtureId, startsAs(fixtureId, showMode()));
    QMutexLocker locker(&m_hazardMutex);
    m_firingNow.remove(fixtureId);      // it is what it starts as: nothing changes
}

bool OutputRuleKeeper::madeLiveNow(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_madeLive.contains(fixtureId);
}

OutputRuleKeeper::FiringAlert OutputRuleKeeper::firingAlert(quint32 fixtureId) const
{
    if (nothingFires())
        return FiringAlert::None;
    QMutexLocker locker(&m_hazardMutex);
    const auto it = m_hazards.constFind(fixtureId);
    // One that can't fire in any case has its own word (parked, NO SPOTTER).
    if (it == m_hazards.constEnd() || it.value().parked || it.value().holds == (1u << kNeverHold))
        return FiringAlert::None;
    const ShowMode mode = showMode();
    if (mode == ShowMode::Operate && dryLocked(fixtureId))
        return FiringAlert::DryInShow;
    if (mode == ShowMode::Rehearsal && !dryLocked(fixtureId)
        && (startsAsLocked(fixtureId, mode) == Firing::Dry || defaultStartsAsLocked(fixtureId, mode) == Firing::Dry))
        return FiringAlert::FiresForReal;
    return FiringAlert::None;
}

QList<quint32> OutputRuleKeeper::hazardsWithAlert(FiringAlert alert) const
{
    QList<quint32> out;
    for (quint32 id : hazards())
        if (firingAlert(id) == alert)
            out << id;
    return out;
}

QString OutputRuleKeeper::firingAlertText() const
{
    QStringList parts;
    for (FiringAlert alert : { FiringAlert::FiresForReal, FiringAlert::DryInShow })
    {
        QStringList names;
        for (quint32 id : hazardsWithAlert(alert))
            if (const Fixture *fx = m_doc->fixture(id))
                names << fx->name();
        if (!names.isEmpty())
            parts << (alert == FiringAlert::FiresForReal ? tr("FIRES FOR REAL: %1") : tr("DRY RUN: %1"))
                         .arg(names.join(QStringLiteral(", ")));
    }
    return parts.join(QStringLiteral(" · "));
}

OutputRuleKeeper::HazardPicture OutputRuleKeeper::hazardPicture(quint32 fixtureId, QByteArray *levels) const
{
    if (showMode() != ShowMode::Design && m_dryOut.contains(fixtureId))
        if (const QByteArray dry = hazardDryOutput(fixtureId); !dry.isEmpty())
        {
            if (levels != nullptr)
                *levels = dry;
            return PictureDry;
        }
    const auto it = m_picture.constFind(fixtureId);
    if (it == m_picture.constEnd())
        return PictureOutput;
    const bool design = m_doc->mode() == Doc::Design;
    /* Rehearsal: out for real is drawn as that, and one its spotter cut
       did fire. */
    if (!design && (!m_doc->isRehearsalMode() || hazardLive(fixtureId) || hazardCutBySpotter(fixtureId)))
        return PictureOutput;
    if (levels != nullptr)
        *levels = it.value();
    return design ? PicturePreview : PictureSkipped;
}

QByteArray OutputRuleKeeper::drawnValues(Fixture *fx) const
{
    if (fx == nullptr)
        return QByteArray();
    QByteArray levels;
    if ((!m_picture.isEmpty() || !m_dryOut.isEmpty()) && hazardPicture(fx->id(), &levels) != PictureOutput
        && hazardPicture(fx->id()) != PictureSkipped && levels.size() == int(fx->channels()))
        return levels;
    return fx->channelValues();
}

void OutputRuleKeeper::disarmForShow()
{
    if (m_doc->mode() != Doc::Operate || m_doc->isRehearsalMode())
        return;
    /* What was armed in Design or Rehearsal was for that: the show starts
       with nothing out and every spotter arming again. */
    disarmHazards(tr("going into Operate"));
    scheduleHazardCall();
}

void OutputRuleKeeper::scheduleHazardPicture()
{
    if (m_picturePending.exchange(true, std::memory_order_acq_rel))
        return;
    QMetaObject::invokeMethod(this, [this]() { updateHazardPicture(); }, Qt::QueuedConnection);
}

void OutputRuleKeeper::updateHazardPicture()
{
    m_picturePending.store(false, std::memory_order_release);
    if (m_shutDown)
        return;
    QHash<quint32, QByteArray> now;
    QHash<quint32, Hazard> hazards;
    ShowTreeController *st = m_doc->showTree();
    const bool design = m_doc->mode() == Doc::Design;
    if (!m_clearing && st != nullptr && (design || m_doc->isRehearsalMode()))
    {
        QMutexLocker locker(&m_hazardMutex);
        hazards = m_hazards;
    }
    if (!hazards.isEmpty())
    {
        const QList<quint32> ids = hazards.keys();
        const QSet<quint32> wanted(ids.constBegin(), ids.constEnd());
        QHash<quint32, QByteArray> levels;
        const ShowTreeController::PreviewState ps = st->previewState();
        if (design && st->previewedCue() != ShowTree::invalidId()
            && (ps == ShowTreeController::PreviewState::Playing || ps == ShowTreeController::PreviewState::Dark))
            levels = st->cueLevels(st->previewedCue(), wanted);
        else
        {
            // What a run plays: each list's current step, as a run fires it.
            bool runs = false;
            for (const ShowTree::Production &p : st->productions())
                for (const ShowTree::CueList &l : p.lists)
                {
                    const Chaser *c = l.looks ? nullptr : qobject_cast<const Chaser *>(m_doc->function(l.chaser));
                    if (c == nullptr || !c->isRunning() || c->startedOnlyByPreview() || c->currentStepIndex() < 0)
                        continue;
                    runs = true;
                    const quint32 cue = cueOfStep(c->id(), c->currentStepIndex());
                    if (cue == ShowTree::invalidId())
                        continue;
                    const QHash<quint32, QByteArray> own = st->cueLevels(cue, wanted);
                    for (auto it = own.constBegin(); it != own.constEnd(); ++it)
                    {
                        QByteArray &b = levels[it.key()];
                        if (b.size() != it.value().size())
                            b = QByteArray(it.value().size(), 0);
                        for (int i = 0; i < b.size(); ++i)
                            b[i] = char(qMax(uchar(b.at(i)), uchar(it.value().at(i))));
                    }
                }
            // Design, no cue: a look playing (one open in Build).
            if (design && !runs)
            {
                QList<quint32> scenes;
                for (const Function *f : m_doc->functions())
                    if (f != nullptr && f->type() == Function::SceneType && f->isRunning())
                        scenes << f->id();
                levels = st->sceneLevels(scenes, wanted);
            }
        }
        for (auto it = levels.constBegin(); it != levels.constEnd(); ++it)
        {
            const Hazard h = hazards.value(it.key());
            if (h.parked || it.value() == h.off
                || std::all_of(it.value().cbegin(), it.value().cend(), [](char c) { return c == 0; }))
                continue;
            now.insert(it.key(), it.value());
        }
    }
    if (now == m_picture)
        return;
    m_picture = now;
    emit hazardPictureChanged();
}

void OutputRuleKeeper::logHazardOutputs(const QString &why, bool reached)
{
    QList<quint32> order;
    QHash<quint32, QString> names;
    {
        QMutexLocker locker(&m_hazardMutex);
        order = m_hazardOrder;
        for (quint32 id : std::as_const(order))
            names.insert(id, m_hazards.value(id).name);
    }
    QHash<quint32, QByteArray> now, dryNow;
    for (quint32 id : std::as_const(order))
    {
        const QByteArray out = hazardOutput(id);
        if (!out.isEmpty())
            now.insert(id, out);
        // Design says SAFE of all of them: no run is dry there, it is off.
        else if (const QByteArray dry = hazardDryOutput(id); !dry.isEmpty() && showMode() != ShowMode::Design)
            dryNow.insert(id, dry);
    }
    auto level = [](const QByteArray &v) {
        int top = 0;
        for (char c : v)
            top = qMax(top, int(uchar(c)));
        return top;
    };
    QList<quint32> on;
    for (quint32 id : std::as_const(order))
        if (now.contains(id) && (reached || !m_lastOut.contains(id)))
            on << id;
    m_sentToday->on(on);
    for (quint32 id : std::as_const(order))
    {
        const int was = level(m_lastOut.value(id)), is = level(now.value(id));
        if (was == is)
            continue;
        if (is == 0)
            logHazard(tr("%1 back to safe (%2)").arg(names.value(id), why));
        else if (was == 0)
            logHazard(isBurstHazard(id) ? tr("%1 fired at %2 (%3)").arg(names.value(id)).arg(is).arg(why)
                                        : tr("%1 on at %2 (%3)").arg(names.value(id)).arg(is).arg(why));
        else
            logHazard(tr("%1 %2 → %3 (%4)").arg(names.value(id)).arg(was).arg(is).arg(why));
    }
    m_lastOut = now;
    // A dry run's, said as what would have been.
    for (quint32 id : std::as_const(order))
    {
        const int was = level(m_dryOut.value(id)), is = level(dryNow.value(id));
        if (was == 0 && is != 0)
            logHazard(tr("%1 DRY RUN: would have fired at %2, nothing came out (%3)").arg(names.value(id)).arg(is).arg(why));
        else if (was != 0 && is == 0)
            logHazard(tr("%1 dry run over (%2)").arg(names.value(id), why));
    }
    if (dryNow != m_dryOut)
    {
        m_dryOut = dryNow;
        emit hazardPictureChanged();
    }
}

void OutputRuleKeeper::setHazardHold(bool down)
{
    applyHazardHold(0, down);
    updateBurstClocks();
}

void OutputRuleKeeper::takeBackHold(int hold)
{
    m_holds[hold].letGoSeen = m_holds[hold].letGoGen.load(std::memory_order_acquire);
    QStringList cut;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_runningGrant.begin(); it != m_runningGrant.end();)
        {
            const Hazard h = m_hazards.value(it.key());
            if (h.mustHold && (h.holds & (1u << hold)))
            {
                cut << h.name;
                m_runningFrom.remove(it.key());
                it = m_runningGrant.erase(it);
            }
            else
                ++it;
        }
    }
    /* No later grant of a step already reached lets it on again: its let-go
       count is not the step's any more (grantHazards()). */
    if (cut.isEmpty())
        return;
    applyHazards();
    const QString line = tr("%1 off: %2 let go — stays off until the next GO that fires it")
                             .arg(cut.join(QStringLiteral(", ")), holdName(hold));
    logHazard(line);
    logBoard(line);
}

bool OutputRuleKeeper::hazardHeld() const
{
    for (const HoldLine &h : m_holds)
        if (h.held.load(std::memory_order_relaxed))
            return true;
    return false;
}

/*****************************************************************************
 * Spotters (board Q403 A)
 *****************************************************************************/

QString OutputRuleKeeper::boardOperatorName()
{
    return tr("Board operator");
}

quint32 OutputRuleKeeper::SpotterPlan::add(const QString &name)
{
    const QString n = name.simplified();
    if (!spotterNameProblem(*this, n).isEmpty())
        return kNoSpotter;
    const quint32 id = nextId++;
    people << Spotter { id, n, newSpotterToken() };
    return id;
}

bool OutputRuleKeeper::SpotterPlan::reissueToken(quint32 id)
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    people[i].token = newSpotterToken();
    return true;
}

QString OutputRuleKeeper::newSpotterToken()
{
    QByteArray bytes(16, 0);
    QRandomGenerator *rng = QRandomGenerator::system();
    for (int i = 0; i < 16; i += 4)
    {
        const quint32 r = rng->generate();
        for (int b = 0; b < 4; ++b)
            bytes[i + b] = char((r >> (8 * b)) & 0xFF);
    }
    return QString::fromLatin1(bytes.toHex());
}

QString OutputRuleKeeper::spotterToken(quint32 id) const
{
    const int i = m_plan.indexOf(id);
    return i < 0 ? QString() : m_plan.people.at(i).token;
}

bool OutputRuleKeeper::validToken(const QString &token)
{
    if (token.size() != 32)
        return false;
    for (const QChar c : token)
        if (!((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('a') && c <= QLatin1Char('f'))))
            return false;
    return true;
}

bool OutputRuleKeeper::spotterShowMatches(const QString &showId) const
{
    if (m_plan.showId.isEmpty())
        return false;
    const QByteArray a = m_plan.showId.toUtf8(), b = showId.toUtf8();
    int diff = a.size() ^ b.size();
    for (int i = 0; i < a.size(); ++i)
        diff |= a.at(i) ^ (i < b.size() ? b.at(i) : char(0));
    return diff == 0;
}

bool OutputRuleKeeper::renewSpotterIdentity(QString *why)
{
    SpotterPlan p = m_plan;
    for (Spotter &s : p.people)
        s.token = newSpotterToken();
    p.showId = newSpotterToken().left(16);
    return setSpotterPlan(p, why);
}

void OutputRuleKeeper::beginCopySave()
{
    m_copyShowId = newSpotterToken().left(16);
    m_copyTokens.clear();
    for (const Spotter &s : std::as_const(m_plan.people))
        m_copyTokens.insert(s.id, newSpotterToken());
}

void OutputRuleKeeper::endCopySave()
{
    m_copyShowId.clear();
    m_copyTokens.clear();
}

void OutputRuleKeeper::noteIdentityMadeAtLoad()
{
    if (!m_identityMadeAtLoad)
        return;
    m_doc->setModified();
    m_rotationUnsaved = true;
}

void OutputRuleKeeper::letGoOfPhones(const QString &why)
{
    disarmHazards(why);
    /* Every phone's lease closed too (safety review B1): an output
       thread that read "held" just before finds the gate shut; a phone
       still down presses again from up. */
    for (int i = 1; i < kHolds; ++i)
    {
        m_holds[i].lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        m_holds[i].armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    }
}

bool OutputRuleKeeper::adoptCopyIdentity(QString *why)
{
    if (m_copyShowId.isEmpty())
    {
        if (why != nullptr)
            *why = tr("No copy of the show was written.");
        return false;
    }
    /* Exactly what the copy was written with (saveXML()): a spotter with no
       copy token was written with their own, and keeps it. */
    SpotterPlan p = m_plan;
    for (Spotter &s : p.people)
        s.token = m_copyTokens.value(s.id, s.token);
    p.showId = m_copyShowId;
    return setSpotterPlan(p, why);
}

bool OutputRuleKeeper::spotterTokenMatches(quint32 id, const QString &token) const
{
    const QString want = spotterToken(id);
    if (want.size() < kMinTokenLength || id == kBoardOperator)
        return false;
    const QByteArray a = want.toUtf8(), b = token.toUtf8();
    // Every byte looked at, whatever the first difference: the time says nothing.
    int diff = a.size() ^ b.size();
    for (int i = 0; i < a.size(); ++i)
        diff |= a.at(i) ^ (i < b.size() ? b.at(i) : char(0));
    return diff == 0;
}

QString OutputRuleKeeper::spotterNameProblem(const SpotterPlan &plan, const QString &name, quint32 except)
{
    const QString n = name.simplified();
    if (n.isEmpty())
        return tr("Every spotter needs a name.");
    if (n.compare(boardOperatorName(), Qt::CaseInsensitive) == 0
        || n.compare(QStringLiteral("Board operator"), Qt::CaseInsensitive) == 0)
        return tr("“%1” is the built-in spotter at this computer: give the person another name.").arg(n);
    /* The words an older build is given, and the "+" they are joined with,
       are never a person's (read back on load, S1). */
    if (n.contains(QStringLiteral(" + ")) || n.startsWith(allOfWords().trimmed(), Qt::CaseInsensitive)
        || n.compare(noSpotterWords(), Qt::CaseInsensitive) == 0)
        return tr("“%1”: a spotter's name may not hold “ + ” or start with “All of:”.").arg(n);
    for (const Spotter &p : plan.people)
        if (p.id != except && p.name.compare(n, Qt::CaseInsensitive) == 0)
            return tr("Two spotters are called “%1”: give each their own name.").arg(n);
    return QString();
}

QString OutputRuleKeeper::uniqueName(const SpotterPlan &plan, const QString &name)
{
    QString base = name.simplified();
    base.replace(QStringLiteral(" + "), QStringLiteral(" and "));
    if (base.isEmpty())
        base = tr("Spotter");
    QString n = base;
    for (int i = 2; !spotterNameProblem(plan, n).isEmpty() && i < 1000; ++i)
        n = QStringLiteral("%1 (%2)").arg(base).arg(i);
    return n;
}

void OutputRuleKeeper::fixNames(SpotterPlan &plan)
{
    /* Loaded names made each one's own (safety re-review S5): a second
       "SL Pyro" beside "SL pyro", or a person called "Board operator",
       gets "(2)" -- same id, same hazards -- so a phone picking a name is
       always that person. */
    SpotterPlan kept = plan;
    kept.people.clear();
    for (Spotter p : std::as_const(plan.people))
    {
        if (!spotterNameProblem(kept, p.name).isEmpty())
            p.name = uniqueName(kept, p.name);
        kept.people << p;
    }
    plan.people = kept.people;
}

int OutputRuleKeeper::SpotterPlan::indexOf(quint32 id) const
{
    for (int i = 0; i < people.size(); ++i)
        if (people.at(i).id == id)
            return i;
    return -1;
}

QString OutputRuleKeeper::SpotterPlan::nameOf(quint32 id) const
{
    if (id == kBoardOperator)
        return boardOperatorName();
    const int i = indexOf(id);
    return i < 0 ? QString() : people.at(i).name;
}

QList<quint32> OutputRuleKeeper::SpotterPlan::listOf(quint32 fixtureId) const
{
    auto it = lists.constFind(fixtureId);
    return it == lists.constEnd() ? QList<quint32>({ kBoardOperator }) : it.value();
}

QList<quint32> OutputRuleKeeper::SpotterPlan::listIn(quint32 fixtureId, ShowMode mode) const
{
    const auto own = rehearsalLists.constFind(fixtureId);
    return mode == ShowMode::Rehearsal && own != rehearsalLists.constEnd() ? own.value() : listOf(fixtureId);
}

QString OutputRuleKeeper::holdName(int hold) const
{
    if (hold == 0)
        return tr("Hazard hold");
    const quint32 id = spotterOfHold(hold);
    if (hold == kNeverHold || id == kNoSpotter)
        return tr("no spotter who can hold it");
    return tr("the %1 phone").arg(m_plan.nameOf(id));
}

QString OutputRuleKeeper::holdsName(quint32 mask) const
{
    QStringList names;
    for (int i = 0; i < kHolds; ++i)
        if (mask & (1u << i))
            names << holdName(i);
    if (names.size() <= 1)
        return names.value(0, holdName(kNeverHold));
    const QString last = names.takeLast();
    return tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
}

QString OutputRuleKeeper::holdNameFor(quint32 fixtureId) const
{
    quint32 holds = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        holds = holdsOf(fixtureId);
    }
    return holdsName(holds);
}

int OutputRuleKeeper::holdOfSpotter(quint32 id) const
{
    if (id == kBoardOperator)
        return 0;
    /* A spotter with no hold of its own (past kMaxSpotters, or an id the
       show lost) answers to none: it never fires -- never this desk's
       Hazard hold (safety review S3). */
    return m_holdOfSpotter.value(id, kNeverHold);
}

quint32 OutputRuleKeeper::spotterOfHold(int hold) const
{
    if (hold == 0)
        return kBoardOperator;
    for (auto it = m_holdOfSpotter.constBegin(); it != m_holdOfSpotter.constEnd(); ++it)
        if (it.value() == hold)
            return it.key();
    return kNoSpotter;
}

bool OutputRuleKeeper::allDown(quint32 mask) const
{
    return mask != 0 && downOf(mask) == mask;
}

quint32 OutputRuleKeeper::downOf(quint32 mask) const
{
    quint32 down = 0;
    for (int i = 0; i < kHolds; ++i)
        if ((mask & (1u << i)) && m_holds[i].down)
            down |= 1u << i;
    return down;
}

void OutputRuleKeeper::resetHoldLine(int hold)
{
    if (hold <= 0 || hold >= kHolds)
        return;
    HoldLine &h = m_holds[hold];
    h.held.store(false, std::memory_order_release);
    h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    h.armed.store(false, std::memory_order_release);
    h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    h.needsRelease.store(false, std::memory_order_relaxed);
    h.letGoGen.fetch_add(1, std::memory_order_acq_rel);
    h.holdPhone.store(0, std::memory_order_seq_cst);
    h.armPhone.store(0, std::memory_order_seq_cst);
    h.phoneLetGo.store(false, std::memory_order_release);
    h.phoneDisarmed.store(false, std::memory_order_release);
    h.down = false;
    h.shown = false;
}

void OutputRuleKeeper::assignHolds()
{
    /* Who keeps their hold keeps it (a spotter added or removed never
       moves another's: their phone, held or not, stays theirs); a hold
       freed or newly given starts at rest, its presses spent. The first
       kMaxSpotters in the show's order have one; a show loaded with more
       has spotters with none, whose hazards never fire. */
    QHash<quint32, int> next;
    bool used[kHolds] = {};
    for (const Spotter &p : std::as_const(m_plan.people))
    {
        auto it = m_holdOfSpotter.constFind(p.id);
        if (it != m_holdOfSpotter.constEnd() && it.value() >= 1 && it.value() <= kMaxSpotters)
        {
            next.insert(p.id, it.value());
            used[it.value()] = true;
        }
    }
    for (auto it = m_holdOfSpotter.constBegin(); it != m_holdOfSpotter.constEnd(); ++it)
        if (!next.contains(it.key()))
            resetHoldLine(it.value());
    for (const Spotter &p : std::as_const(m_plan.people))
    {
        if (next.contains(p.id))
            continue;
        int h = 1;
        while (h <= kMaxSpotters && used[h])
            ++h;
        if (h > kMaxSpotters)
            break;
        used[h] = true;
        next.insert(p.id, h);
        resetHoldLine(h);
    }
    m_holdOfSpotter = next;
}

QString OutputRuleKeeper::spotterPlanProblem(const SpotterPlan &plan, bool withPin) const
{
    /* Edited from the plan as it is now, or refused (safety re-review S4):
       a window opened before another change never undoes it. */
    if (plan.generation != m_plan.generation)
        return tr("The show's spotters changed since this was opened: open it again.");
    SpotterPlan next = plan;
    QSet<quint32> ids;
    for (int i = 0; i < next.people.size(); ++i)
    {
        Spotter &p = next.people[i];
        p.name = p.name.simplified();
        SpotterPlan others = next;
        others.people.removeAt(i);
        QString bad = spotterNameProblem(others, p.name);
        if (bad.isEmpty() && (p.id == kBoardOperator || p.id == kNoSpotter || ids.contains(p.id)))
            bad = tr("A spotter's id is not valid.");
        if (!bad.isEmpty())
            return bad;
        ids.insert(p.id);
    }
    /* Phones need a PIN (board Q410 A): a spotter list on phones with no
       PIN is refused, not just warned. */
    if (next.phones && !withPin)
        return tr("Spotters use their phones needs a PIN: set one in Settings ▸ Operate & PIN first.");
    /* Refused only when it adds spotters past the most a show has: a show
       loaded with more (re-review R2) can always be brought back down. */
    if (next.people.size() > kMaxSpotters && next.people.size() > m_plan.people.size())
        return tr("A show has at most %1 spotters besides the Board operator.").arg(kMaxSpotters);
    return QString();
}

bool OutputRuleKeeper::setSpotterPlan(const SpotterPlan &plan, QString *why)
{
    // Every refusal before anything changes (Hazards & Crew asks the same first).
    const QString bad = spotterPlanProblem(plan, m_doc->operateSettings() != nullptr
                                                     && m_doc->operateSettings()->hasPin());
    if (!bad.isEmpty())
    {
        if (why != nullptr)
            *why = bad;
        return false;
    }
    SpotterPlan next = plan;
    for (Spotter &p : next.people)
    {
        p.name = p.name.simplified();
        next.nextId = qMax(next.nextId, p.id + 1);
    }
    /* Every spotter has a token of their own (a plan built by hand may not):
       32 hex digits, none shared. */
    for (int i = 0; i < next.people.size(); ++i)
    {
        bool taken = false;
        for (int j = 0; j < i; ++j)
            taken = taken || next.people.at(j).token == next.people.at(i).token;
        if (!validToken(next.people.at(i).token) || taken)
            next.people[i].token = newSpotterToken();
    }
    if (!validToken(next.showId + next.showId))
        next.showId = m_plan.showId.isEmpty() ? newSpotterToken().left(16) : m_plan.showId;
    /* A QR replaced (or a show renewed): the spotter's hold and arm are
       closed here, not left to the web layer (safety review N1). */
    bool rotated = next.showId != m_plan.showId && !m_plan.showId.isEmpty();
    for (const Spotter &p : std::as_const(next.people))
    {
        const int old = m_plan.indexOf(p.id);
        rotated = rotated || (old >= 0 && m_plan.people.at(old).token != p.token);
    }
    // A list of the Board operator alone is every hazard's default.
    for (auto it = next.lists.begin(); it != next.lists.end();)
    {
        QList<quint32> unique;
        for (quint32 s : std::as_const(it.value()))
            if (!unique.contains(s))
                unique << s;
        it.value() = unique;
        if (unique == QList<quint32>({ kBoardOperator }))
            it = next.lists.erase(it);
        else
            ++it;
    }
    // Rehearsal's own only where it is another set of people than Operate's.
    auto sameSet = [](const QList<quint32> &a, const QList<quint32> &b) {
        return QSet<quint32>(a.cbegin(), a.cend()) == QSet<quint32>(b.cbegin(), b.cend());
    };
    for (auto it = next.rehearsalLists.begin(); it != next.rehearsalLists.end();)
        it = sameSet(it.value(), next.listOf(it.key())) ? next.rehearsalLists.erase(it) : std::next(it);
    /* Does anyone's hold change hands? A spotter added or removed, or a
       list that is not the same set of spotters as before. A rename or
       a new order alone keeps every hold. */
    QSet<quint32> before, after;
    for (const Spotter &p : std::as_const(m_plan.people))
        before.insert(p.id);
    for (const Spotter &p : std::as_const(next.people))
        after.insert(p.id);
    // Arm once made Must hold, or back, is a change of what lets it on.
    bool holdsChange = before != after || rotated || next.mustHold != m_plan.mustHold;
    if (rotated)
        m_rotationUnsaved = true;
    QSet<quint32> fixtures;
    for (auto it = m_plan.lists.constBegin(); it != m_plan.lists.constEnd(); ++it)
        fixtures.insert(it.key());
    for (auto it = next.lists.constBegin(); it != next.lists.constEnd(); ++it)
        fixtures.insert(it.key());
    const QList<quint32> rehearsed = m_plan.rehearsalLists.keys() + next.rehearsalLists.keys();
    for (quint32 f : rehearsed)
        fixtures.insert(f);
    for (quint32 f : std::as_const(fixtures))
        for (ShowMode mode : { ShowMode::Rehearsal, ShowMode::Operate })
            holdsChange = holdsChange || !sameSet(m_plan.listIn(f, mode), next.listIn(f, mode));
    if (!holdsChange && next.people == m_plan.people && next.lists == m_plan.lists
        && next.rehearsalLists == m_plan.rehearsalLists && next.mustHold == m_plan.mustHold && next.nextId == m_plan.nextId
        && next.phones == m_plan.phones && next.showId == m_plan.showId)
        return true;
    /* The holds change hands: nothing a hold let fire stays out, nothing
       stays armed, and a hold still down -- on the desk or a phone --
       counts only once let go of and pressed again. */
    if (holdsChange)
        letGoOfPhones(tr("the spotters changed"));
    /* No phone of a spotter removed or given a new QR -- nor any, when the
       show's id or its phones change -- may KILL from the network thread
       from now: not until the web layer's next poll (safety review of
       89219e3fb). That poll says again which phones may. */
    {
        const bool all = next.showId != m_plan.showId || next.phones != m_plan.phones;
        QSet<quint32> gone;
        for (const Spotter &p : std::as_const(m_plan.people))
        {
            const int now = next.indexOf(p.id);
            if (now < 0 || next.people.at(now).token != p.token)
                gone.insert(p.id);
        }
        forgetPhoneKillers(gone, all);
    }
    m_plan = next;
    m_plan.generation = ++m_planGen;
    assignHolds();
    if (m_doc->loadStatus() != Doc::Loading)
        m_doc->setModified();
    layHazards();
    emitHazardsChanged();
    return true;
}

QStringList OutputRuleKeeper::hazardsOlderBuildsCannotHonour() const
{
    QStringList out;
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    // Every fixture in the show, by the one rule.
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && olderBuildsMustNotOpen(fx, m_plan.listOf(fx->id())))
            out << fx->name();
    // Out of the show but coming back with a venue, with a list: its kind unknown here.
    QList<quint32> ids = m_plan.lists.keys();
    std::sort(ids.begin(), ids.end());
    for (quint32 id : std::as_const(ids))
        if (m_doc->fixture(id) == nullptr && venues != nullptr && venues->isReservedFixtureId(id)
            && m_plan.lists.value(id) != QList<quint32>({ kBoardOperator }))
            out << tr("a house fixture of another venue (id %1)").arg(id);
    /* H3: one a type row alone makes a hazard (or makes stricter) holds
       older builds out too, whatever its list. */
    if (venues != nullptr)
        for (const QByteArray &xml : venues->houseFixtureCopiesAway())
        {
            quint32 id = Fixture::invalidId();
            if (awayFixtureKeepsOlderBuildsOut(xml, &id))
            {
                const QString line = tr("a house fixture of another venue (id %1)").arg(id);
                if (!out.contains(line))
                    out << line;
            }
        }
    return out;
}

const Fixture *OutputRuleKeeper::awayFixture(const QByteArray &xml) const
{
    /* Loaded once per <Fixture> as stored (main thread): a missing
       definition is not looked for, nor said, on every save or Review. One
       read without its definition (nothing, or a stand-in with no type) is
       read again once the definitions have changed since IT was read. */
    const int defs = int(m_doc->fixtureDefCache()->definitions().size());
    const auto it = m_awayCache.constFind(xml);
    if (it != m_awayCache.constEnd()
        && ((it->fx != nullptr && !typeKeyOf(it->fx.get()).isEmpty()) || it->defs == defs))
        return it->fx.get();
    std::shared_ptr<Fixture> fx;
    QXmlStreamReader r(xml);
    if (r.readNextStartElement())
    {
        fx.reset(new Fixture(m_doc));
        if (!fx->loadXML(r, m_doc, m_doc->fixtureDefCache()))
            fx.reset();
    }
    // A reading replaced is kept alive until the outermost operation is over.
    if (it != m_awayCache.constEnd() && it->fx != nullptr)
        m_awayGrave << it->fx;
    m_awayCache.insert(xml, AwayEntry { fx, defs });
    return fx.get();
}

QList<const Fixture *> OutputRuleKeeper::awayFixtureCopies() const
{
    QList<const Fixture *> out;
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    if (venues == nullptr)
        return out;
    for (const QByteArray &xml : venues->houseFixtureCopiesAway())
        if (const Fixture *fx = awayFixture(xml))
            out << fx;
    return out;
}

QList<const Fixture *> OutputRuleKeeper::awayFixtures() const
{
    QList<const Fixture *> out;
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    if (venues == nullptr)
        return out;
    for (const QByteArray &xml : venues->houseFixturesAway())
        if (const Fixture *fx = awayFixture(xml))
            out << fx;
    return out;
}

bool OutputRuleKeeper::awayFixtureKeepsOlderBuildsOut(const QByteArray &xml, quint32 *id) const
{
    const Fixture *fx = awayFixture(xml);
    if (fx == nullptr)
        return false;
    if (id != nullptr)
        *id = fx->id();
    return typeKeepsOlderBuildsOut(fx);
}

bool OutputRuleKeeper::hasHazards() const
{
    if (!hazards().isEmpty())
        return true;
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && FixtureRest::isHazard(fx))
            return true;
    /* A venue's house fixture switched away comes back with the venue: read
       as the venue keeps it, never added to the show. */
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    if (venues == nullptr)
        return false;
    for (const QByteArray &xml : venues->houseFixturesAway())
        if (const Fixture *fx = awayFixture(xml))
            if (FixtureRest::isHazard(fx))
                return true;
    return false;
}

bool OutputRuleKeeper::olderBuildsMustNotOpen(const Fixture *fx, const QList<quint32> &list) const
{
    if (fx == nullptr || !FixtureRest::isHazard(fx))
        return false;
    if (kEveryHazardKeepsOlderBuildsOut)
        return true;
    /* H3: a type row that makes this build stricter with it than an older
       one, which reads no rows, would be. */
    if (typeKeepsOlderBuildsOut(fx))
        return true;
    /* Board Q421 B: any hazard, Burst or Running, whose list is not the
       Board operator alone -- a phone, a mixed list, nobody. */
    return list != QList<quint32>({ kBoardOperator });
}

/****************************************************************************
 * Hazard types (hazard workflow H3, board Q407 C)
 ****************************************************************************/

QString OutputRuleKeeper::typeKey(const QString &manufacturer, const QString &model, const QString &mode)
{
    return manufacturer + QChar(0x1f) + model + QChar(0x1f) + mode;
}

QString OutputRuleKeeper::typeKeyOf(const Fixture *fx)
{
    if (fx == nullptr || fx->fixtureDef() == nullptr || fx->fixtureMode() == nullptr)
        return QString();
    // A generic definition says nothing of what it feeds: no type.
    if (fx->fixtureDef()->manufacturer() == KXMLFixtureGeneric || fx->fixtureDef()->model().isEmpty())
        return QString();
    return typeKey(fx->fixtureDef()->manufacturer(), fx->fixtureDef()->model(), fx->fixtureMode()->name());
}

QString OutputRuleKeeper::typeName(const HazardType &t)
{
    const QString name = QStringLiteral("%1 %2").arg(t.manufacturer, t.model).simplified();
    return t.mode.isEmpty() ? name : tr("%1 (%2)").arg(name, t.mode);
}

/* Every unit of @p fx's type: in its show, and a venue's house fixtures
   switched away (they come back with the venue), @p fx included */
static QList<const Fixture *> unitsOfType(const Fixture *fx)
{
    QList<const Fixture *> out;
    const QString key = OutputRuleKeeper::typeKeyOf(fx);
    Doc *doc = fx != nullptr ? qobject_cast<Doc *>(fx->parent()) : nullptr;
    if (doc != nullptr && !key.isEmpty())
    {
        for (const Fixture *o : doc->fixtures())
            if (o != nullptr && OutputRuleKeeper::typeKeyOf(o) == key)
                out << o;
        if (const OutputRuleKeeper *k = doc->outputRuleKeeper())
            for (const Fixture *o : k->awayFixtures())
                if (OutputRuleKeeper::typeKeyOf(o) == key && !out.contains(o))
                    out << o;
    }
    if (fx != nullptr && !out.contains(fx))
        out << fx;
    return out;
}

OutputRuleKeeper::HazardType OutputRuleKeeper::newTypeFor(const Fixture *fx)
{
    HazardType t;
    if (fx == nullptr || fx->fixtureDef() == nullptr || fx->fixtureMode() == nullptr)
        return t;
    t.manufacturer = fx->fixtureDef()->manufacturer();
    t.model = fx->fixtureDef()->model();
    t.mode = fx->fixtureMode()->name();
    /* What the type is now taken for, over EVERY unit of it (the guess is a
       unit's, from its own name too): a Burst when any unit not set by hand
       is guessed one -- the stricter -- else Running when any is, else the
       kind this unit would be. */
    bool burst = false, running = false, laser = false;
    Doc *doc = qobject_cast<Doc *>(fx->parent());
    const VenueCorrections *venues = doc != nullptr && doc->programmer() != nullptr
                                         ? doc->programmer()->venueCorrections() : nullptr;
    for (const Fixture *u : unitsOfType(fx))
    {
        // A laser that can hurt an eye, any unit of it (its own label too).
        laser = laser || QLCPhysical::isHazardousLaserClass(FixtureRest::laserClass(u));
        // An away house unit's own label is in its venue's stored plot (3R, 3B, 4).
        if (!laser && venues != nullptr && doc != nullptr && doc->fixture(u->id()) != u)
            laser = venues->houseLaserClass(u->id()) >= 3;
        if (u->behaviourOverridden())
            continue;
        const Fixture::Behaviour b = FixtureRest::guessBehaviour(u);
        burst = burst || b == Fixture::HazardBurstBehaviour;
        running = running || b == Fixture::HazardRunningBehaviour;
    }
    t.kind = burst ? int(Fixture::HazardBurstBehaviour)
                   : running ? int(Fixture::HazardRunningBehaviour) : int(FixtureRest::guessHazardKind(fx));
    // Its LSO (Q-HW6), the stricter default: whichever unit was asked first.
    t.needsLso = t.kind == int(Fixture::HazardRunningBehaviour) && laser;
    return t;
}

QList<OutputRuleKeeper::HazardType> OutputRuleKeeper::hazardTypes() const
{
    QMutexLocker locker(&m_typeMutex);
    QList<HazardType> out;
    for (const QString &k : m_typeOrder)
        out << m_types.value(k);
    return out;
}

bool OutputRuleKeeper::hazardTypeOf(const Fixture *fx, HazardType *out) const
{
    const QString key = typeKeyOf(fx);
    if (key.isEmpty())
        return false;
    QMutexLocker locker(&m_typeMutex);
    const auto it = m_types.constFind(key);
    if (it == m_types.constEnd())
        return false;
    if (out != nullptr)
        *out = it.value();
    return true;
}

uint OutputRuleKeeper::effectiveLimitMs(const Fixture *fx) const
{
    if (fx == nullptr)
        return 0;
    HazardType t;
    const uint row = hazardTypeOf(fx, &t) ? t.limitMs : 0;
    const uint kept = fx->hazardKeepLimitMs();
    return row == 0 ? kept : kept == 0 ? row : qMin(row, kept);
}

bool OutputRuleKeeper::needsLsoFor(const Fixture *fx) const
{
    if (fx == nullptr)
        return false;
    HazardType t;
    return (hazardTypeOf(fx, &t) && t.needsLso) || fx->hazardKeepLso();
}

OutputRuleKeeper::UnitKeep OutputRuleKeeper::unitKeep(quint32 fixtureId) const
{
    UnitKeep k;
    if (const Fixture *fx = m_doc->fixture(fixtureId))
    {
        k.limitMs = fx->hazardKeepLimitMs();
        k.lso = fx->hazardKeepLso();
    }
    return k;
}

std::shared_ptr<OutputRuleKeeper::UnitKeep> OutputRuleKeeper::clearUnitKeepTracked(quint32 fixtureId)
{
    UnitKeep was;
    if (!clearUnitKeep(fixtureId, &was))
        return nullptr;
    // Kept here while its undo can still run: a venue renamed meanwhile is followed in it.
    auto record = std::make_shared<UnitKeep>(was);
    m_clearRecords << record;
    return record;
}

bool OutputRuleKeeper::clearUnitKeep(quint32 fixtureId, UnitKeep *was)
{
    Fixture *fx = m_doc->fixture(fixtureId);
    if (fx == nullptr || !fx->hasHazardKeep())
        return false;
    UnitKeep before = unitKeep(fixtureId);
    auto words = [](uint limitMs, bool lso) {
        QStringList w;
        if (limitMs > 0)
            w << tr("a %1 Burst limit").arg(limitText(limitMs));
        if (lso)
            w << tr("an LSO");
        return w.join(tr(" and "));
    };
    AwayHold hold(this);
    // Each venue copy's own kept values, first: the undo puts each back as it was.
    const VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                     : nullptr;
    QStringList onCopies;
    if (venues != nullptr)
    {
        const QMap<QString, QByteArray> copies = venues->houseFixtureCopies(fixtureId);
        for (auto it = copies.constBegin(); it != copies.constEnd(); ++it)
            if (const Fixture *copy = awayFixture(it.value()))
                if (copy->hasHazardKeep())
                {
                    before.copies.insert(it.key(), qMakePair(copy->hazardKeepLimitMs(), copy->hazardKeepLso()));
                    onCopies << tr("%1's copy: %2").arg(it.key(), words(copy->hazardKeepLimitMs(),
                                                                         copy->hazardKeepLso()));
                }
    }
    if (was != nullptr)
        *was = before;
    const QString name = fx->name();
    // The LD's word: its venue copies let go too, or switched back it would have them again.
    fx->setHazardKeep(0, false);
    rewriteStoredCopies(fixtureId, [](Fixture *copy) {
        if (!copy->hasHazardKeep())
            return false;
        copy->setHazardKeep(0, false);
        return true;
    });
    disarmHazards(tr("%1's kept protections were cleared").arg(name));
    QString line = tr("%1's kept protections cleared by hand: %2").arg(name, words(before.limitMs, before.lso));
    if (!onCopies.isEmpty())
        line += QStringLiteral("; ") + onCopies.join(QStringLiteral("; "));
    logHazard(line);
    m_doc->setModified();
    layHazards();
    emitHazardsChanged();
    return true;
}

OutputRuleKeeper::UnitLimits OutputRuleKeeper::unitLimits(quint32 fixtureId) const
{
    UnitLimits l;
    if (const Fixture *fx = m_doc->fixture(fixtureId))
    {
        l.limitMs = fx->hazardKeepLimitMs();
        l.lso = fx->hazardKeepLso();
        l.clearanceMm = fx->hazardClearanceMm();
        l.notes = fx->hazardNotes();
    }
    return l;
}

bool OutputRuleKeeper::setUnitLimits(quint32 fixtureId, const UnitLimits &limits, bool loosenCopies, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    Fixture *fx = m_doc->fixture(fixtureId);
    if (fx == nullptr)
        return refuse(tr("That fixture is gone."));
    if (m_doc->mode() == Doc::Operate)
        return refuse(tr("Not changed: the show is running (Operate). Press Design first."));
    if (limits.limitMs != 0 && (limits.limitMs < kTypeLimitMinMs || limits.limitMs > kTypeLimitMaxMs))
        return refuse(tr("Not changed: a Burst limit is from %1 to %2.")
                          .arg(limitText(kTypeLimitMinMs), limitText(kTypeLimitMaxMs)));
    if (!qIsFinite(limits.clearanceMm) || limits.clearanceMm < 0.0 || limits.clearanceMm > kTypeClearanceMaxMm)
        return refuse(tr("Not changed: that distance to keep clear is out of range."));
    const UnitLimits was = unitLimits(fixtureId);
    if (limits == was)
        return true;
    const bool gates = limits.limitMs != was.limitMs || limits.lso != was.lso;
    const QString name = fx->name();
    AwayHold hold(this);
    fx->setHazardKeep(limits.limitMs, limits.lso);
    fx->setHazardWords(limits.clearanceMm, limits.notes);
    // Its venue copies too, or switched back it would have the old ones.
    rewriteStoredCopies(fixtureId, [&limits, loosenCopies](Fixture *copy) {
        UnitLimits to = limits;
        if (!loosenCopies)
        {
            UnitLimits own;
            own.limitMs = copy->hazardKeepLimitMs();
            own.lso = copy->hazardKeepLso();
            to = limits.tightestWith(own);
        }
        copy->setHazardKeep(to.limitMs, to.lso);
        copy->setHazardWords(to.clearanceMm, to.notes);
        return true;
    });
    if (gates)
    {
        disarmHazards(tr("%1's limits were changed").arg(name));
        logHazard(tr("%1's limits set by hand: Burst limit %2, %3")
                      .arg(name, limits.limitMs > 0 ? limitText(limits.limitMs) : tr("the cue's"),
                           limits.lso ? tr("needs an LSO") : tr("no LSO needed")));
    }
    m_doc->setModified();
    layHazards();
    emitHazardsChanged();
    return true;
}

bool OutputRuleKeeper::restoreUnitKeep(quint32 fixtureId, const UnitKeep &keep)
{
    Fixture *fx = m_doc->fixture(fixtureId);
    if (fx == nullptr)
        return false;
    // Only ever tighter than what it has now.
    const uint limit = fx->hazardKeepLimitMs() == 0 ? keep.limitMs
                       : keep.limitMs == 0 ? fx->hazardKeepLimitMs() : qMin(fx->hazardKeepLimitMs(), keep.limitMs);
    fx->setHazardKeep(limit, fx->hazardKeepLso() || keep.lso);
    /* Its venue copies too, each with what IT had (only tightened back);
       a copy Clear found nothing on gets the unit's. */
    QStringList notBack;
    {
        AwayHold hold(this);
        VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections()
                                                                   : nullptr;
        if (venues != nullptr)
        {
            // Each recorded copy under its venue's name now (its record follows renames).
            QHash<QString, QPair<uint, bool> > recorded;
            for (auto it = keep.copies.constBegin(); it != keep.copies.constEnd(); ++it)
                recorded.insert(it.key(), it.value());      // renamed since: followed in the record
            const QMap<QString, QByteArray> copies = venues->houseFixtureCopies(fixtureId);
            for (auto it = recorded.constBegin(); it != recorded.constEnd(); ++it)
                if (!copies.contains(it.key()))
                    notBack << it.key();
            // One write of the venues file for all of them (one warning if it fails).
            VenueCorrections::SaveHold once(venues);
            for (auto it = copies.constBegin(); it != copies.constEnd(); ++it)
            {
                const QPair<uint, bool> own = recorded.value(it.key(), qMakePair(keep.limitMs, keep.lso));
                rewriteStoredCopies(fixtureId, [own](Fixture *copy) {
                    return tighten(copy, Fixture::Behaviour(-1), own.first, own.second);
                }, it.key());
            }
        }
    }
    // Said as it is: a copy whose venue is gone was not put back.
    logHazard(notBack.isEmpty()
                  ? tr("%1's kept protections put back").arg(fx->name())
                  : tr("%1's kept protections put back, but not on the copy of %2 (that venue is gone)")
                        .arg(fx->name(), notBack.join(QStringLiteral(", "))));
    m_doc->setModified();
    layHazards();
    emitHazardsChanged();
    return true;
}

bool OutputRuleKeeper::lacksLso(const Fixture *fx, ShowMode mode) const
{
    if (fx == nullptr || !needsLsoFor(fx) || FixtureRest::behaviour(fx) != Fixture::HazardRunningBehaviour)
        return false;
    for (quint32 s : m_plan.listIn(fx->id(), mode))
        if (s != kBoardOperator)
            return false;
    return true;
}

bool OutputRuleKeeper::typeKeepsOlderBuildsOut(const Fixture *fx) const
{
    if (fx == nullptr)
        return false;
    const Fixture::Behaviour now = FixtureRest::behaviour(fx);
    if (!Fixture::isHazardBehaviour(int(now)))
        return false;
    // A unit's own kept limit or LSO (from a row it left): older builds have neither.
    if ((now == Fixture::HazardRunningBehaviour && needsLsoFor(fx))
        || (now == Fixture::HazardBurstBehaviour && effectiveLimitMs(fx) > 0))
        return true;
    HazardType t;
    if (!hazardTypeOf(fx, &t))
        return false;
    // What a build that reads no rows takes it for: the unit's own, else the guess.
    const Fixture::Behaviour older = fx->behaviourOverridden() ? Fixture::Behaviour(fx->behaviourSetting())
                                                               : FixtureRest::guessBehaviour(fx);
    if (!Fixture::isHazardBehaviour(int(older)))
        return true;            // a light there: Locate, an edit, a preview could fire it
    if (now == Fixture::HazardBurstBehaviour && older == Fixture::HazardRunningBehaviour)
        return true;            // armed until the Kill there, not held
    return false;
}

bool OutputRuleKeeper::keepRowProtections(const Fixture *fx, const HazardType &row, Fixture::Behaviour kindBefore,
                                          bool inShow, bool refuseOnWriteFailure, QString *why)
{
    /* THE pin (hazard workflow H3): a unit a row no longer applies to as it
       did -- the row removed or loosened, its definition or mode changed,
       its venue switched, an undo -- keeps every one of that row's
       protections it would otherwise lose, as its own: its kind (Behaves
       as), the Burst limit and the LSO (the unit's <HazardKeep>), in the
       show and in every venue's stored copy, each only ever tightened. */
    if (fx == nullptr)
        return true;
    AwayHold hold(this);
    // Everything read first: a stored copy rewritten may retire this one's cached reading.
    const quint32 id = fx->id();
    const QString name = fx->name();
    const Fixture::Behaviour now = FixtureRest::behaviour(fx);
    const bool kindLooser = Fixture::isHazardBehaviour(int(kindBefore)) && !fx->behaviourOverridden()
                            && (!Fixture::isHazardBehaviour(int(now))
                                || (kindBefore == Fixture::HazardBurstBehaviour
                                    && now == Fixture::HazardRunningBehaviour));
    const uint have = effectiveLimitMs(fx);
    const bool limitLooser = row.limitMs > 0 && (have == 0 || have > row.limitMs);
    const bool lsoLooser = row.needsLso && !needsLsoFor(fx);
    // The row still holds for it as strictly (an edit of its notes, a clearance): nothing to keep.
    HazardType cur;
    auto rank = [](int b) {
        return b == int(Fixture::HazardBurstBehaviour) ? 2 : b == int(Fixture::HazardRunningBehaviour) ? 1 : 0;
    };
    if (hazardTypeOf(fx, &cur) && cur.key() == row.key() && rank(cur.kind) >= rank(row.kind)
        && (row.limitMs == 0 || (cur.limitMs > 0 && cur.limitMs <= row.limitMs)) && (!row.needsLso || cur.needsLso))
        return true;
    const Fixture::Behaviour kind = kindLooser ? kindBefore : Fixture::Behaviour(-1);
    const uint limit = limitLooser ? row.limitMs : 0;
    QStringList kept;
    if (kindLooser)
        kept << Fixture::behaviourName(kindBefore);
    if (limitLooser)
        kept << tr("its %1 Burst limit").arg(limitText(row.limitMs));
    if (lsoLooser)
        kept << tr("its LSO");
    /* Every stored copy gets the row's whole protections, whatever the
       show's unit needed (a copy in another venue may not be set by hand
       as the show's is): tightened only, so it is the same when it has
       them (in memory always; on disk when it can be written). */
    const Fixture::Behaviour rowKind = Fixture::isHazardBehaviour(row.kind) ? Fixture::Behaviour(row.kind)
                                                                            : kindBefore;
    const int copies = pinStoredCopies(id, rowKind, row.limitMs, row.needsLso);
    // Only its copies needed it, and they are on disk (or had it): done, said.
    if (kept.isEmpty() && copies == 0)
        return true;
    const bool copiesOnly = kept.isEmpty();
    if (copiesOnly)
        kept << tr("the row's protections");
    if (copies < 0)
    {
        const QString warning = tr("The venues file beside the show could not be written: %1's stored copies "
                                   "keep %2 here and are written on the next save.")
                                    .arg(name, kept.join(QStringLiteral(", ")));
        if (refuseOnWriteFailure)
        {
            if (why != nullptr)
                *why = tr("The venues file beside the show could not be written, so %1 could not keep its "
                          "protections there: the rows are as they were. Save the show somewhere you can "
                          "write, then try again.").arg(name);
            return false;
        }
        logHazard(warning);
        if (why != nullptr)
            *why = warning;
    }
    if (inShow)
        if (Fixture *own = m_doc->fixture(id))
            tighten(own, kind, limit, lsoLooser);
    if (copiesOnly)
        logHazard(tr("%1's stored venue copies keep what its type's row gave them: %2").arg(name, kept.join(QStringLiteral(", "))));
    else
        logHazard(tr("%1 keeps what its type's row gave it: %2 (now its own; Settings ▸ Hazards says it on its "
                     "row)").arg(name, kept.join(QStringLiteral(", "))));
    return true;
}

bool OutputRuleKeeper::tighten(Fixture *fx, Fixture::Behaviour kind, uint limitMs, bool lso)
{
    /* Only ever stricter: a kind to Burst over anything, to Running over
       anything but a Burst; a limit to the shorter; an LSO on. */
    auto rank = [](int b) {
        return b == int(Fixture::HazardBurstBehaviour) ? 2 : b == int(Fixture::HazardRunningBehaviour) ? 1 : 0;
    };
    bool changed = false;
    if (Fixture::isHazardBehaviour(int(kind)))
    {
        const int have = fx->behaviourOverridden() ? fx->behaviourSetting() : int(FixtureRest::behaviour(fx));
        if (rank(int(kind)) > rank(have) || (!fx->behaviourOverridden() && rank(int(kind)) == rank(have)))
        {
            if (fx->behaviourSetting() != int(kind))
            {
                fx->setBehaviourSetting(int(kind));
                changed = true;
            }
        }
    }
    uint newLimit = fx->hazardKeepLimitMs();
    if (limitMs > 0 && (newLimit == 0 || limitMs < newLimit))
        newLimit = limitMs;
    const bool newLso = fx->hazardKeepLso() || lso;
    if (newLimit != fx->hazardKeepLimitMs() || newLso != fx->hazardKeepLso())
    {
        fx->setHazardKeep(newLimit, newLso);
        changed = true;
    }
    return changed;
}

bool OutputRuleKeeper::applyTypes(const QList<HazardType> &types, bool disarm, bool pin, QString *why)
{
    /* Every unit -- in the show (patched or not) and every stored copy of a
       venue's house fixture switched away -- as its row left it, before
       the rows change; after, any protection it would lose it keeps
       (keepRowProtections()). Loading (pin false) only reads. */
    AwayHold hold(this);    // every cached away reading alive until this is over
    struct Was { const Fixture *fx; HazardType row; Fixture::Behaviour kind; bool inShow; };
    QList<Was> was;
    const bool loading = m_doc->loadStatus() == Doc::Loading;
    if (!loading && pin)
    {
        HazardType t;
        for (const Fixture *fx : m_doc->fixtures())
            if (fx != nullptr && hazardTypeOf(fx, &t))
                was << Was { fx, t, FixtureRest::behaviour(fx), true };
        // Every venue's copy of each one away, not only the first.
        for (const Fixture *fx : awayFixtureCopies())
            if (hazardTypeOf(fx, &t))
                was << Was { fx, t, FixtureRest::behaviour(fx), false };
    }
    QHash<QString, HazardType> previous;
    QStringList previousOrder;
    auto setRows = [this](const QList<HazardType> &rows) {
        QMutexLocker locker(&m_typeMutex);
        m_types.clear();
        m_typeOrder.clear();
        for (const HazardType &t : rows)
        {
            m_types.insert(t.key(), t);
            m_typeOrder << t.key();
        }
    };
    {
        QMutexLocker locker(&m_typeMutex);
        previous = m_types;
        previousOrder = m_typeOrder;
    }
    const quint64 previousTypesGen = m_typesGen;
    setRows(types);
    ++m_typesGen;
    // Away copies first (a venues file that cannot be written refuses it all), then the show's.
    std::stable_sort(was.begin(), was.end(), [](const Was &x, const Was &y) { return !x.inShow && y.inShow; });
    for (const Was &w : std::as_const(was))
    {
        QString refused;
        if (!keepRowProtections(w.fx, w.row, w.kind, w.inShow, true, &refused))
        {
            // The rows as they were (their edit count too): nothing loosened, said.
            QList<HazardType> back;
            for (const QString &k : std::as_const(previousOrder))
                back << previous.value(k);
            setRows(back);
            m_typesGen = previousTypesGen;
            logHazard(refused);
            if (why != nullptr)
                *why = refused;
            if (!loading)
            {
                layHazards();
                emitHazardsChanged();
            }
            return false;
        }
    }
    if (disarm)
    {
        /* What fires how changed: nothing a hold or an arm let out stays
           out, and a hold still down counts only once let go of. */
        disarmHazards(tr("the hazard types changed"));
        for (int i = 1; i < kHolds; ++i)
        {
            m_holds[i].lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
            m_holds[i].armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        }
    }
    if (loading)
        return true;            // laid once the show is in (Doc::loaded)
    layHazards();
    emitHazardsChanged();
    return true;
}

int OutputRuleKeeper::rewriteStoredCopies(quint32 id, const std::function<bool(Fixture *)> &edit,
                                          const QString &onlyVenue)
{
    VenueCorrections *venues = m_doc->programmer() != nullptr ? m_doc->programmer()->venueCorrections() : nullptr;
    if (venues == nullptr)
        return 0;
    return venues->rewriteHouseFixture(id, [this, &edit](const QByteArray &xml) {
        QXmlStreamReader r(xml);
        if (!r.readNextStartElement())
            return QByteArray();
        std::unique_ptr<Fixture> fx(new Fixture(m_doc));
        if (!fx->loadXML(r, m_doc, m_doc->fixtureDefCache()) || !edit(fx.get()))
            return QByteArray();
        QByteArray out;
        {
            QXmlStreamWriter w(&out);
            fx->saveXML(&w);
        }
        // Its cached reading retired once the outermost operation is over (never under a caller).
        m_awayStale.insert(xml);
        return out;
    }, onlyVenue);
}

int OutputRuleKeeper::pinStoredCopies(quint32 id, Fixture::Behaviour kind, uint limitMs, bool lso)
{
    // Each copy tightened on its own: never one made looser than it was.
    return rewriteStoredCopies(id, [this, kind, limitMs, lso](Fixture *copy) {
        return tighten(copy, kind, limitMs, lso);
    });
}

void OutputRuleKeeper::flushAwayCache() const
{
    if (m_awayDepth > 0)
        return;
    for (const QByteArray &xml : std::as_const(m_awayStale))
        m_awayCache.remove(xml);
    m_awayStale.clear();
    m_awayGrave.clear();
}

void OutputRuleKeeper::pinTypeLeavers()
{
    /* H3: a unit whose definition or mode changed (or an away unit read
       again as a stand-in, its mode gone) has left its type's row: it keeps
       every protection of that row it would lose (keepRowProtections()). */
    if (m_pinningLeavers)
        return;                 // a pin's own change coming back round
    m_pinningLeavers = true;
    AwayHold hold(this);
    QHash<quint32, const Fixture *> away;
    for (const Fixture *fx : awayFixtures())
        away.insert(fx->id(), fx);
    const QHash<quint32, Typed> typed = m_typedKind;
    for (auto it = typed.constBegin(); it != typed.constEnd(); ++it)
    {
        Fixture *own = m_doc->fixture(it.key());
        const Fixture *fx = own != nullptr ? own : away.value(it.key(), nullptr);
        if (fx == nullptr)
            continue;               // out of the show and of every venue: nothing to keep
        if (typeKeyOf(fx) == it->row.key() && hazardTypeOf(fx))
            continue;               // still its row's
        QString refused;
        // A mode change cannot be refused: the show's unit keeps it, the venue's copies when they can.
        keepRowProtections(fx, it->row, Fixture::Behaviour(it->kind), own != nullptr, false, &refused);
    }
    m_typedKind.clear();
    HazardType t;
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && hazardTypeOf(fx, &t))
            m_typedKind.insert(fx->id(), Typed { t, int(FixtureRest::behaviour(fx)) });
    for (const Fixture *fx : away)
        if (!m_typedKind.contains(fx->id()) && hazardTypeOf(fx, &t))
            m_typedKind.insert(fx->id(), Typed { t, int(FixtureRest::behaviour(fx)) });
    m_pinningLeavers = false;
}

QString OutputRuleKeeper::hazardTypesProblem(const QList<HazardType> &types)
{
    QSet<QString> keys;
    for (const HazardType &t : types)
    {
        const QString name = typeName(t);
        if (t.model.isEmpty() || t.manufacturer == KXMLFixtureGeneric)
            return tr("%1 is not a fixture type a row can be made for.").arg(name);
        if (keys.contains(t.key()))
            return tr("%1 has two rows.").arg(name);
        if (!Fixture::isHazardBehaviour(t.kind))
            return tr("%1: a hazard type is a Burst or a Running hazard. A type that is no hazard has no "
                      "row.").arg(name);
        if (t.limitMs != 0 && (t.limitMs < kTypeLimitMinMs || t.limitMs > kTypeLimitMaxMs))
            return tr("%1: its Burst limit is out of range.").arg(name);
        if (!std::isfinite(t.clearanceMm) || t.clearanceMm < 0.0 || t.clearanceMm > kTypeClearanceMaxMm)
            return tr("%1: its clearance is out of range.").arg(name);
        keys.insert(t.key());
    }
    return QString();
}

bool OutputRuleKeeper::setHazardTypes(const QList<HazardType> &types, quint64 generation, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (generation != m_typesGen)
        return refuse(tr("The show's hazard types changed since this was opened: open it again."));
    const QString problem = hazardTypesProblem(types);
    if (!problem.isEmpty())
        return refuse(problem);
    QList<HazardType> next;
    for (HazardType t : types)
    {
        t.notes = t.notes.trimmed();
        next << t;
    }
    const QList<HazardType> before = hazardTypes();
    if (before == next)
        return true;
    /* Anything that changes what fires how -- a row added or taken away,
       a kind, a limit, an LSO -- disarms, as a change of spotters does. A
       clearance, the notes or the order alone do not. */
    QHash<QString, HazardType> was;
    for (const HazardType &t : before)
        was.insert(t.key(), t);
    bool firing = before.size() != next.size();
    for (const HazardType &t : std::as_const(next))
    {
        const auto it = was.constFind(t.key());
        firing = firing || it == was.constEnd() || it->kind != t.kind || it->limitMs != t.limitMs
                 || it->needsLso != t.needsLso;
    }
    if (!applyTypes(next, firing, true, why))
        return false;
    m_doc->setModified();
    return true;
}

bool OutputRuleKeeper::moveTypeToFixtures(const QString &key, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (m_doc->mode() == Doc::Operate)
        return refuse(tr("Not moved: the show is running (Operate). Press Design first."));
    QList<HazardType> rows = hazardTypes();
    int at = -1;
    for (int i = 0; i < rows.size(); ++i)
        if (rows.at(i).key() == key)
            at = i;
    if (at < 0)
        return refuse(tr("That hazard type is gone already."));
    const HazardType row = rows.takeAt(at);
    AwayHold hold(this);
    QSet<quint32> ids;
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && typeKeyOf(fx) == key)
            ids << fx->id();
    for (const Fixture *fx : awayFixtureCopies())
        if (typeKeyOf(fx) == key)
            ids << fx->id();
    // Its protections first: refused, nothing has changed.
    if (!setHazardTypes(rows, m_typesGen, why))
        return false;
    /* Then its words, on the show's units and every venue's copy: a
       fixture's own win, but for a farther distance. */
    auto words = [&row, &key](Fixture *fx) {
        if (typeKeyOf(fx) != key || (row.clearanceMm <= 0.0 && row.notes.isEmpty()))
            return false;
        fx->setHazardWords(qMax(fx->hazardClearanceMm(), row.clearanceMm),
                           fx->hazardNotes().isEmpty() ? row.notes : fx->hazardNotes());
        return true;
    };
    for (quint32 id : std::as_const(ids))
    {
        if (Fixture *fx = m_doc->fixture(id))
            words(fx);
        rewriteStoredCopies(id, words);
    }
    logHazard(tr("The hazard type %1 is gone: its fixtures carry what it said.").arg(typeName(row)));
    m_doc->setModified();
    return true;
}

bool OutputRuleKeeper::removeHazardType(const QString &key)
{
    QList<HazardType> types = hazardTypes();
    for (int i = 0; i < types.size(); ++i)
        if (types.at(i).key() == key)
        {
            types.removeAt(i);
            return setHazardTypes(types, m_typesGen);
        }
    return false;
}

QString OutputRuleKeeper::spotterName(quint32 id) const
{
    return m_plan.nameOf(id);
}

quint32 OutputRuleKeeper::spotterId(const QString &name) const
{
    const QString n = name.simplified();
    if (n.isEmpty())
        return kNoSpotter;
    if (n.compare(boardOperatorName(), Qt::CaseInsensitive) == 0)
        return kBoardOperator;
    // The name as given first, then any case (names are unique in any case, S5).
    for (const Spotter &p : m_plan.people)
        if (p.name == n)
            return p.id;
    for (const Spotter &p : m_plan.people)
        if (p.name.compare(n, Qt::CaseInsensitive) == 0)
            return p.id;
    return kNoSpotter;
}

quint32 OutputRuleKeeper::addSpotter(const QString &name)
{
    SpotterPlan p = m_plan;
    if (p.people.size() >= kMaxSpotters)
        return kNoSpotter;
    const quint32 id = p.add(name);
    if (id == kNoSpotter || !setSpotterPlan(p))
        return kNoSpotter;
    return id;
}

bool OutputRuleKeeper::renameSpotter(quint32 id, const QString &name)
{
    SpotterPlan p = m_plan;
    const int i = p.indexOf(id);
    if (i < 0)
        return false;
    p.people[i].name = name;
    return setSpotterPlan(p);
}

bool OutputRuleKeeper::removeSpotter(quint32 id)
{
    SpotterPlan p = m_plan;
    const int i = p.indexOf(id);
    if (i < 0)
        return false;
    p.people.removeAt(i);
    for (auto it = p.lists.begin(); it != p.lists.end(); ++it)
        it.value().removeAll(id);
    for (auto it = p.rehearsalLists.begin(); it != p.rehearsalLists.end(); ++it)
        it.value().removeAll(id);
    return setSpotterPlan(p);
}

bool OutputRuleKeeper::setSpottersOf(quint32 fixtureId, const QList<quint32> &ids)
{
    SpotterPlan p = m_plan;
    p.lists.insert(fixtureId, ids);
    return setSpotterPlan(p);
}

bool OutputRuleKeeper::setRehearsalSpottersOf(quint32 fixtureId, const QList<quint32> &ids)
{
    SpotterPlan p = m_plan;
    p.rehearsalLists.insert(fixtureId, ids);
    return setSpotterPlan(p);
}

bool OutputRuleKeeper::clearRehearsalSpottersOf(quint32 fixtureId)
{
    SpotterPlan p = m_plan;
    p.rehearsalLists.remove(fixtureId);
    return setSpotterPlan(p);
}

QList<quint32> OutputRuleKeeper::hazardsOf(quint32 id) const
{
    QList<quint32> order;
    {
        QMutexLocker locker(&m_hazardMutex);
        order = m_hazardOrder;
    }
    QList<quint32> out;
    for (quint32 f : std::as_const(order))
        if (spottersNow(f).contains(id))
            out << f;
    return out;
}

bool OutputRuleKeeper::spotterHasHoldId(quint32 id) const
{
    return id == kBoardOperator || m_holdOfSpotter.contains(id);
}

QList<quint32> OutputRuleKeeper::spottersForCue(quint32 cueId) const
{
    QList<quint32> out;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || cueId == ShowTree::invalidId())
        return out;
    const QList<quint32> all = hazards();
    const QHash<quint32, QByteArray> levels = st->cueLevels(cueId, QSet<quint32>(all.cbegin(), all.cend()));
    QSet<quint32> need;
    for (quint32 id : all)
    {
        const QByteArray v = levels.value(id);
        if (!std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
            continue;
        for (quint32 s : spottersNow(id))
            need.insert(s);
    }
    // The show's order: the Board operator, the named ones, then any lost.
    if (need.remove(kBoardOperator))
        out << kBoardOperator;
    for (const Spotter &p : m_plan.people)
        if (need.remove(p.id))
            out << p.id;
    QList<quint32> rest = need.values();
    std::sort(rest.begin(), rest.end());
    out << rest;
    return out;
}

QString OutputRuleKeeper::spotterNames(const QList<quint32> &ids) const
{
    QStringList names;
    for (quint32 id : ids)
    {
        const QString n = m_plan.nameOf(id);
        names << (n.isEmpty() ? tr("a spotter no longer in the show") : n);
    }
    if (names.size() <= 1)
        return names.value(0);
    const QString last = names.takeLast();
    return tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
}

QStringList OutputRuleKeeper::spotters() const
{
    QStringList out;
    for (const Spotter &p : m_plan.people)
        if (m_holdOfSpotter.contains(p.id))
            out << p.name;
    return out;
}

QString OutputRuleKeeper::spotterOf(quint32 fixtureId) const
{
    QStringList names;
    for (quint32 s : spottersNow(fixtureId))
        if (s != kBoardOperator)
        {
            const QString n = m_plan.nameOf(s);
            names << (n.isEmpty() ? tr("a spotter no longer in the show") : n);
        }
    return names.join(QStringLiteral(", "));
}

bool OutputRuleKeeper::setSpotterOf(quint32 fixtureId, const QString &name)
{
    SpotterPlan p = m_plan;
    const QString n = name.simplified();
    if (n.isEmpty())
        p.lists.remove(fixtureId);
    else
    {
        quint32 id = spotterId(n);
        if (id == kNoSpotter)
        {
            if (p.people.size() >= kMaxSpotters)
                return false;
            id = p.add(n);
        }
        p.lists.insert(fixtureId, { id });
    }
    return setSpotterPlan(p);
}

QList<quint32> OutputRuleKeeper::hazardsOfSpotter(const QString &name) const
{
    const quint32 id = spotterId(name);
    return id == kNoSpotter ? QList<quint32>() : hazardsOf(id);
}

bool OutputRuleKeeper::setSpotterHold(const QString &name, bool down)
{
    return setSpotterHeld(spotterId(name), down);
}

bool OutputRuleKeeper::setSpotterHeld(quint32 id, bool down, quint64 phone)
{
    // What the network thread let go of comes first: this word is later.
    finishPhoneWork();
    // The Board operator holds with this computer's key, never a phone.
    const int hold = id == kBoardOperator ? kNeverHold : holdOfSpotter(id);
    if (hold <= 0 || hold == kNeverHold)
        return false;
    HoldLine &h = m_holds[hold];
    /* A lease already run out is a lapse, whether or not the main thread
       has seen it yet: let go first, so no late word revives it. */
    if (h.down)
    {
        const qint64 lease = h.lease.load(std::memory_order_acquire);
        if (lease <= FaderGate::kLeaseLapsed || FaderGate::nowMs() >= lease)
            checkLeases();
    }
    if (down)
    {
        if (h.needsRelease.load(std::memory_order_relaxed))
            return false;
        if (h.down)
        {
            /* A down said again: only the hold's lease, by the renewal's own
               rule -- and from now on the beats of the phone that said it
               (web access decided it holds: the one before was forgotten,
               forgetPhoneOwners()), so no other phone keeps it alive. */
            if (phone != 0)
                h.holdPhone.store(phone, std::memory_order_seq_cst);
            renewSpotterHold(id);
            return h.held.load(std::memory_order_acquire);
        }
        /* A fresh press: its phone first (a renewal reads the lease, then
           the phone, then exchanges the lease it read: a beat of the phone
           before can never renew this one), then the lease, so the gate
           never opens without one. */
        h.holdPhone.store(phone, std::memory_order_seq_cst);
        h.lease.store(FaderGate::nowMs() + kSpotterLeaseMs, std::memory_order_release);
        if (m_leaseTimer == nullptr)
        {
            m_leaseTimer = new QTimer(this);
            m_leaseTimer->setInterval(kSpotterBeatMs / 2);
            connect(m_leaseTimer, &QTimer::timeout, this, &OutputRuleKeeper::checkLeases);
        }
        if (!m_leaseTimer->isActive())
            m_leaseTimer->start();
    }
    applyHazardHold(hold, down);
    if (!down)
        h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    else if (phone != 0)
    {
        /* The phone lifted on the network thread while this press was on
           its way (phoneLetGoHold() takes the phone off first, then lets
           go): that lift is the later word, so the hold is up again now,
           not when the main thread next gets to it. */
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (h.holdPhone.load(std::memory_order_seq_cst) != phone)
        {
            h.held.store(false, std::memory_order_release);
            h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
            finishPhoneWork();
        }
    }
    updateBurstClocks();
    return !down || h.held.load(std::memory_order_acquire);
}

void OutputRuleKeeper::renewSpotterHold(quint32 id)
{
    const int hold = id == kBoardOperator ? kNeverHold : holdOfSpotter(id);
    if (hold <= 0 || hold == kNeverHold)
        return;
    HoldLine &h = m_holds[hold];
    if (!h.down)
        return;
    /* Only a lease still running is renewed, and only from the very value
       read (safety review B2): if the output's thread found it run out in
       between, it latched it lapsed, the exchange fails, and it is a
       lapse -- never a gate closed and opened again. */
    qint64 lease = h.lease.load(std::memory_order_acquire);
    const qint64 now = FaderGate::nowMs();
    if (lease > FaderGate::kLeaseLapsed && now < lease)
    {
        if (s_testMidRenew)
            s_testMidRenew();
        if (h.lease.compare_exchange_strong(lease, now + kSpotterLeaseMs, std::memory_order_acq_rel))
            return;
    }
    checkLeases();
}

void OutputRuleKeeper::renewSpotterArm(quint32 id)
{
    const int hold = id == kBoardOperator ? kNeverHold : holdOfSpotter(id);
    if (hold <= 0 || hold == kNeverHold)
        return;
    HoldLine &h = m_holds[hold];
    if (!h.armed.load(std::memory_order_acquire))
        return;
    // The arm's own lease, by the same rule as the hold's.
    qint64 lease = h.armLease.load(std::memory_order_acquire);
    const qint64 now = FaderGate::nowMs();
    if (lease > FaderGate::kLeaseLapsed && now < lease
        && h.armLease.compare_exchange_strong(lease, now + kSpotterLeaseMs, std::memory_order_acq_rel))
        return;
    checkLeases();
}

bool OutputRuleKeeper::isSpotterHeld(quint32 id) const
{
    const int hold = holdOfSpotter(id);
    return id != kNoSpotter && hold != kNeverHold && m_holds[hold].held.load(std::memory_order_acquire);
}

namespace
{
/* A clock a wall-clock step cannot move: presence ages on it. */
qint64 monoMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

void OutputRuleKeeper::setSpotterPhones(const QSet<quint32> &ids)
{
    const qint64 now = monoMs();
    // Who was there a moment ago (not merely listed: a lapsed one is not).
    QSet<quint32> was;
    for (auto it = m_phonesHere.constBegin(); it != m_phonesHere.constEnd(); ++it)
        if (now - it.value() <= qint64(m_phoneLapseMs))
            was.insert(it.key());
    m_phonesHere.clear();
    for (quint32 id : ids)
        m_phonesHere.insert(id, now);
    /* Said again, it lasts again; unsaid, it lapses by itself and the lamps
       are told when it does (nobody need say that nobody is there). */
    if (!ids.isEmpty())
    {
        if (m_phoneLapse == nullptr)
        {
            m_phoneLapse = new QTimer(this);
            m_phoneLapse->setSingleShot(true);
            connect(m_phoneLapse, &QTimer::timeout, this, [this]() { emitHazardsChanged(); });
        }
        m_phoneLapse->start(m_phoneLapseMs + 50);
    }
    if (ids != was)
        emitHazardsChanged();
}

bool OutputRuleKeeper::spotterPhoneHere(quint32 id) const
{
    auto it = m_phonesHere.constFind(id);
    return it != m_phonesHere.constEnd() && monoMs() - it.value() <= qint64(m_phoneLapseMs);
}

bool OutputRuleKeeper::spotterMustLetGo(quint32 id) const
{
    const int hold = holdOfSpotter(id);
    return id != kNoSpotter && hold != kNeverHold && m_holds[hold].needsRelease.load(std::memory_order_acquire);
}

bool OutputRuleKeeper::setSpotterArmed(quint32 id, bool armed, quint64 phone)
{
    finishPhoneWork();
    if (id == kBoardOperator)
    {
        if (!armed)
            return false;           // the desk disarms with its Kill
        if (nothingFires())
            return false;           // Rehearse, or locked out: nothing arms
        if (!armRefusal().isEmpty())
        {
            armHazards();           // says why, in the hazard log
            return false;
        }
        armHazards();
        return true;
    }
    if (armed && nothingFires())
        return false;               // Rehearse, or locked out: nothing arms
    if (armed)
        checkHands();               // what an arm lost took away, before this one
    const int hold = holdOfSpotter(id);
    if (hold <= 0 || hold == kNeverHold)
        return false;
    HoldLine &h = m_holds[hold];
    const QString who = holdName(hold);
    if (armed)
    {
        if (h.armed.load(std::memory_order_acquire))
        {
            // As a down said again: renewed, and the arm is this phone's now.
            if (phone != 0)
                h.armPhone.store(phone, std::memory_order_seq_cst);
            renewSpotterArm(id);
            return h.armed.load(std::memory_order_acquire);
        }
        // Its phone, then the lease, so the gate never opens without one.
        h.armPhone.store(phone, std::memory_order_seq_cst);
        h.armLease.store(FaderGate::nowMs() + kSpotterLeaseMs, std::memory_order_release);
        h.armed.store(true, std::memory_order_release);
        /* A disarm from the phone on the network thread while this arm was
           on its way (phoneDisarmHold() takes the phone off first): the
           later word, so the arm is off again at once. */
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (phone != 0 && h.armPhone.load(std::memory_order_seq_cst) != phone)
        {
            h.armed.store(false, std::memory_order_release);
            h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
            finishPhoneWork();
            return false;
        }
        if (m_leaseTimer == nullptr)
        {
            m_leaseTimer = new QTimer(this);
            m_leaseTimer->setInterval(kSpotterBeatMs / 2);
            connect(m_leaseTimer, &QTimer::timeout, this, &OutputRuleKeeper::checkLeases);
        }
        if (!m_leaseTimer->isActive())
            m_leaseTimer->start();
        QStringList running;
        for (quint32 f : hazardsOf(id))
            if (!isBurstHazard(f))
                if (const Fixture *fx = m_doc->fixture(f))
                    running << fx->name();
        const QString line = running.isEmpty()
                                 ? tr("%1 armed (no Running hazard on their list)").arg(who)
                                 : tr("%1 armed: %2 on from the next cue that sets them, once every spotter "
                                      "on its list has armed it").arg(who, running.join(QStringLiteral(", ")));
        logHazard(line.at(0).toUpper() + line.mid(1));
        emitHazardsChanged();
        return true;
    }
    const bool was = h.armed.exchange(false, std::memory_order_acq_rel);
    h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    h.armPhone.store(0, std::memory_order_seq_cst);
    if (was)
    {
        takeBackArm(hold);
        const QString line = tr("%1 disarmed").arg(who);
        logHazard(line.at(0).toUpper() + line.mid(1));
        emitHazardsChanged();
    }
    return true;
}

bool OutputRuleKeeper::isSpotterArmed(quint32 id) const
{
    if (id == kBoardOperator)
        return m_hazardArmed.load(std::memory_order_acquire);
    const int hold = holdOfSpotter(id);
    return id != kNoSpotter && hold != kNeverHold && m_holds[hold].armed.load(std::memory_order_acquire);
}

void OutputRuleKeeper::takeBackArm(int hold)
{
    /* What this arm let on goes, and stays off until the next cue that
       sets it (as after a Kill): armed again mid-cue, nothing comes back. */
    bool any = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_runningGrant.begin(); it != m_runningGrant.end();)
        {
            if (m_hazards.value(it.key()).holds & (1u << hold))
            {
                m_runningFrom.remove(it.key());
                it = m_runningGrant.erase(it);
                any = true;
            }
            else
                ++it;
        }
        // No later grant of a step already reached lets it on again.
        for (Reach &r : m_reach)
            r.armed[hold] = false;
    }
    if (!any)
        return;
    applyHazards();
    logHazardOutputs(tr("%1 disarmed").arg(holdName(hold)));
}

bool OutputRuleKeeper::hazardsArmed() const
{
    if (m_hazardArmed.load(std::memory_order_relaxed))
        return true;
    for (int i = 1; i <= kMaxSpotters; ++i)
        if (m_holds[i].armed.load(std::memory_order_relaxed))
            return true;
    return false;
}

bool OutputRuleKeeper::holdHeldFor(quint32 fixtureId) const
{
    quint32 holds = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        holds = holdsOf(fixtureId);
    }
    for (int i = 0; i < kHolds; ++i)
        if ((holds & (1u << i)) && !m_holds[i].held.load(std::memory_order_acquire))
            return false;
    return holds != 0;
}

bool OutputRuleKeeper::armedFor(quint32 fixtureId) const
{
    quint32 holds = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        holds = holdsOf(fixtureId);
    }
    for (int i = 0; i < kHolds; ++i)
        if ((holds & (1u << i)) && !(i == 0 ? m_hazardArmed : m_holds[i].armed).load(std::memory_order_acquire))
            return false;
    return holds != 0;
}

QString OutputRuleKeeper::armingText(quint32 fixtureId) const
{
    if (isBurstHazard(fixtureId) || armedFor(fixtureId))
        return QString();
    const QList<quint32> list = spottersNow(fixtureId);
    if (list.isEmpty())
        return tr("no spotter, so it never fires");
    if (lacksLso(m_doc->fixture(fixtureId), showMode()))
        return tr("no laser safety officer, so it never fires");
    QList<quint32> armed, waiting;
    for (quint32 s : list)
        (isSpotterArmed(s) ? armed : waiting) << s;
    if (waiting.isEmpty())
        return QString();
    return armed.isEmpty() ? tr("waiting for %1").arg(spotterNames(waiting))
                           : tr("%1 armed, waiting for %2").arg(spotterNames(armed), spotterNames(waiting));
}

bool OutputRuleKeeper::anyHazardArmed() const
{
    QList<quint32> running;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : m_hazardOrder)
        {
            const Hazard h = m_hazards.value(id);
            if (!h.burst && !h.parked)
                running << id;
        }
    }
    return std::any_of(running.cbegin(), running.cend(), [this](quint32 id) { return armedFor(id); });
}

OutputRuleKeeper::HoldCall OutputRuleKeeper::hazardHoldCallFor(quint32 fixtureId, quint32 spotterId) const
{
    const int hold = holdOfSpotter(spotterId);
    if (spotterId == kNoSpotter || hold == kNeverHold)
        return NoCall;
    const quint32 bit = 1u << hold;
    QMutexLocker locker(&m_hazardMutex);
    if (!(holdsOf(fixtureId) & bit))
        return NoCall;
    auto it = m_holdStates.constFind(fixtureId);
    if (it == m_holdStates.constEnd() || !it.value().called)
        return NoCall;
    if (it.value().refused & bit)
        return CallRefused;
    auto p = m_press.constFind(fixtureId);
    if (p != m_press.constEnd() && (p.value().mask & bit) && p.value().cue == it.value().calledFor
        && p.value().gen[hold] == m_holds[hold].letGoGen.load(std::memory_order_acquire) && m_holds[hold].down)
        return CallReady;
    return CallStandby;
}

void OutputRuleKeeper::checkLeases()
{
    // A let-go or disarm the network thread took is one, not a lapse.
    finishPhoneWork();
    const qint64 now = FaderGate::nowMs();
    bool any = false;
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        HoldLine &h = m_holds[i];
        // A phone's arm (H1): lost with the phone, its hazards off.
        if (h.armed.load(std::memory_order_acquire))
        {
            qint64 lease = h.armLease.load(std::memory_order_acquire);
            if (lease > FaderGate::kLeaseLapsed && now < lease)
                any = true;
            else
            {
                if (lease > FaderGate::kLeaseLapsed)
                    h.armLease.compare_exchange_strong(lease, FaderGate::kLeaseLapsed, std::memory_order_acq_rel);
                h.armed.store(false, std::memory_order_release);
                h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
                h.armPhone.store(0, std::memory_order_seq_cst);
                takeBackArm(i);
                const QString line = tr("%1 lost (no word for %2) — disarmed; arm again from the phone")
                                         .arg(holdName(i), limitText(uint(kSpotterLeaseMs)));
                logHazard(line.at(0).toUpper() + line.mid(1));
                emitHazardsChanged();
            }
        }
        if (!h.down)
            continue;
        qint64 lease = h.lease.load(std::memory_order_acquire);
        if (lease > FaderGate::kLeaseLapsed && now < lease)
        {
            any = true;
            continue;
        }
        // Latched lapsed here too: no renewal reads a time it could keep.
        if (lease > FaderGate::kLeaseLapsed)
            h.lease.compare_exchange_strong(lease, FaderGate::kLeaseLapsed, std::memory_order_acq_rel);
        /* The phone went quiet (closed, asleep, out of the Wi-Fi): let go
           -- the output's thread already holds it shut -- and the next
           press counts only after a let-go from that phone. */
        const QString who = holdName(i);
        applyHazardHold(i, false);
        h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        h.needsRelease.store(true, std::memory_order_relaxed);
        const QString line = tr("%1 lost (no word for %2) — let go; lift and press again")
                                 .arg(who, limitText(uint(kSpotterLeaseMs)));
        logHazard(line.at(0).toUpper() + line.mid(1));
        emitHazardsChanged();
    }
    if (!any && m_leaseTimer != nullptr)
        m_leaseTimer->stop();
    updateBurstClocks();
}

/*****************************************************************************
 * The phones' fast path (feat/053-phone-thread): web access's network thread
 *****************************************************************************/

void OutputRuleKeeper::phoneBeat(quint64 phone, bool down)
{
    if (phone == 0)
        return;
    const qint64 now = FaderGate::nowMs();
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        HoldLine &h = m_holds[i];
        /* The lease read first, then whose it is, then exchanged from the
           very value read (as renewSpotterHold(), safety review B2): a
           fresh press of another phone stores its phone before its lease,
           so this beat can never renew that one; a lease the output's
           thread latched run out stays out -- a lapse, finished on the main
           thread (checkLeases()). */
        qint64 lease = h.lease.load(std::memory_order_acquire);
        if (h.holdPhone.load(std::memory_order_seq_cst) == phone)
        {
            if (!down)
                phoneLetGoHold(i, phone);
            else if (lease > FaderGate::kLeaseLapsed && now < lease)
                h.lease.compare_exchange_strong(lease, now + kSpotterLeaseMs, std::memory_order_acq_rel);
        }
        qint64 armLease = h.armLease.load(std::memory_order_acquire);
        if (h.armPhone.load(std::memory_order_seq_cst) == phone && h.armed.load(std::memory_order_acquire)
            && armLease > FaderGate::kLeaseLapsed && now < armLease)
            h.armLease.compare_exchange_strong(armLease, now + kSpotterLeaseMs, std::memory_order_acq_rel);
    }
}

void OutputRuleKeeper::phoneLetGo(quint64 phone)
{
    if (phone == 0)
        return;
    for (int i = 1; i <= kMaxSpotters; ++i)
        if (m_holds[i].holdPhone.load(std::memory_order_seq_cst) == phone)
            phoneLetGoHold(i, phone);
}

void OutputRuleKeeper::phoneDisarm(quint64 phone)
{
    if (phone == 0)
        return;
    for (int i = 1; i <= kMaxSpotters; ++i)
        if (m_holds[i].armPhone.load(std::memory_order_seq_cst) == phone)
            phoneDisarmHold(i, phone);
}

void OutputRuleKeeper::phoneGone(quint64 phone)
{
    phoneLetGo(phone);
    phoneDisarm(phone);
}

void OutputRuleKeeper::phoneLetGoHold(int hold, quint64 phone)
{
    HoldLine &h = m_holds[hold];
    /* Only while the hold is still this phone's, and it stops being so
       first: a line the main thread has since reset or given to another
       phone is left alone, and a press of this phone on its way through
       the main thread sees it lifted (setSpotterHeld()). */
    quint64 owner = phone;
    if (!h.holdPhone.compare_exchange_strong(owner, 0, std::memory_order_seq_cst))
        return;
    /* Up (seq_cst: against a press's re-check of its owner, setSpotterHeld()),
       then counted (safety re-review S-a: a step reached between the
       two sees it up or counted, never held with the new count): its gate
       shut from the next frame. The main thread logs it and works out the
       calls (finishPhoneWork()). */
    h.held.store(false, std::memory_order_seq_cst);
    h.letGoGen.fetch_add(1, std::memory_order_acq_rel);
    if (!h.phoneLetGo.exchange(true, std::memory_order_seq_cst))
        postPhoneWork();
}

void OutputRuleKeeper::phoneDisarmHold(int hold, quint64 phone)
{
    HoldLine &h = m_holds[hold];
    // Only while the arm is still this phone's, and it stops being so first.
    quint64 owner = phone;
    if (!h.armPhone.compare_exchange_strong(owner, 0, std::memory_order_seq_cst))
        return;
    /* Its gate shut now, then the word for the main thread, which takes
       back what it let on: never told before the arm is off. */
    h.armed.store(false, std::memory_order_seq_cst);
    h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    h.phoneDisarmed.store(true, std::memory_order_seq_cst);
    postPhoneWork();
}

void OutputRuleKeeper::postPhoneWork()
{
    if (m_phoneWorkPosted.exchange(true, std::memory_order_seq_cst))
        return;
    QMetaObject::invokeMethod(this, [this]() {
        m_phoneWorkPosted.store(false, std::memory_order_seq_cst);
        finishPhoneWork();
    }, Qt::QueuedConnection);
}

void OutputRuleKeeper::finishPhoneWork()
{
    bool any = false;
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        HoldLine &h = m_holds[i];
        if (h.phoneLetGo.exchange(false, std::memory_order_seq_cst))
        {
            // As the phone's up on this thread: let go, the next press counts afresh.
            if (h.down)
            {
                applyHazardHold(i, false);
                h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
                any = true;
            }
        }
        if (h.phoneDisarmed.exchange(false, std::memory_order_seq_cst))
        {
            /* Off, unless armed since by another phone (it took the line
               after this phone let it go). */
            if (h.armPhone.load(std::memory_order_seq_cst) == 0)
            {
                h.armed.store(false, std::memory_order_release);
                h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
            }
            takeBackArm(i);
            const QString line = tr("%1 disarmed").arg(holdName(i));
            logHazard(line.at(0).toUpper() + line.mid(1));
            emitHazardsChanged();
        }
    }
    if (any)
        updateBurstClocks();
}

void OutputRuleKeeper::forgetPhoneOwners()
{
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        m_holds[i].holdPhone.store(0, std::memory_order_seq_cst);
        m_holds[i].armPhone.store(0, std::memory_order_seq_cst);
    }
}

bool OutputRuleKeeper::phoneKill(quint64 phone)
{
    quint32 spotter = kNoSpotter;
    bool noPin = false;
    {
        QMutexLocker locker(&m_phoneMutex);
        auto it = m_phoneKillers.constFind(phone);
        if (phone == 0 || it == m_phoneKillers.constEnd())
            return false;
        spotter = it.value();
        noPin = m_phoneKillersNoPin.contains(phone);
    }
    /* As the input thread's Kill (HazardFastPath::feed): first of all every
       gate shut until the main thread has finished it (R1, F1, F4); every
       hold up and every arm off; the Kill counted before the epoch moves
       (S2), so no grant from a step reached before it. */
    m_killsAsked.fetch_add(1, std::memory_order_seq_cst);
    bool wasArmed = m_hazardArmed.exchange(false, std::memory_order_acq_rel);
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.held.store(false, std::memory_order_release);
        wasArmed = h.armed.exchange(false, std::memory_order_acq_rel) || wasArmed;
        if (i > 0)
            h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
    }
    // What was armed, for the log the main thread writes (N3).
    if (wasArmed)
        m_armedAtKill.store(true, std::memory_order_release);
    m_killGen.fetch_add(1, std::memory_order_acq_rel);
    m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
    QMetaObject::invokeMethod(this, [this, spotter, noPin]() { finishPhoneKill(spotter, noPin); },
                              Qt::QueuedConnection);
    return true;
}

void OutputRuleKeeper::finishPhoneKill(quint32 spotter, bool noPin)
{
    if (m_shutDown)
        return;
    // Finished as the desk's own Kill, with whose phone it was.
    killHazards(phoneKillSource(spotter, noPin));
}

QString OutputRuleKeeper::phoneKillSource(quint32 spotter, bool noPin) const
{
    const QString name = spotterName(spotter);
    const QString phone = name.isEmpty() ? tr("a spotter's phone") : tr("the %1 phone").arg(name);
    /* Board Q443 A: a phone paired by its QR may KILL before its PIN -- the
       operator still reads which station pressed it. */
    if (!noPin)
        return phone;
    // A show with no PIN to give (its phones on): never "yet".
    const bool hasPin = m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
    return hasPin ? tr("%1 (paired, no PIN yet)").arg(phone) : tr("%1 (paired, no PIN)").arg(phone);
}

bool OutputRuleKeeper::holdLineOpenForTest(int hold, bool arm) const
{
    if (hold < 1 || hold > kMaxSpotters)
        return false;
    static std::atomic<quint32> granted { 1 };
    FaderGate g = arm ? m_holds[hold].armGate : m_holds[hold].gate;
    g.grant = &granted;
    g.epoch = &granted;
    g.deadline = nullptr;
    g.also = nullptr;
    g.alsoCount = 0;
    return g.open();
}

void OutputRuleKeeper::forgetPhoneKillers(const QSet<quint32> &spotters, bool all)
{
    QMutexLocker locker(&m_phoneMutex);
    if (all)
    {
        m_phoneKillers.clear();
        m_phoneKillersNoPin.clear();
        return;
    }
    for (auto it = m_phoneKillers.begin(); it != m_phoneKillers.end();)
    {
        if (spotters.contains(it.value()))
        {
            m_phoneKillersNoPin.remove(it.key());
            it = m_phoneKillers.erase(it);
        }
        else
            ++it;
    }
}

void OutputRuleKeeper::setPhoneKillers(const QHash<quint64, quint32> &phones, const QSet<quint64> &noPin)
{
    QMutexLocker locker(&m_phoneMutex);
    m_phoneKillers = phones;
    m_phoneKillersNoPin = noPin;
}

QList<QPair<QString, QString> > OutputRuleKeeper::cuesFiring(quint32 fixtureId, int max) const
{
    QList<QPair<QString, QString> > out;
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    if (st == nullptr || sc == nullptr || max <= 0)
        return out;
    QSet<quint32> seen;
    const auto fires = [](const QByteArray &v) {
        return std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; });
    };
    const auto add = [&](const ShowTree::CueList &in, int index) {
        const ShowTree::Cue &cue = in.cues.at(index);
        if (out.size() >= max || seen.contains(cue.id))
            return;
        seen.insert(cue.id);
        out << qMakePair(st->cueNumber(in, index), cue.name);
    };
    /* Cue @p cueId's sub-cues from the @p from th on: a Sub GO (or their own
       wait) fires them, and their spotter clears them like any cue. */
    const auto addSubCues = [&](quint32 cueId, int from) {
        const ShowTree::CueList *subs = st->cueList(st->subCueList(cueId));
        if (subs == nullptr || m_doc->function(subs->chaser) == nullptr)
            return;
        QByteArray before = st->cueLevels(cueId, { fixtureId }).value(fixtureId);
        for (int i = 0; i < subs->cues.size() && out.size() < max; ++i)
        {
            if (subs->cues.at(i).skip)
                continue;
            const QByteArray v = st->cueLevels(subs->cues.at(i).id, { fixtureId }).value(fixtureId);
            if (i >= from && fires(v) && v != before)
                add(*subs, i);
            before = v;
        }
    };
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            Chaser *c = qobject_cast<Chaser *>(m_doc->function(l.chaser));
            if (c == nullptr)
                continue;
            // The cue on now first: what its sub-cues still fire.
            const int on = c->isRunning() && !c->holdsRemovedStep() ? c->currentStepIndex() : -1;
            if (on >= 0)
            {
                // On Sub GO, from the next one on; a chase plays them round again.
                const int sub = c->isSubGoStep(on) ? c->nextSubCueIndex() : 0;
                if (sub >= 0)
                    addSubCues(st->cueOfStep(l.id, on), sub);
            }
            int from = sc->standbyStep(c);
            if (from < 0)
                from = !c->isRunning() ? 0 : c->hasLinks() ? c->stepsCount() : c->currentStepIndex() + 1;
            const auto skipped = [&](int step) {        // no GO plays it tonight
                const int index = l.indexOf(st->cueOfStep(l.id, step));
                const ChaserStep *cs = c->stepAt(step);
                return index < 0 || l.cues.at(index).skip || (cs != nullptr && cs->skip);
            };
            for (int step : c->stepsAhead(qMax(0, from)))   // links and loops followed
            {
                if (out.size() >= max)
                    break;
                if (skipped(step))
                    continue;
                const quint32 cueId = st->cueOfStep(l.id, step);
                const QByteArray v = hazardStepLevels(c->id(), step).value(fixtureId);
                if (fires(v))
                {
                    // A cue that only tracks it on is not a new firing.
                    int before = step - 1;
                    while (before >= 0 && skipped(before))
                        --before;
                    if (before < 0 || hazardStepLevels(c->id(), before).value(fixtureId) != v)
                        add(l, l.indexOf(cueId));
                }
                addSubCues(cueId, 0);
            }
        }
    return out;
}

uint OutputRuleKeeper::burstLimitMs(quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    return st != nullptr ? st->cueBurstLimit(cueId) : ShowTree::Cue::kBurstLimitDefault;
}

QString OutputRuleKeeper::limitText(uint ms)
{
    return ms % 1000 == 0 ? tr("%1 s").arg(ms / 1000) : tr("%1 s").arg(QString::number(ms / 1000.0, 'f', 1));
}

void OutputRuleKeeper::updateBurstClocks()
{
    if (m_shutDown)
        return;
    if (!m_burstClock.isValid())
        m_burstClock.start();
    const qint64 now = m_burstClock.elapsed();
    bool heldNow[kHolds];
    for (int i = 0; i < kHolds; ++i)
        heldNow[i] = m_holds[i].held.load(std::memory_order_acquire);
    struct Up { quint32 id; quint32 cue; qint64 total; uint typeLimit; };
    QList<Up> ups;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_holdStates.begin(); it != m_holdStates.end(); ++it)
        {
            HoldState &h = it.value();
            const bool granted = m_burstGrant.contains(it.key());
            // Up only while every one of its holds is (H1).
            const quint32 holds = holdsOf(it.key());
            bool all = holds != 0;
            for (int i = 0; i < kHolds; ++i)
                all = all && (!(holds & (1u << i)) || heldNow[i]);
            const bool up = all && granted && !h.cut;
            if (up && h.upSince < 0)
                h.upSince = now;
            else if (!up && h.upSince >= 0)
            {
                h.upMs += now - h.upSince;
                h.upSince = -1;
            }
            // Its span over: counted from nothing again.
            if (!granted && !h.cut && h.spanCue == ShowTree::invalidId())
                h.upMs = 0;
            if (up)
                ups << Up { it.key(), h.spanCue, h.upMs + now - h.upSince, m_hazards.value(it.key()).typeLimitMs };
        }
    }
    qint64 next = -1;
    QHash<quint32, uint> over;
    for (const Up &u : std::as_const(ups))
    {
        /* H3: its type's limit when shorter than the cue's -- a row only
           ever shortens a burst, never lets one run longer. */
        const uint cueLimit = burstLimitMs(u.cue);
        const uint limit = u.typeLimit > 0 ? qMin(cueLimit, u.typeLimit) : cueLimit;
        if (u.total >= qint64(limit))
            over.insert(u.id, limit);
        else
            next = next < 0 ? qint64(limit) - u.total : qMin(next, qint64(limit) - u.total);
    }
    if (!over.isEmpty())
    {
        QHash<quint32, QString> names;
        {
            QMutexLocker locker(&m_hazardMutex);
            for (auto it = over.constBegin(); it != over.constEnd(); ++it)
            {
                HoldState &h = m_holdStates[it.key()];
                m_burstGrant.remove(it.key());
                m_press.remove(it.key());
                h.cut = true;
                h.cutLimit = it.value();
                if (h.upSince >= 0)
                    h.upMs += now - h.upSince;
                h.upSince = -1;
                names.insert(it.key(), m_hazards.value(it.key()).name);
            }
        }
        applyHazards();
        for (auto it = over.constBegin(); it != over.constEnd(); ++it)
        {
            const QString line = tr("%1 cut at its %2 limit — off until the next standby call")
                                     .arg(names.value(it.key()), limitText(it.value()));
            logHazard(line);
            logBoard(line);
        }
        logHazardOutputs(tr("its Burst limit"));
        emitHazardsChanged();
    }
    // The output's own thread holds the earliest one too (FaderGate::deadline).
    m_burstDeadline.store(next >= 0 ? FaderGate::nowMs() + next + kBurstDeadlineGraceMs : -1,
                          std::memory_order_release);
    if (m_burstLimitTimer == nullptr)
    {
        m_burstLimitTimer = new QTimer(this);
        m_burstLimitTimer->setTimerType(Qt::PreciseTimer);
        m_burstLimitTimer->setSingleShot(true);
        connect(m_burstLimitTimer, &QTimer::timeout, this, &OutputRuleKeeper::updateBurstClocks);
    }
    if (next >= 0)
        m_burstLimitTimer->start(int(qMin<qint64>(next + 1, INT_MAX)));
    else
        m_burstLimitTimer->stop();
}

uint OutputRuleKeeper::hazardCutAtLimit(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    const HoldState h = m_holdStates.value(fixtureId);
    return h.cut ? h.cutLimit : 0;
}

void OutputRuleKeeper::applyHazardHold(int hold, bool down)
{
    HoldLine &hl = m_holds[hold];
    // Fresh only from up: a hold already down when its call came never counts.
    const bool fresh = down && !hl.down;
    const bool letGo = !down && hl.down;
    hl.down = down;
    if (!down)
    {
        // No phone's word keeps it from here on (the phones' fast path).
        hl.holdPhone.store(0, std::memory_order_seq_cst);
        hl.needsRelease.store(false, std::memory_order_relaxed);
        hl.held.store(false, std::memory_order_release);
        if (letGo)
            hl.letGoGen.fetch_add(1, std::memory_order_acq_rel);
        if (letGo)
            holdLetGo(hold);
        takeBackHold(hold);
        if (!hl.shown)
        {
            if (letGo)
                emitHazardsChanged();
            return;
        }
        hl.shown = false;
    }
    else
    {
        // Locked out: this press never counts, let go of after it or not.
        if (m_lockedOut.load(std::memory_order_acquire))
            hl.needsRelease.store(true, std::memory_order_relaxed);
        // A Hold that was down through a disarm counts once let go of.
        if (hl.needsRelease.load(std::memory_order_relaxed))
            return;
        /* Let go of and pressed again before this thread heard of the let-go
           (the input thread shut the gate and counted it): what the spotter
           must hold went with it, and this press never brings it back. */
        if (hl.letGoSeen != hl.letGoGen.load(std::memory_order_acquire))
            takeBackHold(hold);
        if (fresh)
            holdPressed(hold);
        const bool was = hl.held.exchange(true, std::memory_order_seq_cst);
        // Let go at the device while this press was being taken: that stands.
        if (hold == 0 && m_fast != nullptr && m_fast->letGoAtDevice())
            hl.held.store(false, std::memory_order_seq_cst);
        if (was && hl.shown)
            return;
        hl.shown = true;
    }
    if (hold == 0)
        logHazardOutputs(down ? tr("Hold held") : tr("Hold let go"));
    else
        logHazardOutputs(down ? tr("%1 held").arg(holdName(hold)) : tr("%1 let go").arg(holdName(hold)));
    emitHazardsChanged();
}

void OutputRuleKeeper::holdPressed(int hold)
{
    const quint32 bit = 1u << hold;
    QStringList ready, waiting, resumed;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(m_hazardOrder))
        {
            if (!(holdsOf(id) & bit))
                continue;           // not one of its spotters
            auto it = m_holdStates.find(id);
            if (it == m_holdStates.end())
                continue;
            HoldState &st = it.value();
            /* Pressed after its call, not down at it: this hold's press
               counts for that cue. READY once every one of its spotters'
               does (H1); until then it waits for the others. */
            if (!st.called || (st.refused & bit) || !m_holds[hold].down)
                continue;
            const bool was = st.refused == 0 && pressStands(id) && spotterDown(id);
            Press &p = m_press[id];
            if (p.cue != st.calledFor)
            {
                p = Press();
                p.cue = st.calledFor;
            }
            if ((p.mask & bit) && p.gen[hold] == m_holds[hold].letGoGen.load(std::memory_order_acquire))
                continue;           // their press stands already
            p.mask |= bit;
            p.gen[hold] = m_holds[hold].letGoGen.load(std::memory_order_acquire);
            if (!was && st.refused == 0 && pressStands(id) && spotterDown(id))
                ready << m_hazards.value(id).name;
            else if (!was)
                waiting << m_hazards.value(id).name;
        }
        /* Still granted after a let-go: its cue lets the spotter resume
           (a cue that does not cut it at the let-go, holdLetGo()). */
        for (auto it = m_burstGrant.constBegin(); it != m_burstGrant.constEnd(); ++it)
            if (holdsOf(it.key()) & bit)
                resumed << m_hazards.value(it.key()).name;
    }
    if (!ready.isEmpty())
    {
        const QString line = tr("%1 spotter ready: fires with the GO while %2 is held")
                                 .arg(ready.join(QStringLiteral(", ")), holdName(hold));
        logHazard(line);
        logBoard(line);
    }
    if (!waiting.isEmpty())
        logHazard(tr("%1: %2 pressed after the call — waiting for the other spotters on its list")
                      .arg(waiting.join(QStringLiteral(", ")), holdName(hold)));
    for (const QString &name : std::as_const(resumed))
    {
        const QString line = tr("%1 resumed by its spotter").arg(name);
        logHazard(line);
        logBoard(line);
    }
}

void OutputRuleKeeper::holdLetGo(int hold)
{
    const quint32 bit = 1u << hold;
    QHash<quint32, quint32> live;          // granted -> the cue of its span
    QHash<quint32, QString> names;
    {
        QMutexLocker locker(&m_hazardMutex);
        // Refused by this hold: its let-go clears that (the others' stand).
        for (auto it = m_holdStates.begin(); it != m_holdStates.end(); ++it)
            if (holdsOf(it.key()) & bit)
                it.value().refused &= ~bit;
        /* Every press of this hold is spent by the let-go (safety re-review
           N1): READY needs each hold down since a press made while its call
           stood. A fresh press while a call stands counts again
           (holdPressed()); a step already reached keeps its own copy and
           let-go count. Another spotter's presses are theirs (H1: a list's
           other spotters keep theirs). */
        for (auto it = m_press.begin(); it != m_press.end();)
        {
            if (holdsOf(it.key()) & bit)
                it.value().mask &= ~bit;
            if (it.value().mask == 0)
                it = m_press.erase(it);
            else
                ++it;
        }
        // Any one of its spotters letting go cuts it (H1).
        for (auto it = m_burstGrant.constBegin(); it != m_burstGrant.constEnd(); ++it)
        {
            if (!(holdsOf(it.key()) & bit))
                continue;
            live.insert(it.key(), m_holdStates.value(it.key()).spanCue);
            names.insert(it.key(), m_hazards.value(it.key()).name);
        }
    }
    QList<quint32> cut;
    QStringList resumable;
    for (auto it = live.constBegin(); it != live.constEnd(); ++it)
    {
        if (spotterMayResume(it.value()))
            resumable << names.value(it.key());
        else
            cut << it.key();
    }
    if (!cut.isEmpty())
    {
        {
            QMutexLocker locker(&m_hazardMutex);
            for (quint32 id : std::as_const(cut))
            {
                m_burstGrant.remove(id);
                m_press.remove(id);
                m_holdStates[id].cut = true;
            }
        }
        applyHazards();
    }
    for (quint32 id : std::as_const(cut))
    {
        const QString line = tr("%1 cut by its spotter — stays off until the next standby call").arg(names.value(id));
        logHazard(line);
        logBoard(line);
    }
    for (const QString &name : std::as_const(resumable))
    {
        const QString line = tr("%1 cut by its spotter — its cue lets them resume: press %2 again").arg(name, holdName(hold));
        logHazard(line);
        logBoard(line);
    }
}

quint32 OutputRuleKeeper::cueOfStep(quint32 chaserId, int step) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || step < 0)
        return ShowTree::invalidId();
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks || l.chaser != chaserId)
                continue;
            if (!l.isSubCues())
                return st->cueOfStep(l.id, step);
            // A sub-cue chase: step 0 is the cue's own look (a head, 0.7),
            // then the sub-cues; an older show's kept cue has no head.
            const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(chaserId));
            const int head = c != nullptr && c->subCueHead() ? 1 : 0;
            if (step < head)
                return l.subOf;
            return step - head < l.cues.count() ? l.cues.at(step - head).id : ShowTree::invalidId();
        }
    return ShowTree::invalidId();
}

QSet<quint32> OutputRuleKeeper::cuesAhead() const
{
    QSet<quint32> ahead;
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    if (st == nullptr || sc == nullptr)
        return ahead;
    QSet<quint32> mains;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks)
                continue;
            Chaser *c = qobject_cast<Chaser *>(m_doc->function(l.chaser));
            if (c == nullptr)
                continue;
            const int standby = sc->standbyStep(c);
            const quint32 next = standby >= 0 ? cueOfStep(c->id(), standby) : ShowTree::invalidId();
            const quint32 now = c->isRunning() ? cueOfStep(c->id(), c->currentStepIndex()) : ShowTree::invalidId();
            for (quint32 cue : { next, now })
                if (cue != ShowTree::invalidId())
                {
                    ahead.insert(cue);
                    if (!l.isSubCues())
                        mains.insert(cue);
                }
        }
    // A cue playing or on standby: its sub-cues too.
    for (quint32 cue : std::as_const(mains))
        if (const ShowTree::CueList *subs = st->cueList(st->subCueList(cue)))
            for (const ShowTree::Cue &c : subs->cues)
                ahead.insert(c.id);
    return ahead;
}

QSet<quint32> OutputRuleKeeper::cuesOfStoppedLists() const
{
    /* A plain Stop of one list keeps a READY spotter READY (board Q404):
       its press stands for when the list is GO'd again. Every cue of a
       list that is not playing, its sub-cues with it. */
    QSet<quint32> cues;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return cues;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(l.chaser));
            if (c != nullptr && c->isRunning())
                continue;
            for (const ShowTree::Cue &cue : l.cues)
            {
                cues.insert(cue.id);
                if (const ShowTree::CueList *subs = st->cueList(st->subCueList(cue.id)))
                    for (const ShowTree::Cue &sc : subs->cues)
                        cues.insert(sc.id);
            }
        }
    return cues;
}

bool OutputRuleKeeper::pressStands(quint32 id) const
{
    auto it = m_press.constFind(id);
    if (it == m_press.constEnd())
        return false;
    const quint32 need = holdsOf(id);
    if (need == 0 || (it.value().mask & need) != need)
        return false;
    for (int i = 0; i < kHolds; ++i)
        if ((need & (1u << i)) && it.value().gen[i] != m_holds[i].letGoGen.load(std::memory_order_acquire))
            return false;
    return true;
}

bool OutputRuleKeeper::spotterMayResume(quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || cueId == ShowTree::invalidId())
        return false;
    const ShowTree::Cue *c = st->cue(cueId);
    return c != nullptr && c->spotterResume;
}

void OutputRuleKeeper::scheduleHazardCall()
{
    if (thread() != QThread::currentThread())
    {
        QMetaObject::invokeMethod(this, [this]() { scheduleHazardCall(); }, Qt::QueuedConnection);
        return;
    }
    if (m_callPending)
        return;
    m_callPending = true;
    QTimer::singleShot(0, this, [this]() {
        if (m_callPending)
            updateHazardCall();
    });
}

void OutputRuleKeeper::resetHoldCalls()
{
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_holdStates.isEmpty() && m_press.isEmpty())
            return;
        m_holdStates.clear();
        m_press.clear();
    }
    scheduleHazardCall();
}

void OutputRuleKeeper::logBoard(const QString &line)
{
    const quint64 k = m_fast != nullptr ? m_fast->holdKey.load() : HazardFastPath::kNone;
    if (k == HazardFastPath::kNone || m_doc->surfaceSetup() == nullptr || m_doc->surfaceSetup()->boardLog() == nullptr)
        return;
    m_doc->surfaceSetup()->boardLog()->note(quint32(k >> 32), tr("Hazard: %1").arg(line));
}

void OutputRuleKeeper::updateHazardCall()
{
    m_callPending = false;
    if (m_clearing || m_shutDown)
        return;
    QHash<quint32, Hazard> hazards;
    QList<quint32> order;
    QHash<quint32, Reach> reach;
    {
        QMutexLocker locker(&m_hazardMutex);
        hazards = m_hazards;
        order = m_hazardOrder;
        reach = m_reach;
    }
    bool anyBurst = false;
    for (quint32 id : std::as_const(order))
        anyBurst = anyBurst || (hazards.value(id).burst && !hazards.value(id).parked);
    /* What the next GO -- or Sub GO -- fires: each Burst hazard and the
       cue that fires it (tracking and includes in, as it would play). */
    QHash<quint32, quint32> next;
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    auto add = [&](quint32 chaserId, int step, quint32 cue) {
        const QHash<quint32, QByteArray> levels = hazardStepLevels(chaserId, step);
        for (quint32 id : std::as_const(order))
        {
            const Hazard &h = hazards[id];
            if (!h.burst || h.parked || next.contains(id))
                continue;
            const QByteArray v = levels.value(id);
            if (std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                next.insert(id, cue);
        }
    };
    // Design, Rehearse, or locked out: no call (a standing one is withdrawn below).
    if (noRunFires())
        anyBurst = false;
    if (anyBurst && st != nullptr && sc != nullptr)
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                if (l.looks)
                    continue;
                Chaser *c = qobject_cast<Chaser *>(m_doc->function(l.chaser));
                if (c == nullptr)
                    continue;
                if (!l.isSubCues())
                {
                    const int step = sc->standbyStep(c);
                    if (step < 0)
                        continue;
                    const quint32 cue = st->cueOfStep(l.id, step);
                    add(c->id(), step, cue);
                    // The GO plays its sub-cues' chase from step 0: the cue's
                    // own look (0.7), or an older show's first sub-cue.
                    if (const ShowTree::CueList *subs = st->cueList(st->subCueList(cue)))
                        if (!subs->cues.isEmpty() && m_doc->function(subs->chaser) != nullptr)
                            add(subs->chaser, 0, subs->firstWithGo ? subs->cues.first().id : cue);
                    continue;
                }
                // Sub GO: the next sub-cue of the cue that is playing.
                const ShowTree::CueList *parent = st->listOfCue(l.subOf);
                Chaser *pc = parent != nullptr ? qobject_cast<Chaser *>(m_doc->function(parent->chaser)) : nullptr;
                if (pc == nullptr || !pc->isRunning() || !c->isRunning()
                    || st->cueOfStep(parent->id, pc->currentStepIndex()) != l.subOf)
                    continue;
                // Its chase's step: the cue's own look first (a head), then
                // the sub-cues.
                const int step = sc->standbyStep(c);
                const int head = c->subCueHead() ? 1 : 0;
                if (step >= head && step - head < l.cues.count())
                    add(c->id(), step, l.cues.at(step - head).id);
            }
    /* Firing now, or about to from a step just reached held (its grant on
       its way): its span, no call -- a cue that tracks it on keeps it. */
    QSet<quint32> inSpan;
    quint32 letGoNow[kHolds];
    for (int i = 0; i < kHolds; ++i)
        letGoNow[i] = m_holds[i].letGoGen.load(std::memory_order_acquire);
    for (auto it = reach.constBegin(); it != reach.constEnd(); ++it)
    {
        const Reach &r = it.value();
        if (r.decided)
        {
            inSpan.unite(r.granted);
            continue;
        }
        if (r.spanCarry.isEmpty() && r.press.isEmpty())
            continue;
        const quint32 cue = cueOfStep(it.key(), r.step);
        const QHash<quint32, QByteArray> levels = hazardStepLevels(it.key(), r.step);
        for (auto l = levels.constBegin(); l != levels.constEnd(); ++l)
        {
            // Each by its own holds, every one of them, as the step was reached.
            const quint32 holds = hazards.value(l.key()).holds;
            bool held = holds != 0, pressed = holds != 0;
            const Press p = r.press.value(l.key());
            for (int i = 0; i < kHolds; ++i)
            {
                if (!(holds & (1u << i)))
                    continue;
                held = held && r.held[i] && r.letGo[i] == letGoNow[i];
                pressed = pressed && (p.mask & (1u << i)) && p.gen[i] == r.letGo[i];
            }
            if (!held)
                continue;
            if (std::any_of(l.value().cbegin(), l.value().cend(), [](char ch) { return ch != 0; })
                && (r.spanCarry.contains(l.key()) || (p.cue == cue && pressed)))
                inSpan.insert(l.key());
        }
    }
    const QSet<quint32> ahead = cuesAhead();
    const QSet<quint32> stopped = cuesOfStoppedLists();
    // By the holds they wait for (H1: a list's spotters together).
    QMap<quint32, QStringList> standby, refused;
    QStringList moved;
    bool changed = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(order))
        {
            const bool live = m_burstGrant.contains(id) || inSpan.contains(id);
            const bool callNow = next.contains(id) && !live && !m_holdStates.value(id).cut;
            if (!callNow && !m_holdStates.contains(id))
                continue;
            HoldState &h = m_holdStates[id];
            if (callNow)
            {
                const quint32 cue = next.value(id);
                if (h.called && h.calledFor == cue)
                    continue;           // the same call, still standing
                /* The call moved to another cue before its own fired it (a
                   jump, a LOAD, the list stopped and GO'd again): a spotter
                   READY for it, still holding, stays READY. */
                if (h.called && h.refused == 0 && pressStands(id) && spotterDown(id))
                {
                    h.calledFor = cue;
                    m_press[id].cue = cue;
                    moved << hazards.value(id).name;
                    changed = true;
                    continue;
                }
                /* Its call back after a plain Stop of its list (the press
                   kept, board Q404): READY as it was. */
                if (pressStands(id) && m_press.value(id).cue == cue && spotterDown(id))
                {
                    h.called = true;
                    h.calledFor = cue;
                    h.refused = 0;
                    moved << hazards.value(id).name;
                    changed = true;
                    continue;
                }
                /* A new call: only a press from now on counts, each of its
                   spotters' (H1); each one down now is REFUSED until they
                   let go and press again. */
                h.called = true;
                h.calledFor = cue;
                h.refused = downOf(holdsOf(id));
                m_press.remove(id);
                if (h.refused != 0)
                    refused[h.refused] << hazards.value(id).name;
                else
                    standby[holdsOf(id)] << hazards.value(id).name;
                changed = true;
            }
            else if (h.called)
            {
                h.called = false;
                h.refused = 0;
                h.calledFor = ShowTree::invalidId();
                changed = true;
                // Its cue gone by without firing it: the press is spent.
                const quint32 pc = m_press.contains(id) ? m_press.value(id).cue : quint32(ShowTree::invalidId());
                if (!live && !ahead.contains(pc) && !stopped.contains(pc))
                    m_press.remove(id);
            }
        }
    }
    for (auto it = standby.constBegin(); it != standby.constEnd(); ++it)
    {
        const QString line = tr("Call: %1 spotter, standby — press and hold %2")
                                 .arg(it.value().join(QStringLiteral(", ")), holdsName(it.key()));
        logHazard(line);
        logBoard(line);
    }
    for (auto it = refused.constBegin(); it != refused.constEnd(); ++it)
    {
        const QString line = tr("Call: %1 spotter — %2 was down before the call — let go and press again")
                                 .arg(it.value().join(QStringLiteral(", ")), holdsName(it.key()));
        logHazard(line);
        logBoard(line);
    }
    if (!moved.isEmpty())
        logHazard(tr("%1 spotter still READY: the call moved to another cue").arg(moved.join(QStringLiteral(", "))));
    if (changed)
        emitHazardsChanged();
    updateBurstClocks();
}

OutputRuleKeeper::HoldCall OutputRuleKeeper::hazardHoldCall(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    auto it = m_holdStates.constFind(fixtureId);
    if (it == m_holdStates.constEnd() || !it.value().called)
        return NoCall;
    if (it.value().refused != 0)
        return CallRefused;
    return pressStands(fixtureId) && spotterDown(fixtureId) ? CallReady : CallStandby;
}

QList<quint32> OutputRuleKeeper::hazardsCalled() const
{
    QList<quint32> out;
    QMutexLocker locker(&m_hazardMutex);
    for (quint32 id : m_hazardOrder)
        if (m_holdStates.value(id).called)
            out << id;
    return out;
}

QString OutputRuleKeeper::hazardCallText(bool compact) const
{
    /* Each set of holds' calls said together, the Hazard hold's first,
       then each spotter's (board Q403 A): "press and hold the SL pyro
       phone"; a list of several by all of them (H1). A REFUSED one by the
       holds that were down at its call. */
    QMap<quint32, QStringList> standby, ready, refused;
    QHash<quint32, QStringList> inUse;
    {
        const QList<quint32> called = hazardsCalled();
        QHash<quint32, HoldCall> calls;
        for (quint32 id : called)
            calls.insert(id, hazardHoldCall(id));
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : called)
        {
            const Fixture *fx = m_doc->fixture(id);
            QString name = fx != nullptr ? fx->name() : tr("A hazard");
            // READY "fires with the GO": not one on a dry run.
            if (!compact && dryLocked(id))
                name = tr("%1 (dry run)").arg(name);
            const quint32 holds = holdsOf(id);
            switch (calls.value(id))
            {
                case CallStandby: standby[holds] << name; break;
                case CallReady: ready[holds] << name; break;
                case CallRefused: refused[m_holdStates.value(id).refused] << name; break;
                case NoCall: break;
            }
        }
        /* A hold held down for one hazard in its span cannot ready another
           of the same hold -- said so, not "let go", which would cut the
           one firing (safety review S4). Another spotter's is theirs. */
        for (auto r = refused.constBegin(); r != refused.constEnd(); ++r)
            for (quint32 id : m_hazardOrder)
                if (m_burstGrant.contains(id) && (downOf(holdsOf(id)) & r.key()))
                    inUse[r.key()] << m_hazards.value(id).name;
    }
    QList<quint32> holds;
    for (const QMap<quint32, QStringList> *m : { &refused, &standby, &ready })
        for (auto it = m->constBegin(); it != m->constEnd(); ++it)
            if (!holds.contains(it.key()))
                holds << it.key();
    std::sort(holds.begin(), holds.end());
    QStringList parts;
    for (quint32 hold : std::as_const(holds))
    {
        const QStringList rf = refused.value(hold), sb = standby.value(hold), rd = ready.value(hold);
        const QStringList use = inUse.value(hold);
        const QString what = holdsName(hold);
        const QString lead = what.at(0).toUpper() + what.mid(1);
        if (compact)
        {
            if (!rf.isEmpty() && !use.isEmpty())
                parts << tr("%1 REFUSED: hold in use").arg(rf.join(QStringLiteral(", ")));
            else if (!rf.isEmpty())
                parts << tr("%1 REFUSED: let go, press again").arg(rf.join(QStringLiteral(", ")));
            if (!sb.isEmpty())
                parts << tr("Call %1: STANDBY").arg(sb.join(QStringLiteral(", ")));
            if (!rd.isEmpty())
                parts << tr("%1 READY").arg(rd.join(QStringLiteral(", ")));
            continue;
        }
        if (!rf.isEmpty() && !use.isEmpty())
            parts << tr("Call: %1 spotter — %3 is in use for %2: %1 cannot be readied while it is held, "
                        "so the next GO skips %1")
                         .arg(rf.join(QStringLiteral(", ")), use.join(QStringLiteral(", ")), lead);
        else if (!rf.isEmpty())
            parts << tr("Call: %1 spotter — %2 was down before the call — let go and press again")
                         .arg(rf.join(QStringLiteral(", ")), what);
        if (!sb.isEmpty())
            parts << tr("Call: %1 spotter, standby — press and hold %2").arg(sb.join(QStringLiteral(", ")), what);
        if (!rd.isEmpty())
            parts << tr("%1 spotter READY — fires with the GO").arg(rd.join(QStringLiteral(", ")));
    }
    return parts.join(QStringLiteral(" · "));
}

bool OutputRuleKeeper::hazardCutBySpotter(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_holdStates.value(fixtureId).cut;
}

OutputRuleKeeper::CallLook OutputRuleKeeper::hazardCallLook(QStringList *names) const
{
    QHash<int, QStringList> by;
    for (quint32 id : hazards())
    {
        const Fixture *fx = m_doc->fixture(id);
        const QString name = fx != nullptr ? fx->name() : tr("A hazard");
        if (hazardCutBySpotter(id))
            by[LookCut] << name;
        switch (hazardHoldCall(id))
        {
            case CallStandby: by[LookStandby] << name; break;
            case CallReady: by[LookReady] << name; break;
            case CallRefused: by[LookRefused] << name; break;
            case NoCall: break;
        }
    }
    for (CallLook look : { LookRefused, LookCut, LookReady, LookStandby })
        if (by.contains(look))
        {
            if (names != nullptr)
                *names = by.value(look);
            return look;
        }
    if (names != nullptr)
        names->clear();
    return LookNone;
}

QString OutputRuleKeeper::callLookWord(CallLook look)
{
    switch (look)
    {
        case LookStandby: return tr("STANDBY");
        case LookReady: return tr("READY");
        case LookRefused: return tr("REFUSED");
        case LookCut: return tr("CUT");
        case LookNone: break;
    }
    return QString();
}

QStringList OutputRuleKeeper::hazardChipVariants() const
{
    QStringList out;
    const QString full = hazardChipText(true);
    if (full.isEmpty())
        return out;
    auto add = [&out](const QString &t) {
        if (!t.isEmpty() && !out.contains(t) && (out.isEmpty() || t.size() < out.last().size()))
            out << t;
    };
    add(full);
    // Without what the last cue skipped.
    QString state = full.section(QStringLiteral(" · "), 0, 0);
    const bool isOut = !hazardsOutNow().isEmpty();
    if (!isOut && hazardHeld() && anyHazardArmed() && !killPending() && !hazardsLockedOut() && !m_design.load(std::memory_order_acquire))
        state = tr("Hazards: %1").arg(tr("ARMED · HOLD DOWN"));
    QString noSkips = state;
    for (const QString &p : { firingAlertText(), hazardCallText(true), hazardCutText(true) })
        if (!p.isEmpty())
            noSkips += QStringLiteral(" · ") + p;
    add(noSkips);
    /* Fires for real, or dry in the show: the names may go, the words
       never do, whatever else is said. */
    if (const bool real = !hazardsWithAlert(FiringAlert::FiresForReal).isEmpty();
        real || !hazardsWithAlert(FiringAlert::DryInShow).isEmpty())
    {
        add(state + QStringLiteral(" · ") + firingAlertText());
        add(tr("Hazards: %1").arg(real ? tr("FIRES FOR REAL") : tr("DRY RUN")));
        return out;
    }
    // The one state that matters most, with its word.
    if (isOut)
        add(state);
    QStringList names;
    const CallLook look = hazardCallLook(&names);
    if (look != LookNone && !isOut)
    {
        add(tr("Hazards: %1 %2").arg(names.join(QStringLiteral(", ")), callLookWord(look)));
        add(tr("Hazards: %1").arg(callLookWord(look)));
    }
    else
        add(state);
    // Too narrow for the names: never without the word.
    if (isOut)
        add(tr("Hazards: %1").arg(tr("ACTIVE")));
    return out;
}

bool OutputRuleKeeper::hazardResumable(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    // Out while every one of its holds is held; resumable while one is not.
    const quint32 holds = holdsOf(fixtureId);
    bool all = holds != 0;
    for (int i = 0; i < kHolds; ++i)
        all = all && (!(holds & (1u << i)) || m_holds[i].held.load(std::memory_order_acquire));
    if (all)
        return false;
    return m_burstGrant.contains(fixtureId);
}

QString OutputRuleKeeper::hazardCutText(bool compact) const
{
    QStringList names, parts;
    for (quint32 id : hazards())
        if (hazardCutBySpotter(id))
            if (const Fixture *fx = m_doc->fixture(id))
            {
                // Cut at its Burst limit (board Q404 B): said as that.
                if (const uint limit = hazardCutAtLimit(id))
                    parts << (compact ? tr("%1 CUT at %2").arg(fx->name(), limitText(limit))
                                      : tr("%1 cut at its %2 limit — off until the next standby call")
                                            .arg(fx->name(), limitText(limit)));
                else
                    names << fx->name();
            }
    if (!names.isEmpty())
        parts.prepend(compact ? tr("%1 CUT").arg(names.join(QStringLiteral(", ")))
                              : tr("%1 cut by its spotter — stays off until the next standby call")
                                    .arg(names.join(QStringLiteral(", "))));
    return parts.join(QStringLiteral(" · "));
}

void OutputRuleKeeper::setRehearsing(bool on)
{
    if (m_rehearsing.exchange(on, std::memory_order_acq_rel) == on)
        return;
    if (on)
    {
        // As a Kill: disarmed, every grant and reach taken back, calls withdrawn.
        disarmHazards(tr("Rehearse"));
        revokeHazards();
        logHazard(tr("Parked: Rehearse (nothing arms, fires or calls a spotter until it ends)"));
    }
    else
        logHazard(tr("Rehearse over: hazards disarmed; arm them again on purpose"));
    scheduleHazardCall();
    emitHazardsChanged();
}

void OutputRuleKeeper::setHazardLockout(bool on)
{
    if (m_lockedOut.load(std::memory_order_acquire) == on)
        return;
    QSettings().setValue(QStringLiteral(SETTINGS_HAZARD_LOCKOUT), on);
    if (on)
    {
        // Every gate shut by it at once, then all of it taken back.
        m_lockedOut.store(true, std::memory_order_seq_cst);
        killHazards();
        logHazard(tr("Locked out: nothing arms, holds or fires until Hazard lockout is turned off here"));
    }
    else
    {
        disarmHazards(tr("the lockout ended"));
        // A hold down through it counts only once let go of.
        for (HoldLine &h : m_holds)
        {
            h.held.store(false, std::memory_order_release);
            if (h.down)
                h.needsRelease.store(true, std::memory_order_relaxed);
        }
        m_lockedOut.store(false, std::memory_order_seq_cst);
        logHazard(tr("Lockout off: hazards disarmed; arm them again on purpose"));
    }
    scheduleHazardCall();
    emitHazardsChanged();
}

void OutputRuleKeeper::setArmRefusal(const QString &why)
{
    QMutexLocker locker(&m_armRefusalMutex);
    m_armRefusal = why;
}

QString OutputRuleKeeper::armRefusal() const
{
    QMutexLocker locker(&m_armRefusalMutex);
    return m_armRefusal;
}

void OutputRuleKeeper::armHazards()
{
    if (m_rehearsing.load(std::memory_order_acquire))
    {
        logHazard(tr("Arm refused: Rehearse"));
        return;
    }
    if (m_lockedOut.load(std::memory_order_acquire))
    {
        logHazard(tr("Arm refused: hazards are locked out"));
        return;
    }
    if (const QString why = armRefusal(); !why.isEmpty())
    {
        logHazard(tr("Arm refused: %1").arg(why));
        return;
    }
    if (thread() == QThread::currentThread())
        checkHands();
    if (m_hazardArmed.exchange(true, std::memory_order_acq_rel))
        return;
    QStringList running;
    {
        QMutexLocker locker(&m_hazardMutex);
        // The Running ones on the Board operator's list (H1).
        for (quint32 id : std::as_const(m_hazardOrder))
            if (!m_hazards.value(id).burst && (m_hazards.value(id).holds & 1u))
                running << m_hazards.value(id).name;
    }
    logHazard(running.isEmpty() ? tr("Armed (no Running hazard in the show)")
                                : tr("Armed: %1 fire from the next cue that sets them")
                                      .arg(running.join(QStringLiteral(", "))));
    emitHazardsChanged();
}

bool OutputRuleKeeper::killPending() const
{
    return m_killsAsked.load(std::memory_order_seq_cst) != m_killsDone.load(std::memory_order_seq_cst);
}

void OutputRuleKeeper::finishInputKill()
{
    // Before killPending(): a Kill counted after that look queues its own.
    m_inputKillQueued.exchange(false, std::memory_order_seq_cst);
    if (m_shutDown || !killPending())
        return;                 // the slow path, or another Kill, finished it
    killHazards();
}

void OutputRuleKeeper::killHazards(const QString &from)
{
    // What the phones let go of before it, as they did (the log in order).
    finishPhoneWork();
    // Armed before the Kill: the input thread may have cleared the desk's already (N3).
    const bool wasArmed = m_armedAtKill.exchange(false, std::memory_order_acq_rel) || hazardsArmed();
    /* Every gate shut while the holds are let go (R1); a Kill the input
       thread takes meanwhile keeps them shut until its own finish (F4). */
    const quint32 asked = m_killsAsked.fetch_add(1, std::memory_order_seq_cst) + 1;
    // Counted first: no grant from a step reached before it (S2).
    m_killGen.fetch_add(1, std::memory_order_acq_rel);
    // The input thread may have closed it all already (HazardFastPath).
    m_hazardArmed.store(false, std::memory_order_release);
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.held.store(false, std::memory_order_release);
        // Every phone's arm too (H1): armed again only on purpose.
        h.armed.store(false, std::memory_order_release);
        h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        h.armPhone.store(0, std::memory_order_seq_cst);
        h.shown = false;
        /* A phone keeps saying it is held: its hold, still down, counts
           only once let go of (the desk's key sends only its changes). */
        if (i > 0 && h.down)
            h.needsRelease.store(true, std::memory_order_relaxed);
    }
    bool any = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        any = wasArmed || !m_hand.isEmpty() || !m_reach.isEmpty() || !m_burstGrant.isEmpty() || !m_runningGrant.isEmpty();
    }
    /* Counted again now every hold and arm is let go (F4): a step reached
       in between -- a stale "held" read -- grants nothing. */
    m_killGen.fetch_add(1, std::memory_order_acq_rel);
    revokeHazards();
    resetHoldCalls();
    /* Every hold and arm let go, every grant taken back: the gates may read
       their own state again -- unless another Kill came meanwhile (F4). */
    m_killsDone.store(asked, std::memory_order_seq_cst);
    /* One press, one line (N3): the input thread's Kill is finished at once
       and the desk's own path comes a frame later -- nothing left then. */
    const bool echo = !any && from.isEmpty() && m_killLogged.isValid() && m_killLogged.elapsed() < 2000;
    if (!echo)
    {
        if (from.isEmpty())
            logHazard(any ? tr("Kill: every hazard off, disarmed") : tr("Kill pressed (nothing was armed)"));
        else
            logHazard(any ? tr("Kill from %1: every hazard off, disarmed").arg(from)
                          : tr("Kill pressed on %1 (nothing was armed)").arg(from));
        m_killLogged.start();
    }
    emitHazardsChanged();
}

void OutputRuleKeeper::disarmHazards(const QString &why)
{
    bool armed = m_hazardArmed.exchange(false, std::memory_order_acq_rel);
    bool held = false;
    for (HoldLine &h : m_holds)
    {
        // A phone's arm too (H1): armed again only on purpose.
        armed = h.armed.exchange(false, std::memory_order_acq_rel) || armed;
        h.armLease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        h.armPhone.store(0, std::memory_order_seq_cst);
        const bool was = h.held.exchange(false, std::memory_order_acq_rel) || h.shown;
        // Still down on the device: it must be let go of and pressed again.
        if (was)
            h.needsRelease.store(true, std::memory_order_relaxed);
        held = held || was;
    }
    bool granted = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        granted = !m_burstGrant.isEmpty() || !m_runningGrant.isEmpty() || !m_reach.isEmpty() || !m_hand.isEmpty();
        m_hand.clear();
        retakeDeskLocked();
        m_reach.clear();
        m_granting.clear();
        m_burstGrant.clear();
        m_runningGrant.clear();
    }
    m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
    m_handStep.fetch_add(1, std::memory_order_acq_rel);
    // The hold no longer matters: the next standby call starts afresh.
    resetHoldCalls();
    if (!armed && !held && !granted)
        return;
    if (thread() != QThread::currentThread())
    {
        QMetaObject::invokeMethod(this, [this, why]() {
            for (HoldLine &h : m_holds)
                h.shown = false;
            applyHazards();
            logHazardOutputs(why);
            logHazard(tr("Disarmed: %1").arg(why));
            emitHazardsChanged();
        }, Qt::QueuedConnection);
        return;
    }
    for (HoldLine &h : m_holds)
        h.shown = false;
    updateHandClock();
    applyHazards();
    logHazardOutputs(why);
    logHazard(tr("Disarmed: %1").arg(why));
    emitHazardsChanged();
}

void OutputRuleKeeper::revokeHazards()
{
    m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
    m_handStep.fetch_add(1, std::memory_order_acq_rel);
    resetHoldCalls();
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_reach.isEmpty() && m_burstGrant.isEmpty() && m_runningGrant.isEmpty() && m_hand.isEmpty())
            return;
        m_hand.clear();
        retakeDeskLocked();
        m_reach.clear();
        m_granting.clear();
        m_burstGrant.clear();
        m_runningGrant.clear();
    }
    if (thread() != QThread::currentThread())
    {
        QMetaObject::invokeMethod(this, [this]() {
            applyHazards();
            logHazardOutputs(tr("taken back"));
            emitHazardsChanged();
        }, Qt::QueuedConnection);
        return;
    }
    updateHandClock();
    applyHazards();
    logHazardOutputs(tr("taken back"));
    emitHazardsChanged();
}

void OutputRuleKeeper::setHazardControls(quint32 holdUniverse, quint32 holdChannel,
                                         quint32 killUniverse, quint32 killChannel)
{
    const quint64 hold = holdUniverse == UINT_MAX ? HazardFastPath::kNone
                                                  : HazardFastPath::key(holdUniverse, holdChannel);
    if (m_fast->holdKey.exchange(hold) != hold)
        m_fast->forgetDevice();
    m_fast->killKey.store(killUniverse == UINT_MAX ? HazardFastPath::kNone
                                                   : HazardFastPath::key(killUniverse, killChannel));
}

void OutputRuleKeeper::watchChaser(Chaser *chaser)
{
    if (chaser == nullptr || m_watched.contains(chaser->id()))
        return;
    m_watched.insert(chaser->id());
    const quint32 id = chaser->id();
    // On the thread the step comes on (the MasterTimer's): closed at once.
    // The chaser's own signals: it is alive while they come.
    m_chaserConnections << connect(chaser, &Chaser::currentStepChanged, this,
                                   [this, chaser](int step) { hazardStepReached(chaser, step); }, Qt::DirectConnection);
    m_chaserConnections << connect(chaser, QOverload<quint32>::of(&Function::stopped), this,
                                   [this, chaser](quint32) { hazardStepReached(chaser, -1); }, Qt::DirectConnection);
    connect(chaser, &QObject::destroyed, this, [this, id]() { m_watched.remove(id); });
}

void HazardFastPath::detach()
{
    // seq_cst both: the other half of feed()'s handshake (R3, see there).
    m_alive.store(false, std::memory_order_seq_cst);
    while (m_users.load(std::memory_order_seq_cst) != 0)
        QThread::yieldCurrentThread();
    holdKey.store(kNone);
    killKey.store(kNone);
}

void OutputRuleKeeper::shutdownHazards()
{
    if (m_shutDown)
        return;
    m_shutDown = true;
    // No feed from an input thread reaches our flags after this.
    if (m_fast != nullptr)
        m_fast->detach();
    // No list's step or stop reaches us.
    for (const QMetaObject::Connection &c : std::as_const(m_chaserConnections))
        disconnect(c);
    m_chaserConnections.clear();
    // The fire layers' faders closed for good (they point at our gates),
    // then let go of.
    {
        QMutexLocker apply(&m_hazardApplyMutex);
        for (const std::unique_ptr<GateSet> &g : m_gateSets)
        {
            g->layer->setGate(closedFaderGate());
            g->layer->clear();
        }
    }
    if (m_leaseTimer != nullptr)
        m_leaseTimer->stop();
}

void OutputRuleKeeper::hazardStepReached(Chaser *chaser, int step)
{
    const quint32 chaserId = chaser->id();
    {
        QMutexLocker locker(&m_hazardMutex);
        if (!m_hazardOrder.isEmpty() && m_runLists.contains(chaserId))
            scheduleHazardPicture();
    }
    // Design, Rehearse, or locked out: nothing is reached or granted.
    if (noRunFires())
        return;
    Reach r;
    r.step = step;
    /* The let-go count first, then the Hold (safety re-review S-a): a
       let-go stores the Hold up before it counts, so one between the two
       reads is either seen as up or counted -- never held with the new
       count. */
    // The Kill count first of all (S2): a Kill after it is seen as one.
    r.killGen = m_killGen.load(std::memory_order_acquire);
    for (int i = 0; i < kHolds; ++i)
        r.letGo[i] = m_holds[i].letGoGen.load(std::memory_order_acquire);
    if (s_testBetweenHoldReads)
        s_testBetweenHoldReads();
    for (int i = 0; i < kHolds; ++i)
        r.held[i] = m_holds[i].held.load(std::memory_order_acquire);
    // Each arm (H1): the Board operator's is the desk's, the rest phones'.
    r.armed[0] = m_hazardArmed.load(std::memory_order_acquire);
    for (int i = 1; i < kHolds; ++i)
        r.armed[i] = m_holds[i].armed.load(std::memory_order_acquire);
    r.blind = m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->outputInhibited();
    bool close = false;
    bool grant = true;
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_hazardOrder.isEmpty())
            return;
        /* Granted per step, by the Run's stamp (fourth review R1/R2): a
           show list's step that ShowControl's GO, Back, jump or Sub GO
           brought, or that the list went on to by itself after one. A step
           from anywhere else -- a VC button, the programmer's step, a web
           start, the startup function, the editor's Test -- is no run. */
        Chaser *holder = m_runLists.value(chaserId, nullptr);
        /* Stamped at the step itself; sub-cues need both (fifth review 1):
           their cue's list still the Run's, and this sub step brought by that
           list's runner (Sub GO, a jump, the cue's first) or gone on to by
           itself after one -- never a start or a step of their own. */
        const bool run = step >= 0 && holder != nullptr && chaser->stepRunStamped(step)
                         && (holder == chaser || holder->runStamped());
        auto was = m_reach.constFind(chaserId);
        const bool had = was != m_reach.constEnd() || m_granting.contains(chaserId);
        if (!run)
        {
            /* Not a run's (R4): no reach, nothing closed and no grant asked
               -- an effect chase stepping every 60 ms never touches the fire
               layers -- unless this list had a run's step, whose grant this
               step ends. */
            if (!had)
            {
                if (step < 0 || m_unrunPending.contains(chaserId))
                    return;
                m_unrunPending.insert(chaserId);
                grant = false;
            }
            else
            {
                m_reach.remove(chaserId);
                close = true;
            }
        }
        else
        {
            /* A step that is no new step (a VC cue list's crossfade ending
               says the same step again, N5): no new reach -- a skipped flame
               never fires late. */
            if (was != m_reach.constEnd() && was.value().step == step)
                return;
            /* Every step of a list that has a reach closes the grants (N6): a
               grant worked out for the step before never opens under this one. */
            close = had;
            /* Whom the Hold counts for, as reached (safety review B1): each
               press for its own cue, and the span only if this list's step
               before was granted it -- a step whose grant never came (an
               auto-follow at once, a double GO) carries nothing on. */
            r.press = m_press;
            if (was != m_reach.constEnd() && was.value().decided)
                r.spanCarry = was.value().granted;
            r.serial = ++m_reachSerial;
            m_reach.insert(chaserId, r);
        }
    }
    // What this list granted closes now, before its next cue writes.
    if (close)
        m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
    const Qt::ConnectionType how = thread() == QThread::currentThread() ? Qt::DirectConnection : Qt::QueuedConnection;
    if (grant)
        QMetaObject::invokeMethod(this, [this, chaserId]() { grantHazards(chaserId); }, how);
    else
        QMetaObject::invokeMethod(this, [this, chaserId]() { noteUnrunStep(chaserId); }, how);
}

void OutputRuleKeeper::refreshRunLists()
{
    QHash<quint32, Chaser *> lists;
    if (ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                if (l.looks)
                    continue;
                Chaser *own = qobject_cast<Chaser *>(m_doc->function(l.chaser));
                if (own == nullptr)
                    continue;
                Chaser *holder = own;
                if (l.isSubCues())
                {
                    const ShowTree::CueList *parent = st->listOfCue(l.subOf);
                    holder = parent != nullptr ? qobject_cast<Chaser *>(m_doc->function(parent->chaser)) : nullptr;
                }
                if (holder != nullptr)
                    lists.insert(own->id(), holder);
            }
    QMutexLocker locker(&m_hazardMutex);
    m_runLists = lists;
}

void OutputRuleKeeper::noteUnrunStep(quint32 chaserId)
{
    QHash<quint32, Hazard> hazards;
    QList<quint32> order;
    {
        QMutexLocker locker(&m_hazardMutex);
        m_unrunPending.remove(chaserId);
        hazards = m_hazards;
        order = m_hazardOrder;
    }
    Chaser *c = qobject_cast<Chaser *>(m_doc->function(chaserId));
    if (c == nullptr || !c->isRunning())
        return;
    const QHash<quint32, QByteArray> levels = hazardStepLevels(chaserId, c->currentStepIndex());
    QList<quint32> skipped;
    for (quint32 id : std::as_const(order))
    {
        if (hazards.value(id).parked)
            continue;
        const QByteArray v = levels.value(id);
        if (std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
            skipped << id;
    }
    if (skipped.isEmpty())
        return;                 // the step sets no hazard: nothing to say
    QHash<quint32, int> why;
    for (quint32 id : std::as_const(skipped))
        why.insert(id, 2);
    scheduleHazardCall();
    if (skipped == m_hazardsSkipped && why == m_hazardSkippedBurst)
        return;
    m_hazardsSkipped = skipped;
    m_hazardSkippedBurst = why;
    m_hazardSkippedSaid.clear();
    for (quint32 id : std::as_const(skipped))
        m_hazardSkippedSaid.insert(id, skippedWhyText(2, c->stepCue(c->currentStepIndex())));
    for (quint32 id : std::as_const(skipped))
    {
        logHazard(tr("%1 held: not fired from Run").arg(hazards.value(id).name));
        m_sentToday->skipped(id, tr("not fired from Run"));
    }
    emitMachineryChanged();
    emitHazardsChanged();
}

uint OutputRuleKeeper::stepFadeMs(const Chaser *c, int step) const
{
    Chaser *ch = const_cast<Chaser *>(c);
    if (ch == nullptr || step < 0)
        return 0;
    ChaserStep *cs = ch->stepAt(step);
    if (cs == nullptr)
        return 0;
    uint ms = 0;
    switch (ch->fadeInMode())
    {
        case Chaser::Common:
            ms = ch->fadeInSpeed();
            break;
        case Chaser::PerStep:
            ms = cs->fadeIn;
            break;
        default:
            if (const Function *f = m_doc->function(cs->fid))
                ms = f->fadeInSpeed();
            break;
    }
    // Infinite (held for a manual move): no fade, at the level at once.
    return ms == Function::infiniteSpeed() ? 0 : ms;
}

QHash<quint32, QByteArray> OutputRuleKeeper::hazardStepLevels(quint32 chaserId, int step) const
{
    QHash<quint32, QByteArray> levels;
    Chaser *c = qobject_cast<Chaser *>(m_doc->function(chaserId));
    if (c == nullptr || step < 0)
        return levels;
    // A Show Tree list: its cue as it plays (tracked, included, its own).
    if (ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                if (l.looks || l.chaser != chaserId)
                    continue;
                // A sub-cue chase's step 0 is the cue's own look (0.7).
                const quint32 cueId = cueOfStep(chaserId, step);
                return cueId != ShowTree::invalidId() ? st->cueLevels(cueId) : levels;
            }
    // Any other list: its step's scene, or the scenes of its collection.
    ChaserStep *cs = c->stepAt(step);
    if (cs == nullptr)
        return levels;
    QList<quint32> fids { cs->fid };
    for (int i = 0; i < fids.size() && i < 64; ++i)
    {
        Function *f = m_doc->function(fids.at(i));
        if (const Collection *coll = qobject_cast<const Collection *>(f))
            fids << coll->functions();
        else if (const Scene *sc = qobject_cast<const Scene *>(f))
        {
            const QList<SceneValue> vals = (cs->fid == sc->id() && !cs->values.isEmpty()) ? cs->values : sc->values();
            for (const SceneValue &v : vals)
            {
                const Fixture *fx = m_doc->fixture(v.fxi);
                if (fx == nullptr || v.channel >= fx->channels())
                    continue;
                QByteArray &b = levels[v.fxi];
                if (b.size() != int(fx->channels()))
                    b = QByteArray(int(fx->channels()), 0);
                b[int(v.channel)] = char(qMax(uchar(b.at(int(v.channel))), v.value));
            }
        }
    }
    return levels;
}

void OutputRuleKeeper::grantHazards(quint32 stepped)
{
    /* A phone's lease that ran out before this grant is a let-go first
       (safety review N1): the step counts it, so the log, the Run tab and
       the phone never say a burst fired that the output keeps shut. */
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        const bool armed = m_holds[i].armed.load(std::memory_order_acquire);
        if (!m_holds[i].down && !armed)
            continue;
        const qint64 hold = m_holds[i].lease.load(std::memory_order_acquire);
        const qint64 arm = m_holds[i].armLease.load(std::memory_order_acquire);
        const qint64 now = FaderGate::nowMs();
        if ((m_holds[i].down && (hold <= FaderGate::kLeaseLapsed || now >= hold))
            || (armed && (arm <= FaderGate::kLeaseLapsed || now >= arm)))
        {
            checkLeases();
            break;
        }
    }
    const quint32 epoch = m_hazardStep.load(std::memory_order_acquire);
    const quint32 killNow = m_killGen.load(std::memory_order_acquire);
    QHash<quint32, Reach> reach;
    QHash<quint32, Hazard> hazards;
    QList<quint32> order;
    QSet<quint32> cutNow;
    QSet<quint32> deskOff;                      // held off by the desk
    QHash<quint32, quint32> deskOffSerial;      // or let go of since this step
    {
        QMutexLocker locker(&m_hazardMutex);
        deskOff = m_deskOff;
        deskOffSerial = m_deskOffSerial;
        reach = m_reach;
        hazards = m_hazards;
        order = m_hazardOrder;
        for (auto it = m_holdStates.constBegin(); it != m_holdStates.constEnd(); ++it)
            if (it.value().cut)
                cutNow.insert(it.key());
    }
    const QSet<quint32> ahead = cuesAhead();
    const QSet<quint32> stopped = cuesOfStoppedLists();
    /* Each Burst a current step sets (its span goes on), and the cue
       that fires each one granted (board Q402 A). */
    QSet<quint32> setNow;
    QHash<quint32, quint32> burstCue;
    QHash<quint32, QSet<quint32>> grantedBy, reachedSets;
    QHash<quint32, quint32> reachedCues;          // list -> the cue its current step plays
    quint32 letGoNow[kHolds];
    for (int i = 0; i < kHolds; ++i)
        letGoNow[i] = m_holds[i].letGoGen.load(std::memory_order_acquire);
    QHash<quint32, QByteArray> burst, running;
    QHash<quint32, uint> runningMs;
    QSet<quint32> granting;
    QList<quint32> skipped;
    QHash<quint32, int> skippedWhy;
    QHash<quint32, QString> said;
    for (auto it = reach.constBegin(); it != reach.constEnd(); ++it)
    {
        Chaser *c = qobject_cast<Chaser *>(m_doc->function(it.key()));
        // Only while that step is current.
        if (c == nullptr || !c->isRunning() || c->currentStepIndex() != it.value().step)
            continue;
        /* Reached before a Kill (the input thread's, its grant queued
           behind it -- safety re-review S2): it grants nothing, whatever a
           phone still said then. */
        if (it.value().killGen != killNow)
            continue;
        /* Only a run's step is reached at all (N1, R1): hazardStepReached()
           records none for any other route. */
        const bool run = true;
        const uint fade = stepFadeMs(c, it.value().step);
        const quint32 cue = cueOfStep(it.key(), it.value().step);
        reachedCues.insert(it.key(), cue);
        const QHash<quint32, QByteArray> levels = hazardStepLevels(it.key(), it.value().step);
        for (quint32 id : std::as_const(order))
        {
            const Hazard &h = hazards[id];
            const QByteArray v = levels.value(id);
            bool any = false;
            for (char ch : v)
                any = any || ch != 0;
            if (!any)
                continue;           // the cue sets it to 0, or not at all: 0
            if (h.burst)
            {
                setNow.insert(id);
                reachedSets[it.key()].insert(id);
            }
            /* A Burst (board Q402 A, safety review B1/S1): held as it was
               reached, by a press after the call for this very cue -- or
               granted by this list's step before (its span) -- with no
               let-go since, and not cut by its spotter. Worked out once,
               by the step's first grant; after that it keeps its answer. */
            const Reach &r = it.value();
            bool counted = false;
            bool letGoSince = false;
            bool allHeld = h.holds != 0;
            if (h.burst && !cutNow.contains(id))
            {
                if (r.decided)
                    counted = r.granted.contains(id);
                else
                {
                    /* By its own holds -- every spotter on its list (board
                       Q403 A, H1): held as reached, no let-go of any of
                       them since, and each one's press made for this cue
                       under the let-go count the step was reached with. */
                    bool pressed = h.holds != 0;
                    const Press p = r.press.value(id);
                    for (int i = 0; i < kHolds; ++i)
                    {
                        if (!(h.holds & (1u << i)))
                            continue;
                        letGoSince = letGoSince || r.letGo[i] != letGoNow[i];
                        allHeld = allHeld && r.held[i];
                        pressed = pressed && (p.mask & (1u << i)) && p.gen[i] == r.letGo[i];
                    }
                    counted = allHeld && !letGoSince
                              && (r.spanCarry.contains(id) || (p.cue == cue && pressed));
                }
            }
            // A Running one: every spotter on its list armed as reached (H1).
            bool allArmed = h.holds != 0;
            for (int i = 0; i < kHolds; ++i)
                allArmed = allArmed && (!(h.holds & (1u << i)) || r.armed[i]);
            /* And one its spotters must hold: each hold down as the step was
               reached, and not let go of since, by the step's own count. */
            bool keptHeld = true;
            if (h.mustHold)
                for (int i = 0; i < kHolds; ++i)
                    keptHeld = keptHeld && (!(h.holds & (1u << i)) || (r.held[i] && r.letGo[i] == letGoNow[i]));
            /* Turned off on the Simple Desk: off while it holds it, and
               after, until a step reached later fires it. */
            const auto offAt = deskOffSerial.constFind(id);
            const bool byDesk = deskOff.contains(id)
                                || (offAt != deskOffSerial.constEnd() && r.serial <= offAt.value());
            const bool let = run && !r.blind && !h.parked && !byDesk && (h.burst ? counted : allArmed && keptHeld);
            if (!let)
            {
                // Cut by its spotter: said as that, not as a skip.
                if (it.key() == stepped && !h.parked && !byDesk && !skipped.contains(id) && !(h.burst && cutNow.contains(id))
                    && !r.decided)
                {
                    skipped << id;
                    const int why = !run ? 2 : h.burst ? (allHeld && !letGoSince ? 3 : 0) : allArmed ? 4 : 1;
                    skippedWhy.insert(id, why);
                    // Whose part was missing as the cue was reached: they may hold a moment later.
                    QList<quint32> missing;
                    for (int i = 0; i < kHolds; ++i)
                        if ((h.holds & (1u << i))
                            && (why == 3 || (why == 1 ? !r.armed[i] : !r.held[i] || r.letGo[i] != letGoNow[i])))
                            missing << spotterOfHold(i);
                    said.insert(id, skippedWhyText(why, c->stepCue(r.step), missing));
                }
                continue;
            }
            if (h.burst)
            {
                grantedBy[it.key()].insert(id);
                if (!burstCue.contains(id))
                    burstCue.insert(id, cue);
            }
            if (!h.burst)
                runningMs.insert(id, fade);
            QHash<quint32, QByteArray> &into = h.burst ? burst : running;
            QByteArray &b = into[id];
            if (b.size() != v.size())
                b = QByteArray(v.size(), 0);
            for (int i = 0; i < v.size(); ++i)
                b[i] = char(qMax(uchar(b.at(i)), uchar(v.at(i))));
            granting.insert(it.key());
        }
    }
    if (s_testMidGrant)
        s_testMidGrant();
    /* A Running hazard armed at the step before that this one sets lower
       or not at all: it fades down with this step (N7), not cut -- a Kill,
       a stop or a loss still cut it (the gate). */
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_runningGrant.constBegin(); it != m_runningGrant.constEnd(); ++it)
        {
            if (running.contains(it.key()) || !hazards.contains(it.key()) || hazards.value(it.key()).parked
                || deskOff.contains(it.key()))
                continue;
            // Every arm it needs still on (H1; the grant itself is closed now).
            const quint32 holds = hazards.value(it.key()).holds;
            bool armedNow = holds != 0;
            for (int i = 0; i < kHolds; ++i)
                if (holds & (1u << i))
                    armedNow = armedNow && (i == 0 ? m_hazardArmed : m_holds[i].armed).load(std::memory_order_acquire)
                               && (!hazards.value(it.key()).mustHold || m_holds[i].held.load(std::memory_order_acquire));
            if (!armedNow)
                continue;
            uint ms = 0;
            if (stepped != Function::invalidId())
                if (Chaser *c = qobject_cast<Chaser *>(m_doc->function(stepped)))
                    if (reach.contains(stepped))
                        ms = stepFadeMs(c, reach.value(stepped).step);
            if (ms == 0)
                continue;
            running.insert(it.key(), QByteArray(it.value().size(), 0));
            runningMs.insert(it.key(), ms);
        }
        // Each Running grant fades from what the one before laid.
        QHash<quint32, QByteArray> from;
        for (auto it = running.constBegin(); it != running.constEnd(); ++it)
            from.insert(it.key(), m_runningGrant.value(it.key(), QByteArray(it.value().size(), 0)));
        m_runningFrom = from;
        m_runningFadeMs = runningMs;
        /* The spans (board Q402 A): a Burst granted keeps its Hold counted
           for as long as a current step sets it -- tracking on included;
           one whose cue no longer sets it is over, cut or not. A press for
           a call whose cue is still to come stays counted. */
        // Each current step's answer, kept for its later grants and its next step.
        for (auto it = reachedCues.constBegin(); it != reachedCues.constEnd(); ++it)
        {
            auto r = m_reach.find(it.key());
            if (r == m_reach.end() || r.value().serial != reach.value(it.key()).serial)
                continue;
            r.value().decided = true;
            r.value().granted = grantedBy.value(it.key());
        }
        for (auto it = burst.constBegin(); it != burst.constEnd(); ++it)
        {
            HoldState &h = m_holdStates[it.key()];
            if (!m_burstGrant.contains(it.key()) || h.spanCue == ShowTree::invalidId())
                h.spanCue = burstCue.value(it.key(), ShowTree::invalidId());
        }
        /* A press is spent once its cue is reached (fired or not); one whose
           call is gone and whose cue is no longer to come is dropped. */
        for (auto it = m_press.begin(); it != m_press.end();)
        {
            const quint32 pc = it.value().cue;
            bool reached = false;
            for (auto c = reachedCues.constBegin(); c != reachedCues.constEnd(); ++c)
                reached = reached || (c.value() == pc && reachedSets.value(c.key()).contains(it.key()));
            if (reached || (!m_holdStates.value(it.key()).called && !ahead.contains(pc) && !stopped.contains(pc)))
                it = m_press.erase(it);
            else
                ++it;
        }
        for (auto it = m_holdStates.begin(); it != m_holdStates.end(); ++it)
        {
            HoldState &h = it.value();
            if (h.cut && !setNow.contains(it.key()))
            {
                h.cut = false;
                h.cutLimit = 0;
            }
            if (!burst.contains(it.key()) && !h.cut)
                h.spanCue = ShowTree::invalidId();
        }
        m_burstGrant = burst;
        m_runningGrant = running;
        m_granting = granting;
    }
    applyHazards();
    // Open only if no step, Kill or stop came meanwhile.
    m_hazardGrant.store(epoch, std::memory_order_release);
    for (quint32 id : std::as_const(skipped))
    {
        const int why = skippedWhy.value(id);
        m_sentToday->skipped(id, why == 2 ? tr("not fired from Run")
                                 : why == 4 ? tr("armed, but not held")
                                 : why == 0 ? tr("not held")
                                 : why == 3 ? tr("%1 not pressed after its standby call").arg(holdsName(hazards.value(id).holds))
                                            : tr("not armed"));
        logHazard(skippedWhy.value(id) == 2 ? tr("%1 held: not fired from Run").arg(hazards.value(id).name)
                  : skippedWhy.value(id) == 4 ? tr("%1 skipped: armed, but not held").arg(hazards.value(id).name)
                  : skippedWhy.value(id) == 0 ? tr("%1 skipped: not held").arg(hazards.value(id).name)
                  : skippedWhy.value(id) == 3 ? tr("%1 skipped: %2 not pressed after its standby call")
                                                    .arg(hazards.value(id).name, holdsName(hazards.value(id).holds))
                                              : tr("%1 skipped: not armed").arg(hazards.value(id).name));
    }
    if (stepped != Function::invalidId() && (skipped != m_hazardsSkipped || skippedWhy != m_hazardSkippedBurst))
    {
        m_hazardsSkipped = skipped;
        m_hazardSkippedBurst = skippedWhy;
        emitMachineryChanged();
    }
    if (stepped != Function::invalidId())
        m_hazardSkippedSaid = said;
    logHazardOutputs(tr("cue reached"), true);
    // The next cue's call, now that this step is in.
    updateHazardCall();
    emitHazardsChanged();
}

QString OutputRuleKeeper::skippedWhyText(int why, const QString &cue, const QList<quint32> &missing) const
{
    const QString lead = cue.isEmpty() ? tr("Didn't fire in this cue") : tr("Didn't fire in cue %1").arg(cue);
    if (why == 2)
        return tr("%1: a GO on Run fires it").arg(lead);
    const QString who = spotterNames(missing);
    QString what;
    if (missing.isEmpty() || (missing.size() == 1 && missing.first() == kNoSpotter))
        what = why == 1 ? tr("nobody had armed it") : tr("nobody was holding");
    else if (why == 1)
        what = tr("%1 hadn't armed it").arg(who);
    else if (why == 3)
        what = tr("%1 pressed before the call").arg(who);
    else
        what = missing.size() == 1 ? tr("%1 wasn't holding").arg(who) : tr("%1 weren't holding").arg(who);
    return tr("%1: %2").arg(lead, what);
}

QString OutputRuleKeeper::hazardSkippedText() const
{
    QStringList notHeld, notRun, late;
    QMap<QString, QStringList> notArmed;        // by the named spotters who have not
    QMap<QString, QStringList> notCalled;       // by the hold that was not pressed
    for (quint32 id : m_hazardsSkipped)
    {
        const Fixture *fx = m_doc->fixture(id);
        const QString name = fx != nullptr ? fx->name() : tr("A hazard");
        const int why = m_hazardSkippedBurst.value(id);
        if (why == 3)
            notCalled[holdNameFor(id)] << name;
        else if (why == 2 || why == 0 || why == 4)
            (why == 2 ? notRun : notHeld) << name;
        /* A Running one: armed since, it still stays off in the cue it missed.
           "ARMED · skipped, not armed" said both at once (the owner's first
           test with a phone, 2026-12-23). */
        else if (armedFor(id))
            late << name;
        else
        {
            QList<quint32> missing;
            const QList<quint32> list = spottersNow(id);
            for (quint32 s : list)
                if (!isSpotterArmed(s))
                    missing << s;
            const bool desk = list == QList<quint32>({ kBoardOperator });
            notArmed[desk ? QString() : spotterNames(missing)] << name;
        }
    }
    QStringList parts;
    if (!notRun.isEmpty())
        parts << tr("%1 skipped — fire it from Run").arg(notRun.join(QStringLiteral(", ")));
    if (!notHeld.isEmpty())
        parts << tr("%1 skipped — not held").arg(notHeld.join(QStringLiteral(", ")));
    for (auto it = notCalled.constBegin(); it != notCalled.constEnd(); ++it)
        parts << tr("%1 skipped — %2 not pressed after its standby call")
                     .arg(it.value().join(QStringLiteral(", ")), it.key());
    if (!late.isEmpty())
        parts << tr("%1 missed this cue (armed late)").arg(late.join(QStringLiteral(", ")));
    for (auto it = notArmed.constBegin(); it != notArmed.constEnd(); ++it)
        parts << (it.key().isEmpty() ? tr("%1 skipped — not armed").arg(it.value().join(QStringLiteral(", ")))
                                     : tr("%1 skipped — %2 not armed").arg(it.value().join(QStringLiteral(", ")), it.key()));
    return parts.join(QStringLiteral(" · "));
}

OutputRuleKeeper::HazardState OutputRuleKeeper::hazardState() const
{
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_hazardOrder.isEmpty())
            return NoHazards;
    }
    /* Held: a hold down that some hazard needs (a Burst, or one its spotters
       must hold). For one armed once it does nothing, so its
       spotter holding never reads HELD. */
    quint32 burstHolds = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : m_hazardOrder)
            if (m_hazards.value(id).burst || m_hazards.value(id).mustHold)
                burstHolds |= holdsOf(id);
    }
    for (int i = 0; i < kHolds; ++i)
        if ((burstHolds & (1u << i)) && m_holds[i].held.load(std::memory_order_acquire))
            return HazardsHeld;
    return anyHazardArmed() ? HazardsArmed : HazardsDisarmed;
}

QStringList OutputRuleKeeper::hazardsOutNow() const
{
    QStringList names;
    for (quint32 id : hazards())
        if (hazardLive(id))
            if (const Fixture *fx = m_doc->fixture(id))
                names << fx->name();
    return names;
}

QString OutputRuleKeeper::hazardChipText(bool compact) const
{
    QString state;
    switch (hazardState())
    {
        case NoHazards:
            return QString();
        case HazardsHeld:
            state = anyHazardArmed() ? tr("ARMED · HOLD DOWN") : tr("HOLD DOWN");
            break;
        case HazardsArmed:
            state = tr("ARMED");
            break;
        case HazardsDisarmed:
            state = tr("SAFE");
            break;
    }
    // Coming out now: said before anything else, and by name.
    const QStringList out = hazardsOutNow();
    if (!out.isEmpty())
        state = tr("%1 ACTIVE").arg(out.join(QStringLiteral(", ")));
    // A Kill taken, not yet finished: every hazard shut, said (F2).
    if (killPending())
        state = tr("KILL PENDING");
    if (hazardsLockedOut())
        return tr("Hazards: %1").arg(tr("LOCKED OUT"));
    // Design: nothing fires, whatever is armed or held for the run to come.
    if (m_design.load(std::memory_order_acquire) && !killPending() && hazardsLive().isEmpty())
        return tr("Hazards: %1").arg(hazardState() == HazardsDisarmed ? tr("SAFE (Design)")
                                                                      : tr("SAFE (Design) · %1").arg(state));
    const QString call = hazardCallText(compact);
    QStringList parts;
    /* SAFE only while nothing is armed, held or called: with one of two
       armed it is whom it waits for, with a call the call. */
    QList<quint32> waiting;
    if (state == tr("SAFE") && hazardsArmed())
        for (quint32 id : hazards())
        {
            if (isBurstHazard(id) || isParkedHazard(id))
                continue;
            const QList<quint32> list = spottersNow(id);
            if (std::any_of(list.cbegin(), list.cend(), [this](quint32 s) { return isSpotterArmed(s); }))
                for (quint32 s : list)
                    if (!isSpotterArmed(s) && !waiting.contains(s))
                        waiting << s;
        }
    if (!waiting.isEmpty())
        parts << tr("waiting for %1").arg(spotterNames(waiting));
    else if (state != tr("SAFE") || call.isEmpty())
        parts << state;
    // What a GO will really do, before anything that follows a cue.
    for (const QString &t : { killPending() ? QString() : firingAlertText(), call, hazardCutText(compact), hazardSkippedText() })
        if (!t.isEmpty())
            parts << t;
    return tr("Hazards: %1").arg(parts.join(QStringLiteral(" · ")));
}

void OutputRuleKeeper::noteHandOnHazard(quint32 fixtureId)
{
    bool burst = true;
    QString name;
    {
        QMutexLocker locker(&m_hazardMutex);
        auto it = m_hazards.constFind(fixtureId);
        if (it == m_hazards.constEnd())
            return;
        burst = it.value().burst;
        name = it.value().name;
    }
    const qint64 now = SteadyClock::ms();
    if (now - m_handSaidAt.value(fixtureId, 0) < 5000)
        return;
    m_handSaidAt.insert(fixtureId, now);
    emit handHeldOnHazard(burst
        ? tr("%1 is a hazard (Burst): a slider never drives it from here. Only a cue fires it, at the "
             "cue's level, while the spotter holds Hazard hold.").arg(name)
        : tr("%1 is a hazard (Running): a slider never drives it from here. Only a cue fires it, at "
             "the cue's level, once the spotter has armed it (Hazard arm).").arg(name));
}

QList<quint32> OutputRuleKeeper::hazardsCued() const
{
    QSet<quint32> hazards;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : m_hazardOrder)
            hazards.insert(id);
    }
    if (hazards.isEmpty())
        return QList<quint32>();
    QSet<quint32> cued;
    for (Function *f : m_doc->functions())
    {
        const Scene *sc = qobject_cast<const Scene *>(f);
        if (sc == nullptr)
            continue;
        for (const SceneValue &v : sc->values())
            if (v.value > 0 && hazards.contains(v.fxi))
                cued.insert(v.fxi);
        // A Show Tree look: a palette on its targets.
        for (quint32 pid : sc->palettes())
        {
            QLCPalette *p = m_doc->palette(pid);
            if (p == nullptr)
                continue;
            QList<SceneValue> vals = p->valuesFromFixtures(m_doc, sc->fixtures(), sc);
            vals << p->valuesFromFixtureGroups(m_doc, sc->fixtureGroups(), sc);
            for (const SceneValue &v : std::as_const(vals))
                if (v.value > 0 && hazards.contains(v.fxi))
                    cued.insert(v.fxi);
        }
    }
    QList<quint32> out = cued.values();
    std::sort(out.begin(), out.end());
    return out;
}

QString OutputRuleKeeper::hazardLoadNotice() const
{
    const int n = int(hazardsCued().size());
    if (n == 0)
        return QString();
    return tr("%n hazard(s) stay off until the spotter lets them fire — Show Review lists them", "", n);
}

void OutputRuleKeeper::logHazard(const QString &line)
{
    if (line.isEmpty())
        return;
    auto add = [this, line]() {
        const QString stamped = QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) + QLatin1Char(' ') + line;
        m_hazardLog << stamped;
        while (m_hazardLog.size() > kHazardLogLines)
            m_hazardLog.removeFirst();
        qInfo().noquote() << "hazard:" << line;
        if (GoLog *log = m_doc->goLog())
            log->note(tr("Hazard: %1").arg(line));
        emit hazardLogged(stamped);
    };
    if (thread() == QThread::currentThread())
        add();
    else
        QMetaObject::invokeMethod(this, add, Qt::QueuedConnection);
}

void OutputRuleKeeper::emitHazardsChanged()
{
    if (thread() == QThread::currentThread())
        emit hazardsChanged();
    else
        QMetaObject::invokeMethod(this, [this]() { emit hazardsChanged(); }, Qt::QueuedConnection);
}

void OutputRuleKeeper::parkChanged()
{
    /* Park wins: a parked fixture is let go of by a stop's hold, an edit's
       and a Back's, and by the hazards' (it is parked at off). */
    QHash<quint32, QByteArray> stopHeld, editHeld, backHeld;
    bool stop = false, edit = false, back = false;
    {
        QMutexLocker locker(&m_machineMutex);
        m_machines = machinesNow();
        auto drop = [this](QHash<quint32, QByteArray> &held) {
            bool any = false;
            for (auto it = held.begin(); it != held.end();)
                if (isParked(it.key()))
                {
                    it = held.erase(it);
                    any = true;
                }
                else
                    ++it;
            return any;
        };
        stop = drop(m_machineHeld);
        edit = drop(m_editHeld);
        back = drop(m_backHeld);
        for (auto it = m_editDrawn.begin(); it != m_editDrawn.end();)
            it = m_editHeld.contains(it.key()) ? std::next(it) : m_editDrawn.erase(it);
        stopHeld = m_machineHeld;
        editHeld = m_editHeld;
        backHeld = m_backHeld;
    }
    if (stop)
        m_machineLayer->set(levelsOf(stopHeld), [](const OutputLayer::Level &) { return false; });
    if (edit)
        m_editLayer->set(levelsOf(editHeld), [](const OutputLayer::Level &) { return false; });
    if (back)
        m_backLayer->set(levelsOf(backHeld), [](const OutputLayer::Level &) { return false; });
    layHazards();
    if (stop || edit || back)
        emitMachineryChanged();
}

void OutputRuleKeeper::emitMachineryChanged()
{
    QMetaObject::invokeMethod(this, [this]() { emit stageMachineryChanged(); },
                              thread() == QThread::currentThread() ? Qt::DirectConnection : Qt::QueuedConnection);
}

OutputRuleKeeper::HeldBy OutputRuleKeeper::showOnlyHeldBy() const
{
    if (m_showOnly.isEmpty())
        return NotHeld;
    if (m_doc->mode() != Doc::Operate)
        return HeldByDesign;
    if (emergencyStopped())
        return HeldByEmergencyStop;
    if (m_doc->inputOutputMap()->outputInhibited())
        return HeldByBlind;
    return NotHeld;
}

QString OutputRuleKeeper::showOnlyHeldText() const
{
    const HeldBy by = showOnlyHeldBy();
    if (by == NotHeld)
        return QString();
    const QString why = by == HeldByEmergencyStop ? tr("emergency stop -- a GO or a control you move drives them again")
                      : by == HeldByBlind ? tr("Blind") : tr("Design");

    /* Named by what they are when they are all one kind: "Lasers held". */
    int lasers = 0, smoke = 0;
    foreach (quint32 id, m_showOnly)
    {
        const Fixture *fx = m_doc->fixture(id);
        if (FixtureRest::isLaser(fx))
            ++lasers;
        else if (FixtureRest::makesAtmosphere(fx))
            ++smoke;
    }
    const int n = int(m_showOnly.size());
    if (n == 1)
    {
        const Fixture *fx = m_doc->fixture(m_showOnly.first());
        return tr("%1 held: %2").arg(fx != nullptr ? fx->name() : tr("Show-only fixture"), why);
    }
    if (lasers == n)
        return tr("Lasers held: %1").arg(why);
    if (smoke == n)
        return tr("Fog held: %1").arg(why);
    return tr("%1 Show-only fixtures held: %2").arg(n).arg(why);
}

void OutputRuleKeeper::pushShowOnlyLive()
{
    const bool live = m_doc->mode() == Doc::Operate;
    InputOutputMap *io = m_doc->inputOutputMap();
    // The universes as they are: never claimed -- a mode change can land
    // inside a tick, and the flag is an atomic each universe reads.
    foreach (Universe *u, io->universes())
        if (u != nullptr)
            u->setShowOnlyLive(live);
    const HeldBy by = showOnlyHeldBy();
    if (by != m_lastHeldBy)
    {
        m_lastHeldBy = by;
        emit showOnlyChanged();
    }
}

void OutputRuleKeeper::rebuild()
{
    refreshRunLists();
    m_pending = false;
    if (m_rebuildTimer != nullptr)
        m_rebuildTimer->stop();     // this is the one it would have run
    ++m_rebuilds;
    int count = 0;
    QList<quint32> showOnly;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx->outputRules() != Fixture::OutputRules())
            ++count;
        if (fx->outputRules() & Fixture::ShowOnly)
            showOnly << fx->id();
    }
    m_showOnlyAt.clear();
    m_showOnlyMode.clear();
    foreach (Fixture *fx, m_doc->fixtures())
        if ((fx->outputRules() & Fixture::ShowOnly) && fx->isPatched())
        {
            m_showOnlyAt.insert(fx->id(), qMakePair(fx->universeAddress(), fx->channels()));
            m_showOnlyMode.insert(fx->id(), fx->fixtureMode());
        }
    m_count = count;
    {
        QMutexLocker locker(&m_machineMutex);
        m_machines = machinesNow();
    }
    layHazards();
    const bool showOnlyListChanged = showOnly != m_showOnly;
    m_showOnly = showOnly;
    // With none, a function never walks what started it (Function).
    Function::setShowOnlyInUse(showOnly.isEmpty() == false);

    /* Stage machinery moves on a deliberate command only: where each one's
       channels are, parked or not (Universe::setMachineChannels()). */
    QHash<int, QVector<int> > machineChannels;
    m_machineIds.clear();
    for (const Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && fx->isPatched() && FixtureRest::freezesOnStop(fx))
        {
            m_machineIds.insert(fx->id());
            for (quint32 i = 0; i < fx->channels(); ++i)
            {
                const quint32 abs = fx->universeAddress() + i;
                machineChannels[int(abs >> 9)] << int(abs & 0x1ff);
            }
        }
    // The plot follows a preview the output does not (heldForEdit()).
    if (m_previewedTimer == nullptr)
    {
        m_previewedTimer = new QTimer(this);
        m_previewedTimer->setInterval(50);
        connect(m_previewedTimer, &QTimer::timeout, this, &OutputRuleKeeper::checkPreviewedMachinery);
    }
    if (m_machineIds.isEmpty())
        m_previewedTimer->stop();
    else if (!m_previewedTimer->isActive())
        m_previewedTimer->start();

    InputOutputMap *io = m_doc->inputOutputMap();
    const int n = int(io->universesCount());
    QVector<QByteArray> bits, safe, positions;
    for (int i = 0; i < n; i++)
    {
        bits << bitsFor(quint32(i));
        safe << (showOnly.isEmpty() ? QByteArray() : safeValuesFor(quint32(i)));
        positions << (showOnly.isEmpty() ? QByteArray() : positionsFor(quint32(i)));
    }

    const bool armed = onAtOpenArmed();
    /* The universes as they are, not claimed: rebuild() runs straight from
       a fixture change, which can come from code that holds the claim. A
       universe takes its rules under its own lock. */
    const QList<Universe *> ua = io->universes();
    for (int i = 0; i < ua.size(); ++i)
    {
        Universe *u = ua.at(i);
        if (u == nullptr)
            continue;
        u->setOnAtOpenArmed(armed);
        u->setBlindHoldsExempt(m_blindHoldsExempt);
        // The safe values first: the bits make a channel Show only, and
        // the very next frame sends its safe value.
        u->setShowOnlySafeValues(i < safe.size() ? safe.at(i) : QByteArray());
        u->setShowOnlyPositions(i < positions.size() ? positions.at(i) : QByteArray());
        u->setMachineChannels(machineChannels.value(i));
        u->setOutputRules(i < bits.size() ? bits.at(i) : QByteArray());
        QByteArray off;
        QVector<quint32> units;
        const QByteArray blackout = blackoutRulesFor(quint32(i), &off, &units);
        u->setBlackoutRules(blackout, off, units);
        u->setShowOnlyLive(m_doc->mode() == Doc::Operate);
    }
    const HeldBy by = showOnlyHeldBy();
    if (showOnlyListChanged || by != m_lastHeldBy)
    {
        m_lastHeldBy = by;
        emit showOnlyChanged();
    }
}

QString OutputRuleKeeper::describe(Fixture::OutputRules rules)
{
    QStringList ignores, more;
    if (rules & Fixture::ExemptBlackout)
        ignores << tr("Blackout");
    if (rules & Fixture::ExemptGrandMaster)
        ignores << tr("Grand Master");
    if (rules & Fixture::Switch)
        more << tr("switches (relay)");
    if (rules & Fixture::OnAtOpen)
        more << tr("on when not in use");
    if (rules & Fixture::ShowOnly)
        more << tr("show only (held outside a real run in Operate)");
    QStringList out;
    if (ignores.isEmpty() == false)
        out << tr("ignores %1").arg(ignores.join(tr(", ")));
    out << more;
    QString text = out.join(QStringLiteral("; "));
    if (text.isEmpty() == false)
        text[0] = text.at(0).toUpper();
    return text;
}
