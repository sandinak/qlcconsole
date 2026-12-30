/*
  Q Light Controller
  fadechannel.h

  Copyright (c) Heikki Junnila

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

#ifndef FADECHANNEL_H
#define FADECHANNEL_H

#include <QtGlobal>

#include "doc.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * FadeChannel represents one fixture channel that is to be faded from $start to
 * $target, with X steps between, determined by $fadeTime. The actual fading process
 * is controlled by GenericFader, but the $current value is calculated each time
 * by FadeChannel.
 */
class FadeChannel final
{
    /************************************************************************
     * Initialization
     ************************************************************************/
public:
    enum ChannelFlag
    {
        HTP         = (1 << 0),     /** Highest takes precedence */
        LTP         = (1 << 1),     /** Latest takes precedence */
        Fine        = (1 << 2),     /** LSB channel for 16bit fade */
        Intensity   = (1 << 3),     /** Intensity channel (dimmer, RGB, CMY, etc) */
        CanFade     = (1 << 4),     /** Subject to fade transitions */
        Flashing    = (1 << 5),     /** Is flashing */
        Relative    = (1 << 6),     /** Relative position */
        Override    = (1 << 7),     /** Override the current universe value */
        SetTarget   = (1 << 8),     /** Set target to current universe value */
        AutoRemove  = (1 << 9),     /** Automatically remove the channel once target is reached */
        CrossFade   = (1 << 10),    /** Channel subject to crossfade */
        ForceLTP    = (1 << 11),    /** Force LTP for flashing scenes */
        EditOverride = (1 << 12),   /** With Override: an edit preview's scene -- HTP between
                                        such channels in a frame (Universe::writeOverride) */
        Release     = (1 << 13),    /** Let go of by a fader that plays on (GenericFader::
                                        release): fades out like a stop, then goes */
        PastGM      = (1 << 14),    /** With Override: a parked channel, sent past the
                                        Grand Master (Universe::writePastGM) */
        Mix         = (1 << 15),    /** With Override: an effect fading in or out
                                        (setMix()) -- part way from what is under
                                        it this frame to its own value */
        MixHTP      = (1 << 16)     /** With Mix: its own value only adds (the
                                        higher of it and what is under it) */
    };

    /** Create a new FadeChannel with empty/invalid values */
    FadeChannel();

    /** Copy constructor */
    FadeChannel(const FadeChannel& ch);

    /** Create a new FadeChannel and set fixture ID and channel */
    FadeChannel(const Doc *doc, quint32 fxi, quint32 channel);

    /** Destructor */
    ~FadeChannel();

    FadeChannel& operator=(const FadeChannel& fc);

    /** Comparison operator (true if fixture & channel match) */
    bool operator==(const FadeChannel& fc) const;

    /** Get/Set the channel flags listed in ChannelFlag */
    int flags() const;
    void setFlags(int flags);

    /** See m_inert: an inert channel writes nothing, ever. */
    bool isInert() const { return m_inert; }

    /** Add/Remove a single flag */
    void addFlag(int flag);
    void removeFlag(int flag);

    /** Get the Fixture that is being controlled. */
    quint32 fixture() const;

    /** Get the universe of the Fixture that is being controlled. */
    quint32 universe() const;

    /** Add another channel to be handled by this fader */
    void addChannel(quint32 num);

    /** Get the number of channels handled by this fader */
    int channelCount() const;

    /** Get the first (or master) channel handled by this fader */
    quint32 channel() const;
    /** Which of the channels it holds @p channel is, -1: none. */
    int indexOf(quint32 channel) const;

    /** Get the index of the provided $channel. This is useful only
     *  when multiple channels are handled and caller doesn't know
     *  if it is targeting primary or secondary */
    int channelIndex(quint32 channel);

    /** Get (if present) the index of the primary channel this fader relate to */
    quint32 primaryChannel() const;

    /** Get the absolute address for this channel. */
    quint32 address() const;

    /** Get the absolute address in its universe for this channel. */
    quint32 addressInUniverse() const;

    /** With the Mix flag: what is written is @p depth (0..1) of the way
     *  from what is under it (the universe's value so far this frame,
     *  times @p scale) to its own value -- an effect's depth fading in or
     *  out over the look it plays on (EffectScriptRunner). */
    void setMix(float depth, float scale) { m_mixDepth = depth; m_mixScale = scale; }
    float mixDepth() const { return m_mixDepth; }
    float mixScale() const { return m_mixScale; }

protected:
    void autoDetect(const Doc *doc);

private:
    /** Bitmask representing all the channel specificities
      * such as fading, overriding, flashing, etc. */
    int m_flags;

