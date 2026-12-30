/*
  Q Light Controller Plus - qlcconsole
  showtreeterminal.cpp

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


/* The Show Tree's command line opened to a terminal (the owner, 2026-12-29):
   where it goes, how high it is, and what this computer remembers of it. The
   terminal itself is CommandTerminal. */

#include <QKeySequence>
#include <QTextBrowser>
#include <QTreeWidget>
#include <QCloseEvent>
#include <QBoxLayout>
#include <functional>
#include <QLineEdit>
#include <QShortcut>
#include <QSettings>
#include <QSplitter>
#include <QTimer>

#include "operationregistry.h"
#include "commandterminal.h"
#include "commandkeys.h"
#include "workbench.h"
#include "showtreeview.h"
#include "underpanes.h"
#include "doc.h"

namespace
{
const char *kOpen = "commandLine/terminalOpen";
/** As it was dragged to; without it, as high as the lines set. */
const char *kHeight = "commandLine/terminalHeight";
const char *kWindow = "commandLine/terminalWindow";

/** The terminal in a window of its own, for a second screen or beside the rig. */
class TerminalWindow final : public QWidget
{
public:
    explicit TerminalWindow(QWidget *parent)
        : QWidget(parent, Qt::Window)
    {
        setObjectName(QStringLiteral("stTerminalWindow"));
        setWindowTitle(ShowTreeView::tr("Command Line"));
        setProperty("helpTopic", QStringLiteral("show-tree.md#the-line-as-a-terminal"));
        // In Operate, and as the app starts, the keys stay where they are; asked for, it is given them.
        setAttribute(Qt::WA_ShowWithoutActivating);
        QVBoxLayout *all = new QVBoxLayout(this);
        all->setContentsMargins(0, 0, 0, 0);
    }

    /** Closed: by the person, or with the app. */
    std::function<void(bool)> closed;

protected:
    void closeEvent(QCloseEvent *ev) override
    {
        QWidget::closeEvent(ev);
        closed(ev->spontaneous());
    }
    void hideEvent(QHideEvent *ev) override
    {
        QWidget::hideEvent(ev);
        if (!ev->spontaneous())         // not when it is minimised
            QSettings().setValue(QLatin1String(kWindow), saveGeometry());
    }
};
}

void ShowTreeView::setupTerminal()
{
    m_terminalPlace = new UnderPanes(m_terminal);
    m_terminalPlace->edge()->setToolTip(tr("Drag for more of the terminal, or less. A double click has it as high as "
                                           "Settings ▸ Editing ▸ Command Line says."));
    connect(m_terminalPlace, &UnderPanes::dragged, this, [](int height) {
        QSettings().setValue(QLatin1String(kHeight), height);
    });
    auto asSet = [this]() {
        QSettings().remove(QLatin1String(kHeight));
        placeTerminal();
    };
    connect(m_terminalPlace, &UnderPanes::edgeDoubleClicked, this, asSet);
    connect(m_terminal, &CommandTerminal::linesChanged, this, asSet);
    // In Operate a letter may fire a hit: what is only read there leaves the keys alone.
    auto keys = [this]() {
        const bool design = m_doc->mode() == Doc::Design;
        QTextBrowser *record = m_terminal->record();
        record->setFocusPolicy(design ? Qt::ClickFocus : Qt::NoFocus);
        if (!design && record->hasFocus())
            m_tree->setFocus(Qt::OtherFocusReason);
    };
    connect(m_doc, &Doc::modeChanged, this, keys);
    keys();
    connect(m_terminal, &CommandTerminal::placeChanged, this, [this]() {
        if (!m_terminal->isOpen())
            return;
        placeTerminal();
        if (m_doc->mode() == Doc::Design)
            CommandKeys::focusLine(m_command);
    });
    if (!QSettings().value(QLatin1String(kOpen), false).toBool())
        return;
    if (CommandTerminal::place() == CommandTerminal::OwnWindow)
        m_terminalLater = true;         // when the tab is first shown
    else
        openTerminalAsLeft();
}

void ShowTreeView::openTerminalAsLeft()
{
    m_terminalLater = false;
    if (m_terminal->isOpen())
        return;
    m_terminal->setOpen(true);
    placeTerminal();
    showCommandAsking();
}

void ShowTreeView::setTerminalOpen(bool open)
{
    m_terminalLater = false;
    if (open == m_terminal->isOpen())
        return;
    QSettings().setValue(QLatin1String(kOpen), open);
    m_terminal->setOpen(open);
    placeTerminal();
    showCommandAsking();
    // Opened to type in; in Operate the keys stay the show's.
    if (open && m_doc->mode() == Doc::Design)
        CommandKeys::focusLine(m_command);
}

