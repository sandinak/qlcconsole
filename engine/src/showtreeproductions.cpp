/*
  Q Light Controller Plus
  showtreeproductions.cpp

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

/* Multiple productions (docs/design/SHOW_TREE_DESIGN.md §8 P5): which production is
   current -- what GO, the footer, VC and show control play -- its main list
   and its timecode source. The current production is the show's main cue
   list seen from the tree: making a production current makes its main
   list's chaser the main cue list, and a main cue list chosen elsewhere (a
   chaser editor) makes its production current. One source of truth for what
   a GO with no list plays. */

#include "showtreecontroller.h"
#include "timecodesource.h"
#include "showcontrol.h"
#include "chaser.h"
#include "doc.h"

#include <QCoreApplication>
#include <QHash>

using namespace ShowTree;

QList<quint32> ShowTreeController::playableLists(quint32 productionId) const
{
    QList<quint32> out;
    const Production *p = production(productionId);
    if (p == nullptr)
        return out;
    for (const CueList &l : p->lists)
        if (!l.looks && !l.isSubCues())
            out << l.id;
    return out;
}

quint32 ShowTreeController::mainList(quint32 productionId) const
{
    const Production *p = production(productionId);
    return p == nullptr ? invalidId() : p->mainCueList();
}

quint32 ShowTreeController::productionOfChaser(quint32 chaserId, quint32 *listId) const
{
    if (chaserId == invalidId())
        return invalidId();
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues() && l.chaser == chaserId)
            {
                if (listId != nullptr)
                    *listId = l.id;
                return p.id;
            }
    return invalidId();
}

bool ShowTreeController::setCurrentProduction(quint32 productionId)
{
    if (productionId != invalidId() && production(productionId) == nullptr)
        return false;
    const bool moved = productionId != m_current;
    m_current = productionId;
    applyProductionTimecode();
    syncCurrentProduction();
    if (moved)
    {
        m_doc->setModified();
        emit currentProductionChanged();
    }
    return true;
}

bool ShowTreeController::setMainList(quint32 listId)
{
    quint32 pid = invalidId();
    const CueList *list = cueList(listId, &pid);
    if (list == nullptr || list->looks || list->isSubCues())
        return false;
    if (production(pid)->mainList == listId)
        return true;
    // The tree's choice from here on, an undo step as any edit.
    m_outsideMain.remove(pid);
    const bool ok = edit(tr("Main list"), [&](QList<Production> &ps) {
        for (Production &p : ps)
            if (p.id == pid)
            {
                p.mainList = listId;
                return true;
            }
        return false;
    });
    if (ok && pid == m_current)
        emit currentProductionChanged();
    return ok;
}

bool ShowTreeController::setProductionTimecode(quint32 productionId, qint32 universe)
{
    if (universe < -2)
        universe = -2;
    const Production *prod = production(productionId);
    if (prod == nullptr)
        return false;
    if (prod->timecode == universe)
        return true;
    const bool ok = edit(tr("Timecode source"), [&](QList<Production> &ps) {
        for (Production &p : ps)
            if (p.id == productionId)
            {
                p.timecode = universe;
                return true;
            }
        return false;
    });
    applyProductionTimecode();
    return ok;
}

void ShowTreeController::syncCurrentProduction()
{
    if (m_current == invalidId())
        return;
    if (production(m_current) == nullptr)
    {
        // Deleted (or undone away): no current production; the main cue
        // list is whatever it was left as.
        m_current = invalidId();
        applyProductionTimecode();
        emit currentProductionChanged();
        return;
    }
    applyProductionTimecode();
    ShowControl *sc = m_doc->showControl();
    const CueList *list = cueList(mainList(m_current));
    if (sc == nullptr || list == nullptr || m_doc->function(list->chaser) == nullptr)
        return;
    if (sc->mainCueList() == list->chaser)
        return;
    m_settingMain = true;
    sc->setMainCueList(list->chaser);
    m_settingMain = false;
}

void ShowTreeController::applyProductionTimecode()
{
    TimecodeSource *tc = m_doc->timecodeSource();
    if (tc == nullptr)
        return;
    const Production *p = production(m_current);
    tc->setProductionUniverse(p != nullptr ? p->timecode : -2);
}

