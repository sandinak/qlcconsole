/*
  Q Light Controller Plus
  showcontrol.cpp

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
#include <QtEndian>
#include <QThread>
#include <QPointer>
#include <QScopedValueRollback>
#include <cstring>
#include <iterator>

#include "functionparent.h"
#include "chaseraction.h"
#include "inputoutputmap.h"
#include "showcontrol.h"
#include "outputrulekeeper.h"
#include "inputpatch.h"
#include "mastertimer.h"
#include "function.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "chaser.h"
#include "doc.h"
#include "padrun.h"
#include "teachingsettings.h"
#include "showtreecontroller.h"
#include "controlmap.h"

#define KXMLQLCShowControlMainCueList QStringLiteral("MainCueList")
#define KXMLQLCShowControlGoGuard QStringLiteral("GoGuard")
#define KXMLQLCShowControlOut QStringLiteral("Out")

ShowControl::ShowControl(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_mainCueList(UINT_MAX)
    , m_mscDeviceId(1)
    , m_mscEnabled(true)
    , m_source(Local)
    , m_sourceUniverse(UINT_MAX)
{
    m_guardElapsed.start();
    if (m_doc != nullptr)
    {
        connect(m_doc, &Doc::functionRemoved, this, &ShowControl::slotFunctionRemoved);
        // A show never starts at the cue last worked on (stoppedStep()), nor
        // at one put on standby then.
        const auto entered = [this]() {
            if (!inShow())
                return;
            m_workAt.clear();
            for (auto it = m_loaded.begin(); it != m_loaded.end();)
                it = it->atWork ? m_loaded.erase(it) : std::next(it);
            // Nor does one start with its timecode held by a stop made then.
            bool freed = false;
            {
                QMutexLocker lock(&m_waitsMutex);
                freed = m_timecodeWaits.removeIf([](const auto &w) { return w.value(); }) > 0;
            }
            if (freed)
                emit timecodeWaitsChanged();
        };
        connect(m_doc, &Doc::modeChanged, this, entered);
        connect(m_doc, &Doc::rehearsalModeChanged, this, entered);
    }
}

QString ShowControl::commandName(Command command)
{
    switch (command)
    {
        case Go:     return QStringLiteral("GO");
        case Stop:   return QStringLiteral("STOP");
        case Pause:  return QStringLiteral("PAUSE");
        case Resume: return QStringLiteral("RESUME");
        case Load:   return QStringLiteral("LOAD");
        case AllOff: return QStringLiteral("ALL OFF");
        case Reset:  return QStringLiteral("RESET");
        case Back:   return QStringLiteral("BACK");
        case SubGo:  return QStringLiteral("SUB GO");
        case SubBack: return QStringLiteral("SUB BACK");
        case ToStart: return QStringLiteral("TO THE BEGINNING");
    }
    return QString();
}

/*****************************************************************************
 * Cue lists
 *****************************************************************************/

void ShowControl::setMainCueList(quint32 chaserId)
{
    if (chaserId == m_mainCueList)
        return;
    m_mainCueList = chaserId;
    if (m_doc != nullptr)
        m_doc->setModified();
    emit mainCueListChanged(m_mainCueList);
}

Chaser *ShowControl::cueList(const QString &list) const
{
    if (m_doc == nullptr)
        return nullptr;

    QList<Chaser *> chasers;
    for (Function *f : m_doc->functionsByType(Function::ChaserType))
        if (Chaser *c = qobject_cast<Chaser *>(f))
            chasers << c;

    if (!list.trimmed().isEmpty())
    {
        for (Chaser *c : chasers)
            if (Chaser::cuesMatch(c->cueListNumber(), list))
                return c;
        return nullptr;
    }
    if (Chaser *c = qobject_cast<Chaser *>(m_doc->function(m_mainCueList)))
        return c;
    return chasers.count() == 1 ? chasers.first() : nullptr;
}

QString ShowControl::listName(const Chaser *chaser) const
{
    if (chaser == nullptr)
        return QString();
    if (chaser->cueListNumber().isEmpty())
        return chaser->name();
    return tr("list %1 (%2)").arg(chaser->cueListNumber(), chaser->name());
}

/*****************************************************************************
 * Commands
 *****************************************************************************/

void ShowControl::go(Chaser *chaser, int step)
{
    // As the VC cue list drives a chaser: the action first, then start it
    // if it isn't running (a stopped chaser starts at the action's step).
    ChaserAction action;
    action.m_action = step < 0 ? ChaserNextStep : ChaserSetStepIndex;
    action.m_stepIndex = qMax(step, 0);
    // A list turned down (its fader on the Virtual Console) stays there: at
    // 1.0 a GO brought the next cue in at full
    action.m_masterIntensity = chaser->getAttributeValue(Function::Intensity);
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    // The Run's own GO: the step it brings may fire a hazard (R1).
    noteRunList();
    chaser->setAction(action, true);

    if (!chaser->isRunning())
        chaser->start(m_doc->masterTimer(), FunctionParent::master());
    else
        claim(chaser);
    noteGo();
}

void ShowControl::noteRunList()
{
    // Before the stamp: the keeper knows the show's lists when the step comes.
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
        rules->refreshRunLists();
}

void ShowControl::noteGo()
{
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
        rules->noteGo();
}

void ShowControl::claim(Chaser *chaser)
{
    /* A GO on a list already running -- from a preview, a Test, or left
       running from Design: the GO is the show now. Started again by the
       GO's own source, which restarts nothing (Function::start()) but
       makes it drive Show-only fixtures (Fixture::ShowOnly). */
    chaser->start(m_doc->masterTimer(), FunctionParent::master());
    if (chaser->isPaused())
        chaser->setPause(false);
    noteGo();
}

void ShowControl::goSubCue(Chaser *chaser, int step, int subCue)
{
    // A jump to a sub-cue: its parent first, if that isn't the one playing
    // (the runner sees to it); a stopped list starts there.
    noteRunList();
    chaser->jumpToSubCue(step, subCue, true);
    if (!chaser->isRunning())
    {
        chaser->start(m_doc->masterTimer(), FunctionParent::master());
        noteGo();
    }
    else
        claim(chaser);
}

int ShowControl::fadeProgress(const Chaser *chaser)
{
    if (chaser == nullptr || !chaser->isRunning())
        return -1;
    ChaserRunnerStep step(chaser->currentRunningStep());
    if (const Chaser *inner = qobject_cast<const Chaser *>(step.m_function))
        if (inner->isRunning())
            step = inner->currentRunningStep();
    if (step.m_function == nullptr || step.m_fadeIn == Function::defaultSpeed() || step.m_fadeIn == 0
        || step.m_elapsed >= step.m_fadeIn)
        return -1;
    return int(100.0 * step.m_elapsed / step.m_fadeIn);
}

QString ShowControl::cueName(const Chaser *chaser, int step, int subCue)
{
    if (chaser == nullptr)
        return QString();
    return subCue < 0 ? chaser->stepCue(step) : chaser->subCue(step, subCue);
}

QString ShowControl::cueTitle(const Chaser *chaser, int step, int subCue)
{
    if (chaser == nullptr || chaser->doc() == nullptr || step < 0)
        return QString();
    const QList<ChaserStep> steps = subCue < 0 ? chaser->steps() : chaser->subCueSteps(step);
    const int index = subCue < 0 ? step : subCue;
    const Function *f = index < steps.count() ? chaser->doc()->function(steps.at(index).fid) : nullptr;
    if (f == nullptr)
        return QString();
    const QString shown = cueName(chaser, step, subCue);
    const QString name = f->name();
    // A sub-cue's Collection made before 0.7 is "4.2-Stomp".
    for (const QString &cue : { shown, ShowTree::plainCueNumber(shown) })
        if (!cue.isEmpty() && name.length() > cue.length() + 1 && name.startsWith(cue)
                && (name.at(cue.length()) == QLatin1Char('-') || name.at(cue.length()) == QLatin1Char(' ')))
            return name.mid(cue.length() + 1).trimmed();
    return name;
}

int ShowControl::standbyStep(const Chaser *chaser) const
{
    if (chaser == nullptr)
        return -1;
    const int place = standbyPlace(chaser).step;
    if (place >= 0)
        return place;
    if (chaser->isRunning())
        return chaser->computeNextStep(chaser->currentStepIndex());
    return chaser->firstPlayableStep();
}

int ShowControl::standbySubCue(const Chaser *chaser) const
{
    if (chaser == nullptr)
        return -1;
    const Standby place = standbyPlace(chaser);
    if (place.step < 0 || place.subCue < 0 || place.subCue >= chaser->subCueCount(place.step))
        return -1;
    return place.subCue;
}

