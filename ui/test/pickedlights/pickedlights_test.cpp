/*
  Q Light Controller Plus - qlcconsole
  pickedlights_test.cpp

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
#include <QRegularExpression>
#include <QTreeWidget>
#include <QAbstractButton>
#include <QMessageBox>
#include <QLineEdit>
#include <QLabel>
#include <QMenu>
#include <QtTest>

#include "controlmap.h"
#include "keytriggers.h"
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "structurestudioview.h"
#include "programmingmanager.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "commandterminal.h"
#include "commandprompt.h"
#include "selectionmenu.h"
#include "lightsasgroup.h"
#include "fixturegroup.h"
#include "showtreeview.h"
#include "groupedits.h"
#include "workbench.h"
#include "showlevel.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "app.h"
#include "doc.h"

#include "pickedlights_test.h"

using namespace ShowTree;
using PC = ProgrammerController;

void PickedLights_Test::initTestCase()
{
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
        qApp->setPalette(App::themePalette(App::ThemeBlue, qApp->palette()));
}

/* /Fall/Set 1/Thriller: Verse 1.0.1 (with a layer on the Towers), Chorus 1.0.2.
   Six LM70s are the USTs; two booms are in no group. */
void PickedLights_Test::init()
{
    ShowLevel::instance()->resetForShow();
    m_doc = new Doc(this);
    m_usts.clear();
    m_booms.clear();
    m_cues.clear();
    QList<quint32> towers;
    for (int i = 1; i <= 10; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(i <= 6 ? QStringLiteral("LM70 %1").arg(i) : i <= 8 ? QStringLiteral("Boom %1").arg(i - 6)
                                                                    : QStringLiteral("Tower %1").arg(i - 8));
        f->setChannels(4);
        f->setAddress(i * 8);
        m_doc->addFixture(f);
        (i <= 6 ? m_usts : i <= 8 ? m_booms : towers) << f->id();
    }
    auto group = [this](const QString &name, const QList<quint32> &lights) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        for (quint32 id : lights)
            g->assignFixture(id);
        return g->id();
    };
    group("USTs", m_usts);
    Target t;
    t.groups = { group("Towers", towers) };
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor("#0000ff"), QColor(Qt::black)));
    m_doc->addPalette(blue);
    m_st = m_doc->showTree();
    const quint32 fall = m_st->addProduction("Fall", Numbering::ShowPartIteration);
    m_list = m_st->addCueList(fall, "Set 1", ListMode::Tracking);
    m_cues << m_st->addCueNumbered(m_list, "1.0.1", "Verse") << m_st->addCueNumbered(m_list, "1.0.2", "Chorus");
    QVERIFY(m_st->setSectionName(m_list, m_st->sections(m_list).first(), "Thriller"));
    m_st->addLayer(m_cues.first(), t);

    m_view = new ShowTreeView(nullptr, m_doc);
    m_view->resize(1500, 900);
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view));
    click(row(ShowTreeView::CueNode, "Verse"));
    QCOMPARE(prompt(), QString("1.0.1>"));
    m_said.clear();
    m_other.clear();
    GroupEdits::setNotice([this](const QString &text, const std::function<void()> &undo, const QString &other,
                                 const std::function<void()> &doOther) {
        m_said = text;
        m_undo = undo;
        m_other = other;
        m_doOther = doOther;
    });
}

void PickedLights_Test::cleanup()
{
    GroupEdits::setNotice({});
    m_undo = m_doOther = nullptr;
    delete m_view;
    delete m_doc;
    ShowLevel::instance()->resetForShow();
}

void PickedLights_Test::pick(const QList<quint32> &lights, int place)
{
    m_doc->programmer()->setProgrammerSelection(lights, PC::PickPlace(place));
}

QString PickedLights_Test::prompt() const
{
    return m_view->findChild<CommandPrompt *>("stCommandPrompt")->text();
}

QString PickedLights_Test::run(const QString &line)
{
    m_view->commandLine()->setFocus();
    m_view->commandLine()->setText(line);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    return m_view->commandMessage();
}

QTreeWidgetItem *PickedLights_Test::row(int kind, const QString &name) const
{
    for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind && (*it)->text(0).contains(name))
            return *it;
    return nullptr;
}