void ShowTreeController::slotMainCueListChanged(quint32 chaserId)
{
    // Our own setting, or a chaser deleted by a bake (the next sync points
    // the main cue list at the production's list again).
    if (m_settingMain || m_baking)
        return;
    quint32 listId = invalidId();
    const quint32 pid = productionOfChaser(chaserId, &listId);
    if (pid == invalidId())
    {
        // A plain chaser (or none) is the main cue list now: GO plays it,
        // not a production.
        if (m_current != invalidId())
        {
            m_current = invalidId();
            applyProductionTimecode();
            emit currentProductionChanged();
        }
        return;
    }
    // A list of a production: it is current, with that list as its main --
    // the operator's choice, as the main cue list itself is, not an undo step.
    for (Production &p : m_productions)
        if (p.id == pid)
            p.mainList = listId;
    m_outsideMain.insert(pid, listId);
    m_current = pid;
    applyProductionTimecode();
    emit currentProductionChanged();
}

/****************************************************************************
 * Duplicate and paste: a cue list, a production, a reusable cue (Q215)
 ****************************************************************************/

namespace {

/** The ids a copy of some lists / cues takes, old -> new. */
struct CopyMap
{
    QHash<quint32, quint32> cues;
    QHash<quint32, quint32> lists;
};

quint32 mapped(const QHash<quint32, quint32> &m, quint32 id)
{
    return m.value(id, id);
}

/** New ids for the layers of @a layers, their parents following. A layer
 *  that uses a reusable keeps using it (the reusable is shared). */
void freshLayers(QList<Layer> &layers, const std::function<quint32()> &newId)
{
    QHash<quint32, quint32> ids;
    for (Layer &l : layers)
    {
        const quint32 nid = newId();
        ids.insert(l.id, nid);
        l.id = nid;
    }
    for (Layer &l : layers)
        if (l.parent != invalidId())
            l.parent = ids.value(l.parent, invalidId());
}

/** Ids for every cue of @a lists (and the lists), before any is copied, so
 *  includes, sub-cue lists, hit scopes and sections can follow. */
void planCopy(const QList<CueList> &lists, const std::function<quint32()> &newId, CopyMap *map)
{
    for (const CueList &l : lists)
    {
        map->lists.insert(l.id, newId());
        for (const Cue &c : l.cues)
            map->cues.insert(c.id, newId());
    }
}

/** A deep copy of @a src with the ids of @a map. What it plays is generated
 *  again (no chaser, no collections), and it is not an import. */
CueList copyOfList(const CueList &src, const CopyMap &map, const std::function<quint32()> &newId,
                   int *songHits = nullptr)
{
    CueList l = src;
    l.id = mapped(map.lists, src.id);
    l.chaser = invalidId();
    l.source = invalidId();
    l.inPlace = false;
    l.originals.clear();
    if (l.baseCue != invalidId())
        l.baseCue = mapped(map.cues, l.baseCue);
    if (l.subOf != invalidId())
        l.subOf = mapped(map.cues, l.subOf);
    for (SectionHead &h : l.sections)
        if (h.cue != invalidId())
            h.cue = mapped(map.cues, h.cue);
    // Its calling script calls the copies; a cue that wasn't copied with it
    // isn't called on the copy's script.
    QList<ScriptAnchor> anchors;
    for (ScriptAnchor a : l.script.anchors)
        if (map.cues.contains(a.cue))
        {
            a.cue = map.cues.value(a.cue);
            anchors << a;
        }
    l.script.anchors = anchors;
    for (Cue &c : l.cues)
    {
        c.id = mapped(map.cues, c.id);
        c.collection = invalidId();
        for (quint32 &inc : c.includes)
            inc = mapped(map.cues, inc);
        if (c.link != invalidId())
            c.link = mapped(map.cues, c.link);
        if (c.scopeOf != invalidId())
            c.scopeOf = mapped(map.cues, mapped(map.lists, c.scopeOf));
        // A song under Manual numbering is named by its head cue (Q422): the copy's.
        if (c.scope == HitScope::Section && c.scopeKey.startsWith(QLatin1Char('#')))
        {
            bool ok = false;
            const quint32 head = c.scopeKey.mid(1).toUInt(&ok);
            if (ok)
                c.scopeKey = QLatin1Char('#') + QString::number(mapped(map.cues, head));
        }
        // Songs off: a copied song hit is a hit of its list (no new song place).
        if (songHitToList(c) && songHits != nullptr)
            ++*songHits;
        freshLayers(c.layers, newId);
    }
    return l;
}

QString copyName(const QString &name, const QStringList &taken)
{
    QString n = QCoreApplication::translate("ShowTreeController", "%1 (copy)").arg(name);
    for (int k = 2; taken.contains(n); ++k)
        n = QCoreApplication::translate("ShowTreeController", "%1 (copy %2)").arg(name).arg(k);
    return n;
}

} // namespace

