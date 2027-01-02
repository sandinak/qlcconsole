/*
  Q Light Controller Plus
  stagebeams.h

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

#ifndef STAGEBEAMS_H
#define STAGEBEAMS_H

#include <QByteArray>
#include <QVector3D>
#include <QVector>
#include <QHash>
#include <QMutex>
#include <QSet>

#include "qlcengine_export.h"
#include "beamocclusion.h"
#include "movespeed.h"

class Doc;
class Fixture;
class QLCChannel;
class Universe;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Where the moving lights' beams are on stage now: where each one really
 * points, where it lands, how bright it is and in what colour
 * (docs/design/CATCH.md).
 *
 * Read off the OUTPUT -- the last frame each universe built -- so it is
 * right whatever moves a head: a position effect, a palette's fade, a
 * control pad, Highlight. Levels are the ones before the Grand Master and
 * Blackout (they dim what reacts to a beam too: counted here they would dim
 * it twice); pan, tilt, colour wheels and shutters are as sent, a shutter
 * opened by itself (ShutterAutoOpen) included. In Blind there is no output:
 * the blind look's own values are handed over (setValues()).
 *
 * A head is where it can have GOT to, not where its DMX says: each one is
 * followed at its type's speed (MoveSpeed::Follower), as the rig view draws
 * it, so nothing reacts to a beam that is still on its way.
 *
 * Its beam goes to the first thing it meets: a drape, a wall, a riser, the
 * deck (BeamOcclusion, the same line of sight the follow spot uses).
 *
 * Owned by what runs the effects (EffectScriptRunner; BlindEffects its own),
 * so several effects asking for one head's beam work it out once a tick.
 * Main thread. Nothing is read or worked out until something asks.
 */
class QLC_ENGINE_EXPORT StageBeams
{
public:
    struct Beam
    {
        quint32 fixture = 0xFFFFFFFF;
        int head = -1;              ///< the arm it is (AimSolver::arms()), -1 the whole light
        QVector3D origin;           ///< where it shines from, metres
        QVector3D dir;              ///< unit vector
        QVector3D at;               ///< where it lands (lands), metres
        bool lands = false;         ///< false: up into the air, nothing in its way
        bool onFloor = false;       ///< it lands on something flat: a deck, a riser's top, the floor
        bool moving = false;        ///< the head turns, or did a moment ago (parkedMs()): a wash
                                    ///< that stands on the stage all night is not a moving beam
        float tanHalf = 0.0f;       ///< the tangent of half its beam angle
        float level = 0.0f;         ///< 0..1: how lit, before the Grand Master
        float r = 1.0f, g = 1.0f, b = 1.0f; ///< its colour at full, 0..1

        /** How wide its beam is (its radius, metres) at @p point. */
        float radiusAt(const QVector3D &point) const;
    };

    explicit StageBeams(Doc *doc);

    /** A new tick at @p nowMs, on a clock that only goes on: what was worked
     *  out for the last one is let go. */
    void begin(qint64 nowMs);

    /** The heads of @p fids are watched from @p nowMs, each setting off from
     *  where it was before the GO that asks for it (keep()): a head its cue
     *  snaps elsewhere is followed there, it does not count as there
     *  already. */
    void watch(const QList<quint32> &fids, qint64 nowMs);

    /** What @p universes sent last, kept for watch(): a look with an effect
     *  is about to write its first frame, and the effect itself starts only
     *  once the main thread hears of it, a frame or more later. The first of
     *  several looks started together counts. Any thread. */
    void keep(const QList<Universe *> &universes, qint64 nowMs);

    /** The channel values of @p fids before that GO: valuesOf(), without the
     *  ones that had none. */
    QHash<quint32, QByteArray> before(const QList<quint32> &fids, qint64 nowMs);

    /** Off the stage, from here on: nothing is read from the output, and
     *  every head is where it is first said to be (setValues()). */
    void leaveStage();

    /** Off the stage (Blind): these channel values by fixture stand for the
     *  output, until the next call. */
    void setValues(const QHash<quint32, QByteArray> &values);

