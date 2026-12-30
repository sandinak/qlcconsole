/*
  Q Light Controller Plus - qlcconsole
  showreviewcuechecks.cpp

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

/* Show Review's checks over the Show Tree (docs/design/SHOW_REVIEW.md
   sections 3.2-3.4): palettes in cues, tracking across songs, cue numbers
   and skips, includes, and hits that fight in one place. They read the
   tree's model and its resolve (ShowReview's context resolves each list
   once a run). */

#include <QCoreApplication>
#include <QSet>
#include <algorithm>

#include "showreviewcontext.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "candleremote.h"
#include "presses.h"
#include "lookstackcheck.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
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

static QString cueKey(const CueList &list, quint32 cueId)
{
    return QStringLiteral("list:%1/cue:%2").arg(list.id).arg(cueId);
}

static QString listKey(const CueList &list)
{
    return QStringLiteral("list:%1").arg(list.id);
}

/** A layer target as a key: its signature without the separators a target
 *  list uses. */
static QString targetKey(const Target &target)
{
    QString sig = target.signature();
    sig.replace(QLatin1Char(','), QLatin1Char('.'));
    return QStringLiteral("layer:") + sig;
}

/** The plain cue lists (not a Looks section, not sub-cues), with their production. */
static QList<QPair<const Production *, const CueList *>> plainLists(Doc *doc)
{
    QList<QPair<const Production *, const CueList *>> lists;
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues())
                lists << qMakePair(&p, &l);
    return lists;
}

/** What a look sets, for comparing: its palettes, its value, or "off". */
static QString lookValue(const Look &look)
{
    if (look.none)
        return QStringLiteral("none");
    QStringList ids;
    for (quint32 id : look.palettes)
        ids << QString::number(id);
    return ids.join(QLatin1Char('+')) + QLatin1Char('|') + look.value;
}

static QString lookName(ReviewContext &ctx, const Look &look)
{
    if (look.none)
        return tr("off");
    QStringList names;
    for (quint32 id : look.palettes)
        names << ctx.paletteName(id);
    if (names.isEmpty())
        return look.value;
    return names.join(QStringLiteral(" + "));
}

static QString fixtureNames(ReviewContext &ctx, const QList<quint32> &ids, int max = 3)
{
    QStringList names;
    for (int i = 0; i < ids.count() && i < max; ++i)
        names << ctx.fixtureName(ids.at(i));
    QString s = names.join(QStringLiteral(", "));
    if (ids.count() > max)
        s = trn("%1 and %n more", ids.count() - max).arg(s);
    return s;
}

/****************************************************************************
 * Palettes and looks (PAL)
 ****************************************************************************/

static void pal01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const Production &p : st->productions())
    {
        for (const CueList &list : p.lists)
        {
            for (int ci = 0; ci < list.cues.count(); ++ci)
            {
                const Cue &cue = list.cues.at(ci);
                if (cue.mixOverlap)
                    continue;                   // mixes as its chaser did, on purpose
                QList<const Layer *> top;
                QList<QSet<quint32>> fixtures;
                for (const Layer &l : cue.layers)
                {
                    if (l.parent != invalidId() || l.target.isOpaque())
                        continue;               // a child layer is a deliberate exception
                    top << &l;
                    const QList<quint32> fx = ctx.targetFixtures(l.target);
                    fixtures << QSet<quint32>(fx.begin(), fx.end());
                }
                for (int a = 0; a < top.count(); ++a)
                {
                    for (int b = a + 1; b < top.count(); ++b)
                    {
                        QSet<quint32> both = fixtures.at(a);
                        both.intersect(fixtures.at(b));
                        if (both.isEmpty())
                            continue;
                        for (const Look &la : top.at(a)->looks)
                        {
                            if (la.key == KeyDimmer || isLineParamKey(la.key) || la.key == KeyFormation)
                                continue;       // intensity mixes (HTP)
                            const Look *lb = top.at(b)->look(la.key);
                            if (lb == nullptr || lookValue(la) == lookValue(*lb))
                                continue;
                            QList<quint32> ids = both.values();
                            std::sort(ids.begin(), ids.end());
                            const QString nameA = top.at(a)->name.isEmpty() ? st->targetLabel(top.at(a)->target) : top.at(a)->name;
                            const QString nameB = top.at(b)->name.isEmpty() ? st->targetLabel(top.at(b)->target) : top.at(b)->name;
                            QByteArray fp = la.key.toUtf8() + ':' + lookValue(la).toUtf8() + '/'
                                            + lookValue(*lb).toUtf8() + ':';
                            for (quint32 id : ids)
                                fp += QByteArray::number(id) + ',';
                            out << ReviewContext::make(QStringLiteral("PAL-01"), ReviewFinding::Warning,
                                tr("%1: %2 is in %3 (%4) and %5 (%6) — %7. %6 wins because it's lower in "
                                   "the cue; change the order and the look changes.")
                                    .arg(ctx.cueText(list, ci), fixtureNames(ctx, ids), nameA,
                                         lookName(ctx, la), nameB, lookName(ctx, *lb),
                                         keyLabel(la.key).toLower()),
                                { cueKey(list, cue.id), QStringLiteral("lyr:%1").arg(top.at(a)->id),
                                  QStringLiteral("lyr:%1").arg(top.at(b)->id) },
                                fp, QStringLiteral("cue"), QVariantList() << cue.id);
                        }
                    }
                }
            }
        }
    }
}

static void pal02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    for (Function *f : doc->functionsByType(Function::SceneType))
    {
        Scene *scene = qobject_cast<Scene *>(f);
        // The tree's own scenes: PAL-01 / PAL-03 say it in the cue's words.
        if (scene == nullptr || doc->showTree()->isGenerated(scene->id()))
            continue;
        for (const LookStackCheck::Issue &issue : LookStackCheck::check(doc, scene))
        {
            QStringList keys { QStringLiteral("fn:%1").arg(scene->id()) };
            if (issue.paletteId != QLCPalette::invalidId())
                keys << QStringLiteral("pal:%1").arg(issue.paletteId);
            out << ReviewContext::make(QStringLiteral("PAL-02"),
                issue.level == LookStackCheck::Issue::Warning ? ReviewFinding::Warning : ReviewFinding::Note,
                tr("Scene '%1': %2").arg(scene->name(), issue.text), keys, issue.text.toUtf8(),
                QStringLiteral("function"), QVariantList() << scene->id());
        }
    }
}

