/*
  Q Light Controller Plus
  sortmemory.cpp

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

#include <QHeaderView>
#include <QSettings>

#include "sortmemory.h"

#define SETTINGS_SORT QStringLiteral("listsort/%1/")

void SortMemory::remember(QTreeView *tree, const QString &key, int column, Qt::SortOrder order)
{
    tree->sortByColumn(column, order);
    remember(tree->header(), key);
}

void SortMemory::remember(QHeaderView *header, const QString &key)
{
    const QString base = SETTINGS_SORT.arg(key);
    QSettings settings;
    bool ok = false;
    const int column = settings.value(base + QStringLiteral("column")).toInt(&ok);
    // A column the list no longer has: as if nothing was picked.
    if (ok && column >= 0 && column < header->count())
        header->setSortIndicator(column, settings.value(base + QStringLiteral("descending")).toBool()
                                             ? Qt::DescendingOrder : Qt::AscendingOrder);

    // The header has turned its sort over by the time it says it was clicked.
    QObject::connect(header, &QHeaderView::sectionClicked, header, [header, base]() {
        if (header->sortIndicatorSection() < 0)
            return;
        QSettings s;
        s.setValue(base + QStringLiteral("column"), header->sortIndicatorSection());
        s.setValue(base + QStringLiteral("descending"),
                   header->sortIndicatorOrder() == Qt::DescendingOrder);
    });
}
