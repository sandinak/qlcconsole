/*
  Q Light Controller Plus
  showtreehits.cpp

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

#include "showtreecontroller.h"
#include "showcontrol.h"
#include "hitbuttons.h"
#include "controlmap.h"
#include "chaser.h"
#include "collection.h"
#include "mastertimer.h"
#include "scene.h"
#include "doc.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "fixturerest.h"

#include <QRegularExpression>
#include <QTimer>

using namespace ShowTree;

/* Scoped hits (Q154, Q157; 0.3.1). A hit's place is where it lives in the
   tree -- under a cue, a cue list, its production (the Hits section) or at
   the top (global) -- and it is armed while that place is live. The place
   is only Cue::scope / scopeOf: the hit stays a look of its production's
   Hits section, so its layers, bake, Collection, fades, folders and VC
   buttons are exactly a production hit's. normalizeLooks() moves a hit
   whose cue or list is gone up to its production.

   Arming is read when asked (a VC button asks on hitArmingChanged()):
   whether a list's chaser runs and which cue it is on. Nothing here runs
   per frame.

   A song (board Q422) is a place too: a section of a cue list, named by
   the list (scopeOf) and its sectionId() (scopeKey), armed while the
   list's live cue is in it. followSongHits() keeps a hit with its song
   when the song is renumbered, and takes it up to the list when the song
   goes. */

ShowTree::HitScope ShowTreeController::hitScope(quint32 hitId, quint32 *scopeOf, QString *scopeKey) const
{
    const CueList *l = listOfCue(hitId);
    const Cue *c = l != nullptr && l->looks ? l->cue(hitId) : nullptr;
    if (scopeOf != nullptr)
        *scopeOf = c == nullptr ? invalidId() : c->scopeOf;
    if (scopeKey != nullptr)
        *scopeKey = c == nullptr || c->scope != HitScope::Section ? QString() : c->scopeKey;
    return c == nullptr ? HitScope::Production : c->scope;
}

/* A hit's place's own id: the cue or list it lives under (Cue, List,
   Section), else none. */
static quint32 scopeOfFor(HitScope scope, quint32 placeId)
{
    return scope == HitScope::Cue || scope == HitScope::List || scope == HitScope::Section ? placeId : invalidId();
}

bool ShowTreeController::songExists(quint32 listId, const QString &key) const
{
    if (key.isEmpty())
        return false;
    for (const Section &s : sections(listId))
        if (sectionId(s) == key)
            return true;
    return false;
}

bool ShowTreeController::songOfCue(quint32 cueId, quint32 *listId, QString *key) const
{
    const CueList *l = listOfCue(cueId);
    quint32 cue = cueId;
    if (l != nullptr && l->isSubCues())
    {
        cue = l->subOf;                     // a sub-cue: its cue's song
        l = listOfCue(cue);
    }
    if (l == nullptr || l->looks)
        return false;
    Section s;
    if (!sectionOfCue(cue, &s))
        return false;
    if (listId != nullptr)
        *listId = l->id;
    if (key != nullptr)
        *key = sectionId(s);
    return true;
}

bool ShowTreeController::isSongLive(quint32 listId, const QString &key) const
{
    if (!songExists(listId, key))
        return false;
    const quint32 live = runningCue(listId);
    if (live == invalidId())
        return false;
    quint32 l = invalidId();
    QString k;
    if (!songOfCue(live, &l, &k) || l != listId || k != key)
        return false;
    // Left out tonight (a jump straight into it still plays it): never live.
    quint32 prod = invalidId();
    cueList(listId, &prod);
    if (const Production *p = production(prod))
        for (const RunningSong &rs : p->runningOrder)
            if (rs.id == key && rs.skip)
                return false;
    return true;
}

QString ShowTreeController::songPlace(quint32 listId, const QString &key) const
{
    for (const Section &s : sections(listId))
    {
        if (sectionId(s) != key)
            continue;
        // "2 Everybody Scream", "200", or a Manual song by its name.
        QString what = s.key;
        if (!s.name.isEmpty())
            what = what.isEmpty() ? s.name : tr("%1 %2").arg(what, s.name);
        if (what.isEmpty())
        {
            const CueList *l = cueList(listId);
            what = l == nullptr ? QString() : tr("at cue %1").arg(cueLabel(*l, s.first));
        }
        return tr("in song %1").arg(what);
    }
    return tr("in a song that is gone");
}

/** The production a place belongs to (Global: @a placeId if a production,
    else the current one, else the first); invalid when there is no such
    place. */
static quint32 placeProduction(const ShowTreeController *st, HitScope scope, quint32 placeId)
{
    quint32 prod = invalidId();
    switch (scope)
    {
    case HitScope::Cue:
    {
        const CueList *l = st->listOfCue(placeId);
        if (l == nullptr || l->looks)
            return invalidId();
        st->cueList(l->id, &prod);
        return prod;
    }
    case HitScope::List:
    case HitScope::Section:
    {
        const CueList *l = st->cueList(placeId, &prod);
        return l == nullptr || l->looks || l->isSubCues() ? invalidId() : prod;
    }
    case HitScope::Production:
        return st->production(placeId) != nullptr ? placeId : invalidId();
    case HitScope::Global:
        if (st->production(placeId) != nullptr)
            return placeId;
        if (st->production(st->currentProduction()) != nullptr)
            return st->currentProduction();
        return st->productions().isEmpty() ? invalidId() : st->productions().first().id;
    }
    return invalidId();
}

quint32 ShowTreeController::addHit(HitScope scope, quint32 placeId, const QString &name, const QString &songKey)
{
    if (scope == HitScope::Section && !songPlaces())
        return invalidId();             // songs come in a later build
    const quint32 prodId = placeProduction(this, scope, placeId);
    if (prodId == invalidId() || (scope == HitScope::Section && !songExists(placeId, songKey)))
        return invalidId();
    const quint32 sectionId = looksSection(prodId) == invalidId() ? newId() : invalidId();
    const quint32 id = newId();
    const bool ok = edit(tr("New hit"), [&](QList<Production> &ps) {
        for (Production &p : ps)
        {
            if (p.id != prodId)
                continue;
            CueList *l = p.looks();
            if (l == nullptr)
            {
                CueList fresh;
                fresh.id = sectionId;
                fresh.name = tr("Hits");
                fresh.looks = true;
                p.lists << fresh;
                l = &p.lists.last();
            }
            Cue c;
            c.id = id;
            c.name = name;
            c.scope = scope;
            c.scopeOf = scopeOfFor(scope, placeId);
            c.scopeKey = scope == HitScope::Section ? songKey : QString();
            c.number = numberForInsert(*l, int(l->cues.count()) - 1);
            l->cues << c;
            return true;
        }
        return false;
    });
    return ok ? id : invalidId();
}

