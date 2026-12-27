/*
  Q Light Controller Plus
  showtreecommandcopy.cpp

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

/* `copy … to …`: one thing onto another. ShowTreeCommand::runParsed() reads
   the line into an Onto; here is what it would replace (the question the
   line, and the tree's Copy Colour to Cues…, ask), and the copy itself. */

#include <QCoreApplication>

#include "showtreecommand.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "function.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

/** "1 layer", "4 layers" */
static QString counted(int n, const QString &one, const QString &many)
{
    return n == 1 ? one : many.arg(n);
}

/** "a", "a and b", "a, b and c" */
static QString andList(const QStringList &parts)
{
    if (parts.count() < 2)
        return parts.join(QString());
    return tr("%1 and %2").arg(parts.mid(0, parts.count() - 1).join(QStringLiteral(", ")), parts.last());
}

/** A few names, then how many more. */
static QString fewOf(const QStringList &names, int most = 6)
{
    if (names.count() <= most)
        return names.join(QStringLiteral(", "));
    return tr("%1 and %2 more").arg(names.mid(0, most - 1).join(QStringLiteral(", "))).arg(names.count() - most + 1);
}

QString ShowTreeCommand::attributeWord(const QString &key)
{
    for (const QString &w : attributeWords())
    {
        const QString k = attributeKey(w);
        if (k == key || (k == KeyEffectPrefix && isEffectKey(key)))
            return w;
    }
    return QString();
}

QString ShowTreeCommand::layerWords(quint32 cueId, quint32 layerId) const
{
    const Cue *c = m_st->cue(cueId);
    const Layer *l = c == nullptr ? nullptr : c->layer(layerId);
    if (l == nullptr)
        return QString();
    if (l->target.isOpaque())
    {
        const Function *f = m_doc->function(l->target.function);
        return f == nullptr ? QString() : typed(f->name(), false);
    }
    QStringList names;
    for (quint32 id : l->target.sets)
        for (const GroupSet &gs : m_st->groupSets())
            if (gs.id == id)
                names << gs.name;
    for (quint32 id : l->target.groups)
        if (const FixtureGroup *g = m_doc->fixtureGroup(id))
            names << g->name();
    for (quint32 id : l->target.fixtures)
        if (const Fixture *f = m_doc->fixture(id))
            names << f->name();
    if (names.isEmpty() || names.contains(QString()))
        return QString();
    // A layer on a row of single lights by its own name, when it has one.
    if (names.count() > 4)
        return l->name.isEmpty() ? QString() : typed(l->name, false);
    QStringList words;
    for (const QString &n : std::as_const(names))
        words << typed(n, false);
    return words.join(QLatin1Char(' '));
}

QString ShowTreeCommand::cueWords(quint32 cueId) const
{
    const CueList *l = m_st->listOfCue(cueId);
    if (l == nullptr)
        return QString();
    if (l->looks)
        return QStringLiteral("%1 %2").arg(m_st->hitCode(cueId), l->cue(cueId)->name).trimmed();
    return m_st->cueLabel(*l, l->indexOf(cueId));
}

QString ShowTreeCommand::cuesWords(const QList<quint32> &cues) const
{
    if (cues.count() == 1)
        return cueWords(cues.first());
    QStringList numbers;
    for (quint32 id : cues)
        if (const CueList *l = m_st->listOfCue(id))
            numbers << (l->looks ? cueWords(id) : m_st->cueNumber(*l, l->indexOf(id)));
    return tr("%1 cues (%2)").arg(cues.count()).arg(fewOf(numbers));
}

QString ShowTreeCommand::layersWords(quint32 cueId, const QList<quint32> &layers) const
{
    QStringList names;
    if (const Cue *c = m_st->cue(cueId))
        for (quint32 id : layers)
            if (const Layer *l = c->layer(id))
                names << (l->name.isEmpty() ? m_st->targetLabel(l->target) : l->name);
    return andList(names);
}

QString ShowTreeCommand::looksWords(const QList<Look> &looks, const QStringList &keys)
{
    QStringList kinds;
    for (const Look &l : looks)
        if (ShowTreeController::isLookOf(l, keys) && !kinds.contains(keyLabel(l.key)))
            kinds << keyLabel(l.key);
    return andList(kinds);
}

