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
#include <QTimer>

#include "boardtransport.h"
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
        // A board patched, or its profile changed: back to Cues, its strips lit.
        connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 u) {
            m_mode.remove(u);
            m_trackOffset.remove(u);
            m_shift.remove(u);
            m_names.remove(u);
            if (isBoard(u))
                refresh(u);
        });
    }
    // SEL's lights follow the Build selection.
    if (ProgrammerController *pc = m_doc->programmer())
        connect(pc, &ProgrammerController::programmerSelectionChanged, this, &BoardTransport::refreshAll);
}

/*****************************************************************************
 * The Timeline
 *****************************************************************************/

void BoardTransport::setTimeline(const TimelineHandler &handler)
{
    m_timeline = handler;
    watchTracks();
    refreshAll();
}

void BoardTransport::clearTimeline()
{
    m_timeline = TimelineHandler();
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
        return;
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
        connect(t, &Track::muteChanged, this, queue);
        connect(t, &Track::soloChanged, this, queue);
        connect(t, &Track::changed, this, queue);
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
    /* Cues: where fader 1's group is (a saved show reopens on the page it
       was left on), else the page this session moved to. */
    const SurfaceLayout l = layoutOf(universe);
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr && l.strips().count() > 0)
        for (const ControlMap::Binding &b : cm->bindingsOn(universe, l.strips().faders.first()))
            if (b.target.type == ControlMap::GroupLevelTarget)
            {
                const int i = int(groupIds().indexOf(b.target.id));
                if (i >= 0)
                    return i;
            }
    return m_groupOffset.value(universe, 0);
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

QString BoardTransport::jobWords(quint32 universe, quint32 channel, Mode in) const
{
    if (!isBoard(universe))
        return QString();
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    if (is("mode"))
        return in == Timeline ? tr("Back to Cues") : tr("To the Timeline");
    if (is("bankLeft"))
        return tr("Bank ◀");
    if (is("bankRight"))
        return tr("Bank ▶");
    if (is("channelLeft"))
        return tr("Strips ◀ 1");
    if (is("channelRight"))
        return tr("Strips ▶ 1");
    const int offset = in == Timeline ? m_trackOffset.value(universe, 0) : bankOffset(universe);
    if (in == Cues)
    {
        const int i = int(s.sel.indexOf(channel));
        if (i < 0)
            return QString();
        const QList<quint32> groups = groupIds();
        const FixtureGroup *g = offset + i < groups.size() ? m_doc->fixtureGroup(groups.at(offset + i)) : nullptr;
        return g != nullptr ? tr("Select %1").arg(g->name()) : tr("Select (no group)");
    }
    // The Timeline: each strip is a track, by its place on the faders.
    const QList<QPair<const QList<quint32> *, QString>> keys = {
        { &s.faders, tr("Track %1 level") }, { &s.sel, tr("Select track %1") }, { &s.mute, tr("Mute track %1") },
        { &s.solo, tr("Solo track %1") }, { &s.rec, tr("Arm track %1") } };
    for (const auto &k : keys)
    {
        const int i = int(k.first->indexOf(channel));
        if (i >= 0)
            return k.second.arg(offset + i + 1);
    }
    for (int i = 0; i < s.faders.size(); ++i)
        if (l.touchOf(s.faders.at(i)) == channel)
            return tr("Touch: track %1").arg(offset + i + 1);
    if (is("play"))
        return tr("Play the Timeline");
    if (is("stop"))
        return tr("Stop the Timeline");
    if (is("rewind"))
        return tr("Previous marker");
    if (is("ff"))
        return tr("Next marker");
    if (is("record"))
        return tr("Marker here");
    if (is("jog"))
        return tr("Scrub (Shift: zoom)");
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
    // The emergency stop and its release stay the desk's: Shift+STOP, and Shift+PLAY after a stop.
    if (channel == l.transportKey(QStringLiteral("stop")))
        return !shift;
    if (channel == l.transportKey(QStringLiteral("play")))
    {
        const bool stopped = m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped();
        return !(shift && stopped);
    }
    for (const char *k : { "rewind", "ff", "record", "jog" })
        if (l.transportKey(QLatin1String(k)) == channel)
            return true;
    return false;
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
    m_groupOffset.insert(universe, first);
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr)
        return;
    const SurfaceLayout l = layoutOf(universe);
    const QList<quint32> groups = groupIds();
    // Each strip's fader (its group's level) and MUTE (its Flash), when the job there is one of those.
    QList<QPair<quint32, ControlMap::TargetType>> keys;
    for (int i = 0; i < l.strips().count(); ++i)
    {
        keys << qMakePair(l.strips().faders.value(i, kNone), ControlMap::GroupLevelTarget);
        keys << qMakePair(l.strips().mute.value(i, kNone), ControlMap::FlashGroupTarget);
    }
    QList<bool> ours;
    // First every old one off (paging by one moves a group to the next strip)...
    for (const auto &key : keys)
    {
        bool mine = key.first != kNone;
        const QList<ControlMap::Binding> on = mine ? cm->bindingsOn(universe, key.first) : QList<ControlMap::Binding>();
        for (const ControlMap::Binding &b : on)
            mine = mine && b.target.type == key.second;
        ours << mine;           // a job someone gave it: left
        if (mine)
            for (const ControlMap::Binding &b : on)
                cm->removeBinding(b.target);
    }
    // ... then the new page's on.
    for (int k = 0; k < keys.size(); ++k)
    {
        const int g = first + k / 2;
        if (!ours.at(k) || g >= groups.size())
            continue;
        const ControlMap::Target t = ControlMap::job(keys.at(k).second, groups.at(g));
        if (cm->binding(t) == nullptr)      // never taken from another control
            cm->setBinding(ControlMap::Binding(universe, keys.at(k).first, t));
    }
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
            m_shift.insert(universe);
        else
            m_shift.remove(universe);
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
            emit said(tr("%1: hold SHIFT and press %2 to switch to %3.")
                          .arg(l.shortName(), key, want == Timeline ? tr("the Timeline") : tr("Cues")));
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

bool BoardTransport::pressTransport(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    if (is("play") && m_timeline.playPause)
    {
        m_timeline.playPause();
        note(universe, tr("PLAY: the Timeline"));
    }
    else if (is("stop") && m_timeline.stop)
    {
        m_timeline.stop();
        note(universe, tr("STOP: the Timeline (Shift+STOP is the emergency stop)"));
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
