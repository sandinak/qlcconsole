/*
  Q Light Controller Plus
  controlmapjobs.cpp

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

/* The board jobs (board Q355, docs/features/control-surfaces.md "What a
   control can do"): what a control of a board can be given besides a
   show's scene, cue or hit -- Sub GO, Fade and stop, Blackout, Blind, Flash
   a group, Next / Previous song, Edit Live's Store, Clear the selection,
   Tap, and on a fader a group's level, the effects' speed or their size.
   Each acts through the one place that owns it (ShowControl for a run
   command, FixtureRest for Fade and stop, the InputOutputMap for Blackout,
   the UI's Blind button, the group masters, the speed masters, Edit Live),
   never a copy of it here. The dangerous ones take two controls (the
   operator rules: Shift held, as Shift+STOP); Blackout is held for a
   second where the Blackout key guard says (BlackoutKeyGuard, Q369). */

#include <algorithm>
#include <QTimer>
#include <climits>

#include "outputrulekeeper.h"
#include "groupmasters.h"
#include "showtreecontroller.h"
#include "effectscriptrunner.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "inputoutputmap.h"
#include "surfaceboardlog.h"
#include "boardtransport.h"
#include "surfacelayout.h"
#include "surfacesetup.h"
#include "speedmasters.h"
#include "steadyclock.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "outputlayer.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "fadechannel.h"
#include "inputpatch.h"
#include "controlmap.h"
#include "hitbuttons.h"
#include "deskrecord.h"
#include "boardtransport.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "p1mscreen.h"
#include "spotterstatus.h"
#include "blackoutkeyguard.h"
#include "editlive.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

namespace
{
const quint32 kNone = 0xFFFFFFFF;
/** The most a hand moves a motor fader between two of its reports (0..255),
 *  as in boardtransport.cpp. */
const int kFaderStep = 32;
}

bool ControlMap::blindIsOn() const
{
    if (m_blindOn)
        return m_blindOn();
    const InputOutputMap *iom = m_doc->inputOutputMap();
    return iom != nullptr && iom->outputInhibited();
}

quint32 ControlMap::shiftChannelOf(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString profile = iom != nullptr && !isComputerControl(universe) ? iom->boardProfileName(universe) : QString();
    return profile.isEmpty() ? kNone : SurfaceLayout::forProfile(profile).shiftChannel();
}

void ControlMap::noteShift(quint32 universe, quint32 channel, uchar value)
{
    const quint32 shift = shiftChannelOf(universe);
    if (shift == kNone || shift != channel)
        return;
    const bool was = m_shiftDown.contains(universe);
    if (value > 0)
        m_shiftDown.insert(universe);
    else
        m_shiftDown.remove(universe);
    if (was != (value > 0))
        slotLampsMayHaveChanged();
}

const ControlMap::Binding *ControlMap::faderJobOn(quint64 k) const
{
    // This computer's console job has its control (Q309): the show's is not heard there.
    if (const Binding *dj = deskJobAt(k))
        return isFaderJob(dj->target.type) ? dj : nullptr;
    for (int i : m_byControl.value(k))
        if (isFaderJob(m_bindings.at(i).target.type))
            return &m_bindings.at(i);
    return nullptr;
}

int ControlMap::songStep(int dir) const
{
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    if (st == nullptr || sc == nullptr)
        return -1;
    const quint32 lid = runList();
    const ShowTree::CueList *list = st->cueList(lid);
    if (list == nullptr)
        return -1;
    Chaser *chaser = targetChaser(Binding(0, 0, cueList(lid)));
    if (chaser == nullptr || chaser->stepsCount() == 0)
        return -1;
    const QList<ShowTree::Section> sections = st->sections(lid);
    if (sections.isEmpty())
        return -1;
    /* Each step's song, in the order the list plays them (a running order
       moves the steps, never the cues: Q190 ro). A cue with sub-cues plays
       their chaser as its step. */
    // What each step plays -> its cue's song: one walk of each, not one per pair.
    QHash<quint32, int> songOfFunction;
    for (int i = 0; i < list->cues.size(); ++i)
    {
        const ShowTree::Cue &c = list->cues.at(i);
        const int sec = ShowTree::sectionOfIndex(sections, i);
        songOfFunction.insert(c.collection, sec);
        if (const ShowTree::CueList *subs = st->cueList(st->subCueList(c.id)))
            songOfFunction.insert(subs->chaser, sec);
    }
    QVector<int> song(chaser->stepsCount(), -1);
    for (int s = 0; s < chaser->stepsCount(); ++s)
        if (const ChaserStep *step = chaser->stepAt(s))
            song[s] = songOfFunction.value(step->fid, -1);
    // From the cue playing, else the one GO would play.
    int from = chaser->isRunning() ? chaser->currentStepIndex() : sc->standbyStep(chaser);
    if (from < 0 || from >= song.size())
        from = dir > 0 ? -1 : song.size();
    const int cur = from >= 0 && from < song.size() ? song.at(from) : -2;
    if (dir > 0)
    {
        for (int s = from + 1; s < song.size(); ++s)
            if (song.at(s) >= 0 && song.at(s) != cur && (s == 0 || song.at(s - 1) != song.at(s)))
                return s;
        return -1;
    }
    // The start of this song, then the start of the one before it.
    int r = qMin(from, int(song.size()));
    while (r > 0 && r < song.size() && song.at(r - 1) == cur)
        --r;
    int p = r - 1;
    while (p >= 0 && song.at(p) < 0)
        --p;
    if (p < 0)
        return -1;
    const int prev = song.at(p);
    while (p > 0 && song.at(p - 1) == prev)
        --p;
    return p;
}

void ControlMap::flashGroup(quint32 groupId, bool on)
{
    if (on)
        m_flashHeld.insert(groupId);
    else if (!m_flashHeld.remove(groupId))
        return;
    /* A Flash is at full: the group's master does not scale it while it is held. */
    if (GroupMasters *gm = m_doc->groupMasters())
        gm->setFlashed(m_flashHeld);
    if (m_flashLayer == nullptr)
    {
        if (m_flashHeld.isEmpty())
            return;
        // Over the cues (Flashing), under the Simple Desk; a press is not
        // the show, so a Show-only fixture stays safe.
        m_flashLayer = new OutputLayer(m_doc, Universe::Flashing, 0, QStringLiteral("Flash"));
        m_flashLayer->setHoldsShowOnly(true);
    }
    /* The emergency stop lets go of a Flash held through it (E7, as the
       Simple Desk and the VC sliders): its key still down is no new press.
       The keeper is made after this map, so connected here. */
    if (on)
        if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
            connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, &ControlMap::dropFlashes,
                    Qt::UniqueConnection);
    /* Every held group's intensity at full: the dimmer and the red, green,
       blue and white of a head with none. Cyan, magenta and yellow are left
       (full is dark for them). */
    QList<OutputLayer::Level> levels;
    QSet<quint64> seen;
    for (quint32 gid : std::as_const(m_flashHeld))
    {
        const FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g == nullptr)
            continue;
        for (quint32 fid : g->fixtureList())
        {
            const Fixture *fxi = m_doc->fixture(fid);
            if (fxi == nullptr || fxi->fixtureMode() == nullptr)
                continue;
            /* A press is not a run: stage machinery, a one-shot (a kabuki
               drop), a switch (a relay, the house lights) and a hazard move
               only when a run plays them (FixtureRest::freezesOnStop()). */
            if (FixtureRest::freezesOnStop(fxi) || FixtureRest::isHazard(fxi))
                continue;
            for (quint32 c = 0; c < fxi->channels(); ++c)
            {
                const QLCChannel *ch = fxi->channel(c);
                if (ch == nullptr || ch->group() != QLCChannel::Intensity)
                    continue;
                if (ch->colour() == QLCChannel::Cyan || ch->colour() == QLCChannel::Magenta
                    || ch->colour() == QLCChannel::Yellow)
                    continue;
                const quint64 k = (quint64(fid) << 32) | c;
                if (seen.contains(k))
                    continue;
                seen.insert(k);
                levels.append({ fid, c, uchar(255) });
            }
        }
    }
    m_flashChannels = int(levels.size());
    if (levels.isEmpty())
        m_flashLayer->clear();
    else
        m_flashLayer->set(levels);
    // The group's motor fader shows the flash (full), and its level again after.
    for (const Binding &b : std::as_const(m_bindings))
        if (b.target.type == GroupLevelTarget && b.target.id == groupId)
            sendFaderToMotor(b, false);
    slotLampsMayHaveChanged();
}