bool ShowControl::inShow() const
{
    return m_doc != nullptr && m_doc->mode() == Doc::Operate && !m_doc->isRehearsalMode();
}

ShowControl::Standby ShowControl::stoppedPlace(quint32 chaserId) const
{
    if (!inShow() && m_workAt.contains(chaserId))
        return m_workAt.value(chaserId);
    return m_stoppedAt.value(chaserId);
}

ShowControl::Standby ShowControl::standbyPlace(const Chaser *chaser) const
{
    const auto valid = [chaser](const Standby &s) { return s.step >= 0 && s.step < chaser->stepsCount(); };
    const Standby loaded = m_loaded.value(chaser->id());
    if (valid(loaded))
        return loaded;
    if (!chaser->isRunning())
    {
        const Standby place = stoppedPlace(chaser->id());
        if (valid(place))
            return place;
    }
    return Standby();
}

void ShowControl::keepPlace(const Chaser *chaser)
{
    const int step = chaser->currentStepIndex();
    if (step < 0 || step >= chaser->stepsCount())
        return;
    // A chase of sub-cues starts again with its cue; one on Sub GO, where it was.
    const Standby place { step, chaser->isSubGoStep(step) ? chaser->currentSubCueIndex() : -1 };
    if (inShow())
        m_stoppedAt.insert(chaser->id(), place);
    // Design: a cue picked since the last GO is the later word.
    else if (!m_workAt.contains(chaser->id()))
        m_workAt.insert(chaser->id(), place);
}

void ShowControl::keepPlaces()
{
    if (m_doc == nullptr || inShow())
        return;
    for (Function *f : m_doc->functionsByType(Function::ChaserType))
        if (const Chaser *c = qobject_cast<const Chaser *>(f))
            if (c->isRunning())
                keepPlace(c);
}

void ShowControl::noteFadedAndStopped()
{
    holdTimecode(UINT_MAX);
    emit cueListStopped(UINT_MAX);
}

void ShowControl::holdTimecode(quint32 chaserId)
{
    {
        QMutexLocker lock(&m_waitsMutex);
        const auto it = m_timecodeWaits.constFind(chaserId);
        // The show's own stop is the later word over one made at work.
        const bool atWork = !inShow() && (it == m_timecodeWaits.constEnd() || it.value());
        if (it != m_timecodeWaits.constEnd() && it.value() == atWork)
            return;
        m_timecodeWaits.insert(chaserId, atWork);
    }
    emit timecodeWaitsChanged();
}

bool ShowControl::timecodeWaits(quint32 chaserId) const
{
    QMutexLocker lock(&m_waitsMutex);
    return m_timecodeWaits.contains(UINT_MAX) || (chaserId != UINT_MAX && m_timecodeWaits.contains(chaserId));
}

void ShowControl::letTimecodePlay(quint32 chaserId)
{
    {
        QMutexLocker lock(&m_waitsMutex);
        bool freed = m_timecodeWaits.remove(UINT_MAX);
        if (chaserId != UINT_MAX)
            freed = m_timecodeWaits.remove(chaserId) || freed;
        if (!freed)
            return;
    }
    emit timecodeWaitsChanged();
}

QString ShowControl::letGoFinished(const Chaser *starting)
{
    const ShowTreeController *st = m_doc->showTree();
    const quint32 production = st != nullptr ? st->productionOfChaser(starting->id()) : UINT_MAX;
    if (production == UINT_MAX)
        return QString();
    QList<Chaser *> finished;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            Chaser *c = l.looks || l.isSubCues() ? nullptr : qobject_cast<Chaser *>(m_doc->function(l.chaser));
            if (c == nullptr || !c->isRunning())
                continue;
            if (p.id == production)
                return QString();       // it is under way: this is not its first GO
            // Another cue to go to, or a sub-cue a Sub GO would play: not over.
            const int step = c->currentStepIndex();
            if (standbyStep(c) < 0 && !(c->isSubGoStep(step) && c->nextSubCueIndex() >= 0))
                finished << c;
        }
    QStringList names;
    for (Chaser *c : finished)
    {
        // Over, not stopped part-way: its own next GO starts it from the top.
        forgetPlace(c->id());
        c->stop(FunctionParent::master());
        emit cueListStopped(c->id());
        names << listName(c);
    }
    return names.join(QStringLiteral(", "));
}

void ShowControl::pickPlace(quint32 chaserId, int step, int subCue)
{
    if (m_doc == nullptr || m_doc->mode() == Doc::Operate || step < 0)
        return;
    // Stopped, the later word wins over a LOAD; playing, the standby stays.
    const Function *f = m_doc->function(chaserId);
    if (f == nullptr || !f->isRunning())
        m_loaded.remove(chaserId);
    m_workAt.insert(chaserId, Standby{ step, subCue });
}

void ShowControl::forgetPlace(quint32 chaserId)
{
    m_stoppedAt.remove(chaserId);
    m_workAt.remove(chaserId);
}

QString ShowControl::routeName(Route route)
{
    switch (route)
    {
        case RouteKey:        return QStringLiteral("key");
        case RouteRunTab:     return QStringLiteral("Run tab");
        case RouteVcRunner:   return QStringLiteral("VC Cue Runner");
        case RoutePad:        return QStringLiteral("pad");
        case RouteVcCueList:  return QStringLiteral("VC Cue List");
        case RouteControlMap: return QStringLiteral("Control Map");
        case RouteFocusCall:  return QStringLiteral("focus call");
        case RouteOsc:        return QStringLiteral("OSC");
        case RouteMsc:        return QStringLiteral("MSC");
        case RouteWeb:        return QStringLiteral("web");
        case RouteTimecode:   return QStringLiteral("timecode");
        case RouteOther:      break;
    }
    return QStringLiteral("other");
}

namespace
{
/* The route of the run() under way on this thread: execute() stamps the
   guard's window with it (RouteOther: execute() called on its own). */
thread_local ShowControl::Route t_runRoute = ShowControl::RouteOther;

struct RouteScope
{
    explicit RouteScope(ShowControl::Route route) : m_was(t_runRoute) { t_runRoute = route; }
    ~RouteScope() { t_runRoute = m_was; }
    ShowControl::Route m_was;
};
} // namespace

bool ShowControl::run(const Request &request, Route route)
{
    if (refusedWhileOpening(request))
        return false;

    const QScopedValueRollback<bool> momentary(m_subGoMomentary, request.held && subGoReleases(route));
    /* Rehearse: a GO is scored, not sent (setRehearse()); the clock's own
       GOs are parked. ALL OFF is never its to take. */
    if (request.command != AllOff)
    {
        std::shared_ptr<const Rehearse> rehearse;
        {
            QMutexLocker locker(&m_rehearseLock);
            rehearse = m_rehearse;
        }
        if (rehearse && (*rehearse)(request, route))
            return true;
    }

    /* The double-GO guard (the rules are at run() in the header): before
       anything else, so a held command reaches no handler, no preview hold
       and no runner. */
    if (holdIfGuarded(request, route) || holdAtLastCue(request, route))
        return false;

    /* The one way in (docs/design/RUN_COMMANDS.md). The handler is the UI's
       (notices, the preview hold it reports): only on this object's thread.
       Off it -- a command arriving on a plugin's thread -- execute() alone,
       whose aboutToTakeStage() still holds the previews, queued. */
    const RouteScope scope(route);
    if (m_runHandler && QThread::currentThread() == thread())
        return m_runHandler(request, route);
    return execute(request);
}

void ShowControl::setRehearse(const Rehearse &rehearse, bool sendsOut)
{
    std::shared_ptr<const Rehearse> next;
    if (rehearse)
        next = std::make_shared<const Rehearse>(rehearse);
    QMutexLocker locker(&m_rehearseLock);
    m_rehearse.swap(next);
    m_rehearseSends = bool(m_rehearse) && sendsOut;
}

bool ShowControl::rehearsalHoldsOut() const
{
    QMutexLocker locker(&m_rehearseLock);
    return bool(m_rehearse) && !m_rehearseSends;
}

bool ShowControl::rehearsing() const
{
    QMutexLocker locker(&m_rehearseLock);
    return bool(m_rehearse);
}

bool ShowControl::allOff(Route route)
{
    Request r;
    r.command = AllOff;
    return run(r, route);
}

bool ShowControl::refusedWhileOpening(const Request &request)
{
    // ALL OFF is never refused.
    if (m_doc == nullptr || request.command == AllOff || m_doc->loadStatus() != Doc::Loading)
        return false;
    const QString line = tr("%1: the show is still opening").arg(commandName(request.command));
    emit commandHandled(line, false);
    emit commandFrom(m_source, m_sourceUniverse, line, false);
    return true;
}

