/*
  Q Light Controller Plus - qlcconsole
  boardtransportspeed.cpp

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

/* Speed mode (the X-Touch's USER key; the spare-keys plan, owner OK
   2026-12-18): the strips are the show's speed masters, the last strip the
   main beat clock. A fader sets a master's rate (the middle is as set),
   SEL taps it, its V-Pot nudges its tempo a beat a minute, MUTE pauses it.
   A master that follows the Timeline (or the main clock) shows what it
   follows; a tap takes it on its own tempo until its V-Pot is pushed, which
   puts it back. On the main clock's strip SEL taps the beat and REC turns
   Listen on and off: the beat heard on the audio input drives the clock.
   A run control: it works in Design and Operate alike and saves nothing,
   and its key again goes back to the mode the board came from. */

#include <QtMath>
#include <cmath>

#include "boardtransport.h"
#include "inputoutputmap.h"
#include "surfacelayout.h"
#include "speedmasters.h"
#include "encoderbank.h"
#include "mastertimer.h"
#include "doc.h"

namespace
{
quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}

/* A rate (0..2, 1 = as set) on a fader (0..255, the middle is 1). */
uchar rateToFader(double rate)
{
    return uchar(qBound(0, qRound(rate / 2.0 * 255.0), 255));
}

double faderToRate(uchar value)
{
    // A little dead band in the middle: "as set" is easy to find by hand.
    if (value >= 124 && value <= 131)
        return 1.0;
    return qBound(0.0, double(value) / 255.0 * 2.0, 2.0);
}

QString bpmText(double bpm)
{
    return bpm <= 0.0 ? QStringLiteral("--") : QString::number(qRound(bpm));
}

/* What a Follow master follows, as a line says it: follows() is MainClock,
   ShowTimeline or another master's index (not an assignment: walk 12-20
   read "follow Inherit again" for the timeline). */
QString followName(const SpeedMasters *sm, int follows)
{
    if (follows == SpeedMasters::ShowTimeline)
        return BoardTransport::tr("the show timeline");
    if (follows == SpeedMasters::MainClock)
        return BoardTransport::tr("the main clock");
    return sm->name(follows);
}

/* A name in the six characters a scribble strip shows (walk 12-20: every
   "Speed 1".."Speed 4" read "Speed"): spaces go first, then the middle,
   keeping a trailing number ("Speed1", "Chas 2" -> "Chas2"). */
QString stripFit(const QString &text)
{
    const int width = 6;
    if (text.size() <= width)
        return text;
    QString t = text;
    t.remove(QLatin1Char(' '));
    if (t.size() <= width)
        return t;
    int digits = 0;
    while (digits < t.size() - 1 && t.at(t.size() - 1 - digits).isDigit())
        ++digits;
    digits = qMin(digits, width - 1);
    return t.left(width - digits) + t.right(digits);
}
}

int BoardTransport::speedMasterOn(quint32 universe, int strip) const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    const int n = layoutOf(universe).strips().count();
    if (sm == nullptr || strip < 0 || strip >= n - 1)
        return -1;
    return strip < sm->count() ? strip : -1;
}

bool BoardTransport::isSpeedClockStrip(quint32 universe, int strip) const
{
    const int n = layoutOf(universe).strips().count();
    return n > 0 && strip == n - 1;
}

bool BoardTransport::isListening() const
{
    if (m_listenIsOn)
        return m_listenIsOn();
    const InputOutputMap *iom = m_doc->inputOutputMap();
    return iom != nullptr && iom->beatGeneratorType() == InputOutputMap::Audio;
}

bool BoardTransport::ownsInSpeed(const SurfaceLayout &l, quint32 channel) const
{
    const SurfaceLayout::Strips &s = l.strips();
    for (const QList<quint32> *keys : { &s.faders, &s.sel, &s.mute, &s.solo, &s.rec, &s.vpots, &s.vpush })
        if (keys->contains(channel))
            return true;
    for (quint32 f : s.faders)
        if (l.touchOf(f) == channel)
            return true;
    return false;
}

