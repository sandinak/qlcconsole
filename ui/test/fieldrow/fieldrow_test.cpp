/*
  Q Light Controller Plus
  fieldrow_test.cpp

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

#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QtTest>

#include "fieldrow_test.h"
#include "statecolours.h"
#include "showlevel.h"
#include "fieldrow.h"
#include "app.h"

namespace
{
/* A row on a page of its own, as the cue page has them, @p width wide. */
struct Page
{
    explicit Page(int width = 900)
        : row(new FieldRow(&page))
    {
        QFormLayout *form = new QFormLayout(&page);
        form->setContentsMargins(0, 0, 0, 0);
        form->addRow(row);
        form->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));
        page.resize(width, 400);
        page.show();
    }
    void setWidth(int width)
    {
        page.resize(width, 400);
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    QWidget page;
    FieldRow *row;
};

/* A name and its field, as one piece. */
QRect pieceOf(const FieldRow *row, const QWidget *field)
{
    const QLabel *name = row->labelOf(field);
    return name == nullptr ? field->geometry() : name->geometry().united(field->geometry());
}

int lineCount(const FieldRow *row)
{
    int lines = 0, bottom = -1;
    for (const QWidget *f : row->fields())
        if (f->isVisibleTo(row) && pieceOf(row, f).top() > bottom)
        {
            ++lines;
            bottom = pieceOf(row, f).bottom();
        }
    return lines;
}
}

void FieldRow_Test::init()
{
    ShowLevel::instance()->setClassic(false);
    StateColours::setTheme(App::ThemeDefault);
}

void FieldRow_Test::cleanup()
{
    ShowLevel::instance()->setClassic(false);
    StateColours::setTheme(App::ThemeDefault);
    QApplication::setPalette(QPalette());
}

/* One line where they fit, more where they don't: at every width a field is
   whole, by its name, inside the row, over no other, and in the order they
   were added; the row is as tall as its lines. */
void FieldRow_Test::fieldsWrapWholeAndInOrder()
{
    Page p;
    QList<QWidget *> fields;
    for (const char *name : { "In", "Out", "Curve", "Next cue plays on" })
    {
        QComboBox *box = new QComboBox();
        box->addItems({ "GO", QString("%1, and a longer choice").arg(name) });
        p.row->add(name, box);
        fields << box;
    }
    QCOMPARE(p.row->fields(), fields);
    p.setWidth(900);        // the new fields are shown, then measured
    const int natural = p.row->naturalWidth();
    p.setWidth(natural);
    QCOMPARE(lineCount(p.row), 1);
    const int oneLine = p.row->height();
    p.setWidth(natural - 1);
    QCOMPARE(lineCount(p.row), 2);
    QVERIFY(p.row->height() >= 2 * oneLine);

    const int least = p.row->minimumSizeHint().width();
    QVERIFY(least < natural / 2);
    int lines = 0;
    for (int w = natural + 60; w >= least; w -= 7)
    {
        p.setWidth(w);
        const QString at = QString("%1 wide: ").arg(w);
        QRect last;
        for (const QWidget *f : std::as_const(fields))
        {
            const QRect piece = pieceOf(p.row, f);
            const QLabel *name = p.row->labelOf(f);
            QVERIFY2(p.row->rect().contains(piece), qPrintable(at + name->text() + " runs out of the row"));
            QVERIFY2(f->width() >= f->minimumSizeHint().width(), qPrintable(at + name->text() + " is squeezed"));
            QVERIFY2(name->width() >= name->sizeHint().width(), qPrintable(at + name->text() + " is cut"));
            QVERIFY2(name->x() + name->width() <= f->x()
                     && qAbs(name->geometry().center().y() - f->geometry().center().y()) <= 1,
                     qPrintable(at + name->text() + " is not by its field"));
            QVERIFY2(last.isNull() || piece.top() > last.bottom() || piece.left() > last.right(),
                     qPrintable(at + name->text() + " is out of order"));
            last = piece;
        }
        QCOMPARE(p.row->height(), p.row->heightForWidth(p.row->width()));
        QVERIFY(lineCount(p.row) >= lines);     // narrower: never fewer lines
        lines = lineCount(p.row);
    }
    QCOMPARE(lines, int(fields.count()));
}

void FieldRow_Test::aHiddenFieldLeavesNoGap()
{
    Page p;
    QPushButton *a = new QPushButton("A"), *b = new QPushButton("B"), *c = new QPushButton("C");
    p.row->add("First", a);
    p.row->add("Second", b);
    p.row->add("Third", c);
    p.setWidth(900);
    const int second = pieceOf(p.row, b).left(), third = pieceOf(p.row, c).left();
    QVERIFY(second < third);
    p.row->setFieldShown(b, false);
    p.setWidth(901);
    QVERIFY(!p.row->labelOf(b)->isVisibleTo(p.row));        // its name goes with it
    QCOMPARE(pieceOf(p.row, c).left(), second);
    QVERIFY(p.row->anyShown());
    p.row->setFieldShown(a, false);
    p.row->setFieldShown(c, false);
    QVERIFY(!p.row->anyShown());
    p.row->setFieldShown(b, true);
    p.setWidth(900);
    QVERIFY(p.row->anyShown());
    QCOMPARE(pieceOf(p.row, b).left(), 0);
}

