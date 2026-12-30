/*
  Q Light Controller Plus - qlcconsole
  commandprompt_test.cpp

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

#include <QTreeWidgetItemIterator>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QScrollBar>
#include <QTreeWidget>
#include <QLineEdit>
#include <QLabel>
#include <QtTest>

#include "showtreecontroller.h"
#include "commandclicks.h"
#include "controlmap.h"
#include "keytriggers.h"
#include "commandprompt.h"
#include "commandterminal.h"
#include "fixturegroup.h"
#include "showtreeview.h"
#include "showlevel.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "app.h"
#include "doc.h"

#include "commandprompt_test.h"

using namespace ShowTree;

void CommandPrompt_Test::initTestCase()
{
    // The pictures in the app's own dark palette.
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
        qApp->setPalette(App::themePalette(App::ThemeBlue, qApp->palette()));
}

/* /Fall/Set 1: Preshow (0), Thriller (1), Smooth Criminal (2).
   /Fall/Set 2: Encore (1). */
void CommandPrompt_Test::init()
{
    ShowLevel::instance()->resetForShow();
    CommandTerminal::setWholePrompt(true);      // its last part alone: commandterminal_test's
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
    m_fall = m_st->addProduction("Fall", Numbering::ShowPartIteration);
    m_set1 = m_st->addCueList(m_fall, "Set 1", ListMode::Tracking);
    const quint32 set2 = m_st->addCueList(m_fall, "Set 2", ListMode::Tracking);
    const QList<QPair<const char *, const char *>> cues {
        { "0.0.1", "House" }, { "1.0.1", "Door opens" }, { "1.0.2", "Zombies rise" }, { "1.0.3", "Chorus" },
        { "1.0.4", "Out" }, { "2.0.1", "Lean" }, { "2.0.2", "Coin toss" }
    };
    for (const auto &c : cues)
        m_st->addCueNumbered(m_set1, c.first, c.second);
    const QStringList songs { "Preshow", "Thriller", "Smooth Criminal" };
    for (int i = 0; i < songs.count(); ++i)
        QVERIFY(m_st->setSectionName(m_set1, m_st->sections(m_set1).at(i), songs.at(i)));
    m_st->addCueNumbered(set2, "1.0.1", "Bow");
    QVERIFY(m_st->setSectionName(set2, m_st->sections(set2).first(), "Encore"));

    m_view = new ShowTreeView(nullptr, m_doc);
    m_view->resize(1500, 900);
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view));
    m_prompt = m_view->findChild<CommandPrompt *>("stCommandPrompt");
    QVERIFY(m_prompt != nullptr);
    QVERIFY(m_view->isCommandLineVisible());
}

void CommandPrompt_Test::cleanup()
{
    delete m_view;
    delete m_doc;
    CommandTerminal::setWholePrompt(false);
    ShowLevel::instance()->resetForShow();
}

QTreeWidgetItem *CommandPrompt_Test::row(int kind, const QString &name) const
{
    for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind && (*it)->text(0).contains(name))
            return *it;
    return nullptr;
}

void CommandPrompt_Test::click(QTreeWidgetItem *item, Qt::KeyboardModifiers mods)
{
    QVERIFY(item != nullptr);
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    m_view->tree()->scrollToItem(item);
    QTest::mouseClick(m_view->tree()->viewport(), Qt::LeftButton, mods,
                      m_view->tree()->visualItemRect(item).center());
}

QString CommandPrompt_Test::run(const QString &line)
{
    m_view->commandLine()->setFocus();
    m_view->commandLine()->setText(line);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    return m_view->commandMessage();
}

QString CommandPrompt_Test::said() const
{
    return m_view->commandMessage();
}

QString CommandPrompt_Test::prompt() const
{
    return m_prompt->text();
}

int CommandPrompt_Test::kind() const
{
    const QTreeWidgetItem *item = m_view->tree()->currentItem();
    return item == nullptr ? -1 : item->data(0, ShowTreeView::KindRole).toInt();
}

quint32 CommandPrompt_Test::cue(const QString &number) const
{
    const CueList *list = m_st->cueList(m_set1);
    const int i = indexOfNumber(*list, number);
    return i < 0 ? invalidId() : list->cues.at(i).id;
}

QString CommandPrompt_Test::cues(const QString &part) const
{
    QStringList out;
    for (const Cue &c : m_st->cueList(m_set1)->cues)
        if (c.number.startsWith(part))
            out << c.number + QLatin1Char(' ') + c.name;
    return out.join(QStringLiteral(", "));
}

void CommandPrompt_Test::itSaysWhatIsSelected()
{
    QVERIFY(m_view->selectNode(m_fall));
    QCOMPARE(prompt(), QString("/Fall>"));
    QVERIFY(m_view->selectNode(m_set1));
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));
    QVERIFY(m_view->selectNode(cue("1.0.2")));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    QVERIFY(m_view->selectNode(cue("2.0.1")));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Smooth Criminal/2.0.1>"));
    // It stands before the line, on the same row.
    const QLineEdit *line = m_view->commandLine();
    QCOMPARE(m_prompt->parentWidget(), line->parentWidget());
    QTRY_VERIFY(m_prompt->geometry().right() < line->geometry().left());
    QVERIFY(qAbs(m_prompt->geometry().center().y() - line->geometry().center().y()) <= 2);
}

