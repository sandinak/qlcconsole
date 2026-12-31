/*
  Q Light Controller Plus - qlcconsole
  boardtransportlamps.cpp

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

/* The lamp rule on a mixer board's strips and transport keys (2026-12-11:
   every key that would do something now is lit, dim where the board can;
   SurfaceLamps). Kept apart from boardtransport.cpp: keyLamp() answers from
   the same state the press handlers read (handleInput(), pressModeKey(),
   page(), pressStrip(), pressTransport()), key by key, so a lamp and a
   press never disagree; lampKeys() sends only what changed. A key that
   takes SHIFT where it is (Operate's two controls: a mode key, PLAY to
   start the Timeline, REW / FF / CYCLE on a running one) can be used: it
   is live, as a guarded job on the Control Map is (ControlMap::surfaceMayFire()).
   This is the one lamp decision for a mixer board's keys (the X-Touch's
   transport rules of fix/060-xtouch-bench2 folded in). */

#include "boardtransport.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "surfacelayout.h"
#include "fixturegroup.h"
#include "groupmasters.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "surfacepages.h"
#include "track.h"
#include "show.h"
#include "doc.h"

namespace
{
const quint32 kNone = 0xFFFFFFFF;
}

QList<quint32> BoardTransport::lampKeysOf(const SurfaceLayout &l)
{
    QList<quint32> out;
    auto add = [&out, &l](quint32 ch) {
        // Only a key with a lamp; a fader, a touch sensor or the jog has none.
        const int i = l.indexOf(ch);
        if (ch != kNone && i >= 0 && l.controls().at(i).lamp != SurfaceLayout::NoLamp && !out.contains(ch))
            out << ch;
    };
    for (const QString &k : l.transportKeys())
        add(l.transportKey(k));
    for (auto it = l.modeKeys().constBegin(); it != l.modeKeys().constEnd(); ++it)
        add(it.key());
    const SurfaceLayout::Strips &s = l.strips();
    for (const QList<quint32> *keys : { &s.sel, &s.mute, &s.solo, &s.rec })
        for (quint32 ch : *keys)
            add(ch);
    return out;
}

