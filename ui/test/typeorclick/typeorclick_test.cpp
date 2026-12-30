/*
  Q Light Controller Plus - qlcconsole
  typeorclick_test.cpp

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

#include <QStackedWidget>
#include <QScopeGuard>
#include <QTreeWidget>
#include <QPushButton>
#include <QTextDocument>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSettings>
#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QtTest>
#include <functional>

#include "programmingmanager.h"
#include "workbenchcommand.h"
#include "showtreecontroller.h"
#include "commandclicks.h"
#include "commandkeys.h"
#include "keyboardframe.h"
#include "severalcuespage.h"
#include "fixturegroup.h"
#include "showtreeview.h"
#include "qlcpalette.h"
#include "showlevel.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "typeorclick_test.h"

using namespace ShowTree;

void TypeOrClick_Test::init()
{
    ShowLevel::instance()->resetForShow();
    QSettings().remove(QStringLiteral("commandLine/earlier"));      // each has its own lines to bring back
    m_doc = new Doc(this);
    auto group = [this](const QString &name, int at) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name + QStringLiteral(" 1"));
        f->setChannels(4);
        f->setAddress(quint32(at));
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        return g->id();
    };
    m_towers = group("Towers", 0);
    m_cyc = group("Cyc", 8);
    auto palette = [this](QLCPalette::PaletteType type, const QString &name, const QVariant &value) {
        QLCPalette *p = new QLCPalette(type, m_doc);
        p->setName(name);
        p->setValue(value);
        m_doc->addPalette(p);
        return p->id();
    };
    m_blue = palette(QLCPalette::Color, "Blue", QLCPalette::colorToString(QColor("#0000ff"), QColor(Qt::black)));
    palette(QLCPalette::Color, "Red", QLCPalette::colorToString(QColor("#ff0000"), QColor(Qt::black)));
    palette(QLCPalette::Dimmer, "Half", 128);

    m_st = m_doc->showTree();
    m_list = m_st->addCueList(m_st->addProduction("Show"), "01-Opener", ListMode::Tracking);
    for (const char *n : { "1.0.1", "1.0.2", "1.0.3", "1.0.4", "1.0.5" })
        m_st->addCueNumbered(m_list, n, QString());
    Target towers;
    towers.groups << m_towers;
    m_st->setTargetLook(cue("1.0.2"), towers, m_st->lookForPalette(m_blue));
    Cue c = *m_st->cue(cue("1.0.3"));
    c.fadeIn = 4000;
    m_st->setCue(c);

    m_view = new ShowTreeView(nullptr, m_doc);
    m_view->resize(1500, 900);
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view));
    m_page = m_view->findChild<SeveralCuesPage *>("stSeveralCues");
    QVERIFY(m_page != nullptr);
    QVERIFY(m_view->isCommandLineVisible());
}

void TypeOrClick_Test::cleanup()
{
    delete m_view;
    delete m_doc;
    ShowLevel::instance()->resetForShow();
}

quint32 TypeOrClick_Test::cue(const QString &number) const
{
    const CueList *list = m_st->cueList(m_list);
    for (const Cue &c : list->cues)
        if (c.number == number)
            return c.id;
    return ShowTree::invalidId();
}

void TypeOrClick_Test::select(const QStringList &numbers)
{
    QVERIFY(m_view->selectNode(cue(numbers.first())));
    QTreeWidgetItem *first = m_view->tree()->currentItem();
    QVERIFY(first != nullptr);
    for (int i = 1; i < numbers.count(); ++i)
    {
        QVERIFY(m_view->selectNode(cue(numbers.at(i))));
        // As ⌘-clicks: the ones before stay selected.
        for (int j = 0; j < i; ++j)
            for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
                if ((*it)->data(0, ShowTreeView::IdRole).toUInt() == cue(numbers.at(j))
                    && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
                    (*it)->setSelected(true);
    }
}

template<class T> T *TypeOrClick_Test::find(const char *name) const
{
    T *w = m_view->findChild<T *>(QLatin1String(name));
    if (w == nullptr)
        qWarning() << "no" << name;
    return w;
}

void TypeOrClick_Test::enter(const char *name, const QString &text, bool leave)
{
    QDoubleSpinBox *s = find<QDoubleSpinBox>(name);
    s->setFocus();
    s->selectAll();
    QTest::keyClicks(s, text);
    if (leave)
        QTest::keyClick(s, Qt::Key_Return);
}

void TypeOrClick_Test::choose(const char *box, const QString &text)
{
    QComboBox *c = find<QComboBox>(box);
    const int at = c->findText(text);
    QVERIFY2(at >= 0, qPrintable(text));
    c->setCurrentIndex(at);
    emit c->activated(at);
}

QString TypeOrClick_Test::fadeIns(const QStringList &numbers) const
{
    QStringList out;
    for (const QString &n : numbers)
        out << QString::number(m_st->cue(cue(n))->fadeIn / 1000.0);
    return out.join(QLatin1Char(' '));
}

QString TypeOrClick_Test::said() const
{
    QTextDocument text;
    text.setHtml(m_view->commandMessage());
    return text.toPlainText();
}

void TypeOrClick_Test::colourTowers(const QString &number, const QString &colour)
{
    Target towers;
    towers.groups << m_towers;
    for (const QLCPalette *p : m_doc->palettes())
        if (p->name() == colour)
            QVERIFY(m_st->setTargetLook(cue(number), towers, m_st->lookForPalette(p->id())) != Function::invalidId());
}

/****************************************************************************
 * The page for several cues
 ****************************************************************************/

void TypeOrClick_Test::severalCuesShareOnePage()
{
    // One cue: its own page, as ever.
    select({ "1.0.2" });
    QVERIFY(!m_page->isVisible());

    select({ "1.0.1", "1.0.2", "1.0.3" });
    QVERIFY(m_page->isVisible());
    QCOMPARE(find<QLabel>("stSeveralTitle")->text(), QString("3 cues: 1.0.1 thru 1.0.3"));
    QCOMPARE(m_page->cues(), QList<quint32>({ cue("1.0.1"), cue("1.0.2"), cue("1.0.3") }));
    // They don't agree on the fade in, and do on the fade out.
    QCOMPARE(find<QDoubleSpinBox>("stSeveralFadeIn")->text(), QString("mixed"));
    QVERIFY(find<QDoubleSpinBox>("stSeveralFadeOut")->text() != QString("mixed"));
    QCOMPARE(find<QCheckBox>("stSeveralSkip")->checkState(), Qt::Unchecked);
    m_st->setCuesSkipped({ cue("1.0.2") }, true);
    QCOMPARE(find<QCheckBox>("stSeveralSkip")->checkState(), Qt::PartiallyChecked);
    // Looking changes nothing.
    QCOMPARE(fadeIns({ "1.0.1", "1.0.2", "1.0.3" }), QString("0 0 4"));

    select({ "1.0.2" });
    QVERIFY(!m_page->isVisible());
}

void TypeOrClick_Test::aTimeGoesToAllOfThem()
{
    select({ "1.0.1", "1.0.2", "1.0.3" });
    const int steps = m_st->undoDepth();
    enter("stSeveralFadeIn", "2.5");
    QCOMPARE(fadeIns({ "1.0.1", "1.0.2", "1.0.3", "1.0.4" }), QString("2.5 2.5 2.5 0"));
    QCOMPARE(m_st->undoDepth(), steps + 1);
    // They stay selected, the page says what they have now, and the command
    // line what it was as typed.
    QVERIFY(m_page->isVisible());
    QCOMPARE(m_page->cues().count(), 3);
    QVERIFY(find<QDoubleSpinBox>("stSeveralFadeIn")->text().startsWith("2.5"));
    QCOMPARE(m_view->typedLine(), QString("fade in 2.5 1.0.1 thru 1.0.3"));
    QVERIFY2(said().endsWith("Or type: fade in 2.5 1.0.1 thru 1.0.3"), qPrintable(said()));

    // The same line typed does the same.
    QVERIFY(m_st->undoShared());
    QCOMPARE(fadeIns({ "1.0.1", "1.0.2", "1.0.3" }), QString("0 0 4"));
    QVERIFY(m_view->runCommand("fade in 2.5 1.0.1 thru 1.0.3"));
    QCOMPARE(fadeIns({ "1.0.1", "1.0.2", "1.0.3" }), QString("2.5 2.5 2.5"));
}

void TypeOrClick_Test::aTimeTypedAndLeftIsNotLost()
{
    select({ "1.0.1", "1.0.2" });
    enter("stSeveralFadeOut", "3", false);
    // A click on another cue: the time goes to the two it was typed for.
    QVERIFY(m_view->selectNode(cue("1.0.5")));
    QCOMPARE(m_st->cue(cue("1.0.1"))->fadeOut, 3000u);
    QCOMPARE(m_st->cue(cue("1.0.2"))->fadeOut, 3000u);
    QCOMPARE(m_st->cue(cue("1.0.5"))->fadeOut, 0u);
    QCOMPARE(m_view->currentId(), cue("1.0.5"));
    QVERIFY(!m_page->isVisible());
}

