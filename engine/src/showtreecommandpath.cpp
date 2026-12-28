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

/* Where the command line is: a production, a cue list and a song, as the
   folders of a path ("/Fall/Set 1/Thriller"), and `cd`, `ls` and `pwd`,
   which go there, list and say it.

   The place is the tree's selection, never something beside it: cd selects
   the row, a click in the tree moves the line. So what the prompt shows is
   always where a line acts, a `delete 3` above all.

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
    quint32 cue = context.cue;
    const CueList *list = m_st->listOfCue(cue);
    if (list == nullptr)
    {
        cue = invalidId();
        list = m_st->cueList(context.list);
    }
    if (list != nullptr && list->looks && cue != invalidId())
    {
        // A hit is where it fires: its cue's song, its song, its list.
        quint32 at = invalidId();
        QString song;
        const HitScope scope = m_st->hitScope(cue, &at, &song);
        if (scope == HitScope::Global)
            return dir;
        const CueList *of = scope == HitScope::Cue ? m_st->listOfCue(at)
                            : scope == HitScope::Production ? nullptr : m_st->cueList(at);
        cue = of != nullptr && scope == HitScope::Cue ? at : invalidId();
        if (of != nullptr && scope == HitScope::Section)
        {
            m_st->cueList(of->id, &dir.production);
            dir.list = of->id;
            dir.song = song;
            return dir;
        }
        if (of != nullptr)
            list = of;
    }
    if (list != nullptr && list->isSubCues())
        cue = list->subOf;
    list = mainOf(m_st, list);
    if (list == nullptr)
    {
        if (m_st->production(context.production) != nullptr)
            dir.production = context.production;
        return dir;
    }
    m_st->cueList(list->id, &dir.production);
    dir.list = list->id;
    Section song;
    if (cue != invalidId() ? m_st->sectionOfCue(cue, &song) : false)
        dir.song = sectionId(song);
    else if (cue == invalidId() && !context.section.isEmpty())
    {
        dir.song = context.section;
        if (!sectionOf(dir, &song))
            dir.song.clear();
    }
    return dir;
}

Dir ShowTreeCommand::dirAbove(const Dir &dir)
{
    Dir up = dir;
    if (!up.song.isEmpty())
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

/** Everywhere there is, from the top down. */
static QList<Dir> everyDir(const ShowTreeCommand *cmd)
{
    QList<Dir> out = cmd->dirsIn(Dir());
    for (int i = 0; i < out.count(); ++i)
        out += cmd->dirsIn(out.at(i));
    return out;
}

