/*
  Q Light Controller Plus
  showtreecommandpath.cpp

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

/* Where the command line is: a production, a cue list, a song and the cue in
   it, as the folders of a path ("/Fall/Set 1/Thriller/1.0.2"), down to a
   layer of the cue ("…/1.0.2/Towers"), and `cd`, `ls` and `pwd`, which go
   there, list and say it.

   It is the tree's selection, never something beside it: cd selects the
   row, a click in the tree moves the line. So what the prompt shows is
   always what a line acts on, a `delete` above all.

   In a song a number may leave out the song's own part (numberHere()):
   there `cue 2.3` is 1.2.3. A full number is the same cue from anywhere. */

#include <QCoreApplication>
#include <QUrl>
#include <QSet>

#include "showtreecommand.h"

using namespace ShowTree;

using Dir = ShowTreeCommand::Dir;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

/** "1 cue", "9 cues" */
static QString counted(int n, const QString &one, const QString &many)
{
    return n == 1 ? one : many.arg(n);
}

/** The main cue list @a list is of: itself, or its cue's (sub-cues). */
static const CueList *mainOf(const ShowTreeController *st, const CueList *list)
{
    return list != nullptr && list->isSubCues() ? st->listOfCue(list->subOf) : list;
}

/****************************************************************************
 * The place
 ****************************************************************************/

Dir ShowTreeCommand::dirOf(const Context &context) const
{
    if (context.hasTypedIn)
        return context.typedIn;
    Dir dir;
    if (context.top || context.build != nullptr)
        return dir;
    if (m_st->cue(context.cue) != nullptr)
    {
        const bool ofLayers = context.layer != invalidId() || !context.cues.contains(context.cue);
        return dirOfRows(selectedCues(context), ofLayers ? selectedLayers(context) : QList<QPair<quint32, quint32>>());
    }
    const CueList *list = mainOf(m_st, m_st->cueList(context.list));
    if (list == nullptr)
    {
        if (m_st->production(context.production) != nullptr)
            dir.production = context.production;
        return dir;
    }
    m_st->cueList(list->id, &dir.production);
    dir.list = list->id;
    Section song;
    dir.song = context.section;
    if (!sectionOf(dir, &song))
        dir.song.clear();
    return dir;
}

Dir ShowTreeCommand::dirOfCue(quint32 cueId) const
{
    Dir dir;
    const CueList *list = m_st->listOfCue(cueId);
    if (list == nullptr)
        return dir;
    dir.cues << cueId;
    quint32 cue = cueId;
    if (list->looks)
    {
        // A hit is where it fires: in its cue's song, its song, its list.
        quint32 at = invalidId();
        QString song;
        const HitScope scope = m_st->hitScope(cueId, &at, &song);
        if (scope == HitScope::Global)
            return dir;
        cue = scope == HitScope::Cue ? at : invalidId();
        const CueList *of = scope == HitScope::Cue ? m_st->listOfCue(at)
                            : scope == HitScope::Production ? nullptr : m_st->cueList(at);
        if (of != nullptr)
            list = of;
        if (of != nullptr && scope == HitScope::Section)
            dir.song = song;
    }
    if (list->isSubCues())
        cue = list->subOf;
    list = mainOf(m_st, list);
    if (list == nullptr)
        return dir;
    m_st->cueList(list->id, &dir.production);
    dir.list = list->id;
    Section song;
    if (cue != invalidId() && m_st->sectionOfCue(cue, &song))
        dir.song = sectionId(song);
    return dir;
}

Dir ShowTreeCommand::dirOfRows(const QList<quint32> &cues, const QList<QPair<quint32, quint32>> &layers) const
{
    QList<quint32> on;
    QList<QPair<quint32, quint32>> of;
    for (const auto &l : layers)
        if (const Cue *c = m_st->cue(l.first))
            if (c->layer(l.second) != nullptr)
            {
                of << l;
                if (!on.contains(l.first))
                    on << l.first;
            }
    if (of.isEmpty())
        for (quint32 id : cues)
            if (m_st->cue(id) != nullptr)
                on << id;
    if (on.isEmpty())
        return Dir();
    Dir dir = dirOfCue(on.first());
    // Of several songs: the list is what they are in.
    const QList<Section> songs = on.count() > 1 && !dir.song.isEmpty() ? m_st->sections(dir.list) : QList<Section>();
    const CueList *list = m_st->cueList(dir.list);
    for (int i = 1; i < on.count() && !dir.song.isEmpty(); ++i)
    {
        const int at = list == nullptr ? -1 : list->indexOf(on.at(i));
        const bool same = at < 0 ? dirOfCue(on.at(i)).place() == dir.place()
                                 : std::any_of(songs.begin(), songs.end(), [&](const Section &s) {
                                       return s.first <= at && at <= s.last && sectionId(s) == dir.song;
                                   });
        if (!same)
            dir.song.clear();
    }
    dir.cues = on;
    dir.layers = of;
    return dir;
}

ShowTreeCommand::Context ShowTreeCommand::contextAt(const Dir &dir) const
{
    Context c;
    c.production = dir.production;
    c.list = dir.list;
    c.top = dir.isTop();
    if (dir.cues.isEmpty())
        c.section = dir.song;
    else
    {
        c.cue = dir.cues.first();
        if (const CueList *l = m_st->listOfCue(c.cue))
            c.list = l->id;
        if (dir.layers.isEmpty())
            c.cues = dir.cues;
        else
        {
            c.layer = dir.layers.first().second;
            c.layers = dir.layers;
        }
    }
    c.typedIn = dir;
    c.hasTypedIn = true;
    return c;
}

Dir ShowTreeCommand::dirAbove(const Dir &dir)
{
    Dir up = dir;
    if (!up.layers.isEmpty())
        up.layers.clear();
    else if (!up.cues.isEmpty())
        up.cues.clear();
    else if (!up.song.isEmpty())
        up.song.clear();
    else if (up.list != invalidId())
        up.list = invalidId();
    else
        up.production = invalidId();
    return up;
}

bool ShowTreeCommand::sectionOf(const Dir &dir, Section *section) const
{
    // Cues out of order: a song's number may head two runs of them.
    bool found = false;
    for (const Section &s : m_st->sections(dir.list))
        if (!dir.song.isEmpty() && sectionId(s) == dir.song)
        {
            if (!found)
                *section = s;
            section->last = s.last;
            found = true;
        }
    return found;
}

QList<Dir> ShowTreeCommand::dirsIn(const Dir &dir) const
{
    QList<Dir> out;
    if (!dir.cues.isEmpty())
        return out;
    if (dir.isTop())
    {
        for (const Production &p : m_st->productions())
            out << Dir { p.id, invalidId(), QString() };
        return out;
    }
    if (dir.list == invalidId())
    {
        const Production *p = m_st->production(dir.production);
        if (p == nullptr)
            return out;
        for (const CueList &l : p->lists)
            if (!l.isSubCues() && !l.looks)
                out << Dir { p->id, l.id, QString() };
        if (m_st->looksSection(p->id) != invalidId())
            out << Dir { p->id, m_st->looksSection(p->id), QString() };
        return out;
    }
    if (dir.song.isEmpty())
        for (const Section &s : m_st->sections(dir.list))
        {
            const Dir song { dir.production, dir.list, sectionId(s) };
            if (!out.contains(song))
                out << song;
        }
    return out;
}

