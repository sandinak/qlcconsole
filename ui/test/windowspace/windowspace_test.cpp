/*
  Q Light Controller Plus - Test Unit
  windowspace_test.cpp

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

/* A dialog opened from a dialog stays above it (2026-12-23: Channel
   Behaviour covered the modifier window it was waiting for). Off screen the
   rule is checked: which dialog opens over which. The order on the screen
   needs macOS's window server: CI runs this with QLC_TEST_REAL_SCREEN=1
   QT_QPA_PLATFORM=cocoa. */

#include <QtTest>
#include <QApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QStyleOptionToolButton>
#include <QMenu>
#include <QTimer>
#include <functional>

#include "apputil.h"
#include "doc.h"
#include "moveinblackbutton.h"
#include "windowspace.h"
#include "windowspace_test.h"

namespace
{
/** exec()s @p dlg, runs @p check once it is up and settled, closes it. */
void during(QDialog &dlg, const std::function<void()> &check)
{
    QTimer::singleShot(300, &dlg, [&]() {
        check();
        dlg.reject();
    });
    dlg.exec();
}
} // namespace

void WindowSpace_Test::aDialogOverADialogIsTiedToIt()
{
    WindowSpace::install();
    QWidget main;
    main.show();
    QDialog first(&main);
    const int before = WindowSpace::tiedCount();
    int one = -1, two = -1, orphan = -1;
    QWidget *under = nullptr, *underOrphan = nullptr;
    during(first, [&]() {
        one = WindowSpace::tiedCount() - before;        // over the main window: left alone
        QDialog second(&first);
        second.setModal(true);
        under = WindowSpace::opensOver(&second);
        QDialog tool(&first);
        QVERIFY(WindowSpace::opensOver(&tool) == nullptr);      // not modal
        QMenu menu(&first);
        QVERIFY(WindowSpace::opensOver(&menu) == nullptr);      // a popup
        during(second, [&]() { two = WindowSpace::tiedCount() - before; });

        // Opened with no parent, or the main window's: still over the one that waits.
        QDialog lone;
        lone.setModal(true);
        underOrphan = WindowSpace::opensOver(&lone);
        during(lone, [&]() { orphan = WindowSpace::tiedCount() - before; });
    });
    QCOMPARE(one, 0);
    QCOMPARE(under, static_cast<QWidget *>(&first));
    QCOMPARE(two, 1);
    QCOMPARE(underOrphan, static_cast<QWidget *>(&first));
    QCOMPARE(orphan, 2);
}

void WindowSpace_Test::aWaitingDialogNeverCoversTheOneItOpened()
{
    if (QGuiApplication::platformName() != QLatin1String("cocoa"))
        QSKIP("needs macOS's window server (QLC_TEST_REAL_SCREEN=1 QT_QPA_PLATFORM=cocoa)");
    WindowSpace::install();

    // What macOS does with two dialogs that aren't tied: the last raised wins.
    QDialog a, b;
    a.resize(300, 200);
    b.resize(300, 200);
    a.show();
    b.show();
    QTest::qWait(300);
    b.raise();
    QTRY_VERIFY(WindowSpace::isAbove(&b, &a));
    a.raise();
    QTRY_VERIFY(WindowSpace::isAbove(&a, &b));
    a.hide();
    b.hide();

    QWidget main;
    main.resize(700, 500);
    main.show();
    QDialog first(&main);
    first.resize(500, 400);
    bool shown = false, kept = false, keptOrphan = false, again = false, gone = false;
    during(first, [&]() {
        QDialog second(&first);
        second.resize(300, 200);
        during(second, [&]() {
            shown = WindowSpace::isAbove(&second, &first);
            first.raise();                              // what put it on top
            QTest::qWait(200);
            kept = WindowSpace::isAbove(&second, &first);
        });
        gone = !second.isVisible() && first.isVisible();
        during(second, [&]() {                          // shown a second time
            first.raise();
            QTest::qWait(200);
            again = WindowSpace::isAbove(&second, &first);
        });
        QDialog lone;
        lone.resize(300, 200);
        during(lone, [&]() {
            first.raise();
            QTest::qWait(200);
            keptOrphan = WindowSpace::isAbove(&lone, &first);
        });
    });
    QVERIFY(shown);
    QVERIFY2(kept, "the waiting dialog covered the one it opened");
    QVERIFY(gone);
    QVERIFY(again);
    QVERIFY(keptOrphan);
}

/* Lit, MIB read "MIE" on his Mac: the arrow was drawn over the B
   (2026-12-25). Only macOS's own style draws it so, hence here. The letters'
   ink is what changes when the text is taken away. */
void WindowSpace_Test::theMibArrowStaysOffItsLetters()
{
    AppUtil::installAppStyle();
    Doc doc(nullptr);
    QWidget top;
    QHBoxLayout *row = new QHBoxLayout(&top);
    MoveInBlackButton *mib = new MoveInBlackButton(&doc, &top);
    row->addWidget(mib);
    row->addStretch(1);
    top.resize(240, 60);
    top.show();
    QVERIFY(QTest::qWaitForWindowExposed(&top));
    const QString text = mib->text();
    mib->setFixedSize(mib->size());         // the same button without its letters
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");

    for (bool lit : { false, true })
    {
        mib->setText(text);
        mib->setChecked(lit);
        QCOMPARE(mib->isChecked(), lit);
        mib->setText(text);
        QTest::qWait(300);
        const QPixmap shown = mib->grab();
        if (!shots.isEmpty())
            QVERIFY(shown.save(QStringLiteral("%1/mib-%2.png").arg(shots, lit ? "lit" : "unlit")));
        const QImage with = shown.toImage().convertToFormat(QImage::Format_ARGB32);
        mib->setText(QString());
        const QImage without = mib->grab().toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(with.size(), without.size());
        int left = with.width(), right = -1;
        for (int x = 0; x < with.width(); ++x)
            for (int y = 0; y < with.height(); ++y)
                if (qAbs(qGray(with.pixel(x, y)) - qGray(without.pixel(x, y))) > 40)
                {
                    left = qMin(left, x);
                    right = qMax(right, x);
                }
        const qreal ink = (right - left + 1) / with.devicePixelRatio();
        const int whole = mib->fontMetrics().tightBoundingRect(text).width();
        QStyleOptionToolButton opt;
        opt.initFrom(mib);
        opt.subControls = QStyle::SC_ToolButton | QStyle::SC_ToolButtonMenu;
        opt.features = QStyleOptionToolButton::MenuButtonPopup | QStyleOptionToolButton::HasMenu;
        const QRect arrow = mib->style()->subControlRect(QStyle::CC_ToolButton, &opt,
                                                         QStyle::SC_ToolButtonMenu, mib);
        const QString how = QStringLiteral("%1: ink %2 of %3 px, ends at %4, the arrow from %5, %6 wide")
                                .arg(lit ? "lit" : "unlit").arg(ink).arg(whole)
                                .arg(right / with.devicePixelRatio()).arg(arrow.left()).arg(mib->width());
        qInfo().noquote() << how;
        QVERIFY2(ink >= whole - 3, qPrintable(how));                                // no letter covered
        QVERIFY2(right / with.devicePixelRatio() <= arrow.left() + 1, qPrintable(how));
    }
}

QTEST_MAIN(WindowSpace_Test)