    /** The beams of moving light @p fid this tick: one, or one an arm for a
     *  fixture whose heads point on their own (AimSolver::arms()). Empty for
     *  a light that cannot point, one with no place on the plot, one nothing
     *  is patched for, or anything that is not a light. */
    const QVector<Beam> &beamsOf(quint32 fid);

    /** The channel values of @p fx this tick, as Fixture::channelValues()
     *  has them. False when there is none to read. */
    bool valuesOf(const Fixture *fx, QByteArray &values);

    /** Every light of the show that can point: the ones beamsOf() can have
     *  an answer for. Looked up again when the show's lights change. */
    const QList<quint32> &movers();

    /** The stage's line of sight model this tick (never null). */
    const BeamOcclusion::Model &sight();

    /** How lit head @p head of @p fx is by @p values (its own channels) and
     *  in what colour: its dimmer (the fixture's and its own) times its
     *  brightest emitter, 0 with its shutter closed; its colour from its
     *  emitters, CMY mixing and colour wheels, at full. @p head -1: the
     *  whole fixture, the brightest of its heads. */
    static void light(const Fixture *fx, const QByteArray &values, int head,
                      float &level, float &r, float &g, float &b);

    /** Where a beam from @p origin along @p dir lands: the first of the
     *  deck, a riser and what stands in its way (@p model, less
     *  @p exclude). False when it meets nothing within reach(). */
    static bool landing(Doc *doc, const BeamOcclusion::Model &model, const QVector3D &origin,
                        const QVector3D &dir, const QVector<BeamOcclusion::Exclude> &exclude,
                        QVector3D &at, bool &onFloor);
    /** A beam is not followed further than this (metres). */
    static constexpr float reach() { return 60.0f; }
    /** A head that has stood still for this long is parked: longer than a
     *  slow sweep takes to turn round. */
    static constexpr qint64 parkedMs() { return 3000; }

    /** How many beams were worked out since it was made (tests: once a head
     *  a tick, none while nothing asks). */
    quint64 workedOut() const { return m_workedOut; }

private:
    /** Universe @p index's last frame, read once a tick. Null: none yet. */
    struct Frame
    {
        QByteArray before, sent;    ///< before the Grand Master; as sent
        quint64 tick = 0;
    };
    const Frame *frame(quint32 index);
    void step(const Fixture *fx, int head, const QByteArray &values, double &pan, double &tilt);
    /** Head @p head of @p fid points along @p dir now: does it move? */
    bool moves(quint32 fid, int head, const QVector3D &dir);

    /** A tick on the stage as it was before the GO (keep()); with nothing
     *  kept, on the stage now. */
    void beginBefore(qint64 nowMs);
    /** keep(): the last frames before a GO, and when. */
    QMutex m_keptMutex;
    QHash<quint32, Frame> m_kept;
    qint64 m_keptAt = -1;

    struct Head
    {
        QVector<Beam> beams;
        quint64 tick = 0;
    };

    Doc *m_doc;
    quint64 m_tick = 1;
    qint64 m_nowMs = 0;
    QHash<quint32, Frame> m_frames;
    QHash<quint32, QByteArray> m_given;     ///< setValues()
    bool m_offStage = false;
    QHash<quint32, Head> m_heads;
    QHash<quint64, MoveSpeed::Follower> m_followers;
    /** moves(): where a head last pointed when it was seen to turn, when
     *  that was, and when it was last looked at. */
    struct Turn
    {
        QVector3D dir;
        qint64 turned = -1;
        qint64 seen = -1;
    };
    QHash<quint64, Turn> m_turns;
    BeamOcclusion::ModelPtr m_sight;
    quint64 m_sightTick = 0;
    QList<quint32> m_movers;
    QSet<quint32> m_canPoint;               ///< m_movers, to look one up
    quint64 m_moversKey = 0;
    qint64 m_moversAt = -1;
    QByteArray m_scratch;
    QVector<BeamOcclusion::Exclude> m_mounts;
    quint64 m_workedOut = 0;
};

/** @} */

#endif
