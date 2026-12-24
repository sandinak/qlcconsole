/*
  Q Light Controller Plus - qlcconsole
  hazardmarks.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef HAZARDMARKS_H
#define HAZARDMARKS_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QLCFixtureDef;
class QLCFixtureMode;
class QLCChannel;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCHazard QStringLiteral("Hazard")

/** What a fixture definition says is dangerous about its fixture
 *  (docs/design/HAZARD_MARKS.md): its kind of hazard, and for each channel
 *  the values at which it can cause output.
 *
 *  A channel nobody has reviewed is dangerous at EVERY value: one with no
 *  entry, one whose entry is not confirmed, one renamed since, one whose
 *  entry cannot be read. So nothing gets looser by itself.
 *
 *  What confirming every channel says: with each of them outside its output
 *  ranges, nothing comes out of the unit. */
class QLC_ENGINE_EXPORT HazardMarks final
{
public:
    enum Kind
    {
        NoHazard = 0,   ///< the definition does not say
        Running,        ///< armed, then on until the Kill: a laser, fog, haze
        Burst           ///< only while the Hold is held: flame, CO2, confetti
    };

    struct Range
    {
        int min = 0;
        int max = 255;
        bool operator==(const Range &o) const { return min == o.min && max == o.max; }
        bool operator!=(const Range &o) const { return !(*this == o); }
    };

    struct Channel
    {
        /** A person confirmed it */
        bool reviewed = false;
        /** Nobody has said whether it is off at 0: it cannot be confirmed */
        bool zeroUnknown = false;
        /** Where it can cause output; none: never */
        QList<Range> output;

        /** Inside one of its ranges (whether confirmed or not) */
        bool inRange(int value) const;
        /** Sorted, clamped to 0-255, those that touch joined into one */
        void normalize();
        bool operator==(const Channel &o) const
        { return reviewed == o.reviewed && zeroUnknown == o.zeroUnknown && output == o.output; }
        bool operator!=(const Channel &o) const { return !(*this == o); }
    };

    Kind kind = NoHazard;
    /** Where it was taken from: "User manual rev. 3, p. 12" */
    QString source;
    /** By the channel's name in the definition */
    QMap<QString, Channel> channels;

    bool isHazard() const { return kind != NoHazard; }
    bool operator==(const HazardMarks &o) const
    { return kind == o.kind && source == o.source && channels == o.channels; }
    bool operator!=(const HazardMarks &o) const { return !(*this == o); }

    /** Whether channel @p name at @p value can cause output: true too when
     *  nobody has reviewed the channel. */
    bool canCauseOutput(const QString &name, int value) const;
    /** The value that turns channel @p name off: 0 when that is off, else
     *  the lowest that is. @p known false (and 0) when none is known. */
    int offValue(const QString &name, bool *known = nullptr) const;
    /** Every channel in @p names is reviewed */
    bool allReviewed(const QStringList &names) const;

    /** The stricter of two: a Burst over a Running, a channel's ranges
     *  together, and a channel only one of them reviewed is not reviewed.
     *  One that says no hazard at all leaves the other as it is. */
    static HazardMarks stricter(const HazardMarks &a, const HazardMarks &b);

    /** What definition @p def itself declares in @p mode (null: in any mode):
     *  its marks, and at least a Running hazard for a laser of class 3R and
     *  up, of class Unknown, or of type Laser with no class said. With the
     *  other copy of the definition (QLCFixtureDef::otherCopyHazard()), the
     *  stricter of the two. A guess from a name is never in here. */
    static HazardMarks declaredBy(const QLCFixtureDef *def, const QLCFixtureMode *mode = nullptr);

    /** A type Laser whose definition gives no laser class in @p mode */
    static bool isUnclassedLaser(const QLCFixtureDef *def, const QLCFixtureMode *mode);

    /** What to propose for @p ch of @p def, for a person to confirm: never
     *  reviewed. @p why says what it was read from. Off at 0 is proposed
     *  only where the definition says so. */
    static Channel suggestion(const QLCFixtureDef *def, const QLCChannel *ch, QString *why = nullptr);

    /** <Hazard> in a definition; nothing written when it says nothing */
    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &doc);
};

/** @} */

#endif
