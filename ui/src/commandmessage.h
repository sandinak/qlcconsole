/*
  Q Light Controller Plus - qlcconsole
  commandmessage.h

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

#ifndef COMMANDMESSAGE_H
#define COMMANDMESSAGE_H

#include <QLabel>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * What a command line answers, in a row of its own over the line, as a
 * terminal's answers are over its prompt. All the width of the bar, so a
 * sentence is read on one row; longer, it wraps. With nothing to say it takes
 * no room: the bar is at the bottom of the window, so the line itself stays
 * where it is and only the lists over it grow or shrink by a row.
 */
class QLC_UI_EXPORT CommandMessage final : public QLabel
{
    Q_OBJECT

public:
    explicit CommandMessage(QWidget *parent);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    int heightForWidth(int width) const override;
};

/** @} */

#endif
