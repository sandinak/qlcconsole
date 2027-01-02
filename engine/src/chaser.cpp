/*
  Q Light Controller Plus
  chaser.cpp

  Copyright (c) Heikki Junnila
                Massimo Callegari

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
#include <QCoreApplication>
#include <QDebug>
#include <QColor>
#include <QFile>

#include "chaserrunner.h"
#include "mastertimer.h"
#include "chaserstep.h"
#include "function.h"
#include "chaser.h"
#include "doc.h"
#include "outputrulekeeper.h"
#include "showtreemodel.h"
#include <QThread>
#include "bus.h"

#define KXMLQLCChaserSpeedModeCommon  QStringLiteral("Common")
#define KXMLQLCChaserSpeedModePerStep QStringLiteral("PerStep")
#define KXMLQLCChaserSpeedModeDefault QStringLiteral("Default")

#define KXMLQLCChaserLegacySequence QStringLiteral("Sequence")

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Chaser::Chaser(Doc *doc)
    : Function(doc, Function::ChaserType)
    , m_legacyHoldBus(Bus::invalid())
    , m_fadeInMode(Default)
    , m_fadeOutMode(Default)
    , m_holdMode(Common)
    , m_runner(NULL)
    , m_showClocked(false)
{
    setName(tr("New Chaser"));

    // Listen to member Function removals
    connect(doc, SIGNAL(functionRemoved(quint32)),
            this, SLOT(slotFunctionRemoved(quint32)));

    connect(this, SIGNAL(changed(quint32)), this, SLOT(slotRunnerChanged()));

    m_startupAction.m_action = ChaserNoAction;
    m_startupAction.m_masterIntensity = 1.0;
    m_startupAction.m_stepIntensity = 1.0;
    m_startupAction.m_fadeMode = FromFunction;
    m_startupAction.m_stepIndex = -1;
}

void Chaser::slotRunnerChanged()
{
    /* An edit of a running list, on the main thread. The runner's steps are
       the MasterTimer's: it walks, adds and deletes them in write(), and
       deletes the runner itself in postRun(), both under this lock. Told
       without it, an edit that landed in a tick read or deleted a step (or
       the runner) in use. */
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->slotChaserChanged();
}

Chaser::~Chaser()
{
    // Deleted while running (a show closed with a list playing): the runner
    // is a QObject child and would otherwise go in ~QObject, after m_steps,
    // and read the steps it hands back (stepFadeOut) once they are gone --
    // a use after free, found by ASan in the Show Tree's UI tests.
    QMutexLocker runnerLocker(&m_runnerMutex);
    delete m_runner;
    m_runner = NULL;
}

QIcon Chaser::getIcon() const
{
    return QIcon(":/chaser.png");
}

/*****************************************************************************
 * Copying
 *****************************************************************************/

Function* Chaser::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function* copy = new Chaser(doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    if (addToDoc == true && doc->addFunction(copy) == false)
    {
        delete copy;
        copy = NULL;
    }

    return copy;
}

bool Chaser::copyFrom(const Function* function)
{
    const Chaser *chaser = qobject_cast<const Chaser*> (function);
    if (chaser == NULL)
        return false;

    // Copy chaser stuff
    m_steps = chaser->m_steps;
    m_goQuantize = chaser->m_goQuantize;
    m_cueListNumber = chaser->m_cueListNumber;
    m_subCueHead = chaser->m_subCueHead;
    m_subCueLoop = chaser->m_subCueLoop;
    m_fadeInMode = chaser->m_fadeInMode;
    m_fadeOutMode = chaser->m_fadeOutMode;
    m_holdMode = chaser->m_holdMode;

    // Copy common function stuff
    return Function::copyFrom(function);
}

/*****************************************************************************
 * Contents
 *****************************************************************************/

bool Chaser::addStep(const ChaserStep& step, int index)
{
    if (step.fid != this->id())
    {
        {
            QMutexLocker stepListLocker(&m_stepListMutex);
            if (index < 0)
                m_steps.append(step);
            else if (index <= m_steps.size())
                m_steps.insert(index, step);
        }

        emit changed(this->id());
        emit stepsListChanged(this->id());
        return true;
    }
    else
    {
        return false;
    }
}

bool Chaser::removeStep(int index)
{
    if (index >= 0 && index < m_steps.size())
    {
        {
            QMutexLocker stepListLocker(&m_stepListMutex);
            m_steps.removeAt(index);
        }

        emit changed(this->id());
        emit stepsListChanged(this->id());
        return true;
    }
    else
    {
        return false;
    }
}

bool Chaser::replaceStep(const ChaserStep& step, int index)
{
    if (index >= 0 && index < m_steps.size())
    {
        {
            QMutexLocker stepListLocker(&m_stepListMutex);
            m_steps[index] = step;
        }

        emit changed(this->id());
        emit stepChanged(index);
        return true;
    }
    else
    {
        return false;
    }
}

void Chaser::setSteps(const QList<ChaserStep> &steps)
{
    // As addStep(): never a step that plays this chaser itself.
    for (const ChaserStep &step : steps)
        if (step.fid == this->id())
            return;
    bool moved = false;
    int now = -1;
    {
        // The runner lock first (as write()), so the MasterTimer never sees
        // the new steps with the old indices. Nothing here waits on a device.
        QMutexLocker runnerLocker(&m_runnerMutex);
        QList<ChaserStep> before;
        {
            QMutexLocker stepListLocker(&m_stepListMutex);
            before = m_steps;
            m_steps = steps;
        }
        if (m_runner != NULL)
        {
            moved = m_runner->remapSteps(before, steps);
            now = m_runner->currentStepIndex();
        }
        if (m_startupAction.m_action == ChaserSetStepIndex && m_startupAction.m_stepIndex >= 0)
        {
            // A start asked for a cue (not running yet): the same cue.
            const int to = ChaserRunner::followStep(before, steps, m_startupAction.m_stepIndex);
            if (to >= 0)
                m_startupAction.m_stepIndex = to;
        }
    }

    emit changed(this->id());
    emit stepsListChanged(this->id());
    if (moved)
        emit currentStepChanged(now);
}