bool ShowTreeController::setHitScope(const QList<quint32> &hitIds, HitScope scope, quint32 placeId, QString *why,
                                     const QString &songKey)
{
    if (scope == HitScope::Section && !songPlaces())
    {
        if (why != nullptr)
            *why = tr("A hit can't live under a song yet: song places come in a later build. Drop it on the "
                      "song's cue list, a cue or the production.");
        return false;
    }
    const quint32 prodId = scope == HitScope::Global ? invalidId() : placeProduction(this, scope, placeId);
    if ((scope != HitScope::Global && prodId == invalidId())
        || (scope == HitScope::Section && !songExists(placeId, songKey)))
    {
        if (why != nullptr)
            *why = tr("A hit can live under a cue, a song, a cue list or a production, or at the top "
                      "(everywhere).");
        return false;
    }
    QList<quint32> hits;
    for (quint32 h : hitIds)
        if (isLook(h) && !hits.contains(h))
            hits << h;
    if (hits.isEmpty())
        return false;
    const quint32 sectionId = prodId != invalidId() && looksSection(prodId) == invalidId() ? newId() : invalidId();
    const quint32 scopeOf = scopeOfFor(scope, placeId);
    const QString scopeKey = scope == HitScope::Section ? songKey : QString();
    QString label = hits.count() == 1 ? tr("Move hit") : tr("Move %1 hits").arg(hits.count());
    const bool ok = edit(label, [&](QList<Production> &ps) {
        bool any = false;
        Production *dest = nullptr;
        for (Production &p : ps)
            if (p.id == prodId)
                dest = &p;
        auto move = [&](quint32 h) {
            for (Production &p : ps)
                for (CueList &l : p.lists)
                {
                    const int i = l.looks ? l.indexOf(h) : -1;
                    if (i < 0)
                        continue;
                    if (dest != nullptr && dest != &p)
                    {
                        // Into another production: its Hits section.
                        Cue moved = l.cues.takeAt(i);
                        moved.hitNo = 0;
                        moved.hitButton = 0;
                        moved.scope = scope;
                        moved.scopeOf = scopeOf;
                        moved.scopeKey = scopeKey;
                        moved.folder.clear();
                        CueList *to = dest->looks();
                        if (to == nullptr)
                        {
                            CueList fresh;
                            fresh.id = sectionId;
                            fresh.name = tr("Hits");
                            fresh.looks = true;
                            dest->lists << fresh;
                            to = &dest->lists.last();
                        }
                        moved.number = numberForInsert(*to, int(to->cues.count()) - 1);
                        to->cues << moved;
                        return true;
                    }
                    Cue &c = l.cues[i];
                    if (c.scope == scope && c.scopeOf == scopeOf && c.scopeKey == scopeKey)
                        return false;
                    if (scope == HitScope::Cue || c.scope == HitScope::Cue)
                        c.hitNo = 0;        // the next number at its new cue
                    c.scope = scope;
                    c.scopeOf = scopeOf;
                    c.scopeKey = scopeKey;
                    return true;
                }
            return false;
        };
        for (quint32 h : hits)
            any = move(h) || any;
        return any;
    });
    if (!ok && why != nullptr && why->isEmpty())
        *why = tr("Already there");
    return ok;
}

QList<quint32> ShowTreeController::copyHitsTo(const QList<quint32> &hitIds, HitScope scope, quint32 placeId,
                                              const QString &songKey)
{
    const quint32 prodId = placeProduction(this, scope, placeId);
    if (prodId == invalidId() || (scope == HitScope::Section && (!songPlaces() || !songExists(placeId, songKey))))
        return {};
    // Global: kept in the copied hit's own production.
    QList<Cue> copies;
    QList<quint32> prods;
    for (quint32 h : hitIds)
    {
        const CueList *from = listOfCue(h);
        const Cue *src = from == nullptr || !from->looks ? nullptr : from->cue(h);
        if (src == nullptr)
            continue;
        quint32 fromProd = invalidId();
        cueList(from->id, &fromProd);
        Cue copy = *src;
        copy.id = newId();
        copy.collection = invalidId();
        copy.hitButton = 0;
        copy.hitNo = 0;                     // the next number at its cue
        copy.scope = scope;
        copy.scopeOf = scopeOfFor(scope, placeId);
        copy.scopeKey = scope == HitScope::Section ? songKey : QString();
        QHash<quint32, quint32> ids;
        for (Layer &l : copy.layers)
        {
            const quint32 nid = newId();
            ids.insert(l.id, nid);
            l.id = nid;
        }
        for (Layer &l : copy.layers)
            if (l.parent != invalidId())
                l.parent = ids.value(l.parent, invalidId());
        copies << copy;
        prods << (scope == HitScope::Global ? fromProd : prodId);
    }
    if (copies.isEmpty())
        return {};
    QHash<quint32, quint32> sections;
    for (quint32 p : prods)
        if (looksSection(p) == invalidId() && !sections.contains(p))
            sections.insert(p, newId());
    QList<quint32> made;
    const bool ok = edit(copies.count() == 1 ? tr("Copy hit") : tr("Copy %1 hits").arg(copies.count()),
                         [&](QList<Production> &ps) {
        for (int k = 0; k < copies.count(); ++k)
            for (Production &p : ps)
            {
                if (p.id != prods.at(k))
                    continue;
                CueList *l = p.looks();
                if (l == nullptr)
                {
                    CueList fresh;
                    fresh.id = sections.value(p.id);
                    fresh.name = tr("Hits");
                    fresh.looks = true;
                    p.lists << fresh;
                    l = &p.lists.last();
                }
                Cue c = copies.at(k);
                c.number = numberForInsert(*l, int(l->cues.count()) - 1);
                l->cues << c;
                made << c.id;
            }
        return !made.isEmpty();
    });
    return ok ? made : QList<quint32>();
}

QList<quint32> ShowTreeController::hitsAt(HitScope scope, quint32 placeId, const QString &songKey) const
{
    QList<quint32> out;
    for (const Production &p : m_productions)
    {
        if (scope == HitScope::Production && p.id != placeId)
            continue;
        if (const CueList *l = p.looks())
            for (const Cue &c : l->cues)
                if (c.scope == scope
                    && (scope == HitScope::Global || scope == HitScope::Production || c.scopeOf == placeId)
                    && (scope != HitScope::Section || songKey.isEmpty() || c.scopeKey == songKey))
                    out << c.id;
    }
    return out;
}

QString ShowTreeController::songHitsAsListNote(int count)
{
    if (count <= 0)
        return QString();
    return tr("%n song hit(s) became hit(s) of their cue list: song places come in a later build", "", count);
}

QString ShowTreeController::hitPlace(quint32 hitId) const
{
    quint32 scopeOf = invalidId();
    QString key;
    const HitScope scope = hitScope(hitId, &scopeOf, &key);
    switch (scope)
    {
    case HitScope::Global:
        return tr("everywhere");
    case HitScope::Section:
        if (!songPlaces())
            return tr("in a song (song places come in a later build: it never fires here)");
        return songPlace(scopeOf, key);
    case HitScope::Cue:
        if (const CueList *l = listOfCue(scopeOf))
            return tr("in cue %1").arg(cueLabel(*l, l->indexOf(scopeOf)));
        break;
    case HitScope::List:
        if (const CueList *l = cueList(scopeOf))
            return tr("in cue list %1").arg(l->name);
        break;
    case HitScope::Production:
        break;
    }
    const CueList *l = listOfCue(hitId);
    quint32 prod = invalidId();
    if (l != nullptr)
        cueList(l->id, &prod);
    const Production *p = production(prod);
    return p == nullptr ? QString() : tr("in %1").arg(p->name);
}

QList<quint32> ShowTreeController::subGoChosenHits(quint32 cueId) const
{
    QList<quint32> hits;
    for (quint32 h : subGoHits(cueId))
        if (isHitOnSubGo(h))
            hits << h;
    return hits;
}

bool ShowTreeController::isHitOnSubGo(quint32 hitId) const
{
    const Cue *c = cue(hitId);
    return c != nullptr && isLook(hitId) && c->subGo;
}

