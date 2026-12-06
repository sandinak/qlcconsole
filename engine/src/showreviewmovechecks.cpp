/*
  Q Light Controller Plus - qlcconsole
  showreviewmovechecks.cpp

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

/* Show Review's movement checks (docs/design/SHOW_REVIEW.md section 3.1):
   MOV-01 moves in light, MOV-02 can't move in black, MOV-08 not marked
   before its first cue. They read each cue's resolved Position and Dimmer
   per head and use MoveSpeed for how long the move really takes. */

#include <QCoreApplication>
#include <QHash>
#include <algorithm>

#include "showreviewcontext.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "qlcpalette.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "areacover.h"
#include "aimsolver.h"
#include "panturn.h"
#include "scene.h"
#include "fixturegroup.h"
#include "movespeed.h"
#include "function.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowReview", text);
}

static QString trn(const char *text, int n)
{
    return QCoreApplication::translate("ShowReview", text, nullptr, n);
}

namespace
{
/** Where a head is, and whether it is lit, in one cue. */
struct Head
{
    bool hasPos = false;
    double pan = 0.0;
    double tilt = 0.0;
    bool hasDim = false;
    int dim = 0;                //!< 0..255, highest of the layers that light it
    bool lit() const { return hasDim && dim > 0; }
    bool dark() const { return !hasDim || dim == 0; }
};

/** Below this a "move" is the same place to the eye (degrees). */
const double kSameSpotDeg = 2.0;
/** A head with no position set sits at the middle of its range. */
const double kHome = 0.5;

QList<QPair<const Production *, const CueList *>> plainLists(Doc *doc)
{
    QList<QPair<const Production *, const CueList *>> lists;
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues())
                lists << qMakePair(&p, &l);
    return lists;
}

bool isMover(const Fixture *fx)
{
    return fx != nullptr
           && (fx->channelNumber(QLCChannel::Pan, QLCChannel::MSB) != QLCChannel::invalid()
               || fx->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) != QLCChannel::invalid())
           && QLCPalette::fixtureHasDimmer(fx);
}

/** The movers of one cue, resolved: Position (later layers win) and Dimmer
 *  (the brightest layer). */
QHash<quint32, Head> headsOf(ReviewContext &ctx, const ResolvedCue &cue,
                             QHash<QPair<quint32, quint32>, QList<SceneValue>> &cache)
{
    Doc *doc = ctx.doc();
    QHash<quint32, Head> heads;
    for (const ResolvedLayer &layer : cue.layers)
    {
        if (layer.target.isOpaque() || layer.release)
            continue;
        const QList<quint32> fixtures = ctx.targetFixtures(layer.target);
        const auto dimIt = layer.values.constFind(KeyDimmer);
        const auto posIt = layer.values.constFind(KeyPosition);
        for (quint32 fid : fixtures)
        {
            Fixture *fx = doc->fixture(fid);
            if (!isMover(fx))
                continue;
            Head &h = heads[fid];
            if (dimIt != layer.values.constEnd())
            {
                const Look &look = dimIt.value().look;
                const int v = look.none ? 0 : QLCPalette::lookDimmerValue(doc, look.palettes);
                if (v >= 0)
                {
                    h.hasDim = true;
                    h.dim = qMax(h.dim, v);
                }
            }
            if (posIt != layer.values.constEnd() && !posIt.value().look.none)
            {
                for (quint32 pid : posIt.value().look.palettes)
                {
                    QLCPalette *pal = doc->palette(pid);
                    if (pal == nullptr)
                        continue;
                    const QPair<quint32, quint32> key(pid, fid);
                    auto c = cache.find(key);
                    if (c == cache.end())
                        c = cache.insert(key, pal->valuesFromFixtures(doc, { fid }));
                    double pan, tilt;
                    bool hasPan, hasTilt;
                    MoveSpeed::positionOf(fx, c.value(), pan, tilt, hasPan, hasTilt);
                    if (hasPan) { h.pan = pan; h.hasPos = true; }
                    if (hasTilt) { h.tilt = tilt; h.hasPos = true; }
                }
            }
        }
    }
    return heads;
}

