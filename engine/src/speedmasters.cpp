/*
  Q Light Controller Plus
  speedmasters.cpp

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
#include <QMutexLocker>
#include <QDebug>

#include <cmath>

#include "speedmasters.h"
#include "mastertimer.h"
#include "qlcfile.h"
#include "show.h"
#include "chaser.h"
#include "scene.h"
#include "qlcpalette.h"
#include "doc.h"
#include "inputoutputmap.h"

#define KXMLMaster  QStringLiteral("Master")
#define KXMLIndex   QStringLiteral("Index")
#define KXMLName    QStringLiteral("Name")
#define KXMLMode    QStringLiteral("Mode")
#define KXMLFollows QStringLiteral("Follows")
#define KXMLRatio   QStringLiteral("Ratio")
#define KXMLBpm     QStringLiteral("BPM")
#define KXMLRate    QStringLiteral("Rate")
#define KXMLPaused  QStringLiteral("Paused")

SpeedMasters::SpeedMasters(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    m_clock.start();
    reset();
    connect(this, &SpeedMasters::changed, this, [this](int) { markUsageDirty(); });
}

int SpeedMasters::count() const
{
    QMutexLocker locker(&m_mutex);
    return m_count;
}

void SpeedMasters::setCount(int count)
{
    count = qBound(int(DefaultCount), count, int(MaxCount));
    {
        QMutexLocker locker(&m_mutex);
        if (count == m_count)
            return;
        m_count = count;
    }
    emit countChanged(count);
}

void SpeedMasters::reset()
{
    {
        QMutexLocker locker(&m_mutex);
        m_count = DefaultCount;
        const qint64 now = nowLocked();
        for (int i = 0; i < MaxCount; ++i)
        {
            const int held = m_masters[i].held;  // the widgets holding it are still there
            m_masters[i] = Master();
            m_masters[i].anchorNs = now;
            m_masters[i].held = held;
        }
    }
    for (int i = 0; i < MaxCount; ++i)
        emit changed(i);
}

/*********************************************************************
 * Assignments
 *********************************************************************/

QString SpeedMasters::assignmentToString(int assignment)
{
    if (assignment == Free)
        return QStringLiteral("Free");
    if (assignment == MainClock)
        return QStringLiteral("Main");
    if (isMaster(assignment))
        return QString::number(assignment);
    return QStringLiteral("Inherit");
}

int SpeedMasters::stringToAssignment(const QString &str)
{
    if (str == QLatin1String("Free"))
        return Free;
    if (str == QLatin1String("Main"))
        return MainClock;
    bool ok = false;
    const int n = str.toInt(&ok);
    if (ok && isMaster(n))
        return n;
    return Inherit;
}

QString SpeedMasters::assignmentName(int assignment) const
{
    if (assignment == Free)
        return tr("Own speed");
    if (assignment == MainClock)
        return tr("Main clock");
    if (isMaster(assignment))
        return name(assignment - Master1);
    return tr("Inherit");
}

/*********************************************************************
 * Settings
 *********************************************************************/

QString SpeedMasters::name(int index) const
{
    if (!valid(index))
        return QString();
    QMutexLocker locker(&m_mutex);
    return m_masters[index].name.isEmpty() ? tr("Speed %1").arg(index + 1) : m_masters[index].name;
}

void SpeedMasters::setName(int index, const QString &name)
{
    if (!valid(index))
        return;
    {
        QMutexLocker locker(&m_mutex);
        // The default reads back as the default, not as a name somebody chose.
        m_masters[index].name = name == tr("Speed %1").arg(index + 1) ? QString() : name;
    }
    emit changed(index);
}

SpeedMasters::Mode SpeedMasters::mode(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) ? m_masters[index].mode : Own;
}

int SpeedMasters::follows(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) ? m_masters[index].follows : MainClock;
}

double SpeedMasters::ratio(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) ? m_masters[index].ratio : 1.0;
}