void ControlMap::dropFlashes()
{
    if (m_flashHeld.isEmpty())
        return;
    const QSet<quint32> were = m_flashHeld;
    m_flashHeld.clear();
    m_flashChannels = 0;
    if (GroupMasters *gm = m_doc->groupMasters())
        gm->setFlashed(m_flashHeld);
    if (m_flashLayer != nullptr)
        m_flashLayer->clear();
    // The motors back at their masters' levels.
    for (const Binding &b : std::as_const(m_bindings))
        if (b.target.type == GroupLevelTarget && were.contains(b.target.id))
            sendFaderToMotor(b, false);
    slotLampsMayHaveChanged();
}

bool ControlMap::pressJob(const Binding &b)
{
    const quint64 k = key(b.universe, b.channel);
    const TargetType type = b.target.type;
    const QString what = targetName(b.target);
    SurfaceBoardLog *log = !isKey(b) && m_doc->surfaceSetup() != nullptr ? m_doc->surfaceSetup()->boardLog()
                                                                         : nullptr;
    /* Two controls for a dangerous job (the operator rules): the board's
       Shift held, as Shift+STOP. Alone it does nothing, and says so. The
       Design / Operate key is one in Operate (a mode switch there takes two
       controls, as the board's own mode keys). */
    if (isGuardedJob(type) || (type == DesignOperateTarget && m_doc->mode() == Doc::Operate))
    {
        /* On the Shift key itself (a show file's, a Learn's: the map never
           offers it) its own press would be both controls: never. */
        const bool onShift = !isKey(b) && b.channel == shiftChannelOf(b.universe);
        const bool shift = isKey(b) ? (b.channel & quint32(Qt::ShiftModifier)) != 0
                                    : isShiftHeld(b.universe) && !onShift;
        /* Update Cue's key pressed alone is Replay, in Design (the X-Touch's
           REPLACE): that press did nothing, so no key changes its job. */
        if (!shift && !onShift && !isKey(b) && type == UpdateCueTarget && m_doc->mode() == Doc::Design
            && m_doc->showTree() != nullptr)
        {
            QString why;
            const bool ok = m_doc->showTree()->askReplay(&why);
            if (log != nullptr)
                log->note(b.universe, ok ? tr("Replay") : tr("Replay refused: %1").arg(why));
            if (!ok)
                say(k, why);
            return ok;
        }
        if (!shift)
        {
            const bool hasShift = isKey(b) || shiftChannelOf(b.universe) != kNone;
            if (log != nullptr)
                log->note(b.universe, tr("%1 refused: Shift is not held").arg(what));
            if (onShift)
                say(k, tr("%1 is on the Shift key itself, so it never fires: give it another key "
                          "(Control ▸ Control Surfaces…).").arg(what));
            else
                say(k, hasShift ? tr("%1 takes two controls: hold Shift and press %2. Alone it does nothing.")
                                      .arg(what, controlName(b.universe, b.channel))
                                : tr("%1 takes two controls, and this board has no Shift key: give it to a "
                                     "board that has one (Control ▸ Control Surfaces…).").arg(what));
            return false;
        }
    }
    /* Blackout on the board's Shift key itself (a show file's, a Learn's:
       the map never offers it) would arm with every Shift+STOP: never. */
    if (type == BlackoutTarget && !isKey(b) && b.channel == shiftChannelOf(b.universe))
    {
        if (log != nullptr)
            log->note(b.universe, tr("%1 refused: it is on the Shift key").arg(what));
        say(k, tr("%1 is on the Shift key itself, so it never fires: give it another key "
                  "(Control ▸ Control Surfaces…).").arg(what));
        return false;
    }
    if (log != nullptr)
        log->note(b.universe, tr("%1: pressed").arg(what));

    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControl *sc = m_doc->showControl();
    bool acted = false;
    switch (type)
    {
        case SubGoTarget:
        {
            Chaser *chaser = targetChaser(Binding(0, 0, cueList(runList())));
            if (chaser == nullptr)
            {
                say(k, tr("Sub GO: the Run tab has no cue list to play."));
                break;
            }
            ShowControl::Request r;
            r.command = ShowControl::SubGo;
            r.chaser = chaser->id();
            /* A board's key (the X-Touch's F1): a hit plays while it is held
               (bench 12-17: momentary; a latch is a sub-cue's job). Another
               control keeps the hit's own Toggle / Flash. */
            r.held = !isKey(b) && m_transport != nullptr && m_transport->isBoard(b.universe);
            // The one run path, and its double-GO guard (ShowControl::run()).
            /* A refusal is said, never a silent key (bench X10): the run's
               own reason ("cue 1.0.2 has no sub-cues on Sub GO", "... isn't
               playing", "end of ...") is caught as it is given. */
            QString refusal, hitLine;
            QMetaObject::Connection reason;
            if (sc != nullptr)
                reason = connect(sc, &ShowControl::commandHandled, this,
                                 [&refusal, &hitLine](const QString &line, bool done)
                                 {
                                     if (!done)
                                         refusal = line.section(QStringLiteral(" — "), -1);
                                     else if (line.startsWith(QStringLiteral("Sub GO: hit")))
                                         hitLine = line;
                                 });
            const bool ran = sc != nullptr && sc->run(r, ShowControl::RouteControlMap);
            disconnect(reason);
            if (ran)
            {
                // A cue with no sub-cues fired its hit: the footer names it.
                emit fired(hitLine.isEmpty() ? tr("Sub GO") : hitLine);
                acted = true;
            }
            else
                say(k, refusal.isEmpty() ? tr("Sub GO: nothing to Sub GO.") : tr("Sub GO: %1.").arg(refusal));
            break;
        }
        case FadeStopTarget:
        {
            // The toolbar's Fade and stop, the same code (FixtureRest::stopAll()).
            const quint32 seconds = qBound(quint32(1), b.target.id, quint32(600));
            FixtureRest::stopAll(m_doc, int(seconds * 1000));
            emit fired(tr("Fade and stop: everything fades out over %1 s").arg(seconds));
            acted = true;
            break;
        }
        case BlackoutTarget:
            /* One rule for every Blackout key (Q369): held for a second
               where the guard says (in Operate by default), else at once.
               Its release lets go of an arming (releaseJob()); the fired
               line comes from the guard's toggle. */
            if (iom != nullptr)
            {
                m_blackoutGuard->press(QStringLiteral("map:%1").arg(k), isKey(b) ? kNone : b.universe,
                                       controlName(b.universe, b.channel));
                acted = true;
            }
            break;
        case BlindTarget:
            // The console's Blind button: a mute in Design, the Blind view in Operate.
            if (m_blindToggle)
                m_blindToggle();
            else if (iom != nullptr)
                iom->setOutputInhibited(!iom->outputInhibited());
            emit fired(blindIsOn() ? tr("Blind on") : tr("Blind off"));
            acted = true;
            break;
        case CycleTimelineTarget:
            // The Shows timeline's Cycle, as its button and C.
            if (m_transport == nullptr || !m_transport->toggleTimelineCycle())
            {
                emit fired(tr("Cycle: no Timeline open"));
                break;
            }
            emit fired(m_transport->timelineCycleOn() ? tr("Cycle on") : tr("Cycle off"));
            acted = true;
            break;
        case FlashGroupTarget:
            if (m_doc->fixtureGroup(b.target.id) == nullptr)
                break;
            flashGroup(b.target.id, true);
            emit fired(what);
            return true;        // its release lets go
        case NextSongTarget:
        case PreviousSongTarget:
        {
            const int dir = type == NextSongTarget ? 1 : -1;
            const int step = songStep(dir);
            Chaser *chaser = targetChaser(Binding(0, 0, cueList(runList())));
            if (step < 0 || chaser == nullptr || sc == nullptr)
            {
                say(k, dir > 0 ? tr("Next song: there is no song after this one in the Run tab's list.")
                               : tr("Previous song: there is no song before this one in the Run tab's list."));
                break;
            }
            /* On standby, never played: GO plays it (a cue list is never
               changed from a board, only where it stands). */
            ShowControl::Request r;
            r.command = ShowControl::Load;
            r.chaser = chaser->id();
            r.cue = ShowControl::cueName(chaser, step, -1);
            if (sc->run(r, ShowControl::RouteControlMap))
            {
                emit fired(tr("%1: cue %2 is next").arg(what, r.cue));
                acted = true;
            }
            break;
        }
        case EditLiveStoreTarget:
        {
            QString why;
            if (m_editLive->store(&why))
            {
                emit fired(tr("Edit Live: stored"));
                acted = true;
            }
            else
            {
                say(k, why.isEmpty() ? tr("Edit Live: nothing to store.") : tr("Edit Live: %1").arg(why));
            }
            break;
        }
        case RecordCueTarget:
        case UpdateCueTarget:
        {
            /* What the encoders turned on the Show Tree's open layer, kept in
               the cue (Record) or where it tracks from (Update). An edit: never
               in Operate (rule 8), refused and said there. */
            BoardCueEdit *edit = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
            QString why;
            if (edit != nullptr && (type == RecordCueTarget ? edit->record(&why) : edit->update(&why)))
            {
                emit fired(what);
                acted = true;
            }
            else
            {
                if (log != nullptr && !why.isEmpty())
                    log->note(b.universe, tr("%1 refused: %2").arg(what, why));
                say(k, why.isEmpty() ? tr("%1: nothing to keep.").arg(what) : why);
            }
            break;
        }
        case ClearSelectionTarget:
            if (ProgrammerController *pc = m_doc->programmer())
            {
                pc->clearProgrammerSelection();
                emit fired(tr("Selection cleared"));
                acted = true;
            }
            break;
        case TapTarget:
            if (SpeedMasters *sm = m_doc->speedMasters())
            {
                if (int(b.target.id) < sm->count() && sm->tap(int(b.target.id)))
                {
                    emit fired(what);
                    acted = true;
                }
                else
                {
                    say(k, tr("%1: it follows another clock, so it is not tapped.").arg(what));
                }
            }
            break;
        case DesignOperateTarget:
        {
            /* The app's mode, its own way (bench XT25): Operate with its
               checks, or back to Design with its question on the screen. */
            const bool toOperate = m_doc->mode() != Doc::Operate;
            emit fired(toOperate ? tr("Design / Operate: to Operate")
                                 : tr("Design / Operate: back to Design? (answer on the screen)"));
            emit modeSwitchAsked(toOperate);
            acted = true;
            break;
        }
        case FireHitTarget:
        {
            ShowTreeController *st = m_doc->showTree();
            const quint32 hit = st != nullptr ? st->nextHitToFire() : kNone;
            if (hit == kNone || !st->pressHit(hit))
            {
                say(k, tr("Fire Hit: %1").arg(st != nullptr ? st->noHitText() : QString()));
                break;
            }
            st->hitTurnTaken();
            m_fireHeld.insert(k, hit);
            emit fired(hitOnText(hit, targetName(ControlMap::hit(hit)),
                                 st->firedHits().contains(hit) || st->isPreviewOnStage()));
            slotLampsMayHaveChanged();
            return true;        // its release lets go
        }
        case HitButtonTarget:
        {
            ShowTreeController *st = m_doc->showTree();
            const quint32 hit = st != nullptr ? st->hitOnButton(int(b.target.id)) : kNone;
            if (hit == kNone || !st->pressHit(hit))
            {
                // Nothing there: nothing plays, never another hit.
                say(k, st != nullptr ? st->noHitOnButtonText(int(b.target.id)) : QString());
                break;
            }
            m_fireHeld.insert(k, hit);
            emit fired(hitOnText(hit, targetName(ControlMap::hit(hit)),
                                 st->firedHits().contains(hit) || st->isPreviewOnStage()));
            slotLampsMayHaveChanged();
            return true;        // its release lets go
        }
        case SpotterStatusTarget:
        {
            /* A lamp only (board Q413 A): a press never holds, arms or kills.
               The footer names the spotter and the state, nothing more. */
            bool urgent = false;
            const SpotterStatus::State st = spotterStatusOf(b, &urgent);
            if (spotterIndex(b.target.id) < 0)
                emit fired(tr("Spotter status: gone (that spotter was removed from the show)"));
            else
                emit fired(tr("%1: %2").arg(statusSpotterName(b), SpotterStatus::word(st)));
            break;
        }
        default:
            break;      // a fader's job: faderJob()
    }
    slotLampsMayHaveChanged();
    return acted;
}