bool Chaser::moveStep(int sourceIdx, int destIdx)
{
    if (sourceIdx < 0 || sourceIdx >= m_steps.size())
        return false;
    if (destIdx < 0 || destIdx >= m_steps.size() || destIdx == sourceIdx)
        return false;

    {
        QMutexLocker stepListLocker(&m_stepListMutex);
        ChaserStep cs = m_steps[sourceIdx];
        m_steps.removeAt(sourceIdx);
        m_steps.insert(destIdx, cs);
    }

    emit changed(this->id());

    return true;
}

int Chaser::stepsCount() const
{
    QMutexLocker stepListLocker(&m_stepListMutex);
    return m_steps.count();
}

ChaserStep *Chaser::stepAt(int idx)
{
    QMutexLocker stepListLocker(&m_stepListMutex);
    if (idx >= 0 && idx < m_steps.count())
        return &(m_steps[idx]);

    return NULL;
}

QList <ChaserStep> Chaser::steps() const
{
    QMutexLocker stepListLocker(&m_stepListMutex);
    return m_steps;
}

int Chaser::stepIndexAtLocalMs(quint32 localMs, quint32 untimedCueMs, quint32 *intoCueMs) const
{
    // Timer-thread hot path (show clock, every tick per running chaser): walk the
    // cumulative dwell under the step lock WITHOUT copying m_steps.
    QMutexLocker stepListLocker(&m_stepListMutex);
    const int count = m_steps.count();
    if (count == 0)
        return -1;

    const bool common = (m_holdMode == Chaser::Common);
    const quint32 commonDur = duration();   // Function::duration() — simple read
    quint32 acc = 0;
    for (int s = 0; s < count; s++)
    {
        const quint32 raw = common ? commonDur : m_steps.at(s).duration;
        const quint32 dwell =
            (raw == 0 || raw == Function::infiniteSpeed()) ? untimedCueMs : raw;
        if (localMs < acc + dwell || s == count - 1)
        {
            if (intoCueMs != nullptr)
                *intoCueMs = localMs - acc;
            return s;
        }
        acc += dwell;
    }
    return count - 1;               // past the last cue: clamp (block stop ends it)
}

void Chaser::setTotalDuration(quint32 msec)
{
    if (durationMode() == Chaser::Common)
    {
        int stepsCount = m_steps.count();
        if (stepsCount == 0)
            stepsCount = 1;
        setDuration(msec / stepsCount);
    }
    else
    {
        // scale all the Chaser steps to resize
        // to the desired duration
        double dtDuration = (double)totalDuration();
        for (int i = 0; i < m_steps.count(); i++)
        {
            uint origDuration = m_steps[i].duration;
            m_steps[i].duration = ((double)m_steps[i].duration * msec) / dtDuration;
            if (m_steps[i].hold)
                m_steps[i].hold = ((double)m_steps[i].hold * (double)m_steps[i].duration) / (double)origDuration;
            m_steps[i].fadeIn = m_steps[i].duration - m_steps[i].hold;
            if (m_steps[i].fadeOut)
                m_steps[i].fadeOut = ((double)m_steps[i].fadeOut * (double)m_steps[i].duration) / (double)origDuration;
        }
    }
    emit changed(this->id());
}

quint32 Chaser::totalDuration()
{
    quint32 totalDuration = 0;

    if (durationMode() == Chaser::Common)
        totalDuration = duration() * m_steps.count();
    else
    {
        foreach (ChaserStep step, m_steps)
            totalDuration += step.duration;
    }

    return totalDuration;
}

void Chaser::slotFunctionRemoved(quint32 fid)
{
    {
        // A step held after its cue was deleted, playing @a fid: let go of.
        QMutexLocker runnerLocker(&m_runnerMutex);
        if (m_runner != NULL)
            m_runner->functionRemoved(fid);
    }
    int count;
    {
        QMutexLocker stepListLocker(&m_stepListMutex);
        count = m_steps.removeAll(ChaserStep(fid));
    }

    if (count > 0)
        emit changed(this->id());
}

/*****************************************************************************
 * Speed modes
 *****************************************************************************/

void Chaser::setFadeInMode(Chaser::SpeedMode mode)
{
    m_fadeInMode = mode;
    emit changed(this->id());
}

Chaser::SpeedMode Chaser::fadeInMode() const
{
    return m_fadeInMode;
}

void Chaser::setFadeOutMode(Chaser::SpeedMode mode)
{
    m_fadeOutMode = mode;
    emit changed(this->id());
}

Chaser::SpeedMode Chaser::fadeOutMode() const
{
    return m_fadeOutMode;
}

void Chaser::setDurationMode(Chaser::SpeedMode mode)
{
    m_holdMode = mode;
    emit changed(this->id());
}

Chaser::SpeedMode Chaser::durationMode() const
{
    return m_holdMode;
}

