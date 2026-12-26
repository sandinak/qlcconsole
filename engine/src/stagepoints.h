/*
  Q Light Controller Plus
  stagepoints.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef STAGEPOINTS_H
#define STAGEPOINTS_H

#include <QList>
#include <QPair>
#include <QString>
#include <QVector3D>

#include "qlcengine_export.h"

class MonitorProperties;
class StageTarget;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The key places of a stage a target can go to by name
 * (docs/design/BLOCKING.md, "Moves in a cue"): the nine stage areas, found
 * from the deck and its centre line, and the show's own marks, which are its
 * stage targets that aren't people, lines or hand props. Nothing is stored:
 * a target within reach() of a point is at it.
 */
namespace StagePoints
{
    struct Point
    {
        QString name;                   ///< "DSC", or the mark's own
        QString what;                   ///< "Downstage Centre"; empty for a mark
        QVector3D pos;                  ///< world metres
        quint32 mark = 0xFFFFFFFF;      ///< the stage target it is; none for an area
        bool isMark() const { return mark != 0xFFFFFFFF; }
    };

    /** How close, across the floor, still reads as being there: 6 inches. */
    inline float reach() { return 0.15f; }

    /** What can be a mark: a place, not somebody or something carried. */
    QLC_ENGINE_EXPORT bool canBeMark(const StageTarget *t);
    /** The marks by name, then the areas, upstage right to downstage left; an
     *  area whose name a mark has is that mark. @p except is no place for
     *  itself. */
    QLC_ENGINE_EXPORT QList<Point> all(const MonitorProperties *mp, quint32 except = 0xFFFFFFFF);
    /** The point @p pos is at: the nearest within reach(), else an empty one. */
    QLC_ENGINE_EXPORT Point at(const MonitorProperties *mp, const QVector3D &pos, quint32 except = 0xFFFFFFFF);
    /** @p pos in words: the point's name, else where it is on the stage. */
    QLC_ENGINE_EXPORT QString placeText(const MonitorProperties *mp, const QVector3D &pos,
                                        quint32 except = 0xFFFFFFFF);

    /** The moves that go to mark @p mark, as (target, blocking set). */
    typedef QList<QPair<quint32, quint32>> Moves;
    QLC_ENGINE_EXPORT Moves movesTo(const MonitorProperties *mp, quint32 mark);
    /** The mark went @p by: those moves go along. */
    QLC_ENGINE_EXPORT void carry(MonitorProperties *mp, const Moves &moves, const QVector3D &by);
}

/** @} */

#endif // STAGEPOINTS_H
