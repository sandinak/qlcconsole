/*
  Q Light Controller Plus - qlcconsole
  stagemachines.cpp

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

#include <QSet>

#include "programmercontroller.h"
#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "stagemachines.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "showcontrol.h"
#include "collection.h"
#include "qlcchannel.h"
#include "cueoutput.h"
#include "universe.h"
#include "scenery.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "crewcalls.h"
#include "doc.h"

StageMachines::StageMachines(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    // Any edit of the show: a scene, a look, a group, the patch.
    auto forget = [this]() {
        m_setBy.clear();
        m_handMoves.clear();
    };
    connect(doc, &Doc::modified, this, forget);
    connect(doc, &Doc::functionChanged, this, forget);
    connect(doc, &Doc::functionRemoved, this, forget);
    connect(doc, &Doc::fixtureChanged, this, forget);
    connect(doc, &Doc::cleared, this, forget);
    connect(doc, &Doc::loaded, this, forget);
    // Another show: nobody was told anything.
    connect(doc, &Doc::cleared, this, [this]() {
        m_handPoses.clear();
        m_handCalls.clear();
        m_seenList = 0xFFFFFFFF;
        m_seenStep = m_seenSub = -1;
        emit handCallsChanged();
    });
}

QList<Fixture *> StageMachines::machines() const
{
    QList<Fixture *> list;
    for (Fixture *fx : m_doc->fixtures())
    {
        const Fixture::Behaviour b = FixtureRest::behaviour(fx);
        if (b == Fixture::MachineryBehaviour || b == Fixture::OneShotBehaviour)
            list << fx;
    }
    return list;
}

QByteArray StageMachines::levelsNow(Fixture *fixture, QList<quint32> *htp) const
{
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    if (!fixture->isPatched() || fixture->universe() >= quint32(universes.count()))
        return fixture->channelValues();        // only drawn
    const Universe *u = universes.at(int(fixture->universe()));
    QByteArray now(int(fixture->channels()), char(0));
    for (quint32 c = 0; c < fixture->channels(); ++c)
    {
        const Universe::ChannelSnapshot snap = u->channelSnapshot(int(fixture->address() + c));
        now[int(c)] = char(snap.preGM);
        if (htp != nullptr && (snap.mask & Universe::HTP))
            htp->append(c);
    }
    return now;
}

/*****************************************************************************
 * In words
 *****************************************************************************/

QString StageMachines::poseText(const Fixture *fixture, const QByteArray &values)
{
    auto percent = [&](quint32 c) {
        return qRound((int(c) < values.size() ? uchar(values.at(int(c))) : 0) * 100.0 / 255.0);
    };
    if (Scenery::isCurtainFixture(fixture))
    {
        const Scenery::Pose pose = Scenery::poseFromValues(fixture->fixtureMode(), values);
        // A plain dimmer or relay that drives one has no mode to read.
        const int open = fixture->fixtureMode() == nullptr ? percent(0) : qRound(pose.open * 100.0);
        const int flown = fixture->fixtureMode() == nullptr ? 0 : qRound(pose.fly * 100.0);
        if (flown >= 100)
            return tr("flown out");
        const QString across = open >= 100 ? tr("open") : open <= 0 ? tr("closed") : tr("%1% open").arg(open);
        return flown > 0 ? tr("%1, flown %2%").arg(across).arg(flown) : across;
    }
    if (fixture->channels() == 1)
        return tr("at %1%").arg(percent(0));
    QStringList parts;
    for (quint32 c = 0; c < fixture->channels(); ++c)
    {
        const QLCChannel *ch = fixture->channel(c);
        if (ch != nullptr && ch->controlByte() == QLCChannel::MSB)
            parts << tr("%1 %2%").arg(ch->name()).arg(percent(c));
    }
    return parts.join(QStringLiteral(", "));
}

/*****************************************************************************
 * What the cues set
 *****************************************************************************/

