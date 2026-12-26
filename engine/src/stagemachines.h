/*
  Q Light Controller Plus - qlcconsole
  stagemachines.h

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

#ifndef STAGEMACHINES_H
#define STAGEMACHINES_H

#include <QStringList>
#include <QObject>
#include <QList>
#include <QHash>
#include <QMap>

#include "qlcengine_export.h"

class Doc;
class Chaser;
class Fixture;

/** @addtogroup engine Engine
 * @{
 */

/**
 * What the stage's machines (a curtain, a lift, a turntable: Behaves as
 * Machinery or One-shot) do, in words. They keep their place until a cue or a
 * person moves them, so no cue's look says where they are: held() does ("Main
 * drape: open, held since 1.0.1"), and goMoves() / backMoves() say what the
 * next press would move ("Main drape: open to closed").
 *
 * Nothing here writes to the stage. Asked for on demand, on the main thread;
 * what a scene sets on the machines is kept until the show is next changed.
 */
class QLC_ENGINE_EXPORT StageMachines : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(StageMachines)

public:
    explicit StageMachines(Doc *doc);

    /** Where each machine is, in words, in the show's fixture order. One that
     *  is at zero and that the list playing never sets is left out. */
    QStringList held() const;
    /** The same for one fixture; empty when it is no machine. */
    QString held(quint32 fixtureId) const;

    /** What GO on @a list moves now (the cue loaded, else the next one);
     *  empty: nothing. */
    QString goMoves(const Chaser *list) const;
    /** What Back on @a list moves now; empty: nothing. A one-shot is never
     *  in it: a Back does not fire one again. */
    QString backMoves(const Chaser *list) const;

    /** Where @a fixture is with its channels at @a values: "open", "closed",
     *  "40% open" for a curtain, else each channel by name. */
    static QString poseText(const Fixture *fixture, const QByteArray &values);

    /*********************************************************************
     * Moved by a person (Fixture::isMovedByPerson())
     *
     * No channel says where a curtain pulled by hand is. A cue that moves
     * one calls it, and the call stands ("called open") until somebody
     * says it is done ("open"). GO never waits for that. Live, not saved.
     *********************************************************************/
    /** A move a cue asks a person for */
    struct HandMove
    {
        quint32 fixture = 0xFFFFFFFF;
        quint32 station = 0;    ///< the crew station that moves it (0: none)
        QString name;
        QString to;             ///< poseText() of where it goes
        QString at;             ///< the sub-cue that moves it; empty: the cue itself
        /** "Main drape: pull open", "Main drape: pull open at 1.1.2" */
        QString standbyText() const;
        /** The same for GO: what waits for its sub-cue says so */
        QString goText() const;
    };
    typedef QList<HandMove> HandMoves;
    /** What step @a step of @a list asks for with the list played from its
     *  top: for the paper, and the cues not next. */
    HandMoves handMoves(const Chaser *list, int step) const;
    /** The same for @a steps played in that order from where everything was
     *  last called to: for what is really coming up. */
    QHash<int, HandMoves> handMovesAhead(const Chaser *list, const QList<int> &steps) const;

    /** What the sub-cues still to come in the step @a list is on ask for */
    HandMoves handMovesLeft(const Chaser *list) const;

    /** A move that was called */
    struct HandCall
    {
        HandMove move;
        quint32 serial = 0;     ///< its own: a late Done never lands on a newer call
        quint32 list = 0xFFFFFFFF;  ///< the chaser that called it...
        int step = -1;          ///< ...from this step
        QString cue;            ///< its number
        bool done = false;
    };
    /** The last call of each, in the show's fixture order */
    QList<HandCall> handCalls() const;
    /** Whether the show has machinery a person moves */
    bool hasHandMoved() const;
    /** Whether @a fixture is machinery a person moves */
    static bool isHandMoved(const Fixture *fixture);
    /** Somebody says call @a serial of @a fixture is done. False when it is
     *  not the last call, or was done already. */
    bool confirmHandMove(quint32 fixture, quint32 serial);

    /** What GO / Back on @a list asks people for now, with who gets the
     *  call ("Main drape: pull open (House)"); empty: nothing. */
    QString goCalls(const Chaser *list) const;
    QString backCalls(const Chaser *list) const;

signals:
    /** A move was called, or done */
    void handCallsChanged();

private:
    /** channel -> value, per fixture */
    typedef QHash<quint32, QMap<quint32, uchar> > Levels;

    QList<Fixture *> machines() const;
    /** What the machine's channels are at now; @a htp: those that fall to
     *  zero when nothing sets them. */
    QByteArray levelsNow(Fixture *fixture, QList<quint32> *htp = nullptr) const;
    /** What a function sets on the machines (a scene's, or a collection's
     *  scenes in run order). */
    const Levels &setBy(quint32 functionId) const;
    /** What step @a step of @a list sets on them; with sub-cues, up to
     *  @a subCue (-1: what a GO into the step plays, sub-cues that follow
     *  by themselves too; @a ownLook: not those yet). */
    Levels setByStep(const Chaser *list, int step, int subCue = -1, bool ownLook = false) const;
    /** The cue list playing for real, the current production's first */
    const Chaser *playing() const;
    QString heldText(Fixture *fixture, const Chaser *list) const;
    /** Whether forward playback goes to step @a to next; @a wrap: round a
     *  Loop list's end too (a GO, not a jump) */
    static bool isNextStep(const Chaser *list, int to, bool wrap);
    QString moves(const Chaser *list, int step, int subCue, bool jump, bool back) const;
    /** The step Back on @a list goes to; -1: none */
    static int backStep(const Chaser *list);

    /** Put on @a poses what @a set sets on the machinery people move;
     *  what that asks them for goes to @a moves. */
    void take(const Levels &set, const QString &at, Levels *poses, HandMoves *moves) const;
    /** Step @a step's own look and then its sub-cues, as take() */
    void takeStep(const Chaser *list, int step, Levels *poses, HandMoves *moves) const;
    /** Where everything goes when @a list plays @a step (sub-cue @a subCue)
     *  from where it is now */
    void takeFromNow(const Chaser *list, int step, int subCue, Levels *poses, HandMoves *moves) const;
    /** Call what the list playing has moved since the last look */
    void followHandMoves() const;
    QString callsText(const HandMoves &moves) const;

    Doc *m_doc;
    mutable QHash<quint32, Levels> m_setBy;
    /** handMoves() of a list, per step: forgotten with m_setBy */
    mutable QHash<quint32, QHash<int, HandMoves> > m_handMoves;

    /** Where people were last told to put each, and that call */
    mutable Levels m_handPoses;
    mutable QHash<quint32, HandCall> m_handCalls;
    mutable quint32 m_lastSerial = 0;
    /** The list, step and sub-cue followHandMoves() last saw playing */
    mutable quint32 m_seenList = 0xFFFFFFFF;
    mutable int m_seenStep = -1;
    mutable int m_seenSub = -1;
};

/** @} */

#endif
