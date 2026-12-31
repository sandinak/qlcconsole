/*
  Q Light Controller Plus
  showtreecommandput.cpp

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

/* Cues put in between others: `copy 1.2.1 thru 1.2.2 after 1.3.1`, `dup`,
   `paste`, `move … before|after …`. Read into a Put, and done -- with no
   question where there are numbers free, else asking whether the cues after
   make room (y, `anyway`) or the new ones take point numbers (n, `points`). */

#include <QRegularExpression>
#include <QCoreApplication>

#include "showtreecommand.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

QString ShowTreeCommand::runOf(const QStringList &numbers)
{
    if (numbers.count() > 3)
        return tr("%1 thru %2").arg(numbers.first(), numbers.last());
    if (numbers.count() < 2)
        return numbers.join(QString());
    return tr("%1 and %2").arg(numbers.mid(0, numbers.count() - 1).join(QStringLiteral(", ")), numbers.last());
}

QString ShowTreeCommand::changesOf(const QList<ShowTreeController::Renumbered> &others, bool done)
{
    if (others.count() > 3)
        return (done ? tr("%1 thru %2 are now %3 thru %4 (%5 cues)") : tr("%1 thru %2 become %3 thru %4 (%5 cues)"))
                   .arg(others.first().from, others.last().from, others.first().to, others.last().to)
                   .arg(others.count());
    QStringList parts;
    for (const ShowTreeController::Renumbered &r : others)
        parts << (done ? tr("%1 is now %2") : tr("%1 becomes %2")).arg(r.from, r.to);
    return parts.join(QStringLiteral(", "));
}

/** The words `cue`, `cues` before what they say. */
static QString withoutCue(const QString &text)
{
    const QString first = text.section(QLatin1Char(' '), 0, 0).toLower();
    return first == QLatin1String("cue") || first == QLatin1String("cues") ? text.mid(first.length()).trimmed() : text;
}

QString ShowTreeCommand::namesAsNumbers(const QString &text, const Context &ctx) const
{
    static const QRegularExpression between(QStringLiteral("\\s+thru\\s+|\\s*,\\s*"), QRegularExpression::CaseInsensitiveOption);
    const CueList *here = m_st->cueList(listOfNumbers(ctx));
    QString out;
    int from = 0;
    bool named = false, all = true;
    auto part = [&](const QString &typed) {
        const QString name = withoutCue(typed.trimmed());
        if (name.isEmpty() || readsAsCues(name))
        {
            all = all && !name.isEmpty();
            out += name;
            return;
        }
        Dir place;
        bool nothing = false;
        // One of this list: a number says nothing of another's.
        const bool is = placeCalled(name, ctx, &place, &nothing).isEmpty() && place.cues.count() == 1 && place.layers.isEmpty()
                        && here != nullptr && here->indexOf(place.cues.first()) >= 0;
        all = all && is;
        named = true;
        if (is)
            out += numbersOf(*here, place.cues);
    };
    QRegularExpressionMatchIterator it = between.globalMatch(text);
    while (it.hasNext() && all)
    {
        const QRegularExpressionMatch m = it.next();
        part(text.mid(from, m.capturedStart() - from));
        out += m.captured();
        from = int(m.capturedEnd());
    }
    if (all)
        part(text.mid(from));
    return all && named ? out : QString();
}

