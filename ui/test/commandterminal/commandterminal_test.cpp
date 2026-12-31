/*
  Q Light Controller Plus - qlcconsole
  commandterminal_test.cpp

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

#include <QXmlStreamWriter>
#include <QTextDocument>
#include <QTextBrowser>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QToolButton>
#include <QScrollBar>
#include <QSplitter>
#include <QSettings>
#include <QLineEdit>
#include <QLabel>
#include <QMenu>
#include <QtTest>
#include <qtestspontaneevent.h>

#include "showtreecontroller.h"
#include "commandterminal.h"
#include "commandmessage.h"
#include "commandprompt.h"
#include "keytriggers.h"
#include "controlmap.h"
#include "statecolours.h"
#include "showtreeview.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "showlevel.h"
#include "workbench.h"
#include "fixture.h"
#include "app.h"
#include "doc.h"

#include "commandterminal_test.h"

using namespace ShowTree;

void CommandTerminal_Test::initTestCase()
{
    qApp->setPalette(App::themePalette(App::ThemeBlue, qApp->palette()));
    StateColours::setTheme(App::ThemeBlue);
}

/* /Fall/Set 1: Preshow (0), Thriller (1), with 1.0.1 to 1.0.30. */
void CommandTerminal_Test::init()
{
    QSettings().remove(QStringLiteral("commandLine"));
    ShowLevel::instance()->resetForShow();
    m_doc = new Doc(this);
    for (const char *name : { "Towers", "Cyc" })
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(name + QStringLiteral(" 1"));
        f->setChannels(4);
        f->setAddress(m_doc->fixtures().count() * 8);
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor("#0000ff"), QColor(Qt::black)));
    m_doc->addPalette(blue);
    m_st = m_doc->showTree();
    const quint32 fall = m_st->addProduction("Fall", Numbering::ShowPartIteration);
    const quint32 set1 = m_st->addCueList(fall, "Set 1", ListMode::Tracking);
    m_st->addCueNumbered(set1, "0.0.1", "House");
    for (int i = 1; i <= 30; ++i)
        m_st->addCueNumbered(set1, QStringLiteral("1.0.%1").arg(i), QStringLiteral("Beat %1").arg(i));
    QVERIFY(m_st->setSectionName(set1, m_st->sections(set1).at(1), "Thriller"));
    makeView();
}

void CommandTerminal_Test::makeView()
{
    delete m_view;
    m_view = new ShowTreeView(nullptr, m_doc);
    m_view->resize(1460, 740);
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view));
    m_terminal = m_view->findChild<CommandTerminal *>("stCommandBar");
    m_split = m_view->findChild<QSplitter *>("stSplitter");
    QVERIFY(m_terminal != nullptr && m_split != nullptr);
    QCoreApplication::processEvents();
}

void CommandTerminal_Test::cleanup()
{
    delete m_view;
    m_view = nullptr;
    delete m_doc;
    QSettings().remove(QStringLiteral("commandLine"));
    ShowLevel::instance()->resetForShow();
}

QToolButton *CommandTerminal_Test::button(const char *name) const
{
    return m_view->findChild<QToolButton *>(QLatin1String(name));
}

void CommandTerminal_Test::open()
{
    QTest::mouseClick(button("stTerminalOpen"), Qt::LeftButton);
    QCoreApplication::processEvents();
    QVERIFY(m_terminal->isOpen());
}

void CommandTerminal_Test::run(const QString &line)
{
    m_view->commandLine()->setFocus();
    m_view->commandLine()->setText(line);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QCoreApplication::processEvents();
}

/** The show, as it is saved. */
static QByteArray saved(const ShowTreeController *st)
{
    QByteArray out;
    QXmlStreamWriter xml(&out);
    st->saveXML(&xml);
    return out;
}

/** Where @a w is in the view. */
static QRect in(const QWidget *view, const QWidget *w)
{
    return QRect(w->mapTo(view, QPoint(0, 0)), w->size());
}