/** "Amber", "None", "+5": what @a look sets. */
static QString valueWords(const Doc *doc, const Look &look)
{
    if (look.none)
        return tr("None");
    QStringList names;
    for (quint32 id : look.palettes)
        if (const QLCPalette *p = doc->palette(id))
            names << p->name();
    return names.isEmpty() ? look.value : names.join(QStringLiteral(" + "));
}

/** The looks of @a keys in @a looks. */
static QList<Look> looksOf(const QList<Look> &looks, const QStringList &keys)
{
    QList<Look> out;
    for (const Look &l : looks)
        if (ShowTreeController::isLookOf(l, keys))
            out << l;
    return out;
}

/****************************************************************************
 * What would be replaced
 ****************************************************************************/

QString ShowTreeCommand::ontoQuestion(const Onto &o) const
{
    auto running = [this](const QList<quint32> &cues) {
        QList<quint32> on;
        for (quint32 id : cues)
            if (const CueList *l = m_st->listOfCue(id))
                if (!l->looks && m_st->runningCue(l->id) == id)
                    on << id;
        return on.isEmpty() ? QString()
               : cues.count() == 1 ? QLatin1Char(' ') + tr("It is on stage now.")
                                   : QLatin1Char(' ') + tr("%1 is on stage now.").arg(cueWords(on.first()));
    };

    if (o.kind == Onto::Cues)
    {
        const Cue *src = m_st->cue(o.cue);
        QList<quint32> full;
        int layers = 0, looks = 0, includes = 0;
        for (quint32 id : o.cues)
        {
            const Cue *c = m_st->cue(id);
            if (c == nullptr || (c->layers.isEmpty() && c->looks.isEmpty() && c->includes.isEmpty()))
                continue;
            full << id;
            layers += int(c->layers.count());
            looks += int(c->looks.count());
            includes += int(c->includes.count());
        }
        if (full.isEmpty() || src == nullptr)
            return QString();
        QStringList has;
        if (layers > 0)
            has << counted(layers, tr("1 layer"), tr("%1 layers"));
        if (looks > 0)
            has << counted(looks, tr("1 cue look"), tr("%1 cue looks"));
        if (includes > 0)
            has << counted(includes, tr("1 included cue"), tr("%1 included cues"));
        const bool one = full.count() == 1;
        const ReusableCue *use = nullptr;
        for (const ReusableCue &r : m_st->reusableCues())
            if (r.id == src->reusable)
                use = &r;
        QString keeps = one ? tr("It keeps its number and name.") : tr("They keep their numbers and names.");
        if (use != nullptr)
            keeps = (one ? tr("It keeps its number and becomes a use of “%1”.")
                         : tr("They keep their numbers and become uses of “%1”.")).arg(use->name);
        return (one ? tr("Replace %1? It has %2. %3") : tr("Replace %1? They have %2. %3"))
                   .arg(cuesWords(full), andList(has), keeps) + running(full);
    }

    const Cue *src = m_st->cue(o.cue);
    const Layer *layer = src == nullptr || o.layers.count() != 1 ? nullptr : src->layer(o.layers.first());
    if (o.kind == Onto::Layers)
    {
        // The cues that have one of the layers, and what is in it there.
        QList<quint32> in, gone;
        QString there;
        for (quint32 id : o.cues)
        {
            const Cue *c = m_st->cue(id);
            for (quint32 lid : o.layers)
            {
                const quint32 same = m_st->layerInPlaceOf(o.cue, lid, id);
                const Layer *l = c == nullptr ? nullptr : c->layer(same);
                if (l == nullptr)
                    continue;
                int under = 0;
                for (const Layer &child : c->layers)
                    under += child.parent == same ? 1 : 0;
                if (under == 0 && (l->looks.isEmpty() || l->looks == src->layer(lid)->looks) && !l->target.isOpaque())
                    continue;
                if (l->target.isOpaque())
                    continue;           // the same function, played as it is
                if (!in.contains(id))
                    in << id;
                if (!gone.contains(lid))
                    gone << lid;
                there = looksWords(l->looks);
                if (under > 0)
                {
                    const QString below = counted(under, tr("1 layer under it"), tr("%1 layers under it"));
                    there = there.isEmpty() ? below : tr("%1 and %2").arg(there, below);
                }
            }
        }
        if (in.isEmpty())
            return QString();
        QString q = tr("Replace %1 in %2?").arg(layersWords(o.cue, gone), cuesWords(in));
        if (in.count() == 1 && gone.count() == 1)
            q += QLatin1Char(' ') + tr("It has %1 there.").arg(there);
        return q + running(in);
    }

    if (o.kind == Onto::Looks)
    {
        QList<quint32> in;
        QStringList kinds;
        QString there;
        for (quint32 id : o.cues)
        {
            const Cue *c = m_st->cue(id);
            if (c == nullptr || src == nullptr)
                continue;
            for (int k = 0; k < qMax(1, int(o.layers.count())); ++k)
            {
                const Layer *from = o.layers.isEmpty() ? nullptr : src->layer(o.layers.at(k));
                const Layer *to = from == nullptr ? nullptr : c->layer(m_st->layerInPlaceOf(o.cue, from->id, id));
                if (from != nullptr && to == nullptr)
                    continue;
                const QList<Look> now = looksOf(to != nullptr ? to->looks : c->looks, o.keys);
                if (now.isEmpty() || now == looksOf(from != nullptr ? from->looks : src->looks, o.keys))
                    continue;
                if (!in.contains(id))
                    in << id;
                for (const Look &l : now)
                    if (!kinds.contains(keyLabel(l.key)))
                        kinds << keyLabel(l.key);
                there = now.count() == 1 ? tr("It is %1 there.").arg(valueWords(m_doc, now.first())) : QString();
            }
        }
        if (in.isEmpty())
            return QString();
        QString q = o.layers.isEmpty()
                        ? tr("Replace the cue look %1 in %2?").arg(andList(kinds), cuesWords(in))
                        : tr("Replace %1 on %2 in %3?").arg(andList(kinds), layersWords(o.cue, o.layers), cuesWords(in));
        if (in.count() == 1 && o.layers.count() < 2 && !there.isEmpty())
            q += QLatin1Char(' ') + there;
        return q + running(in);
    }

    if (o.kind == Onto::Groups)
    {
        const Cue *c = m_st->cue(o.cues.value(0, invalidId()));
        if (layer == nullptr || c == nullptr)
            return QString();
        QStringList names;
        QList<Look> gone;
        for (const Target &t : o.targets)
            for (const Layer &l : c->layers)
            {
                const QList<Look> now = looksOf(l.looks, o.keys);
                if (!(l.target == t) || now.isEmpty() || now == looksOf(layer->looks, o.keys))
                    continue;
                names << (l.name.isEmpty() ? m_st->targetLabel(l.target) : l.name);
                gone << now;
            }
        if (names.isEmpty())
            return QString();
        return tr("Replace %1 on %2 in %3?").arg(looksWords(gone), andList(names), cueWords(c->id))
               + running({ c->id });
    }

    if (o.kind == Onto::List)
    {
        quint32 production = invalidId(), from = invalidId();
        const CueList *to = m_st->cueList(o.onto, &production);
        m_st->cueList(o.list, &from);
        if (to == nullptr || to->cues.isEmpty())
            return QString();
        int subs = 0;
        for (const Cue &c : to->cues)
            if (const CueList *sl = m_st->cueList(m_st->subCueList(c.id)))
                subs += int(sl->cues.count());
        QStringList has { counted(int(to->cues.count()), tr("1 cue"), tr("%1 cues")) };
        if (subs > 0)
            has << counted(subs, tr("1 sub-cue"), tr("%1 sub-cues"));
        const QString name = production == from ? to->name
                                                : tr("%1 of %2").arg(to->name, m_st->production(production)->name);
        QString q = tr("Replace the cue list %1? It has %2. It keeps its name.").arg(name, andList(has));
        if (production == m_st->currentProduction() && m_st->mainList(production) == to->id)
            q += QLatin1Char(' ') + tr("It is the list GO plays.");
        return q;
    }

    const Production *to = m_st->production(o.onto);
    if (to == nullptr)
        return QString();
    int lists = 0, cues = 0, hits = 0;
    for (const CueList &l : to->lists)
    {
        if (l.looks)
            hits += int(l.cues.count());
        else if (!l.isSubCues())
        {
            ++lists;
            cues += int(l.cues.count());
        }
    }
    if (lists == 0 && hits == 0)
        return QString();
    QStringList has;
    if (lists > 0)
        has << counted(lists, tr("1 cue list"), tr("%1 cue lists"))
            << counted(cues, tr("1 cue"), tr("%1 cues"));
    if (hits > 0)
        has << counted(hits, tr("1 hit"), tr("%1 hits"));
    QString q = tr("Replace the production %1? It has %2. It keeps its name.").arg(to->name, andList(has));
    if (to->id == m_st->currentProduction())
        q += QLatin1Char(' ') + tr("It is the current production, the one GO plays.");
    return q;
}