/** What a list written over keeps: its place and what points at it. */
static void keepPlace(CueList &copy, const CueList &over)
{
    copy.id = over.id;
    copy.chaser = over.chaser;
    copy.source = over.source;
    copy.inPlace = over.inPlace;
    copy.originals = over.originals;
}

/** Which of the cue's hits a copied one takes the place of: the one it reads as. */
static bool sameHit(const Cue &there, const Cue &hit)
{
    return hit.name.trimmed().isEmpty() ? there.name.trimmed().isEmpty() && there.hitNo == hit.hitNo
                                        : there.name.trimmed().compare(hit.name.trimmed(), Qt::CaseInsensitive) == 0;
}

void ShowTreeController::hitsAlong(const QHash<quint32, quint32> &cues, Along *along)
{
    for (const Production &p : std::as_const(m_productions))
        if (const CueList *l = p.looks())
            for (const Cue &c : l->cues)
            {
                if (c.scope != HitScope::Cue || !cues.contains(c.scopeOf))
                    continue;
                Cue hit = c;                        // its number too: H1 is H1 there
                hit.id = newId();
                hit.collection = invalidId();
                hit.scopeOf = cues.value(c.scopeOf);
                freshLayers(hit.layers, [this] { return newId(); });
                along->hits << hit;
            }
    if (!along->hits.isEmpty() && along->section == invalidId())
        along->section = newId();
}

ShowTreeController::Along ShowTreeController::alongWith(const QList<QPair<quint32, quint32>> &copies, quint32 toListId)
{
    Along out;
    const CueList *to = cueList(toListId, &out.production);
    if (to == nullptr || to->looks)
        return out;                                 // a cue pasted as a hit has neither
    for (const QPair<quint32, quint32> &copy : copies)
    {
        CopyMap map;
        map.cues.insert(copy.first, copy.second);
        if (const CueList *src = to->isSubCues() ? nullptr : cueList(subCueList(copy.first)))
        {
            const CueList *over = cueList(subCueList(copy.second));
            QHash<QString, const Cue *> there;      // by their own number
            for (int i = 0; over != nullptr && i < over->cues.count(); ++i)
                there.insert(cueNumberAt(*over, i), &over->cues.at(i));
            map.lists.insert(src->id, over != nullptr ? over->id : newId());
            QHash<quint32, quint32> plays;
            for (int i = 0; i < src->cues.count(); ++i)
            {
                const Cue *was = there.take(cueNumberAt(*src, i));
                const quint32 id = was != nullptr ? was->id : newId();
                map.cues.insert(src->cues.at(i).id, id);
                plays.insert(id, was != nullptr ? was->collection : invalidId());
            }
            CueList subs = copyOfList(*src, map, [this] { return newId(); });
            if (over != nullptr)
                keepPlace(subs, *over);
            for (Cue &c : subs.cues)
            {
                c.collection = plays.value(c.id, invalidId());
                m_movesFrom.insert(c.id, map.cues.key(c.id));
            }
            out.subs << subs;
        }
        hitsAlong(map.cues, &out);
    }
    return out;
}