static void pal03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const Production &p : st->productions())
    {
        for (const CueList &list : p.lists)
        {
            for (int ci = 0; ci < list.cues.count(); ++ci)
            {
                const Cue &cue = list.cues.at(ci);
                for (const Layer &l : cue.layers)
                {
                    if (l.target.isOpaque())
                        continue;
                    const int total = ctx.targetFixtures(l.target).count();
                    if (total == 0)
                        continue;
                    for (const Look &look : l.looks)
                    {
                        if (look.none || look.palettes.isEmpty() || isLineParamKey(look.key) || look.key == KeyFormation)
                            continue;
                        const QList<quint32> misses = st->lookMisses(l.target, look);
                        if (misses.isEmpty())
                            continue;
                        const bool none = misses.count() >= total;
                        const QString target = l.name.isEmpty() ? st->targetLabel(l.target) : l.name;
                        const QString msg = none
                            ? tr("%1 puts %2 on %3, which can't play it: no %4 there.")
                                  .arg(ctx.cueText(list, ci), lookName(ctx, look), target,
                                       keyLabel(look.key).toLower())
                            : tr("%1 puts %2 on %3: it plays on %4 of %5 (not on %6).")
                                  .arg(ctx.cueText(list, ci), lookName(ctx, look), target)
                                  .arg(total - misses.count()).arg(total).arg(fixtureNames(ctx, misses));
                        QByteArray fp = lookValue(look).toUtf8() + ':' + QByteArray::number(total) + ':';
                        for (quint32 id : misses)
                            fp += QByteArray::number(id) + ',';
                        out << ReviewContext::make(QStringLiteral("PAL-03"),
                            none ? ReviewFinding::Warning : ReviewFinding::Note, msg,
                            { cueKey(list, cue.id), QStringLiteral("lyr:%1").arg(l.id),
                              QStringLiteral("key:%1").arg(look.key) },
                            fp, QStringLiteral("cue"), QVariantList() << cue.id);
                    }
                }
            }
        }
    }
}

static void pal05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    // Cue layers: a palette, group or fixture that is gone, or a group now empty.
    for (const Production &p : st->productions())
    {
        for (const CueList &list : p.lists)
        {
            for (int ci = 0; ci < list.cues.count(); ++ci)
            {
                const Cue &cue = list.cues.at(ci);
                QStringList gone;
                QByteArray fp;
                auto lookGone = [&](const QList<Look> &looks) {
                    for (const Look &look : looks)
                        for (quint32 pid : look.palettes + look.own)
                            if (doc->palette(pid) == nullptr)
                            {
                                gone << tr("palette %1 (deleted)").arg(pid);
                                fp += "p" + QByteArray::number(pid) + ',';
                            }
                };
                lookGone(cue.looks);
                for (const Layer &l : cue.layers)
                {
                    lookGone(l.looks);
                    for (quint32 gid : l.target.groups)
                    {
                        FixtureGroup *g = doc->fixtureGroup(gid);
                        if (g == nullptr)
                        {
                            gone << tr("group %1 (deleted)").arg(gid);
                            fp += "g" + QByteArray::number(gid) + ',';
                        }
                        else if (g->fixtureList().isEmpty())
                        {
                            gone << tr("group '%1' (empty)").arg(g->name());
                            fp += "e" + QByteArray::number(gid) + ',';
                        }
                    }
                    // A Stage Group with no lights in it now, as in a room that has none of it.
                    for (quint32 sid : l.target.sets)
                        if (const GroupSet *gs = doc->showTree()->groupSet(sid);
                            gs != nullptr && gs->stage != 0 && gs->fixtures.isEmpty())
                        {
                            gone << tr("Stage Group '%1' (no lights in it)").arg(gs->name);
                            fp += "s" + QByteArray::number(sid) + ',';
                        }
                    for (quint32 fid : l.target.fixtures)
                        if (doc->fixture(fid) == nullptr)
                        {
                            gone << tr("fixture %1 (deleted)").arg(fid);
                            fp += "f" + QByteArray::number(fid) + ',';
                        }
                }
                if (gone.isEmpty())
                    continue;
                gone.removeDuplicates();
                out << ReviewContext::make(QStringLiteral("PAL-05"), ReviewFinding::Warning,
                    tr("%1 points at what isn't there: %2. It plays on nothing there.")
                        .arg(ctx.cueText(list, ci), gone.join(QStringLiteral(", "))),
                    { cueKey(list, cue.id) }, fp, QStringLiteral("cue"), QVariantList() << cue.id);
            }
        }
    }
    // Scenes playing a deleted palette.
    for (Function *f : doc->functionsByType(Function::SceneType))
    {
        Scene *scene = qobject_cast<Scene *>(f);
        if (scene == nullptr || st->isGenerated(scene->id()))
            continue;
        QList<quint32> missing;
        for (quint32 pid : scene->palettes())
            if (doc->palette(pid) == nullptr)
                missing << pid;
        if (missing.isEmpty())
            continue;
        QByteArray fp;
        for (quint32 pid : missing)
            fp += QByteArray::number(pid) + ',';
        out << ReviewContext::make(QStringLiteral("PAL-05"), ReviewFinding::Warning,
            trn("Scene '%1' plays %n palette(s) that were deleted.", missing.count()).arg(scene->name()),
            { QStringLiteral("fn:%1").arg(scene->id()) }, fp, QStringLiteral("function"),
            QVariantList() << scene->id());
    }
    // Aim palettes at a stage target that was deleted.
    MonitorProperties *mp = doc->monitorProperties();
    for (QLCPalette *pal : doc->palettes())
    {
        if (pal == nullptr || pal->type() != QLCPalette::Aim || pal->stageTargetId() == QLCPalette::invalidId())
            continue;
        if (mp != nullptr && mp->stageTarget(pal->stageTargetId()) != nullptr)
            continue;
        out << ReviewContext::make(QStringLiteral("PAL-05"), ReviewFinding::Warning,
            tr("Position palette '%1' aims at a stage target that was deleted.").arg(pal->name()),
            { QStringLiteral("pal:%1").arg(pal->id()) }, QByteArray::number(pal->stageTargetId()),
            QStringLiteral("palette"), QVariantList() << pal->id());
    }
}