void TypeOrClick_Test::escPutsTheirTimesBack()
{
    select({ "1.0.1", "1.0.3" });
    const int steps = m_st->undoDepth();
    enter("stSeveralFadeIn", "9", false);
    QTest::keyClick(find<QDoubleSpinBox>("stSeveralFadeIn"), Qt::Key_Escape);
    QCOMPARE(find<QDoubleSpinBox>("stSeveralFadeIn")->text(), QString("mixed"));
    QTest::keyClick(find<QDoubleSpinBox>("stSeveralFadeIn"), Qt::Key_Return);
    QCOMPARE(fadeIns({ "1.0.1", "1.0.3" }), QString("0 4"));
    QCOMPARE(m_st->undoDepth(), steps);
}

void TypeOrClick_Test::modeSkipAndTheNextCue()
{
    select({ "1.0.2", "1.0.4" });
    choose("stSeveralMode", "Block");
    QCOMPARE(m_view->typedLine(), QString("block 1.0.2, 1.0.4"));
    QCOMPARE(m_st->cue(cue("1.0.2"))->mode, CueMode::Block);
    QCOMPARE(m_st->cue(cue("1.0.4"))->mode, CueMode::Block);
    QCOMPARE(m_st->cue(cue("1.0.3"))->mode, CueMode::ListDefault);

    find<QCheckBox>("stSeveralSkip")->click();
    QCOMPARE(m_view->typedLine(), QString("skip 1.0.2, 1.0.4"));
    QVERIFY(m_st->cue(cue("1.0.2"))->skip && m_st->cue(cue("1.0.4"))->skip);
    find<QCheckBox>("stSeveralSkip")->click();
    QCOMPARE(m_view->typedLine(), QString("unskip 1.0.2, 1.0.4"));
    find<QCheckBox>("stSeveralNoMib")->click();
    QCOMPARE(m_view->typedLine(), QString("nomib 1.0.2, 1.0.4"));
    QVERIFY(m_st->cue(cue("1.0.4"))->noMoveInBlack);

    // GO: no time to set. Auto-follow: its time, for all of them.
    QVERIFY(!find<QDoubleSpinBox>("stSeveralHold")->isVisible());
    choose("stSeveralNextMode", "Auto-follow after");
    QCOMPARE(m_st->cue(cue("1.0.4"))->hold, 0u);
    QVERIFY(find<QDoubleSpinBox>("stSeveralHold")->isVisible());
    enter("stSeveralHold", "4");
    QCOMPARE(m_view->typedLine(), QString("hold 4 1.0.2, 1.0.4"));
    QCOMPARE(m_st->cue(cue("1.0.2"))->hold, 4000u);
    choose("stSeveralNextMode", "GO");
    QCOMPARE(m_view->typedLine(), QString("hold go 1.0.2, 1.0.4"));
    QCOMPARE(m_st->cue(cue("1.0.4"))->hold, Cue().hold);
    choose("stSeveralCurve", "Smooth");
    QCOMPARE(m_view->typedLine(), QString("curve smooth 1.0.2, 1.0.4"));
}

void TypeOrClick_Test::oneLookOnAGroupInAllOfThem()
{
    select({ "1.0.2", "1.0.3", "1.0.4" });
    QPushButton *set = find<QPushButton>("stSeveralSet");
    QCOMPARE(set->text(), QString("Set in All 3"));
    QVERIFY(!set->isEnabled());
    // The group they light already is picked; the look never is.
    QCOMPARE(find<QComboBox>("stSeveralGroup")->currentText(), QString("Towers"));
    choose("stSeveralAttribute", "Colour");
    QCOMPARE(find<QComboBox>("stSeveralPalette")->currentIndex(), -1);
    choose("stSeveralPalette", "Red");
    QVERIFY(set->isEnabled());
    QCOMPARE(set->toolTip(), QString("Typed: cue 1.0.2 thru 1.0.4 Towers colour Red"));
    const int steps = m_st->undoDepth();
    set->click();
    QCOMPARE(m_st->undoDepth(), steps + 1);
    QCOMPARE(m_view->typedLine(), QString("cue 1.0.2 thru 1.0.4 Towers colour Red"));
    // All of them play it: the first has it, the ones after track it in.
    auto plays = [this](const char *n) {
        ResolvedCue c;
        if (!m_st->resolvedCue(cue(n), &c) || c.layers.count() != 1)
            return QString("%1 layers").arg(c.layers.count());
        const Look look = c.layers.first().values.value(KeyColour).look;
        return look.none || look.palettes.isEmpty() ? QString("none") : m_doc->palette(look.palettes.first())->name();
    };
    for (const char *n : { "1.0.2", "1.0.3", "1.0.4" })
        QCOMPARE(plays(n), QString("Red"));
    QCOMPARE(m_st->cue(cue("1.0.2"))->layers.count(), 1);
    QCOMPARE(m_st->cue(cue("1.0.3"))->layers.count(), 0);
    // Still there to set the next one, and no Shutter: a strobe is an effect.
    QVERIFY(m_page->isVisible());
    QCOMPARE(find<QComboBox>("stSeveralPalette")->currentText(), QString("Red"));
    QCOMPARE(find<QComboBox>("stSeveralAttribute")->findText(keyLabel(KeyShutter)), -1);
    choose("stSeveralPalette", "None (off here)");
    set->click();
    QCOMPARE(m_view->typedLine(), QString("cue 1.0.2 thru 1.0.4 Towers colour none"));
    for (const char *n : { "1.0.2", "1.0.3", "1.0.4" })
        QCOMPARE(plays(n), QString("none"));
}

