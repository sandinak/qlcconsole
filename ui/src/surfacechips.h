/*
  Q Light Controller Plus - qlcconsole
  surfacechips.h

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

#ifndef SURFACECHIPS_H
#define SURFACECHIPS_H

#include <QWidget>
#include <QColor>
#include <QIcon>
#include <QMap>
#include <QSet>
#include <QHash>
#include <QPointer>
#include <QMenu>
#include <QStringList>

#include "qlcui_export.h"

class QToolButton;
class QMenu;
class QHBoxLayout;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The footer's ONE chip for every control surface (board Q399): one board
 * says its name ("MaizeDMX", the board's, never its port's "USB 2.0"), two
 * or more "3 Surfaces". Red with a warning sign when a board configured
 * for this computer is missing (unplugged, and the show uses it); yellow
 * with the sign when a configured board has a conflict (a control with two
 * jobs on it, a DAW that may drive it too). The state is never colour
 * alone. Its hover says what is wrong, board by board; with nothing wrong,
 * the boards configured and their modes. A click opens the map (the one
 * board's, else the Control surfaces list); the arrow beside it or a
 * right-click opens a menu of every board, each a submenu: Map, Send to
 * Board Again, Profile, Feedback, Lamp Test, Board Log, its stop guard and,
 * for a board unplugged, Remove from This Show; then Control Surfaces…. An
 * unplugged board that holds only its automatic set-up is not listed. Hidden
 * while there is no board.
 */
class QLC_UI_EXPORT SurfaceChips final : public QWidget
{
    Q_OBJECT

public:
    explicit SurfaceChips(Doc *doc, QWidget *parent = nullptr);

    /** What the chip says of the boards, worst first. */
    enum State { Normal, Conflict, Missing };

    /** The generic controller glyph on the chip. */
    static QIcon boardIcon(const QColor &colour, int size = 14);
    /** The one chip; null while there is no board. */
    QToolButton *chip() const { return m_chip; }
    /** The arrow beside it (the menu); null while there is no board. */
    QToolButton *menuButton() const { return m_menuButton; }
    /** Its words without the warning sign: the board's name, or "N Surfaces". */
    QString chipText() const;
    /** " · Logic Pro": the app that may drive a board here too
     *  (SurfaceSetup::dawNames()), after the chip's words; empty when none. */
    QString sharedWithText() const;
    /** Every board listed is unplugged with only its automatic set-up: the
     *  chip is grey and says Not Connected, without a warning. */
    bool isQuiet() const;
    State state() const { return m_state; }
    /** The sign ahead of the words while the state is not Normal. */
    static QString warningGlyph() { return QStringLiteral("\u26A0"); }
    /** What its hover says. */
    QString hoverText() const;
    /** The universes of the boards it lists (plugged in or missing), ascending. */
    QList<quint32> universes() const;
    /** @p universe's board is plugged in. */
    bool isPlugged(quint32 universe) const;
    /** Each chip's height (the footer's line). */
    void setChipHeight(int h);
    /** The menu that picks a page of @p universe's board; null when the
     *  board has no pages. The caller owns it. */
    QMenu *pageMenu(quint32 universe);
    /** The chip is lit (about a second) after a page change, so a board
     *  with no lamps and no screen still shows it. */
    bool isFlashing(quint32 universe) const { return m_flash.contains(universe); }
    /** The whole menu (the arrow; a right-click has it too, with Hide): each listed board a
     *  submenu, then Control Surfaces…. The caller owns it. */
    QMenu *menu();
    /** @p universe's submenu's content: Map, Send to Board Again, Profile,
     *  Feedback, Lamp Test, Board Log, Page, its stop guard, Remove from
     *  This Show (unplugged only). Null when it is no listed board. The
     *  caller owns it. */
    QMenu *boardMenu(quint32 universe);
    /** The menu opened last (tests); null once closed. */
    QMenu *lastMenu() const { return m_lastMenu; }
    /** The board's name as the chip says it. */
    QString boardName(quint32 universe) const;
    /** Going into Operate, a board whose own default guards its STOP with
     *  Shift but whose setting is off (board Q392): the chip says so in
     *  red, blinking, for kStopWarnMs. */
    bool warnsStop(quint32 universe) const { return m_stopWarn.contains(universe); }
    static constexpr int kStopWarnMs = 10000;

public slots:
    void rebuild();

signals:
    /** Open @p universe's map; UINT_MAX: the Control surfaces list (more than one board). */
    void mapRequested(quint32 universe);
    /** Open @p universe's Board Log (and, for lampTestRequested, start its lamp test). */
    void boardLogRequested(quint32 universe);
    void lampTestRequested(quint32 universe);
    /** Open Control ▸ Control Surfaces…. */
    void controlSurfacesRequested();

private:
    struct Board
    {
        quint32 universe = 0;
        bool plugged = true;
        QString name;           ///< "MaizeDMX"
        QString mode;           ///< "Move", "Cues", empty
        QString layoutName;
        QStringList problems;   ///< what is wrong, in words
        bool missing = false;
        bool conflict = false;
        QStringList daws;       ///< apps that may drive it too ("Logic Pro")
        bool quiet = false;     ///< not connected, and the show has nothing of its own on it
    };
    void popupMenu();
    void fillPages(QMenu *into, quint32 universe);
    const Board *boardOf(quint32 universe) const;
    Doc *m_doc;
    QHBoxLayout *m_box;
    QToolButton *m_chip = nullptr;
    QToolButton *m_menuButton = nullptr;
    QList<Board> m_boards;
    State m_state = Normal;
    QPointer<QMenu> m_lastMenu;
    QSet<quint32> m_flash;
    /** Each universe's latest flash: an earlier flash's second ends no later one early. */
    QHash<quint32, quint64> m_flashSerial;
    int m_height = -1;
    QSet<quint32> m_stopWarn;        ///< boards whose STOP is one key (warnsStop())
    bool m_stopWarnLit = false;      ///< the blink's phase
    class QTimer *m_stopWarnTimer = nullptr;
    int m_stopWarnTicks = 0;
    bool m_queued = false;
};

/** @} */

#endif