void ControlMap::releaseJob(const Binding &b)
{
    if (b.target.type == FlashGroupTarget)
        flashGroup(b.target.id, false);
    else if (b.target.type == BlackoutTarget)
        m_blackoutGuard->release(QStringLiteral("map:%1").arg(key(b.universe, b.channel)));
    else if (b.target.type == SubGoTarget)
    {
        // A Flash hit Sub GO fired plays while the control is held.
        ShowControl *sc = m_doc->showControl();
        if (sc != nullptr && sc->subGoRelease(ShowControl::RouteControlMap))
            emit fired(tr("Sub GO: let go"));
    }
    else if (b.target.type == FireHitTarget || b.target.type == HitButtonTarget)
    {
        const auto held = m_fireHeld.constFind(key(b.universe, b.channel));
        if (held == m_fireHeld.constEnd())
            return;
        const quint32 hit = held.value();
        m_fireHeld.erase(held);
        // On two keys at once: the last one let go of ends it.
        if (m_doc->showTree() != nullptr && !m_fireHeld.values().contains(hit))
            m_doc->showTree()->releaseHit(hit);
    }
}

void ControlMap::faderJob(const Binding &b, uchar value)
{
    const quint64 k = key(b.universe, b.channel);
    /* A board just back sends where its faders are: its dump, not a hand
       (as the Grand Master's pick-up, Q316). Nothing moves. */
    auto back = m_backAt.constFind(b.universe);
    if (back != m_backAt.constEnd() && back->elapsed() < m_dumpWindowMs)
        return;
    FaderPickup &pick = m_pickups[k];
    pick.setSource(b.universe, b.channel);
    // The control given another job is another fader: picked up again.
    const quint64 job = (quint64(b.target.type) << 32) | b.target.id;
    if (m_pickupJob.value(k, ~quint64(0)) != job)
    {
        pick.reset();
        m_pickupJob.insert(k, job);
    }
    /* The app put the fader there itself: a quick move's first report, more
       than the pick-up's 1.6 % off, is a move from there and never refused
       (as a layer's fader, BoardTransport::motorAt(), 2026-12-26). */
    const int put = motorPutAt(k, value);
    if (put >= 0)
        pick.setLast(put);
    int current = -1;
    switch (b.target.type)
    {
        case GroupLevelTarget:
        {
            FixtureGroup *g = m_doc->fixtureGroup(b.target.id);
            if (g == nullptr)
                return;
            /* Held in a Flash, the motor shows full (sendFaderToMotor()): what
               the fader sends with no hand on it is the motor's travel, never
               a move of the master (bench R1.1, 2026-12-11). */
            if (m_flashHeld.contains(b.target.id) && !m_faderTouched.contains(k))
                return;
            /* A fader parked at the bottom while the group is up must not
               black it out on the first brush (Q316's rule for the Grand
               Master): it is picked up first. All the way down is the safe
               way, and is taken at once. */
            current = g->masterLevel();
            if (value == 0 || pick.accept(value, current))
            {
                if (value == 0)
                    pick.accept(value, value);  // where it is now: followed from here
                g->setMasterLevel(value);
            }
            break;
        }
        case EffectSpeedTarget:
        {
            SpeedMasters *sm = m_doc->speedMasters();
            if (sm == nullptr || int(b.target.id) >= sm->count())
                return;
            // The middle is the tempo as set, the top twice it (the rate's 0..2).
            current = qBound(0, qRound(sm->rate(int(b.target.id)) * 127.5), 255);
            if (pick.accept(value, current))
                sm->setRate(int(b.target.id), double(value) / 127.5);
            break;
        }
        case EffectSizeTarget:
            current = m_effectSize;
            if (pick.accept(value, current))
            {
                m_effectSize = value;
                if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
                    runner->setSizeMaster(float(value) / 255.0f);
            }
            break;
        default:
            return;
    }
    /* What the fader sent and was taken is where its motor is: never sent
       back to it (a motor would fight the hand). */
    const int now = faderJobValue(b.target);
    if (now >= 0 && now == int(value))
        m_lampSent.insert(k, now);
    // Waiting to be picked up: where to move it, once per hold.
    if (current >= 0 && pick.waiting(current))
        say(k, FaderPickup::hintText(targetName(b.target), qRound(current * 100.0 / 255.0)));
}