void CommandTerminal_Test::theArrowOpensItUnderTheTree()
{
    // The single line at first, the whole width of the window at its foot.
    QVERIFY(!m_terminal->isOpen());
    QVERIFY(m_terminal->record()->isHidden());
    QVERIFY(m_terminal->width() > m_split->width() - 20);
    const QList<QWidget *> panes { m_split->widget(0), m_split->widget(1), m_split->widget(2) };
    const int pageWas = panes.at(2)->height();
    // What was done before it opened is in it too.
    run("cd 1.0.2");
    // Its answer has a row, and the line all of its own.
    QTRY_VERIFY(m_terminal->message()->height() > 5
                && m_view->commandLine()->height() >= m_view->commandLine()->sizeHint().height());
    const int treeWas = m_view->tree()->height();
    m_view->commandLine()->setText("Towers co");
    m_view->commandLine()->setFocus();
    open();
    QVERIFY(m_view->commandLine()->hasFocus());
    QCOMPARE(m_view->commandLine()->text(), QString("Towers co"));
    QVERIFY2(m_terminal->recordText().contains("cd 1.0.2"), qPrintable(m_terminal->recordText()));
    // Under the Library and the tree, from the one's left to the other's right.
    const QRect library = in(m_view, panes.at(0)), tree = in(m_view, panes.at(1)), at = in(m_view, m_terminal);
    QCOMPARE(at.left(), library.left());
    QCOMPARE(at.right(), tree.right());
    QCOMPARE(at.bottom(), tree.bottom());
    QVERIFY(in(m_view, m_view->tree()).bottom() < at.top());
    QCOMPARE(m_terminal->height(), m_terminal->heightFor(10));
    // The page beside it has the room of the line as well, and the splitter its panes.
    QVERIFY(panes.at(2)->height() > pageWas);
    QCOMPARE(m_split->count(), 3);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(m_split->widget(i), panes.at(i));
    // One click: the single line again, and the tree has its room.
    QTest::mouseClick(button("stTerminalFold"), Qt::LeftButton);
    QTRY_COMPARE(m_view->tree()->height(), treeWas);
    QVERIFY(!m_terminal->isOpen());
    QVERIFY(m_terminal->width() > m_split->width() - 20);
    QVERIFY(m_terminal->height() < 60);
    QCOMPARE(m_view->commandLine()->text(), QString("Towers co"));
    QCOMPARE(panes.at(0)->contentsMargins().bottom(), 0);
    QCOMPARE(panes.at(1)->contentsMargins().bottom(), 0);
    QVERIFY(m_view->findChild<QWidget *>("underPanesEdge")->isHidden());
}

void CommandTerminal_Test::itFollowsWhatIsOverIt()
{
    open();
    QWidget *library = m_split->widget(0), *tree = m_split->widget(1);
    m_split->setSizes({ 150, 700, 600 });
    QTRY_COMPARE(in(m_view, m_terminal).right(), in(m_view, tree).right());
    // Folded to a strip, the Library's width is the terminal's to have or not.
    library->hide();
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, tree).left());
    library->show();
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, library).left());
    // Lent to another place, it has all its height there.
    QWidget elsewhere;
    QHBoxLayout *into = new QHBoxLayout(&elsewhere);
    ShowTreeView::LibraryHost host;
    QVERIFY(m_view->lendLibrary(into, host));
    QTRY_COMPARE(library->contentsMargins().bottom(), 0);
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, tree).left());
    m_view->returnLibrary();
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, library).left());
    QTRY_VERIFY(library->contentsMargins().bottom() >= m_terminal->height());
    m_view->resize(1200, 700);
    QTRY_COMPARE(in(m_view, m_terminal).bottom(), in(m_view, tree).bottom());
}

void CommandTerminal_Test::overTheFoldedLibrary()
{
    // Folded to its strip, the terminal is under the strip and the tree.
    open();
    QWidget *library = m_split->widget(0), *tree = m_split->widget(1);
    const int was = library->width();
    m_view->setLibraryFolded(true);
    QWidget *strip = m_view->findChild<QWidget *>("stLibraryStrip");
    QVERIFY(strip != nullptr);
    QTRY_VERIFY(strip->isVisible() && library->width() < was);
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, library).left());
    QTRY_COMPARE(in(m_view, m_terminal).right(), in(m_view, tree).right());
    QVERIFY(in(m_view, strip).bottom() < in(m_view, m_terminal).top());
    // Opened again over it, it is as wide as it was; and folded with the
    // terminal closed, there is nothing left of its room.
    m_view->setLibraryFolded(false);
    QTRY_VERIFY(qAbs(library->width() - was) <= 2);
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, library).left());
    m_view->setLibraryFolded(true);
    m_view->findChild<QAbstractButton *>("stTerminalFold")->click();
    QTRY_COMPARE(library->contentsMargins().bottom(), 0);
    m_view->setLibraryFolded(false);
}

