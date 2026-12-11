/*
  Q Light Controller Plus - qlcconsole
  surfacelamps.h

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

#ifndef SURFACELAMPS_H
#define SURFACELAMPS_H

#include <QHash>
#include <QString>
#include <QVariant>

#include "qlcengine_export.h"

class Doc;
class SurfaceLayout;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The lamp rule of every board key (2026-12-11, Branson: "for any board
 * that supports it, indicator lights must be lit (dim if possible) on any
 * functional button"; docs/features/control-surfaces.md, "What a control's
 * light says"):
 *
 *  - Dark: a press would do nothing now (no job, refused in this mode,
 *    nothing to act on).
 *  - Live: a press would act now. Dim where the board can dim; on where
 *    its lamps are on / off only.
 *  - Engaged: what it does is on (a list running, the mode it picks, a
 *    toggle that is on). Bright; the board's blink where live is already
 *    full on (the Mackie boards); on where the board has nothing else.
 *
 * Each writer (ControlMap for the show's and the desk's keys, BoardTransport
 * for a mixer board's strips and transport, SurfacePages for page keys)
 * says only which state a key is in, from the same answer its press reads;
 * wire() turns the state into what the board is sent, from the board's
 * layout ("lampLevels"), so a board's dim, bright and blink live in one
 * place. SurfaceLampWriter sends a state only when it changed.
 */
class QLC_ENGINE_EXPORT SurfaceLamps
{
public:
    enum State
    {
        Dark = 0,   //!< a press would do nothing now
        Live,       //!< a press would act now: dim (or on)
        Engaged,    //!< what it does is on: bright (or the board's blink)
        On          //!< steady full: one step of the console's own blink
    };

    /** The colour of an RGB pad's job (the LPD8 mk2's colours: GO green,
     *  Back amber, STOP red, Shift white, any other job blue). */
    enum Hue { Neutral = 0, Go, Back, Stop, Shift };

    /** One lamp message: InputOutputMap::sendFeedBack()'s value (a MIDI
     *  velocity doubled: the plugin halves it) and the MIDI channel offset
     *  (-1: the control's own, from its profile). */
    struct Wire
    {
        uchar value = 0;
        int midiChannel = -1;
        bool operator==(const Wire &o) const { return value == o.value && midiChannel == o.midiChannel; }
        bool operator!=(const Wire &o) const { return !(*this == o); }
    };

    /** What @p state is sent as on @p channel of a board drawn by
     *  @p layout (invalid layout or no "lampLevels": the app's old levels,
     *  15 and 127 as velocities). */
    static Wire wire(const SurfaceLayout &layout, quint32 channel, State state, Hue hue = Neutral);
    /** The palette index of @p hue (the APCs' and Launchpads' table), its
     *  dim entry when @p dim. */
    static int hueIndex(Hue hue, bool dim);
    /** What a value the board was sent says, read back (the board's map
     *  draws it): Dark, Live or Engaged. */
    static State stateOf(const SurfaceLayout &layout, quint32 channel, uchar value, const QVariant &params);
    /** The value the board's map draws for a lamp the board was sent: as
     *  sent, but a live lamp dim and an engaged one bright whatever the
     *  board shows them as (a Mackie blink is velocity 1). */
    static uchar shownValue(const SurfaceLayout &layout, quint32 channel, uchar value, const QVariant &params);
    /** "dark", "live", "engaged", "on" (logs and tests). */
    static QString stateName(State state);
    /** Whether a live lamp is dimmer than an engaged one on this board
     *  (else on / off: live is on). */
    static bool canDim(const SurfaceLayout &layout, quint32 channel);
};

/**
 * The cached lamp writer: a state is sent to a board key only when it is
 * not what was sent last (a refresh of every key costs nothing on the wire
 * when nothing changed). forget() a board that came back (a replug, a lamp
 * test over): its next set() sends everything. GUI thread only.
 */
class QLC_ENGINE_EXPORT SurfaceLampWriter
{
public:
    explicit SurfaceLampWriter(Doc *doc);

    /** @p state to @p universe's @p channel, unless it is what was sent
     *  (or @p force). True when a message went out. */
    bool set(quint32 universe, quint32 channel, SurfaceLamps::State state,
             SurfaceLamps::Hue hue = SurfaceLamps::Neutral, bool force = false);
    /** The state last sent there (Dark when none). */
    SurfaceLamps::State sent(quint32 universe, quint32 channel) const;
    bool hasSent(quint32 universe, quint32 channel) const;
    /** Every key of @p universe sent again on its next set(). */
    void forget(quint32 universe);
    /** One key: its next set() sends (another writer has it now). */
    void forget(quint32 universe, quint32 channel);
    void clear() { m_sent.clear(); }
    /** How many messages went out (tests: a refresh with nothing new sends none). */
    int messages() const { return m_messages; }

private:
    Doc *m_doc;
    QHash<quint64, int> m_sent;      ///< key -> state | hue << 8
    int m_messages = 0;
};

/** @} */

#endif