QList<quint32> ShowTreeCommand::putCuesNamed(const QString &verb, QString text, const QString &where,
                                             const CueList *list, const Context &ctx,
                                             const std::function<bool(const QString &)> &isLights, QString *why) const
{
    const bool move = verb == QLatin1String("move");
    // The cues of a song, named so that the line can be typed.
    auto songsCues = [&](const Dir &song) {
        const CueList *l = m_st->cueList(song.list);
        Section s;
        if (l == nullptr || !sectionOf(song, &s) || s.first < 0)
            return QStringLiteral("1.0.1");
        QList<quint32> cues;
        for (int i = s.first; i <= s.last && i < l->cues.count(); ++i)
            cues << l->cues.at(i).id;
        return numbersOf(*l, cues);
    };
    auto layerGoes = [&](const QString &layer) {
        const QString to = where.section(QLatin1Char(' '), 1);
        return move ? tr("A layer goes in a cue: move layer %1 to %2.").arg(layer, to)
                    : tr("A layer goes in a cue, not %1 one: copy layer %2 to %3.")
                          .arg(where.section(QLatin1Char(' '), 0, 0), layer, to);
    };

    if (withoutCue(text).isEmpty())
    {
        // What is selected: what the prompt ends in.
        if (verb == QLatin1String("copy") && !selectedLayers(ctx).isEmpty())
        {
            const CueList *l = m_st->listOfCue(ctx.cue);
            *why = tr("A layer is selected, and it goes in a cue: copy to %1. For its cue: copy %2 %3.")
                       .arg(where.section(QLatin1Char(' '), 1), l == nullptr ? QStringLiteral("1.0.1") : numbersOf(*l, { ctx.cue }),
                            where);
            return {};
        }
        const QList<quint32> cues = m_st->cuesToCopy(selectedCues(ctx));
        if (!cues.isEmpty())
            return cues;
        const Dir at = dirOf(ctx).place();
        *why = at.song.isEmpty() ? tr("Select a cue first, or name it: %1 1.0.2 %2.").arg(verb, where)
                                 : tr("Select its cues first, or name them: %1 %2 %3.").arg(verb, songsCues(at), where);
        return {};
    }

    const QString kind = text.section(QLatin1Char(' '), 0, 0).toLower();
    if (kind == QLatin1String("hit") && readsAsCues(text.mid(3).trimmed()))
        text = text.mid(3).trimmed();
    // 1.2.1- and no more: cueRange() says what thru goes between.
    const QString bare = dashAsThru(withoutCue(text), true);
    if (readsAsCues(bare))
    {
        QList<quint32> cues;
        *why = cueRange(verb, bare, list, ctx, &cues);
        return why->isEmpty() ? cues : QList<quint32>();
    }
    if (kind == QLatin1String("layer"))
    {
        *why = layerGoes(text.mid(5).trimmed());
        return {};
    }
    if (kind == QLatin1String("times"))
    {
        *why = tr("Times go onto cues there are: copy times %1 to %2.").arg(text.mid(5).trimmed(), where.section(QLatin1Char(' '), 1))
                   .simplified();
        return {};
    }

    // By its name, or a path to it.
    Dir place;
    bool nothing = false;
    const QString no = placeCalled(text, ctx, &place, &nothing);
    if (no.isEmpty() && !place.cues.isEmpty() && place.layers.isEmpty())
        return place.cues;
    const QString numbers = namesAsNumbers(text, ctx);
    if (!numbers.isEmpty())
    {
        QList<quint32> cues;
        *why = cueRange(verb, numbers, list, ctx, &cues);
        return why->isEmpty() ? cues : QList<quint32>();
    }
    if (isLights(text) || !place.layers.isEmpty())
        *why = layerGoes(text);
    else if (!no.isEmpty())
        *why = nothing ? tr("No cue is called “%1”: %2 1.0.2 %3.").arg(text, verb, where) : no;
    else if (!place.song.isEmpty())
        *why = tr("%1 is a song. Its cues: %2 %3 %4.").arg(dirName(place), verb, songsCues(place), where)
               + (move ? QString() : QLatin1Char(' ') + tr("The song: copy song %1 to \"New Name\".").arg(dirName(place)));
    else if (place.list != invalidId())
        *why = tr("%1 is a cue list: copy list %1 to \"New Name\". For some of its cues: select them, copy, then paste %2 here.")
                   .arg(dirName(place), where);
    else
        *why = tr("%1 is a production: copy production %1 to \"New Name\".").arg(dirName(place));
    return {};
}

