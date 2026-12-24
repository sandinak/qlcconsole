/*
  Q Light Controller Plus
  viewerdock.cpp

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

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QToolButton>
#include <QCloseEvent>
#include <QScreen>
#include <QLabel>

#include "layoutdiagnostics.h"
#include "apputil.h"
#include "videoviewer.h"
#include "viewerdock.h"

ViewerDock::ViewerDock(const QString &label, QWidget *parent)
    : QWidget(parent)
    , m_label(label)
{
    setObjectName(QStringLiteral("viewerDock"));
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("viewerBody"));
    QVBoxLayout *lay = new QVBoxLayout(m_body);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    // The bar: what is shown, then move-to-a-window and hide.
    QWidget *bar = new QWidget(m_body);
    m_bar = bar;
    bar->setObjectName(QStringLiteral("viewerBar"));
    QHBoxLayout *barLay = new QHBoxLayout(bar);
    barLay->setContentsMargins(6, 1, 2, 1);
    barLay->setSpacing(2);
    m_title = new QLabel(label, bar);
    m_title->setObjectName(QStringLiteral("viewerTitle"));
    m_title->setMinimumWidth(40);
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    barLay->addWidget(m_title, 1);

    m_breakButton = new QToolButton(bar);
    m_breakButton->setObjectName(QStringLiteral("viewerBreakOut"));
    m_breakButton->setAutoRaise(true);
    m_breakButton->setText(QStringLiteral("⧉"));     // ⧉
    m_breakButton->setToolTip(tr("Move to Its Own Window (Window menu): a second screen, say"));
    connect(m_breakButton, &QToolButton::clicked, this, [this]()
    {
        if (isBrokenOut())
            putBack();
        else
            breakOut();
    });
    barLay->addWidget(m_breakButton);

    m_hideButton = new QToolButton(bar);
    m_hideButton->setObjectName(QStringLiteral("viewerHide"));
    m_hideButton->setAutoRaise(true);
    m_hideButton->setText(QStringLiteral("×"));      // ×
    m_hideButton->setToolTip(tr("Hide the viewer (a video clip's right-click ▸ Show in Viewer brings it back)"));
    connect(m_hideButton, &QToolButton::clicked, this, &ViewerDock::hideRequested);
    barLay->addWidget(m_hideButton);

    lay->addWidget(bar);
    m_viewer = new VideoViewer(m_body);
    lay->addWidget(m_viewer, 1);
    outer->addWidget(m_body);
}

ViewerDock::~ViewerDock()
{
    // Its window is not its child (the main window's, or none): take it along.
    delete m_window.data();
}

void ViewerDock::addBarWidget(QWidget *w)
{
    QHBoxLayout *lay = qobject_cast<QHBoxLayout *>(m_bar->layout());
    if (lay == nullptr || w == nullptr)
        return;
    w->setParent(m_bar);
    lay->insertWidget(lay->indexOf(m_breakButton), w);
}

void ViewerDock::setTitle(const QString &text)
{
    const QString shown = text.isEmpty() ? m_label : text;
    m_title->setText(shown);
    m_title->setToolTip(shown);
    if (!m_window.isNull())
        m_window->setWindowTitle(shown);
}

QString ViewerDock::title() const
{
    return m_title->text();
}

void ViewerDock::setWindowParent(QWidget *parent)
{
    m_windowParent = parent;
}

QByteArray ViewerDock::windowGeometry() const
{
    return m_window.isNull() ? m_geometry : m_window->saveGeometry();
}

void ViewerDock::setWindowGeometry(const QByteArray &geometry)
{
    m_geometry = geometry;
    if (!m_window.isNull() && !geometry.isEmpty())
        m_window->restoreGeometry(geometry);
}

void ViewerDock::breakOut()
{
    if (!m_window.isNull())
    {
        m_window->raise();
        m_window->activateWindow();
        return;
    }
    QWidget *w = new QWidget(m_windowParent.data(), Qt::Window);
    w->setObjectName(QStringLiteral("viewerWindow"));
    w->setAttribute(Qt::WA_QuitOnClose, false);
    w->setWindowTitle(m_title->text());
    QVBoxLayout *lay = new QVBoxLayout(w);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(m_body);
    m_window = w;
    w->installEventFilter(this);

    // Where it was last (its screen too); first time, beside the main window.
    if (!m_geometry.isEmpty() && w->restoreGeometry(m_geometry))
    {
        // Saved on another computer's screens, say: on one of these.
        AppUtil::ensureWindowOnScreen(w, QSize(160, 120));
    }
    else
    {
        w->resize(640, 400);
        if (QWidget *top = window())
        {
            const QRect avail = top->screen() != nullptr ? top->screen()->availableGeometry() : QRect();
            QRect r(top->geometry().topLeft() + QPoint(40, 40), w->size());
            if (avail.isValid() && !avail.contains(r))
                r.moveCenter(avail.center());
            w->move(r.topLeft());
        }
    }
    m_breakButton->setText(QStringLiteral("↵"));      // ↵
    m_breakButton->setToolTip(tr("Put Back in Main Window"));
    WindowSizeGuard::watch(w);
    hide();             // the page closes up the gap
    m_body->show();
    w->show();
    w->raise();
    w->activateWindow();
    emit brokenOutChanged(true);
}

void ViewerDock::putBack()
{
    if (m_window.isNull() || m_puttingBack)
        return;
    m_puttingBack = true;
    QWidget *w = m_window.data();
    m_geometry = w->saveGeometry();
    w->removeEventFilter(this);
    // Back in its place first, then the window goes.
    layout()->addWidget(m_body);
    m_body->show();
    m_window.clear();
    w->hide();
    w->deleteLater();
    m_breakButton->setText(QStringLiteral("⧉"));
    m_breakButton->setToolTip(tr("Move to Its Own Window (Window menu): a second screen, say"));
    m_puttingBack = false;
    emit brokenOutChanged(false);
}

bool ViewerDock::eventFilter(QObject *obj, QEvent *event)
{
    // Closing its window puts it back, as a tab's does.
    if (obj == m_window.data() && event->type() == QEvent::Close)
    {
        putBack();
        return false;
    }
    return QWidget::eventFilter(obj, event);
}
