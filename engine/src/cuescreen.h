/*
  Q Light Controller Plus
  cuescreen.h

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

#ifndef CUESCREEN_H
#define CUESCREEN_H

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

#include "qlcengine_export.h"

class ControlMap;
class QTimer;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The next cue, on the screen of a board that runs the show (the Behringer
 * X-Touch One: SurfaceLayout::showsCues()). Its one scribble strip, two lines
 * of seven characters, says the cue GO plays next: its number, then its name.
 * Its time display says the number of the cue playing.
 *
 * The list is the one the board's GO plays, the Run tab's
 * (ControlMap::runList()), and the next cue is what GO would do
 * (ShowControl::standbyStep()), so a loaded, cut or skipped cue reads right.
 * Stopped by the emergency stop the strip says so, on red.
 *
 * It only writes. It looks ten times a second while such a board is here,
 * on the main thread, and sends only what changed; everything again when the
 * board comes back, is given back by a lamp test, or one of its own keys that
 * draw on the strip was pressed. A board set to Busking has both displays
 * empty.
 */
class QLC_ENGINE_EXPORT CueScreen final : public QObject
{
    Q_OBJECT

public:
    /** Behringer's backlight codes, those used here. */
    enum Colour { Off = 0, Red = 1, White = 7 };

    /** What the board shows. */
    struct Page
    {
        QString top;            //!< the strip's first line
        QString bottom;         //!< its second
        QString now;            //!< the time display: the cue playing
        Colour colour = Off;
        bool operator==(const Page &o) const
        { return top == o.top && bottom == o.bottom && now == o.now && colour == o.colour; }
        bool operator!=(const Page &o) const { return !(*this == o); }
    };

    enum { LineChars = 7, Digits = 10, PollMs = 100, RedrawMs = 400 };

    CueScreen(Doc *doc, ControlMap *map);

    /** What a cue screen says now. */
    Page page() const;
    /** What was sent to @p universe's board last (an empty page: nothing). */
    Page shownOn(quint32 universe) const { return m_shown.value(universe); }
    /** @p universe has a board with a cue screen on it. */
    bool isCueScreen(quint32 universe) const;

    /** @p text as a line of the strip: printable ASCII, accents dropped, cut
     *  and padded to LineChars. */
    static QByteArray line(const QString &text);
    /** The Mackie Control message that writes @p text on line @p row (0, 1)
     *  of every one of its eight strips: the board shows one of them, and
     *  does not say which. */
    static QByteArray lineMessage(const QString &text, int row);
    /** The time display's ten CC values for @p text, leftmost first, a point
     *  on the digit before it; the text ends at the right edge. */
    static QByteArray digits(const QString &text);

public slots:
    /** Sends what changed since it was last sent. */
    void refresh();
    /** Everything again on @p universe's board. */
    void resend(quint32 universe);

private:
    void watch();
    void slotInput(quint32 universe, quint32 channel, uchar value);

    Doc *m_doc;
    ControlMap *m_map;
    QTimer *m_timer;
    QHash<quint32, Page> m_shown;
};

/** @} */

#endif