QList<Dir> ShowTreeCommand::rowsIn(const Dir &dir, bool everySong) const
{
    QList<Dir> out;
    Dir place = dir.place();
    auto add = [&](const QList<quint32> &cues) {
        for (quint32 id : cues)
        {
            out << place;
            out.last().cues << id;
        }
    };
    if (!dir.layers.isEmpty())
        return out;
    if (!dir.cues.isEmpty())
    {
        // Several cues: what they have of one name goes together.
        const int from = int(out.count());
        for (quint32 id : dir.cues)
        {
            const Cue *c = m_st->cue(id);
            for (int i = 0; c != nullptr && i < c->layers.count(); ++i)
            {
                Dir layer = dir.place();
                layer.cues << id;
                layer.layers << qMakePair(id, c->layers.at(i).id);
                const QString name = dirName(layer);
                bool put = false;
                for (int k = from; k < out.count() && !put; ++k)
                    if (!out.at(k).cues.contains(id) && dirName(out.at(k)) == name)
                    {
                        out[k].cues << id;
                        out[k].layers += layer.layers;
                        put = true;
                    }
                if (!put)
                    out << layer;
            }
        }
        if (dir.cues.count() == 1)
        {
            if (const CueList *subs = m_st->cueList(m_st->subCueList(dir.cues.first())))
                for (const Cue &c : subs->cues)
                    add({ c.id });
            add(m_st->hitsAt(HitScope::Cue, dir.cues.first()));
        }
        return out;
    }
    if (dir.isTop())
    {
        add(m_st->hitsAt(HitScope::Global, invalidId()));
        return out;
    }
    const CueList *list = m_st->cueList(dir.list);
    if (list == nullptr)
        return out;
    if (list->looks)
    {
        add(m_st->hitsAt(HitScope::Production, dir.production));
        return out;
    }
    // The cues of a song; of a list, those in none (or every one).
    const QList<Section> songs = m_st->sections(list->id);
    const Numbering numbering = m_st->listNumbering(list->id);
    for (int i = 0; i < list->cues.count(); ++i)
    {
        const auto in = std::find_if(songs.begin(), songs.end(), [i](const Section &s) { return s.first <= i && i <= s.last; });
        if (everySong)
            place.song = in == songs.end() ? QString() : sectionId(*in);
        else if (dir.song.isEmpty() ? in != songs.end()
                                    : in == songs.end() || sectionId(*in) != dir.song
                                          || sectionKey(numbering, cueNumberAt(*list, i)) != in->key)
            continue;
        const quint32 id = list->cues.at(i).id;
        add({ id });
        if (const CueList *subs = m_st->cueList(m_st->subCueList(id)))
            for (const Cue &c : subs->cues)
                add({ c.id });
        add(m_st->hitsAt(HitScope::Cue, id));
    }
    place = dir.place();
    add(dir.song.isEmpty() ? m_st->hitsAt(HitScope::List, list->id) : m_st->hitsAt(HitScope::Section, list->id, dir.song));
    return out;
}

/** Everywhere there is, from the top down. */
static QList<Dir> everyDir(const ShowTreeCommand *cmd)
{
    QList<Dir> out = cmd->dirsIn(Dir());
    for (int i = 0; i < out.count(); ++i)
        out += cmd->dirsIn(out.at(i));
    return out;
}

QString ShowTreeCommand::numbersOf(const CueList &list, const QList<quint32> &cues) const
{
    QList<int> at;
    for (quint32 id : cues)
        at << list.indexOf(id);
    std::sort(at.begin(), at.end());
    if (at.isEmpty() || at.first() < 0)
        return QString();
    auto number = [&](int k) -> QString {
        const quint32 id = list.cues.at(k).id;
        if (!list.looks)
            return fullNumber(list, k);
        const QString hit = m_st->hitNumber(id);
        const CueList *of = hit.isEmpty() ? nullptr : m_st->listOfCue(m_st->cue(id)->scopeOf);
        return of == nullptr ? QString()
                             : fullNumber(*of, of->indexOf(m_st->cue(id)->scopeOf)) + QLatin1Char('.') + hit;
    };
    QStringList parts;
    for (int i = 0; i < at.count();)
    {
        int n = 1;
        while (!list.looks && i + n < at.count() && at.at(i + n) == at.at(i) + n)
            ++n;
        const QString from = number(at.at(i));
        if (from.isEmpty())
            return QString();
        parts << (n > 2 ? QStringLiteral("%1 thru %2").arg(from, number(at.at(i + n - 1))) : from);
        i += n > 2 ? n : 1;
    }
    return parts.join(QStringLiteral(", "));
}

QStringList ShowTreeCommand::dirNames(const Dir &dir) const
{
    if (!dir.layers.isEmpty())
    {
        // As its row reads, and as a line takes it. Several: what all have.
        QStringList out;
        for (int i = 0; i < dir.layers.count(); ++i)
        {
            const Cue *c = m_st->cue(dir.layers.at(i).first);
            const Layer *l = c == nullptr ? nullptr : c->layer(dir.layers.at(i).second);
            QStringList names;
            if (l != nullptr)
                names << l->name << m_st->targetLabel(l->target) << layerWords(c->id, l->id).remove(QLatin1Char('"'));
            names.removeAll(QString());
            names.removeDuplicates();
            if (i == 0)
                out = names;
            else
                out.removeIf([&names](const QString &n) { return !names.contains(n, Qt::CaseInsensitive); });
        }
        if (out.isEmpty())
            out << counted(int(dir.layers.count()), tr("a layer"), tr("%1 layers"));
        return out;
    }
    if (dir.cues.count() == 1)
    {
        const quint32 id = dir.cues.first();
        const CueList *l = m_st->listOfCue(id);
        if (l == nullptr)
            return QStringList();
        QStringList out { numbersOf(*l, { id }) };
        if (l->looks)
            out << m_st->cue(id)->name;
        out.removeAll(QString());
        return out.isEmpty() ? QStringList { tr("a hit") } : out;
    }
    if (!dir.cues.isEmpty())
    {
        // The rows of each list there, as a line names them; many: how many.
        QStringList parts;
        QList<quint32> left = dir.cues;
        bool hits = true;
        while (!left.isEmpty() && parts.count() <= 3)
        {
            const CueList *l = m_st->listOfCue(left.first());
            QList<quint32> of;
            for (quint32 id : std::as_const(left))
                if (l == nullptr ? id == left.first() : l->looks ? of.isEmpty() : l->indexOf(id) >= 0)
                    of << id;
            for (quint32 id : std::as_const(of))
                left.removeAll(id);
            hits = hits && l != nullptr && l->looks;
            if (l != nullptr && l->looks)
                parts << dirName(Dir { dir.production, dir.list, dir.song, of });
            else if (l != nullptr)
                parts += numbersOf(*l, of).split(QStringLiteral(", "));
        }
        const int n = int(dir.cues.count());
        return { parts.count() <= 3 ? parts.join(QStringLiteral(", ")) : (hits ? tr("%1 hits") : tr("%1 cues")).arg(n) };
    }
    if (!dir.song.isEmpty())
    {
        Section s;
        if (!sectionOf(dir, &s))
            return QStringList();
        QStringList out { sectionTitle(s) };        // "1 — Thriller", as its row reads
        if (!s.name.isEmpty())
            out << s.name;
        if (!s.key.isEmpty())
            out << s.key;
        return out;
    }
    if (const CueList *l = m_st->cueList(dir.list))
        return { l->looks ? tr("Hits") : l->name };
    const Production *p = m_st->production(dir.production);
    return p == nullptr ? QStringList() : QStringList { p->name };
}