void CommandTerminal_Test::thePanesKeepTheirRoom()
{
    CommandTerminal::setLines(40);
    open();
    // Forty lines are more than there is: the tree keeps its search and rows.
    QVERIFY(m_terminal->height() < m_terminal->heightFor(40));
    QVERIFY2(m_view->tree()->height() >= m_view->tree()->minimumSizeHint().height(), qPrintable(QString::number(m_view->tree()->height())));
    const int was = m_terminal->height();
    m_view->resize(m_view->width(), 560);
    QTRY_VERIFY(m_terminal->height() < was);
    QVERIFY(m_view->tree()->height() >= m_view->tree()->minimumSizeHint().height());
    // The room is back, and so is it.
    m_view->resize(m_view->width(), 740);
    QTRY_COMPARE(m_terminal->height(), was);
}

void CommandTerminal_Test::itIsRemembered()
{
    open();
    QWidget *edge = m_view->findChild<QWidget *>("underPanesEdge");
    QVERIFY(edge != nullptr && edge->isVisible());
    QCOMPARE(in(m_view, edge).bottom() + 1, in(m_view, m_terminal).top());
    const int ten = m_terminal->height();
    QTest::mousePress(edge, Qt::LeftButton, Qt::NoModifier, QPoint(100, 2));
    QTest::mouseMove(edge, QPoint(100, 2 - 60));
    QTest::mouseRelease(edge, Qt::LeftButton, Qt::NoModifier, QPoint(100, 2));
    QCOMPARE(m_terminal->height(), ten + 60);
    makeView();
    QVERIFY(m_terminal->isOpen());
    QTRY_COMPARE(m_terminal->height(), ten + 60);
    QVERIFY(!m_view->commandLine()->hasFocus());
    // Another number of lines, or a double click, has it as high as they say.
    CommandTerminal::setLines(6);
    QTRY_COMPARE(m_terminal->height(), m_terminal->heightFor(6));
    edge = m_view->findChild<QWidget *>("underPanesEdge");
    QTest::mousePress(edge, Qt::LeftButton, Qt::NoModifier, QPoint(100, 2));
    QTest::mouseMove(edge, QPoint(100, 2 - 40));
    QTest::mouseRelease(edge, Qt::LeftButton, Qt::NoModifier, QPoint(100, 2));
    QCOMPARE(m_terminal->height(), m_terminal->heightFor(6) + 40);
    QTest::mouseDClick(edge, Qt::LeftButton, Qt::NoModifier, QPoint(100, 2));
    QCOMPARE(m_terminal->height(), m_terminal->heightFor(6));
    QTest::mouseClick(button("stTerminalFold"), Qt::LeftButton);
    makeView();
    QVERIFY(!m_terminal->isOpen());
}

void CommandTerminal_Test::put(int at)
{
    const QList<QAction *> places = button("stTerminalMenu")->menu()->actions();
    QCOMPARE(places.count(), 3);
    places.at(at)->trigger();
    QCoreApplication::processEvents();
    QVERIFY(places.at(at)->isChecked());
}

/* The owner, 2026-12-29: under the tree, "tho we might want more realestate
   under the workbench": the page's or the tree's height, as picked. */
void CommandTerminal_Test::underThePageInstead()
{
    const int whole = m_view->tree()->viewport()->height();
    const int line = m_terminal->height();
    open();
    QVERIFY(button("stTerminalMenu")->menu()->actions().first()->isChecked());
    put(CommandTerminal::UnderPage);
    QVERIFY(m_view->commandLine()->hasFocus());
    // Under the page alone, and the tree has the line's room too.
    QWidget *page = m_view->findChild<QSplitter *>("stVSplitter");
    auto under = [this](QWidget *w) {
        const QRect t = in(m_view, m_terminal), over = in(m_view, w);
        return t.left() == over.left() && t.width() == over.width() && t.bottom() == over.bottom();
    };
    QTRY_VERIFY(under(page));
    QCOMPARE(m_terminal->height(), m_terminal->heightFor(10));
    QVERIFY(m_view->tree()->viewport()->height() >= whole + line);
    // What the page shows ends over its edge.
    QWidget *edge = m_view->findChild<QWidget *>("underPanesEdge");
    for (const QWidget *w : page->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        QVERIFY2(w->isHidden() || in(m_view, w).bottom() < in(m_view, edge).top(), w->metaObject()->className());

    // The Workbench has the page's place: under that, and under the page again after it.
    run("cd 1.0.2");
    QVERIFY(m_view->openInWorkbench(m_view->currentCueId()));
    QTRY_VERIFY(under(m_view->dockedWorkbench()));
    QVERIFY(m_view->closeWorkbench());
    QTRY_VERIFY(under(page));
    QCOMPARE(m_view->findChild<Workbench *>()->contentsMargins().bottom(), 0);

    // The page dragged shut: it is under the tree, not lost.
    const QList<int> sizes = m_split->sizes();
    m_split->setSizes({ sizes.at(0), sizes.at(1) + sizes.at(2), 0 });
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, m_split->widget(0)).left());
    QVERIFY(m_terminal->isVisible());
    m_split->setSizes(sizes);
    QTRY_VERIFY(under(page));

    // Remembered, and folded it is the line under all of them.
    makeView();
    page = m_view->findChild<QSplitter *>("stVSplitter");
    QTRY_VERIFY(m_terminal->isOpen() && under(page));
    QTest::mouseClick(button("stTerminalFold"), Qt::LeftButton);
    QTRY_COMPARE(m_terminal->width(), m_split->width());
    QCOMPARE(page->contentsMargins().bottom(), 0);
    open();
    put(CommandTerminal::UnderTree);
    QTRY_COMPARE(in(m_view, m_terminal).left(), in(m_view, m_split->widget(0)).left());
    QCOMPARE(page->contentsMargins().bottom(), 0);
}

