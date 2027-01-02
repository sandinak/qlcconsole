/*
  Q Light Controller Plus - qlcconsole fork
  scriptwatch.h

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

#ifndef SCRIPTWATCH_H
#define SCRIPTWATCH_H

#include <QString>

#include "qlcengine_export.h"

class QJSEngine;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A script that never ends stops what waits for it: an effect's is the whole
 * window (it ticks on the main thread), an RGB Matrix's every matrix there is
 * (they share one thread). While one of these lives, the script its engine
 * runs is stopped once it has run for too long, as an error the caller sees.
 *
 * What counts is the time the script runs on a processor: on a busy computer
 * it waits its turn, and that is not its fault. Held up that way it has five
 * times its allowance, counted by the watching thread as it goes and never
 * read off a clock: a computer that slept stops nothing. Cheap enough for
 * every tick of every effect (a lock; only the watching thread, ten times a
 * second, asks the system).
 */
class QLC_ENGINE_EXPORT ScriptWatch final
{
    Q_DISABLE_COPY(ScriptWatch)

public:
    /** For one call: a tick is over in a millisecond or two; no script that
     *  ends takes seconds. */
    static constexpr int kCallMs = 2000;
    /** For one map of an RGB Matrix: the output waits for it */
    static constexpr int kMapMs = 1000;
    /** For reading a script in, which a slow disk or a busy computer can
     *  make long */
    static constexpr int kLoadMs = 5000;

    /** Every allowance times this (tests, which can't wait that long) */
    static void setPatience(double factor);

    explicit ScriptWatch(QJSEngine *engine, int allowedMs = kCallMs);
    ~ScriptWatch();

    /** It ran out of time and was stopped */
    bool stopped() const;
    /** In words, after a script's name: "it ran for 2 seconds without ..." */
    QString why() const;

private:
    QJSEngine *m_engine;
    int m_allowedMs;
};

/** @} */

#endif