/****************************************************************************
 * Tracking and cues (CUE)
 ****************************************************************************/

/** The first cue of section @a s that plays (-1: every one is skipped). */
static int topOf(const CueList &list, const QList<Section> &sections, int s)
{
    for (int i = 0; i < list.cues.count(); ++i)
        if (sectionOfIndex(sections, i) == s && !list.cues.at(i).skip)
            return i;
    return -1;
}

/** The section each cue of @a list is in, by cue id. */
static QHash<quint32, int> sectionsByCue(const CueList &list, const QList<Section> &sections)
{
    QHash<quint32, int> out;
    for (int i = 0; i < list.cues.count(); ++i)
        out.insert(list.cues.at(i).id, sectionOfIndex(sections, i));
    return out;
}

/** Whether @a v plays on from a cue of another section than @a here. */
static bool carriedIn(const ResolvedValue &v, const QHash<quint32, int> &sectionOfCue, int here)
{
    const int from = sectionOfCue.value(v.fromCue, -1);
    return v.origin == Origin::Tracked && !v.look.none && from >= 0 && from != here;
}

/** How many layers cue @a rc, in section @a here, carries in from another
 *  (@a which: their targets, for a fingerprint). */
static int layersCarriedIn(const ResolvedCue &rc, const QHash<quint32, int> &sectionOfCue, int here,
                           QByteArray *which = nullptr)
{
    int n = 0;
    for (const ResolvedLayer &layer : rc.layers)
    {
        if (!std::any_of(layer.values.constBegin(), layer.values.constEnd(), [&](const ResolvedValue &v) {
                return carriedIn(v, sectionOfCue, here);
            }))
            continue;
        ++n;
        if (which != nullptr)
            *which += layer.target.signature().toUtf8() + ';';
    }
    return n;
}

/* How the songs run (his ask 2026-12-23: "tracking cues across songs in a
   flowing show .. vs a band's show that may have hard cuts"). Read from what
   the programmer did at the tops: a show whose songs mostly start with
   nothing carried in is one of clean starts, and the odd one out is worth a
   line; one that carries looks over most tops means to. */
/** A cue with nothing in it: it changes nothing (CUE-04). */
static bool isEmptyCue(const Cue &cue)
{
    return cue.layers.isEmpty() && cue.looks.isEmpty() && cue.includes.isEmpty()
           && cue.reusable == invalidId() && !cue.focusCall;
}

/** Whether song @p s has anything in it yet: a song of empty cues is still to
 *  be written, and says nothing of how the songs run or of what was left on. */
static bool isWritten(const CueList &list, const QHash<quint32, int> &sectionOfCue, int s)
{
    for (const Cue &cue : list.cues)
        if (!cue.skip && sectionOfCue.value(cue.id, -1) == s && !isEmptyCue(cue))
            return true;
    return false;
}

const ShowReview::SongGuess &ReviewContext::songs()
{
    if (m_songsBuilt)
        return m_songs;
    m_songsBuilt = true;
    for (const auto &pl : plainLists(m_doc))
    {
        const CueList &list = *pl.second;
        const QList<Section> sections = sectionsOf(list, pl.first->numbering);
        if (sections.count() < 2)
            continue;
        const QList<ResolvedCue> &res = resolved(list);
        if (res.count() != list.cues.count())
            continue;
        const QHash<quint32, int> sectionOfCue = sectionsByCue(list, sections);
        for (int s = 1; s < sections.count(); ++s)
        {
            const int top = topOf(list, sections, s);
            if (top < 0)
                continue;
            m_songs.any = true;
            if (!isWritten(list, sectionOfCue, s))
                continue;
            ++m_songs.tops;
            if (layersCarriedIn(res.at(top), sectionOfCue, s) == 0)
                ++m_songs.clean;
        }
    }
    const ShowReview::SongFlow set = m_doc->showReview()->songFlow();
    m_songs.flow = set == ShowReview::WorkItOut ? m_songs.enough() && m_songs.clean * 2 < m_songs.tops
                                                : set == ShowReview::SongsFlow;
    return m_songs;
}

/** "dimmer, colour and position" */
static QString andList(const QStringList &words)
{
    if (words.count() < 2)
        return words.join(QString());
    return tr("%1 and %2").arg(words.mid(0, words.count() - 1).join(QStringLiteral(", ")), words.last());
}

/** A look the audience sees as something going on: light, or an effect. A
 *  position or a shutter left where it was, with no light of its own
 *  carried on, is not worth a line where songs flow. */
static bool isSeen(Doc *doc, const QString &key, const Look &look)
{
    if (isEffectKey(key))
        return true;
    if (key != KeyDimmer || look.value == QLatin1String("0"))
        return false;
    // Held at 0 by its palettes: dark on purpose, nothing to see.
    bool dark = !look.palettes.isEmpty();
    for (quint32 id : look.palettes)
        if (const QLCPalette *p = doc->palette(id))
            dark = dark && p->type() == QLCPalette::Dimmer && p->intValue1() == 0;
    return !dark;
}

/* CUE-01: what one layer of one cue still has on in a later song, one line a
   layer (it was one an attribute). Where each song starts clean: anything
   carried over a top. Where songs flow: only what looks forgotten -- light or
   an effect that played right through a whole song no cue touched it in. A
   song still to be written doesn't count: nothing was forgotten there yet (his
   show, 2026-12-23: "haven't written the between parts yet"). */
