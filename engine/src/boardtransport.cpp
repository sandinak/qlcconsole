/*
  Q Light Controller Plus - qlcconsole
  boardtransport.cpp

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

#include <algorithm>
#include <cmath>
#include <tuple>
#include <QDateTime>
#include <QTimer>

#include "boardtransport.h"
#include "deskrecord.h"
#include "programmercontroller.h"
#include "outputrulekeeper.h"
#include "surfaceboardlog.h"
#include "inputoutputmap.h"
#include "surfacelayout.h"
#include "surfacesetup.h"
#include "fixturegroup.h"
#include "encoderbank.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "controlmap.h"
#include "qlcioplugin.h"
#include "track.h"
#include "show.h"
#include "doc.h"

namespace
{
const quint32 kNone = 0xFFFFFFFF;

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}
}

BoardTransport::BoardTransport(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom != nullptr)
    {
        connect(iom, &InputOutputMap::inputValueChanged, this,
                [this](quint32 u, quint32 ch, uchar v, const QString &) { handleInput(u, ch, v); });
        /* The board went away or came back: its modifier's release never comes,
           so a LATCH held as the cable went is let go (as ControlMap's Shift). */
        connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 u) {
            m_shift.remove(u);
            /* A board just plugged back (bench X28): its USB port is up before
               its firmware listens, so the lights, scribble strips and motors
               sent the moment the port opened can fall on deaf ears. Sent
               again once it has had time to start (the first send stays: a board
               that is ready needs no wait). */
            // A Mackie Control board is asked whether it is there (bench R1.10).
            mcuHello(u);
            QTimer::singleShot(kReplugResendMs, this, [this, u]() {
                if (isBoard(u))
                {
                    mcuHello(u);
                    resend(u);
                }
            });
        });
        // Its feedback line given (the set-up pairs it just after the input): asked then.
        connect(iom, &InputOutputMap::feedbackPatchChanged, this, [this](quint32 u) { mcuHello(u); });
        // What a Mackie Control board says of itself: its connection query is answered.
        connect(iom, &InputOutputMap::inputSysExReceived, this, &BoardTransport::handleSysEx);
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 u) {
            m_shift.remove(u);
            letGoOfHeld(u);
        });
        // A board patched, or its profile changed: back to Cues, its strips lit.
        connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 u) {
            m_mode.remove(u);
            m_modeShow.remove(u);
            m_trackOffset.remove(u);
            m_shift.remove(u);
            m_names.remove(u);
            m_counter.remove(u);
            m_nudge.remove(u);
            m_fineJog.remove(u);
            m_lastJog.remove(u);
            m_click.remove(u);
            letGoOfHeld(u);
            for (const quint64 k : m_touched.values())
                if (quint32(k >> 32) == u)
                    m_touched.remove(k);
            for (const quint64 k : m_sent.keys())
                if (quint32(k >> 32) == u)
                    m_sent.remove(k);
            if (isBoard(u))
            {
                mcuHello(u);
                refresh(u);
            }
        });
    }
    // Entering Operate: no modifier counts as held (a lost release must not arm it).
    connect(m_doc, &Doc::modeChanged, this, [this]() {
        m_shift.clear();
        /* A strip's group half picked (SEL held, V-Pot turned) is a Design
           edit: the mode changing drops it, and its scribble strip says the
           strip's own group again. */
        const QList<quint32> picking = m_assign.keys();
        m_assign.clear();
        for (const quint32 u : picking)
        {
            m_names.remove(u);
            refresh(u);
        }
    });
    /* A group deleted: a strip that was its master goes empty ("--", motor
       parked), not left holding a job to a group that is gone (a later group
       given that id would take it over unasked). */
    connect(m_doc, &Doc::fixtureGroupRemoved, this, &BoardTransport::groupRemoved);
    // SEL's lights follow the Build selection.
    if (ProgrammerController *pc = m_doc->programmer())
        connect(pc, &ProgrammerController::programmerSelectionChanged, this, &BoardTransport::refreshAll);
}

/*****************************************************************************
 * The Timeline
 *****************************************************************************/

void BoardTransport::reset()
{
    for (auto it = m_mode.constBegin(); it != m_mode.constEnd(); ++it)
        if (it.value() == Timeline)
        {
            note(it.key(), tr("Mode: Cues (a new show)"));
            emit said(tr("%1: a new show: back to Cues.").arg(shortName(it.key())));
        }
    m_stopArmed.clear();
    const QList<quint32> were = m_mode.keys();
    m_mode.clear();
    m_modeShow.clear();
    m_trackOffset.clear();
    m_shift.clear();
    m_touched.clear();
    m_sent.clear();
    m_names.clear();
    m_counter.clear();
    m_nudge.clear();
    m_fineJog.clear();
    m_lastJog.clear();
    m_jogSpeed.clear();
    m_jogPending.clear();
    m_spinTo = -1;
    m_spinPlaying = false;
    m_jogSeekAt = 0;
    m_click.clear();
    m_assign.clear();
    m_selHeld.clear();
    m_flashing.clear();
    for (quint32 u : were)
        emit modeChanged(u);
    updateDisplayTimer();
}

BoardTransport::Mode BoardTransport::mode(quint32 universe) const
{
    if (m_mode.value(universe, Cues) != Timeline || !hasTimeline())
        return Cues;
    // Only the Timeline it was switched into: another show opened there is not it.
    return m_modeShow.value(universe, 0xFFFFFFFF) == m_timeline.show()->id() ? Timeline : Cues;
}

void BoardTransport::resend(quint32 universe)
{
    for (const quint64 k : m_sent.keys())
        if (quint32(k >> 32) == universe)
            m_sent.remove(k);
    m_names.remove(universe);
    refresh(universe);
}

void BoardTransport::resendAll()
{
    m_sent.clear();
    m_names.clear();
    refreshAll();
}

void BoardTransport::setTimeline(const TimelineHandler &handler)
{
    m_timeline = handler;
    // A board in another show's Timeline: back to Cues, said (never on into this one).
    const quint32 now = hasTimeline() ? m_timeline.show()->id() : 0xFFFFFFFF;
    for (auto it = m_mode.begin(); it != m_mode.end(); ++it)
        if (it.value() == Timeline && m_modeShow.value(it.key(), 0xFFFFFFFF) != now)
        {
            const quint32 u = it.key();
            it.value() = Cues;
            m_modeShow.remove(u);
            note(u, tr("Mode: Cues (another show in the Timeline)"));
            emit said(tr("%1: another show in the Timeline: back to Cues.").arg(shortName(u)));
            emit modeChanged(u);
            if (ControlMap *cm = m_doc->controlMap())
                cm->resendFeedback();
        }
    watchTracks();
    refreshAll();
}

void BoardTransport::clearTimeline()
{
    m_timeline = TimelineHandler();
    m_jogPending.clear();
    m_spinTo = -1;
    m_spinPlaying = false;
    m_jogSeekAt = 0;
    delete m_trackWatch;
    m_trackWatch = nullptr;
    for (auto it = m_mode.begin(); it != m_mode.end(); ++it)
        if (it.value() == Timeline)
        {
            const quint32 u = it.key();
            it.value() = Cues;
            note(u, tr("Mode: Cues (the Timeline closed)"));
            emit said(tr("%1: the Timeline closed: back to Cues.").arg(shortName(u)));
            emit modeChanged(u);
        }
    refreshAll();
    if (ControlMap *cm = m_doc->controlMap())
        cm->resendFeedback();
}

bool BoardTransport::hasTimeline() const
{
    return m_timeline.show && m_timeline.show() != nullptr;
}

void BoardTransport::watchTracks()
{
    Show *show = hasTimeline() ? m_timeline.show() : nullptr;
    if (show == nullptr)
    {
        delete m_trackWatch;
        m_trackWatch = nullptr;
        return;
    }
    // One set of connections: the last show's (or this one's before a track was added) let go.
    delete m_trackWatch;
    m_trackWatch = new QObject(this);
    // A track's mute, solo, arm or level changed anywhere: the board's lights follow, once a turn.
    auto queue = [this]() {
        if (m_refreshQueued)
            return;
        m_refreshQueued = true;
        QTimer::singleShot(0, this, [this]() {
            m_refreshQueued = false;
            refreshAll();
        });
    };
    for (Track *t : show->tracks())
    {
        connect(t, &Track::muteChanged, m_trackWatch, queue);
        connect(t, &Track::soloChanged, m_trackWatch, queue);
        connect(t, &Track::changed, m_trackWatch, queue);
    }
}

/*****************************************************************************
 * The board
 *****************************************************************************/

SurfaceLayout BoardTransport::layoutOf(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    return SurfaceLayout::forProfile(ip != nullptr ? ip->profileName() : QString());
}

bool BoardTransport::isBoard(quint32 universe) const
{
    const SurfaceLayout l = layoutOf(universe);
    return l.isValid() && (l.strips().count() > 0 || l.transportKey(QStringLiteral("mode")) != kNone);
}

QString BoardTransport::shortName(quint32 universe) const
{
    return layoutOf(universe).shortName();
}

QList<quint32> BoardTransport::groupIds() const
{
    QList<quint32> ids;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        ids << g->id();
    std::sort(ids.begin(), ids.end());
    return ids;
}

QList<quint32> BoardTransport::stripOrderedGroups() const
{
    QList<quint32> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return out;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        if (!isBoard(u))
            continue;
        const int n = layoutOf(u).strips().count();
        for (int i = 0; i < n; ++i)
        {
            const quint32 g = stripGroup(u, i);
            if (g != FixtureGroup::invalidId() && !out.contains(g))
                out << g;
        }
    }
    return out;
}

