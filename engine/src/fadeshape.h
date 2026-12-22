/*
  Q Light Controller Plus
  fadeshape.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef FADESHAPE_H
#define FADESHAPE_H

#include <QCoreApplication>
#include <QString>

/** @addtogroup engine Engine
 * @{
 */

/**
 * How a fade gets from one level to the next: its progress (0..1 of its
 * time) to how far along its levels are (0..1). The ends are the same for
 * every shape, so a fade takes its time and lands on its level whatever its
 * curve. The same curve on a level going up and one going down mirror each
 * other: what one gives up, the other takes.
 */
namespace FadeShape
{
    enum Shape
    {
        Inherit = -1,   //!< a look's: whatever its cue (or scene) has
        Linear = 0,     //!< a straight line, as every fade was before 0.7
        SCurve,         //!< slow off its mark, slow into the next
        EaseIn,         //!< starts slowly, ends at speed
        EaseOut         //!< starts at speed, settles slowly
    };

    inline qreal at(int shape, qreal p)
    {
        switch (shape)
        {
            case SCurve:  return p * p * (3.0 - 2.0 * p);
            case EaseIn:  return p * p;
            case EaseOut: return p * (2.0 - p);
            default:      return p;
        }
    }

    /** In a file: "Smooth", "EaseIn", "EaseOut"; Linear "Straight".
     *  Inherit is never written. */
    inline QString toString(int shape)
    {
        switch (shape)
        {
            case SCurve:  return QStringLiteral("Smooth");
            case EaseIn:  return QStringLiteral("EaseIn");
            case EaseOut: return QStringLiteral("EaseOut");
            default:      return QStringLiteral("Straight");
        }
    }

    /** @p none for anything it doesn't know (a newer build's). */
    inline int fromString(const QString &str, int none = Linear)
    {
        for (int s = Linear; s <= EaseOut; ++s)
            if (str == toString(s))
                return s;
        return none;
    }

    /** What a person reads. */
    inline QString label(int shape)
    {
        switch (shape)
        {
            case SCurve:  return QCoreApplication::translate("FadeShape", "Smooth");
            case EaseIn:  return QCoreApplication::translate("FadeShape", "Ease in");
            case EaseOut: return QCoreApplication::translate("FadeShape", "Ease out");
            default:      return QCoreApplication::translate("FadeShape", "Straight");
        }
    }

    /** What it does, for a tooltip or the help. */
    inline QString hint(int shape)
    {
        switch (shape)
        {
            case SCurve:  return QCoreApplication::translate("FadeShape", "Starts and ends gently: moves and "
                                                                          "crossfades look natural.");
            case EaseIn:  return QCoreApplication::translate("FadeShape", "Starts slowly, then speeds up.");
            case EaseOut: return QCoreApplication::translate("FadeShape", "Starts quickly, then settles slowly.");
            default:      return QCoreApplication::translate("FadeShape", "The same speed all the way.");
        }
    }
}

/** @} */

#endif