QString Chaser::speedModeToString(Chaser::SpeedMode mode)
{
    if (mode == Common)
        return KXMLQLCChaserSpeedModeCommon;
    else if (mode == PerStep)
        return KXMLQLCChaserSpeedModePerStep;
    else
        return KXMLQLCChaserSpeedModeDefault;
}

Chaser::SpeedMode Chaser::stringToSpeedMode(const QString& str)
{
    if (str == KXMLQLCChaserSpeedModeCommon)
        return Common;
    else if (str == KXMLQLCChaserSpeedModePerStep)
        return PerStep;
    else
        return Default;
}

void Chaser::setGoQuantize(Chaser::GoQuantize q)
{
    if (q == m_goQuantize)
        return;
    m_goQuantize = q;
    emit changed(this->id());
}

QString Chaser::goQuantizeToString(Chaser::GoQuantize q)
{
    switch (q)
    {
        case GoOnBeat: return QStringLiteral("Beat");
        case GoOnBar:  return QStringLiteral("Bar");
        default:       return QStringLiteral("Now");
    }
}

Chaser::GoQuantize Chaser::stringToGoQuantize(const QString &str)
{
    if (str == QLatin1String("Beat"))
        return GoOnBeat;
    if (str == QLatin1String("Bar"))
        return GoOnBar;
    return GoNow;
}

/*****************************************************************************
 * Cues for show control
 *****************************************************************************/

void Chaser::setCueListNumber(const QString &number)
{
    const QString n = number.trimmed();
    if (n == m_cueListNumber)
        return;
    m_cueListNumber = n;
    emit changed(this->id());
}

QString Chaser::stepCue(int index) const
{
    QMutexLocker locker(&m_stepListMutex);
    if (index < 0 || index >= m_steps.count())
        return QString();
    const QString n = m_steps.at(index).cueNumber.trimmed();
    return n.isEmpty() ? QString::number(index + 1) : n;
}

bool Chaser::stepHasCueNumber(int index) const
{
    QMutexLocker locker(&m_stepListMutex);
    if (index < 0 || index >= m_steps.count())
        return false;
    return !m_steps.at(index).cueNumber.trimmed().isEmpty();
}

int Chaser::findCue(const QString &cue) const
{
    const int count = stepsCount();
    for (int i = 0; i < count; ++i)
        if (cuesMatch(stepCue(i), cue))
            return i;
    return -1;
}

void Chaser::renumberCues()
{
    {
        QMutexLocker locker(&m_stepListMutex);
        for (int i = 0; i < m_steps.count(); ++i)
            m_steps[i].cueNumber = QString::number(i + 1);
    }
    emit changed(this->id());
}

bool Chaser::isStepSkipped(int index) const
{
    QMutexLocker locker(&m_stepListMutex);
    return index >= 0 && index < m_steps.count() && m_steps.at(index).skip;
}

bool Chaser::isStepFast(int index) const
{
    QMutexLocker locker(&m_stepListMutex);
    return index >= 0 && index < m_steps.count() && m_steps.at(index).fast;
}

void Chaser::setStepSkipped(int index, bool skip)
{
    {
        QMutexLocker locker(&m_stepListMutex);
        if (index < 0 || index >= m_steps.count() || m_steps.at(index).skip == skip)
            return;
        m_steps[index].skip = skip;
    }
    emit changed(this->id());
}

int Chaser::firstPlayableStep() const
{
    const int count = stepsCount();
    const bool back = direction() == Function::Backward;
    for (int n = 0; n < count; ++n)
    {
        const int i = back ? count - 1 - n : n;
        if (!isStepSkipped(i))
            return i;
    }
    return -1;
}

bool Chaser::cuesMatch(const QString &a, const QString &b)
{
    const QString x = a.trimmed(), y = b.trimmed();
    if (x.isEmpty() || y.isEmpty())
        return false;
    bool okX = false, okY = false;
    const double dx = x.toDouble(&okX), dy = y.toDouble(&okY);
    if (okX && okY)
        return qAbs(dx - dy) < 1e-9;
    return x.compare(y, Qt::CaseInsensitive) == 0;
}

/*****************************************************************************
 * Sub-cues (docs/design/SUBCUES_DESIGN.md)
 *****************************************************************************/

Chaser *Chaser::subCueChase(int index) const
{
    quint32 fid = Function::invalidId();
    {
        QMutexLocker locker(&m_stepListMutex);
        if (index < 0 || index >= m_steps.count())
            return NULL;
        fid = m_steps.at(index).fid;
    }
    if (fid == id() || doc() == NULL)
        return NULL;
    return qobject_cast<Chaser *>(doc()->function(fid));
}

ChaserStep::SubCueMode Chaser::stepSubCues(int index) const
{
    QMutexLocker locker(&m_stepListMutex);
    if (index < 0 || index >= m_steps.count())
        return ChaserStep::Auto;
    return m_steps.at(index).subCues;
}

void Chaser::setStepSubCues(int index, ChaserStep::SubCueMode mode)
{
    {
        QMutexLocker locker(&m_stepListMutex);
        if (index < 0 || index >= m_steps.count() || m_steps.at(index).subCues == mode)
            return;
        m_steps[index].subCues = mode;
    }
    emit changed(this->id());
    emit stepChanged(index);
}

bool Chaser::isSubGoStep(int index) const
{
    return stepSubCues(index) != ChaserStep::Auto && subCueChase(index) != NULL;
}

bool Chaser::goPlaysFirstSubCue(int index) const
{
    const Chaser *inner = isSubGoStep(index) ? subCueChase(index) : NULL;
    return inner != NULL && inner->subCueHead() == false;
}

