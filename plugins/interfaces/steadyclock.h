/*
  Q Light Controller Plus
  steadyclock.h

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

#ifndef STEADYCLOCK_H
#define STEADYCLOCK_H

#include <QtGlobal>
#include <chrono>

/**
 * "How long since?" in milliseconds: a clock that only goes forward.
 *
 * The computer's own clock (QDateTime::currentMSecsSinceEpoch()) can be set
 * back while a show runs: the laptop reaches a network and learns the right
 * time, someone corrects it by hand. "Not again for two seconds" then lasts
 * the whole hour it went back: a board's faders stayed put, a replugged
 * board stayed dark, a WLED strip that missed one answer was not asked again.
 *
 * Use this for every span of time. The wall clock is for a date and time
 * someone reads or a file keeps, and such a line says so ("wall clock: ...");
 * steadyclock_test reads the sources and holds everyone to it.
 */
namespace SteadyClock
{
/** Milliseconds since some moment before this program started: never 0, and
 *  no date (don't show it, don't save it). */
inline qint64 ms()
{
    using namespace std::chrono;
    // Ahead by a day: "never" (0) is always long ago, also just after a start.
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() + 86400000;
}
}

#endif // STEADYCLOCK_H