const StageMachines::Levels &StageMachines::setBy(quint32 functionId) const
{
    const auto known = m_setBy.constFind(functionId);
    if (known != m_setBy.constEnd())
        return known.value();
    Levels levels;
    m_setBy.insert(functionId, levels);         // a collection in itself ends here
    const Function *f = m_doc->function(functionId);
    if (const Collection *all = qobject_cast<const Collection *>(f))
    {
        for (quint32 member : all->functions())
        {
            const Levels part = setBy(member);
            for (auto fx = part.constBegin(); fx != part.constEnd(); ++fx)
                for (auto c = fx.value().constBegin(); c != fx.value().constEnd(); ++c)
                    levels[fx.key()].insert(c.key(), c.value());
        }
    }
    else if (const Scene *scene = qobject_cast<const Scene *>(f))
    {
        // Few scenes touch a machine: the rest are never worked out.
        QSet<quint32> touched;
        for (const SceneValue &sv : scene->values())
            touched.insert(sv.fxi);
        for (quint32 id : scene->fixtures())
            touched.insert(id);
        for (quint32 gid : scene->fixtureGroups())
            if (const FixtureGroup *group = m_doc->fixtureGroup(gid))
                for (quint32 id : group->fixtureList())
                    touched.insert(id);
        QList<quint32> ours;
        for (Fixture *fx : machines())
            if (touched.contains(fx->id()))
                ours << fx->id();
        if (!ours.isEmpty())
        {
            const QHash<quint32, QHash<quint32, uchar> > out = CueOutput::compute(m_doc, functionId);
            for (quint32 id : ours)
            {
                const QHash<quint32, uchar> set = out.value(id);
                for (auto c = set.constBegin(); c != set.constEnd(); ++c)
                    levels[id].insert(c.key(), c.value());
            }
        }
    }
    // Others (an effect, a chaser) move by themselves: no one value.
    return m_setBy.insert(functionId, levels).value();
}

StageMachines::Levels StageMachines::setByStep(const Chaser *list, int step, int subCue, bool ownLook) const
{
    const QList<ChaserStep> steps = list->steps();
    if (step < 0 || step >= steps.count())
        return Levels();
    const Chaser *inner = steps.at(step).subCues == ChaserStep::Auto ? nullptr
                          : qobject_cast<const Chaser *>(m_doc->function(steps.at(step).fid));
    if (inner == nullptr)
        return setBy(steps.at(step).fid);
    if (subCue < 0 && ownLook && inner->subCueHead() && inner->stepsCount() > 0)
        return setBy(inner->steps().first().fid);
    subCue = inner->subCueStepIndex(subCue);
    Levels levels;
    const QList<ChaserStep> subs = inner->steps();
    for (int i = 0; i < subs.count() && (subCue < 0 || i <= subCue); ++i)
    {
        if (inner->isStepSkipped(i) && i != subCue)
            continue;
        const Levels part = setBy(subs.at(i).fid);
        for (auto fx = part.constBegin(); fx != part.constEnd(); ++fx)
            for (auto c = fx.value().constBegin(); c != fx.value().constEnd(); ++c)
                levels[fx.key()].insert(c.key(), c.value());
        if (subCue < 0 && steps.at(step).subCues != ChaserStep::SubGoFollow)
            break;
    }
    return levels;
}

/*****************************************************************************
 * Held since
 *****************************************************************************/

const Chaser *StageMachines::playing() const
{
    const ShowTreeController *st = m_doc->showTree();
    const Chaser *found = nullptr;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.isSubCues() || l.looks)
                continue;
            const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(l.chaser));
            if (c == nullptr || !c->isRunning() || c->startedOnlyByPreview())
                continue;
            if (p.id == m_doc->currentProduction())
                return c;
            if (found == nullptr)
                found = c;
        }
    return found;
}