Track *BoardTransport::trackOn(quint32 universe, int strip) const
{
    Show *show = hasTimeline() ? m_timeline.show() : nullptr;
    if (show == nullptr)
        return nullptr;
    const QList<Track *> tracks = show->tracks();
    const int i = m_trackOffset.value(universe, 0) + strip;
    return i >= 0 && i < tracks.size() ? tracks.at(i) : nullptr;
}

int BoardTransport::bankOffset(quint32 universe) const
{
    // Cues: the strips are the group masters a person gave them, never paged.
    return mode(universe) == Timeline ? m_trackOffset.value(universe, 0) : 0;
}

QString BoardTransport::modeText(quint32 universe) const
{
    if (!isBoard(universe))
        return QString();
    const int n = qMax(1, layoutOf(universe).strips().count());
    if (mode(universe) == Cues)
    {
        if (layoutOf(universe).strips().count() == 0 || hasGroupMasters(universe))
            return tr("Cues");
        return tr("Cues · No group masters assigned: pick a strip");
    }
    const int first = bankOffset(universe) + 1;
    return tr("%1 · %2-%3").arg(tr("Timeline")).arg(first).arg(first + n - 1);
}

QString BoardTransport::chipText(quint32 universe) const
{
    if (!isBoard(universe))
        return QString();
    // The footer's chip is short: the map's header says how to give a strip a group.
    const QString words = mode(universe) == Cues
                              ? (layoutOf(universe).strips().count() == 0 || hasGroupMasters(universe)
                                     ? tr("Cues") : tr("Cues · no group masters"))
                              : modeText(universe);
    return tr("%1: %2").arg(layoutOf(universe).shortName(), words);
}

quint32 BoardTransport::stripGroup(quint32 universe, int strip) const
{
    const SurfaceLayout l = layoutOf(universe);
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr || strip < 0 || strip >= l.strips().count())
        return FixtureGroup::invalidId();
    for (const ControlMap::Binding &b : cm->bindingsOn(universe, l.strips().faders.at(strip)))
        if (b.target.type == ControlMap::GroupLevelTarget && m_doc->fixtureGroup(b.target.id) != nullptr)
            return b.target.id;
    return FixtureGroup::invalidId();
}

bool BoardTransport::hasGroupMasters(quint32 universe) const
{
    const int n = layoutOf(universe).strips().count();
    for (int i = 0; i < n; ++i)
        if (stripGroup(universe, i) != FixtureGroup::invalidId())
            return true;
    return false;
}

bool BoardTransport::assignStripGroup(quint32 universe, int strip, quint32 groupId)
{
    const SurfaceLayout l = layoutOf(universe);
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr || strip < 0 || strip >= l.strips().count())
        return false;
    const quint32 fader = l.strips().faders.at(strip);
    const quint32 was = stripGroup(universe, strip);
    if (was == groupId)
        return true;
    if (was != FixtureGroup::invalidId())
        cm->removeBinding(ControlMap::job(ControlMap::GroupLevelTarget, was));
    cm->forgetPlaced(universe, fader);       // a person's choice: never paged or undone by a set-up
    const FixtureGroup *g = groupId != FixtureGroup::invalidId() ? m_doc->fixtureGroup(groupId) : nullptr;
    if (g != nullptr)
        cm->setBinding(ControlMap::Binding(universe, fader, ControlMap::job(ControlMap::GroupLevelTarget, groupId)));
    m_sent.remove(keyOf(universe, fader));
    m_doc->setModified();
    note(universe, g != nullptr ? tr("Strip %1: group master of %2").arg(strip + 1).arg(g->name())
                                : tr("Strip %1: no group master").arg(strip + 1));
    emit modeChanged(universe);         // the chip and the map's header ("no group masters")
    refresh(universe);
    return true;
}

void BoardTransport::groupRemoved(quint32 groupId)
{
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr)
        return;
    QSet<quint32> boards;
    for (const ControlMap::TargetType type : { ControlMap::GroupLevelTarget, ControlMap::FlashGroupTarget })
    {
        const ControlMap::Target t = ControlMap::job(type, groupId);
        const ControlMap::Binding *b = cm->binding(t);
        if (b == nullptr)
            continue;
        // The board may be unplugged: its kept (offline) patch says what it is.
        QString profile;
        InputOutputMap *iom = m_doc->inputOutputMap();
        if (const InputPatch *ip = iom != nullptr ? iom->inputPatch(b->universe) : nullptr)
            profile = ip->profileName();
        if (profile.isEmpty() && iom != nullptr)
            if (Universe *uni = iom->universe(b->universe))
                for (const Universe::OfflinePatch &op : uni->offlinePatches())
                    if (op.tag == Universe::InputPatchTag && !op.profile.isEmpty())
                        profile = op.profile;
        const SurfaceLayout::Strips s = SurfaceLayout::forProfile(profile).strips();
        if (!s.faders.contains(b->channel) && !s.mute.contains(b->channel))
            continue;       // not a strip's: a job a person gave elsewhere
        const quint32 u = b->universe;
        cm->forgetPlaced(u, b->channel);
        cm->removeBinding(t);
        boards << u;
    }
    for (const quint32 u : std::as_const(boards))
    {
        for (const quint64 k : m_sent.keys())
            if (quint32(k >> 32) == u)
                m_sent.remove(k);
        emit modeChanged(u);            // the chip and the map's header
        refresh(u);
    }
}

void BoardTransport::letGoOfHeld(quint32 universe)
{
    /* The board went away (or was patched again) with keys down: their
       releases never come. A MUTE's flash is let go of, SEL is up, a half
       made pick is dropped. */
    ControlMap *cm = m_doc->controlMap();
    for (const quint64 k : m_flashing.keys())
        if (quint32(k >> 32) == universe)
        {
            if (cm != nullptr)
                cm->setGroupFlash(m_flashing.value(k), false);
            m_flashing.remove(k);
        }
    for (const quint64 k : m_selHeld.values())
        if (quint32(k >> 32) == universe)
            m_selHeld.remove(k);
    if (m_assign.remove(universe) > 0)
        m_names.remove(universe);
}

int BoardTransport::assigningStrip(quint32 universe) const
{
    return m_assign.contains(universe) ? m_assign.value(universe).first : -1;
}

QString BoardTransport::jobWords(quint32 universe, quint32 channel, Mode in, bool brief) const
{
    if (!isBoard(universe))
        return QString();
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    auto say = [brief](const QString &shortWords, const QString &longWords) { return brief ? shortWords : longWords; };
    if (is("mode"))
        return in == Timeline ? say(tr("Cues"), tr("Back to Cues")) : say(tr("Timeline"), tr("To the Timeline"));
    if (l.modeKeys().contains(channel))
        return l.modeKeys().value(channel) == QLatin1String("timeline") ? say(tr("Timeline"), tr("Run mode: Timeline"))
                                                                       : say(tr("Cues"), tr("Run mode: Cues"));
    if (is("bankLeft"))
        return say(tr("◀ 8"), tr("Strips back 8"));
    if (is("bankRight"))
        return say(tr("8 ▶"), tr("Strips on 8"));
    if (is("channelLeft"))
        return say(tr("◀ 1"), tr("Strips back 1"));
    if (is("channelRight"))
        return say(tr("1 ▶"), tr("Strips on 1"));
    const int offset = in == Timeline ? m_trackOffset.value(universe, 0) : bankOffset(universe);
    if (in == Cues)
    {
        int i = int(s.sel.indexOf(channel));
        const bool mute = i < 0 && s.mute.contains(channel);
        if (mute)
            i = int(s.mute.indexOf(channel));
        if (i < 0)
        {
            const int v = int(s.vpots.indexOf(channel));
            if (v >= 0 && assigningStrip(universe) == v)
                return say(tr("Group?"), tr("Turn: the group strip %1 is master of").arg(v + 1));
            const int p = int(s.vpush.indexOf(channel));
            if (p >= 0 && assigningStrip(universe) == p)
                return say(tr("OK"), tr("Push: strip %1 takes that group").arg(p + 1));
            return QString();
        }
        const FixtureGroup *g = m_doc->fixtureGroup(stripGroup(universe, i));
        if (g == nullptr)
            return mute ? QString() : say(tr("Sel"), tr("Select (no group master: hold SEL and turn V-Pot %1)").arg(i + 1));
        return mute ? say(tr("Flash"), tr("Flash %1").arg(g->name())) : say(tr("Select"), tr("Select %1").arg(g->name()));
    }
    // The Timeline: each strip is a track, by its place on the faders.
    const QList<std::tuple<const QList<quint32> *, QString, QString>> keys = {
        { &s.faders, tr("Track %1"), tr("Track %1 level") }, { &s.sel, tr("Sel %1"), tr("Select track %1") },
        { &s.mute, tr("Mute %1"), tr("Mute track %1") }, { &s.solo, tr("Solo %1"), tr("Solo track %1") },
        { &s.rec, tr("Arm %1"), tr("Arm track %1") } };
    for (const auto &k : keys)
    {
        const int i = int(std::get<0>(k)->indexOf(channel));
        if (i >= 0)
            return say(std::get<1>(k), std::get<2>(k)).arg(offset + i + 1);
    }
    for (int i = 0; i < s.faders.size(); ++i)
        if (l.touchOf(s.faders.at(i)) == channel)
            return say(tr("Touch %1"), tr("Touch: track %1")).arg(offset + i + 1);
    if (is("play"))
        return say(tr("Play"), tr("Play the Timeline"));
    if (is("stop"))
        return say(tr("Stop"), tr("Stop the Timeline"));
    if (is("rewind"))
        return say(tr("◀ Mark"), tr("Previous marker"));
    if (is("ff"))
        return say(tr("Mark ▶"), tr("Next marker"));
    if (is("record") || is("marker"))
        return say(tr("+ Mark"), tr("Marker here"));
    if (is("scrub"))
        return say(tr("Fine"), tr("SCRUB: the jog a frame a click (else faster as it turns faster)"));
    if (is("nudge"))
        return say(tr("Nudge"), tr("Nudge: REW / FF step a beat (a second in SMPTE)"));
    if (is("click"))
        return say(tr("Click"), tr("Click: the lamp flashes and the Timeline clicks on the beat"));
    if (is("timecode"))
        return say(tr("SMPTE/Beats"), tr("The display: time or bars and beats"));
    if (is("cycle"))
        return say(tr("Cycle"), tr("Cycle A-B on the Timeline"));
    if (is("jog"))
        return say(tr("Scrub"), tr("Scrub (Shift: zoom)"));
    return QString();
}