void PickedLights_Test::click(QTreeWidgetItem *item)
{
    QVERIFY(item != nullptr);
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    m_view->tree()->scrollToItem(item);
    QTest::mouseClick(m_view->tree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      m_view->tree()->visualItemRect(item).center());
}

void PickedLights_Test::follow(const QString &link)
{
    const QString said = m_view->commandMessage();
    const QRegularExpressionMatch m = QRegularExpression("<a href=\"(" + QRegularExpression::escape(link) + "[^\"]*)\"").match(said);
    QVERIFY2(m.hasMatch(), qPrintable(said));
    emit m_view->findChild<QLabel *>("stCommandMessage")->linkActivated(m.captured(1));
}

QStringList PickedLights_Test::layers(int n) const
{
    QStringList out;
    for (const Layer &l : m_st->cue(m_cues.at(n))->layers)
        out << QStringLiteral("%1+%2").arg(l.target.groups.count()).arg(l.target.fixtures.count());
    return out;
}

void PickedLights_Test::use(const QString &item, const QList<quint32> &lights, quint32 group)
{
    QMenu menu;
    QMenu *sub = SelectionMenu::addTo(&menu, m_doc, lights, nullptr, group);
    QAction *a = sub->findChild<QAction *>(item);
    if (a == nullptr)
        for (QAction *cue : sub->findChild<QMenu *>("useInCueRecent")->actions())
            if (cue->text().contains(item))
                a = cue;
    QVERIFY2(a != nullptr && a->isEnabled(), qPrintable(item));
    a->trigger();
}

void PickedLights_Test::thePromptNamesThem()
{
    CommandPrompt *p = m_view->findChild<CommandPrompt *>("stCommandPrompt");
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    QVERIFY2(p->toolTip().contains("USTs: picked on the plot"), qPrintable(p->toolTip()));
    QCOMPARE(p->accessibleName(), QString("The command line is in /Fall/Set 1/Thriller/1.0.1, with USTs picked"));
    QVERIFY(m_view->commandLine()->placeholderText().contains("colour Blue; Esc lets go of the lights"));
    // The cue is selected still.
    QCOMPARE(m_view->currentCueId(), m_cues.first());
    pick(m_booms, PC::PickedInRigView);
    QCOMPARE(prompt(), QString("1.0.1 · 2 lights>"));
    pick({ m_booms.first() }, PC::PickedInRigView);
    QCOMPARE(prompt(), QString("1.0.1 · Boom 1>"));
    // Their group's name is what it is now.
    pick(m_usts, PC::PickedOnPlot);
    FixtureGroup *usts = m_doc->fixtureGroups().first();
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == "USTs")
            usts = g;
    usts->setName("Upstage");
    QCOMPARE(prompt(), QString("1.0.1 · Upstage>"));
    // None: as it was.
    pick({}, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1>"));
    QVERIFY(!m_view->commandLine()->placeholderText().contains("Esc"));
    // All of the path, and nothing selected in the tree: never the lights alone.
    CommandTerminal::setWholePrompt(true);
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("/Fall/Set 1/Thriller/1.0.1 · Upstage>"));
    m_view->tree()->setCurrentItem(nullptr);
    m_view->tree()->clearSelection();
    QCOMPARE(prompt(), QString("/ · Upstage>"));
    CommandTerminal::setWholePrompt(false);
}

void PickedLights_Test::onlyThosePickedThere()
{
    // A board's, a menu's, or a layer's of the tree: the path says those.
    pick(m_usts, PC::PickedElsewhere);
    QCOMPARE(prompt(), QString("1.0.1>"));
    pick(m_usts, PC::PickedInTree);
    QCOMPARE(prompt(), QString("1.0.1>"));
    // The same lights, picked again on the plot.
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
}