void CommandTerminal_Test::inItsOwnWindow()
{
    open();
    run("cd 1.0.3");
    const QString said = m_terminal->message()->text();
    m_view->commandLine()->setText("fade");
    put(CommandTerminal::OwnWindow);
    QWidget *win = m_terminal->window();
    QVERIFY(win != m_view && win->isVisible());
    QCOMPARE(win->windowTitle(), QString("Command Line"));
    // As it was, and the tab has all of its height.
    QCOMPARE(m_view->commandLine()->text(), QString("fade"));
    QCOMPARE(m_terminal->message()->text(), said);
    QVERIFY(m_view->findChild<QWidget *>("underPanesEdge")->isHidden());
    QCOMPARE(m_split->widget(1)->contentsMargins().bottom(), 0);
    // All of the path, and the cue by its name: the tree may be out of sight.
    const QLabel *path = m_view->findChild<QLabel *>("stTerminalPath");
    win->resize(900, win->height());
    QTRY_VERIFY2(path->text().contains("<b>1.0.3 Beat 3</b>") && path->text().contains("Fall"), qPrintable(path->text()));
    QCOMPARE(m_view->findChild<CommandPrompt *>("stCommandPrompt")->text(), QString("1.0.3>"));

    // One keyboard still: a letter typed in the tree, and Esc back to it.
    m_view->commandLine()->clear();
    m_view->activateWindow();
    m_view->tree()->setFocus();
    QTRY_VERIFY(m_view->tree()->hasFocus());
    QTest::keyClicks(m_view->tree(), "h");
    QCOMPARE(m_view->commandLine()->text(), QString("h"));
    QTRY_VERIFY(win->isActiveWindow() && m_view->commandLine()->hasFocus());
    m_view->commandLine()->clear();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QTRY_VERIFY(m_view->isActiveWindow() && m_view->tree()->hasFocus());

    // ⌘Z in the empty line there is the show's too.
    win->activateWindow();
    QTRY_VERIFY(win->isActiveWindow());
    run("fade 7");
    const quint32 cue = m_view->currentCueId();
    QCOMPARE(m_st->cue(cue)->fadeIn, 7000u);
    QTest::keySequence(m_view->commandLine(), QKeySequence::Undo);
    QTRY_VERIFY(m_st->cue(cue)->fadeIn != 7000u);

    // The app quits: it is there the next time, once the tab is.
    makeView();
    QTRY_VERIFY(m_terminal->isOpen() && m_terminal->window() != m_view && m_terminal->window()->isVisible());
    QVERIFY(!m_view->commandLine()->hasFocus());
    // Closed by its button: the line is in the tab again, and so it stays.
    win = m_terminal->window();
    QCloseEvent close;
    QSpontaneKeyEvent::setSpontaneous(&close);
    qApp->notify(win, &close);
    QTRY_VERIFY(!win->isVisible());
    QVERIFY(!m_terminal->isOpen());
    QCOMPARE(m_terminal->window(), m_view);
    QTRY_COMPARE(m_terminal->width(), m_split->width());
    // The arrow opens the window again.
    QVERIFY(button("stTerminalOpen")->toolTip().contains("window"));
    open();
    QCOMPARE(m_terminal->window(), win);
    // Closed by something else than the person: the line isn't lost with it.
    win->close();
    QTRY_COMPARE(m_terminal->window(), m_view);
    QVERIFY(m_terminal->isVisible() && !m_terminal->isOpen());
    // Neither place: folded, then picked for the next time.
    CommandTerminal::setPlace(CommandTerminal::UnderTree);
    open();
    QCOMPARE(m_terminal->window(), m_view);
}