QString ShowTreeCommand::dirName(const Dir &dir) const
{
    if (dir.song.isEmpty() || !dir.cues.isEmpty())
        return dirNames(dir).value(0);
    Section s;
    if (!sectionOf(dir, &s))
        return QString();
    if (s.name.isEmpty())
        return sectionTitle(s);
    // Two songs of one name: with the number, which tells them apart.
    for (const Section &o : m_st->sections(dir.list))
        if (sectionId(o) != dir.song
            && (o.name.compare(s.name, Qt::CaseInsensitive) == 0 || (!o.key.isEmpty() && o.key == s.name)))
            return sectionTitle(s);
    return s.name;
}

QStringList ShowTreeCommand::pathNames(const Dir &dir) const
{
    QStringList out;
    for (Dir d = dir; !d.isTop(); d = dirAbove(d))
        out.prepend(dirName(d));
    return out;
}

QString ShowTreeCommand::path(const Dir &dir) const
{
    return QLatin1Char('/') + pathNames(dir).join(QLatin1Char('/'));
}

/****************************************************************************
 * Reading a path
 ****************************************************************************/

/** Does a name end at @a at: there, or a space or two on, is a '/' or
 *  nothing? */
static bool nameEnds(const QString &path, int at)
{
    while (at < path.length() && path.at(at) == QLatin1Char(' '))
        ++at;
    return at >= path.length() || path.at(at) == QLatin1Char('/');
}

/** Those of @a dirs that @a path names at @a at, by the longest of their
 *  names (one may hold a '/'), @a end after it. A number is the song's
 *  number before it is another's name. */
static QList<Dir> namedAt(const QString &path, int at, const QList<Dir> &dirs,
                          const std::function<QStringList(const Dir &)> &names, int *end)
{
    QList<Dir> out;
    QString quoted;
    int after = -1;
    if (path.at(at) == QLatin1Char('"'))
    {
        const int close = int(path.indexOf(QLatin1Char('"'), at + 1));
        quoted = path.mid(at + 1, close < 0 ? -1 : close - at - 1);
        after = close < 0 ? int(path.length()) : close + 1;
        if (!nameEnds(path, after))
            return out;
    }
    int longest = 0;
    bool byNumber = false;
    for (const Dir &d : dirs)
        for (const QString &name : names(d))
        {
            const int length = int(name.length());
            const bool here = after >= 0 ? name.compare(quoted, Qt::CaseInsensitive) == 0
                                         : path.mid(at, length).compare(name, Qt::CaseInsensitive) == 0
                                               && nameEnds(path, at + length);
            if (name.isEmpty() || !here || length < longest)
                continue;
            const bool number = !d.song.isEmpty() && name == d.song;
            if (length > longest || (number && !byNumber))
            {
                out.clear();
                byNumber = number;
            }
            else if (byNumber && !number)
                continue;
            longest = length;
            *end = after >= 0 ? after : at + length;
            if (!out.contains(d))
                out << d;
        }
    return out;
}

bool ShowTreeCommand::songHas(const QString &typed, const Dir &dir) const
{
    Section song;
    const CueList *list = m_st->cueList(dir.list);
    if (list == nullptr || !sectionOf(dir, &song))
        return false;
    const int parts = numberParts(*list);
    const Numbering numbering = m_st->listNumbering(list->id);
    QString number = ShowTreeController::isHitCode(typed) ? typed.section(QLatin1Char('.'), 0, -2) : typed;
    if (isSubCueCode(number))
        number = cueOfSubCue(number);
    for (int i = song.first; i <= song.last; ++i)
        if (shortNumbers(fullNumber(*list, i), dir.song, numbering, parts).contains(number))
            return true;
    return false;
}

