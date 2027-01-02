/*
  Q Light Controller Plus
  outputtape.h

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

#ifndef OUTPUTTAPE_H
#define OUTPUTTAPE_H

#include <QByteArray>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSharedPointer>
#include <QVector>
#include <atomic>

#include "qlcengine_export.h"

class Doc;
class Fixture;

/* The last seconds of the show's light, kept while the show has an effect that
   plays them back: Rewind, Freeze, Stutter, Echo (docs/design/REWIND.md). */

/** What a universe had from a moment on, until the next frame kept. */
struct TapeFrame
{
    qint64 from = 0;        ///< ShowClock::nowMs()
    QByteArray values;      ///< a byte a channel, before the Grand Master
};

/** One universe's tape. The universe writes it as it builds a frame, on its
 *  own thread; effects read it on the main thread. */
class QLC_ENGINE_EXPORT UniverseTape final
{
public:
    /** The most an effect may ask for... */
    static constexpr int kLengthMs = 8000;
    /** ...and what is kept, a little over. */
    static constexpr int kKeptMs = kLengthMs + 500;

    /** The channels that may be recorded, 0xFF or 0 each (none: nothing is).
     *  What was recorded by the old ones goes. */
    void setAllowed(const QByteArray &mask);

    /** @p values as they are at @p now (the first @p size channels). */
    void record(const uchar *values, int size, qint64 now);

    /** Nothing from before now can be played. */
    void erase();

    /** All of it, oldest first (the bytes are shared, not copied). */
    QList<TapeFrame> frames() const;

    /** The frame at @p ms: null when nothing was kept by then. */
    QByteArray at(qint64 ms) const;

    /** When the oldest frame is from; the end of time with none. */
    qint64 begins() const;

    /** @p frames' own at @p ms: the oldest for a moment before it. */
    static QByteArray at(const QList<TapeFrame> &frames, qint64 ms);

private:
    mutable QMutex m_mutex;
    QByteArray m_allowed;
    QByteArray m_scratch;
    QList<TapeFrame> m_frames;
};

/** What of a light is on the tape, and how it is played. */
struct TapeChannel
{
    enum Kind
    {
        Level,      ///< a dimmer
        Emitter,    ///< red, green, blue, white...
        Filter,     ///< cyan, magenta, yellow
        Move,       ///< where it points, its lens: any value between two means something
        Step        ///< a wheel, a gobo, a shutter: a value between two is another thing
    };
    quint32 channel = 0;
    Kind kind = Level;
    bool fine = false;      ///< the low byte of the one before
    /** A shutter's: which of its values are dark (256 of them, 1: dark) */
    QByteArray closed;
};

/** One light's channels: each head's own, and those they share. */
struct TapeLight
{
    QVector<QVector<TapeChannel> > heads;
    QVector<TapeChannel> shared;
    bool isEmpty() const
    {
        for (const QVector<TapeChannel> &h : heads)
            if (!h.isEmpty())
                return false;
        return shared.isEmpty();
    }
};

/** The show's tape: which universes keep one, and what of them. Its owner is
 *  the effects' runner (EffectScriptRunner). */
class QLC_ENGINE_EXPORT OutputTape final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(OutputTape)

public:
    explicit OutputTape(Doc *doc);
    ~OutputTape() override;

    /** Record from now on, or stop and let go of it all. Main thread. */
    void setRunning(bool on);
    bool isRunning() const { return m_running; }

    /** Universes that came or went, a patch that changed: main thread, each
     *  tick while it runs (a compare a universe). */
    void follow();

    /** Goes up as the patch or the universes change: what was read off the
     *  tape before that is another light's. Main thread. */
    int patchVersion() const { return m_patchVersion; }

    /** Nothing from before now can be played (STOP ALL, a mode change). A run
     *  that has started keeps what it holds: whoever erases stops them. */
    void erase();

    /** A scene with an effect is about to write its first frame: what comes
     *  after is not the past of an effect that starts with it. Timer thread. */
    void mark(qint64 now);

    /** What a run plays: the tape up to the moment it was pressed. */
    struct Reel
    {
        QVector<QList<TapeFrame> > universes;
        qint64 pressed = 0;
        /** Universe @p u as it was at @p ms (null: nothing) */
        QByteArray at(int u, qint64 ms) const;
    };
    Reel reel(qint64 now) const;

    /** Universe @p u's frame at @p ms, off the tape as it runs. */
    QByteArray at(int u, qint64 ms) const;
    /** When universe @p u's tape begins (UniverseTape::begins()). */
    qint64 begins(int u) const;

    /** Whether universe @p u's @p channel is kept: a light's, and nobody
     *  else's. Main thread. */
    bool has(int u, int channel) const;

    /** What of @p fx may be on a tape: nothing unless it is a light
     *  (FixtureRest::takesStrobe()), and never a channel that makes fog,
     *  fires something or looks after the lamp. */
    static TapeLight lightOf(const Fixture *fx);

    /** Whether @p fx is a light that has a tape (lightOf() has channels). */
    static bool takes(const Fixture *fx);

    /** The scenes of one GO start one after another. */
    static constexpr int kOneGoMs = 100;
    /** An effect starts this long after its scene, at the most. */
    static constexpr int kStartMs = 250;

private slots:
    void slotPatchChanged();

private:
    void attach();
    void setMasks();

    Doc *m_doc;
    bool m_running = false;
    bool m_patchChanged = false;
    int m_patchVersion = 0;
    QVector<QSharedPointer<UniverseTape> > m_tapes;
    QVector<QByteArray> m_masks;    ///< what each may keep (UniverseTape::setAllowed())
    std::atomic<qint64> m_mark { -1000000 };
};

#endif // OUTPUTTAPE_H