int ControlMap::faderJobValue(const Target &target) const
{
    switch (target.type)
    {
        case GroupLevelTarget:
        {
            const FixtureGroup *g = m_doc->fixtureGroup(target.id);
            return g != nullptr ? int(g->masterLevel()) : -1;
        }
        case EffectSpeedTarget:
        {
            const SpeedMasters *sm = m_doc->speedMasters();
            if (sm == nullptr || int(target.id) >= sm->count())
                return -1;
            return qBound(0, qRound(sm->rate(int(target.id)) * 127.5), 255);
        }
        case EffectSizeTarget:
            return m_effectSize;
        default:
            return -1;
    }
}

bool ControlMap::isMotorFader(quint32 universe, quint32 channel) const
{
    const InputOutputMap *iom = m_doc->inputOutputMap();
    return universe != KeyboardUniverse && iom != nullptr
           && iom->faderFact(universe, channel) == FaderFact::Motorised;
}

int ControlMap::motorPutAt(quint64 k, uchar value)
{
    const auto it = m_motorPut.constFind(k);
    if (it == m_motorPut.constEnd() || SteadyClock::ms() - it->when < m_motorTravelMs)
        return -1;
    const int at = it->at;
    m_motorPut.erase(it);       // from here on the fader's own reports say where it is
    return qAbs(int(value) - at) <= kFaderStep ? at : -1;
}

void ControlMap::sendFaderToMotor(const Binding &owner, bool force)
{
    if (!isMotorFader(owner.universe, owner.channel))
        return;                 // a plain fader has no light: nothing is sent to it
    const quint64 k = key(owner.universe, owner.channel);
    if (m_faderTouched.contains(k))
        return;                 // never fight the hand (sent when it lets go)
    // A mixer board's strip in its Timeline: the track's fader, not this job's.
    if (m_transport != nullptr && m_transport->owns(owner.universe, owner.channel))
    {
        m_motorPut.remove(k);   // another mode drives this motor now
        return;
    }
    int value = faderJobValue(owner.target);
    if (value < 0)
        return;
    /* A group held in a Flash (a board's MUTE) plays at full: its motor shows
       it, and goes back to the master's level when the flash is let go. The
       master itself is not moved. */
    if (owner.target.type == GroupLevelTarget && m_flashHeld.contains(owner.target.id))
        value = UCHAR_MAX;
    if (!force && m_lampSent.value(k, -1) == value)
        return;
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(owner.universe, tr("Motor fader sent to %1, %2 % (%3)")
                                                 .arg(targetName(owner.target))
                                                 .arg(qRound(value * 100.0 / 255.0)).arg(value));
    sendLampValue(owner, uchar(value), true);
    m_motorPut.insert(k, { value, SteadyClock::ms() });
}

void ControlMap::noteFaderTouch(quint32 universe, quint32 channel, uchar value)
{
    const InputOutputMap *iom = m_doc->inputOutputMap();
    const InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr)
        return;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    const quint32 fader = layout.isValid() ? layout.faderOfTouch(channel) : kNone;
    if (fader == kNone)
        return;
    const quint64 fk = key(universe, fader);
    if (value > 0)
    {
        m_faderTouched.insert(fk);
        if (!m_touchClock.isValid())
            m_touchClock.start();
        m_touchSeen.insert(fk, m_touchClock.elapsed());
        if (m_touchTimer == nullptr)
        {
            m_touchTimer = new QTimer(this);
            connect(m_touchTimer, &QTimer::timeout, this, &ControlMap::expireTouches);
        }
        m_touchTimer->start(qMax(50, m_touchExpiryMs / 5));
        return;
    }
    m_touchSeen.remove(fk);
    if (!m_faderTouched.remove(fk))
        return;
    /* Let go: the motor holds the last place the app sent it and drives back
       there; send it where the job is now, so it stays where the hand left it
       (or goes to the job, when the move was still waiting to pick up). */
    if (const Binding *fj = faderJobOn(fk))
        sendFaderToMotor(*fj, true);
}

/*****************************************************************************
 * This computer's console jobs (board Q431-Q436, docs/design/SURFACES_STATIC.md)
 *****************************************************************************/

