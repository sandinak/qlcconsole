/*
  Q Light Controller Plus - qlcconsole
  cleanopen_test.cpp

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

/* Bench 12-15 (dink, build 6591): with the X-Touch plugged in, the app
   asked to save a show nobody had changed -- the new, empty workspace it
   starts with, and a copy just opened from Desktop/qlc-bench. Opening and
   starting must leave a show unmodified unless the open itself changed
   the show (and then the footer says what). */

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QSettings>
#include <QTimer>
#include <QtTest>

#if defined(Q_OS_UNIX)
#include <execinfo.h>
#include <cxxabi.h>
#include <QRegularExpression>
#endif

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private
#include "cleanopen_test.h"
#include "qlcfile.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "surfaceautopatch.h"
#include "surfacesetup.h"
#include "inputpatch.h"
#include "outputpatch.h"
#include "monitorproperties.h"
#include "measurementunits.h"
#include "doc.h"

namespace
{
const QString kInt = QStringLiteral("X-Touch INT");
const QString kExt = QStringLiteral("X-Touch EXT");
const QString kProfile = QStringLiteral("Behringer X-Touch");

QString stack()
{
#if defined(Q_OS_UNIX)
    // One line: the app's own frames, innermost first (Qt's and this test's left out).
    void *frames[96];
    const int n = backtrace(frames, 96);
    char **names = backtrace_symbols(frames, n);
    QStringList out;
    for (int i = 1; i < n && names != nullptr && out.size() < 14; ++i)
    {
        const QStringList parts = QString::fromLocal8Bit(names[i]).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (parts.size() < 4)
            continue;
        const QString lib = parts.at(1);
        QByteArray sym = parts.at(3).toLatin1();
        int status = 0;
        char *dem = abi::__cxa_demangle(sym.constData(), nullptr, nullptr, &status);
        QString name = status == 0 && dem != nullptr ? QString::fromLatin1(dem) : QString::fromLatin1(sym);
        free(dem);
        if (lib.startsWith(QLatin1String("Qt")) || lib.startsWith(QLatin1String("libsystem")) || lib == QLatin1String("dyld")
            || name.contains(QLatin1String("QtPrivate")) || name.contains(QLatin1String("CleanOpen_Test"))
            || name.startsWith(QLatin1String("QMetaObject")) || name.startsWith(QLatin1String("QObject::"))
            || name.startsWith(QLatin1String("void doActivate")) || name.contains(QLatin1String("stack()")))
            continue;
        name.replace(QRegularExpression(QStringLiteral("\\(.*$")), QString());   // drop the argument list
        out << name;
    }
    free(names);
    return out.join(QStringLiteral(" < "));
#else
    return QString();
#endif
}

void closeModals()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr || qobject_cast<QProgressDialog *>(w) != nullptr)
        return;
    if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        qWarning() << "closed a modal:" << box->text();
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}
}

void CleanOpen_Test::settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
    {
        closeModals();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
}

QString CleanOpen_Test::why() const
{
    return m_marks.isEmpty() ? QStringLiteral("(no setModified() seen)")
                             : QStringLiteral("marked modified %1 time(s): [%2]")
                                   .arg(m_marks.size()).arg(m_marks.mid(0, 4).join(QStringLiteral("] [")));
}

void CleanOpen_Test::initTestCase()
{
    // No real plugin (and so no real board of this machine): the stub only.
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());
    // This computer has set the X-Touch up before (dink): it is set up by itself.
    QSettings().setValue(QStringLiteral("surfaces/seen/") + kInt, true);
    m_app = new App();
    m_app->init();
    m_firstUnits = int(m_app->doc()->monitorProperties()->gridUnits());
    m_firstGrid = m_app->doc()->monitorProperties()->gridSize();
    QDir stubDir(QStringLiteral("../../../engine/test/iopluginstub"));
    stubDir.setFilter(QDir::Files);
    stubDir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    IOPluginCache *cache = m_app->doc()->ioPluginCache();
    if (cache->plugin(QStringLiteral("I/O Plugin Stub")) == nullptr)
        cache->load(stubDir);
    m_stub = static_cast<IOPluginStub *>(cache->plugin(QStringLiteral("I/O Plugin Stub")));
    QVERIFY2(m_stub != nullptr, "the I/O plugin stub did not load");
    // The X-Touch on USB, as macOS names its two ports, through "MIDI".
    m_stub->m_nameOverride = QStringLiteral("MIDI");
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_lineNames = QStringList() << kInt << kExt;
    m_app->doc()->inputOutputMap()->loadProfiles(QDir(QStringLiteral(CLEANOPEN_PROFILES)));
    QVERIFY2(m_app->doc()->inputOutputMap()->profile(kProfile) != nullptr, "no X-Touch profile");
    connect(m_app->doc(), &Doc::modified, this, [this](bool on) {
        if (on)
            m_marks << stack();
    });
}