bool SpeedMasters::setFollow(int index, int source, double ratio)
{
    if (!valid(index) || !(ratio > 0)
        || (source != MainClock && source != ShowTimeline && !valid(source)))
        return false;
    {
        QMutexLocker locker(&m_mutex);
        // Only another master the show uses.
        if (source != MainClock && source != ShowTimeline && source >= m_count)
            return false;
        // Following itself, or something that (eventually) follows it: a loop.
        for (int s = source; s != MainClock && s != ShowTimeline; )
        {
            if (s == index)
                return false;
            s = m_masters[s].mode == Follow ? m_masters[s].follows : int(MainClock);
        }
        Master &m = m_masters[index];
        m.mode = Follow;
        m.follows = source;
        m.ratio = ratio;
        m.taps.clear();
    }
    emit changed(index);
    return true;
}

void SpeedMasters::setOwn(int index)
{
    if (!valid(index))
        return;
    double mainPos, mainBpm;
    mainClock(&mainPos, &mainBpm);
    {
        QMutexLocker locker(&m_mutex);
        Master &m = m_masters[index];
        if (m.mode == Own)
            return;
        const qint64 now = nowLocked();
        // Carry on at the tempo and the place it was following.
        const double pos = positionLocked(index, now, mainPos);
        const double bpm = m.paused ? 0 : bpmLocked(index, mainBpm);
        m.mode = Own;
        m.anchorBeats = pos;
        m.anchorNs = now;
        m.rate = 1.0;
        if (bpm > 0)
            m.bpm = bpm;
    }
    emit changed(index);
}

double SpeedMasters::setBpm(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) ? m_masters[index].bpm : 0;
}

void SpeedMasters::setBpm(int index, double bpm)
{
    if (!valid(index) || !(bpm >= 1.0 && bpm <= 999.0))
        return;
    {
        QMutexLocker locker(&m_mutex);
        reanchorLocked(index, nowLocked());
        m_masters[index].bpm = bpm;
    }
    emit changed(index);
}

double SpeedMasters::rate(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) ? m_masters[index].rate : 1.0;
}

void SpeedMasters::setRate(int index, double rate)
{
    if (!valid(index))
        return;
    {
        QMutexLocker locker(&m_mutex);
        reanchorLocked(index, nowLocked());
        m_masters[index].rate = qBound(0.0, rate, 2.0);
    }
    emit changed(index);
}

bool SpeedMasters::isPaused(int index) const
{
    QMutexLocker locker(&m_mutex);
    return valid(index) && m_masters[index].paused;
}

void SpeedMasters::setPaused(int index, bool paused)
{
    if (!valid(index))
        return;
    double mainPos, mainBpm;
    mainClock(&mainPos, &mainBpm);
    {
        QMutexLocker locker(&m_mutex);
        Master &m = m_masters[index];
        if (m.paused == paused)
            return;
        const qint64 now = nowLocked();
        if (paused)
            m.anchorBeats = positionLocked(index, now, mainPos);   // freeze here
        // An Own master carries on from where it stopped; a Follow master
        // drops back onto what it follows (positionLocked() ignores the anchor).
        m.anchorNs = now;
        m.paused = paused;
    }
    emit changed(index);
}

bool SpeedMasters::tap(int index)
{
    if (!valid(index))
        return false;
    {
        QMutexLocker locker(&m_mutex);
        Master &m = m_masters[index];
        if (m.mode != Own)
            return false;
        const qint64 now = nowLocked();
        if (!m.taps.isEmpty() && now - m.taps.last() > 2000000000LL)
            m.taps.clear();
        m.taps << now;
        while (m.taps.size() > 5)
            m.taps.removeFirst();

        reanchorLocked(index, now);
        if (m.taps.size() >= 2)
        {
            const double avgNs = double(m.taps.last() - m.taps.first()) / (m.taps.size() - 1);
            const double heard = 60e9 / avgNs;
            // The rate fader stays where it is: the tempo HEARD is the tap's.
            m.bpm = qBound(1.0, m.rate > 0 ? heard / m.rate : heard, 999.0);
        }
        if (!m.paused)
            m.anchorBeats = std::round(m.anchorBeats);    // the beat is now
    }
    emit changed(index);
    return true;
}

/*********************************************************************
 * The clocks
 *********************************************************************/

void SpeedMasters::setClock(std::function<qint64()> clock)
{
    QMutexLocker locker(&m_mutex);
    const qint64 before = nowLocked();
    m_testClock = std::move(clock);
    const qint64 shift = nowLocked() - before;
    for (Master &m : m_masters)
    {
        m.anchorNs += shift;
        for (qint64 &t : m.taps)
            t += shift;
    }
}