void CommandPrompt_Test::aClickInTheTreeMovesIt()
{
    click(row(ShowTreeView::SectionNode, "Thriller"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    // The line, and what it makes, are there too.
    QVERIFY(run("cue 3").contains("1.0.3"));
    QCOMPARE(m_view->currentId(), cue("1.0.3"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.3>"));
    click(row(ShowTreeView::CueNode, "Lean"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Smooth Criminal/2.0.1>"));
    // Short numbers are that song's from its cue too, and + goes after it.
    QVERIFY(run("cue 2").contains("2.0.2"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Smooth Criminal/2.0.2>"));
    click(row(ShowTreeView::ListNode, "Set 2"));
    QCOMPARE(prompt(), QString("/Fall/Set 2>"));
    click(row(ShowTreeView::ProductionNode, "Fall"));
    QCOMPARE(prompt(), QString("/Fall>"));
    m_view->tree()->setCurrentItem(nullptr);
    m_view->tree()->clearSelection();
    QCOMPARE(prompt(), QString("/>"));
}

void CommandPrompt_Test::layersHitsAndSeveralCues()
{
    Target towers;
    towers.groups << m_doc->fixtureGroups().first()->id();
    const QString group = m_doc->fixtureGroups().first()->name();
    QVERIFY(m_st->addLayer(cue("1.0.2"), towers) != invalidId());
    QVERIFY(m_st->addHit(HitScope::Cue, cue("1.0.3"), "Scream") != invalidId());
    QVERIFY(m_st->addHit(HitScope::List, m_set1, "Clap") != invalidId());
    QTRY_VERIFY(row(ShowTreeView::LayerNode, group) != nullptr);
    const QString thriller = "/Fall/Set 1/Thriller";

    click(row(ShowTreeView::LayerNode, group));
    QCOMPARE(prompt(), thriller + "/1.0.2/" + group + ">");
    run("cd ..");
    QCOMPARE(prompt(), thriller + "/1.0.2>");
    QCOMPARE(m_view->currentId(), cue("1.0.2"));
    run("cd " + group);
    QCOMPARE(prompt(), thriller + "/1.0.2/" + group + ">");
    QCOMPARE(kind(), int(ShowTreeView::LayerNode));
    // Carried in, the next cue's row for it is no layer of that cue: what a
    // line acts on there is the cue.
    click(row(ShowTreeView::TrackedLayerNode, group));
    QCOMPARE(prompt(), thriller + "/1.0.3>");

    click(row(ShowTreeView::CueNode, "Scream"));
    QCOMPARE(prompt(), thriller + "/1.0.3.H1>");
    click(row(ShowTreeView::CueNode, "Clap"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Clap>"));

    // Several: all of them, and what is typed next is on all of them.
    click(row(ShowTreeView::CueNode, "Door opens"));
    click(row(ShowTreeView::CueNode, "Chorus"), Qt::ControlModifier);
    QCOMPARE(prompt(), thriller + "/1.0.1, 1.0.3>");
    click(row(ShowTreeView::CueNode, "Zombies rise"), Qt::ControlModifier);
    QCOMPARE(prompt(), thriller + "/1.0.1 thru 1.0.3>");
    run("skip");
    for (const char *n : { "1.0.1", "1.0.2", "1.0.3" })
        QVERIFY(m_st->cue(cue(n))->skip);
    QCOMPARE(prompt(), thriller + "/1.0.1 thru 1.0.3>");
    // Of two songs: the list has them both.
    click(row(ShowTreeView::CueNode, "Lean"), Qt::ControlModifier);
    QCOMPARE(prompt(), QString("/Fall/Set 1/1.0.1 thru 1.0.3, 2.0.1>"));
    run("cd ..");
    QCOMPARE(kind(), int(ShowTreeView::ListNode));
    run("cd -");
    QCOMPARE(m_view->tree()->selectedItems().count(), 4);
    QCOMPARE(prompt(), QString("/Fall/Set 1/1.0.1 thru 1.0.3, 2.0.1>"));
}

void CommandPrompt_Test::theMouseAndItsLineAgree()
{
    // After what the mouse does, the prompt is the row selected and the line
    // shown, run there, does the same.
    auto rowNumber = [this]() {
        const CueList *l = m_st->listOfCue(m_view->currentCueId());
        return l == nullptr ? QString() : m_st->cueNumber(*l, l->indexOf(m_view->currentCueId()));
    };
    auto same = [&]() { return prompt() == "/Fall/Set 1/" + QString(rowNumber().startsWith('2') ? "Smooth Criminal/" : "Thriller/")
                                               + rowNumber() + ">"; };
    click(row(ShowTreeView::CueNode, "Zombies rise"));
    const quint32 zombies = cue("1.0.2");
    m_st->setCuesSkipped({ zombies }, true);
    QTRY_COMPARE(m_view->typedLine(), QString("skip 1.0.2"));
    QVERIFY2(same(), qPrintable(prompt()));
    QVERIFY(m_st->undoShared());
    QVERIFY(!m_st->cue(zombies)->skip);
    run("skip 1.0.2");
    QVERIFY(m_st->cue(zombies)->skip);
    // Duplicated and deleted: the row it leaves selected.
    m_view->setRoomAsker([](const ShowTreeCommand::Room &) { return ShowTreeView::RoomPoints; });
    QVERIFY(m_view->duplicateOrAddCue());
    QVERIFY(rowNumber() != "1.0.2");
    QVERIFY2(same(), qPrintable(prompt()));
    click(row(ShowTreeView::CueNode, "Lean"));
    m_st->removeCue(cue("2.0.1"));
    QTRY_VERIFY2(rowNumber().isEmpty() ? !prompt().contains("2.0.1") : same(), qPrintable(prompt()));
    // Moved to the other song: its row has another number, and so has it.
    QVERIFY(m_view->selectNode(zombies));
    run("move 1.0.2 after 2.0.2");
    QVERIFY2(rowNumber().startsWith("2."), qPrintable(rowNumber()));
    QVERIFY2(same(), qPrintable(prompt()));
}

void CommandPrompt_Test::cdSelectsTheRow()
{
    run("cd Fall/Set 1/Thriller");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    QCOMPARE(kind(), int(ShowTreeView::SectionNode));
    QCOMPARE(m_view->tree()->selectedItems().count(), 1);
    QVERIFY(m_view->tree()->selectedItems().first() == row(ShowTreeView::SectionNode, "Thriller"));
    QVERIFY(m_view->commandLine()->text().isEmpty());

    run("cd ..");
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));
    QCOMPARE(kind(), int(ShowTreeView::ListNode));
    run("song smooth criminal");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Smooth Criminal>"));
    QCOMPARE(kind(), int(ShowTreeView::SectionNode));
    run("cd -");
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));
    run("cd ../Set 2/Encore");
    QCOMPARE(prompt(), QString("/Fall/Set 2/Encore>"));
    run("cd /Fall/Set 1/1.0.2");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    QCOMPARE(m_view->currentId(), cue("1.0.2"));
    run("cd ../4");
    QCOMPARE(m_view->currentId(), cue("1.0.4"));
    run("cd /");
    QCOMPARE(prompt(), QString("/>"));
    QCOMPARE(kind(), -1);
    QVERIFY(m_view->tree()->selectedItems().isEmpty());

    // A place that isn't there: nothing moves, the line stays.
    run("cd Fall");
    const QString said = run("cd Act 9");
    QVERIFY2(said.contains("Act 9"), qPrintable(said));
    QCOMPARE(prompt(), QString("/Fall>"));
}

void CommandPrompt_Test::whatIsDoneThereStaysThere()
{
    run("cd /Fall/Set 1/Thriller");
    const int cues = m_st->cueList(m_set1)->cues.count();
    // A cue of it by its short number, gone without moving the line.
    run("delete 3");
    QCOMPARE(m_st->cueList(m_set1)->cues.count(), cues - 1);
    QCOMPARE(cue("1.0.3"), invalidId());
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    // One it hasn't: refused, though Smooth Criminal has 2.0.2 and this has 1.0.2.
    run("delete 9");
    QCOMPARE(m_st->cueList(m_set1)->cues.count(), cues - 1);
    // A new cue goes at the end of the song, not of the list.
    run("cd .");
    run("cue + Ghoul walk");
    const CueList *list = m_st->cueList(m_set1);
    QCOMPARE(list->indexOf(m_view->currentId()), list->indexOf(cue("1.0.4")) + 1);
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.5>"));
}

void CommandPrompt_Test::aNewNameShowsAtOnce()
{
    run("cd /Fall/Set 1/Thriller");
    run("song rename Thriller 2027");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller 2027>"));
    run("undo");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    // Its cues all gone: the song is too, and the line is in the list.
    QVERIFY(m_view->selectNode(m_set1));
    run("delete 1.0.1 thru 1.0.4");
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));
}

void CommandPrompt_Test::theLineKeepsItsRoom()
{
    // In a bar of its own: the view has a width it won't go under.
    QWidget bar;
    bar.resize(1200, 40);
    CommandPrompt *prompt = new CommandPrompt(&bar);
    prompt->setWhole(true);
    prompt->setPath({ "Fall", "Set 1", "Smooth Criminal" });
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    const QString whole = QStringLiteral("/Fall/Set 1/Smooth Criminal>");
    QCOMPARE(prompt->text(), whole);
    // Narrower and narrower: the front goes first, the song is what counts.
    QStringList read;
    for (int width = 1000; width >= 160; width -= 10)
    {
        bar.resize(width, 40);
        QCoreApplication::processEvents();
        QVERIFY2(prompt->width() <= width * 2 / 5 + 8, qPrintable(QStringLiteral("%1 of %2").arg(prompt->width()).arg(width)));
        QVERIFY2(prompt->text().endsWith(">"), qPrintable(prompt->text()));
        if (read.isEmpty() || read.last() != prompt->text())
            read << prompt->text();
    }
    QCOMPARE(read.mid(0, 3), QStringList({ whole, QStringLiteral("…/Set 1/Smooth Criminal>"), QStringLiteral("…/Smooth Criminal>") }));
    QVERIFY2(read.last().startsWith(QStringLiteral("…/S")), qPrintable(read.last()));
    QCOMPARE(prompt->path(), QString("/Fall/Set 1/Smooth Criminal"));    // whole, pointed at
    QVERIFY(prompt->toolTip().contains("/Fall/Set 1/Smooth Criminal"));
    // In a cue, that is the last to go.
    prompt->setPath({ "Fall", "Set 1", "Smooth Criminal", "2.0.1" });
    bar.resize(260, 40);
    QCoreApplication::processEvents();
    QCOMPARE(prompt->text(), QStringLiteral("…/2.0.1>"));
    prompt->setPath({ "Fall", "Set 1", "Smooth Criminal" });
    bar.resize(1200, 40);
    QCoreApplication::processEvents();
    QCOMPARE(prompt->text(), whole);
}

void CommandPrompt_Test::itFitsItsWindow()
{
    run("cd /Fall/Set 1/Thriller/1.0.2");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    // A narrow bar cuts it from the front, a wide one has it whole again.
    QWidget *terminal = m_prompt->parentWidget();
    terminal->resize(300, terminal->height());    // read at once: the layout gives it its room back
    QVERIFY2(prompt().startsWith(QString::fromUtf8("…/")), qPrintable(prompt()));
    terminal->resize(1200, terminal->height());
    QTRY_COMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
}

void CommandPrompt_Test::itIsReadOut()
{
    // "<" in a name is a "<".
    m_st->addProduction("<b>Bold</b>", Numbering::ShowPartIteration);
    run("cd /<b>Bold</b>");
    QCOMPARE(prompt(), QString("/<b>Bold</b>>"));
    QCOMPARE(m_prompt->textFormat(), Qt::PlainText);
    run("cd /Fall/Set 1");
    QCOMPARE(m_prompt->accessibleName(), QString("The command line is in /Fall/Set 1"));
    QVERIFY(m_prompt->toolTip().contains("/Fall/Set 1"));
    QCOMPARE(m_view->commandLine()->accessibleName(), QString("Command"));
}

void CommandPrompt_Test::aRowClickedIntoACd()
{
    run("cd /Fall/Set 1");
    QLineEdit *line = m_view->commandLine();
    line->setFocus();
    QTest::keyClicks(line, "cd ");
    click(row(ShowTreeView::SectionNode, "Thriller"));
    QCOMPARE(line->text(), QString("cd Thriller "));
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));                  // not until Enter
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    // After a path, in it.
    QTest::keyClicks(line, "ls /Fall/Set 1/");
    QVERIFY(!m_view->commandClicks()->isFaint(m_view->tree(), row(ShowTreeView::SectionNode, "Preshow")));
    click(row(ShowTreeView::SectionNode, "Preshow"));
    QCOMPARE(line->text(), QString("ls /Fall/Set 1/Preshow "));
    // One of another song isn't in this one: it says what is, and nothing moves.
    line->clear();
    QTest::keyClicks(line, "ls /Fall/Set 1/Thriller/");
    QVERIFY(m_view->commandClicks()->isFaint(m_view->tree(), row(ShowTreeView::CueNode, "Lean")));
    QVERIFY(!m_view->commandClicks()->isFaint(m_view->tree(), row(ShowTreeView::CueNode, "Chorus")));
    click(row(ShowTreeView::CueNode, "Lean"));
    QCOMPARE(line->text(), QString("ls /Fall/Set 1/Thriller/"));
    QCOMPARE(m_view->commandMessage(), QString("This needs a cue. Esc stops."));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    // Alone, any cue of the list.
    line->clear();
    QTest::keyClicks(line, "cd ");
    click(row(ShowTreeView::CueNode, "Lean"));
    QCOMPARE(line->text(), QString("cd 2.0.1 "));
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(prompt(), QString("/Fall/Set 1/Smooth Criminal/2.0.1>"));
}

/* For the eye (check-all.sh --shots). */
void CommandPrompt_Test::aCopyFromTheRowClicked()
{
    const int lists = m_st->production(m_fall)->lists.count();
    auto cuesOf = [this](const QString &song) {
        for (const Section &s : m_st->sections(m_set1))
            if (s.name == song)
                return s.last - s.first + 1;
        return 0;
    };

    // A song's row: that song, not the whole cue list it is in.
    click(row(ShowTreeView::SectionNode, "Thriller"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    run("copy to Finale");
    QCOMPARE(m_st->production(m_fall)->lists.count(), lists);
    QCOMPARE(cuesOf("Finale"), 4);

    // A cue's row: a new cue at the end of the song it names.
    click(row(ShowTreeView::CueNode, "Zombies rise"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    const int cues = cuesOf("Smooth Criminal");
    run("copy to Smooth Criminal");
    QCOMPARE(cuesOf("Smooth Criminal"), cues + 1);
    QCOMPARE(m_st->cue(cue("2.0.3"))->name, QString("Zombies rise"));

    // From somewhere else, the place clicked into the half-typed line.
    run("cd /");
    m_view->commandLine()->setFocus();
    QTest::keyClicks(m_view->commandLine(), "copy 1.0.3 to ");
    click(row(ShowTreeView::SectionNode, "Smooth Criminal"));
    QCOMPARE(prompt(), QString("/>"));
    QVERIFY2(m_view->commandLine()->text().startsWith("copy 1.0.3 to "), qPrintable(m_view->commandLine()->text()));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QVERIFY2(cuesOf("Smooth Criminal") == cues + 2, qPrintable(m_view->commandMessage()));
    QCOMPARE(m_st->cue(cue("2.0.4"))->name, QString("Chorus"));

    // Nothing is called that: asked, and y makes it.
    const QString asked = run("copy 1.0.2 to Bow out");
    QVERIFY2(asked.contains("Make it a new cue") && asked.endsWith("Type y to do it, n to leave it."), qPrintable(asked));
    run("n");
    QCOMPARE(cuesOf("Thriller"), 4);
    run("copy 1.0.2 to Bow out");
    run("y");
    QCOMPARE(cuesOf("Thriller"), 5);
    QCOMPARE(m_st->cue(m_view->currentCueId())->name, QString("Bow out"));
}

void CommandPrompt_Test::openShowsWhatIsBelow()
{
    // Everything folded, as ⊟ and a click on each arrow leave it.
    for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
        (*it)->setExpanded(false);
    QTreeWidgetItem *fall = row(ShowTreeView::ProductionNode, "Fall");
    QTreeWidgetItem *set = row(ShowTreeView::ListNode, "Set 1");
    QTreeWidgetItem *song = row(ShowTreeView::SectionNode, "Thriller");
    m_view->tree()->setCurrentItem(fall);
    QCOMPARE(prompt(), QString("/Fall>"));

    // One level at a time, the line where it was.
    run(".");
    QVERIFY(fall->isExpanded() && !set->isExpanded());
    QCOMPARE(prompt(), QString("/Fall>"));
    QVERIFY(m_view->commandLine()->text().isEmpty());
    QVERIFY2(m_view->commandMessage().startsWith("opened Fall: "), qPrintable(m_view->commandMessage()));
    run("open Set 1");
    QVERIFY(set->isExpanded() && !song->isExpanded());
    QCOMPARE(prompt(), QString("/Fall/Set 1>"));
    run(". Thriller");
    QVERIFY(song->isExpanded());
    QVERIFY(!row(ShowTreeView::SectionNode, "Smooth Criminal")->isExpanded());
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));

    // Open and shut stay so when the tree is made again.
    QVERIFY(m_st->renameNode(cue("1.0.1"), "Doors"));
    QTRY_VERIFY(row(ShowTreeView::CueNode, "Doors") != nullptr);
    QVERIFY(row(ShowTreeView::SectionNode, "Thriller")->isExpanded());
    QVERIFY(!row(ShowTreeView::SectionNode, "Smooth Criminal")->isExpanded());

    // Closed from inside: the row that hides the cue is the one selected.
    run("cd 1.0.2");
    run("close Thriller");
    QVERIFY(!row(ShowTreeView::SectionNode, "Thriller")->isExpanded());
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    QCOMPARE(m_view->tree()->selectedItems().count(), 1);
    // Another from outside: nothing moves.
    run(". Smooth Criminal");
    run("cd Thriller");
    run("close Smooth Criminal");
    QVERIFY(!row(ShowTreeView::SectionNode, "Smooth Criminal")->isExpanded());
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller>"));
    run("close /");
    QVERIFY(!row(ShowTreeView::ProductionNode, "Fall")->isExpanded());
    QCOMPARE(prompt(), QString("/>"));
}

void CommandPrompt_Test::openShowsACuesLayers()
{
    for (const char *line : { "cd 1.0.2", "Towers dimmer 50", "Cyc dimmer 40", "cd 2.0.1", "Towers dimmer 20" })
        run(line);
    m_st->addHit(HitScope::Cue, cue("1.0.2"), "Boom");
    QToolButton *line = m_view->findChild<QToolButton *>("stCueLayersFold");
    QWidget *list = m_view->findChild<QWidget *>("stCueLayers");
    QVERIFY(line != nullptr && list != nullptr);
    row(ShowTreeView::CueNode, "Zombies rise")->setExpanded(false);
    run("cd 1.0.2");
    line->setChecked(false);                                    // folded, as it was left
    QVERIFY(list->isHidden());

    run(".");
    QVERIFY(row(ShowTreeView::CueNode, "Zombies rise")->isExpanded());
    QCOMPARE(row(ShowTreeView::CueNode, "Zombies rise")->childCount(), 3);
    QVERIFY(line->isChecked() && !list->isHidden());
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    // Down into it and back up: open still. The next cue's page is as it was left.
    run("cd Towers");
    run("cd ..");
    QVERIFY(line->isChecked() && !list->isHidden());
    run("cd 2.0.1");
    QVERIFY(!line->isChecked() && list->isHidden());
    // From another cue, by its number; close from one of its layers.
    run("open 1.0.2");
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
    QVERIFY(line->isChecked() && !list->isHidden());
    run("cd Towers");
    run("close");
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.2>"));
    QVERIFY(!row(ShowTreeView::CueNode, "Zombies rise")->isExpanded());
    QVERIFY(!line->isChecked() && list->isHidden());
}

/* "When cd to a target it should be middle of view in tree if possible": the
   owner, 2026-12-29. */
void CommandPrompt_Test::whatIsGoneToIsInTheMiddle()
{
    const quint32 set3 = m_st->addCueList(m_fall, "Set 3", ListMode::Tracking);
    for (int i = 1; i <= 80; ++i)
        QVERIFY(m_st->addCueNumbered(set3, QStringLiteral("%1.0.%2").arg((i - 1) / 40 + 1).arg((i - 1) % 40 + 1),
                                     QStringLiteral("Look %1").arg(i)) != invalidId());
    QVERIFY(m_st->setSectionName(set3, m_st->sections(set3).at(0), "Long one"));
    QTreeWidget *tree = m_view->tree();
    QTRY_VERIFY(row(ShowTreeView::CueNode, "Look 80") != nullptr);
    auto middle = [&]() {
        const QRect r = tree->visualItemRect(tree->currentItem());
        const int h = tree->viewport()->height();
        return r.top() >= h / 4 - r.height() && r.bottom() <= h - h / 4 + r.height();
    };
    auto at = [&]() { return tree->currentItem()->text(0); };

    // Below the window, then a little further on, then up again.
    run("cd /Fall/Set 3/1.0.30");
    QVERIFY(at().contains("Look 30"));
    QVERIFY(middle());
    // Near it, the tree stays where it is.
    const int was = tree->verticalScrollBar()->value();
    run("cd ../1.0.31");
    QVERIFY(at().contains("Look 31"));
    QCOMPARE(tree->verticalScrollBar()->value(), was);
    run("cue 2.0.20");
    QVERIFY(at().contains("Look 60"));
    QVERIFY(middle());
    run("cd Look 25");
    QVERIFY(at().contains("Look 25"));
    QVERIFY(middle());
    // Scrolled away by hand and gone to again.
    tree->verticalScrollBar()->setValue(0);
    run("cue 1.0.25");
    QVERIFY(middle());
    // A line about it is no jump, nor is an arrow key.
    tree->verticalScrollBar()->setValue(0);
    run("fade 3");
    QCOMPARE(tree->verticalScrollBar()->value(), 0);
    run("cue 1.0.25");
    const int here = tree->verticalScrollBar()->value();
    for (int i = 0; i < 4; ++i)
        QTest::keyClick(m_view->commandLine(), Qt::Key_Down);
    QVERIFY(at().contains("Look 29"));
    QCOMPARE(tree->verticalScrollBar()->value(), here);
    // The first and the last: as far as the tree goes.
    run("cd /Fall");
    QCOMPARE(tree->verticalScrollBar()->value(), 0);
    run("cd Set 3/2.0.40");
    QCOMPARE(tree->verticalScrollBar()->value(), tree->verticalScrollBar()->maximum());

    // open: what it opened as well, the row still in sight.
    run("close /Fall/Set 3/Long one");
    run("cd 1.0.2");
    run("open /Fall/Set 3/Long one");
    QVERIFY(at().contains("Long one"));
    const QRect row = tree->visualItemRect(tree->currentItem());
    QVERIFY(row.top() >= 0 && row.top() <= tree->viewport()->height() / 2);
    QVERIFY(tree->visualItemRect(tree->currentItem()->child(8)).bottom() <= tree->viewport()->height());
}

void CommandPrompt_Test::openAfterStopAllPlaysNothing()
{
    for (const char *line : { "cd 1.0.2", "Towers dimmer 50", "cd 2.0.1", "Towers dimmer 20" })
        run(line);
    // It goes to the cue, as a click does: Design previews that one.
    run("open Zombies rise");
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
    QCOMPARE(m_st->previewedCue(), cue("1.0.2"));
    // Stopped, it only shows rows.
    m_st->holdForStop();
    for (const char *line : { "open 2.0.1", ".", "close", ". Zombies rise" })
    {
        run(line);
        QVERIFY2(m_st->stopHeld(), line);
        for (const Function *f : m_doc->functions())
            QVERIFY2(!f->isRunning(), line);
    }
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
    // cd is a click on the row: on again.
    run("cd 2.0.1");
    QVERIFY(!m_st->stopHeld());
    QCOMPARE(m_st->previewedCue(), cue("2.0.1"));
}

void CommandPrompt_Test::aDeleteInOperateAsks()
{
    const quint32 rise = cue("1.0.2"), out = cue("1.0.4");
    QStringList asked;
    bool yes = false;
    m_view->setConfirm([&](const QString &, const QString &text, const QString &) {
        asked << text;
        return yes;
    });
    const QString question = "In Operate: delete cue 1.0.2 Zombies rise?";
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_view->selectNode(rise));
    QVERIFY(QMetaObject::invokeMethod(m_view, "slotDelete"));
    QCOMPARE(asked, QStringList(question));
    QVERIFY(m_st->cue(rise) != nullptr);
    QCOMPARE(run("delete"), question + " Type y to do it, n to leave it.");
    QVERIFY(m_view->commandLine()->text().isEmpty());
    run("n");
    QVERIFY(m_st->cue(rise) != nullptr);
    // Several, no and then yes.
    QVERIFY(m_view->selectNode(rise));
    row(ShowTreeView::CueNode, "Out")->setSelected(true);
    QVERIFY(QMetaObject::invokeMethod(m_view, "slotDelete"));
    QCOMPARE(asked.last(), QString("In Operate: delete 2 cues, 1.0.2, 1.0.4?"));
    QCOMPARE(int(asked.count()), 2);
    QVERIFY(m_st->cue(rise) != nullptr && m_st->cue(out) != nullptr);
    yes = true;
    QVERIFY(QMetaObject::invokeMethod(m_view, "slotDelete"));
    QVERIFY(m_st->cue(rise) == nullptr && m_st->cue(out) == nullptr);
    QVERIFY(m_st->undoShared());
    // In Design ⌫ asks nothing.
    m_doc->setMode(Doc::Design);
    asked.clear();
    QVERIFY(m_view->selectNode(rise));
    QVERIFY(QMetaObject::invokeMethod(m_view, "slotDelete"));
    QVERIFY(m_st->cue(rise) == nullptr);
    QVERIFY(asked.isEmpty());
}

/* On a grey row, a layer carried into the cue, delete is about the layer: it
   used to delete the whole cue. */
void CommandPrompt_Test::deleteOnAGreyLayer()
{
    const quint32 rise = cue("1.0.2");
    QVERIFY(m_view->selectNode(cue("1.0.1")));
    QVERIFY(run("Towers colour Blue").startsWith("✓"));
    QVERIFY(m_view->selectNode(rise));
    QTreeWidgetItem *parent = m_view->tree()->currentItem();
    parent->setExpanded(true);
    QTreeWidgetItem *grey = nullptr;
    for (int i = 0; i < parent->childCount(); ++i)
        if (parent->child(i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode)
            grey = parent->child(i);
    QVERIFY(grey != nullptr);
    m_view->tree()->setCurrentItem(grey);
    const QString said = run("delete");
    QVERIFY2(said.contains("Towers is carried into this cue") && said.contains("untrack"), qPrintable(said));
    QVERIFY(m_st->cue(rise) != nullptr);
    m_view->tree()->setCurrentItem(grey);
    QVERIFY(run("delete cue").startsWith("✓"));
    QVERIFY(m_st->cue(rise) == nullptr);
}

void CommandPrompt_Test::editsInOperateAskOnceEveryWay_data()
{
    QTest::addColumn<int>("way");
    QTest::newRow("typed") << 0;
    QTest::newRow("a key") << 1;
    QTest::newRow("a menu's action") << 2;
    QTest::newRow("a drop") << 3;
    QTest::newRow("undo") << 4;
}

/* However a cue is changed in Operate it asks the same, once; no leaves it,
   yes does it and is the answer for the rest of the show. */
void CommandPrompt_Test::editsInOperateAskOnceEveryWay()
{
    QFETCH(int, way);
    const quint32 rise = cue("1.0.2");
    QVERIFY(m_st->setCuesSkipped({ rise }, true));
    QStringList asked;
    bool yes = false;
    m_view->setConfirm([&](const QString &, const QString &text, const QString &) {
        asked << text;
        return yes;
    });
    const QString question = ShowTreeController::operateEditQuestion();
    auto orders = [this]() { return cues("1.0") + QString::number(m_st->undoDepth()); };
    auto edit = [&]() {
        QVERIFY(m_view->selectNode(rise));
        if (way == 0)
        {
            const QString said = run("unskip");
            if (said.startsWith(question))
            {
                asked << question;
                run(yes ? "y" : "n");
            }
        }
        else if (way == 1)
            m_view->shiftSelectedCues(-1);
        else if (way == 2)
            m_view->setCuesSkipped({ rise }, false);
        else if (way == 3)
            m_view->dropPalettes(rise, invalidId(), { m_doc->palettes().first()->id() });
        else
            QVERIFY(QMetaObject::invokeMethod(m_view, "slotUndo"));
    };
    m_doc->setMode(Doc::Operate);
    const QString before = orders();
    edit();
    QCOMPARE(asked, QStringList(question));
    QCOMPARE(orders(), before);
    QCoreApplication::processEvents();
    yes = true;
    edit();
    QCOMPARE(asked, QStringList({ question, question }));
    QVERIFY(orders() != before);
    // The rest of the show: not again, whichever way.
    QVERIFY(m_view->selectNode(cue("1.0.3")));
    QVERIFY(m_view->shiftSelectedCues(-1));
    QVERIFY(run("fade 4").startsWith("✓"));
    QCOMPARE(int(asked.count()), 2);
    m_doc->setMode(Doc::Design);
}

/* Building, a letter typed in the tree starts a command even when the hit
   selected has it as its key; its F key fires, and so do both in Operate. */
void CommandPrompt_Test::aLetterStartsACommandNotAHit()
{
    const quint32 rise = cue("1.0.2");
    const quint32 stab = m_st->addHit(HitScope::Cue, rise, "Stab"), hum = m_st->addHit(HitScope::Cue, rise, "Hum");
    ControlMap *cm = m_doc->controlMap();
    KeyTriggers keys(m_doc);
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_C), ControlMap::hit(stab), ControlMap::Momentary });
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier), ControlMap::hit(hum),
                     ControlMap::Momentary });
    QVERIFY(m_view->selectNode(rise));
    m_view->activateWindow();
    m_view->tree()->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(m_view->tree()));
    QSignalSpy fired(cm, &ControlMap::fired), blocked(cm, &ControlMap::blocked);
    QTest::keyClick(m_view->tree(), Qt::Key_C);
    QCOMPARE(int(fired.count() + blocked.count()), 0);
    QCOMPARE(m_view->commandLine()->text(), QString("c"));
    m_view->commandLine()->clear();
    m_view->tree()->setFocus();
    QTest::keyClick(m_view->tree(), Qt::Key_F5);
    QCOMPARE(int(fired.count()), 1);
    m_doc->setMode(Doc::Operate);
    m_view->tree()->setFocus();
    QTest::keyClick(m_view->tree(), Qt::Key_C);
    // The cue is not on stage: the hit answers, whether it plays or says why not.
    QVERIFY(fired.count() + blocked.count() > 1);
    QVERIFY(m_view->commandLine()->text().isEmpty());
    m_doc->setMode(Doc::Design);
}