bool BoardTransport::speedInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value)
{
    const SurfaceLayout::Strips &s = l.strips();
    SpeedMasters *sm = m_doc->speedMasters();
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (sm == nullptr || !ownsInSpeed(l, channel))
        return false;
    // A hand on a fader: its motor is left alone; let go, it is sent the rate again.
    const quint32 touched = l.faderOfTouch(channel);
    if (s.faders.contains(touched))
    {
        if (value > 0)
            m_touched.insert(keyOf(universe, touched));
        else if (m_touched.remove(keyOf(universe, touched)))
        {
            m_sent.remove(keyOf(universe, touched));
            refresh(universe);
        }
        return true;
    }
    const QString board = l.shortName();
    const int f = int(s.faders.indexOf(channel));
    if (f >= 0)
    {
        const int index = speedMasterOn(universe, f);
        if (index < 0)
            return true;        // the clock's and a spare strip's fader: nothing (parked at 0)
        m_sent.insert(keyOf(universe, channel), int(value));     // the hand's move: never sent back
        if (sm->mode(index) != SpeedMasters::Own)
            return true;        // a following master has no rate of its own (its strip says what it follows)
        const double rate = faderToRate(value);
        if (!qFuzzyCompare(rate + 1.0, sm->rate(index) + 1.0))
        {
            sm->setRate(index, rate);
            note(universe, tr("Speed %1: rate %2% (%3 BPM)").arg(index + 1).arg(qRound(rate * 100))
                               .arg(bpmText(sm->bpm(index))));
        }
        return true;
    }
    const int v = int(s.vpots.indexOf(channel));
    if (v >= 0)
    {
        const int steps = -EncoderBank::decode(EncoderBank::SignedBit, value);
        if (steps == 0)
            return true;
        if (isSpeedClockStrip(universe, v))
        {
            if (isListening())
            {
                emit said(tr("%1: the main clock follows the beat it hears (REC %2 stops listening).")
                              .arg(board).arg(v + 1));
                return true;
            }
            MasterTimer *mt = m_doc->masterTimer();
            mt->setBpm(qBound(20.0, std::round(mt->bpm()) + steps, 300.0));
            emit said(tr("%1: main clock %2 BPM.").arg(board, bpmText(mt->bpm())));
            refresh(universe);
            return true;
        }
        const int index = speedMasterOn(universe, v);
        if (index < 0)
            return true;
        if (sm->mode(index) != SpeedMasters::Own)
        {
            emit said(tr("%1: %2 follows %3: tap SEL %4 to set its own tempo.")
                          .arg(board, sm->name(index), followName(sm, sm->follows(index))).arg(v + 1));
            return true;
        }
        sm->setBpm(index, qBound(20.0, std::round(sm->setBpm(index)) + steps, 300.0));
        emit said(tr("%1: %2 %3 BPM.").arg(board, sm->name(index), bpmText(sm->bpm(index))));
        return true;
    }
    if (value == 0)
        return true;        // the keys act on their press
    const int push = int(s.vpush.indexOf(channel));
    if (push >= 0)
    {
        const int index = speedMasterOn(universe, push);
        if (index < 0 || !m_speedWasFollowing.contains(index))
        {
            if (index >= 0)
                emit said(tr("%1: %2 is on its own tempo (SEL taps it, the V-Pot nudges it).")
                              .arg(board, sm->name(index)));
            return true;
        }
        const QPair<int, double> was = m_speedWasFollowing.take(index);
        sm->setFollow(index, was.first, was.second);
        note(universe, tr("Speed %1: follows %2 again").arg(index + 1).arg(followName(sm, was.first)));
        emit said(tr("%1: %2 follows %3 again.").arg(board, sm->name(index), followName(sm, was.first)));
        refresh(universe);
        return true;
    }
    const int sel = int(s.sel.indexOf(channel));
    if (sel >= 0)
    {
        if (isSpeedClockStrip(universe, sel))
        {
            if (iom == nullptr || iom->beatGeneratorType() == InputOutputMap::Disabled)
            {
                emit said(tr("%1: the beat clock is off (Beat On, on the Show Tree's programmer strip): nothing to tap.").arg(board));
                return true;
            }
            if (isListening())
            {
                emit said(tr("%1: the main clock follows the beat it hears; REC %2 stops listening, then tap.")
                              .arg(board).arg(sel + 1));
                return true;
            }
            const double bpm = iom->tapBeat();
            note(universe, tr("Main clock tapped: %1 BPM").arg(bpmText(bpm)));
            emit said(tr("%1: main clock tapped (%2 BPM).").arg(board, bpmText(bpm)));
            refresh(universe);
            return true;
        }
        const int index = speedMasterOn(universe, sel);
        if (index < 0)
        {
            emit said(tr("%1: strip %2 has no speed master (the show uses %3).").arg(board).arg(sel + 1)
                          .arg(sm->count()));
            return true;
        }
        if (sm->mode(index) == SpeedMasters::Follow)
        {
            // A tap takes it off what it follows; its V-Pot's push puts it back.
            m_speedWasFollowing.insert(index, qMakePair(sm->follows(index), sm->ratio(index)));
            sm->setOwn(index);
        }
        sm->tap(index);
        note(universe, tr("Speed %1 tapped: %2 BPM").arg(index + 1).arg(bpmText(sm->bpm(index))));
        emit said(m_speedWasFollowing.contains(index)
                      ? tr("%1: %2 tapped (%3 BPM); push V-Pot %4 to follow %5 again.")
                            .arg(board, sm->name(index), bpmText(sm->bpm(index))).arg(sel + 1)
                            .arg(followName(sm, m_speedWasFollowing.value(index).first))
                      : tr("%1: %2 tapped (%3 BPM).").arg(board, sm->name(index), bpmText(sm->bpm(index))));
        refresh(universe);
        return true;
    }
    const int mute = int(s.mute.indexOf(channel));
    if (mute >= 0)
    {
        const int index = speedMasterOn(universe, mute);
        if (index < 0)
            return true;
        const bool paused = !sm->isPaused(index);
        sm->setPaused(index, paused);
        note(universe, tr("Speed %1 %2").arg(index + 1).arg(paused ? tr("paused") : tr("running")));
        emit said(paused ? tr("%1: %2 paused: everything on it holds still (MUTE again runs it).")
                               .arg(board, sm->name(index))
                         : tr("%1: %2 runs again.").arg(board, sm->name(index)));
        lampKeys(universe);
        refresh(universe);
        return true;
    }
    const int rec = int(s.rec.indexOf(channel));
    if (rec >= 0 && isSpeedClockStrip(universe, rec) && (iom != nullptr || m_listenSet))
    {
        const bool listen = !isListening();
        if (m_listenSet)
            m_listenSet(listen);
        else
            iom->setBeatGeneratorType(listen ? InputOutputMap::Audio : InputOutputMap::Internal);
        note(universe, listen ? tr("Listen on: the main clock follows the audio input's beat")
                              : tr("Listen off: the main clock keeps its own beat"));
        emit said(listen ? tr("%1: listening: the main clock follows the beat on the audio input "
                              "(Connections picks it, under Audio). REC %2 again stops.").arg(board).arg(rec + 1)
                         : tr("%1: not listening: the main clock keeps its own beat (SEL %2 taps it).")
                               .arg(board).arg(rec + 1));
        lampKeys(universe);
        refresh(universe);
        return true;
    }
    return true;        // the rest of a strip has no job here
}