QString StageMachines::heldText(Fixture *fixture, const Chaser *list) const
{
    // Its channels say where the cue wants it, not where it is.
    if (isHandMoved(fixture))
    {
        followHandMoves();
        const auto call = m_handCalls.constFind(fixture->id());
        if (call == m_handCalls.constEnd())
            return tr("%1: moved by hand, not called yet").arg(fixture->name());
        return (call->done ? tr("%1: %2, held since %3") : tr("%1: called %2 in %3"))
            .arg(fixture->name(), call->move.to, call->cue);
    }
    const QByteArray now = levelsNow(fixture);
    const QString where = tr("%1: %2").arg(fixture->name(), poseText(fixture, now));
    // The desk is over a Park.
    const OutputRuleKeeper *rules = m_doc->outputRuleKeeper();     // null while the show closes (~Doc)
    if (rules != nullptr && rules->deskMovesMachine(fixture->id()))
        return tr("%1, set on Simple Desk").arg(where);
    if (m_doc->programmer()->isFixtureParked(fixture->id()))
        return tr("%1, parked").arg(where);
    if (list == nullptr)
        return tr("%1, held").arg(where);

    /* Back from the cue playing, over the skipped ones: the cues that set it
       where it is now, up to the first that set it elsewhere. */
    const int at = list->currentStepIndex();
    int since = -1;
    for (int k = at; k >= 0; --k)
    {
        if (k != at && list->isStepSkipped(k))
            continue;
        const QMap<quint32, uchar> set = setByStep(list, k, k == at ? list->currentSubCueIndex() : -1)
                                             .value(fixture->id());
        if (set.isEmpty())
            continue;
        QByteArray there = now;
        for (auto c = set.constBegin(); c != set.constEnd(); ++c)
            if (int(c.key()) < there.size())
                there[int(c.key())] = char(c.value());
        if (there != now)
            break;
        since = k;
    }
    // Moving, or put there by hand: no cue to name.
    if (since < 0)
        return where;
    const QString cue = list->stepCue(since);
    if (since == at)
        return tr("%1, set in this cue").arg(where);
    return tr("%1, held since %2").arg(where, cue.isEmpty() ? QString::number(since + 1) : cue);
}

QStringList StageMachines::held() const
{
    QStringList lines;
    const QList<Fixture *> all = machines();
    if (all.isEmpty())
        return lines;
    const Chaser *list = playing();
    QSet<quint32> used;
    if (list != nullptr)
        for (const ChaserStep &step : list->steps())
        {
            const Function *f = m_doc->function(step.fid);
            QList<quint32> plays { step.fid };
            if (const Chaser *inner = qobject_cast<const Chaser *>(f))
                for (const ChaserStep &sub : inner->steps())
                    plays << sub.fid;
            for (quint32 fid : plays)
                for (quint32 id : setBy(fid).keys())
                    used.insert(id);
        }
    for (Fixture *fx : all)
        if (used.contains(fx->id()) || m_handCalls.contains(fx->id()) || levelsNow(fx).count(char(0)) != int(fx->channels()))
            lines << heldText(fx, list);
    return lines;
}

QString StageMachines::held(quint32 fixtureId) const
{
    for (Fixture *fx : machines())
        if (fx->id() == fixtureId)
            return heldText(fx, playing());
    return QString();
}

/*****************************************************************************
 * What a press moves
 *****************************************************************************/

/* As ChaserRunner::isNextStep(): a step that is not it is played as if the
   list had run from the top. */
bool StageMachines::isNextStep(const Chaser *list, int to, bool wrap)
{
    if (list->direction() != Function::Forward
        || (list->runOrder() != Function::SingleShot && list->runOrder() != Function::Loop))
        return true;
    if (!list->isRunning())
        return to == list->firstPlayableStep();
    const int from = list->currentStepIndex();
    if (list->isStepSkipped(from))
        return false;
    int next = from + 1;
    while (next < list->stepsCount() && list->isStepSkipped(next))
        ++next;
    if (next >= list->stepsCount())
        next = wrap && list->runOrder() == Function::Loop ? list->firstPlayableStep() : -1;
    return to == next;
}