void PickedLights_Test::aLayersRowGivesWayToItsCue()
{
    click(row(ShowTreeView::LayerNode, "Towers"));
    QCOMPARE(prompt(), QString("Towers>"));
    QSignalSpy played(m_st, &ShowTreeController::previewChanged);
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    QCOMPARE(m_view->tree()->currentItem(), row(ShowTreeView::CueNode, "Verse"));
    QCOMPARE(played.count(), 0);            // the same cue: nothing plays again
    // Let go of: the cue, not the layer again.
    pick({}, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1>"));
}

void PickedLights_Test::anotherCueKeepsThem()
{
    pick(m_usts, PC::PickedOnPlot);
    click(row(ShowTreeView::CueNode, "Chorus"));
    QCOMPARE(prompt(), QString("1.0.2 · USTs>"));
    QCOMPARE(m_doc->programmer()->programmerSelection(), m_usts);
    run("cd 1");
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
}

void PickedLights_Test::aLayerPickedInTheTreeIsWhatItIsAbout()
{
    pick(m_usts, PC::PickedOnPlot);
    click(row(ShowTreeView::LayerNode, "Towers"));
    QCOMPARE(prompt(), QString("Towers>"));
    QCOMPARE(m_doc->programmer()->pickPlace(), PC::PickedInTree);
    QCOMPARE(m_doc->programmer()->programmerSelection().count(), 2);
}

void PickedLights_Test::aLineIsAboutThem()
{
    pick(m_booms, PC::PickedInRigView);
    QCOMPARE(run("colour Blue"), QString("✓ colour Blue on 2 lights"));
    QCOMPARE(layers(), QStringList({ "1+0", "0+2" }));
    // The selection and the lights stay, for the next one.
    QCOMPARE(prompt(), QString("1.0.1 · 2 lights>"));
    QCOMPARE(m_doc->programmer()->programmerSelection(), m_booms);
    QVERIFY(run("dimmer 33").startsWith("✓ dimmer 33 on 2 lights"));
    QCOMPARE(prompt(), QString("1.0.1 · 2 lights>"));
    QCOMPARE(layers().count(), 2);
    // Any other line is the cue's.
    run("rename First Verse");
    QCOMPARE(m_st->cue(m_cues.first())->name, QString("First Verse"));
}

void PickedLights_Test::aGroupIsSaidOnce()
{
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(run("colour Blue"), QString("✓ colour Blue on USTs. These 6 lights are that group, so changes to it will follow. "
                                         "<a href=\"lights:just\">Use just the 6 lights</a>"));
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    click(row(ShowTreeView::CueNode, "Chorus"));
    QCOMPARE(run("colour Blue"), QString("✓ colour Blue on USTs · <a href=\"lights:just\">Just the 6 lights</a>"));
    // On the layer that is there now, there is nothing to say.
    QVERIFY(!run("dimmer 33").contains("lights:just"));
}

void PickedLights_Test::justTheLightsIsOneStep()
{
    pick(m_usts, PC::PickedOnPlot);
    const int before = m_st->undoDepth();
    run("dimmer 33");               // a new palette too
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    follow("lights:just");
    QCOMPARE(layers(), QStringList({ "1+0", "0+6" }));
    QVERIFY2(m_view->commandMessage().startsWith("✓ dimmer 33 on 6 lights"), qPrintable(m_view->commandMessage()));
    QVERIFY(!m_view->commandMessage().contains("lights:just"));
    QCOMPARE(m_st->undoDepth(), before + 1);
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    QVERIFY(m_st->undoShared());
    QCOMPARE(layers(), QStringList("1+0"));
}

void PickedLights_Test::justTheLightsNotAfterSomethingElse()
{
    pick(m_usts, PC::PickedOnPlot);
    run("colour Blue");
    QVERIFY(m_st->renameNode(m_cues.last(), "Refrain"));
    follow("lights:just");
    QCOMPARE(m_st->cue(m_cues.last())->name, QString("Refrain"));
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    QVERIFY(m_view->commandMessage().startsWith("Something has changed since then"));
}

void PickedLights_Test::whichOfTwoGroups()
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Cyc");
    m_doc->addFixtureGroup(g);
    for (quint32 id : m_usts)
        g->assignFixture(id);
    pick(m_usts, PC::PickedOnPlot);
    run("colour Blue");
    QTextDocument said;
    said.setHtml(m_view->commandMessage());
    QCOMPARE(said.toPlainText(), QString("These 6 lights are 2 groups. Which one? Type 1 for Cyc, 2 for USTs, n to leave it."));
    QCOMPARE(m_view->commandLine()->placeholderText(), QString("1, 2 or n"));
    QCOMPARE(m_view->commandLine()->text(), QString());
    // A click does what the number does.
    follow("choice:2");
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    QVERIFY(m_view->commandMessage().startsWith("✓ colour Blue on USTs"));
    QVERIFY(!m_view->isCommandAsking());
    // delete asks which of two things it is.
    run("delete");
    said.setHtml(m_view->commandMessage());
    QCOMPARE(said.toPlainText(), QString("Delete 1.0.1 Verse, or only its layer on USTs? Type 1 for cue 1.0.1 Verse, 2 for the layer, n to leave it."));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(!m_view->isCommandAsking());
    QCOMPARE(layers().count(), 2);
    // Esc was the question's: the lights are picked still.
    QCOMPARE(m_doc->programmer()->programmerSelection(), m_usts);
    run("delete");
    run("2");
    QCOMPARE(layers(), QStringList("1+0"));
}