/****************************************************************************
 * The copy
 ****************************************************************************/

QString ShowTreeCommand::ontoLeft(quint32 from, quint32 to) const
{
    const CueList *in = m_st->listOfCue(from), *there = m_st->listOfCue(to);
    if (in == nullptr || there == nullptr)
        return QString();
    QStringList left;
    if (const CueList *subs = m_st->cueList(m_st->subCueList(from)))
        if (!subs->cues.isEmpty())
            left << counted(int(subs->cues.count()), tr("its sub-cue"), tr("its %1 sub-cues"));
    const int hits = int(m_st->hitsAt(HitScope::Cue, from).count());
    if (hits > 0)
        left << counted(hits, tr("its hit"), tr("its %1 hits"));
    QStringList out;
    if (!left.isEmpty())
        out << tr("not %1").arg(andList(left));
    // What only tracks into it isn't the cue's own to copy.
    const QList<ResolvedCue> a = m_st->resolved(*in);
    const QList<ResolvedCue> b = there == in ? a : m_st->resolved(*there);
    QStringList tracked;
    for (const ResolvedLayer &l : a.at(in->indexOf(from)).layers)
        if (l.origin == Origin::Tracked && !l.own && b.at(there->indexOf(to)).layer(l.target) == nullptr)
            tracked << (l.name.isEmpty() ? m_st->targetLabel(l.target) : l.name);
    if (!tracked.isEmpty())
        out << (tracked.count() == 1 ? tr("%1 only tracks into %2, so it isn't in the copy")
                                     : tr("%1 only track into %2, so they aren't in the copy"))
                   .arg(fewOf(tracked), m_st->cueNumber(*in, in->indexOf(from)));
    return out.join(QStringLiteral("; "));
}

