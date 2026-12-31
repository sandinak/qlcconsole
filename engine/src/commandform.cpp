/*
  Q Light Controller Plus
  commandform.cpp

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

#include <QHash>
#include <algorithm>

#include "commandform.h"

/****************************************************************************
 * The text of a form, to its parts
 ****************************************************************************/

struct CommandForm::Parser
{
    QString s;
    int i = 0;

    void spaces()
    {
        while (i < s.length() && s.at(i) == QLatin1Char(' '))
            ++i;
    }

    /** Rows with " | " between them, up to @a close. */
    QList<Node> rows(QChar close)
    {
        QList<Node> out;
        for (;;)
        {
            out << row(close);
            if (i < s.length() && s.at(i) == QLatin1Char('|'))
            {
                ++i;
                continue;
            }
            if (i < s.length())
                ++i;                    // the bracket's end
            return out;
        }
    }

    Node row(QChar close)
    {
        Node out;
        out.kind = Node::Row;
        for (;;)
        {
            const int before = i;
            spaces();
            if (i >= s.length() || s.at(i) == close)
                break;
            const bool spaced = i > before;
            const QChar c = s.at(i);
            if (c == QLatin1Char('|'))
            {
                // Tight: one of these words. With spaces: another row.
                if (spaced || i + 1 >= s.length() || s.at(i + 1) == QLatin1Char(' ') || out.parts.isEmpty())
                    break;
                ++i;
                const Node other = part();
                Node &last = out.parts.last();
                if (last.kind != Node::OneOf)
                {
                    Node choice;
                    choice.kind = Node::OneOf;
                    choice.parts << last;
                    last = choice;
                }
                last.parts << other;
                continue;
            }
            if (c == QChar(0x2026))     // …
            {
                ++i;
                Node n;
                if (spaced || out.parts.isEmpty())
                {
                    n.kind = Node::Anything;
                    out.parts << n;
                    continue;
                }
                n.kind = Node::Again;
                n.parts << out.parts.takeLast();
                out.parts << n;
                continue;
            }
            out.parts << part();
        }
        // [, <cue>…]: the comma comes again too.
        if (out.parts.count() > 1 && out.parts.first().kind == Node::Word && out.parts.first().text == QLatin1String(",")
            && out.parts.last().kind == Node::Again)
        {
            out.parts.last() = Node(out.parts.last().parts.first());
            Node again;
            again.kind = Node::Again;
            again.parts << out;
            Node whole;
            whole.kind = Node::Row;
            whole.parts << again;
            return whole;
        }
        // <attribute> <value>…: a line of looks.
        for (int k = 0; k + 1 < out.parts.count(); ++k)
        {
            const Node &value = out.parts.at(k + 1);
            const bool isValue = value.kind == Node::Place ? value.text == QLatin1String("value")
                                 : value.kind == Node::Again && value.parts.first().text == QLatin1String("value");
            if (out.parts.at(k).kind != Node::Place || out.parts.at(k).text != QLatin1String("attribute") || !isValue)
                continue;
            out.parts.removeAt(k + 1);
            out.parts[k].kind = Node::Looks;
        }
        return out;
    }

    Node part()
    {
        Node n;
        const QChar c = s.at(i);
        if (c == QLatin1Char('['))
        {
            ++i;
            n.kind = Node::Optional;
            n.parts = rows(QLatin1Char(']'));
            return n;
        }
        if (c == QLatin1Char('<') || c == QLatin1Char('"'))
        {
            const int end = int(s.indexOf(c == QLatin1Char('<') ? QLatin1Char('>') : c, i + 1));
            n.kind = Node::Place;
            n.text = s.mid(i, (end < 0 ? s.length() : end + 1) - i);
            i = end < 0 ? int(s.length()) : end + 1;
            if (c == QLatin1Char('<'))
                n.text = n.text.mid(1, n.text.length() - 2);
            return n;
        }
        if (c == QLatin1Char(','))
        {
            ++i;
            n.text = QStringLiteral(",");
            return n;
        }
        const int start = i;
        while (i < s.length() && !QStringLiteral(" []|<\",").contains(s.at(i)) && s.at(i) != QChar(0x2026))
            ++i;
        if (i == start)
            ++i;                        // a stray bracket: never stand still
        n.text = s.mid(start, i - start);
        // #rrggbb, <0-100>[%]: a value, as it is written.
        if (n.text.startsWith(QLatin1Char('#')))
            n.kind = Node::Place;
        return n;
    }
};