    quint32 m_fixture;
    quint32 m_universe;
    quint32 m_primaryChannel;
    /** The channels it drives, the first the coarse one: at most four,
     *  as its values are 32 bits (8 a channel). Held in place, not in a
     *  QVector: an effect builds a fade channel per channel per tick
     *  (EffectScriptRunner::writeDMX(), 24,000 a tick on a burning rig),
     *  and each one's own heap block was a third of that tick. */
    static constexpr int kMaxChannels = 4;
    quint32 m_channels[kMaxChannels] = {};
    quint8 m_channelCount = 0;
    /** setFadeShape(); in the padding, so a FadeChannel doesn't grow. */
    quint8 m_shape = 0;
    quint32 m_address;
    /* setMix(): its two floats sit in what was padding (here and after
       m_delay), so a FadeChannel stays 96 bytes -- a show holds one per
       channel per fader (the static_assert in fadechannel.cpp). */
    float m_mixDepth = 1.0f;

    /** Cache channel reference for faster lookup */
    const QLCChannel *m_channelRef;

    /************************************************************************
     * Values
     ************************************************************************/
public:

    /** Set starting value. */
    void setStart(uchar value, int index);
    void setStart(quint32 value);

    /** Get starting value. */
    uchar start(int index) const;
    quint32 start() const;

    /** Set target value. */
    void setTarget(uchar value, int index);
    void setTarget(quint32 value);

    /** Get target value. */
    uchar target(int index) const;
    quint32 target() const;

    /** Set the current value. */
    void setCurrent(uchar value, int index);
    void setCurrent(quint32 value);

    /** Get the current value. */
    uchar current(int index) const;
    quint32 current() const;

    /** Get the current value, modified by $intensity. */
    uchar current(qreal intensity, int index) const;
    quint32 current(qreal intensity) const;

    /** Mark this channel as ready (useful for writing LTP values only once). */
    void setReady(bool rdy);

    /** Check if this channel is ready. Default is false. */
    bool isReady() const;

    /** Returns if a channel can be faded or not */
    bool canFade() const;

    /** Set the fade time in milliseconds. */
    void setFadeTime(uint ms);

    /** Get the fade time in milliseconds. */
    uint fadeTime() const;

    /** Hold the start value this long (ms) before the fade begins: a
     *  transition reaching this channel later than others (a wipe across the
     *  stage). setFadeTime() clears it -- set it after. */
    void setDelay(uint ms) { m_delay = ms; }
    uint delay() const { return m_delay; }

    /** The curve the fade follows (FadeShape::Shape): straight unless set.
     *  setFadeTime() makes it straight again -- set it after, so whatever
     *  re-times a channel without a word about curves fades as it always
     *  did. */
    void setFadeShape(int shape) { m_shape = quint8(shape > 0 ? shape : 0); }
    int fadeShape() const { return m_shape; }

    /** Set the elapsed time for this channel. */
    void setElapsed(uint time);

    /** Get the elapsed time for this channel. */
    uint elapsed() const;

    /**
     * Increment elapsed() by $ms milliseconds, calculate the next step and
     * return the new current() value.
     */
    uchar nextStep(uint ms);

    /**
     * Calculate current value based on fadeTime and elapsedTime. Basically:
     * "what m_current should be, if you were given $fadeTime ticks to fade
     * from m_start to m_target when $elapsedTime ticks have already passed."
     *
     * Also, if a channel has been marked ready (isReady() == true), this method
     * returns the target value.
     *
     * @param fadeTime Number of ms to fade from start to target
     * @param elapsedTime Number of ms already spent
     * @return New current value
     */
    uchar calculateCurrent(uint fadeTime, uint elapsedTime);

private:
    quint32 m_start;
    quint32 m_target;
    quint32 m_current;
    bool m_ready;

    /** True when the fixture is an unpatched inventory fixture: the channel
     *  exists (a scene can hold values for it) but has NO real address, so it
     *  must never reach a universe. Kept apart from m_flags because callers
     *  overwrite the flags wholesale. */
    bool m_inert;

    uint m_fadeTime;
    uint m_elapsed;
    uint m_delay = 0;
    float m_mixScale = 1.0f;    //!< setMix(), with m_mixDepth
};

/** @} */

#endif