bool Chaser::hasSubGoSteps() const
{
    const int count = stepsCount();
    for (int i = 0; i < count; ++i)
        if (isSubGoStep(i))
            return true;
    return false;
}

int Chaser::subCueCount(int index) const
{
    const Chaser *inner = subCueChase(index);
    return inner == NULL ? 0 : qMax(0, inner->stepsCount() - (inner->subCueHead() ? 1 : 0));
}

QList<ChaserStep> Chaser::subCueSteps(int index) const
{
    const Chaser *inner = subCueChase(index);
    if (inner == NULL)
        return QList<ChaserStep>();
    QList<ChaserStep> steps = inner->steps();
    if (inner->subCueHead() && !steps.isEmpty())
        steps.removeFirst();
    return steps;
}

QString Chaser::subCue(int index, int subIndex) const
{
    const Chaser *inner = subCueChase(index);
    if (inner == NULL)
        return QString();
    QString own;
    {
        QMutexLocker locker(&inner->m_stepListMutex);
        const int at = inner->subCueStepIndex(subIndex);
        if (subIndex < 0 || at >= inner->m_steps.count())
            return QString();
        own = inner->m_steps.at(at).cueNumber.trimmed();
    }
    return subCueText(stepCue(index), own, subIndex);
}

QString Chaser::subCueText(const QString &parent, const QString &own, int subIndex)
{
    if (own.isEmpty())
        return ShowTree::subCueNumber(parent, QString::number(subIndex + 1));
    // Saved as 0.6 and other gear have it, "4.2" under cue 4: sub-cue 4.S2.
    const QString under = own.startsWith(parent + QLatin1Char('.')) ? own.mid(parent.length() + 1) : QString();
    return ShowTree::isCueNumber(under) ? ShowTree::subCueNumber(parent, under) : own;
}

bool Chaser::findSubCue(const QString &cue, int *index, int *subIndex) const
{
    // "4.S2" says which. "4.2", as other gear sends it (and a person may
    // still type it), is the same one; as written before as a number, for
    // 4.10 is not 4.1.
    const int count = stepsCount();
    const QString asked = cue.trimmed();
    const int ways = ShowTree::isSubCueCode(asked) ? 1 : 3;
    for (int way = 0; way < ways; ++way)
    {
        for (int i = 0; i < count; ++i)
        {
            const int subs = subCueCount(i);
            for (int j = 0; j < subs; ++j)
            {
                const QString shown = subCue(i, j);
                const bool same = way == 0 ? shown.compare(asked, Qt::CaseInsensitive) == 0
                                : way == 1 ? ShowTree::plainCueNumber(shown) == asked
                                           : cuesMatch(ShowTree::plainCueNumber(shown), asked);
                if (!same)
                    continue;
                if (index != NULL)
                    *index = i;
                if (subIndex != NULL)
                    *subIndex = j;
                return true;
            }
        }
    }
    return false;
}

bool Chaser::findCueOrSubCue(const QString &cue, int *index, int *subIndex) const
{
    const int step = findCue(cue);
    if (step >= 0)
    {
        if (index != NULL)
            *index = step;
        if (subIndex != NULL)
            *subIndex = -1;
        return true;
    }
    return findSubCue(cue, index, subIndex);
}

int Chaser::currentSubCueIndex() const
{
    return currentSubCue(NULL, NULL);
}

int Chaser::currentSubCue(int *step, const Chaser **inner) const
{
    // Read the outer step once: the MasterTimer thread advances or stops the
    // runner while the UI asks, so a second currentStepIndex() can name a
    // different step (or none) than the one whose inner chase was checked.
    if (isRunning() == false)
        return -1;
    const int index = currentStepIndex();
    const Chaser *chase = subCueChase(index);
    if (chase == NULL || chase->isRunning() == false)
        return -1;
    if (step != NULL)
        *step = index;
    if (inner != NULL)
        *inner = chase;
    // The cue's own look (a head, step 0) is no sub-cue: -1.
    const int at = chase->currentStepIndex();
    return at < 0 ? at : at - (chase->subCueHead() ? 1 : 0);
}

bool Chaser::isOnCueOwnLook() const
{
    if (isRunning() == false)
        return false;
    const int index = currentStepIndex();
    const Chaser *chase = subCueChase(index);
    return chase != NULL && isSubGoStep(index) && chase->subCueHead() && chase->isRunning()
           && chase->currentStepIndex() == 0;
}

/* The inner step Sub GO (@a delta along the list) or Sub Back plays from
   inner step @a from of @a inner: the next playable one; at the end of a
   Loop chase, the first sub-cue; never back onto the head going forward. */
static int subTarget(const Chaser *inner, int from, bool forward)
{
    const bool back = inner->direction() == Function::Backward;
    const int delta = (forward != back) ? 1 : -1;
    int to = inner->nextPlayableStep(from, delta);
    const int head = inner->subCueHead() ? 1 : 0;
    if (forward && (to < 0 || to < head) && inner->subCueLoop())
    {
        to = back ? inner->nextPlayableStep(inner->stepsCount(), -1)
                  : inner->nextPlayableStep(head - 1, 1);
        if (to == from || to < head)
            to = -1;
    }
    if (forward && to >= 0 && to < head)
        to = -1;
    return to;
}

int Chaser::nextSubCueIndex() const
{
    int step = -1;
    const Chaser *inner = NULL;
    const int current = currentSubCue(&step, &inner);
    if (inner == NULL || isSubGoStep(step) == false || inner->currentStepIndex() < 0)
        return -1;
    (void)current;
    const int to = subTarget(inner, inner->currentStepIndex(), true);
    return to < 0 ? -1 : to - (inner->subCueHead() ? 1 : 0);
}

