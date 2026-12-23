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

#include <QAction>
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
QtMessageHandler g_prev = nullptr;
void tee(QtMsgType t, const QMessageLogContext &c, const QString &m)
{
    if (m.startsWith(QLatin1String("PALETTEREOPEN")) && qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
    {
        QDir().mkpath(qEnvironmentVariable("QLC_SHOT_DIR"));
        QFile f(QDir(qEnvironmentVariable("QLC_SHOT_DIR")).filePath(QStringLiteral("palettereopen.txt")));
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
        qInfo().noquote() << "PALETTEREOPEN closed a box:" << box->text().left(160);
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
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

/* As a person opens a show: File ▸ Open Recent (App::slotRecentFileClicked:
   the save question, the autosave check, clearDocument(), loadShowFile()).
   The open show is marked saved first, so the save question does not
   stop the open. */
void PaletteReopen_Test::openAsAPerson(const QString &path)
{
    m_app->doc()->resetModified();
    QAction recent(path);
    m_app->slotRecentFileClicked(&recent);
    settle(2500);
}

QString PaletteReopen_Test::showCopy() const
{
    const struct passwd *pw = getpwuid(getuid());
    const QString home = pw != nullptr ? QString::fromLocal8Bit(pw->pw_dir) : QDir::homePath();
    return QDir(home).filePath(QStringLiteral("qlc-walk-shows/CoupDeGras-0.4-ipcopy.qlcc"));
}

void PaletteReopen_Test::report(const QString &tag)
{
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    QStringList out;
    for (quint32 id : {quint32(4), quint32(5), quint32(11)})
    {
        const QLCPalette *p = doc->palette(id);
        out << (p == nullptr ? QStringLiteral("%1 none").arg(id)
                : QStringLiteral("%1 %2 \"%3\"%4").arg(id).arg(QLCPalette::typeToString(p->type()), p->name(),
                      st->isInlinePalette(id) ? QStringLiteral(" inline") : QString()));
    }
    QStringList refined;
    for (const QLCPalette *p : doc->palettes())
        if (p->name().startsWith(QLatin1String("Refined")) || p->name().startsWith(QLatin1String("Proof")))
            refined << QStringLiteral("%1 \"%2\"").arg(p->id()).arg(p->name());
    qInfo().noquote() << "PALETTEREOPEN" << tag << "|" << doc->palettes().size() << "palettes |" << out.join(QStringLiteral("; "))
                      << "| Refined/Proof:" << (refined.isEmpty() ? QStringLiteral("none") : refined.join(QStringLiteral("; ")));
}

void PaletteReopen_Test::initTestCase()
{
    g_prev = qInstallMessageHandler(tee);
    static QTemporaryDir none;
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

/* Show A (a new show) gets inline palettes 0..5 from the show tree; then
   File ▸ Open of the show copy, whose own 4, 5 and 11 are Blue, Base and
   Base. */
void PaletteReopen_Test::anInlinePaletteThenOpenAnotherShow()
{
    if (!QFile::exists(showCopy()))
        QSKIP("no show copy");
    Doc *doc = m_app->doc();
    doc->setMode(Doc::Design);
    m_app->clearDocument();
    settle(500);
    ShowTreeController *st = doc->showTree();
    for (int i = 0; i < 12; ++i)
        st->createInlinePalette(QLCPalette::Color, QVariantList() << QStringLiteral("#b43cc8000000"),
                                QStringLiteral("Proof colour %1").arg(i));
    report(QStringLiteral("A: a new show with 12 inline palettes"));
    QTemporaryDir dir;
    const QString b = dir.filePath(QStringLiteral("B.qlcc"));
    QVERIFY(QFile::copy(showCopy(), b));
    openAsAPerson(b);
    report(QStringLiteral("A then Open Recent B (the show copy): want 4 Color \"Blue\", 5 Dimmer \"Base\", 11 PanTilt \"Base\""));
}

/* Show A is the show copy: Refine 0.0.1 Setup's AT-W-ALL layer, AT1-36-2,
   a position nudge, keep (Refine makes its palette), stop; then File ▸
   Open of the copy again. */
void PaletteReopen_Test::aRefineKeepThenOpenTheShowAgain()
{
    if (!QFile::exists(showCopy()))
        QSKIP("no show copy");
    Doc *doc = m_app->doc();
    QTemporaryDir dir;
    const QString a = dir.filePath(QStringLiteral("A.qlcc"));
    QVERIFY(QFile::copy(showCopy(), a));
    openAsAPerson(a);
    doc->setMode(Doc::Design);
    report(QStringLiteral("A: the show copy opened (Open Recent)"));
    ShowTreeController *st = doc->showTree();
    quint32 setup = ShowTree::invalidId();
    for (const auto &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            if (l.name == QLatin1String("Production Show") && setup == ShowTree::invalidId())
                for (int i = 0; i < l.cues.size(); ++i)
                    if (st->cueNumber(l, i) == QLatin1String("0.0.1"))
                        setup = l.cues.at(i).id;
    QVERIFY(setup != ShowTree::invalidId());
    RefineSession rs(doc);
    QString why;
    QVERIFY2(rs.start(setup, ShowTree::invalidId(), &why), qPrintable(why));
    for (int i = 0; i < 8 && rs.currentLayer() != 13; ++i)
        rs.nextLayer();
    rs.setScope(RefineSession::FixtureScope);
    const bool picked = rs.pickFixture(180);
    const bool nudged = rs.nudgePosition(10.0f, 10.0f);
    const bool lit = rs.nudgeLevel(0.1f);
    const bool kept = rs.keep(&why);
    qInfo().noquote() << "PALETTEREOPEN refine: layer" << rs.currentLayer() << "picked 180" << picked << "nudged" << nudged
                      << "level" << lit << "kept" << kept << why;
    rs.stop();
    settle(500);
    report(QStringLiteral("A after Refine keep"));
    // Save A (with the refined palettes), then open B: a fresh copy.
    const QString b = dir.filePath(QStringLiteral("B.qlcc"));
    QVERIFY(QFile::copy(showCopy(), b));
    openAsAPerson(b);
    report(QStringLiteral("A then Open Recent B (a fresh copy): want no Refined, 93 palettes"));
}

QTEST_MAIN(PaletteReopen_Test)