/* Right-click ▸ Use in Cue has the line's words, and its way to just the lights. */
void PickedLights_Test::useInCueSaysIt()
{
    const int before = m_st->undoDepth();
    use("Verse", m_usts);
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: USTs. These 6 lights are that group, so changes to it will follow."));
    QCOMPARE(m_other, QString("Use Just the 6 Lights"));
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    // The other way is one step, and there is nothing left to switch.
    m_doOther();
    QCOMPARE(layers(), QStringList({ "1+0", "0+6" }));
    QCOMPARE(m_st->undoDepth(), before + 1);
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: 6 lights"));
    QCOMPARE(m_other, QString());
    m_undo();
    QCOMPARE(layers(), QStringList("1+0"));
    QCOMPARE(m_st->undoDepth(), before);
    m_undo();                               // that was the last of it
    QCOMPARE(layers(), QStringList("1+0"));

    // Undone, or something else done since: that isn't taken back.
    use("Verse", m_usts);
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: USTs"));
    QVERIFY(m_st->renameNode(m_cues.last(), "Refrain"));
    m_doOther();
    QCOMPARE(m_st->cue(m_cues.last())->name, QString("Refrain"));
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    QVERIFY2(m_said.startsWith("Something has changed since then"), qPrintable(m_said));
}

void PickedLights_Test::saidOnceBetweenThem()
{
    pick(m_usts, PC::PickedOnPlot);
    QVERIFY(run("colour Blue").contains("changes to it will follow"));
    use("Verse", m_usts);
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: USTs"));
    QCOMPARE(m_other, QString("Just the 6 Lights"));
    QVERIFY(m_st->undoShared());
    QVERIFY(m_st->undoShared());
    QCOMPARE(run("colour Blue"), QString("✓ colour Blue on USTs · <a href=\"lights:just\">Just the 6 lights</a>"));
}

void PickedLights_Test::whichGroupIsAskedOnceBetweenThem()
{
    FixtureGroup *cyc = new FixtureGroup(m_doc);
    cyc->setName("Cyc & Sky");
    m_doc->addFixtureGroup(cyc);
    for (quint32 id : m_usts)
        cyc->assignFixture(id);
    int asked = 0;
    auto answer = [this, &asked](const QString &button) {
        QTimer::singleShot(0, this, [&asked, button]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box != nullptr);
            QCOMPARE(box->text(), QString("These 6 lights are 2 groups. Which one?"));
            ++asked;
            for (QAbstractButton *b : box->buttons())
                if (b->text() == button)
                    return b->click();
            box->button(QMessageBox::Cancel)->click();
        });
    };
    // Cancel leaves everything as it is, and it is asked again.
    const int before = m_st->undoDepth();
    answer("Cancel");
    use("Verse", m_usts);
    QCOMPARE(asked, 1);
    QCOMPARE(m_st->undoDepth(), before);
    QCOMPARE(m_said, QString());
    answer("Cyc && Sky");
    use("Verse", m_usts);
    QCOMPARE(asked, 2);
    QCOMPARE(m_st->cue(m_cues.first())->layers.last().target.groups, QList<quint32>({ cyc->id() }));
    QVERIFY2(m_said.contains(": Cyc & Sky. These 6 lights"), qPrintable(m_said));
    // Not again, here or in the line, in another cue too.
    use("Verse", m_usts);
    QCOMPARE(asked, 2);
    click(row(ShowTreeView::CueNode, "Chorus"));
    pick(m_usts, PC::PickedOnPlot);
    QVERIFY2(run("colour Blue").startsWith("✓ colour Blue on Cyc &amp; Sky"), qPrintable(m_view->commandMessage()));
    QVERIFY(!m_view->isCommandAsking());

    // Answered in the line, the menu doesn't ask.
    m_doc->programmer()->lightsAsGroup()->forget();
    use("Verse", m_booms);
    click(row(ShowTreeView::CueNode, "Verse"));
    while (m_st->cue(m_cues.first())->layers.count() > 1)
        QVERIFY(m_st->removeLayer(m_cues.first(), m_st->cue(m_cues.first())->layers.last().id));
    pick(m_usts, PC::PickedOnPlot);
    run("colour Blue");
    QVERIFY(m_view->isCommandAsking());
    run("2");
    use("Verse", m_usts);
    QCOMPARE(asked, 2);
    QVERIFY2(m_said.endsWith(": USTs"), qPrintable(m_said));
}