int Chaser::previousSubCueIndex() const
{
    int step = -1;
    const Chaser *inner = NULL;
    const int current = currentSubCue(&step, &inner);
    if (current < 0 || inner == NULL || isSubGoStep(step) == false)
        return -1;
    const int to = subTarget(inner, inner->currentStepIndex(), false);
    return to < 0 ? -1 : to - (inner->subCueHead() ? 1 : 0);
}

bool Chaser::canSubBack() const
{
    if (previousSubCueIndex() >= 0)
        return true;
    // From the first sub-cue: back to the cue's own look.
    int step = -1;
    const Chaser *inner = NULL;
    return currentSubCue(&step, &inner) >= 0 && inner != NULL && inner->subCueHead() && isSubGoStep(step);
}

void Chaser::setSubCueHead(bool head)
{
    if (m_subCueHead == head)
        return;
    m_subCueHead = head;
    emit changed(this->id());
}

void Chaser::setSubCueLoop(bool loop)
{
    if (m_subCueLoop == loop)
        return;
    m_subCueLoop = loop;
    emit changed(this->id());
}

int Chaser::nextPlayableStep(int from, int delta) const
{
    if (delta == 0)
        return -1;
    const int count = stepsCount();
    for (int i = from + delta; i >= 0 && i < count; i += delta)
    {
        if (isStepSkipped(i) == false)
            return i;
    }
    return -1;
}

namespace
{
ChaserAction subAction(ChaserActionType type, int index = -1, int subIndex = -1)
{
    ChaserAction action;
    action.m_action = type;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    action.m_stepIndex = index;
    action.m_subStepIndex = subIndex;
    return action;
}
}

void Chaser::subGo(bool fromRun)
{
    ChaserAction action = subAction(ChaserSubNextStep);
    setAction(action, fromRun);
}

void Chaser::subBack(bool fromRun)
{
    ChaserAction action = subAction(ChaserSubPreviousStep);
    setAction(action, fromRun);
}

void Chaser::jumpToSubCue(int index, int subIndex, bool fromRun)
{
    ChaserAction action = subAction(ChaserSubSetStep, index, subIndex);
    setAction(action, fromRun);
}

void Chaser::setSubCueHeld(bool held)
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    m_subCueHeld = held;
    if (m_runner != NULL)
        m_runner->setSubCueHeld(held);
}

bool Chaser::beginRestart()
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    // Stopped and not paused: Function::start() will queue the new run
    // (a paused one would only be resumed), so this can't be left set.
    if (m_runner == NULL || stopped() == false || isPaused())
        return false;
    m_restarting = true;
    m_startupAction.m_action = ChaserNoAction;
    m_startupAction.m_runStamp = 0;
    return true;
}

void Chaser::setSubCueFollow(bool follow)
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    m_subCueFollow = follow;
    if (m_runner != NULL)
        m_runner->setSubCueFollow(follow);
}

bool Chaser::isSubCueHeld() const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_subCueHeld;
}

/*****************************************************************************
 * Save & Load
 *****************************************************************************/

bool Chaser::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);
    if (m_goQuantize != GoNow)
        doc->writeAttribute(QStringLiteral("GoQuantize"), goQuantizeToString(m_goQuantize));
    if (m_cueListNumber.isEmpty() == false)
        doc->writeAttribute(QStringLiteral("CueList"), m_cueListNumber);
    if (m_subCueHead)
        doc->writeAttribute(QStringLiteral("SubCueHead"), QStringLiteral("1"));
    if (m_subCueLoop)
        doc->writeAttribute(QStringLiteral("SubCueEnd"), QStringLiteral("Loop"));

    /* Save Tempo type */
    saveXMLTempoType(doc);

    /* Speed */
    saveXMLSpeed(doc);

    /* Direction */
    saveXMLDirection(doc);

    /* Run order */
    saveXMLRunOrder(doc);

    /* Speed modes */
    doc->writeStartElement(KXMLQLCChaserSpeedModes);
    doc->writeAttribute(KXMLQLCFunctionSpeedFadeIn, speedModeToString(fadeInMode()));
    doc->writeAttribute(KXMLQLCFunctionSpeedFadeOut, speedModeToString(fadeOutMode()));
    doc->writeAttribute(KXMLQLCFunctionSpeedDuration, speedModeToString(durationMode()));
    doc->writeEndElement();

    /* Steps */
    for (int i = 0; i < m_steps.count(); i++)
        m_steps.at(i).saveXML(doc, i, false);

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

bool Chaser::loadXMLSpeedModes(QXmlStreamReader &root)
{
    QXmlStreamAttributes attrs = root.attributes();
    QString str;

    str = attrs.value(KXMLQLCFunctionSpeedFadeIn).toString();
    setFadeInMode(stringToSpeedMode(str));

    str = attrs.value(KXMLQLCFunctionSpeedFadeOut).toString();
    setFadeOutMode(stringToSpeedMode(str));

    str = attrs.value(KXMLQLCFunctionSpeedDuration).toString();
    setDurationMode(stringToSpeedMode(str));
    root.skipCurrentElement();

    return true;
}

