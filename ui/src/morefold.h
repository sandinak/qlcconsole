/*
  Q Light Controller Plus
  morefold.h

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

#ifndef MOREFOLD_H
#define MOREFOLD_H

#include <QToolButton>

/** The one "More … (N)" fold (the 0.7 depth plan, D1; UX-86).
 *
 *  A page keeps its Use it and Shape it rows above this row and its Tune it
 *  rows under it. Closed, it reads "More Cue Settings (3) ▸": the count is
 *  how many of them are set away from their default (D2), and with none
 *  set it reads "More Cue Settings ▸". Open, "More Cue Settings ▾". The page
 *  shows or hides its own rows on toggled(); the fold only keeps the words
 *  and remembers, per name, whether it was open for this session, so every
 *  cue page (or every effect) opens the way the person left it.
 *
 *  The Student cue page's fold (Redesign B, stCueMore) is the first user. */
class MoreFold : public QToolButton
{
    Q_OBJECT

public:
    /** @p what is the page's words for its Tune it rows ("Cue Settings").
     *  @p sessionKey names the open state kept for the session; empty keeps
     *  none. */
    explicit MoreFold(const QString &what, const QString &sessionKey, QWidget *parent = nullptr);

    /** How many settings under the fold are set away from their default,
     *  shown while it is closed (none: no number). */
    void setCount(int count);
    int count() const { return m_count; }

    /** Open (the Tune it rows shown) or closed; says toggled() on a change. */
    void setOpen(bool open);
    bool isOpen() const { return isChecked(); }

    /** The open state this session for @p sessionKey (closed until opened). */
    static bool sessionOpen(const QString &sessionKey);
    static void setSessionOpen(const QString &sessionKey, bool open);

private:
    void updateText();

    QString m_what;
    QString m_key;
    int m_count = 0;
};

#endif