bool ShowTreeController::setHitsOnSubGo(const QList<quint32> &hitIds, bool on)
{
    const QString label = on ? tr("Sub GO takes hit") : tr("Sub GO skips hit");
    return edit(label, [&](QList<Production> &ps) {
        bool changed = false;
        for (Production &p : ps)
            if (CueList *l = p.looks())
                for (Cue &c : l->cues)
                    if (hitIds.contains(c.id) && c.subGo != on)
                    {
                        c.subGo = on;
                        changed = true;
                    }
        return changed;
    });
}

QString ShowTreeController::subGoText(quint32 cueId) const
{
    if (subCueList(cueId) != invalidId())
        return tr("Sub GO: fires its sub-cues");
    if (subGoHits(cueId).isEmpty())
        return QString();
    const QList<quint32> hits = subGoChosenHits(cueId);
    if (hits.isEmpty())
        return tr("Sub GO: no hits chosen, it does nothing here");
    QStringList names;
    for (quint32 h : hits)
        names << hitName(h);
    if (hits.count() == 1)
        return tr("Sub GO: fires hit %1").arg(names.first());
    return tr("Sub GO: fires %1 in turn").arg(names.join(QStringLiteral(", ")));
}

QString ShowTreeController::hitName(quint32 hitId) const
{
    // A cue's hit: "H1 Ahhh".
    const QString number = hitNumber(hitId);
    if (!number.isEmpty())
    {
        const QString name = cue(hitId)->name;
        return name.isEmpty() ? number : QStringLiteral("%1 %2").arg(number, name);
    }
    // As the tree labels it: an unnamed hit is "Hit N" (bench R10.1).
    if (const CueList *l = listOfCue(hitId))
        return cueLabel(*l, l->indexOf(hitId));
    const Cue *c = cue(hitId);
    return c != nullptr ? c->name : QString();
}

QString ShowTreeController::hitNumber(quint32 hitId) const
{
    const Cue *c = cue(hitId);
    return c != nullptr && c->hitNo > 0 && c->scope == HitScope::Cue && isLook(hitId) ? QStringLiteral("H%1").arg(c->hitNo) : QString();
}

QString ShowTreeController::hitCode(quint32 hitId) const
{
    const QString number = hitNumber(hitId);
    const CueList *l = number.isEmpty() ? nullptr : listOfCue(cue(hitId)->scopeOf);
    if (l == nullptr)
        return QString();
    return cueNumber(*l, l->indexOf(cue(hitId)->scopeOf)) + QLatin1Char('.') + number;
}