bool Chaser::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::ChaserType))
    {
        qWarning() << Q_FUNC_INFO << root.attributes().value(KXMLQLCFunctionType).toString()
                   << "is not a Chaser";
        return false;
    }

    m_goQuantize = stringToGoQuantize(root.attributes().value(QStringLiteral("GoQuantize")).toString());
    m_cueListNumber = root.attributes().value(QStringLiteral("CueList")).toString().trimmed();
    m_subCueHead = root.attributes().value(QStringLiteral("SubCueHead")).toString() == QLatin1String("1");
    m_subCueLoop = root.attributes().value(QStringLiteral("SubCueEnd")).toString()
                   .compare(QLatin1String("Loop"), Qt::CaseInsensitive) == 0;

    /* Load chaser contents */
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCBus)
        {
            m_legacyHoldBus = root.readElementText().toUInt();
        }
        else if (root.name() == KXMLQLCFunctionSpeed)
        {
            loadXMLSpeed(root);
        }
        else if (root.name() == KXMLQLCFunctionDirection)
        {
            loadXMLDirection(root);
        }
        else if (root.name() == KXMLQLCFunctionRunOrder)
        {
            loadXMLRunOrder(root);
        }
        else if (root.name() == KXMLQLCFunctionTempoType)
        {
            loadXMLTempoType(root);
        }
        else if (root.name() == KXMLQLCChaserSpeedModes)
        {
            loadXMLSpeedModes(root);
        }
        else if (root.name() == KXMLQLCFunctionStep)
        {
            //! @todo stepNumber is useless if the steps are in the wrong order
            ChaserStep step;
            int stepNumber = -1;

            if (step.loadXML(root, stepNumber, doc()) == true)
            {
                /* A missing, negative or too-large Number appends: the
                   file is untrusted and QList::insert needs 0..size(). */
                if (stepNumber < 0 || stepNumber >= m_steps.size())
                    m_steps.append(step);
                else
                    m_steps.insert(stepNumber, step);
            }
        }
        else if (root.name() == KXMLQLCChaserLegacySequence)
        {
            doc()->appendToErrorLog(QString("<b>Unsupported sequences found</b>. Please convert your project "
                                            "at <a href=https://www.qlcplus.org/sequence_migration.php>https://www.qlcplus.org/sequence_migration.php</a>"));
            root.skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown chaser tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

void Chaser::postLoad()
{
    if (m_legacyHoldBus != Bus::invalid())
    {
        quint32 value = Bus::instance()->value(m_legacyHoldBus);
        setDuration((value / MasterTimer::frequency()) * 1000);
    }

    Doc *doc = this->doc();
    Q_ASSERT(doc != NULL);

    QMutableListIterator <ChaserStep> it(m_steps);
    while (it.hasNext() == true)
    {
        ChaserStep step(it.next());
        Function *function = doc->function(step.fid);

        if (function == NULL)
            it.remove();
        else if (function->contains(id())) // forbid self-containment
            it.remove();
    }
}

/*****************************************************************************
 * Next/Previous
 * Protected ChaserRunner wrappers
 *****************************************************************************/

void Chaser::tap()
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL && durationMode() == Common)
        m_runner->tap();
}

quint32 Chaser::nextRouteSerial()
{
    quint32 s = m_routeSerial.fetch_add(1, std::memory_order_acq_rel) + 1;
    if (s == 0)                 // 0 is "no stamp"
        s = m_routeSerial.fetch_add(1, std::memory_order_acq_rel) + 1;
    return s;
}

bool Chaser::runStamped() const
{
    const quint32 stamp = m_runSerial.load(std::memory_order_acquire);
    return stamp != 0 && stamp == m_routeSerial.load(std::memory_order_acquire);
}

bool Chaser::stepRunStamped(int step) const
{
    if (step < 0)
        return false;
    const quint64 v = m_stepRun.load(std::memory_order_acquire);
    const quint32 stamp = quint32(v >> 32);
    return quint32(v) == quint32(step + 1) && stamp != 0
           && stamp == m_runSerial.load(std::memory_order_acquire) && runStamped();
}

void Chaser::stopRequested()
{
    m_stopSerial.store(m_routeSerial.load(std::memory_order_acquire), std::memory_order_release);
}

void Chaser::clearRunStamp()
{
    m_runSerial.store(0, std::memory_order_release);
    nextRouteSerial();
}

void Chaser::setAction(ChaserAction &action, bool fromRun)
{
    /* The Run's stamp, before the action is stored: the step it brings is
       seen (on the MasterTimer's thread) only after this (R1). */
    {
        const quint32 s = nextRouteSerial();
        if (fromRun)
            m_runSerial.store(s, std::memory_order_release);
        // On the action itself: the runner takes the stamp with the step.
        action.m_runStamp = fromRun ? s : 0;
    }
    /* A Back, from any route (the Run tab, a VC cue list, the pad, the
       chaser editor's Test, a web or Simple Desk step): a one-shot is
       never fired again (board Q350). Its level read now, before the Back
       is stored -- a frame between could read the Back's own 0. */
    if (action.m_action == ChaserPreviousStep && isRunning() && doc() != nullptr
        && doc()->outputRuleKeeper() != nullptr && QThread::currentThread() == doc()->thread())
        doc()->outputRuleKeeper()->noteBack();
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL && !m_restarting)
    {
        m_runner->setAction(action);
    }
    else if (action.m_action == ChaserSubNextStep || action.m_action == ChaserSubPreviousStep)
    {
        // Not playing: no sub-cues to step through.
        return;
    }
    else
    {
        m_startupAction.m_action = action.m_action;
        m_startupAction.m_stepIndex = action.m_stepIndex;
        m_startupAction.m_masterIntensity = action.m_masterIntensity;
        m_startupAction.m_stepIntensity = action.m_stepIntensity;
        m_startupAction.m_fadeMode = action.m_fadeMode;
        m_startupAction.m_subStepIndex = action.m_subStepIndex;
        m_startupAction.m_runStamp = action.m_runStamp;
    }
}