QString StageMachines::moves(const Chaser *list, int step, int subCue, bool jump, bool back) const
{
    const Levels own = setByStep(list, step, subCue);
    // The steps before, last first: read only on a jump (ChaserRunner::restack()).
    QList<Levels> before;
    if (jump)
        for (int k = step - 1; k >= 0; --k)
            if (!list->isStepSkipped(k))
                before << setByStep(list, k);

    QStringList said;
    for (Fixture *fx : machines())
    {
        if (back && FixtureRest::behaviour(fx) == Fixture::OneShotBehaviour)
            continue;
        if (isHandMoved(fx))
            continue;               // no GO moves it: goCalls()
        if (m_doc->programmer()->isFixtureParked(fx->id()))
            continue;               // no GO moves it
        QList<quint32> htp;
        const QByteArray now = levelsNow(fx, &htp);
        QByteArray then = now;
        // A dimmer nothing sets falls to zero; any other channel stays.
        for (quint32 c : std::as_const(htp))
            then[int(c)] = 0;
        QMap<quint32, uchar> set = own.value(fx->id());
        for (const Levels &earlier : std::as_const(before))
        {
            const QMap<quint32, uchar> was = earlier.value(fx->id());
            for (auto c = was.constBegin(); c != was.constEnd(); ++c)
                if (!set.contains(c.key()) && !htp.contains(c.key()))
                    set.insert(c.key(), c.value());
        }
        for (auto c = set.constBegin(); c != set.constEnd(); ++c)
            if (int(c.key()) < then.size())
                then[int(c.key())] = char(c.value());
        // The Simple Desk is over the cue: what it holds stays.
        const OutputRuleKeeper *rules = m_doc->outputRuleKeeper();     // null while the show closes (~Doc)
        const QMap<quint32, uchar> desk = rules != nullptr ? rules->deskMachineLevels(fx->id())
                                                           : QMap<quint32, uchar>();
        for (auto c = desk.constBegin(); c != desk.constEnd(); ++c)
            if (int(c.key()) < then.size())
                then[int(c.key())] = char(c.value());
        const QString from = poseText(fx, now), to = poseText(fx, then);
        if (from != to)
        {
            said << tr("%1: %2 to %3").arg(fx->name(), from, to);
            continue;
        }
        /* Set by a later cue only: a jump back over it puts it where the list
           found it when it started (the runner's to know). */
        if (jump && set.isEmpty() && desk.isEmpty() && list->isRunning())
            for (int k = step + 1; k <= list->currentStepIndex(); ++k)
                if (setByStep(list, k).contains(fx->id()))
                {
                    said << tr("%1: %2 to where it was when the list started").arg(fx->name(), from);
                    break;
                }
    }
    return said.join(QStringLiteral("; "));
}

QString StageMachines::goMoves(const Chaser *list) const
{
    if (list == nullptr || machines().isEmpty())
        return QString();
    const ShowControl *sc = m_doc->showControl();
    const int step = sc->standbyStep(list);
    if (step < 0)
        return QString();
    const bool jump = !isNextStep(list, step, sc->loadedStep(list->id()) < 0);
    return moves(list, step, sc->standbySubCue(list), jump, false);
}

int StageMachines::backStep(const Chaser *list)
{
    // The step ShowControl's Back goes to.
    const int count = list->stepsCount();
    const int dir = list->direction() == Function::Backward ? 1 : -1;
    auto playable = [&](int i) {
        while (i >= 0 && i < count && list->isStepSkipped(i))
            i += dir;
        return i >= 0 && i < count ? i : -1;
    };
    const int from = list->currentStepIndex();
    int to = list->holdsRemovedStep() ? from
           : list->cameFrom() >= 0 ? list->cameFrom() : playable(from + dir);
    if (to < 0 && list->runOrder() == Function::Loop)
        to = playable(dir < 0 ? count - 1 : 0);
    return list->waitingStepFrom(to);
}

QString StageMachines::backMoves(const Chaser *list) const
{
    if (list == nullptr || !list->isRunning() || machines().isEmpty())
        return QString();
    const int to = backStep(list);
    return to < 0 ? QString() : moves(list, to, -1, !isNextStep(list, to, false), true);
}

/*****************************************************************************
 * Moved by a person
 *****************************************************************************/

QString StageMachines::HandMove::standbyText() const
{
    // tr() of its own: a struct in a QObject has none.
    const QString what = to == StageMachines::tr("open")     ? StageMachines::tr("pull open")
                         : to == StageMachines::tr("closed") ? StageMachines::tr("pull closed")
                                                             : StageMachines::tr("move to: %1").arg(to);
    const QString line = StageMachines::tr("%1: %2").arg(name, what);
    return at.isEmpty() ? line : StageMachines::tr("%1 at %2").arg(line, at);
}

