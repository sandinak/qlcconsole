/*
  Q Light Controller Plus
  addboarddialog.h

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

#ifndef ADDBOARDDIALOG_H
#define ADDBOARDDIALOG_H

#include <QDialog>

#include "qlcui_export.h"

class Doc;
class QListWidget;

/** @addtogroup ui_io
 * @{
 */

/**
 * Add… in Control ▸ Control Surfaces…: the board types this app draws, one to
 * put in the show without having the board here (SurfaceAutoPatch::addBoard()).
 */
class QLC_UI_EXPORT AddBoardDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit AddBoardDialog(Doc *doc, QWidget *parent = nullptr);

    /** The profile of the type picked; empty: none. */
    QString pickedType() const;
    QListWidget *list() const { return m_list; }

private:
    QListWidget *m_list;
};

/** @} */

#endif