void CommandPrompt_Test::theLineMeantIsPutIn()
{
    QVERIFY(m_view->selectNode(cue("1.0.1")));
    const QString said = run("cue 1.0.2 Zombies fall");
    QVERIFY2(said.startsWith("Cue 1.0.2 is called Zombies rise. Enter runs the line below"), qPrintable(said));
    QCOMPARE(m_view->commandLine()->text(), QString("cue 1.0.2 rename Zombies fall"));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QCOMPARE(m_view->commandLine()->text(), QString("cue 1.0.2 Zombies fall"));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QCOMPARE(m_st->cue(cue("1.0.2"))->name, QString("Zombies rise"));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QCOMPARE(m_st->cue(cue("1.0.2"))->name, QString("Zombies fall"));
}

/* Pasted: they wait for Enter with a ↵ between them, then each runs. */
void CommandPrompt_Test::severalLinesPasted()
{
    QLineEdit *line = m_view->commandLine();
    QVERIFY(m_view->selectNode(cue("1.0.1")));
    line->setFocus();
    line->insert("cue 1.0.5 \"Verse\"\r\n\r\n  Towers dimmer 50\ncue 1.0.6 \"Bridge\"\nfade 3\n");
    QCOMPARE(line->text(), QString("cue 1.0.5 \"Verse\" \u21B5 Towers dimmer 50 \u21B5 cue 1.0.6 \"Bridge\" \u21B5 fade 3"));
    QVERIFY2(said().startsWith("4 lines. Enter runs them in order"), qPrintable(said()));
    QCOMPARE(cue("1.0.5"), invalidId());
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(said(), QString("\u2713 4 lines. One Undo takes them back."));
    QVERIFY(line->text().isEmpty());
    QCOMPARE(m_st->cue(cue("1.0.5"))->name, QString("Verse"));
    QCOMPARE(int(m_st->cue(cue("1.0.5"))->layers.count()), 1);
    QCOMPARE(m_st->cue(cue("1.0.6"))->fadeIn, uint(3000));
    QVERIFY(m_st->undoShared());
    QCOMPARE(cue("1.0.5"), invalidId());
    QCOMPARE(cue("1.0.6"), invalidId());
    QVERIFY(m_st->cue(cue("1.0.4")) != nullptr);
    // One line with its end is that line.
    line->insert("cue 1.0.2\n");
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
}