void SpeedMasters::mainClock(double *pos, double *bpm) const
{
    MasterTimer *mt = m_doc != nullptr ? m_doc->masterTimer() : nullptr;
    *pos = mt != nullptr ? mt->beatPosition() : 0.0;
    *bpm = mt != nullptr ? mt->bpm() : 0.0;

    /* The show timeline, for the masters that follow it: its playhead in
       beats of the song under it or of the show's grid. The show tells us
       where it is (timelineAt), so this is a lookup, not a walk of every
       function on every read (it is read in the engine's tick). */
    QMutexLocker locker(&m_mutex);
    double tp = *pos, tb = *bpm;
    if (anyFollowsTimelineLocked() && !timelineClockLocked(&tp, &tb))
    {
        tp = *pos;
        tb = *bpm;
    }
    SpeedMasters *self = const_cast<SpeedMasters *>(this);
    self->m_timelinePos = tp;
    self->m_timelineBpm = tb;
}

bool SpeedMasters::anyFollowsTimelineLocked() const
{
    for (int i = 0; i < m_count; ++i)
        if (m_masters[i].mode == Follow && m_masters[i].follows == ShowTimeline)
            return true;
    return false;
}

bool SpeedMasters::timelineClockLocked(double *pos, double *bpm) const
{
    if (m_timelines.isEmpty())
        return false;
    const Timeline &tl = m_timelines.last();
    const double ms = double(tl.ms);
    // The song under the playhead: the last starting at or before it
    const QList<ShowSongTempo> &songs = tl.songs;
    int lo = 0, hi = int(songs.count()) - 1, at = -1;
    while (lo <= hi)
    {
        const int mid = (lo + hi) / 2;
        if (songs[mid].start <= tl.ms)
        {
            at = mid;
            lo = mid + 1;
        }
        else
            hi = mid - 1;
    }
    if (at >= 0 && songs[at].contains(tl.ms) && songs[at].bpm > 0)
    {
        *pos = songs[at].beatAt(ms);
        *bpm = songs[at].bpmAt(ms);
        return true;
    }
    if (tl.gridBpm <= 0)
        return false;
    *bpm = tl.gridBpm;
    *pos = ms / (60000.0 / tl.gridBpm);
    return true;
}

int SpeedMasters::timelineIndexLocked(const void *show) const
{
    for (int i = 0; i < m_timelines.count(); ++i)
        if (m_timelines[i].show == show)
            return i;
    return -1;
}

void SpeedMasters::timelineStarted(const void *show, double gridBpm, quint32 ms,
                                   const QList<ShowSongTempo> &songs)
{
    if (show == nullptr)
        return;
    {
        QMutexLocker locker(&m_mutex);
        const int i = timelineIndexLocked(show);
        if (i >= 0)
            m_timelines.removeAt(i);
        Timeline tl;
        tl.show = show;
        tl.gridBpm = gridBpm;
        tl.ms = ms;
        tl.songs = songs;
        m_timelines.append(tl);         // the last started is followed
    }
    m_usageDirty.storeRelaxed(1);
}

void SpeedMasters::timelineSongs(const void *show, double gridBpm, const QList<ShowSongTempo> &songs)
{
    QMutexLocker locker(&m_mutex);
    const int i = timelineIndexLocked(show);
    if (i < 0)
        return;                         // not playing (or stopping): never taken up here
    m_timelines[i].gridBpm = gridBpm;
    m_timelines[i].songs = songs;
}

void SpeedMasters::timelineAt(const void *show, quint32 ms)
{
    QMutexLocker locker(&m_mutex);
    const int i = timelineIndexLocked(show);
    if (i >= 0)
        m_timelines[i].ms = ms;
}

void SpeedMasters::timelineStopped(const void *show)
{
    QMutexLocker locker(&m_mutex);
    const int i = timelineIndexLocked(show);
    if (i >= 0)
        m_timelines.removeAt(i);
}

bool SpeedMasters::timelineRunning() const
{
    QMutexLocker locker(&m_mutex);
    return m_timelines.isEmpty() == false;
}