namespace
{
struct ConsoleKey
{
    const char *key;
    ControlMap::TargetType type;
    bool takesN;
};
const ConsoleKey kConsoleKeys[] = {
    { "subGo", ControlMap::SubGoTarget, false },
    { "fadeStop", ControlMap::FadeStopTarget, true },
    { "blackout", ControlMap::BlackoutTarget, false },
    { "blind", ControlMap::BlindTarget, false },
    { "nextSong", ControlMap::NextSongTarget, false },
    { "previousSong", ControlMap::PreviousSongTarget, false },
    { "editLiveStore", ControlMap::EditLiveStoreTarget, false },
    { "clearSelection", ControlMap::ClearSelectionTarget, false },
    { "tap", ControlMap::TapTarget, true },
    { "effectSpeed", ControlMap::EffectSpeedTarget, true },
    { "effectSize", ControlMap::EffectSizeTarget, false },
    { "timelineCycle", ControlMap::CycleTimelineTarget, false },
    { "recordCue", ControlMap::RecordCueTarget, false },
    { "updateCue", ControlMap::UpdateCueTarget, false },
    { "designOperate", ControlMap::DesignOperateTarget, false },
    { "fireHit", ControlMap::FireHitTarget, false },
};
}

QString ControlMap::consoleJobKey(const Target &target)
{
    for (const ConsoleKey &k : kConsoleKeys)
        if (k.type == target.type)
            return k.takesN ? QStringLiteral("%1:%2").arg(QLatin1String(k.key)).arg(target.id)
                            : QString::fromLatin1(k.key);
    return QString();
}

bool ControlMap::consoleJobFromKey(const QString &key, Target *target)
{
    const QString base = key.section(QLatin1Char(':'), 0, 0);
    for (const ConsoleKey &k : kConsoleKeys)
    {
        if (base != QLatin1String(k.key))
            continue;
        quint32 n = 0;
        if (k.takesN)
        {
            bool ok = false;
            n = key.section(QLatin1Char(':'), 1, 1).toUInt(&ok);
            if (!ok)
                return false;
            if (k.type == FadeStopTarget)
                n = qBound(quint32(1), n, quint32(600));
        }
        else if (key.contains(QLatin1Char(':')))
        {
            return false;
        }
        if (target != nullptr)
            *target = job(k.type, n);
        return true;
    }
    return false;
}

bool ControlMap::consoleJobFromRole(const QString &role, Target *target)
{
    const QString kind = role.section(QLatin1Char(' '), 0, 0);
    bool ok = false;
    const int n = role.section(QLatin1Char(' '), 1, 1).toInt(&ok);
    static const QHash<QString, TargetType> plain = {
        { QStringLiteral("Blackout"), BlackoutTarget }, { QStringLiteral("Blind"), BlindTarget },
        { QStringLiteral("SubGo"), SubGoTarget }, { QStringLiteral("NextSong"), NextSongTarget },
        { QStringLiteral("PrevSong"), PreviousSongTarget }, { QStringLiteral("ClearSelection"), ClearSelectionTarget },
        { QStringLiteral("EditLiveStore"), EditLiveStoreTarget }, { QStringLiteral("EffectSize"), EffectSizeTarget },
        { QStringLiteral("TimelineCycle"), CycleTimelineTarget }, { QStringLiteral("RecordCue"), RecordCueTarget },
        { QStringLiteral("UpdateCue"), UpdateCueTarget }, { QStringLiteral("DesignOperate"), DesignOperateTarget },
        { QStringLiteral("FireHit"), FireHitTarget } };
    Target t;
    if (plain.contains(kind) && role == kind)
        t = job(plain.value(kind), 0);
    else if (kind == QLatin1String("FadeStop") && ok && n > 0)
        t = job(FadeStopTarget, quint32(qMin(n, 600)));
    else if (kind == QLatin1String("SpeedTap") && ok && n > 0)
        t = job(TapTarget, quint32(n - 1));         // the profile's 1 is the first master
    else if (kind == QLatin1String("SpeedRate") && ok && n > 0)
        t = job(EffectSpeedTarget, quint32(n - 1));
    else
        return false;
    if (target != nullptr)
        *target = t;
    return true;
}

const ControlMap::Binding *ControlMap::deskJobAt(quint64 k) const
{
    for (const Binding &b : m_deskLamps)
        if (isJobType(b.target.type) && key(b.universe, b.channel) == k)
            return &b;
    return nullptr;
}

bool ControlMap::isSameAsDeskJob(const Binding &b) const
{
    if (isKey(b))
        return false;
    const Binding *dj = deskJobAt(key(b.universe, b.channel));
    return dj != nullptr && dj->target == b.target;
}

QList<ControlMap::Binding> ControlMap::showConsoleJobs() const
{
    QList<Binding> out;
    for (const Binding &b : m_bindings)
        if (isConsoleJob(b.target.type) && !isKey(b))
            out << b;
    return out;
}

QList<ControlMap::Target> ControlMap::seedBoardJobs(quint32 universe)
{
    QList<Target> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr)
        return out;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    if (!layout.isValid() || layout.jobSeeds().isEmpty())
        return out;
    // The show's groups in the order they were made (their ids). One made of
    // others is not another part of the rig: it takes no strip by itself.
    QList<quint32> groups;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (g->follows().isEmpty())
            groups << g->id();
    std::sort(groups.begin(), groups.end());
    DeskRecord *desk = m_doc->deskRecord();
    static const QHash<QString, TargetType> kinds = {
        { QStringLiteral("groupLevel"), GroupLevelTarget }, { QStringLiteral("flashGroup"), FlashGroupTarget },
        { QStringLiteral("subGo"), SubGoTarget }, { QStringLiteral("nextSong"), NextSongTarget },
        { QStringLiteral("previousSong"), PreviousSongTarget }, { QStringLiteral("blind"), BlindTarget },
        { QStringLiteral("editLiveStore"), EditLiveStoreTarget }, { QStringLiteral("blackout"), BlackoutTarget },
        { QStringLiteral("fadeStop"), FadeStopTarget }, { QStringLiteral("clearSelection"), ClearSelectionTarget } };
    for (const SurfaceLayout::JobSeed &seed : layout.jobSeeds())
    {
        if (!kinds.contains(seed.job))
            continue;
        const TargetType type = kinds.value(seed.job);
        /* Q434 A: a new show is given no console job -- they are this
           computer's (DeskRecord's table, seeded from the type's profile).
           Only the group jobs go into the show. */
        if (isConsoleJob(type))
            continue;
        const bool group = type == GroupLevelTarget || type == FlashGroupTarget;
        if (group && (seed.n == 0 || int(seed.n) > groups.size()))
        {
            /* The show has no group for it: the strip is the board's, empty,
               for paging to fill (unless something has it already). */
            DeskRecord::Role r = DeskRecord::Stop;
            if (seed.n > 0 && bindingsOn(universe, seed.channel).isEmpty()
                && !(desk != nullptr && desk->isDeskControl(universe, seed.channel, &r))
                && deskJobAt(key(universe, seed.channel)) == nullptr)
                notePlaced(universe, seed.channel, Target());
            continue;
        }
        // A dangerous job takes Shift (isGuardedJob()): never on a board without one.
        if (isGuardedJob(type) && (layout.shiftChannel() == kNone || layout.shiftChannel() == seed.channel))
            continue;
        if (!bindingsOn(universe, seed.channel).isEmpty())
            continue;           // the show has a trigger there: it wins
        if (boardKeyOf(universe, seed.channel) != NoBoardKey)
            continue;           // the board's Shift or a stop-chord key: never a show job
        DeskRecord::Role role = DeskRecord::Stop;
        if ((desk != nullptr && desk->isDeskControl(universe, seed.channel, &role))
            || deskJobAt(key(universe, seed.channel)) != nullptr)
            continue;           // this computer's desk has it
        quint32 id = 0;
        if (group)
            id = groups.at(int(seed.n) - 1);
        else if (type == FadeStopTarget)
            id = seed.n > 0 ? seed.n : kDefaultFadeStopSeconds;
        const Target t = job(type, id);
        if (binding(t) != nullptr)
            continue;           // the group's level is on another control: left there
        setBinding(Binding(universe, seed.channel, t));
        notePlaced(universe, seed.channel, t);
        out << t;
    }
    return out;
}

