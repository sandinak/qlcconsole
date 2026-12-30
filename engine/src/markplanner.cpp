/*
  Q Light Controller Plus
  markplanner.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include "markplanner.h"

#include <algorithm>

#include <QHash>

#include "doc.h"
#include "fixture.h"
#include "qlcchannel.h"
#include "inputoutputmap.h"
#include "universe.h"
#include "markeffect.h"
#include "cueoutput.h"
#include "cuelookahead.h"
#include "monitorproperties.h"
#include "collection.h"
#include "blocking.h"
#include "chaser.h"
#include "showtreecontroller.h"
#include "shutterautoopen.h"

MarkPlanner::MarkPlanner(Doc *doc, MarkEffect *mark, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_mark(mark)
{
    m_timer.setInterval(TICK_MS);
    connect(&m_timer, &QTimer::timeout, this, &MarkPlanner::evaluate);
    // Runs regardless of isEnabled(): dangle detection (below) has to see
    // manual marks too, not just the auto-MIB pre-sets this class creates.
    m_timer.start();
}

void MarkPlanner::setEnabled(bool enable)
{
    if (enable == m_enabled)
        return;
    m_enabled = enable;
    if (enable)
    {
        evaluate();          // act at once, don't wait a tick
    }
    else
    {
        const bool had = !m_planned.isEmpty();
        clearPlanned();      // release our pre-sets; manual marks stay
        if (had)
            emit plannedChanged(0);
    }
    emit enabledChanged(enable);
}

void MarkPlanner::letGo()
{
    if (m_planned.isEmpty())
        return;
    clearPlanned();
    emit plannedChanged(0);
}

void MarkPlanner::clearPlanned(bool handOver)
{
    noteStarted();
    QSet<quint32> kept;
    for (quint32 fid : std::as_const(m_planned))
        if (m_mark != nullptr && m_mark->isMarked(fid))
        {
            if (handOver && handingOver(fid))
            {
                kept.insert(fid);
                continue;
            }
            m_mark->unmarkFixture(fid);
            letGoOf(fid);
        }
    m_planned = kept;
    m_shutterHeld.intersect(kept);
    for (auto it = m_before.begin(); it != m_before.end();)
        it = kept.contains(it.key()) ? std::next(it) : m_before.erase(it);
    for (auto it = m_plannedFor.begin(); it != m_plannedFor.end();)
        it = kept.contains(it.key()) ? std::next(it) : m_plannedFor.erase(it);
}

void MarkPlanner::noteStarted()
{
    for (auto it = m_plannedFor.begin(); it != m_plannedFor.end(); ++it)
    {
        const Function *f = m_doc != nullptr ? m_doc->function(it->function) : nullptr;
        const bool running = f != nullptr && f->isRunning();
        if (!running)
            it->wasRunning = false;     // stopped elsewhere: a start from now is a GO
        else if (!it->wasRunning && atItsStep(*it))
            it->started = true;
    }
}

void MarkPlanner::slotFunctionRunning(quint32 id)
{
    /* running() is a fresh start (preRun): one running when it was planned
       has stopped and started again since. A GO when its own list is at its
       step; started by anything else (a button, a Show, a collection) it
       is not this list's GO */
    for (auto it = m_plannedFor.begin(); it != m_plannedFor.end(); ++it)
        if (it->function == id)
        {
            it->wasRunning = false;
            if (atItsStep(*it))
                it->started = true;
        }
}

bool MarkPlanner::atItsStep(const PlannedFor &p) const
{
    if (p.chaserId == Function::invalidId())
        return true;                    // a Show's item: running is playing
    const Chaser *list = m_doc != nullptr ? qobject_cast<const Chaser *>(m_doc->function(p.chaserId))
                                          : nullptr;
    return list != nullptr && list->isRunning() && list->currentStepIndex() == p.step;
}

void MarkPlanner::letGoOf(quint32 fid)
{
    /* Its cue was GO'd into: it played, and the fixture was (or is being)
       lit by it -- what the pre-set held is that cue's, and a lit fixture
       is never touched (put back now, it would move on stage: a second GO
       straight after stops the first cue, and its values settle at once).
       Only a cue that never started gets the fixture's old look back. */
    /* Nor is one lit now by another cue -- a jump straight to a cue that
       lights it: that cue's own values take it as they are; put back, it
       would move on stage. Only a fixture still dark gets its old look
       back, before anything shows it (UX-70). */
    const bool started = m_plannedFor.value(fid).started;
    if (started || !darkNow(fid))
    {
        m_before.remove(fid);
        m_plannedFor.remove(fid);
    }
    else
        putBack(fid);
}

