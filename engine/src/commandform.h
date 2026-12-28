/*
  Q Light Controller Plus
  commandform.h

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

#ifndef COMMANDFORM_H
#define COMMANDFORM_H

#include <QStringList>
#include <QList>
#include <QSet>
#include <functional>

#include "qlcengine_export.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * The form of a command, read from the text `help` shows for it
 * (ShowTreeCommand::Word::syntax): what may come next after the part of the
 * line that is typed. So a word completes from the row that says how it is
 * typed, and from nothing else.
 *
 * How a form is written:
 *   copy cue <cue> to <cue> | copy layer <layer> to <cue>
 *                     each way to say it, whole, from the command's word on
 *                     (one that starts otherwise stands in place of the last
 *                     part of the one before: target <target> to <mark> | home)
 *   [ ]               may be left out
 *   a|b               one of these words
 *   <cue>             a name or a value: Slot says what fits there
 *   "name"            a name that is typed
 *   <groups>          several, one after another or joined with +
 *   …                 again and again
 *   … -- then …       what goes on after every way before it
 *   <attribute> <value>…   a whole line of looks
 */
class QLC_ENGINE_EXPORT CommandForm
{
public:
    /** What fits a <slot>. */
    struct Slot
    {
        QStringList names;      //!< the show's own that fit
        bool listed = false;    //!< names are known for it (there may be none)
        bool free = true;       //!< something that isn't in names reads too
        QString lead;           //!< a word that may stand before it (move cue 1.0.1 …)
    };
    /** What may come next. */
    struct Next
    {
        QStringList words;      //!< the grammar's own
        QStringList places;     //!< slots, as the form names them ("cue", "seconds", "\"name\"")
        QStringList forms;      //!< the ways to say it that the line so far goes along
    };
    using SlotReader = std::function<Slot(const QString &slot)>;
    /** A line of looks from character @a at on: does it read? It says itself
     *  what comes next. */
    using LooksReader = std::function<bool(int at)>;

    CommandForm() = default;
    /** @a syntax of @a word (@a aliases say the same). */
    CommandForm(const QString &syntax, const QString &word, const QStringList &aliases);

    /** Has it a form that starts with its word? (A look's hasn't: `<groups>
     *  colour <palette>`.) */
    bool isValid() const { return !m_forms.isEmpty(); }
    /** For a look's word: the plain words its value may be (`<groups> cross
     *  swap|mirror | none`: swap, mirror, none). */
    QStringList valueWords() const { return m_valueWords; }

    /** Read @a head, whole words from the command's on; false: no form goes
     *  so. @a next: what may follow. */
    bool read(const QString &head, const SlotReader &fits, const LooksReader &looks, Next *next) const;

private:
    struct Node
    {
        enum Kind { Word, Place, Row, OneOf, Optional, Again, Looks, Anything };
        Kind kind = Word;
        QString text;
        QList<Node> parts;
    };
    struct Parser;
    struct Walk;
    /** @a n as it is written. */
    static QString text(const Node &n);
    /** The words in @a n, into @a out. */
    static void wordsIn(const Node &n, QSet<QString> *out);

    QString m_word;
    QStringList m_aliases;
    QList<Node> m_forms;            //!< each a Row that starts with a Word
    QSet<QString> m_words;          //!< every word of them, but the first
    QStringList m_valueWords;
};

/** @} */

#endif