SurfaceLamps::State BoardTransport::speedLamp(quint32 universe, quint32 channel) const
{
    using L = SurfaceLamps;
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    const SpeedMasters *sm = m_doc->speedMasters();
    if (sm == nullptr)
        return L::Dark;
    const int sel = int(s.sel.indexOf(channel));
    if (sel >= 0)
    {
        if (isSpeedClockStrip(universe, sel))
        {
            const InputOutputMap *iom = m_doc->inputOutputMap();
            return iom != nullptr && iom->beatGeneratorType() != InputOutputMap::Disabled && !isListening()
                       ? L::Live : L::Dark;
        }
        return speedMasterOn(universe, sel) >= 0 ? L::Live : L::Dark;
    }
    const int mute = int(s.mute.indexOf(channel));
    if (mute >= 0)
    {
        const int index = speedMasterOn(universe, mute);
        if (index < 0)
            return L::Dark;
        return sm->isPaused(index) ? L::Engaged : L::Live;
    }
    const int rec = int(s.rec.indexOf(channel));
    if (rec >= 0)
        return isSpeedClockStrip(universe, rec) ? (isListening() ? L::Engaged : L::Live) : L::Dark;
    return L::Dark;
}

BoardTransport::StripState BoardTransport::speedState(quint32 universe, int strip) const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    if (sm == nullptr)
        return StripState::Spare;
    if (isSpeedClockStrip(universe, strip))
        return isListening() ? StripState::Changed : StripState::Own;
    const int index = speedMasterOn(universe, strip);
    if (index < 0)
        return StripState::Spare;
    if (sm->isPaused(index))
        return StripState::Muted;
    return sm->mode(index) == SpeedMasters::Follow ? StripState::Tracked : StripState::Own;
}

