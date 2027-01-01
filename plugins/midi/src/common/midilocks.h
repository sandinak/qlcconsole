/*
  Q Light Controller Plus
  midilocks.h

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

#ifndef MIDILOCKS_H
#define MIDILOCKS_H

#include <QHash>
#include <QMutex>
#include <QWaitCondition>

/** The input devices a driver may call for. CoreMIDI calls on a thread of its
 *  own, with the device as a bare pointer, and may still be in a call as the
 *  port is closed: a board pulled out mid-message, or the app quitting, freed
 *  the device under it. */
class MidiLiveInputs final
{
public:
    /** @p device may be called for from now on */
    static void add(const void *device)
    {
        QMutexLocker locker(&s_mutex);
        s_calls.insert(device, 0);
    }

    /** Not any more: returns once no call for it is running. Never from
     *  inside read(). */
    static void remove(const void *device)
    {
        QMutexLocker locker(&s_mutex);
        const int running = s_calls.take(device);
        if (running == 0)
            return;
        s_closing.insert(device, running);
        while (s_closing.value(device) > 0)
            s_callDone.wait(&s_mutex);
        s_closing.remove(device);
    }

    /** Run @p reader for @p device, on the driver's thread; false, and not
     *  run, when the device has closed */
    template <typename Reader>
    static bool read(const void *device, Reader reader)
    {
        QMutexLocker locker(&s_mutex);
        const auto call = s_calls.find(device);
        if (call == s_calls.end())
            return false;
        ++call.value();
        locker.unlock();
        reader();
        locker.relock();
        if (s_calls.contains(device))
        {
            --s_calls[device];
            return true;
        }
        --s_closing[device];
        s_callDone.wakeAll();
        return true;
    }

private:
    static inline QMutex s_mutex;
    static inline QWaitCondition s_callDone;
    static inline QHash<const void *, int> s_calls;     ///< open: how many calls run
    static inline QHash<const void *, int> s_closing;   ///< in remove(): how many still do
};

/** Held while the list of output devices changes and an old one goes
 *  (MidiEnumerator::rescan(), the main thread), and while a frame of a
 *  universe that goes out over MIDI is written to one of them (its thread).
 *  Never held while a signal is emitted. */
class MidiOutputsLock final
{
public:
    static QMutex *mutex() { return &s_mutex; }

private:
    static inline QMutex s_mutex;
};

#endif