void FieldRow_Test::oneGrowsAndOneTakesALine()
{
    Page p;
    QLineEdit *number = new QLineEdit(), *name = new QLineEdit();
    number->setFixedWidth(80);
    QPushButton *colour = new QPushButton("Colour");
    QLabel *words = new QLabel("Sub GO: fires nothing here");
    p.row->add("Number", number);
    p.row->add("Name", name, FieldRow::Grow);
    p.row->add("Text colour", colour);
    p.row->add("Sub GO", words, FieldRow::Line);
    p.setWidth(900);
    QCOMPARE(number->width(), 80);
    // The name has what is left: the button ends at the row's right edge.
    QCOMPARE(colour->geometry().right(), p.row->rect().right());
    QCOMPARE(pieceOf(p.row, words).left(), 0);
    QCOMPARE(words->geometry().right(), p.row->rect().right());
    QVERIFY(words->y() > colour->geometry().bottom());
    const int was = name->width();
    p.setWidth(1000);
    QCOMPARE(name->width(), was + 100);
}

/* A sentence that wraps is as tall as its lines at every width (the owner's
   Hit 4, 2026-12-23: When and Sub GO lost their top and bottom). */
void FieldRow_Test::aSentenceIsNeverCutOff()
{
    Page p;
    QLabel *words = new QLabel("Fires while 1.0.2 Verse is current. Drag it to another place in the tree to "
                               "change when, or hold the Option key to copy it there instead.");
    words->setWordWrap(true);
    p.row->add("When", words, FieldRow::Line);
    for (int w : { 1200, 700, 420, 300, 900 })
    {
        p.setWidth(w);
        QVERIFY2(words->height() >= words->heightForWidth(words->width()),
                 qPrintable(QString("%1 wide: %2 px for %3").arg(w).arg(words->height())
                                .arg(words->heightForWidth(words->width()))));
        QVERIFY(p.row->rect().contains(words->geometry()));
    }
}

void FieldRow_Test::rightToLeftIsMirrored()
{
    Page p;
    p.page.setLayoutDirection(Qt::RightToLeft);
    QPushButton *a = new QPushButton("A"), *b = new QPushButton("B");
    p.row->add("First", a);
    p.row->add("Second", b);
    p.setWidth(600);
    QCOMPARE(p.row->labelOf(a)->geometry().right(), p.row->rect().right());
    QVERIFY(a->geometry().right() < p.row->labelOf(a)->x());
    QVERIFY(pieceOf(p.row, b).right() < pieceOf(p.row, a).left());
}

void FieldRow_Test::aNameSaysWhatItsFieldSays()
{
    Page p;
    QDoubleSpinBox *box = new QDoubleSpinBox();
    box->setToolTip("How long the lights take");
    FieldLabel *name = p.row->add("In", box);
    QCOMPARE(name->toolTip(), QString("How long the lights take"));
    QCOMPARE(name->buddy(), box);
    box->setToolTip("Blocked: Operate is on");
    QCOMPARE(name->toolTip(), QString("Blocked: Operate is on"));
    QVERIFY(p.row->add(QString(), new QPushButton("Rename…")) == nullptr);
}

void FieldRow_Test::aSetFieldWearsADot()
{
    FieldLabel name("Curve");
    name.setChanged(true, "Set on this cue");
    QCOMPARE(name.text(), QString("Curve ●"));
    QCOMPARE(name.name(), QString("Curve"));
    QVERIFY(name.toolTip().contains("Set on this cue"));
    name.setAdvanced("how the fades get there");
    QCOMPARE(name.text(), QString("Curve ●"));
    QVERIFY(name.toolTip().startsWith("Advanced: how the fades get there"));
    QVERIFY(name.toolTip().contains("Set on this cue"));
    name.setChanged(false);
    QCOMPARE(name.text(), QString("Curve"));
    QVERIFY(!name.toolTip().contains("Set on this cue"));
}

/* The row's name reads on the same line as its first field, on one line or on
   three: 5 px low beside two, it looked like the name of something else. */
