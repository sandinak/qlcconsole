/*
  Q Light Controller Plus
  signalsave_test.cpp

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

#include <QtTest>
#include <QFileInfo>
#include <QSettings>
#include <QMessageBox>
#include <QDialog>
#include <csignal>

#include "signalsave_test.h"
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "doc.h"
#undef protected
#undef private

#include "recoverycopy.h"
#include "signalwatcher.h"
#include "fixture.h"

#if !defined(Q_OS_UNIX)
#define SIGUSR1 -1
#define SIGUSR2 -1
#define SIGHUP -1
#endif

static QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static bool addFixture(Doc *doc, const QString &name, quint32 address)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setChannels(1);
    f->setAddress(address);
    return doc->addFixture(f);
}

void SignalSave_Test::initTestCase()
{
#if !defined(Q_OS_UNIX)
    QSKIP("Unix signals only");
#endif
    // Never the user's own folder and settings (as autosave_test).
    QVERIFY(m_home.isValid());
    m_realHome = qgetenv("HOME");
    qputenv("HOME", m_home.path().toUtf8());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));

    m_app = new App();
    m_app->init();
    m_app->m_signalExit = [this]() { ++m_exits; };
}

void SignalSave_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
    if (!m_realHome.isEmpty())
        qputenv("HOME", m_realHome);
}

/* Each test starts on a saved show of one fixture, "First", listening. */
void SignalSave_Test::init()
{
    m_exits = 0;
    m_dir = new QTemporaryDir;
    QVERIFY(m_dir->isValid());
    m_show = m_dir->filePath("Remote.qlcc");
    QFile::remove(App::signalResultFile());

    Doc *doc = m_app->doc();
    doc->setMode(Doc::Design);
    doc->clearContents();
    QVERIFY(addFixture(doc, "First", 0));
    QCOMPARE(m_app->saveXML(m_show), QFile::NoError);
    QVERIFY(!doc->isModified());
    m_app->listenForSignals();
    QVERIFY(m_app->m_signalWatcher->isActive());
}

void SignalSave_Test::cleanup()
{
    Doc *doc = m_app->doc();
    doc->setMode(Doc::Design);
    doc->clearContents();
    doc->resetModified();
    m_app->m_damagedFile.clear();
    m_app->m_quitBySignal = false;
    m_app->m_signalPatienceMs = 60000;
    m_app->setFileName(QString());
    QFile::remove(m_app->autosaveFilePath());
    delete m_dir;
    m_dir = nullptr;
}

bool SignalSave_Test::changeShow()
{
    return addFixture(m_app->doc(), "Changed", 10) && m_app->doc()->isModified();
}

QString SignalSave_Test::result() const
{
    return QString::fromUtf8(contents(App::signalResultFile()));
}

/* The signal itself, to this process, then its answer. */
void SignalSave_Test::send(int signo)
{
#if defined(Q_OS_UNIX)
    QCOMPARE(::raise(signo), 0);
#else
    Q_UNUSED(signo)
#endif
    QTRY_VERIFY(!result().isEmpty() && !m_app->m_signalPending);
    QTest::qWait(20);       // a quit is one turn of the event loop later
}

void SignalSave_Test::theWatcherLeavesWhatWasIgnored()
{
#if defined(Q_OS_UNIX)
    delete m_app->m_signalWatcher;
    m_app->m_signalWatcher = nullptr;
    const auto hup = ::signal(SIGHUP, SIG_IGN);
    const auto usr = ::signal(SIGUSR1, SIG_IGN);
    {
        SignalWatcher w;
        QVERIFY(w.isActive());
        QSignalSpy caught(&w, &SignalWatcher::caught);
        ::raise(SIGHUP);
        ::raise(SIGUSR1);
        QTRY_COMPARE(caught.count(), 1);
        QTest::qWait(20);
        QCOMPARE(caught.count(), 1);
        QCOMPARE(caught.first().first().toInt(), int(SIGUSR1));
    }
    QVERIFY(::signal(SIGUSR1, usr) == SIG_IGN);
    QVERIFY(::signal(SIGHUP, hup) == SIG_IGN);
#endif
}

void SignalSave_Test::usr1SavesAndRunsOn()
{
    QVERIFY(changeShow());
    m_app->slotAutosave();
    QVERIFY(QFile::exists(RecoveryCopy::fileName(m_show)));
    send(SIGUSR1);
    QVERIFY(contents(m_show).contains("Changed"));
    QVERIFY(!m_app->doc()->isModified());
    QVERIFY(!QFile::exists(RecoveryCopy::fileName(m_show)));
    QVERIFY2(result().contains("SIGUSR1: SAVED " + m_show + "; still running"), qPrintable(result()));
    QCOMPARE(m_exits, 0);
}

