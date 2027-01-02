/*
  Q Light Controller Plus - qlcconsole
  treecolumns.h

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

#ifndef TREECOLUMNS_H
#define TREECOLUMNS_H

#include <QHeaderView>
#include <QTimer>
#include <QTreeView>

namespace TreeColumns
{
/** The columns (or just @p column) fit what the tree shows, once for all that opens or folds now.
 *  Each fit looks at every row: Expand All fitted them again for each row it
 *  opened, and a big list held the app up for seconds. */
inline void fitSoon(QTreeView *tree, int column = -1)
{
    if (tree->property("columnsFitSoon").toBool())
        return;
    tree->setProperty("columnsFitSoon", true);
    QTimer::singleShot(0, tree, [tree, column]() {
        tree->setProperty("columnsFitSoon", false);
        if (column >= 0)
            tree->resizeColumnToContents(column);
        else
            tree->header()->resizeSections(QHeaderView::ResizeToContents);
    });
}
}

#endif
