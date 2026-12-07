/*
  Q Light Controller Plus
  p1mscreen.h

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

#ifndef P1MSCREEN_H
#define P1MSCREEN_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

#include "qlcengine_export.h"

class ControlMap;
class QTimer;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The iCON P1-M's touchscreen labels (hazard workflow H5, board Q415 A):
 * the Spotters page of its 4 x 4 grid says each spotter's name and state
 * in the words of the phone page and the Run tab (Q414 A).
 *
 * The protocol is iCON iMap's own, ported from studiolive-midi-controller
 * (src/main/surfaces/icon-p1m-labels.ts, branch feat/control-surfaces):
 * iMap writes the P1-M over its fourth MIDI port ("Port 4") in plain SysEx,
 * F0 1D 03 10 07 <cmd> ... F7 -- 0x21 begin, nine 0x25 packets of control
 * assignments, eight 0x26 packets of labels (10 a packet: a style byte, then
 * two 8-character lines; style 1-3 shows one line, 4-7 two), two pitch
 * bends, 0x24 end -- paced 10 ms a message. The P1-M shows it at once and
 * forgets it at power-off, so it is written on every attach. Only label
 * text (and a style byte where a label's line count changes) differs from
 * iMap's factory Logic mode: every assignment is iMap's, so every panel
 * still sends the note qlcconsole's layout expects.
 *
 * The Spotters page is the screen's second iMap page (the Green layer key):
 * its panels send Mackie notes nothing else in qlcconsole uses. Panels
 * Green 1-12 and 14-16 take spotters 1-15 (the show's limit); Green 13 (its
 * note is the old SHIFT panel's, moved to LATCH) says how many are ready.
 *
 * Safety: the writer only writes, and only to Port 4 of a P1-M whose own
 * port is patched and listed now. It never sends input, never reads a
 * reply, and holds nothing; a write is a QTimer step on the main thread
 * (MIDI input arrives on the MIDI threads and never waits for it). It
 * writes nothing while no Spotter status job is on the board, and labels
 * change at most twice a second.
 */
class QLC_ENGINE_EXPORT P1mScreen final : public QObject
{
    Q_OBJECT

public:
    /** A panel's two lines */
    typedef QPair<QString, QString> Label;

    /** Label positions: 5 pages (iMap's layer keys) of 16 panels */
    enum { Positions = 80, PageSize = 16, SpottersPage = 1, SummaryPosition = 28 };
    /** iMap's pace, ms a message; the least time between two writes */
    enum { GapMs = 10, MinIntervalMs = 500 };

    static bool isP1m(const QString &profileName);

    /*********************************************************************
     * The protocol (pure)
     *********************************************************************/
    /** iMap's whole write, with @p labels (position -> two lines) in place
     *  of its own. Empty: iMap's factory labels. */
    static QList<QByteArray> layoutWrite(const QHash<int, Label> &labels = QHash<int, Label>());
    /** The label at @p position in @p write, as two 8-character lines
     *  (padded); invalid when the write has no such packet. */
    static Label labelAt(const QList<QByteArray> &write, int position, bool *ok = nullptr);
    /** The style byte at @p position (-1: no such packet) */
    static int styleAt(const QList<QByteArray> &write, int position);
    /** The note-on note iMap's factory layout gives the panel at
     *  @p position (-1: none, or not a note) */
    static int noteAt(int position);
    /** @p text as a P1-M line: printable ASCII (accents dropped), at most
     *  8 characters, centred in 8 */
    static QString line(const QString &text);

    /** The Spotters page's spotter panels, in order (spotter 1 first) */
    static QList<int> spotterPositions();
    /** Their profile channels (128 + note), in the same order */
    static QList<quint32> spotterChannels();
    /** The Spotters page position of a profile channel (-1: not one) */
    static int spotterPosition(quint32 channel);
    /** "Green 5": what the board calls the panel (its layer key's colour) */
    static QString panelName(int position);

    /** The board's fourth port among @p ports, given its first port's name:
     *  "iCON P1-M Port 1" -> "iCON P1-M Port 4" (macOS, Linux);
     *  "P1-M V1.02" -> "MIDIOUT4 (P1-M V1.02)" (Windows). Empty: none.
     *  Two P1-Ms whose ports share their names: @p nth (0 the first) is
     *  which of the same-named devices, and its Port 4 is the nth of that
     *  name; @p index, when given, is its place in @p ports. */
    static QString portFour(const QString &firstPort, const QStringList &ports, int nth = 0, int *index = nullptr);

    /*********************************************************************
     * The writer
     *********************************************************************/
public:
    P1mScreen(Doc *doc, ControlMap *map);
    ~P1mScreen();

    /** What the Spotters page of the P1-M on @p universe says now (empty:
     *  no Spotter status job is on it, so nothing is written). */
    QHash<int, Label> labelsFor(quint32 universe) const;
    /** A write to @p universe's board is under way */
    bool isWriting(quint32 universe) const;
    /** @p universe's board shows what labelsFor() says now: no write under
     *  way, none waiting its turn and no change not yet looked at */
    bool isCurrent(quint32 universe) const;
    /** Test hook: the pace and the least time between writes, ms */
    void setPacing(int gapMs, int minIntervalMs);

public slots:
    /** Something a label says may have changed: looked at once this turn. */
    void refreshSoon();

signals:
    /** A whole write reached @p universe's board (its lamps are sent
     *  again: a write may reset the panels' lights). */
    void written(quint32 universe);

private:
    struct Board
    {
        QString input;              //!< its own port's name, when written
        QHash<int, Label> last;     //!< what was last written
        bool wrote = false;         //!< our labels are on it now
        bool force = true;          //!< write even if unchanged (an attach)
        bool pending = false;       //!< changed while writing or too soon
        qint64 lastStart = -1;
        QList<QByteArray> queue;
        QString port;
        quint64 generation = 0;     //!< which write a paced step belongs to
        int line = -1;              //!< the plugin line of that port
        bool begun = false;         //!< its begin went out; an end must follow
    };

    void refresh();
    void consider(quint32 universe);
    void startWrite(quint32 universe, const QHash<int, Label> &labels);
    void step(quint32 universe);
    void abandon(quint32 universe, const QString &why);
    /** iMap's end (0x24) to a write begun and not finished, while its port is there */
    void sendEnd(quint32 universe);
    /** The P1-M on @p universe is patched and its port is listed; the
     *  plugin line of its Port 4 in @p line (-1: none) */
    bool attached(quint32 universe, int *line = nullptr, QString *portName = nullptr) const;
    void note(quint32 universe, const QString &text) const;

private:
    Doc *m_doc;
    ControlMap *m_map;
    QHash<quint32, Board> m_boards;
    QHash<quint32, QTimer *> m_timers;
    QTimer *m_soon = nullptr;
    int m_gapMs = GapMs;
    int m_minIntervalMs = MinIntervalMs;
};

/** @} */

#endif
