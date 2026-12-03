/*
  Q Light Controller Plus
  showsongtempo.h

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

#ifndef SHOWSONGTEMPO_H
#define SHOWSONGTEMPO_H

#include <QtGlobal>

/** @addtogroup engine_functions Functions
 * @{
 */

/** A song on the timeline with its own tempo: the audio item's span, its
 *  beats per minute and where its bar 1 beat 1 falls (show time, ms; may
 *  be before the item's start when the downbeat is negative) */
struct ShowSongTempo
{
    quint32 start = 0;
    quint32 end = 0;
    double bpm = 0;
    double originMs = 0;

    double beatMs() const { return 60000.0 / bpm; }
    bool contains(quint32 ms) const { return ms >= start && ms < end; }

    /** Beats from bar 1 beat 1 at show time @p ms (negative before it) */
    double beatAt(double ms) const { return (ms - originMs) / beatMs(); }
    /** The tempo at show time @p ms */
    double bpmAt(double ms) const { Q_UNUSED(ms); return bpm; }
};

/** @} */

#endif