static void cue01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const bool flow = ctx.songs().flow;
    ShowTreeController *st = ctx.doc()->showTree();
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        // decided (SHOW_REVIEW.md Q1, can change): songs are the numbering
        // scheme's song sections (Q190); no separate "song starts here" flag.
        const QList<Section> sections = sectionsOf(list, pl.first->numbering);
        if (sections.count() < 2)
            continue;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        if (res.count() != list.cues.count())
            continue;
        const QHash<quint32, int> sectionOfCue = sectionsByCue(list, sections);
        QList<bool> written;
        for (int s = 0; s < sections.count(); ++s)
            written << isWritten(list, sectionOfCue, s);
        // By the cue it is from (in list order), then the layer: attribute -> the last cue it is on in.
        struct Carried { const ResolvedLayer *layer = nullptr; QMap<QString, int> lastOf; bool seen = false; };
        QMap<QPair<int, QString>, Carried> carried;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const int here = sectionOfIndex(sections, i);
            if (list.cues.at(i).skip || here < 0)
                continue;
            for (const ResolvedLayer &layer : res.at(i).layers)
                for (auto it = layer.values.constBegin(); it != layer.values.constEnd(); ++it)
                {
                    const ResolvedValue &v = it.value();
                    if (!carriedIn(v, sectionOfCue, here))
                        continue;
                    // A whole written song between the two: it played through it.
                    const int from = sectionOfCue.value(v.fromCue);
                    if (flow && !written.mid(from + 1, here - from - 1).contains(true))
                        continue;
                    Carried &c = carried[qMakePair(list.indexOf(v.fromCue), layer.target.signature())];
                    c.layer = &layer;
                    c.lastOf[it.key()] = i;
                    c.seen = c.seen || isSeen(ctx.doc(), it.key(), v.look);
                }
        }
        for (auto it = carried.constBegin(); it != carried.constEnd(); ++it)
        {
            const int fromIndex = it.key().first;
            const Carried &c = it.value();
            if (fromIndex < 0 || (flow && !c.seen))
                continue;
            const Cue &from = list.cues.at(fromIndex);
            QStringList targets { cueKey(list, from.id), targetKey(c.layer->target) };
            QMap<int, QStringList> byEnd;       // the last cue -> what is on until it
            QByteArray fp;
            QList<QPair<QString, QString>> formerly;
            for (auto a = c.lastOf.constBegin(); a != c.lastOf.constEnd(); ++a)
            {
                byEnd[a.value()] << keyLabel(a.key()).toLower();
                const QByteArray last = QByteArray::number(list.cues.at(a.value()).id);
                fp += a.key().toUtf8() + '=' + last + ';';
                ReviewFinding was;              // one attribute's, as builds before this one kept it
                was.targets = targets;
                was.targets << QStringLiteral("key:%1").arg(a.key());
                std::sort(was.targets.begin(), was.targets.end());
                was.fingerprint = last;
                formerly << qMakePair(was.targets.join(QLatin1Char(',')), was.hash());
            }
            QStringList parts;
            for (auto e = byEnd.constBegin(); e != byEnd.constEnd(); ++e)
                parts << tr("%1 still on in %2").arg(andList(e.value()), st->cueLabel(list, e.key()));
            const QString what = c.layer->name.isEmpty() ? st->targetLabel(c.layer->target) : c.layer->name;
            const int songs = sectionOfIndex(sections, byEnd.lastKey()) - sectionOfIndex(sections, fromIndex);
            const QString later = trn("%n song(s) later", songs);
            ReviewFinding f = ReviewContext::make(QStringLiteral("CUE-01"), ReviewFinding::Warning,
                tr("%1 from %2: %3, %4.").arg(what, ctx.cueText(list, fromIndex), parts.join(QStringLiteral("; ")), later),
                targets, fp, QStringLiteral("cue"), QVariantList() << from.id);
            f.brief = tr("%1: %2, %3.").arg(what, parts.join(QStringLiteral("; ")), later);
            f.formerly = formerly;
            if (flow)
                f.howToFix = tr("Nothing changed it for a whole song. Let it go in the cue where it should end, "
                                "or mark it Not a Problem if it is meant to stay on.");
            out << f;
        }
    }
}

/* CUE-02: the top of a song that carries looks in from the song before. How a
   show whose songs flow is meant to run: not asked there. */
static void cue02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    if (ctx.songs().flow)
        return;
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        const QList<Section> sections = sectionsOf(list, pl.first->numbering);
        if (sections.count() < 2)
            continue;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        if (res.count() != list.cues.count())
            continue;
        const QHash<quint32, int> sectionOfCue = sectionsByCue(list, sections);
        for (int s = 0; s < sections.count(); ++s)
        {
            const int i = sections.at(s).first;
            if (i < 0 || i >= list.cues.count())
                continue;
            const Cue &cue = list.cues.at(i);
            if (cue.skip || effectiveMode(list, cue) != CueMode::Track)
                continue;
            QByteArray fp;
            const int in = layersCarriedIn(res.at(i), sectionOfCue, s, &fp);
            if (in == 0)
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-02"), ReviewFinding::Warning,
                trn("%1, the top of %2, tracks %n layer(s) in from the song before: editing the end "
                    "of that song changes this one. Make it a Block cue?", in)
                    .arg(ctx.cueText(list, i), sectionTitle(sections.at(s))),
                { cueKey(list, cue.id) }, fp, QStringLiteral("cue"), QVariantList() << cue.id);
        }
    }
}


static void cue03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        if (res.count() != list.cues.count())
            continue;
        // A cue with sub-cues does something more than its own look.
        QSet<quint32> withSubs;
        for (const Production &prod : st->productions())
            for (const CueList &l : prod.lists)
                if (l.isSubCues())
                    withSubs.insert(l.subOf);
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            const int before = playedBefore(list, i);
            if (cue.skip || before < 0 || cue.focusCall || withSubs.contains(cue.id)
                || res.at(i).layers.isEmpty())              // empty is CUE-04's
                continue;
            const Cue &prev = list.cues.at(before);
            if (prev.focusCall || stageOf(res.at(i)) != stageOf(res.at(before)))
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-03"), ReviewFinding::Note,
                tr("%1 looks exactly like %2: GO on it changes nothing.")
                    .arg(ctx.cueText(list, i), st->cueLabel(list, before)),
                { cueKey(list, cue.id) }, QByteArray::number(prev.id), QStringLiteral("cue"),
                QVariantList() << cue.id);
        }
    }
}

/** "VC button 'Act 1'" */
static QString vcWidgetText(const VcWidget &w)
{
    QString kind = tr("VC widget");
    if (w.type == QLatin1String("Button"))
        kind = tr("VC button");
    else if (w.type == QLatin1String("CueList"))
        kind = tr("VC Cue List");
    else if (w.type == QLatin1String("Slider"))
        kind = tr("VC slider");
    else if (w.type == QLatin1String("Matrix"))
        kind = tr("VC matrix");
    return QStringLiteral("%1 '%2'").arg(kind, w.label());
}

/* CUE-17: a press (QLCCapability::isPress(), the candles' Dim or Brighten)
   in a cue that tracks it on, or in a chase that goes round. The tree sends
   a press only in the cue that sets it (ShowTreeController::pressGuards());
   a Back to that cue, a jump to it or a re-run sends it again, and a chase
   sends it on every pass. Released after its cue (it doesn't track), a
   press in a cue of its own is quiet: that's how to use one. */