/*****************************************************************************
 * The double-GO guard
 *****************************************************************************/

bool ShowControl::holdIfGuarded(const Request &request, Route route)
{
    QString held;
    quint32 heldList = UINT_MAX;
    if (!holds(request, route, &held, &heldList))
        return false;
    emit commandHandled(held, false);
    emit commandFrom(m_source, m_sourceUniverse, held, false);
    emit commandHeld(held, heldList, route);
    return true;
}

bool ShowControl::holdAtLastCue(const Request &request, Route route)
{
    if (request.command != Go || !request.cue.isEmpty() || m_doc == nullptr)
        return false;
    const Chaser *chaser = request.chaser != UINT_MAX ? qobject_cast<const Chaser *>(m_doc->function(request.chaser))
                                                      : cueList(request.list);
    // A cue to go to: a next one, a loaded one, or round again (Loop, a link).
    if (chaser == nullptr || !chaser->isRunning() || standbyStep(chaser) >= 0)
        return false;
    const QString held = tr("GO held: this is the last cue");
    {
        QMutexLocker lock(&m_guardMutex);
        m_heldText = held;
        m_heldAt = guardNow();
    }
    emit commandHandled(held, false);
    emit commandFrom(m_source, m_sourceUniverse, held, false);
    emit commandHeld(held, chaser->id(), route);
    return true;
}

bool ShowControl::admitDirect(quint32 chaserId, Command command, Route route)
{
    Request r;
    r.command = command;
    r.chaser = chaserId;
    if (holdIfGuarded(r, route))
        return false;
    const RouteScope scope(route);
    markTaken(chaserId, command);
    if (command == Go)
        letTimecodePlay(chaserId);
    return true;
}

int ShowControl::goGuardMs() const
{
    QMutexLocker lock(&m_guardMutex);
    return guardMs();
}

void ShowControl::setGoGuardMs(int ms)
{
    QMutexLocker lock(&m_guardMutex);
    m_goGuardMs = qBound(0, ms, maxGoGuardMs());
    guardChanged();
}

void ShowControl::setShowGoGuardMs(int ms)
{
    QMutexLocker lock(&m_guardMutex);
    m_showGoGuardMs = qBound(0, ms, maxGoGuardMs());
    m_goGuardFromComputer = false;
    guardChanged();
}

void ShowControl::setGoGuardFromComputer(bool on)
{
    QMutexLocker lock(&m_guardMutex);
    m_goGuardFromComputer = on;
}

bool ShowControl::goGuardFromComputer() const
{
    QMutexLocker lock(&m_guardMutex);
    return m_goGuardFromComputer;
}

void ShowControl::guardChanged()
{
    if (guardMs() > 0)
        return;
    m_guardMarks.clear();
    m_goPresses.clear();
}

void ShowControl::setGuardClock(const GuardClock &clock)
{
    QMutexLocker lock(&m_guardMutex);
    m_guardClock = clock;
    m_guardMarks.clear();
    m_goPresses.clear();
    m_heldAt = -1;
    m_heldText.clear();
}

qint64 ShowControl::guardNow() const
{
    return m_guardClock ? m_guardClock() : m_guardElapsed.elapsed();
}

QString ShowControl::sourceName(Route route)
{
    switch (route)
    {
        case RouteKey:
        case RouteRunTab:     return tr("Laptop");
        case RoutePad:        return tr("Pad");
        case RouteWeb:        return tr("Phone");
        case RouteVcRunner:   return tr("Cue Runner");
        case RouteVcCueList:  return tr("VC Cue List");
        case RouteControlMap: return tr("Control Map");
        case RouteFocusCall:  return tr("Focus call");
        case RouteOsc:        return tr("OSC");
        case RouteMsc:        return tr("MSC");
        case RouteTimecode:   return tr("Timecode");
        case RouteOther:      break;
    }
    return tr("Another source");
}

QString ShowControl::heldText(Command held, Command taken, Route takenBy, qint64 agoMs,
                              const QString &startingCue)
{
    // Tenths of a second; never "0.0 s", which reads as no time at all.
    const QString ago = QString::number(qMax<qint64>(agoMs, 100) / 1000.0, 'f', 1);
    // Rule 1: a GO held while the cue the GO before started is starting.
    if (held == taken && !startingCue.isEmpty())
        return tr("Second %1 held: cue %2 still starting (%3's %4)")
            .arg(commandName(held), startingCue, sourceName(takenBy), commandName(taken));
    if (held == taken)
        return tr("Second %1 held: %2's %3 took it %4 s ago")
            .arg(commandName(held), sourceName(takenBy), commandName(taken), ago);
    return tr("%1 held: %2's %3 took it %4 s ago")
        .arg(commandName(held), sourceName(takenBy), commandName(taken), ago);
}

QString ShowControl::heldNotice() const
{
    QMutexLocker lock(&m_guardMutex);
    if (m_heldAt < 0 || guardNow() - m_heldAt >= heldNoticeMs())
        return QString();
    return m_heldText;
}

bool ShowControl::holds(const Request &request, Route route, QString *text, quint32 *chaserId)
{
    // Rule 3: only the five; ALL OFF never. The clock's own GOs never (decided).
    if (!isGuarded(request.command) || route == RouteTimecode || m_doc == nullptr)
        return false;
    {
        QMutexLocker lock(&m_guardMutex);
        // A GO is counted even with no window open (rule 7).
        if (guardMs() <= 0 || (m_guardMarks.isEmpty() && request.command != Go))
            return false;
    }
    // Rule 4: the list it is for, as execute() finds it.
    const Chaser *chaser = request.chaser != UINT_MAX ? qobject_cast<const Chaser *>(m_doc->function(request.chaser))
                                                      : cueList(request.list);
    if (chaser == nullptr)
        return false;
    // Rule 1: where the list stands, read before the guard's lock.
    const bool running = chaser->isRunning();
    const int playing = running ? chaser->currentStepIndex() : -1;
    // Rule 7: a GO now has no cue to play, it would end the list.
    const bool atEnd = running && request.command == Go && standbyStep(chaser) < 0;

    QMutexLocker lock(&m_guardMutex);
    const qint64 now = guardNow();
    /* Rule 7: the plain GOs pressed in a row on this list by this source. A
       repeat too close to be a finger (a switch's bounce) is not a press. */
    GoPresses *presses = nullptr;
    bool pressed = false;
    if (request.command == Go && request.cue.isEmpty())
    {
        presses = &m_goPresses[chaser->id()][int(route)];
        const qint64 gap = now - presses->at;
        if (presses->count == 0 || gap < 0 || gap > catchUpGapMs())
            *presses = GoPresses();
        pressed = presses->count == 0 || gap >= pressMs();
        if (pressed)
        {
            presses->at = now;
            ++presses->count;
        }
    }
    const auto it = m_guardMarks.constFind(chaser->id());
    if (it == m_guardMarks.constEnd())
        return false;
    const qint64 ago = now - it->at;
    /* Rule 7: pressing on never runs off the end of the list, however long
       since the last cue's GO -- nor starts it again, when the GO before
       (it played no cue) ended it. Fast lets the one GO after it by. */
    if (presses != nullptr && it->command == Go
            && presses->count >= (it->fast ? catchUpPresses() : 2)
            && (atEnd || (!running && it->step < 0)))
    {
        m_heldText = atEnd ? tr("GO held: this is the last cue") : tr("GO held: the list has ended");
        m_heldAt = now;
        *text = m_heldText;
        *chaserId = chaser->id();
        return true;
    }
    // Capped at the setting, whatever the pair (rules 1 and 3).
    if (ago < 0 || ago >= guardMs())
        return false;
    QString starting;
    if (request.command == Go && it->command == Go)
    {
        /* Rule 1 (Q328): a GO after a GO waits only for the cue that GO
           started to have begun -- its runner on it (a wait before its fade
           counts as begun) and goBegunMs() gone; after a Fast cue, not at
           all. A direct step (no step known) has begun once it ran. Begun:
           the runner is on that cue -- or has left the one it was on (an
           auto-follow already past it). */
        if (it->fast)
            return false;
        const bool begun = it->step < 0
                           || (running && playing >= 0 && (playing == it->step || playing != it->from));
        if (begun && ago >= goBegunMs())
            return false;
        /* Rule 7: one press was held and they pressed again: they mean it.
           Not before the cue has begun: the runner has one GO waiting at a
           time, so this one would take its place, not follow it. */
        if (begun && pressed && presses->held && presses->count >= catchUpPresses())
            return false;
        if (pressed)
            presses->held = true;
        if (it->step >= 0)
            starting = it->cue.isEmpty() ? QString::number(it->step + 1) : it->cue;
    }
    // Held; the window stays where it was.
    m_heldText = heldText(request.command, it->command, it->route, ago, starting);
    m_heldAt = now;
    *text = m_heldText;
    *chaserId = chaser->id();
    return true;
}