QString StageMachines::HandMove::goText() const
{
    return at.isEmpty() ? standbyText() : StageMachines::tr("WAIT for %1: %2").arg(at, HandMove{
                              fixture, station, name, to, QString() }.standbyText());
}

bool StageMachines::isHandMoved(const Fixture *fixture)
{
    return fixture != nullptr && fixture->isMovedByPerson()
           && FixtureRest::behaviour(fixture) == Fixture::MachineryBehaviour;
}

bool StageMachines::hasHandMoved() const
{
    for (const Fixture *fx : m_doc->fixtures())
        if (isHandMoved(fx))
            return true;
    return false;
}

void StageMachines::take(const Levels &set, const QString &at, Levels *poses, HandMoves *moves) const
{
    auto text = [](const Fixture *fx, const QMap<quint32, uchar> &levels) {
        QByteArray values(int(fx->channels()), char(0));
        for (auto c = levels.constBegin(); c != levels.constEnd(); ++c)
            if (int(c.key()) < values.size())
                values[int(c.key())] = char(c.value());
        return poseText(fx, values);
    };
    for (const Fixture *fx : m_doc->fixtures())
    {
        const auto its = set.constFind(fx->id());
        if (its == set.constEnd() || its->isEmpty() || !isHandMoved(fx))
            continue;
        const bool known = poses->contains(fx->id());
        QMap<quint32, uchar> &pose = (*poses)[fx->id()];
        const QString from = text(fx, pose);
        for (auto c = its->constBegin(); c != its->constEnd(); ++c)
            pose.insert(c.key(), c.value());
        const QString to = text(fx, pose);
        // Nobody knows where it is before its first cue: that one always calls.
        if (moves != nullptr && (!known || from != to))
            moves->append({ fx->id(), fx->movedByStation(), fx->name(), to, at });
    }
}

void StageMachines::takeStep(const Chaser *list, int step, Levels *poses, HandMoves *moves) const
{
    take(setByStep(list, step, -1, true), QString(), poses, moves);
    // The sub-cues after it, each with its number.
    if (list->isSubGoStep(step))
        for (int sub = list->goPlaysFirstSubCue(step) ? 1 : 0; sub < list->subCueCount(step); ++sub)
            take(setByStep(list, step, sub), list->subCue(step, sub), poses, moves);
}

StageMachines::HandMoves StageMachines::handMoves(const Chaser *list, int step) const
{
    if (list == nullptr || !hasHandMoved())
        return HandMoves();
    auto known = m_handMoves.constFind(list->id());
    if (known == m_handMoves.constEnd())
    {
        QHash<int, HandMoves> all;
        Levels poses;
        for (int k = 0; k < list->stepsCount(); ++k)
        {
            if (list->isStepSkipped(k))
                continue;
            HandMoves asks;
            takeStep(list, k, &poses, &asks);
            if (!asks.isEmpty())
                all.insert(k, asks);
        }
        known = m_handMoves.insert(list->id(), all);
    }
    return known->value(step);
}

void StageMachines::takeFromNow(const Chaser *list, int step, int subCue, Levels *poses, HandMoves *moves) const
{
    /* On to a later cue: what each on the way sets. Back, or into a list
       that wasn't playing: as if it had run from the top (the runner's
       restack()). One move at most is asked for: from here to there. */
    Levels there = *poses;
    const bool on = list->id() == m_seenList && m_seenStep >= 0 && list->isRunning() && step >= m_seenStep;
    if (!on)
        there.clear();
    for (int k = on ? m_seenStep + 1 : 0; k < step; ++k)
        if (!list->isStepSkipped(k))
            take(setByStep(list, k), QString(), &there, nullptr);
    take(setByStep(list, step, subCue, true), QString(), &there, nullptr);
    take(there, QString(), poses, moves);
}

