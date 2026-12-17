/*
  Q Light Controller Plus - qlcconsole
  effectrowsboard.h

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

#ifndef EFFECTROWSBOARD_H
#define EFFECTROWSBOARD_H

#include <QList>
#include <QString>

#include "boardtransport.h"

class Doc;

/* A board's Effect level (BoardTransport::EditHandler) over the layer page's
   effect rows (EffectRows). Its own header so effectrows.h, which the Show
   Tree's headers pull in, needs no board header. */
namespace EffectRowsBoard
{
/** The settings of every effect on layer @p layerId of cue @p cueId that a
 *  fader can set (numbers and lists that count now), in the layer page's
 *  order. */
QList<BoardTransport::EffectSetting> settings(Doc *doc, quint32 cueId, quint32 layerId);
/** A fader there: EffectRows::setParam() for this cue, one undo step a gesture. */
bool set(Doc *doc, quint32 cueId, quint32 layerId, const QString &key, const QString &param, double value);
}

#endif
