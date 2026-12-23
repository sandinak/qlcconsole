/*
  Q Light Controller Plus - qlcconsole
  stageread_test.cpp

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
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QtTest>

#include <pwd.h>
#include <unistd.h>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#undef protected
#undef private
#include "stageread_test.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "qlcpalette.h"
#include "universe.h"
#include "fixture.h"
#include "doc.h"

namespace
{
// Every STAGEREAD line also goes to $QLC_SHOT_DIR/stageread.txt (check-all --shots brings it back).
QtMessageHandler g_prev = nullptr;
void tee(QtMsgType t, const QMessageLogContext &c, const QString &m)
{
    if (m.startsWith(QLatin1String("STAGEREAD")) && qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        QDir().mkpath(qEnvironmentVariable("QLC_SHOT_DIR"));
        QFile f(QDir(qEnvironmentVariable("QLC_SHOT_DIR")).filePath(QStringLiteral("stageread.txt")));
        if (f.open(QIODevice::Append | QIODevice::Text))
            f.write((m + QLatin1Char('\n')).toUtf8());
    }
    if (g_prev != nullptr)
        g_prev(t, c, m);
}

void closeModals()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr || qobject_cast<QProgressDialog *>(w) != nullptr)
        return;
    if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        qInfo().noquote() << "STAGEREAD closed a box:" << box->text().left(200);
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}
}

void StageRead_Test::settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
    {
        closeModals();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
}

QString StageRead_Test::stage(quint32 uni, int addr, int n) const
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    const QByteArray v = int(uni) < ua.size() ? ua.at(int(uni))->preGMValues() : QByteArray();
    iom->releaseUniverses(false);
    QStringList out;
    for (int i = 0; i < n; ++i)
        out << (addr + i < v.size() ? QString::number(uchar(v.at(addr + i))) : QStringLiteral("-"));
    return out.join(QLatin1Char('/'));
}

void StageRead_Test::initTestCase()
{
    // No plugin at all: nothing leaves this computer.
    g_prev = qInstallMessageHandler(tee);
    static QTemporaryDir none;
    qputenv("QLC_IOPLUGIN_DIR", none.path().toLocal8Bit());
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
    settle(2000);
}

void StageRead_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void StageRead_Test::theShowCopysStage()
{
    const struct passwd *pw = getpwuid(getuid());
    const QString home = pw != nullptr ? QString::fromLocal8Bit(pw->pw_dir) : QDir::homePath();
    const QString src = qEnvironmentVariable("QLC_STAGEREAD_SHOW",
        QDir(home).filePath(QStringLiteral("qlc-walk-shows/CoupDeGras-0.4-ipcopy.qlcc")));
    if (!QFile::exists(src))
        QSKIP("no show copy");
    QTemporaryDir dir;
    const QString show = dir.filePath(QStringLiteral("CoupDeGras-0.4-stageread.qlcc"));
    QVERIFY(QFile::copy(src, show));
    Doc *doc = m_app->doc();
    doc->setMode(Doc::Design);
    settle(300);
    const QFile::FileError err = m_app->loadXML(show);
    settle(3000);
    qInfo().noquote() << "STAGEREAD show" << src << "loadXML" << int(err) << "fixtures" << doc->fixtures().size()
                      << "palettes" << doc->palettes().size()
                      << "mode" << (doc->mode() == Doc::Design ? "Design" : "Operate");
    if (const QLCPalette *p = doc->palette(11))
    {
        QStringList v;
        for (const QVariant &x : p->values())
            v << x.toString();
        qInfo().noquote() << "STAGEREAD palette 11" << QLCPalette::typeToString(p->type()) << p->name() << v.join(QLatin1Char(','));
    }
    const Fixture *f = doc->fixture(180);
    qInfo().noquote() << "STAGEREAD fixture 180" << (f ? f->name() : QStringLiteral("none"))
                      << "universe index" << (f ? int(f->universe()) : -1) << "address" << (f ? int(f->address()) : -1);
    qInfo().noquote() << "STAGEREAD after opening: U3 324.. pan/tilt/speed/dim/R/G/B/W =" << stage(2, 324, 8)
                      << "| AT2-3z U3 78.. =" << stage(2, 78, 4) << "| U1 0..7 =" << stage(0, 0, 8);
    ShowTreeController *st = doc->showTree();
    quint32 setup = ShowTree::invalidId();
    for (const auto &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            if (l.name == QLatin1String("Production Show") && setup == ShowTree::invalidId())
                for (int i = 0; i < l.cues.size(); ++i)
                    if (st->cueNumber(l, i) == QLatin1String("0.0.1"))
                        setup = l.cues.at(i).id;
    QVERIFY(setup != ShowTree::invalidId());
    ShowTreeView *v = ShowTreeView::instance();
    QVERIFY(v != nullptr);
    m_app->m_tab->setCurrentWidget(v);
    settle(300);
    QTreeWidgetItem *item = v->findItem(setup, ShowTree::invalidId());
    QVERIFY(item != nullptr);
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    v->tree()->scrollToItem(item);
    settle(100);
    QTest::mouseClick(v->tree()->viewport(), Qt::LeftButton, Qt::NoModifier, v->tree()->visualItemRect(item).center());
    settle(1500);
    qInfo().noquote() << "STAGEREAD clicked 0.0.1 Setup: current item" << (v->tree()->currentItem() ? v->tree()->currentItem()->text(0) : QString());
    qInfo().noquote() << "STAGEREAD 1.5 s after the click: U3 324.. =" << stage(2, 324, 8) << "| AT2-3z U3 78.. =" << stage(2, 78, 4)
                      << "(palette 11 270,135 on a 540/280 head: about 128/123)";
    settle(3000);
    qInfo().noquote() << "STAGEREAD 4.5 s after the click: U3 324.. =" << stage(2, 324, 8);
    {
        InputOutputMap *iom = doc->inputOutputMap();
        QList<Universe *> ua = iom->claimUniverses();
        if (ua.size() > 2)
            qInfo().noquote() << "STAGEREAD U3 faders:" << ua.at(2)->faders().size();
        iom->releaseUniverses(false);
    }
}

QTEST_MAIN(StageRead_Test)
