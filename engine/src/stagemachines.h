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
     *  @a subCue (-1: what a GO into the step plays). */
    Levels setByStep(const Chaser *list, int step, int subCue = -1) const;
    /** The cue list playing for real, the current production's first */
    const Chaser *playing() const;
    QString heldText(Fixture *fixture, const Chaser *list) const;
    /** Whether forward playback goes to step @a to next; @a wrap: round a
     *  Loop list's end too (a GO, not a jump) */
    static bool isNextStep(const Chaser *list, int to, bool wrap);
    QString moves(const Chaser *list, int step, int subCue, bool jump, bool back) const;

    Doc *m_doc;
    mutable QHash<quint32, Levels> m_setBy;
};

/** @} */

#endif
