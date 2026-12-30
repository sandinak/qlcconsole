/*
  Q Light Controller Plus
  showtreelibraryfold.cpp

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

/*
 * The Library folded away (the owner's ask, 2026-12-29: "a < on the library
 * to hide/show it as it's not used unless mouse is in play"): to a thin strip
 * beside the Show Tree, to a line under Build's lists. Each remembers its own
 * on this computer. What jumps to the Library opens it for as long as it is
 * used, which changes nothing remembered.
 */

#include <QApplication>
#include <QSplitterHandle>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QShortcut>
#include <QSplitter>
#include <QSettings>
#include <utility>

#include "showtreeview.h"
#include "foldstrip.h"

namespace
{
const QString kTreeKey = QStringLiteral("showtree/libraryFolded");
const QString kBuildKey = QStringLiteral("programming/libraryFolded");
const QString kWidthKey = QStringLiteral("showtree/libraryWidth");
// Its share of the width where nothing else says (kDefaultLibraryShare).
const int kShare = 17;
}

QKeySequence ShowTreeView::libraryFoldKey()
{
    // Not ⌘L: on Windows and Linux that is a terminal's clear, in the command line.
    return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L);
}

QWidget *ShowTreeView::setupLibraryFold(QWidget *pane)
{
    m_libraryFolded[0] = QSettings().value(kTreeKey, false).toBool();
    m_libraryFolded[1] = QSettings().value(kBuildKey, false).toBool();

    QVBoxLayout *column = new QVBoxLayout(pane);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    m_libraryBody = new QWidget(pane);
    m_libraryBody->setObjectName(QStringLiteral("stLibraryBody"));
    column->addWidget(m_libraryBody, 1);

    const QString key = libraryFoldKey().toString(QKeySequence::NativeText);
    m_libraryStrip = new FoldStrip(tr("Library"), false, pane);
    m_libraryStrip->setObjectName(QStringLiteral("stLibraryStrip"));
    m_libraryStrip->setToolTip(tr("Show the Library (%1)").arg(key));
    m_libraryStrip->setAccessibleName(tr("Show the Library"));
    column->addWidget(m_libraryStrip);
    m_libraryStrip->hide();
    connect(m_libraryStrip, &QAbstractButton::clicked, this, [this]() { setLibraryFolded(false); });

    m_libraryFoldButton = new FoldStrip(tr("Library"), true, m_libraryBody);
    m_libraryFoldButton->setObjectName(QStringLiteral("stLibraryFold"));
    m_libraryFoldButton->setToolTip(tr("Hide the Library (%1)").arg(key));
    m_libraryFoldButton->setAccessibleName(tr("Hide the Library"));
    connect(m_libraryFoldButton, &QAbstractButton::clicked, this, [this]() { setLibraryFolded(true); });

    QShortcut *toggle = new QShortcut(libraryFoldKey(), this);
    toggle->setObjectName(QStringLiteral("stLibraryFoldKey"));
    toggle->setContext(Qt::WidgetWithChildrenShortcut);
    connect(toggle, &QShortcut::activated, this, &ShowTreeView::toggleLibrary);
    return m_libraryBody;
}

/* Dragged shut before there was a strip: folded, so there is a way back in
   sight. */
void ShowTreeView::adoptShutLibrary(const QList<int> &sizes)
{
    if (!QSettings().contains(kTreeKey) && sizes.value(0) == 0 && sizes.value(1) > 0)
        setLibraryFolded(true);
}

bool ShowTreeView::isLibraryFolded() const
{
    return m_libraryFolded[m_libraryHost != nullptr] && !m_libraryPeek;
}

void ShowTreeView::toggleLibrary()
{
    setLibraryFolded(!isLibraryFolded());
}

void ShowTreeView::setLibraryFolded(bool folded)
{
    const bool was = isLibraryFolded();
    const int place = m_libraryHost != nullptr;
    m_libraryPeek = false;
    if (m_libraryFolded[place] != folded)
    {
        m_libraryFolded[place] = folded;
        QSettings().setValue(place == 0 ? kTreeKey : kBuildKey, folded);
    }
    if (was != folded)
        foldLibrary(folded);
}

void ShowTreeView::openLibrary()
{
    if (!isLibraryFolded())
        return;
    m_libraryPeek = true;
    foldLibrary(false);
}

bool ShowTreeView::endLibraryPeek()
{
    if (!m_libraryPeek)
        return false;
    m_libraryPeek = false;
    foldLibrary(isLibraryFolded());
    return true;
}

/* The change itself. Folding, the keyboard goes back to the tree, and what was
   selected in it is let go: + Layer and the menus act on that selection, and
   nothing out of sight may decide what they do. */
