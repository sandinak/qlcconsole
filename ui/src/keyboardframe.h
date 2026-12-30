/*
  Q Light Controller Plus - qlcconsole
  keyboardframe.h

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

#ifndef KEYBOARDFRAME_H
#define KEYBOARDFRAME_H

#include <QWidget>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * A frame around a part of the window that takes keys (the Show Tree's tree,
 * its Library, a command line): outlined while that part has the keyboard, so
 * it can be seen where Return and Delete go. Its two pixels are always there,
 * so nothing moves when the outline comes and goes, and it is beside the part,
 * not over it: a tree scrolls as fast as without.
 */
class QLC_UI_EXPORT KeyboardFrame final : public QWidget
{
    Q_OBJECT

public:
    /** Around @a inside, which it takes. */
    KeyboardFrame(QWidget *inside, QWidget *parent);

    /** @a inside, or a field in it (a row's name being changed), has the
     *  keyboard. */
    bool hasKeyboard() const { return m_has; }
    /** Off: a frame around this one has the outline, and it takes no room. */
    void setOutlining(bool on);
    /** The outline's colour: the theme's highlight, brought out where it is
     *  too near the window's own (3:1, WCAG 1.4.11). */
    QColor colour() const;

protected:
    void paintEvent(QPaintEvent *ev) override;

private:
    void follow(QWidget *focus);

    QWidget *m_inside;
    bool m_has = false;
    bool m_outlining = true;
};

/** @} */

#endif