/* New Cue Layer and Add to Cue Layer, in the cue open in the Workbench. */
void PickedLights_Test::useInTheOpenCue()
{
    ProgrammingManager build(nullptr, m_doc);
    m_view->setWorkbenchLender([&build]() { return build.lendWorkbench(); },
                               [&build](Workbench *wb) { build.returnWorkbench(wb); });
    const auto giveBack = qScopeGuard([this]() {
        m_view->closeWorkbench();
        m_view->setWorkbenchLender(nullptr, nullptr);
    });
    QVERIFY(m_view->openInWorkbench(m_cues.first()));
    Workbench *wb = m_view->dockedWorkbench();
    QVERIFY(wb != nullptr);
    const int before = m_st->undoDepth();
    use("useInCueNewLayer", m_usts);
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: USTs. These 6 lights are that group, so changes to it will follow."));
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    QCOMPARE(wb->currentLayerName(), QString("USTs"));
    m_doOther();
    QCOMPARE(layers(), QStringList({ "1+0", "0+6" }));
    QCOMPARE(m_st->undoDepth(), before + 1);
    QCOMPARE(wb->selectedLayer(), 1);           // selected still, ready to edit
    m_undo();
    QCOMPARE(layers(), QStringList("1+0"));

    // Added to the layer there: Towers, and USTs or the lights.
    use("useInCueNewLayer", m_booms);
    use("useInCueAddToLayer", m_usts);
    QCOMPARE(layers(), QStringList({ "1+0", "1+2" }));
    QVERIFY2(m_said.startsWith("Added to cue layer “") && m_said.endsWith("”: USTs"), qPrintable(m_said));
    QCOMPARE(m_other, QString("Just the 6 Lights"));
    m_doOther();
    QCOMPARE(layers(), QStringList({ "1+0", "0+8" }));
    QCOMPARE(m_st->undoDepth(), before + 2);
    m_undo();
    QCOMPARE(layers(), QStringList({ "1+0", "0+2" }));

    // Another cue is open by the time it's clicked: the one it was about.
    use("useInCueAddToLayer", m_usts);
    QVERIFY(m_view->openInWorkbench(m_cues.last()));
    m_doOther();
    QCOMPARE(layers(), QStringList({ "1+0", "0+8" }));
    QCOMPARE(layers(1), QStringList());
    QVERIFY(m_view->openInWorkbench(m_cues.first()));
    use("useInCueNewLayer", m_usts);
    QVERIFY(m_view->openInWorkbench(m_cues.last()));
    m_doOther();
    QCOMPARE(layers(), QStringList({ "1+0", "0+8", "0+6" }));
    QCOMPARE(layers(1), QStringList());
}

/* A group's row in the Fixtures tab: that group was asked for, by name. */
void PickedLights_Test::aGroupsOwnRowNeedsNoWord()
{
    FixtureGroup *cyc = new FixtureGroup(m_doc);
    cyc->setName("Cyc");
    m_doc->addFixtureGroup(cyc);
    for (quint32 id : m_usts)
        cyc->assignFixture(id);
    use("Verse", m_usts, cyc->id());            // nothing asked: it would wait here
    QCOMPARE(m_st->cue(m_cues.first())->layers.last().target.groups, QList<quint32>({ cyc->id() }));
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: Cyc"));
    QCOMPARE(m_other, QString());
    m_undo();
    QCOMPARE(layers(), QStringList("1+0"));
}