/* Up to the first that doesn't work; it and what follows stay, to put right. */
void CommandPrompt_Test::aPastedLineThatFails()
{
    QLineEdit *line = m_view->commandLine();
    QVERIFY(m_view->selectNode(cue("1.0.1")));
    line->insert("cue 1.0.5 \"Verse\"\nTowrs dimmer 50\ncue 1.0.6 \"Bridge\"");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY2(said().startsWith("Line 2 of 3, Towrs dimmer 50: ") && said().endsWith("Lines before it that ran: 1. One Undo takes them back."),
             qPrintable(said()));
    QCOMPARE(line->text(), QString("Towrs dimmer 50 \u21B5 cue 1.0.6 \"Bridge\""));
    QVERIFY(cue("1.0.5") != invalidId());
    QCOMPARE(cue("1.0.6"), invalidId());
    line->setText(line->text().replace("Towrs", "Towers"));
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(line->text().isEmpty());
    QCOMPARE(int(m_st->cue(cue("1.0.5"))->layers.count()), 1);
    QVERIFY(cue("1.0.6") != invalidId());
}

/* One that asks stops them, unless its answer is the next line. */
void CommandPrompt_Test::aPastedLineThatAsks()
{
    QLineEdit *line = m_view->commandLine();
    const quint32 rise = cue("1.0.2");
    m_doc->setMode(Doc::Operate);
    line->insert("delete 1.0.2\ncue 1.0.3");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY2(said().startsWith("Line 1 of 2, delete 1.0.2, asks first: In Operate: delete cue 1.0.2 Zombies rise?"), qPrintable(said()));
    QVERIFY(m_st->cue(rise) != nullptr);
    QVERIFY(!m_view->isCommandAsking());
    line->setText("delete 1.0.2 \u21B5 y \u21B5 cue 1.0.3");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(m_st->cue(rise) == nullptr);
    QCOMPARE(m_view->currentCueId(), cue("1.0.3"));
    m_doc->setMode(Doc::Design);
}