bool BoardTransport::owns(quint32 universe, quint32 channel) const
{
    if (universe == ControlMap::KeyboardUniverse || !isBoard(universe))
        return false;
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    for (const char *k : { "mode", "bankLeft", "bankRight", "channelLeft", "channelRight" })
        if (l.transportKey(QLatin1String(k)) == channel)
            return true;
    if (l.modeKeys().contains(channel))
        return true;
    if (s.sel.contains(channel))
        return true;
    ControlMap *cm = m_doc->controlMap();
    if (mode(universe) != Timeline)
    {
        // MUTE flashes the strip's group master, when a person gave it no job of its own.
        const int m = int(s.mute.indexOf(channel));
        if (m >= 0)
            return m_flashing.contains(keyOf(universe, channel))
                   || (cm != nullptr && cm->bindingsOn(universe, channel).isEmpty()
                       && stripGroup(universe, m) != FixtureGroup::invalidId());
        // SEL held, in Design: the strip's V-Pot and its push pick its group.
        const int v = qMax(int(s.vpots.indexOf(channel)), int(s.vpush.indexOf(channel)));
        if (v >= 0 && m_doc->mode() == Doc::Design && v < s.sel.size()
            && (m_selHeld.contains(keyOf(universe, quint32(v))) || assigningStrip(universe) == v))
            return true;
        return false;
    }
    if (s.faders.contains(channel) || s.mute.contains(channel) || s.solo.contains(channel) || s.rec.contains(channel))
        return true;
    for (quint32 f : s.faders)
        if (l.touchOf(f) == channel)
            return true;
    const bool shift = m_shift.contains(universe);
    // The emergency stop and its release stay the desk's: its STOP, and PLAY after a stop.
    if (channel == l.transportKey(QStringLiteral("stop")))
        return !shift;
    /* After an emergency stop PLAY is never the Timeline's: the desk has it,
       and PLAY only releases the stop (Shift+PLAY where the map asks for
       Shift; never while the hand is still on the stop chord).
       DeskRecord::handleInput() asks this before it takes a key (after its
       chordInput()): a no here is what gives PLAY to the desk. */
    if (channel == l.transportKey(QStringLiteral("play")))
        return !(m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped());
    for (const char *k : { "rewind", "ff", "record", "cycle", "jog", "marker", "nudge", "click", "timecode", "scrub" })
        if (l.transportKey(QLatin1String(k)) == channel)
            return true;
    return false;
}

bool BoardTransport::timelineCycleOn() const
{
    return m_timeline.cycleOn && m_timeline.cycleOn();
}

bool BoardTransport::toggleTimelineCycle()
{
    if (!m_timeline.toggleCycle)
        return false;
    m_timeline.toggleCycle();
    refreshAll();
    return true;
}

bool BoardTransport::setMode(quint32 universe, Mode to, QString *why)
{
    if (!isBoard(universe))
        return false;
    if (to == Timeline && !hasTimeline())
    {
        if (why != nullptr)
            *why = tr("no Timeline is open (open the Timeline view with a show)");
        return false;
    }
    if (mode(universe) == to)
        return true;
    m_mode.insert(universe, to);
    if (to == Timeline)
        m_modeShow.insert(universe, m_timeline.show()->id());
    else
        m_modeShow.remove(universe);
    for (const quint64 k : m_touched.values())
        if (quint32(k >> 32) == universe)
            m_touched.remove(k);
    for (const quint64 k : m_sent.keys())
        if (quint32(k >> 32) == universe)
            m_sent.remove(k);       // the motors are sent their new jobs, whatever was sent before
    m_names.remove(universe);
    m_assign.remove(universe);
    note(universe, to == Timeline ? tr("Mode: Timeline (the transport and the strips play the Timeline)")
                                    : tr("Mode: Cues (the transport is GO / Back, the strips the groups)"));
    emit modeChanged(universe);
    if (to == Timeline)
        watchTracks();
    else if (ControlMap *cm = m_doc->controlMap())
        cm->resendFeedback();       // the desk's and the show's lights and motors are theirs again
    refresh(universe);
    updateDisplayTimer();
    return true;
}

bool BoardTransport::page(quint32 universe, int delta)
{
    if (!isBoard(universe))
        return false;
    const SurfaceLayout l = layoutOf(universe);
    const int n = qMax(1, l.strips().count());
    const bool timeline = mode(universe) == Timeline;
    if (!timeline)
    {
        // Cues: each strip is the group master a person gave it; nothing to page.
        emit said(tr("%1: in Cues each fader is the group master you gave it (no banks): "
                     "hold SEL and turn its V-Pot, or pick it on the board's map.").arg(l.shortName()));
        return false;
    }
    const int count = hasTimeline() ? int(m_timeline.show()->tracks().size()) : 0;
    const int now = bankOffset(universe);
    int next = qMax(0, now + delta);
    if (next >= count)
        next = now;
    if (next == now)
    {
        emit said(delta > 0 ? tr("%1: no more %2 that way.").arg(l.shortName(), timeline ? tr("tracks") : tr("groups"))
                            : tr("%1: already at the first %2.").arg(l.shortName(), timeline ? tr("track") : tr("group")));
        return false;
    }
    m_trackOffset.insert(universe, next);
    note(universe, tr("Bank: %1 %2-%3").arg(tr("tracks")).arg(next + 1)
                       .arg(qMin(count, next + n)));
    emit pageChanged(universe);
    emit said(chipText(universe));
    refresh(universe);
    return true;
}

/*****************************************************************************
 * Input
 *****************************************************************************/