void SignalSave_Test::nothingChangedWritesNothing()
{
    QVERIFY(QFile::remove(m_show));
    send(SIGUSR1);
    QVERIFY(!QFile::exists(m_show));
    QVERIFY2(result().contains("NOTHING TO SAVE"), qPrintable(result()));
    QFile::remove(App::signalResultFile());
    send(SIGUSR2);
    QVERIFY(!QFile::exists(m_show));
    QCOMPARE(m_exits, 1);
}

void SignalSave_Test::theOthersSaveAndQuit_data()
{
    QTest::addColumn<int>("signo");
    QTest::newRow("SIGUSR2") << int(SIGUSR2);
    QTest::newRow("SIGTERM") << int(SIGTERM);
    QTest::newRow("SIGHUP") << int(SIGHUP);
    QTest::newRow("SIGINT") << int(SIGINT);
}

void SignalSave_Test::theOthersSaveAndQuit()
{
    QFETCH(int, signo);
    m_app->show();
    QVERIFY(changeShow());
    send(signo);
    QVERIFY(contents(m_show).contains("Changed"));
    QCOMPARE(m_exits, 1);
    QVERIFY(!m_app->isVisible());
    QVERIFY2(result().contains(QString("%1: SAVED %2; quitting").arg(QTest::currentDataTag(), m_show)),
             qPrintable(result()));
}

void SignalSave_Test::aRunningShowIsNeverQuit_data()
{
    QTest::addColumn<int>("signo");
    QTest::addColumn<bool>("rehearsal");
    QTest::newRow("Operate, SIGUSR1") << int(SIGUSR1) << false;
    QTest::newRow("Operate, SIGUSR2") << int(SIGUSR2) << false;
    QTest::newRow("Operate, SIGTERM") << int(SIGTERM) << false;
    QTest::newRow("Rehearsal, SIGUSR2") << int(SIGUSR2) << true;
}

void SignalSave_Test::aRunningShowIsNeverQuit()
{
    QFETCH(int, signo);
    QFETCH(bool, rehearsal);
    Doc *doc = m_app->doc();
    QVERIFY(changeShow());
    doc->setMode(Doc::Operate);
    doc->setRehearsalMode(rehearsal);
    const QByteArray before = contents(m_show);
    m_app->show();
    send(signo);
    QCOMPARE(m_exits, 0);
    QVERIFY(m_app->isVisible());
    QCOMPARE(doc->mode(), Doc::Operate);
    QCOMPARE(doc->isRehearsalMode(), rehearsal);
    QCOMPARE(contents(m_show), before);
    QVERIFY(contents(RecoveryCopy::fileName(m_show)).contains("Changed"));
    QVERIFY(doc->isModified());
    QVERIFY2(result().contains("RECOVERY COPY SAVED " + RecoveryCopy::fileName(m_show))
             && result().contains("still running"), qPrintable(result()));
    m_app->hide();
}

void SignalSave_Test::aFailedSaveStaysOpen()
{
    QVERIFY(changeShow());
    // The show is a link to a drive that has gone: it fails, for root too.
    const QString kept = m_show + ".kept";
    QVERIFY(QFile::rename(m_show, kept));
    QVERIFY(QFile::link(m_dir->filePath("gone/Remote.qlcc"), m_show));
    const QByteArray before = contents(kept);
    m_app->show();
    send(SIGUSR2);
    QCOMPARE(m_exits, 0);
    QVERIFY(m_app->isVisible());
    QVERIFY(QFileInfo(m_show).isSymLink() && !QFile::exists(m_show));
    QCOMPARE(contents(kept), before);
    QVERIFY(m_app->doc()->isModified());
    QVERIFY2(result().contains("SIGUSR2: NOT SAVED: could not write"), qPrintable(result()));
    QVERIFY(contents(RecoveryCopy::fileName(m_show)).contains("Changed"));
    m_app->hide();
}