void ShowTreeController::putAlong(QList<Production> &ps, const Along &along)
{
    for (Production &p : ps)
    {
        if (p.id != along.production)
            continue;
        for (const CueList &subs : along.subs)
        {
            CueList *have = nullptr;
            for (CueList &l : p.lists)
                if (l.isSubCues() && l.subOf == subs.subOf)
                    have = &l;
            if (have != nullptr)
                *have = subs;
            else
                p.lists << subs;
        }
        if (along.hits.isEmpty())
            return;
        if (p.looks() == nullptr)
        {
            CueList fresh;
            fresh.id = along.section;
            fresh.name = tr("Hits");
            fresh.looks = true;
            p.lists << fresh;
        }
        CueList *l = p.looks();
        QSet<quint32> put;
        for (Cue hit : along.hits)
        {
            Cue *same = nullptr;
            for (Cue &c : l->cues)
                if (same == nullptr && c.scope == HitScope::Cue && c.scopeOf == hit.scopeOf && !put.contains(c.id)
                    && sameHit(c, hit))
                    same = &c;
            if (same != nullptr)
            {
                hit.id = same->id;
                hit.number = same->number;
                hit.hitNo = same->hitNo;
                hit.collection = same->collection;
                *same = hit;
            }
            else
            {
                hit.number = numberForInsert(*l, int(l->cues.count()) - 1);
                l->cues << hit;
            }
            put.insert(hit.id);
        }
        return;
    }
}

quint32 ShowTreeController::pasteCueList(quint32 listId, quint32 toProductionId, bool nameAsIs, const QString &name)
{
    quint32 fromProduction = invalidId();
    const CueList *src = cueList(listId, &fromProduction);
    if (src == nullptr || src->looks || src->isSubCues() || production(toProductionId) == nullptr)
        return invalidId();
    // The list and the sub-cue lists of its cues, ids made up front.
    QList<CueList> parts { *src };
    const Production *from = production(fromProduction);
    for (const CueList &sub : from->lists)
        if (sub.isSubCues() && src->indexOf(sub.subOf) >= 0)
            parts << sub;
    CopyMap map;
    planCopy(parts, [this] { return newId(); }, &map);
    QList<CueList> copies;
    for (const CueList &part : parts)
        copies << copyOfList(part, map, [this] { return newId(); });
    const quint32 newListId = copies.first().id;
    Along along;
    along.production = toProductionId;
    hitsAlong(map.cues, &along);
    const bool ok = edit(nameAsIs ? tr("Paste cue list") : tr("Duplicate cue list"), [&](QList<Production> &ps) {
        for (Production &p : ps)
        {
            if (p.id != toProductionId)
                continue;
            QStringList taken;
            for (const CueList &l : p.lists)
                taken << l.name;
            // Pasted into another production: the name it had, when free.
            if (!name.isEmpty())
                copies.first().name = name;
            else if (!nameAsIs || taken.contains(copies.first().name))
                copies.first().name = copyName(src->name, taken);
            // Beside its original: not both of them on every timed cue.
            if (toProductionId == fromProduction)
                copies.first().followTimecode = false;
            for (const CueList &l : copies)
                p.lists << l;
            putAlong(ps, along);
            return true;
        }
        return false;
    });
    return ok ? newListId : invalidId();
}

bool ShowTreeController::leftTimecode(quint32 listId, quint32 madeId) const
{
    const CueList *from = cueList(listId), *made = cueList(madeId);
    return from != nullptr && made != nullptr && from->followTimecode && !made->followTimecode;
}

quint32 ShowTreeController::duplicateCueList(quint32 listId)
{
    quint32 pid = invalidId();
    if (cueList(listId, &pid) == nullptr)
        return invalidId();
    return pasteCueList(listId, pid, false);
}

/** A copy of @a src with the ids of @a map: its lists, hits, main list,
 *  running order and script follow. Its own id and name are the caller's. */
static Production copyOfProduction(const Production &src, const CopyMap &map,
                                   const std::function<quint32()> &newId, int *songHits)
{
    Production p = src;
    p.lists.clear();
    for (const CueList &l : src.lists)
        p.lists << copyOfList(l, map, newId, songHits);
    if (p.mainList != invalidId())
        p.mainList = mapped(map.lists, p.mainList);
    for (RunningSong &r : p.runningOrder)
        if (r.id.startsWith(QLatin1Char('#')))
        {
            bool ok = false;
            const quint32 cue = r.id.mid(1).toUInt(&ok);
            if (ok)
                r.id = QLatin1Char('#') + QString::number(mapped(map.cues, cue));
        }
    for (ScriptAnchor &a : p.listlessScript.anchors)
        a.cue = mapped(map.cues, a.cue);
    return p;
}

