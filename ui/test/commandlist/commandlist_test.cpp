/*
  Q Light Controller Plus - qlcconsole
  commandlist_test.cpp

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

#include <QTreeWidget>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QtTest>

#include "showtreecontroller.h"
#include "commandcompleter.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

#include "commandlist_test.h"

using namespace ShowTree;

quint32 CommandList_Test::group(const QString &name, int fixture)
{
    Fixture *f = new Fixture(m_doc);
    f->setName(QString("Lamp %1").arg(fixture));
    f->setChannels(4);
    f->setAddress(quint32(fixture * 8));
    m_doc->addFixture(f);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    g->assignFixture(f->id());
    return g->id();
}

quint32 CommandList_Test::colour(const QString &name, const QString &rgb)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
    p->setName(name);
    p->setValue(QVariant(QLCPalette::colorToString(QColor(rgb), QColor())));
    m_doc->addPalette(p);
    return p->id();
}

void CommandList_Test::init()
{
    m_doc = new Doc(this);
    group("Towers", 1);
    group("Truss", 2);
    group("Truss Spots", 3);
    group("Truss Wash", 4);
    colour("Blue", "#0000ff");
    colour("Black Light", "#3000a0");
    colour("Red", "#ff0000");
    ShowTreeController *st = m_doc->showTree();
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = st->addProduction("Show");
    m_ctx.list = st->addCueList(m_ctx.production, "01-Opener", ListMode::Tracking);
    m_ctx.cue = st->addCueNumbered(m_ctx.list, "1.0.1", "Verse");
    m_cmd = new ShowTreeCommand(m_doc, st);

    m_window = new QWidget;
    m_window->resize(900, 600);
    QVBoxLayout *v = new QVBoxLayout(m_window);
    v->addStretch(1);
    m_line = new QLineEdit(m_window);
    v->addWidget(m_line);
    m_completer = new CommandCompleter(m_doc, m_line, m_cmd, [this]() { return m_ctx; }, m_window);
    // As a tab with a command line has it: its keys first, then the tab's own.
    class Keys : public QObject
    {
    public:
        Keys(CommandCompleter *completer, QObject *parent) : QObject(parent), m_completer(completer) {}
        bool eventFilter(QObject *, QEvent *ev) override
        {
            return ev->type() == QEvent::KeyPress && m_completer->keyPress(static_cast<QKeyEvent *>(ev));
        }
        CommandCompleter *m_completer;
    };
    m_line->installEventFilter(new Keys(m_completer, m_window));
    m_ran.clear();
    connect(m_line, &QLineEdit::returnPressed, this, [this]() { m_ran << m_line->text(); m_line->clear(); });
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    m_line->setFocus();
    m_list = nullptr;
}

void CommandList_Test::cleanup()
{
    delete m_completer;
    delete m_window;
    delete m_cmd;
    delete m_doc;
}

void CommandList_Test::type(const QString &text)
{
    QTest::keyClicks(m_line, text);
}

void CommandList_Test::key(Qt::Key key, Qt::KeyboardModifiers mods)
{
    QTest::keyClick(m_line, key, mods);
    m_list = m_window->findChild<QTreeWidget *>("commandListRows");
}

QStringList CommandList_Test::rows() const
{
    QStringList out;
    for (int i = 0; m_completer->isOpen() && m_list != nullptr && i < m_list->topLevelItemCount(); ++i)
        out << m_list->topLevelItem(i)->text(0);
    return out;
}

QString CommandList_Test::marked() const
{
    const QList<QTreeWidgetItem *> on = m_list == nullptr ? QList<QTreeWidgetItem *>() : m_list->selectedItems();
    return on.isEmpty() ? QString() : on.first()->text(0);
}

void CommandList_Test::tabOpensTheListOverTheLine()
{
    // Not by itself: typing alone shows nothing over the page.
    type("Towers colour B");
    QVERIFY(!m_completer->isOpen());
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    QCOMPARE(m_line->text(), QString("Towers colour Bl"));          // what they share
    QCOMPARE(rows(), QStringList({ "Black Light", "Blue" }));
    QCOMPARE(marked(), QString());
    QVERIFY(m_list->topLevelItem(1)->text(1).contains("#0000ff"));  // what it means
    QVERIFY(!m_list->topLevelItem(1)->icon(0).isNull());            // its colour
    // What no list has, and how it goes on.
    QVERIFY2(m_completer->note().contains("#ffb000"), qPrintable(m_completer->note()));
    QVERIFY2(m_completer->syntax().contains("colour <"), qPrintable(m_completer->syntax()));

    // Over the line, in its window, every row to be read.
    const QWidget *popup = m_list->parentWidget();
    QCOMPARE(popup->parentWidget(), m_window);
    QVERIFY(popup->geometry().bottom() < m_line->geometry().top());
    QVERIFY(m_window->rect().contains(popup->geometry()));
    QVERIFY(m_list->visualItemRect(m_list->topLevelItem(1)).bottom() <= m_list->viewport()->rect().bottom());
    // For the eye (check-all.sh --shots).
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        m_line->setText("Towers col");
        QVERIFY(m_window->grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/command-list-words.png"));
        m_line->setText("Towers colour ");
        QVERIFY(m_window->grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/command-list.png"));
    }
}

void CommandList_Test::theListGoesOnWithTheLine()
{
    type("Tow");
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Towers "));                   // the only one: whole
    QVERIFY(m_completer->isOpen());                                 // and what comes after it
    QCOMPARE(rows().first(), QString("dimmer"));                    // these have no colour
    type("colour ");
    QVERIFY2(rows().contains("Blue") && !rows().contains("colour"), qPrintable(rows().join(", ")));
    type("re");
    QCOMPARE(rows(), QStringList({ "Red" }));
    // Put there by something else (a click in the tree): the same.
    m_line->setText("hold go ");
    QCOMPARE(rows().first(), QString("1.0.1"));
    // The way that is ruled out by now (hold <seconds>) isn't shown.
    QVERIFY2(m_completer->syntax().startsWith("hold go") && !m_completer->syntax().contains("<seconds>"),
             qPrintable(m_completer->syntax()));
    // Emptied: gone, and typing doesn't bring it back.
    m_line->clear();
    QVERIFY(!m_completer->isOpen());
    type("Towers ");
    QVERIFY(!m_completer->isOpen());
}

void CommandList_Test::tabStepsAndShiftTabStepsBack()
{
    type("Tru");
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Truss"));
    const QStringList all = rows();
    QCOMPARE(all, QStringList({ "Truss", "Truss Spots", "Truss Wash" }));
    // Each press changes the line: Truss is there already.
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Truss Spots"));
    QCOMPARE(marked(), QString("Truss Spots"));
    QCOMPARE(rows(), all);
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Truss Wash"));
    key(Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(m_line->text(), QString("Truss Spots"));
    // A space takes it.
    type(" ");
    QCOMPARE(marked(), QString());
    QCOMPARE(rows().first(), QString("dimmer"));                    // these have no colour
    // The choices are there: one Tab is enough.
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Truss Spots dimmer"));
}

void CommandList_Test::arrowsMarkAndTabTakes()
{
    // Not while the list is closed: ↑ ↓ are the lines run before.
    type("Towers colour ");
    QKeyEvent up(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
    QVERIFY(!m_completer->keyPress(&up));
    key(Qt::Key_Tab);
    const QStringList all = rows();
    key(Qt::Key_Down);
    QCOMPARE(marked(), all.at(0));
    key(Qt::Key_Down);
    QCOMPARE(m_line->text(), "Towers colour " + all.at(1));
    key(Qt::Key_Up);
    key(Qt::Key_Up);                                                // past the first: as typed
    QCOMPARE(m_line->text(), QString("Towers colour "));
    QCOMPARE(marked(), QString());
    key(Qt::Key_Up);                                                // and round
    QCOMPARE(marked(), all.last());
    key(Qt::Key_Down);
    key(Qt::Key_Down);
    // Tab takes the one marked and goes on.
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), "Towers colour " + all.at(0) + " ");
    QVERIFY2(rows().contains("dimmer"), qPrintable(rows().join(", ")));
}

void CommandList_Test::escPutsBackWhatWasTyped()
{
    type("Towers colour b");
    key(Qt::Key_Tab);
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Towers colour Black Light"));
    key(Qt::Key_Escape);
    QCOMPARE(m_line->text(), QString("Towers colour Bl"));
    QVERIFY(!m_completer->isOpen());
    // Closed, Esc is the tab's own.
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QVERIFY(!m_completer->keyPress(&esc));
}

void CommandList_Test::enterRunsTheLineAsItStands()
{
    type("Towers colour ");
    key(Qt::Key_Tab);
    key(Qt::Key_Down);
    const QString shown = m_line->text();
    key(Qt::Key_Return);
    QCOMPARE(m_ran, QStringList({ shown }));
    QVERIFY(!m_completer->isOpen());
    // Nothing marked: what is typed, never the list's first.
    type("Tru");
    key(Qt::Key_Tab);
    key(Qt::Key_Return);
    QCOMPARE(m_ran.last(), QString("Truss"));
}

void CommandList_Test::aClickPutsOneIn()
{
    type("Tru");
    key(Qt::Key_Tab);
    QTreeWidgetItem *wash = m_list->topLevelItem(2);
    QTest::mouseClick(m_list->viewport(), Qt::LeftButton, {}, m_list->visualItemRect(wash).center());
    QCOMPARE(m_line->text(), QString("Truss Wash "));
    QCOMPARE(rows().first(), QString("dimmer"));                    // these have no colour
    QVERIFY(m_ran.isEmpty());                                       // nothing ran
    // Typed over, not set: undo in the line has it back.
    QVERIFY(m_line->isUndoAvailable());
    m_line->undo();
    QVERIFY(m_line->text() != QString("Truss Wash "));
}

void CommandList_Test::aWordInTheMiddle()
{
    type("Tow colour Blue");
    m_line->setCursorPosition(2);                                   // in "Tow"
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("Towers colour Blue"));
    QCOMPARE(m_line->cursorPosition(), 7);
    // The next one goes in with its space.
    key(Qt::Key_Down);
    QCOMPARE(m_line->text(), QString("Towers " + marked() + " colour Blue"));
}

void CommandList_Test::itSaysWhenNothingFits()
{
    type("Towers colour zzz");
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    QVERIFY(rows().isEmpty());
    QVERIFY2(m_completer->note().contains("“zzz”"), qPrintable(m_completer->note()));
    // A value no list has is no mistake.
    m_line->setText("Towers dimmer 45");
    QVERIFY2(!m_completer->note().contains("“45”") && m_completer->note().contains("0 to 100"),
             qPrintable(m_completer->note()));
    // Nor is a whole command.
    m_line->setText("pwd ");
    QVERIFY2(m_completer->note().contains("Enter runs it"), qPrintable(m_completer->note()));
    // Or it may go on: how many.
    m_line->setText("redo ");
    QVERIFY2(m_completer->note().contains("Enter alone: one"), qPrintable(m_completer->note()));
    // A question is AI Assist's.
    m_line->setText("? what is lit");
    QVERIFY(!m_completer->isOpen());
}

/* The owner's: `copy cue ` and Tab, with no cue selected, put "to" in the line
   and listed nothing. */
