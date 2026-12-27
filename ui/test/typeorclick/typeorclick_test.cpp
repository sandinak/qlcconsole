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
#include <QTreeWidget>
#include <QPushButton>
#include <QTextDocument>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QtTest>

#include "showtreecontroller.h"
#include "severalcuespage.h"
#include "fixturegroup.h"
#include "showtreeview.h"
#include "qlcpalette.h"
#include "showlevel.h"
#include "fixture.h"
#include "doc.h"

#include "typeorclick_test.h"

using namespace ShowTree;

void TypeOrClick_Test::init()
{
    ShowLevel::instance()->resetForShow();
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
    group("Cyc", 8);
    auto palette = [this](QLCPalette::PaletteType type, const QString &name, const QVariant &value) {
        QLCPalette *p = new QLCPalette(type, m_doc);
        p->setName(name);
        p->setValue(value);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 blue = palette(QLCPalette::Color, "Blue", QLCPalette::colorToString(QColor("#0000ff"), QColor(Qt::black)));
    palette(QLCPalette::Color, "Red", QLCPalette::colorToString(QColor("#ff0000"), QColor(Qt::black)));
    palette(QLCPalette::Dimmer, "Half", 128);

    m_st = m_doc->showTree();
    m_list = m_st->addCueList(m_st->addProduction("Show"), "01-Opener", ListMode::Tracking);
    for (const char *n : { "1.0.1", "1.0.2", "1.0.3", "1.0.4", "1.0.5" })
        m_st->addCueNumbered(m_list, n, QString());
    Target towers;
    towers.groups << m_towers;
    m_st->setTargetLook(cue("1.0.2"), towers, m_st->lookForPalette(blue));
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
    for (const char *n : { "1.0.2", "1.0.3", "1.0.4" })
    {
        const Cue *c = m_st->cue(cue(n));
        QCOMPARE(c->layers.count(), 1);
        const Look *look = c->layers.first().look(KeyColour);
        QVERIFY(look != nullptr && look->palettes.count() == 1);
        QCOMPARE(m_doc->palette(look->palettes.first())->name(), QString("Red"));
    }
    // Still there to set the next one, and no Shutter: a strobe is an effect.
    QVERIFY(m_page->isVisible());
    QCOMPARE(find<QComboBox>("stSeveralPalette")->currentText(), QString("Red"));
    QCOMPARE(find<QComboBox>("stSeveralAttribute")->findText(keyLabel(KeyShutter)), -1);
    choose("stSeveralPalette", "None (off here)");
    set->click();
    QCOMPARE(m_view->typedLine(), QString("cue 1.0.2 thru 1.0.4 Towers colour none"));
    QVERIFY(m_st->cue(cue("1.0.3"))->layers.first().look(KeyColour)->none);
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
    QTRY_COMPARE(said(), QString("Or type: skip 1.0.2 thru 1.0.4"));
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

void TypeOrClick_Test::nothingWithTheCommandLineHidden()
{
    QWidget *bar = m_view->commandLine()->parentWidget();
    bar->hide();
    QVERIFY(!m_view->isCommandLineVisible());
    m_st->setCuesSkipped({ cue("1.0.4") }, true);
    QCoreApplication::processEvents();
    QCOMPARE(m_view->typedLine(), QString());
}

QTEST_MAIN(TypeOrClick_Test)