void BoardTransport::handleInput(quint32 universe, quint32 channel, uchar value)
{
    if (universe == ControlMap::KeyboardUniverse || !isBoard(universe))
        return;
    const SurfaceLayout l = layoutOf(universe);
    if (channel == l.shiftChannel())
    {
        if (value > 0)
        {
            m_shift.insert(universe);
            // Shift arriving under a held STOP: the Timeline's stop is not armed any more.
            if (m_stopArmed.contains(universe))
                cancelStop(universe, tr("%1: SHIFT pressed: the Timeline's stop let go of.").arg(l.shortName()));
        }
        else
            m_shift.remove(universe);
        return;
    }
    /* The board's stop chord (the P1-M's STOP + RECORD, DeskRecord::chordInput()):
       its second control is the emergency stop's, never a Timeline job: the
       STOP held for the Timeline is let go of, and RECORD adds no marker. */
    if (value > 0 && m_doc->deskRecord() != nullptr && m_doc->deskRecord()->chordPartnerDown(universe, channel))
    {
        if (m_stopArmed.contains(universe))
            cancelStop(universe, tr("%1: the stop chord is down: the Timeline's stop let go of.").arg(l.shortName()));
        return;
    }
    // STOP let go before its hold: nothing happens.
    if (value == 0 && m_stopArmed.contains(universe) && channel == l.transportKey(QStringLiteral("stop")))
    {
        cancelStop(universe, tr("%1: Timeline not stopped: let go too soon (hold STOP for a second).").arg(l.shortName()));
        return;
    }
    const SurfaceLayout::Strips &s = l.strips();
    const bool timeline = mode(universe) == Timeline;
    if (timeline)
    {
        // A hand on a track's fader: its motor is left alone; let go, it is sent the level.
        const quint32 fader = l.faderOfTouch(channel);
        const int strip = int(s.faders.indexOf(fader));
        if (strip >= 0)
        {
            if (value > 0)
                m_touched.insert(keyOf(universe, fader));
            else if (m_touched.remove(keyOf(universe, fader)))
                refresh(universe);
            return;
        }
        const int f = int(s.faders.indexOf(channel));
        if (f >= 0)
        {
            moveFader(universe, f, value);
            return;
        }
        if (channel == l.transportKey(QStringLiteral("jog")) && owns(universe, channel))
        {
            // Mackie's jog: bit 6 set is counter-clockwise (SignedBit's opposite).
            const int steps = -EncoderBank::decode(EncoderBank::SignedBit, value);
            if (steps == 0)
                return;
            if (m_shift.contains(universe))
            {
                if (m_timeline.zoom)
                    m_timeline.zoom(steps);
            }
            else if (m_timeline.position && m_timeline.seek)
                jog(universe, l, steps);
            else if (m_timeline.scrub)
                m_timeline.scrub(steps);
            return;
        }
    }
    if (!timeline && assignInput(universe, l, channel, value))
        return;
    /* Cues: MUTE flashes its strip's group master while it is held (its
       release always lets go, whatever the mode is by then). */
    if ((!timeline && s.mute.contains(channel) && owns(universe, channel))
        || (value == 0 && m_flashing.contains(keyOf(universe, channel))))
    {
        ControlMap *cm = m_doc->controlMap();
        const quint64 k = keyOf(universe, channel);
        if (value > 0)
        {
            const quint32 g = stripGroup(universe, int(s.mute.indexOf(channel)));
            if (cm != nullptr && g != FixtureGroup::invalidId() && !m_flashing.contains(k))
            {
                cm->setGroupFlash(g, true);
                m_flashing.insert(k, g);
                send(universe, channel, 255);
                /* Said on the screen, never a silent key (bench X7): what is held, or why
                   there is nothing to see. */
                const FixtureGroup *fg = m_doc->fixtureGroup(g);
                const QString name = fg != nullptr ? fg->name() : QString();
                const int strip = int(s.mute.indexOf(channel)) + 1;
                const QString line = cm->flashedChannels() > 0
                              ? tr("%1: MUTE %2 flashes %3 at full while you hold it.").arg(l.shortName()).arg(strip).arg(name)
                              : tr("%1: MUTE %2: %3 has no dimmer or colour channel to flash (is it patched?).")
                                    .arg(l.shortName()).arg(strip).arg(name);
                // The Board Log has what the footer was told (bench R1.1: it had nothing of a MUTE).
                note(universe, tr("MUTE %1: %2 flashed at full, %3 channel(s); footer: %4")
                                   .arg(strip).arg(name).arg(cm->flashedChannels()).arg(line));
                emit said(line);
                // The emergency stop lets the flash go: the lamp follows (after the map's own let-go).
                if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
                    connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, &BoardTransport::refreshAll,
                            Qt::ConnectionType(Qt::QueuedConnection | Qt::UniqueConnection));
            }
        }
        else if (m_flashing.contains(k))
        {
            if (cm != nullptr)
                cm->setGroupFlash(m_flashing.value(k), false);
            m_flashing.remove(k);
            send(universe, channel, 0);
            note(universe, tr("MUTE %1 let go: the flash ends").arg(s.mute.indexOf(channel) + 1));
        }
        return;
    }
    if (value == 0)
        return;     // the keys act on their press

    if (l.modeKeys().contains(channel))
    {
        pressModeKey(universe, l, channel);
        return;
    }
    if (channel == l.transportKey(QStringLiteral("mode")))
    {
        const Mode want = timeline ? Cues : Timeline;
        const QString key = l.indexOf(channel) >= 0 ? l.controls().at(l.indexOf(channel)).face : QString();
        // Two controls in Operate: the transport never changes under a running show by one press.
        if (m_doc->mode() == Doc::Operate && !m_shift.contains(universe))
        {
            emit said(tr("%1: hold %2 and press %3 to switch to %4.")
                          .arg(l.shortName(), shiftFace(l), key.toUpper(), want == Timeline ? tr("the Timeline") : tr("Cues")));
            return;
        }
        QString why;
        if (!setMode(universe, want, &why))
            emit said(tr("%1: not switched to the Timeline: %2.").arg(l.shortName(), why));
        else
            emit said(chipText(universe));
        return;
    }
    const QList<QPair<const char *, int>> pages = { { "bankLeft", -8 }, { "bankRight", 8 },
                                                     { "channelLeft", -1 }, { "channelRight", 1 } };
    for (const auto &p : pages)
        if (channel == l.transportKey(QLatin1String(p.first)))
        {
            /* Shift + BANK steps the V-Pots' Encoder bank (their banks of
               attributes); BANK alone pages the strips. */
            if (m_shift.contains(universe) && qAbs(p.second) == 8)
            {
                EncoderBank *enc = m_doc->controlMap() != nullptr ? m_doc->controlMap()->encoderBank() : nullptr;
                if (enc != nullptr && enc->isEnabled() && enc->device().universe == universe)
                {
                    enc->stepBank(p.second > 0 ? 1 : -1);
                    emit said(tr("%1: V-Pots: %2").arg(l.shortName(), EncoderBank::bankName(enc->bank())));
                }
                else
                    emit said(tr("%1: the V-Pots are not the Encoder bank in this show.").arg(l.shortName()));
                return;
            }
            page(universe, p.second);
            return;
        }
    if (s.sel.contains(channel) || (timeline && (s.mute.contains(channel) || s.solo.contains(channel)
                                                 || s.rec.contains(channel))))
    {
        pressStrip(universe, l, channel);
        return;
    }
    if (timeline && owns(universe, channel))
        pressTransport(universe, l, channel);
}

bool BoardTransport::pressModeKey(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const Mode want = l.modeKeys().value(channel) == QLatin1String("timeline") ? Timeline : Cues;
    const int i = l.indexOf(channel);
    const QString key = i >= 0 ? l.controls().at(i).face.toUpper() : QString();
    const QString name = want == Timeline ? tr("the Timeline") : tr("Cues");
    if (mode(universe) == want)
    {
        emit said(chipText(universe));
        refresh(universe);
        return true;
    }
    // Two controls in Operate, as the mode toggle: a running show never changes under one press.
    if (m_doc->mode() == Doc::Operate && !m_shift.contains(universe))
    {
        emit said(tr("%1: hold %2 and press %3 to switch to %4.").arg(l.shortName(), shiftFace(l), key, name));
        return false;
    }
    QString why;
    if (!setMode(universe, want, &why))
    {
        emit said(tr("%1: not switched to the Timeline: %2.").arg(l.shortName(), why));
        refresh(universe);      // the lit key stays the mode's
        return false;
    }
    emit said(chipText(universe));
    return true;
}

bool BoardTransport::assignInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value)
{
    const SurfaceLayout::Strips &s = l.strips();
    const int sel = int(s.sel.indexOf(channel));
    if (sel >= 0)
    {
        const quint64 k = keyOf(universe, quint32(sel));
        if (value > 0)
        {
            m_selHeld.insert(k);
            return false;       // SEL still selects its group on the press
        }
        m_selHeld.remove(k);
        if (assigningStrip(universe) == sel)
        {
            m_assign.remove(universe);
            emit said(tr("%1: strip %2 not changed (push its V-Pot before letting go of SEL).").arg(l.shortName()).arg(sel + 1));
            m_names.remove(universe);
            refresh(universe);
        }
        return true;
    }
    const int v = int(s.vpots.indexOf(channel));
    const int p = int(s.vpush.indexOf(channel));
    const int strip = v >= 0 ? v : p;
    if (strip < 0 || !owns(universe, channel))
        return false;
    const QList<quint32> groups = groupIds();
    if (v >= 0)
    {
        const int steps = -EncoderBank::decode(EncoderBank::SignedBit, value);
        if (steps == 0)
            return true;
        int at = m_assign.contains(universe) && m_assign.value(universe).first == strip
                     ? m_assign.value(universe).second
                     : int(groups.indexOf(stripGroup(universe, strip)));
        at = qBound(-1, at + steps, int(groups.size()) - 1);
        m_assign.insert(universe, qMakePair(strip, at));
        const FixtureGroup *g = at >= 0 ? m_doc->fixtureGroup(groups.at(at)) : nullptr;
        emit said(tr("%1: strip %2: %3 (push V-Pot %2 to give it).").arg(l.shortName()).arg(strip + 1)
                      .arg(g != nullptr ? g->name() : tr("no group")));
        stripNames(universe);
        return true;
    }
    if (value == 0)
        return true;
    if (assigningStrip(universe) != strip)
    {
        emit said(tr("%1: turn V-Pot %2 to pick strip %2's group, then push it.").arg(l.shortName()).arg(strip + 1));
        return true;
    }
    const int at = m_assign.value(universe).second;
    m_assign.remove(universe);
    const quint32 gid = at >= 0 && at < groups.size() ? groups.at(at) : FixtureGroup::invalidId();
    m_names.remove(universe);
    assignStripGroup(universe, strip, gid);
    const FixtureGroup *g = m_doc->fixtureGroup(gid);
    emit said(g != nullptr ? tr("%1: strip %2 is the group master of %3.").arg(l.shortName()).arg(strip + 1).arg(g->name())
                           : tr("%1: strip %2 has no group master.").arg(l.shortName()).arg(strip + 1));
    return true;
}

