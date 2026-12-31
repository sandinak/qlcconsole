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

/** "3 s", "0.5 s" */
static QString secondsWords(uint ms)
{
    return tr("%1 s").arg(ms / 1000.0);
}

/** "fades in 3 s, out 2 s, then waits 4 s" */
static QString timesWords(const Cue &c)
{
    QStringList parts { tr("fades in %1").arg(secondsWords(c.fadeIn)), tr("out %1").arg(secondsWords(c.fadeOut)) };
    if (c.hold < Function::infiniteSpeed())
        parts << tr("holds %1").arg(secondsWords(c.hold));
    if (c.follow)
        parts << tr("follows after %1").arg(secondsWords(c.wait));
    return parts.join(QStringLiteral(", "));
}

static bool sameTimes(const Cue &a, const Cue &b)
{
    return a.fadeIn == b.fadeIn && a.fadeOut == b.fadeOut && a.fadeShape == b.fadeShape && a.hold == b.hold
           && a.follow == b.follow && a.wait == b.wait;
}

QList<Section> ShowTreeCommand::songsCalled(quint32 listId, const QString &name, const Context &context) const
{
    quint32 cue = context.cue;
    if (const CueList *l = m_st->listOfCue(cue); l != nullptr && l->isSubCues())
        cue = l->subOf;
    Section selected;
    const bool inOne = cue != invalidId() && m_st->sectionOfCue(cue, &selected);
    QList<Section> out;
    for (const Section &sec : m_st->sections(listId))
    {
        const bool here = context.section.isEmpty() ? inOne && sectionId(sec) == sectionId(selected)
                                                    : sectionId(sec) == context.section;
        const bool called = name.isNull() ? here
                                          : sec.name.compare(name, Qt::CaseInsensitive) == 0
                                                || (!sec.key.isEmpty() && sec.key == name)
                                                || sectionTitle(sec).compare(name, Qt::CaseInsensitive) == 0;
        if (called && here)
            return { sec };
        if (called)
            out << sec;
    }
    return out;
}