void ShowTreeView::foldLibrary(bool folded)
{
    if (folded)
    {
        const QWidget *has = QApplication::focusWidget();
        if (has != nullptr && m_libraryPane->isAncestorOf(has))
        {
            if (m_libraryHost == nullptr)
                m_tree->setFocus(Qt::OtherFocusReason);
            else if (m_libraryHost->focusBack)
                m_libraryHost->focusBack();
        }
        if (!m_library->selectedItems().isEmpty())
        {
            m_library->clearSelection();
            syncNotesPane(false);
        }
    }
    const QList<int> sizes = m_mainSplit->sizes();
    if (folded && m_libraryHost == nullptr && sizes.value(0) > m_libraryStrip->sizeHint().width())
        QSettings().setValue(kWidthKey, sizes.value(0));
    showLibraryFold();
    if (m_libraryHost == nullptr)
    {
        m_mainSplit->setSizes(withLibraryWidth(sizes, libraryWidth(sizes)));
        // The page back from the Workbench: with the Library as it is now.
        dockedSizesFollowLibrary();
    }
}

void ShowTreeView::showLibraryFold()
{
    const bool folded = isLibraryFolded(), sideways = m_libraryHost == nullptr;
    m_libraryStrip->setSideways(sideways);
    m_libraryFoldButton->setSideways(sideways);
    m_libraryBody->setVisible(!folded);
    m_libraryStrip->setVisible(folded);
    if (folded && sideways)
        m_libraryPane->setFixedWidth(m_libraryStrip->sizeHint().width());
    else
    {
        // Lent, Build's column sets the width.
        m_libraryPane->setMaximumWidth(QWIDGETSIZE_MAX);
        m_libraryPane->setMinimumWidth(folded ? 0 : m_libraryMinimum);
    }
    if (m_libraryHost != nullptr && m_libraryHost->folded)
        m_libraryHost->folded(folded, m_libraryStrip->sizeHint().height());
    // Nothing to drag beside a strip.
    if (m_mainSplit->count() > 1 && m_mainSplit->widget(0) == m_libraryPane)
    {
        QSplitterHandle *handle = m_mainSplit->handle(1);
        handle->setEnabled(!folded);
        handle->setCursor(folded ? Qt::ArrowCursor : Qt::SplitHCursor);
        m_mainSplit->setCollapsible(0, false);      // ‹ hides it, and leaves the way back
    }
}

/* The Library's width among @a sizes: the strip's, or where it was before it
   was folded. */
int ShowTreeView::libraryWidth(const QList<int> &sizes) const
{
    const int strip = m_libraryStrip->sizeHint().width();
    if (isLibraryFolded())
        return strip;
    if (sizes.value(0) >= m_libraryMinimum)
        return sizes.value(0);
    int total = 0;
    for (int s : sizes)
        total += s;
    return qMax(m_libraryMinimum, QSettings().value(kWidthKey, total * kShare / 100).toInt());
}

/* @a sizes with the Library @a width wide: the panes beside it that show share
   the difference, each by its size. */
QList<int> ShowTreeView::withLibraryWidth(const QList<int> &sizes, int width)
{
    QList<int> out = sizes;
    int others = 0, last = -1;
    for (int i = 1; i < sizes.size(); ++i)
        if (sizes.at(i) > 0)
        {
            others += sizes.at(i);
            last = i;
        }
    if (last < 0)
        return out;
    const int room = others + sizes.at(0) - width;
    int left = room;
    for (int i = 1; i < sizes.size(); ++i)
        if (sizes.at(i) > 0)
        {
            out[i] = i == last ? left : int(qint64(sizes.at(i)) * room / others);
            left -= out.at(i);
        }
    out[0] = width;
    return out;
}

/* The split as it is kept or worked out elsewhere, fitted to the Library as it
   is now. */
void ShowTreeView::setMainSizes(const QList<int> &sizes)
{
    m_mainSplit->setSizes(withLibraryWidth(sizes, libraryWidth(sizes)));
}

/* Sizes set before the splitter has a real width are clamped to the panes'
   minimums and kept so: they wait here for it. */
void ShowTreeView::applyPendingSplit()
{
    const int width = m_mainSplit->width();
    if (m_pendingSplit.isEmpty() || width < 600 || m_mainSplit->count() != 3 || isWorkbenchDocked()
        || m_libraryHost != nullptr)
        return;
    const QList<int> shares = std::exchange(m_pendingSplit, {});
    m_mainSplit->removeEventFilter(this);
    int total = 0;
    for (int s : shares)
        total += s;
    QList<int> sizes;
    for (int s : shares)
        sizes << int(qint64(s) * width / qMax(1, total));
    setMainSizes(sizes);
}
