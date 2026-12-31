/*
  Q Light Controller Plus - qlcconsole
  commandkeys_test.cpp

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
#include <QSignalSpy>
#include <QClipboard>
#include <QShortcut>
#include <QSettings>
#include <QTreeWidget>
#include <QLineEdit>
#include <QLabel>
#include <QtTest>

#include "commandcompleter.h"
#include "commandkeys.h"
#include "qlcpalette.h"
#include "doc.h"

#include "commandkeys_test.h"

void CommandKeys_Test::init()
{
    CommandKeys::setStyles(CommandKeys::Emacs);
    m_doc = new Doc(this);
    for (const char *name : { "Blue", "Black Light" })
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(name);
        p->setValue(QVariant(QLCPalette::colorToString(QColor(Qt::blue), QColor())));
        m_doc->addPalette(p);
    }
    m_cmd = new ShowTreeCommand(m_doc, m_doc->showTree());

    m_window = new QWidget;
    m_window->resize(700, 400);
    QVBoxLayout *v = new QVBoxLayout(m_window);
    v->addStretch(1);
    QHBoxLayout *h = new QHBoxLayout();
    v->addLayout(h);
    m_line = new QLineEdit(m_window);
    h->addWidget(m_line);
    m_completer = new CommandCompleter(m_doc, m_line, m_cmd, []() { return ShowTreeCommand::Context(); }, m_window);
    m_keys = new CommandKeys(m_line, m_completer, m_window);
    h->addWidget(m_keys->modeLabel());
    // As a tab with a command line has them.
    class Keys : public QObject
    {
    public:
        Keys(CommandKeys_Test *test) : QObject(test->m_window), m_test(test) {}
        bool eventFilter(QObject *, QEvent *ev) override
        {
            if (ev->type() != QEvent::KeyPress)
                return false;
            QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
            if (m_test->m_keys->keyPress(ke) || m_test->m_completer->keyPress(ke))
                return true;
            if (ke->key() != Qt::Key_Escape)
                return false;
            if (!m_test->m_keys->escape())
                ++m_test->m_escapes;
            return true;
        }
        CommandKeys_Test *m_test;
    };
    m_line->installEventFilter(new Keys(this));
    m_ran.clear();
    m_escapes = 0;
    connect(m_line, &QLineEdit::returnPressed, this, [this]() {
        const QString text = m_line->text();
        m_ran << text;
        m_keys->ran(text);
        m_line->setText(QString());     // as the tabs do: no typing left to undo
    });
    m_window->show();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    m_line->setFocus();
}

void CommandKeys_Test::cleanup()
{
    delete m_window;
    delete m_cmd;
    delete m_doc;
    QSettings().remove(QStringLiteral("commandLine/keys"));
}

void CommandKeys_Test::type(const QString &text)
{
    QTest::keyClicks(m_line, text);
}

void CommandKeys_Test::key(Qt::Key key, Qt::KeyboardModifiers mods)
{
    QTest::keyClick(m_line, key, mods);
}

void CommandKeys_Test::control(Qt::Key k)
{
    key(k, CommandKeys::control());
}

QString CommandKeys_Test::line() const
{
    QString text = m_line->text();
    return text.insert(m_line->cursorPosition(), QLatin1Char('|'));
}

void CommandKeys_Test::setLine(const QString &text)
{
    m_line->setText(QString(text).remove(QLatin1Char('|')));
    m_line->setCursorPosition(int(text.indexOf(QLatin1Char('|'))));
}

void CommandKeys_Test::run(const QString &text)
{
    type(text);
    key(Qt::Key_Return);
}

void CommandKeys_Test::controlUClearsTheLine()
{
    // All of it, wherever the cursor is.
    type("Towers colour Blue");
    m_line->setCursorPosition(6);
    control(Qt::Key_U);
    QCOMPARE(line(), QString("|"));
    QVERIFY(m_ran.isEmpty());
    // And back, by ⌃Y or by undo in the line.
    control(Qt::Key_Y);
    QCOMPARE(line(), QString("Towers colour Blue|"));
    control(Qt::Key_U);
    m_line->undo();
    QCOMPARE(m_line->text(), QString("Towers colour Blue"));
}

void CommandKeys_Test::emacs_data()
{
    QTest::addColumn<QString>("before");
    QTest::addColumn<int>("key");
    QTest::addColumn<QString>("after");
    auto row = [](const char *name, const char *before, Qt::Key k, const char *after) {
        QTest::newRow(name) << QString(before) << int(k) << QString(after);
    };
    row("A: to the start", "cue 2 fade| 3", Qt::Key_A, "|cue 2 fade 3");
    row("E: to the end", "cue| 2 fade 3", Qt::Key_E, "cue 2 fade 3|");
    row("B: back one", "cue 2|", Qt::Key_B, "cue |2");
    row("B: at the start", "|cue 2", Qt::Key_B, "|cue 2");
    row("F: on one", "|cue 2", Qt::Key_F, "c|ue 2");
    row("H: the one before goes", "cue 23|4", Qt::Key_H, "cue 2|4");
    row("D: the one after goes", "cue 2|34", Qt::Key_D, "cue 2|4");
    row("D: nothing after", "cue 2|", Qt::Key_D, "cue 2|");
    row("K: to the end goes", "cue 2| fade 3", Qt::Key_K, "cue 2|");
    row("W: the word before goes, dots and all", "copy cue 1.0.5|", Qt::Key_W, "copy cue |");
    row("W: with the space after it", "copy cue 1.0.5  |to 2", Qt::Key_W, "copy cue |to 2");
    row("T: the two around it", "cue 2 fa|de 3", Qt::Key_T, "cue 2 fda|e 3");
    row("T: at the end, the last two", "cue 21|", Qt::Key_T, "cue 12|");
    row("T: one letter", "c|", Qt::Key_T, "c|");
}

void CommandKeys_Test::emacs()
{
    QFETCH(QString, before);
    QFETCH(int, key);
    QFETCH(QString, after);
    setLine(before);
    control(Qt::Key(key));
    QCOMPARE(line(), after);
}

void CommandKeys_Test::cutsAddUpAndLeaveTheClipboard()
{
    QGuiApplication::clipboard()->setText("mine");
    setLine("copy cue 1.0.5 to 1.0.7|");
    control(Qt::Key_W);
    control(Qt::Key_W);
    control(Qt::Key_W);
    QCOMPARE(line(), QString("copy cue |"));
    // One after the other: all three come back, as they stood.
    control(Qt::Key_Y);
    QCOMPARE(line(), QString("copy cue 1.0.5 to 1.0.7|"));
    // Something between: only the last.
    control(Qt::Key_W);
    control(Qt::Key_B);
    control(Qt::Key_W);
    control(Qt::Key_E);
    control(Qt::Key_Y);
    QCOMPARE(m_line->text(), QString("copy cue 1.0.5  to"));
    QCOMPARE(QGuiApplication::clipboard()->text(), QString("mine"));
}

void CommandKeys_Test::arrowsBringBackEarlierLines()
{
    key(Qt::Key_Up);                                // none yet
    QCOMPARE(line(), QString("|"));
    run("cue 1");
    run("cue 2");
    run("cue 2");                                   // the same again: once
    key(Qt::Key_Up);
    QCOMPARE(line(), QString("cue 2|"));
    key(Qt::Key_Up);
    QCOMPARE(line(), QString("cue 1|"));
    key(Qt::Key_Up);                                // no further
    QCOMPARE(line(), QString("cue 1|"));
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("cue 2|"));
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("|"));
    // Cleared part way: from the last one again.
    key(Qt::Key_Up);
    key(Qt::Key_Up);
    control(Qt::Key_U);
    key(Qt::Key_Up);
    QCOMPARE(line(), QString("cue 2|"));
}

void CommandKeys_Test::aHalfTypedLineIsNotLost()
{
    run("cue 1");
    run("cue 2");
    type("Towers col");
    key(Qt::Key_Down);                              // nothing after it: it stays
    QCOMPARE(line(), QString("Towers col|"));
    key(Qt::Key_Up);
    key(Qt::Key_Up);
    QCOMPARE(line(), QString("cue 1|"));
    key(Qt::Key_Down);
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("Towers col|"));
}

void CommandKeys_Test::controlPAndN()
{
    run("cue 1");
    type("Towers col");
    control(Qt::Key_P);
    QCOMPARE(line(), QString("cue 1|"));
    control(Qt::Key_N);
    QCOMPARE(line(), QString("Towers col|"));
    // With Tab's list open they go through it, as ↑ ↓ do.
    control(Qt::Key_U);
    type("palette Bl");
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    const QString typed = m_line->text();
    control(Qt::Key_N);
    QCOMPARE(m_completer->current(), 0);
    QVERIFY(m_line->text() != typed);
    control(Qt::Key_P);
    QCOMPARE(m_line->text(), typed);
    QVERIFY(m_completer->isOpen());
}

void CommandKeys_Test::controlRFindsAnEarlierLine()
{
    run("Towers colour Blue");
    run("cue 1");
    run("Towers dimmer 40");
    run("cue 2");
    QSignalSpy said(m_keys, &CommandKeys::said);
    type("tow");
    control(Qt::Key_R);
    QCOMPARE(line(), QString("Towers dimmer 40|"));
    control(Qt::Key_R);                             // the one before that
    QCOMPARE(line(), QString("Towers colour Blue|"));
    QVERIFY(said.isEmpty());
    control(Qt::Key_R);                             // no more: it says so
    QCOMPARE(line(), QString("Towers colour Blue|"));
    QCOMPARE(said.count(), 1);
    QVERIFY2(said.last().first().toString().contains("“tow”"), qPrintable(said.last().first().toString()));
    // From there on as ↓ would; past the last, what was typed.
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("cue 1|"));
    key(Qt::Key_Down);
    key(Qt::Key_Down);
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("tow|"));
}

void CommandKeys_Test::theLineHasItsKeysBeforeTheWindow()
{
    // Ctrl+W closes a window, Ctrl+N makes something, on Windows and Linux.
    int closed = 0;
    QShortcut close(QKeySequence(CommandKeys::control() | Qt::Key_W), m_window);
    connect(&close, &QShortcut::activated, this, [&closed]() { ++closed; });
    type("cue 1");
    control(Qt::Key_W);
    QCOMPARE(closed, 0);
    QCOMPARE(line(), QString("cue |"));
    CommandKeys::setStyles(CommandKeys::Standard);
    control(Qt::Key_W);
    QCOMPARE(closed, 1);
    QCOMPARE(line(), QString("cue |"));
}

void CommandKeys_Test::ctrlLAsksToClear()
{
    QSignalSpy asked(m_keys, &CommandKeys::clearAsked);
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    type("fade 3");
    control(Qt::Key_L);
    QCOMPARE(asked.count(), 1);
    QCOMPARE(line(), QString("fade 3|"));
    // ⇧ with it is another's (the Library's fold); without the Emacs keys so is this.
    QTest::keyClick(m_line, Qt::Key_L, CommandKeys::control() | Qt::ShiftModifier);
    CommandKeys::setStyles(CommandKeys::Vi);
    control(Qt::Key_L);
    QCOMPARE(asked.count(), 1);
}

/* The line and the list it works on have one keyboard between them. */
void CommandKeys_Test::arrowsMoveTheList()
{
    QTreeWidget *list = new QTreeWidget(m_window);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    for (int i = 0; i < 40; ++i)
        new QTreeWidgetItem(new QTreeWidgetItem(list, { QString("Song %1").arg(i) }), { "Verse" });
    list->setGeometry(0, 0, 300, 200);
    list->show();
    list->setCurrentItem(list->topLevelItem(0));
    m_keys->setList([list]() -> QAbstractItemView * { return list; });
    QSignalSpy moved(m_keys, &CommandKeys::listMoved);
    auto at = [list]() { return list->indexOfTopLevelItem(list->currentItem()); };
    run("help fade");

    for (CommandKeys::Styles styles : { CommandKeys::Styles(CommandKeys::Standard),
                                       CommandKeys::Emacs | CommandKeys::Vi })
    {
        CommandKeys::setStyles(styles);
        list->setCurrentItem(list->topLevelItem(0));
        moved.clear();
        key(Qt::Key_Down);
        QCOMPARE(at(), 1);
        QCOMPARE(moved.count(), 1);
        // Half typed: the same, and the line keeps its words and the keyboard.
        type("Towers col");
        key(Qt::Key_Down);
        QCOMPARE(at(), 2);
        // ⇧↑ ⇧↓ in the line: the earlier lines, and the half-typed one again.
        key(Qt::Key_Up, Qt::ShiftModifier);
        QCOMPARE(m_line->text(), QString("help fade"));
        key(Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(line(), QString("Towers col|"));
        QCOMPARE(at(), 2);
        QCOMPARE(list->selectedItems().count(), 1);
        key(Qt::Key_PageDown, Qt::ShiftModifier);
        QVERIFY(list->selectedItems().count() > 2);
        list->setCurrentItem(list->topLevelItem(3));
        key(Qt::Key_Up);
        QCOMPARE(at(), 2);
        QCOMPARE(line(), QString("Towers col|"));
        QVERIFY(m_line->hasFocus());
        key(Qt::Key_PageDown);
        QVERIFY(at() > 4);
        // ← → are the cursor's while there is something to move it in…
        key(Qt::Key_Left);
        QCOMPARE(line(), QString("Towers co|l"));
        // …and open and close the row when there isn't.
        m_line->setText(QString());
        QTreeWidgetItem *row = list->currentItem();
        key(Qt::Key_Right);
        QVERIFY(row->isExpanded());
        key(Qt::Key_Left);
        QVERIFY(!row->isExpanded());
        // The earlier lines, whichever keys the line has.
        key(Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(m_line->text(), QString("help fade"));
        key(Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(m_line->text(), QString());
    }
    // vi's normal mode too: ↓ is the list's, k the earlier line.
    type("cue 1");
    key(Qt::Key_Escape);
    const int before = at();
    key(Qt::Key_Down);
    QCOMPARE(at(), before + 1);
    type("k");
    QCOMPARE(m_line->text(), QString("help fade"));
    // Tab's list has them while it is open.
    m_line->setText(QString());
    type("rec");
    m_line->setText("record ");
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    key(Qt::Key_Down);
    QCOMPARE(at(), before + 1);
    QVERIFY2(m_line->text().startsWith("record ") && m_line->text() != "record ", qPrintable(m_line->text()));
    key(Qt::Key_Escape);
    key(Qt::Key_Down);
    QCOMPARE(at(), before + 2);
    // Nothing to move: nothing happens, to the line either.
    m_keys->setList([]() -> QAbstractItemView * { return nullptr; });
    m_line->setText("cue 1");
    key(Qt::Key_Up);
    QCOMPARE(m_line->text(), QString("cue 1"));
}

void CommandKeys_Test::aLetterInTheListGoesInTheLine()
{
    QTreeWidget *list = new QTreeWidget(m_window);
    list->show();
    auto inList = [this, list](Qt::Key k, const QString &text, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        list->setFocus();
        QKeyEvent ev(QEvent::KeyPress, k, mods, text);
        return m_keys->listKey(&ev);
    };
    run("help fade");
    QVERIFY(inList(Qt::Key_T, "T", Qt::ShiftModifier));
    QVERIFY(m_line->hasFocus());
    type("owers");
    QCOMPARE(line(), QString("Towers|"));
    // On from where it was, a space too.
    QVERIFY(inList(Qt::Key_Space, " "));
    QVERIFY(inList(Qt::Key_1, "1"));
    QCOMPARE(line(), QString("Towers 1|"));
    // Never over what is marked in it.
    m_line->selectAll();
    QVERIFY(inList(Qt::Key_0, "0"));
    QCOMPARE(line(), QString("Towers 10|"));
    // ⌥↑: the line before, in the line.
    QVERIFY(inList(Qt::Key_Up, QString(), Qt::AltModifier));
    QCOMPARE(m_line->text(), QString("help fade"));
    QVERIFY(m_line->hasFocus());
    // AltGr types a character; ⌘C, Return, ⌫, Esc, F2 and ↑ are the list's own.
    m_line->setText(QString());
    QVERIFY(inList(Qt::Key_At, "@", Qt::ControlModifier | Qt::AltModifier));
    m_line->setText(QString());
    QVERIFY(!inList(Qt::Key_C, "c", Qt::ControlModifier));
    QVERIFY(!inList(Qt::Key_C, "c", Qt::MetaModifier));
    QVERIFY(!inList(Qt::Key_Return, "\r"));
    QVERIFY(!inList(Qt::Key_Backspace, "\b"));
    QVERIFY(!inList(Qt::Key_Escape, "\x1b"));
    QVERIFY(!inList(Qt::Key_F2, QString()));
    QVERIFY(!inList(Qt::Key_Up, QString()));
    QVERIFY(!inList(Qt::Key_Space, " "));           // no line begins with one
    QVERIFY(list->hasFocus());
    QCOMPARE(m_line->text(), QString());
    // A line that isn't there takes nothing.
    m_line->hide();
    QVERIFY(!inList(Qt::Key_T, "t"));
}

void CommandKeys_Test::undoInAnEmptyLineIsTheShows()
{
    // The tab's own ⌘Z and ⇧⌘Z, as the Show Tree and Build have them.
    int undone = 0, redone = 0;
    QShortcut undo(QKeySequence::Undo, m_window), redo(QKeySequence::Redo, m_window);
    connect(&undo, &QShortcut::activated, this, [&undone]() { ++undone; });
    connect(&redo, &QShortcut::activated, this, [&redone]() { ++redone; });
    // Named, not the platform's first: that is Ctrl+Y on Windows, ⌃Y's.
    auto pressUndo = [this]() { key(Qt::Key_Z, Qt::ControlModifier); };
    auto pressRedo = [this]() { key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier); };
    int shows = 0;
    for (CommandKeys::Styles style : { CommandKeys::Styles(CommandKeys::Standard), CommandKeys::Styles(CommandKeys::Emacs),
                                      CommandKeys::Styles(CommandKeys::Vi), CommandKeys::Emacs | CommandKeys::Vi })
    {
        CommandKeys::setStyles(style);
        m_line->setText(QString());
        // Nothing typed: the show's.
        pressUndo();
        QCOMPARE(undone, ++shows);
        pressRedo();
        QCOMPARE(redone, shows);
        // Typing is the line's, there and back.
        type("cue 1");
        pressUndo();
        QCOMPARE(m_line->text(), QString());
        pressRedo();
        QCOMPARE(m_line->text(), QString("cue 1"));
        QCOMPARE(undone, shows);
        QCOMPARE(redone, shows);
        // What ran is no typing: ⌘Z takes back what it did.
        key(Qt::Key_Return);
        pressUndo();
        QCOMPARE(m_line->text(), QString());
        QCOMPARE(undone, ++shows);
        pressRedo();
        QCOMPARE(redone, shows);
    }
    // Cleared, not run: the line has it back.
    CommandKeys::setStyles(CommandKeys::Emacs);
    type("Towers");
    control(Qt::Key_U);
    pressUndo();
    QCOMPARE(m_line->text(), QString("Towers"));
    QCOMPARE(undone, shows);
    // Held down, it stops at the end of the typing.
    m_line->setText(QString());
    QKeyEvent held(QEvent::ShortcutOverride, Qt::Key_Z, Qt::ControlModifier, QString(), true);
    held.ignore();
    QApplication::sendEvent(m_line, &held);
    QVERIFY(held.isAccepted());
}

void CommandKeys_Test::standardIsAnyTextField()
{
    QSettings().remove(QStringLiteral("commandLine/keys"));
#ifdef Q_OS_MACOS
    QCOMPARE(CommandKeys::styles(), CommandKeys::Emacs);     // ⌃ is free there
#else
    QCOMPARE(CommandKeys::styles(), CommandKeys::Standard);  // Ctrl+A is everything, Ctrl+W the window
#endif
    CommandKeys::setStyles(CommandKeys::Standard);
    type("cue 1");
    for (Qt::Key k : { Qt::Key_A, Qt::Key_U, Qt::Key_W, Qt::Key_R, Qt::Key_C, Qt::Key_BracketLeft })
    {
        QKeyEvent ev(QEvent::KeyPress, k, CommandKeys::control());
        QVERIFY(!m_keys->keyPress(&ev));
    }
    // Copying is never the line's, whatever is picked.
    for (CommandKeys::Styles style : { CommandKeys::Styles(CommandKeys::Standard), CommandKeys::Styles(CommandKeys::Emacs),
                                      CommandKeys::Styles(CommandKeys::Vi), CommandKeys::Emacs | CommandKeys::Vi })
    {
        CommandKeys::setStyles(style);
        for (QKeySequence::StandardKey std : { QKeySequence::Copy, QKeySequence::Paste, QKeySequence::Cut })
        {
            const QKeyCombination keys = QKeySequence(std)[0];
            QKeyEvent ev(QEvent::KeyPress, keys.key(), keys.keyboardModifiers());
            QVERIFY(!m_keys->keyPress(&ev));
        }
    }
    // The lines run before are there without any of it, and Esc is as it was.
    CommandKeys::setStyles(CommandKeys::Standard);
    key(Qt::Key_Return);
    key(Qt::Key_Up);
    QCOMPARE(line(), QString("cue 1|"));
    key(Qt::Key_Escape);
    QCOMPARE(m_escapes, 1);
    QVERIFY(m_keys->modeLabel()->isHidden());
}

void CommandKeys_Test::vi_data()
{
    // Before (as set, then Esc: the cursor goes back one), the letters, after.
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("keys");
    QTest::addColumn<QString>("after");
    QTest::addColumn<bool>("typing");
    auto row = [](const char *before, const char *keys, const char *after, bool typing = false) {
        QTest::newRow(qPrintable(QStringLiteral("%1 in %2").arg(keys, before)))
            << QString(before) << QString(keys) << QString(after) << typing;
    };
    // Going about.
    row("cue 1.0.5 fade 3|", "0", "|cue 1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0w", "cue |1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0ww", "cue 1|.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0WW", "cue 1.0.5 |fade 3");
    row("cue 1.0.5 fade 3|", "02W", "cue 1.0.5 |fade 3");
    row("cue 1.0.5 fade 3|", "0e", "cu|e 1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0E", "cu|e 1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0EE", "cue 1.0.|5 fade 3");
    row("cue 1.0.5 fade 3|", "b", "cue 1.0.5 |fade 3");
    row("cue 1.0.5 fade 3|", "BB", "cue |1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "3h", "cue 1.0.5 fa|de 3");
    row("cue 1.0.5 fade 3|", "0$", "cue 1.0.5 fade |3");
    row("cue 1.0.5 fade 3|", "0f5", "cue 1.0.|5 fade 3");
    row("cue 1.0.5 fade 3|", "0f.;", "cue 1.0|.5 fade 3");
    row("cue 1.0.5 fade 3|", "0f.;,", "cue 1|.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0t.;", "cue 1.|0.5 fade 3");
    row("cue 1.0.5 fade 3|", "F.", "cue 1.0|.5 fade 3");
    row("cue 1.0.5 fade 3|", "0fz", "|cue 1.0.5 fade 3");
    row("  cue 1|", "^", "  |cue 1");
    row("cue|", "0llllll", "cu|e");
    // Taking away.
    row("cue 1.0.5 fade 3|", "0dW", "|1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0Wd2W", "cue |3");
    row("cue 1.0.5 fade 3|", "0W2dW", "cue |3");
    row("cue 1.0.5 fade 3|", "0WD", "cue| ");
    row("cue 1.0.5 fade 3|", "0Wd$", "cue| ");
    row("cue 1.0.5 fade 3|", "dB", "cue 1.0.5 |3");
    row("cue 1.0.5 fade 3|", "0df ", "|1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0dtf", "|fade 3");
    row("cue 1.0.5 fade 3|", "dd", "|");
    row("cue 1.0.5 fade 3|", "x", "cue 1.0.5 fade| ");
    row("cue 1.0.5 fade 3|", "03x", "| 1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "X", "cue 1.0.5 fade|3");
    row("cue 1.0.5 fade 3|", "0Wdiw", "cue |.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "0WdaW", "cue |fade 3");
    row("cue 1.0.5 fade 3|", "daW", "cue 1.0.5 fad|e");
    row("song \"Big Finish\" fade 3|", "0fBdi\"", "song \"|\" fade 3");
    row("song \"Big Finish\" fade 3|", "0da\"", "song | fade 3");
    // Changing.
    row("cue 1.0.5 fade 3|", "s9", "cue 1.0.5 fade 9|", true);
    row("cue 1.0.5 fade 3|", "0Wcw2", "cue 2|.0.5 fade 3", true);
    row("cue 1.0.5 fade 3|", "0WcW2", "cue 2| fade 3", true);
    row("cue 1.0.5 fade 3|", "0WcEx", "cue x| fade 3", true);
    row("cue 1.0.5 fade 3|", "0WCskip", "cue skip|", true);
    row("cue 1.0.5 fade 3|", "ccundo", "undo|", true);
    row("cue 1.0.5 fade 3|", "Sundo", "undo|", true);
    row("cue 1.0.5 fade 3|", "0Wihold ", "cue hold |1.0.5 fade 3", true);
    row("cue 1.0.5 fade 3|", "0Ax", "cue 1.0.5 fade 3x|", true);
    row("cue 1.0.5 fade 3|", "a5", "cue 1.0.5 fade 35|", true);
    row("cue 1.0.5 fade 3|", "Icopy ", "copy |cue 1.0.5 fade 3", true);
    row("cue 1.0.5 fade 3|", "r4", "cue 1.0.5 fade |4");
    row("cue 1.0.5 fade 3|", "02rz", "z|ze 1.0.5 fade 3");
    row("cue 1.0.5 fade 3|", "02~", "CU|e 1.0.5 fade 3");
    // Cut and put, copied and put.
    row("cue 1 cue 2|", "0dWP", "cue| 1 cue 2");
    row("cue 1 cue 2|", "0xp", "u|ce 1 cue 2");
    row("cue 1|", "0yw$p", "cue 1cue| ");
    row("cue 1|", "yyP", "cue |1cue 1");
    // What isn't one does nothing, and is never typed.
    row("cue 1|", "zZgq@%", "cue |1");
    row("cue 1|", "dz0", "|cue 1");
    row("|", "xXdw0$b.~rx", "|");
}

void CommandKeys_Test::vi()
{
    QFETCH(QString, before);
    QFETCH(QString, keys);
    QFETCH(QString, after);
    QFETCH(bool, typing);
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    setLine(before);
    key(Qt::Key_Escape);
    QVERIFY(m_keys->isNormal());
    type(keys);
    QCOMPARE(m_keys->isNormal(), !typing);
    QCOMPARE(line(), after);
    QCOMPARE(m_escapes, 0);
}

void CommandKeys_Test::viUndoesAndRepeats()
{
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    setLine("cue 1 cue 2 cue 3|");
    key(Qt::Key_Escape);
    type("0dW");
    QCOMPARE(line(), QString("|1 cue 2 cue 3"));
    type("u");
    QCOMPARE(m_line->text(), QString("cue 1 cue 2 cue 3"));
    type("0dW..");
    QCOMPARE(line(), QString("|2 cue 3"));
    // With what was typed after it.
    m_line->setText("cue 1 cue 2 cue 3");
    key(Qt::Key_Escape);
    type("0Wcwx");
    key(Qt::Key_Escape);
    QCOMPARE(line(), QString("cue |x cue 2 cue 3"));
    type("WW.");
    QCOMPARE(line(), QString("cue x cue |x cue 3"));
    QVERIFY(m_keys->isNormal());
    type("$i>");
    key(Qt::Key_Escape);
    type("0.");
    QCOMPARE(line(), QString("|>cue x cue x cue >3"));
    // Undo as everywhere else is vi's too: it stays in normal mode.
    key(Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(m_line->text(), QString("cue x cue x cue >3"));
    QVERIFY(m_keys->isNormal());
}

void CommandKeys_Test::viEarlierLines()
{
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    run("cue 1");
    run("cue 2");
    type("Tow");
    key(Qt::Key_Escape);
    type("k");
    QCOMPARE(line(), QString("|cue 2"));
    type("k");
    QCOMPARE(line(), QString("|cue 1"));
    type("j");
    QCOMPARE(line(), QString("|cue 2"));
    key(Qt::Key_Down);
    QCOMPARE(line(), QString("|Tow"));
    type("2k");
    QCOMPARE(line(), QString("|cue 1"));
    QVERIFY(m_keys->isNormal());
    // Changed and run from there.
    type("$r5");
    key(Qt::Key_Return);
    QCOMPARE(m_ran.last(), QString("cue 5"));
}

void CommandKeys_Test::viEscAndTabsList()
{
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    type("palette Bl");
    key(Qt::Key_Tab);
    key(Qt::Key_Down);
    const QString chosen = m_line->text();
    QVERIFY(m_completer->isOpen());
    // One Esc: the list goes, the line stays as it reads, letters are commands.
    key(Qt::Key_Escape);
    QVERIFY(!m_completer->isOpen());
    QCOMPARE(m_line->text(), chosen);
    QVERIFY(m_keys->isNormal());
    type("0");
    QCOMPARE(m_line->cursorPosition(), 0);
    QCOMPARE(m_escapes, 0);
    // Tab from there completes the word the cursor is in, typing again.
    m_line->setText("palette Bl");
    key(Qt::Key_Escape);
    QVERIFY(m_keys->isNormal());
    key(Qt::Key_Tab);
    QVERIFY(m_completer->isOpen());
    QVERIFY(!m_keys->isNormal());
    QCOMPARE(m_line->cursorPosition(), int(m_line->text().length()));
    // Half a command is what Esc lets go of first, then it is the tab's.
    control(Qt::Key_U);
    type("cue 1");
    key(Qt::Key_Escape);
    type("d");
    key(Qt::Key_Escape);
    QCOMPARE(m_escapes, 0);
    type("0");                                      // not d0
    QCOMPARE(line(), QString("|cue 1"));
    control(Qt::Key_BracketLeft);                   // Esc, for a hand on the letters
    QCOMPARE(m_escapes, 1);
}

void CommandKeys_Test::viStartsEachLineTyping()
{
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    type("cue 1");
    key(Qt::Key_Escape);
    key(Qt::Key_Return);
    QCOMPARE(m_ran, QStringList({ "cue 1" }));
    type("dd");                                     // letters, not a command
    QCOMPARE(line(), QString("dd|"));
    // And when the line gets the keyboard again.
    key(Qt::Key_Escape);
    QFocusEvent away(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
    QCoreApplication::sendEvent(m_line, &away);
    QVERIFY(m_keys->isNormal());                    // another window, and back
    QFocusEvent out(QEvent::FocusOut, Qt::MouseFocusReason);
    QCoreApplication::sendEvent(m_line, &out);
    QVERIFY(!m_keys->isNormal());
}

void CommandKeys_Test::viGoesOnTypingAfterAClick()
{
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    type("copy ");
    key(Qt::Key_Escape);
    // As a click on a cue in the tree puts it there.
    m_line->setText("copy cue 1.0.5 ");
    m_line->end(false);
    QVERIFY(!m_keys->isNormal());
    type("to 2");
    QCOMPARE(line(), QString("copy cue 1.0.5 to 2|"));
}

void CommandKeys_Test::viSaysWhichMode()
{
    QVERIFY(m_keys->modeLabel()->isHidden());
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    QVERIFY(m_keys->modeLabel()->isVisible());
    QLabel *block = m_line->findChild<QLabel *>("commandKeysBlock");
    QVERIFY(block != nullptr);
    type("cue 1.0.5");
    const QString typing = m_keys->modeLabel()->text();
    const int width = m_line->width();
    QVERIFY(block->isHidden());
    key(Qt::Key_Escape);
    QVERIFY(m_keys->modeLabel()->text() != typing);
    QCOMPARE(m_line->width(), width);
    // A block over the character it is on: there, and nowhere else.
    type("0W");
    QTRY_VERIFY(block->isVisible());
    QCOMPARE(block->text(), QString("1"));
    QTRY_COMPARE(m_line->cursorPositionAt(QPoint(block->x() + 1, m_line->height() / 2)), 4);
    QVERIFY(m_line->rect().contains(block->geometry()));
    type("$");
    QTRY_COMPARE(block->text(), QString("5"));
    QTRY_COMPARE(m_line->cursorPositionAt(QPoint(block->x() + 1, m_line->height() / 2)), 8);
    // It is seen, on a line with a style sheet of its own too.
    for (const char *sheet : { "", "background: #c8e0f0;" })
    {
        m_line->setStyleSheet(QLatin1String(sheet));
        QTest::qWait(20);
        const QImage shot = m_line->grab().toImage().scaled(m_line->size());
        QCOMPARE(shot.pixelColor(block->geometry().topLeft() + QPoint(0, 1)), m_line->palette().color(QPalette::Text));
        QVERIFY(shot.pixelColor(block->geometry().topRight() + QPoint(3, 1)) != m_line->palette().color(QPalette::Text));
    }
    // In a line longer than its field, too.
    m_line->setText(QString("Towers colour Blue ").repeated(12));
    key(Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(m_line->rect().contains(block->geometry()));
    type("i");
    QVERIFY(block->isHidden());
    QCOMPARE(m_keys->modeLabel()->text(), typing);
}

void CommandKeys_Test::theSettingIsForEveryLineAtOnce()
{
    QLineEdit *other = new QLineEdit(m_window);
    CommandKeys *keys = new CommandKeys(other, nullptr, other);
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Emacs | CommandKeys::Vi));
    QVERIFY(!keys->modeLabel()->isHidden() && !m_keys->modeLabel()->isHidden());
    // What one line cut, the other puts back.
    type("cue 1.0.5");
    control(Qt::Key_U);
    QKeyEvent yank(QEvent::KeyPress, Qt::Key_Y, CommandKeys::control());
    QVERIFY(keys->keyPress(&yank));
    QCOMPARE(other->text(), QString("cue 1.0.5"));
    // Off again while in normal mode: letters are letters.
    type("cue 2");
    key(Qt::Key_Escape);
    CommandKeys::setStyles(CommandKeys::Emacs);
    QVERIFY(!m_keys->isNormal());
    QVERIFY(m_keys->modeLabel()->isHidden());
    m_line->end(false);
    type("x");
    QCOMPARE(line(), QString("cue 2x|"));
}

void CommandKeys_Test::viWithoutTheEmacsKeys()
{
    CommandKeys::setStyles(CommandKeys::Vi);
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Vi));
    QKeyEvent start(QEvent::KeyPress, Qt::Key_A, CommandKeys::control());
    QVERIFY(!m_keys->keyPress(&start));
    type("cue 1.0.5");
    key(Qt::Key_Escape);
    type("0dw");
    QCOMPARE(line(), QString("|1.0.5"));
    // Both, as "vi" was when it was one or the other.
    QSettings().setValue(QStringLiteral("commandLine/keys"), QStringLiteral("vi"));
    QCOMPARE(CommandKeys::styles(), CommandKeys::Styles(CommandKeys::Emacs | CommandKeys::Vi));
}

QTEST_MAIN(CommandKeys_Test)