void TypeOrClick_Test::severalHits()
{
    const quint32 hits = m_st->addLooksSection(m_st->productions().first().id);
    const quint32 a = m_st->addCue(hits, -1, "Bang"), b = m_st->addCue(hits, 0, "Flash");
    QVERIFY(m_view->selectNode(b));
    QVERIFY(m_view->selectNode(a));
    for (QTreeWidgetItemIterator it(m_view->tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::IdRole).toUInt() == b
            && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
            (*it)->setSelected(true);
    QVERIFY(m_page->isVisible());
    QVERIFY(find<QLabel>("stSeveralTitle")->text().startsWith("2 hits"));
    // A hit has no mode and no next cue; it holds.
    QVERIFY(!find<QComboBox>("stSeveralMode")->isVisible());
    QVERIFY(!find<QComboBox>("stSeveralNextMode")->isVisible());
    QVERIFY(find<QDoubleSpinBox>("stSeveralHold")->isVisible());
    enter("stSeveralFadeOut", "1.5");
    QCOMPARE(m_st->cue(a)->fadeOut, 1500u);
    QCOMPARE(m_st->cue(b)->fadeOut, 1500u);
    enter("stSeveralHold", "2");
    QCOMPARE(m_st->cue(a)->hold, 2000u);
    QCOMPARE(m_st->cue(b)->hold, 2000u);
}

void TypeOrClick_Test::studentHasFewerFields()
{
    ShowLevel::instance()->setLevel(ShowLevel::Student);
    select({ "1.0.1", "1.0.2" });
    QVERIFY(m_page->isVisible());
    QVERIFY(find<QDoubleSpinBox>("stSeveralFadeIn")->isVisible());
    QVERIFY(find<QCheckBox>("stSeveralSkip")->isVisible());
    for (const char *name : { "stSeveralMode", "stSeveralNoMib", "stSeveralCurve" })
        QVERIFY2(!find<QWidget>(name)->isVisible(), name);
}

/****************************************************************************
 * The line that could have been typed
 ****************************************************************************/

void TypeOrClick_Test::theLineShowsAfterAMenuAction()
{
    select({ "1.0.2", "1.0.3", "1.0.4" });
    QMenu menu;
    m_view->fillTreeMenu(&menu, m_view->tree()->currentItem());
    QAction *skip = nullptr;
    for (QAction *a : menu.findChildren<QAction *>())
        if (a->text().startsWith("Skip"))
            skip = a;
    QVERIFY(skip != nullptr);
    skip->trigger();
    QVERIFY(m_st->cue(cue("1.0.3"))->skip);
    // The Towers' blue is 1.0.2's: 1.0.5 tracked it.
    QTRY_COMPARE(said(), QString("Also changed 1.0.5. Or type: skip 1.0.2 thru 1.0.4"));
}

void TypeOrClick_Test::theLineShowsAfterThePageAndTheKeys()
{
    // The cue's own page.
    select({ "1.0.4" });
    enter("stCueFadeIn", "3");
    QTRY_COMPARE(m_view->typedLine(), QString("fade in 3 1.0.4"));
    // A drag in the tree.
    QVERIFY(m_st->moveCues({ cue("1.0.2") }, cue("1.0.4"), true));
    QTRY_VERIFY2(m_view->typedLine().startsWith("move 1.0.2 after 1.0.4"), qPrintable(m_view->typedLine()));
    // Undo is not a line of its own to learn: nothing.
    QVERIFY(m_st->undoShared());
    QCoreApplication::processEvents();
    QCOMPARE(m_view->typedLine(), QString());
}

void TypeOrClick_Test::itsLinkPutsItInTheLine()
{
    select({ "1.0.4" });
    m_st->setCuesSkipped({ cue("1.0.4") }, true);
    QTRY_COMPARE(m_view->typedLine(), QString("skip 1.0.4"));
    QLabel *message = find<QLabel>("stCommandMessage");
    emit message->linkActivated("typed:" + m_view->typedLine());
    QCOMPARE(m_view->commandLine()->text(), QString("skip 1.0.4"));
    // Put there to look at or change: it hasn't run.
    QVERIFY(m_st->undoShared());
    QVERIFY(!m_st->cue(cue("1.0.4"))->skip);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QVERIFY(m_st->cue(cue("1.0.4"))->skip);
    // A name in quotes comes through whole.
    m_view->runCommand("cue 1.0.4 rename \"Big, big chorus\"");
    QVERIFY(m_st->undoShared());
    Cue c = *m_st->cue(cue("1.0.4"));
    c.name = "Big, big chorus";
    m_st->setCue(c);
    QTRY_COMPARE(said(), QString("Or type: cue 1.0.4 rename \"Big, big chorus\""));
}

void TypeOrClick_Test::itGoesWithTheNextChange()
{
    select({ "1.0.4" });
    m_st->setCuesSkipped({ cue("1.0.4") }, true);
    QTRY_COMPARE(m_view->typedLine(), QString("skip 1.0.4"));
    // A change no line says: the old line would be a lie.
    m_st->setCuesBurstLimit({ cue("1.0.4") }, 5000);
    QTRY_COMPARE(m_view->typedLine(), QString());
    QVERIFY(!said().contains("skip"));
    // What a typed line answers is its own.
    m_view->runCommand("needswork 1.0.4");
    QCoreApplication::processEvents();
    QCOMPARE(m_view->typedLine(), QString());
    QVERIFY(!said().contains("Or type"));
}

/****************************************************************************
 * How many other cues an edit reached
 ****************************************************************************/

void TypeOrClick_Test::anEditSaysHowManyOthersItReached()
{
    const QLabel *top = m_view->window()->findChild<QLabel *>("stDropHint");
    const QLabel *row = find<QLabel>("stCommandMessage");
    QVERIFY(top != nullptr);
    // 1.0.3 to 1.0.5 track the Towers from 1.0.2, which is the one edited.
    select({ "1.0.2" });
    colourTowers("1.0.2", "Red");
    QTRY_VERIFY2(said().startsWith("Also changed 3 other cues. Or type: "), qPrintable(said()));
    QVERIFY2(row->toolTip().contains("1.0.3\n1.0.4\n1.0.5\n\nThey track"), qPrintable(row->toolTip()));
    QVERIFY2(!row->toolTip().contains("1.0.2"), qPrintable(row->toolTip()));
    // The tools at the top have nothing of it.
    QCOMPARE(top->text(), QString());
    QCOMPARE(top->toolTip(), QString());

    // One is named, there and then.
    select({ "1.0.4" });
    colourTowers("1.0.4", "Blue");
    QTRY_VERIFY2(said().startsWith("Also changed 1.0.5. Or type: "), qPrintable(said()));
    // None: not a word of it, nor its mouseover.
    select({ "1.0.5" });
    colourTowers("1.0.5", "Red");
    QTRY_VERIFY2(said().startsWith("Or type: "), qPrintable(said()));
    QCOMPARE(row->toolTip(), QString());
    // A cue made is new, not changed.
    m_st->addCueNumbered(m_list, "1.0.6", QString());
    QCoreApplication::processEvents();
    QVERIFY2(!said().contains("hanged"), qPrintable(said()));
}

void TypeOrClick_Test::theCountGoesByItself()
{
    const QLabel *message = find<QLabel>("stCommandMessage");
    auto change = [this]() {
        select({ "1.0.2" });
        colourTowers("1.0.2", "Red");
        QCoreApplication::processEvents();
        QVERIFY(m_st->undoShared());                // no line of its own says that
    };
    change();
    QTRY_COMPARE(said(), QString("Also changed 3 other cues"));
    QCOMPARE(m_view->typedLine(), QString());
    // Its few seconds are the errors', here made short.
    int timers = 0;
    for (QTimer *t : m_view->findChildren<QTimer *>(Qt::FindDirectChildrenOnly))
        if (t->isActive() && t->interval() == 8000)
        {
            t->start(20);
            ++timers;
        }
    QCOMPARE(timers, 1);
    QTRY_COMPARE(said(), QString());
    QVERIFY(message->sizeHint().isEmpty());             // and its row with it

    // Or with the next cue picked.
    change();
    QTRY_COMPARE(said(), QString("Also changed 3 other cues"));
    select({ "1.0.4" });
    QCOMPARE(said(), QString());

    // With no cue selected there is no other one.
    change();
    QCoreApplication::processEvents();
    m_view->tree()->setCurrentItem(row(m_view->tree(), ShowTreeView::ListNode, m_list));
    QVERIFY(m_st->redoShared());
    QTRY_COMPARE(said(), QString("Changed 3 cues"));
}

void TypeOrClick_Test::aTypedLinesAnswerHasTheCountToo()
{
    select({ "1.0.2" });
    QVERIFY(m_view->runCommand("Towers colour Red"));
    const QString answer = said();
    QVERIFY2(!answer.isEmpty() && !answer.contains("hanged"), qPrintable(answer));
    QTRY_COMPARE(said(), answer + " · Also changed 3 other cues");
    // An answer stays, and is the next line's to clear.
    m_view->runCommand("ls");
    QCoreApplication::processEvents();
    QVERIFY2(!said().contains("Also changed"), qPrintable(said()));
    // The cues a line names are its own, not others: 1.0.3 is set, 1.0.4 and
    // 1.0.5 track it.
    QVERIFY(m_view->runCommand("cue 1.0.2 thru 1.0.3 Towers colour Blue"));
    QTRY_VERIFY2(said().endsWith("it tracks on into 1.0.4 · Also changed 2 other cues"), qPrintable(said()));
    // One other, that the answer names itself.
    QVERIFY(m_view->runCommand("cue 1.0.3 thru 1.0.4 Towers colour Red"));
    QCoreApplication::processEvents();
    QVERIFY2(said().endsWith("it tracks on into 1.0.5"), qPrintable(said()));
}

void TypeOrClick_Test::theCountIsNeverOverAQuestion()
{
    select({ "1.0.2" });
    colourTowers("1.0.2", "Red");
    QTRY_VERIFY(said().contains("Also changed 3"));
    Target cyc;
    cyc.groups << m_cyc;
    m_st->setTargetLook(cue("1.0.4"), cyc, m_st->lookForPalette(m_blue));
    m_view->runCommand("copy 1.0.2 to 1.0.4");
    QVERIFY2(m_view->isCommandAsking(), qPrintable(said()));
    const QString question = said();
    QVERIFY(m_st->undoShared());
    QCoreApplication::processEvents();
    QCOMPARE(said(), question);
    colourTowers("1.0.2", "Red");
    QCoreApplication::processEvents();
    QCOMPARE(said(), question);
}

void TypeOrClick_Test::nothingWithTheCommandLineHidden()
{
    QWidget *bar = find<QWidget>("stCommandBar");
    bar->hide();
    QVERIFY(!m_view->isCommandLineVisible());
    m_st->setCuesSkipped({ cue("1.0.4") }, true);
    QCoreApplication::processEvents();
    QCOMPARE(m_view->typedLine(), QString());
}

/****************************************************************************
 * Clicks into a half-typed line
 ****************************************************************************/

QTreeWidgetItem *TypeOrClick_Test::row(QTreeWidget *tree, int kind, quint32 id) const
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
            return *it;
    return nullptr;
}

void TypeOrClick_Test::click(QTreeWidget *tree, QTreeWidgetItem *item, Qt::KeyboardModifiers mods)
{
    QVERIFY(item != nullptr);
    tree->scrollToItem(item);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, mods, tree->visualItemRect(item).center());
}

void TypeOrClick_Test::clickCue(const QString &number, Qt::KeyboardModifiers mods)
{
    click(m_view->tree(), row(m_view->tree(), ShowTreeView::CueNode, cue(number)), mods);
}

void TypeOrClick_Test::type(const QString &text)
{
    m_view->commandLine()->setFocus();
    m_view->commandLine()->clear();
    QTest::keyClicks(m_view->commandLine(), text);
    QVERIFY(m_view->commandLine()->hasFocus());
}

QString TypeOrClick_Test::line() const
{
    return m_view->commandLine()->text();
}

void TypeOrClick_Test::aClickGoesIntoAHalfTypedLine()
{
    select({ "1.0.1" });
    type("skip ");
    QVERIFY(m_view->commandClicks()->isActive());
    clickCue("1.0.3");
    QCOMPARE(line(), QString("skip 1.0.3 "));
    // The cue being edited stays selected, the keyboard in the line.
    QCOMPARE(m_view->currentId(), cue("1.0.1"));
    QVERIFY(m_view->commandLine()->hasFocus());
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QVERIFY(m_st->cue(cue("1.0.3"))->skip);
    QVERIFY(!m_st->cue(cue("1.0.1"))->skip);

    // In place of the word half typed, too.
    type("unskip 1.");
    clickCue("1.0.3");
    QCOMPARE(line(), QString("unskip 1.0.3 "));
}

