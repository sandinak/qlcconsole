/*
  Q Light Controller Plus
  showtreenumbering.cpp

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

/* Order and numbers (docs/features/show-tree.md, "Reordering and
   numbering"). A cue list's order is always its cues' number order:

   - a typed number moves the cue to its place (a number taken -- by a cue
     of the list, or 4.1 with a sub-cue 4.S1 there -- is refused);
   - cues put in at a place -- copied, pasted, duplicated, moved -- take the
     numbers right after the cue before them. Where those are taken it is one
     of two (InsertNumbers): point cues by D23's rule (numberBetween(), the
     one + Cue uses), no other cue renumbered; or the cues after them move up,
     each only as far as it must. Who asked chooses: insertion() says first
     what either would do;
   - Renumber this level... renumbers a cue's level when asked.

   Everything else refers to a cue by its id (includes, base, sub-cues), or
   reads the number again when it is used (the bake's chaser steps and
   collection names, show control, the Run tab), so it follows. */

#include "showtreecontroller.h"
#include "showcontrol.h"
#include "doc.h"

using namespace ShowTree;

namespace
{

CueList *listOf(QList<Production> &ps, quint32 cueId)
{
    for (Production &p : ps)
        for (CueList &l : p.lists)
            if (l.indexOf(cueId) >= 0)
                return &l;
    return nullptr;
}

const CueList *subsOf(const QList<Production> &ps, quint32 cueId)
{
    for (const Production &p : ps)
        for (const CueList &l : p.lists)
            if (l.isSubCues() && l.subOf == cueId)
                return &l;
    return nullptr;
}

/** The full numbers cue @a cueId's sub-cues have when it is @a number. */
QStringList derivedNumbers(const QList<Production> &ps, quint32 cueId, const QString &number)
{
    QStringList out;
    if (const CueList *subs = subsOf(ps, cueId))
        for (int k = 0; k < subs->cues.count(); ++k)
            out << cueNumberAt(*subs, k, number);
    return out;
}

/** The cue numbered @a number in @a list (not @a except); -1: none. */
int numberedAs(const CueList &list, const QString &number, quint32 except = invalidId())
{
    for (int i = 0; i < list.cues.count(); ++i)
        if (list.cues.at(i).id != except && compareCueNumbers(cueNumberAt(list, i), number) == 0)
            return i;
    return -1;
}

/** The main list a sub-cue list's cue is in, and that cue's number. */
const CueList *parentOf(const QList<Production> &ps, const CueList &subs, QString *number)
{
    for (const Production &p : ps)
        for (const CueList &l : p.lists)
            if (!l.isSubCues() && l.indexOf(subs.subOf) >= 0)
            {
                *number = cueNumberAt(l, l.indexOf(subs.subOf));
                return &l;
            }
    return nullptr;
}

/** Cue @a index of @a list as it is shown: "4", or "4.S1". */
QString fullNumber(const QList<Production> &ps, const CueList &list, int index)
{
    QString up;
    if (list.isSubCues())
        parentOf(ps, list, &up);
    return cueNumberAt(list, index, up);
}

/** A cue with no number answers to its position: give it that number for
 *  good before cues move, so that what it answers to doesn't change. */
void materialize(CueList &list)
{
    for (int i = 0; i < list.cues.count(); ++i)
        if (list.cues.at(i).number.trimmed().isEmpty())
            list.cues[i].number = QString::number(i + 1);
}

bool inOrder(const CueList &list)
{
    for (int i = 1; i < list.cues.count(); ++i)
        if (compareCueNumbers(cueNumberAt(list, i - 1), cueNumberAt(list, i)) >= 0)
            return false;
    return true;
}

QString cueText(const Cue &c, const QString &number)
{
    return c.name.isEmpty() ? number : QStringLiteral("%1 %2").arg(number, c.name);
}

bool say(QString *why, const QString &text)
{
    if (why != nullptr)
        *why = text;
    return false;
}

/** Whether cue @a cueId of @a list may be numbered @a number. */
bool checkNumber(const QList<Production> &ps, const CueList &list, quint32 cueId,
                 const QString &number, QString *why)
{
    if (number.isEmpty())
        return say(why, ShowTreeController::tr("A cue needs a number."));
    if (!isCueNumber(number))
        return say(why, ShowTreeController::tr("“%1” isn't a cue number: digits and dots, as 4, 2.5 or 0.0.4.")
                        .arg(number));
    const int taken = numberedAs(list, number, cueId);
    if (taken >= 0)
        return say(why, ShowTreeController::tr("%1 is taken: cue %2 has it.")
                        .arg(number, cueText(list.cues.at(taken), cueNumberAt(list, taken))));
    if (list.isSubCues())
    {
        // Its full number (4.1) mustn't be a cue's of its cue's list.
        QString up;
        const CueList *main = parentOf(ps, list, &up);
        const QString full = subCueNumber(up, number);
        const int hit = main == nullptr ? -1 : numberedAs(*main, full);
        if (hit >= 0)
            return say(why, ShowTreeController::tr("Sub-cue %1 can't be, with cue %2 there: other gear sends %3 "
                                                   "for both, and would fire the cue.")
                            .arg(full, cueText(main->cues.at(hit), cueNumberAt(*main, hit)), plainCueNumber(full)));
        return true;
    }
    for (int i = 0; i < list.cues.count(); ++i)
    {
        const Cue &c = list.cues.at(i);
        if (c.id == cueId)
            continue;
        for (const QString &d : derivedNumbers(ps, c.id, cueNumberAt(list, i)))
            if (compareCueNumbers(d, number) == 0)
                return say(why, ShowTreeController::tr("%1 is kept for sub-cue %2 of cue %3: other gear sends it "
                                                       "for that one, and would fire this cue instead.")
                                .arg(number, d, cueText(c, cueNumberAt(list, i))));
    }
    for (const QString &d : derivedNumbers(ps, cueId, number))
    {
        const int hit = numberedAs(list, d, cueId);
        if (hit >= 0)
            return say(why, ShowTreeController::tr("Its sub-cue would be %1, and cue %2 is there: other gear sends %3 "
                                                   "for both.")
                            .arg(d, cueText(list.cues.at(hit), cueNumberAt(list, hit)), plainCueNumber(d)));
    }
    return true;
}

/** Number cue @a cueId @a number and move it to its place in number order. */
bool applyNumber(QList<Production> &ps, quint32 cueId, const QString &number, QString *why)
{
    CueList *l = listOf(ps, cueId);
    if (l == nullptr)
        return false;
    if (l->looks)
    {
        // A look's number is only the tree's: no order to keep.
        l->cue(cueId)->number = number;
        return true;
    }
    if (!checkNumber(ps, *l, cueId, number, why))
        return false;
    materialize(*l);
    const int from = l->indexOf(cueId);
    Cue c = l->cues.takeAt(from);
    c.number = number;
    int at = 0;
    while (at < l->cues.count() && compareCueNumbers(l->cues.at(at).number, number) < 0)
        ++at;
    l->cues.insert(at, c);
    return true;
}

QStringList partsOf(const QString &number)
{
    return number.split(QLatin1Char('.'));
}

/** Whether @a parts starts with @a prefix, place by place as numbers. */
bool startsWith(const QStringList &parts, const QStringList &prefix)
{
    if (parts.count() < prefix.count())
        return false;
    for (int i = 0; i < prefix.count(); ++i)
        if (parts.at(i).toDouble() != prefix.at(i).toDouble())
            return false;
    return true;
}

/** One number each, in order, and no sub-cue's derived one a cue's too. */
bool soundNumbers(const QList<Production> &ps, const CueList &l)
{
    if (!inOrder(l))
        return false;
    QString up;
    const CueList *main = l.isSubCues() ? parentOf(ps, l, &up) : nullptr;
    for (int i = 0; i < l.cues.count(); ++i)
    {
        const QString number = cueNumberAt(l, i, up);
        if (main != nullptr && numberedAs(*main, number) >= 0)
            return false;
        if (!l.isSubCues())
            for (const QString &d : derivedNumbers(ps, l.cues.at(i).id, number))
                if (numberedAs(l, d) >= 0)
                    return false;
    }
    return true;
}

/** Cues on their way into a list: numbered there by numbersAt(). */
struct Block
{
    QList<Cue> cues;            //!< moved: with the numbers they had
    int at = 0;                 //!< the place in the list, which hasn't got them
    bool before = false;        //!< put before the cue there, not after the one before it
    Numbering scheme = Numbering::None;
    CueList was;                //!< moved: the list as it was
};

/** @a l with @a block in it, numbered @a numbers. */
CueList withBlock(const CueList &l, const Block &block, const QStringList &numbers)
{
    CueList out = l;
    for (int i = 0; i < block.cues.count(); ++i)
    {
        Cue c = block.cues.at(i);
        c.number = numbers.at(i);
        out.cues.insert(block.at + i, c);
    }
    return out;
}

/** The places @a block's cues are numbered at: those of the cue they follow,
 *  or of the point cue right under it that they go before; put before a cue
 *  that starts a song or a part, that cue's. */
struct Level
{
    QStringList prefix;         //!< every place but the last
    int first = 1;              //!< the lowest last place that may be theirs
    bool ofNext = false;        //!< in the song, or part, of the cue they go before
    int depth() const { return int(prefix.count()) + 1; }
};

Level levelOf(const CueList &l, const Block &block)
{
    const QStringList prev = block.at > 0 ? partsOf(l.cues.at(block.at - 1).number) : QStringList();
    const QStringList next = block.at < l.cues.count() ? partsOf(l.cues.at(block.at).number) : QStringList();
    Level out;
    if (!next.isEmpty())
    {
        QStringList place = prev.mid(0, next.count() - 1);
        while (place.count() < next.count() - 1)
            place << QStringLiteral("0");
        out.ofNext = prev.isEmpty()
                     || (block.before
                         && (!startsWith(next, place)
                             || sectionKey(block.scheme, prev.join(QLatin1Char('.')))
                                    != sectionKey(block.scheme, next.join(QLatin1Char('.')))));
    }
    if (out.ofNext)
    {
        out.prefix = next.mid(0, next.count() - 1);
        out.first = qMin(next.last().toInt(), 1);
    }
    else if (next.count() > prev.count() && startsWith(next, prev))
        out.prefix = next.mid(0, next.count() - 1);
    else
    {
        out.prefix = prev.mid(0, prev.count() - 1);
        out.first = prev.last().toInt() + 1;
    }
    return out;
}

/** D23's numbers for @a block: whole ones where they are free, else points;
 *  empty: none fits. */
QStringList pointNumbers(const QList<Production> &ps, const CueList &l, const Block &block, const Level &level)
{
    QStringList taken;
    if (!l.isSubCues())
        for (const Cue &c : l.cues)
            taken << derivedNumbers(ps, c.id, c.number);
    const QString next = block.at < l.cues.count() ? l.cues.at(block.at).number : QString();
    CueList with = l;
    QStringList out;
    for (int i = 0; i < block.cues.count(); ++i)
    {
        QString n;
        if (level.ofNext)
            n = numberInSection(with, block.scheme, block.at + i - 1, sectionKey(block.scheme, next), taken);
        if (n.isEmpty())
            n = numberForInsertIn(with, block.scheme, block.at + i - 1, taken);
        if (!next.isEmpty() && compareCueNumbers(n, next) >= 0)
            return {};                  // ran out three levels down
        Cue c = block.cues.at(i);
        c.number = n;
        with.cues.insert(block.at + i, c);
        out << n;
        if (!l.isSubCues())
            taken << derivedNumbers(ps, c.id, n);
    }
    return out;
}

/** The numbers right after for @a block: the cues after it in @a l move up,
 *  each only as far as it must, its point cues with it. False: they can't
 *  without leaving their song or part. */
bool makeRoom(const QList<Production> &ps, CueList *l, const Block &block, const Level &level, QStringList *numbers)
{
    for (const Cue &c : l->cues)
        if (!isCueNumber(c.number))
            return false;
    QStringList taken;
    if (!l->isSubCues())
        for (const Cue &c : l->cues)
            taken << derivedNumbers(ps, c.id, c.number);
    auto numbered = [&level](int value) {
        return (level.prefix + QStringList(QString::number(value))).join(QLatin1Char('.'));
    };
    int value = level.first;
    auto next = [&]() {
        while (std::any_of(taken.begin(), taken.end(), [&](const QString &t) {
                   return compareCueNumbers(t, numbered(value)) == 0;
               }))
            ++value;
        return value++;
    };

    const int count = int(block.cues.count());
    const CueList was = *l;
    if (level.ofNext)
    {
        // Right under the first of the song, or the part, while there is
        // room: 1.2.0 before 1.2.1.
        const int own = partsOf(l->cues.at(block.at).number).last().toInt();
        if (own - count >= (level.depth() > 1 ? 0 : 1))
        {
            numbers->clear();
            for (int i = 0; i < count; ++i)
                *numbers << numbered(own - count + i);
            const CueList with = withBlock(*l, block, *numbers);
            if (sectionKey(block.scheme, numbers->first()) == sectionKey(block.scheme, l->cues.at(block.at).number)
                && soundNumbers(ps, with))
                return true;
        }
    }
    numbers->clear();
    for (int i = 0; i < count; ++i)
        *numbers << numbered(next());

    int had = -1, now = -1;             // the last place of the one before, and what it became
    for (int i = block.at; i < l->cues.count(); ++i)
    {
        QStringList parts = partsOf(l->cues.at(i).number);
        if (parts.count() < level.depth() || !startsWith(parts, level.prefix))
            break;                      // another part, or song
        const int own = parts.at(level.depth() - 1).toInt();
        if (own != had)
        {
            if (own >= value)
                break;                  // a gap: from here on they stay
            had = own;
            now = next();
        }
        parts[level.depth() - 1] = QString::number(now);
        l->cues[i].number = parts.join(QLatin1Char('.'));
    }

    // Nobody changes song or part: 1.2 has 1.2.1 under it, 199 is song 100's.
    bool deeper = false;
    for (const Cue &c : was.cues)
        deeper = deeper || (partsOf(c.number).count() >= 3
                            && sectionKey(block.scheme, c.number) == sectionKey(block.scheme, numbers->first()));
    bool ok = block.scheme != Numbering::ShowPartIteration || level.depth() >= 3 || (level.depth() == 2 && !deeper);
    const Cue &by = level.ofNext ? was.cues.at(block.at) : was.cues.at(block.at - 1);
    for (const QString &n : std::as_const(*numbers))
        ok = ok && sectionKey(block.scheme, n) == sectionKey(block.scheme, by.number);
    for (int i = 0; i < was.cues.count(); ++i)
        ok = ok && sectionKey(block.scheme, was.cues.at(i).number) == sectionKey(block.scheme, l->cues.at(i).number);
    if (ok && soundNumbers(ps, withBlock(*l, block, *numbers)))
        return true;
    *l = was;
    return false;
}

/** Moved within one level: the numbers there stay, in the new order. */
bool tradeNumbers(const QList<Production> &ps, CueList *l, const Block &block, QStringList *numbers)
{
    if (block.was.cues.isEmpty())
        return false;
    QStringList own;
    for (const Cue &c : block.cues)
        own << c.number;
    CueList with = withBlock(*l, block, own);
    int first = 0, last = int(with.cues.count()) - 1;
    while (first < last && with.cues.at(first).id == block.was.cues.at(first).id)
        ++first;
    while (last > first && with.cues.at(last).id == block.was.cues.at(last).id)
        --last;
    const QStringList like = partsOf(block.was.cues.at(first).number);
    for (int i = first; i <= last; ++i)
    {
        const QStringList parts = partsOf(block.was.cues.at(i).number);
        if (parts.count() != like.count() || !startsWith(parts, like.mid(0, like.count() - 1))
            || sectionKey(block.scheme, block.was.cues.at(i).number)
                   != sectionKey(block.scheme, block.was.cues.at(first).number))
            return false;
    }
    for (int i = first; i <= last; ++i)
        with.cues[i].number = block.was.cues.at(i).number;
    if (!soundNumbers(ps, with))
        return false;
    numbers->clear();
    for (int i = 0; i < block.cues.count(); ++i)
        *numbers << with.cues.at(block.at + i).number;
    with.cues.remove(block.at, block.cues.count());
    l->cues = with.cues;
    return true;
}

/** Number @a block for its place in @a l, which hasn't got it (and does,
 *  after). False (@a why): no number fits. */
bool putIn(const QList<Production> &ps, CueList *l, const Block &block, ShowTreeController::InsertNumbers how,
           ShowTreeController::Insertion *done, QString *why)
{
    typedef ShowTreeController C;
    if (block.at < l->cues.count())
        materialize(*l);                // those after it keep the numbers they answer to
    CueList numbered = *l;              // to read the places from: a number each
    materialize(numbered);
    const Level level = levelOf(numbered, block);
    const QStringList points = pointNumbers(ps, numbered, block, level);
    const bool fits = !points.isEmpty() && std::all_of(points.begin(), points.end(), [&level](const QString &n) {
        const int deep = int(partsOf(n).count());
        return level.ofNext ? deep == level.depth() && startsWith(partsOf(n), level.prefix) : deep <= level.depth();
    });
    // What making room does: the fewest cues that change.
    CueList room = numbered;
    QStringList in;
    bool can = !fits && makeRoom(ps, &room, block, level, &in);
    auto changed = [&numbered](const CueList &list) {
        int n = 0;
        for (int i = 0; i < list.cues.count(); ++i)
            n += list.cues.at(i).number != numbered.cues.at(i).number ? 1 : 0;
        return n;
    };
    if (!fits)
    {
        CueList traded = numbered;
        QStringList own;
        if (tradeNumbers(ps, &traded, block, &own) && (!can || changed(traded) <= changed(room)))
        {
            room = traded;
            in = own;
            can = true;
        }
    }
    const int others = can ? changed(room) : 0;
    const bool make = can && (others == 0 || how == C::MakeRoom);
    const QStringList numbers = make ? in : points;
    if (numbers.isEmpty())
    {
        const QString prev = block.at > 0 ? numbered.cues.at(block.at - 1).number : C::tr("the top");
        const QString next = block.at < l->cues.count() ? numbered.cues.at(block.at).number : C::tr("the end");
        return say(why, C::tr("No number fits between %1 and %2: Renumber this level… to make room first.").arg(prev, next));
    }
    // A moved cue's sub-cues (4.S1...) mustn't answer to a cue's 4.1, nor a
    // sub-cue to one of its cue's list.
    CueList with = withBlock(make ? room : numbered, block, numbers);
    QString up;
    const CueList *main = l->isSubCues() ? parentOf(ps, *l, &up) : nullptr;
    for (int i = 0; i < block.cues.count(); ++i)
    {
        const QStringList derived = l->isSubCues() ? QStringList() : derivedNumbers(ps, block.cues.at(i).id, numbers.at(i));
        for (const QString &d : derived)
            if (numberedAs(with, d) >= 0)
                return say(why, C::tr("Its sub-cue would be %1, and %2 is in use: Renumber this level… first.")
                                .arg(d, plainCueNumber(d)));
        const QString sub = subCueNumber(up, numbers.at(i));
        if (main != nullptr && numberedAs(*main, sub) >= 0)
            return say(why, C::tr("Sub-cue %1 can't be, with a cue %2 there: Renumber this level… first.")
                            .arg(sub, plainCueNumber(sub)));
    }
    if (done != nullptr)
    {
        auto full = [&](const QString &n) { return up.isEmpty() ? n : subCueNumber(up, n); };
        *done = C::Insertion();
        for (const QString &n : numbers)
            done->numbers << full(n);
        if (others > 0 && make)
        {
            for (int i = 0; i < room.cues.count(); ++i)
                if (room.cues.at(i).number != numbered.cues.at(i).number)
                    done->others << C::Renumbered { room.cues.at(i).id, full(numbered.cues.at(i).number),
                                                    full(room.cues.at(i).number) };
            for (const QString &n : points)
                done->points << full(n);
        }
    }
    if (make)
        l->cues = room.cues;
    for (int i = 0; i < block.cues.count(); ++i)
    {
        Cue c = block.cues.at(i);
        c.number = numbers.at(i);
        l->cues.insert(block.at + i, c);
    }
    return true;
}

/** Move cues @a ids before (@a after: after) cue @a anchor and number them
 *  for their new place; what that does to the numbers in @a done. */
bool applyMove(QList<Production> &ps, const QList<quint32> &ids, quint32 anchor, bool after,
               ShowTreeController::InsertNumbers how, QString *why, ShowTreeController::Insertion *done)
{
    CueList *l = listOf(ps, anchor);
    if (l == nullptr || ids.isEmpty() || ids.contains(anchor))
        return false;
    for (quint32 id : ids)
        if (l->indexOf(id) < 0)
            return say(why, ShowTreeController::tr("Cues move within their own list."));

    const CueList was = *l;
    if (!l->looks)
        materialize(*l);
    Block block;
    CueList rest = *l;
    rest.cues.clear();
    for (const Cue &c : std::as_const(l->cues))
        (ids.contains(c.id) ? block.cues : rest.cues) << c;
    block.at = rest.indexOf(anchor) + (after ? 1 : 0);
    block.before = !after;
    block.was = *l;
    CueList with = rest;
    for (int i = 0; i < block.cues.count(); ++i)
        with.cues.insert(block.at + i, block.cues.at(i));
    bool same = true;
    for (int i = 0; i < with.cues.count(); ++i)
        same = same && with.cues.at(i).id == was.cues.at(i).id;
    if (same)
    {
        *l = was;
        return false;                       // where they are already
    }
    if (l->looks)
    {
        // Looks just move: they have no numbers to keep in order.
        if (done != nullptr)
            for (const Cue &c : std::as_const(block.cues))
                done->numbers << c.number;
        *l = with;
        return true;
    }
    for (const Production &p : std::as_const(ps))
        if (p.list(l->id) != nullptr && !l->isSubCues())
            block.scheme = p.numbering;
    if (!putIn(ps, &rest, block, how, done, why))
    {
        *l = was;
        return false;
    }
    *l = rest;
    return true;
}

/** After a renumber of @a l: one number each, sub-cues included, and still
 *  in order; @a plan gets every number show control fires that changed.
 *  @a first .. @a last: the song renumbered (-1: a level). */
bool checkAndPlan(const QList<Production> &ps, const CueList &l, const QStringList &before,
                  const QList<QStringList> &subsBefore, bool wasInOrder, int first, int last, QString *why,
                  QList<ShowTreeController::Renumbered> *plan)
{
    const bool song = first >= 0;
    auto inSong = [&](int i) { return i >= first && i <= last; };
    for (int i = 0; i < l.cues.count(); ++i)
    {
        const int twin = numberedAs(l, l.cues.at(i).number, l.cues.at(i).id);
        if (twin >= 0 && song && inSong(i) != inSong(twin))
            return say(why, ShowTreeController::tr("%1 would be the number of a cue outside this song: "
                                                   "renumber with another start or step.")
                            .arg(l.cues.at(i).number));
        if (twin >= 0)
            return say(why, ShowTreeController::tr("Two cues would be %1: renumber with another start or step.")
                            .arg(l.cues.at(i).number));
        if (!l.isSubCues())
            for (const QString &d : derivedNumbers(ps, l.cues.at(i).id, l.cues.at(i).number))
                if (numberedAs(l, d) >= 0)
                    return say(why, ShowTreeController::tr("Sub-cue %1 can't be, with a cue %2 there: "
                                                           "renumber with another start or step.")
                                    .arg(d, plainCueNumber(d)));
    }
    if (wasInOrder && !inOrder(l))
        return say(why, song ? ShowTreeController::tr("That would put this song out of order with the cues around "
                                                      "it: renumber with another start or step.")
                             : ShowTreeController::tr("That would put this level out of order with the cues around "
                                                      "it: renumber with another start or step."));

    if (plan != nullptr)
        plan->clear();
    int changes = 0;
    for (int i = 0; i < l.cues.count(); ++i)
    {
        const QString to = fullNumber(ps, l, i);
        if (to == before.at(i))
            continue;
        ++changes;
        if (plan == nullptr)
            continue;
        plan->append({ l.cues.at(i).id, before.at(i), to });
        const QStringList subsNow = l.isSubCues() ? QStringList() : derivedNumbers(ps, l.cues.at(i).id, to);
        const CueList *subs = subsOf(ps, l.cues.at(i).id);
        for (int k = 0; k < subsNow.count() && k < subsBefore.at(i).count(); ++k)
            plan->append({ subs->cues.at(k).id, subsBefore.at(i).at(k), subsNow.at(k) });
    }
    if (changes == 0)
        return say(why, song ? ShowTreeController::tr("This song is numbered so already.")
                             : ShowTreeController::tr("This level is numbered so already."));
    return true;
}

bool applyRenumber(QList<Production> &ps, quint32 cueId, int start, int step, QString *why,
                   QList<ShowTreeController::Renumbered> *plan)
{
    CueList *l = listOf(ps, cueId);
    if (l == nullptr)
        return false;
    if (l->looks)
        return say(why, ShowTreeController::tr("Looks have no numbers to renumber."));
    if (start < 0 || step < 1)
        return say(why, ShowTreeController::tr("Start at 0 or more, in steps of 1 or more."));

    const bool wasInOrder = inOrder(*l);
    QStringList before;                     // as show control knows them
    QList<QStringList> subsBefore;
    for (int i = 0; i < l->cues.count(); ++i)
    {
        before << fullNumber(ps, *l, i);
        subsBefore << (l->isSubCues() ? QStringList() : derivedNumbers(ps, l->cues.at(i).id, before.last()));
    }
    materialize(*l);

    const QStringList level = partsOf(l->cue(cueId)->number);
    const int depth = level.count();
    const QStringList prefix = level.mid(0, depth - 1);

    // The level, in list order, and what each becomes.
    QList<QStringList> oldSiblings;
    QStringList newSiblings;
    QStringList renumbered;
    for (const Cue &c : l->cues)
    {
        const QStringList parts = partsOf(c.number);
        if (parts.count() == depth && startsWith(parts, prefix))
        {
            oldSiblings << parts;
            QStringList n = prefix;
            n << QString::number(start + step * (oldSiblings.count() - 1));
            newSiblings << n.join(QLatin1Char('.'));
        }
    }
    for (const Cue &c : l->cues)
    {
        const QStringList parts = partsOf(c.number);
        QString to = c.number;
        for (int s = 0; s < oldSiblings.count(); ++s)
        {
            if (!startsWith(parts, oldSiblings.at(s)))
                continue;
            // The cue itself, or a point cue under it: its own places follow.
            QStringList n = partsOf(newSiblings.at(s));
            n << parts.mid(depth);
            to = n.join(QLatin1Char('.'));
            break;
        }
        renumbered << to;
    }
    for (int i = 0; i < l->cues.count(); ++i)
        l->cues[i].number = renumbered.at(i);

    return checkAndPlan(ps, *l, before, subsBefore, wasInOrder, -1, -1, why, plan);
}

/** What Renumber Song... numbers a cue at: the scheme's own places --
 *  {S}.{P}.{II}: three, the last the iteration; Hundreds: one (215). */
int songDepth(Numbering numbering)
{
    return numbering == Numbering::Hundreds ? 1 : 3;
}

/** "1.00.3" -> "1.0.3": places compared as numbers. */
QString normalized(const QStringList &parts)
{
    QStringList out;
    for (const QString &p : parts)
        out << QString::number(p.toDouble());
    return out.join(QLatin1Char('.'));
}

bool applyRenumberSong(QList<Production> &ps, quint32 listId, const Section &song, int start, int step,
                       bool wholePoints, QString *why, QList<ShowTreeController::Renumbered> *plan)
{
    Production *pr = nullptr;
    CueList *l = nullptr;
    for (Production &p : ps)
        if ((l = p.list(listId)) != nullptr)
        {
            pr = &p;
            break;
        }
    if (l == nullptr || l->looks || l->isSubCues())
        return say(why, ShowTreeController::tr("Only a cue list's songs can be renumbered."));
    if (pr->numbering == Numbering::Manual)
        return say(why, ShowTreeController::tr("Under Manual numbering the numbers say nothing about the song: "
                                               "use Renumber This Level… on its cues."));
    if (pr->numbering == Numbering::None)
        return say(why, ShowTreeController::tr("This show has no songs: choose a numbering scheme first."));
    if (start < 0 || step < 1)
        return say(why, ShowTreeController::tr("Start at 0 or more, in steps of 1 or more."));

    // The song: by its first cue, else (renumbered since) by its key.
    const QList<Section> sections = sectionsOf(*l, pr->numbering);
    const Section *s = nullptr;
    for (const Section &sec : sections)
        if (sec.headCue == song.headCue)
            s = &sec;
    for (int k = 0; k < sections.count() && s == nullptr; ++k)
        if (!song.key.isEmpty() && sections.at(k).key == song.key)
            s = &sections.at(k);
    if (s == nullptr)
        return say(why, ShowTreeController::tr("That song has no cues any more."));

    const bool wasInOrder = inOrder(*l);
    QStringList before;
    QList<QStringList> subsBefore;
    for (int i = 0; i < l->cues.count(); ++i)
    {
        before << fullNumber(ps, *l, i);
        subsBefore << derivedNumbers(ps, l->cues.at(i).id, before.last());
    }
    materialize(*l);

    // Each part of the song ({S}.{P}) numbers its cues start, start +
    // step... in list order, in the last place; S and P stay, so no cue
    // changes song or part. A point cue (1.0.3.5) becomes a cue of its own
    // (wholePoints), or keeps its point under its cue's new number.
    const int depth = songDepth(pr->numbering);
    const qlonglong key = s->key.toLongLong();
    QHash<QString, int> counts;
    QList<QPair<QStringList, QString>> renamed;    // old places -> new number
    for (int i = s->first; i <= s->last; ++i)
    {
        const QStringList parts = partsOf(l->cues.at(i).number);
        if (parts.count() < depth)
            continue;                       // "1", the song's own count-in: as it is
        QString to;
        if (!wholePoints && parts.count() > depth)
            for (const QPair<QStringList, QString> &r : renamed)
                if (startsWith(parts, r.first))
                {
                    QStringList n = partsOf(r.second);
                    n << parts.mid(depth);
                    to = n.join(QLatin1Char('.'));
                    break;
                }
        if (to.isEmpty())
        {
            const QStringList group = parts.mid(0, depth - 1);
            const int value = start + step * counts[normalized(group)]++;
            if (pr->numbering == Numbering::Hundreds)
            {
                if (value > 99)
                    return say(why, ShowTreeController::tr("Song %1 has room for numbers %1 to %2: renumber with "
                                                           "a smaller start or step.")
                                    .arg(s->key, QString::number(key + 99)));
                to = QString::number(key + value);
            }
            else
            {
                QStringList n = group;
                n << QString::number(value);
                to = n.join(QLatin1Char('.'));
            }
            renamed << qMakePair(parts.mid(0, depth), to);
        }
        l->cues[i].number = to;
    }
    return checkAndPlan(ps, *l, before, subsBefore, wasInOrder, s->first, s->last, why, plan);
}

} // namespace