void PickedLights_Test::looseLightsNeedNoWord()
{
    use("Verse", m_booms);
    QCOMPARE(layers(), QStringList({ "1+0", "0+2" }));
    QCOMPARE(m_said, QString("New layer in Cue 1.0.1 “Verse”: 2 lights"));
    QCOMPARE(m_other, QString());
    // Two groups and a light: a layer each, by name.
    QList<quint32> all = m_usts + QList<quint32>({ m_booms.first() });
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == "Towers")
            all += g->fixtureList();
    use("Verse", all);
    QCOMPARE(layers(), QStringList({ "1+0", "0+2", "1+0", "1+0", "0+1" }));
    QCOMPARE(m_said, QString("New layers in Cue 1.0.1 “Verse”: USTs + Towers + 1 light"));
    QCOMPARE(m_other, QString());
}

void PickedLights_Test::escLetsGoLast()
{
    pick(m_usts, PC::PickedOnPlot);
    m_view->commandLine()->setFocus();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QCOMPARE(prompt(), QString("1.0.1>"));
    QVERIFY(m_doc->programmer()->programmerSelection().isEmpty());
    QVERIFY(m_view->commandLine()->hasFocus());
    // The next one goes back to the tree.
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(m_view->tree()->hasFocus());
}

void PickedLights_Test::escInTheTreeToo()
{
    pick(m_usts, PC::PickedOnPlot);
    m_view->tree()->setFocus();
    QTest::keyClick(m_view->tree(), Qt::Key_Escape);
    QCOMPARE(prompt(), QString("1.0.1>"));
}

void PickedLights_Test::deselectLetsGo()
{
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(run("deselect"), QString("✓ let go of USTs"));
    QCOMPARE(prompt(), QString("1.0.1>"));
    QVERIFY(m_doc->programmer()->programmerSelection().isEmpty());
}

void PickedLights_Test::aLetterFromThePlot()
{
    // Where the lights were picked, a letter goes in the line.
    m_view->tree()->setFocus();
    pick(m_usts, PC::PickedOnPlot);
    auto press = [this](int key, const QString &text, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        QKeyEvent ev(QEvent::KeyPress, key, mods, text);
        return m_view->takeLetter(&ev);
    };
    QVERIFY(press(Qt::Key_C, "c"));
    QCOMPARE(m_view->commandLine()->text(), QString("c"));
    QVERIFY(m_view->commandLine()->hasFocus());
    // The plot's own keys are its own.
    QVERIFY(!press(Qt::Key_C, QString(), Qt::ControlModifier));
    QVERIFY(!press(Qt::Key_Left, QString()));
    QVERIFY(!press(Qt::Key_Delete, QString(QChar(127))));
    // Not in Operate, and not while another tab is in front.
    m_view->commandLine()->clear();
    m_view->hide();
    QVERIFY(!press(Qt::Key_C, "c"));
    m_view->show();
    m_doc->setMode(Doc::Operate);
    QVERIFY(!press(Qt::Key_C, "c"));
    m_doc->setMode(Doc::Design);
    // Nor with none picked: it isn't about them.
    pick({}, PC::PickedOnPlot);
    QVERIFY(!press(Qt::Key_C, "c"));
    QCOMPARE(m_view->commandLine()->text(), QString());
}

/* As from the tree: building, a letter there is the line's even when a hit has it as its key. */
void PickedLights_Test::notAHitsKeyThere()
{
    const quint32 stab = m_st->addHit(HitScope::Cue, m_cues.first(), "Stab");
    ControlMap *cm = m_doc->controlMap();
    KeyTriggers keys(m_doc);
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_C), ControlMap::hit(stab), ControlMap::Momentary });
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    rig.resize(400, 300);
    rig.show();
    QVERIFY(QTest::qWaitForWindowExposed(&rig));
    pick(m_usts, PC::PickedInRigView);
    rig.activateWindow();
    static_cast<QWidget &>(rig).setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(&rig));
    QSignalSpy fired(cm, &ControlMap::fired), blocked(cm, &ControlMap::blocked);
    QTest::keyClick(&rig, Qt::Key_C);
    QCOMPARE(int(fired.count() + blocked.count()), 0);
    QCOMPARE(m_view->commandLine()->text(), QString("c"));
    m_view->commandLine()->clear();
    // With none picked it is the hit's.
    pick({}, PC::PickedInRigView);
    rig.activateWindow();
    static_cast<QWidget &>(rig).setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(&rig));
    QTest::keyClick(&rig, Qt::Key_C);
    QVERIFY(fired.count() + blocked.count() > 0);
    QCOMPARE(m_view->commandLine()->text(), QString());
}