quint32 ShowTreeController::pasteProduction(quint32 productionId, int *songHits, const QString &name)
{
    if (songHits != nullptr)
        *songHits = 0;
    const Production *src = production(productionId);
    if (src == nullptr)
        return invalidId();
    CopyMap map;
    planCopy(src->lists, [this] { return newId(); }, &map);
    Production p = copyOfProduction(*src, map, [this] { return newId(); }, songHits);
    p.id = newId();
    const quint32 id = p.id;
    const bool ok = edit(name.isEmpty() ? tr("Duplicate production") : tr("Copy production"), [&](QList<Production> &ps) {
        QStringList taken;
        for (const Production &have : ps)
            taken << have.name;
        p.name = name.isEmpty() ? copyName(src->name, taken) : name;
        ps << p;
        return true;
    });
    return ok ? id : invalidId();
}

bool ShowTreeController::copyCueListOnto(quint32 listId, quint32 toListId, QString *why)
{
    quint32 fromProduction = invalidId(), toProduction = invalidId();
    const CueList *src = cueList(listId, &fromProduction), *dst = cueList(toListId, &toProduction);
    if (src == nullptr || dst == nullptr || listId == toListId || src->looks || dst->looks || src->isSubCues()
        || dst->isSubCues())
        return false;
    if (runningCue(toListId) != invalidId())
    {
        if (why != nullptr)
            *why = tr("%1 is running: stop it first.").arg(dst->name);
        return false;
    }
    QList<CueList> parts { *src };
    for (const CueList &sub : production(fromProduction)->lists)
        if (sub.isSubCues() && src->indexOf(sub.subOf) >= 0)
            parts << sub;
    CopyMap map;
    planCopy(parts, [this] { return newId(); }, &map);
    map.lists.insert(listId, toListId);
    QList<CueList> copies;
    for (const CueList &part : parts)
        copies << copyOfList(part, map, [this] { return newId(); });
    keepPlace(copies.first(), *dst);
    copies.first().name = dst->name;
    copies.first().note = dst->note;
    // In one production only one of the two goes by the timecode (pasteCueList()).
    if (fromProduction == toProduction)
    {
        copies.first().followTimecode = dst->followTimecode && !src->followTimecode;
        copies.first().timecodeClock = dst->timecodeClock;
    }
    Along along;
    along.production = toProduction;
    hitsAlong(map.cues, &along);
    // A hit living at a cue that goes: at the new cue of its number.
    QHash<quint32, quint32> now;
    for (int i = 0; i < dst->cues.count(); ++i)
    {
        const int at = indexOfNumber(copies.first(), cueNumber(*dst, i));
        if (at >= 0)
            now.insert(dst->cues.at(i).id, copies.first().cues.at(at).id);
    }
    return edit(tr("Copy cue list"), [&](QList<Production> &ps) {
        for (Production &p : ps)
        {
            if (p.id != toProduction)
                continue;
            for (CueList &l : p.lists)
            {
                if (l.id == toListId)
                    l = copies.first();
                else if (l.looks)
                    for (Cue &hit : l.cues)
                        if (hit.scope == HitScope::Cue)
                            hit.scopeOf = mapped(now, hit.scopeOf);
            }
            // The sub-cues of the cues that went go with them (normalizeLooks).
            p.lists << copies.mid(1);
            putAlong(ps, along);
            return true;
        }
        return false;
    });
}

/** Cue number @a number of song @a from as a number of song @a to: "1.0.2" of
 *  1 is "4.0.2" of 4; 101.5 of 100 is 401.5 of 400. */
static QString songNumber(const QString &number, Numbering numbering, const QString &from, const QString &to)
{
    const int dot = int(number.indexOf(QLatin1Char('.')));
    const QString first = dot < 0 ? number : number.left(dot), rest = dot < 0 ? QString() : number.mid(dot);
    if (numbering == Numbering::ShowPartIteration)
        return to + rest;
    return QString::number(first.toInt() - from.toInt() + to.toInt()) + rest;
}