double SpeedMasters::positionLocked(int index, qint64 now, double mainPos, int depth) const
{
    const Master &m = m_masters[index];
    if (m.paused)
        return m.anchorBeats;
    if (m.mode == Own || depth > MaxCount)
        return m.anchorBeats + double(now - m.anchorNs) / 1e9 * m.bpm * m.rate / 60.0;
    const double src = m.follows == MainClock ? mainPos
                     : m.follows == ShowTimeline ? m_timelinePos
                     : positionLocked(m.follows, now, mainPos, depth + 1);
    return src * m.ratio;
}

double SpeedMasters::bpmLocked(int index, double mainBpm, int depth) const
{
    const Master &m = m_masters[index];
    if (m.paused)
        return 0;
    if (m.mode == Own || depth > MaxCount)
        return m.bpm * m.rate;
    const double src = m.follows == MainClock ? mainBpm
                     : m.follows == ShowTimeline ? m_timelineBpm
                     : bpmLocked(m.follows, mainBpm, depth + 1);
    return src * m.ratio;
}

void SpeedMasters::reanchorLocked(int index, qint64 now)
{
    Master &m = m_masters[index];
    if (m.mode != Own || m.paused)
        return;
    m.anchorBeats = positionLocked(index, now, 0);
    m.anchorNs = now;
}

double SpeedMasters::bpm(int index) const
{
    if (!valid(index))
        return 0;
    double mainPos, mainBpm;
    mainClock(&mainPos, &mainBpm);
    QMutexLocker locker(&m_mutex);
    return bpmLocked(index, mainBpm);
}

double SpeedMasters::beatPosition(int index) const
{
    if (!valid(index))
        return 0;
    double mainPos, mainBpm;
    mainClock(&mainPos, &mainBpm);
    QMutexLocker locker(&m_mutex);
    return positionLocked(index, nowLocked(), mainPos);
}

double SpeedMasters::perSecond(double rate, int assignment, double ownRate, int runs) const
{
    if (runs > 0 && runs <= 3)
        return 0.0;
    double beat = 0.0, bpm = 0.0;
    if (assignment != Free && assignment != Inherit && clockFor(assignment, &beat, &bpm))
        return rate * bpm / 60.0;
    return ownRate > 0.0 ? rate * ownRate : rate;
}

bool SpeedMasters::clockFor(int assignment, double *beatPos, double *bpm) const
{
    double mainPos, mainBpm;
    mainClock(&mainPos, &mainBpm);
    if (assignment == MainClock)
    {
        *beatPos = mainPos;
        *bpm = mainBpm;
        return true;
    }
    if (!isMaster(assignment))
        return false;
    const int index = assignment - Master1;
    QMutexLocker locker(&m_mutex);
    *beatPos = positionLocked(index, nowLocked(), mainPos);
    *bpm = bpmLocked(index, mainBpm);
    return true;
}

/*********************************************************************
 * In use
 *********************************************************************/

quint32 SpeedMasters::usedMask() const
{
    // A show of thousands of functions is too many to walk on every poll:
    // only after something changed (Doc marks it dirty on every edit).
    if (m_usageDirty.loadRelaxed() == 0 && m_usedCount == count())
        return m_usedCache;
    m_usageDirty.storeRelaxed(0);
    quint32 mask = 0;
    auto mark = [&mask](int assignment) {
        if (isMaster(assignment))
            mask |= 1u << (assignment - Master1);
    };
    if (m_doc != nullptr)
    {
        foreach (Function *f, m_doc->functions())
        {
            mark(f->speedMaster());
            if (Chaser *c = qobject_cast<Chaser *>(f))
            {
                foreach (const ChaserStep &step, c->steps())
                    mark(step.speedMaster);
            }
        }
        foreach (QLCPalette *p, m_doc->palettes())
        {
            if (p->type() != QLCPalette::Effect)
                continue;
            const QMap<QString, double> pp = p->effectParamValues();
            auto it = pp.constFind(QStringLiteral("__speedMaster"));
            if (it != pp.constEnd())
                mark(int(it.value()));
        }
    }

    QMutexLocker locker(&m_mutex);
    for (int i = 0; i < m_count; ++i)
    {
        for (int c = 0; c < ControlCount; ++c)
            if (m_masters[i].inUniverse[c] != UINT_MAX)
                mask |= 1u << i;
        if (m_masters[i].held > 0)
            mask |= 1u << i;
        // Set to follow the show timeline: it was set up to show the
        // song's beat, so it shows (and flashes while a show plays).
        if (m_masters[i].mode == Follow && m_masters[i].follows == ShowTimeline)
            mask |= 1u << i;
    }
    // What a used master follows is used too: its tempo drives it.
    for (bool grew = true; grew; )
    {
        grew = false;
        for (int i = 0; i < m_count; ++i)
        {
            const Master &m = m_masters[i];
            if (!((mask >> i) & 1u) || m.mode != Follow || !valid(m.follows))
                continue;
            if (!((mask >> m.follows) & 1u))
            {
                mask |= 1u << m.follows;
                grew = true;
            }
        }
    }
    m_usedCount = m_count;
    m_usedCache = m_count >= 32 ? mask : mask & ((1u << m_count) - 1);
    return m_usedCache;
}