void ShowControl::markTaken(quint32 chaserId, Command command, int step, int from, bool fast,
                            const QString &cue)
{
    const Route route = t_runRoute;
    QMutexLocker lock(&m_guardMutex);
    if (command == AllOff)
    {
        // The emergency stop: whatever comes next is a fresh start.
        m_guardMarks.clear();
        m_goPresses.clear();
        // "STOP held" beside a stage that has stopped would be wrong.
        m_heldAt = -1;
        m_heldText.clear();
        return;
    }
    if (!isGuarded(command) || route == RouteTimecode || guardMs() <= 0 || chaserId == UINT_MAX)
        return;
    // Rule 7: a Back or a Stop ends anyone's catching up.
    if (command != Go)
        m_goPresses.remove(chaserId);
    GuardMark mark;
    mark.at = guardNow();
    mark.route = route;
    mark.command = command;
    if (command == Go)
    {
        mark.step = step;
        mark.from = from;
        mark.fast = fast;
        mark.cue = cue;
    }
    m_guardMarks.insert(chaserId, mark);
}

bool ShowControl::isTreeGoList(quint32 chaserId) const
{
    // productionOfChaser() already leaves out Looks lists and sub-cues.
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    return st != nullptr && st->productionOfChaser(chaserId) != ShowTree::invalidId();
}

bool ShowControl::wouldTakeStage(const Request &request) const
{
    if (m_doc == nullptr || !takesStage(request.command))
        return false;
    const Chaser *chaser = request.chaser != UINT_MAX ? qobject_cast<const Chaser *>(m_doc->function(request.chaser))
                                                      : cueList(request.list);
    if (chaser == nullptr)
        return false;
    // As execute(): Sub GO / Sub Back take no cue; a named cue must be there.
    if (request.command == SubGo || request.command == SubBack || request.cue.isEmpty())
        return true;
    int step = -1, sub = -1;
    return chaser->findCueOrSubCue(request.cue, &step, &sub);
}