/* On a grey layer's row, `delete` is about the lights picked, not that row. */
void PickedLights_Test::onAGreyRow()
{
    click(row(ShowTreeView::CueNode, "Chorus"));
    QTreeWidgetItem *grey = nullptr;
    for (QTreeWidgetItem *i = row(ShowTreeView::CueNode, "Chorus")->child(0); i != nullptr && grey == nullptr; i = m_view->tree()->itemBelow(i))
        if (i->text(0).contains("Towers"))
            grey = i;
    click(grey);
    pick(m_usts, PC::PickedOnPlot);
    const QString said = run("delete");
    QVERIFY2(said.contains("no layer on USTs"), qPrintable(said));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
}

void PickedLights_Test::fromTheViewsThemselves()
{
    // Real keys, on the Lighting Studio's plot and in the Rig Overview.
    Monitor studio(nullptr, m_doc);
    MonitorGraphicsView *plot = studio.findChild<MonitorGraphicsView *>();
    QVERIFY(plot != nullptr);
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    rig.resize(400, 300);
    rig.show();
    studio.show();
    QVERIFY(QTest::qWaitForWindowExposed(&rig) && QTest::qWaitForWindowExposed(&studio));
    QLineEdit *line = m_view->commandLine();
    for (QWidget *view : { static_cast<QWidget *>(plot), static_cast<QWidget *>(&rig) })
    {
        line->clear();
        emit rig.fixturesSelected(m_usts);
        QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
        view->setFocus();
        QTest::keyClick(view, Qt::Key_F);
        QCOMPARE(line->text(), QString("f"));
        QTRY_VERIFY(line->hasFocus());
        // The line has the keyboard now, and Backspace is its own.
        QTest::keyClicks(line, "ulll");
        QTest::keyClick(line, Qt::Key_Backspace);
        QTest::keyClick(line, Qt::Key_Return);
        QVERIFY2(m_view->commandMessage().startsWith("✓ full on USTs"), qPrintable(m_view->commandMessage()));
        // Esc there lets go of them.
        QTest::keyClick(view, Qt::Key_Escape);
        QCOMPARE(prompt(), QString("1.0.1>"));
        QTest::keyClick(view, Qt::Key_F);
        QCOMPARE(line->text(), QString());
    }
}

/* Gone to by typing or by a click, a layer's lights are selected and nothing is
   drawn round them: the same as what the prompt names (the owner, 2026-12-30). */
void PickedLights_Test::aLayerGoneToMarksNothing()
{
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    run("cd Towers");
    QCOMPARE(prompt(), QString("Towers>"));
    const QList<quint32> towers = m_doc->programmerSelection();
    QCOMPARE(towers.size(), 2);
    QVERIFY(rig.highlighted().isEmpty());
    click(row(ShowTreeView::CueNode, "Verse"));
    click(row(ShowTreeView::LayerNode, "Towers"));
    QCOMPARE(m_doc->programmerSelection(), towers);
    QVERIFY(rig.highlighted().isEmpty());
    // Picked in the view: outlined, and after the dot.
    emit rig.fixturesSelected(towers);
    QCOMPARE(rig.highlighted().size(), 2);
    QCOMPARE(prompt(), QString("1.0.1 · Towers>"));
}

/* One light clicked while its cue is in the Workbench takes its whole layer:
   that is what is outlined, not nothing. */
void PickedLights_Test::aPickTheWorkbenchWidensStaysMarked()
{
    Monitor studio(nullptr, m_doc);
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    ProgrammingManager build(nullptr, m_doc);
    m_view->setWorkbenchLender([&build]() { return build.lendWorkbench(); },
                               [&build](Workbench *wb) { build.returnWorkbench(wb); });
    const auto giveBack = qScopeGuard([this]() {
        m_view->closeWorkbench();
        m_view->setWorkbenchLender(nullptr, nullptr);
    });
    QVERIFY(m_view->openInWorkbench(m_cues.first()));
    m_view->dockedWorkbench()->selectRow(ProgrammingOutline::Row());
    QVERIFY(rig.highlighted().isEmpty());
    const QList<quint32> towers = m_st->targetFixtures(m_st->cue(m_cues.first())->layers.first().target);
    QCOMPARE(towers.size(), 2);
    studio.pickFixtures({ towers.last() });
    QCOMPARE(m_doc->programmerSelection(), towers);
    QCOMPARE(rig.highlighted().size(), 2);
    QCOMPARE(prompt(), QString("1.0.1 · Towers>"));
    // A row clicked in the Workbench is no pick in the view.
    studio.pickFixtures(m_booms);
    QCOMPARE(rig.highlighted().size(), 2);
    ProgrammingOutline::Row r;
    r.kind = ProgrammingOutline::CueLayerRow;
    r.id = 0;
    r.scene = 0xFFFFFFFF;
    m_view->dockedWorkbench()->selectRow(r);
    QCOMPARE(m_doc->programmerSelection(), towers);
    QVERIFY(rig.highlighted().isEmpty());
}