QList<quint32> ShowTreeController::hitsTaken(quint32 cueId, quint32 toCueId, bool subs) const
{
    QList<quint32> out;
    const QList<quint32> own = hitsAt(HitScope::Cue, cueId);
    for (quint32 there : hitsAt(HitScope::Cue, toCueId))
        if (std::any_of(own.cbegin(), own.cend(), [&](quint32 h) { return sameHit(*cue(there), *cue(h)); }))
            out << there;
    const CueList *a = subs ? cueList(subCueList(cueId)) : nullptr;
    const CueList *b = a == nullptr ? nullptr : cueList(subCueList(toCueId));
    for (int i = 0; b != nullptr && i < a->cues.count(); ++i)
        for (int k = 0; k < b->cues.count(); ++k)
            if (cueNumberAt(*a, i) == cueNumberAt(*b, k))
                out << hitsTaken(a->cues.at(i).id, b->cues.at(k).id, false);
    return out;
}

QList<quint32> ShowTreeController::hitsTaken(quint32 listId, const Section &song, quint32 toListId,
                                             const Section &over) const
{
    QList<quint32> out;
    const CueList *src = cueList(listId), *dst = cueList(toListId);
    if (src == nullptr || dst == nullptr)
        return out;
    const bool whole = song.first < 0;
    const int first = whole ? 0 : song.first, last = whole ? int(src->cues.count()) - 1 : song.last;
    for (int k = whole ? 0 : over.first; k >= 0 && k < dst->cues.count() && (whole || k <= over.last); ++k)
    {
        const QString shown = cueNumber(*dst, k);
        const QString number = whole ? shown : songNumber(shown, listNumbering(toListId), over.key, song.key);
        for (int i = first; i <= last && i < src->cues.count(); ++i)
            if (compareCueNumbers(cueNumber(*src, i), number) == 0)
                out << hitsTaken(src->cues.at(i).id, dst->cues.at(k).id, false);
    }
    return out;
}

bool ShowTreeController::keepsItsTime(const Cue &c, const Section &song, const Section &over)
{
    return c.timecode >= 0 && over.first >= 0 && over.start >= 0 && (c.tcFromSection || song.start >= 0);
}