bool MarkPlanner::darkNow(quint32 fid) const
{
    const Fixture *fxi = m_doc != nullptr ? m_doc->fixture(fid) : nullptr;
    if (fxi == nullptr)
        return true;
    // Lit, or nothing says (its mode changed since): not touched
    return darknessOf(fxi, m_doc->inputOutputMap()->universes()) != Lit;
}

MarkPlanner::Darkness MarkPlanner::darknessOf(const Fixture *fxi, const QList<Universe *> &unis) const
{
    const QVector<CueOutput::LightChannel> light = CueOutput::lightChannels(fxi);
    bool dark = !light.isEmpty();
    for (const CueOutput::LightChannel &l : light)
    {
        if (l.darkAt(liveValue(unis, int(fxi->universe()), int(fxi->address()) + int(l.channel))))
            continue;
        if (l.ring)
            return Lit;                 // no shutter covers it
        dark = false;
    }
    if (dark)
        return DimmerDown;
    const QVector<quint32> shutters = ShutterAutoOpen::closingShutters(fxi);
    if (shutters.isEmpty())
        return Lit;
    for (quint32 c : shutters)
    {
        // Post-Grand-Master: an auto-opened shutter is open on stage.
        const quint32 abs = fxi->universeAddress() + c;
        const int u = int(abs >> 9);
        const uchar v = (u < unis.size() && unis.at(u) != nullptr)
                ? unis.at(u)->settledPostGMValue(int(abs & 511)) : 0;
        if (!ShutterAutoOpen::closesAt(fxi->channel(c), v))
            return Lit;                 // a shutter open
    }
    return ShutterClosed;
}

bool MarkPlanner::handingOver(quint32 fid) const
{
    /* GO'd into the cue it was for: that cue plays, and the fixture is lit
       -- the mark hands it over (MarkEffect) -- once a frame with its level
       has gone out. Until then the pre-set stays: what the cue draws on its
       own a frame later (a WLED look's effect) is not there yet, and let go
       of and put back, the fixture would come up in its old look for that
       frame. A busy machine widens that gap past a re-plan (every 300 ms).
       Not lit after all: the cue stops (or the list moves on), and the
       mark is let go of -- the look the cue played stays (letGoOf()). */
    if (m_doc == nullptr || !m_plannedFor.contains(fid))
        return false;
    const PlannedFor p = m_plannedFor.value(fid);
    const Function *forCue = m_doc->function(p.function);
    if (forCue == nullptr || p.wasRunning || !forCue->isRunning())
        return false;
    return atItsStep(p);
}

QHash<quint32, uchar> MarkPlanner::withoutShutters(const Fixture *fxi,
                                                   const QHash<quint32, uchar> &values)
{
    QHash<quint32, uchar> out = values;
    for (auto it = out.begin(); it != out.end(); )
    {
        const QLCChannel *ch = fxi->channel(it.key());
        if (ch != nullptr && ch->group() == QLCChannel::Shutter)
            it = out.erase(it);
        else
            ++it;
    }
    return out;
}

void MarkPlanner::putBack(quint32 fid)
{
    const QHash<quint32, uchar> before = m_before.take(fid);
    m_plannedFor.remove(fid);
    Fixture *fxi = m_doc != nullptr ? m_doc->fixture(fid) : nullptr;
    if (fxi == nullptr || !fxi->isPatched() || before.isEmpty())
        return;
    /* The mark's fader no longer has them (unmarkFixture() takes them out
       at once), so nothing writes them back: written here, between two
       frames, as a patch writes a channel's default. */
    const QList<Universe *> unis = m_doc->inputOutputMap()->universes();
    for (auto it = before.constBegin(); it != before.constEnd(); ++it)
    {
        const quint32 abs = fxi->universeAddress() + it.key();
        const int uni = int(abs >> 9);
        if (uni < unis.size() && unis.at(uni) != nullptr)
            unis.at(uni)->setChannelDefaultValue(ushort(abs & 511), it.value());
    }
}

uchar MarkPlanner::liveValue(const QList<Universe*> &unis, int uni, int absAddr) const
{
    if (uni < 0 || uni >= unis.size() || unis.at(uni) == nullptr)
        return 0;
    if (absAddr < 0 || absAddr >= UNIVERSE_SIZE)
        return 0;
    // A finished frame's: one being built has a lit dimmer at 0, and a
    // fixture taken for dark is moved, on stage.
    return unis.at(uni)->settledPreGMValue(absAddr);
}

QHash<quint32, CueOutput::FixtureCue> MarkPlanner::cueOutput(quint32 functionId) const
{
    /* Its targets where it has them (Collection::preRun() sets it), not where
       the cue playing does -- nor where the plot shows them, which is what
       this thread reads. */
    const Collection *cue = qobject_cast<const Collection *>(m_doc->function(functionId));
    const quint32 blocking = cue != nullptr ? cue->blocking() : UINT_MAX;
    BlockingScope scope(blocking != UINT_MAX ? blocking : m_doc->monitorProperties()->liveBlocking(),
                        BlockingScope::AsItPlays);
    return CueOutput::computeCues(m_doc, functionId, &m_wledLooks);
}