CommandForm::CommandForm(const QString &syntax, const QString &word, const QStringList &aliases)
    : m_word(word)
    , m_aliases(aliases)
{
    // "a | b -- then c": c after each.
    const QString then = QStringLiteral(" -- then ");
    const int cut = int(syntax.indexOf(then));
    Parser p;
    p.s = cut < 0 ? syntax : syntax.left(cut);
    QList<Node> rows = p.rows(QChar());
    QList<Node> more;
    if (cut >= 0)
    {
        Parser t;
        t.s = syntax.mid(cut + then.length());
        more = t.rows(QChar());
    }
    auto starts = [this](const Node &row) {
        return !row.parts.isEmpty() && row.parts.first().kind == Node::Word
               && (row.parts.first().text == m_word || m_aliases.contains(row.parts.first().text));
    };
    // A look's: what stands after its word, and what may stand there instead.
    auto values = [this](const Node &n) {
        for (const Node &w : n.kind == Node::OneOf ? n.parts : QList<Node> { n })
            if (w.kind == Node::Word && !m_valueWords.contains(w.text))
                m_valueWords << w.text;
    };
    bool look = false;
    for (Node row : std::as_const(rows))
    {
        if (row.parts.isEmpty())
            continue;
        if (starts(row))
        {
            m_forms << row;
            continue;
        }
        if (row.parts.first().kind == Node::Place && row.parts.first().text == QLatin1String("groups"))
        {
            look = true;
            if (row.parts.count() > 2)
                values(row.parts.at(2));
            continue;
        }
        if (look)
        {
            values(row.parts.first());
            continue;
        }
        if (m_forms.isEmpty())
            continue;
        Node whole = m_forms.last();
        whole.parts.removeLast();
        whole.parts += row.parts;
        m_forms << whole;
    }
    for (int k = 0; k < more.count(); ++k)
    {
        if (k == 0)
            for (Node &form : m_forms)
                form.parts += more.at(k).parts;
        else if (starts(more.at(k)))
            m_forms << more.at(k);
    }
    for (const Node &form : std::as_const(m_forms))
        for (int k = 1; k < form.parts.count(); ++k)
            wordsIn(form.parts.at(k), &m_words);
}

void CommandForm::wordsIn(const Node &n, QSet<QString> *out)
{
    if (n.kind == Node::Word && n.text != QLatin1String(","))
        out->insert(n.text.toLower());
    for (const Node &part : n.parts)
        wordsIn(part, out);
}

QString CommandForm::text(const Node &n)
{
    auto joined = [&n](const char *between) {
        QStringList out;
        for (const Node &part : n.parts)
            out << text(part);
        return out.join(QLatin1String(between));
    };
    switch (n.kind)
    {
        case Node::Word:
            return n.text;
        case Node::Place:
            return n.text.startsWith(QLatin1Char('"')) || n.text.startsWith(QLatin1Char('#'))
                       ? n.text : QStringLiteral("<%1>").arg(n.text);
        case Node::Row:
            return joined(" ").replace(QLatin1String(" ,"), QLatin1String(","));
        case Node::OneOf:
            return joined("|");
        case Node::Optional:
            return QStringLiteral("[%1]").arg(joined(" | "));
        case Node::Again:
            return joined("") + QChar(0x2026);
        case Node::Looks:
            return QStringLiteral("<attribute> <value>") + QChar(0x2026);
        case Node::Anything:
            break;
    }
    return QString(QChar(0x2026));
}

/****************************************************************************
 * A line, along a form
 ****************************************************************************/

struct CommandForm::Walk
{
    const QString &s;
    const SlotReader &fits;
    const LooksReader &looks;
    const QSet<QString> &words;         // the forms' own
    Next *next;
    bool reads = false;                 // something may come at the end, or nothing needs to
    QHash<QString, Slot> known;

    int spaces(int i) const
    {
        while (i < s.length() && s.at(i) == QLatin1Char(' '))
            ++i;
        return i;
    }
    int wordEnd(int i) const
    {
        while (i < s.length() && s.at(i) != QLatin1Char(' ') && s.at(i) != QLatin1Char(','))
            ++i;
        return i;
    }
    static void once(QList<int> &list, int i)
    {
        if (!list.contains(i))
            list << i;
    }

    /** Where @a n can end, begun at @a at. At the line's end it is what may
     *  come next. */
    QList<int> walk(const Node &n, int at)
    {
        const int i = spaces(at);
        QList<int> out;
        switch (n.kind)
        {
            case Node::Word:
                if (i >= s.length())
                {
                    reads = true;
                    if (n.text != QLatin1String(",") && !next->words.contains(n.text))
                        next->words << n.text;
                }
                else if (n.text == QLatin1String(","))
                {
                    if (s.at(i) == QLatin1Char(','))
                        out << i + 1;
                }
                else if (s.mid(i, wordEnd(i) - i).compare(n.text, Qt::CaseInsensitive) == 0)
                    out << wordEnd(i);
                break;
            case Node::Place:
                return place(n.text, i);
            case Node::Row:
                out << at;
                for (const Node &part : n.parts)
                {
                    QList<int> after;
                    for (int from : std::as_const(out))
                        for (int to : walk(part, from))
                            once(after, to);
                    out = after;
                    if (out.isEmpty())
                        break;
                }
                break;
            case Node::OneOf:
                for (const Node &part : n.parts)
                    for (int to : walk(part, at))
                        once(out, to);
                break;
            case Node::Optional:
                out << at;
                for (const Node &part : n.parts)
                    for (int to : walk(part, at))
                        once(out, to);
                break;
            case Node::Again:
            {
                QList<int> todo { at };
                while (!todo.isEmpty())
                {
                    const int from = todo.takeFirst();
                    for (int to : walk(n.parts.first(), from))
                        if (to > from && !out.contains(to))
                        {
                            out << to;
                            todo << to;
                        }
                }
                break;
            }
            case Node::Looks:
                if (looks(i))
                {
                    reads = true;
                    out << int(s.length());
                }
                break;
            case Node::Anything:
                reads = true;
                out << int(s.length());
                break;
        }
        return out;
    }