void SignalSave_Test::aShowChangedElsewhereIsNotSavedOver()
{
    QVERIFY(changeShow());
    QFile show(m_show);
    QVERIFY(show.open(QIODevice::Append));
    QVERIFY(show.write("<!-- the other computer's -->\n") > 0);
    show.close();
    const QByteArray theirs = contents(m_show);
    m_app->show();
    send(SIGUSR2);
    QCOMPARE(m_exits, 0);
    QVERIFY(m_app->isVisible());
    QCOMPARE(contents(m_show), theirs);
    QVERIFY(m_app->doc()->isModified());
    QVERIFY(contents(RecoveryCopy::fileName(m_show)).contains("Changed"));
    QVERIFY2(result().contains("NOT SAVED: " + m_show + " was changed by another computer")
             && result().contains("RECOVERY COPY SAVED") && !result().contains("could not write"),
             qPrintable(result()));
    m_app->hide();
}

void SignalSave_Test::aShowNeverSavedLeavesARecoveryCopy()
{
    m_app->setFileName(QString());
    QVERIFY(changeShow());
    send(SIGUSR2);
    QVERIFY(contents(m_app->autosaveFilePath()).contains("Changed"));
    QVERIFY2(result().contains("RECOVERY COPY SAVED"), qPrintable(result()));
    QCOMPARE(m_exits, 1);
}

void SignalSave_Test::aDamagedShowIsNotSavedOver()
{
    m_app->m_damagedFile = m_show;
    const QByteArray before = contents(m_show);
    QVERIFY(changeShow());
    send(SIGUSR2);
    QCOMPARE(contents(m_show), before);
    QVERIFY(contents(RecoveryCopy::fileName(m_show)).contains("Changed"));
    QCOMPARE(m_exits, 1);
}

void SignalSave_Test::anAutosaveNotOfferedYetIsKept()
{
    // The last session's, found when nobody could be asked about it.
    const QString found = RecoveryCopy::fileName(m_show);
    const QByteArray theirs = "<Workspace AutosaveBy=\"another-run\"/>";
    QFile f(found);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(theirs);
    f.close();
    QVERIFY(changeShow());
    m_app->doc()->setMode(Doc::Operate);
    send(SIGUSR1);
    QCOMPARE(contents(found), theirs);
    const QString own = RecoveryCopy::fileName(m_show, 2);
    QVERIFY(contents(own).contains("Changed"));
    QVERIFY2(result().contains("RECOVERY COPY SAVED " + own), qPrintable(result()));
}

void SignalSave_Test::anOpenQuestionIsCancelledNotAnswered()
{
    QVERIFY(changeShow());
    QTimer::singleShot(0, this, []() { ::raise(SIGTERM); });
    const int answer = QMessageBox::question(m_app, "Delete?", "Delete everything?",
                                             QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    QCOMPARE(answer, int(QMessageBox::No));
    QCOMPARE(m_exits, 0);           // not in the middle of the question
    QTRY_COMPARE(m_exits, 1);
    QVERIFY(contents(m_show).contains("Changed"));
}

void SignalSave_Test::usr1LeavesAnOpenDialogAlone()
{
    QVERIFY(changeShow());
    QDialog dlg(m_app);
    dlg.setModal(true);
    dlg.show();
    send(SIGUSR1);
    QVERIFY(dlg.isVisible());
    QVERIFY(contents(m_show).contains("Changed"));
}

void SignalSave_Test::aShowBeingOpenedIsWaitedFor()
{
    Doc *doc = m_app->doc();
    QVERIFY(changeShow());
    const Doc::LoadStatus was = doc->m_loadStatus;
    doc->m_loadStatus = Doc::Loading;
    ::raise(SIGUSR1);
    QTRY_VERIFY(m_app->m_signalPending);
    ::raise(SIGUSR2);               // one more while it waits: one answer, and it quits
    QTest::qWait(250);
    const bool untouched = !contents(m_show).contains("Changed") && result().isEmpty();
    doc->m_loadStatus = was;
    QVERIFY(untouched);
    QTRY_COMPARE(m_exits, 1);
    QVERIFY(contents(m_show).contains("Changed"));
    QVERIFY2(result().contains("SIGUSR2: SAVED"), qPrintable(result()));

    // Still busy after the wait: said, nothing written.
    QVERIFY(addFixture(doc, "Later", 20));
    m_app->m_signalPatienceMs = 0;
    QFile::remove(App::signalResultFile());
    doc->m_loadStatus = Doc::Loading;
    ::raise(SIGUSR2);
    QTRY_VERIFY(!result().isEmpty());
    doc->m_loadStatus = was;
    QVERIFY2(result().contains("NOT SAVED: qlcconsole is busy"), qPrintable(result()));
    QVERIFY(!contents(m_show).contains("Later"));
    QCOMPARE(m_exits, 1);
}

QTEST_MAIN(SignalSave_Test)