void CommandPrompt_Test::aPasteAsksWhenOthersMustMove()
{
    const QString before = cues("");
    QTreeWidget *tree = m_view->tree();
    const QLabel *hint = m_view->findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);
    int asked = 0;
    ShowTreeCommand::Room room;
    ShowTreeView::RoomChoice answer = ShowTreeView::RoomCancel;
    m_view->setRoomAsker([&](const ShowTreeCommand::Room &r) {
        ++asked;
        room = r;
        return answer;
    });
    auto paste = [&](const QString &after) {
        QVERIFY(m_view->selectNode(cue(after)));
        tree->setFocus();
        QTest::keySequence(tree, QKeySequence::Paste);
    };

    // Room after it (the song's last cue): no question.
    click(row(ShowTreeView::CueNode, "Door opens"));
    QTest::keySequence(tree, QKeySequence::Copy);
    paste("1.0.4");
    QCOMPARE(asked, 0);
    QCOMPARE(cues("1.0.5"), QString("1.0.5 Door opens"));
    QVERIFY2(hint->text().startsWith("Pasted 1 cue as 1.0.5"), qPrintable(hint->text()));
    QCOMPARE(m_view->currentCueId(), cue("1.0.5"));
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);

    // None: asked, naming both ways. Cancel changes nothing.
    const int depth = m_st->undoDepth();
    paste("1.0.2");
    QCOMPARE(asked, 1);
    QVERIFY2(room.question.contains("1.0.2"), qPrintable(room.question));
    QVERIFY2(room.make.contains("1.0.3 is now 1.0.4") || room.make.contains("1.0.3 becomes 1.0.4"), qPrintable(room.make));
    QVERIFY2(room.points.contains("1.0.2.5"), qPrintable(room.points));
    QCOMPARE(cues(""), before);
    QCOMPARE(m_st->undoDepth(), depth);
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));

    // Point numbers: nothing else changes, one undo step, and the line for it.
    answer = ShowTreeView::RoomPoints;
    paste("1.0.2");
    QCOMPARE(cues("1.0."), QString("1.0.1 Door opens, 1.0.2 Zombies rise, 1.0.2.5 Door opens, 1.0.3 Chorus, 1.0.4 Out"));
    QTRY_COMPARE(m_view->typedLine(), QString("paste points"));
    QCOMPARE(m_st->undoDepth(), depth + 1);
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);

    // Room made: the two after it, and it says so.
    const QString made("1.0.1 Door opens, 1.0.2 Zombies rise, 1.0.3 Door opens, 1.0.4 Chorus, 1.0.5 Out");
    answer = ShowTreeView::RoomMake;
    paste("1.0.2");
    QCOMPARE(cues("1.0."), made);
    QCOMPARE(cues("2."), QString("2.0.1 Lean, 2.0.2 Coin toss"));
    QVERIFY2(hint->text().startsWith("Pasted 1 cue as 1.0.3") && hint->text().contains("1.0.3 is now 1.0.4"), qPrintable(hint->text()));
    QTRY_COMPARE(m_view->typedLine(), QString("paste anyway"));
    QCOMPARE(m_view->currentCueId(), cue("1.0.3"));
    QCOMPARE(m_st->undoDepth(), depth + 1);
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);
    // The line it showed does the same.
    QVERIFY(m_view->selectNode(cue("1.0.2")));
    run("paste anyway");
    QCOMPARE(cues("1.0."), made);
    QVERIFY(m_st->undoShared());

    // ⌘D of two: both after the last of them, and both selected.
    asked = 0;
    click(row(ShowTreeView::CueNode, "Door opens"));
    click(row(ShowTreeView::CueNode, "Zombies rise"), Qt::ControlModifier);
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(asked, 1);
    QCOMPARE(cues("1.0."), QString("1.0.1 Door opens, 1.0.2 Zombies rise, 1.0.3 Door opens, 1.0.4 Zombies rise, 1.0.5 Chorus, 1.0.6 Out"));
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.3, 1.0.4>"));
    QVERIFY2(hint->text().startsWith("Duplicated 2 cues as 1.0.3 and 1.0.4"), qPrintable(hint->text()));
    QCOMPARE(m_st->undoDepth(), depth + 1);
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);
}