void BoardTransport::pressStrip(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const SurfaceLayout::Strips &s = l.strips();
    if (mode(universe) == Cues)
    {
        const int i = int(s.sel.indexOf(channel));
        FixtureGroup *group = m_doc->fixtureGroup(stripGroup(universe, i));
        ProgrammerController *pc = m_doc->programmer();
        if (group == nullptr || pc == nullptr)
        {
            emit said(tr("%1: strip %2 is no group's master (hold SEL and turn V-Pot %2, or pick it on the board's map).")
                          .arg(l.shortName()).arg(i + 1));
            return;
        }
        const QList<quint32> fixtures = group->fixtureList();
        // SEL picks that group in Build; again lets it go.
        if (!fixtures.isEmpty() && pc->allInProgrammerSelection(fixtures) && pc->programmerSelection().size() == fixtures.size())
            pc->clearProgrammerSelection();
        else
            pc->setProgrammerSelection(fixtures);
        note(universe, tr("SEL %1: %2 %3").arg(i + 1).arg(group->name(),
                                                         pc->programmerSelection().isEmpty() ? tr("let go") : tr("selected")));
        refresh(universe);
        return;
    }
    int strip = -1;
    QString what;
    for (const QPair<const QList<quint32> *, QString> &k : QList<QPair<const QList<quint32> *, QString>>{
             { &s.sel, QStringLiteral("sel") }, { &s.mute, QStringLiteral("mute") },
             { &s.solo, QStringLiteral("solo") }, { &s.rec, QStringLiteral("rec") } })
        if (k.first->contains(channel))
        {
            strip = int(k.first->indexOf(channel));
            what = k.second;
        }
    Track *t = trackOn(universe, strip);
    if (t == nullptr)
    {
        emit said(tr("%1: strip %2 has no track.").arg(l.shortName()).arg(strip + 1));
        return;
    }
    if (what == QLatin1String("sel"))
    {
        if (m_timeline.selectTrack)
            m_timeline.selectTrack(t);
        note(universe, tr("SEL %1: track %2 selected").arg(strip + 1).arg(t->name()));
    }
    else if (what == QLatin1String("mute"))
    {
        t->setMute(!t->isMute());
        note(universe, tr("MUTE %1: track %2 %3").arg(strip + 1).arg(t->name(), t->isMute() ? tr("muted") : tr("on")));
    }
    else if (what == QLatin1String("solo"))
    {
        t->setSolo(!t->isSolo());
        note(universe, tr("SOLO %1: track %2 %3").arg(strip + 1).arg(t->name(), t->isSolo() ? tr("soloed") : tr("not soloed")));
    }
    else
    {
        t->setArmed(!t->isArmed());
        note(universe, tr("REC %1: track %2 %3").arg(strip + 1).arg(t->name(), t->isArmed() ? tr("armed") : tr("not armed")));
    }
    if (what != QLatin1String("sel"))
        m_doc->setModified();
    refresh(universe);
}

/* The board's modifier as its own face says it (the P1-M has no Shift key:
   its modifier is LATCH), the word "SHIFT" where the face is that. */
QString BoardTransport::shiftFace(const SurfaceLayout &l)
{
    const int i = l.indexOf(l.shiftChannel());
    const QString face = i >= 0 ? l.controls().at(i).face.toUpper() : QString();
    return face.isEmpty() ? tr("SHIFT") : face;
}

bool BoardTransport::guardedInOperate(quint32 universe, const SurfaceLayout &l, const QString &what)
{
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    if (m_doc->mode() != Doc::Operate || !playing || m_shift.contains(universe))
        return false;
    emit said(tr("%1: the Timeline is running: hold %2 and press %3.").arg(l.shortName(), shiftFace(l), what));
    note(universe, tr("%1 refused: the Timeline runs in Operate and %2 is not held").arg(what, shiftFace(l)));
    return true;
}

void BoardTransport::armStop(quint32 universe, const SurfaceLayout &l)
{
    // This board's own hold: another board's STOP never takes it over.
    const quint64 arming = ++m_stopArmings;
    m_stopArmed.insert(universe, arming);
    QTimer::singleShot(m_stopHoldMs, this, [this, universe, arming]() { stopHeld(universe, arming); });
    note(universe, tr("STOP held: the Timeline stops after %1 s").arg(m_stopHoldMs / 1000.0));
    emit said(tr("%1: hold STOP to stop the Timeline (%2 stops everything).")
                  .arg(l.shortName(), m_doc->deskRecord() != nullptr ? m_doc->deskRecord()->stopWords(universe)
                                                                       : tr("Shift + STOP")));
}

void BoardTransport::cancelStop(quint32 universe, const QString &why)
{
    if (m_stopArmed.remove(universe) == 0)
        return;
    note(universe, tr("STOP hold let go of: the Timeline not stopped"));
    emit said(why);
}

void BoardTransport::stopHeld(quint32 universe, quint64 arming)
{
    if (m_stopArmed.value(universe, 0) != arming)
        return;         // let go of, or armed again since
    m_stopArmed.remove(universe);
    if (m_shift.contains(universe) || mode(universe) != Timeline)
        return;
    /* Stopped meanwhile (the screen, an emergency stop) or out of Operate:
       nothing to stop -- a stop now would send the playhead back to the top. */
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    if (!playing || m_doc->mode() != Doc::Operate)
    {
        note(universe, tr("STOP hold: the Timeline was no longer running: nothing done"));
        return;
    }
    if (m_timeline.stop)
        m_timeline.stop();
    note(universe, tr("STOP held: the Timeline stopped"));
    emit said(tr("%1: Timeline stopped.").arg(shortName(universe)));
    refresh(universe);
}

bool BoardTransport::pressTransport(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    const bool paused = m_timeline.isPaused && m_timeline.isPaused();
    const bool operate = m_doc->mode() == Doc::Operate;
    /* Operate (bench X24, his decision): STOP alone PAUSES the Timeline (the
       playhead stops, the look holds, nothing goes dark) and PLAY alone
       resumes a paused one; starting one that is stopped (at the start, or
       after a locate) takes SHIFT + PLAY. Shift + STOP is the emergency
       stop. In Design every key is one press. */
    if (is("stop") && operate)
    {
        if (playing && m_timeline.playPause)
        {
            m_timeline.playPause();
            note(universe, tr("STOP: the Timeline paused (PLAY resumes it)"));
            emit said(tr("%1: Timeline paused: PLAY resumes it (%2 stops everything).")
                          .arg(l.shortName(), m_doc->deskRecord() != nullptr ? m_doc->deskRecord()->stopWords(universe)
                                                                               : tr("Shift + STOP")));
        }
        else
            emit said(paused ? tr("%1: the Timeline is paused: PLAY resumes it.").arg(l.shortName())
                             : tr("%1: the Timeline is not running.").arg(l.shortName()));
        refresh(universe);
        return false;
    }
    if (is("play") && operate && !playing && !paused && !m_shift.contains(universe))
    {
        emit said(tr("%1: starting the Timeline in Operate: hold %2 and press PLAY.").arg(l.shortName(), shiftFace(l)));
        note(universe, tr("PLAY refused: the Timeline is stopped in Operate and %1 is not held").arg(shiftFace(l)));
        return false;
    }
    if (is("play") && guardedInOperate(universe, l, tr("PLAY to pause it, or press STOP")))
        return false;
    if ((is("rewind") || is("ff")) && guardedInOperate(universe, l, is("ff") ? tr("FF") : tr("REW")))
        return false;
    // CYCLE would loop a running show A-B under the operator: two controls there too.
    if (is("cycle") && guardedInOperate(universe, l, tr("CYCLE")))
        return false;
    // A show slaved to timecode is never moved from a board.
    if ((is("rewind") || is("ff")) && m_timeline.followsTimecode && m_timeline.followsTimecode())
    {
        emit said(tr("%1: the Timeline follows timecode: it is not moved from here.").arg(l.shortName()));
        return false;
    }
    if (is("play") && m_timeline.playPause)
    {
        m_timeline.playPause();
        note(universe, tr("PLAY: the Timeline"));
    }
    else if (is("stop") && m_timeline.stop)
    {
        m_timeline.stop();
        note(universe, tr("STOP: the Timeline (%1 is the emergency stop)")
                           .arg(m_doc->deskRecord() != nullptr ? m_doc->deskRecord()->stopWords(universe)
                                                               : tr("Shift + STOP")));
    }
    else if (is("cycle") && m_timeline.toggleCycle)
    {
        m_timeline.toggleCycle();
        note(universe, timelineCycleOn() ? tr("CYCLE: the Timeline's cycle on")
                                         : tr("CYCLE: the Timeline's cycle off"));
    }
    else if ((is("rewind") || is("ff")) && m_nudge.contains(universe))
    {
        // NUDGE lit: a beat (BEATS on the display) or a second (SMPTE) back or on.
        if (!m_timeline.position || !m_timeline.seek || !hasTimeline())
            return false;
        const qint64 now = qint64(m_timeline.position());
        double beatMs = 1000.0;
        if (showsBeats(universe))
        {
            beatAt(m_timeline.show(), quint32(now), nullptr, &beatMs);
            if (beatMs <= 0)
                beatMs = 1000.0;
        }
        const qint64 to = qMax(qint64(0), now + qint64(qRound(is("ff") ? beatMs : -beatMs)));
        m_timeline.seek(quint32(to));
        note(universe, tr("NUDGE: the playhead to %1 ms").arg(to));
    }
    else if (is("rewind") && m_timeline.jumpMarker)
        m_timeline.jumpMarker(-1);
    else if (is("ff") && m_timeline.jumpMarker)
        m_timeline.jumpMarker(1);
    else if (is("scrub"))
    {
        if (!m_fineJog.remove(universe))
            m_fineJog.insert(universe);
        emit said(m_fineJog.contains(universe) ? tr("%1: SCRUB lit: the jog moves a frame a click.").arg(l.shortName())
                                               : tr("%1: SCRUB dark: the jog moves faster the faster it turns.").arg(l.shortName()));
    }
    else if (is("nudge"))
    {
        if (!m_nudge.remove(universe))
            m_nudge.insert(universe);
        emit said(m_nudge.contains(universe) ? tr("%1: NUDGE on: REW and FF step a %2.")
                                                   .arg(l.shortName(), showsBeats(universe) ? tr("beat") : tr("second"))
                                             : tr("%1: NUDGE off: REW and FF go to the markers.").arg(l.shortName()));
    }
    else if (is("click"))
    {
        if (!m_click.remove(universe))
            m_click.insert(universe);
        emit said(m_click.contains(universe) ? tr("%1: CLICK on: its lamp flashes and the Timeline clicks on the beat.").arg(l.shortName())
                                             : tr("%1: CLICK off.").arg(l.shortName()));
        updateDisplayTimer();
    }
    else if (is("timecode"))
    {
        const bool beats = !showsBeats(universe);
        m_counter.insert(universe, beats ? 1 : 0);
        emit said(beats ? tr("%1: the display counts bars and beats.").arg(l.shortName())
                        : tr("%1: the display shows the time.").arg(l.shortName()));
        refreshDisplay(universe);
    }
    else if (is("record") || is("marker"))
    {
        // A marker is an edit: in Design only (rule 8).
        if (m_doc->mode() == Doc::Operate)
        {
            emit said(tr("%1: markers are added in Design.").arg(l.shortName()));
            return false;
        }
        if (m_timeline.addMarker)
        {
            m_timeline.addMarker();
            note(universe, tr("RECORD: a marker at the playhead"));
        }
    }
    else
        return false;
    QTimer::singleShot(0, this, [this, universe]() { refresh(universe); });
    return true;
}

