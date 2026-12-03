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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTimer>
#include <QThread>
#include <QHash>
#include <QMap>
#include <QSet>
#include <algorithm>

#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "fixturerest.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "universe.h"
#include "function.h"
#include "mastertimer.h"
#include "lastlookeffect.h"
#include "genericfader.h"
#include "outputlayer.h"
#include "fadechannel.h"
#include "scenery.h"
#include "programmercontroller.h"
#include "teachinglog.h"
#include "scene.h"
#include "qlcpalette.h"
#include "hazardfastpath.h"
#include "controllerkeepalive.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "chaserstep.h"
#include "collection.h"
#include "chaser.h"
#include "functionparent.h"
#include <QDateTime>
#include <climits>


#define KXMLQLCOutputRuleOnAtOpen QStringLiteral("OnAtOpen")

OutputRuleKeeper::OutputRuleKeeper(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
    , m_machineLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("Curtain stopped")))
    , m_editLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("Curtain held while editing")))
    , m_backLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override, QStringLiteral("One-shot held after Back")))
    , m_hazardLayer(new OutputLayer(doc, Universe::Park, FadeChannel::Override | FadeChannel::PastGM,
                                    QStringLiteral("Hazard held safe")))
{
    // The hazards' hold over every Park, laid after it or not (053p review).
    m_hazardLayer->setOnTop(true);
    // Park wins over every hold here (board Q351).
    if (doc->programmer() != nullptr)
        connect(doc->programmer(), &ProgrammerController::parkChanged, this, &OutputRuleKeeper::parkChanged);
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
        // Its spotter goes with it (the id may come back as another fixture).
        if (!m_clearing && m_spotterOf.contains(id))
            setSpotterOf(id, QString());
        scheduleRebuild();
    });
    connect(doc, &Doc::fixtureChanged, this, changed);
    connect(doc, &Doc::loaded, this, [this]() {
        // E2 (R6-7): a show loaded -- over the web while in Operate too --
        // starts a new session: nothing it brought in is the show.
        startSession();
        // Its hazards disarmed: a Hold already down counts once let go.
        disarmHazards(tr("the show was opened"));
        // Held now, before a startup function or Operate can write them.
        layHazards();
        scheduleRebuild();
    });
    // Another show: a new show's setting, and OnAtOperate waits for its
    // own first Operate.
    connect(doc, &Doc::clearing, this, [this]() {
        m_clearing = true;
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
        m_hazardsSkipped.clear();
        m_hazardSkippedBurst.clear();
        Function::clearAutoSources();
        startSession();
        m_onAtOpenWhen = defaultOnAtOpenWhen();
        // Another show's spotters are its own (board Q403 A).
        m_spotterOf.clear();
        rebuildSpotterNames();
        m_seenOperate = m_doc->mode() == Doc::Operate;
        scheduleRebuild();
        if (wasStopped)
            emit emergencyStopEnded();
    });
    connect(doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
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
           a hazard; Operate's show starts from its own GO). The spotter's
           arming stays theirs. */
        revokeHazards();
        if (!m_hazardsSkipped.isEmpty())
        {
            m_hazardsSkipped.clear();
            m_hazardSkippedBurst.clear();
            emitMachineryChanged();
            emitHazardsChanged();
        }
        pushShowOnlyLive();
        if (mode == Doc::Operate && m_seenOperate == false)
        {
            m_seenOperate = true;
            pushPolicy();
        }
    });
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
    m_runningGate.flag = &m_hazardArmed;
    m_runningGate.grant = &m_hazardGrant;
    m_runningGate.epoch = &m_hazardStep;
    /* A Burst layer per hold (board Q403 A): the Hazard hold's, and each
       spotter's, each writing only while its own hold is down. A phone's
       hold also keeps a lease: the output's thread closes it the moment
       the phone goes quiet. Empty layers cost nothing per frame. */
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.gate.flag = &h.held;
        h.gate.grant = &m_hazardGrant;
        h.gate.epoch = &m_hazardStep;
        h.gate.deadline = &m_burstDeadline;
        h.gate.lease = i == 0 ? nullptr : &h.lease;
        h.layer.reset(new OutputLayer(doc, Universe::Park, FadeChannel::Override | FadeChannel::PastGM,
                                      i == 0 ? QStringLiteral("Hazard fired by its cue: Burst")
                                             : QStringLiteral("Hazard fired by its cue: Burst, spotter %1").arg(i)));
        h.layer->setOnTop(true);
        h.layer->setGate(&h.gate);
    }
    m_runningLayer.reset(new OutputLayer(doc, Universe::Park, FadeChannel::Override | FadeChannel::PastGM,
                                         QStringLiteral("Hazard fired by its cue: Running")));
    m_runningLayer->setOnTop(true);
    m_runningLayer->setGate(&m_runningGate);
    /* No time limit on the Hold (board Q402 A, replacing N3's 15 s): it
       counts only when pressed after its standby call (updateHazardCall()),
       and fires for as long as the cue that fires the hazard is live. */
    // The standby call follows every command, step and edit of the show.
    if (ShowControl *sc = doc->showControl())
        connect(sc, &ShowControl::commandHandled, this, [this](const QString &, bool) { scheduleHazardCall(); },
                Qt::QueuedConnection);
    if (ShowTreeController *st = doc->showTree())
        connect(st, &ShowTreeController::changed, this, [this]() { scheduleHazardCall(); });
    // This show's own (its InputOutputMap's): another Doc has its own.
    m_fast = doc->inputOutputMap()->hazardFastPath();
    m_fast->attach(&m_holds[0].held, &m_hazardArmed, &m_hazardStep, &m_holds[0].letGoGen);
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
    // Only when it differs from a new show's: shows that never touched it
    // save as they always did.
    QList<quint32> spotted;
    for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
        if (m_doc->fixture(it.key()) != nullptr)
            spotted << it.key();
    std::sort(spotted.begin(), spotted.end());
    if (m_onAtOpenWhen == defaultOnAtOpenWhen() && spotted.isEmpty())
        return;
    doc->writeStartElement(KXMLQLCOutputRuleSettings);
    if (m_onAtOpenWhen != defaultOnAtOpenWhen())
        doc->writeAttribute(KXMLQLCOutputRuleOnAtOpen, m_onAtOpenWhen == OnAtShowOpen
                                                           ? QStringLiteral("ShowOpen")
                                                           : QStringLiteral("Operate"));
    // Board Q403 A: each hazard's spotter.
    for (quint32 id : std::as_const(spotted))
    {
        doc->writeStartElement(QStringLiteral("Spotter"));
        doc->writeAttribute(QStringLiteral("Fixture"), QString::number(id));
        doc->writeAttribute(QStringLiteral("Name"), m_spotterOf.value(id));
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void OutputRuleKeeper::loadXML(QXmlStreamReader &root)
{
    const QString v = root.attributes().value(KXMLQLCOutputRuleOnAtOpen).toString();
    QHash<quint32, QString> spotters;
    while (root.readNextStartElement())
    {
        if (root.name() == QLatin1String("Spotter"))
        {
            bool ok = false;
            const quint32 id = root.attributes().value(QStringLiteral("Fixture")).toUInt(&ok);
            const QString name = root.attributes().value(QStringLiteral("Name")).toString().simplified();
            /* Every one kept, past kMaxSpotters too: such a hazard has no
               hold and never fires (Show Review says so) -- never this
               desk's Hazard hold (safety review S3). */
            if (ok && !name.isEmpty())
                spotters.insert(id, name);
        }
        root.skipCurrentElement();
    }
    m_onAtOpenWhen = v == QLatin1String("ShowOpen") ? OnAtShowOpen : OnAtOperate;
    pushPolicy();
    m_spotterOf = spotters;
    rebuildSpotterNames();
    // Every show opens disarmed; the hazards read with their holds when laid.
    scheduleRebuild();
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

void OutputRuleKeeper::noteGo()
{
    /* What the footer says only: the first GO after the stop ends "held:
       emergency stop". It lets nothing go (E4) -- the rule holds what that
       GO does not drive. An automatic writer's (an audio bar stepping a cue
       list: a StampScope) is no GO at all. */
    if (GenericFader::stampOverridden())
        return;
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

void OutputRuleKeeper::releaseMachineryForEdit(uint glideMs)
{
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
    QMutexLocker locker(&m_machineMutex);
    if (!m_editHeld.contains(fixtureId))
        return false;
    if (drawn != nullptr)
        *drawn = m_editDrawn.value(fixtureId);
    return true;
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
    h.hold = h.burst ? spotterHold(m_spotterOf.value(fx->id())) : 0;
    h.name = fx->name();
    return h;
}

void OutputRuleKeeper::layHazards()
{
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
            changed = was.burst != it.value().burst || was.channels != it.value().channels
                      || was.parked != it.value().parked || was.base != it.value().base
                      || was.name != it.value().name || was.hold != it.value().hold;
        }
        m_hazards = hazards;
        m_hazardOrder = order;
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
        if (hazard)
        {
            const Hazard h = hazardOf(fx);
            changed = !was || old.base != h.base || old.channels != h.channels || old.burst != h.burst
                      || old.parked != h.parked || old.name != h.name || old.hold != h.hold;
            m_hazards.insert(fixtureId, h);
            if (!was)
                m_hazardOrder << fixtureId;
        }
        else
        {
            m_hazards.remove(fixtureId);
            m_hazardOrder.removeAll(fixtureId);
            changed = true;
        }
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
    QList<OutputLayer::Level> safe, running;
    QList<OutputLayer::Level> burst[kHolds];
    QSet<quint32> passHeld;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(m_hazardOrder))
        {
            const Hazard &h = m_hazards[id];
            // Off: a hazard's every channel rests at 0 (FixtureRest::restValue()).
            for (quint32 i = 0; i < h.channels; ++i)
            {
                safe << OutputLayer::Level { id, i, uchar(0) };
                passHeld.insert(h.base + i);
            }
            if (h.parked)
                continue;           // Park wins: at 0
            const QHash<quint32, QByteArray> &grant = h.burst ? m_burstGrant : m_runningGrant;
            auto g = grant.constFind(id);
            if (g == grant.constEnd())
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
                (h.burst ? burst[qBound(0, h.hold, kHolds - 1)] : running) << l;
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
    {
        for (HoldLine &h : m_holds)
        {
            h.layer->clear();
            h.last.clear();
        }
        m_runningLayer->clear();
        m_lastRunning.clear();
    }
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        if (burst[i] == h.last)
            continue;
        if (burst[i].isEmpty())
            h.layer->clear();
        else
            h.layer->set(burst[i], [](const OutputLayer::Level &) { return true; });
        h.last = burst[i];
    }
    if (running != m_lastRunning)
    {
        if (running.isEmpty())
            m_runningLayer->clear();
        else
            m_runningLayer->set(running, [](const OutputLayer::Level &) { return true; });
        m_lastRunning = running;
    }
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

bool OutputRuleKeeper::isParkedHazard(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    return m_hazards.value(fixtureId).parked;
}

QByteArray OutputRuleKeeper::hazardOutput(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    auto it = m_hazards.constFind(fixtureId);
    if (it == m_hazards.constEnd() || it.value().parked)
        return QByteArray();
    const bool burst = it.value().burst;
    const FaderGate &gate = burst ? m_holds[qBound(0, it.value().hold, kHolds - 1)].gate : m_runningGate;
    if (!gate.open())
        return QByteArray();
    const QByteArray v = (burst ? m_burstGrant : m_runningGrant).value(fixtureId);
    for (char c : v)
        if (c != 0)
            return v;
    return QByteArray();
}

bool OutputRuleKeeper::hazardLive(quint32 fixtureId) const
{
    return !hazardOutput(fixtureId).isEmpty();
}

void OutputRuleKeeper::logHazardOutputs(const QString &why)
{
    QList<quint32> order;
    QHash<quint32, QString> names;
    {
        QMutexLocker locker(&m_hazardMutex);
        order = m_hazardOrder;
        for (quint32 id : std::as_const(order))
            names.insert(id, m_hazards.value(id).name);
    }
    QHash<quint32, QByteArray> now;
    for (quint32 id : std::as_const(order))
    {
        const QByteArray out = hazardOutput(id);
        if (!out.isEmpty())
            now.insert(id, out);
    }
    auto level = [](const QByteArray &v) {
        int top = 0;
        for (char c : v)
            top = qMax(top, int(uchar(c)));
        return top;
    };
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
}

void OutputRuleKeeper::setHazardHold(bool down)
{
    applyHazardHold(0, down);
    updateBurstClocks();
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

QString OutputRuleKeeper::holdName(int hold) const
{
    if (hold == kNeverHold)
        return tr("no hold (past the %1 spotters a show has)").arg(kMaxSpotters);
    if (hold <= 0 || hold > m_spotterNames.size())
        return tr("Hazard hold");
    return tr("the %1 phone").arg(m_spotterNames.at(hold - 1));
}

QString OutputRuleKeeper::holdNameFor(quint32 fixtureId) const
{
    int hold = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        hold = holdOf(fixtureId);
    }
    return holdName(hold);
}

int OutputRuleKeeper::spotterHold(const QString &name) const
{
    if (name.isEmpty())
        return 0;
    /* A spotter with no hold of its own (past kMaxSpotters, or a name the
       list lost) answers to none: it never fires -- never this desk's
       Hazard hold (safety review S3). */
    const int i = m_spotterNames.indexOf(name);
    return i < 0 || i >= kMaxSpotters ? kNeverHold : i + 1;
}

bool OutputRuleKeeper::rebuildSpotterNames()
{
    QStringList names;
    for (const QString &n : std::as_const(m_spotterOf))
        if (!n.isEmpty() && !names.contains(n))
            names << n;
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        return QString::localeAwareCompare(a, b) < 0;
    });
    if (names == m_spotterNames)
        return false;
    /* The holds are numbered by the names: a list that changed gives each
       hold to someone else. Each spotter's state follows their name, not
       the number (safety review S2): one down now -- or held, or still to
       be let go -- keeps its down and stays to be let go, so the console,
       not the page, wants the lift and the fresh press. Every press is
       spent, every gate closed. A name gone takes its state with it. */
    struct Was { bool down = false; bool letGo = false; };
    QHash<QString, Was> was;
    for (int i = 0; i < m_spotterNames.size() && i < kMaxSpotters; ++i)
    {
        HoldLine &h = m_holds[i + 1];
        Was w;
        w.down = h.down;
        w.letGo = h.down || h.held.load(std::memory_order_acquire)
                  || h.needsRelease.load(std::memory_order_relaxed);
        was.insert(m_spotterNames.at(i), w);
    }
    m_spotterNames = names;
    for (int i = 1; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.held.store(false, std::memory_order_release);
        h.lease.store(FaderGate::kLeaseLapsed, std::memory_order_release);
        const Was w = i - 1 < names.size() && i <= kMaxSpotters ? was.value(names.at(i - 1)) : Was();
        h.down = w.down;
        h.needsRelease.store(w.letGo, std::memory_order_relaxed);
        h.letGoGen.fetch_add(1, std::memory_order_acq_rel);
        h.shown = false;
    }
    return true;
}