void TypeOrClick_Test::withNothingTypedAClickSelects()
{
    select({ "1.0.1" });
    type(QString());
    QVERIFY(!m_view->commandClicks()->isActive());
    clickCue("1.0.3");
    QCOMPARE(line(), QString());
    QCOMPARE(m_view->currentId(), cue("1.0.3"));
    // A line left standing with the keyboard elsewhere is nobody's.
    type("skip ");
    m_view->tree()->setFocus();
    QCoreApplication::processEvents();
    QVERIFY(!m_view->commandClicks()->isActive());
    clickCue("1.0.4");
    QCOMPARE(line(), QString("skip "));
    QCOMPARE(m_view->currentId(), cue("1.0.4"));
    // Nor is one that is no command.
    type("make the towers blue ");
    clickCue("1.0.2");
    QCOMPARE(line(), QString("make the towers blue "));
    QCOMPARE(m_view->currentId(), cue("1.0.2"));
}

void TypeOrClick_Test::clickAgainTakesItsPlace()
{
    select({ "1.0.1" });
    type("skip ");
    clickCue("1.0.3");
    clickCue("1.0.4");
    QCOMPARE(line(), QString("skip 1.0.4 "));
    // Once something is typed after it, it stays.
    QTest::keyClicks(m_view->commandLine(), "thru ");
    clickCue("1.0.5");
    QCOMPARE(line(), QString("skip 1.0.4 thru 1.0.5 "));
}

void TypeOrClick_Test::shiftIsThruAndCommandAdds()
{
    select({ "1.0.1" });
    type("skip ");
    clickCue("1.0.2");
    clickCue("1.0.4", Qt::ShiftModifier);
    QCOMPARE(line(), QString("skip 1.0.2 thru 1.0.4 "));
    // Again: the other end moves.
    clickCue("1.0.5", Qt::ShiftModifier);
    QCOMPARE(line(), QString("skip 1.0.2 thru 1.0.5 "));
    // An earlier one: the run goes from it.
    type("skip ");
    clickCue("1.0.4");
    clickCue("1.0.2", Qt::ShiftModifier);
    QCOMPARE(line(), QString("skip 1.0.2 thru 1.0.4 "));

    type("skip ");
    clickCue("1.0.1");
    clickCue("1.0.3", Qt::ControlModifier);
    clickCue("1.0.5", Qt::ControlModifier);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QVERIFY(m_st->cue(cue("1.0.1"))->skip && m_st->cue(cue("1.0.3"))->skip && m_st->cue(cue("1.0.5"))->skip);
    QVERIFY(!m_st->cue(cue("1.0.2"))->skip && !m_st->cue(cue("1.0.4"))->skip);
}

void TypeOrClick_Test::aLayerAGroupAndAPalette()
{
    QTreeWidget *library = m_view->library();
    // From the Library: a group, its attribute's word with the palette.
    select({ "1.0.4" });
    type("cy");
    click(library, row(library, ShowTreeView::LibGroup, m_cyc));
    QCOMPARE(line(), QString("Cyc "));
    click(library, row(library, ShowTreeView::LibPalette, m_blue));
    QCOMPARE(line(), QString("Cyc colour Blue "));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QCOMPARE(m_st->cue(cue("1.0.4"))->layers.count(), 1);
    QCOMPARE(m_st->cue(cue("1.0.4"))->layers.first().target.groups, QList<quint32>({ m_cyc }));

    // A layer of the selected cue, by its row.
    select({ "1.0.2" });
    const quint32 layer = m_st->cue(cue("1.0.2"))->layers.first().id;
    type("delete ");
    click(m_view->tree(), row(m_view->tree(), ShowTreeView::LayerNode, layer));
    QCOMPARE(line(), QString("delete layer Towers "));
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    QVERIFY(m_st->cue(cue("1.0.2"))->layers.isEmpty());
    QCOMPARE(m_st->cueList(m_list)->cues.count(), 5);

    // Another cue's layer is not that cue: delete must not take it.
    row(m_view->tree(), ShowTreeView::CueNode, cue("1.0.4"))->setExpanded(true);
    const quint32 other = m_st->cue(cue("1.0.4"))->layers.first().id;
    Target towers;
    towers.groups << m_towers;
    m_st->setTargetLook(cue("1.0.2"), towers, m_st->lookForPalette(m_blue));
    select({ "1.0.2" });
    type("delete ");
    click(m_view->tree(), row(m_view->tree(), ShowTreeView::LayerNode, other));
    QCOMPARE(line(), QString("delete "));
    QVERIFY2(said().contains("Esc stops"), qPrintable(said()));
    // Where only a cue fits, it is its cue.
    type("skip ");
    click(m_view->tree(), row(m_view->tree(), ShowTreeView::LayerNode, other));
    QCOMPARE(line(), QString("skip 1.0.4 "));
}

void TypeOrClick_Test::whatDoesNotFitSaysWhatDoes()
{
    QTreeWidget *library = m_view->library();
    select({ "1.0.1" });
    type("skip ");
    QTreeWidgetItem *cyc = row(library, ShowTreeView::LibGroup, m_cyc);
    QVERIFY(m_view->commandClicks()->isFaint(library, cyc));
    QVERIFY(!m_view->commandClicks()->isFaint(m_view->tree(),
                                              row(m_view->tree(), ShowTreeView::CueNode, cue("1.0.3"))));
    click(library, cyc);
    QCOMPARE(line(), QString("skip "));
    QCOMPARE(said(), QString("This needs a cue. Esc stops."));
    QVERIFY(m_view->commandLine()->hasFocus());
    QVERIFY(!cyc->isSelected());
    // Something that fits: the message goes.
    clickCue("1.0.3");
    QCOMPARE(line(), QString("skip 1.0.3 "));
    QCOMPARE(said(), QString());
    // The next cue clicked takes its place, or is added: not faded.
    QTreeWidgetItem *fourth = row(m_view->tree(), ShowTreeView::CueNode, cue("1.0.4"));
    QVERIFY(!m_view->commandClicks()->isFaint(m_view->tree(), fourth));
    QVERIFY(m_view->commandClicks()->fits(CommandClicks::way(ShowTreeCommand::CueChoice, cue("1.0.4"))));
    QVERIFY(m_view->commandClicks()->isFaint(library, cyc));

    const QString shots = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
    if (!shots.isEmpty())
        m_view->grab().save(shots + QStringLiteral("/click-into-a-command.png"));

    // Typed, not clicked: a click alone can't go on from it, ⌘ or ⇧ can.
    type("skip 1.0.2 ");
    QVERIFY(!m_view->commandClicks()->fits(CommandClicks::way(ShowTreeCommand::CueChoice, cue("1.0.4"))));
    QVERIFY(!m_view->commandClicks()->isFaint(m_view->tree(), fourth));
    QVERIFY(m_view->commandClicks()->isFaint(library, cyc));

    // Esc: out of it; the line stands, the rows are back.
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QCoreApplication::processEvents();
    QVERIFY(!m_view->commandClicks()->isActive());
    QVERIFY(!m_view->commandClicks()->isFaint(library, cyc));
}