void SpeedMasters::hold(int index, bool on)
{
    if (!valid(index))
        return;
    {
        QMutexLocker locker(&m_mutex);
        m_masters[index].held = qMax(0, m_masters[index].held + (on ? 1 : -1));
    }
    markUsageDirty();
}

quint32 SpeedMasters::playingMask() const
{
    quint32 mask = 0;
    auto mark = [&mask](int assignment) {
        if (isMaster(assignment))
            mask |= 1u << (assignment - Master1);
    };
    if (m_doc != nullptr)
    {
        foreach (Function *f, m_doc->functions())
        {
            if (!f->isRunning())
                continue;
            const int own = f->effectiveSpeedMaster();
            mark(own);
            if (Scene *sc = qobject_cast<Scene *>(f))
            {
                foreach (quint32 pid, sc->palettes())
                {
                    QLCPalette *p = m_doc->palette(pid);
                    if (p == nullptr || p->type() != QLCPalette::Effect)
                        continue;
                    const int fx = int(p->effectParamValues().value(QStringLiteral("__speedMaster"),
                                                                    SpeedMasters::Inherit));
                    mark(fx != SpeedMasters::Inherit ? fx : own);
                }
            }
        }
    }
    QMutexLocker locker(&m_mutex);
    // Following the timeline: it plays while a show gives it a beat (a
    // song's tempo or the show's grid; else it is on the main clock).
    double tlPos = 0, tlBpm = 0;
    if (timelineClockLocked(&tlPos, &tlBpm))
        for (int i = 0; i < m_count; ++i)
            if (m_masters[i].mode == Follow && m_masters[i].follows == ShowTimeline)
                mask |= 1u << i;
    for (bool grew = true; grew; )
    {
        grew = false;
        for (int i = 0; i < m_count; ++i)
        {
            const Master &m = m_masters[i];
            if (((mask >> i) & 1u) && m.mode == Follow && valid(m.follows) && !((mask >> m.follows) & 1u))
            {
                mask |= 1u << m.follows;
                grew = true;
            }
        }
    }
    return m_count >= 32 ? mask : mask & ((1u << m_count) - 1);
}

/*********************************************************************
 * Control surface inputs
 *********************************************************************/

QString SpeedMasters::controlToString(Control control)
{
    switch (control)
    {
        case TapControl:   return QStringLiteral("Tap");
        case RateControl:  return QStringLiteral("Rate");
        case PauseControl: return QStringLiteral("Pause");
        default:           return QString();
    }
}

void SpeedMasters::setInput(int index, Control control, quint32 universe, quint32 channel)
{
    if (!valid(index) || control < 0 || control >= ControlCount)
        return;
    {
        QMutexLocker locker(&m_mutex);
        Master &m = m_masters[index];
        m.inUniverse[control] = universe;
        m.inChannel[control] = channel;
        m.inLast[control] = 0;
        // Another fader (or none) drives the rate: where the old one was
        // says nothing about the new one
        if (control == RateControl)
            m.ratePickup.setSource(universe, channel);
    }
    emit changed(index);
}

void SpeedMasters::clearInput(int index, Control control)
{
    setInput(index, control, UINT_MAX, UINT_MAX);
    if (control == RateControl && valid(index))
    {
        QMutexLocker locker(&m_mutex);
        m_masters[index].ratePickup.reset();
    }
}