/** "1.1.2.H1": the cue ("1.1.2", empty for a bare "H1") and the number. */
static const QRegularExpression &hitCodeForm()
{
    static const QRegularExpression re(QStringLiteral("^(?:(\\d+(?:\\.\\d+)*)\\.)?H([1-9]\\d{0,5})$"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

bool ShowTreeController::isHitCode(const QString &text)
{
    return hitCodeForm().match(text.trimmed()).hasMatch();
}

quint32 ShowTreeController::hitOfCode(const QString &code, quint32 listId, quint32 cueId) const
{
    const QRegularExpressionMatch m = hitCodeForm().match(code.trimmed());
    if (!m.hasMatch())
        return invalidId();
    const QString number = m.captured(1);
    if (!number.isEmpty())
    {
        cueId = invalidId();
        const CueList *list = cueList(listId);
        const CueList *main = list != nullptr && list->isSubCues() ? listOfCue(list->subOf) : list;
        if (main == nullptr || main->looks)
            return invalidId();
        for (int i = 0; i < main->cues.count() && cueId == invalidId(); ++i)
        {
            if (compareCueNumbers(cueNumber(*main, i), number) == 0)
                cueId = main->cues.at(i).id;
        }
        // No cue has it: a sub-cue ("4.2").
        for (int i = 0; i < main->cues.count() && cueId == invalidId(); ++i)
            if (const CueList *subs = cueList(subCueList(main->cues.at(i).id)))
                for (int k = 0; k < subs->cues.count() && cueId == invalidId(); ++k)
                    if (compareCueNumbers(cueNumber(*subs, k), number) == 0)
                        cueId = subs->cues.at(k).id;
    }
    if (cueId == invalidId())
        return invalidId();
    for (quint32 h : hitsAt(HitScope::Cue, cueId))
        if (cue(h)->hitNo == m.captured(2).toInt())
            return h;
    return invalidId();
}

bool ShowTreeController::setHitNumber(quint32 hitId, int number, QString *why)
{
    quint32 cueId = invalidId();
    if (hitNumber(hitId).isEmpty() || hitScope(hitId, &cueId) != HitScope::Cue || number < 1)
    {
        if (why != nullptr)
            *why = number < 1 ? tr("A hit's number is H1 or more.")
                              : tr("Only a cue's hit has a number: this one goes by its name.");
        return false;
    }
    for (quint32 h : hitsAt(HitScope::Cue, cueId))
        if (h != hitId && cue(h)->hitNo == number)
        {
            if (why != nullptr)
                *why = tr("%1 is there already.").arg(hitName(h));
            return false;
        }
    return edit(tr("Renumber hit"), [&](QList<Production> &ps) {
        for (Production &p : ps)
            if (CueList *l = p.looks())
                for (Cue &c : l->cues)
                    if (c.id == hitId && c.hitNo != number)
                    {
                        c.hitNo = number;
                        return true;
                    }
        return false;
    });
}

bool ShowTreeController::renumberHits(quint32 cueId)
{
    return edit(tr("Renumber hits"), [&](QList<Production> &ps) {
        bool changed = false;
        for (Production &p : ps)
            if (CueList *l = p.looks())
            {
                int next = 1;
                for (Cue &c : l->cues)
                {
                    if (c.scope != HitScope::Cue || c.scopeOf != cueId)
                        continue;
                    changed = changed || c.hitNo != next;
                    c.hitNo = next++;
                }
            }
        return changed;
    });
}

void ShowTreeController::numberHits(const QList<Production> &old, QList<Production> &work)
{
    // Where a hit is numbered: its cue, or its production's Hits (all that are not a cue's).
    auto place = [](const CueList *l, const Cue &c) {
        return c.scope == HitScope::Cue ? quint64(c.scopeOf) : (quint64(1) << 32 | l->id);
    };
    QHash<quint32, quint64> was;            // hit -> where it was numbered
    for (const Production &p : old)
        if (const CueList *l = p.looks())
            for (const Cue &c : l->cues)
                if (c.hitNo > 0)
                    was.insert(c.id, place(l, c));
    struct Numbered
    {
        Cue *cue = nullptr;
        int index;                          // in its Hits section
    };
    QHash<quint64, QList<Numbered>> at;     // place -> its hits, in tree order
    for (Production &p : work)
        if (CueList *l = p.looks())
            for (int i = 0; i < l->cues.count(); ++i)
            {
                Cue &c = l->cues[i];
                const quint64 here = place(l, c);
                // A cue's hit no longer: its number there says nothing here.
                if (c.scope != HitScope::Cue && was.value(c.id, here) != here)
                    c.hitNo = 0;
                at[here] << Numbered { &c, i };
            }
    for (auto it = at.cbegin(); it != at.cend(); ++it)
    {
        const QList<Numbered> &hits = it.value();
        QSet<int> used;
        int highest = 0;
        auto take = [&](Cue *c, int number) {
            c->hitNo = number;
            used.insert(number);
            highest = qMax(highest, number);
        };
        // Those that had their number here first, then the rest that bring one.
        for (bool had : { true, false })
            for (const Numbered &h : hits)
            {
                if ((was.contains(h.cue->id) && was.value(h.cue->id) == it.key()) != had || h.cue->hitNo <= 0)
                    continue;
                if (used.contains(h.cue->hitNo))
                    h.cue->hitNo = 0;
                else
                    take(h.cue, h.cue->hitNo);
            }
        for (const Numbered &h : hits)
            if (h.cue->hitNo <= 0)
            {
                // Not a cue's: the "Hit 4" it always read as, its place in the section, while that is free.
                const bool byPlace = h.cue->scope != HitScope::Cue && !used.contains(h.index + 1);
                take(h.cue, byPlace ? h.index + 1 : highest + 1);
            }
    }
}

void ShowTreeController::numberHitButtons(const QList<Production> &old, QList<Production> &work)
{
    QHash<quint32, int> was;                // hit -> its button before
    for (const Production &p : old)
        if (const CueList *l = p.looks())
            for (const Cue &c : l->cues)
                if (c.hitButton > 0)
                    was.insert(c.id, c.hitButton);
    // Where a hit is live: a production, a list, a song; invalid or empty is all of them.
    struct Hit
    {
        Cue *cue = nullptr;
        quint32 production = invalidId();
        quint32 list = invalidId();
        QString song;
    };
    QHash<quint32, quint32> productionOf;   // list -> production
    for (const Production &p : std::as_const(work))
        for (const CueList &l : p.lists)
            productionOf.insert(l.id, p.id);
    QList<Hit> hits;
    for (Production &p : work)
        if (CueList *l = p.looks())
            for (Cue &c : l->cues)
            {
                if (c.scope == HitScope::Cue)
                {
                    c.hitButton = 0;        // it goes by its number there
                    continue;
                }
                Hit h;
                h.cue = &c;
                if (c.scope == HitScope::Production)
                    h.production = p.id;
                else if (c.scope != HitScope::Global)
                {
                    h.production = productionOf.value(c.scopeOf, p.id);
                    h.list = c.scopeOf;
                    if (c.scope == HitScope::Section)
                        h.song = c.scopeKey;
                }
                hits << h;
            }
    auto together = [](const Hit &a, const Hit &b) {
        return (a.production == invalidId() || b.production == invalidId() || a.production == b.production)
               && (a.list == invalidId() || b.list == invalidId() || a.list == b.list)
               && (a.song.isEmpty() || b.song.isEmpty() || a.song == b.song);
    };
    QList<const Hit *> placed;
    auto isFree = [&](const Hit &h, int number) {
        for (const Hit *o : std::as_const(placed))
            if (o->cue->hitButton == number && together(*o, h))
                return false;
        return true;
    };
    // Those that had their button first, then the rest that bring one, then the new.
    for (int pass = 0; pass < 3; ++pass)
        for (const Hit &h : std::as_const(hits))
        {
            if (placed.contains(&h))
                continue;
            int &button = h.cue->hitButton;
            if (pass < 2)
            {
                if (button <= 0 || (pass == 0 && was.value(h.cue->id) != button) || !isFree(h, button))
                    continue;
            }
            else
            {
                button = 1;
                while (!isFree(h, button))
                    ++button;
            }
            placed << &h;
        }
}

int ShowTreeController::hitButtonJob(quint32 hitId) const
{
    const Cue *c = isLook(hitId) ? cue(hitId) : nullptr;
    const int n = c == nullptr ? 0 : c->scope == HitScope::Cue ? c->hitNo : c->hitButton;
    if (n < 1 || n > HitButtons::kMost)
        return HitButtons::Nothing;
    return c->scope == HitScope::Cue ? HitButtons::cueHit(n) : HitButtons::showHit(n);
}

quint32 ShowTreeController::hitOnButton(int job) const
{
    if (job == HitButtons::Nothing)
        return invalidId();
    QList<quint32> hits;
    for (quint32 h : allHits())
        if (hitButtonJob(h) == job)
            hits << h;
    if (hits.isEmpty())
        return invalidId();
    if (!isPreviewOnStage())
    {
        /* Two lists each on a cue with this number: the Run tab's list. Of
           the show's, no two live together have one number. */
        const ControlMap *map = m_doc->controlMap();
        const quint32 run = map != nullptr ? map->runList() : invalidId();
        quint32 pick = invalidId();
        for (quint32 h : std::as_const(hits))
        {
            if (!isHitArmed(h))
                continue;
            quint32 of = invalidId();
            const CueList *l = hitScope(h, &of) == HitScope::Cue ? listOfCue(of) : nullptr;
            if (l != nullptr && l->id == run)
                return h;
            if (pick == invalidId())
                pick = h;
        }
        return pick;
    }
    quint32 cueId = m_previewCue;
    if (isLook(cueId))
    {
        // A hit in edit: its cue's hits, or, not a cue's, itself.
        if (hits.contains(cueId))
            return cueId;
        quint32 of = invalidId();
        if (hitScope(cueId, &of) != HitScope::Cue)
            return invalidId();
        cueId = of;
    }
    const CueList *list = listOfCue(cueId);
    if (list != nullptr && list->isSubCues())
    {
        cueId = list->subOf;
        list = listOfCue(cueId);
    }
    if (list == nullptr)
        return invalidId();
    quint32 production = invalidId();
    cueList(list->id, &production);
    quint32 songList = invalidId();
    QString song;
    const bool inSong = songPlaces() && songOfCue(cueId, &songList, &song);
    for (quint32 h : std::as_const(hits))
    {
        const Cue *c = cue(h);
        quint32 home = invalidId();
        cueList(listOfCue(h)->id, &home);
        const bool here = c->scope == HitScope::Global || (c->scope == HitScope::Production && home == production)
                          || (c->scope == HitScope::List && c->scopeOf == list->id)
                          || (c->scope == HitScope::Section && inSong && c->scopeOf == songList && c->scopeKey == song)
                          || (c->scope == HitScope::Cue && c->scopeOf == cueId);
        if (here)
            return h;
    }
    return invalidId();
}

QString ShowTreeController::noHitOnButtonText(int job) const
{
    if (HitButtons::isShowHit(job))
        return tr("no show hit %1 here").arg(HitButtons::numberOf(job));
    quint32 cueId = isPreviewOnStage() ? m_previewCue : invalidId();
    if (cueId == invalidId() && m_doc->controlMap() != nullptr)
        cueId = runningCue(m_doc->controlMap()->runList());
    if (isLook(cueId))
        hitScope(cueId, &cueId);
    const CueList *l = listOfCue(cueId);
    if (l == nullptr)
        return tr("no cue with a hit H%1 is on").arg(HitButtons::numberOf(job));
    return tr("cue %1 has no hit H%2").arg(cueLabel(*l, l->indexOf(cueId))).arg(HitButtons::numberOf(job));
}

QString ShowTreeController::hitSubGoText(quint32 hitId) const
{
    quint32 cueId = invalidId();
    if (hitScope(hitId, &cueId) != HitScope::Cue || cueId == invalidId())
        return QString();
    if (subCueList(cueId) != invalidId())
        return QString();
    const CueList *l = listOfCue(cueId);
    if (l == nullptr || l->isSubCues())
        return QString();
    const QString label = cueLabel(*l, l->indexOf(cueId));
    if (!isHitOnSubGo(hitId))
        return tr("Sub GO skips this on cue %1 (tick it on the cue's page)").arg(label);
    return tr("Sub GO fires this while cue %1 is live").arg(label);
}

bool ShowTreeController::isHitPlaceLive(HitScope scope, quint32 placeId, const QString &songKey) const
{
    auto productionLive = [this](quint32 prod) {
        return m_current == invalidId() || production(m_current) == nullptr || m_current == prod;
    };
    switch (scope)
    {
    case HitScope::Global:
        return true;
    case HitScope::Production:
        return productionLive(placeId);
    case HitScope::Cue:
    {
        const CueList *l = listOfCue(placeId);
        return l != nullptr && runningCue(l->id) == placeId;
    }
    case HitScope::Section:
        return songPlaces() && isSongLive(placeId, songKey);
    case HitScope::List:
    {
        quint32 prod = invalidId();
        const CueList *l = cueList(placeId, &prod);
        if (l == nullptr || l->looks)
            return false;
        auto runs = [this](const CueList &list) {
            const Function *f = list.chaser == invalidId() ? nullptr : m_doc->function(list.chaser);
            return f != nullptr && f->isRunning();
        };
        if (runs(*l))
            return true;
        // Nothing of its production running: its main list, while the
        // production is current, is "the list we're in".
        const Production *p = production(prod);
        for (const CueList &other : p->lists)
            if (!other.looks && !other.isSubCues() && runs(other))
                return false;
        return productionLive(prod) && mainList(prod) == placeId;
    }
    }
    return false;
}

bool ShowTreeController::isHitArmed(quint32 hitId) const
{
    const CueList *l = listOfCue(hitId);
    const Cue *c = l != nullptr && l->looks ? l->cue(hitId) : nullptr;
    if (c == nullptr)
        return false;
    if (c->scope == HitScope::Production)
    {
        quint32 prod = invalidId();
        cueList(l->id, &prod);
        return isHitPlaceLive(HitScope::Production, prod);
    }
    return isHitPlaceLive(c->scope, c->scopeOf, c->scopeKey);
}

quint32 ShowTreeController::armedHit(const QList<quint32> &hitIds) const
{
    quint32 best = invalidId();
    int bestRank = -1;
    for (quint32 h : hitIds)
    {
        if (!isHitArmed(h))
            continue;
        const int rank = hitScopeRank(hitScope(h));
        if (rank > bestRank)
        {
            best = h;
            bestRank = rank;
        }
    }
    return best;
}

QList<quint32> ShowTreeController::allHits() const
{
    QList<quint32> out;
    for (const ShowTree::Production &p : productions())
        if (const ShowTree::CueList *l = p.looks())
            for (const ShowTree::Cue &c : l->cues)
                out << c.id;
    return out;
}

QList<quint32> ShowTreeController::armedTier(const QList<quint32> &hitIds) const
{
    QList<quint32> out;
    int bestRank = -1;
    for (quint32 h : hitIds)
    {
        if (!isHitArmed(h))
            continue;
        const int rank = hitScopeRank(hitScope(h));
        if (rank > bestRank)
        {
            out.clear();
            bestRank = rank;
        }
        if (rank == bestRank && !out.contains(h))
            out << h;
    }
    return out;
}

/** A hit's place: its scope, its id (the production for a production hit)
    and its song's key. */
struct HitPlace
{
    HitScope scope = HitScope::Production;
    quint32 id = invalidId();
    QString key;
    bool operator==(const HitPlace &o) const { return scope == o.scope && id == o.id && key == o.key; }
};

static HitPlace placeKey(const ShowTreeController *st, quint32 hitId)
{
    HitPlace p;
    p.scope = st->hitScope(hitId, &p.id, &p.key);
    if (p.scope == HitScope::Global)
        p.id = invalidId();
    if (p.scope == HitScope::Production)
    {
        const CueList *l = st->listOfCue(hitId);
        if (l != nullptr)
            st->cueList(l->id, &p.id);
    }
    return p;
}

bool ShowTreeController::sameHitPlace(quint32 a, quint32 b) const
{
    return isLook(a) && isLook(b) && placeKey(this, a) == placeKey(this, b);
}

bool ShowTreeController::setHitsOverride(const QList<quint32> &hitIds, bool on)
{
    const QString label = on ? tr("Make override hit") : tr("Make plain hit");
    return edit(label, [&](QList<Production> &ps) {
        bool changed = false;
        for (Production &p : ps)
            if (CueList *l = p.looks())
                for (Cue &c : l->cues)
                    if (hitIds.contains(c.id) && c.override != on)
                    {
                        c.override = on;
                        changed = true;
                    }
        return changed;
    });
}

bool ShowTreeController::isOverrideHit(quint32 hitId) const
{
    const Cue *c = cue(hitId);
    return c != nullptr && isLook(hitId) && c->override;
}

bool ShowTreeController::hitOverrides(quint32 narrow, quint32 wide) const
{
    if (!isLook(narrow) || !isLook(wide))
        return false;
    const HitPlace n = placeKey(this, narrow);
    const HitPlace w = placeKey(this, wide);
    if (hitScopeRank(n.scope) <= hitScopeRank(w.scope))
        return false;
    if (w.scope == HitScope::Global)
        return true;
    // The production, list and song narrow's place is in.
    quint32 prod = invalidId(), list = invalidId();
    QString song;
    if (n.scope == HitScope::Cue)
    {
        const CueList *l = listOfCue(n.id);
        if (l != nullptr && l->isSubCues())
            l = listOfCue(l->subOf);            // a sub-cue: its cue's list
        if (l != nullptr)
        {
            list = l->id;
            cueList(l->id, &prod);
        }
        songOfCue(n.id, nullptr, &song);
    }
    else if (n.scope == HitScope::List || n.scope == HitScope::Section)
    {
        list = n.id;
        cueList(list, &prod);
        if (n.scope == HitScope::Section)
            song = n.key;
    }
    if (w.scope == HitScope::Production)
        return prod == w.id;
    if (w.scope == HitScope::Section)
        return list == w.id && !song.isEmpty() && song == w.key;
    return w.scope == HitScope::List && list == w.id;
}

void ShowTreeController::noteListRuntime(quint32 chaserId)
{
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
            if (l.chaser == chaserId)
            {
                if (Chaser *ch = qobject_cast<Chaser *>(m_doc->function(chaserId)))
                    connect(ch, &Chaser::currentStepChanged, this, &ShowTreeController::slotListStepChanged,
                            Qt::ConnectionType(Qt::QueuedConnection | Qt::UniqueConnection));
                emit hitArmingChanged();
                return;
            }
}

void ShowTreeController::slotListStepChanged()
{
    emit hitArmingChanged();
}

QColor ShowTreeController::hitColour(quint32 hitId) const
{
    const CueList *list = listOfCue(hitId);
    if (list == nullptr)
        return QColor();
    const int at = list->indexOf(hitId);
    const QList<ResolvedCue> resolved = this->resolved(*list);
    if (at < 0 || at >= resolved.count())
        return QColor();
    for (const ResolvedLayer &rl : resolved.at(at).layers)
    {
        const ResolvedValue v = rl.values.value(KeyColour);
        const QLCPalette *p = v.look.palettes.isEmpty() ? nullptr : m_doc->palette(v.look.palettes.first());
        if (p != nullptr)
            return p->rgbValue();
    }
    return QColor();
}

QList<quint32> ShowTreeController::armedHitsNarrowFirst() const
{
    QList<quint32> out;
    for (HitScope s : { HitScope::Cue, HitScope::Section, HitScope::List, HitScope::Production, HitScope::Global })
        for (quint32 h : allHits())
            if (hitScope(h) == s && isHitArmed(h))
                out << h;
    return out;
}

void ShowTreeController::followSongHits(const QList<Production> &old, QList<Production> &work)
{
    // Songs come in a later build: a file's song hit is kept as it came.
    if (!songPlaces())
        return;
    for (Production &np : work)
    {
        CueList *looks = np.looks();
        if (looks == nullptr)
            continue;
        const Production *op = nullptr;
        for (const Production &p : old)
            if (p.id == np.id)
                op = &p;
        for (Cue &c : looks->cues)
        {
            if (c.scope != HitScope::Section)
                continue;
            const CueList *nl = np.list(c.scopeOf);
            if (nl == nullptr || nl->looks || nl->isSubCues())
            {
                // Its list is gone from here: up to the production.
                c.scope = HitScope::Production;
                c.scopeOf = invalidId();
                c.scopeKey.clear();
                continue;
            }
            const QList<Section> now = sectionsOf(*nl, np.numbering);
            /* Its song's first cue, as the song was before the edit: the
               song is where that cue is now (a renumber moved it to another
               key), as a section's name follows it (rekeySections()). */
            // Under the same scheme only: another scheme makes other songs.
            const CueList *ol = op == nullptr || op->numbering != np.numbering ? nullptr : op->list(c.scopeOf);
            if (ol != nullptr)
            {
                for (const Section &s : sectionsOf(*ol, op->numbering))
                {
                    if (sectionId(s) != c.scopeKey || s.first < 0 || s.first >= ol->cues.count())
                        continue;
                    const int at = nl->indexOf(ol->cues.at(s.first).id);
                    const int si = at < 0 ? -1 : sectionOfIndex(now, at);
                    if (si >= 0)
                        c.scopeKey = sectionId(now.at(si));
                    break;
                }
            }
            bool there = false;
            for (const Section &s : now)
                there = there || sectionId(s) == c.scopeKey;
            if (!there)
            {
                // The song is gone (its cues deleted, numbering off): its list.
                c.scope = HitScope::List;
                c.scopeKey.clear();
            }
        }
    }
}

/****************************************************************************
 * A hit fired in Design, over the cue in edit
 ****************************************************************************/

FunctionParent ShowTreeController::firedHitParent()
{
    return FunctionParent::preview(0x4);
}

bool ShowTreeController::fireHitOverPreview(quint32 hitId)
{
    // Muted on the board: the press is taken, nothing plays.
    if (m_mutedHits.contains(hitId) && m_doc->mode() == Doc::Design)
        return true;
    if (m_doc->isLocked() || m_previewHeld
        || (m_previewState != PreviewState::Playing && m_previewState != PreviewState::Dark))
        return false;
    const Collection *coll = qobject_cast<const Collection *>(m_doc->function(lookFunction(hitId)));
    if (coll == nullptr || m_doc->masterTimer() == nullptr)
        return false;
    m_firedOver = m_previewCue;
    if (m_refireHit == hitId)
    {
        m_refireHeld = true;        // pressed again while it stops: once is enough
        return true;
    }
    /* The hit picked is in preview already: starting it once more would show
       nothing. It is let go of first, and plays from its start as soon as it
       has stopped (a tick or two). */
    bool shown = false;
    if (hitId == m_previewCue)
        for (quint32 fid : coll->functions())
            if (m_previewRunning.contains(fid))
                if (Function *f = m_doc->function(fid))
                {
                    f->stop(previewParent());
                    shown = true;
                }
    if (!shown)
    {
        startFiredHit(hitId);
        return true;
    }
    startRefire(hitId);
    return true;
}

void ShowTreeController::startRefire(quint32 hitId)
{
    m_refireHit = hitId;
    m_refireHeld = true;
    if (m_refireTimer == nullptr)
    {
        m_refireTimer = new QTimer(this);
        m_refireTimer->setInterval(10);
        connect(m_refireTimer, &QTimer::timeout, this, &ShowTreeController::refireStep);
    }
    m_refireTimer->start();
}

void ShowTreeController::refireStep()
{
    const quint32 hit = m_refireHit;
    if (const Collection *c = qobject_cast<const Collection *>(m_doc->function(lookFunction(hit))))
    {
        if (c->isRunning() && c->stopped())
            return;
        for (quint32 fid : c->functions())
            if (const Function *f = m_doc->function(fid))
                if (f->isRunning() && f->stopped())
                    return;             // not out yet
    }
    m_refireTimer->stop();
    m_refireHit = invalidId();
    const bool own = !m_doc->isLocked() && !m_previewHeld && !m_stopHeld && m_previewCue == hit;
    if (own && m_refireHeld)
        startFiredHit(hit);             // on while the key is held: its lamp, its row
    syncPreview();                      // and the preview's own hold on it, back
}

void ShowTreeController::releaseFiredHit(quint32 hitId)
{
    if (m_refireHit == hitId)
        m_refireHeld = false;
}

void ShowTreeController::startFiredHit(quint32 hitId)
{
    Collection *coll = qobject_cast<Collection *>(m_doc->function(lookFunction(hitId)));
    if (coll == nullptr)
        return;
    // Above the show as the cue in edit is, or the edit would cover it.
    for (quint32 fid : coll->functions())
        if (Scene *s = qobject_cast<Scene *>(m_doc->function(fid)))
        {
            s->setEditOverride(true);
            m_firedLooks.insert(fid);
        }
    m_firedHits.removeAll(hitId);
    m_firedHits << hitId;
    coll->start(m_doc->masterTimer(), firedHitParent());
    syncRunHold();
    emit previewChanged();
}

void ShowTreeController::syncFiredHits()
{
    if (m_firedHits.isEmpty())
        return;
    const bool own = !m_doc->isLocked() && !m_previewHeld && m_previewCue == m_firedOver
                     && (m_previewState == PreviewState::Playing || m_previewState == PreviewState::Dark);
    const QList<quint32> fired = m_firedHits;
    for (quint32 hitId : fired)
    {
        Function *f = m_doc->function(lookFunction(hitId));
        if (own && f != nullptr)
            continue;
        m_firedHits.removeAll(hitId);
        if (f != nullptr)
            f->stop(firedHitParent());
    }
    if (m_firedHits.isEmpty())
        releaseFiredLooks(invalidId());
}

void ShowTreeController::firedHitStopped(quint32 fid)
{
    if (m_firedHits.isEmpty() && m_firedLooks.isEmpty())
        return;
    bool ended = false;
    const QList<quint32> fired = m_firedHits;
    for (quint32 hitId : fired)
        if (lookFunction(hitId) == fid)
        {
            // Fired again since: it is on.
            const Function *f = m_doc->function(fid);
            if (f != nullptr && f->sources().contains(firedHitParent()))
                continue;
            m_firedHits.removeAll(hitId);
            ended = true;
        }
    releaseFiredLooks(fid);
    if (ended)
        emit previewChanged();
}

void ShowTreeController::releaseFiredLooks(quint32 stopped)
{
    QSet<quint32> still;        // what the preview and the hits left on play
    for (quint32 fid : std::as_const(m_previewRunning))
        still.insert(fid);
    for (quint32 hitId : std::as_const(m_firedHits))
        if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(lookFunction(hitId))))
            for (quint32 fid : coll->functions())
                still.insert(fid);
    const QSet<quint32> looks = m_firedLooks;
    for (quint32 fid : looks)
    {
        Scene *s = qobject_cast<Scene *>(m_doc->function(fid));
        if (still.contains(fid))
        {
            // The preview's own from here on, or a hit's still on.
            if (m_previewRunning.contains(fid) && m_firedHits.isEmpty())
                m_firedLooks.remove(fid);
            continue;
        }
        /* One of a hit just let go of keeps its place until it has stopped:
           its fade out shows over the cue in edit. One the show plays too
           goes back to it now. */
        if (s != nullptr && s->isRunning() && fid != stopped && s->startedOnlyByPreview())
            continue;
        if (s != nullptr)
            s->setEditOverride(false);
        m_firedLooks.remove(fid);
    }
}

/****************************************************************************
 * Fire Hit: the cue in edit's hits, in turn, while held
 ****************************************************************************/

bool ShowTreeController::isPreviewOnStage() const
{
    return !m_doc->isLocked() && !m_previewHeld && m_previewCue != invalidId()
           && (m_previewState == PreviewState::Playing || m_previewState == PreviewState::Dark);
}

QList<quint32> ShowTreeController::hitsToFire() const
{
    if (!isPreviewOnStage())
        return armedTier(allHits());
    quint32 production = invalidId();
    quint32 cueId = m_previewCue;
    const CueList *list = listOfCue(cueId);
    if (list == nullptr)
        return QList<quint32>();
    if (list->looks)
        return QList<quint32>() << cueId;
    if (list->isSubCues())
    {
        cueId = list->subOf;
        list = listOfCue(cueId);
        if (list == nullptr)
            return QList<quint32>();
    }
    cueList(list->id, &production);
    QList<quint32> hits = hitsAt(HitScope::Cue, cueId);
    quint32 songList = invalidId();
    QString song;
    if (hits.isEmpty() && songPlaces() && songOfCue(cueId, &songList, &song))
        hits = hitsAt(HitScope::Section, songList, song);
    if (hits.isEmpty())
        hits = hitsAt(HitScope::List, list->id);
    if (hits.isEmpty())
        hits = hitsAt(HitScope::Production, production);
    if (hits.isEmpty())
        hits = hitsAt(HitScope::Global, invalidId());
    return hits;
}

int ShowTreeController::hitTurnIn(const QList<quint32> &hits) const
{
    // Another cue, or its hits changed: from the first.
    return hits == m_turnHits && m_turnCue == m_previewCue ? m_turn : 0;
}

quint32 ShowTreeController::nextHitToFire() const
{
    const QList<quint32> hits = hitsToFire();
    return hits.isEmpty() ? invalidId() : hits.at(hitTurnIn(hits) % hits.count());
}

void ShowTreeController::hitTurnTaken()
{
    const QList<quint32> hits = hitsToFire();
    m_turn = hitTurnIn(hits) + 1;
    m_turnHits = hits;
    m_turnCue = m_previewCue;
    emit hitTurnChanged();
}

void ShowTreeController::restartHitTurn()
{
    if (m_turnHits.isEmpty() && m_turn == 0)
        return;
    m_turnHits.clear();
    m_turn = 0;
    emit hitTurnChanged();
}

QString ShowTreeController::noHitText() const
{
    if (!isPreviewOnStage())
        return m_doc->isLocked() ? tr("no hit is armed") : tr("no hit is armed. Pick a cue that has hits");
    return tr("this cue has no hits (+ Hit adds one)");
}

bool ShowTreeController::isHitOn(quint32 hitId) const
{
    const Function *f = m_doc->function(lookFunction(hitId));
    return m_pressedHits.contains(hitId) || (f != nullptr && f->isRunning());
}

bool ShowTreeController::hitPlaysToEnd(quint32 hitId) const
{
    const quint32 fid = lookFunction(hitId);
    return m_doc->effectScriptRunner() != nullptr && m_doc->effectScriptRunner()->hasOneShot(fid)
           && !hitStopsAtRelease(hitId);
}

bool ShowTreeController::hitStopsAtRelease(quint32 hitId) const
{
    // buskFixtures(): a look on a group reaches the group's lights too.
    const QSet<quint32> fixtures = buskFixtures(lookFunction(hitId));
    for (quint32 id : fixtures)
    {
        const Fixture *fx = m_doc->fixture(id);
        if (fx != nullptr
            && (FixtureRest::isHazard(fx) || FixtureRest::isLaser(fx)
                || FixtureRest::makesAtmosphere(fx) || FixtureRest::freezesOnStop(fx)))
            return true;
    }
    return false;
}

bool ShowTreeController::pressHit(quint32 hitId)
{
    Function *f = m_doc->function(lookFunction(hitId));
    if (f == nullptr || m_doc->masterTimer() == nullptr)
        return false;
    if (m_mutedHits.contains(hitId) && m_doc->mode() == Doc::Design)
        return true;        // muted on the board: nothing fires
    m_releasedHits.remove(hitId);
    if (!m_pressClock.isValid())
        m_pressClock.start();
    m_pressedHits.insert(hitId, m_pressClock.elapsed());
    if (f->isRunning())
    {
        // On already: its time again, and a Runs Once effect that has
        // finished plays again.
        hitAgain(hitId);
        if (m_doc->effectScriptRunner() != nullptr)
            m_doc->effectScriptRunner()->restartOneShots(f->id());
    }
    else if (!fireHitOverPreview(hitId))
    {
        f->start(m_doc->masterTimer(), FunctionParent::controlMap());
    }
    return true;
}

void ShowTreeController::playOutHit(quint32 hitId)
{
    if (!m_pressClock.isValid())
        m_pressClock.start();
    /* A trigger's own press started it, not pressHit(): pressed when it
       started, not now, or a hit held for long stays on for a tap's time
       after the key is up. */
    if (!m_pressedHits.contains(hitId))
    {
        const Function *f = m_doc->function(lookFunction(hitId));
        const qint64 on = f != nullptr && f->isRunning() ? qint64(f->elapsed()) : 0;
        m_pressedHits.insert(hitId, m_pressClock.elapsed() - on);
    }
    releaseHit(hitId);
}

void ShowTreeController::releaseHit(quint32 hitId)
{
    if (!m_pressedHits.contains(hitId))
        return;
    // Hazards and machinery: letting go stops them, now.
    if (hitStopsAtRelease(hitId))
    {
        letGoOfHit(hitId);
        return;
    }
    m_releasedHits.insert(hitId);
    if (m_releaseTimer == nullptr)
    {
        m_releaseTimer = new QTimer(this);
        m_releaseTimer->setInterval(20);
        connect(m_releaseTimer, &QTimer::timeout, this, &ShowTreeController::releaseStep);
    }
    m_releaseTimer->start();
}

void ShowTreeController::releaseStep()
{
    const QSet<quint32> released = m_releasedHits;
    for (quint32 hitId : released)
    {
        Function *f = m_doc->function(lookFunction(hitId));
        const bool young = m_pressClock.elapsed() - m_pressedHits.value(hitId) < kHitTapMs;
        // Started, its first tick not here yet (the show's clock was late): it
        // has not been seen, so it is not over.
        const bool waits = f != nullptr && !f->isRunning() && !f->stopped() && !f->sources().isEmpty();
        // A tap fires all of it: its fade in, its Hold, a Runs Once effect.
        if (f != nullptr && (young || waits || (f->isRunning() && isHitLiving(hitId))))
            continue;
        letGoOfHit(hitId);
    }
    if (m_releasedHits.isEmpty())
        m_releaseTimer->stop();
}

void ShowTreeController::letGoOfHit(quint32 hitId)
{
    m_releasedHits.remove(hitId);
    m_pressedHits.remove(hitId);
    releaseFiredHit(hitId);
    if (Function *f = m_doc->function(lookFunction(hitId)))
        f->stop(FunctionParent::controlMap());
    emit previewChanged();
}

bool ShowTreeController::isHitRunning(quint32 hitId) const
{
    const Function *f = m_doc->function(lookFunction(hitId));
    return f != nullptr && f->isRunning();
}

void ShowTreeController::setPreviewHitMuted(quint32 hitId, bool on)
{
    if (on == m_mutedHits.contains(hitId))
        return;
    if (!on)
    {
        m_mutedHits.remove(hitId);
        emit previewChanged();
        return;
    }
    m_mutedHits.insert(hitId);
    /* Cut now, whoever fired it in Design (a key, the board, the cue page):
       MUTE is the preview's, so a hit running for real in Operate is never
       reached here (the board refuses MUTE there). */
    cutHit(hitId);
    emit previewChanged();
}

void ShowTreeController::cutHit(quint32 hitId)
{
    if (m_doc->mode() != Doc::Design)
        return;
    Function *f = m_doc->function(lookFunction(hitId));
    if (f == nullptr || !f->isRunning())
        return;
    m_pressedHits.remove(hitId);
    m_releasedHits.remove(hitId);
    f->stop(firedHitParent());
    f->stop(FunctionParent::controlMap());
}

/****************************************************************************
 * A hit ends by itself
 ****************************************************************************/

namespace
{
/* A time with no end, or a runaway one, is none here: a hit always ends. */
uint hitTimeMs(uint ms)
{
    constexpr uint kLongestMs = 36000000;       // the Hold box's 10 hours
    return ms > kLongestMs ? 0 : ms;
}
}

uint ShowTreeController::hitHoldMs(const Cue &hit)
{
    return hitTimeMs(hit.hold);     // every cue is made with "waits for GO"
}

uint ShowTreeController::hitLifeMs(quint32 hitId) const
{
    const Cue *c = cue(hitId);
    if (c == nullptr)
        return 0;
    uint in = hitTimeMs(c->fadeIn);
    if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(c->collection)))
        for (quint32 fid : coll->functions())
            if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid)))
            {
                if (c->fadeIn == 0)     // else the hit's own is what it fades with
                    in = qMax(in, hitTimeMs(s->fadeInSpeed()));
                const auto fades = s->paletteFades();
                for (const Scene::PaletteFade &pf : fades)
                    in = qMax(in, pf.fadeInMs > 0 ? hitTimeMs(uint(pf.fadeInMs)) : 0);
            }
    // One tick more, so full is reached before it goes.
    uint life = in + hitHoldMs(*c) + MasterTimer::tick();
    if (const EffectScriptRunner *runner = m_doc->effectScriptRunner())
        life = qMax(life, uint(runner->cycleMs(c->collection)));
    return qMax(life, uint(kHitTapMs));
}