/* A half-typed line takes a click in the tree from its own window too. */
void CommandTerminal_Test::aClickInTheTreeAnswersTheWindow()
{
    open();
    put(CommandTerminal::OwnWindow);
    run("cd 1.0.3");
    QLineEdit *line = m_view->commandLine();
    line->setFocus();
    line->setText("copy to ");
    QTRY_VERIFY(line->hasFocus());
    QTreeWidgetItem *row = m_view->tree()->itemBelow(m_view->tree()->currentItem());
    QVERIFY(row != nullptr);
    // The press on the tree has its window in front first.
    m_view->activateWindow();
    QTRY_VERIFY(!line->hasFocus());
    QTest::mouseClick(m_view->tree()->viewport(), Qt::LeftButton, Qt::NoModifier, m_view->tree()->visualItemRect(row).center());
    QCOMPARE(line->text().trimmed(), QString("copy to 1.0.4"));
    QTRY_VERIFY(line->hasFocus());
    // Left alone a while, a click selects again.
    line->setText("copy to ");
    m_view->activateWindow();
    QTest::qWait(400);
    QTest::mouseClick(m_view->tree()->viewport(), Qt::LeftButton, Qt::NoModifier, m_view->tree()->visualItemRect(row).center());
    QCOMPARE(line->text(), QString("copy to "));
    QCOMPARE(m_view->tree()->currentItem(), row);
}

void CommandTerminal_Test::theRecordReadsAsATerminal()
{
    open();
    run("cd 1.0.2");
    run("Towers colour Blue");
    // The last answer is under its line, right over the prompt.
    QVERIFY2(m_view->commandMessage().startsWith(QString::fromUtf8("✓")), qPrintable(m_view->commandMessage()));
    const int foot = in(m_view, m_terminal->record()).bottom();
    QVERIFY(qAbs(in(m_view, m_terminal->message()).top() - foot) <= 3);
    QVERIFY(in(m_view, m_terminal->message()).bottom() <= in(m_view, m_view->commandLine()).top());
    run("cd Nowhere");
    // Said there, and a new prompt under it; the line is among the earlier ones.
    QVERIFY(m_terminal->message()->isError());
    QCOMPARE(m_view->commandLine()->text(), QString());
    QTest::keyClick(m_view->commandLine(), Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(m_view->commandLine()->text(), QString("cd Nowhere"));
    // An error's time runs out in the row; the record keeps it.
    QVERIFY(m_view->selectNode(m_st->cueList(m_st->productions().first().lists.first().id)->cues.at(4).id));
    QCOMPARE(m_view->commandMessage(), QString());
    run("fade 2");
    run("ls");
    const QStringList rows = m_terminal->recordText().split('\n');
    const int at = int(rows.indexOf("1.0.2> Towers colour Blue"));
    QVERIFY2(at > 0, qPrintable(rows.join('\n')));
    QVERIFY(rows.at(at + 1).startsWith(QString::fromUtf8("✓ ")));
    QCOMPARE(rows.at(at + 2), QString("Towers> cd Nowhere"));
    QVERIFY(rows.at(at + 3).startsWith(CommandMessage::errorMark()));
    QCOMPARE(rows.at(at + 4), QString("1.0.4> fade 2"));
    // A page (help, ls) is in it, not in a pane over it.
    run("help fade");
    QVERIFY(!m_view->isHelpShown());
    QVERIFY(m_terminal->recordText().contains("Examples"));
    QCOMPARE(m_view->commandMessage(), QString());
    // It scrolls, and stays at its end while lines come.
    for (int i = 5; i < 20; ++i)
        run(QStringLiteral("cd 1.0.%1").arg(i));
    const QScrollBar *bar = m_terminal->record()->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 0);
    QTRY_COMPARE(bar->value(), bar->maximum());
}

