/*
  Q Light Controller Plus
  foldstrip.h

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

#ifndef FOLDSTRIP_H
#define FOLDSTRIP_H

#include <QAbstractButton>

/** @addtogroup ui UI
 * @{
 */

/**
 * What folds a pane away and brings it back: an arrow at the pane's top left
 * corner while it is open, and, folded, all that is left of it: a thin strip
 * with the arrow the other way and the pane's name. The arrow is in the same
 * place both ways, so a second click takes the first one back.
 */
class FoldStrip final : public QAbstractButton
{
public:
    /** @p name is the pane's, on the strip; @p folds: this one is the arrow
     *  in the open pane, with no words */
    FoldStrip(const QString &name, bool folds, QWidget *parent);

    /** A pane beside its neighbour folds to its left edge (true); one under
     *  it folds down to a line (false) */
    void setSideways(bool sideways);
    bool isSideways() const { return m_sideways; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *event) override;
    bool event(QEvent *event) override;

private:
    /** The arrow's box: square, as wide as the strip */
    int box() const;

    bool m_folds;
    bool m_sideways = true;
};

/** @} */

#endif