void TypeOrClick_Test::dragsAndDoubleClicksAreAsTheyWere()
{
    QTreeWidget *tree = m_view->tree();
    select({ "1.0.1" });
    type("skip ");
    QTreeWidgetItem *third = row(tree, ShowTreeView::CueNode, cue("1.0.3"));
    tree->scrollToItem(third);
    const QPoint at = tree->visualItemRect(third).center();
    // Moved past a click's wobble, the row has its press: selected, to drag.
    QTest::mousePress(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCOMPARE(m_view->currentId(), cue("1.0.1"));
    QMouseEvent wobble(QEvent::MouseMove, at + QPointF(1, 0), tree->viewport()->mapToGlobal(at + QPointF(1, 0)),
                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &wobble);
    QCOMPARE(m_view->currentId(), cue("1.0.1"));
    const QPointF off(QApplication::startDragDistance() + 1, 0);
    CommandClicks *clicks = m_view->commandClicks();
    QSignalSpy typed(clicks, &CommandClicks::typed);
    QMouseEvent move(QEvent::MouseMove, at + off, tree->viewport()->mapToGlobal(at + off), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &move);
    QCOMPARE(m_view->currentId(), cue("1.0.3"));
    QTest::mouseRelease(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCOMPARE(typed.count(), 0);
    QCOMPARE(line(), QString("skip "));

    // A double-click is a double-click: nothing left in the line.
    select({ "1.0.1" });
    type("skip ");
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCOMPARE(line(), QString("skip 1.0.3 "));
    QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCOMPARE(line(), QString("skip "));
    QCOMPARE(m_view->currentId(), cue("1.0.3"));
}

void TypeOrClick_Test::theJogStepsTheCue()
{
    CommandClicks *clicks = m_view->commandClicks();
    select({ "1.0.2" });
    type("copy times to ");
    QVERIFY(clicks->step(1));
    QCOMPARE(line(), QString("copy times to 1.0.3 "));
    QVERIFY(clicks->step(2));
    QCOMPARE(line(), QString("copy times to 1.0.5 "));
    QVERIFY(clicks->step(1));
    QCOMPARE(line(), QString("copy times to 1.0.5 "));
    QVERIFY(clicks->step(-1));
    QCOMPARE(line(), QString("copy times to 1.0.4 "));
    QCOMPARE(m_view->currentId(), cue("1.0.2"));
    type(QString());
    QVERIFY(!clicks->step(1));
}

/* A cue deleted by its number with none selected: none is after it, so the
   next line has no cue to change. */
void TypeOrClick_Test::aDeleteWithNoCueSelected()
{
    QTreeWidget *tree = m_view->tree();
    for (int row = 0; row < 2; ++row)
    {
        // Nothing at all, then the cue list's own row.
        tree->clearSelection();
        tree->setCurrentItem(nullptr);
        if (row == 1)
            QVERIFY(m_view->selectNode(m_list));
        const quint32 before = m_view->currentId();
        const int cues = int(m_st->cueList(m_list)->cues.count());
        QVERIFY2(m_view->runCommand(row == 0 ? "delete 1.0.4" : "delete cue 1.0.5"), qPrintable(said()));
        QCOMPARE(int(m_st->cueList(m_list)->cues.count()), cues - 1);
        QCOMPARE(m_view->currentId(), before);
        QVERIFY(!m_view->runCommand("fade 9"));
        QCOMPARE(fadeIns({ "1.0.1", "1.0.2", "1.0.3" }), QString("0 0 4"));
    }
}

void TypeOrClick_Test::aStripsSelectGoesIn()
{
    CommandClicks *clicks = m_view->commandClicks();
    select({ "1.0.2" });
    type("delete ");
    BoardTransport::StripItem layer, group, light;
    layer.cue = cue("1.0.2");
    layer.layer = m_st->cue(cue("1.0.2"))->layers.first().id;
    group.group = m_cyc;
    light.light = m_doc->fixtureGroup(m_cyc)->fixtureList().first();
    QVERIFY(clicks->fits(clicks->stripWays(layer)));
    QVERIFY(!clicks->fits(clicks->stripWays(group)));
    QVERIFY(clicks->put(clicks->stripWays(group)));
    QVERIFY(clicks->said().contains("Esc stops"));
    QVERIFY(clicks->put(clicks->stripWays(layer)));
    QCOMPARE(clicks->said(), QString("delete layer Towers"));

    type("cy");
    QVERIFY(clicks->put(clicks->stripWays(group)));
    QCOMPARE(line(), QString("Cyc "));
    QVERIFY(clicks->put(clicks->stripWays(light)));
    QCOMPARE(line(), QString("Cyc 1 "));
}

void TypeOrClick_Test::notInOperate()
{
    select({ "1.0.1" });
    type("skip ");
    QVERIFY(m_view->commandClicks()->isActive());
    m_doc->setMode(Doc::Operate);
    QVERIFY(!m_view->commandClicks()->isActive());
    QVERIFY(!m_view->commandClicks()->put(CommandClicks::way(ShowTreeCommand::CueChoice, cue("1.0.3"))));
    QCOMPARE(line(), QString("skip "));
    m_doc->setMode(Doc::Design);
}

void TypeOrClick_Test::inBuildToo()
{
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    QVERIFY(QTest::qWaitForWindowExposed(&build));
    QLineEdit *command = build.commandBar()->line();
    command->setFocus();
    QTest::keyClicks(command, "To");
    QTRY_VERIFY(command->hasFocus());
    CommandClicks *clicks = build.commandBar()->clicks();
    QVERIFY(clicks->isActive());
    QVERIFY(clicks->put(CommandClicks::way(ShowTreeCommand::GroupChoice, m_towers)));
    QCOMPARE(command->text(), QString("Towers "));
    QVERIFY(clicks->put(CommandClicks::way(ShowTreeCommand::PaletteChoice, m_blue)));
    QCOMPARE(command->text(), QString("Towers colour Blue "));
    // Its line is no cue's.
    command->setText("Towers ");
    QVERIFY(clicks->put(CommandClicks::way(ShowTreeCommand::CueChoice, cue("1.0.1"))));
    QCOMPARE(command->text(), QString("Towers "));
}

/* What each key does is ui/test/commandkeys's: here, that both lines have
   them, and what the tab does with the keys they share. */
void TypeOrClick_Test::aShellsKeysInBothLines()
{
    const auto back = qScopeGuard([]() { CommandKeys::setStyles(CommandKeys::defaultStyles()); });
    CommandKeys::setStyles(CommandKeys::Emacs);
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    QVERIFY(QTest::qWaitForWindowExposed(&build));
    for (QLineEdit *command : { m_view->commandLine(), build.commandBar()->line() })
    {
        command->setFocus();
        QTest::keyClicks(command, "help fade");
        QTest::keyClick(command, Qt::Key_Return);
        QCOMPARE(command->text(), QString());
        QTest::keyClicks(command, "Towers col");
        QTest::keyClick(command, Qt::Key_P, CommandKeys::control());
        QCOMPARE(command->text(), QString("help fade"));
        QTest::keyClick(command, Qt::Key_N, CommandKeys::control());
        QCOMPARE(command->text(), QString("Towers col"));
        QTest::keyClick(command, Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(command->text(), QString("help fade"));
        QTest::keyClick(command, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(command->text(), QString("Towers col"));
        QTest::keyClick(command, Qt::Key_U, CommandKeys::control());
        QCOMPARE(command->text(), QString());
        QTest::keyClick(command, Qt::Key_Y, CommandKeys::control());
        QCOMPARE(command->text(), QString("Towers col"));
    }
    // ⌃R that finds nothing says so, beside the line.
    QTest::keyClick(m_view->commandLine(), Qt::Key_R, CommandKeys::control());
    QVERIFY2(said().contains("Towers col"), qPrintable(said()));
    QTest::keyClick(build.commandBar()->line(), Qt::Key_R, CommandKeys::control());
    QVERIFY2(build.commandBar()->message().contains("Towers col"), qPrintable(build.commandBar()->message()));
}

void TypeOrClick_Test::undoInTheEmptyLineIsTheShows()
{
    QLineEdit *command = m_view->commandLine();
    const quint32 gone = cue("1.0.2");
    QVERIFY(gone != ShowTree::invalidId());
    select({ "1.0.2" });
    type("delete cue");
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(command->text(), QString());
    QVERIFY2(m_doc->showTree()->cue(gone) == nullptr, qPrintable(said()));
    // Straight after it ran, with the cursor still in the line.
    QVERIFY(command->hasFocus());
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(m_doc->showTree()->cue(gone) != nullptr);
    QVERIFY2(said().startsWith("Undid: "), qPrintable(said()));
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(m_doc->showTree()->cue(gone) == nullptr);
    QVERIFY2(said().startsWith("Redid: "), qPrintable(said()));
    // Nothing left to redo: it says so.
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(said(), QString("Nothing to redo"));
    // A line half typed: only the typing.
    type("Towers col");
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(command->text(), QString());
    QVERIFY(m_doc->showTree()->cue(gone) == nullptr);
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(m_doc->showTree()->cue(gone) != nullptr);

    // A copy waiting for its y or n: that first, and the question stays.
    type("copy cue 1.0.3 to 1.0.2");
    QTest::keyClick(command, Qt::Key_Return);
    QVERIFY2(m_view->isCommandAsking(), qPrintable(said()));
    const QString question = said();
    const QString next = m_doc->showTree()->sharedUndoText();
    QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(m_view->isCommandAsking());
    QCOMPARE(said(), question);
    QCOMPARE(m_doc->showTree()->sharedUndoText(), next);
    QTest::keyClick(command, Qt::Key_Escape);

    // Build's line: the same history.
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    build.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&build));
    QLineEdit *line = build.commandBar()->line();
    line->setFocus();
    QVERIFY(m_doc->showTree()->removeCue(gone));
    QTest::keyClick(line, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(m_doc->showTree()->cue(gone) != nullptr);
    QVERIFY2(build.commandBar()->message().startsWith("Undid: "), qPrintable(build.commandBar()->message()));
    QTest::keyClick(line, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(m_doc->showTree()->cue(gone) == nullptr);
    QVERIFY2(build.commandBar()->message().startsWith("Redid: "), qPrintable(build.commandBar()->message()));
}

void TypeOrClick_Test::anUndoGoesBackToTheCueBefore()
{
    QLineEdit *command = m_view->commandLine();
    auto undoKey = [command]() { QTest::keyClick(command, Qt::Key_Z, Qt::ControlModifier); };
    auto undoTyped = [this, command]() {
        type("undo");
        QTest::keyClick(command, Qt::Key_Return);
    };
    auto undoButton = [this]() { m_view->slotUndo(); };
    const QList<std::function<void()>> ways = { undoKey, undoTyped, undoButton };
    for (const std::function<void()> &undo : ways)
    {
        // A copy is selected as it is made; undone, the one it was made from.
        select({ "1.0.4" });
        select({ "1.0.2" });
        type("copy to 1.0.9");
        QTest::keyClick(command, Qt::Key_Return);
        QVERIFY2(cue("1.0.9") != ShowTree::invalidId(), qPrintable(said()));
        QCOMPARE(m_view->currentCueId(), cue("1.0.9"));
        undo();
        QCOMPARE(cue("1.0.9"), ShowTree::invalidId());
        QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
        // So the line typed again, put right, has a cue to copy.
        type("copy to 1.0.8");
        QTest::keyClick(command, Qt::Key_Return);
        QVERIFY2(cue("1.0.8") != ShowTree::invalidId(), qPrintable(said()));
        undo();

        // A new layer: its cue.
        select({ "1.0.3" });
        type("Cyc colour Blue");
        QTest::keyClick(command, Qt::Key_Return);
        QCOMPARE(m_st->cue(cue("1.0.3"))->layers.count(), 1);
        undo();
        QCOMPARE(m_st->cue(cue("1.0.3"))->layers.count(), 0);
        QCOMPARE(m_view->currentCueId(), cue("1.0.3"));

        // A cue deleted with ⌫, which leaves none selected: back, and selected.
        select({ "1.0.5" });
        const quint32 deleted = cue("1.0.5");
        m_view->slotDelete();
        QVERIFY(m_st->cue(deleted) == nullptr);
        QCOMPARE(m_view->currentCueId(), ShowTree::invalidId());
        command->setFocus();
        command->setText(QString());
        undo();
        QVERIFY(m_st->cue(deleted) != nullptr);
        QCOMPARE(m_view->currentCueId(), deleted);
    }
    // Stopped after the copy: the undo moves the selection, the stage stays off.
    for (const std::function<void()> &undo : ways)
    {
        select({ "1.0.2" });
        type("copy to 1.0.9");
        QTest::keyClick(command, Qt::Key_Return);
        QCOMPARE(m_view->currentCueId(), cue("1.0.9"));
        QCOMPARE(m_st->previewedCue(), cue("1.0.9"));
        m_st->holdForStop();
        QVERIFY(m_st->stopHeld());
        undo();
        QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
        QVERIFY(m_st->stopHeld());
        // Nothing of the cue's comes on.
        for (const Function *f : m_doc->functions())
            QVERIFY2(!f->isRunning(), qPrintable(f->name()));
    }
    // Nothing was selected, by choice: nothing is.
    select({ "1.0.1" });
    type("name \"Preset\"");
    QTest::keyClick(command, Qt::Key_Return);
    m_view->tree()->setCurrentItem(nullptr);
    m_view->slotUndo();
    QCOMPARE(m_view->currentCueId(), ShowTree::invalidId());
}

/* "If I select a cue and press down arrow it won't move the highlighted
   selector; typing in the tree moves the cursor based on letters, but types in
   the line if I happen to be there": the owner, 2026-12-29. */
void TypeOrClick_Test::theTreeAndTheLineShareTheKeyboard()
{
    QLineEdit *command = m_view->commandLine();
    QTreeWidget *tree = m_view->tree();
    m_view->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_view));
    // Whoever has the keyboard, as the person's own key press goes.
    auto press = [](Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        QTest::keyClick(QApplication::focusWidget(), key, mods);
    };
    auto typed = [](const QString &text) {
        for (QChar c : text)
            QTest::keyClicks(QApplication::focusWidget(), QString(c));
    };
    KeyboardFrame *aroundTree = qobject_cast<KeyboardFrame *>(tree->parentWidget());
    KeyboardFrame *aroundLine = qobject_cast<KeyboardFrame *>(command->parentWidget()->parentWidget());
    QVERIFY(aroundTree != nullptr && aroundLine != nullptr);

    // From the tree: a command typed as it is, and run.
    select({ "1.0.2" });
    tree->setFocus();
    QVERIFY(aroundTree->hasKeyboard() && !aroundLine->hasKeyboard());
    typed("cue 1.0.4");
    QCOMPARE(command->text(), QString("cue 1.0.4"));
    QVERIFY(command->hasFocus());
    QVERIFY(!aroundTree->hasKeyboard() && aroundLine->hasKeyboard());
    press(Qt::Key_Return);
    QCOMPARE(m_view->currentCueId(), cue("1.0.4"));
    // The line has the keyboard: ↑ ↓ move the tree all the same.
    press(Qt::Key_Up);
    QCOMPARE(m_view->currentCueId(), cue("1.0.3"));
    QVERIFY(tree->currentItem()->isSelected());
    QVERIFY(command->hasFocus());
    // With a command half typed too: it runs on the cue gone to.
    typed("fade 7");
    press(Qt::Key_Down);
    QCOMPARE(m_view->currentCueId(), cue("1.0.4"));
    QCOMPARE(command->text(), QString("fade 7"));
    press(Qt::Key_Return);
    QCOMPARE(fadeIns({ "1.0.3", "1.0.4" }), QString("4 7"));
    // ⇧↑ in the line: the line that ran, as ⌥↑, and the selection stays.
    press(Qt::Key_Up, Qt::ShiftModifier);
    QCOMPARE(command->text(), QString("fade 7"));
    press(Qt::Key_Down, Qt::ShiftModifier);
    QCOMPARE(command->text(), QString());
    QCOMPARE(tree->selectedItems().count(), 1);
    // ⇧↓ in the tree: several, and a word acts on all of them.
    press(Qt::Key_Escape);
    QVERIFY(tree->hasFocus());
    press(Qt::Key_Down, Qt::ShiftModifier);
    QVERIFY(tree->hasFocus());
    QCOMPARE(tree->selectedItems().count(), 2);
    typed("fade 2");
    press(Qt::Key_Return);
    QCOMPARE(fadeIns({ "1.0.3", "1.0.4", "1.0.5" }), QString("4 2 2"));
    // ⌥↑: the line that ran, from the line and from the tree.
    press(Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(command->text(), QString("fade 2"));
    press(Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(command->text(), QString("fade 7"));
    command->clear();
    press(Qt::Key_Escape);
    QVERIFY(tree->hasFocus());
    press(Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(command->text(), QString("fade 2"));
    // ⌫ in an empty line is not the tree's: no cue goes.
    command->clear();
    const int cues = int(m_st->cueList(m_list)->cues.count());
    press(Qt::Key_Backspace);
    press(Qt::Key_Return);
    QCOMPARE(int(m_st->cueList(m_list)->cues.count()), cues);

    // A name being changed keeps its letters, and the tree its outline.
    select({ "1.0.1" });
    tree->setFocus();
    press(Qt::Key_F2);
    QLineEdit *editor = qobject_cast<QLineEdit *>(QApplication::focusWidget());
    QVERIFY(editor != nullptr && editor != command);
    typed("Preset");
    QVERIFY(editor->text().contains("Preset"));
    QVERIFY(aroundTree->hasKeyboard());
    QCOMPARE(command->text(), QString());
    press(Qt::Key_Return);
    QTRY_COMPARE(m_st->cue(cue("1.0.1"))->name, QString("Preset"));
    // Its own keys: / is the Library's filter, ⌘C copies the cue.
    tree->setFocus();
    press(Qt::Key_C, Qt::ControlModifier);
    QVERIFY(tree->hasFocus());
    QCOMPARE(command->text(), QString());
    typed("/");
    QCOMPARE(command->text(), QString());
    QVERIFY(!tree->hasFocus() && !command->hasFocus());

    // The Library's list: letters go in the line, ↑ ↓ are its own.
    QTreeWidget *library = find<QTreeWidget>("stLibrary");
    library->setFocus();
    library->setCurrentItem(library->topLevelItem(0));
    const quint32 selected = m_view->currentCueId();
    press(Qt::Key_Down);
    QVERIFY(library->currentItem() != library->topLevelItem(0));
    QCOMPARE(m_view->currentCueId(), selected);
    typed("Tow");
    QVERIFY(command->hasFocus());
    QCOMPARE(command->text(), QString("Tow"));
    command->clear();

    // For the eye (check-all.sh --shots): each in turn.
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        select({ "1.0.3" });
        tree->setFocus();
        QTest::qWait(50);
        QVERIFY(m_view->grab().save(dir + "/keyboard-tree.png"));
        typed("Cyc colour Blue");
        press(Qt::Key_Return);
        QTest::qWait(50);
        QVERIFY(m_view->grab().save(dir + "/keyboard-line.png"));
    }

    // In Operate a letter stays out of the line: it may be the key of a hit.
    command->clear();
    tree->setFocus();
    m_doc->setMode(Doc::Operate);
    typed("f");
    QVERIFY(tree->hasFocus());
    QCOMPARE(command->text(), QString());
    // : is there for who means it, and ↑ ↓ move the tree from there too.
    typed(":");
    QVERIFY(command->hasFocus());
    select({ "1.0.4" });
    press(Qt::Key_Down);
    QCOMPARE(m_view->currentCueId(), cue("1.0.5"));
    m_doc->setMode(Doc::Design);
}

void TypeOrClick_Test::leftInTheLineStaysInTheCue()
{
    QLineEdit *command = m_view->commandLine();
    QTreeWidget *tree = m_view->tree();
    m_view->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_view));
    select({ "1.0.2" });
    QTreeWidgetItem *row = tree->currentItem();
    QVERIFY(row->childCount() > 0);
    row->setExpanded(true);
    command->setFocus();
    // From a layer to its cue, which folds, and there it stays: its look too.
    QTest::keyClick(command, Qt::Key_Down);
    QCOMPARE(tree->currentItem()->parent(), row);
    QTest::keyClick(command, Qt::Key_Left);
    QCOMPARE(tree->currentItem(), row);
    QVERIFY(row->isExpanded());
    for (int i = 0; i < 3; ++i)
    {
        QTest::keyClick(command, Qt::Key_Left);
        QVERIFY(!row->isExpanded());
        QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
        QCOMPARE(m_st->previewedCue(), cue("1.0.2"));
    }
    QTest::keyClick(command, Qt::Key_Right);
    QVERIFY(row->isExpanded());
    // In the tree it goes on up, as in any tree.
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Left);
    QTest::keyClick(tree, Qt::Key_Left);
    QVERIFY(!row->isExpanded());
    QCOMPARE(tree->currentItem(), row->parent());
}

/* The next command went into the field: a cue called "Verse 1Towers colour Red". */
void TypeOrClick_Test::returnInAFieldGivesTheKeyboardBack()
{
    QLineEdit *command = m_view->commandLine();
    QTreeWidget *tree = m_view->tree();
    m_view->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_view));
    auto typed = [](const QString &text) {
        QTest::keyClicks(QApplication::focusWidget(), text);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
    };
    // + Cue, its name, and on.
    select({ "1.0.5" });
    find<QAbstractButton>("stNewCue")->click();
    const quint32 made = m_view->currentCueId();
    QVERIFY(made != cue("1.0.5"));
    QCOMPARE(QApplication::focusWidget(), find<QLineEdit>("stCueName"));
    typed("Verse 1");
    QCOMPARE(m_st->cue(made)->name, QString("Verse 1"));
    QCOMPARE(QApplication::focusWidget(), tree);
    typed("Towers colour Red");
    QCOMPARE(m_st->cue(made)->name, QString("Verse 1"));
    QCOMPARE(m_st->cue(made)->layers.count(), 1);

    // Its times, and those of several cues on their page.
    select({ "1.0.2" });
    enter("stCueFadeIn", "3");
    QCOMPARE(fadeIns({ "1.0.2" }), QString("3"));
    QCOMPARE(QApplication::focusWidget(), tree);
    typed("cue 1.0.4");
    QCOMPARE(fadeIns({ "1.0.2" }), QString("3"));
    QCOMPARE(m_view->currentCueId(), cue("1.0.4"));
    select({ "1.0.1", "1.0.2" });
    enter("stSeveralFadeIn", "1");
    QCOMPARE(QApplication::focusWidget(), tree);
    QCOMPARE(fadeIns({ "1.0.1", "1.0.2" }), QString("1 1"));
    QCOMPARE(tree->selectedItems().count(), 2);

    // A note: no part had it.
    select({ "1.0.2" });
    find<QWidget>("stCueNote")->setFocus();
    typed("Slowly");
    QCOMPARE(m_st->cue(cue("1.0.2"))->note, QString("Slowly"));
    QCOMPARE(QApplication::focusWidget(), tree);

    // Typed, dup leaves it in the line.
    const QString setting = ShowTreeView::duplicateSettingKey();
    const QVariant before = QSettings().value(setting);
    const auto back = qScopeGuard([&]() { QSettings().setValue(setting, before); });
    QSettings().setValue(setting, QStringLiteral("cue"));
    type("dup");
    QTest::keyClick(command, Qt::Key_Return);
    QVERIFY(m_view->currentCueId() != cue("1.0.2"));
    QCOMPARE(QApplication::focusWidget(), command);

    // In Operate a cue's number was its fade.
    m_doc->setMode(Doc::Operate);
    m_st->allowOperateEdits();
    select({ "1.0.4" });
    enter("stCueFadeIn", "2");
    QCOMPARE(QApplication::focusWidget(), tree);
    QTest::keyClicks(tree, "4");
    QCOMPARE(fadeIns({ "1.0.4" }), QString("2"));
    m_doc->setMode(Doc::Design);
}