bool ShowControl::execute(const Request &request)
{
    // Sub GO / Sub Back take no cue: they step through the cue playing.
    const bool subStep = request.command == SubGo || request.command == SubBack;
    const QString cue = subStep ? QString() : request.cue;
    QString what = commandName(request.command);
    if (!cue.isEmpty())
        what += tr(" cue %1").arg(cue);
    quint32 listId = UINT_MAX;          // the list it acts on, once found
    // A GO's cue, for the guard (rule 1): the step it started, Fast, its name.
    int goStep = -1;
    int goFrom = -1;
    bool goFast = false;
    QString goCue;
    QString letGo;                      // the finished lists it let go of

    auto finish = [&](bool done, const QString &how) {
        // Carried out: the double-GO guard's window opens on its list.
        if (done)
            markTaken(listId, request.command, goStep, goFrom, goFast, goCue);
        const QString line = how.isEmpty() ? what : what + QStringLiteral(" — ") + how;
        emit commandHandled(line, done);
        emit commandFrom(m_source, m_sourceUniverse, line, done);
        return done;
    };

    if (m_doc == nullptr || refusedWhileOpening(request))
        return false;

    if (request.command == AllOff)
    {
        // Every running function, stopped on the next tick -- not
        // MasterTimer::stopAllFunctions(), which waits for the timer
        // thread, here on the thread a command arrives on.
        keepPlaces();
        holdTimecode(UINT_MAX);         // nothing it plays comes back by itself
        m_loaded.clear();
        /* Operate: the emergency stop starts afresh; the Run tab offers the
           cue it stopped. */
        if (inShow())
            m_stoppedAt.clear();
        /* The hits Sub GO started stop with everything. Those lists are the
           main thread's (subGoHit() queues itself there): an ALL OFF from
           OSC or MSC arrives on the plugin's thread, so it clears them there
           too, not under the main thread's feet. */
        if (QThread::currentThread() == thread())
            clearSubGoHits();
        else
            QMetaObject::invokeMethod(this, [this]() { clearSubGoHits(); }, Qt::QueuedConnection);
        /* Show only (OutputRuleKeeper, E1-E7): a new session, every function
           stopped (queued ones too), lasers, fog and flame cut at once. */
        if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
            rules->emergencyStop();
        else
            for (Function *f : m_doc->functions())
                if (f->isRunning())
                    f->stop(FunctionParent::master());
        emit cueListStopped(UINT_MAX);
        return finish(true, tr("everything stopped"));
    }

    Chaser *chaser = request.chaser != UINT_MAX ? qobject_cast<Chaser *>(m_doc->function(request.chaser))
                                                : cueList(request.list);
    if (chaser == nullptr)
    {
        if (!request.list.isEmpty())
            return finish(false, tr("no cue list %1").arg(request.list));
        return finish(false, tr("no main cue list (mark one in its chaser)"));
    }
    const QString name = listName(chaser);
    listId = chaser->id();

    // A cue by number: a main cue -- one numbered "4.2" wins -- else a
    // sub-cue, "4.2" being sub-cue 4.S2 (or one numbered so).
    int step = -1;
    int sub = -1;
    if (!cue.isEmpty())
    {
        if (!chaser->findCueOrSubCue(cue, &step, &sub))
            return finish(false, tr("no such cue in %1").arg(name));
        // Asked for as "4.2": said as it is shown.
        if (sub >= 0)
            what = commandName(request.command) + tr(" cue %1").arg(cueName(chaser, step, sub));
    }

    // What runs takes the stage from the previews first (RC8).
    if (takesStage(request.command))
        emit aboutToTakeStage(m_source);

    int sentStep = -1;
    switch (request.command)
    {
        case Go:
            if (step < 0)
            {
                // The cue on standby; else the next one -- from stopped,
                // the cue it stopped on, else the first.
                step = standbyPlace(chaser).step;
                sub = standbySubCue(chaser);
                if (step < 0 && !chaser->isRunning())
                {
                    step = chaser->firstPlayableStep();
                    if (step < 0)
                        return finish(false, tr("every cue in %1 is skipped").arg(name));
                }
            }
            // The cue this GO plays, found before it acts (a GO on a running
            // list plays the next).
            sentStep = step >= 0 ? step : standbyStep(chaser);
            // A hand's: what timecode plays may go on from here.
            if (t_runRoute != RouteTimecode)
                letTimecodePlay(chaser->id());
            letGo = letGoFinished(chaser);
            m_loaded.remove(chaser->id());
            forgetPlace(chaser->id());
            if (sentStep >= 0)
            {
                // From a deleted cue held until GO: from no cue of the list.
                const bool fromCue = chaser->isRunning() && !chaser->holdsRemovedStep();
                emit cueTaken(Go, chaser->id(), fromCue ? chaser->currentStepIndex() : -1,
                              fromCue ? chaser->currentSubCueIndex() : -1, sentStep, sub);
            }
            if (sentStep >= 0)
            {
                goStep = sentStep;
                goFrom = chaser->isRunning() ? chaser->currentStepIndex() : -1;
                goFast = chaser->isStepFast(sentStep);
                goCue = cueName(chaser, sentStep, -1);
            }
            if (sub >= 0)
                goSubCue(chaser, step, sub);
            else
                go(chaser, step);
            // On to QLab and the like -- only a command from this console:
            // one that came in by OSC or MSC is not echoed back. A sub-cue
            // goes as "4.2": other gear's numbers are digits and dots.
            if (m_source == Local && sentStep >= 0)
                sendOut(chaser, sentStep, ShowTree::plainCueNumber(cueName(chaser, sentStep, sub)));
            if (step >= 0 && cue.isEmpty())
                what += tr(" cue %1").arg(cueName(chaser, step, sub));
            // A skipped cue named: played, as asked (GO alone passes over it).
            else if (!cue.isEmpty() && sub < 0 && chaser->isStepSkipped(step))
                what += tr(" (skipped: played as named)");
            return finish(true, letGo.isEmpty() ? name : tr("%1; %2 was on its last cue and lets go").arg(name, letGo));

        case Load:
            if (step < 0)
                return finish(false, tr("LOAD needs a cue"));
            m_loaded.insert(chaser->id(), Standby{ step, sub, !inShow() });
            return finish(true, name);

        case Stop:
            if (!chaser->isRunning())
                return finish(false, tr("%1 isn't playing").arg(name));
            if (step >= 0 && (step != chaser->currentStepIndex()
                              || (sub >= 0 && sub != chaser->currentSubCueIndex())))
                return finish(false, tr("cue %1 isn't the one playing").arg(cue));
            keepPlace(chaser);          // stops in place: GO brings this cue back
            holdTimecode(chaser->id()); // and only a GO by hand: timecode waits
            chaser->stop(FunctionParent::master());
            emit cueListStopped(chaser->id());
            return finish(true, name);

        case ToStart:
        {
            const int first = chaser->firstPlayableStep();
            if (first < 0)
                return finish(false, tr("every cue in %1 is skipped").arg(name));
            forgetPlace(chaser->id());
            // Playing: it plays on, the first cue waits for GO.
            if (chaser->isRunning())
                m_loaded.insert(chaser->id(), Standby{ first, -1 });
            else
                m_loaded.remove(chaser->id());
            emit wentToStart(chaser->id());
            return finish(true, tr("cue %1 is next").arg(cueName(chaser, first, -1)));
        }

        case Pause:
            if (!chaser->isRunning())
                return finish(false, tr("%1 isn't playing").arg(name));
            chaser->setPause(true);
            return finish(true, name);

        case Resume:
            if (!chaser->isRunning() || !chaser->isPaused())
                return finish(false, tr("%1 isn't paused").arg(name));
            claim(chaser);
            return finish(true, name);

        case Back:
        {
            if (!chaser->isRunning())
                return finish(false, tr("%1 isn't playing").arg(name));
            ChaserAction action;
            action.m_action = ChaserPreviousStep;
            action.m_stepIndex = 0;
            action.m_masterIntensity = chaser->getAttributeValue(Function::Intensity);
            action.m_stepIntensity = 1.0;
            action.m_fadeMode = Chaser::FromFunction;
            {
                // The step before, passing over the skipped ones (a
                // Backward list's "before" is the step after).
                const int from = chaser->currentStepIndex();
                const int count = chaser->stepsCount();
                const int dir = chaser->direction() == Function::Backward ? 1 : -1;
                auto playable = [&](int i) {
                    while (i >= 0 && i < count && chaser->isStepSkipped(i))
                        i += dir;
                    return i >= 0 && i < count ? i : -1;
                };
                /* A deleted cue held until GO: the list stands on the cue
                   before it (the runner plays that one); none, it stays. */
                const bool held = chaser->holdsRemovedStep();
                int to = held ? from : chaser->cameFrom() >= 0 ? chaser->cameFrom() : playable(from + dir);
                if (held && to < 0)
                    return finish(true, tr("the deleted cue was the first: it stays until GO"));
                if (to < 0 && from >= 0 && chaser->runOrder() == Function::SingleShot)
                {
                    /* Back on the first cue played: there is none before it.
                       The cue stays on stage and the list plays on (the
                       runner does the same for every other route); nothing
                       is taken, so nothing is logged as a cue change. */
                    return finish(true, tr("cue %1 is the first: it stays")
                                            .arg(cueName(chaser, from, -1)));
                }
                if (to < 0 && chaser->runOrder() == Function::Loop)
                    to = playable(dir < 0 ? count - 1 : 0);   // round to the last
                to = chaser->waitingStepFrom(to);             // past those that follow on
                emit cueTaken(Back, chaser->id(), held ? -1 : from, held ? -1 : chaser->currentSubCueIndex(),
                              to < 0 ? from : to, -1);
            }
            // A Back never fires a one-shot again (board Q350): each is
            // held where it is until the next GO (Chaser::setAction()).
            noteRunList();
            chaser->setAction(action, true);
            claim(chaser);
            m_loaded.remove(chaser->id());
            return finish(true, name);
        }

        case Reset:
            m_loaded.remove(chaser->id());
            forgetPlace(chaser->id());
            if (chaser->isRunning())
                chaser->stop(FunctionParent::master());
            emit cueListStopped(chaser->id());
            return finish(true, name);

        case SubGo:
        case SubBack:
        {
            if (!chaser->isRunning())
                return finish(false, tr("%1 isn't playing").arg(name));
            const int current = chaser->currentStepIndex();
            const QString parent = chaser->stepCue(current);
            if (!chaser->isSubGoStep(current))
            {
                /* No sub-cues: Sub GO fires the hits armed for this cue (the
                   one control, used as the cue needs it). Sub Back never does. */
                if (request.command == SubGo)
                {
                    const Route route = t_runRoute;
                    if (QThread::currentThread() != thread())
                    {
                        /* A command off this object's thread (OSC, MSC, a
                           plugin's): a hit is the Show Tree's and starts
                           functions, both only here. Queued; its outcome is
                           said (commandHandled) once it has run. */
                        const QPointer<Chaser> ch(chaser);
                        const Source source = m_source;
                        const quint32 universe = m_sourceUniverse;
                        const quint32 list = listId;
                        QMetaObject::invokeMethod(this, [this, ch, parent, route, source, universe, list]() {
                            if (ch.isNull())
                                return;
                            const RouteScope scope(route);
                            QString line;
                            const bool fired = subGoHitOutcome(ch, parent, route, &line);
                            if (fired)
                            {
                                markTaken(list, SubGo);
                                // Queued: the Control Map no longer listens, so said here for every route.
                                emit subGoSaid(line);
                            }
                            emit commandHandled(line, fired);
                            emit commandFrom(source, universe, line, fired);
                        }, Qt::QueuedConnection);
                        return true;
                    }
                    QString line;
                    const bool fired = subGoHitOutcome(chaser, parent, route, &line);
                    what = line;
                    if (fired && route != RouteControlMap)
                        emit subGoSaid(line);
                    return finish(fired, QString());
                }
                return finish(false, tr("cue %1 has no sub-cues on Sub GO").arg(parent));
            }
            // Not yet started (GO into the cue this very moment): the
            // runner steps it once it has, so there's nothing to check.
            // On the cue's own look (0.7: GO plays it by itself), Sub GO
            // plays the first sub-cue and Sub Back has nowhere to go.
            const bool ownLook = chaser->isOnCueOwnLook();
            if (chaser->currentSubCueIndex() >= 0 || ownLook)
            {
                const int target = request.command == SubGo ? chaser->nextSubCueIndex()
                                                            : chaser->previousSubCueIndex();
                if (target < 0 && request.command == SubBack && !ownLook && chaser->canSubBack())
                    what += tr(" cue %1").arg(parent);     // back to the cue's own look
                else if (target < 0)
                    return finish(false, request.command == SubGo
                                         ? tr("end of %1").arg(parent)
                                         : ownLook ? tr("%1 is on its own look").arg(parent)
                                                   : tr("%1 is at its first sub-cue").arg(parent));
                else
                    what += tr(" cue %1").arg(chaser->subCue(current, target));
            }
            noteRunList();
            if (request.command == SubGo)
                chaser->subGo(true);
            else
                chaser->subBack(true);
            claim(chaser);
            return finish(true, name);
        }

        case AllOff:
            break;
    }
    return false;
}

bool ShowControl::hitIsFlash(quint32 hitId) const
{
    if (m_hitFlashOf && m_hitFlashOf(hitId))
        return true;
    // A Control Map trigger on the hit, held as Momentary: a Flash.
    if (const ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr)
        for (const ControlMap::Binding &b : cm->bindings())
            if (b.target.type == ControlMap::HitTarget && b.target.id == hitId && b.mode == ControlMap::Momentary)
                return true;
    return false;
}

QList<quint32> ShowControl::subGoHitsNow(const Chaser *chaser, bool chosenOnly) const
{
    QList<quint32> hits;
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    if (st == nullptr || chaser == nullptr || !chaser->isRunning()
        || chaser->isSubGoStep(chaser->currentStepIndex()))
        return hits;
    quint32 listId = ShowTree::invalidId();
    if (st->productionOfChaser(chaser->id(), &listId) == ShowTree::invalidId())
        return hits;
    const quint32 cueId = st->runningCue(listId);
    if (cueId == ShowTree::invalidId())
        return hits;
    // Only the hits armed at this cue, and only while it is live.
    for (quint32 h : chosenOnly ? st->subGoChosenHits(cueId) : st->subGoHits(cueId))
        if (st->isHitArmed(h))
            hits << h;
    return hits;
}

bool ShowControl::subGoHitOutcome(Chaser *chaser, const QString &cue, Route route, QString *line)
{
    QString how;
    const bool fired = subGoHit(chaser, cue, route, &how);
    if (fired)
        *line = how;
    else
        *line = commandName(SubGo) + QStringLiteral(" — ")
              + (how.isEmpty() ? tr("cue %1 has no sub-cues and no hits on Sub GO").arg(cue) : how);
    return fired;
}

