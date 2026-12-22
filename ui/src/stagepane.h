/*
  Q Light Controller Plus
  stagepane.h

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

#ifndef STAGEPANE_H
#define STAGEPANE_H

#include <QPointer>
#include <QWidget>
#include <functional>

#include "qlcui_export.h"

class QLabel;
class QPushButton;
class QToolButton;
class QTimer;
class StructureStudioView;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * S (0.7, docs/design/STUDENT_STAGE.md): the stage beside the work. At
 * Student level the Run tab and the Show Tree show the rig -- the Rig
 * Overview's own renderer (StructureStudioView, the whole stage, live
 * output) -- in a pane of the tab, so "did my click do anything?" is
 * answered without managing a window. Three controls under it (View,
 * Fit, the Rig Overview window ⇱), a chip saying what is live, and an
 * amber strip when something keeps the lights off the picture.
 *
 * Not a new tab or model: the same view the Rig Overview draws. It draws
 * only while it is on screen (the view's own live timer), so the levels
 * above Student, where it is hidden, pay nothing.
 */
class QLC_UI_EXPORT StagePane final : public QWidget
{
    Q_OBJECT

public:
    explicit StagePane(Doc *doc, QWidget *parent = nullptr);
    ~StagePane() override;

    /** Shown only at Student level (ShowLevel), and only while @a wanted
     *  (the host's own say: a tab that has room for it). */
    static bool wantedAtThisLevel();

    StructureStudioView *view() const { return m_view; }
    QString liveText() const;
    QString blockedText() const;

    /** What is live, said by the host first (the Timeline: its show
     *  playing). @a source sets @a playing and returns the chip's text,
     *  or an empty string for the pane's own (the Show Tree's cues). */
    void setLiveSource(const std::function<QString(bool *playing)> &source);

    /** A × on its bar (closeRequested()): for a host where it is shown on
     *  request, as the Timeline's. Off by default. */
    void setCloseable(bool closeable);

public slots:
    /** The chip and the strip again (also on a timer while shown). */
    void refresh();

signals:
    /** ⇱ pressed: the Rig Overview's own window. */
    void popOutRequested();
    /** × pressed (setCloseable()): the host hides it. */
    void closeRequested();

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private:
    void setPlaneFromMenu(int plane);

    Doc *m_doc;
    StructureStudioView *m_view = nullptr;
    QLabel *m_live = nullptr;
    QWidget *m_blocked = nullptr;
    QLabel *m_blockedText = nullptr;
    QPushButton *m_blockedFix = nullptr;
    QToolButton *m_plane = nullptr;
    QToolButton *m_fit = nullptr;
    QToolButton *m_popOut = nullptr;
    QToolButton *m_close = nullptr;
    std::function<QString(bool *)> m_liveSource;
    QTimer *m_timer = nullptr;
};

/** @} */

#endif
