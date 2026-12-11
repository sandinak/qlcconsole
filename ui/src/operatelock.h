/*
  Q Light Controller Plus
  operatelock.h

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

#ifndef OPERATELOCK_H
#define OPERATELOCK_H

#include <QCoreApplication>
#include <QKeySequence>
#include <QString>

/**
 * Operate locks the show (Doc::isShowLocked()): the Timeline's clips,
 * markers and tracks take no edits. An edit it refuses says so, in these
 * words, rather than doing nothing (bench R2, 2026-12-11: a Timeline left in
 * Operate read as broken).
 */
namespace OperateLock
{
/** The Design / Operate switch's shortcut (Control ▸ Operate, the mode
 *  button) */
inline QKeySequence modeShortcut()
{
    return QKeySequence(QStringLiteral("CTRL+F12"));
}

/** What a refused edit says in the footer */
inline QString refusedText()
{
    return QCoreApplication::translate("OperateLock",
            "Operate: the show is locked. Switch to Design (the mode button, or %1) to edit.")
        .arg(modeShortcut().toString(QKeySequence::NativeText));
}
}

#endif