bool ShowTreeController::keepingStandby(quint32 cueId, const std::function<bool()> &op)
{
    const CueList *l = listOfCue(cueId);
    ShowControl *sc = m_doc->showControl();
    if (l == nullptr || l->isSubCues() || l->looks || sc == nullptr || l->chaser == invalidId())
        return op();
    const quint32 listId = l->id;
    const quint32 chaser = l->chaser;
    // The cue on standby and the ones it stopped on: the same cues after.
    QList<quint32> held;
    for (int step : sc->heldSteps(chaser))
        held << cueOfStep(listId, step);       // a step is a place in tonight's running order
    const bool ok = op();
    if (ok)
        if (const CueList *now = cueList(listId))
        {
            const QList<int> order = playOrderOf(listId);
            QList<int> steps;
            for (quint32 id : std::as_const(held))
                steps << (id != invalidId() ? int(order.indexOf(now->indexOf(id))) : -1);
            sc->moveHeldSteps(chaser, steps);
        }
    return ok;
}

bool ShowTreeController::moveCue(quint32 cueId, int toIndex)
{
    const CueList *l = listOfCue(cueId);
    if (l == nullptr || l->cues.isEmpty())
        return false;
    const int from = l->indexOf(cueId);
    toIndex = qBound(0, toIndex, int(l->cues.count()) - 1);
    if (from == toIndex)
        return false;
    return moveCues({ cueId }, l->cues.at(toIndex).id, from < toIndex);
}