void ControlMap::notePlaced(quint32 universe, quint32 channel, const Target &target)
{
    m_placed.insert(key(universe, channel), target);
    // Whose: the board's profile on that universe now (removePlaced() takes only its own).
    const InputPatch *ip = m_doc->inputOutputMap() != nullptr ? m_doc->inputOutputMap()->inputPatch(universe) : nullptr;
    m_placedBy.insert(key(universe, channel), ip != nullptr ? ip->profileName() : QString());
    m_doc->setModified();
}

void ControlMap::forgetPlaced(quint32 universe, quint32 channel)
{
    m_placedBy.remove(key(universe, channel));
    if (m_placed.remove(key(universe, channel)) > 0)
        m_doc->setModified();
}

bool ControlMap::stillPlaced(quint32 universe, quint32 channel) const
{
    if (!isPlaced(universe, channel))
        return false;
    const Target t = placedOn(universe, channel);
    const QList<Binding> on = bindingsOn(universe, channel);
    if (!t.isValid())
        return on.isEmpty();
    return on.size() == 1 && on.first().target == t;
}

void ControlMap::setBoardBank(quint32 universe, int first)
{
    if (m_boardBank.value(universe, 0) == first)
        return;
    if (first == 0)
        m_boardBank.remove(universe);
    else
        m_boardBank.insert(universe, first);
    m_doc->setModified();
}

int ControlMap::removePlaced(quint32 universe, const QString &profile)
{
    int n = 0;
    for (const quint64 k : m_placed.keys())
    {
        if (quint32(k >> 32) != universe)
            continue;
        // Only that board's: another board set up on the universe since keeps its record.
        if (!profile.isEmpty() && !m_placedBy.value(k).isEmpty() && m_placedBy.value(k) != profile)
            continue;
        const quint32 ch = quint32(k & 0xFFFFFFFF);
        const Target t = m_placed.value(k);
        if (t.isValid() && stillPlaced(universe, ch) && removeBinding(t))
            ++n;
        m_placed.remove(k);
        m_placedBy.remove(k);
    }
    m_boardBank.remove(universe);
    m_doc->setModified();
    return n;
}

QList<ControlMap::PlacedRecord> ControlMap::placedRecords(quint32 universe) const
{
    QList<PlacedRecord> out;
    for (auto it = m_placed.constBegin(); it != m_placed.constEnd(); ++it)
    {
        if (quint32(it.key() >> 32) != universe)
            continue;
        PlacedRecord r;
        r.channel = quint32(it.key() & 0xFFFFFFFF);
        r.target = it.value();
        r.by = m_placedBy.value(it.key());
        if (r.target.isValid() && stillPlaced(universe, r.channel))
        {
            const QList<Binding> on = bindingsOn(universe, r.channel);
            r.held = true;
            r.binding = on.first();
        }
        out << r;
    }
    return out;
}

void ControlMap::restorePlaced(quint32 universe, const QList<PlacedRecord> &records, int bank)
{
    for (const PlacedRecord &r : records)
    {
        if (r.held)
            setBinding(r.binding);
        const quint64 k = key(universe, r.channel);
        m_placed.insert(k, r.target);
        m_placedBy.insert(k, r.by);
    }
    if (bank != 0)
        setBoardBank(universe, bank);
    m_doc->setModified();
}

bool ControlMap::hasPersonalBindings(quint32 universe) const
{
    for (const Binding &b : std::as_const(m_bindings))
        if (b.universe == universe && !stillPlaced(universe, b.channel))
            return true;
    return false;
}

void ControlMap::expireTouches()
{
    const qint64 now = m_touchClock.elapsed();
    for (const quint64 fk : m_faderTouched.values())
    {
        if (now - m_touchSeen.value(fk, now) < m_touchExpiryMs)
            continue;
        // A touch that has not moved the fader for a while: a stuck sensor or a lost touch-off.
        m_faderTouched.remove(fk);
        m_touchSeen.remove(fk);
        /* A fader still waiting to be picked up is not driven (the hand may be
           bringing it there); the next lamp pass or touch sends it. */
        const Binding *job = faderJobOn(fk);
        if (job != nullptr)
        {
            const int current = faderJobValue(job->target);
            auto pk = m_pickups.constFind(fk);
            if (current >= 0 && pk != m_pickups.constEnd() && pk->waiting(current))
                continue;
        }
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(quint32(fk >> 32), tr("Touch on channel %1 let go of after %2 s with no move")
                                                         .arg(quint32(fk & 0xFFFFFFFF)).arg(m_touchExpiryMs / 1000.0));
        if (const Binding *fj = faderJobOn(fk))
            sendFaderToMotor(*fj, true);
    }
    if (m_faderTouched.isEmpty() && m_touchTimer != nullptr)
        m_touchTimer->stop();
}

ControlMap::Lamp ControlMap::subGoLamp() const
{
    /* The same answers ShowControl::run() gives a Sub GO (bench XT15: F1 was
       dark while it would fire the cue's hit). */
    Chaser *chaser = targetChaser(Binding(0, 0, cueList(runList())));
    if (chaser == nullptr || !chaser->isRunning())
        return LampOff;
    const int step = chaser->currentStepIndex();
    if (chaser->isSubGoStep(step))
    {
        // Not started yet (GO into it this moment), or a next sub-cue: a press takes it.
        return chaser->currentSubCueIndex() < 0 || chaser->nextSubCueIndex() >= 0 ? LampWaiting : LampOff;
    }
    // No sub-cues: the hits armed at the live cue and chosen for Sub GO, in Operate only.
    const ShowControl *sc = m_doc->showControl();
    const ShowTreeController *st = m_doc->showTree();
    if (sc == nullptr || st == nullptr || m_doc->mode() != Doc::Operate)
        return LampOff;
    const QList<quint32> hits = sc->subGoHitsNow(chaser);
    if (hits.isEmpty())
        return LampOff;
    for (const quint32 h : hits)
    {
        const Function *f = m_doc->function(st->lookFunction(h));
        if (f != nullptr && !f->isRunning())
            return LampWaiting;     // a press fires it
    }
    return LampStandby;             // every one on: a press turns one off
}