void CommandTerminal_Test::anEarlierLineComesBackByAClick()
{
    open();
    run("cd 1.0.2");
    run("fade 2");
    run("cd 1.0.5");
    const quint32 cue = m_view->currentId();
    emit m_terminal->record()->anchorClicked(QUrl("typed:cd%201.0.2"));
    QCOMPARE(m_view->commandLine()->text(), QString("cd 1.0.2"));
    QVERIFY(m_view->commandLine()->hasFocus());
    QCOMPARE(m_view->currentId(), cue);
    // It is a link where it stands, a '#' and a '%' in it and all.
    run("Towers colour #33aa55");
    QTextCursor at(m_terminal->record()->document());
    at = m_terminal->record()->document()->find("colour #33aa55", at);
    QVERIFY(!at.isNull());
    emit m_terminal->record()->anchorClicked(QUrl(at.charFormat().anchorHref()));
    QCOMPARE(m_view->commandLine()->text(), QString("Towers colour #33aa55"));
}

void CommandTerminal_Test::escTakesTheClickedLineAway()
{
    open();
    run("cd 1.0.2");
    run("cd 1.0.5");
    QLineEdit *line = m_view->commandLine();
    // Nothing typed: Esc empties the line, the next one goes to the tree.
    emit m_terminal->record()->anchorClicked(QUrl("typed:cd%201.0.2"));
    QCOMPARE(line->text(), QString("cd 1.0.2"));
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QString());
    QVERIFY(line->hasFocus());
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(m_view->tree()->hasFocus());

    // A half-typed line comes back, after two clicks too.
    line->setFocus();
    line->setText("Towers co");
    emit m_terminal->record()->anchorClicked(QUrl("typed:cd%201.0.2"));
    emit m_terminal->record()->anchorClicked(QUrl("typed:cd%201.0.5"));
    QCOMPARE(line->text(), QString("cd 1.0.5"));
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QString("Towers co"));

    // An example of the help: Esc closes the help, then takes it away.
    line->clear();
    m_terminal->setOpen(false);
    run("help");
    QVERIFY(m_terminal->help()->isVisible());
    emit m_terminal->help()->anchorClicked(QUrl("ex:cue%201.0.4"));
    QCOMPARE(line->text(), QString("cue 1.0.4"));
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!m_terminal->help()->isVisible());
    QCOMPARE(line->text(), QString("cue 1.0.4"));
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QString());
    open();

    // Once it is changed it is what the person typed: Esc leaves it alone.
    line->clear();
    emit m_terminal->record()->anchorClicked(QUrl("typed:cd%201.0.2"));
    QTest::keyClicks(line, "x");
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QString("cd 1.0.2x"));
    QVERIFY(m_view->tree()->hasFocus());
}

void CommandTerminal_Test::typingInTheRecordGoesToTheLine()
{
    open();
    run("cd 1.0.2");
    m_terminal->record()->setFocus();
    QTest::keyClick(m_terminal->record(), Qt::Key_F, Qt::NoModifier);
    QCOMPARE(m_view->commandLine()->text(), QString("f"));
    QVERIFY(m_view->commandLine()->hasFocus());
    // To copy from it, the keys stay there.
    m_terminal->record()->setFocus();
    QTest::keySequence(m_terminal->record(), QKeySequence(QKeySequence::SelectAll));
    QVERIFY(m_terminal->record()->hasFocus());
    QVERIFY(m_terminal->record()->textCursor().hasSelection());
}

