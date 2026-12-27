/*
  Q Light Controller Plus
  rehearsal.cpp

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

#include <QDateTime>
#include <QStringList>
#include <QThread>
#include <QMutex>
#include <QCoreApplication>
#include <algorithm>

#include "rehearsal.h"
#include "cuelistclip.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "outputrulekeeper.h"
#include "showfunction.h"
#include "chaser.h"
#include "functionparent.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

QList<Rehearsal::Call> Rehearsal::callsOf(const Doc *doc, const Show *show, const TrackFilter &filter)
{
    QList<Call> out;
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr || show == nullptr)
        return out;
    for (Track *t : show->tracks())
    {
        if (t == nullptr || (filter && !filter(t)))
            continue;
        for (ShowFunction *sf : t->showFunctions())
        {
            if (sf == nullptr || !sf->cueTimes())
                continue;
            const quint32 listId = CueListClip::listOfChaser(doc, sf->functionID());
            const CueList *l = st->cueList(listId);
            if (l == nullptr)
                continue;
            const CueListClip::Layout lay = CueListClip::layout(doc, listId, CueListClip::base(show, *l));
            for (const CueListClip::Tick &tick : lay.ticks)
            {
                if (tick.skip || tick.ms < 0)
                    continue;
                Call c;
                c.chaser = sf->functionID();
                c.list = listId;
                c.listName = l->name;
                c.number = tick.number;
                c.name = tick.name;
                c.ms = tick.ms;
                out << c;
            }
        }
    }
    // In time order; a tie keeps the track order.
    std::stable_sort(out.begin(), out.end(), [](const Call &a, const Call &b) { return a.ms < b.ms; });
    return out;
}

Rehearsal::Timing Rehearsal::timingOf(const Doc *doc, quint32 listId)
{
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    const CueList *l = st != nullptr ? st->cueList(listId) : nullptr;
    if (l == nullptr || l->looks || l->isSubCues())
        return NoTiming;
    bool timecode = false;
    for (const Cue &c : l->cues)
    {
        if (c.skip)
            continue;
        if (c.calledAt >= 0)
            return Reference;
        timecode = timecode || c.timecode >= 0;
    }
    return timecode ? Timecode : NoTiming;
}

QList<Rehearsal::Call> Rehearsal::callsOfList(const Doc *doc, quint32 listId, qint32 leadMs)
{
    QList<Call> out;
    const Timing timing = timingOf(doc, listId);
    if (timing == NoTiming)
        return out;
    const ShowTreeController *st = doc->showTree();
    const CueList *l = st->cueList(listId);
    bool followed = false;      // the cue before waits out its hold, then goes on by itself
    for (int i = 0; i < l->cues.count(); ++i)
    {
        const Cue &c = l->cues.at(i);
        if (c.skip)
            continue;
        const bool autoFollow = followed;
        followed = c.hold != Function::infiniteSpeed();
        const qint32 at = timing == Reference ? c.calledAt : c.timecode;
        if (at < 0 || autoFollow)
            continue;       // nobody presses GO for it
        Call call;
        call.chaser = l->chaser;
        call.list = listId;
        call.listName = l->name;
        call.number = st->cueNumber(*l, i);
        call.name = c.name;
        call.ms = at;
        out << call;
    }
    std::stable_sort(out.begin(), out.end(), [](const Call &a, const Call &b) { return a.ms < b.ms; });
    if (!out.isEmpty())
    {
        const qint32 first = out.first().ms;
        for (Call &c : out)
            c.ms = c.ms - first + qMax<qint32>(0, leadMs);
    }
    return out;
}

bool Rehearsal::parseTime(const QString &text, qint32 *ms)
{
    const QStringList parts = text.trimmed().split(QLatin1Char(':'));
    if (parts.isEmpty() || parts.count() > 3)
        return false;
    double total = 0;
    for (int i = 0; i < parts.count(); ++i)
    {
        bool ok = false;
        const bool last = i == parts.count() - 1;
        const double v = last ? parts.at(i).toDouble(&ok) : double(parts.at(i).toUInt(&ok));
        // Minutes and seconds under a larger part stay under 60.
        if (!ok || v < 0 || (i > 0 && v >= 60))
            return false;
        total = total * 60 + v;
    }
    if (total > 24 * 3600)
        return false;
    if (ms != nullptr)
        *ms = qint32(total * 1000 + 0.5);
    return true;
}

QString Rehearsal::listBlockedReason(const Doc *doc, quint32 listId)
{
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    const CueList *l = st != nullptr ? st->cueList(listId) : nullptr;
    if (l == nullptr || l->looks || l->isSubCues())
        return tr("Choose a cue list to rehearse.");
    if (doc->mode() == Doc::Operate && !doc->isRehearsalMode())
        return tr("The console is in Operate: rehearse in Design or Rehearsal.");
    if (callsOfList(doc, listId, 0).isEmpty())
        return tr("%1 has no timing yet: run it once in Rehearsal mode and keep the run's timing, "
                  "or type Called At times in the cue sheet.").arg(l->name);
    return QString();
}

/* What take() reads, on any thread: one lock, so a GO on a plugin's
   thread never reads half an update, and the hook holds the Gate (not the
   Rehearsal), so it outlives a Rehearsal deleted while a GO is in flight. */
