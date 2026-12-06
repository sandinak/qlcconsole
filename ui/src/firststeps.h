/*
  Q Light Controller Plus
  firststeps.h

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

#ifndef FIRSTSTEPS_H
#define FIRSTSTEPS_H

#include <QFrame>
#include <QString>

#include "qlcui_export.h"

class QPushButton;
class QVBoxLayout;

/** @addtogroup ui
 * @{
 */

/**
 * What an empty page offers instead of a blank list: a heading, one line on
 * what the page is for, and the first steps as buttons (a new show's
 * Workflow 1: add fixtures to the inventory, a truss or riser, or start
 * from a template). Each button is named for tests and for the help's
 * pictures.
 */
class QLC_UI_EXPORT FirstSteps final : public QFrame
{
    Q_OBJECT

public:
    FirstSteps(const QString &title, const QString &lead, QWidget *parent = nullptr);

    /** A step: a button with @a text and a line saying why under it. */
    QPushButton *addStep(const QString &objectName, const QString &text, const QString &why);

    /** A step that opens File ▸ New from Template at the button. */
    QPushButton *addTemplateStep(const QString &objectName);

private:
    QVBoxLayout *m_steps;
};

/** @} */

#endif
