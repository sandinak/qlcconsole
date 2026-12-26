/*
  Q Light Controller Plus
  surfacekeyline.h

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

#ifndef SURFACEKEYLINE_H
#define SURFACEKEYLINE_H

#include <QPointer>
#include <QWidget>

#include "qlcui_export.h"

class QLabel;
class QPushButton;
class SurfaceMaps;
class SurfaceMapView;

/** @addtogroup ui_io
 * @{
 */

/**
 * The key picked on a board, in one line (Control ▸ Control Surfaces…, under
 * the Keys and Key List tabs): the name printed on it, its job, where the
 * job is kept (this show or this computer), Change Its Job… (the same menu a
 * double-click on the drawing opens), Clear, and Undo of the last change. A
 * key whose job points at something deleted says so.
 */
class QLC_UI_EXPORT SurfaceKeyLine final : public QWidget
{
    Q_OBJECT

public:
    explicit SurfaceKeyLine(SurfaceMaps *maps, QWidget *parent = nullptr);

    /** The board whose key it says. */
    void setBoard(quint32 universe);
    /** The line's words, without its colours: "DROP · Fires hit H1". */
    QString text() const;
    QPushButton *changeButton() const { return m_change; }
    QPushButton *clearButton() const { return m_clear; }
    QPushButton *undoButton() const { return m_undo; }
    QLabel *keptLabel() const { return m_kept; }

public slots:
    void refresh();

private:
    SurfaceMaps *m_maps;
    QPointer<SurfaceMapView> m_view;
    quint32 m_universe = 0xFFFFFFFF;
    QLabel *m_key;
    QLabel *m_job;
    QLabel *m_kept;
    QPushButton *m_change;
    QPushButton *m_clear;
    QPushButton *m_undo;
};

/** @} */

#endif