int Chaser::currentStepIndex() const
{
    int ret = m_startupAction.m_stepIndex;
    {
        QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
        if (m_runner != NULL)
            ret = m_runner->currentStepIndex();
    }
    return ret;
}

bool Chaser::holdsRemovedStep() const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_runner != NULL && m_runner->holdsRemovedStep();
}

bool Chaser::resolveLink(const QList<ChaserStep> &steps, int at, int *to, int *times)
{
    if (at < 0 || at >= steps.count())
        return false;
    const ChaserStep &step = steps.at(at);
    // A skipped step isn't in the list, nor is what it says comes after it.
    if (step.linkTo == Function::invalidId() || step.skip)
        return false;
    int target = -1;
    for (int i = 0; i < steps.count(); ++i)
        if (steps.at(i).fid == step.linkTo && (target < 0 || qAbs(i - at) < qAbs(target - at)))
            target = i;
    if (target < 0)
        return false;
    const bool loop = step.linkTimes != ChaserStep::LinkAlways;
    if (loop && target > at)
        return false;
    // To a skipped step: the first one after it that plays.
    while (target < steps.count() && steps.at(target).skip)
        ++target;
    if (target >= steps.count() || (!loop && target == at))
        return false;
    if (to != nullptr)
        *to = target;
    if (times != nullptr)
        *times = step.linkTimes;
    return true;
}

bool Chaser::hasLinks() const
{
    QMutexLocker locker(&m_stepListMutex);
    for (const ChaserStep &step : m_steps)
        if (step.linkTo != Function::invalidId())
            return true;
    return false;
}

int Chaser::cameFrom() const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_runner != NULL ? m_runner->cameFrom() : -1;
}

int Chaser::waitingStepFrom(int step) const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_runner != NULL && step >= 0 ? m_runner->waitingStepFrom(step) : step;
}

bool Chaser::currentLoop(LoopState *out) const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_runner != NULL && m_runner->currentLoop(out);
}

QList<int> Chaser::stepsAhead(int from) const
{
    QHash<quint32, int> passes;
    {
        QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
        if (m_runner != NULL)
            passes = m_runner->loopPasses();
    }
    const QList<ChaserStep> all = steps();
    QList<int> out;
    QSet<int> seen;
    int resume = -1;                // the step after a loop gone round
    int at = from;
    while (at >= 0 && at < all.count())
    {
        if (seen.contains(at))
        {
            if (resume < 0)
                break;
            at = resume;
            resume = -1;
            continue;
        }
        seen.insert(at);
        out << at;
        int to = -1, times = 0;
        if (!resolveLink(all, at, &to, &times))
            ++at;
        else if (times == ChaserStep::LinkAlways)
            at = to;
        else if (times > 0 && passes.value(all.at(at).fid) + 1 < times)
        {
            resume = at + 1;
            at = to;
        }
        else
            ++at;
    }
    return out;
}

int Chaser::computeNextStep(int currentStepIndex, bool byItself) const
{
    int ret = m_startupAction.m_stepIndex;
    {
        QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
        if (m_runner != NULL)
            ret = m_runner->computeNextStep(currentStepIndex, byItself);
    }
    return ret;
}

int Chaser::runningStepsNumber() const
{
    int ret = 0;
    {
        QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
        if (m_runner != NULL)
            ret = m_runner->runningStepsNumber();
    }
    return ret;
}

uint Chaser::currentStepDuration() const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    if (m_runner == NULL)
        return 0;
    return m_runner->currentStepDuration();
}

bool Chaser::goHeld() const
{
    QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
    return m_runner != NULL && m_runner->goHeld();
}

ChaserRunnerStep Chaser::currentRunningStep() const
{
    ChaserRunnerStep ret;
    ret.m_function = NULL;

    {
        QMutexLocker runnerLocker(const_cast<QRecursiveMutex*>(&m_runnerMutex));
        if (m_runner != NULL)
        {
            ChaserRunnerStep *step = m_runner->currentRunningStep();
            if (step != NULL)
                ret = *step;
        }
    }
    return ret;
}

bool Chaser::contains(quint32 functionId) const
{
    Doc *doc = this->doc();
    Q_ASSERT(doc != NULL);

    foreach (ChaserStep step, m_steps)
    {
        Function *function = doc->function(step.fid);
        // contains() can be called during init, function may be NULL
        if (function == NULL)
            continue;

        if (function->id() == functionId)
            return true;
        if (function->contains(functionId))
            return true;
    }

    return false;
}

QList<quint32> Chaser::components() const
{
    QList<quint32> ids;

    foreach (ChaserStep step, m_steps)
        ids.append(step.fid);

    return ids;
}

/*****************************************************************************
 * Running
 *****************************************************************************/