bool OutputRuleKeeper::setSpotterOf(quint32 fixtureId, const QString &name)
{
    const QString n = name.simplified();
    if (m_spotterOf.value(fixtureId) == n)
        return true;
    QHash<quint32, QString> was = m_spotterOf;
    if (n.isEmpty())
        m_spotterOf.remove(fixtureId);
    else
        m_spotterOf.insert(fixtureId, n);
    QStringList names, before;
    for (const QString &v : std::as_const(m_spotterOf))
        if (!names.contains(v))
            names << v;
    for (const QString &v : std::as_const(was))
        if (!before.contains(v))
            before << v;
    /* Refused only when it adds a spotter past the most a show has: a show
       loaded with more (re-review R2) can always be brought back down. */
    if (names.size() > kMaxSpotters && names.size() > before.size())
    {
        m_spotterOf = was;
        return false;
    }
    /* The holds change hands: nothing a hold let fire stays out, and a
       hold still down -- on the desk or a phone -- counts only once let
       go of and pressed again. */
    disarmHazards(tr("the spotters changed"));
    rebuildSpotterNames();
    if (m_doc->loadStatus() != Doc::Loading)
        m_doc->setModified();
    layHazards();
    emitHazardsChanged();
    return true;
}

bool OutputRuleKeeper::spotterHasHold(const QString &name) const
{
    const int hold = spotterHold(name);
    return hold != 0 && hold != kNeverHold;
}

