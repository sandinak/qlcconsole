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
#include <QStringList>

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
/** The jog on the Effect level (spare-keys plan step 4): the effects the
 *  layer's first effect can be swapped for, in turn order -- every effect
 *  of its kind (a colour effect: the colour effects) by name, each
 *  followed by its presets -- and in @p current the one it plays (-1:
 *  none of them). None: no effect, or a WLED device's own. */
QStringList choices(Doc *doc, quint32 cueId, quint32 layerId, int *current = nullptr);
/** That effect swapped for choices()' @p index in this cue: a copy of it
 *  for this cue (the effect it was stays where else it plays) running the
 *  new one, its shared settings (the speed it keeps time with, its
 *  spread...) carried over. One Show Tree step. False: nothing changed. */
bool choose(Doc *doc, quint32 cueId, quint32 layerId, int index);
/** The layer's first effect as the show names it (a copy for one cue
 *  by the effect it was copied as: "Breathe", not "Breathe · 2.0.3 Washes"). */
QString effectName(Doc *doc, quint32 cueId, quint32 layerId);
}

#endif