static QString capitalised(QString text)
{
    if (!text.isEmpty())
        text[0] = text.at(0).toUpper();
    return text;
}

static QString pressText(Doc *doc, Presses::Key k, uchar value, QString *again)
{
    const Fixture *fx = doc->fixture(Presses::fixtureOf(k));
    const QString button = Presses::buttonName(doc, k, value);
    if (CandleRemote::isRemote(fx))
    {
        if (again != nullptr)
            *again = CandleRemote::command(value) == CandleRemote::Brighten
                     ? tr("brightens them again") : tr("dims them again");
        return tr("%1 on the candles").arg(button);
    }
    if (again != nullptr)
        *again = tr("presses it again");
    return tr("%1 on %2").arg(button, fx == nullptr ? QString() : fx->name());
}

static void cue17(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    const QSet<quint64> channels = Presses::channels(doc);
    if (channels.isEmpty())
        return;
    for (const auto &pl : plainLists(doc))
    {
        const CueList &list = *pl.second;
        const QList<ResolvedCue> &res = ctx.resolved(list);
        for (int i = 0; i < list.cues.count() && i < res.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            if (cue.skip)
                continue;                               // CUE-07's
            for (const ResolvedLayer &rl : res.at(i).layers)
            {
                if (!rl.own || !rl.target.isOpaque())
                    continue;
                const quint32 fid = rl.target.function;
                Function *f = doc->function(fid);
                if (f == nullptr)
                    continue;

                Presses::Key pk = 0;
                uchar pv = 0;
                if (Presses::repeats(doc, fid, channels, &pk, &pv))
                {
                    QString again;
                    const QString what = pressText(doc, pk, pv, &again);
                    out << ReviewContext::make(QStringLiteral("CUE-17"), ReviewFinding::Warning,
                        capitalised(tr("%1 plays the chase '%2', which presses %3 every time it comes "
                                       "round: each pass %4.")
                                        .arg(ctx.cueText(list, i), f->name(), what, again)),
                        { cueKey(list, cue.id), QStringLiteral("fn:%1").arg(fid),
                          QStringLiteral("fx:%1").arg(Presses::fixtureOf(pk)) },
                        QStringLiteral("chase/%1/%2/%3").arg(fid).arg(pk).arg(int(pv)).toUtf8(),
                        QStringLiteral("cue"), QVariantList() << cue.id);
                    continue;
                }

                // Tracks on: the next cue carries this layer in.
                const ResolvedLayer *next = i + 1 < res.count() ? res.at(i + 1).layer(rl.target) : nullptr;
                if (next == nullptr || next->own)
                    continue;
                const QHash<quint64, uchar> w = Presses::written(doc, fid, channels);
                QList<quint64> keys = w.keys();
                std::sort(keys.begin(), keys.end());
                for (quint64 k : keys)
                {
                    const uchar v = w.value(k);
                    if (!Presses::isPress(doc, k, v))
                        continue;
                    QString again;
                    const QString what = pressText(doc, k, v, &again);
                    out << ReviewContext::make(QStringLiteral("CUE-17"), ReviewFinding::Warning,
                        capitalised(tr("%1 presses %2; it fires once per GO — a Back or a re-run %3.")
                                        .arg(ctx.cueText(list, i), what, again)),
                        { cueKey(list, cue.id), QStringLiteral("fn:%1").arg(fid),
                          QStringLiteral("fx:%1").arg(Presses::fixtureOf(k)) },
                        QStringLiteral("tracks/%1/%2/%3").arg(fid).arg(k).arg(int(v)).toUtf8(),
                        QStringLiteral("cue"), QVariantList() << cue.id);
                }
            }
        }
    }
}

static void cue12(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // decided (can change): only (a) of the design: an original kept for
    // Restore original that a chaser, collection, timeline or Virtual
    // Console widget still plays. An original edited since, or a generated
    // function edited by hand, isn't compared (it needs a rebake compare).
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    for (const auto &pl : plainLists(doc))
    {
        const CueList &list = *pl.second;
        if (!list.inPlace)
            continue;
        for (const CueList::Original &o : list.originals)
        {
            Function *orig = doc->function(o.function);
            if (orig == nullptr)
                continue;
            QStringList users;
            quint32 firstUser = o.function;
            QStringList keys { QStringLiteral("fn:%1").arg(o.function), listKey(list) };
            for (Function *f : doc->functions())
            {
                if (f == nullptr || f == orig || st->isLocked(f->id()) || !f->components().contains(o.function))
                    continue;
                if (users.isEmpty())
                    firstUser = f->id();
                users << QStringLiteral("'%1'").arg(f->name());
                keys << QStringLiteral("fn:%1").arg(f->id());
            }
            for (const VcWidget &w : ctx.vc().widgets)
            {
                if (w.id == 0xFFFFFFFF || w.type == QLatin1String("CueList") || !w.allFunctions().contains(o.function))
                    continue;
                users << vcWidgetText(w);
                keys << QStringLiteral("vc:%1").arg(w.id);
            }
            if (users.isEmpty())
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-12"), ReviewFinding::Warning,
                tr("%1 still plays the original '%2', not the Show Tree list '%3' made from it.")
                    .arg(users.join(QStringLiteral(", ")), orig->name(), list.name),
                keys, users.join(QLatin1Char(',')).toUtf8(), QStringLiteral("function"),
                QVariantList() << firstUser);
        }
    }
}

static void cue04(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            if (!isEmptyCue(cue))
                continue;
            const bool block = effectiveMode(list, cue) == CueMode::Block;
            // A cue called a blackout says what it is.
            if (block && cue.name.contains(QStringLiteral("black"), Qt::CaseInsensitive))
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-04"), ReviewFinding::Note,
                block ? tr("%1 is empty — a blackout. Name it 'Blackout', or give it a look.")
                            .arg(ctx.cueText(list, i))
                      : tr("%1 is empty: it changes nothing.").arg(ctx.cueText(list, i)),
                { cueKey(list, cue.id) }, QByteArray(block ? "block" : "track"),
                QStringLiteral("cue"), QVariantList() << cue.id);
        }
    }
}