bool ShowTreeCommand::readPutAt(const QString &text, const CueList *list, const Context &ctx, Put *put, QString *why) const
{
    // One cue goes onto what is there, or makes it: readOnto()'s.
    const int to = wordPlaces(text, QStringLiteral("to")).value(0, -1);
    const CueList *main = list == nullptr ? nullptr : list->isSubCues() ? m_st->listOfCue(list->subOf) : list;
    const QString there = to < 0 ? QString() : withoutCue(text.mid(to + 2).trimmed());
    if (main == nullptr || main->looks || !isCueNumber(there))
        return false;
    const QString from = withoutCue(text.left(to).trimmed());
    QList<quint32> cues;
    if (from.isEmpty() ? !selectedLayers(ctx).isEmpty() : !readsAsCues(from))
        return false;
    if (from.isEmpty())
        cues = m_st->cuesToCopy(selectedCues(ctx));
    else if (!cueRange(put->verb, from, list, ctx, &cues).isEmpty())
        return false;
    if (cues.count() < 2 || std::any_of(cues.begin(), cues.end(), [this](quint32 id) { return m_st->isLook(id); }))
        return false;
    const QString first = numberHere(there, *main, ctx, nullptr, true);
    if (first.isEmpty() || indexOfNumber(*main, first) >= 0)
        return false;

    // 1.4.1, 1.4.2…: all free, and none of the list's own between them.
    const int dot = int(first.lastIndexOf(QLatin1Char('.')));
    for (int i = 0; i < cues.count(); ++i)
        put->numbers << first.left(dot + 1) + QString::number(first.mid(dot + 1).toInt() + i);
    int next = 0;
    while (next < main->cues.count() && compareCueNumbers(m_st->cueNumber(*main, next), first) < 0)
        ++next;
    put->anchor = main->cues.value(next > 0 ? next - 1 : 0).id;
    put->after = next > 0;
    put->cues = cues;
    put->named = true;
    const QString in = next < main->cues.count() ? m_st->cueNumber(*main, next) : QString();
    if (!in.isEmpty() && compareCueNumbers(in, put->numbers.last()) <= 0)
    {
        const Cue &by = main->cues.at(next);
        *why = tr("%1 is in the way: %2 cues from %3 on would be %4. In between: %5 before %6.")
                   .arg(m_st->cueLabel(*main, next)).arg(cues.count()).arg(put->numbers.first(), runOf(put->numbers),
                        (put->verb + QLatin1Char(' ') + from).trimmed(), numbersOf(*main, { by.id }));
    }
    return true;
}

bool ShowTreeCommand::cueToGoBy(const QString &by, const QString &word, const QString &typed, const Context &ctx,
                                quint32 *anchor, QString *why) const
{
    const bool one = typed.startsWith(QLatin1String("cue +"), Qt::CaseInsensitive)
                     || typed.startsWith(QLatin1String("cue new"), Qt::CaseInsensitive);
    const QString example = typed + QLatin1Char(' ') + word, it = one ? tr("it") : tr("them");
    if (by.isEmpty())
    {
        *why = tr("%1 which cue? As %2 1.0.5.").arg(word == QLatin1String("after") ? tr("After") : tr("Before"), example);
        return false;
    }
    Dir at;
    QString no;
    bool nothing = false;
    if (!readsAsCues(by))
    {
        no = placeCalled(by, ctx, &at, &nothing);
        if (nothing)
            no = tr("No cue is called “%1”. By its number: %2 1.0.5.").arg(by, example);
    }
    else if (!cuesNumbered(by, dirOf(ctx), &at, &no) && no.isEmpty())
        no = tr("There is no cue %1 to put %2 %3.").arg(by, it, word);
    if (no.isEmpty() && (at.cues.isEmpty() || !at.layers.isEmpty()))
        no = !at.layers.isEmpty() ? tr("%1 is a layer: name the cue to put %2 %3, as %3 1.0.5.").arg(by, it, word)
             : one || typed.startsWith(QLatin1String("move"))
                 ? tr("%1 is no cue: name the one to put %2 %3, as %3 1.0.5.").arg(dirName(at), it, word)
                 : tr("%1 is no cue: copy … to %1 puts them at its end, or name a cue, %2 1.0.5.").arg(dirName(at), word);
    else if (no.isEmpty() && at.cues.count() > 1)
        no = tr("One cue to put %1 %2: %3 is %4.").arg(it, word, by).arg(at.cues.count());
    if (!no.isEmpty())
    {
        *why = no;
        return false;
    }
    *anchor = at.cues.first();
    return true;
}