bool ShowTreeController::isHitLiving(quint32 hitId) const
{
    const Function *f = m_doc->function(lookFunction(hitId));
    if (f == nullptr || !f->isRunning())
        return false;
    // Its clock is the timer's: started again since, it is back at 0.
    const quint32 at = f->elapsed(), from = m_hitLives.value(hitId, 0);
    if (at < from || at - from < hitLifeMs(hitId))
        return true;
    return m_doc->effectScriptRunner() != nullptr && m_doc->effectScriptRunner()->oneShotState(f->id()) == 0;
}

bool ShowTreeController::hitHoldLeft(quint32 hitId) const
{
    const Cue *c = cue(hitId);
    return c != nullptr && hitHoldMs(*c) > 0 && m_hitLives.contains(hitId)
           && (isHitLiving(hitId) || m_hitHolds.contains(hitId) || m_pressedHits.contains(hitId));
}

bool ShowTreeController::hitPlaysOut(quint32 fid)
{
    return hitStarted(fid);
}

bool ShowTreeController::hitStarted(quint32 fid)
{
    quint32 hitId = invalidId();
    for (const Production &p : std::as_const(m_productions))
        if (const CueList *l = p.looks())
            for (const Cue &h : l->cues)
                if (h.collection == fid)
                    hitId = h.id;
    if (hitId == invalidId() || hitStopsAtRelease(hitId))
        return false;
    if (!m_hitLives.contains(hitId))
        m_hitLives.insert(hitId, 0);
    if (m_lifeTimer == nullptr)
    {
        m_lifeTimer = new QTimer(this);
        m_lifeTimer->setInterval(20);
        connect(m_lifeTimer, &QTimer::timeout, this, &ShowTreeController::lifeStep);
    }
    m_lifeTimer->start();
    return true;
}