bool ShowTreeController::setCue(const Cue &cue, QString *why)
{
    const Cue *now = this->cue(cue.id);
    if (now == nullptr)
        return false;
    const QString number = ownNumber(cue.id, cue.number);
    const bool renumber = number != now->number;
    QString err;
    auto op = [&]() {
        return edit(renumber ? tr("Renumber cue") : tr("Edit cue"), [&](QList<Production> &ps) {
            CueList *l = listOf(ps, cue.id);
            if (l == nullptr)
                return false;
            Cue *c = l->cue(cue.id);
            const quint32 coll = c->collection;
            const QString was = c->number;
            *c = cue;
            c->collection = coll;
            c->number = was;
            // Includes as given, less any that are gone or would loop (D8).
            const QList<quint32> wanted = c->includes;
            c->includes.clear();
            for (quint32 inc : wanted)
                if (canInclude(*l, cue.id, inc))
                    c->includes << inc;
            // Last: a new number moves the cue to its place.
            return !renumber || applyNumber(ps, cue.id, number, &err);
        });
    };
    const bool ok = renumber ? keepingStandby(cue.id, op) : op();
    if (!ok && why != nullptr)
        *why = err;
    return ok;
}

bool ShowTreeController::checkCueNumber(quint32 cueId, const QString &number, QString *why) const
{
    QList<Production> ps = m_productions;
    const CueList *l = listOf(ps, cueId);
    if (l == nullptr)
        return say(why, tr("No such cue."));
    if (l->looks)
        return true;
    return checkNumber(ps, *l, cueId, ownNumber(cueId, number), why);
}

