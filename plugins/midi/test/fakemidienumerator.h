/*
  Q Light Controller Plus
  fakemidienumerator.h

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

#ifndef FAKEMIDIENUMERATOR_H
#define FAKEMIDIENUMERATOR_H

#include <QStringList>

class MidiInputDevice;

/**
 * Boards that are not there, behind the plugin's own MidiEnumerator: the
 * test's build has fakemidienumerator.cpp in place of the system's
 * (CoreMIDI, ALSA, Windows), so the real MidiPlugin runs with no driver.
 */
namespace FakeMidi
{
/** The boards the next rescan finds, in this order. */
void list(const QStringList &boards);
/** The input of @p board as last listed; null: not there. */
MidiInputDevice *input(const QString &board);
}

#endif