bool ShowTreeCommand::cuesNumbered(const QString &typed, const Dir &from, Dir *dir, QString *why) const
{
    QString spaced = dashAsThru(typed);
    const QStringList words = spaced.replace(QLatin1Char(','), QStringLiteral(" , ")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool numbers = !words.isEmpty() && std::all_of(words.begin(), words.end(), [](const QString &w) {
        return isCueCode(w) || ShowTreeController::isHitCode(w) || w == QLatin1String(",")
               || w.compare(QLatin1String("thru"), Qt::CaseInsensitive) == 0;
    });
    const Context at = contextAt(from);
    const CueList *list = m_st->cueList(listOfNumbers(at));
    if (!numbers || list == nullptr)
        return false;
    QList<quint32> cues;
    const QString no = cueRange(QStringLiteral("cd"), typed, list, at, &cues);
    if (no.isEmpty() && !cues.isEmpty())
    {
        *dir = dirOfRows(cues, QList<QPair<quint32, quint32>>());
        return true;
    }
    if (words.count() > 1)
        *why = no;
    else if (ShowTreeController::isHitCode(typed))
        hitOfCode(typed, at, why);
    else
        numberHere(typed, *list, at, why);
    return false;
}

QList<Dir> ShowTreeCommand::cuesIn(const Dir &in) const
{
    QList<Dir> out;
    if (!in.layers.isEmpty())
        return out;
    if (in.list == invalidId())
    {
        for (const Dir &d : dirsIn(in))
            out += cuesIn(d);
        return out;
    }
    out = in.cues.isEmpty() ? rowsIn(Dir { in.production, in.list }, true) : rowsIn(in);
    out.removeIf([this, &in](const Dir &d) {
        return !d.layers.isEmpty() || m_st->isLook(d.cues.first()) || (!in.song.isEmpty() && d.song != in.song);
    });
    return out;
}

bool ShowTreeCommand::findDir(const QString &path, const Dir &from, Dir *dir, QString *why, QString *fix,
                              bool *nothing) const
{
    if (nothing != nullptr)
        *nothing = false;
    // A cue's hit is its H1 too, in that cue.
    bool inCue = false;
    const std::function<QStringList(const Dir &)> names = [this, &inCue](const Dir &d) {
        QStringList out = dirNames(d);
        if (inCue && d.layers.isEmpty() && d.cues.count() == 1)
            out << m_st->hitNumber(d.cues.first());
        return out;
    };
    // The rows that go by a name before a cue does (see called()).
    auto namedRows = [this](const Dir &in) {
        QList<Dir> rows = rowsIn(in);
        rows.removeIf([this](const Dir &d) { return d.layers.isEmpty() && !m_st->isLook(d.cues.first()); });
        return rows;
    };
    // A cue's own name, where nothing else is called that.
    const std::function<QStringList(const Dir &)> cueName = [this](const Dir &d) {
        return QStringList { m_st->cue(d.cues.first())->name };
    };
    const QString text = path.trimmed();
    Dir at = from;
    // The first name of it may be of somewhere further up, or anywhere.
    bool wander = true;
    if (text.startsWith(QLatin1Char('/')))
    {
        at = Dir();
        wander = false;
    }
    int i = 0;
    for (;;)
    {
        while (i < text.length() && (text.at(i) == QLatin1Char(' ') || text.at(i) == QLatin1Char('/')))
            ++i;
        if (i >= text.length())
            break;
        if (text.mid(i, 2) == QLatin1String("..") && nameEnds(text, i + 2))
        {
            at = dirAbove(at);
            wander = false;
            i += 2;
            continue;
        }
        if (text.at(i) == QLatin1Char('.') && nameEnds(text, i + 1))
        {
            ++i;
            continue;
        }
        int end = i;
        auto named = [&](const Dir &in) {
            QList<Dir> found = namedAt(text, i, dirsIn(in), names, &end);
            inCue = in.cues.count() == 1;
            if (found.isEmpty())
                found = namedAt(text, i, namedRows(in), names, &end);
            inCue = false;
            return found;
        };
        // Cues, by number, as `cue` reads it there: in a song that song's 2,
        // not song 2. Down a path, only what is in it.
        const int slash = int(text.indexOf(QLatin1Char('/'), i));
        const QString word = text.mid(i, slash < 0 ? -1 : slash - i).trimmed();
        QString unclear;
        auto numbered = [&](const Dir &in) {
            QList<Dir> found;
            Dir to;
            if (cuesNumbered(word, in, &to, &unclear)
                && (wander || (!in.cues.isEmpty() ? rowsIn(in).contains(to)
                               : to.list == in.list && (in.song.isEmpty() || to.song == in.song))))
            {
                found << to;
                end = slash < 0 ? int(text.length()) : slash;
            }
            return found;
        };
        auto called = [&](const Dir &in) { return namedAt(text, i, cuesIn(in), cueName, &end); };
        QList<Dir> found = named(at);
        if (found.isEmpty() && at.list != invalidId())
            found = numbered(at);
        const bool several = found.isEmpty() && !unclear.isEmpty() && (word.contains(QLatin1Char(' ')) || songHas(word, at));
        // A layer that tracks into the cue is a grey row there, before a
        // song, a list or a production of its name somewhere else.
        if (wander && found.isEmpty() && !several && nothing == nullptr && at.cues.count() == 1)
        {
            QList<Dir> grey;
            ResolvedCue cue;
            if (m_st->resolvedCue(at.cues.first(), &cue))
                for (const ResolvedLayer &l : cue.layers)
                    if (!l.own)
                        grey << dirOfRows(QList<quint32>(), { qMakePair(l.fromCue, l.layerId) });
            const QList<Dir> tracked = namedAt(text, i, grey, names, &end);
            Dir inCue = at;
            inCue.layers.clear();
            if (tracked.count() == 1 && !tracked.first().layers.isEmpty() && named(inCue).isEmpty())
            {
                const Dir &from = tracked.first();
                const QString name = dirName(from), number = numbersOf(*m_st->listOfCue(from.cues.first()), from.cues);
                if (why != nullptr)
                    *why = tr("%1 is tracked from %2. To go there: cd %2/%1.").arg(name, number);
                return false;
            }
        }
        for (Dir up = at; wander && found.isEmpty() && !several && !up.isTop(); )
        {
            up = dirAbove(up);
            found = named(up);
        }
        if (wander && found.isEmpty() && !several)
            found = namedAt(text, i, everyDir(this), names, &end);
        if (wander && found.isEmpty() && at.list == invalidId())
            found = numbered(at);
        // A cue by its name, after every place that has it: this song's, else
        // this list's, else any. (@a nothing: the caller looks for those.)
        if (found.isEmpty() && !several && at.list != invalidId() && (!wander || nothing == nullptr))
            found = called(at);
        for (Dir up = at; wander && found.isEmpty() && !several && nothing == nullptr && !up.isTop(); )
        {
            up = dirAbove(up);
            found = called(up);
        }
        if (wander && found.isEmpty() && !several && nothing == nullptr && at.isTop())
            found = called(at);
        wander = false;
        if (found.count() == 1)
        {
            at = found.first();
            i = end;
            continue;
        }

        // None, or more than one: say so, with what can be typed.
        QString name = text.mid(i, found.isEmpty() ? text.indexOf(QLatin1Char('/'), i) - i : end - i).trimmed();
        name.remove(QLatin1Char('"'));
        QString say;
        if (found.count() > 1)
        {
            QStringList ways;
            for (const Dir &d : std::as_const(found))
                if (!ways.contains(this->path(d)))
                    ways << this->path(d);
            const int most = 4;             // a Verse in every song
            if (ways.count() > 1)
                say = (ways.count() > most ? tr("There are %1 called “%2”: type %3…") : tr("There are %1 called “%2”: type %3."))
                          .arg(ways.count()).arg(name, ways.mid(0, most).join(tr(" or ")));
            else
                say = tr("There are %1 called “%2” there: click the one you mean, or give one another name.")
                          .arg(found.count()).arg(name);
        }
        else if (!unclear.isEmpty())
        {
            say = unclear;
            Dir list = at.place();
            list.song.clear();
            for (const Dir &d : dirsIn(list))
                if (several && !d.song.isEmpty() && d.song == word)
                    say += QLatin1Char(' ') + tr("For song %1 type song %1.").arg(word);
        }
        else
        {
            const Dir in = at;
            if (nothing != nullptr)
                *nothing = true;
            say = in.isTop() ? tr("Nothing is called “%1”. ls lists what there is.").arg(name)
                             : tr("Nothing in %1 is called “%2”. ls lists what there is.").arg(this->path(in), name);
            if (fix != nullptr)
            {
                auto isCue = [this](const Dir &d) {
                    return d.layers.isEmpty() && d.cues.count() == 1 && !m_st->isLook(d.cues.first());
                };
                // What it begins, or is a slip of: here first, then further up,
                // then anywhere.
                QList<QList<Dir>> places { dirsIn(in) + namedRows(in) };
                for (Dir up = in; !up.isTop(); )
                {
                    up = dirAbove(up);
                    places << dirsIn(up) + namedRows(up);
                }
                places << everyDir(this);
                if (nothing == nullptr)
                {
                    for (Dir up = in; !up.isTop(); up = dirAbove(up))
                        places << cuesIn(up);
                    places << cuesIn(Dir());
                }
                const QString typed = name.toLower();
                const int slips = typed.length() >= 8 ? 2 : 1;
                QList<Dir> close;
                for (const QList<Dir> &place : std::as_const(places))
                {
                    if (!close.isEmpty() || typed.length() < 2)
                        break;
                    for (const Dir &d : place)
                        for (const QString &n : isCue(d) ? cueName(d) : dirNames(d))
                            if (!close.contains(d)
                                && (n.toLower().startsWith(typed)
                                    || (typed.length() >= 3 && typoDistance(typed, n.toLower()) <= slips)))
                                close << d;
                }
                if (close.count() == 1)
                {
                    // Its name alone where that finds it, else the whole path.
                    Dir back;
                    const QString last = isCue(close.first()) ? cueName(close.first()).first() : dirName(close.first());
                    const QString shortly = text.left(i) + last + text.mid(i + int(name.length()));
                    *fix = findDir(shortly, from, &back, nullptr) ? shortly : this->path(close.first());
                }
            }
        }
        if (why != nullptr)
            *why = say;
        return false;
    }
    *dir = at;
    return true;
}

/****************************************************************************
 * cd, ls, pwd, open, close
 ****************************************************************************/

int ShowTreeCommand::pathStart(const QString &line, QString *word) const
{
    int i = 0;
    while (i < line.length() && line.at(i) == QLatin1Char(' '))
        ++i;
    const QString rest = line.mid(i);
    // `..`, `../Finale` and `/Fall` go there with no word before them.
    if (rest.startsWith(QLatin1Char('/')) || (rest.startsWith(QLatin1String("..")) && nameEnds(rest, 2)))
    {
        *word = QStringLiteral("cd");
        return i;
    }
    // `.` is where the line is: alone it opens that, `. 1.0.2` opens that
    // cue, and `./Towers` goes there. (A number never begins with one.)
    if (rest.startsWith(QLatin1Char('.')))
    {
        const bool path = rest.startsWith(QLatin1String("./"));
        *word = path ? QStringLiteral("cd") : QStringLiteral("open");
        return path ? i : rest.length() == 1 || rest.at(1) == QLatin1Char(' ') ? i + 1 : -1;
    }
    for (const char *w : { "cd", "ls", "pwd", "open", "close" })
    {
        const int n = int(qstrlen(w));
        if (rest.left(n).compare(QLatin1String(w), Qt::CaseInsensitive) != 0)
            continue;
        // `cd..` and `cd/`, as typed in a hurry.
        const QString after = rest.mid(n);
        if (after.isEmpty() || after.startsWith(QLatin1Char(' ')) || after.startsWith(QLatin1Char('/'))
            || after.startsWith(QLatin1String("..")))
        {
            // Lights called "Close Wash" are those lights: close takes a
            // place, and they are none.
            if (n > 3 && after.startsWith(QLatin1Char(' ')))
                for (const QString &lights : targetNames())
                    if (lights.length() > n + 1 && rest.startsWith(lights, Qt::CaseInsensitive)
                        && (rest.length() == lights.length() || rest.at(lights.length()) == QLatin1Char(' ')))
                        return -1;
            *word = QLatin1String(w);
            return i + n;
        }
    }
    return -1;
}

QString ShowTreeCommand::dirWords(const Dir &dir) const
{
    auto cuesOf = [this](const CueList *l, int first, int last) {
        const int n = last - first + 1;
        if (l == nullptr || l->cues.isEmpty() || n < 1)
            return tr("no cues yet");
        if (n == 1)
            return tr("1 cue, %1").arg(m_st->cueNumber(*l, first));
        return tr("%1 cues, %2 to %3").arg(n).arg(m_st->cueNumber(*l, first), m_st->cueNumber(*l, last));
    };
    if (!dir.layers.isEmpty())
    {
        // What it plays; of several, which.
        ResolvedCue cue;
        QStringList on;
        for (const auto &l : dir.layers)
            on << dirName(Dir { dir.production, dir.list, dir.song, { l.first }, { l } });
        if (dir.layers.count() > 1)
            return on.removeDuplicates() == 0 ? on.join(QStringLiteral(", "))
                                              : counted(int(dir.cues.count()), tr("in 1 cue"), tr("in %1 cues"));
        if (m_st->resolvedCue(dir.cues.first(), &cue))
            for (const ResolvedLayer &l : cue.layers)
                if (l.layerId == dir.layers.first().second && !layerWords(l).isEmpty())
                    return layerWords(l);
        return tr("sets nothing yet");
    }
    if (dir.cues.count() > 1)
        return counted(int(dir.cues.count()), tr("1 cue"), tr("%1 cues"));
    if (!dir.cues.isEmpty())
    {
        const Cue *c = m_st->cue(dir.cues.first());
        if (c == nullptr)
            return QString();
        QStringList say;
        if (!c->name.isEmpty() && (!m_st->isLook(c->id) || c->name != dirName(dir)))
            say << c->name;
        say << (c->layers.isEmpty() ? tr("no layers of its own") : counted(int(c->layers.count()), tr("1 layer"), tr("%1 layers")));
        if (const CueList *subs = m_st->cueList(m_st->subCueList(c->id)))
            say << counted(int(subs->cues.count()), tr("1 sub-cue"), tr("%1 sub-cues"));
        if (const int hits = int(m_st->hitsAt(HitScope::Cue, c->id).count()))
            say << counted(hits, tr("1 hit"), tr("%1 hits"));
        return say.join(QStringLiteral(" · "));
    }
    const int inside = int(dirsIn(dir).count());
    if (dir.isTop())
        return counted(inside, tr("1 production"), tr("%1 productions"));
    if (dir.list == invalidId())
    {
        const bool hits = m_st->looksSection(dir.production) != invalidId();
        return counted(inside - (hits ? 1 : 0), tr("1 cue list"), tr("%1 cue lists")) + (hits ? tr(" and hits") : QString());
    }
    const CueList *l = m_st->cueList(dir.list);
    if (l != nullptr && l->looks)
        return counted(int(l->cues.count()), tr("1 hit"), tr("%1 hits"));
    if (dir.song.isEmpty())
    {
        const QString cues = cuesOf(l, 0, l == nullptr ? -1 : int(l->cues.count()) - 1);
        return inside == 0 ? cues : counted(inside, tr("1 song"), tr("%1 songs")) + QStringLiteral(", ") + cues;
    }
    Section s;
    return sectionOf(dir, &s) ? cuesOf(l, s.first, s.last) : QString();
}

QString ShowTreeCommand::listing(const Dir &dir, const Context &context) const
{
    auto link = [](const QString &line, const QString &text) {
        return QStringLiteral("<a href=\"ex:%1\"><code>%2</code></a>")
            .arg(QString::fromUtf8(QUrl::toPercentEncoding(line)), text.toHtmlEscaped());
    };
    const QString row = QStringLiteral("<br>&nbsp;&nbsp;");
    QString out = QStringLiteral("<b>%1</b>").arg(path(dir).toHtmlEscaped());
    // Whole paths and whole numbers: the list stays up while the line moves.
    for (const Dir &d : dirsIn(dir))
    {
        out += row + link(QStringLiteral("cd ") + path(d), dirName(d));
        QStringList say;
        if (!d.song.isEmpty() && !d.song.startsWith(QLatin1Char('#')) && dirName(d) != d.song)
            say << tr("song %1").arg(d.song);
        say << dirWords(d);
        const Production *p = m_st->production(d.production);
        if (d.list == invalidId() && d.production == m_st->currentProduction())
            say << tr("current");
        if (d.song.isEmpty() && p != nullptr && p->lists.count() > 1 && d.list != invalidId() && d.list == p->mainCueList())
            say << tr("main");
        out += QStringLiteral(" — ") + say.join(QStringLiteral(" · ")).toHtmlEscaped();
    }
    if (!dir.layers.isEmpty())
    {
        // A layer: what it sets, and then what it plays with that.
        for (const auto &l : dir.layers)
        {
            const Dir one { dir.production, dir.list, dir.song, { l.first }, { l } };
            out += row + link(QStringLiteral("cd ") + path(one), dir.cues.count() > 1 ? path(one).section(QLatin1Char('/'), -2) : dirName(one))
                   + QStringLiteral(" — ") + dirWords(one).toHtmlEscaped();
        }
        return out;
    }
    if (dir.cues.count() > 1)
    {
        for (quint32 id : dir.cues)
            out += row + link(QStringLiteral("cd ") + path(dirOfCue(id)), dirName(dirOfCue(id))) + QStringLiteral(" — ")
                   + dirWords(dirOfCue(id)).toHtmlEscaped();
        return out;
    }
    if (!dir.cues.isEmpty())
    {
        // A cue: its layers, those carried in with where they are from, then
        // its sub-cues and hits.
        ResolvedCue cue;
        if (!m_st->resolvedCue(dir.cues.first(), &cue))
            return out;
        const CueList *of = m_st->listOfCue(dir.cues.first());
        for (const ResolvedLayer &l : cue.layers)
        {
            const Dir layer { dir.production, dir.list, dir.song, dir.cues, { qMakePair(dir.cues.first(), l.layerId) } };
            const QString plays = layerWords(l);
            if (l.own)
                out += row + link(QStringLiteral("cd ") + path(layer), dirName(layer));
            else
                out += row + (l.name.isEmpty() ? m_st->targetLabel(l.target) : l.name).toHtmlEscaped();
            out += QStringLiteral(" — ") + (plays.isEmpty() ? tr("sets nothing yet") : plays).toHtmlEscaped();
            const int at = l.own || of == nullptr ? -1 : of->indexOf(l.fromCue);
            if (at >= 0)
                out += QStringLiteral(" · ") + tr("from %1").arg(m_st->cueNumber(*of, at));
        }
        for (const Dir &d : rowsIn(dir))
            if (d.layers.isEmpty())
                out += row + link(QStringLiteral("cd ") + path(d), dirName(d)) + QStringLiteral(" — ") + dirWords(d).toHtmlEscaped()
                       + (m_st->isLook(d.cues.first()) ? QStringLiteral(" · ") + tr("hit") : QString());
        return out;
    }
    const CueList *list = m_st->cueList(dir.list);
    if (list == nullptr)
        return out;

    auto hitRow = [&](quint32 id) {
        const Cue *hit = m_st->cue(id);
        const QString code = m_st->hitCode(id);
        const bool named = !hit->name.isEmpty();
        if (code.isEmpty() && !named)
            return;
        out += row + link(QStringLiteral("hit ") + (code.isEmpty() ? QStringLiteral("\"%1\"").arg(hit->name) : code),
                          code.isEmpty() ? hit->name : code)
               + QStringLiteral(" — ") + (named && !code.isEmpty() ? hit->name.toHtmlEscaped() + QStringLiteral(" · ") : QString())
               + tr("hit");
    };
    if (list->looks)
    {
        for (const Cue &hit : list->cues)
            if (m_st->hitScope(hit.id) == HitScope::Production)
                hitRow(hit.id);
        return out;
    }
    // The cues of a song, or of a list that has no songs.
    Section song;
    const bool ofSong = sectionOf(dir, &song);
    if (!ofSong && !dirsIn(dir).isEmpty())
    {
        for (quint32 h : m_st->hitsAt(HitScope::List, list->id))
            hitRow(h);
        return out;
    }
    const bool reach = dirOf(context).list == list->id;     // a number is read in the list selected
    for (int i = ofSong ? song.first : 0; i <= (ofSong ? song.last : int(list->cues.count()) - 1); ++i)
    {
        const Cue &c = list->cues.at(i);
        if (ofSong && sectionKey(m_st->listNumbering(list->id), cueNumberAt(*list, i)) != song.key)
            continue;
        const QString number = m_st->cueNumber(*list, i);
        out += row + link(reach ? QStringLiteral("cue ") + fullNumber(*list, i) : QStringLiteral("cd ") + path(dirOfCue(c.id)), number);
        QStringList say;
        if (!c.name.isEmpty())
            say << c.name;
        if (const CueList *subs = m_st->cueList(m_st->subCueList(c.id)))
            say << counted(int(subs->cues.count()), tr("1 sub-cue"), tr("%1 sub-cues"));
        if (c.id == context.cue)
            say << tr("selected");
        if (!say.isEmpty())
            out += QStringLiteral(" — ") + say.join(QStringLiteral(" · ")).toHtmlEscaped();
        for (quint32 h : m_st->hitsAt(HitScope::Cue, c.id))
            hitRow(h);
    }
    for (quint32 h : ofSong ? m_st->hitsAt(HitScope::Section, list->id, dir.song) : m_st->hitsAt(HitScope::List, list->id))
        hitRow(h);
    return out;
}

bool ShowTreeCommand::dirNow(Dir *dir) const
{
    const Dir now = dirOfRows(dir->cues, dir->layers);
    if (!now.cues.isEmpty())
    {
        *dir = now;
        return true;
    }
    // Its cues are gone: where they were.
    *dir = dir->place();
    return dir->isTop() || everyDir(this).contains(*dir);
}

void ShowTreeCommand::leftFor(const Dir &from, const Dir &to)
{
    if (to == from)
        return;
    m_dirBefore = from;
    m_hasDirBefore = true;
}

bool ShowTreeCommand::runPath(const QString &line, const Context &context, Result *res)
{
    QString word;
    const int start = pathStart(line, &word);
    if (start < 0)
        return false;
    res->context = context;
    res->keepSelection = true;
    QString typed = line.mid(start).trimmed();
    const Dir here = dirOf(context);

    if (word == QLatin1String("pwd"))
    {
        res->ok = typed.isEmpty();
        res->message = res->ok ? path(here) : tr("pwd -- then nothing more");
        return true;
    }

    if (word == QLatin1String("open") || word == QLatin1String("close"))
    {
        Dir at = here;
        if (typed.isEmpty() || findDir(typed, here, &at, &res->message))
            runFold(word == QLatin1String("open"), here, at, context, res);
        return true;
    }

    const bool lists = word == QLatin1String("ls");
    if (lists)                      // ls -l, from habit: it is long already
        while (typed.startsWith(QLatin1Char('-')))
            typed = typed.section(QLatin1Char(' '), 1).trimmed();
    Dir to = here;
    if (!lists && typed == QLatin1String("-"))
    {
        to = m_dirBefore;
        if (!m_hasDirBefore || !dirNow(&to))
        {
            res->message = tr("There is nowhere to go back to yet.");
            return true;
        }
    }
    else if (!lists && (typed.isEmpty() || typed == QLatin1String("~")))
    {
        // Home: the main cue list of the production it is in, else of the
        // current one.
        to = Dir();
        to.production = here.production != invalidId() ? here.production : m_st->currentProduction();
        if (m_st->production(to.production) == nullptr && !m_st->productions().isEmpty())
            to.production = m_st->productions().first().id;
        to.list = m_st->mainList(to.production);
        if (m_st->cueList(to.list) == nullptr)
        {
            to.list = invalidId();
            if (to.isTop())
            {
                res->message = tr("There is no production yet: production \"name\" makes one.");
                return true;
            }
        }
    }
    else if (!findDir(typed, here, &to, &res->message))
        return true;

    res->ok = true;
    if (lists)
    {
        res->help = listing(to, context);
        res->message = QStringLiteral("%1: %2").arg(path(to), dirWords(to));
        return true;
    }
    leftFor(here, to);
    res->context = contextAt(to);
    res->context.recentPalettes = context.recentPalettes;
    res->keepSelection = false;
    res->wentTo = true;
    // Out of its cue list by a name alone: all of the path, as the prompt may
    // read the same (a list called as a layer is).
    const bool away = here.list != invalidId() && to.list != here.list && !typed.isEmpty() && typed != QLatin1String("~")
                      && typed != QLatin1String("-") && !typed.startsWith(QLatin1Char('/')) && !typed.startsWith(QLatin1Char('.'));
    res->message = to.isTop() ? QStringLiteral("/: %1").arg(dirWords(to))
                              : QStringLiteral("%1: %2").arg(away ? path(to) : dirName(to), dirWords(to));
    return true;
}

QString ShowTreeCommand::belowWords(const Dir &dir) const
{
    if (dir.layers.count() == 1)
    {
        // A child layer's row is under its parent's.
        const Cue *c = m_st->cue(dir.layers.first().first);
        const auto in = [&dir](const Layer &l) { return l.parent == dir.layers.first().second; };
        const int n = c == nullptr ? 0 : int(std::count_if(c->layers.begin(), c->layers.end(), in));
        return n == 0 ? QString() : counted(n, tr("1 child layer"), tr("%1 child layers"));
    }
    if (!dir.layers.isEmpty())
        return QString();
    if (dir.cues.count() == 1)
    {
        // Its own layers and those carried in (grey), its sub-cues and hits.
        ResolvedCue cue;
        const Cue *c = m_st->cue(dir.cues.first());
        if (c == nullptr)
            return QString();
        int carried = 0;
        if (m_st->resolvedCue(c->id, &cue))
            carried = int(std::count_if(cue.layers.begin(), cue.layers.end(), [](const ResolvedLayer &l) { return !l.own; }));
        const bool more = m_st->cueList(m_st->subCueList(c->id)) != nullptr || !m_st->hitsAt(HitScope::Cue, c->id).isEmpty();
        if (c->layers.isEmpty() && carried == 0 && !more)
            return QString();
        QString say = dirWords(dir);
        if (carried > 0)
            say += QStringLiteral(" · ") + tr("%1 carried in").arg(carried);
        return say;
    }
    return dir.cues.isEmpty() && dirsIn(dir).isEmpty() && rowsIn(dir).isEmpty() ? QString() : dirWords(dir);
}

void ShowTreeCommand::runFold(bool open, const Dir &here, Dir to, const Context &context, Result *res)
{
    // A layer with nothing under it is closed with the cue it is in, as ←
    // does in the tree.
    if (!open && !to.layers.isEmpty() && belowWords(to).isEmpty())
        to.layers.clear();
    const QString below = belowWords(to);
    const QString name = to.isTop() ? QStringLiteral("/") : dirName(to);
    res->ok = true;
    res->fold = open ? Result::Opened : Result::Closed;
    res->foldAt = to;
    if (below.isEmpty())
    {
        res->message = tr("%1 has nothing below it.").arg(name);
        res->fold = Result::AsItIs;
    }
    else
        res->message = open ? tr("opened %1: %2").arg(name, below) : tr("closed %1").arg(name);
    // Opened: the line goes there, as into a folder. Closed: only from
    // inside it, where what was selected is out of sight now.
    bool in = to == here;
    for (Dir up = here; !in && !up.isTop(); in = up == to)
        up = dirAbove(up);
    // A hit and a sub-cue have their rows under their cue's.
    for (quint32 id = here.cues.isEmpty() ? invalidId() : here.cues.first(); !in && !to.cues.isEmpty() && id != invalidId();
         in = to.cues.contains(id))
    {
        const CueList *l = m_st->listOfCue(id);
        quint32 at = invalidId();
        if (l != nullptr && l->looks)
            id = m_st->hitScope(id, &at) == HitScope::Cue ? at : invalidId();
        else
            id = l != nullptr && l->isSubCues() ? l->subOf : invalidId();
    }
    if (to == here || (!open && !in))
        return;
    leftFor(here, to);
    res->context = contextAt(to);
    res->context.recentPalettes = context.recentPalettes;
    res->keepSelection = false;
    res->wentTo = true;
}

QString ShowTreeCommand::pathFix(const QString &line, const Context &context) const
{
    QString word, fix;
    const int start = pathStart(line, &word);
    Dir dir;
    if (start < 0 || word == QLatin1String("pwd") || findDir(line.mid(start), dirOf(context), &dir, nullptr, &fix) || fix.isEmpty())
        return QString();
    return QStringLiteral("%1 %2").arg(word, fix);
}

/****************************************************************************
 * Tab
 ****************************************************************************/

QString ShowTreeCommand::pathTyped(const QString &path, const Dir &from) const
{
    // One space or none around a '/', none at the end; a place typed whole
    // with a space after it ("Set 1 ") goes on inside it.
    QString text;
    for (const QChar c : path)
    {
        if (c == QLatin1Char(' ') && (text.isEmpty() || text.endsWith(QLatin1Char('/'))))
            continue;
        if (c == QLatin1Char('/'))
            while (text.endsWith(QLatin1Char(' ')))
                text.chop(1);
        text += c;
    }
    if (!text.endsWith(QLatin1Char(' ')))
        return text;
    Dir dir;
    if (text.count(QLatin1Char('"')) % 2 == 0 && findDir(text, from, &dir, nullptr) && !dirsIn(dir).isEmpty())
        return text.trimmed() + QLatin1Char('/');
    return text;
}

QList<ShowTreeCommand::PathName> ShowTreeCommand::pathsFrom(const QString &typed, const Dir &from, bool everyCue) const
{
    QList<PathName> out;
    QSet<quint32> cues;                     // those there, and their numbers
    QHash<quint32, QHash<quint32, QString>> numbers;
    auto nameOf = [&](const Dir &d) {
        const CueList *l = d.layers.isEmpty() && d.cues.count() == 1 ? m_st->listOfCue(d.cues.first()) : nullptr;
        if (l == nullptr || l->looks)
            return dirName(d);
        QHash<quint32, QString> &of = numbers[l->id];
        if (of.isEmpty())
        {
            const QStringList all = fullNumbers(*l);
            for (int i = 0; i < all.count(); ++i)
                of.insert(l->cues.at(i).id, all.at(i));
        }
        return of.value(d.cues.first());
    };
    auto add = [&](const QString &before, const Dir &d) {
        // Whole, and with a '/' after it where there is more inside, as a
        // shell completes a folder.
        if (d.layers.isEmpty() && d.cues.count() == 1)
        {
            if (cues.contains(d.cues.first()))
                return;
            cues.insert(d.cues.first());
        }
        else if (std::any_of(out.cbegin(), out.cend(), [&d](const PathName &p) { return p.dir == d; }))
            return;
        PathName p;
        p.last = nameOf(d);
        p.name = before + p.last;
        p.dir = d;
        p.more = !dirsIn(d).isEmpty();
        out << p;
    };
    // Any cue of a list by its whole number: once that or its name is begun,
    // or clicked.
    auto cuesOf = [&](const QString &before, const QString &begun, const Dir &in) {
        if (in.list == invalidId() || m_st->isLooks(in.list) || !(everyCue || !begun.isEmpty()))
            return;
        for (const Dir &d : rowsIn(Dir { in.production, in.list }, true))
            add(before, d);
    };
    // After a '/': what is in there. (Not one inside a name: AC/DC.)
    for (int slash = int(typed.lastIndexOf(QLatin1Char('/'))); slash >= 0;
         slash = slash == 0 ? -1 : int(typed.lastIndexOf(QLatin1Char('/'), slash - 1)))
    {
        const QString before = typed.left(slash + 1);
        Dir dir;
        if (!findDir(before, from, &dir, nullptr))
            continue;
        for (const Dir &d : dirsIn(dir) + rowsIn(dir))
            add(before, d);
        if (dir.song.isEmpty() && dir.cues.isEmpty())
            cuesOf(before, typed.mid(slash + 1), dir);
        return out;
    }
    // The places: what is in here, then beside it (the ones after it first,
    // itself last), then beside the one above.
    auto beside = [&](const QList<Dir> &all, const Dir &d) {
        const int at = int(all.indexOf(d));
        for (int i = 1; i <= all.count(); ++i)
            add(QString(), all.at((at + i) % all.count()));
    };
    for (const Dir &d : dirsIn(from))
        add(QString(), d);
    for (Dir d = from; !d.isTop(); d = dirAbove(d))
        beside(dirsIn(dirAbove(d)), d);
    // The rows, the same way: a cue's layers, its song's cues.
    for (const Dir &d : rowsIn(from))
        add(QString(), d);
    for (Dir d = from; !d.isTop(); d = dirAbove(d))
        beside(rowsIn(dirAbove(d)), d);
    Dir read;                               // where a number is read
    read.list = listOfNumbers(contextAt(from));
    m_st->cueList(read.list, &read.production);
    cuesOf(QString(), typed, read);
    if (!from.isTop())
    {
        PathName up;
        up.name = QStringLiteral("..");
        up.dir = dirAbove(from);
        up.above = true;
        out << up;
        if (!up.dir.isTop())
        {
            up.name = QStringLiteral("/");
            up.dir = Dir();
            out << up;
        }
    }
    // The rest of the show, once something is typed to find it by.
    if (!typed.isEmpty())
        for (const Dir &d : everyDir(this))
            add(path(dirAbove(d)) + (dirAbove(d).isTop() ? QString() : QStringLiteral("/")), d);
    return out;
}

/****************************************************************************
 * A cue's number, in a song
 ****************************************************************************/

/** @a number's part @a level as a number (none: 0). */
static qlonglong partOf(const QString &number, int level)
{
    return number.section(QLatin1Char('.'), level, level).toLongLong();
}

static int partsOf(const QString &number)
{
    return int(number.count(QLatin1Char('.'))) + 1;
}

int ShowTreeCommand::numberParts(const CueList &list) const
{
    int three = 0, two = 0;
    for (int i = 0; i < list.cues.count(); ++i)
    {
        const int parts = partsOf(m_st->cueNumber(list, i));
        three += parts >= 3 ? 1 : 0;
        two += parts >= 2 ? 1 : 0;
    }
    const int all = int(list.cues.count());
    return three > 0 && three * 2 >= all ? 3 : two > 0 && two == all ? 2 : 1;
}

QStringList ShowTreeCommand::shortNumbers(const QString &number, const QString &song, Numbering numbering, int parts)
{
    if (song.isEmpty() || sectionKey(numbering, number) != song)
        return QStringList();
    if (numbering == Numbering::Hundreds)
    {
        const qlonglong first = partOf(number, 0) - song.toLongLong();
        if (song == QLatin1String("0"))
            return QStringList();
        const QString rest = number.mid(number.section(QLatin1Char('.'), 0, 0).length());
        return { QString::number(first) + rest };
    }
    QStringList out;
    if (numbering == Numbering::ShowPartIteration)
        for (int i = 1; i < parts && i < partsOf(number); ++i)
            out << number.section(QLatin1Char('.'), i);
    return out;
}

QStringList ShowTreeCommand::fullNumbers(const CueList &list, int only) const
{
    // 1.1 in a song of 1.0.5s: typed so in song 3 it would be 3.1.1.
    const Numbering numbering = list.looks || list.isSubCues() ? Numbering::None : m_st->listNumbering(list.id);
    const int most = numbering == Numbering::ShowPartIteration ? numberParts(list) : 0;
    const bool songs = numbering == Numbering::Hundreds && m_st->sections(list.id).count() > 1;
    QStringList out;
    for (int i = qMax(0, only); i < (only < 0 ? list.cues.count() : only + 1); ++i)
    {
        QString n = m_st->cueNumber(list, i);
        if (isCueNumber(n))
        {
            const QString first = n.section(QLatin1Char('.'), 0, 0);
            if (songs && first.toLongLong() < 100)
                n = first.rightJustified(3, QLatin1Char('0')) + n.mid(first.length());
            while (partsOf(n) < most)
                n += QStringLiteral(".0");
        }
        out << n;
    }
    return out;
}

QString ShowTreeCommand::fullNumber(const CueList &list, int index) const
{
    return index < 0 ? QString() : fullNumbers(list, index).value(0);
}

QString ShowTreeCommand::numberHere(const QString &typed, const CueList &list, const Context &context, QString *why,
                                    bool making, quint32 like) const
{
    if (isSubCueCode(typed))
    {
        // Its cue read as any other, there already: 0.2.S1 in song 1 is 1.0.2.S1.
        const QString cue = cueOfSubCue(typed);
        const QString there = numberHere(cue, list, context, why, false, like);
        return there.isEmpty() ? there : there + typed.mid(cue.length()).toUpper();
    }
    const Dir dir = dirOf(context).place();
    const CueList *main = mainOf(m_st, &list);
    if (dir.song.isEmpty() || main == nullptr || main->id != dir.list || !isCueNumber(typed))
        return typed;
    const Numbering numbering = m_st->listNumbering(main->id);
    const QString first = typed.section(QLatin1Char('.'), 0, 0);
    auto fail = [&](const QString &say) {
        if (why != nullptr)
            *why = say;
        return QString();
    };
    // Not in this song, though the number typed is one: its own whole number
    // goes to it.
    auto elsewhere = [&](const QString &make) -> QString {
        const int at = indexOfNumber(*main, typed);
        if (at < 0)
            return QString();
        const QString whole = fullNumber(*main, at);
        Section other;
        const QString there = m_st->sectionOfCue(main->cues.at(at).id, &other) ? sectionTitle(other) : main->name;
        return make.isEmpty() || !making
                   ? tr("%1 is not in %2 but in %3. Its whole number goes to it: %4.").arg(typed, dirName(dir), there, whole)
                   : tr("%1 is not in %2 but in %3. Type %4 for that one, or %5 for a new one here.")
                         .arg(typed, dirName(dir), there, whole, make);
    };

    if (numbering == Numbering::Hundreds)
    {
        // 5 in song 200 is 205; 005 is the one of song 0.
        if (dir.song == QLatin1String("0") || first.length() > 2)
            return typed;
        const QString own = QString::number(dir.song.toLongLong() + first.toLongLong()) + typed.mid(first.length());
        if (indexOfNumber(*main, own) >= 0)
            return own;
        const QString no = elsewhere(own);
        return !no.isEmpty() ? fail(no) : making ? own : typed;
    }
    if (numbering != Numbering::ShowPartIteration)
        return typed;

    const int most = numberParts(*main), given = partsOf(typed);
    if (given >= most)
        return typed;
    Section likes;
    const int likeAt = main->indexOf(like);
    const bool ofPart = given == 1 && most == 3 && likeAt >= 0 && m_st->sectionOfCue(like, &likes)
                        && sectionId(likes) == dir.song;
    const qlonglong part = ofPart ? partOf(m_st->cueNumber(*main, likeAt), 1) : 0;
    QStringList fits, other, parts;
    for (int i = 0; i < main->cues.count(); ++i)
    {
        const QString n = m_st->cueNumber(*main, i);
        if (sectionKey(numbering, n) != dir.song || partsOf(n) > most)
            continue;
        if (most == 3 && !parts.contains(QString::number(partOf(n, 1))))
            parts << QString::number(partOf(n, 1));
        bool same = compareCueNumbers(n, typed) == 0;           // "1.1", with a 1.1.1 too
        if (!same)
        {
            same = true;
            for (int k = 0; k < given; ++k)
                same = same && partOf(n, most - given + k) == partOf(typed, k);
        }
        if (same)
            (ofPart && partOf(n, 1) != part ? other : fits) << fullNumber(*main, i);
    }
    if (fits.count() == 1)
        return fits.first();
    if (fits.count() > 1)
    {
        QStringList ways;
        for (const QString &n : std::as_const(fits))
            ways << n.section(QLatin1Char('.'), 1);
        return fail(tr("%1 could be %2 in %3: type %4.").arg(typed, fits.join(tr(" or ")), dirName(dir), ways.join(tr(" or "))));
    }
    const QString own = given == most - 1 ? dir.song + QLatin1Char('.') + typed
                        : ofPart || parts.count() == 1
                            ? QStringLiteral("%1.%2.%3").arg(dir.song, ofPart ? QString::number(part) : parts.first(), typed)
                            : QString();
    if (!other.isEmpty() && !making)
        return fail(tr("%1 is %2, of another part than %3: type %4.")
                        .arg(typed, other.first(), m_st->cueNumber(*main, likeAt), other.first().section(QLatin1Char('.'), 1)));
    const QString no = elsewhere(own);
    if (!no.isEmpty())
        return fail(no);
    if (!making)
        return typed;
    if (own.isEmpty())
        return fail(tr("%1 has the parts %2: which is %3 in? Type %4.").arg(dirName(dir), parts.join(QStringLiteral(", ")), typed,
                                                                         QStringLiteral("%1.%2").arg(parts.first(), typed)));
    return own;
}