void BoardTransport::moveFader(quint32 universe, int strip, uchar value)
{
    Track *t = trackOn(universe, strip);
    if (t == nullptr)
        return;
    const quint32 ch = layoutOf(universe).strips().faders.at(strip);
    // The fader's own move: never sent back to its motor.
    m_sent.insert(keyOf(universe, ch), int(value));
    t->setIntensity(qreal(value) / 255.0);
}

/*****************************************************************************
 * Lights, motors and names
 *****************************************************************************/

void BoardTransport::send(quint32 universe, quint32 channel, uchar value)
{
    if (channel == kNone)
        return;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom != nullptr)
        iom->sendFeedBack(universe, channel, value, QVariant());
}

void BoardTransport::note(quint32 universe, const QString &text)
{
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, text);
}

void BoardTransport::refreshAll()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (isBoard(u))
            refresh(u);
}

void BoardTransport::refresh(quint32 universe)
{
    if (!isBoard(universe))
        return;
    stripLights(universe);
    stripNames(universe);
    refreshDisplay(universe);
}

void BoardTransport::stripLights(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    const bool timeline = mode(universe) == Timeline;
    send(universe, l.transportKey(QStringLiteral("mode")), timeline ? 255 : 0);
    // The run-mode keys: the mode's lit, the others dark (one source: mode()).
    for (auto it = l.modeKeys().constBegin(); it != l.modeKeys().constEnd(); ++it)
        send(universe, it.key(), (it.value() == QLatin1String("timeline")) == timeline ? 255 : 0);
    if (!timeline)
    {
        // SEL lit while its strip's group is what Build has selected.
        ProgrammerController *pc = m_doc->programmer();
        ControlMap *cm = m_doc->controlMap();
        for (int i = 0; i < s.sel.size(); ++i)
        {
            const FixtureGroup *group = m_doc->fixtureGroup(stripGroup(universe, i));
            const bool lit = group != nullptr && pc != nullptr && !group->fixtureList().isEmpty()
                             && pc->allInProgrammerSelection(group->fixtureList());
            send(universe, s.sel.at(i), lit ? 255 : 0);
        }
        for (int i = 0; i < s.count(); ++i)
        {
            // A strip that is nobody's master: its motor parked at 0 (its own job's feedback otherwise).
            const quint32 fader = s.faders.at(i);
            if (cm != nullptr && cm->bindingsOn(universe, fader).isEmpty())
                sendCached(universe, fader, 0);
            else
                m_sent.remove(keyOf(universe, fader));
            const quint32 mute = s.mute.value(i, kNone);
            /* Lit by what the map holds flashed, not by the key: an emergency
               stop lets go of a flash under a MUTE still down. */
            if (mute != kNone && owns(universe, mute))
                send(universe, mute, cm != nullptr && m_flashing.contains(keyOf(universe, mute))
                                             && cm->isFlashing(m_flashing.value(keyOf(universe, mute))) ? 255 : 0);
        }
        transportLamps(universe, l, true);
        return;
    }
    Track *selected = m_timeline.selectedTrack ? m_timeline.selectedTrack() : nullptr;
    for (int i = 0; i < s.count(); ++i)
    {
        Track *t = trackOn(universe, i);
        const quint32 fader = s.faders.at(i);
        const quint64 fk = keyOf(universe, fader);
        if (!m_touched.contains(fk))
        {
            const int level = t != nullptr ? qRound(t->intensity() * 255.0) : 0;
            // Not echoed to a fader that just sent it, nor driven while a hand is on it.
            if (m_sent.value(fk, -1) != level)
            {
                m_sent.insert(fk, level);
                send(universe, fader, uchar(level));
            }
        }
        send(universe, s.sel.value(i, kNone), t != nullptr && t == selected ? 255 : 0);
        send(universe, s.mute.value(i, kNone), t != nullptr && t->isMute() ? 255 : 0);
        send(universe, s.solo.value(i, kNone), t != nullptr && t->isSolo() ? 255 : 0);
        send(universe, s.rec.value(i, kNone), t != nullptr && t->isArmed() ? 255 : 0);
    }
    transportLamps(universe, l, true);
}

/* The transport keys' lamps (his rule, 2026-12-11: "for any control that
   can be used the button must be lit, dim if possible"): lit dim while a
   press would act, bright while what it turns on is on, dark when a press
   would do nothing. A key that takes SHIFT where it is (REW / FF / CYCLE on
   a running Timeline in Operate, PLAY to start one) can be used: dim. Kept
   apart on purpose: the boards' one "is this key live?" check
   (feat/060-board-lamps) takes it over. */
bool BoardTransport::seekWouldAct(quint32 universe, bool forward) const
{
    if (mode(universe) != Timeline || !hasTimeline() || !m_timeline.position)
        return false;
    if (m_timeline.followsTimecode && m_timeline.followsTimecode())
        return false;       // never moved from a board (pressTransport())
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    const quint32 now = m_timeline.position();
    if (m_nudge.contains(universe))
        return (forward && m_timeline.seek) || (!forward && (now > 0 || playing));
    if (!m_timeline.jumpMarker)
        return false;
    if (!forward)
        return now > 0 || playing;      // to the marker before, or the start
    // To the next marker, or to the end of the show when there is none ahead.
    // A frame short of a marker is on it (ShowManager::jumpToMarker()'s slack).
    Show *show = m_timeline.show();
    for (const quint32 t : show->markers().keys())
        if (t > now + 100)
            return true;
    return show->totalDuration() > now + 100;
}

int BoardTransport::transportLamp(quint32 universe, const QString &key) const
{
    const SurfaceLayout l = layoutOf(universe);
    const quint32 ch = l.transportKey(key);
    if (ch == kNone)
        return -1;
    ControlMap *cm = m_doc->controlMap();
    const int ready = ControlMap::lampValue(ControlMap::LampStandby, cm == nullptr || cm->dimWhenReady());
    if (mode(universe) != Timeline)
    {
        /* Cues: the transport is the desk's (PLAY GO, REW Back, STOP) and a
           job's where a person gave one; a key that is neither does nothing
           here: dark (FF, NUDGE, SCRUB, CLICK, MARKER...). */
        if (key == QLatin1String("play") || key == QLatin1String("stop") || key == QLatin1String("rewind"))
            return -1;
        const bool desk = m_doc->deskRecord() != nullptr && m_doc->deskRecord()->isDeskControl(universe, ch);
        if (desk || (cm != nullptr && (!cm->bindingsOn(universe, ch).isEmpty() || cm->deskJobOn(universe, ch) != nullptr)))
            return -1;
        return 0;
    }
    if (!hasTimeline())
        return 0;
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    if (key == QLatin1String("play"))
    {
        // After an emergency stop PLAY is the desk's (owns()).
        if (m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped())
            return -1;
        return m_timeline.playPause ? (playing ? 255 : ready) : 0;
    }
    if (key == QLatin1String("rewind") || key == QLatin1String("ff"))
        return seekWouldAct(universe, key == QLatin1String("ff")) ? ready : 0;
    if (key == QLatin1String("record") || key == QLatin1String("marker"))
        return m_doc->mode() == Doc::Design && m_timeline.addMarker ? ready : 0;     // an edit: Design only
    if (key == QLatin1String("cycle"))
        return m_timeline.toggleCycle ? (timelineCycleOn() ? 255 : ready) : 0;
    if (key == QLatin1String("nudge"))
        return m_nudge.contains(universe) ? 255 : ready;
    if (key == QLatin1String("scrub"))
        return m_fineJog.contains(universe) ? 255 : ready;
    if (key == QLatin1String("click"))
        return m_click.contains(universe) ? -1 : ready;     // on: it flashes on the beat (refreshDisplay())
    return -1;
}

void BoardTransport::transportLamps(quint32 universe, const SurfaceLayout &l, bool force)
{
    for (const char *k : { "play", "rewind", "ff", "record", "marker", "cycle", "nudge", "scrub", "click" })
    {
        const quint32 ch = l.transportKey(QLatin1String(k));
        const int v = transportLamp(universe, QLatin1String(k));
        if (ch == kNone || v < 0)
            continue;
        if (force)
            m_sent.remove(keyOf(universe, ch));
        sendCached(universe, ch, uchar(v));
    }
}