void CommandList_Test::cuesWithNothingSelected()
{
    ShowTreeController *st = m_doc->showTree();
    for (const char *number : { "1.0.2", "1.0.3" })
        st->addCueNumbered(m_ctx.list, number, "Chorus");
    m_ctx = ShowTreeCommand::Context();
    type("copy cue ");
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    QCOMPARE(rows(), QStringList({ "1.0.1", "1.0.2", "1.0.3" }));
    QVERIFY2(m_completer->note().contains("“01-Opener”"), qPrintable(m_completer->note()));
    QCOMPARE(m_line->text(), QString("copy cue "));
    key(Qt::Key_Tab);
    QCOMPARE(m_line->text(), QString("copy cue 1.0.1"));
    // The one copied isn't a place to copy it to.
    type(" to ");
    QCOMPARE(rows(), QStringList({ "1.0.2", "1.0.3" }));
    // Nothing to list is no whole command: what is missing.
    m_line->setText("copy layer ");
    QVERIFY(rows().isEmpty());
    QVERIFY2(m_completer->note().contains("Select a cue first"), qPrintable(m_completer->note()));
}

void CommandList_Test::theLineKeepsTheKeyboard()
{
    type("Tru");
    key(Qt::Key_Tab);
    QCOMPARE(m_list->focusPolicy(), Qt::NoFocus);
    QVERIFY(m_line->hasFocus() || !m_window->isActiveWindow());
    // It goes with the keyboard, and comes back with the next word put in.
    QFocusEvent out(QEvent::FocusOut, Qt::MouseFocusReason);
    QCoreApplication::sendEvent(m_line, &out);
    QVERIFY(!m_completer->isOpen());
    m_line->setText("Truss Wash ");
    QVERIFY(m_completer->isOpen());
    m_line->hide();
    QVERIFY(!m_completer->isOpen());
}

void CommandList_Test::goesUnderALineAtTheTop()
{
    static_cast<QVBoxLayout *>(m_window->layout())->addStretch(1000);
    m_window->layout()->activate();
    type("Towers ");
    key(Qt::Key_Tab);
    const QRect popup = m_list->parentWidget()->geometry();
    QVERIFY(popup.top() > m_line->geometry().bottom());
    QVERIFY(m_window->rect().contains(popup));
}

QTEST_MAIN(CommandList_Test)
