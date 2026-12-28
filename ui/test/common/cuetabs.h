/*
  Q Light Controller Plus
  cuetabs.h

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

#ifndef CUETABS_H
#define CUETABS_H

#include <QStringList>
#include <QListWidget>
#include <QTabBar>
#include <QTest>
#include <QToolButton>

#include "showtreeview.h"

/* The cue page is tabbed (Edit | Tracking | Timing) wherever it
 * shows: a test that uses a field the way a person does clicks the tab that
 * holds it first, with the mouse. True: @a w's tab is the current one (or
 * the page has no tabs up, so every row is there). */
/* Why the last clickCueTabOf() failed (empty after a success). */
inline QString &cueTabWhy()
{
    static QString why;
    return why;
}

/* At Student and Standard the cue page keeps its Tune it rows behind More
 * Cue Settings (the depth plan, D1): a person after one of them opens it,
 * with the mouse, as they would. */
inline void openCueFoldFor(ShowTreeView *view, const QWidget *w)
{
    // The layers, behind their one line ("4 layers here, 4 tracked in").
    QToolButton *layers = view->findChild<QToolButton *>(QStringLiteral("stCueLayersFold"));
    if (w == view->cueLayerList() && layers != nullptr && !layers->isChecked())
    {
        if (layers->isVisible())
            QTest::mouseClick(layers, Qt::LeftButton);
        else
            layers->setChecked(true);
    }
    if (!view->foldedCuePage() || w->isVisibleTo(view))
        return;
    QToolButton *more = view->findChild<QToolButton *>(QStringLiteral("stCueMore"));
    if (more == nullptr || !more->isVisibleTo(view) || more->isChecked())
        return;
    if (more->isVisible())
        QTest::mouseClick(more, Qt::LeftButton);
    else
        view->setCueMoreOpen(true);
}

inline bool clickCueTabOf(ShowTreeView *view, const QWidget *w)
{
    cueTabWhy().clear();
    if (view == nullptr || w == nullptr)
    {
        cueTabWhy() = w == nullptr ? QStringLiteral("no widget") : QStringLiteral("no view");
        return false;
    }
    const int tab = view->cueTabOf(w);
    QTabBar *bar = view->findChild<QTabBar *>(QStringLiteral("stCueTabs"));
    if (tab < 0 || bar == nullptr || !view->cueTabsShown())
    {
        openCueFoldFor(view, w);
        return true;
    }
    auto state = [bar, tab, w]() {
        QStringList tabs;
        for (int i = 0; i < bar->count(); ++i)
            tabs << QStringLiteral("%1%2%3[%4,%5 %6x%7]").arg(bar->tabText(i))
                        .arg(bar->isTabVisible(i) ? QString() : QStringLiteral(" hidden"))
                        .arg(bar->isTabEnabled(i) ? QString() : QStringLiteral(" disabled"))
                        .arg(bar->tabRect(i).x()).arg(bar->tabRect(i).y())
                        .arg(bar->tabRect(i).width()).arg(bar->tabRect(i).height());
        return QStringLiteral("tab %1, current %2, bar %3x%4 visible %5 scroll %6, widget visible %7: %8")
            .arg(tab).arg(bar->currentIndex()).arg(bar->width()).arg(bar->height())
            .arg(bar->isVisible()).arg(bar->usesScrollButtons()).arg(w->isVisible())
            .arg(tabs.join(QStringLiteral(" | ")));
    };
    // Shown means a person can see and click it: a tab Qt calls visible but
    // laid out with no room is not there for them.
    if (!bar->isTabVisible(tab) || (bar->isVisible() && bar->tabRect(tab).isEmpty()))
    {
        cueTabWhy() = QStringLiteral("the tab is not there to click; ") + state();
        return false;
    }
    if (bar->currentIndex() != tab && bar->isVisible())
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(tab).center());
    if (bar->currentIndex() != tab && !bar->isVisible())
        view->showCueTab(ShowTreeView::CueTab(tab));     // a page not on screen: no mouse to use
    if (bar->currentIndex() != tab)
        cueTabWhy() = QStringLiteral("the click did not select it; ") + state();
    else
        openCueFoldFor(view, w);
    return bar->currentIndex() == tab;
}

#endif