bool SpeedMasters::input(int index, Control control, quint32 *universe, quint32 *channel) const
{
    if (!valid(index) || control < 0 || control >= ControlCount)
        return false;
    QMutexLocker locker(&m_mutex);
    const Master &m = m_masters[index];
    if (universe != nullptr) *universe = m.inUniverse[control];
    if (channel != nullptr) *channel = m.inChannel[control];
    return m.inUniverse[control] != UINT_MAX;
}

QString SpeedMasters::pickupHint(int index) const
{
    if (!valid(index))
        return QString();
    QMutexLocker locker(&m_mutex);
    const Master &m = m_masters[index];
    const int cur = qBound(0, int(m.rate * 127.5 + 0.5), 255);
    if (!m.ratePickup.waiting(cur))
        return QString();
    // Where on the fader's travel the rate is: 100 % rate is its middle
    return FaderPickup::hintText(m.name.isEmpty() ? tr("Speed %1").arg(index + 1) : m.name,
                                 int(cur * 100.0 / 255.0 + 0.5));
}

int SpeedMasters::pickupDirection(int index) const
{
    if (!valid(index))
        return 0;
    QMutexLocker locker(&m_mutex);
    const Master &m = m_masters[index];
    return m.ratePickup.direction(qBound(0, int(m.rate * 127.5 + 0.5), 255));
}

void SpeedMasters::slotInputValue(quint32 universe, quint32 channel, uchar value)
{
    // Find what this channel drives first, then act outside the lock: tap(),
    // setRate() and setPaused() take it themselves.
    struct Hit { int index; Control control; bool pressed; };
    QList<Hit> hits;
    {
        QMutexLocker locker(&m_mutex);
        for (int i = 0; i < m_count; ++i)
        {
            Master &m = m_masters[i];
            for (int c = 0; c < ControlCount; ++c)
            {
                if (m.inUniverse[c] != universe || m.inChannel[c] != channel)
                    continue;
                hits << Hit{ i, Control(c), m.inLast[c] == 0 && value > 0 };
                m.inLast[c] = value;
            }
        }
    }
    foreach (const Hit &h, hits)
    {
        switch (h.control)
        {
            case TapControl:
                if (h.pressed)
                    tap(h.index);
            break;
            case RateControl:
            {
                // A fader's middle is 100 %: snap there, so a fader parked
                // near the centre detent runs the master at its tempo.
                // Pick-up: a fader that is not where the rate is does
                // nothing until it reaches it.
                // Its type's declared fact sets the rule (S2): Relative never
                // waits; a motor fader is sent the rate when it starts to.
                const FaderFact fact = m_doc != nullptr
                    ? m_doc->inputOutputMap()->faderFact(universe, channel) : FaderFact::Unknown;
                bool take = false, sendBack = false;
                int cur = 0;
                {
                    QMutexLocker locker(&m_mutex);
                    cur = qBound(0, int(m_masters[h.index].rate * 127.5 + 0.5), 255);
                    m_masters[h.index].ratePickup.setFact(fact);
                    take = m_masters[h.index].ratePickup.accept(value, cur, &sendBack);
                }
                if (sendBack)
                    m_doc->inputOutputMap()->sendFeedBack(universe, channel, uchar(cur), QVariant());
                if (!take)
                {
                    emit changed(h.index);   // the footer shows the hint
                    break;
                }
                double rate = value / 127.5;
                if (qAbs(rate - 1.0) < 0.02)
                    rate = 1.0;
                setRate(h.index, rate);
            }
            break;
            case PauseControl:
                if (h.pressed)
                    setPaused(h.index, !isPaused(h.index));
            break;
            default:
            break;
        }
    }
}

/*********************************************************************
 * Load & save
 *********************************************************************/

bool SpeedMasters::isDefault() const
{
    QMutexLocker locker(&m_mutex);
    for (int i = 0; i < MaxCount; ++i)
    {
        const Master &m = m_masters[i];
        if (!m.name.isEmpty() || m.mode != Own || m.bpm != 120.0 || m.rate != 1.0 || m.paused)
            return false;
        for (int c = 0; c < ControlCount; ++c)
            if (m.inUniverse[c] != UINT_MAX)
                return false;
    }
    return m_count == DefaultCount;
}