static void cue05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            // hold: Function::infiniteSpeed() (0xFFFFFFFE) waits for GO.
            if (cue.skip || cue.hold != 0 || cue.fadeIn != 0 || playedAfter(list, i) < 0)
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-05"), ReviewFinding::Warning,
                tr("%1 follows on at once with no fade and no hold: it's never seen.")
                    .arg(ctx.cueText(list, i)),
                { cueKey(list, cue.id) }, QByteArray("0/0"), QStringLiteral("cue"),
                QVariantList() << cue.id);
        }
    }
}

static void cue06(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        QMap<QString, QList<int>> byNumber;
        for (int i = 0; i < list.cues.count(); ++i)
            if (!list.cues.at(i).number.isEmpty())
                byNumber[list.cues.at(i).number] << i;
        for (auto it = byNumber.constBegin(); it != byNumber.constEnd(); ++it)
        {
            if (it.value().count() < 2)
                continue;
            QStringList keys { listKey(list) };
            for (int i : it.value())
                keys << cueKey(list, list.cues.at(i).id);
            out << ReviewContext::make(QStringLiteral("CUE-06"), ReviewFinding::Warning,
                trn("%n cues are numbered %1 in %2: GO, show control and the SM can't tell them apart.",
                    it.value().count()).arg(it.key(), list.name),
                keys, it.key().toUtf8(), QStringLiteral("cue"),
                QVariantList() << list.cues.at(it.value().first()).id);
        }
    }
}

static void cue07(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        QStringList numbers, keys { listKey(list) };
        QSet<quint32> included;
        for (const Cue &c : list.cues)
            for (quint32 inc : c.includes)
                included.insert(inc);
        QStringList worse;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            if (!cue.skip)
                continue;
            numbers << st->cueLabel(list, i).section(QLatin1Char(' '), 0, 0);
            keys << cueKey(list, cue.id);
            if (cue.id == list.baseCue)
                worse << tr("cue %1 is the base cue").arg(numbers.last());
            if (included.contains(cue.id))
                worse << tr("cue %1 is included by another cue").arg(numbers.last());
        }
        if (numbers.isEmpty())
            continue;
        QString msg = trn("%n cue(s) are skipped in %1: %2. Skip is for rehearsal; left on, it's a "
                          "missing cue on the night.", numbers.count())
                          .arg(list.name, numbers.join(QStringLiteral(", ")));
        if (!worse.isEmpty())
            msg += QLatin1Char(' ') + tr("Worse: %1.").arg(worse.join(QStringLiteral("; ")));
        out << ReviewContext::make(QStringLiteral("CUE-07"), ReviewFinding::Warning, msg, keys,
            numbers.join(QLatin1Char(',')).toUtf8(), QStringLiteral("list"), QVariantList() << list.id);
    }
}

static void cue08(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        int firstRelease = -1;
        for (int i = 0; i < list.cues.count() && firstRelease < 0; ++i)
            for (const Layer &l : list.cues.at(i).layers)
                if (l.release && !list.cues.at(i).skip)
                {
                    firstRelease = i;
                    break;
                }
        if (firstRelease < 0)
            continue;
        QString msg;
        QByteArray fp;
        const int baseIdx = list.baseCue == invalidId() ? -1 : list.indexOf(list.baseCue);
        ReviewFinding::Severity severity = ReviewFinding::Warning;
        if (list.baseCue == invalidId())
        {
            // decided (can change): releasing to dark in a list with no base
            // cue is a way of working (the course's), so only a note.
            msg = tr("%1 releases layers, and %2 has no base cue: they go dark. Set a base cue if "
                     "they should go back to a look instead.")
                      .arg(ctx.cueText(list, firstRelease), list.name);
            fp = "none";
            severity = ReviewFinding::Note;
        }
        else if (baseIdx < 0)
        {
            msg = tr("%1 releases layers to the base cue, but %2's base cue was deleted: they go dark.")
                      .arg(ctx.cueText(list, firstRelease), list.name);
            fp = "deleted";
        }
        else if (list.cues.at(baseIdx).skip)
        {
            msg = tr("%2's base cue, %1, is skipped: what's released to it goes dark.")
                      .arg(st->cueLabel(list, baseIdx), list.name);
            fp = "skipped";
        }
        else if (baseIdx > firstRelease)
        {
            msg = tr("%1 releases to the base cue, %2, which comes after it.")
                      .arg(ctx.cueText(list, firstRelease), st->cueLabel(list, baseIdx));
            fp = "after";
        }
        else
            continue;
        out << ReviewContext::make(QStringLiteral("CUE-08"), severity, msg,
            { listKey(list) }, fp, QStringLiteral("list"), QVariantList() << list.id);
    }
}

/* CUE-19: a loop until GO with a cue in it that waits for GO: the list stops
   at that cue, and the GO it waits for leaves the loop, so it never goes
   round (docs/design/CUE_LINK_LOOP.md). */
static void cue19(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const auto &pl : plainLists(ctx.doc()))
    {
        const CueList &list = *pl.second;
        for (int i = 0; i < list.cues.count(); ++i)
        {
            const Cue &cue = list.cues.at(i);
            const QList<quint32> waits = ctx.doc()->showTree()->loopCuesOnGo(cue.id);
            if (cue.skip || waits.isEmpty())
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-19"), ReviewFinding::Warning,
                tr("The loop until GO ending at %1 never goes round: %2 waits for GO, and that GO leaves the loop.")
                    .arg(ctx.cueText(list, i), ctx.cueText(list, list.indexOf(waits.first()))),
                { cueKey(list, cue.id) }, QByteArray("waits"), QStringLiteral("cue"),
                QVariantList() << waits.first());
        }
    }
}

/* CUE-18: a reusable whose uses have effect fades of their own. A show
   saved before an effect's fades were shared by every use (0.4.12) keeps
   each use's as saved; the operator makes them one with a click. */
