/*
  Q Light Controller Plus
  footericons_test.cpp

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
#include <QElapsedTimer>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QDir>
#include <QPointer>
#include <QScreen>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private
#include "doc.h"
#include "scene.h"
#include "mastertimer.h"
#include "loadbreakdown.h"
#include "footericons.h"
#include "fixture.h"
#include <QPushButton>
#include <QLabel>
#include "footershots_test.h"

namespace
{
void settle(int ms)
{
    QElapsedTimer t;
    t.start();
    do
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    while (t.elapsed() < ms);
}
}

void FooterShots_Test::theFooterAtThreeSizesInDesignAndOperate()
{
    App app;
    app.init();
    app.doc()->setModified();       // the Unsaved chip, as a working show has
    app.show();
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        QDir().mkpath(dir);
    for (const Doc::Mode mode : { Doc::Design, Doc::Operate })
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            app.doc()->setMode(mode);
            app.resize(sz);
            settle(250);
            QStatusBar *sb = app.statusBar();
            QVERIFY(sb->isVisible());
            QVERIFY(sb->width() > 0 && sb->height() > 0);
            if (!dir.isEmpty())
            {
                const QString tag = QStringLiteral("%1-%2x%3").arg(mode == Doc::Design ? "design" : "operate")
                                        .arg(sz.width()).arg(sz.height());
                QVERIFY(sb->grab().save(QStringLiteral("%1/footer-%2.png").arg(dir, tag)));
                QVERIFY(app.grab().save(QStringLiteral("%1/window-%2.png").arg(dir, tag)));
            }
        }
    app.doc()->setMode(Doc::Design);
    app.doc()->resetModified();
}

static LoadBreakdown *visiblePopup(App &app)
{
    for (LoadBreakdown *p : app.findChildren<LoadBreakdown *>(QStringLiteral("loadBreakdown")))
        if (p->isVisible())
            return p;
    return nullptr;
}

void FooterShots_Test::theLoadChipListsTheHeaviestFunctions()
{
    App app;
    app.init();
    app.setFooterChipShown(App::FooterLoad, true);
    app.show();
    app.resize(1440, 900);
    settle(200);
    MasterTimer *mt = app.doc()->masterTimer();
    QVERIFY(!mt->functionCostProbe());          // closed: nothing measured

    Fixture *fx = new Fixture(app.doc());
    fx->setName(QStringLiteral("Dimmer"));
    fx->setChannels(1);
    QVERIFY(app.doc()->addFixture(fx));
    Scene *scene = new Scene(app.doc());
    scene->setValue(fx->id(), 0, 255);      // an empty scene stops itself at once
    scene->setName(QStringLiteral("01-01.01-Wash"));
    QVERIFY(app.doc()->addFunction(scene));
    scene->start(mt, FunctionParent::master());
    settle(150);

    QLabel *chip = app.findChild<QLabel *>(QStringLiteral("footerLoad"));
    QVERIFY(chip != nullptr);
    QVERIFY(chip->cursor().shape() == Qt::PointingHandCursor);
    QTest::mouseClick(chip, Qt::LeftButton);
    LoadBreakdown *pop = visiblePopup(app);
    QVERIFY(pop != nullptr);
    QVERIFY(pop->isVisible());
    QVERIFY(mt->functionCostProbe());           // measuring while open

    QPushButton *row = nullptr;
    for (int i = 0; i < 40 && row == nullptr; i++)
    {
        settle(60);
        pop->refresh();
        row = pop->findChild<QPushButton *>(QStringLiteral("loadRow"));
    }
    QVERIFY2(row != nullptr, "the running scene is listed");
    QCOMPARE(row->property("functionId").toUInt(), scene->id());
    QVERIFY(row->text().contains(QStringLiteral("01-01.01-Wash")));
    QVERIFY(row->text().contains(QStringLiteral("ms")));
    QVERIFY(row->isVisible());                  // laid out, not left hidden
    QVERIFY(pop->height() >= row->height() * 2); // the popup holds its head and the row
    /* "it's awfully wide.. when clicking on it .. the details go off screen"
       (his show, 2026-12-17): as narrow as a row, a long name ends in "…"
       (whole in its tooltip), and once listed the popup is still over the
       chip and on the screen -- it grew from where "Measuring…" put it. */
    const QString longName = QStringLiteral("01-01.02-Step bars chase up the stairs and back, every pixel");
    scene->setName(longName);
    QPointer<QPushButton> longRow;
    for (int i = 0; i < 40 && (longRow.isNull() || longRow->toolTip() != longName); i++)
    {
        settle(60);
        pop->refresh();
        longRow = pop->findChild<QPushButton *>(QStringLiteral("loadRow"));
    }
    QVERIFY2(!longRow.isNull(), "the renamed scene is listed");
    QVERIFY2(pop->width() <= QFontMetrics(pop->font()).horizontalAdvance(QString(50, QLatin1Char('x'))),
             qPrintable(QString("the list is %1 px wide").arg(pop->width())));
    QVERIFY2(longRow->text().contains(QChar(0x2026)), qPrintable(longRow->text()));
    QCOMPARE(longRow->toolTip(), longName);
    QVERIFY(longRow->width() <= pop->contentsRect().width());
    {
        const QRect scr = chip->screen()->availableGeometry();
        QVERIFY2(scr.contains(pop->frameGeometry()),
                 qPrintable(QString("popup at %1,%2 %3x%4 is off the screen %5x%6")
                            .arg(pop->x()).arg(pop->y()).arg(pop->width()).arg(pop->height())
                            .arg(scr.width()).arg(scr.height())));
        const QPoint chipTop = chip->mapToGlobal(QPoint(0, 0));
        if (chipTop.y() - pop->height() - 4 >= scr.top())
            QVERIFY2(pop->geometry().bottom() < chipTop.y(), "the list covers the chip it came from");
    }
    scene->setName(QStringLiteral("01-01.01-Wash"));
    row = nullptr;
    for (int i = 0; i < 40 && (row == nullptr || !row->text().contains(QStringLiteral("01-01.01-Wash"))); i++)
    {
        settle(60);
        pop->refresh();
        row = pop->findChild<QPushButton *>(QStringLiteral("loadRow"));
    }
    QVERIFY(row != nullptr);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        QVERIFY(pop->grab().save(QStringLiteral("%1/loadchip-list.png").arg(dir)));
        pop->hide();                            // the window at each size, the popup over its chip
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            app.resize(sz);
            settle(250);
            settle(300);                        // a click straight after a close is that click's release
            QTest::mouseClick(chip, Qt::LeftButton);
            LoadBreakdown *p2 = visiblePopup(app);
            QVERIFY(p2 != nullptr && p2->isVisible());
            for (int i = 0; i < 40 && p2->findChild<QPushButton *>(QStringLiteral("loadRow")) == nullptr; i++)
            {
                settle(60);
                p2->refresh();
            }
            QVERIFY(app.grab().save(QStringLiteral("%1/loadchip-window-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
            QVERIFY(p2->grab().save(QStringLiteral("%1/loadchip-popup-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
            p2->hide();
        }
        settle(300);
        QTest::mouseClick(chip, Qt::LeftButton);
        QTest::mouseClick(chip, Qt::LeftButton);   // while open: no second popup
        int open = 0;
        for (LoadBreakdown *p : app.findChildren<LoadBreakdown *>(QStringLiteral("loadBreakdown")))
            open += p->isVisible() ? 1 : 0;
        QCOMPARE(open, 1);
        pop = visiblePopup(app);
        QVERIFY(pop != nullptr);
        for (int i = 0; i < 40 && (row = pop->findChild<QPushButton *>(QStringLiteral("loadRow"))) == nullptr; i++)
        {
            settle(60);
            pop->refresh();
        }
        QVERIFY(row != nullptr);
    }

    /* "when I click on the logo for the load .. nothing pops up"
       (2026-12-17): the gauge icon beside the chip opens the same list. */
    {
        pop->hide();
        settle(300);                            // a click straight after a close is that click's release
        FooterBadge *icon = app.footerBadge(QStringLiteral("load"));
        QVERIFY(icon != nullptr);
        QVERIFY(icon->isVisible());
        QVERIFY(icon->cursor().shape() == Qt::PointingHandCursor);
        QTest::mouseClick(icon, Qt::LeftButton);
        pop = visiblePopup(app);
        QVERIFY2(pop != nullptr, "a click on the load icon opened nothing");
        for (int i = 0; i < 40 && (row = pop->findChild<QPushButton *>(QStringLiteral("loadRow"))) == nullptr; i++)
        {
            settle(60);
            pop->refresh();
        }
        QVERIFY(row != nullptr);
    }

    QSignalSpy jump(pop, &LoadBreakdown::jumpTo);
    row->click();                               // a jump, and the popup closes
    QCOMPARE(jump.count(), 1);
    QCOMPARE(jump.first().first().toUInt(), scene->id());
    QVERIFY(!mt->functionCostProbe());          // closed: measuring stops

    scene->stop(FunctionParent::master());
    settle(100);
    app.doc()->deleteFunction(scene->id());
    app.doc()->deleteFixture(fx->id());
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    FooterShots_Test test;
    return QTest::qExec(&test, argc, argv);
}