void ShowTreeView::placeTerminal()
{
    QBoxLayout *main = qobject_cast<QBoxLayout *>(layout());
    const bool open = m_terminal->isOpen();
    const CommandTerminal::Place place = CommandTerminal::place();
    if (open && place == CommandTerminal::OwnWindow)
    {
        QWidget *win = terminalWindow();
        if (m_terminal->parentWidget() != win)
        {
            m_terminalPlace->setPanes({});
            main->removeWidget(m_terminal);
            win->layout()->addWidget(m_terminal);
        }
        m_terminal->show();
        updatePrompt();
        win->show();
        win->raise();
        return;
    }
    if (m_terminal->parentWidget() != this)
    {
        m_terminal->setParent(this);
        m_terminal->show();
        updatePrompt();
    }
    if (!m_terminalWindow.isNull())
        m_terminalWindow->hide();
    if (!open)
    {
        m_terminalPlace->setPanes({});
        if (main->indexOf(m_terminal) < 0)
            main->addWidget(m_terminal);
        return;
    }
    main->removeWidget(m_terminal);
    main->activate();                   // the panes have the line's room at once
    const int height = QSettings().value(QLatin1String(kHeight), 0).toInt();
    m_terminalPlace->setHeight(height > 0 ? height : m_terminal->heightFor(CommandTerminal::lines()));
    // The page's column is the Workbench's while it is here.
    const QList<QWidget *> tree { m_libraryPane, m_treePane }, page { m_pageSplit, dockedWorkbench() };
    if (place == CommandTerminal::UnderPage)
        m_terminalPlace->setPanes(page, tree);
    else
        m_terminalPlace->setPanes(tree, page);
    m_terminal->show();
}

QWidget *ShowTreeView::terminalWindow()
{
    if (!m_terminalWindow.isNull())
        return m_terminalWindow;
    TerminalWindow *win = new TerminalWindow(this);
    m_terminalWindow = win;
    win->setMinimumWidth(320);
    // ⌘Z in an empty line is the show's there too, and ⌘W closes it.
    const struct { QKeySequence::StandardKey key; std::function<void()> does; } keys[] = {
        { QKeySequence::Undo, [this]() { undoByKey(true); } },
        { QKeySequence::Redo, [this]() { undoByKey(false); } },
        { QKeySequence::Close, [this]() { setTerminalOpen(false); } },
    };
    for (const auto &k : keys)
        connect(new QShortcut(k.key, win), &QShortcut::activated, this, k.does);
    win->closed = [this](bool byPerson) {
        if (byPerson)
            setTerminalOpen(false);
        else
            // The app quits, and it is open the next time; else the line is in the tab again.
            QTimer::singleShot(0, this, [this]() {
                if (!m_terminalWindow.isNull() && !m_terminalWindow->isVisible() && m_terminal->isOpen()
                    && m_terminal->parentWidget() == m_terminalWindow && window()->isVisible())
                {
                    m_terminal->setOpen(false);
                    placeTerminal();
                    showCommandAsking();
                }
            });
    };
    const QByteArray geometry = QSettings().value(QLatin1String(kWindow)).toByteArray();
    if (geometry.isEmpty() || !win->restoreGeometry(geometry))
    {
        // Over the page's foot, so the tree is in sight at first.
        win->resize(640, m_terminal->heightFor(CommandTerminal::lines()));
        const QRect app = window()->frameGeometry();
        win->move(app.right() - win->width() - 40, app.bottom() - win->height() - 60);
    }
    return win;
}

QString ShowTreeView::basePlaceholder() const
{
    const QString says = m_lightsNamed.isEmpty() ? m_commandPlaceholder : tr("Type a look, e.g. colour Blue; Esc lets go of the lights");
    if (!m_terminal->isOpen())
        return says;
    return tr("%1 earlier commands · %2").arg(QKeySequence(Qt::ALT | Qt::Key_Up).toString(QKeySequence::NativeText), says);
}

void ShowTreeView::typeExample(const QString &line)
{
    if (line.startsWith(QLatin1String("help")))
    {
        runCommand(line);               // another word's help
        return;
    }
    m_command->setText(line);
    CommandKeys::focusLine(m_command);
}

void ShowTreeView::goUp(int levels)
{
    if (levels <= 0)
        return;
    QStringList up;
    for (int i = 0; i < levels; ++i)
        up << QStringLiteral("..");
    const ShowTreeCommand::Result r = m_operations->runLine(QStringLiteral("cd ") + up.join(QLatin1Char('/')), commandContext());
    if (!r.ok)
        return;
    selectPlace(r.context);
    if (m_tree->currentItem() != nullptr)
        showInMiddle(m_tree->currentItem());
}