static void cue18(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    QList<QPair<quint32, bool>> ids;
    for (const ReusableLayer &r : st->reusableLayers())
        ids << qMakePair(r.id, true);
    for (const ReusableCue &r : st->reusableCues())
        ids << qMakePair(r.id, false);
    for (const auto &id : ids)
    {
        if (st->reusableFadesShared(id.first))
            continue;
        QStringList where, keys;
        quint32 firstUse = 0xFFFFFFFF;
        QByteArray print = QByteArray::number(id.first);
        for (const ShowTreeController::ReusableUse &u : st->reusableUses(id.first))
        {
            if (where.isEmpty())
                firstUse = u.cue;
            if (!where.contains(u.label))
                where << u.label;
            const QString key = QStringLiteral("list:%1/cue:%2").arg(u.list).arg(u.cue);
            if (!keys.contains(key))
                keys << key;
            print += ':' + QByteArray::number(u.cue);
        }
        keys.sort();
        const QString name = st->reusableName(id.first);
        out << ReviewContext::make(QStringLiteral("CUE-18"), ReviewFinding::Note,
            (id.second ? tr("Reusable layer %1: its uses have effect fades of their own (%2). Each plays its "
                            "own, as saved; Fix gives every use the first one's.")
                       : tr("Reusable cue %1: its uses have effect fades of their own (%2). Each plays its "
                            "own, as saved; Fix gives every use the first one's."))
                .arg(name, where.join(QStringLiteral(", "))),
            keys, print, QStringLiteral("cue"), QVariantList() << firstUse << id.first);
    }
}

static void cue11(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    QSet<quint32> reusableLayers, reusableCues;
    for (const ReusableLayer &r : st->reusableLayers())
        reusableLayers.insert(r.id);
    for (const ReusableCue &r : st->reusableCues())
        reusableCues.insert(r.id);
    for (const Production &p : st->productions())
    {
        for (const CueList &list : p.lists)
        {
            if (list.isSubCues())
            {
                bool parent = false;
                for (const CueList &other : p.lists)
                    parent = parent || other.cue(list.subOf) != nullptr;
                if (!parent)
                    out << ReviewContext::make(QStringLiteral("CUE-11"), ReviewFinding::Blocker,
                        tr("The sub-cues '%1' belong to a cue that was deleted.").arg(list.name),
                        { listKey(list) }, QByteArray::number(list.subOf), QStringLiteral("list"),
                        QVariantList() << list.id);
                continue;
            }
            if (list.looks)
                continue;
            const QList<ResolvedCue> &res = ctx.resolved(list);
            for (int i = 0; i < list.cues.count(); ++i)
            {
                const Cue &cue = list.cues.at(i);
                QStringList broken;
                for (quint32 inc : cue.includes)
                    if (list.cue(inc) == nullptr)
                        broken << tr("an included cue that was deleted");
                if (cue.reusable != invalidId() && !reusableCues.contains(cue.reusable))
                    broken << tr("a reusable cue that was deleted");
                for (const Layer &l : cue.layers)
                    if (l.reusable != invalidId() && !reusableLayers.contains(l.reusable))
                        broken << tr("a reusable layer that was deleted");
                if (!broken.isEmpty())
                {
                    broken.removeDuplicates();
                    out << ReviewContext::make(QStringLiteral("CUE-11"), ReviewFinding::Blocker,
                        tr("%1 uses %2.").arg(ctx.cueText(list, i), broken.join(QStringLiteral(", "))),
                        { cueKey(list, cue.id) }, broken.join(QLatin1Char(',')).toUtf8(),
                        QStringLiteral("cue"), QVariantList() << cue.id);
                }
                if (i < res.count() && !res.at(i).skippedIncludes.isEmpty())
                {
                    QStringList loops;
                    QByteArray fp;
                    for (quint32 inc : res.at(i).skippedIncludes)
                    {
                        loops << st->cueLabel(list, list.indexOf(inc));
                        fp += QByteArray::number(inc) + ',';
                    }
                    out << ReviewContext::make(QStringLiteral("CUE-11"), ReviewFinding::Warning,
                        tr("%1 includes %2, which would loop back to it — left out.")
                            .arg(ctx.cueText(list, i), loops.join(QStringLiteral(", "))),
                        { cueKey(list, cue.id) }, fp, QStringLiteral("cue"), QVariantList() << cue.id);
                }
            }
        }
    }
}

/****************************************************************************
 * Hits (VC)
 ****************************************************************************/

/** What a hit puts on stage per fixture and attribute (not intensity, which
 *  mixes): the winning look's value and name. */
QHash<QPair<quint32, QString>, QPair<QString, QString>> ShowReviewChecks::hitStage(ReviewContext &ctx, const ShowTree::ResolvedCue &rc)
{
    QHash<QPair<quint32, QString>, QPair<QString, QString>> stage;
    for (const ResolvedLayer &layer : rc.layers)
    {
        const QList<quint32> fixtures = ctx.targetFixtures(layer.target);
        for (auto it = layer.values.constBegin(); it != layer.values.constEnd(); ++it)
        {
            if (it.key() == KeyDimmer || isLineParamKey(it.key()) || it.key() == KeyFormation || it.value().look.none)
                continue;
            const QPair<QString, QString> v(lookValue(it.value().look), lookName(ctx, it.value().look));
            for (quint32 fid : fixtures)
                stage.insert(qMakePair(fid, it.key()), v);   // later layers win
        }
    }
    return stage;
}

static void vc01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ShowTreeController *st = ctx.doc()->showTree();
    for (const Production &p : st->productions())
    {
        const CueList *looks = p.looks();
        if (looks == nullptr || looks->cues.count() < 2)
            continue;
        const QList<ResolvedCue> &res = ctx.resolved(*looks);
        if (res.count() != looks->cues.count())
            continue;
        QList<QHash<QPair<quint32, QString>, QPair<QString, QString>>> stages;
        for (const ResolvedCue &rc : res)
            stages << ShowReviewChecks::hitStage(ctx, rc);
        for (int a = 0; a < looks->cues.count(); ++a)
        {
            for (int b = a + 1; b < looks->cues.count(); ++b)
            {
                const Cue &ha = looks->cues.at(a), &hb = looks->cues.at(b);
                if (!st->sameHitPlace(ha.id, hb.id))
                    continue;
                QMap<QString, QList<quint32>> fights;     // attribute -> fixtures
                for (auto it = stages.at(a).constBegin(); it != stages.at(a).constEnd(); ++it)
                {
                    auto other = stages.at(b).constFind(it.key());
                    if (other != stages.at(b).constEnd() && other.value().first != it.value().first)
                        fights[it.key().second] << it.key().first;
                }
                if (fights.isEmpty())
                    continue;
                QStringList what;
                QList<quint32> all;
                QByteArray fp;
                for (auto it = fights.begin(); it != fights.end(); ++it)
                {
                    std::sort(it.value().begin(), it.value().end());
                    what << keyLabel(it.key()).toLower();
                    for (quint32 fid : it.value())
                    {
                        if (!all.contains(fid))
                            all << fid;
                        fp += it.key().toUtf8() + QByteArray::number(fid) + ',';
                    }
                }
                std::sort(all.begin(), all.end());
                const QString nameA = ha.name.isEmpty() ? st->cueLabel(*looks, a) : ha.name;
                const QString nameB = hb.name.isEmpty() ? st->cueLabel(*looks, b) : hb.name;
                // decided (can change): any two hits in one place can be on
                // together; a button that steps through them is accepted with a note.
                out << ReviewContext::make(QStringLiteral("VC-01"), ReviewFinding::Warning,
                    tr("Hits '%1' and '%2' (%3) both set the %4 of %5 and can be on at once — "
                       "whichever was pressed last wins.")
                        .arg(nameA, nameB, st->hitPlace(ha.id), what.join(tr(" and ")), fixtureNames(ctx, all)),
                    { QStringLiteral("list:%1/cue:%2").arg(looks->id).arg(ha.id),
                      QStringLiteral("list:%1/cue:%2").arg(looks->id).arg(hb.id) },
                    fp, QStringLiteral("cue"), QVariantList() << ha.id);
            }
        }
    }
}