QStringList ShowTreeCommand::dirNames(const Dir &dir) const
{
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
    if (dir.song.isEmpty())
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

bool ShowTreeCommand::findDir(const QString &path, const Dir &from, Dir *dir, QString *why, QString *fix) const
{
    const std::function<QStringList(const Dir &)> names = [this](const Dir &d) { return dirNames(d); };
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
        QList<Dir> found = namedAt(text, i, dirsIn(at), names, &end);
        for (Dir up = at; wander && found.isEmpty() && !up.isTop(); )
        {
            up = dirAbove(up);
            found = namedAt(text, i, dirsIn(up), names, &end);
        }
        if (wander && found.isEmpty())
            found = namedAt(text, i, everyDir(this), names, &end);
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
            if (ways.count() > 1)
                say = tr("There are %1 called “%2”: type %3.").arg(ways.count()).arg(name, ways.join(tr(" or ")));
            else
                say = tr("There are %1 called “%2” there: click the one you mean, or give one another name.")
                          .arg(found.count()).arg(name);
        }
        else
        {
            const Dir in = at;
            say = in.isTop() ? tr("Nothing is called “%1”. ls lists what there is.").arg(name)
                             : tr("Nothing in %1 is called “%2”. ls lists what there is.").arg(this->path(in), name);
            if (fix != nullptr)
            {
                // What it begins, or is a slip of: here first, then further up,
                // then anywhere.
                QList<QList<Dir>> places { dirsIn(in) };
                for (Dir up = in; !up.isTop(); )
                {
                    up = dirAbove(up);
                    places << dirsIn(up);
                }
                places << everyDir(this);
                const QString typed = name.toLower();
                const int slips = typed.length() >= 8 ? 2 : 1;
                QList<Dir> close;
                for (const QList<Dir> &place : std::as_const(places))
                {
                    if (!close.isEmpty() || typed.length() < 2)
                        break;
                    for (const Dir &d : place)
                        for (const QString &n : dirNames(d))
                            if (!close.contains(d)
                                && (n.toLower().startsWith(typed)
                                    || (typed.length() >= 3 && typoDistance(typed, n.toLower()) <= slips)))
                                close << d;
                }
                if (close.count() == 1)
                {
                    // Its name alone where that finds it, else the whole path.
                    Dir back;
                    const QString shortly = text.left(i) + dirName(close.first()) + text.mid(i + int(name.length()));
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
 * cd, ls, pwd
 ****************************************************************************/

int ShowTreeCommand::pathStart(const QString &line, QString *word)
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
    for (const char *w : { "cd", "ls", "pwd" })
    {
        const int n = int(qstrlen(w));
        if (rest.left(n).compare(QLatin1String(w), Qt::CaseInsensitive) != 0)
            continue;
        // `cd..` and `cd/`, as typed in a hurry.
        const QString after = rest.mid(n);
        if (after.isEmpty() || after.startsWith(QLatin1Char(' ')) || after.startsWith(QLatin1Char('/'))
            || after.startsWith(QLatin1String("..")))
        {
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
        out += row + (reach ? link(QStringLiteral("cue ") + fullNumber(*list, i), number)
                            : QStringLiteral("<code>%1</code>").arg(number.toHtmlEscaped()));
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

    const bool lists = word == QLatin1String("ls");
    if (lists)                      // ls -l, from habit: it is long already
        while (typed.startsWith(QLatin1Char('-')))
            typed = typed.section(QLatin1Char(' '), 1).trimmed();
    Dir to = here;
    if (!lists && typed == QLatin1String("-"))
    {
        if (!m_hasDirBefore || !(m_dirBefore.isTop() || everyDir(this).contains(m_dirBefore)))
        {
            res->message = tr("There is nowhere to go back to yet.");
            return true;
        }
        to = m_dirBefore;
    }
    else if (!lists && (typed.isEmpty() || typed == QLatin1String("~")))
    {
        // Home: the main cue list of the production it is in, else of the
        // current one.
        to.production = !here.isTop() ? here.production : m_st->currentProduction();
        if (m_st->production(to.production) == nullptr && !m_st->productions().isEmpty())
            to.production = m_st->productions().first().id;
        to.list = m_st->mainList(to.production);
        to.song.clear();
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
    {
        // cd 1.0.5, cd H2: a cue is not a place, and has its own word.
        if (isCueNumber(typed) && (typed.contains(QLatin1Char('.')) || dirsIn(Dir { here.production, here.list, QString() }).isEmpty()))
            res->message = tr("%1 is a cue's number: cue %1 goes to it.").arg(typed);
        else if (ShowTreeController::isHitCode(typed))
            res->message = tr("%1 is a hit's number: hit %1 goes to it.").arg(typed);
        return true;
    }

    res->ok = true;
    if (lists)
    {
        res->help = listing(to, context);
        res->message = QStringLiteral("%1: %2").arg(path(to), dirWords(to));
        return true;
    }
    leftFor(here, to);
    Context &ctx = res->context;
    ctx.production = to.production;
    ctx.list = to.list;
    ctx.section = to.song;
    ctx.top = to.isTop();
    ctx.cue = ctx.layer = invalidId();
    ctx.cues.clear();
    ctx.layers.clear();
    res->keepSelection = false;
    res->wentTo = true;
    res->message = to.isTop() ? QStringLiteral("/: %1").arg(dirWords(to))
                              : QStringLiteral("%1: %2").arg(dirName(to), dirWords(to));
    return true;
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

QList<ShowTreeCommand::PathName> ShowTreeCommand::pathsFrom(const QString &typed, const Dir &from) const
{
    QList<PathName> out;
    auto add = [&](const QString &before, const Dir &d) {
        // Whole, and with a '/' after it where there is more inside, as a
        // shell completes a folder.
        for (const PathName &p : std::as_const(out))
            if (p.dir == d)
                return;
        PathName p;
        p.name = before + dirName(d);
        p.dir = d;
        p.more = !dirsIn(d).isEmpty();
        out << p;
    };
    // After a '/': what is in there. (Not one inside a name: AC/DC.)
    for (int slash = int(typed.lastIndexOf(QLatin1Char('/'))); slash >= 0;
         slash = slash == 0 ? -1 : int(typed.lastIndexOf(QLatin1Char('/'), slash - 1)))
    {
        const QString before = typed.left(slash + 1);
        Dir dir;
        if (!findDir(before, from, &dir, nullptr))
            continue;
        for (const Dir &d : dirsIn(dir))
            add(before, d);
        return out;
    }
    // What is in here, then beside it (the ones after it first, itself last),
    // then beside the one above.
    for (const Dir &d : dirsIn(from))
        add(QString(), d);
    for (Dir d = from; !d.isTop(); )
    {
        const Dir up = dirAbove(d);
        const QList<Dir> beside = dirsIn(up);
        const int at = int(beside.indexOf(d));
        for (int i = 1; i <= beside.count(); ++i)
            add(QString(), beside.at((at + i) % beside.count()));
        d = up;
    }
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

QString ShowTreeCommand::fullNumber(const CueList &list, int index) const
{
    // 1.1 in a song of 1.0.5s: typed so in song 3 it would be 3.1.1.
    QString n = m_st->cueNumber(list, index);
    const Numbering numbering = m_st->listNumbering(list.id);
    if (list.looks || list.isSubCues() || !isCueNumber(n))
        return n;
    if (numbering == Numbering::Hundreds && partOf(n, 0) < 100 && m_st->sections(list.id).count() > 1)
        return n.section(QLatin1Char('.'), 0, 0).rightJustified(3, QLatin1Char('0'))
               + n.mid(n.section(QLatin1Char('.'), 0, 0).length());
    if (numbering == Numbering::ShowPartIteration)
        for (const int most = numberParts(list); partsOf(n) < most; )
            n += QStringLiteral(".0");
    return n;
}

QString ShowTreeCommand::numberHere(const QString &typed, const CueList &list, const Context &context, QString *why,
                                    bool making, quint32 like) const
{
    const Dir dir = dirOf(context);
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
