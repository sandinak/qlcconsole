/*
  Q Light Controller Plus - qlcconsole
  messagelog.h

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

#ifndef MESSAGELOG_H
#define MESSAGELOG_H

#include <QList>
#include <QObject>
#include <QString>
#include "qlcui_export.h"

/**
 * What the app has said lately, with when: every message of the footer
 * (FooterBar) and of the line above the tabs, newest last. Show readiness
 * lists it under Recent messages, so a line that was gone before it was
 * read can still be read (owner, 2026-12-23: "I lost an error line I
 * missed").
 *
 * A problem (a press refused, a device gone) is not seen until somebody
 * dismisses it or opens that list: until then the footer counts it.
 */
class QLC_UI_EXPORT MessageLog final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kSize = 300;
    /** The same words again within this long are one entry, counted (ms). */
    static constexpr qint64 kRepeatMs = 120000;

    struct Entry
    {
        qint64 id = 0;          ///< from 1; 0 is no entry
        qint64 msecs = 0;       ///< since the epoch; the last time it was said
        QString text;
        bool problem = false;
        bool seen = true;       ///< a problem: false until dismissed or listed
        int count = 1;
    };

    static MessageLog *instance();

    /** Keep @p text. The same words as a problem not seen yet, or as the
     *  last entry within kRepeatMs, are counted on it instead (a problem's
     *  words shown a second time as a plain line are not said again).
     *  Returns the entry's id (0 for no text). */
    qint64 add(const QString &text, bool problem);

    /** Oldest first. */
    QList<Entry> entries() const { return m_entries; }
    Entry entry(qint64 id) const;
    /** Problems nobody has seen, leaving out @p except. */
    int unseenProblems(const QList<qint64> &except = QList<qint64>()) const;

    void markSeen(qint64 id);
    /** The problem that says @p text is over (what it asked for is done):
     *  nobody needs to see it any more. Its line stays in the list. */
    void markAnswered(const QString &text);
    void markAllSeen();
    void clear();

    /** "16:12:37  X-Touch INT dropped off USB  (3 times)". */
    static QString line(const Entry &e);

signals:
    void changed();
    /** @p text was said (each time, a repeat too). */
    void added(const QString &text, bool problem);

private:
    MessageLog();

    QList<Entry> m_entries;
    qint64 m_lastId = 0;
};

#endif