void ShowTreeController::hitStopped(quint32 fid)
{
    const QList<quint32> hits = m_hitLives.keys();
    for (quint32 hitId : hits)
        if (lookFunction(hitId) == fid)
        {
            // Fired again since: on from here.
            const Function *f = m_doc->function(fid);
            if (f != nullptr && f->isRunning())
                m_hitLives.insert(hitId, 0);
            else
                m_hitLives.remove(hitId);
        }
}

void ShowTreeController::hitAgain(quint32 hitId)
{
    const Function *f = m_doc->function(lookFunction(hitId));
    if (f != nullptr && f->isRunning() && m_hitLives.contains(hitId))
        m_hitLives.insert(hitId, f->elapsed());
}

void ShowTreeController::holdHit(quint32 hitId, const QString &who)
{
    if (cue(hitId) == nullptr)
        return;
    m_hitHolds[hitId].insert(who);
    hitAgain(hitId);
}

void ShowTreeController::letHit(quint32 hitId, const QString &who)
{
    const auto it = m_hitHolds.find(hitId);
    if (it == m_hitHolds.end())
        return;
    it->remove(who);
    if (it->isEmpty())
        m_hitHolds.erase(it);
}

void ShowTreeController::letHits(const QString &who)
{
    const QList<quint32> held = m_hitHolds.keys();
    for (quint32 hitId : held)
        letHit(hitId, who);
}