double degreesMoved(const Fixture *fx, const Head &a, const Head &b)
{
    // Degrees along the pointing band (a banded head's DMX range is not its travel).
    return MoveSpeed::travelMs(fx, a.pan, a.tilt, b.pan, b.tilt) * MoveSpeed::degreesPerSecond(fx) / 1000.0;
}

QString secs(double ms)
{
    return QString::number(ms / 1000.0, 'f', 1);
}

QString names(ReviewContext &ctx, const QList<quint32> &ids, int max = 3)
{
    QStringList n;
    for (int i = 0; i < ids.count() && i < max; ++i)
        n << ctx.fixtureName(ids.at(i));
    QString s = n.join(QStringLiteral(", "));
    if (ids.count() > max)
        s = trn("%1 and %n more", ids.count() - max).arg(s);
    return s;
}

struct Mover
{
    quint32 fid;
    double deg;
    double ms;
};

QStringList keysFor(const CueList &list, const Cue &cue, const QList<Mover> &movers)
{
    QStringList keys { QStringLiteral("list:%1/cue:%2").arg(list.id).arg(cue.id) };
    for (const Mover &m : movers)
        keys << QStringLiteral("fx:%1").arg(m.fid);
    return keys;
}

QByteArray printOf(const QList<Mover> &movers)
{
    QStringList ids;
    for (const Mover &m : movers)
        ids << QString::number(m.fid);
    return ids.join(QLatin1Char(',')).toUtf8();
}

/** The slowest head of a group and its names, for a message. */
void summary(ReviewContext &ctx, QList<Mover> &movers, QString &who, double &deg, double &ms)
{
    std::sort(movers.begin(), movers.end(), [](const Mover &a, const Mover &b) { return a.fid < b.fid; });
    QList<quint32> ids;
    deg = ms = 0;
    for (const Mover &m : movers)
    {
        ids << m.fid;
        deg = qMax(deg, m.deg);
        ms = qMax(ms, m.ms);
    }
    who = names(ctx, ids);
}