void CommandTerminal_Test::aLongAnswerGoesInTheRecord()
{
    open();
    QTextBrowser *pane = m_terminal->help();
    // As AI Assist writes it: the question and Close in a row, the answer under it.
    auto answers = [pane](const char *question, const char *html) {
        pane->setHtml(QStringLiteral("<table width=\"100%\"><tr><td><b>? %1</b></td><td align=\"right\"><a href=\"ai:close\">"
                                     "Close</a></td></tr></table>%2").arg(QLatin1String(question), QLatin1String(html)));
        pane->show();
    };
    // The next line has it over it, without the row.
    run("cd 1.0.2");
    answers("cd 1.0.2", "<p>Beat 2 has no layers.</p><p>Asked: <a href=\"ex:help%20cue\"><code>help cue</code></a></p>");
    QVERIFY(!m_terminal->recordText().contains("no layers."));
    run("cd 1.0.3");
    QVERIFY(pane->isHidden());
    QString all = m_terminal->recordText();
    QVERIFY2(all.contains("Beat 2 has no layers.") && !all.contains("Close"), qPrintable(all));
    QCOMPARE(all.count("cd 1.0.2"), 1);
    QVERIFY(all.indexOf("has no layers.") < all.indexOf("cd 1.0.3"));
    // Its example goes in the line, as in the pane.
    emit m_terminal->record()->anchorClicked(QUrl(QStringLiteral("ex:cue%201.0.4")));
    QCOMPARE(m_view->commandLine()->text(), QString("cue 1.0.4"));
    m_view->commandLine()->clear();
    // Esc puts it there too. Another line has run since the question: it says which it answers.
    answers("and now", "<p>Still dark.</p>");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(pane->isHidden() && m_terminal->recordText().contains("Still dark."));
    QVERIFY2(m_terminal->recordText().contains("? and now"), qPrintable(m_terminal->recordText()));
    // One that is on its way isn't kept, and one that proposes something waits for its yes or no.
    bool asking = true;
    m_terminal->setWaiting([&asking]() { return asking; });
    answers("a word", "<p>Not a command: asked AI Assist.</p>");
    run("cd 1.0.3");
    QVERIFY(!pane->isHidden() && !m_terminal->recordText().contains("asked AI Assist"));
    asking = false;
    pane->setHtml("<p><b>? make it red</b></p><p><a href=\"ai:apply\">Apply</a></p>");
    run("cd 1.0.2");
    QVERIFY(!pane->isHidden() && !m_terminal->recordText().contains("Apply"));
    // The words of the help are no answer.
    pane->hide();
    button("stCommandHelpButton")->click();
    QVERIFY(pane->isVisible());
    all = m_terminal->recordText();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(pane->isHidden());
    QCOMPARE(m_terminal->recordText(), all);
    // Folded, the pane stays as it was, and is in the record once.
    QTest::mouseClick(button("stTerminalFold"), Qt::LeftButton);
    answers("folded", "<p>Once only.</p>");
    run("cd 1.0.3");
    run("cd 1.0.4");
    QVERIFY(!pane->isHidden());
    QCOMPARE(m_terminal->recordText().count("Once only."), 1);
}

void CommandTerminal_Test::clearEmptiesIt()
{
    open();
    run("cd 1.0.2");
    run("Towers colour Blue");
    const QByteArray show = saved(m_st);
    run("clear");
    QCOMPARE(m_terminal->recordText(), QString());
    QCOMPARE(m_view->commandMessage(), QString());
    QCOMPARE(saved(m_st), show);
    // The next line starts at the top of an empty one, in its colours.
    run("cd 1.0.3");
    QVERIFY(m_terminal->recordText().startsWith("Towers> cd 1.0.3"));
}

void CommandTerminal_Test::theTitleHasTheWholePath()
{
    open();
    QLabel *title = m_view->findChild<QLabel *>("stTerminalPath");
    run("cd 1.0.2");
    QTextDocument text;
    auto reads = [&]() {
        text.setHtml(title->text());
        return text.toPlainText();
    };
    QCOMPARE(reads(), QString::fromUtf8("Fall ▸ Set 1 ▸ Thriller ▸ 1.0.2"));
    QCOMPARE(m_terminal->prompt()->text(), QString("1.0.2>"));
    // A part of it is a way there.
    emit title->linkActivated("up:1");
    QCOMPARE(m_view->currentKind(), ShowTreeView::SectionNode);
    QCOMPARE(reads(), QString::fromUtf8("Fall ▸ Set 1 ▸ Thriller"));
    emit title->linkActivated("up:2");
    QCOMPARE(m_view->currentKind(), ShowTreeView::ProductionNode);
    // Narrow, it loses its front, and the tooltip has it all.
    run("cd 1.0.2");
    m_split->setSizes({ 100, 200, 1100 });
    m_split->widget(0)->hide();
    QTRY_VERIFY2(reads().startsWith(QString::fromUtf8("… ▸ ")) && reads().endsWith("1.0.2"), qPrintable(reads()));
    QCOMPARE(title->toolTip(), QString("/Fall/Set 1/Thriller/1.0.2"));
    m_view->tree()->setCurrentItem(nullptr);
    m_view->tree()->clearSelection();
    QCOMPARE(reads(), QString("The top of the tree"));
}