bool ShowControl::subGoReleases(Route route)
{
    return route == RouteControlMap || route == RouteRunTab;
}

bool ShowControl::subGoHit(Chaser *chaser, const QString &cue, Route route, QString *line)
{
    ShowTreeController *st = m_doc->showTree();
    const QList<quint32> hits = subGoHitsNow(chaser);
    if (st == nullptr)
        return false;
    if (hits.isEmpty())
    {
        // Hits there, but none ticked for Sub GO on the cue's page.
        if (!subGoHitsNow(chaser, false).isEmpty())
            *line = tr("cue %1 has no hits chosen for Sub GO").arg(cue);
        return false;
    }
    quint32 listId = ShowTree::invalidId();
    st->productionOfChaser(chaser->id(), &listId);
    const quint32 cueId = st->runningCue(listId);
    // Like every hit: it fires in Operate only.
    if (m_doc->mode() != Doc::Operate)
    {
        *line = tr("cue %1 has no sub-cues; its hits fire in Operate").arg(cue);
        return false;
    }
    if (m_subGoCue != cueId || m_subGoList != listId)
    {
        m_subGoCue = cueId;
        m_subGoList = listId;
        m_subGoTurn = 0;
    }
    const int at = m_subGoTurn % hits.count();
    const quint32 hit = hits.at(at);
    Function *f = m_doc->function(st->lookFunction(hit));
    const QString name = st->hitName(hit);
    if (f == nullptr)
    {
        *line = tr("hit %1 has nothing to play").arg(name);
        return false;
    }
    watchHitPlaces();
    const QString of = hits.count() > 1 ? tr(" (%1 of %2)").arg(at + 1).arg(hits.count()) : QString();
    /* A Flash plays while the control is held: only from a control that
       says when it is let go (a board's key, the Run tab's button). From any
       other (⌥⌘↩, the pad, a VC cue list, the web page, OSC) nothing would
       ever let it go, so it plays as a Toggle there. */
    const bool flash = (hitIsFlash(hit) || m_subGoMomentary) && subGoReleases(route);
    if (f->isRunning() && flash)
    {
        // Held on already (another control holds it): this press does nothing.
        *line = tr("hit %1 is already held on").arg(name);
        return false;
    }
    if (f->isRunning())
    {
        // A Toggle hit that is on: this press turns it off (its fade out).
        f->stop(FunctionParent::master());
        m_endWithPlace.remove(hit);
        if (hits.count() > 1)
            ++m_subGoTurn;
        *line = tr("Sub GO: hit %1 off%2").arg(name, of);
        return true;
    }
    f->start(m_doc->masterTimer(), FunctionParent::master());
    letGoWithItsPlace(hit);
    if (flash)
        m_subGoHeld.append(qMakePair(hit, route));
    // Held, any hit stays up past its own time, until the control's release.
    if (subGoReleases(route))
        st->holdHit(hit, QStringLiteral("subgo:%1").arg(int(route)));
    // One hit: each press acts on it; several: the next press takes the next.
    if (hits.count() > 1)
        ++m_subGoTurn;
    *line = tr("Sub GO: hit %1%2").arg(name, of);
    return true;
}

bool ShowControl::subGoRelease(Route route)
{
    if (m_doc != nullptr && m_doc->showTree() != nullptr)
        m_doc->showTree()->letHits(QStringLiteral("subgo:%1").arg(int(route)));
    // The last Flash this route's control holds (each held one lets go on its own release).
    int at = -1;
    for (int i = m_subGoHeld.size() - 1; i >= 0 && at < 0; --i)
        if (m_subGoHeld.at(i).second == route)
            at = i;
    if (at < 0)
        return false;
    const quint32 hit = m_subGoHeld.takeAt(at).first;
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    Function *f = st == nullptr ? nullptr : m_doc->function(st->lookFunction(hit));
    m_endWithPlace.remove(hit);
    if (f == nullptr || !f->isRunning())
        return false;
    // It plays out (its Hold), then ends by itself; a hazard's stops now.
    if (!st->hitPlaysOut(f->id()))
        f->stop(FunctionParent::master());
    // A board key's release is said by the Control Map (ControlMap::fired).
    if (route != RouteControlMap)
        emit subGoSaid(tr("Sub GO: let go"));
    return true;
}

void ShowControl::watchHitPlaces()
{
    connect(m_doc->showTree(), &ShowTreeController::hitArmingChanged, this, &ShowControl::letGoDisarmedHits,
            Qt::UniqueConnection);
}

void ShowControl::letGoWithItsPlace(quint32 hitId)
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    Function *f = st == nullptr ? nullptr : m_doc->function(st->lookFunction(hitId));
    if (f == nullptr)
        return;
    watchHitPlaces();
    m_endWithPlace.insert(hitId);
    // It ends by itself: from then on there is nothing to let go of.
    connect(f, qOverload<quint32>(&Function::stopped), this, [this, hitId]() { m_endWithPlace.remove(hitId); },
            Qt::ConnectionType(Qt::AutoConnection | Qt::SingleShotConnection));
}

void ShowControl::clearSubGoHits()
{
    m_subGoHeld.clear();
    m_endWithPlace.clear();
}

void ShowControl::letGoDisarmedHits()
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    if (st == nullptr)
        return;
    // GO left the cue: its hits take turns from the first when it is back.
    if (m_subGoCue != UINT_MAX && st->runningCue(m_subGoList) != m_subGoCue)
    {
        m_subGoCue = UINT_MAX;
        m_subGoTurn = 0;
    }
    const QSet<quint32> started = m_endWithPlace;
    for (quint32 hit : started)
    {
        if (st->isHitArmed(hit))
            continue;
        m_endWithPlace.remove(hit);
        for (int i = m_subGoHeld.size() - 1; i >= 0; --i)
            if (m_subGoHeld.at(i).first == hit)
                m_subGoHeld.removeAt(i);
        Function *f = m_doc->function(st->lookFunction(hit));
        if (f != nullptr && f->isRunning())
            f->stop(FunctionParent::master());
    }
}

void ShowControl::slotFunctionRemoved(quint32 id)
{
    m_loaded.remove(id);
    forgetPlace(id);
    {
        QMutexLocker lock(&m_guardMutex);
        m_guardMarks.remove(id);
    }
    {
        QMutexLocker lock(&m_waitsMutex);
        m_timecodeWaits.remove(id);
    }
    if (id == m_mainCueList)
    {
        m_mainCueList = UINT_MAX;
        emit mainCueListChanged(m_mainCueList);
    }
}

/*****************************************************************************
 * MIDI Show Control
 *****************************************************************************/

void ShowControl::setMscDeviceId(int id)
{
    m_mscDeviceId = qBound(0, id, 0x6F);
}

bool ShowControl::parseMsc(const QByteArray &sysEx, int deviceId, Request *out)
{
    QByteArray b = sysEx;
    if (b.startsWith(char(0xF0)))
        b.remove(0, 1);
    if (b.endsWith(char(0xF7)))
        b.chop(1);

    // 7F <device> 02 <format> <command> <data...>
    if (b.size() < 4 || uchar(b.at(0)) != 0x7F || uchar(b.at(2)) != 0x02)
        return false;

    const int device = uchar(b.at(1));
    if (device != deviceId && device < 0x70)       // 70..7E groups, 7F all-call
        return false;

    const int format = uchar(b.at(3));
    if (format != 0x01 && format != 0x02 && format != 0x7F)
        return false;                               // lighting, moving lights, all
    if (b.size() < 5)
        return false;

    Request r;
    QByteArray data = b.mid(5);
    switch (uchar(b.at(4)))
    {
        case 0x01: r.command = Go; break;
        case 0x02: r.command = Pause; break;        // MSC STOP halts; RESUME continues
        case 0x03: r.command = Resume; break;
        case 0x04: r.command = Go; data = data.mid(5); break;   // TIMED_GO: time first
        case 0x05: r.command = Load; break;
        case 0x08: r.command = AllOff; break;
        case 0x0A: r.command = Reset; break;
        case 0x0B: r.command = Stop; break;         // GO_OFF
        default: return false;
    }

    // Cue, list and path, ASCII, each ended by 00 (the last may not be).
    const QList<QByteArray> fields = data.split('\0');
    auto field = [&fields](int i) {
        return i < fields.count() ? QString::fromLatin1(fields.at(i)).trimmed() : QString();
    };
    r.cue = field(0);
    r.list = field(1);
    if (out != nullptr)
        *out = r;
    return true;
}