/** One walk for the three checks; @a which is 1, 2 or 8. */
void walk(ReviewContext &ctx, QList<ReviewFinding> &out, int which)
{
    Doc *doc = ctx.doc();
    const bool showMib = doc->programmer() != nullptr && doc->programmer()->isAutoMoveInBlack();
    const int darkGap = doc->programmer() != nullptr ? doc->programmer()->moveInBlackDarkGapMs() : 800;
    QHash<QPair<quint32, quint32>, QList<SceneValue>> cache;

    for (const auto &pl : plainLists(doc))
    {
        const CueList &list = *pl.second;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        if (res.count() != list.cues.count())
            continue;
        QHash<int, QHash<quint32, Head>> state;     // by cue index, built on demand
        auto headsAt = [&](int i) -> const QHash<quint32, Head> & {
            auto it = state.find(i);
            if (it == state.end())
                it = state.insert(i, headsOf(ctx, res.at(i), cache));
            return it.value();
        };
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            if (cue.skip)
                continue;
            const int before = playedBefore(list, i);
            const QHash<quint32, Head> &now = headsAt(i);
            QHash<quint32, Head> none;
            const QHash<quint32, Head> &prev = before >= 0 ? headsAt(before) : none;

            QList<Mover> moving;                    // MOV-01
            QList<Mover> late;                      // MOV-02
            QList<Mover> unmarked;                  // MOV-08
            for (auto it = now.constBegin(); it != now.constEnd(); ++it)
            {
                const Fixture *fx = doc->fixture(it.key());
                const Head &h = it.value();
                if (!h.hasPos)
                    continue;
                const auto pit = prev.constFind(it.key());
                const bool hadPrev = pit != prev.constEnd();
                const Head p = hadPrev ? pit.value() : Head();
                if (which == 8)
                {
                    const bool firstCue = before < 0;
                    const bool block = effectiveMode(list, cue) == CueMode::Block;
                    if (!h.lit() || !(firstCue || block))
                        continue;
                    if (hadPrev && p.hasPos && (p.lit() || p.hasDim))
                        continue;                   // the cue before positioned it: MOV-01 / MOV-02
                    Head from;
                    from.pan = from.tilt = kHome;
                    if (hadPrev && p.hasPos)
                        from = p;
                    const double deg = degreesMoved(fx, from, h);
                    if (deg >= kSameSpotDeg)
                        unmarked << Mover{ it.key(), deg, MoveSpeed::travelMs(fx, from.pan, from.tilt, h.pan, h.tilt) };
                    continue;
                }
                if (!hadPrev || !p.hasPos || !h.lit())
                    continue;
                const double deg = degreesMoved(fx, p, h);
                if (deg < kSameSpotDeg)
                    continue;
                const double ms = MoveSpeed::travelMs(fx, p.pan, p.tilt, h.pan, h.tilt);
                if (which == 1 && p.lit())
                    moving << Mover{ it.key(), deg, ms };
                else if (which == 2 && p.hasDim && p.dark())
                    late << Mover{ it.key(), deg, ms };
            }

            const QString cueName = ctx.cueText(list, i);
            const QVariantList jump = QVariantList() << cue.id;
            if (!moving.isEmpty())
            {
                QString who;
                double deg, ms;
                summary(ctx, moving, who, deg, ms);
                out << ReviewContext::make(QStringLiteral("MOV-01"), ReviewFinding::Warning,
                    trn("%1 move while lit into %2 (up to %3 degrees, about %4 s to travel). Move %n "
                        "head(s) in the cue before, or accept a live move.", moving.count())
                        .arg(who, cueName).arg(qRound(deg)).arg(secs(ms)),
                    keysFor(list, cue, moving), printOf(moving), QStringLiteral("cue"), jump);
            }
            if (!late.isEmpty())
            {
                // Why it can't be hidden: off for the show, the list or the cue, or no time.
                const bool allowed = effectiveMoveInBlack(showMib, list.moveInBlack, cue.noMoveInBlack);
                const Cue &prevCue = list.cues.at(before);
                // The dark cue before waits for GO (Function::infiniteSpeed()), or goes on after its hold.
                const bool waits = prevCue.hold == Function::infiniteSpeed();
                QString why;
                QList<Mover> bad;
                if (!allowed)
                {
                    bad = late;
                    why = cue.noMoveInBlack ? tr("this cue says not to move in black")
                          : list.moveInBlack == MoveInBlack::Off ? tr("move in black is off for this list")
                          : tr("move in black is off for the show");
                }
                else if (!waits)
                {
                    for (const Mover &m : late)
                        if (double(prevCue.hold) < qMax(double(darkGap), m.ms))
                            bad << m;
                    if (!bad.isEmpty())
                        why = tr("only %1 s of dark before it").arg(secs(double(prevCue.hold)));
                }
                if (!bad.isEmpty())
                {
                    QString who;
                    double deg, ms;
                    summary(ctx, bad, who, deg, ms);
                    out << ReviewContext::make(QStringLiteral("MOV-02"), ReviewFinding::Warning,
                        trn("%1 move into %2 in the dark but can't move in black: %3 (they need %4 s). "
                            "They'll be seen arriving.", bad.count())
                            .arg(who, cueName, why, secs(qMax(double(darkGap), ms))),
                        keysFor(list, cue, bad), printOf(bad), QStringLiteral("cue"), jump);
                }
            }
            if (!unmarked.isEmpty())
            {
                QString who;
                double deg, ms;
                summary(ctx, unmarked, who, deg, ms);
                out << ReviewContext::make(QStringLiteral("MOV-08"), ReviewFinding::Warning,
                    trn("%1 lights %2 but nothing sets their position before it: they'll swing in from "
                        "where they are (up to %3 degrees). Add a preset cue before it, or mark them.",
                        unmarked.count())
                        .arg(cueName, who).arg(qRound(deg)),
                    keysFor(list, cue, unmarked), printOf(unmarked), QStringLiteral("cue"), jump);
            }
        }
    }
}

/* MOV-13: an Aim look at an area that leaves part of it dark. Said in the
   cue that sets the aim (not every cue it tracks through), once per layer. */