void CleanOpen_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
    delete m_pluginDir;
}

void CleanOpen_Test::init()
{
    m_marks.clear();
}

void CleanOpen_Test::theFirstShowHasNewShowsGrid()
{
    m_app->clearDocument();
    const MonitorProperties *mp = m_app->doc()->monitorProperties();
    QCOMPARE(m_firstUnits, int(mp->gridUnits()));
    QCOMPARE(m_firstGrid, mp->gridSize());
    QCOMPARE(mp->gridUnits(), MonitorProperties::gridUnitsFor(MeasurementUnits::preferredLength()));
}

/* The app starts with a new, empty workspace and sets the board up in it
   (1.5 s after start): nothing a person did, nothing to save. */
void CleanOpen_Test::aNewWorkspaceWithItsBoardIsNotModified()
{
    Doc *doc = m_app->doc();
    settle(2500);                   // App::init's 1.5 s, then the scan
    SurfaceAutoPatch *ap = doc->surfaceSetup()->autoPatch();
    QVERIFY(ap->isEnabled());
    InputOutputMap *iom = doc->inputOutputMap();
    QVERIFY2(!iom->universesWithInputOn(QStringLiteral("MIDI"), 0).isEmpty(), "the X-Touch was not set up");
    QVERIFY2(!doc->isModified(), qPrintable(why()));
}

QString CleanOpen_Test::makeBoardShow(const QString &dir)
{
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    settle(800);
    InputOutputMap *iom = doc->inputOutputMap();
    // As CoupDeGras: the X-Touch on universe 4 (its own feedback), EXT patched as a plain port.
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        iom->setInputPatch(u, QString(), QString(), QLCIOPlugin::invalidLine());
    iom->setInputPatch(3, QStringLiteral("MIDI"), kInt, 0, kProfile);
    iom->setOutputPatch(3, QStringLiteral("MIDI"), QString(), 0, true, 0);
    iom->setInputPatch(2, QStringLiteral("MIDI"), kExt, 1);
    settle(800);
    const QString path = QDir(dir).filePath(QStringLiteral("board.qxw"));
    if (m_app->saveXML(path) != QFile::NoError)
        return QString();
    doc->resetModified();
    return path;
}

bool CleanOpen_Test::openShow(const QString &path)
{
    m_app->clearDocument();
    settle(100);
    m_marks.clear();
    QTimer closer;
    connect(&closer, &QTimer::timeout, this, []() { closeModals(); });
    closer.start(50);
    const QFile::FileError e = m_app->loadXML(path);
    closer.stop();
    settle(1500);                   // the scan 400 ms after the load, and what it sets off
    return e == QFile::NoError;
}

/* A show with the X-Touch in it, plugged in: opened from a new folder it
   is as it was saved. */
void CleanOpen_Test::aShowWithItsBoardOpensUnmodified()
{
    QTemporaryDir made, fresh;
    const QString saved = makeBoardShow(made.path());
    QVERIFY(!saved.isEmpty());
    const QString copy = QDir(fresh.path()).filePath(QStringLiteral("CoupDeGras-copy.qxw"));
    QVERIFY(QFile::copy(saved, copy));
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
    // Again, from the same folder.
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
}

void CleanOpen_Test::aShowOpensUnmodifiedFromANewFolderAndAgain()
{
    QTemporaryDir fresh;
    const QString copy = QDir(fresh.path()).filePath(QStringLiteral("Sample.qxw"));
    QVERIFY(QFile::copy(QStringLiteral(CLEANOPEN_SAMPLE), copy));
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
}

/* The bench's own show, where the host has it (CLEANOPEN_SHOW, through
   GATE_ENV): a copy and its venues file in a new folder. */
void CleanOpen_Test::theBenchShowOpensUnmodified()
{
    const QString show = qEnvironmentVariable("CLEANOPEN_SHOW");
    if (show.isEmpty() || !QFileInfo::exists(show))
        QSKIP("no CLEANOPEN_SHOW here");
    QTemporaryDir fresh;
    const QFileInfo fi(show);
    const QString copy = QDir(fresh.path()).filePath(fi.fileName());
    QVERIFY(QFile::copy(show, copy));
    const QString venues = fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral(".venues.xml");
    if (QFileInfo::exists(venues))
        QVERIFY(QFile::copy(venues, QDir(fresh.path()).filePath(QFileInfo(venues).fileName())));
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
    QVERIFY(openShow(copy));
    QVERIFY2(!m_app->doc()->isModified(), qPrintable(why()));
}

int main(int argc, char **argv)
{
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    CleanOpen_Test test;
    return QTest::qExec(&test, argc, argv);
}