quint32 ShowTreeController::copySong(quint32 listId, const Section &song, quint32 toListId, const Section &over,
                                     const QString &name, QString *why)
{
    quint32 fromProduction = invalidId(), toProduction = invalidId();
    const CueList *src = cueList(listId, &fromProduction), *dst = cueList(toListId, &toProduction);
    if (src == nullptr || dst == nullptr || src->looks || dst->looks || src->isSubCues() || dst->isSubCues()
        || song.first < 0 || song.last >= src->cues.count())
        return invalidId();
    const Numbering scheme = listNumbering(toListId);
    if (scheme == Numbering::None)
    {
        if (why != nullptr)
            *why = tr("%1 has no songs: its production has no numbering scheme.").arg(dst->name);
        return invalidId();
    }
    const bool onto = over.first >= 0;
    QList<quint32> gone;
    for (int i = over.first; onto && i <= over.last && i < dst->cues.count(); ++i)
        gone << dst->cues.at(i).id;
    if (gone.contains(runningCue(toListId)))
    {
        if (why != nullptr)
            *why = tr("%1 is on stage: go to another song first.")
                       .arg(cueNumber(*dst, dst->indexOf(runningCue(toListId))));
        return invalidId();
    }

    // The song's cues as a list of their own, and their sub-cues.
    CueList part = *src;
    part.cues = src->cues.mid(song.first, song.last - song.first + 1);
    part.sections.clear();
    part.script = CallingScript();
    for (int i = 0; i < part.cues.count(); ++i)
        part.cues[i].number = cueNumber(*src, song.first + i);
    QList<CueList> parts { part };
    for (const CueList &sub : production(fromProduction)->lists)
        if (sub.isSubCues() && part.indexOf(sub.subOf) >= 0)
            parts << sub;
    CopyMap map;
    planCopy(parts, [this] { return newId(); }, &map);
    QList<CueList> copies;
    for (const CueList &p : std::as_const(parts))
        copies << copyOfList(p, map, [this] { return newId(); });
    CueList &main = copies.first();
    for (int i = 0; i < main.cues.count(); ++i)
    {
        Cue &c = main.cues[i];
        const Cue &was = part.cues.at(i);
        // A link or loop inside the song is the copy's own; one out of it
        // was the original's.
        if (!map.cues.contains(was.link))
        {
            c.link = invalidId();
            c.loop = Cue::LoopNone;
        }
        leaveItsTime(c);
        // Its time counts from the song's start, wherever that song starts.
        if (keepsItsTime(was, song, over))
        {
            c.timecode = was.timecode;
            c.tcFromSection = true;
            c.tcOffset = was.tcFromSection ? was.tcOffset : was.timecode - song.start;
            c.tcAnchor = was.tcAnchor;
        }
    }
    SectionHead head;
    for (const SectionHead &h : src->sections)
        if (song.key.isEmpty() ? h.cue == song.headCue : h.key == song.key)
            head = h;
    const Numbering was = listNumbering(listId);
    const quint32 firstId = main.cues.first().id;
    for (auto it = map.cues.constBegin(); it != map.cues.constEnd(); ++it)
        m_movesFrom.insert(it.value(), it.key());
    Along along;
    along.production = toProduction;
    hitsAlong(map.cues, &along);
    const bool ok = edit(tr("Copy song"), [&](QList<Production> &ps) {
        for (Production &p : ps)
        {
            CueList *l = p.id == toProduction ? p.list(toListId) : nullptr;
            if (l == nullptr)
                continue;
            // The numbers the other cues show now, whatever goes.
            QString key = over.key, number;
            if (!onto && scheme != Numbering::Manual && !nextSection(*l, scheme, &key, &number))
                return false;
            QHash<quint32, QString> goneAs;
            for (quint32 id : std::as_const(gone))
                goneAs.insert(id, songNumber(cueNumber(*l, l->indexOf(id)), scheme, key, song.key));
            int at = onto ? over.first : int(l->cues.count());
            for (int i = int(l->cues.count()) - 1; i >= 0; --i)
                if (gone.contains(l->cues.at(i).id))
                    l->cues.removeAt(i);
            QHash<quint32, quint32> now;            // a cue that went: the one with its number
            for (int i = 0; i < main.cues.count(); ++i)
            {
                Cue c = main.cues.at(i);
                const QString had = part.cues.at(i).number;
                c.number.clear();
                if (scheme != Numbering::Manual && was == scheme)
                    c.number = songNumber(had, scheme, song.key, key);
                if (c.number.isEmpty() || indexOfNumber(*l, c.number) >= 0)
                    c.number = scheme == Numbering::Manual
                                   ? numberForInsert(*l, at - 1)
                                   : numberInSection(*l, scheme, at - 1, key);
                if (c.number.isEmpty())
                    return false;
                const QList<quint32> wanted = c.includes;
                c.includes.clear();
                l->cues.insert(at, c);
                for (quint32 inc : wanted)
                    if (canInclude(*l, c.id, inc))
                        l->cues[at].includes << inc;
                for (auto g = goneAs.constBegin(); g != goneAs.constEnd(); ++g)
                    if (compareCueNumbers(g.value(), had) == 0)
                        now.insert(g.key(), c.id);
                ++at;
            }
            for (Cue &c : l->cues)                  // a link to it: to that one too
                c.link = mapped(now, c.link);
            if (scheme == Numbering::Manual && onto)
                for (SectionHead &h : l->sections)
                    if (h.cue == over.headCue)
                        h.cue = firstId;
            if (!onto)
            {
                head.key = key;
                head.cue = scheme == Numbering::Manual ? firstId : invalidId();
                head.name = name;
                head.start = -1;
                for (int i = int(l->sections.count()) - 1; i >= 0; --i)
                    if (scheme != Numbering::Manual && l->sections.at(i).key == key)
                        l->sections.removeAt(i);
                l->sections << head;
            }
            const QString oldPlace = QLatin1Char('#') + QString::number(over.headCue),
                          newPlace = QLatin1Char('#') + QString::number(firstId);
            for (RunningSong &r : p.runningOrder)
                if (onto && r.id == oldPlace)
                    r.id = newPlace;
            // A hit living at a cue that goes: at the new cue of its number.
            for (CueList &hits : p.lists)
                for (Cue &hit : hits.cues)
                {
                    if (!hits.looks)
                        break;
                    if (hit.scope == HitScope::Cue)
                        hit.scopeOf = mapped(now, hit.scopeOf);
                    else if (hit.scope == HitScope::Section && onto && hit.scopeOf == toListId
                             && hit.scopeKey == oldPlace)
                        hit.scopeKey = newPlace;
                }
            p.lists << copies.mid(1);
            putAlong(ps, along);
            return true;
        }
        return false;
    });
    return ok ? firstId : invalidId();
}