struct Rehearsal::Gate
{
    mutable QMutex lock;
    QPointer<Doc> doc;
    QPointer<Rehearsal> owner;      //!< dereferenced on its own thread only
    QThread *home = nullptr;
    bool active = false;
    bool onRig = false;             //!< a GO is scored and then carried out
    bool playing = false;
    qint64 pos = -1;
    qint64 posAt = 0;
    QSet<quint32> chasers;
    Clock clock;
    QElapsedTimer elapsed;

    qint64 clockNow() const { return clock ? clock() : elapsed.elapsed(); }
    /** Where the playhead is now (locked by the caller) */
    qint64 nowLocked() const
    {
        if (pos < 0)
            return -1;
        if (!playing)
            return pos;
        // Never more than a few ticks ahead of the last position.
        const qint64 since = clockNow() - posAt;
        return pos + (since < 0 ? 0 : since > 250 ? 250 : since);
    }
};

Rehearsal::Rehearsal(Doc *doc, Show *show, const QString &student, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_show(show)
    , m_student(student.trimmed())
    , m_gate(std::make_shared<Gate>())
{
    if (doc != nullptr && doc->teachingSettings() != nullptr)
        m_settings = doc->teachingSettings()->rehearse();
    m_gate->doc = doc;
    m_gate->owner = this;
    m_gate->home = thread();
    m_gate->elapsed.start();
}

Rehearsal::Rehearsal(Doc *doc, quint32 listId, const QString &student, QObject *parent)
    : Rehearsal(doc, static_cast<Show *>(nullptr), student, parent)
{
    m_list = listId;
    m_tick.setInterval(100);
    connect(&m_tick, &QTimer::timeout, this, &Rehearsal::tick);
}

Show *Rehearsal::show() const
{
    return m_show.data();
}

Rehearsal::~Rehearsal()
{
    end();
}

void Rehearsal::setClock(const Clock &clock)
{
    QMutexLocker locker(&m_gate->lock);
    m_gate->clock = clock;
}

bool Rehearsal::active() const
{
    QMutexLocker locker(&m_gate->lock);
    return m_gate->active;
}

qint64 Rehearsal::lastPosition() const
{
    QMutexLocker locker(&m_gate->lock);
    return m_gate->pos;
}

bool Rehearsal::begin(quint32 fromMs)
{
    if (active())
        return true;
    m_calls = ownClock() ? callsOfList(m_doc, m_list, leadMs()) : callsOf(m_doc, m_show, m_filter);
    if (m_calls.isEmpty())
        return false;
    QSet<quint32> chasers;
    for (Call &c : m_calls)
    {
        chasers.insert(c.chaser);
        if (c.ms < qint64(fromMs))
            c.outcome = NotReached;
    }
    m_strays = 0;
    m_started = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm"));
    // On the rig: Rehearsal mode's list only (Design keeps the held run).
    const bool rig = m_wantRig && ownClock() && m_doc != nullptr && m_doc->isRehearsalMode();
    {
        QMutexLocker locker(&m_gate->lock);
        m_gate->onRig = rig;
        m_gate->chasers = chasers;
        m_gate->pos = fromMs;
        m_gate->posAt = m_gate->clockNow();
        m_gate->playing = ownClock();
        m_gate->active = true;
    }
    if (ownClock())
    {
        m_paused = false;
        m_clockPos = fromMs;
        m_clockAt = m_gate->clockNow();
        m_countInFrom = fromMs;
        m_countInSaid = -1;
        m_tick.start();
    }

    if (m_doc != nullptr)
    {
        m_held = !rig && m_doc->inputOutputMap() != nullptr;
        if (m_held)
            m_doc->inputOutputMap()->setRehearsalHold(true);
        // Nothing arms, fires or calls a spotter while it runs (on the rig too).
        if (m_doc->outputRuleKeeper() != nullptr)
            m_doc->outputRuleKeeper()->setRehearsing(true);
        if (m_doc->showControl() != nullptr)
        {
            std::shared_ptr<Gate> gate = m_gate;
            m_doc->showControl()->setRehearse([gate](const ShowControl::Request &r, ShowControl::Route route) {
                return takeOn(gate, r, route);
            }, rig);
        }
        /* Operate is the show for real: a change of mode ends it, whoever
           hears the signal first -- the Show stopped behind the hold, then
           end() lets output go last (as the Shows tab ends it). */
        auto modeChanged = [this]() {
            if (!active())
                return;
            if (!m_show.isNull() && (m_show->isRunning() || !m_show->stopped()))
            {
                m_show->stop(FunctionParent::master());
                m_show->stopAndWait();
            }
            end();
        };
        m_modeChange = connect(m_doc.data(), &Doc::modeChanged, this, modeChanged);
        // Rehearsal mode on or off is a change of mode too (Operate stays Operate).
        m_rehearsalModeChange = connect(m_doc.data(), &Doc::rehearsalModeChanged, this, modeChanged);
    }
    return true;
}

void Rehearsal::end()
{
    qint64 pos = -1;
    {
        QMutexLocker locker(&m_gate->lock);
        if (!m_gate->active)
            return;
        m_gate->active = false;
        pos = m_gate->pos;
    }
    for (Call &c : m_calls)
        if (c.outcome == Pending)
            c.outcome = c.ms <= pos ? Missed : NotReached;
    if (m_doc != nullptr)
    {
        if (m_doc->showControl() != nullptr)
            m_doc->showControl()->setRehearse(ShowControl::Rehearse());
        if (m_doc->outputRuleKeeper() != nullptr)
            m_doc->outputRuleKeeper()->setRehearsing(false);
        // Output last: whatever stopped above stopped behind the hold.
        if (m_held && m_doc->inputOutputMap() != nullptr)
            m_doc->inputOutputMap()->setRehearsalHold(false);
        m_held = false;
    }
    disconnect(m_modeChange);
    disconnect(m_rehearsalModeChange);
    m_tick.stop();
    emit ended();
}

void Rehearsal::position(quint32 ms)
{
    {
        QMutexLocker locker(&m_gate->lock);
        if (!m_gate->active)
            return;
        m_gate->pos = ms;
        m_gate->posAt = m_gate->clockNow();
        m_gate->playing = ownClock() ? !m_paused
                                     : !m_show.isNull() && !m_show->stopped() && !m_show->isPaused();
    }
    for (int i = 0; i < m_calls.count(); ++i)
    {
        Call &c = m_calls[i];
        if (c.outcome != Pending)
            continue;
        if (qint64(ms) > qint64(c.ms) + m_settings.missedMs)
        {
            c.outcome = Missed;
            emit scored(i);
            continue;
        }
        if (!c.standbyCalled && qint64(ms) >= qint64(c.ms) - m_settings.standbyMs)
        {
            c.standbyCalled = true;
            emit standby(i);
        }
        if (!c.goCalled && qint64(ms) >= c.ms)
        {
            c.goCalled = true;
            emit goCalled(i);
        }
    }
}

qint32 Rehearsal::startOf(int index) const
{
    if (index <= 0 || index >= m_calls.count())
        return 0;
    return qMax<qint32>(0, m_calls.at(index).ms - leadMs());
}

void Rehearsal::setPaused(bool paused)
{
    if (!ownClock() || paused == m_paused)
        return;
    const qint64 at = m_gate->clockNow();
    if (paused)
        m_clockPos += at - m_clockAt;   // held where it is
    m_clockAt = at;
    m_paused = paused;
    if (active())
        position(quint32(qMax<qint64>(0, m_clockPos)));
}

void Rehearsal::tick()
{
    if (!ownClock() || !active())
        return;
    const qint64 pos = m_paused ? m_clockPos : m_clockPos + (m_gate->clockNow() - m_clockAt);
    if (m_countInFrom >= 0)
    {
        const qint64 into = pos - m_countInFrom;
        const int left = into >= kCountInMs ? 0 : int((kCountInMs - into + 999) / 1000);
        if (left != m_countInSaid)
        {
            m_countInSaid = left;
            emit countIn(left);
        }
        if (left == 0)
            m_countInFrom = -1;
    }
    position(quint32(qMax<qint64>(0, pos)));
    // Every call scored: the run is over.
    if (active() && next() < 0)
        end();
}

qint64 Rehearsal::now() const
{
    const bool playing = ownClock() ? !m_paused : !m_show.isNull() && !m_show->stopped() && !m_show->isPaused();
    QMutexLocker locker(&m_gate->lock);
    m_gate->playing = playing;
    return m_gate->nowLocked();
}

Rehearsal::Taken Rehearsal::decide(Gate &gate, const ShowControl::Request &request, ShowControl::Route route,
                                   qint64 *atMs, quint32 *chaserOut)
{
    QPointer<Doc> doc;
    {
        QMutexLocker locker(&gate.lock);
        if (!gate.active)
            return Pass;
        doc = gate.doc;
    }
    if (!ShowControl::takesStage(request.command))
        return Pass;        // Stop, Pause, Load...: as always

    // Which list: by chaser, by number; naming none, the student's GO.
    quint32 chaser = request.chaser;
    if (chaser == 0xFFFFFFFF && !request.list.trimmed().isEmpty())
    {
        const Chaser *c = !doc.isNull() && doc->showControl() != nullptr
                              ? doc->showControl()->cueList(request.list) : nullptr;
        chaser = c != nullptr ? c->id() : 0xFFFFFFFE;
    }
    QMutexLocker locker(&gate.lock);
    if (!gate.active)
        return Pass;
    if (chaser != 0xFFFFFFFF && !gate.chasers.contains(chaser))
        return Pass;        // another list's (one following MTC too): not this rehearsal's
    // The clock's own GOs on a rehearsed list: parked, so it never runs for real.
    if (route == ShowControl::RouteTimecode)
        return Park;
    if (request.command != ShowControl::Go)
        return Stray;
    // Timed as it arrives, on whichever thread.
    *atMs = gate.nowLocked();
    *chaserOut = chaser;
    return Score;
}

bool Rehearsal::take(const ShowControl::Request &request, ShowControl::Route route)
{
    return takeOn(m_gate, request, route);
}

bool Rehearsal::takeOn(const std::shared_ptr<Gate> &gate, const ShowControl::Request &request,
                       ShowControl::Route route)
{
    qint64 at = -1;
    quint32 chaser = request.chaser;
    const Taken taken = decide(*gate, request, route, &at, &chaser);
    if (taken == Pass)
        return false;
    if (taken == Park)
        return true;
    // Scored (or counted) where the Rehearsal lives: at once there, else queued.
    QPointer<Rehearsal> owner;
    QThread *home = nullptr;
    bool onRig = false;
    {
        QMutexLocker locker(&gate->lock);
        owner = gate->owner;
        home = gate->home;
        onRig = gate->onRig;
    }
    const ShowControl::Command command = request.command;
    auto apply = [owner, taken, at, command, chaser, route]() {
        if (owner.isNull())
            return;
        if (taken == Score)
            owner->go(at, chaser, route);
        else
            owner->strayed(tr("%1 is not counted in a rehearsal: only GO is")
                               .arg(ShowControl::commandName(command)));
    };
    if (QThread::currentThread() == home)
        apply();
    else if (QCoreApplication::instance() != nullptr)
        QMetaObject::invokeMethod(QCoreApplication::instance(), apply, Qt::QueuedConnection);
    // On the rig the command goes on to run for real, scored first.
    return !onRig;
}

bool Rehearsal::onRig() const
{
    QMutexLocker locker(&m_gate->lock);
    return m_gate->onRig;
}

void Rehearsal::strayed(const QString &why)
{
    ++m_strays;
    emit stray(why);
}

void Rehearsal::go(qint64 atMs, quint32 chaser, ShowControl::Route route)
{
    Q_UNUSED(route)
    if (!active())
        return;
    const qint64 at = atMs >= 0 ? atMs : now();
    for (int i = 0; i < m_calls.count(); ++i)
    {
        const Call &c = m_calls.at(i);
        if (c.outcome != Pending)
            continue;
        if (chaser != 0xFFFFFFFF && c.chaser != chaser)
            continue;
        if (at > qint64(c.ms) + m_settings.missedMs)
            continue;       // missed already; the next tick says so
        if (at < qint64(c.ms) - m_settings.standbyMs)
            break;          // nothing on standby yet
        score(i, at);
        return;
    }
    strayed(tr("GO with no cue on standby"));
}

void Rehearsal::score(int index, qint64 atMs)
{
    Call &c = m_calls[index];
    c.offMs = qint32(atMs - c.ms);
    if (qAbs(c.offMs) <= m_settings.onTimeMs)
        c.outcome = OnTime;
    else
        c.outcome = c.offMs < 0 ? Early : Late;
    c.standbyCalled = true;
    emit scored(index);
}

int Rehearsal::count(Outcome outcome) const
{
    int n = 0;
    for (const Call &c : m_calls)
        if (c.outcome == outcome)
            ++n;
    return n;
}

int Rehearsal::current() const
{
    for (int i = 0; i < m_calls.count(); ++i)
        if (m_calls.at(i).outcome == Pending && m_calls.at(i).standbyCalled)
            return i;
    return -1;
}

int Rehearsal::next() const
{
    for (int i = 0; i < m_calls.count(); ++i)
        if (m_calls.at(i).outcome == Pending)
            return i;
    return -1;
}

QString Rehearsal::outcomeText(Outcome outcome)
{
    switch (outcome)
    {
        case OnTime: return tr("On time");
        case Early: return tr("Early");
        case Late: return tr("Late");
        case Missed: return tr("Missed");
        case NotReached: return tr("Not reached");
        case Pending:
        default: return tr("Waiting");
    }
}

QString Rehearsal::offText(qint32 ms)
{
    const qint32 tenths = (qAbs(ms) + 50) / 100;
    const QString n = QStringLiteral("%1.%2").arg(tenths / 10).arg(tenths % 10);
    if (tenths == 0)
        return tr("%1 s").arg(n);
    return tr("%1%2 s").arg(ms < 0 ? QStringLiteral("-") : QStringLiteral("+"), n);
}

QString Rehearsal::resultText(const Call &call) const
{
    if (call.outcome == OnTime || call.outcome == Early || call.outcome == Late)
        return tr("%1 (%2)").arg(outcomeText(call.outcome), offText(call.offMs));
    return outcomeText(call.outcome);
}

QString Rehearsal::cueText(const Call &call)
{
    return call.name.isEmpty() ? call.number : tr("%1 %2").arg(call.number, call.name);
}

QString Rehearsal::standbyText(const Call &call)
{
    return tr("Standby %1").arg(cueText(call));
}

QString Rehearsal::goText(const Call &call)
{
    return tr("GO %1").arg(call.number);
}

QString Rehearsal::summary() const
{
    QStringList parts;
    parts << tr("On time %1").arg(count(OnTime)) << tr("Early %1").arg(count(Early))
          << tr("Late %1").arg(count(Late)) << tr("Missed %1").arg(count(Missed));
    if (m_strays > 0)
        parts << tr("Stray GOs %1").arg(m_strays);
    return parts.join(QStringLiteral(" · "));
}

QString Rehearsal::listNames() const
{
    QStringList names;
    for (const Call &c : m_calls)
        if (!names.contains(c.listName))
            names << c.listName;
    return names.join(QStringLiteral(", "));
}

QString Rehearsal::reportText() const
{
    QStringList lines;
    lines << tr("Rehearsal report");
    lines << tr("Student: %1").arg(m_student.isEmpty() ? tr("(not named)") : m_student);
    if (!ownClock())
        lines << tr("Show: %1").arg(m_show.isNull() ? QString() : m_show->name());
    lines << tr("Cue list: %1").arg(listNames());
    lines << tr("When: %1").arg(m_started);
    if (onRig())
        lines << tr("Run on the rig: each GO went out for real");
    lines << tr("On time within %1").arg(offText(m_settings.onTimeMs).remove(QLatin1Char('+')));
    lines << summary();
    lines << QString();
    for (const Call &c : m_calls)
        lines << tr("%1\t%2\t%3\t%4").arg(c.number, c.name, CueListClip::formatTime(c.ms), resultText(c));
    return lines.join(QLatin1Char('\n'));
}

static QString csvField(const QString &text)
{
    if (!text.contains(QLatin1Char(',')) && !text.contains(QLatin1Char('"')) && !text.contains(QLatin1Char('\n')))
        return text;
    QString t = text;
    t.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + t + QLatin1Char('"');
}

QString Rehearsal::reportCsv() const
{
    QStringList rows;
    rows << QStringLiteral("Student,%1").arg(csvField(m_student));
    rows << QStringLiteral("Show,%1").arg(csvField(m_show.isNull() ? QString() : m_show->name()));
    rows << QStringLiteral("Cue list,%1").arg(csvField(listNames()));
    rows << QStringLiteral("When,%1").arg(csvField(m_started));
    rows << QStringLiteral("On time within (s),%1").arg(QString::number(m_settings.onTimeMs / 1000.0, 'f', 1));
    rows << QStringLiteral("Summary,%1").arg(csvField(summary()));
    rows << QString();
    rows << QStringLiteral("Cue,Name,Cue list,Time,Result,Off by (s)");
    for (const Call &c : m_calls)
    {
        const bool timed = c.outcome == OnTime || c.outcome == Early || c.outcome == Late;
        rows << QStringList({ csvField(c.number), csvField(c.name), csvField(c.listName),
                              CueListClip::formatTime(c.ms), csvField(outcomeText(c.outcome)),
                              timed ? QString::number(c.offMs / 1000.0, 'f', 2) : QString() })
                    .join(QLatin1Char(','));
    }
    return rows.join(QLatin1Char('\n')) + QLatin1Char('\n');
}
