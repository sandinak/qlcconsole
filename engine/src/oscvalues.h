/*
  Q Light Controller Plus
  oscvalues.h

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

#ifndef OSCVALUES_H
#define OSCVALUES_H

#include <QByteArray>
#include <QString>
#include <QList>

#include "qlcengine_export.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * The named numbers in one OSC datagram (docs/design/LIVE_INPUTS.md): each
 * message's address, its first argument as a number, and the first text after
 * it, the sender's own name for it.
 *
 * It reads what a stranger on the network sent. Every length is checked
 * against what is there before it is used, nothing is kept between calls, and
 * whatever isn't a plain value (a pattern, a blob, no number first, one that
 * is endless or not a number) is left out without spoiling the rest.
 */
namespace OscValues
{
    struct Value
    {
        QString address;        ///< "/studiolive/line/5"
        double value = 0.0;     ///< finite
        QString label;          ///< printable, one line; empty: none sent
    };

    /** The most messages read of one datagram; the rest are left. */
    constexpr int kMostValues = 512;
    /** The longest address, and the longest name kept of what was sent. */
    constexpr int kLongestAddress = 128;
    constexpr int kLongestLabel = 64;
    /** Bundles inside bundles: how many deep. */
    constexpr int kDeepest = 4;

    QLC_ENGINE_EXPORT QList<Value> read(const QByteArray &datagram);

    /** Whether @p address can be one: "/" first, printable, no blanks and
     *  none of OSC's pattern letters, no longer than kLongestAddress. */
    QLC_ENGINE_EXPORT bool isAddress(const QString &address);

    /** @p text as one printable line of at most kLongestLabel letters. */
    QLC_ENGINE_EXPORT QString plainLabel(const QString &text);
}

/** @} */

#endif