void ShowControl::setMscInput(const QString &plugin, const QString &input)
{
    m_mscInputPlugin = input.isEmpty() ? QString() : plugin;
    m_mscInput = plugin.isEmpty() ? QString() : input;
}

bool ShowControl::acceptsMscFrom(quint32 universe) const
{
    if (m_mscInput.isEmpty())
        return true;
    if (m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return false;
    const InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    return ip != nullptr && ip->pluginName() == m_mscInputPlugin && ip->inputName() == m_mscInput;
}

QList<quint32> ShowControl::mscUniverses() const
{
    QList<quint32> list;
    if (m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return list;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 i = 0; i < iom->universesCount(); i++)
    {
        const quint32 uni = iom->getUniverseID(i);
        if (iom->inputPatch(uni) != nullptr && acceptsMscFrom(uni))
            list << uni;
    }
    return list;
}

void ShowControl::handleSysEx(quint32 universe, const QByteArray &sysEx)
{
    if (!acceptsMscFrom(universe))
        return;
    Request r;
    if (!parseMsc(sysEx, m_mscDeviceId, &r))
        return;
    /* Windows (board Q257): MSC in is off and cannot be turned on, so no cue
       runs from it; the stops (ALL_OFF, GO_OFF, and STOP, which
       parses to Pause) never wait on that setting. */
    if (PadRun::padRunSupported() ? !m_mscEnabled : (r.command != AllOff && r.command != Stop && r.command != Pause))
        return;
    m_source = Msc;
    m_sourceUniverse = universe;
    run(r, RouteMsc);
    m_source = Local;
    m_sourceUniverse = UINT_MAX;
}

/*****************************************************************************
 * OSC
 *****************************************************************************/

namespace
{
/** Reads an OSC string (NUL-ended, padded to 4) at @a pos; false past the end. */
bool oscString(const QByteArray &d, int &pos, QString *out)
{
    const int end = d.indexOf('\0', pos);
    if (end < 0)
        return false;
    if (out != nullptr)
        *out = QString::fromUtf8(d.constData() + pos, end - pos);
    pos = (end + 4) & ~3;
    return pos <= d.size();
}

bool oscInt32(const QByteArray &d, int &pos, qint32 *out)
{
    if (pos + 4 > d.size())
        return false;
    *out = qFromBigEndian<qint32>(reinterpret_cast<const uchar *>(d.constData() + pos));
    pos += 4;
    return true;
}

/** A float cue the way it's written: 12.5, not 12.500000. */
QString cueFromNumber(double v)
{
    return QString::number(v, 'g', 10);
}

/** The same for a 32-bit float, to the digits it holds: 2.2, not the
 *  2.200000048 it is as a double -- which no cue "2.2" would match. */
QString cueFromFloat(float v)
{
    return QString::number(double(v), 'g', 7);
}

void parseOscMessage(const QByteArray &d, QList<ShowControl::Request> *out)
{
    int pos = 0;
    QString address;
    if (!oscString(d, pos, &address) || !address.startsWith(QLatin1Char('/')))
        return;

    // The first argument, as a cue: int, float or string.
    QString arg;
    QString tags;
    if (pos < d.size() && d.at(pos) == ',' && oscString(d, pos, &tags) && tags.size() > 1)
    {
        const QChar t = tags.at(1);
        if (t == QLatin1Char('i'))
        {
            qint32 v;
            if (oscInt32(d, pos, &v))
                arg = QString::number(v);
        }
        else if (t == QLatin1Char('f'))
        {
            qint32 v;
            if (oscInt32(d, pos, &v))
            {
                float f;
                std::memcpy(&f, &v, sizeof f);
                arg = cueFromFloat(f);
            }
        }
        else if (t == QLatin1Char('d') && pos + 8 <= d.size())
        {
            const quint64 v = qFromBigEndian<quint64>(reinterpret_cast<const uchar *>(d.constData() + pos));
            double f;
            std::memcpy(&f, &v, sizeof f);
            arg = cueFromNumber(f);
        }
        else if (t == QLatin1Char('s'))
            oscString(d, pos, &arg);
    }

    // [/qlcconsole][/list/<n>]/<command>...
    auto verb = [](const QString &s) { return s.toLower(); };
    QStringList parts = address.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!parts.isEmpty() && verb(parts.first()) == QLatin1String("qlcconsole"))
        parts.removeFirst();

    ShowControl::Request r;
    if (parts.size() >= 2 && verb(parts.first()) == QLatin1String("list"))
    {
        r.list = parts.at(1);
        parts = parts.mid(2);
    }
    if (parts.isEmpty())
        return;

    const QString first = verb(parts.first());

    if (first == QLatin1String("cue") && parts.size() == 3)
    {
        // /cue/<cue>/<what>
        r.cue = parts.at(1);
        const QString what = verb(parts.at(2));
        if (what == QLatin1String("go") || what == QLatin1String("start"))
            r.command = ShowControl::Go;
        else if (what == QLatin1String("load"))
            r.command = ShowControl::Load;
        else if (what == QLatin1String("stop"))
            r.command = ShowControl::Stop;
        else
            return;
        out->append(r);
        return;
    }

    if (parts.size() > 2)
        return;
    r.cue = parts.size() == 2 ? parts.at(1) : arg;

    if (first == QLatin1String("go") || first == QLatin1String("start"))
        r.command = ShowControl::Go;
    else if (first == QLatin1String("load"))
        r.command = ShowControl::Load;
    else if (first == QLatin1String("stop"))
        r.command = ShowControl::Stop;
    else if (first == QLatin1String("pause"))
        r.command = ShowControl::Pause;
    else if (first == QLatin1String("resume"))
        r.command = ShowControl::Resume;
    else if (first == QLatin1String("reset"))
        r.command = ShowControl::Reset;
    else if (first == QLatin1String("back"))
        r.command = ShowControl::Back;
    else if (first == QLatin1String("panic") || first == QLatin1String("alloff"))
        r.command = ShowControl::AllOff;
    else if (first == QLatin1String("subgo"))
        r.command = ShowControl::SubGo;
    else if (first == QLatin1String("subback"))
        r.command = ShowControl::SubBack;
    else
        return;
    if (r.command == ShowControl::AllOff || r.command == ShowControl::Pause
            || r.command == ShowControl::Resume || r.command == ShowControl::Reset
            || r.command == ShowControl::Back || r.command == ShowControl::SubGo
            || r.command == ShowControl::SubBack)
        r.cue.clear();                  // these take no cue
    out->append(r);
}

void parseOscPacket(const QByteArray &d, QList<ShowControl::Request> *out, int depth)
{
    if (depth > 8)
        return;
    if (d.startsWith(QByteArrayLiteral("#bundle\0")))
    {
        int pos = 16;                   // "#bundle\0" + timetag
        while (pos + 4 <= d.size())
        {
            qint32 size;
            // (Not pos + size: a size near the largest there is would wrap.)
            if (!oscInt32(d, pos, &size) || size <= 0 || size > d.size() - pos)
                return;
            parseOscPacket(d.mid(pos, size), out, depth + 1);
            pos += size;
        }
        return;
    }
    parseOscMessage(d, out);
}
}

QList<ShowControl::Request> ShowControl::parseOsc(const QByteArray &datagram)
{
    QList<Request> out;
    parseOscPacket(datagram, &out, 0);
    return out;
}

