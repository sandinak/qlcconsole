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
#include <QList>
#include <climits>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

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

/**
 * The pan and tilt offsets a head's focus observations agree on (floor
 * follow phase 2, docs/design/FLOOR_FOLLOW.md): each observation says "sent
 * this, it landed there", so on the plot as it is now it implies one pair of
 * offsets; the fit is their mean, and how far each point is then missed says
 * whether they agree. Points that agree to a few centimetres mean the head's
 * place, hang and offsets are right; points missed by much more mean the
 * plot (where the light is, which way it faces) has moved since, or the
 * light was knocked between focuses -- offsets alone cannot fix that.
 *
 * Read-only: nothing is changed on the rig. Made from the show's
 * observations and the head's place on the plot now.
 */
struct QLC_ENGINE_EXPORT FocusFit
{
    quint32 fixtureId = UINT_MAX;
    /** How many observations it was made from (0: the head has none it can
     *  use -- not on the plot, no pan or tilt). */
    int points = 0;
    float panOffsetDeg = 0.0f;      ///< the fitted offsets
    float tiltOffsetDeg = 0.0f;
    float nowPanOffsetDeg = 0.0f;   ///< the offsets the head has now
    float nowTiltOffsetDeg = 0.0f;
    /** With the fitted offsets, how far each point is missed, metres, in
     *  MonitorProperties::focusObservationsFor() order; -1 for one too close
     *  to the head to say. */
    QList<float> missM;
    float meanMissM = 0.0f;
    float worstMissM = 0.0f;

    /** Points closer than this agree (6 in: a beam's hot spot, an uplight's
     *  lens). */
    static constexpr float kAgreeM = 0.15f;

    /** Two or more points: a fit, not just one focus read back. */
    bool isFit() const { return points >= 2; }
    /** A fit whose every point is missed by less than kAgreeM. */
    bool agrees() const { return isFit() && worstMissM < kAgreeM; }
    /** How far the fitted offsets are from the head's own, degrees (the
     *  larger of pan and tilt). */
    float changeDeg() const;

    /** Fit head @p fid from its observations in @p doc's show. */
    static FocusFit fit(Doc *doc, quint32 fid);

    /** Worth taking: a fit that changes the head's offsets by a twentieth
     *  of a degree or more. */
    bool changesOffsets() const { return isFit() && changeDeg() >= 0.05f; }

    /** Take the fit: set the head's pan and tilt offsets to it, as a focus
     *  save does (in a venue, the venue's correction). Only when asked
     *  (never automatic); the caller makes the undo step. Refuses (false,
     *  @p why) without a fit that changes anything, in Operate (the lights
     *  are live), during a scramble practice, and when the head's offsets
     *  are no longer the ones it was fitted against (focused again since:
     *  fit it again). Marks the show modified. */
    bool apply(Doc *doc, QString *why = nullptr) const;
    /** Set head @p fid's offsets as a focus save does: on the rig, and with
     *  a venue applied as its correction there (the show's own calibration
     *  held first). apply() uses it, and an undo of it puts the old ones
     *  back the same way. Marks the show modified. */
    static void setHeadOffsets(Doc *doc, quint32 fid, float panDeg, float tiltDeg);
};

/** @} */

#endif