ControlMap::Lamp ControlMap::jobLamp(const Binding &b) const
{
    // Update Cue's key alone is Replay (pressJob()): lit while there is a cue
    // to replay. With Shift down it is Update's again, below.
    if (b.target.type == UpdateCueTarget && !isKey(b) && shiftChannelOf(b.universe) != b.channel
        && !isShiftHeld(b.universe))
        return m_doc->showTree() != nullptr && m_doc->showTree()->canReplay() ? LampStandby : LampOff;
    // A job that takes Shift on a board with none never fires: dark.
    if (isGuardedJob(b.target.type) && !isKey(b)
        && (shiftChannelOf(b.universe) == kNone || shiftChannelOf(b.universe) == b.channel))
        return LampOff;
    /* A guarded job alone does nothing (pressJob() refuses it): dark, and
       lit on the Shift layer, while the board's Shift is held (noteShift()
       asks for a light pass). */
    if (isGuardedJob(b.target.type) && !isKey(b) && !isShiftHeld(b.universe))
        return LampOff;
    // Blackout on the Shift key itself never fires: dark.
    if (b.target.type == BlackoutTarget && !isKey(b) && shiftChannelOf(b.universe) == b.channel)
        return LampOff;
    switch (b.target.type)
    {
        case SubGoTarget:
            return subGoLamp();
        case FadeStopTarget:
            return m_doc->masterTimer() != nullptr && m_doc->masterTimer()->runningFunctions() > 0
                       ? LampStandby : LampOff;
        case BlackoutTarget:
            return m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->blackout()
                       ? LampRunning : LampStandby;
        case BlindTarget:
            return blindIsOn() ? LampRunning : LampStandby;
        case CycleTimelineTarget:
            return m_transport != nullptr && m_transport->timelineCycleOn() ? LampRunning : LampStandby;
        case FlashGroupTarget:
            return isFlashing(b.target.id) ? LampRunning : LampStandby;
        case NextSongTarget:
            return songStep(1) >= 0 ? LampStandby : LampOff;
        case PreviousSongTarget:
            return songStep(-1) >= 0 ? LampStandby : LampOff;
        case EditLiveStoreTarget:
            return m_editLive->isOn() && m_editLive->hasTrims() ? LampStandby : LampOff;
        case DesignOperateTarget:
            // Ready in Design; lit (the board's blink) while in Operate, as a mode key in use.
            return m_doc->mode() == Doc::Operate ? LampRunning : LampStandby;
        case FireHitTarget:
        {
            // Running while the hit it fired is on, ready while a press has one to fire.
            const ShowTreeController *st = m_doc->showTree();
            if (st == nullptr)
                return LampOff;
            for (quint32 h : m_fireHeld)
                if (st->isHitOn(h))
                    return LampRunning;
            return st->nextHitToFire() != kNone ? LampStandby : LampOff;
        }
        case HitButtonTarget:
        {
            // Lit while the hit it fires is on, ready while there is one, dark with none.
            const ShowTreeController *st = m_doc->showTree();
            const quint32 held = m_fireHeld.value(key(b.universe, b.channel), kNone);
            if (st == nullptr)
                return LampOff;
            if (held != kNone && st->isHitOn(held))
                return LampRunning;
            const quint32 hit = st->hitOnButton(int(b.target.id));
            return hit == kNone ? LampOff : st->isHitOn(hit) ? LampRunning : LampStandby;
        }
        case RecordCueTarget:
        case UpdateCueTarget:
            // Lit while a press would keep something: turns pending, in Design.
            return m_doc->mode() == Doc::Design && m_doc->programmer() != nullptr
                           && m_doc->programmer()->boardCueEdit()->hasPending()
                       ? LampStandby : LampOff;
        case ClearSelectionTarget:
            return m_doc->programmer() != nullptr && !m_doc->programmer()->programmerSelection().isEmpty()
                       ? LampStandby : LampOff;
        case TapTarget:
            return LampStandby;
        case SpotterStatusTarget:
            // Its real light is the pad's colour and pattern (sendStatusLamp()); this is the table's word.
            switch (spotterStatusOf(b))
            {
                case SpotterStatus::NoPhone:
                case SpotterStatus::Cut:
                case SpotterStatus::StateCount:
                    return LampOff;
                case SpotterStatus::Safe:
                case SpotterStatus::Standby:
                    return LampStandby;
                case SpotterStatus::Refused:
                    return LampHeld;
                case SpotterStatus::Ready:
                case SpotterStatus::Firing:
                case SpotterStatus::Armed:
                    return LampRunning;
            }
            return LampOff;
        default:
            break;      // a fader has no light
    }
    return LampOff;
}

/*****************************************************************************
 * Spotter status (hazard workflow H4)
 *****************************************************************************/

SpotterStatus::State ControlMap::spotterStatusOf(const Binding &b, bool *urgent) const
{
    if (urgent != nullptr)
        *urgent = false;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    // By the spotter's id: a removed one is nobody's state, never the next in the list.
    if (k == nullptr || b.target.type != SpotterStatusTarget || spotterIndex(b.target.id) < 0)
        return SpotterStatus::NoPhone;
    return SpotterStatus::of(k, b.target.id, urgent);
}

int ControlMap::spotterIndex(quint32 spotterId) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr || spotterId == OutputRuleKeeper::kNoSpotter)
        return -1;
    const QList<OutputRuleKeeper::Spotter> people = k->spotterPeople();
    for (int i = 0; i < people.size(); ++i)
        if (people.at(i).id == spotterId)
            return i;
    return -1;
}

QString ControlMap::statusSpotterName(const Binding &b) const
{
    const int i = b.target.type == SpotterStatusTarget ? spotterIndex(b.target.id) : -1;
    if (i < 0)
        return QString();
    return m_doc->outputRuleKeeper()->spotterPeople().at(i).name;
}

SpotterStatus::Dialect ControlMap::statusDialect(quint32 universe, quint32 channel) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom == nullptr || universe == KeyboardUniverse ? nullptr : iom->inputPatch(universe);
    if (ip == nullptr)
        return SpotterStatus::Plain;
    // The P1-M: only its screen's Spotters page panels, where the words are written (H5).
    if (P1mScreen::isP1m(ip->profileName()))
        return P1mScreen::spotterPosition(channel) >= 0 ? SpotterStatus::LabelledPanel : SpotterStatus::Plain;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    // A board with a drawing says which of its controls have an RGB lamp; one without (a Launchpad) is all pads.
    bool rgb = true;
    if (layout.isValid())
    {
        const int i = layout.indexOf(channel);
        rgb = i >= 0 && layout.controls().at(i).lamp == SurfaceLayout::Rgb;
    }
    return SpotterStatus::dialectFor(ip->profileName(), rgb);
}

QString ControlMap::statusJobRefusal(quint32 universe, quint32 channel) const
{
    if (channel == shiftChannelOf(universe))
        return tr("That is this board's Shift key: its light is the Shift light. Give the spotter another pad.");
    // A key of the board's stop chord: the stop's, never a show job's (ctlmap-3 A4).
    if (boardKeyOf(universe, channel) == ChordKey)
        return tr("That key is part of this board's stop: a spotter's lamp cannot take it. Give the spotter "
                  "another pad.");
    // The key of this computer's Hazard hold, arm or kill: a lamp must never take it over.
    if (DeskRecord *desk = m_doc->deskRecord())
    {
        DeskRecord::Role role = DeskRecord::Go;
        if (desk->deskControlOn(universe, channel, &role) && DeskRecord::isHazardRole(role))
            return tr("That key is this computer's %1: a spotter's lamp cannot take it. Give the spotter another pad.")
                .arg(DeskRecord::roleName(role));
    }
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom != nullptr && universe != KeyboardUniverse && P1mScreen::isP1m(iom->boardProfileName(universe)) && P1mScreen::spotterPosition(channel) < 0)
        return tr("On the P1-M a spotter goes on its screen's Spotters page (the Green layer key), where the "
                  "screen writes their name and state: use Put the Spotters on This Board.");
    if (const Binding *dj = deskJobAt(key(universe, channel)))
        return tr("That key is this computer's %1: a spotter's lamp cannot take it. Give the spotter another pad.")
            .arg(targetName(dj->target));
    if (statusDialect(universe, channel) == SpotterStatus::Plain)
        return tr("Spotter status needs a colour pad (the APC mini mk2, APC40 mkII or a Launchpad): this key's "
                  "light has no colours, so ACTIVE could not be told from READY.");
    return QString();
}