QString ShowTreeCommand::ontoDo(const Onto &o, Result *res, Context *ctx)
{
    switch (o.kind)
    {
    case Onto::Cues:
    {
        const QString from = cueWords(o.cue);
        if (!o.cues.isEmpty() && !m_st->copyCueOnto(o.cue, o.cues))
            return tr("Couldn't copy %1.").arg(from);
        QList<quint32> made;
        for (const QString &number : o.numbers)
        {
            const quint32 id = m_st->copyCueToNumber(o.cue, o.numbersIn, number);
            if (id == invalidId())
                return tr("Couldn't make cue %1.").arg(number);
            made << id;
        }
        const QList<quint32> all = o.cues + made;
        if (o.cues.isEmpty())
            res->message = made.count() == 1 ? tr("copied %1 as new cue %2").arg(from, o.numbers.first())
                                             : tr("copied %1 as new cues %2").arg(from, fewOf(o.numbers));
        else
            res->message = tr("copied %1 onto %2").arg(from, cuesWords(all));
        if (all.count() == 1)
        {
            const QString left = ontoLeft(o.cue, all.first());
            if (!left.isEmpty())
                res->message += QStringLiteral(" — ") + left;
        }
        // The copy is where the work goes on; several: stay.
        if (all.count() == 1)
        {
            ctx->cue = all.first();
            ctx->layer = invalidId();
            if (const CueList *l = m_st->listOfCue(ctx->cue))
                ctx->list = l->id;
        }
        else
            res->keepSelection = true;
        return QString();
    }
    case Onto::Layers:
    {
        const QString what = layersWords(o.cue, o.layers);
        if (m_st->copyLayersOnto(o.cue, o.layers, o.cues).isEmpty())
            return tr("Couldn't copy %1.").arg(what);
        res->message = tr("copied %1 to %2").arg(what, cuesWords(o.cues));
        res->keepSelection = true;
        return QString();
    }
    case Onto::Looks:
    {
        const Cue *src = m_st->cue(o.cue);
        QList<Look> looks;
        for (quint32 lid : o.layers)
            if (const Layer *l = src->layer(lid))
                looks << l->looks;
        if (o.layers.isEmpty())
            looks = src->looks;
        const QString kinds = looksWords(looks, o.keys);
        const QString what = o.layers.isEmpty() ? tr("the cue look %1").arg(kinds)
                                                : tr("%1 on %2").arg(kinds, layersWords(o.cue, o.layers));
        bool any = false;
        if (o.layers.isEmpty())
            any = m_st->copyLooksOnto(o.cue, invalidId(), o.keys, o.cues);
        for (quint32 lid : o.layers)
            any |= m_st->copyLooksOnto(o.cue, lid, o.keys, o.cues);
        res->message = any ? tr("copied %1 to %2").arg(what, cuesWords(o.cues))
                           : tr("%1 is the same in %2 already").arg(what, cuesWords(o.cues));
        res->keepSelection = true;
        return QString();
    }
    case Onto::Groups:
    {
        const quint32 to = o.cues.value(0, invalidId());
        const QString what = layersWords(o.cue, o.layers);
        const bool any = m_st->copyLooksOnto(o.cue, o.layers.value(0, invalidId()), o.keys, { to }, o.targets);
        QStringList names;
        for (const Target &t : o.targets)
            names << m_st->targetLabel(t);
        const Cue *src = m_st->cue(o.cue);
        const Layer *l = src == nullptr ? nullptr : src->layer(o.layers.value(0, invalidId()));
        const QString kinds = l == nullptr ? QString() : looksWords(l->looks, o.keys);
        res->message = any ? tr("%1 in %2: %3 as %4").arg(andList(names), cueWords(to), kinds, what)
                           : tr("%1 is as %2 already").arg(andList(names), what);
        if (const Cue *c = m_st->cue(to))
            for (const Layer &have : c->layers)
                if (have.target == o.targets.last())
                    res->layer = have.id;
        return QString();
    }
    case Onto::List:
    {
        const QString from = m_st->cueList(o.list)->name;
        quint32 id = o.onto;
        QString why;
        if (id == invalidId())
        {
            id = m_st->pasteCueList(o.list, o.production, false, o.name);
            if (id == invalidId())
                return tr("Couldn't copy the cue list %1.").arg(from);
            quint32 was = invalidId();
            m_st->cueList(o.list, &was);
            res->message = was == o.production
                               ? tr("copied the cue list %1 as new list %2").arg(from, o.name)
                               : tr("copied the cue list %1 into %2 as %3")
                                     .arg(from, m_st->production(o.production)->name, o.name);
        }
        else if (!m_st->copyCueListOnto(o.list, id, &why))
            return why.isEmpty() ? tr("Couldn't copy the cue list %1.").arg(from) : why;
        else
            res->message = tr("copied the cue list %1 onto %2").arg(from, m_st->cueList(id)->name);
        m_st->cueList(id, &ctx->production);
        ctx->list = id;
        ctx->cue = invalidId();
        ctx->layer = invalidId();
        return QString();
    }
    case Onto::Productions:
    {
        const QString from = m_st->production(o.production)->name;
        quint32 id = o.onto;
        QString why;
        if (id == invalidId())
        {
            id = m_st->pasteProduction(o.production, nullptr, o.name);
            if (id == invalidId())
                return tr("Couldn't copy the production %1.").arg(from);
            res->message = tr("copied the production %1 as new production %2").arg(from, o.name);
        }
        else if (!m_st->copyProductionOnto(o.production, id, &why))
            return why.isEmpty() ? tr("Couldn't copy the production %1.").arg(from) : why;
        else
            res->message = tr("copied the production %1 onto %2").arg(from, m_st->production(id)->name);
        ctx->production = id;
        ctx->list = invalidId();
        ctx->cue = invalidId();
        ctx->layer = invalidId();
        return QString();
    }
    }
    return QString();
}
