/*
  Q Light Controller Plus
  mirrorpairs.cpp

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

#include "mirrorpairs.h"

#include <QHash>
#include <algorithm>
#include <cmath>

namespace
{
const double CELL = 0.125;      // metres: a pixel bar's worth of heads a cell

qint64 cellKey(int cx, int cy) { return qint64((quint64(quint32(cx)) << 32) | quint32(cy)); }
int cellOf(double v) { return int(std::floor(v / CELL)); }
}

QVector<int> MirrorPairs::find(const QVector<Head> &heads, double lineX)
{
    const int n = int(heads.size());
    QVector<int> partner(n, -1);

    QVector<int> left;
    for (int i = 0; i < n; ++i)
        if (heads.at(i).placed && std::fabs(heads.at(i).pos.x() - lineX) > 1e-6)
            left << i;

    /* Each round, every head still alone looks for the one nearest its
       mirrored place; two that pick each other are a pair. How far apart two
       are is the same seen from either, and ties go by index, so the nearest
       pair left always picks each other: a round that pairs none is the
       last. */
    const int shells = int(std::ceil(REACH / CELL)) + 1;
    QVector<int> pick(n, -1);
    while (left.size() > 1)
    {
        QHash<qint64, QVector<int>> cells;
        for (int i : std::as_const(left))
            cells[cellKey(cellOf(heads.at(i).pos.x()), cellOf(heads.at(i).pos.y()))] << i;

        for (int i : std::as_const(left))
        {
            const Head &h = heads.at(i);
            const double mx = 2.0 * lineX - h.pos.x(), my = h.pos.y(), mz = h.pos.z();
            const int cx = cellOf(mx), cy = cellOf(my);
            double best = REACH;
            int found = -1;
            auto look = [&](int x, int y) {
                const auto it = cells.constFind(cellKey(x, y));
                if (it == cells.constEnd())
                    return;
                for (int j : *it)
                {
                    const Head &o = heads.at(j);
                    if (o.kind != h.kind || (o.pos.x() > lineX) == (h.pos.x() > lineX))
                        continue;
                    // The sum of the two, so it is exactly the same from either side.
                    const double d = std::hypot(double(h.pos.x()) + double(o.pos.x()) - 2.0 * lineX,
                                                double(o.pos.y()) - my, double(o.pos.z()) - mz);
                    if (d > REACH)
                        continue;
                    if (found < 0 || d < best
                        || (d == best && std::minmax(i, j) < std::minmax(i, found)))
                    {
                        best = d;
                        found = j;
                    }
                }
            };
            for (int r = 0; r <= shells; ++r)
            {
                // Nothing in this shell or beyond can be nearer.
                if (found >= 0 && best < (r - 1) * CELL)
                    break;
                for (int x = cx - r; x <= cx + r; ++x)
                {
                    if (x == cx - r || x == cx + r)
                    {
                        for (int y = cy - r; y <= cy + r; ++y)
                            look(x, y);
                    }
                    else
                    {
                        look(x, cy - r);
                        look(x, cy + r);
                    }
                }
            }
            pick[i] = found;
        }

        QVector<int> alone;
        for (int i : std::as_const(left))
        {
            const int j = pick.at(i);
            if (j < 0)
                continue;               // nobody within reach: nor later, with fewer left
            if (pick.at(j) == i)
                partner[i] = j;
            else
                alone << i;
        }
        if (alone.size() == left.size())
            break;
        left = alone;
    }
    return partner;
}