void BoardTransport::jog(quint32 universe, const SurfaceLayout &l, int steps)
{
    if (!hasTimeline())
        return;
    // A show slaved to timecode is never moved from a board.
    if (m_timeline.followsTimecode && m_timeline.followsTimecode())
    {
        emit said(tr("%1: the Timeline follows timecode: it is not moved from here.").arg(l.shortName()));
        return;
    }
    /* Running in Operate: the playhead is not moved under the show by a
       brush of the wheel (as REW / FF take SHIFT there). In Design the jog
       moves a running Timeline's playhead and it plays on from there, as a
       DAW's does. */
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    if (playing && m_doc->mode() == Doc::Operate)
    {
        emit said(tr("%1: the Timeline is running: pause it (%2 + PLAY) to move it with the jog.")
                      .arg(l.shortName(), shiftFace(l)));
        return;
    }
    // The faster it turns the further a click goes (clicks closer than 30, 60, 120 ms: x8, x4, x2).
    const qint64 now = m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
    const qint64 gap = m_lastJog.contains(universe) ? now - m_lastJog.value(universe) : 1000;
    m_lastJog.insert(universe, now);
    const bool fine = m_fineJog.contains(universe);
    int speed = 1;
    if (!fine)
    {
        /* Clicks arriving together (under 4 ms apart) were held up behind
           the GUI, not turned that fast: they keep the speed the hand had,
           so a stall never sends the playhead away at x8. */
        speed = gap < 4 && m_jogSpeed.contains(universe) ? m_jogSpeed.value(universe)
                : gap < 30 ? 8 : gap < 60 ? 4 : gap < 120 ? 2 : 1;
        m_jogSpeed.insert(universe, speed);
    }
    const double stepMs = fine ? 1000.0 / 30.0 : 100.0;     // a frame, or a tenth of a second
    const qint64 delta = qint64(qRound(double(steps) * stepMs * speed));
    /* Playing, a seek restarts the show (ShowManager::boardSeek: stop, wait,
       start), so a spin's clicks are gathered and the show is moved once a
       window, never restarted on every click (the GUI and the video stalled,
       and the clicks queued behind them).

       Where it goes is the spin's own count, never the playhead read again
       mid-spin: just after a restart the screen can still show the old place
       (the restarted show's time arrives queued behind the stopped one's),
       and until the master timer's next tick the show is not running at all.
       The first click of a spin reads the playhead; each later one (within a
       second of the last) adds to where the spin has it, plus what has
       played since on the wall clock. However late the clicks arrive, the
       seek lands at their sum. */
    const qint64 wall = QDateTime::currentMSecsSinceEpoch();
    const bool inSpin = m_spinTo >= 0 && wall - m_spinLast >= 0 && wall - m_spinLast < 1000;
    if (playing || (inSpin && m_spinPlaying))
    {
        const qint64 at = inSpin && m_spinPlaying ? m_spinTo + (wall - m_spinWall)
                                                  : qint64(m_timeline.position());
        m_spinTo = qMax(qint64(0), at + delta);
        m_spinWall = wall;
        m_spinLast = wall;
        m_spinPlaying = true;
        m_jogPending.insert(universe);
        if (m_jogTimer == nullptr)
        {
            m_jogTimer = new QTimer(this);
            m_jogTimer->setSingleShot(true);
            connect(m_jogTimer, &QTimer::timeout, this, &BoardTransport::flushJog);
        }
        if (!m_jogTimer->isActive())
        {
            m_jogTimer->setInterval(m_jogWindowMs);
            m_jogTimer->start();
        }
        return;
    }
    // Stopped: moved at once (nothing restarts), and any spin is over.
    m_spinTo = -1;
    m_spinPlaying = false;
    m_jogSeekAt = 0;
    const qint64 at = qint64(m_timeline.position());
    const qint64 to = qMax(qint64(0), at + delta);
    if (to != at)
        m_timeline.seek(quint32(to));
    refreshDisplay(universe);
}

void BoardTransport::flushJog()
{
    const QSet<quint32> pending = m_jogPending;
    m_jogPending.clear();
    if (pending.isEmpty() || m_spinTo < 0 || !hasTimeline() || !m_timeline.seek || !m_timeline.position)
        return;
    // Since gathered: timecode took it, or it runs in Operate now: not moved.
    if (m_timeline.followsTimecode && m_timeline.followsTimecode())
        return;
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    if (playing && m_doc->mode() == Doc::Operate)
        return;
    const qint64 wall = QDateTime::currentMSecsSinceEpoch();
    /* The last seek restarted the show and it is not running again yet (the
       master timer's next tick, late under load): a seek now would only move
       the cursor and the show would start at the old place. Wait for it (a
       second at most), the clicks kept in the spin's count. */
    if (!playing && m_spinPlaying && m_jogSeekAt > 0 && wall - m_jogSeekAt >= 0 && wall - m_jogSeekAt < 1000)
    {
        m_jogPending.unite(pending);
        m_jogTimer->start(qMax(10, m_jogWindowMs / 3));
        return;
    }
    // Where the spin has it now (it played on while gathered); one Timeline, one seek.
    const qint64 to = m_spinTo + qMax(qint64(0), wall - m_spinWall);
    m_spinTo = to;
    m_spinWall = wall;
    if (to != qint64(m_timeline.position()))
    {
        m_timeline.seek(quint32(to));
        m_jogSeekAt = wall;
    }
    for (const quint32 u : pending)
        refreshDisplay(u);
}

void BoardTransport::sendCached(quint32 universe, quint32 channel, uchar value)
{
    if (channel == kNone)
        return;
    const quint64 k = keyOf(universe, channel);
    if (m_sent.value(k, -1) == int(value))
        return;
    m_sent.insert(k, int(value));
    send(universe, channel, value);
}

uchar BoardTransport::mcuSegment(QChar c, bool dot)
{
    // Mackie's seven-segment code: '@'-'_' are 0-31, ' '-'?' are 32-63; +64 lights the point.
    ushort u = c.toUpper().unicode();
    uchar code = 0x20;
    if (u >= 0x40 && u <= 0x5F)
        code = uchar(u - 0x40);
    else if (u >= 0x20 && u <= 0x3F)
        code = uchar(u);
    return uchar(code | (dot ? 0x40 : 0));
}

double BoardTransport::beatAt(Show *show, quint32 ms, int *beatsPerBar, double *beatMs)
{
    int bpb = 4;
    double bpm = 120.0;
    double beat = 0;
    const QList<ShowSongTempo> songs = show != nullptr ? show->songTempos() : QList<ShowSongTempo>();
    const ShowSongTempo *song = Show::songTempoAt(songs, ms);
    if (song != nullptr && song->bpm > 0)
    {
        beat = song->beatAt(ms);
        bpm = song->bpmAt(ms);
        if (song->beatsPerBar > 0)
            bpb = song->beatsPerBar;
        else if (show->beatsDivision() > 0)
            bpb = show->beatsDivision();
    }
    else
    {
        if (show != nullptr && show->timeDivisionBPM() > 0)
            bpm = show->timeDivisionBPM();
        if (show != nullptr && show->beatsDivision() > 0)
            bpb = show->beatsDivision();
        beat = double(ms) * bpm / 60000.0;
    }
    if (beatsPerBar != nullptr)
        *beatsPerBar = bpb;
    if (beatMs != nullptr)
        *beatMs = bpm > 0 ? 60000.0 / bpm : 0;
    return beat;
}

QString BoardTransport::timecodeText(Show *show, quint32 ms, bool beats)
{
    if (!beats)
    {
        const quint32 h = ms / 3600000, m = (ms / 60000) % 60, sec = (ms / 1000) % 60, f = (ms % 1000) * 30 / 1000;
        return QStringLiteral("%1%2%3%4").arg(h % 1000, 3, 10, QLatin1Char(' ')).arg(m, 2, 10, QLatin1Char('0'))
            .arg(sec, 2, 10, QLatin1Char('0')).arg(f, 3, 10, QLatin1Char(' '));
    }
    int bpb = 4;
    const double beat = beatAt(show, ms, &bpb, nullptr);
    if (beat < 0)
        return QStringLiteral("  -       ");
    const qint64 whole = qint64(std::floor(beat));
    const double frac = beat - double(whole);
    const qint64 bar = whole / bpb + 1;
    const int inBar = int(whole % bpb) + 1;
    const double sixteenths = frac * 4.0;
    const int six = int(std::floor(sixteenths)) + 1;
    const int ticks = qBound(0, int((sixteenths - std::floor(sixteenths)) * 240.0), 239);
    return QStringLiteral("%1%2%3%4").arg(bar % 1000, 3, 10, QLatin1Char(' ')).arg(inBar, 2, 10, QLatin1Char(' '))
        .arg(six, 2, 10, QLatin1Char(' ')).arg(ticks, 3, 10, QLatin1Char('0'));
}

bool BoardTransport::showsBeats(quint32 universe) const
{
    if (m_counter.contains(universe))
        return m_counter.value(universe) == 1;
    // The show's own: counts when it has a tempo (a song's, or a BPM time division), else the time.
    Show *show = hasTimeline() ? m_timeline.show() : nullptr;
    return show != nullptr && (show->timeDivisionType() != Show::Time || !show->songTempos().isEmpty());
}