/****************************************************************************
 * The list
 ****************************************************************************/

QList<ShowReview::Check> ShowReviewChecks::treeChecks()
{
    typedef ShowReview S;
    return {
        { QStringLiteral("PAL-01"), tr("Two layers, one attribute"), S::Palettes,
          tr("When two layers of a cue light the same fixture and set the same attribute "
             "differently, the lower one wins. Change the order (or a group) and the look "
             "changes. Make one a child layer, or take the fixture out of one group."), pal01 },
        { QStringLiteral("PAL-02"), tr("A look that never shows"), S::Palettes,
          tr("A look the one below always covers, an effect that matches none of its fixtures, or "
             "a dimmer that reaches only some heads: it's in the scene, but not on stage."), pal02 },
        { QStringLiteral("PAL-03"), tr("A palette its fixtures can't play"), S::Palettes,
          tr("A colour on lights with no colour, a gobo on lights with no wheel, a position on "
             "lights that can't move: they ignore it."), pal03 },
        { QStringLiteral("PAL-05"), tr("Pointing at nothing"), S::Palettes,
          tr("A cue, scene or palette that names a palette, group, fixture or stage target that "
             "was deleted plays on nothing there, silently."), pal05 },
        { QStringLiteral("CUE-01"), tr("Tracks into another song"), S::Cues,
          tr("In a tracking list a value stays until a cue changes it. A special from one song "
             "still up three songs later is the classic tracking surprise. Where this show's songs "
             "flow into each other that is how it is meant to run, and only a look that played right "
             "through a song no cue touched it in is listed."), cue01 },
        { QStringLiteral("CUE-02"), tr("No block at the top of a song"), S::Cues,
          tr("When the first cue of a song tracks, editing the end of the song before changes "
             "it. A Block cue at the top of each song keeps songs apart. Not asked where this show's "
             "songs flow into each other."), cue02 },
        { QStringLiteral("CUE-03"), tr("A cue that changes nothing"), S::Cues,
          tr("A cue that puts out exactly what the cue before did: the stage manager calls GO and "
             "nothing happens. Usually its content moved to another cue."), cue03 },
        { QStringLiteral("CUE-04"), tr("Empty cue"), S::Cues,
          tr("A cue with nothing in it. In a Block cue that's a blackout, which is fine when it's "
             "called one."), cue04 },
        { QStringLiteral("CUE-05"), tr("Auto-follow with no time"), S::Cues,
          tr("A cue that goes on to the next at once, with no fade and no hold, is never seen."), cue05 },
        { QStringLiteral("CUE-06"), tr("Duplicate cue numbers"), S::Cues,
          tr("Two cues with one number in a list: the stage manager, GO by number and show "
             "control can't tell them apart."), cue06 },
        { QStringLiteral("CUE-07"), tr("Skipped cues left skipped"), S::Cues,
          tr("Skip is a rehearsal tool. A skip left on is a missing cue on opening night; "
             "worst when it's the base cue, or another cue includes it."), cue07 },
        { QStringLiteral("CUE-08"), tr("Base cue problems"), S::Cues,
          tr("A released layer goes back to the base cue. With no base cue, a deleted or "
             "skipped one, it goes dark instead."), cue08 },
        { QStringLiteral("CUE-11"), tr("Include loops and dangling references"), S::Cues,
          tr("An include that would loop is left out; an include, reusable or sub-cue list whose "
             "cue was deleted plays nothing."), cue11 },
        { QStringLiteral("CUE-12"), tr("Originals still played"), S::Cues,
          tr("After Import in place the Show Tree list plays the show and the chaser it came "
             "from is kept to Restore. Something that still plays the old chaser plays a show "
             "that no longer matches the list."), cue12 },
        { QStringLiteral("CUE-17"), tr("A press that tracks or repeats"), S::Cues,
          tr("Dim and Brighten on the candles' IR remote are button presses, not states: each "
             "time one is sent, every candle in the room takes one more step. The Show Tree sends "
             "a press only in the cue that sets it — the cues it tracks into send nothing there "
             "— but a Back to that cue, a jump to it or running it again presses it again, and "
             "a chase presses it every time it comes round. Give the press a cue of its own, with "
             "a short Window, and set Release After This Cue on it."), cue17 },
        { QStringLiteral("CUE-18"), tr("Reusable uses with their own fades"), S::Cues,
          tr("The uses of a reusable layer or cue share an effect's fade in and out. In a show "
             "saved before they did, the uses can have different fades: each keeps its own, as "
             "saved, and a change to one use's fades stays that use's, until they are made one."),
          cue18 },
        { QStringLiteral("CUE-19"), tr("A loop that never goes round"), S::Cues,
          tr("A loop until GO goes round by itself, so its cues are on Auto-follow. One that waits "
             "for GO stops it there, and the GO goes on past the loop."), cue19 },
        { QStringLiteral("VC-01"), tr("Hits that fight in one place"), S::Hits,
          tr("Two hits in the same place that set the same attribute on the same lights: the "
             "stage depends on which was pressed last. Give them different places, or different "
             "lights, or accept it when one button steps through them."), vc01 },
    };
}