QString ShowTreeController::ownNumber(quint32 cueId, const QString &typed) const
{
    const CueList *l = listOfCue(cueId);
    const CueList *up = l != nullptr && l->isSubCues() ? listOfCue(l->subOf) : nullptr;
    return up == nullptr ? typed.trimmed() : subCueOwnPart(cueNumber(*up, up->indexOf(l->subOf)), typed);
}

QStringList ShowTreeController::moveNumbers(const QList<quint32> &cueIds, quint32 anchorCueId, bool after,
                                            QString *why) const
{
    return moveInsertion(cueIds, anchorCueId, after, PointNumbers, why).numbers;
}

ShowTreeController::Insertion ShowTreeController::moveInsertion(const QList<quint32> &cueIds, quint32 anchorCueId,
                                                                bool after, InsertNumbers how, QString *why) const
{
    return moveInsertionIn(m_productions, cueIds, anchorCueId, after, how, why);
}

ShowTreeController::Insertion ShowTreeController::moveInsertionIn(QList<Production> productions,
                                                                  const QList<quint32> &cueIds, quint32 anchorCueId,
                                                                  bool after, InsertNumbers how, QString *why)
{
    Insertion out;
    return applyMove(productions, cueIds, anchorCueId, after, how, why, &out) ? out : Insertion();
}