int ShowControl::handleOsc(const QByteArray &datagram)
{
    int done = 0;
    m_source = Osc;
    for (const Request &r : parseOsc(datagram))
        if (run(r, RouteOsc))
            ++done;
    m_source = Local;
    return done;
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

void ShowControl::reset()
{
    m_mainCueList = UINT_MAX;
    m_loaded.clear();
    m_stoppedAt.clear();
    m_workAt.clear();
    {
        QMutexLocker lock(&m_waitsMutex);
        m_timecodeWaits.clear();
    }
    m_out = OutSettings();
    // Another show: no window carries over, nor how long this one's is.
    QMutexLocker lock(&m_guardMutex);
    m_showGoGuardMs = -1;
    m_goGuardFromComputer = false;
    m_guardMarks.clear();
    m_heldAt = -1;
    m_heldText.clear();
}

/*****************************************************************************
 * Show control out
 *****************************************************************************/

void ShowControl::setOutSettings(const OutSettings &settings)
{
    m_out = settings;
    m_out.oscPort = qBound(1, m_out.oscPort, 65535);
    m_out.mscDevice = (m_out.mscDevice >= 0 && m_out.mscDevice <= 0x6F) ? m_out.mscDevice : 0x7F;
    if (m_out.oscPath.trimmed().isEmpty())
        m_out.oscPath = OutSettings().oscPath;
}

QByteArray ShowControl::oscMessage(const QString &path)
{
    QByteArray b = path.toUtf8();
    b.append(QByteArray(4 - (b.size() % 4), '\0'));
    b.append(",\0\0\0", 4);
    return b;
}

QByteArray ShowControl::mscGo(int deviceId, const QString &cue)
{
    /* A cue number is digits and points: anything else would end the message
       early, or be one of its own. With none left, nothing is sent: a GO
       without a number is "the next cue". */
    QByteArray number;
    for (const QChar c : cue)
        if ((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || c == QLatin1Char('.'))
            number.append(c.toLatin1());
    if (number.isEmpty())
        return QByteArray();

    QByteArray b;
    b.append(char(0xF0));
    b.append(char(0x7F));
    b.append(char(deviceId & 0x7F));
    b.append(char(0x02));       // MSC
    b.append(char(0x01));       // lighting
    b.append(char(0x01));       // GO
    b.append(number);
    b.append(char(0xF7));
    return b;
}

QList<ShowControl::OutMessage> ShowControl::outMessagesFor(const Chaser *chaser, int step,
                                                           const QString &cue) const
{
    QList<OutMessage> list;
    if (chaser == nullptr || cue.isEmpty())
        return list;
    if (m_out.cues == OutNumberedCues && !chaser->stepHasCueNumber(step))
        return list;

    if (m_out.oscEnabled && !m_out.oscHost.trimmed().isEmpty())
    {
        OutMessage m;
        m.kind = OutMessage::Osc;
        m.line = m_out.oscLine;
        m.host = m_out.oscHost.trimmed();
        m.port = m_out.oscPort;
        QString path = m_out.oscPath;
        path.replace(QStringLiteral("{cue}"), cue);
        m.data = oscMessage(path);
        list << m;
    }
    if (m_out.mscEnabled && !m_out.mscOutput.isEmpty())
    {
        OutMessage m;
        m.kind = OutMessage::Msc;
        m.line = m_out.mscOutput;
        m.data = mscGo(m_out.mscDevice, cue);
        if (!m.data.isEmpty())
            list << m;
    }
    return list;
}

void ShowControl::sendOut(const Chaser *chaser, int step, const QString &cue)
{
    const QList<OutMessage> messages = outMessagesFor(chaser, step, cue);
    // Q203: a real GO sends, Blind or not. Only a Teaching show's instructor
    // flags hold it (TeachingSettings); what is held is not sent later.
    if (!messages.isEmpty() && m_doc != nullptr && m_doc->teachingSettings() != nullptr)
    {
        const bool blind = m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->outputInhibited();
        const QString why = rehearsalHoldsOut() ? tr("Rehearse")
                                       : m_doc->teachingSettings()->showControlHeldBecause(blind);
        if (!why.isEmpty())
        {
            const QString what = tr("held: %1 (cue %2 not sent)").arg(why, cue);
            if (QThread::currentThread() == thread())
                emit outHeld(what);
            else
                QMetaObject::invokeMethod(this, [this, what]() { emit outHeld(what); }, Qt::QueuedConnection);
            return;
        }
    }
    for (const OutMessage &m : messages)
    {
        const QString what = m.kind == OutMessage::Osc
            ? tr("sent %1 to %2:%3").arg(QString::fromUtf8(m.data.left(m.data.indexOf('\0'))), m.host)
                  .arg(m.port)
            : tr("sent MSC GO %1 to device %2").arg(cue).arg(m_out.mscDevice);
        // The sockets and MIDI ports belong to the main thread.
        if (QThread::currentThread() == thread())
        {
            const bool ok = m_outSender ? m_outSender(m) : sendViaPlugin(m);
            emit sentOut(what, ok);
        }
        else
        {
            QMetaObject::invokeMethod(this, [this, m, what]() {
                const bool ok = m_outSender ? m_outSender(m) : sendViaPlugin(m);
                emit sentOut(what, ok);
            }, Qt::QueuedConnection);
        }
    }
}

bool ShowControl::sendViaPlugin(const OutMessage &message)
{
    if (m_doc == nullptr || m_doc->ioPluginCache() == nullptr)
        return false;
    const bool osc = message.kind == OutMessage::Osc;
    QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(osc ? QStringLiteral("OSC") : QStringLiteral("MIDI"));
    if (plugin == nullptr)
        return false;
    const QStringList outs = plugin->outputs();
    int line = outs.indexOf(message.line);
    if (line < 0 && osc && message.line.isEmpty())
    {
        // The interface on the target's subnet (/24); else the first.
        const QString prefix = message.host.left(message.host.lastIndexOf('.') + 1);
        for (int i = 0; i < outs.count() && line < 0; ++i)
            if (!prefix.isEmpty() && outs.at(i).startsWith(prefix))
                line = i;
        if (line < 0 && !outs.isEmpty())
            line = 0;
    }
    if (line < 0)
        return false;
    return plugin->sendShowControl(quint32(line), message.data, message.host, quint16(message.port));
}

bool ShowControl::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCShowControl)
        return false;
    bool ok = false;
    const quint32 id = root.attributes().value(KXMLQLCShowControlMainCueList).toString().toUInt(&ok);
    m_mainCueList = ok ? id : UINT_MAX;
    const int guard = root.attributes().value(KXMLQLCShowControlGoGuard).toString().toInt(&ok);
    if (ok)
        setShowGoGuardMs(guard);
    OutSettings out;
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCShowControlOut)
        {
            const QXmlStreamAttributes a = root.attributes();
            out.oscEnabled = a.value(QStringLiteral("Osc")) == QStringLiteral("1");
            out.oscHost = a.value(QStringLiteral("Host")).toString();
            out.oscPort = a.value(QStringLiteral("Port")).toInt();
            if (out.oscPort <= 0)
                out.oscPort = OutSettings().oscPort;
            out.oscLine = a.value(QStringLiteral("Line")).toString();
            if (a.hasAttribute(QStringLiteral("Path")))
                out.oscPath = a.value(QStringLiteral("Path")).toString();
            out.mscEnabled = a.value(QStringLiteral("Msc")) == QStringLiteral("1");
            out.mscOutput = a.value(QStringLiteral("MidiOut")).toString();
            if (a.hasAttribute(QStringLiteral("Device")))
                out.mscDevice = a.value(QStringLiteral("Device")).toInt();
            out.cues = a.value(QStringLiteral("Cues")) == QStringLiteral("numbered") ? OutNumberedCues
                                                                                       : OutAllCues;
        }
        root.skipCurrentElement();
    }
    setOutSettings(out);
    return true;
}

bool ShowControl::saveXML(QXmlStreamWriter *doc) const
{
    int guard = -1;
    {
        QMutexLocker lock(&m_guardMutex);
        if (m_showGoGuardMs >= 0 || (m_goGuardMs >= 0 && !m_goGuardFromComputer))
            guard = guardMs();
    }
    if (m_mainCueList == UINT_MAX && m_out == OutSettings() && guard < 0)
        return true;
    doc->writeStartElement(KXMLQLCShowControl);
    if (m_mainCueList != UINT_MAX)
        doc->writeAttribute(KXMLQLCShowControlMainCueList, QString::number(m_mainCueList));
    if (guard >= 0)
        doc->writeAttribute(KXMLQLCShowControlGoGuard, QString::number(guard));
    if (!(m_out == OutSettings()))
    {
        doc->writeStartElement(KXMLQLCShowControlOut);
        doc->writeAttribute(QStringLiteral("Osc"), m_out.oscEnabled ? QStringLiteral("1") : QStringLiteral("0"));
        doc->writeAttribute(QStringLiteral("Host"), m_out.oscHost);
        doc->writeAttribute(QStringLiteral("Port"), QString::number(m_out.oscPort));
        doc->writeAttribute(QStringLiteral("Line"), m_out.oscLine);
        doc->writeAttribute(QStringLiteral("Path"), m_out.oscPath);
        doc->writeAttribute(QStringLiteral("Msc"), m_out.mscEnabled ? QStringLiteral("1") : QStringLiteral("0"));
        doc->writeAttribute(QStringLiteral("MidiOut"), m_out.mscOutput);
        doc->writeAttribute(QStringLiteral("Device"), QString::number(m_out.mscDevice));
        doc->writeAttribute(QStringLiteral("Cues"), m_out.cues == OutNumberedCues ? QStringLiteral("numbered")
                                                                                   : QStringLiteral("all"));
        doc->writeEndElement();
    }
    doc->writeEndElement();
    return true;
}