SurfaceLamps::State BoardTransport::keyLamp(quint32 universe, quint32 channel) const
{
    using L = SurfaceLamps;
    if (!owns(universe, channel))
        return L::Dark;     // not this object's now (the desk's or the show's, or nobody's)
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    const bool timeline = mode(universe) == Timeline;
    const bool shift = m_shift.contains(universe);
    const bool operate = m_doc->mode() == Doc::Operate;
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };

    // The run-mode keys (pressModeKey()): the mode's own is engaged; another switches.
    if (l.modeKeys().contains(channel))
    {
        const QString m = l.modeKeys().value(channel);
        const Mode want = m == QLatin1String("timeline") ? Timeline
                          : m == QLatin1String("showtree") ? ShowTree
                          : m == QLatin1String("build") ? Build
                          : m == QLatin1String("speed") ? Speed : Cues;
        if (mode(universe) == want)
            return L::Engaged;
        // In Operate it takes SHIFT (two controls): it can be used, live.
        return want == Timeline && !hasTimeline() ? L::Dark : L::Live;
    }
    // Speed mode's strips (boardtransportspeed.cpp); nothing to page there.
    if (mode(universe) == Speed)
        return speedLamp(universe, channel);
    // The mode toggle (the P1-M's FLIP): engaged in the Timeline; from Cues only with one open.
    if (is("mode"))
    {
        if (timeline)
            return L::Engaged;
        return hasTimeline() ? L::Live : L::Dark;     // SHIFT + it in Operate: live
    }
    // BANK and CHANNEL (the page loop in handleInput(), page()).
    const QList<QPair<const char *, int>> pages = { { "bankLeft", -8 }, { "bankRight", 8 },
                                                     { "channelLeft", -1 }, { "channelRight", 1 } };
    for (const auto &p : pages)
        if (is(p.first))
        {
            if (shift && qAbs(p.second) == 8)
            {
                // Shift + BANK steps the V-Pots' Encoder bank, when they are it.
                const EncoderBank *enc = m_doc->controlMap() != nullptr ? m_doc->controlMap()->encoderBank() : nullptr;
                return enc != nullptr && enc->isEnabled() && enc->device().universe == universe ? L::Live : L::Dark;
            }
            const bool layers = isEditMode(mode(universe));
            if (!timeline && !layers)
                return L::Dark;     // Cues: nothing to page (said)
            const int count = layers ? editCount(universe)
                                     : hasTimeline() ? int(m_timeline.show()->tracks().size()) : 0;
            const int now = bankOffset(universe);
            int next = qMax(0, now + p.second);
            if (next >= count)
                next = now;
            return next != now ? L::Live : L::Dark;
        }
    const int sel = int(s.sel.indexOf(channel));
    // A command half typed: SEL is lit where its strip can go in the line (typeStrip()).
    if (sel >= 0 && isTyping())
    {
        const StripItem item = stripItem(universe, sel);
        if (!item.isEmpty())
            return m_typing.fits && m_typing.fits(item) ? L::Live : L::Dark;
    }
    // Show Tree / Build mode's strips and keys (boardtransportedit.cpp).
    if (isEditMode(mode(universe)))
        return editLamp(universe, channel);
    // The strips (pressStrip(), the MUTE flash in handleInput()).
    if (!timeline)
    {
        if (sel >= 0)
        {
            const FixtureGroup *group = m_doc->fixtureGroup(stripGroup(universe, sel));
            const ProgrammerController *pc = m_doc->programmer();
            if (group == nullptr || pc == nullptr)
                return L::Dark;     // no group's master: said, nothing selected
            return !group->fixtureList().isEmpty() && pc->allInProgrammerSelection(group->fixtureList())
                       ? L::Engaged : L::Live;
        }
        // MUTE: engaged (the Mackie blink) while its group is muted, black (bench XT5).
        const int mute = int(s.mute.indexOf(channel));
        if (mute >= 0)
        {
            const quint32 g = stripGroup(universe, mute);
            if (g == FixtureGroup::invalidId())
                return L::Dark;
            const GroupMasters *gm = m_doc->groupMasters();
            return gm != nullptr && gm->isMuted(g) ? L::Engaged : L::Live;
        }
        // SOLO: engaged while it holds its group's flash (bench XT6).
        const int solo = int(s.solo.indexOf(channel));
        if (solo >= 0)
        {
            const ControlMap *cm = m_doc->controlMap();
            const quint64 k = (quint64(universe) << 32) | channel;
            if (cm != nullptr && m_flashing.contains(k) && cm->isFlashing(m_flashing.value(k)))
                return L::Engaged;
            return stripGroup(universe, solo) != FixtureGroup::invalidId() ? L::Live : L::Dark;
        }
        return L::Dark;
    }
    for (const QList<quint32> *keys : { &s.sel, &s.mute, &s.solo, &s.rec })
    {
        const int strip = int(keys->indexOf(channel));
        if (strip < 0)
            continue;
        Track *t = trackOn(universe, strip);
        if (t == nullptr)
            return L::Dark;     // "strip N has no track"
        bool on = false;
        if (keys == &s.sel)
            on = m_timeline.selectedTrack && m_timeline.selectedTrack() == t;
        else if (keys == &s.mute)
            on = t->isMute();
        else if (keys == &s.solo)
            on = t->isSolo();
        else
            on = t->isArmed();
        return on ? L::Engaged : L::Live;
    }
    // The Timeline's transport (pressTransport()).
    if (is("stop"))
    {
        if (operate)
            return playing && m_timeline.playPause ? L::Live : L::Dark;   // STOP pauses a running one
        return m_timeline.stop ? L::Live : L::Dark;
    }
    if (is("play"))
    {
        if (!m_timeline.playPause)
            return L::Dark;
        if (playing)
            return L::Engaged;
        return L::Live;     // starting one in Operate takes SHIFT + PLAY: it can be used
    }
    // REW / FF / CYCLE on a running Timeline in Operate take SHIFT (guardedInOperate()): usable.
    if (is("rewind") || is("ff"))
        return seekWouldAct(universe, is("ff")) ? L::Live : L::Dark;
    if (is("cycle"))
    {
        if (timelineCycleOn())
            return L::Engaged;
        return m_timeline.toggleCycle ? L::Live : L::Dark;
    }
    if (is("scrub"))
    {
        if (!jogActs(universe))
            return L::Dark;
        return m_fineJog.contains(universe) ? L::Engaged : L::Live;
    }
    if (is("nudge"))
        return m_nudge.contains(universe) ? L::Engaged : L::Live;
    if (is("click"))
        return m_click.contains(universe) ? L::Engaged : L::Live;
    if (is("timecode"))
        return L::Live;
    if (is("record") || is("marker"))
        return !operate && m_timeline.addMarker ? L::Live : L::Dark;   // a marker is an edit: Design
    return L::Dark;
}

/* REW and FF (bench R1.5, fix/060-xtouch-bench2's seekWouldAct(), taken
   over here): live while a press would move the playhead -- REW anywhere
   past the start (or playing), FF to a marker more than a frame ahead or,
   with none, to the end of the show (ShowManager::jumpToMarker(), the
   board's FF; NUDGE lit: a beat on) -- and dark otherwise, as
   pressTransport() refuses or moves nothing. In Operate with the Timeline
   running they take SHIFT: they can be used, so that does not darken them. */