QStringList BoardTransport::speedNames(quint32 universe, QStringList *lower) const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    const int n = layoutOf(universe).strips().count();
    QStringList names;
    for (int i = 0; i < n; ++i)
    {
        QString name, below;
        if (isSpeedClockStrip(universe, i))
        {
            name = tr("Main");
            const double bpm = m_doc->masterTimer()->bpm();
            below = isListening() ? tr("MIC%1").arg(bpmText(bpm)) : bpmText(bpm);
        }
        else if (const int index = speedMasterOn(universe, i); index >= 0 && sm != nullptr)
        {
            name = stripFit(sm->name(index).isEmpty() ? tr("Speed %1").arg(index + 1) : sm->name(index));
            const QString bpm = bpmText(sm->bpm(index));
            if (sm->isPaused(index))
                below = tr("PAUSE");
            else if (sm->mode(index) == SpeedMasters::Follow)
                below = (sm->follows(index) == SpeedMasters::ShowTimeline ? tr("TL ")
                         : sm->follows(index) == SpeedMasters::MainClock ? tr("MC ") : tr("S%1 ").arg(sm->follows(index) + 1))
                        + bpm;
            else
                below = bpm;
        }
        names << name;
        if (lower != nullptr)
            *lower << below;
    }
    return names;
}

void BoardTransport::speedMotors(quint32 universe)
{
    const SurfaceLayout layout = layoutOf(universe);
    const SurfaceLayout::Strips &s = layout.strips();
    const SpeedMasters *sm = m_doc->speedMasters();
    for (int i = 0; i < s.count(); ++i)
    {
        const quint32 fader = s.faders.at(i);
        if (m_touched.contains(keyOf(universe, fader)))
            continue;       // a hand on it
        const int index = speedMasterOn(universe, i);
        sendCached(universe, fader, index >= 0 && sm != nullptr && sm->mode(index) == SpeedMasters::Own
                                        ? rateToFader(sm->rate(index)) : 0);
    }
}

QString BoardTransport::speedModeText(quint32 universe) const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    const int n = layoutOf(universe).strips().count();
    const int shown = sm == nullptr ? 0 : qMin(sm->count(), qMax(0, n - 1));
    return isListening() ? tr("Speed · %1 masters · main clock listening").arg(shown)
                         : tr("Speed · %1 masters · main clock").arg(shown);
}

QString BoardTransport::speedJobWords(quint32 universe, const SurfaceLayout &l, quint32 channel, bool brief) const
{
    const SurfaceLayout::Strips &s = l.strips();
    auto say = [brief](const QString &shortWords, const QString &longWords) { return brief ? shortWords : longWords; };
    for (const QList<quint32> *keys : { &s.faders, &s.sel, &s.mute, &s.rec, &s.vpots, &s.vpush })
    {
        const int strip = int(keys->indexOf(channel));
        if (strip < 0)
            continue;
        if (isSpeedClockStrip(universe, strip))
        {
            if (keys == &s.sel)
                return say(tr("Tap"), tr("Tap the main clock"));
            if (keys == &s.rec)
                return say(tr("Listen"), tr("Listen: the main clock follows the beat on the audio input"));
            if (keys == &s.vpots)
                return say(tr("BPM"), tr("Main clock tempo, a beat a minute a click"));
            return QString();
        }
        if (speedMasterOn(universe, strip) < 0)
            return QString();
        if (keys == &s.faders)
            return say(tr("Rate"), tr("Speed master %1's rate (the middle is as set)").arg(strip + 1));
        if (keys == &s.sel)
            return say(tr("Tap"), tr("Tap speed master %1").arg(strip + 1));
        if (keys == &s.mute)
            return say(tr("Pause"), tr("Pause speed master %1").arg(strip + 1));
        if (keys == &s.vpots)
            return say(tr("BPM"), tr("Speed master %1's tempo, a beat a minute a click").arg(strip + 1));
        if (keys == &s.vpush)
            return say(tr("Follow"), tr("Speed master %1 follows again what it followed before a tap").arg(strip + 1));
        return QString();
    }
    return QString();
}
