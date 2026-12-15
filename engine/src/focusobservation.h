/*
  Q Light Controller Plus
  focusobservation.h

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

#ifndef FOCUSOBSERVATION_H
#define FOCUSOBSERVATION_H

#include <QDateTime>
#include <QVector3D>
#include <QString>
#include <climits>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;

/** @addtogroup engine Engine
 * @{
 */

/**
 * One measurement of a head (docs/design/FLOOR_FOLLOW.md, phase 2): the
 * pan and tilt it was sent and the world point it was seen to land on.
 *
 * Focus keeps the head's offsets; this keeps what they came from, so that
 * two or more points a head was focused to can later fit its offsets (or
 * its place), and so that a camera that sees where a beam lands can add
 * the same record. Focusing a head to a target saves one (FocusSession),
 * the latest per head and target.
 *
 * Kept with the SHOW (MonitorProperties, <FocusObservation> in <Monitor>):
 * the points are the tour rig's own -- an uplight on the measured studio
 * plot -- not a room's. Recording one never marks the show modified; it
 * is saved with the show the next time the show is saved.
 */
struct QLC_ENGINE_EXPORT FocusObservation
{
    /** Where the point came from. Saved as a word, so a newer kind read by
     *  this build is Manual rather than whatever sits at its number. */
    enum Source
    {
        Manual = 0,     ///< a target placed by hand on the plot
        Fixture,        ///< a target on a light (an uplight): its plotted place
        Camera          ///< seen by a camera (not made by anything yet)
    };

    quint32 fixtureId = UINT_MAX;
    quint32 targetId = UINT_MAX;    ///< the target it was focused to, if any
    QVector3D point;                ///< world metres, where it landed
    float panDeg = 0.0f;            ///< fixture degrees sent (0..pan range), offsets in
    float tiltDeg = 0.0f;
    float panOffsetDeg = 0.0f;      ///< the calibration it was sent with
    float tiltOffsetDeg = 0.0f;
    Source source = Manual;
    QDateTime when;

    bool isValid() const { return fixtureId != UINT_MAX; }
    bool operator==(const FocusObservation &o) const;
    bool operator!=(const FocusObservation &o) const { return !(*this == o); }

    static QString sourceToString(Source s);
    static Source stringToSource(const QString &s);

    /** <FocusObservation Fixture= Target= X= Y= Z= (mm) Pan= Tilt=
     *  PanOffset= TiltOffset= Source= When=/> */
    void saveXML(QXmlStreamWriter *doc) const;
    /** From a <FocusObservation> element (the reader on it); false, and
     *  nothing kept, without a fixture. Skips the element either way. */
    bool loadXML(QXmlStreamReader &root);
};

/** @} */

#endif
