/*
  Q Light Controller Plus
  viewerdock.h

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

#ifndef VIEWERDOCK_H
#define VIEWERDOCK_H

#include <QByteArray>
#include <QPointer>
#include <QWidget>

#include "qlcui_export.h"

class VideoViewer;
class QToolButton;
class QLabel;

/** @addtogroup ui_shows
 * @{
 */

/**
 * A VideoViewer with its title bar, docked in a page or moved to a window of
 * its own (a second screen) and put back, as a tab is: Window ▸ Move to Its
 * Own Window / Put Back in Main Window (App::updateWindowMenu() finds every
 * ViewerDock), the ⧉ on its bar, or closing its window. The window's screen,
 * place and size are kept (windowGeometry()).
 *
 * Its place in the page is the page's to show or hide; while it is in its
 * own window the dock itself is hidden (the page closes up the gap).
 */
class QLC_UI_EXPORT ViewerDock final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(ViewerDock)

public:
    /** @p label names it in the Window menu and on its window ("Viewer") */
    ViewerDock(const QString &label, QWidget *parent = nullptr);
    ~ViewerDock();

    VideoViewer *viewer() const { return m_viewer; }
    QString label() const { return m_label; }

    /** @p w on its bar, after the title and before ⧉ and × (the page's own
     *  controls: the Timeline's Rig) */
    void addBarWidget(QWidget *w);

    /** The title bar's text (what is shown, or the label) */
    void setTitle(const QString &text);
    QString title() const;

    /** The window it moves to has @p parent (the main window, whose menu bar
     *  it then shares); none: a window of its own */
    void setWindowParent(QWidget *parent);

    /** In a window of its own now */
    bool isBrokenOut() const { return !m_window.isNull(); }
    /** That window (null: docked) */
    QWidget *floatingWindow() const { return m_window.data(); }

    /** The window's screen, place and size (QWidget::saveGeometry()); the
     *  live one while it is out */
    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

public slots:
    /** Move it to a window of its own (where it was last) */
    void breakOut();
    /** Put it back in its page */
    void putBack();

signals:
    /** The × on its bar: the page hides it */
    void hideRequested();
    /** It moved to its own window (true) or back (false) */
    void brokenOutChanged(bool out);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    QString m_label;
    /** The bar and the viewer: what moves between the page and the window */
    QWidget *m_body;
    QWidget *m_bar;
    QLabel *m_title;
    QToolButton *m_breakButton;
    QToolButton *m_hideButton;
    VideoViewer *m_viewer;
    QPointer<QWidget> m_window;
    QPointer<QWidget> m_windowParent;
    QByteArray m_geometry;
    bool m_puttingBack = false;
};

/** @} */

#endif