void ShowTreeController::lifeStep()
{
    const QList<quint32> hits = m_hitLives.keys();
    for (quint32 hitId : hits)
    {
        Function *f = m_doc->function(lookFunction(hitId));
        if (f == nullptr || !f->isRunning())
        {
            m_hitLives.remove(hitId);
            continue;
        }
        // Held: by a key or a button here, or a Flash button on a VC page.
        // A chaser or a timeline playing it, or an editor's preview, ends it.
        if (m_hitHolds.contains(hitId) || m_pressedHits.contains(hitId) || f->flashing() || f->startedAsChild()
            || (f->startedOnlyByPreview() && !m_firedHits.contains(hitId)) || isHitLiving(hitId))
            continue;
        f->stop(FunctionParent::master());      // over its fade out
        m_hitLives.remove(hitId);
    }
    if (m_hitLives.isEmpty())
        m_lifeTimer->stop();
}

bool ShowTreeController::replayHit(quint32 hitId)
{
    Function *f = m_doc->function(lookFunction(hitId));
    if (f == nullptr || m_doc->masterTimer() == nullptr)
        return false;
    endReplay();
    if (m_previewCue != hitId)
        previewCue(hitId);
    m_previewHeld = false;          // the latest action wins, as Play
    releaseStopHold();
    syncPreview();
    if (!isPreviewOnStage())
        return false;
    if (f->isRunning())
    {
        // From its start: out first, then in again (refireStep()).
        m_pressedHits.remove(hitId);
        m_releasedHits.remove(hitId);
        f->stop(FunctionParent::master());
        m_firedOver = m_previewCue;
        startRefire(hitId);
        return true;
    }
    return fireHitOverPreview(hitId);
}