QString ShowTreeCommand::placeCalled(const QString &typed, const Context &context, Dir *to, bool *nothing) const
{
    *nothing = false;
    auto bare = [](const QString &text) {
        const QString t = text.trimmed();
        const bool quoted = t.length() > 1 && t.startsWith(QLatin1Char('"'))
                            && t.indexOf(QLatin1Char('"'), 1) == t.length() - 1;
        return quoted ? t.mid(1, t.length() - 2).trimmed() : t;
    };
    const Dir here = dirOf(context);
    const CueList *list = m_st->cueList(listOfNumbers(context));
    if (list != nullptr && list->isSubCues())
        list = m_st->listOfCue(list->subOf);
    // The cues of that name: this song's, else this list's.
    auto cuesCalled = [&](const QString &name) {
        QList<Dir> all, ours;
        for (const Numbered &n : name.isEmpty() ? QList<Numbered>() : numberedCues(context))
        {
            const Cue &c = n.list->cues.at(n.index);
            if (c.name.compare(name, Qt::CaseInsensitive) != 0)
                continue;
            all << dirOfCue(c.id);
            if (!here.song.isEmpty() && all.last().place() == here.place())
                ours << all.last();
        }
        return ours.isEmpty() ? all : ours;
    };
    // One: that. Several: how to type each.
    auto oneOf = [&](const QList<Dir> &found, const QString &name) -> QString {
        *to = found.first();
        if (found.count() == 1)
            return QString();
        QStringList ways;
        for (const Dir &d : found)
        {
            const CueList *in = d.cues.isEmpty() ? nullptr : m_st->listOfCue(d.cues.first());
            const QString way = in == nullptr || in->looks ? path(d) : numbersOf(*in, d.cues);
            if (!ways.contains(way))
                ways << way;
        }
        const int most = 4;
        const bool more = ways.count() > most;
        return (more ? tr("There are %1 called “%2”: type %3…") : tr("There are %1 called “%2”: type %3."))
                   .arg(ways.count()).arg(name, ways.mid(0, most).join(tr(" or ")));
    };

    // song Finale, list "Act 2", cue Chorus: which kind is said.
    const QString kind = typed.section(QLatin1Char(' '), 0, 0).toLower();
    const QString rest = bare(typed.mid(kind.length()));
    QString none;
    QList<Dir> found;
    if (rest.isEmpty() && QStringList({ "song", "section", "list", "production", "cue" }).contains(kind))
        return tr("copy … to %1 \"name\"").arg(kind);
    if (kind == QLatin1String("song") || kind == QLatin1String("section"))
    {
        none = list == nullptr ? tr("No song “%1”.").arg(rest) : tr("No song “%1” in %2.").arg(rest, list->name);
        quint32 production = invalidId();
        if (list != nullptr && !rest.isEmpty() && m_st->cueList(list->id, &production) != nullptr)
            for (const Section &s : songsCalled(list->id, rest, context))
                found << Dir { production, list->id, sectionId(s) };
    }
    else if (kind == QLatin1String("list"))
    {
        none = tr("No cue list “%1”.").arg(rest);
        QList<Dir> ours;
        for (const Production &p : m_st->productions())
            for (const CueList &l : p.lists)
                if (!l.looks && !l.isSubCues() && l.name.compare(rest, Qt::CaseInsensitive) == 0)
                    (p.id == here.production ? ours : found) << Dir { p.id, l.id };
        if (!ours.isEmpty())
            found = ours;
    }
    else if (kind == QLatin1String("production"))
    {
        none = tr("No production “%1”.").arg(rest);
        for (const Production &p : m_st->productions())
            if (p.name.compare(rest, Qt::CaseInsensitive) == 0)
                found << Dir { p.id };
    }
    else if (kind == QLatin1String("cue"))
    {
        none = tr("No cue “%1”.").arg(rest);
        found = cuesCalled(rest);
    }
    if (!found.isEmpty())
        return oneOf(found, rest);

    // Any of them, as cd reads it; `..` is up from where the prompt is.
    const QString name = bare(typed);
    Dir dir;
    QString why, fix;
    bool gone = false;
    const bool there = findDir(name, name.startsWith(QLatin1String("..")) ? here : here.place(), &dir, &why, &fix, &gone);
    if (!there && !gone)
        return why;                         // more than one: which
    if (there)
        found << dir;
    for (const Dir &d : cuesCalled(name))
        if (!found.contains(d))
            found << d;
    if (!found.isEmpty())
        return oneOf(found, name);
    if (!none.isEmpty())
        return none;
    if (!fix.isEmpty())
        return tr("Nothing is called “%1”. Did you mean %2?").arg(name, fix);
    *nothing = !name.contains(QLatin1Char('/'));
    return *nothing ? tr("Nothing is called “%1”.").arg(name) : why;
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

    // The hits that a copied one of the same name takes the place of.
    auto theHits = [this](const QList<quint32> &hits) {
        QStringList names;
        for (quint32 h : hits)
            names << m_st->hitName(h);
        return (hits.count() == 1 ? tr("the hit %1") : tr("the hits %1")).arg(fewOf(names));
    };

    if (o.kind == Onto::Hits || o.kind == Onto::Into)
        return QString();                   // one more: nothing goes

    // Nothing goes, but a slip of a name would leave a cue nobody wanted.
    if (o.kind == Onto::Named)
        return tr("No cue, song or cue list is called “%1”. Make it a new cue, a copy of %2 right after it?")
            .arg(o.name, cueWords(o.cue));

    if (o.kind == Onto::Times)
    {
        const Cue *src = m_st->cue(o.cue);
        const Cue plain;
        QList<quint32> set;
        for (quint32 id : o.cues)
            if (const Cue *c = m_st->cue(id))
                if (!sameTimes(*c, plain) && src != nullptr && !sameTimes(*c, *src))
                    set << id;
        if (set.isEmpty())
            return QString();
        QString q = tr("Replace the times of %1?").arg(cuesWords(set));
        if (set.count() == 1)
            q += QLatin1Char(' ') + tr("It %1.").arg(timesWords(*m_st->cue(set.first())));
        return q;
    }

    if (o.kind == Onto::Songs)
    {
        const CueList *to = m_st->cueList(o.onto);
        if (to == nullptr || o.over.first < 0)
            return QString();
        int cues = 0, subs = 0;
        bool empty = true;
        for (int i = o.over.first; i <= o.over.last && i < to->cues.count(); ++i)
        {
            const Cue &c = to->cues.at(i);
            if (m_st->runningCue(to->id) == c.id)
                return QString();           // it won't: copySong() says why
            ++cues;
            if (const CueList *sl = m_st->cueList(m_st->subCueList(c.id)))
                subs += int(sl->cues.count());
            empty = empty && c.layers.isEmpty() && c.looks.isEmpty() && c.includes.isEmpty();
        }
        // + Section made it, and nothing is in it yet.
        if (empty && cues < 2 && subs == 0)
            return QString();
        QStringList has { counted(cues, tr("1 cue"), tr("%1 cues")) };
        if (subs > 0)
            has << counted(subs, tr("1 sub-cue"), tr("%1 sub-cues"));
        if (const QList<quint32> hits = m_st->hitsTaken(o.list, o.song, o.onto, o.over); !hits.isEmpty())
            has << theHits(hits);
        return tr("Replace the song %1? It has %2. It keeps its number and name.").arg(sectionTitle(o.over), andList(has));
    }

    if (o.kind == Onto::Cues)
    {
        const Cue *src = m_st->cue(o.cue);
        QList<quint32> full, hits;
        int layers = 0, looks = 0, includes = 0, subs = 0, subsStay = 0, hitsStay = 0;
        const bool brings = m_st->cueList(m_st->subCueList(o.cue)) != nullptr;
        for (quint32 id : o.cues)
        {
            const Cue *c = m_st->cue(id);
            if (c == nullptr || id == o.cue)
                continue;
            const CueList *sl = m_st->cueList(m_st->subCueList(id));
            const int under = sl == nullptr ? 0 : int(sl->cues.count());
            const QList<quint32> taken = m_st->hitsTaken(o.cue, id);
            if (c->layers.isEmpty() && c->looks.isEmpty() && c->includes.isEmpty() && taken.isEmpty()
                && !(brings && under > 0))
                continue;
            full << id;
            (brings ? subs : subsStay) += under;
            hits << taken;
            for (quint32 h : m_st->hitsAt(HitScope::Cue, id))
                hitsStay += taken.contains(h) ? 0 : 1;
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
        if (subs > 0)
            has << counted(subs, tr("1 sub-cue"), tr("%1 sub-cues"));
        if (!hits.isEmpty())
            has << theHits(hits);
        const bool one = full.count() == 1;
        const ReusableCue *use = nullptr;
        for (const ReusableCue &r : m_st->reusableCues())
            if (r.id == src->reusable)
                use = &r;
        QStringList stays { one ? tr("number") : tr("numbers") };
        if (use == nullptr)
            stays << (one ? tr("name") : tr("names"));
        if (subsStay > 0)
            stays << counted(subsStay, tr("sub-cue"), tr("%1 sub-cues"));
        if (hitsStay > 0)
            stays << (hits.isEmpty() ? counted(hitsStay, tr("hit"), tr("%1 hits"))
                                     : counted(hitsStay, tr("other hit"), tr("%1 other hits")));
        QString keeps = (one ? tr("It keeps its %1.") : tr("They keep their %1.")).arg(andList(stays));
        if (use != nullptr)
            keeps = (one ? tr("It keeps its %1 and becomes a use of “%2”.")
                         : tr("They keep their %1 and become uses of “%2”.")).arg(andList(stays), use->name);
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
        if (const QList<quint32> hits = m_st->hitsTaken(o.list, Section(), o.onto, Section()); !hits.isEmpty())
            has << theHits(hits);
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

QString ShowTreeCommand::leftBehind(const QList<quint32> &cues, quint32 to, bool onto) const
{
    const CueList *in = m_st->listOfCue(to);
    const bool hit = in != nullptr && in->looks, sub = in != nullptr && in->isSubCues();
    int subs = 0, hits = 0, links = 0, loops = 0, times = 0, timelines = 0;
    for (quint32 id : cues)
    {
        const Cue *c = m_st->cue(id);
        if (c == nullptr)
            continue;
        if (const CueList *l = hit || sub ? m_st->cueList(m_st->subCueList(id)) : nullptr)
            subs += int(l->cues.count());
        if (hit)
            hits += int(m_st->hitsAt(HitScope::Cue, id).count());
        if (!onto && c->link != invalidId() && !cues.contains(c->link))
            ++(c->isLoop() ? loops : links);
        times += !onto && c->timecode >= 0 ? 1 : 0;
        timelines += !onto && c->timelineAction != TimelineAction::None ? 1 : 0;
    }
    const bool one = cues.count() == 1;
    QStringList left;
    if (subs > 0)
        left << (one ? counted(subs, tr("its sub-cue"), tr("its %1 sub-cues"))
                     : counted(subs, tr("their sub-cue"), tr("their %1 sub-cues")));
    if (hits > 0)
        left << (one ? counted(hits, tr("its hit"), tr("its %1 hits"))
                     : counted(hits, tr("their hit"), tr("their %1 hits")));
    if (links > 0)
        left << (one ? tr("its link") : tr("their links"));
    if (loops > 0)
        left << (one ? tr("its loop") : tr("their loop"));
    if (times > 0)
        left << (one ? tr("its timecode") : tr("their timecode"));
    if (timelines > 0)
        left << (one ? tr("what it does to the Timeline") : tr("what they do to the Timeline"));
    return left.isEmpty() ? QString() : tr("not %1").arg(andList(left));
}

QString ShowTreeCommand::leftOfList(quint32 listId, quint32 madeId) const
{
    // Its cues' hits come: say whose stay, or "its hit" reads as one of those.
    QStringList left, own;
    const int hits = int(m_st->hitsAt(HitScope::List, listId).count());
    int songHits = 0;
    for (const Section &s : m_st->sections(listId))
        songHits += int(m_st->hitsAt(HitScope::Section, listId, sectionId(s)).count());
    if (hits > 0)
        own << counted(hits, tr("the list's own hit"), tr("the list's own %1 hits"));
    if (songHits > 0)
        own << counted(songHits, tr("its songs' own hit"), tr("its songs' own %1 hits"));
    if (!own.isEmpty())
        left << tr("not %1").arg(andList(own));
    if (m_st->leftTimecode(listId, madeId))
        left << tr("it doesn't follow timecode, %1 does").arg(m_st->cueList(listId)->name);
    return left.join(QStringLiteral("; "));
}

QString ShowTreeCommand::leftOfSong(quint32 listId, const Section &song, const Section &over) const
{
    const CueList *src = m_st->cueList(listId);
    QStringList left;
    const int hits = int(m_st->hitsAt(HitScope::Section, listId, sectionId(song)).count());
    if (hits > 0)
        left << counted(hits, tr("the song's own hit"), tr("the song's own %1 hits"));
    bool link = false, loop = false, time = false, timeline = false;
    for (int i = qMax(0, song.first); src != nullptr && i <= song.last && i < src->cues.count(); ++i)
    {
        const Cue &c = src->cues.at(i);
        const int to = c.link == invalidId() ? -1 : src->indexOf(c.link);
        if (to >= 0 && (to < song.first || to > song.last))
            (c.isLoop() ? loop : link) = true;
        time = time || (c.timecode >= 0 && !ShowTreeController::keepsItsTime(c, song, over));
        timeline = timeline || c.timelineAction != TimelineAction::None;
    }
    if (link)
        left << tr("the link out of it");
    if (loop)
        left << tr("the loop that starts before it");
    if (time)
        left << tr("its timecode");
    if (timeline)
        left << tr("what it does to the Timeline");
    return left.isEmpty() ? QString() : tr("not %1").arg(andList(left));
}

QString ShowTreeCommand::ontoLeft(quint32 from, quint32 to, bool onto) const
{
    const CueList *in = m_st->listOfCue(from), *there = m_st->listOfCue(to);
    if (in == nullptr || there == nullptr)
        return QString();
    QStringList out;
    const QString left = leftBehind({ from }, to, onto);
    if (!left.isEmpty())
        out << left;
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
        const QString left = all.count() == 1 ? ontoLeft(o.cue, all.first(), made.isEmpty())
                                                : leftBehind({ o.cue }, all.first(), made.isEmpty());
        if (!left.isEmpty())
            res->message += QStringLiteral(" — ") + left;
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
    case Onto::Times:
    {
        const QString from = cueWords(o.cue);
        res->message = m_st->copyTimesOnto(o.cue, o.cues)
                           ? tr("copied the times of %1 to %2: %3").arg(from, cuesWords(o.cues), timesWords(*m_st->cue(o.cue)))
                           : tr("%1 has the times of %2 already").arg(cuesWords(o.cues), from);
        res->keepSelection = true;
        return QString();
    }
    case Onto::Hits:
    {
        const QString from = cueWords(o.cue);
        QList<quint32> made;
        for (quint32 id : o.cues)
            made += m_st->copyHitsTo({ o.cue }, HitScope::Cue, id);
        if (made.isEmpty())
            return tr("Couldn't copy %1.").arg(from);
        res->message = made.count() == 1 ? tr("copied %1 as %2").arg(from, cueWords(made.first()))
                                         : tr("copied %1 to %2").arg(from, cuesWords(o.cues));
        res->keepSelection = made.count() != 1;
        if (made.count() == 1)
        {
            ctx->cue = made.first();
            ctx->list = m_st->listOfCue(ctx->cue)->id;
            ctx->layer = invalidId();
        }
        return QString();
    }
    case Onto::Into:
    {
        const QString from = cuesWords(o.cues);
        const bool hits = m_st->isLook(o.cues.value(0, invalidId()));
        QList<quint32> made;
        Section song;
        sectionOf(o.place, &song);
        if (!hits)
            made = m_st->copyCuesInto(o.cues, o.place.list, song);
        else if (o.place.list == invalidId() || m_st->isLooks(o.place.list))
            made = m_st->copyHitsTo(o.cues, HitScope::Production, o.place.production);
        else if (o.place.song.isEmpty())
            made = m_st->copyHitsTo(o.cues, HitScope::List, o.place.list);
        else
            made = m_st->copyHitsTo(o.cues, HitScope::Section, o.place.list, o.place.song);
        if (made.isEmpty())
            return tr("Couldn't copy %1 to %2.").arg(from, path(o.place));
        const CueList *in = m_st->listOfCue(made.first());
        // Its name; the whole path when that is another list.
        const QString where = o.place.list == dirOfCue(o.cues.first()).list && !o.place.song.isEmpty() ? dirName(o.place)
                                                                                                       : path(o.place);
        if (hits)
            res->message = tr("copied %1 to %2").arg(from, where);
        else
            res->message = (made.count() == 1 ? tr("copied %1 as new cue %2 in %3") : tr("copied %1 as new cues %2 in %3"))
                               .arg(from, numbersOf(*in, made), where);
        const QString left = hits ? QString() : made.count() == 1 ? ontoLeft(o.cues.first(), made.first())
                                                                  : leftBehind(o.cues, made.first());
        if (!left.isEmpty())
            res->message += QStringLiteral(" — ") + left;
        // As with a number: one copy is where the work goes on; several: stay.
        res->keepSelection = made.count() != 1;
        if (made.count() == 1)
        {
            ctx->production = o.place.production;
            ctx->list = in->id;
            ctx->section.clear();
            ctx->cue = made.first();
            ctx->layer = invalidId();
        }
        return QString();
    }
    case Onto::Named:
    {
        const QString from = cueWords(o.cue);
        const quint32 made = m_st->duplicateCue(o.cue);
        if (made == invalidId())
            return tr("Couldn't copy %1.").arg(from);
        m_st->renameNode(made, o.name);
        res->message = tr("copied %1 as new cue %2").arg(from, cueWords(made));
        const QString left = ontoLeft(o.cue, made);
        if (!left.isEmpty())
            res->message += QStringLiteral(" — ") + left;
        ctx->cue = made;
        ctx->list = m_st->listOfCue(made)->id;
        ctx->layer = invalidId();
        return QString();
    }
    case Onto::Songs:
    {
        const QString from = sectionTitle(o.song);
        const QString left = leftOfSong(o.list, o.song, o.over);
        QString why;
        const quint32 first = m_st->copySong(o.list, o.song, o.onto, o.over, o.name, &why);
        Section now;
        if (first == invalidId() || !m_st->sectionOfCue(first, &now))
            return why.isEmpty() ? tr("Couldn't copy the song %1.").arg(from) : why;
        const QString to = sectionTitle(now);
        const QString where = o.onto == o.list ? QString() : QLatin1Char(' ') + tr("in %1").arg(m_st->cueList(o.onto)->name);
        res->message = (o.over.first >= 0 ? tr("copied the song %1 onto %2") : tr("copied the song %1 as new song %2"))
                           .arg(from, to) + where;
        if (!left.isEmpty())
            res->message += QStringLiteral(" — ") + left;
        m_st->cueList(o.onto, &ctx->production);
        ctx->list = o.onto;
        ctx->section.clear();
        ctx->cue = first;
        ctx->layer = invalidId();
        return QString();
    }
    case Onto::Layers:
    {
        const QString what = layersWords(o.cue, o.layers);
        QHash<quint32, quint32> as;
        const QList<quint32> made = m_st->copyLayersOnto(o.cue, o.layers, o.cues, &as);
        if (made.isEmpty())
            return tr("Couldn't copy %1.").arg(what);
        if (o.move)
        {
            m_st->moveLayerNotes(as);
            for (quint32 lid : o.layers)
                m_st->removeLayer(o.cue, lid);
            res->message = tr("moved %1 from %2 to %3").arg(what, cueWords(o.cue), cuesWords(o.cues));
            ctx->cue = o.cues.first();
            if (const CueList *l = m_st->listOfCue(ctx->cue))
                ctx->list = l->id;
            ctx->layer = made.first();
            res->layer = made.first();
            return QString();
        }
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
        if (o.move)
        {
            // move layer Towers to Steps: Steps has it now, Towers doesn't.
            m_st->removeLayer(o.cue, o.layers.first());
            res->message = tr("moved %1 to %2 in %3").arg(what, andList(names), cueWords(to));
        }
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
        const QString left = leftOfList(o.list, id);
        if (!left.isEmpty())
            res->message += QStringLiteral(" — ") + left;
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