/* Every field of every page, not only the ones it was seen on. */
void TypeOrClick_Test::returnInEveryField()
{
    QTreeWidget *tree = m_view->tree();
    m_view->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_view));
    QWidget *pages = find<QWidget>("stInspector");
    const quint32 id = cue("1.0.2"), layer = m_st->cue(id)->layers.first().id;
    const quint32 list = m_st->listOfCue(id)->id;
    int fields = 0;
    auto all = [&](const char *page) {
        QStringList names;
        for (QWidget *w : pages->findChildren<QWidget *>())
            if ((qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w)) && w->focusPolicy() != Qt::NoFocus
                && w->focusProxy() == nullptr && w->isVisible() && w->isEnabled() && !w->objectName().isEmpty())
                names << w->objectName();
        for (const QString &name : std::as_const(names))
        {
            QWidget *w = pages->findChild<QWidget *>(name);
            if (w == nullptr || !w->isVisible())
                continue;
            w->setFocus();
            QVERIFY2(w->hasFocus(), qPrintable(name));
            QTest::keyClick(w, Qt::Key_Return);
            QVERIFY2(tree->hasFocus(), qPrintable(QString("%1: %2").arg(page, name)));
            ++fields;
        }
    };
    select({ "1.0.2" });
    all("cue");
    select({ "1.0.1", "1.0.2" });
    all("cues");
    QVERIFY(m_view->selectNode(layer, id));
    all("layer");
    QVERIFY(m_st->setNumbering(m_st->productions().first().id, ShowTree::Numbering::ShowPartIteration));
    const QList<ShowTree::Section> songs = m_st->sections(list);
    QVERIFY(!songs.isEmpty() && m_view->selectSong(list, ShowTree::sectionId(songs.first())));
    all("song");
    QVERIFY(m_view->selectNode(list));
    all("list");
    QVERIFY(m_view->selectNode(m_st->productions().first().id));
    all("production");
    QVERIFY(fields > 6);
}