QList<quint32> OutputRuleKeeper::hazardsOfSpotter(const QString &name) const
{
    QList<quint32> out;
    const int hold = spotterHold(name);
    if (hold == 0 || hold == kNeverHold)
        return out;
    QMutexLocker locker(&m_hazardMutex);
    for (quint32 id : m_hazardOrder)
        if (m_hazards.value(id).burst && m_hazards.value(id).hold == hold)
            out << id;
    return out;
}

bool OutputRuleKeeper::setSpotterHold(const QString &name, bool down)
{
    const int hold = spotterHold(name);
    if (hold == 0 || hold == kNeverHold)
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
            // A down said again: only the lease, by the renewal's own rule.
            renewSpotterLease(name);
            return h.held.load(std::memory_order_acquire);
        }
        // A fresh press: the lease first, so the gate never opens without one.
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
    updateBurstClocks();
    return !down || h.held.load(std::memory_order_acquire);
}

void OutputRuleKeeper::renewSpotterLease(const QString &name)
{
    const int hold = spotterHold(name);
    if (hold == 0 || hold == kNeverHold)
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

bool OutputRuleKeeper::spotterHeld(const QString &name) const
{
    const int hold = spotterHold(name);
    return hold != 0 && m_holds[hold].held.load(std::memory_order_acquire);
}

bool OutputRuleKeeper::spotterNeedsRelease(const QString &name) const
{
    const int hold = spotterHold(name);
    return hold != 0 && m_holds[hold].needsRelease.load(std::memory_order_acquire);
}

bool OutputRuleKeeper::holdHeldFor(quint32 fixtureId) const
{
    int hold = 0;
    {
        QMutexLocker locker(&m_hazardMutex);
        hold = holdOf(fixtureId);
    }
    return m_holds[hold].held.load(std::memory_order_acquire);
}

void OutputRuleKeeper::checkLeases()
{
    const qint64 now = FaderGate::nowMs();
    bool any = false;
    for (int i = 1; i <= kMaxSpotters; ++i)
    {
        HoldLine &h = m_holds[i];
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

QList<QPair<QString, QString> > OutputRuleKeeper::cuesFiring(quint32 fixtureId, int max) const
{
    QList<QPair<QString, QString> > out;
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    if (st == nullptr || sc == nullptr || max <= 0)
        return out;
    QSet<quint32> seen;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            Chaser *c = qobject_cast<Chaser *>(m_doc->function(l.chaser));
            if (c == nullptr)
                continue;
            int from = sc->standbyStep(c);
            if (from < 0)
                from = c->isRunning() ? c->currentStepIndex() + 1 : 0;
            for (int step = qMax(0, from); step < c->stepsCount() && out.size() < max; ++step)
            {
                const QByteArray v = hazardStepLevels(c->id(), step).value(fixtureId);
                if (!std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                    continue;
                const quint32 cueId = st->cueOfStep(l.id, step);
                const ShowTree::Cue *cue = st->cue(cueId);
                if (cue == nullptr || seen.contains(cueId))
                    continue;
                // A cue that only tracks it on is not a new firing.
                if (step > 0)
                {
                    const QByteArray before = hazardStepLevels(c->id(), step - 1).value(fixtureId);
                    if (before == v)
                        continue;
                }
                seen.insert(cueId);
                int index = 0;
                while (index < l.cues.size() && l.cues.at(index).id != cueId)
                    ++index;
                out << qMakePair(index < l.cues.size() ? st->cueNumber(l, index) : QString(), cue->name);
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
    struct Up { quint32 id; quint32 cue; qint64 total; };
    QList<Up> ups;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (auto it = m_holdStates.begin(); it != m_holdStates.end(); ++it)
        {
            HoldState &h = it.value();
            const bool granted = m_burstGrant.contains(it.key());
            const bool up = heldNow[holdOf(it.key())] && granted && !h.cut;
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
                ups << Up { it.key(), h.spanCue, h.upMs + now - h.upSince };
        }
    }
    qint64 next = -1;
    QHash<quint32, uint> over;
    for (const Up &u : std::as_const(ups))
    {
        const uint limit = burstLimitMs(u.cue);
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
                m_callCleared.remove(it.key());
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
        hl.needsRelease.store(false, std::memory_order_relaxed);
        hl.held.store(false, std::memory_order_release);
        if (letGo)
            hl.letGoGen.fetch_add(1, std::memory_order_acq_rel);
        if (letGo)
            holdLetGo(hold);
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
        // A Hold that was down through a disarm counts once let go of.
        if (hl.needsRelease.load(std::memory_order_relaxed))
            return;
        if (fresh)
            holdPressed(hold);
        if (hl.held.exchange(true, std::memory_order_acq_rel) && hl.shown)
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
    QStringList ready, resumed;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(m_hazardOrder))
        {
            if (holdOf(id) != hold)
                continue;           // another spotter's
            auto it = m_holdStates.find(id);
            if (it == m_holdStates.end())
                continue;
            HoldState &st = it.value();
            // Pressed after its call: the GO fires it.
            if (st.called && !st.refused && spotterDown(id) && !pressStands(id))
            {
                m_callCleared.insert(id, st.calledFor);
                m_callClearedGen.insert(id, m_holds[hold].letGoGen.load(std::memory_order_acquire));
                ready << m_hazards.value(id).name;
            }
        }
        /* Still granted after a let-go: its cue lets the spotter resume
           (a cue that does not cut it at the let-go, holdLetGo()). */
        for (auto it = m_burstGrant.constBegin(); it != m_burstGrant.constEnd(); ++it)
            if (holdOf(it.key()) == hold)
                resumed << m_hazards.value(it.key()).name;
    }
    if (!ready.isEmpty())
    {
        const QString line = tr("%1 spotter ready: fires with the GO while %2 is held")
                                 .arg(ready.join(QStringLiteral(", ")), holdName(hold));
        logHazard(line);
        logBoard(line);
    }
    for (const QString &name : std::as_const(resumed))
    {
        const QString line = tr("%1 resumed by its spotter").arg(name);
        logHazard(line);
        logBoard(line);
    }
}

void OutputRuleKeeper::holdLetGo(int hold)
{
    QHash<quint32, quint32> live;          // granted -> the cue of its span
    QHash<quint32, QString> names;
    {
        QMutexLocker locker(&m_hazardMutex);
        // A refused call is a plain standby again: the next press counts.
        for (auto it = m_holdStates.begin(); it != m_holdStates.end(); ++it)
            if (holdOf(it.key()) == hold)
                it.value().refused = false;
        /* Every press of this hold is spent by the let-go (safety re-review
           N1): READY needs the Hold down since a press made while its call
           stood. A fresh press while a call stands readies it again
           (holdPressed()); a step already reached keeps its own copy and
           let-go count. Another spotter's presses are theirs. */
        for (auto it = m_callCleared.begin(); it != m_callCleared.end();)
        {
            if (holdOf(it.key()) == hold)
            {
                m_callClearedGen.remove(it.key());
                it = m_callCleared.erase(it);
            }
            else
                ++it;
        }
        for (auto it = m_burstGrant.constBegin(); it != m_burstGrant.constEnd(); ++it)
        {
            if (holdOf(it.key()) != hold)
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
                m_callCleared.remove(id);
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
            return step < l.cues.count() ? l.cues.at(step).id : ShowTree::invalidId();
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
    auto it = m_callClearedGen.constFind(id);
    return m_callCleared.contains(id) && it != m_callClearedGen.constEnd()
           && it.value() == m_holds[holdOf(id)].letGoGen.load(std::memory_order_acquire);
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
        if (m_holdStates.isEmpty() && m_callCleared.isEmpty())
            return;
        m_holdStates.clear();
        m_callCleared.clear();
        m_callClearedGen.clear();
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
                    // The GO plays its first sub-cue with it.
                    if (const ShowTree::CueList *subs = st->cueList(st->subCueList(cue)))
                        if (!subs->cues.isEmpty() && m_doc->function(subs->chaser) != nullptr)
                            add(subs->chaser, 0, subs->cues.first().id);
                    continue;
                }
                // Sub GO: the next sub-cue of the cue that is playing.
                const ShowTree::CueList *parent = st->listOfCue(l.subOf);
                Chaser *pc = parent != nullptr ? qobject_cast<Chaser *>(m_doc->function(parent->chaser)) : nullptr;
                if (pc == nullptr || !pc->isRunning() || !c->isRunning()
                    || st->cueOfStep(parent->id, pc->currentStepIndex()) != l.subOf)
                    continue;
                const int step = sc->standbyStep(c);
                if (step >= 0 && step < l.cues.count())
                    add(c->id(), step, l.cues.at(step).id);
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
        if (r.spanCarry.isEmpty() && r.callCleared.isEmpty())
            continue;
        const quint32 cue = cueOfStep(it.key(), r.step);
        const QHash<quint32, QByteArray> levels = hazardStepLevels(it.key(), r.step);
        for (auto l = levels.constBegin(); l != levels.constEnd(); ++l)
        {
            // Each by its own hold, as the step was reached.
            const int hold = hazards.value(l.key()).hold;
            if (!r.held[hold] || r.letGo[hold] != letGoNow[hold])
                continue;
            if (std::any_of(l.value().cbegin(), l.value().cend(), [](char ch) { return ch != 0; })
                && (r.spanCarry.contains(l.key())
                    || (r.callCleared.value(l.key(), ShowTree::invalidId()) == cue
                        && r.callClearedGen.value(l.key()) == r.letGo[hold])))
                inSpan.insert(l.key());
        }
    }
    const QSet<quint32> ahead = cuesAhead();
    const QSet<quint32> stopped = cuesOfStoppedLists();
    QMap<int, QStringList> standby, refused;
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
                if (h.called && !h.refused && pressStands(id) && spotterDown(id))
                {
                    h.calledFor = cue;
                    m_callCleared.insert(id, cue);
                    moved << hazards.value(id).name;
                    changed = true;
                    continue;
                }
                /* Its call back after a plain Stop of its list (the press
                   kept, board Q404): READY as it was. */
                if (pressStands(id) && m_callCleared.value(id) == cue && spotterDown(id))
                {
                    h.called = true;
                    h.calledFor = cue;
                    h.refused = false;
                    moved << hazards.value(id).name;
                    changed = true;
                    continue;
                }
                // A new call: only a press from now on counts.
                h.called = true;
                h.calledFor = cue;
                h.refused = spotterDown(id);
                m_callCleared.remove(id);
                (h.refused ? refused : standby)[hazards.value(id).hold] << hazards.value(id).name;
                changed = true;
            }
            else if (h.called)
            {
                h.called = false;
                h.refused = false;
                h.calledFor = ShowTree::invalidId();
                changed = true;
                // Its cue gone by without firing it: the press is spent.
                if (!live && !ahead.contains(m_callCleared.value(id, ShowTree::invalidId()))
                    && !stopped.contains(m_callCleared.value(id, ShowTree::invalidId())))
                    m_callCleared.remove(id);
            }
        }
    }
    for (auto it = standby.constBegin(); it != standby.constEnd(); ++it)
    {
        const QString line = tr("Call: %1 spotter, standby — press and hold %2")
                                 .arg(it.value().join(QStringLiteral(", ")), holdName(it.key()));
        logHazard(line);
        logBoard(line);
    }
    for (auto it = refused.constBegin(); it != refused.constEnd(); ++it)
    {
        const QString line = tr("Call: %1 spotter — %2 was down before the call — let go and press again")
                                 .arg(it.value().join(QStringLiteral(", ")), holdName(it.key()));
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
    if (it.value().refused)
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
    /* Each hold's calls said together, the Hazard hold's first, then each
       spotter's (board Q403 A): "press and hold the SL pyro phone". */
    QMap<int, QStringList> standby, ready, refused;
    QHash<int, QStringList> inUse;
    {
        const QList<quint32> called = hazardsCalled();
        QHash<quint32, HoldCall> calls;
        for (quint32 id : called)
            calls.insert(id, hazardHoldCall(id));
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : called)
        {
            const Fixture *fx = m_doc->fixture(id);
            const QString name = fx != nullptr ? fx->name() : tr("A hazard");
            const int hold = holdOf(id);
            switch (calls.value(id))
            {
                case CallStandby: standby[hold] << name; break;
                case CallReady: ready[hold] << name; break;
                case CallRefused: refused[hold] << name; break;
                case NoCall: break;
            }
        }
        /* A hold held down for one hazard in its span cannot ready another
           of the same hold -- said so, not "let go", which would cut the
           one firing (safety review S4). Another spotter's is theirs. */
        for (quint32 id : m_hazardOrder)
            if (m_burstGrant.contains(id) && m_holds[holdOf(id)].down)
                inUse[holdOf(id)] << m_hazards.value(id).name;
    }
    QList<int> holds;
    for (const QMap<int, QStringList> *m : { &refused, &standby, &ready })
        for (auto it = m->constBegin(); it != m->constEnd(); ++it)
            if (!holds.contains(it.key()))
                holds << it.key();
    std::sort(holds.begin(), holds.end());
    QStringList parts;
    for (int hold : std::as_const(holds))
    {
        const QStringList rf = refused.value(hold), sb = standby.value(hold), rd = ready.value(hold);
        const QStringList use = inUse.value(hold);
        const QString what = holdName(hold);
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
    if (hazardHeld() && hazardsArmed())
        state = tr("Hazards: %1").arg(tr("ARMED · HELD"));
    QString noSkips = state;
    for (const QString &p : { hazardCallText(true), hazardCutText(true) })
        if (!p.isEmpty())
            noSkips += QStringLiteral(" · ") + p;
    add(noSkips);
    // The one state that matters most, with its word.
    QStringList names;
    const CallLook look = hazardCallLook(&names);
    if (look != LookNone)
    {
        add(tr("Hazards: %1 %2").arg(names.join(QStringLiteral(", ")), callLookWord(look)));
        add(tr("Hazards: %1").arg(callLookWord(look)));
    }
    else
        add(state);
    return out;
}

bool OutputRuleKeeper::hazardResumable(quint32 fixtureId) const
{
    QMutexLocker locker(&m_hazardMutex);
    if (m_holds[holdOf(fixtureId)].held.load(std::memory_order_acquire))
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

void OutputRuleKeeper::armHazards()
{
    if (m_hazardArmed.exchange(true, std::memory_order_acq_rel))
        return;
    QStringList running;
    {
        QMutexLocker locker(&m_hazardMutex);
        for (quint32 id : std::as_const(m_hazardOrder))
            if (!m_hazards.value(id).burst)
                running << m_hazards.value(id).name;
    }
    logHazard(running.isEmpty() ? tr("Armed (no Running hazard in the show)")
                                : tr("Armed: %1 fire from the next cue that sets them")
                                      .arg(running.join(QStringLiteral(", "))));
    emitHazardsChanged();
}

void OutputRuleKeeper::killHazards()
{
    // The input thread may have closed it all already (HazardFastPath).
    m_hazardArmed.store(false, std::memory_order_release);
    for (int i = 0; i < kHolds; ++i)
    {
        HoldLine &h = m_holds[i];
        h.held.store(false, std::memory_order_release);
        h.shown = false;
        /* A phone keeps saying it is held: its hold, still down, counts
           only once let go of (the desk's key sends only its changes). */
        if (i > 0 && h.down)
            h.needsRelease.store(true, std::memory_order_relaxed);
    }
    bool any = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        any = !m_reach.isEmpty() || !m_burstGrant.isEmpty() || !m_runningGrant.isEmpty();
    }
    revokeHazards();
    resetHoldCalls();
    logHazard(any ? tr("Kill: every hazard off, disarmed") : tr("Kill pressed (nothing was armed)"));
    emitHazardsChanged();
}

void OutputRuleKeeper::disarmHazards(const QString &why)
{
    const bool armed = m_hazardArmed.exchange(false, std::memory_order_acq_rel);
    bool held = false;
    for (HoldLine &h : m_holds)
    {
        const bool was = h.held.exchange(false, std::memory_order_acq_rel) || h.shown;
        // Still down on the device: it must be let go of and pressed again.
        if (was)
            h.needsRelease.store(true, std::memory_order_relaxed);
        held = held || was;
    }
    bool granted = false;
    {
        QMutexLocker locker(&m_hazardMutex);
        granted = !m_burstGrant.isEmpty() || !m_runningGrant.isEmpty() || !m_reach.isEmpty();
        m_reach.clear();
        m_granting.clear();
        m_burstGrant.clear();
        m_runningGrant.clear();
    }
    m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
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
    applyHazards();
    logHazardOutputs(why);
    logHazard(tr("Disarmed: %1").arg(why));
    emitHazardsChanged();
}

void OutputRuleKeeper::revokeHazards()
{
    m_hazardStep.fetch_add(1, std::memory_order_acq_rel);
    resetHoldCalls();
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_reach.isEmpty() && m_burstGrant.isEmpty() && m_runningGrant.isEmpty())
            return;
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
    applyHazards();
    logHazardOutputs(tr("taken back"));
    emitHazardsChanged();
}