QString ShowTreeCommand::takeNewCuePlace(QString *rest, const QString &verb, const Context &ctx, NewCueAt *to) const
{
    static const QStringList modes { "track", "block", "cueonly", "cue-only", "default", "base" };
    const QString text = rest->trimmed();
    int at = -1;
    QString word;
    for (const QString &w : { QStringLiteral("before"), QStringLiteral("after") })
        for (int k : wordPlaces(text, w))
            if (k > at)
            {
                at = k;
                word = w;
            }
    if (at < 0)
        return QString();
    const QString left = text.left(at).trimmed();
    const QStringList words = withoutCue(text.mid(at + word.length()).trimmed()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    // A number, a run of them, or a name; its own name and modes may follow.
    int n = 0;
    for (int k = 1; k <= words.count(); ++k)
        if (readsAsCues(words.mid(0, k).join(QLatin1Char(' '))))
            n = k;
    const bool number = n > 0, quoted = left.startsWith(QLatin1Char('"'));
    if (!number)
        for (n = int(words.count()); n > 0 && modes.contains(words.at(n - 1).toLower()); )
            --n;
    const QString by = words.mid(0, n).join(QLatin1Char(' ')), more = words.mid(n).join(QLatin1Char(' '));
    if (!number && !quoted && !words.isEmpty())
    {
        // cue + After Party, cue + Lights before Dinner: a name, unless a
        // cue or another place here has it.
        Dir place;
        bool nothing = false;
        if (by.isEmpty() || (!placeCalled(by, ctx, &place, &nothing).isEmpty() && nothing))
            return QString();
    }
    const QString typed = (verb + QLatin1Char(' ') + left).trimmed();
    QString why;
    if (!cueToGoBy(by, word, typed, ctx, &to->anchor, &why))
        return quoted ? why : why + QLatin1Char(' ') + tr("If that is its name, use quotes: %1 \"%2\".").arg(verb, text);
    const CueList *in = m_st->listOfCue(to->anchor);
    if (in->looks)
        return tr("%1 is a hit, and a cue goes %2 a cue.").arg(cueWords(to->anchor), word);
    if (in->isSubCues())
        return tr("%1 is a sub-cue: with one selected, sub \"name\" makes the next.").arg(cueWords(to->anchor));
    if (!left.isEmpty() && std::any_of(words.begin() + n, words.end(), [](const QString &w) { return !modes.contains(w.toLower()); }))
        return notAfter(typed + QLatin1Char(' ') + word + QLatin1Char(' ') + by, more);
    to->word = word;
    *rest = (left + QLatin1Char(' ') + more).trimmed();
    return QString();
}

bool ShowTreeCommand::readPut(const QString &verb, QString text, const CueList *list, const Context &ctx,
                              const std::function<bool(const QString &)> &isLights, Put *put, QString *why) const
{
    const bool copy = verb == QLatin1String("copy"), dup = verb == QLatin1String("dup");
    const bool paste = verb == QLatin1String("paste"), move = verb == QLatin1String("move");
    if (!copy && !dup && !paste && !move)
        return false;
    text = text.trimmed();
    Put p;
    p.verb = verb;
    if (takeLast(&text, QStringLiteral("anyway")))
        p.room = Put::Make;
    else if (takeLast(&text, QStringLiteral("points")) || takeLast(&text, QStringLiteral("point")))
        p.room = Put::Points;

    int at = -1;
    QString word;
    for (const QString &w : { QStringLiteral("before"), QStringLiteral("after") })
        for (int k : wordPlaces(text, w))
            if (k > at)
            {
                at = k;
                word = w;
            }
    QString left = at < 0 ? text : text.left(at).trimmed();
    const QString right = at < 0 ? QString() : withoutCue(text.mid(at + word.length()).trimmed());
    if (at >= 0)
    {
        const QList<int> tos = wordPlaces(left, QStringLiteral("to"));
        Dir named;
        bool nothing = false;
        if (tos.isEmpty())
        {
            // copy layer After Glow: a name with the word in it.
            const bool layer = text.startsWith(QLatin1String("layer "), Qt::CaseInsensitive);
            if (isLights(layer ? text.mid(5).trimmed() : text))
                at = -1;
        }
        else if (tos.last() + 2 == left.length() && readsAsCues(right)
                 && !placeCalled(text.mid(at), ctx, &named, &nothing).isEmpty())
            left = left.left(tos.last()).trimmed();         // copy 1.2.1 to after 1.3.1
        else if (readsAsCues(right) && readsAsCues(withoutCue(left.mid(tos.last() + 2).trimmed())))
        {
            const QString from = left.left(tos.last()).trimmed(), to = left.mid(tos.last()).trimmed();
            *why = tr("to or %1, not both: %2 %3, or %2 %1 %4.").arg(word, (verb + QLatin1Char(' ') + from).trimmed(), to, right);
            return true;
        }
        else
            at = -1;                                        // copy 1.2.1 to After Party
    }
    if (at < 0 && (copy || dup) && readPutAt(text, list, ctx, &p, why))
    {
        if (why->isEmpty())
            *put = p;
        return true;
    }
    if (at < 0)
    {
        if (copy)
            return false;                                   // for paste, or `to`
        const bool to = !wordPlaces(text, QStringLiteral("to")).isEmpty() || !wordPlaces(text, QStringLiteral("from")).isEmpty();
        if (dup && to)
            return false;
        if (move)
        {
            const int k = wordPlaces(text, QStringLiteral("to")).value(0, -1);
            const QString from = withoutCue(text.left(qMax(0, k)).trimmed()), there = withoutCue(text.mid(k + 2).trimmed());
            if (k < 0 || !readsAsCues(from) || !readsAsCues(there))
                return false;
            *why = tr("move %1 before %2, or after %2. For another number: renumber %1 to %2.").arg(from, there);
            return true;
        }
        if (paste && !text.isEmpty())
        {
            *why = tr("paste puts in what was copied: paste, paste after 1.0.5, paste before 1.0.5.");
            return true;
        }
    }

    const QString where = (at < 0 ? QStringLiteral("after") : word) + QLatin1Char(' ')
                          + (right.isEmpty() ? QStringLiteral("1.0.5") : right);
    if (paste)
    {
        if (clipboard.cues.isEmpty())
        {
            if (at < 0 && !clipboard.isEmpty())
                return false;                               // layers: into the cue selected
            *why = !clipboard.layers.isEmpty() ? tr("What was copied is layers, and they go in a cue: select it, then paste.")
                   : clipboard.isEmpty()
                       ? tr("Nothing copied yet: copy 1.0.2, then paste %1.").arg(where)
                       : tr("A copied song, list, production or reusable cue is pasted in the tree (⌘V).");
            return true;
        }
        if (!left.isEmpty())
        {
            *why = tr("paste puts in what was copied. For other cues: copy %1 %2.").arg(left, where);
            return true;
        }
    }
    if (list == nullptr)
    {
        *why = tr("Select or make a cue list first: list \"name\".");
        return true;
    }
    if (at >= 0)
    {
        if (!cueToGoBy(right, word, (verb + QLatin1Char(' ') + left).trimmed(), ctx, &p.anchor, why))
            return true;
        p.after = word == QLatin1String("after");
    }

    p.named = !left.isEmpty() || at >= 0;
    if (paste)
        p.cues = clipboard.cues;
    else
        p.cues = putCuesNamed(verb, left, where, list, ctx, isLights, why);
    if (!why->isEmpty())
        return true;
    if (at < 0 && paste)
        p.anchor = ctx.cue;
    else if (at < 0)
    {
        // dup: right after them, the last in the list's order.
        const CueList *in = m_st->listOfCue(p.cues.contains(ctx.cue) ? ctx.cue : p.cues.last());
        for (quint32 id : std::as_const(p.cues))
            if (in->indexOf(id) >= 0 && (p.anchor == invalidId() || in->indexOf(id) > in->indexOf(p.anchor)))
                p.anchor = id;
    }
    if (m_st->cue(p.anchor) == nullptr)
    {
        *why = tr("Select a cue first, or name it: %1 after 1.0.5.").arg(verb);
        return true;
    }

    // A hit is where it fires, not between cues.
    const CueList *in = m_st->listOfCue(p.anchor);
    const int hits = int(std::count_if(p.cues.begin(), p.cues.end(), [this](quint32 id) { return m_st->isLook(id); }));
    if (at >= 0 && in->looks != (hits > 0) && !paste)
        *why = in->looks ? tr("%1 is a hit, and a cue goes %2 a cue.").arg(cueWords(p.anchor), word)
               : move    ? tr("A hit goes to a cue: copy %1 to %2, then delete the first.").arg(cueWords(p.cues.first()), right)
                         : tr("A hit goes to a cue, not %1 one: copy %2 to %3.")
                               .arg(word, m_st->hitCode(p.cues.first()).isEmpty() ? cueWords(p.cues.first())
                                                                                  : m_st->hitCode(p.cues.first()), right);
    else if (at >= 0 && hits > 0 && copy)
        *why = tr("A hit goes to a cue: copy %1 to 1.0.5.").arg(m_st->hitCode(p.cues.first()));
    else if (move && p.cues.contains(p.anchor))
        *why = tr("%1 is one of the cues to move.").arg(cueWords(p.anchor));
    else if (move && std::any_of(p.cues.begin(), p.cues.end(), [&](quint32 id) { return in->indexOf(id) < 0; }))
        *why = tr("Cues move within their own list. To another: copy them %1, then delete them here.").arg(where);
    if (why->isEmpty())
        *put = p;
    return true;
}

bool ShowTreeCommand::roomWords(const QString &head, const Context &ctx, QString *anyway, QString *points) const
{
    typedef ShowTreeController C;
    const QString line = head.trimmed(), verb = line.section(QLatin1Char(' '), 0, 0).toLower();
    const QStringList lights = targetNames();
    Put put;
    QString why;
    if (!readPut(verb, line.mid(verb.length()), m_st->cueList(listOfNumbers(ctx)), ctx,
                 [&lights](const QString &text) { return lights.contains(text, Qt::CaseInsensitive); }, &put, &why))
        return false;
    if (!why.isEmpty() || put.cues.isEmpty() || put.room != Put::Ask)
        return true;
    const C::Insertion in = put.verb == QLatin1String("move")
                                ? m_st->moveInsertion(put.cues, put.anchor, put.after, C::MakeRoom, &why)
                                : m_st->pasteInsertion(int(put.cues.count()), put.anchor, put.after, C::MakeRoom, &why);
    if (in.others.isEmpty())
        return true;                    // there is room: nothing to choose
    *anyway = changesOf(in.others, false);
    if (!in.points.isEmpty())
        *points = tr("Numbered %1; no other cue changes").arg(runOf(in.points));
    return true;
}

ShowTreeCommand::Room ShowTreeCommand::roomOf(const Put &put, const ShowTreeController::Insertion &in) const
{
    Room room;
    const CueList *list = m_st->listOfCue(put.anchor);
    const bool one = put.cues.count() == 1;
    // What they get: "the copy is 1.3.2", "1.0.2 becomes 1.0.3".
    auto they = [&](const QStringList &numbers) {
        if (put.verb == QLatin1String("move"))
        {
            QStringList from;
            for (const Cue &c : list->cues)
                if (put.cues.contains(c.id))
                    from << m_st->cueNumber(*list, list->indexOf(c.id));
            return (one ? tr("%1 becomes %2") : tr("%1 become %2")).arg(runOf(from), runOf(numbers));
        }
        return (one ? tr("the copy is %1") : tr("the copies are %1")).arg(runOf(numbers));
    };
    const QString by = numbersOf(*list, { put.anchor });
    room.question = put.verb == QLatin1String("move") ? tr("Give other cues new numbers?")
                                                      : (put.after ? tr("Make room after %1?") : tr("Make room before %1?")).arg(by);
    room.make = tr("%1, and %2.").arg(changesOf(in.others, false), they(in.numbers));
    if (!in.points.isEmpty())
        room.points = tr("%1, and no other cue changes.").arg(they(in.points));
    return room;
}

QString ShowTreeCommand::roomQuestion(const Put &put, const ShowTreeController::Insertion &in) const
{
    const Room room = roomOf(put, in);
    return tr("%1 y: %2").arg(room.question, room.make) + QLatin1Char(' ')
           + (room.points.isEmpty() ? tr("No other number fits.") : tr("n: %1").arg(room.points))
           + (m_showControlListens && m_showControlListens()
                  ? QLatin1Char(' ') + tr("Show control (OSC / MSC) is listening, and fires cues by number.") : QString());
}

bool ShowTreeCommand::needsRoom(const QString &verb, const QList<quint32> &cues, quint32 anchor, Room *room) const
{
    Put put;
    put.verb = verb;
    put.cues = cues;
    put.anchor = anchor;
    if (m_st->cue(anchor) == nullptr || cues.isEmpty())
        return false;
    const ShowTreeController::Insertion in = m_st->pasteInsertion(int(cues.count()), anchor, true,
                                                                  ShowTreeController::MakeRoom);
    if (in.others.isEmpty())
        return false;
    *room = roomOf(put, in);
    return true;
}

QString ShowTreeCommand::putAt(const Put &put, const QString &from, Result *res)
{
    int songHits = 0;
    QString why;
    const QList<quint32> made = m_st->pasteCues(put.cues, put.anchor, &songHits, put.after);
    if (made.count() != put.numbers.count())
        return tr("Couldn't copy %1.").arg(from);
    // From the last: none passes another on the way.
    for (int i = int(made.count()) - 1; i >= 0; --i)
    {
        Cue cue = *m_st->cue(made.at(i));
        if (cue.number == put.numbers.at(i))
            continue;
        cue.number = put.numbers.at(i);
        if (!m_st->setCue(cue, &why))
            return why.isEmpty() ? tr("Couldn't copy %1.").arg(from) : why;
    }
    res->message = tr("copied %1 as new cues %2").arg(from, runOf(put.numbers));
    const QString left = leftBehind(put.cues, made.first());
    if (!left.isEmpty())
        res->message += QStringLiteral(" — ") + left;
    const QString note = ShowTreeController::songHitsAsListNote(songHits);
    if (!note.isEmpty())
        res->message += QStringLiteral(" — ") + note;
    res->keepSelection = true;
    return QString();
}

QString ShowTreeCommand::putIn(const Put &put, Result *res, Context *ctx)
{
    typedef ShowTreeController C;
    const bool move = put.verb == QLatin1String("move");
    const C::InsertNumbers how = put.room == Put::Points ? C::PointNumbers : C::MakeRoom;
    const CueList *list = m_st->listOfCue(put.anchor);
    const quint32 listId = list->id;
    const QString from = cuesWords(put.cues), by = m_st->cueLabel(*list, list->indexOf(put.anchor));
    QString why;
    if (!put.numbers.isEmpty())
        return putAt(put, from, res);
    C::Insertion in = move ? m_st->moveInsertion(put.cues, put.anchor, put.after, how, &why)
                           : m_st->pasteInsertion(int(put.cues.count()), put.anchor, put.after, how, &why);
    if (in.numbers.isEmpty())
        return !why.isEmpty() ? why : move ? tr("They are there already.") : tr("Couldn't copy %1.").arg(from);
    if (!in.others.isEmpty() && put.room == Put::Ask)
    {
        const QString question = roomQuestion(put, in);
        if (question != m_answered)
        {
            res->question = question;
            res->message = question;
            res->either = !in.points.isEmpty();
            res->keepSelection = true;
            return QString();
        }
    }

    const bool repeats = put.verb == QLatin1String("dup") && !put.named && put.cues.count() == 1
                         && m_st->copyOnlyRepeats(put.cues.first());
    int songHits = 0;
    QList<quint32> made;
    if (move)
    {
        if (!m_st->moveCues(put.cues, put.anchor, put.after, &why, how))
            return why.isEmpty() ? tr("They are there already.") : why;
        made = put.cues;
    }
    else
        made = m_st->pasteCues(put.cues, put.anchor, &songHits, put.after, how);
    if (made.isEmpty())
        return tr("Couldn't copy %1.").arg(from);

    const bool one = made.count() == 1, looks = m_st->isLook(made.first());
    const QString as = runOf(in.numbers);
    const QString place = put.after ? tr("after %1").arg(by) : tr("before %1").arg(by);
    if (looks)
        res->message = move ? tr("moved %1 %2").arg(from, place)
                       : one ? tr("duplicated as %1").arg(cueWords(made.first())) : tr("duplicated %1 hits").arg(made.count());
    else if (move)
        res->message = tr("moved %1 %2, as %3").arg(from, place, as);
    else if (put.verb == QLatin1String("dup") && !put.named)
        res->message = one ? tr("duplicated as %1").arg(cueWords(made.first()))
                           : tr("duplicated %1 cues, as %2").arg(made.count()).arg(as);
    else if (put.verb == QLatin1String("paste"))
        res->message = one ? tr("pasted as new cue %1").arg(cueWords(made.first()))
                           : tr("pasted %1 cues, as %2").arg(made.count()).arg(as);
    else
        res->message = (one ? tr("copied %1 as new cue %2 %3") : tr("copied %1 as new cues %2 %3")).arg(from, as, place);
    if (!in.others.isEmpty())
        res->message += QStringLiteral(" — ") + changesOf(in.others, true);
    const QString note = C::songHitsAsListNote(songHits);
    if (!note.isEmpty())
        res->message += QStringLiteral(" — ") + note;
    const QString left = move || m_st->isLook(put.cues.first()) ? QString()
                         : one && put.verb == QLatin1String("copy") ? ontoLeft(put.cues.first(), made.first())
                         : leftBehind(put.cues, made.first());
    if (!left.isEmpty())
        res->message += QStringLiteral(" — ") + left;
    // ⌘D asks which in a window; typed, it is what the word says, and the
    // answer names the other (the owner's pick, 2026-12-30).
    if (repeats)
        res->message += QStringLiteral(" — ") + tr("cue + makes one that tracks instead");

    // One copy is where the work goes on; several named ones: stay.
    if (put.verb == QLatin1String("copy") && !one)
    {
        res->keepSelection = true;
        return QString();
    }
    ctx->list = m_st->cueList(listId) == nullptr ? ctx->list : listId;
    ctx->section.clear();
    ctx->cue = move ? made.first() : made.last();
    ctx->cues = one ? QList<quint32>() : made;
    ctx->layer = invalidId();
    ctx->layers.clear();
    return QString();
}