void Chaser::createRunner(quint32 startTime)
{
    Q_ASSERT(m_runner == NULL);

    {
        QMutexLocker stepListLocker(&m_stepListMutex);
        m_runner = new ChaserRunner(doc(), this, startTime);
    }
    // slotRunnerChanged() tells it, under m_runnerMutex.
    disconnect(this, SIGNAL(changed(quint32)), m_runner, SLOT(slotChaserChanged()));
    m_runner->moveToThread(QCoreApplication::instance()->thread());
    /* No QObject parent: this runs on the MasterTimer thread, and parenting
       it to the GUI-thread Chaser (and unparenting it in postRun's delete)
       changed the Chaser's children and sent events from the wrong thread
       (TSan M2). ~Chaser and postRun delete it themselves. */
    m_runner->setExternalClock(m_showClocked);
    m_runner->setSubCueHeld(m_subCueHeld);
    m_runner->setSubCueFollow(m_subCueFollow);
    // A start's first step (no cue asked) carries the start's stamp, if any.
    m_runner->setStartStamp(m_startupAction.m_runStamp);
    m_runner->setAction(m_startupAction);
    m_startupAction.m_action = ChaserNoAction;
    m_startupAction.m_runStamp = 0;
}

void Chaser::preRun(MasterTimer* timer)
{
    {
        QMutexLocker runnerLocker(&m_runnerMutex);
        createRunner(elapsed());
        /* Each step with the stamp it was started with, where it starts
           (first: a direct connection runs before the queued one is even
           posted) -- the runner's, from the action it took, never the live
           stamp (fifth review 2). */
        ChaserRunner *runner = m_runner;
        connect(runner, &ChaserRunner::currentStepChanged, runner, [this, runner](int step) {
            m_stepRun.store((quint64(runner->stepStamp()) << 32) | quint32(step + 1), std::memory_order_release);
        }, Qt::DirectConnection);
        connect(m_runner, SIGNAL(currentStepChanged(int)), this, SIGNAL(currentStepChanged(int)));
    }

    Function::preRun(timer);
}

void Chaser::setShowClocked(bool enable)
{
    m_showClocked = enable;
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL)
        m_runner->setExternalClock(enable);
}

void Chaser::setPause(bool enable)
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL)
    {
        // request a change of pause state at the next write call
        m_startupAction.m_action = ChaserPauseRequest;
        // use fade mode to pass through enable/disable flag
        m_startupAction.m_fadeMode = enable ? 1 : 0;
    }
    Function::setPause(enable);
}

void Chaser::write(MasterTimer* timer, QList<Universe *> universes)
{
    // Take m_runnerMutex up front: m_startupAction is written by the GUI thread
    // (setPause/setAction) under this same lock, so the pause-request read/clear
    // below must hold it too — not just the m_runner->write() call.
    QMutexLocker runnerLocker(&m_runnerMutex);

    // Being started again this tick: the run being torn down plays no more
    // (it would take the actions meant for the new one).
    if (m_restarting)
        return;

    if (isPaused() && m_startupAction.m_action != ChaserPauseRequest)
        return;

    if (m_startupAction.m_action == ChaserPauseRequest)
    {
        qDebug() << "[Chaser] Request PAUSE" << m_startupAction.m_fadeMode;
        // Straight to the runner, not as its pending action: that would
        // take the place of a GO (or a jump) asked for in the same breath
        // -- "GO cue 3" on a paused list resumed it and stayed put.
        m_runner->setPause(m_startupAction.m_fadeMode ? true : false, universes);
        m_startupAction.m_action = ChaserNoAction;
    }

    {
        QMutexLocker stepListLocker(&m_stepListMutex);
        Q_ASSERT(m_runner != NULL);

        if (m_runner->write(timer, universes) == false)
            stop(FunctionParent::master());
    }

    incrementElapsed();
}

void Chaser::postRun(MasterTimer* timer, QList<Universe *> universes)
{
    {
        QMutexLocker runnerLocker(&m_runnerMutex);
        Q_ASSERT(m_runner != NULL);

        if (isPaused())
            m_runner->setPause(false, universes);

        m_runner->postRun(timer, universes);

        /* A stop that ends the list takes the Run's stamp: what plays next
           is no GO's until a GO (R2: a start alone). Started again before
           the stop was carried out, the timer restarts it (from its first
           cue, as ever; stopped() is false then): the new run's first step
           is a Run's only if a Run action came after the stop (fifth review
           3: a GO during Fade and stop). A plain start (the web's, a VC
           button's) moves no serial: it restarts unstamped (sixth review). */
        if (!m_restarting)
        {
            const quint32 run = m_runSerial.load(std::memory_order_acquire);
            if (stopped())
                clearRunStamp();
            else if (run != 0 && runStamped()
                     && run != m_stopSerial.load(std::memory_order_acquire)
                     && m_startupAction.m_runStamp == 0)
                m_startupAction.m_runStamp = run;
        }

        delete m_runner;
        m_runner = NULL;
        // The new run (if one is starting) takes m_startupAction.
        m_restarting = false;
    }

    Function::postRun(timer, universes);
}

/*****************************************************************************
 * Intensity
 *****************************************************************************/

int Chaser::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    if (attrIndex == Intensity)
    {
        QMutexLocker runnerLocker(&m_runnerMutex);
        QMutexLocker stepListLocker(&m_stepListMutex);
        if (m_runner != NULL)
        {
            m_runner->adjustStepIntensity(getAttributeValue(Function::Intensity));
        }
        else
        {
            m_startupAction.m_masterIntensity = getAttributeValue(Function::Intensity);
        }
    }

    return attrIndex;
}

void Chaser::adjustStepIntensity(qreal fraction, int stepIndex, FadeControlMode fadeControl)
{
    QMutexLocker runnerLocker(&m_runnerMutex);
    if (m_runner != NULL)
    {
        m_runner->adjustStepIntensity(fraction, stepIndex, fadeControl);
    }
    else
    {
        m_startupAction.m_masterIntensity = getAttributeValue(Function::Intensity);
        m_startupAction.m_stepIntensity = fraction;
    }
}