ShowTreeController::Insertion ShowTreeController::pasteInsertion(int count, quint32 anchorCueId, bool after,
                                                                 InsertNumbers how, QString *why) const
{
    return pasteInsertionIn(m_productions, count, anchorCueId, after, how, why);
}

ShowTreeController::Insertion ShowTreeController::pasteInsertionIn(QList<Production> productions, int count,
                                                                   quint32 anchorCueId, bool after, InsertNumbers how,
                                                                   QString *why)
{
    CueList *l = listOf(productions, anchorCueId);
    Insertion out;
    return l != nullptr && count > 0
                   && insertCues(productions, l, QList<Cue>(count), l->indexOf(anchorCueId) + (after ? 1 : 0), !after, how,
                                 &out, why)
               ? out : Insertion();
}

bool ShowTreeController::insertCues(QList<Production> &ps, CueList *list, const QList<Cue> &cues, int at, bool before,
                                    InsertNumbers how, Insertion *done, QString *why)
{
    if (list->looks)
    {
        // Looks: their number is only the tree's.
        for (int i = 0; i < cues.count(); ++i)
        {
            Cue c = cues.at(i);
            c.number = numberForInsert(*list, at + i - 1, QStringList());
            list->cues.insert(at + i, c);
            if (done != nullptr)
                done->numbers << c.number;
        }
        return true;
    }
    Block block;
    block.cues = cues;
    block.at = at;
    block.before = before;
    for (const Production &p : std::as_const(ps))
        if (p.list(list->id) != nullptr && !list->isSubCues())
            block.scheme = p.numbering;
    if (!list->cues.isEmpty())
        return putIn(ps, list, block, how, done, why);
    // Into an empty list: its first number, and on from there.
    Block rest = block;
    rest.cues.removeFirst();
    rest.at = 1;
    Cue first = cues.first();
    first.number = numberForInsertIn(*list, block.scheme, -1);
    list->cues << first;
    if (!rest.cues.isEmpty() && !putIn(ps, list, rest, how, done, why))
        return false;
    if (done != nullptr)
        done->numbers.prepend(first.number);
    return true;
}