bool BoardTransport::seekWouldAct(quint32 universe, bool forward) const
{
    if (mode(universe) != Timeline || !hasTimeline() || !m_timeline.position)
        return false;
    if (m_timeline.followsTimecode && m_timeline.followsTimecode())
        return false;       // never moved from a board
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    const quint32 now = m_timeline.position();
    if (m_nudge.contains(universe))
        return m_timeline.seek && (forward || now > 0 || playing);
    if (!m_timeline.jumpMarker)
        return false;
    if (!forward)
        return now > 0 || playing;      // to the marker before, or the start
    // A frame short of a marker is on it (ShowManager::jumpToMarker()'s slack).
    constexpr quint32 kSlackMs = 100;
    Show *show = m_timeline.show();     // totalDuration() is not const
    const QList<quint32> marks = show->markers().keys();
    for (const quint32 t : marks)
        if (t > now + kSlackMs)
            return true;                // a marker ahead
    return show->totalDuration() > now + kSlackMs;     // none: to the end of the show
}

/* SCRUB sits beside the jog, which has no light of its own: lit while a
   turn of the wheel would do something in the board's mode, dark while it
   would not (owner 12-23: "do we light and unlight that based on it being
   usable?"). */
bool BoardTransport::jogActs(quint32 universe) const
{
    switch (mode(universe))
    {
        case Timeline:
        {
            if (!hasTimeline())
                return false;
            if (m_timeline.followsTimecode && m_timeline.followsTimecode())
                return false;       // never moved from a board
            const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
            if (playing && m_doc->mode() == Doc::Operate)
                return false;       // pause it first (jog())
            return (m_timeline.position && m_timeline.seek) || m_timeline.scrub;
        }
        case ShowTree:
        case Build:
        {
            if (level(universe) == Level::Effect)
            {
                // The jog swaps the open effect (jogEffect()): in Design, with another of its kind.
                if (m_doc->mode() != Doc::Design || !m_edit.effectChoices || !m_edit.chooseEffect)
                    return false;
                const Open o = m_open.value(universe);
                return m_edit.effectChoices(o.cue, o.layer, nullptr).size() >= 2;
            }
            if (mode(universe) == Build)
                return false;       // the Workbench's rows: the jog has no job
            // Cue to cue on the screen (jogCues()).
            const ShowTreeController *st = m_doc->showTree();
            const ShowTree::CueList *list = st != nullptr ? st->listOfCue(editCue()) : nullptr;
            return list != nullptr && list->cues.size() > 1;
        }
        default:
            return false;
    }
}

void BoardTransport::lampKeys(quint32 universe, bool force)
{
    if (!isBoard(universe))
        return;
    const SurfaceLayout l = layoutOf(universe);
    const quint32 click = l.transportKey(QStringLiteral("click"));
    const ControlMap *cm = m_doc->controlMap();
    /* Once a board comes (and on each forced pass: a mode key let go), every
       lamp nobody here lights is sent dark: the board keeps a light as the
       last program set it, and one Logic lit (MARKER, NUDGE, CYCLE) read as
       ours (owner 12-23, build 7080). */
    const bool sweep = force || !m_lampsSwept.contains(universe);
    const QList<quint32> ours = lampKeysOf(l);
    if (sweep)
    {
        const DeskRecord *desk = m_doc->deskRecord();
        const SurfacePages *pages = cm != nullptr ? cm->surfacePages() : nullptr;
        for (const SurfaceLayout::Control &c : l.controls())
        {
            if (c.lamp == SurfaceLayout::NoLamp || ours.contains(c.channel) || c.channel == l.shiftChannel())
                continue;
            const bool lit = (cm != nullptr && cm->isBound(universe, c.channel))
                             || (desk != nullptr && (desk->isDeskControl(universe, c.channel)
                                                     || desk->hasJobOn(universe, c.channel)))
                             || (pages != nullptr && pages->owns(universe, c.channel));
            if (!lit)
            {
                m_lamps.set(universe, c.channel, SurfaceLamps::Dark, SurfaceLamps::Neutral, true);
                m_lamps.forget(universe, c.channel);
            }
        }
        m_lampsSwept.insert(universe);
    }
    for (quint32 ch : ours)
    {
        if (!owns(universe, ch))
        {
            /* Not ours now (back to Cues): dark, unless the show or the desk
               lights it there (the Control Map has sent it). Ours before, or
               never sent by us (another program's light): sent dark. */
            if (m_lamps.hasSent(universe, ch) || sweep)
            {
                if (cm == nullptr || cm->controlLamp(universe, ch) == ControlMap::LampOff)
                    m_lamps.set(universe, ch, SurfaceLamps::Dark, SurfaceLamps::Neutral, true);
                m_lamps.forget(universe, ch);
            }
            continue;
        }
        // CLICK on: its lamp flashes on the beat (refreshDisplay()); its state is sent when it goes off.
        if (ch == click && m_click.contains(universe) && mode(universe) == Timeline)
        {
            m_lamps.forget(universe, ch);
            continue;
        }
        m_lamps.set(universe, ch, keyLamp(universe, ch), SurfaceLamps::Neutral, force);
    }
}
