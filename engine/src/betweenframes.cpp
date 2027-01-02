/*
  Q Light Controller Plus
  betweenframes.cpp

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

#include "betweenframes.h"
#include "inputoutputmap.h"
#include "doc.h"

BetweenFrames::BetweenFrames(const Doc *doc)
    : m_held(doc != nullptr ? doc->inputOutputMap() : nullptr)
{
    if (m_held != nullptr)
        m_held->m_universeMutex.lock();
}

void BetweenFrames::done()
{
    if (m_held != nullptr)
        m_held->m_universeMutex.unlock();
    m_held = nullptr;
}
