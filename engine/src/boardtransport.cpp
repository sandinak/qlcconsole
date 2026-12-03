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
#include <tuple>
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
        connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 u) { m_shift.remove(u); });
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 u) { m_shift.remove(u); });
        // A board patched, or its profile changed: back to Cues, its strips lit.
        connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 u) {
            m_mode.remove(u);
            m_modeShow.remove(u);
            m_trackOffset.remove(u);
            m_shift.remove(u);
            m_names.remove(u);
            for (const quint64 k : m_touched.values())
                if (quint32(k >> 32) == u)
                    m_touched.remove(k);
            for (const quint64 k : m_sent.keys())
                if (quint32(k >> 32) == u)
                    m_sent.remove(k);
            if (isBoard(u))
                refresh(u);
        });
    }
    // Entering Operate: no modifier counts as held (a lost release must not arm it).
    connect(m_doc, &Doc::modeChanged, this, [this]() { m_shift.clear(); });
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
    for (quint32 u : were)
        emit modeChanged(u);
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
    if (mode(universe) == Timeline)
        return m_trackOffset.value(universe, 0);
    // Cues: the bank the board's paging left (saved with the show), never past the last group.
    ControlMap *cm = m_doc->controlMap();
    const int bank = cm != nullptr ? cm->boardBank(universe) : 0;
    return qBound(0, bank, qMax(0, int(groupIds().size()) - 1));
}

QString BoardTransport::modeText(quint32 universe) const
{
    if (!isBoard(universe))
        return QString();
    const int n = qMax(1, layoutOf(universe).strips().count());
    const int first = bankOffset(universe) + 1;
    return tr("%1 · %2-%3").arg(mode(universe) == Timeline ? tr("Timeline") : tr("Cues")).arg(first).arg(first + n - 1);
}

QString BoardTransport::chipText(quint32 universe) const
{
    const QString mode = modeText(universe);
    return mode.isEmpty() ? QString() : tr("%1: %2").arg(layoutOf(universe).shortName(), mode);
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
        const int i = int(s.sel.indexOf(channel));
        if (i < 0)
            return QString();
        const QList<quint32> groups = groupIds();
        const FixtureGroup *g = offset + i < groups.size() ? m_doc->fixtureGroup(groups.at(offset + i)) : nullptr;
        if (g == nullptr)
            return say(tr("Sel"), tr("Select (no group)"));
        return say(tr("Select"), tr("Select %1").arg(g->name()));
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
    if (is("record"))
        return say(tr("+ Mark"), tr("Marker here"));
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
    if (s.sel.contains(channel))
        return true;
    if (mode(universe) != Timeline)
        return false;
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
    for (const char *k : { "rewind", "ff", "record", "cycle", "jog" })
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
    note(universe, to == Timeline ? tr("Mode: Timeline (the transport and the strips play the Timeline)")
                                    : tr("Mode: Cues (the transport is GO / Back, the strips the groups)"));
    emit modeChanged(universe);
    if (to == Timeline)
        watchTracks();
    else if (ControlMap *cm = m_doc->controlMap())
        cm->resendFeedback();       // the desk's and the show's lights and motors are theirs again
    refresh(universe);
    return true;
}

bool BoardTransport::page(quint32 universe, int delta)
{
    if (!isBoard(universe))
        return false;
    const SurfaceLayout l = layoutOf(universe);
    const int n = qMax(1, l.strips().count());
    const bool timeline = mode(universe) == Timeline;
    int count = 0;
    if (timeline)
        count = hasTimeline() ? int(m_timeline.show()->tracks().size()) : 0;
    else
        count = int(groupIds().size());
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
    if (timeline)
        m_trackOffset.insert(universe, next);
    else
        pageGroups(universe, next);
    note(universe, tr("Bank: %1 %2-%3").arg(timeline ? tr("tracks") : tr("groups")).arg(next + 1)
                       .arg(qMin(count, next + n)));
    emit pageChanged(universe);
    emit said(chipText(universe));
    refresh(universe);
    return true;
}

