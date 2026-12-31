/*
  Q Light Controller Plus
  effecttyped.h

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

#ifndef EFFECTTYPED_H
#define EFFECTTYPED_H

#include <QCoreApplication>

#include "showtreecommand.h"
#include "effectscript.h"

class QLCPalette;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * An effect's settings on the Show Tree's command line, by the names its rows
 * under a layer show (EffectRows): `Steps effect speed 2` for this cue,
 * `palette Sinelon speed 2 runs once` wherever it plays. `speed` is how fast
 * it goes on every effect, whatever its row calls that. The same change as
 * on the row, with its words, limits and undo step.
 */
class EffectTyped
{
    Q_DECLARE_TR_FUNCTIONS(EffectTyped)

public:
    /** What ShowTreeCommand asks and runs (setEffectSettings()). */
    static ShowTreeCommand::EffectSettings settings(Doc *doc);

private:
    /** @a text as a value of @a def, on palette @a p: a number in its range,
     *  a choice's name, a length or a speed in Settings ▸ Units, "2s" for a
     *  rate that is one cycle in 2 s. @a clear: `default`. Returns why not. */
    static QString read(const QLCPalette *p, const EffectScript::ParamDef &def, const QString &text,
                        double *value, bool *clear);
    static bool find(const QLCPalette *p, const QString &name, EffectScript::ParamDef *def);
};

/** @} */

#endif