void CommandPrompt_Test::theRoomDialog()
{
    const QString before = cues("");
    QTreeWidget *tree = m_view->tree();
    click(row(ShowTreeView::CueNode, "Door opens"));
    QTest::keySequence(tree, QKeySequence::Copy);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    QStringList buttons;
    QString said, press;
    QTimer answer;
    int asked = 0;                          // ticks since the window was answered
    connect(&answer, &QTimer::timeout, this, [&]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (box == nullptr || box->objectName() != QLatin1String("stRoomAsk"))
            return;
        // Once: on a Mac Esc presses Cancel for 100 ms first, and each Esc
        // more starts that again. Still there after 5 s: closed, to fail below.
        if (asked++ > 0)
        {
            if (asked == 250)
                box->done(QDialog::Rejected);
            return;
        }
        said = box->text() + QLatin1Char('\n') + box->informativeText();
        buttons.clear();
        QAbstractButton *hit = nullptr;
        for (QAbstractButton *b : box->buttons())
        {
            buttons << b->text().remove(QLatin1Char('&')) + (b == box->defaultButton() ? "*" : "");
            if (b->text().remove(QLatin1Char('&')) == press)
                hit = b;
        }
        if (!shots.isEmpty())
            box->grab().save(shots + "/room-dialog.png");
        if (hit != nullptr)
            hit->click();
        else
            QTest::keyClick(box, Qt::Key_Escape);
    });
    answer.start(20);
    auto paste = [&](const QString &button) {
        press = button;
        asked = 0;
        m_view->activateWindow();               // the dialog before had it
        QVERIFY(QTest::qWaitForWindowActive(m_view));
        QVERIFY(m_view->selectNode(cue("1.0.2")));
        tree->setFocus();
        QTest::keySequence(tree, QKeySequence::Paste);
        QVERIFY2(asked > 0 && asked < 250, "the window didn't open, or its answer didn't close it");
    };
    paste(QString());                       // Esc
    QCOMPARE(cues(""), before);
    QVERIFY2(buttons.contains("Make Room*") && buttons.contains("Use Point Numbers") && buttons.contains("Cancel"),
             qPrintable(buttons.join(", ")));
    QVERIFY2(said.contains("1.0.4") && said.contains("1.0.2.5"), qPrintable(said));
    paste("Use Point Numbers");
    QCOMPARE(cues("1.0.2."), QString("1.0.2.5 Door opens"));
    QVERIFY(m_st->undoShared());
    paste("Make Room");
    QCOMPARE(cues("1.0.5"), QString("1.0.5 Out"));
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);
}