QHash<int, StageMachines::HandMoves> StageMachines::handMovesAhead(const Chaser *list, const QList<int> &steps) const
{
    QHash<int, HandMoves> all;
    if (list == nullptr || steps.isEmpty() || !hasHandMoved())
        return all;
    followHandMoves();
    Levels poses = m_handPoses;
    bool first = true;
    for (int step : steps)
    {
        if (list->isStepSkipped(step))
            continue;
        HandMoves asks;
        if (first)
            takeFromNow(list, step, -1, &poses, &asks);
        first = false;
        // Its own look again asks for nothing; its sub-cues may.
        takeStep(list, step, &poses, &asks);
        if (!asks.isEmpty() && !all.contains(step))     // a loop comes round again
            all.insert(step, asks);
    }
    return all;
}

StageMachines::HandMoves StageMachines::handMovesLeft(const Chaser *list) const
{
    HandMoves asks;
    if (list == nullptr || !list->isRunning() || list->holdsRemovedStep() || !hasHandMoved())
        return asks;
    followHandMoves();
    const int step = list->currentStepIndex();
    Levels poses = m_handPoses;
    if (list->isSubGoStep(step))
        for (int sub = list->currentSubCueIndex() + 1; sub < list->subCueCount(step); ++sub)
            take(setByStep(list, step, sub), list->subCue(step, sub), &poses, &asks);
    return asks;
}

void StageMachines::followHandMoves() const
{
    const Chaser *list = playing();
    if (list == nullptr || list->holdsRemovedStep())
        return;
    const int step = list->currentStepIndex(), sub = list->currentSubCueIndex();
    if (step < 0 || (list->id() == m_seenList && step == m_seenStep && sub == m_seenSub))
        return;
    HandMoves asks;
    if (hasHandMoved())
        takeFromNow(list, step, sub, &m_handPoses, &asks);
    m_seenList = list->id();
    m_seenStep = step;
    m_seenSub = sub;
    if (asks.isEmpty())
        return;
    const QString subCue = sub >= 0 ? list->subCue(step, sub) : QString();
    QString cue = subCue.isEmpty() ? list->stepCue(step) : subCue;
    if (cue.isEmpty())
        cue = QString::number(step + 1);
    for (const HandMove &move : std::as_const(asks))
        m_handCalls.insert(move.fixture, { move, ++m_lastSerial, list->id(), step, cue, false });
    emit const_cast<StageMachines *>(this)->handCallsChanged();
}

QList<StageMachines::HandCall> StageMachines::handCalls() const
{
    followHandMoves();
    QList<HandCall> calls;
    for (const Fixture *fx : m_doc->fixtures())
        if (isHandMoved(fx) && m_handCalls.contains(fx->id()))
        {
            HandCall call = m_handCalls.value(fx->id());
            // As it is now: renamed, or given to somebody else since.
            call.move.name = fx->name();
            call.move.station = fx->movedByStation();
            calls << call;
        }
    return calls;
}

bool StageMachines::confirmHandMove(quint32 fixture, quint32 serial)
{
    followHandMoves();
    const auto call = m_handCalls.find(fixture);
    if (call == m_handCalls.end() || call->serial != serial || call->done)
        return false;
    call->done = true;
    emit handCallsChanged();
    return true;
}

QString StageMachines::callsText(const HandMoves &moves) const
{
    QStringList said;
    for (const HandMove &move : moves)
    {
        const QString who = m_doc->crewCalls()->stationName(move.station);
        said << tr("%1 (%2)").arg(move.standbyText(), who.isEmpty() ? tr("no crew station") : who);
    }
    return said.join(QStringLiteral("; "));
}

QString StageMachines::goCalls(const Chaser *list) const
{
    if (list == nullptr || !hasHandMoved())
        return QString();
    const int step = m_doc->showControl()->standbyStep(list);
    if (step < 0)
        return QString();
    followHandMoves();
    Levels poses = m_handPoses;
    HandMoves asks;
    takeFromNow(list, step, m_doc->showControl()->standbySubCue(list), &poses, &asks);
    return callsText(asks);
}

QString StageMachines::backCalls(const Chaser *list) const
{
    if (list == nullptr || !list->isRunning() || !hasHandMoved())
        return QString();
    const int step = backStep(list);
    if (step < 0)
        return QString();
    followHandMoves();
    Levels poses = m_handPoses;
    HandMoves asks;
    takeFromNow(list, step, -1, &poses, &asks);
    return callsText(asks);
}