void FieldRow_Test::theHeadingIsLevelWithTheFirstLine()
{
    QWidget page;
    QFormLayout *form = new QFormLayout(&page);
    FieldRow *row = new FieldRow(&page);
    FieldLabel *heading = FieldLabel::heading("Fades", &page);
    row->setHeading(heading);
    form->addRow(heading, row);
    form->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));
    QLabel *link = new QLabel("a link");
    FieldLabel *first = row->add("Controls here", link);
    QComboBox *box = new QComboBox();
    box->addItem("Straight");
    row->add("Curve", box);
    row->add("Out", new QDoubleSpinBox());
    page.show();
    QSet<int> lines;
    for (int width : { 700, 330, 220, 700 })
    {
        page.resize(width, 300);
        for (int i = 0; i < 4; ++i)
            QCoreApplication::processEvents();
        lines << lineCount(row);
        const int name = first->mapTo(&page, first->rect().center()).y();
        const int said = heading->mapTo(&page, heading->contentsRect().topLeft()).y()
                         + heading->fontMetrics().height() / 2;
        QVERIFY2(qAbs(name - said) <= 1, qPrintable(QString("%1 px: the heading at %2, its first field at %3")
                                                        .arg(width).arg(said).arg(name)));
    }
    QVERIFY(lines.count() >= 2);
}

/* Teal, by the theme, in the page's name only -- also after the theme changes
   while the page is up, in either order the app does it (the window's
   stylesheet set again put the last theme's colour back: dark teal on a dark
   page, 2026-12-27). */
void FieldRow_Test::anAdvancedNameIsTealInEveryTheme()
{
    Page p;
    QComboBox *box = new QComboBox();
    box->addItem("Straight");
    FieldLabel *plain = p.row->add("In", new QLineEdit());
    FieldLabel *name = p.row->add("Curve", box);
    name->setAdvanced("how the fades get there");
    QCOMPARE(name->accessibleName(), QString("Curve, Advanced"));
    const QPalette base = QApplication::palette();
    for (int theme : { int(App::ThemeVSCodeDark), int(App::ThemeDefault), int(App::ThemeRedShift),
                       int(App::ThemeTan), int(App::ThemeBlue), int(App::ThemeVSCodeDark) })
    {
        const QPalette pal = App::themePalette(theme, base);
        QApplication::setPalette(pal);
        StateColours::setTheme(theme);
        p.page.setStyleSheet(QString("QWidget#none%1 { margin: 0; }").arg(theme));
        p.setWidth(600 + theme);
        const QColor teal = StateColours::text(StateColours::Advanced);
        QCOMPARE(name->palette().color(QPalette::WindowText).name(), teal.name());
        // Greyed, it is nearer the page: it was as bright as a live one.
        const QColor page = pal.color(QPalette::Window), off = name->palette().color(QPalette::Disabled, QPalette::WindowText);
        QVERIFY2(qAbs(off.lightness() - page.lightness()) < qAbs(teal.lightness() - page.lightness()) - 10,
                 qPrintable(QString("theme %1: greyed %2, live %3").arg(theme).arg(off.name(), teal.name())));
        // Told apart from the names beside it: Red Shift's first one was a
        // shade of its own text and nobody would have seen it.
        const QColor beside = plain->palette().color(QPalette::WindowText);
        const int apart = qMax(qAbs(beside.red() - teal.red()),
                               qMax(qAbs(beside.green() - teal.green()), qAbs(beside.blue() - teal.blue())));
        QVERIFY2(apart >= 40, qPrintable(QString("theme %1: %2 beside %3").arg(theme).arg(teal.name(), beside.name())));
        QVERIFY(box->palette().color(QPalette::Text) != teal);
    }
}

/* Classic QLC+ has no levels, so nothing to say. */
void FieldRow_Test::anAdvancedNameIsPlainInClassic()
{
    FieldLabel name("Curve"), plain("In");
    name.setAdvanced("how the fades get there");
    const QColor teal = StateColours::text(StateColours::Advanced);
    QCOMPARE(name.palette().color(QPalette::WindowText).name(), teal.name());
    ShowLevel::instance()->setClassic(true);
    QCOMPARE(name.palette().color(QPalette::WindowText).name(), plain.palette().color(QPalette::WindowText).name());
    ShowLevel::instance()->setClassic(false);
    QCOMPARE(name.palette().color(QPalette::WindowText).name(), teal.name());
}

void FieldRow_Test::aListIsAsWideAsItsLongestItem()
{
    Page p;
    QComboBox *box = new QComboBox();
    FieldRow::sizeToItems(box, 6, 300);
    p.row->add("Blocking", box);
    box->addItem("Default");
    p.setWidth(900);
    const int small = box->width();
    box->addItem("Apron number, full");
    p.setWidth(901);
    QVERIFY(box->width() > small);
    QVERIFY(box->width() >= box->fontMetrics().horizontalAdvance("Apron number, full"));
    box->addItem(QString(200, QLatin1Char('m')));
    p.setWidth(900);
    QVERIFY(box->width() <= 300);
    // A row too narrow for it: smaller, and still there to read.
    p.setWidth(p.row->minimumSizeHint().width());
    QVERIFY(p.row->rect().contains(box->geometry()));
    QVERIFY(box->width() >= box->fontMetrics().horizontalAdvance("mmm"));
}

QTEST_MAIN(FieldRow_Test)
