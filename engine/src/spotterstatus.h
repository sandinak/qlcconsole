/*
  Q Light Controller Plus
  spotterstatus.h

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

#ifndef SPOTTERSTATUS_H
#define SPOTTERSTATUS_H

#include <QColor>
#include <QList>
#include <QString>

#include "qlcengine_export.h"

class OutputRuleKeeper;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Spotter status (hazard workflow H4, board Q413 A / Q414 A): what each
 * named spotter is doing, in one place, so a board's pad says what the
 * phone page and the Run tab say, in the same words.
 *
 * Eight states, each with a word, a colour and a blink pattern (colour is
 * never the only signal): NO PHONE, SAFE, STANDBY, READY, REFUSED,
 * FIRING, CUT and ARMED (an LSO's Running hazard armed). of() works the
 * state out from the OutputRuleKeeper's published spotter state, read
 * only, on the main thread: never from the output thread's hot path, and
 * it holds, arms and kills nothing.
 *
 * The look is also worked out here for the boards: dialectFor() names how a
 * board's pad takes a colour and a pattern, and cycle() is the sequence of
 * (value, MIDI channel) a status pad is sent -- one entry where the board
 * does the pattern itself (the APC mini mk2's and APC40 mkII's pulse and
 * blink channels, the Launchpads' pulse), a run of entries the console steps
 * through every kTickMs where it does not (the colour plus steady versus
 * dark fallback; a single-colour lamp has only level and blink).
 */
class QLC_ENGINE_EXPORT SpotterStatus
{
public:
    enum State
    {
        NoPhone,    //!< no phone paired or answering for this spotter
        Safe,       //!< present, not holding, nothing called
        Standby,    //!< the call is out, not held yet
        Ready,      //!< held after the call
        Refused,    //!< held before the call: let go and press again
        Firing,     //!< their Burst hazard is out now
        Cut,        //!< let go mid-cue, or cut at the limit
        Armed,      //!< their Running hazard armed (an LSO)
        StateCount
    };

    enum Pattern
    {
        Dark,       //!< off
        Steady,     //!< on, not changing
        Dim,        //!< on, low
        Pulse,      //!< slow pulse (about 2 s a cycle)
        Blink,      //!< slow on-off (about 1 s a cycle)
        FastFlash,  //!< fast on-off (about 0.5 s a cycle)
        Alternate   //!< two colours by turns (about 1 s a cycle)
    };

    /** What one state looks like on a board with RGB pads. */
    struct Look
    {
        State state = NoPhone;
        /** The state's word, as the phone page and the Run tab say it */
        QString word;
        QString colourName;     //!< "red", "green"... ("off" for dark)
        QString patternName;    //!< "steady", "slow pulse"...
        QColor colour;
        QColor altColour;       //!< Alternate's other colour (invalid otherwise)
        Pattern pattern = Dark;
        /** NO PHONE with a call out that needs this spotter: it flashes red */
        bool urgent = false;
        /** The board palette entries (the Akai and Novation 128-colour
         *  tables share them) behind colour and altColour */
        uchar palette = 0;
        uchar paletteAlt = 0;
    };

    /** The state of the named spotter @p id, from @p keeper's published
     *  state. @p needed (when given) says that a Burst hazard on their list
     *  is called and they are not there to answer it. Main thread. */
    static State of(const OutputRuleKeeper *keeper, quint32 id, bool *needed = nullptr);
    /** "NO PHONE", "SAFE", "STANDBY", "READY", "REFUSED", "FIRING", "CUT",
     *  "ARMED" */
    static QString word(State state);
    /** What the state means, for the help and the map's legend */
    static QString meaning(State state);
    /** The look of @p state; @p urgent only for NoPhone. */
    static Look look(State state, bool urgent = false);
    static QList<State> allStates();
    /** "green, steady": the look in words, for a legend and a tooltip */
    static QString lookText(const Look &look);

    /** How a board's pad takes a status. */
    enum Dialect
    {
        /** A level only (a single-colour lamp, a board with no palette, a
         *  pad we have no table for): lit, dim or dark, and the console's
         *  own blink. */
        Plain,
        /** The APC mini mk2's RGB pads: velocity is the colour, the MIDI
         *  channel the behaviour (6 steady at full, pulse, blink). */
        ApcRgb,
        /** The APC40 mkII's RGB pads: the same colours; its channel 0 is the
         *  solid lamp (channels 6 to 10 pulse there), so steady is the
         *  profile's own channel. Pulse and blink channels are as the mini's
         *  and unconfirmed on the board (a bench step checks them). */
        Apc40Rgb,
        /** The Launchpad MK2, Mini MK3 and Pro: velocity is the colour, the
         *  MIDI channel static or pulse; a blink is the console's. */
        LaunchpadRgb,
        /** The iCON P1-M's touchscreen panels (hazard workflow H5): the
         *  words are written on the panel (P1mScreen), so its light has
         *  three levels only, the board's own (a Mackie LED: velocity 0
         *  off, 1 flash, 127 on). Off: not holding, nothing needed; flash:
         *  needs a hand (STANDBY, REFUSED, NO PHONE when called); on:
         *  holding or out (READY, FIRING, ARMED). */
        LabelledPanel
    };
    /** The dialect of the board whose input profile is @p profileName, for a
     *  pad that has an RGB lamp (@p rgbPad: the layout says so; a board with
     *  no drawing, the Launchpads, is taken as having it). */
    static Dialect dialectFor(const QString &profileName, bool rgbPad = true);
    static bool isStatusBoard(const QString &profileName);

    /** One lamp message: what InputOutputMap::sendFeedBack() takes (the
     *  MIDI plugin halves the value; a profile's MIDI channel offset is
     *  @p midiChannel, -1: the control's own). */
    struct PadLamp
    {
        uchar value = 0;
        int midiChannel = -1;
        bool operator==(const PadLamp &o) const { return value == o.value && midiChannel == o.midiChannel; }
        bool operator!=(const PadLamp &o) const { return !(*this == o); }
    };
    /** One step of the console's blink, ms. */
    enum { TickMs = 250 };
    /** Whether the console steps this look itself on this board (so the
     *  pad needs the tick), or the board does it. */
    static bool needsTick(const Look &look, Dialect dialect);
    /** The lamp at step @p tick (any number: it wraps). */
    static PadLamp padLamp(const Look &look, Dialect dialect, int tick = 0);
    /** The whole cycle: one entry for a steady look or one the board does
     *  itself, else a step per tick. Two looks are the same lamp only when
     *  their cycles are equal. */
    static QList<PadLamp> cycle(const Look &look, Dialect dialect);
    /** The pattern a Plain lamp gets for @p state. A plain lamp has no
     *  colour and its dim level may show as on or as off, so only FIRING is
     *  ever steady lit; every other state is dark or a blink (some share
     *  one: said in the help). The job is not offered on such a pad; this
     *  is for a show file that has it there. */
    static Pattern plainPattern(State state, bool urgent);
    /** The light a LabelledPanel (the P1-M) gives @p state: Dark,
     *  FastFlash (the board's flash) or Steady. */
    static Pattern panelPattern(State state, bool urgent);
    /** Words for a Dialect's blink, for the help and the board's setup:
     *  "the board blinks and pulses itself" / "the console blinks it". */
    static QString dialectNote(Dialect dialect);
};

/** @} */

#endif