void CommandPrompt_Test::theLineAsksTheSame()
{
    const QString before = cues("");
    const int depth = m_st->undoDepth();
    click(row(ShowTreeView::CueNode, "Lean"));
    const QString at = prompt();
    QLineEdit *line = m_view->commandLine();

    QString said = run("copy 1.0.1-1.0.2 after 1.0.3");
    QVERIFY2(said.endsWith(" Esc: nothing changes."), qPrintable(said));
    QVERIFY2(said.contains("1.0.4") && said.contains("1.0.3.5"), qPrintable(said));
    QCOMPARE(cues(""), before);
    // Esc: nothing at all, from the line half typed too.
    QTest::keyClicks(line, "y");
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(m_view->commandMessage(), QString("Left as it was: nothing changed."));
    QVERIFY(line->text().isEmpty());
    QCOMPARE(cues(""), before);
    QCOMPARE(m_st->undoDepth(), depth);
    QCOMPARE(prompt(), at);
    run("y");                               // nothing waits any more
    QCOMPARE(cues(""), before);

    // n: point numbers.
    run("copy 1.0.1-1.0.2 after 1.0.3");
    run("n");
    QCOMPARE(cues("1.0.3"), QString("1.0.3 Chorus, 1.0.3.5 Door opens, 1.0.3.6 Zombies rise"));
    QCOMPARE(cues("1.0.4"), QString("1.0.4 Out"));
    QCOMPARE(m_st->undoDepth(), depth + 1);
    QVERIFY(m_st->undoShared());
    // y: room.
    run("copy 1.0.1-1.0.2 after 1.0.3");
    said = run("y");
    QCOMPARE(cues("1.0."), QString("1.0.1 Door opens, 1.0.2 Zombies rise, 1.0.3 Chorus, 1.0.4 Door opens, 1.0.5 Zombies rise, 1.0.6 Out"));
    QVERIFY2(said.contains("1.0.4 is now 1.0.6"), qPrintable(said));
    QCOMPARE(m_st->undoDepth(), depth + 1);
    QVERIFY(m_st->undoShared());
    QCOMPARE(cues(""), before);
}