void mov13(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    MonitorProperties *mp = doc->monitorProperties();
    ShowTreeController *st = doc->showTree();
    if (mp == nullptr || st == nullptr)
        return;
    bool anyArea = false;
    for (const StageTarget *t : mp->stageTargets())
        anyArea = anyArea || AreaCover::covers(t);
    if (!anyArea)
        return;                                 // the cheap answer for most shows
    for (const auto &pl : plainLists(doc))
    {
        const CueList &list = *pl.second;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        if (res.count() != list.cues.count())
            continue;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            if (cue.skip)
                continue;
            for (const ResolvedLayer &layer : res.at(i).layers)
            {
                if (layer.release)
                    continue;
                const auto posIt = layer.values.constFind(KeyPosition);
                if (posIt == layer.values.constEnd() || posIt.value().look.none
                    || posIt.value().fromCue != cue.id || posIt.value().look.palettes.isEmpty())
                    continue;
                const QLCPalette *pal = doc->palette(posIt.value().look.palettes.first());
                if (pal == nullptr || pal->type() != QLCPalette::Aim)
                    continue;
                const StageTarget *tgt = mp->stageTarget(pal->stageTargetId());
                if (!AreaCover::covers(tgt))
                    continue;
                const QList<GroupHead> members =
                        AimSolver::aimMembers(doc, ctx.targetFixtures(layer.target));
                if (members.isEmpty())
                    continue;
                const Scene *scene = qobject_cast<const Scene *>(
                        doc->function(st->layerScene(cue.id, layer.target)));
                const AreaCover::Coverage cov = AreaCover::coverage(doc, tgt, members, scene,
                                                                    AreaCover::pointsAtCentre(pal));
                if (!cov.valid() || 1.0 - cov.fraction <= AreaCover::gapThreshold())
                    continue;
                const int pct = int(cov.fraction * 100.0 + 0.5);
                // Who: the layer's name, else its groups, else how many.
                QString who = layer.name;
                if (who.isEmpty())
                {
                    QStringList groups;
                    for (quint32 gid : layer.target.groups)
                        if (const FixtureGroup *g = doc->fixtureGroup(gid))
                            groups << g->name();
                    who = !groups.isEmpty() ? groups.join(QStringLiteral(", "))
                                            : trn("%n light(s)", int(layer.target.fixtures.size()));
                }
                QStringList keys { QStringLiteral("list:%1/cue:%2").arg(list.id).arg(cue.id),
                                   QStringLiteral("target:%1").arg(tgt->id()) };
                out << ReviewContext::make(QStringLiteral("MOV-13"), ReviewFinding::Note,
                    tr("%1 aims %2 at %3 but lights only %4% of it, at head height and on the "
                       "deck (%5). Zoom them wider, add a light, tilt some in so the beams "
                       "reach the deck, or make the area smaller.")
                        .arg(ctx.cueText(list, i), who, tgt->name()).arg(pct).arg(cov.missingPhrase()),
                    keys, QByteArray::number(pct) + ',' + cov.missingPhrase().toUtf8(), QStringLiteral("cue"),
                    QVariantList() << cue.id);
            }
        }
    }
}

/* MOV-14: a head with more than a turn of pan whose stage span crosses
   the seam of the turn it has stored (PanTurn), when another turn clears
   it. A follow spot or a move across that place swings it a whole turn.
   Fix: Centre the Pan on Stage (the turn PanTurn proposes), or its Facing. */