void CommandTerminal_Test::thePromptSaysTheLastPartOrAll()
{
    run("cd 1.0.2");
    CommandPrompt *prompt = m_terminal->prompt();
    QCOMPARE(prompt->text(), QString("1.0.2>"));
    QVERIFY(prompt->toolTip().contains("/Fall/Set 1/Thriller/1.0.2"));
    CommandTerminal::setWholePrompt(true);
    QCOMPARE(prompt->text(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    run("Towers colour Blue");
    QCOMPARE(prompt->text(), QString("/Fall/Set 1/Thriller/1.0.2/Towers>"));
    CommandTerminal::setWholePrompt(false);
    QCOMPARE(prompt->text(), QString("Towers>"));
    m_view->tree()->setCurrentItem(nullptr);
    m_view->tree()->clearSelection();
    QCOMPARE(prompt->text(), QString("/>"));
}

void CommandTerminal_Test::earlierLinesAreKept()
{
    run("cd 1.0.2");
    run("fade 2");
    makeView();
    m_view->commandLine()->setFocus();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(m_view->commandLine()->text(), QString("fade 2"));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(m_view->commandLine()->text(), QString("cd 1.0.2"));
}

void CommandTerminal_Test::inOperateTheKeysStayTheShows()
{
    run("cd 1.0.2");
    m_view->tree()->setFocus();
    m_doc->setMode(Doc::Operate);
    QTest::mouseClick(button("stTerminalOpen"), Qt::LeftButton);
    QVERIFY(m_terminal->isOpen());
    QVERIFY(!m_view->commandLine()->hasFocus());
    // Reading in it takes no key from a hit.
    QTest::mouseClick(m_terminal->record()->viewport(), Qt::LeftButton);
    QVERIFY(!m_terminal->record()->hasFocus());
    m_doc->setMode(Doc::Design);
    m_terminal->record()->setFocus();
    QVERIFY(m_terminal->record()->hasFocus());
    m_doc->setMode(Doc::Operate);
    QVERIFY(!m_terminal->record()->hasFocus());
    // From there a hit's own key is the hit's: it plays, or says why not.
    const quint32 stab = m_st->addHit(HitScope::Cue, m_view->currentCueId(), "Stab");
    QVERIFY(m_st->cue(stab) != nullptr);
    ControlMap *cm = m_doc->controlMap();
    KeyTriggers keys(m_doc);
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_J), ControlMap::hit(stab), ControlMap::Momentary });
    m_view->activateWindow();
    m_view->tree()->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(m_view->tree()));
    QSignalSpy fired(cm, &ControlMap::fired), blocked(cm, &ControlMap::blocked);
    QTest::keyClick(m_view->tree(), Qt::Key_J);
    QCOMPARE(int(fired.count() + blocked.count()), 1);
    QCOMPARE(m_view->commandLine()->text(), QString());
    m_doc->setMode(Doc::Design);
}

void CommandTerminal_Test::itsColoursRead()
{
    open();
    const QPalette was = qApp->palette();
    const QStringList names { "ink", "answer", "prompt", "error", "link" };
    for (int theme : { App::ThemeTan, App::ThemeBlue, App::ThemeQLCOriginal, App::ThemeRedShift, App::ThemeVSCodeDark })
    {
        qApp->setPalette(App::themePalette(theme, was));
        StateColours::setTheme(theme);
        QColor paper;
        for (CommandTerminal::Look look : { CommandTerminal::Theme, CommandTerminal::Green, CommandTerminal::Amber })
        {
            CommandTerminal::setLook(look);
            const CommandTerminal::Colours c = m_terminal->colours();
            const QList<QColor> all { c.ink, c.said, c.prompt, c.error, c.link };
            for (int i = 0; i < all.count(); ++i)
                QVERIFY2(StateColours::contrast(all.at(i), c.paper) >= 4.5,
                         qPrintable(QStringLiteral("theme %1 look %2 %3: %4").arg(theme).arg(look).arg(names.at(i))
                                        .arg(StateColours::contrast(all.at(i), c.paper))));
            for (const QColor &one : { c.ink, c.link })
                QVERIFY2(StateColours::contrast(one, c.title) >= 4.5,
                         qPrintable(QStringLiteral("theme %1 look %2: title %3").arg(theme).arg(look)
                                        .arg(StateColours::contrast(one, c.title))));
            // What is painted is what was picked.
            QCOMPARE(m_terminal->record()->viewport()->palette().color(QPalette::Base), c.paper);
            QCOMPARE(m_view->commandLine()->palette().color(QPalette::Text), c.ink);
            if (look == CommandTerminal::Theme)
            {
                paper = c.paper;
                QVERIFY2(paper != qApp->palette().color(QPalette::Base), "a place of its own beside the tree");
            }
            else
                QCOMPARE(c.paper, theme == App::ThemeRedShift ? paper : QColor(Qt::black));
        }
    }
    // Folded, the single line is the window's own.
    qApp->setPalette(was);
    StateColours::setTheme(App::ThemeBlue);
    QTest::mouseClick(button("stTerminalFold"), Qt::LeftButton);
    QCOMPARE(m_view->commandLine()->palette().color(QPalette::Text), was.color(QPalette::Text));
}

QTEST_MAIN(CommandTerminal_Test)