QList<quint32> MarkPlanner::dangleFixtures() const
{
    if (m_doc == nullptr || m_mark == nullptr)
        return QList<quint32>();

    const QList<quint32> marked = m_mark->markedFixtures();
    if (marked.isEmpty())
        return QList<quint32>();

    // Union of every fixture lit by any cue within the lookahead horizon —
    // not just the nearest one, so a mark aimed two cues out still counts.
    const QList<CueLookahead::UpcomingCue> cues =
        CueLookahead::upcoming(m_doc, HORIZON_MS);

    QSet<quint32> litSoon;
    for (const CueLookahead::UpcomingCue &cue : cues)
    {
        const QHash<quint32, CueOutput::FixtureCue> cueOut = cueOutput(cue.functionId);
        for (auto it = cueOut.constBegin(); it != cueOut.constEnd(); ++it)
            if (it.value().lit)
                litSoon.insert(it.key());
    }

    QList<quint32> dangling;
    for (quint32 fid : marked)
        if (!litSoon.contains(fid) && !(m_planned.contains(fid) && handingOver(fid)))
            dangling << fid;
    std::sort(dangling.begin(), dangling.end());
    return dangling;
}

void MarkPlanner::updateDangleDetection()
{
    const QList<quint32> current = dangleFixtures();
    if (current == m_lastDangling)
        return;
    m_lastDangling = current;
    emit dangleFixturesChanged(current);
}

void MarkPlanner::evaluate()
{
    const QSet<quint32> before = m_planned;
    m_wledLooks.beginPass();
    evaluatePlan();
    m_wledLooks.endPass();
    if (m_planned != before)
        emit plannedChanged(int(m_planned.size()));
}

bool MarkPlanner::wantsMoveInBlack(const CueLookahead::UpcomingCue &cue) const
{
    const ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    if (st == nullptr)
        return m_enabled;
    return st->moveInBlackForNext(cue.chaserId, cue.step, cue.functionId, m_enabled);
}

