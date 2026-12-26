/*
  Q Light Controller Plus
  showclock.cpp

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

#include <atomic>
#include <chrono>

#include "showclock.h"

namespace
{
std::atomic<qint64> s_testMs { -1 };
}

qint64 ShowClock::nowMs()
{
    const qint64 test = s_testMs.load(std::memory_order_relaxed);
    if (test >= 0)
        return test;
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

void ShowClock::setTestMs(qint64 ms)
{
    s_testMs.store(ms, std::memory_order_relaxed);
}
