/*
  Q Light Controller Plus
  blocking.h

  Blocking (docs/design/BLOCKING.md, board Q211): named sets of where the
  stage targets stand, chosen per Show Tree cue. The sets and each target's
  override live on MonitorProperties and StageTarget; this holds what reads
  them in a context -- the thread's scope -- and what a change of the live
  blocking does to the scenes on stage.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef BLOCKING_H
#define BLOCKING_H

#include <QHash>
#include <QList>
#include <QVector3D>
#include <QtGlobal>
#include <climits>
#include "qlcengine_export.h"

class Doc;
class Scene;
class StageTarget;
class Collection;

/** While one is open, every target reader on THIS thread
 *  (MonitorProperties::targetPosition() and all that goes through it) reads
 *  blocking @p set instead of the live one: Blind, the Studio's picker, a
 *  plan view of the cue in edit, Show Review. Scopes nest; the MasterTimer
 *  thread never opens one, so live output only follows the cue that went. */
class QLC_ENGINE_EXPORT BlockingScope
{
public:
    enum Reads
    {
        Recorded,       ///< the cue on its own: no follow spot's flight, no move being tried
        AsItPlays       ///< where a GO into it now has everyone: a flight it carries on, too
    };
    explicit BlockingScope(quint32 set, Reads reads = Recorded);
    /** AsItPlays, for cue @p cue: the follow spots' subjects where a GO into
     *  it starts them (Blocking::startOf()). */
    BlockingScope(Doc *doc, const Collection *cue);
    ~BlockingScope();
    BlockingScope(const BlockingScope &) = delete;
    BlockingScope &operator=(const BlockingScope &) = delete;

    static bool active();
    static quint32 current();
    /** A Recorded scope is open: a cue is read on its own. The thread's
     *  default (below) isn't one. */
    static bool scoped();
    /** Target @p id's place in the open scope's cue, where its start puts it
     *  somewhere else than it stands now. */
    static bool startsAt(quint32 id, QVector3D &at);

    /** The blocking THIS thread reads when no scope is open: the UI sets it
     *  on the main thread to the blocking its views show (the cue in edit,
     *  or a set picked in the Lighting Studio). Unset (every other thread,
     *  and the main thread of a test): the live blocking. */
    static void setThreadDefault(quint32 set);
    static void clearThreadDefault();

private:
    bool m_prevActive;
    bool m_prevRecorded;
    quint32 m_prev;
    QHash<quint32, QVector3D> m_starts;
    const QHash<quint32, QVector3D> *m_prevStarts;
};

namespace Blocking
{
    /** The live blocking went from @p from to @p to: every running scene
     *  with an Aim look at a target that stands somewhere else in one of
     *  them re-aims, over @p fadeMs (the cue's fade in). Main thread. */
    QLC_ENGINE_EXPORT int reaimRunning(Doc *doc, quint32 from, quint32 to, uint fadeMs);

    /** The same for the ones that aim at one of @p targets. */
    QLC_ENGINE_EXPORT int reaimRunningAt(Doc *doc, const QList<quint32> &targets, uint fadeMs);

    /** The follow spot look of @p scene, with the target its Aim look follows. */
    struct Follow
    {
        quint32 target = UINT_MAX;
        bool snaps = false;             ///< Follow Mode: Snap to Target
        bool on() const { return target != UINT_MAX; }
    };
    QLC_ENGINE_EXPORT Follow followOf(const Doc *doc, const Scene *scene);
    /** The ones cue @p cue plays, by the target they follow. */
    QHash<quint32, Follow> followsIn(const Doc *doc, const Collection *cue);

    /** Where a cue starts a target, now that its blocking @p set is up
     *  (the owner's rule, 2026-12-29; docs/design/BLOCKING.md, "The
     *  follow-spot stick"). */
    enum class Start
    {
        Stays,          ///< as it stands: flown on, or where the show has it
        Shown,          ///< where the show has it: the cue places it, or its follow spot snaps
        LastFollowed    ///< where it was last follow spotted: StageTarget::heldIn()
    };
    /** @p before: the blocking the cue before leaves (UINT_MAX: none, it
     *  places nothing). @p follow: the follow spot look the cue has on it. */
    QLC_ENGINE_EXPORT Start startOf(const StageTarget *target, quint32 set, quint32 before, const Follow &follow);

    /** Cue @p cue starts, over @p fadeMs: its blocking goes live and every
     *  target goes where startOf() has it. MasterTimer thread, before its
     *  members start. */
    void startCue(Doc *doc, const Collection *cue, uint fadeMs);

    /** Whether target @p targetId stands somewhere else in @p a than in @p b. */
    QLC_ENGINE_EXPORT bool targetDiffers(Doc *doc, quint32 targetId, quint32 a, quint32 b);
}

#endif // BLOCKING_H