void BoardTransport::pageGroups(quint32 universe, int first)
{
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr)
        return;
    cm->setBoardBank(universe, first);
    const SurfaceLayout l = layoutOf(universe);
    const QList<quint32> groups = groupIds();
    /* Only what the board placed (its set-up or its paging) moves: a strip a
       person gave a job of their own keeps it, and the Board Log says so. */
    QList<QPair<quint32, ControlMap::TargetType>> keys;
    for (int i = 0; i < l.strips().count(); ++i)
    {
        keys << qMakePair(l.strips().faders.value(i, kNone), ControlMap::GroupLevelTarget);
        keys << qMakePair(l.strips().mute.value(i, kNone), ControlMap::FlashGroupTarget);
    }
    QList<bool> ours;
    QStringList kept;
    // First every old one off (paging by one moves a group to the next strip)...
    for (const auto &key : keys)
    {
        const bool placed = key.first != kNone && cm->isPlaced(universe, key.first);
        const bool mine = placed && cm->stillPlaced(universe, key.first);
        if (placed && !mine)
        {
            cm->forgetPlaced(universe, key.first);      // someone's own job now
            const int i = l.indexOf(key.first);
            kept << (i >= 0 ? l.controls().at(i).face : QString::number(key.first));
        }
        ours << mine;
        if (mine && cm->placedOn(universe, key.first).isValid())
            cm->removeBinding(cm->placedOn(universe, key.first));
    }
    // ... then the new page's on.
    for (int k = 0; k < keys.size(); ++k)
    {
        if (!ours.at(k))
            continue;
        const int g = first + k / 2;
        const ControlMap::Target t = g < groups.size() ? ControlMap::job(keys.at(k).second, groups.at(g))
                                                       : ControlMap::Target();
        if (t.isValid() && cm->binding(t) == nullptr)      // never taken from another control
        {
            cm->setBinding(ControlMap::Binding(universe, keys.at(k).first, t));
            cm->notePlaced(universe, keys.at(k).first, t);
        }
        else
            cm->notePlaced(universe, keys.at(k).first, ControlMap::Target());   // held empty
    }
    if (!kept.isEmpty())
        note(universe, tr("Bank: kept their own jobs, not paged: %1").arg(kept.join(QStringLiteral(", "))));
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
            else if (m_timeline.scrub)
                m_timeline.scrub(steps);
            return;
        }
    }
    if (value == 0)
        return;     // the keys act on their press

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

void BoardTransport::pressStrip(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const SurfaceLayout::Strips &s = l.strips();
    if (mode(universe) == Cues)
    {
        const int i = int(s.sel.indexOf(channel));
        const QList<quint32> groups = groupIds();
        const int g = bankOffset(universe) + i;
        FixtureGroup *group = g >= 0 && g < groups.size() ? m_doc->fixtureGroup(groups.at(g)) : nullptr;
        ProgrammerController *pc = m_doc->programmer();
        if (group == nullptr || pc == nullptr)
        {
            emit said(tr("%1: SEL %2 has no group (the show has %3).").arg(l.shortName()).arg(i + 1).arg(groups.size()));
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
    /* Operate, the Timeline running: what would stop, pause or move it takes
       two controls. STOP alone is never the Timeline's then (Shift+STOP is the
       emergency stop): it is stopped on the screen. */
    if (is("stop") && m_doc->mode() == Doc::Operate && playing)
    {
        // Held for a second, as a Blackout key: a tap stops nothing.
        armStop(universe, l);
        return false;
    }
    if (is("play") && guardedInOperate(universe, l, tr("PLAY to pause it")))
        return false;
    if ((is("rewind") || is("ff")) && guardedInOperate(universe, l, is("ff") ? tr("FF") : tr("REW")))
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
    else if (is("rewind") && m_timeline.jumpMarker)
        m_timeline.jumpMarker(-1);
    else if (is("ff") && m_timeline.jumpMarker)
        m_timeline.jumpMarker(1);
    else if (is("record"))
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
}

void BoardTransport::stripLights(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    const bool timeline = mode(universe) == Timeline;
    send(universe, l.transportKey(QStringLiteral("mode")), timeline ? 255 : 0);
    if (!timeline)
    {
        // SEL lit while its group is what Build has selected.
        const QList<quint32> groups = groupIds();
        ProgrammerController *pc = m_doc->programmer();
        for (int i = 0; i < s.sel.size(); ++i)
        {
            const int g = bankOffset(universe) + i;
            const FixtureGroup *group = g < groups.size() ? m_doc->fixtureGroup(groups.at(g)) : nullptr;
            const bool lit = group != nullptr && pc != nullptr && !group->fixtureList().isEmpty()
                             && pc->allInProgrammerSelection(group->fixtureList());
            send(universe, s.sel.at(i), lit ? 255 : 0);
        }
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
    const bool playing = m_timeline.isPlaying && m_timeline.isPlaying();
    send(universe, l.transportKey(QStringLiteral("play")), playing ? 255 : 0);
    send(universe, l.transportKey(QStringLiteral("cycle")), timelineCycleOn() ? 255 : 0);
}

QByteArray BoardTransport::mcuStripText(const QStringList &names)
{
    QByteArray m = QByteArray::fromHex("F0000066141200");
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
        const QList<quint32> groups = groupIds();
        for (int i = 0; i < l.strips().count(); ++i)
        {
            const int g = bankOffset(universe) + i;
            const FixtureGroup *group = g < groups.size() ? m_doc->fixtureGroup(groups.at(g)) : nullptr;
            names << (group != nullptr ? group->name() : QString());
        }
    }
    const QByteArray msg = mcuStripText(names);
    if (m_names.value(universe) == msg)
        return;     // the strip says it already
    m_names.insert(universe, msg);
    /* A board with no display attached ignores the message (a Mackie
       Control SysEx for a scribble strip it does not have). */
    InputOutputMap *iom = m_doc->inputOutputMap();
    OutputPatch *fb = iom != nullptr ? iom->feedbackPatch(universe) : nullptr;
    if (fb == nullptr || fb->plugin() == nullptr || fb->output() == QLCIOPlugin::invalidLine())
        return;
    const bool ok = fb->plugin()->sendShowControl(fb->output(), msg, QString(), 0);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->logSysExOut(universe, msg, ok, tr("scribble strip: %1").arg(names.join(QStringLiteral(" | "))));
}
