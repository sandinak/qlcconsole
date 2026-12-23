/*
  Q Light Controller Plus - qlcconsole
  palettereopen_test.cpp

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
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QProgressDialog>
#include <QTemporaryDir>
#include <QtTest>

#include <pwd.h>
#include <unistd.h>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "refinesession.h"
#undef protected
#undef private
#include "palettereopen_test.h"
#include "showtreecontroller.h"
#include "qlcpalette.h"
#include "doc.h"

namespace
{
void closeModals()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr || qobject_cast<QProgressDialog *>(w) != nullptr)
        return;
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}

QString describe(const Doc *doc, quint32 id)
{
    const QLCPalette *p = doc->palette(id);
    return p == nullptr ? QStringLiteral("none")
                        : QStringLiteral("%1 \"%2\"").arg(QLCPalette::typeToString(p->type()), p->name());
}
}

void PaletteReopen_Test::settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
    {
        closeModals();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
}

QString PaletteReopen_Test::showCopy() const
{
    const struct passwd *pw = getpwuid(getuid());
    const QString home = pw != nullptr ? QString::fromLocal8Bit(pw->pw_dir) : QDir::homePath();
    return QDir(home).filePath(QStringLiteral("qlc-walk-shows/CoupDeGras-0.4-ipcopy.qlcc"));
}

void PaletteReopen_Test::initTestCase()
{
    static QTemporaryDir none;   // no plugin: nothing leaves this computer
    qputenv("QLC_IOPLUGIN_DIR", none.path().toLocal8Bit());
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    settle(1500);
}

void PaletteReopen_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

/* Show B is saved with its own 4 Blue, 5 Base (a dimmer) and 11 Base (a
   position). A new show A gets twelve inline palettes, ids 0 to 11, the
   way Refine's keep makes them; then File > Open of B. */
void PaletteReopen_Test::anotherShowOpensWithItsOwnPalettes()
{
    Doc *doc = m_app->doc();
    doc->setMode(Doc::Design);
    QTemporaryDir dir;
    const QString b = dir.filePath(QStringLiteral("B.qlcc"));
    m_app->clearDocument();
    settle(300);
    for (int i = 0; i < 12; ++i)
    {
        QLCPalette *p = nullptr;
        if (i == 5)
        {
            p = new QLCPalette(QLCPalette::Dimmer, doc);
            p->setName(QStringLiteral("Base"));
            p->setValue(121);
        }
        else if (i == 11)
        {
            p = new QLCPalette(QLCPalette::PanTilt, doc);
            p->setName(QStringLiteral("Base"));
            p->setValue(270, 135);
        }
        else
        {
            p = new QLCPalette(QLCPalette::Color, doc);
            p->setName(i == 4 ? QStringLiteral("Blue") : QStringLiteral("B colour %1").arg(i));
            p->setValue(QStringLiteral("#0103ff010000"));
        }
        QVERIFY(doc->addPalette(p, quint32(i)));
    }
    QCOMPARE(m_app->saveXML(b), QFile::NoError);

    m_app->clearDocument();
    settle(300);
    ShowTreeController *st = doc->showTree();
    for (int i = 0; i < 12; ++i)
        QVERIFY(st->createInlinePalette(QLCPalette::Color, QVariantList() << QStringLiteral("#b43cc8000000"),
                                        QStringLiteral("Refined colour")) != QLCPalette::invalidId());
    QCOMPARE(doc->palettes().size(), 12);

    QCOMPARE(m_app->loadXML(b), QFile::NoError);
    settle(800);
    QCOMPARE(describe(doc, 4), QStringLiteral("Color \"Blue\""));
    QCOMPARE(describe(doc, 5), QStringLiteral("Dimmer \"Base\""));
    QCOMPARE(describe(doc, 11), QStringLiteral("PanTilt \"Base\""));
    QCOMPARE(doc->palettes().size(), 12);
    for (const QLCPalette *p : doc->palettes())
        QVERIFY2(p->name() != QLatin1String("Refined colour"), qPrintable(QStringLiteral("palette %1 is show A's").arg(p->id())));
}

/* The show copy: Refine 0.0.1 Setup's AT-W-ALL layer, AT1-36-2, a nudge,
   keep; then File > Open of a fresh copy. It opens with its own 4/5/11
   (its count is said, not yet checked). Only where the copy is (a pool Mac's
   ~/qlc-walk-shows). */
void PaletteReopen_Test::aRefineKeepThenTheShowCopyOpensWithItsOwn()
{
    if (!QFile::exists(showCopy()))
        QSKIP("no copy of CoupDeGras-0.4 on this computer (~/qlc-walk-shows)");
    Doc *doc = m_app->doc();
    QTemporaryDir dir;
    const QString a = dir.filePath(QStringLiteral("A.qlcc"));
    QVERIFY(QFile::copy(showCopy(), a));
    QCOMPARE(m_app->loadXML(a), QFile::NoError);
    settle(2000);
    doc->setMode(Doc::Design);
    const int own = doc->palettes().size();
    QCOMPARE(describe(doc, 11), QStringLiteral("PanTilt \"Base\""));
    ShowTreeController *st = doc->showTree();
    quint32 setup = ShowTree::invalidId();
    for (const auto &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            if (l.name == QLatin1String("Production Show") && setup == ShowTree::invalidId())
                for (int i = 0; i < l.cues.size(); ++i)
                    if (st->cueNumber(l, i) == QLatin1String("0.0.1"))
                        setup = l.cues.at(i).id;
    QVERIFY(setup != ShowTree::invalidId());
    {
        RefineSession rs(doc);
        QString why;
        QVERIFY2(rs.start(setup, ShowTree::invalidId(), &why), qPrintable(why));
        for (int i = 0; i < 8 && rs.currentLayer() != 13; ++i)
            rs.nextLayer();
        rs.setScope(RefineSession::FixtureScope);
        QVERIFY(rs.pickFixture(180));
        QVERIFY(rs.nudgePosition(10.0f, 10.0f));
        QVERIFY2(rs.keep(&why), qPrintable(why));
        rs.stop();
    }
    settle(300);
    QVERIFY(doc->palettes().size() > own);
    const QString b = dir.filePath(QStringLiteral("B.qlcc"));
    QVERIFY(QFile::copy(showCopy(), b));
    QCOMPARE(m_app->loadXML(b), QFile::NoError);
    settle(2000);
    QCOMPARE(describe(doc, 4), QStringLiteral("Color \"Blue\""));
    QCOMPARE(describe(doc, 5), QStringLiteral("Dimmer \"Base\""));
    QCOMPARE(describe(doc, 11), QStringLiteral("PanTilt \"Base\""));
    // Its own number of palettes: the leftover from show A (an id the copy
    // does not have) is the source fix's, still to come.
    qInfo().noquote() << "palettes after the open:" << doc->palettes().size() << "(the copy's own:" << own << ")";
}

QTEST_MAIN(PaletteReopen_Test)