void CommandPrompt_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    auto shot = [this, &dir](const QString &name) {
        QTest::qWait(60);
        QVERIFY(m_view->grab().save(dir + QLatin1Char('/') + name));
    };
    m_view->resize(1280, 640);
    for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    run("cd /Fall/Set 1/Thriller");
    shot("path-song.png");
    click(row(ShowTreeView::CueNode, "Zombies rise"));
    m_st->setCuesSkipped({ cue("1.0.2") }, true);       // as the menu does
    shot("path-cue.png");
    QVERIFY(m_st->undoShared());
    run("cd ..");
    QTest::keyClicks(m_view->commandLine(), "cue ");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Tab);
    shot("path-tab-cues.png");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    m_view->commandLine()->setText("cd /Fall/Set 1/");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Tab);
    shot("path-tab-cd.png");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    run("ls");
    shot("path-ls.png");
    // Lines pasted, before Enter, and stopped at one that doesn't work.
    QLineEdit *pasted = m_view->commandLine();
    pasted->setText(QString());
    pasted->insert("cue 1.0.5 \"Verse\"\nTowrs dimmer 50\ncue 1.0.6 \"Bridge\"");
    shot("paste-lines.png");
    QTest::keyClick(pasted, Qt::Key_Return);
    shot("paste-stopped.png");
    QVERIFY(m_st->undoShared());
    pasted->setText(QString());
    // A copy from here, where it can go, and what a new name asks.
    run("cd /Fall/Set 1/Thriller");
    m_view->commandLine()->setText("copy to ");
    m_view->commandLine()->setFocus();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Tab);
    shot("path-copy-to.png");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    run("copy 1.0.2 to bar");
    shot("path-copy-asks.png");
    run("n");
    run("copy 1.0.1-1.0.2 after 1.0.3");
    shot("copy-makes-room.png");
    run("y");
    shot("copy-made-room.png");
    QVERIFY(m_st->undoShared());
    m_view->commandLine()->setText("copy 1.0.1-1.0.2 after 1.0.3 ");
    m_view->commandLine()->setFocus();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Tab);
    shot("copy-room-tab.png");
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    m_view->commandLine()->clear();
    // A cue's layers, opened with a dot.
    for (const char *line : { "cd 1.0.2", "Towers dimmer 50", "Cyc colour Blue dimmer 40", "cd 1.0.3", "Towers dimmer 20",
                              "cd ..", "close 1.0.2", "cd 1.0.2", "." })
        run(line);
    shot("path-open.png");
    run("cd /Fall/Set 1/Smooth Criminal");
    m_view->resize(820, 700);
    shot("path-narrow.png");
}

QTEST_MAIN(CommandPrompt_Test)