void BoardTransport::refreshDisplay(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    if (!l.isValid() || !l.mcuTimecode())
        return;
    const bool timeline = mode(universe) == Timeline;
    // The assignment display: the mode in two letters.
    const QString two = timeline ? QStringLiteral("TL") : QStringLiteral("CU");
    sendCached(universe, 75, uchar(mcuSegment(two.at(0)) << 1));
    sendCached(universe, 74, uchar(mcuSegment(two.at(1)) << 1));
    const bool beats = timeline && showsBeats(universe);
    sendCached(universe, 241, timeline && !beats ? 255 : 0);     // SMPTE lamp (note 113)
    sendCached(universe, 242, beats ? 255 : 0);                  // BEATS lamp (note 114)
    QString text = QString(10, QLatin1Char(' '));
    double beat = 0;
    if (timeline && hasTimeline())
    {
        const quint32 ms = m_timeline.position ? m_timeline.position() : 0;
        text = timecodeText(m_timeline.show(), ms, beats);
        beat = beatAt(m_timeline.show(), ms);
    }
    // Ten digits, CC 73 the leftmost to CC 64 the rightmost; points after the 3rd, 5th and 7th.
    for (int i = 0; i < 10; ++i)
    {
        const bool dot = timeline && (i == 2 || i == 4 || i == 6);
        sendCached(universe, quint32(73 - i), uchar(mcuSegment(text.at(i), dot) << 1));
    }
    // CLICK: its lamp lit for the first quarter of each beat.
    if (timeline && m_click.contains(universe))
        sendCached(universe, l.transportKey(QStringLiteral("click")),
                   beat - std::floor(beat) < 0.25 ? 255 : 0);
    else
        m_sent.remove(keyOf(universe, l.transportKey(QStringLiteral("click"))));
}

void BoardTransport::updateDisplayTimer()
{
    bool want = false;
    for (auto it = m_mode.constBegin(); it != m_mode.constEnd() && !want; ++it)
        if (mode(it.key()) == Timeline)
        {
            const SurfaceLayout l = layoutOf(it.key());
            want = l.mcuTimecode() || m_click.contains(it.key());
        }
    if (want && m_displayTimer == nullptr)
    {
        m_displayTimer = new QTimer(this);
        m_displayTimer->setInterval(50);
        connect(m_displayTimer, &QTimer::timeout, this, &BoardTransport::displayTick);
    }
    if (m_displayTimer == nullptr)
        return;
    if (want && !m_displayTimer->isActive())
        m_displayTimer->start();
    else if (!want)
        m_displayTimer->stop();
}

void BoardTransport::displayTick()
{
    bool any = false;
    for (auto it = m_mode.constBegin(); it != m_mode.constEnd(); ++it)
        if (mode(it.key()) == Timeline)
        {
            refreshDisplay(it.key());
            // The playhead moved past a marker, or off the start: REW / FF follow.
            transportLamps(it.key(), layoutOf(it.key()), false);
            any = true;
        }
    if (!any)
        updateDisplayTimer();
}

/*****************************************************************************
 * The Mackie Control handshake (bench R1.10)
 *****************************************************************************/

/* A Mackie Control surface can ask its host to prove it is one ("host
   connection query": serial number and a four-byte challenge) and wait for
   the answer before it talks. A power-cycled X-Touch talks without it; one
   whose USB cable was pulled and put back stayed dark and silent on his
   bench. So a board in that protocol is asked whether it is there (device
   query) when it is patched and when it comes back, and a query is answered.
   The answer is the protocol's, as Logic documents it (and Ardour, among
   others, sends it). Every message both ways is in the Board Log. */
bool BoardTransport::speaksMackie(quint32 universe) const
{
    return isBoard(universe) && layoutOf(universe).mcuTimecode();
}

void BoardTransport::mcuSysEx(quint32 universe, const QByteArray &msg, const QString &why)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    OutputPatch *fb = iom != nullptr ? iom->feedbackPatch(universe) : nullptr;
    const bool can = fb != nullptr && fb->plugin() != nullptr && fb->output() != QLCIOPlugin::invalidLine();
    const bool ok = can && fb->plugin()->sendShowControl(fb->output(), msg, QString(), 0);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->logSysExOut(universe, msg, ok, can ? why : tr("%1 (no feedback line)").arg(why));
}

void BoardTransport::mcuHello(quint32 universe)
{
    if (!speaksMackie(universe))
        return;
    mcuSysEx(universe, QByteArray::fromHex("F000006614" "00" "F7"),
             tr("Mackie Control device query: is the board there?"));
}

QByteArray BoardTransport::mcuChallengeResponse(const QByteArray &challenge)
{
    if (challenge.size() < 4)
        return QByteArray();
    const int l0 = uchar(challenge.at(0)), l1 = uchar(challenge.at(1));
    const int l2 = uchar(challenge.at(2)), l3 = uchar(challenge.at(3));
    QByteArray r;
    r.append(char(0x7F & (l0 + (l1 ^ 0x0A) - l3)));
    r.append(char(0x7F & ((l3 < 31 ? (l2 >> l3) : 0) ^ (l0 + l3))));
    r.append(char(0x7F & ((l3 - (l2 << 2)) ^ (l0 | l1))));
    r.append(char(0x7F & (l1 - l2 + (0xF0 ^ (l3 << 4)))));
    return r;
}

void BoardTransport::handleSysEx(quint32 universe, const QByteArray &sysEx)
{
    if (!speaksMackie(universe))
        return;
    static const QByteArray kHead = QByteArray::fromHex("F000006614");
    if (!sysEx.startsWith(kHead) || sysEx.size() < kHead.size() + 1)
        return;
    const uchar what = uchar(sysEx.at(kHead.size()));
    if (what == 0x01 && sysEx.size() >= kHead.size() + 1 + 7 + 4)
    {
        // Host connection query: its serial number (7 bytes) and a challenge (4).
        const QByteArray serial = sysEx.mid(kHead.size() + 1, 7);
        const QByteArray challenge = sysEx.mid(kHead.size() + 8, 4);
        note(universe, tr("Mackie Control: the board asks the host to connect: answered"));
        mcuSysEx(universe, kHead + QByteArray(1, char(0x02)) + serial + mcuChallengeResponse(challenge) + QByteArray(1, char(0xF7)),
                 tr("Mackie Control host connection reply"));
    }
    else if (what == 0x03)
    {
        note(universe, tr("Mackie Control: the board confirmed the connection: its lights sent again"));
        resend(universe);
    }
    else if (what == 0x04)
        note(universe, tr("Mackie Control: the board refused the connection reply (connection error)"));
}

QByteArray BoardTransport::mcuStripText(const QStringList &names, int line)
{
    QByteArray m = QByteArray::fromHex(line == 1 ? "F0000066141238" : "F0000066141200");
    for (int i = 0; i < 8; ++i)
    {
        QByteArray cell = names.value(i).left(6).toLatin1();
        for (char &c : cell)
            if (uchar(c) < 0x20 || uchar(c) > 0x7E)
                c = '?';
        cell = cell.leftJustified(7, ' ');
        m.append(cell);
    }
    m.append(char(0xF7));
    return m;
}

void BoardTransport::stripNames(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    if (!l.strips().mcuDisplay)
        return;
    QStringList names;
    if (mode(universe) == Timeline)
    {
        for (int i = 0; i < l.strips().count(); ++i)
        {
            Track *t = trackOn(universe, i);
            names << (t != nullptr ? t->name() : QString());
        }
    }
    else
    {
        // Each strip's group master ("--": none); the strip being given one shows the pick.
        const QList<quint32> groups = groupIds();
        const int picking = assigningStrip(universe);
        for (int i = 0; i < l.strips().count(); ++i)
        {
            quint32 id = stripGroup(universe, i);
            if (i == picking)
            {
                const int at = m_assign.value(universe).second;
                id = at >= 0 && at < groups.size() ? groups.at(at) : FixtureGroup::invalidId();
            }
            const FixtureGroup *group = m_doc->fixtureGroup(id);
            names << (group != nullptr ? group->name() : QStringLiteral("--"));
        }
    }
    // The lower line: the mode on strip 1; "push" under a strip being given a group.
    QStringList lower;
    lower << (mode(universe) == Timeline ? tr("Timeln") : tr("Cues"));
    for (int i = 1; i < l.strips().count(); ++i)
        lower << QString();
    if (mode(universe) == Cues && assigningStrip(universe) >= 0)
        lower[assigningStrip(universe)] = tr("push");
    const QByteArray msg = mcuStripText(names) + mcuStripText(lower, 1);
    if (m_names.value(universe) == msg)
        return;     // the strip says it already
    m_names.insert(universe, msg);
    /* A board with no display attached ignores the message (a Mackie
       Control SysEx for a scribble strip it does not have). */
    InputOutputMap *iom = m_doc->inputOutputMap();
    OutputPatch *fb = iom != nullptr ? iom->feedbackPatch(universe) : nullptr;
    if (fb == nullptr || fb->plugin() == nullptr || fb->output() == QLCIOPlugin::invalidLine())
        return;
    const QByteArray top = mcuStripText(names);
    const bool ok = fb->plugin()->sendShowControl(fb->output(), top, QString(), 0);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->logSysExOut(universe, top, ok, tr("scribble strip: %1").arg(names.join(QStringLiteral(" | "))));
    const QByteArray bottom = mcuStripText(lower, 1);
    const bool ok2 = fb->plugin()->sendShowControl(fb->output(), bottom, QString(), 0);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->logSysExOut(universe, bottom, ok2, tr("scribble strip, lower line: %1")
                                                              .arg(lower.join(QStringLiteral(" | "))));
}