bool ShowTreeController::moveCues(const QList<quint32> &cueIds, quint32 anchorCueId, bool after, QString *why,
                                  InsertNumbers how, Insertion *done)
{
    if (cueIds.isEmpty())
        return false;
    QString err;
    const bool ok = keepingStandby(anchorCueId, [&]() {
        return edit(cueIds.count() > 1 ? tr("Move cues") : tr("Move cue"), [&](QList<Production> &ps) {
            return applyMove(ps, cueIds, anchorCueId, after, how, &err, done);
        });
    });
    if (!ok && why != nullptr)
        *why = err;
    return ok;
}

bool ShowTreeController::moveCuesIn(QList<Production> &productions, const QList<quint32> &cueIds,
                                    quint32 anchorCueId, bool after, InsertNumbers how)
{
    return applyMove(productions, cueIds, anchorCueId, after, how, nullptr, nullptr);
}

QList<ShowTreeController::Renumbered> ShowTreeController::renumberLevelPlan(quint32 cueId, int start, int step,
                                                                            QString *why) const
{
    QList<Production> ps = m_productions;
    QList<Renumbered> plan;
    if (!applyRenumber(ps, cueId, start, step, why, &plan))
        return QList<Renumbered>();
    return plan;
}

bool ShowTreeController::renumberLevel(quint32 cueId, int start, int step, QString *why)
{
    QString err;
    const bool ok = keepingStandby(cueId, [&]() {
        return edit(tr("Renumber this level"), [&](QList<Production> &ps) {
            return applyRenumber(ps, cueId, start, step, &err, nullptr);
        });
    });
    if (!ok && why != nullptr)
        *why = err;
    return ok;
}

QList<ShowTreeController::Renumbered> ShowTreeController::renumberSongPlan(quint32 listId, const Section &song,
                                                                           int start, int step, bool wholePoints,
                                                                           QString *why) const
{
    QList<Production> ps = m_productions;
    QList<Renumbered> plan;
    if (!applyRenumberSong(ps, listId, song, start, step, wholePoints, why, &plan))
        return QList<Renumbered>();
    return plan;
}

bool ShowTreeController::renumberSong(quint32 listId, const Section &song, int start, int step, bool wholePoints,
                                      QString *why)
{
    QString err;
    const CueList *l = cueList(listId);
    if (l == nullptr || l->cues.isEmpty())
        return say(why, tr("Only a cue list's songs can be renumbered."));
    const bool ok = keepingStandby(l->cues.first().id, [&]() {
        return edit(tr("Renumber song"), [&](QList<Production> &ps) {
            return applyRenumberSong(ps, listId, song, start, step, wholePoints, &err, nullptr);
        });
    });
    if (!ok && why != nullptr && !err.isEmpty())
        *why = err;
    return ok;
}