void MarkPlanner::evaluatePlan()
{
    updateDangleDetection();

    if (m_doc == nullptr || m_mark == nullptr)
        return;
    // Off for the show and no cue list says On: nothing to plan (cheap, as
    // before Q38).
    ShowTreeController *st = m_doc->showTree();
    if (!m_enabled && (st == nullptr || !st->anyListMoveInBlackOn()))
    {
        clearPlanned();
        return;
    }

    /* A mark auto-releases on reveal; prune those from our owned set
       first. Revealed by the cue it was for, that cue has its values now.
       Revealed by another -- a jump straight to a cue that lights it --
       what the pre-set held is not that cue's: put back. */
    const QList<quint32> stillMarkedList = m_mark->markedFixtures();
    const QSet<quint32> stillMarked(stillMarkedList.begin(), stillMarkedList.end());
    QSet<quint32> letGo = m_planned;
    letGo.subtract(stillMarked);
    noteStarted();
    for (quint32 fid : std::as_const(letGo))
        letGoOf(fid);
    m_planned.intersect(stillMarked);
    m_shutterHeld.intersect(m_planned);

    const QList<CueLookahead::UpcomingCue> cues =
        CueLookahead::upcoming(m_doc, HORIZON_MS);
    if (cues.isEmpty())
    {
        clearPlanned(true);  // nothing driving cues → no pre-sets (a GO into the last one hands over)
        return;
    }
    const CueLookahead::UpcomingCue cue = cues.first();
    // Not into this cue (its list is Off, the cue says don't, or the show
    // is off and the list doesn't say On): release what we pre-set.
    if (!wantsMoveInBlack(cue))
    {
        clearPlanned(true);
        return;
    }
    // Too soon to move in black? Leave existing pre-sets be, add nothing new.
    if (cue.fireInMs < m_darkGapMs)
        return;

    /* A WLED's next effect, speed, palette and colours are the look's
       (WledLookCache), not the scene's: moved in black too, so the GO is
       its brightness alone (UX-73). */
    const QHash<quint32, CueOutput::FixtureCue> cueOut = cueOutput(cue.functionId);

    QList<Universe*> unis = m_doc->inputOutputMap()->claimUniverses();

    QSet<quint32> desired;
    QHash<quint32, QHash<quint32, uchar>> holdValues;
    /* What each channel a pre-set is about to hold reads now, before it
       does (for putBack()); a channel it already holds keeps its first. */
    auto noteBefore = [&](quint32 fid, Fixture *fxi, const QHash<quint32, uchar> &values) {
        QHash<quint32, uchar> &was = m_before[fid];
        for (auto vit = values.constBegin(); vit != values.constEnd(); ++vit)
        {
            if (was.contains(vit.key()))
                continue;
            const quint32 abs = fxi->universeAddress() + vit.key();
            was.insert(vit.key(), liveValue(unis, int(abs >> 9), int(abs & 511)));
        }
        PlannedFor &p = m_plannedFor[fid];
        if (p.function != cue.functionId || p.chaserId != cue.chaserId || p.step != cue.step)
        {
            p.function = cue.functionId;
            p.chaserId = cue.chaserId;
            p.step = cue.step;
            const Function *f = m_doc->function(cue.functionId);
            p.wasRunning = f != nullptr && f->isRunning();
            p.started = false;
            if (f != nullptr)
                connect(f, &Function::running, this, &MarkPlanner::slotFunctionRunning,
                        Qt::UniqueConnection);
        }
        else if (p.wasRunning)
        {
            // Running elsewhere when it was planned, stopped since: a GO now is one
            const Function *f = m_doc->function(cue.functionId);
            if (f == nullptr || !f->isRunning())
                p.wasRunning = false;
        }
    };

    for (auto it = cueOut.constBegin(); it != cueOut.constEnd(); ++it)
    {
        const quint32 fid = it.key();
        const CueOutput::FixtureCue &fc = it.value();
        if (!fc.lit)
            continue;                        // cue doesn't light it → nothing to pre-empt

        Fixture *fxi = m_doc->fixture(fid);
        if (fxi == nullptr || !fxi->isPatched())
            continue;
        // Show only: never pre-set -- a laser's mode channel may be what
        // turns it on. Only the GO drives it.
        if (fxi->outputRules() & Fixture::ShowOnly)
            continue;
        if (CueOutput::lightChannels(fxi).isEmpty() && ShutterAutoOpen::closingShutters(fxi).isEmpty())
            continue;                        // nothing that can keep it dark

        // Handed over to the cue it was for, which plays now: not this one's.
        if (m_planned.contains(fid) && m_plannedFor.value(fid).function != cue.functionId
            && handingOver(fid))
            continue;
        // Already ours → keep it (and refresh values for the current next-cue).
        // Skip the "would move" test: the mark itself now drives the non-intensity
        // channels, so they'd read as matching and it would oscillate.
        if (m_planned.contains(fid))
        {
            const QHash<quint32, uchar> hold = m_shutterHeld.contains(fid)
                    ? withoutShutters(fxi, fc.nonIntensity) : fc.nonIntensity;
            desired.insert(fid);
            holdValues.insert(fid, hold);
            noteBefore(fid, fxi, hold);
            continue;
        }

        const int uni = int(fxi->universe());
        /* Dark right now? Its dimmers down, or its shutter closed. A dimmer
           keeps it dark while the shutter is pre-set with the rest (the GO
           brings the level); a closed shutter keeps it dark only while it
           stays closed, so then the shutter is left alone (shutterHeld) and
           the cue opens it. */
        const Darkness darkness = darknessOf(fxi, unis);
        if (darkness == Lit)
            continue;
        const bool shutterDark = darkness == ShutterClosed;
        const QHash<quint32, uchar> hold = shutterDark
                ? withoutShutters(fxi, fc.nonIntensity) : fc.nonIntensity;
        // Would it actually move? (else pre-setting is pointless)
        bool moves = false;
        for (auto vit = hold.constBegin(); vit != hold.constEnd(); ++vit)
        {
            if (liveValue(unis, uni, int(fxi->address()) + int(vit.key())) != vit.value())
            { moves = true; break; }
        }
        if (!moves)
            continue;
        // A manual mark already owns it — don't fight the operator.
        if (m_mark->isMarked(fid))
            continue;

        desired.insert(fid);
        holdValues.insert(fid, hold);
        noteBefore(fid, fxi, hold);
        if (shutterDark)
            m_shutterHeld.insert(fid);
        else
            m_shutterHeld.remove(fid);
    }

    m_doc->inputOutputMap()->releaseUniverses(false);

    // Drop the planner's marks that are no longer wanted (cue advanced / changed).
    QSet<quint32> toRelease = m_planned;
    toRelease.subtract(desired);
    QSet<quint32> handedOver;
    for (quint32 fid : toRelease)
    {
        if (!m_mark->isMarked(fid))
            continue;
        if (handingOver(fid))
        {
            handedOver.insert(fid);
            continue;
        }
        m_mark->unmarkFixture(fid);
        letGoOf(fid);
    }

    // Apply / refresh the desired pre-sets.
    for (quint32 fid : desired)
        m_mark->markFixture(fid, holdValues.value(fid));

    m_planned = desired + handedOver;
    m_shutterHeld.intersect(m_planned);
}