void ControlMap::sendStatusLamp(const Binding &b, bool force)
{
    bool urgent = false;
    const SpotterStatus::State st = spotterStatusOf(b, &urgent);
    const SpotterStatus::Look look = SpotterStatus::look(st, urgent);
    const SpotterStatus::Dialect d = statusDialect(b.universe, b.channel);
    const bool exists = targetExists(b.target);
    // A spotter that is gone: the pad is dark.
    const SpotterStatus::PadLamp lamp = exists ? SpotterStatus::padLamp(look, d, m_statusPhase)
                                                : SpotterStatus::PadLamp();
    Binding at;
    at.universe = b.universe;
    at.channel = b.channel;
    sendLampValue(at, lamp.value, force, lamp.midiChannel);
    if (exists && SpotterStatus::needsTick(look, d))
    {
        if (m_statusBlink == nullptr)
        {
            m_statusBlink = new QTimer(this);
            connect(m_statusBlink, &QTimer::timeout, this, &ControlMap::statusTick);
        }
        if (!m_statusBlink->isActive())
            m_statusBlink->start(int(SpotterStatus::TickMs));
    }
}

void ControlMap::statusTick()
{
    ++m_statusPhase;
    bool again = false;
    QSet<quint64> done;
    for (const Binding &b : std::as_const(m_bindings))
    {
        if (b.target.type != SpotterStatusTarget || isKey(b) || !targetExists(b.target))
            continue;
        const quint64 k = key(b.universe, b.channel);
        if (done.contains(k))
            continue;
        done.insert(k);
        const Binding *owner = lampOwner(k);
        if (owner == nullptr || owner->target != b.target)
            continue;
        bool urgent = false;
        const SpotterStatus::State st = spotterStatusOf(b, &urgent);
        if (!SpotterStatus::needsTick(SpotterStatus::look(st, urgent), statusDialect(b.universe, b.channel)))
            continue;
        again = true;
        sendStatusLamp(b, false);
    }
    // Nothing needs the console's blink now: it rests until a pad does.
    if (!again && m_statusBlink != nullptr)
        m_statusBlink->stop();
}

QList<quint32> ControlMap::freeStatusPads(quint32 universe) const
{
    QList<quint32> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom == nullptr ? nullptr : iom->inputPatch(universe);
    if (ip == nullptr || ip->profile() == nullptr)
        return out;
    if (!SpotterStatus::isStatusBoard(ip->profileName()))
        return out;
    DeskRecord *desk = m_doc->deskRecord();
    const quint32 shift = shiftChannelOf(universe);
    auto free = [&](quint32 ch) {
        if (ch == shift || boardKeyOf(universe, ch) != NoBoardKey || !bindingsOn(universe, ch).isEmpty())
            return false;
        if (desk != nullptr && desk->isDeskControl(universe, ch))
            return false;
        if (deskJobAt(key(universe, ch)) != nullptr)
            return false;
        if (iom->isPageControl(universe, ch))
            return false;
        if (m_transport != nullptr && m_transport->owns(universe, ch))
            return false;
        return true;
    };
    // The P1-M: its screen's Spotters page, Green 1 first (H5).
    if (P1mScreen::isP1m(ip->profileName()))
    {
        for (quint32 ch : P1mScreen::spotterChannels())
            if (free(ch))
                out << ch;
        return out;
    }
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    if (layout.isValid())
    {
        // The drawing's pads, top row first and left to right (what a person reads).
        QList<SurfaceLayout::Control> pads;
        for (const SurfaceLayout::Control &c : layout.controls())
            if (c.kind == SurfaceLayout::Pad && c.lamp == SurfaceLayout::Rgb)
                pads << c;
        std::stable_sort(pads.begin(), pads.end(), [](const SurfaceLayout::Control &a, const SurfaceLayout::Control &b) {
            if (qAbs(a.rect.y() - b.rect.y()) > 0.05)
                return a.rect.y() < b.rect.y();
            return a.rect.x() < b.rect.x();
        });
        for (const SurfaceLayout::Control &c : std::as_const(pads))
            if (free(c.channel))
                out << c.channel;
        return out;
    }
    // No drawing (a Launchpad): the profile's pads, "Pad row-column", by row then column.
    QList<QPair<QString, quint32> > named;
    const QMap<quint32, QLCInputChannel *> channels = ip->profile()->channels();
    for (auto it = channels.constBegin(); it != channels.constEnd(); ++it)
        if (it.value()->type() == QLCInputChannel::Button && it.value()->name().startsWith(QLatin1String("Pad ")))
            named << qMakePair(it.value()->name(), it.key());
    std::sort(named.begin(), named.end(), [](const QPair<QString, quint32> &a, const QPair<QString, quint32> &b) {
        return QString::compare(a.first, b.first, Qt::CaseInsensitive) < 0;
    });
    for (const QPair<QString, quint32> &p : std::as_const(named))
        if (free(p.second))
            out << p.second;
    return out;
}

bool ControlMap::putSpottersOn(quint32 universe, QString *summary, QList<Binding> *placed)
{
    auto tell = [summary](const QString &text) {
        if (summary != nullptr)
            *summary = text;
    };
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<OutputRuleKeeper::Spotter> people = k != nullptr ? k->spotterPeople() : QList<OutputRuleKeeper::Spotter>();
    if (people.isEmpty())
    {
        tell(tr("The show has no spotters yet: add them in Settings ▸ Hazards."));
        return false;
    }
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom == nullptr ? nullptr : iom->inputPatch(universe);
    if (ip == nullptr || ip->profile() == nullptr)
    {
        tell(tr("There is no board on this universe."));
        return false;
    }
    if (!SpotterStatus::isStatusBoard(ip->profileName()))
    {
        tell(tr("This board has no colour pads to put the spotters on (the APC mini mk2, the APC40 mkII and the "
               "Launchpads have)."));
        return false;
    }
    QList<quint32> todo;
    for (int i = 0; i < people.size(); ++i)
    {
        const Binding *b = binding(spotterStatus(people.at(i).id));
        if (b != nullptr && b->universe == universe)
            continue;       // already on this board
        todo << people.at(i).id;
    }
    if (todo.isEmpty())
    {
        tell(tr("All %n spotter(s) are already on this board.", "", int(people.size())));
        return true;
    }
    const QList<quint32> pads = freeStatusPads(universe);
    if (pads.size() < todo.size())
    {
        tell(tr("No room: %1 more spotters need a pad each, and this board has %2 free. Free pads (a job on them "
               "taken off) and try again.").arg(todo.size()).arg(pads.size()));
        return false;
    }
    QStringList faces;
    for (int j = 0; j < todo.size(); ++j)
    {
        const Binding b(universe, pads.at(j), spotterStatus(todo.at(j)), StartOnly);
        setBinding(b);
        if (placed != nullptr)
            *placed << b;
        faces << controlName(universe, pads.at(j));
    }
    tell(tr("Put %n spotter(s) on this board: %1.", "", int(todo.size())).arg(faces.join(QStringLiteral(", "))));
    return true;
}