    QList<int> place(const QString &slot, int i)
    {
        QList<int> out;
        const bool several = slot == QLatin1String("groups");
        auto known = this->known.constFind(slot);
        if (known == this->known.constEnd())
            known = this->known.insert(slot, fits(slot));
        // move cue 1.0.1 …: the word says what it is.
        i = spaces(i);
        if (!known->lead.isEmpty() && i < s.length()
            && s.mid(i, wordEnd(i) - i).compare(known->lead, Qt::CaseInsensitive) == 0)
            i = wordEnd(i);
        for (;;)
        {
            i = spaces(i);
            if (i >= s.length())
            {
                reads = true;
                if (!next->places.contains(slot))
                    next->places << slot;
                return out;
            }
            const int end = name(known->names, i);
            if (end > i)
            {
                once(out, end);
                i = spaces(end);
                if (!several)
                    return out;
                if (i < s.length() && s.at(i) == QLatin1Char('+'))
                    ++i;
                continue;
            }
            if (!out.isEmpty() || !known->free || s.at(i) == QLatin1Char(','))
                return out;
            break;
        }
        // Typed: in quotes, or a word -- several, for a name.
        if (s.at(i) == QLatin1Char('"'))
        {
            const int close = int(s.indexOf(QLatin1Char('"'), i + 1));
            return { close < 0 ? int(s.length()) : close + 1 };
        }
        const bool text = slot.startsWith(QLatin1Char('"')) || slot.contains(QLatin1String("name"));
        // A word of the command isn't a new name: `copy cue` is no hit called cue.
        if (known->listed && !text && words.contains(s.mid(i, wordEnd(i) - i).toLower()))
            return out;
        const bool digits = !text && (!slot.at(0).isLetter() || slot.contains(QLatin1Char(':'))
                                      || QStringList({ "cue", "seconds", "s", "times", "number", "n" }).contains(slot));
        for (;;)
        {
            const int end = wordEnd(i);
            const QString w = s.mid(i, end - i);
            if (digits && std::none_of(w.begin(), w.end(), [](QChar c) { return c.isDigit(); }))
                return out;
            once(out, end);
            i = spaces(end);
            if (!text || i >= s.length() || s.at(i) == QLatin1Char(',') || s.at(i) == QLatin1Char('"'))
                return out;
        }
    }

    /** The end of the longest of @a names at @a i (quoted, or whole words);
     *  @a i: none. */
    int name(const QStringList &names, int i) const
    {
        if (s.at(i) == QLatin1Char('"'))
        {
            const int close = int(s.indexOf(QLatin1Char('"'), i + 1));
            const QString q = s.mid(i + 1, (close < 0 ? int(s.length()) : close) - i - 1);
            return names.contains(q, Qt::CaseInsensitive) ? (close < 0 ? int(s.length()) : close + 1) : i;
        }
        int best = 0;
        const QStringView rest = QStringView(s).mid(i);
        for (const QString &n : names)
        {
            if (n.length() <= best || !rest.startsWith(n, Qt::CaseInsensitive))
                continue;
            if (rest.length() > n.length() && !QStringLiteral(" +,").contains(rest.at(n.length())))
                continue;
            best = int(n.length());
        }
        return i + best;
    }
};

bool CommandForm::read(const QString &head, const SlotReader &fits, const LooksReader &looks, Next *next) const
{
    Walk w { head, fits, looks, m_words, next, false, {} };
    const int start = w.spaces(0);
    const int at = w.wordEnd(start);
    // An alias stands for the word, unless a form of its own starts with it.
    QString first = head.mid(start, at - start).toLower();
    const auto own = [&first](const Node &form) { return form.parts.first().text == first; };
    if (std::none_of(m_forms.begin(), m_forms.end(), own))
    {
        if (!m_aliases.contains(first))
            return false;
        first = m_word;
    }
    bool reads = false;
    for (const Node &form : m_forms)
    {
        if (!own(form))
            continue;
        Node rest = form;
        rest.parts.removeFirst();
        w.reads = false;
        for (int to : w.walk(rest, at))
            if (w.spaces(to) >= head.length())
                w.reads = true;
        if (w.reads)
            next->forms << text(form);
        reads |= w.reads;
    }
    return reads;
}
