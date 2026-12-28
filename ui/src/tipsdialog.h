/*
  Q Light Controller Plus
  tipsdialog.h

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

#ifndef TIPSDIALOG_H
#define TIPSDIALOG_H

#include <QDialog>

#include "qlcui_export.h"

class QTreeWidget;

/** @addtogroup ui UI
 * @{
 */

/**
 * Settings ▸ Appearance ▸ Tips ▸ All Tips… (docs/design/TIPS.md): every tip
 * (Tips::rows()) on a row of its own, to read them all at once (a teacher
 * preparing a class) and to turn one on or off. Each row: its box (ticked:
 * the tip may show), its sentence, the levels it is for, whether it has
 * been seen, and Show Me. A box takes effect at once; Close closes.
 */
class QLC_UI_EXPORT TipsDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit TipsDialog(QWidget *parent = nullptr);

    QTreeWidget *list() const { return m_list; }

    /** The list's columns. */
    enum Column { TipColumn = 0, LevelsColumn, SeenColumn, ShowMeColumn };

private:
    void fill();

    QTreeWidget *m_list = nullptr;
};

/** @} */

#endif