void PickedLights_Test::inTheTerminal()
{
    CommandTerminal *terminal = m_view->findChild<CommandTerminal *>();
    QVERIFY(terminal != nullptr);
    m_view->findChild<QAbstractButton *>("stTerminalOpen")->click();
    QVERIFY(terminal->isOpen());
    pick(m_usts, PC::PickedOnPlot);
    QTextDocument title;
    title.setHtml(m_view->findChild<QLabel *>("stTerminalPath")->text());
    QVERIFY2(title.toPlainText().endsWith("1.0.1 · USTs"), qPrintable(title.toPlainText()));
    run("colour Blue");
    run("full");
    // What it offered was for then.
    const QString record = terminal->recordText();
    QVERIFY2(record.contains("1.0.1 · USTs> colour Blue"), qPrintable(record));
    QVERIFY2(record.contains("changes to it will follow."), qPrintable(record));
    QVERIFY2(!record.contains("Use just"), qPrintable(record));
    m_view->findChild<QAbstractButton *>("stTerminalFold")->click();
}

void PickedLights_Test::withTheWorkbenchHere()
{
    // The cue has a layer on them, and the Workbench is in the page's place.
    ProgrammingManager build(nullptr, m_doc);
    m_view->setWorkbenchLender([&build]() { return build.lendWorkbench(); },
                               [&build](Workbench *wb) { build.returnWorkbench(wb); });
    pick(m_usts, PC::PickedOnPlot);
    run("colour Blue");
    pick({}, PC::PickedOnPlot);
    run("wb");
    QTRY_VERIFY(m_view->isWorkbenchDocked());
    pick(m_usts, PC::PickedOnPlot);
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    QTest::qWait(400);                      // the Workbench follows the pick in its own rows
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    run("full");
    QCOMPARE(layers(), QStringList({ "1+0", "1+0" }));
    QCOMPARE(prompt(), QString("1.0.1 · USTs>"));
    pick(m_booms, PC::PickedInRigView);
    QTest::qWait(400);
    QCOMPARE(prompt(), QString("1.0.1 · 2 lights>"));
    // Esc: the lights, and then the Workbench's way back.
    m_view->tree()->setFocus();
    QTest::keyClick(m_view->tree(), Qt::Key_Escape);
    QCOMPARE(prompt(), QString("1.0.1>"));
    QVERIFY(m_view->isWorkbenchDocked());
    m_view->closeWorkbench();
    m_view->setWorkbenchLender(nullptr, nullptr);
}

void PickedLights_Test::notInOperate()
{
    pick(m_usts, PC::PickedOnPlot);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(prompt(), QString("1.0.1>"));
    m_doc->setMode(Doc::Design);
}

void PickedLights_Test::aLongNameLeavesRoom()
{
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == "USTs")
            g->setName(QStringLiteral("The upstage truss ").repeated(8));
    m_view->resize(1100, 800);
    pick(m_usts, PC::PickedOnPlot);
    CommandPrompt *p = m_view->findChild<CommandPrompt *>("stCommandPrompt");
    QVERIFY2(p->text().startsWith("1.0.1 · The upstage") && p->text().endsWith("…>"), qPrintable(p->text()));
    QVERIFY(m_view->commandLine()->width() > p->width());
}

void PickedLights_Test::picture()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    pick(m_usts, PC::PickedOnPlot);
    m_view->findChild<QAbstractButton *>("stTerminalOpen")->click();
    for (const char *line : { "colour Blue", "dimmer 60", "fade 3", "delete" })
        run(line);
    QTest::qWait(50);
    QVERIFY(m_view->grab().save(dir + "/picked-lights-terminal.png"));
    m_view->findChild<QAbstractButton *>("stTerminalFold")->click();
}

QTEST_MAIN(PickedLights_Test)