bool ShowTreeController::copyProductionOnto(quint32 productionId, quint32 toProductionId, QString *why)
{
    const Production *src = production(productionId), *dst = production(toProductionId);
    if (src == nullptr || dst == nullptr || src == dst)
        return false;
    for (const CueList &l : dst->lists)
        if (!l.looks && !l.isSubCues() && runningCue(l.id) != invalidId())
        {
            if (why != nullptr)
                *why = tr("%1 is running: stop it first.").arg(l.name);
            return false;
        }
    // Which list each copy takes the place of: the main list the main list,
    // the Hits section the Hits section, else the one of its name.
    QHash<quint32, const CueList *> over;
    QSet<quint32> taken;
    auto pair = [&](const CueList *from, const CueList *to) {
        if (from == nullptr || to == nullptr || over.contains(from->id) || taken.contains(to->id))
            return;
        over.insert(from->id, to);
        taken.insert(to->id);
    };
    pair(src->list(src->mainCueList()), dst->list(dst->mainCueList()));
    pair(src->looks(), dst->looks());
    for (const CueList &a : src->lists)
        for (const CueList &b : dst->lists)
            if (!a.looks && !b.looks && !a.isSubCues() && !b.isSubCues()
                && a.name.compare(b.name, Qt::CaseInsensitive) == 0)
                pair(&a, &b);
    CopyMap map;
    planCopy(src->lists, [this] { return newId(); }, &map);
    for (auto it = over.constBegin(); it != over.constEnd(); ++it)
        map.lists.insert(it.key(), it.value()->id);
    Production p = copyOfProduction(*src, map, [this] { return newId(); }, nullptr);
    p.id = dst->id;
    p.name = dst->name;
    for (int i = 0; i < p.lists.count(); ++i)
        if (const CueList *old = over.value(src->lists.at(i).id))
        {
            keepPlace(p.lists[i], *old);
            // A hit of the same name in the same kind of place: a button on
            // the Virtual Console that fires it fires the copy.
            QSet<quint32> used;
            for (Cue &hit : p.lists[i].cues)
                for (const Cue &was : old->cues)
                    if (old->looks && hit.collection == invalidId() && was.collection != invalidId()
                        && !used.contains(was.collection) && was.scope == hit.scope
                        && was.name.compare(hit.name, Qt::CaseInsensitive) == 0)
                    {
                        hit.collection = was.collection;
                        used.insert(was.collection);
                    }
        }
    const bool ok = edit(tr("Copy production"), [&](QList<Production> &ps) {
        for (Production &have : ps)
            if (have.id == p.id)
            {
                have = p;
                return true;
            }
        return false;
    });
    return ok;
}

quint32 ShowTreeController::duplicateReusableCue(quint32 reusableId)
{
    const ReusableCue *src = reusableCue(reusableId);
    if (src == nullptr)
        return invalidId();
    ReusableCue copy = *src;
    copy.standard.clear();          // a copy is his own, not the standard cue
    copy.id = newId();
    freshLayers(copy.layers, [this] { return newId(); });
    QStringList taken;
    for (const ReusableCue &r : m_reusableCues)
        taken << r.name;
    copy.name = copyName(src->name, taken);
    const quint32 id = copy.id;
    const bool ok = edit(tr("Duplicate reusable cue"), [&](QList<Production> &) {
        m_reusableCues << copy;
        return true;
    });
    return ok ? id : invalidId();
}