/* fade, undo and help moved it up to the cue, and the next look went on all of it. */
void TypeOrClick_Test::aLayerIsKept()
{
    const quint32 id = cue("1.0.2");
    const quint32 layer = m_st->cue(id)->layers.first().id;
    auto run = [this](const QString &line) {
        type(line);
        QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    };
    QVERIFY(m_view->selectNode(layer, id));
    for (const char *line : { "fade 2", "help fade", "undo", "redo", "block", "skip" })
    {
        run(line);
        QVERIFY2(m_view->currentId() == layer, line);
        QCOMPARE(m_view->currentCueId(), id);
    }
    QCOMPARE(fadeIns({ "1.0.2" }), QString("2"));
    run("dimmer 50");
    QVERIFY(m_st->cue(id)->look(ShowTree::KeyDimmer) == nullptr);
    QVERIFY(m_st->cue(id)->layer(layer)->look(ShowTree::KeyDimmer) != nullptr);
    QVERIFY2(said().startsWith("✓ dimmer 50") && !said().contains("whole cue"), qPrintable(said()));
    // Its cue by its number is its cue, and what is set there says so.
    run("cue 1.0.2");
    QCOMPARE(m_view->currentKind(), int(ShowTreeView::CueNode));
    run("dimmer 25");
    QVERIFY(m_st->cue(id)->look(ShowTree::KeyDimmer) != nullptr);
    QVERIFY2(said().startsWith("✓ dimmer 25 on the whole cue"), qPrintable(said()));
    // Gone, by an undo: the cue it was in.
    run("Cyc colour Blue");
    const quint32 cyc = m_view->currentId();
    QVERIFY(m_st->cue(id)->layer(cyc) != nullptr);
    run("undo");
    QCOMPARE(m_view->currentId(), id);
}

