/*
  Q Light Controller Plus
  showclock.h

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

#ifndef SHOWCLOCK_H
#define SHOWCLOCK_H

#include <QtGlobal>

#include "qlcengine_export.h"

/**
 * QElapsedTimer for what plays on the show's time but not on its tick (an
 * effect's wave, a tap's shortest time, Replay's stages). A test that steps
 * the show itself steps this too (setTestMs()), so a slow machine changes
 * nothing it sees.
 */
class QLC_ENGINE_EXPORT ShowClock final
{
public:
    void start() { m_from = nowMs(); }
    void restart() { start(); }
    bool isValid() const { return m_from >= 0; }
    /** ms since start() */
    qint64 elapsed() const { return nowMs() - m_from; }

    static qint64 nowMs();
    /** The time everywhere, by hand; less than 0: the real one again. */
    static void setTestMs(qint64 ms);

private:
    qint64 m_from = -1;
};

#endif