void mov14(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    MonitorProperties *mp = doc->monitorProperties();
    if (mp == nullptr)
        return;
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !mp->containsFixture(fx->id()))
            continue;
        const PanTurn::Info in = PanTurn::info(doc, fx->id());
        /* On the seam, or near it. Said even when no turn clears it (its
           Facing does); not when the stage fills so much of the round that
           nothing could. */
        if (!in.crossesSeam() || in.span.width >= 360.0f - 2.0f * PanTurn::kClearDeg)
            continue;
        AimSolver::Frame f;
        AimSolver::frameFor(doc, fx->id(), f);
        const float to = PanTurn::seamBearing(f, in.proposal);
        const QString facing = tr("point the head's Facing toward the stage (Fixture Properties \342\226\270 "
                                  "Facing), then Centre the Pan on Stage.");
        QString fix;
        if (in.improves() && in.proposalMargin >= PanTurn::kClearDeg)
            fix = tr("Centre the Pan on Stage (turn %1) moves the seam to %2\302\260 %3, %4\302\260 clear of "
                     "the stage.").arg(in.proposal).arg(qRound(to) % 360).arg(PanTurn::bearingName(to))
                      .arg(qRound(in.proposalMargin));
        else if (in.improves())
            fix = tr("Centre the Pan on Stage (turn %1) helps, moving the seam to %2\302\260 %3, but no turn "
                     "clears the stage: %4").arg(in.proposal).arg(qRound(to) % 360)
                      .arg(PanTurn::bearingName(to), facing);
        else
            fix = tr("No turn clears the stage: %1").arg(facing);
        out << ReviewContext::make(QStringLiteral("MOV-14"), ReviewFinding::Warning,
            (in.margin < 0.0f
                 ? tr("%1's pan seam is on the stage, at %2\302\260 %3 (pan turn %4): a follow spot or a move "
                      "across that line swings the head a whole turn the other way. %5")
                       .arg(fx->name()).arg(qRound(in.seam) % 360).arg(PanTurn::bearingName(in.seam))
                       .arg(in.turn).arg(fix)
                 : tr("%1's pan seam is only %2\302\260 off the stage, at %3\302\260 %4 (pan turn %5): a follow "
                      "spot a step past the edge swings the head a whole turn the other way. %6")
                       .arg(fx->name()).arg(qRound(in.margin)).arg(qRound(in.seam) % 360)
                       .arg(PanTurn::bearingName(in.seam)).arg(in.turn).arg(fix)),
            { QStringLiteral("fx:%1").arg(fx->id()) },
            QByteArray::number(in.turn) + ',' + QByteArray::number(in.proposal) + ','
                + QByteArray::number(qRound(in.span.from)) + ',' + QByteArray::number(qRound(in.span.width))
                + ',' + QByteArray::number(qRound(in.seam)),
            QStringLiteral("panturn"), QVariantList() << fx->id());
    }
}

void mov01(ReviewContext &ctx, QList<ReviewFinding> &out) { walk(ctx, out, 1); }
void mov02(ReviewContext &ctx, QList<ReviewFinding> &out) { walk(ctx, out, 2); }
void mov08(ReviewContext &ctx, QList<ReviewFinding> &out) { walk(ctx, out, 8); }
}

QList<ShowReview::Check> ShowReviewChecks::moveChecks()
{
    typedef ShowReview S;
    return {
        { QStringLiteral("MOV-01"), tr("Moves in light"), S::Movement,
          tr("A head whose position changes between cues while it is lit in both: the audience "
             "watches the beam slide across the stage. Often deliberate (a drift with the "
             "soloist); otherwise move it in the cue before, in the dark."), mov01 },
        { QStringLiteral("MOV-02"), tr("Can't move in black"), S::Movement,
          tr("A head that is dark in the cue before and repositioned in this one gets there in "
             "the dark only when move in black is on and the dark lasts as long as the head "
             "needs to travel (the lead time, or its real travel time if longer). Otherwise it "
             "fades up while still travelling."), mov02 },
        { QStringLiteral("MOV-08"), tr("Not marked before its first cue"), S::Movement,
          tr("Heads lit in the first cue of a list, or in a Block cue the cue before doesn't "
             "position them for, swing in from where they are, in the light. A preset cue "
             "before it puts them there in the dark."), mov08 },
        { QStringLiteral("MOV-13"), tr("An area left partly dark"), S::Movement,
          tr("An Aim look at an area gives each light its own part of it and aims it at subject "
             "height there. When the beams, as wide as their zoom has them, leave more than a "
             "tenth of the area unlit, someone stands in the dark. Zoom wider, add a light, or "
             "make the area smaller."), mov13 },
        { QStringLiteral("MOV-14"), tr("Follow spot / head crosses its pan seam on stage"), S::Movement,
          tr("A head with more than a turn of pan reaches most places at two pans a turn apart, and "
             "the turn it works in has a seam: the one bearing where its answer jumps a whole turn. A "
             "head out front whose pan zero faces away from the stage has that seam on the stage, so a "
             "follow spot walked across it, or a fade between two looks either side, swings the head "
             "round the long way. The turn is stored with the head; Centre the Pan on Stage moves "
             "the seam off the stage (one undo step). When no turn can, turn the head's Facing toward "
             "the stage first. Nothing else changes the turn."), mov14 },
    };
}