void OutputRuleKeeper::setHazardControls(quint32 holdUniverse, quint32 holdChannel,
                                         quint32 killUniverse, quint32 killChannel)
{
    m_fast->holdKey.store(holdUniverse == UINT_MAX ? HazardFastPath::kNone
                                                   : HazardFastPath::key(holdUniverse, holdChannel));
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
    for (HoldLine &h : m_holds)
    {
        h.layer->setGate(closedFaderGate());
        h.layer->clear();
    }
    m_runningLayer->setGate(closedFaderGate());
    m_runningLayer->clear();
    if (m_leaseTimer != nullptr)
        m_leaseTimer->stop();
}

void OutputRuleKeeper::hazardStepReached(Chaser *chaser, int step)
{
    const quint32 chaserId = chaser->id();
    Reach r;
    r.step = step;
    /* The let-go count first, then the Hold (safety re-review S-a): a
       let-go stores the Hold up before it counts, so one between the two
       reads is either seen as up or counted -- never held with the new
       count. */
    for (int i = 0; i < kHolds; ++i)
        r.letGo[i] = m_holds[i].letGoGen.load(std::memory_order_acquire);
    if (s_testBetweenHoldReads)
        s_testBetweenHoldReads();
    for (int i = 0; i < kHolds; ++i)
        r.held[i] = m_holds[i].held.load(std::memory_order_acquire);
    r.armed = m_hazardArmed.load(std::memory_order_acquire);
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
            r.callCleared = m_callCleared;
            r.callClearedGen = m_callClearedGen;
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
    for (quint32 id : std::as_const(skipped))
        logHazard(tr("%1 held: not fired from Run").arg(hazards.value(id).name));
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
                quint32 cueId = Function::invalidId();
                if (!l.isSubCues())
                    cueId = st->cueOfStep(l.id, step);
                else if (step < l.cues.count())
                    cueId = l.cues.at(step).id;
                return cueId != Function::invalidId() ? st->cueLevels(cueId) : levels;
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
        if (m_holds[i].down)
        {
            const qint64 lease = m_holds[i].lease.load(std::memory_order_acquire);
            if (lease <= FaderGate::kLeaseLapsed || FaderGate::nowMs() >= lease)
            {
                checkLeases();
                break;
            }
        }
    const quint32 epoch = m_hazardStep.load(std::memory_order_acquire);
    QHash<quint32, Reach> reach;
    QHash<quint32, Hazard> hazards;
    QList<quint32> order;
    QSet<quint32> cutNow;
    {
        QMutexLocker locker(&m_hazardMutex);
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
    for (auto it = reach.constBegin(); it != reach.constEnd(); ++it)
    {
        Chaser *c = qobject_cast<Chaser *>(m_doc->function(it.key()));
        // Only while that step is current.
        if (c == nullptr || !c->isRunning() || c->currentStepIndex() != it.value().step)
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
            if (h.burst && !cutNow.contains(id))
            {
                if (r.decided)
                    counted = r.granted.contains(id);
                else
                {
                    // By its own hold (board Q403 A): another spotter's is not it.
                    letGoSince = r.letGo[h.hold] != letGoNow[h.hold];
                    counted = r.held[h.hold] && !letGoSince
                              && (r.spanCarry.contains(id)
                                  || (r.callCleared.value(id, ShowTree::invalidId()) == cue
                                      && r.callClearedGen.value(id) == r.letGo[h.hold]));
                }
            }
            const bool let = run && !r.blind && !h.parked && (h.burst ? counted : r.armed);
            if (!let)
            {
                // Cut by its spotter: said as that, not as a skip.
                if (it.key() == stepped && !h.parked && !skipped.contains(id) && !(h.burst && cutNow.contains(id))
                    && !r.decided)
                {
                    skipped << id;
                    skippedWhy.insert(id, !run ? 2 : h.burst ? (r.held[h.hold] && !letGoSince ? 3 : 0) : 1);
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
            if (running.contains(it.key()) || !hazards.contains(it.key()) || hazards.value(it.key()).parked)
                continue;
            if (!m_hazardArmed.load(std::memory_order_acquire))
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
        for (auto it = m_callCleared.begin(); it != m_callCleared.end();)
        {
            bool reached = false;
            for (auto c = reachedCues.constBegin(); c != reachedCues.constEnd(); ++c)
                reached = reached || (c.value() == it.value() && reachedSets.value(c.key()).contains(it.key()));
            if (reached || (!m_holdStates.value(it.key()).called && !ahead.contains(it.value())
                            && !stopped.contains(it.value())))
                it = m_callCleared.erase(it);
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
        logHazard(skippedWhy.value(id) == 2 ? tr("%1 held: not fired from Run").arg(hazards.value(id).name)
                  : skippedWhy.value(id) == 0 ? tr("%1 skipped: not held").arg(hazards.value(id).name)
                  : skippedWhy.value(id) == 3 ? tr("%1 skipped: %2 not pressed after its standby call")
                                                    .arg(hazards.value(id).name, holdName(hazards.value(id).hold))
                                              : tr("%1 skipped: not armed").arg(hazards.value(id).name));
    if (stepped != Function::invalidId() && (skipped != m_hazardsSkipped || skippedWhy != m_hazardSkippedBurst))
    {
        m_hazardsSkipped = skipped;
        m_hazardSkippedBurst = skippedWhy;
        emitMachineryChanged();
    }
    logHazardOutputs(tr("cue reached"));
    // The next cue's call, now that this step is in.
    updateHazardCall();
    emitHazardsChanged();
}

QString OutputRuleKeeper::hazardSkippedText() const
{
    QStringList notHeld, notArmed, notRun;
    QMap<QString, QStringList> notCalled;       // by the hold that was not pressed
    for (quint32 id : m_hazardsSkipped)
    {
        const Fixture *fx = m_doc->fixture(id);
        const QString name = fx != nullptr ? fx->name() : tr("A hazard");
        const int why = m_hazardSkippedBurst.value(id);
        if (why == 3)
            notCalled[holdNameFor(id)] << name;
        else
            (why == 2 ? notRun : why == 0 ? notHeld : notArmed) << name;
    }
    QStringList parts;
    if (!notRun.isEmpty())
        parts << tr("%1 held — fire it from Run").arg(notRun.join(QStringLiteral(", ")));
    if (!notHeld.isEmpty())
        parts << tr("%1 skipped — not held").arg(notHeld.join(QStringLiteral(", ")));
    for (auto it = notCalled.constBegin(); it != notCalled.constEnd(); ++it)
        parts << tr("%1 skipped — %2 not pressed after its standby call")
                     .arg(it.value().join(QStringLiteral(", ")), it.key());
    if (!notArmed.isEmpty())
        parts << tr("%1 skipped — not armed").arg(notArmed.join(QStringLiteral(", ")));
    return parts.join(QStringLiteral(" · "));
}

OutputRuleKeeper::HazardState OutputRuleKeeper::hazardState() const
{
    {
        QMutexLocker locker(&m_hazardMutex);
        if (m_hazardOrder.isEmpty())
            return NoHazards;
    }
    if (hazardHeld())
        return HazardsHeld;
    return hazardsArmed() ? HazardsArmed : HazardsDisarmed;
}

QString OutputRuleKeeper::hazardChipText(bool compact) const
{
    QString state;
    switch (hazardState())
    {
        case NoHazards:
            return QString();
        case HazardsHeld:
            state = hazardsArmed() ? tr("ARMED · HELD") : tr("HELD");
            break;
        case HazardsArmed:
            state = tr("ARMED");
            break;
        case HazardsDisarmed:
            state = tr("DISARMED");
            break;
    }
    QString text = tr("Hazards: %1").arg(state);
    const QString call = hazardCallText(compact);
    if (!call.isEmpty())
        text += QStringLiteral(" · ") + call;
    const QString cut = hazardCutText(compact);
    if (!cut.isEmpty())
        text += QStringLiteral(" · ") + cut;
    const QString skipped = hazardSkippedText();
    if (!skipped.isEmpty())
        text += QStringLiteral(" · ") + skipped;
    return text;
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
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_handSaidAt.value(fixtureId, 0) < 5000)
        return;
    m_handSaidAt.insert(fixtureId, now);
    emit handHeldOnHazard(burst
        ? tr("%1 is a hazard (Burst): a slider or the desk never drives it. Only a cue fires it, at the "
             "cue's level, while the spotter holds Hazard hold.").arg(name)
        : tr("%1 is a hazard (Running): a slider or the desk never drives it. Only a cue fires it, at "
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
        u->setOutputRules(i < bits.size() ? bits.at(i) : QByteArray());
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
