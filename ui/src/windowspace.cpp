/*
  Q Light Controller Plus
  windowspace.cpp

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

#include <QApplication>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QEvent>

#include "windowspace.h"

namespace
{
int s_kept = 0;
int s_tied = 0;
QPointer<QObject> s_watcher;

class ShowWatcher final : public QObject
{
public:
    using QObject::QObject;

    /** Tying a window puts it on the screen, so not before Qt has: once the
     *  event loop runs again, which an exec() does at once. */
    static void tieOnceShown(QWidget *w, QWidget *under)
    {
        QPointer<QWidget> below(under);
        QTimer::singleShot(0, w, [w, below]() {
            if (below == nullptr || !w->isVisible() || !below->isVisible())
                return;
            ++s_tied;
            WindowSpace::keepAbove(w, below);
        });
    }

    bool eventFilter(QObject *obj, QEvent *e) override
    {
        /* Show comes after the native window exists and before it is
           ordered in, every time it is shown -- also after Qt made a new
           NSWindow for it (a flag change). */
        if (e->type() == QEvent::Show && obj->isWidgetType())
        {
            QWidget *w = static_cast<QWidget *>(obj);
            if (WindowSpace::staysWithParent(w))
            {
                ++s_kept;
                WindowSpace::keepOnParentSpace(w);
            }
            if (QWidget *under = WindowSpace::opensOver(w))
                tieOnceShown(w, under);
        }
        return false;
    }
};
} // namespace

bool WindowSpace::staysWithParent(const QWidget *w)
{
    return w != nullptr && w->isWindow() && w->windowType() == Qt::Dialog
           && w->parentWidget() != nullptr;
}

QWidget *WindowSpace::opensOver(const QWidget *w)
{
    if (w == nullptr || !w->isWindow() || !w->isModal()
        || (w->windowType() != Qt::Dialog && w->windowType() != Qt::Sheet))
        return nullptr;
    // Shown as macOS's own panel (a question, a file dialog): it isn't on
    // the screen itself.
    if (w->testAttribute(Qt::WA_DontShowOnScreen))
        return nullptr;
    // At its Show event a dialog is not the active modal one yet.
    QWidget *under = QApplication::activeModalWidget();
    if (under == w || under == nullptr || !under->isVisible())
        return nullptr;
    return under;
}

int WindowSpace::tiedCount()
{
    return s_tied;
}

void WindowSpace::install()
{
    if (s_watcher != nullptr || qApp == nullptr)
        return;
    s_watcher = new ShowWatcher(qApp);
    qApp->installEventFilter(s_watcher);
}

bool WindowSpace::isInstalled()
{
    return s_watcher != nullptr;
}

int WindowSpace::keptCount()
{
    return s_kept;
}

#ifndef Q_OS_MACOS
bool WindowSpace::keepOnParentSpace(QWidget *)
{
    return false;
}

bool WindowSpace::keepAbove(QWidget *, QWidget *)
{
    return false;
}

bool WindowSpace::isAbove(QWidget *, QWidget *)
{
    return false;
}
#endif
