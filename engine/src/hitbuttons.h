/*
  Q Light Controller Plus
  hitbuttons.h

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

#ifndef HITBUTTONS_H
#define HITBUTTONS_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QPair>

#include "qlcengine_export.h"
#include "gamepadrole.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCHitButtons QStringLiteral("HitButtons")

/**
 * The show's hit buttons (owner 2026-12-24): which button of the game
 * controller and of each board fires which hit, the same for the whole
 * show, so a button never moves. They are part of each board type's default
 * layout, beside its GO, Back and STOP: "default layouts per board type that
 * just identify the hits as well as the other buttons".
 *
 * A button has a job: the hit of that number of the cue that is on ("H1" to
 * "H10", ShowTree::Cue::hitNo), or one of the show's other hits -- a song's,
 * a list's, the production's or everywhere's -- by the number it keeps
 * (ShowTree::Cue::hitButton), or nothing. What a job fires at this moment is
 * ShowTreeController::hitOnButton(). A cue with no hit of that number: the
 * button does nothing, never another hit.
 *
 * The buttons and what they do out of the box are buttons(): a board's come
 * from its type's profile (<Role>Hit 3</Role>, <Role>ShowHit 2</Role>), as
 * its other jobs do (SurfaceLayout::roles()), and are found by the profile's
 * name, plugged in or not. A click on a key of the board's drawing gives it
 * another (SurfaceMaps::applyJob()); the show keeps only that. The game
 * controller's (the board kPad) work with RT held, armed (PadRun). A board's
 * are heard through the ControlMap; a key with another job of this
 * computer's, or a trigger put there by hand where the show is now, does
 * that instead. A board set to Busking keeps its hit buttons free for the
 * Virtual Console and hand-made triggers: with two boards, one runs the show
 * and the other is played live. Only what differs from the defaults is saved, as
 * <HitButtons><Board Name="..." For="Busking"/>
 * <Button Board="..." Control="130" Does="H3"/></HitButtons> under the Engine; an older build skips the element.
 */
class QLC_ENGINE_EXPORT HitButtons final : public QObject
{
    Q_OBJECT

public:
    explicit HitButtons(Doc *doc);

    /** A job: Nothing, cueHit(1..kMost) or showHit(1..kMost). */
    static constexpr int Nothing = 0;
    static constexpr int kMost = 10;
    static constexpr int kShowBase = 100;
    static int cueHit(int n) { return n; }
    static int showHit(int n) { return kShowBase + n; }
    static bool isCueHit(int job) { return job > 0 && job <= kShowBase; }
    static bool isShowHit(int job) { return job > kShowBase; }
    /** The number in it: the 3 of H3, or of Show 3. */
    static int numberOf(int job) { return job > kShowBase ? job - kShowBase : job; }
    /** Every job a button can have, Nothing last. */
    static QList<int> jobs();

    /** "H3", "Show 3", "" for Nothing: what a key's label says. */
    static QString shortText(int job);
    /** "The cue's H3", "Show hit 3", "Nothing". */
    static QString jobText(int job);

    /** The game controller, as a board. */
    static QString padBoard() { return QStringLiteral("Game Controller"); }

    struct Button
    {
        QString board;      //!< an input profile's name, or padBoard()
        quint32 control;    //!< its channel there; the pad's: a GamepadRole::Role
        QString name;       //!< as printed ("DROP", "S 3"); the pad's is PadNames'
        int job;            //!< out of the box
    };
    /** Every hit button, board by board, in the order they sit on it. */
    static const QList<Button> &buttons();
    /** The boards of buttons(), the game controller first. */
    static QStringList boards();

    /** What the button is set to in this show (Nothing for one that is no hit button). */
    int job(const QString &board, quint32 control) const;
    /** What it does: job(), or Nothing on a board set to Busking. */
    int liveJob(const QString &board, quint32 control) const
    { return isBusking(board) ? int(Nothing) : job(board, control); }
    int padJob(GamepadRole::Role role) const { return job(padBoard(), quint32(role)); }
    /** The controls of @a board that fire a hit, its own and any changed in this show. */
    QList<quint32> controls(const QString &board) const;
    /** @a control of @a board fires @a job from now on (Nothing: no hit); a key that had it lets go. */
    void setJob(const QString &board, quint32 control, int job);
    /** Whether @a board's hit keys are as its type has them, and back to that. */
    bool isDefault(const QString &board) const;
    void backToDefault(const QString &board);
    /** The first button of @a board with @a job; null: none. */
    const Button *buttonFor(const QString &board, int job) const;

    /** The jobs that differ from the defaults, by board and control. */
    typedef QMap<QPair<QString, quint32>, int> Changes;
    Changes changes() const { return m_changes; }
    /** The boards set to Busking (never the game controller). */
    QStringList busking() const { return m_busking; }
    bool isBusking(const QString &board) const { return m_busking.contains(board); }
    void setBusking(const QString &board, bool busking);
    /** All of it at once. */
    void setChanges(const Changes &changes, const QStringList &busking);

    /** Back to a new show's: the defaults. */
    void reset();

    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &root);

signals:
    void changed();

private:
    static int jobFromRole(const QString &role);
    static int jobFromText(const QString &text, bool *ok);
    static const Button *find(const QString &board, quint32 control);

    Doc *m_doc;
    Changes m_changes;
    QStringList m_busking;
};

/** @} */

#endif
