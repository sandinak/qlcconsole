/*
  Q Light Controller Plus
  sortmemory.h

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

#ifndef SORTMEMORY_H
#define SORTMEMORY_H

#include <QString>
#include <QTreeView>

class QHeaderView;

/** @addtogroup ui UI
 * @{
 */

/** The sort a person picks by clicking a list's column header, kept from one
 *  start to the next. It is how they like to read the list, so it is theirs
 *  on this computer (QSettings), never the show's. A list whose order means
 *  something (Plot Layers, a cue list) does not use this. */
namespace SortMemory
{
    /** Sort @p tree as it was last left under @p key, or by @p column in
     *  @p order the first time; from then on a click on its header is kept.
     *  Only a click: a sort the program does is not a choice. */
    void remember(QTreeView *tree, const QString &key,
                  int column = 0, Qt::SortOrder order = Qt::AscendingOrder);

    /** The same for any header: shows the kept sort on @p header, which sorts
     *  its view if that has sorting on. With no choice kept yet the header is
     *  left as it is. */
    void remember(QHeaderView *header, const QString &key);
}

/** @} */

#endif