bool SpeedMasters::saveXML(QXmlStreamWriter *doc) const
{
    if (isDefault())
        return true;
    QMutexLocker locker(&m_mutex);
    doc->writeStartElement(KXMLQLCSpeedMasters);
    if (m_count != DefaultCount)
        doc->writeAttribute(QStringLiteral("Count"), QString::number(m_count));
    for (int i = 0; i < m_count; ++i)
    {
        const Master &m = m_masters[i];
        doc->writeStartElement(KXMLMaster);
        doc->writeAttribute(KXMLIndex, QString::number(i));
        if (!m.name.isEmpty())
            doc->writeAttribute(KXMLName, m.name);
        doc->writeAttribute(KXMLMode, m.mode == Follow ? QStringLiteral("Follow") : QStringLiteral("Own"));
        if (m.mode == Follow)
        {
            doc->writeAttribute(KXMLFollows, m.follows == MainClock ? QStringLiteral("Main")
                                           : m.follows == ShowTimeline ? QStringLiteral("Timeline")
                                           : QString::number(m.follows + 1));
            doc->writeAttribute(KXMLRatio, QString::number(m.ratio));
        }
        doc->writeAttribute(KXMLBpm, QString::number(m.bpm));
        if (m.rate != 1.0)
            doc->writeAttribute(KXMLRate, QString::number(m.rate));
        if (m.paused)
            doc->writeAttribute(KXMLPaused, QStringLiteral("1"));
        for (int c = 0; c < ControlCount; ++c)
        {
            if (m.inUniverse[c] == UINT_MAX)
                continue;
            doc->writeStartElement(QStringLiteral("Input"));
            doc->writeAttribute(QStringLiteral("Control"), controlToString(Control(c)));
            doc->writeAttribute(QStringLiteral("Universe"), QString::number(m.inUniverse[c]));
            doc->writeAttribute(QStringLiteral("Channel"), QString::number(m.inChannel[c]));
            doc->writeEndElement();
        }
        doc->writeEndElement();
    }
    doc->writeEndElement();
    return true;
}

bool SpeedMasters::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCSpeedMasters)
        return false;
    reset();
    setCount(root.attributes().value(QStringLiteral("Count")).toString().toInt());
    struct Pending { int index; int follows; double ratio; };
    QList<Pending> follows;
    while (root.readNextStartElement())
    {
        if (root.name() != KXMLMaster)
        {
            root.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes a = root.attributes();
        const int i = a.value(KXMLIndex).toString().toInt();
        if (valid(i))
        {
            {
                QMutexLocker locker(&m_mutex);
                Master &m = m_masters[i];
                m.name = a.value(KXMLName).toString();
                if (a.hasAttribute(KXMLBpm))
                {
                    const double bpm = QLCFile::number(a.value(KXMLBpm));
                    if (bpm >= 1.0 && bpm <= 999.0)
                        m.bpm = bpm;
                }
                if (a.hasAttribute(KXMLRate))
                    m.rate = qBound(0.0, QLCFile::number(a.value(KXMLRate)), 2.0);
                m.paused = a.value(KXMLPaused).toString() == QLatin1String("1");
            }
            if (a.value(KXMLMode).toString() == QLatin1String("Follow"))
            {
                const QString f = a.value(KXMLFollows).toString();
                const int src = f == QLatin1String("Main") ? int(MainClock)
                              : f == QLatin1String("Timeline") ? int(ShowTimeline)
                              : f.toInt() - 1;
                follows << Pending{ i, src, QLCFile::number(a.value(KXMLRatio)) };
            }
        }
        while (root.readNextStartElement())
        {
            if (root.name() == QLatin1String("Input") && valid(i))
            {
                const QXmlStreamAttributes in = root.attributes();
                for (int c = 0; c < ControlCount; ++c)
                    if (in.value(QStringLiteral("Control")) == controlToString(Control(c)))
                        setInput(i, Control(c), in.value(QStringLiteral("Universe")).toString().toUInt(),
                                 in.value(QStringLiteral("Channel")).toString().toUInt());
            }
            root.skipCurrentElement();
        }
    }
    // Follows last, once every master exists -- setFollow() refuses loops a
    // hand-edited file might have.
    foreach (const Pending &p, follows)
        if (!setFollow(p.index, p.follows, p.ratio))
            qWarning() << "[SpeedMasters] master" << p.index + 1 << "can't follow" << p.follows;
    for (int i = 0; i < MaxCount; ++i)
        emit changed(i);
    return true;
}