/* It stood in the line: clicks were for it, and the next command went on its end. */
void TypeOrClick_Test::aLineThatFailedIsNotInTheWay()
{
    QLineEdit *command = m_view->commandLine();
    QTreeWidget *tree = m_view->tree();
    CommandClicks *clicks = m_view->commandClicks();
    m_view->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_view));
    auto fails = [&](const QString &text) {
        type(text);
        QTest::keyClick(command, Qt::Key_Return);
        QCOMPARE(line(), text);
        QCOMPARE(command->selectedText(), text);
        QVERIFY(!clicks->isActive());
    };
    select({ "1.0.2" });
    // Typed over.
    fails("Towers dimmer");
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        QTest::qWait(50);
        QVERIFY(m_view->grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/command-line-refused.png"));
    }
    QTest::keyClicks(command, "fade 2");
    QCOMPARE(line(), QString("fade 2"));
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(fadeIns({ "1.0.2" }), QString("2"));
    // A click picks the cue, and a letter typed there begins a new line.
    fails("Towers dimmer");
    clickCue("1.0.4");
    QCOMPARE(m_view->currentCueId(), cue("1.0.4"));
    QVERIFY(tree->hasFocus());
    QTest::keyClicks(tree, "f");
    QVERIFY(command->hasFocus());
    QTest::keyClicks(command, "ade 3");
    QCOMPARE(line(), QString("fade 3"));
    // What didn't run can be had back.
    QTest::keyClick(command, Qt::Key_Up, Qt::ShiftModifier);
    QCOMPARE(line(), QString("Towers dimmer"));
    // Put right it is half typed again: a click goes in it.
    fails("Towers colour");
    QTest::keyClick(command, Qt::Key_End);
    QVERIFY(clicks->isActive());
    fails("Towers colour");
    QTest::keyClick(command, Qt::Key_End);
    QTest::keyClicks(command, " Red");
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(line(), QString());
    // Offered in its place, it runs with Enter, and is as easily left.
    type("Towers colur Red");
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(line(), QString("Towers colour Red"));
    QVERIFY(!clicks->isActive());
    clickCue("1.0.5");
    QCOMPARE(m_view->currentCueId(), cue("1.0.5"));
    QTest::keyClicks(tree, "u");
    QCOMPARE(line(), QString("u"));
}

void TypeOrClick_Test::norIsItInBuild()
{
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    QVERIFY(QTest::qWaitForWindowExposed(&build));
    QLineEdit *command = build.commandBar()->line();
    command->setFocus();
    QTest::keyClicks(command, "Towers dimmer");
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(command->selectedText(), QString("Towers dimmer"));
    QVERIFY(!build.commandBar()->clicks()->isActive());
    QTest::keyClicks(command, "u");
    QCOMPARE(command->text(), QString("u"));
}

void TypeOrClick_Test::buildsListAndItsLineShareTheKeyboard()
{
    for (const char *name : { "Wash", "Wash 2", "Wash 3" })
    {
        Scene *s = new Scene(m_doc);
        s->setName(name);
        m_doc->addFunction(s);
    }
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    build.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&build));
    QLineEdit *line = build.commandBar()->line();
    build.setSection(ProgrammingManager::ScenesSection);
    QTreeWidget *scenes = build.findChild<QTreeWidget *>("programmingOutline");
    QVERIFY(scenes->isVisible() && scenes->topLevelItemCount() > 1);
    scenes->setCurrentItem(scenes->topLevelItem(0));
    line->setFocus();
    QTest::keyClicks(line, "dimmer 40");
    QTest::keyClick(line, Qt::Key_Down);
    QVERIFY(scenes->currentItem() != scenes->topLevelItem(0));
    QCOMPARE(line->text(), QString("dimmer 40"));
    line->clear();
    // A letter in the scenes list goes in the line.
    scenes->setFocus();
    QTest::keyClicks(scenes, "T");
    QVERIFY(line->hasFocus());
    QCOMPARE(line->text(), QString("T"));
    // The palettes: ↑ ↓ are that list's then.
    line->clear();
    build.setSection(ProgrammingManager::PalettesSection);
    QTreeWidget *palettes = build.findChild<QTreeWidget *>("programmingPalettes");
    QVERIFY(palettes->isVisible());
    palettes->setCurrentItem(palettes->topLevelItem(0));
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Down);
    QVERIFY(palettes->currentItem() != palettes->topLevelItem(0));
}

/* "Clear in the cli should clear visible like it does in shell": the owner,
   2026-12-29. Not the show, nor the lines run before, nor what waits. */
void TypeOrClick_Test::clearEmptiesWhatTheLineShows()
{
    QLineEdit *command = m_view->commandLine();
    auto run = [&](const QString &line) {
        command->setText(line);
        QTest::keyClick(command, Qt::Key_Return);
    };
    select({ "1.0.3" });
    command->setFocus();
    run("fade 7");
    QVERIFY(!m_view->commandMessage().isEmpty());
    for (const char *word : { "clear", "CLS" })
    {
        run("help fade");
        QVERIFY(m_view->isHelpShown());
        run(word);
        QVERIFY(!m_view->isHelpShown());
        QCOMPARE(m_view->commandMessage(), QString());
        QCOMPARE(command->text(), QString());
        QCOMPARE(m_view->currentCueId(), cue("1.0.3"));
    }
    QCOMPARE(fadeIns({ "1.0.3" }), QString("7"));
    QCOMPARE(m_st->undoText(), QString("fade 7"));
    QTest::keyClick(command, Qt::Key_Up, Qt::AltModifier);
    QTest::keyClick(command, Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(command->text(), QString("help fade"));
    // An error, and ⌃L with a line half typed.
    const CommandKeys::Styles was = CommandKeys::styles();
    CommandKeys::setStyles(CommandKeys::Emacs);
    run("cue 99.99.99 thru");
    QVERIFY(!m_view->commandMessage().isEmpty());
    command->setText("fade");
    QTest::keyClick(command, Qt::Key_L, CommandKeys::control());
    QCOMPARE(m_view->commandMessage(), QString());
    QCOMPARE(command->text(), QString("fade"));

    // A copy that asks: what it asks stays, and is answered after.
    run("copy 1.0.3 to 1.0.2");
    const QString asks = m_view->commandMessage();
    QVERIFY2(asks.contains("Type y"), qPrintable(asks));
    QTest::keyClick(command, Qt::Key_L, CommandKeys::control());
    QCOMPARE(m_view->commandMessage(), asks);
    run("clear");
    QCOMPARE(m_view->commandMessage(), asks);
    run("n");
    QVERIFY(m_view->commandMessage() != asks);
    CommandKeys::setStyles(was);

    // Taking a look away is another line.
    run("Towers colour clear");
    QVERIFY(!m_view->commandMessage().isEmpty());

    // Build's line has it too.
    ProgrammingManager build(nullptr, m_doc);
    build.resize(1400, 900);
    build.show();
    QLineEdit *line = build.commandBar()->line();
    line->setText("help dimmer");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(build.commandBar()->isHelpShown());
    line->setText("clear");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(!build.commandBar()->isHelpShown());
    QCOMPARE(build.commandBar()->message(), QString());
    QCOMPARE(line->text(), QString());
}

void TypeOrClick_Test::viAndWhatEscIsForOnTheScreen()
{
    const auto back = qScopeGuard([]() { CommandKeys::setStyles(CommandKeys::defaultStyles()); });
    CommandKeys::setStyles(CommandKeys::Emacs | CommandKeys::Vi);
    QLineEdit *command = m_view->commandLine();
    QLabel *mode = find<QLabel>("commandKeysMode");
    QVERIFY(mode != nullptr && mode->isVisible());
    QVERIFY(m_view->findChildren<QLabel *>("commandKeysMode").count() >= 1);
    // Beside the line, not over it.
    QVERIFY(!mode->geometry().intersects(command->geometry()));
    const QString typing = mode->text();

    // To normal mode, change a word, run it.
    select({ "1.0.1" });
    type("cue 1.0.4");
    QTest::keyClick(command, Qt::Key_Escape);
    QVERIFY(command->hasFocus());
    QVERIFY(mode->text() != typing);
    QTest::keyClicks(command, "r2");
    QCOMPARE(command->text(), QString("cue 1.0.2"));
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(m_view->currentCueId(), cue("1.0.2"));
    QCOMPARE(mode->text(), typing);

    // "Did you mean": Esc puts back what was typed, as it says.
    type("Towrs dimmer 40");
    QTest::keyClick(command, Qt::Key_Return);
    QVERIFY2(said().contains("Did you mean"), qPrintable(said()));
    QCOMPARE(command->text(), QString("Towers dimmer 40"));
    QTest::keyClick(command, Qt::Key_Escape);
    QCOMPARE(command->text(), QString("Towrs dimmer 40"));
    QCOMPARE(mode->text(), typing);

    // A copy that asks first: Esc is a no.
    type("copy cue 1.0.3 to 1.0.2");
    QTest::keyClick(command, Qt::Key_Return);
    QVERIFY2(m_view->isCommandAsking(), qPrintable(said()));
    QTest::keyClick(command, Qt::Key_Escape);
    QVERIFY(!m_view->isCommandAsking());

    // A cue clicked goes in a line in normal mode too, and typing goes on.
    type("skip ");
    QTest::keyClick(command, Qt::Key_Escape);
    clickCue("1.0.5");
    QCOMPARE(line(), QString("skip 1.0.5 "));
    QCOMPARE(mode->text(), typing);

    // Nothing else to do with it: normal mode, then the tree.
    QTest::keyClick(command, Qt::Key_Escape);
    QVERIFY(command->hasFocus());
    QTest::keyClick(command, Qt::Key_Escape);
    QVERIFY(m_view->tree()->hasFocus());
    // For the eye (check-all.sh --shots).
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        type("cue 1.0.5 thru 1.0.8 Towers colour Blue");
        QTest::keyClick(command, Qt::Key_Escape);
        QTest::keyClicks(command, "0W");
        QTest::qWait(50);
        QVERIFY(m_view->grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/command-line-vi.png"));
    }
}

QTEST_MAIN(TypeOrClick_Test)
