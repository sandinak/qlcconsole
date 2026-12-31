/*
  Q Light Controller Plus
  autosave_test.cpp

  Copyright (C) Massimo Callegari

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
#include <QGuiApplication>
#include <QClipboard>
#include "../common/fixtureeditor.h"
#include <QSettings>
#include <QTemporaryDir>
#include <QXmlStreamWriter>
#include <QLabel>
#include <QScopeGuard>
#include <QMessageBox>
#include <QAbstractButton>
#include <QApplication>
#include <QFileDialog>
#include <QLineEdit>
#include <QAbstractItemView>
#include <QPushButton>
#include <QPainter>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>

#include "autosave_test.h"
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "qlcconfig.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "showlevel.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "doc.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "startupwindow.h"
#include "recoverycopy.h"
#include "qlcfile.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "cueresume.h"
#include "chaser.h"

void Autosave_Test::initTestCase()
{
    /* Never the user's: App's start-up merges the legacy user data into the
       user folder under HOME, and these tests change autosave settings and
       write recovery files. A home and an INI settings file of our own,
       before App exists. */
    QVERIFY(m_home.isValid());
    m_realHome = qgetenv("HOME");
    m_realProfile = qgetenv("USERPROFILE");
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());   // Windows' user folder
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));

    QSettings settings;
    settings.remove("workspace/autosave");

    m_app = new App();
    m_app->init();
    // GOs here come back to back on purpose: the double-GO guard (its own
    // tests, engine/test/goguard and ui/test/goguardui) is off for them.
    m_app->doc()->showControl()->setGoGuardMs(0);
}

void Autosave_Test::cleanupTestCase()
{
    delete m_app;           // null after quittingLeavesNothingToResume()
    m_app = nullptr;
    qputenv("HOME", m_realHome);
    if (m_realProfile.isEmpty())
        qunsetenv("USERPROFILE");
    else
        qputenv("USERPROFILE", m_realProfile);
}

void Autosave_Test::defaultSettings()
{
    // Default autosave should be enabled with 5 minute interval
    QCOMPARE(m_app->isAutosaveEnabled(), true);
    QCOMPARE(m_app->autosaveInterval(), 5);
}

void Autosave_Test::enableDisable()
{
    // Disable autosave
    m_app->setAutosaveEnabled(false);
    QCOMPARE(m_app->isAutosaveEnabled(), false);

    // Verify it's saved in settings
    QSettings settings;
    QCOMPARE(settings.value("workspace/autosave/enabled").toBool(), false);

    // Re-enable autosave
    m_app->setAutosaveEnabled(true);
    QCOMPARE(m_app->isAutosaveEnabled(), true);
    QCOMPARE(settings.value("workspace/autosave/enabled").toBool(), true);
}

void Autosave_Test::intervalSettings()
{
    // Set a new interval
    m_app->setAutosaveInterval(10);
    QCOMPARE(m_app->autosaveInterval(), 10);

    // Verify it's saved in settings
    QSettings settings;
    QCOMPARE(settings.value("workspace/autosave/interval").toInt(), 10);

    // Test minimum interval (should be clamped to 1)
    m_app->setAutosaveInterval(0);
    QCOMPARE(m_app->autosaveInterval(), 1);

    // Restore default
    m_app->setAutosaveInterval(5);
}

void Autosave_Test::autosaveFilePath()
{
    // When no file is set, should use default location
    m_app->setFileName(QString());
    QString path = m_app->autosaveFilePath();

    // Should end with untitled.qxw.autosave
    QVERIFY(path.endsWith("untitled.qxw.autosave"));

    // Should contain the app's user data directory
    QVERIFY(path.contains(".qlcplus") || path.contains("QLC+") || path.contains("qlcconsole"));
}

void Autosave_Test::autosaveFilePathWithFileName()
{
    // When a file is set, autosave should be next to it
    QString testFile = "/tmp/test_workspace.qxw";
    m_app->setFileName(testFile);

    QString path = m_app->autosaveFilePath();
    // This computer's own: the folder may be synced with another's.
    QVERIFY(!RecoveryCopy::thisComputer().isEmpty());
    QCOMPARE(path, RecoveryCopy::fileName(testFile));
    qputenv("QLC_COMPUTER_NAME", "Branson's Mac");
    QCOMPARE(m_app->autosaveFilePath(), QString("/tmp/test_workspace.qxw.Branson-s-Mac.autosave"));
    qunsetenv("QLC_COMPUTER_NAME");

    // Clean up
    m_app->setFileName(QString());
}

/* qlcconsole's own shows are .qlcc (.qxw is still read, for QLC+ shows):
   saved and opened again, everything is there. */
void Autosave_Test::aQlccShowSavesAndOpensAgain()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("DanceHysteria-test.qlcc");

    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([doc]() { doc->clearContents(); });
    for (int i = 0; i < 3; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QString("Step %1").arg(i + 1));
        f->setChannels(4);
        f->setAddress(quint32(i) * 4);
        QVERIFY(doc->addFixture(f));
    }
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName("US2f");
    g->setSize(QSize(3, 1));
    doc->addFixtureGroup(g);
    for (int i = 0; i < 3; ++i)
        g->assignFixture(quint32(i), QLCPoint(i, 0));
    const QMap<QLCPoint, GroupHead> heads = g->headsMap();
    const QSize size = g->size();

    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QVERIFY(QFile::exists(path));
    QVERIFY(!QFile::exists(path + ".temp"));

    doc->clearContents();
    QCOMPARE(doc->fixtures().size(), 0);
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(doc->fixtures().size(), 3);
    QCOMPARE(doc->fixtureGroups().size(), 1);
    QCOMPARE(doc->fixtureGroups().first()->name(), QString("US2f"));
    QCOMPARE(doc->fixtureGroups().first()->size(), size);
    QCOMPARE(doc->fixtureGroups().first()->headsMap(), heads);
}

/* Opening a show that is not there (renamed .qxw -> .qlcc) is an error, and
   the show already open is left as it was -- not swapped for an empty one. */
void Autosave_Test::aMissingShowFileIsAnErrorNotAnEmptyShow()
{
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([doc]() { doc->clearContents(); });
    Fixture *f = new Fixture(doc);
    f->setName("Kept");
    f->setChannels(1);
    QVERIFY(doc->addFixture(f));

    QTemporaryDir dir;
    const QString missing = dir.filePath("DanceHysteria-0.1.qxw");
    QVERIFY(!QFile::exists(missing));
    QVERIFY(m_app->loadXML(missing) != QFile::NoError);
    QCOMPARE(doc->fixtures().size(), 1);
    QVERIFY(m_app->fileName() != missing);
    QVERIFY(!QFile::exists(missing));       // nothing written in its place
}

/* Answer the next modal message box with @p button (it never shows: nobody
   is there to click it). */
static void answerNextMessageBox(QMessageBox::StandardButton button)
{
    QTimer::singleShot(0, [button]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
        QVERIFY2(box != nullptr, "no message box came up");
        if (box != nullptr)
            box->button(button)->click();
    });
}

static Fixture *addNamedFixture(Doc *doc, const QString &name, quint32 address)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setChannels(2);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

static QStringList fixtureNames(Doc *doc)
{
    QStringList names;
    for (Fixture *f : doc->fixtures())
        names << f->name();
    return names;
}

void Autosave_Test::aModifiedShowWritesARecoveryCopyThatLoadsBack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Recovery.qxw");
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([this, doc]() {
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    m_app->setFileName(show);
    const QString copy = m_app->autosaveFilePath();
    QCOMPARE(copy, RecoveryCopy::fileName(show));

    // Nothing changed: nothing written.
    doc->resetModified();
    m_app->slotAutosave();
    QVERIFY(!QFile::exists(copy));

    // A change: written, beside the show, and the show itself left alone.
    QVERIFY(addNamedFixture(doc, "Added since the save", 0) != nullptr);
    QVERIFY(doc->isModified());
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    QVERIFY(!QFile::exists(copy + ".temp"));
    QVERIFY(!QFile::exists(show));
    QCOMPARE(m_app->fileName(), show);
    QVERIFY2(doc->isModified(), "a recovery copy is not a save");

    // ...and it holds the change.
    doc->clearContents();
    QCOMPARE(doc->fixtures().size(), 0);
    QCOMPARE(m_app->loadXML(copy), QFile::NoError);
    QCOMPARE(fixtureNames(doc), QStringList{ "Added since the save" });

    // Unmodified again: the old copy is not rewritten.
    m_app->setFileName(show);
    doc->resetModified();
    QVERIFY(QFile::remove(copy));
    m_app->slotAutosave();
    QVERIFY(!QFile::exists(copy));
}

/* wfaudit 2026-11-03: a save or autosave that can't be written whole never
   replaces the file it was to replace, and says so: the status chip for an
   autosave, the error (naming the file) for a save. */
void Autosave_Test::aSaveThatCannotWriteKeepsTheShowAndSaysSo()
{
    // A write that doesn't reach the file: not "written whole".
    {
        QTemporaryDir tmp;
        QFile ro(tmp.filePath("ro.xml"));
        QVERIFY(ro.open(QIODevice::WriteOnly));
        ro.write("x");
        ro.close();
        QVERIFY(ro.open(QIODevice::ReadOnly));
        QVERIFY(!App::writtenWhole(&ro, QByteArray(64, 'a')));
        ro.close();
        QFile ok(tmp.filePath("ok.xml"));
        QVERIFY(ok.open(QIODevice::WriteOnly));
        QVERIFY(App::writtenWhole(&ok, QByteArray(64, 'a')));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath("locked");
    QVERIFY(QDir().mkpath(folder));
    const QString show = folder + "/Kept.qxw";
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([this, doc, folder]() {
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    QVERIFY(addNamedFixture(doc, "First", 0) != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    const QByteArray before = [&]() {
        QFile f(show);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }();
    QVERIFY(!before.isEmpty());

    // The folder can't be written any more (a locked share, a full volume).
    QVERIFY(QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    {
        QFile probe(folder + "/probe");
        if (probe.open(QIODevice::WriteOnly))
        {
            probe.close();
            probe.remove();
            QSKIP("this account writes into a read-only folder (root): nothing to test");
        }
    }
    QVERIFY(addNamedFixture(doc, "Second", 10) != nullptr);
    QVERIFY(m_app->saveXML(show) != QFile::NoError);
    {
        QFile f(show);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), before);          // the show on disk as it was
    }
    QVERIFY(doc->isModified());

    // The autosave beside it can't be written either: the chip says so.
    m_app->setFileName(show);
    m_app->slotAutosave();
    QVERIFY(m_app->m_statusDirtyLabel != nullptr);
    QCOMPARE(m_app->m_statusDirtyLabel->text(), QString("⚠ Autosave failed"));
    QVERIFY(m_app->m_statusDirtyLabel->toolTip().contains("Save the show"));
}

/* 0.7 review 2026-12-29: two apps saving one show in the same moment left no
   show at all. Each removed the old file before renaming its own, and both
   wrote the one Show.qlcc.temp. */
void Autosave_Test::thereIsAShowOnDiskAllThroughASave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Always.qlcc");
    auto tidy = qScopeGuard([this]() { m_app->clearDocument(); });
    m_app->clearDocument();
    QVERIFY(addNamedFixture(m_app->doc(), "Saved", 0) != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);

    // The other app's temporary file, by the name both used, is not in the way.
    QVERIFY(QDir().mkpath(show + ".temp"));
    std::atomic<bool> done{ false };
    std::atomic<int> gone{ 0 }, looks{ 0 };
    std::thread watch([&]() {
        while (!done)
        {
            if (!QFile::exists(show))
                ++gone;
            ++looks;
        }
    });
    QFile::FileError error = QFile::NoError;
    for (int i = 0; i < 40 && error == QFile::NoError; ++i)
        error = m_app->saveXML(show);
    done = true;
    watch.join();
    QCOMPARE(error, QFile::NoError);
    QVERIFY(looks > 100);
    QCOMPARE(gone.load(), 0);
    QVERIFY(QDir().rmdir(show + ".temp"));
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{ "Always.qlcc" });
}

void Autosave_Test::aPastedInvisibleCharacterNeverStopsASave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Pasted.qlcc");
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    auto tidy = qScopeGuard([this]() { m_app->clearDocument(); });

    // As it comes in: a field keeps what was pasted, and shows nothing of it.
    QLineEdit field;
    QGuiApplication::clipboard()->setText(QStringLiteral("House") + QChar(0x0b) + QStringLiteral("to half"));
    field.paste();
    QCOMPARE(field.text().size(), 13);
    const QStringList names = { field.text(), QStringLiteral("Feed") + QChar(0x0c) + QStringLiteral("er"),
                                QStringLiteral("Half") + QChar(0xd83d) + QStringLiteral("smile"),
                                QStringLiteral("No") + QChar(0xffff) + QStringLiteral("char") };
    for (int i = 0; i < names.size(); ++i)
        QVERIFY(addNamedFixture(doc, names.at(i), i * 10) != nullptr);

    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    QVERIFY(!doc->isModified());
    doc->setModified();
    m_app->slotAutosave();
    QVERIFY(m_app->m_statusDirtyLabel != nullptr);
    QVERIFY(m_app->m_statusDirtyLabel->text() != QString("⚠ Autosave failed"));
    const QString copy = m_app->autosaveFilePath();
    QVERIFY(QFile::exists(copy));

    // Everything is in both, less the characters.
    const QStringList kept = { "Feeder", "Halfsmile", "Houseto half", "Nochar" };
    for (const QString &file : { show, copy })
    {
        m_app->clearDocument();
        QCOMPARE(m_app->loadXML(file), QFile::NoError);
        QVERIFY(m_app->damagedFile().isEmpty());
        QStringList got = fixtureNames(doc);
        got.sort();
        QCOMPARE(got, kept);
    }
}

void Autosave_Test::anUntitledShowsRecoveryCopyIsWhereStartUpLooks()
{
    Doc *doc = m_app->doc();
    doc->clearContents();
    m_app->setFileName(QString());
    const QString copy = m_app->autosaveFilePath();
    auto tidy = qScopeGuard([doc, copy]() {
        QFile::remove(copy);
        doc->clearContents();
        doc->resetModified();
    });
    // In this test's own home, never the user's.
    QVERIFY2(copy.startsWith(m_home.path()), qPrintable(copy));
    QFile::remove(copy);

    QVERIFY(addNamedFixture(doc, "Never saved", 0) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    QCOMPARE(QFileInfo(copy).fileName(), QString("untitled.qxw.autosave"));

    doc->clearContents();
    QCOMPARE(m_app->loadXML(copy), QFile::NoError);
    QCOMPARE(fixtureNames(doc), QStringList{ "Never saved" });
}

void Autosave_Test::aRecoveryFileIsKeptWhenThereIsNobodyToAsk()
{
    /* The prompt itself cannot be reached from here: checkAutosaveRecovery()
       returns before asking on the offscreen platform, whatever the
       environment says, so recovering (load, then Save As) is untested. */
    QVERIFY(QGuiApplication::platformName() == QLatin1String("offscreen")
            || qEnvironmentVariableIsSet("QLC_NO_RECOVERY_PROMPT"));

    Doc *doc = m_app->doc();
    doc->clearContents();
    m_app->setFileName(QString());
    const QString copy = m_app->autosaveFilePath();
    auto tidy = qScopeGuard([doc, copy]() {
        QFile::remove(copy);
        doc->clearContents();
        doc->resetModified();
    });
    QVERIFY(addNamedFixture(doc, "From last time", 0) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    const QByteArray before = [&copy]() {
        QFile f(copy);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }();
    QVERIFY(!before.isEmpty());

    // This session's show, then the start-up check.
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "Open now", 10) != nullptr);
    doc->resetModified();
    m_app->checkAutosaveRecovery();

    QCOMPARE(fixtureNames(doc), QStringList{ "Open now" });     // not swapped
    QVERIFY(!doc->isModified());
    QVERIFY2(QFile::exists(copy), "kept for a session that can ask");
    QFile f(copy);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), before);
}

void Autosave_Test::savingOrDiscardingRemovesTheRecoveryCopy()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Saved.qxw");
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([this, doc]() {
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    m_app->setFileName(show);
    const QString copy = m_app->autosaveFilePath();

    // File ▸ Save: the show written, the copy gone.
    QVERIFY(addNamedFixture(doc, "Saved", 0) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(QFile::exists(show));
    QVERIFY(!doc->isModified());
    QVERIFY2(!QFile::exists(copy), "a saved show keeps no recovery copy");

    // Changed again, then "Don't save" when asked: discarded on purpose, so
    // it is not offered back at the next start either.
    QVERIFY(addNamedFixture(doc, "Thrown away", 10) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    answerNextMessageBox(QMessageBox::Discard);
    QVERIFY(m_app->saveModifiedDoc("Close"));
    QVERIFY2(!QFile::exists(copy), "a discarded show keeps no recovery copy");

    // Cancel keeps it: nothing was decided.
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copy));
    answerNextMessageBox(QMessageBox::Cancel);
    QVERIFY(!m_app->saveModifiedDoc("Close"));
    QVERIFY(QFile::exists(copy));
    m_app->removeAutosaveFile();
    QVERIFY(!QFile::exists(copy));
}

/*****************************************************************************
 * A saved show's autosave, offered when the show is opened
 *****************************************************************************/

/* Each time a modal window is up, hand it to @p act until act says it is
   done (after a minute of wall-clock time -- not a tick count, which a loaded
   machine stretches -- it closes what is up and stops, so a missing prompt
   fails, not hangs). */
static void onModal(std::function<bool(QWidget *)> act)
{
    QTimer *t = new QTimer;
    t->setInterval(10);
    auto clock = std::make_shared<QElapsedTimer>();
    clock->start();
    QObject::connect(t, &QTimer::timeout, t, [t, act, clock]() {
        QWidget *w = modalOrFixtureEditor();
        // Not again from inside act() (a shot pumps events)
        t->stop();
        if (w != nullptr && act(w))
        {
            t->deleteLater();
        }
        else if (clock->hasExpired(60000))
        {
            // Never a hang: whatever is still up is closed, and the test
            // fails on what it then finds.
            if (QDialog *d = qobject_cast<QDialog *>(modalOrFixtureEditor()))
                d->reject();
            t->deleteLater();
        }
        else
        {
            t->start();
        }
    });
    t->start();
}

static QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static void writeFile(const QString &path, const QByteArray &what)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(f.write(what), qint64(what.size()));
}

static void setModified(const QString &path, const QDateTime &when)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(when, QFileDevice::FileModificationTime));
    f.close();
}

/* QLC_AUTOSAVE_SHOTS (not QLC_SHOT_DIR: App runs a shot scenario of its
   own after a load when that is set): @p prompt over @p behind (or alone on a plain "desktop"),
   at the three sizes, as autosave-<name>-<size>.png */
static void shootPrompt(App *app, QWidget *prompt, const QString &name, bool onTheApp)
{
    const QString dir = qEnvironmentVariable("QLC_AUTOSAVE_SHOTS");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    const QList<QPair<QSize, QString> > sizes = { { QSize(1024, 640), "1024x640" },
                                                  { QSize(1280, 800), "1280x800" },
                                                  { QSize(1920, 1080), "1920x1080" } };
    for (const auto &sz : sizes)
    {
        QPixmap shot(sz.first);
        shot.fill(QColor(60, 60, 64));
        if (onTheApp)
        {
            app->resize(sz.first);
            for (int i = 0; i < 5; ++i)
                QCoreApplication::processEvents();
            shot = app->grab();
        }
        prompt->adjustSize();
        for (int i = 0; i < 5; ++i)
            QCoreApplication::processEvents();
        const QPixmap box = prompt->grab();
        QPainter p(&shot);
        p.drawPixmap((shot.width() - box.width()) / 2, (shot.height() - box.height()) / 3, box);
        p.end();
        QVERIFY(shot.save(QStringLiteral("%1/autosave-%2-%3.png").arg(dir, name, sz.second)));
    }
}

/* The recovery copy this computer writes for @a show */
static QString copyOf(const QString &show)
{
    return RecoveryCopy::fileName(show);
}

/* A saved show of one fixture, "Saved", and an autosave a minute newer that
   also has "Since the save", as the app left it when it stopped. The doc is
   left empty and unmodified. */
static void makeShowWithNewerAutosave(App *app, const QString &show)
{
    Doc *doc = app->doc();
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "Saved", 0) != nullptr);
    QCOMPARE(app->saveXML(show), QFile::NoError);
    QVERIFY(addNamedFixture(doc, "Since the save", 10) != nullptr);
    QVERIFY(doc->isModified());
    app->slotAutosave();
    QVERIFY(QFile::exists(copyOf(show)));
    const QDateTime now = QDateTime::currentDateTime();
    setModified(show, now.addSecs(-120));
    setModified(copyOf(show), now.addSecs(-60));
    // The app started again: what is there is not this run's.
    app->clearDocument();
}

/* The next recovery question, answered with the button named @a button:
   what it said, and which button Return would have pressed. */
struct Asked
{
    int times = 0;
    QString text;
    QString detail;
    QString preferred;
};

static void answerRecovery(App *app, const QString &button, Asked *asked, const QString &shot = QString())
{
    onModal([app, button, asked, shot](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("RecoverAutosave"))
            return false;
        ++asked->times;
        asked->text = box->text();
        asked->detail = box->informativeText();
        asked->preferred = box->defaultButton() != nullptr ? box->defaultButton()->objectName() : QString();
        if (!shot.isEmpty())
            shootPrompt(app, box, shot, true);
        box->findChild<QPushButton *>(button)->click();
        return true;
    });
}

/* Until it goes, this app is on the computer called @a name: one of the two
   that have the show's folder. */
struct OnComputer
{
    explicit OnComputer(const QByteArray &name) { qputenv("QLC_COMPUTER_NAME", name); }
    ~OnComputer() { qunsetenv("QLC_COMPUTER_NAME"); }
};

static QAction *recentAction(const QString &path)
{
    static QAction action;
    action.setText(path);
    return &action;
}

/* A show open on the desk ("Kept", saved as Kept.qlcc) and a folder "Shows"
   beside it with a show inside: what a refused open must leave alone. */
struct FolderCase
{
    QTemporaryDir dir;
    QString show, folder, inside;
    QStringList folderEntries;
};

static void keepAShowOpen(App *app, FolderCase &c)
{
    QVERIFY(c.dir.isValid());
    c.show = c.dir.filePath("Kept.qlcc");
    c.folder = c.dir.filePath("Shows");
    c.inside = QDir(c.folder).filePath("Inside.qlcc");
    Doc *doc = app->doc();
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "Kept", 0) != nullptr);
    QCOMPARE(app->saveXML(c.show), QFile::NoError);
    QVERIFY(QDir().mkpath(c.folder));
    QFile f(c.inside);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.close();
    c.folderEntries = QDir(c.folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    QCOMPARE(app->fileName(), c.show);
    QVERIFY(!doc->isModified());
}

/* Nothing was cleared, read or written: the show on the desk, its name, the
   folder's contents. */
static void verifyNothingTouched(App *app, const FolderCase &c)
{
    QCOMPARE(fixtureNames(app->doc()), QStringList{ "Kept" });
    QCOMPARE(app->fileName(), c.show);
    QVERIFY(!app->doc()->isModified());
    QCOMPARE(QDir(c.folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
             c.folderEntries);
    QCOMPARE(QFileInfo(c.inside).size(), qint64(0));
    QVERIFY(!QFile::exists(c.folder + ".autosave"));
}

static QString canon(const QString &path)
{
    return QFileInfo(path).canonicalFilePath();
}

static const char *kFolderRefusal =
    "“Shows” is a folder, not a show. Choose a show file (.qlcc or .qxw) inside it.";

void Autosave_Test::aFolderIsNotAShow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath("Shows");
    QVERIFY(QDir().mkpath(folder));
    const QString show = dir.filePath("Real.qlcc");
    QFile f(show);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.close();

    QCOMPARE(App::showPathRefusal(folder), QString::fromUtf8(kFolderRefusal));
    QCOMPARE(App::showPathRefusal(folder + "/"), QString::fromUtf8(kFolderRefusal));
    QCOMPARE(App::showPathOpenFolder(folder), QFileInfo(folder).absoluteFilePath());
    // A folder named like a show is still a folder (a show is one file).
    const QString named = dir.filePath("Looks.qlcc");
    QVERIFY(QDir().mkpath(named));
    QVERIFY(App::showPathRefusal(named).startsWith(QString::fromUtf8("“Looks.qlcc” is a folder")));

    const QString gone = dir.filePath("Gone.qlcc");
    QCOMPARE(App::showPathRefusal(gone),
             QString::fromUtf8("“Gone.qlcc” is not there any more: it was moved, renamed or deleted."));
    QCOMPARE(App::showPathOpenFolder(gone), QFileInfo(dir.path()).absoluteFilePath());
    QCOMPARE(App::showPathOpenFolder(dir.filePath("NoSuchFolder/Gone.qlcc")), QString());

    QCOMPARE(App::showPathRefusal(show), QString());       // a file: loadXML()'s
    QCOMPARE(App::showPathRefusal(QString()), QString());
    QVERIFY(!QFile::exists(gone));
}

void Autosave_Test::fileOpenGoesIntoAFolderAndNeverOpensOne()
{
    FolderCase c;
    keepAShowOpen(m_app, c);
    auto tidy = qScopeGuard([this]() {
        m_app->doc()->clearContents();
        m_app->doc()->resetModified();
        m_app->setFileName(QString());
    });

    int mode = -1;
    bool stayedOpen = false;
    QString wentInto, refused, other;
    onModal([&](QWidget *w) {
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            QLineEdit *name = fd->findChild<QLineEdit *>("fileNameEdit");
            if (name == nullptr)
            {
                other = "no name field";
                fd->reject();
                return true;
            }
            mode = int(fd->fileMode());
            // Only what is typed: the open show, selected in the list, not.
            for (QAbstractItemView *v : fd->findChildren<QAbstractItemView *>())
                if (v->selectionModel() != nullptr)
                    v->selectionModel()->clear();
            // Open on a folder: gone into, the dialog still up.
            name->setText(c.folder);
            static_cast<QDialog *>(fd)->accept();      // QFileDialog::accept()
            stayedOpen = fd->isVisible() && fd->result() != QDialog::Accepted;
            wentInto = fd->directory().absolutePath();
            // A folder handed back anyway (as a panel could): forced past
            // QFileDialog's own check, so slotFileOpen() must refuse it.
            name->setText(c.folder);
            fd->QDialog::accept();
            return false;
        }
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr)
            return false;
        if (box->objectName() == QLatin1String("NotAShow"))
        {
            refused = box->text();
            box->findChild<QPushButton *>("Close")->click();
        }
        else
        {
            other = box->text();
            box->reject();
        }
        return true;
    });
    QCOMPARE(m_app->slotFileOpen(), QFile::NoError);

    QCOMPARE(mode, int(QFileDialog::ExistingFile));
    QVERIFY2(stayedOpen, "a folder chosen in the dialog closed it");
    QCOMPARE(canon(wentInto), canon(c.folder));
    QVERIFY2(other.isEmpty(), qPrintable(other));
    QCOMPARE(refused, QString::fromUtf8(kFolderRefusal));
    verifyNothingTouched(m_app, c);

    // Import ▸ a show file: the same dialog, an existing file only.
    m_app->m_workingDirectory = QDir(c.dir.path());
    int importMode = -1;
    onModal([&](QWidget *w) {
        QFileDialog *fd = qobject_cast<QFileDialog *>(w);
        if (fd == nullptr)
            return false;
        importMode = int(fd->fileMode());
        fd->reject();
        return true;
    });
    QCOMPARE(m_app->pickImportFile("Import", QStringList{ "Workspaces (*.qlcc *.qxw)" }), QString());
    QCOMPARE(importMode, int(QFileDialog::ExistingFile));
}

void Autosave_Test::aFileThatIsNoShowLeavesTheOpenOne()
{
    FolderCase c;
    keepAShowOpen(m_app, c);
    auto tidy = qScopeGuard([this]() {
        m_app->doc()->clearContents();
        m_app->doc()->resetModified();
        m_app->setFileName(QString());
    });
    const auto file = [&c](const QString &name, const QByteArray &contents) {
        QFile f(c.dir.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(contents) != contents.size())
            return QString();
        return f.fileName();
    };
    const QByteArray head("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    const QList<QPair<QString, QString>> cases = {
        { file("Empty.qlcc", QByteArray()),
          "“Empty.qlcc” is empty: it has 0 bytes. The copy or save that made it never finished." },
        { file("Picture.qlcc", QByteArray::fromHex("89504e470d0a1a0a0000000d49484452")),
          "“Picture.qlcc” is not a show: nothing in it can be read as one." },
        { file("Spot.qlcc", head + "<!DOCTYPE FixtureDefinition>\n<FixtureDefinition/>\n"),
          "“Spot.qlcc” is a fixture definition, not a show." },
        { file("Kept.qlcv", head + "<!DOCTYPE QlcVenues>\n<QlcVenues/>\n"),
          "“Kept.qlcv” keeps a show's venues. Open the show beside it: they come with it." },
        { file("Page.qlcc", "<html><body>Sign in to download</body></html>"), "“Page.qlcc” is not a show." },
        { file("Zeros.qlcc", QByteArray(4096, '\0')),
          "“Zeros.qlcc” is not a show: nothing in it can be read as one." },
    };
    QStringList said;
    for (const auto &one : cases)
    {
        QVERIFY(!one.first.isEmpty());
        said.clear();
        onModal([&said](QWidget *w) {
            QMessageBox *box = qobject_cast<QMessageBox *>(w);
            if (box == nullptr)
                return false;
            said << box->text();
            box->accept();
            return true;
        });
        m_app->slotRecentFileClicked(recentAction(one.first));
        QCOMPARE(said, QStringList{ one.second });
        verifyNothingTouched(m_app, c);
        // By name (-o, a page's upload): the same, with no question.
        QCOMPARE(m_app->loadXML(one.first), QFile::ReadError);
        QCOMPARE(m_app->m_loadRefusal, one.second);
        verifyNothingTouched(m_app, c);
    }

    // A save that failed says what stays, whatever it failed at.
    for (QFile::FileError error : { QFile::WriteError, QFile::PermissionsError, QFile::RenameError })
    {
        said.clear();
        onModal([&said](QWidget *w) {
            QMessageBox *box = qobject_cast<QMessageBox *>(w);
            if (box == nullptr)
                return false;
            said << box->text();
            box->accept();
            return true;
        });
        QVERIFY(!m_app->handleFileError(error, c.show));
        QCOMPARE(said.size(), 1);
        QVERIFY2(said.first().contains("The copy already on disk was kept as it was"), qPrintable(said.first()));
        QVERIFY2(!said.first().contains("unknown", Qt::CaseInsensitive), qPrintable(said.first()));
    }
}

void Autosave_Test::openRecentOnAFolderRefusesItAndOffersOpenThere()
{
    FolderCase c;
    keepAShowOpen(m_app, c);
    auto tidy = qScopeGuard([this]() {
        m_app->doc()->clearContents();
        m_app->doc()->resetModified();
        m_app->setFileName(QString());
    });
    // Modified: the refusal comes before the save question, not after it.
    QVERIFY(addNamedFixture(m_app->doc(), "Unsaved", 10) != nullptr);
    QVERIFY(m_app->doc()->isModified());

    QString refused, other, openedIn;
    bool offered = false;
    bool saveAskedAfter = false;
    onModal([&](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr)
            return false;
        if (box->objectName() == QLatin1String("NotAShow"))
        {
            refused = box->text();
            QPushButton *open = box->findChild<QPushButton *>("OpenInFolder");
            offered = open != nullptr && open->text() == QString::fromUtf8("Open…");
            if (open != nullptr)
                open->click();
            else
                box->reject();
            return open == nullptr;
        }
        // File ▸ Open's save question, after the refusal: Cancel.
        if (!refused.isEmpty() && box->button(QMessageBox::Cancel) != nullptr)
        {
            saveAskedAfter = true;
            box->button(QMessageBox::Cancel)->click();
            return true;
        }
        other = box->text();
        box->reject();
        return true;
    });
    m_app->slotRecentFileClicked(recentAction(c.folder));

    QCOMPARE(refused, QString::fromUtf8(kFolderRefusal));
    QVERIFY2(offered, "no Open… in the folder");
    QVERIFY2(other.isEmpty(), qPrintable(other));
    QVERIFY(saveAskedAfter);
    QCOMPARE(fixtureNames(m_app->doc()), (QStringList{ "Kept", "Unsaved" }));
    QCOMPARE(m_app->fileName(), c.show);
    QCOMPARE(QDir(c.folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
             c.folderEntries);

    // Saved again, then Open… goes straight to the dialog, in the folder.
    m_app->doc()->resetModified();
    other.clear();
    refused.clear();
    onModal([&](QWidget *w) {
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            openedIn = fd->directory().absolutePath();
            fd->reject();
            return true;
        }
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr)
            return false;
        if (box->objectName() == QLatin1String("NotAShow"))
        {
            refused = box->text();
            box->findChild<QPushButton *>("OpenInFolder")->click();
            return false;
        }
        other = box->text();
        box->reject();
        return true;
    });
    m_app->slotRecentFileClicked(recentAction(c.folder));
    QCOMPARE(refused, QString::fromUtf8(kFolderRefusal));
    QVERIFY2(other.isEmpty(), qPrintable(other));
    QCOMPARE(canon(openedIn), canon(c.folder));
    QCOMPARE(fixtureNames(m_app->doc()), (QStringList{ "Kept", "Unsaved" }));
    QCOMPARE(m_app->fileName(), c.show);

    // An entry that is gone: the same refusal, Open… in the folder it was in.
    const QString gone = c.dir.filePath("Gone.qlcc");
    refused.clear();
    openedIn.clear();
    onModal([&](QWidget *w) {
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            openedIn = fd->directory().absolutePath();
            fd->reject();
            return true;
        }
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("NotAShow"))
            return false;
        refused = box->text();
        box->findChild<QPushButton *>("OpenInFolder")->click();
        return false;
    });
    m_app->slotRecentFileClicked(recentAction(gone));
    QCOMPARE(refused, QString::fromUtf8("“Gone.qlcc” is not there any more: it was moved, renamed or deleted."));
    QCOMPARE(canon(openedIn), canon(c.dir.path()));
    QVERIFY(!QFile::exists(gone));
    QCOMPARE(m_app->fileName(), c.show);
}

void Autosave_Test::startUpWithAFolderSaysSoAndOpensNothing()
{
    FolderCase c;
    keepAShowOpen(m_app, c);
    auto tidy = qScopeGuard([this]() {
        m_app->hideViewNotice();
        m_app->doc()->clearContents();
        m_app->doc()->resetModified();
        m_app->setFileName(QString());
    });
    QVERIFY(m_app->m_viewNoticeText != nullptr);

    m_app->openShowAtStart(c.folder);
    QTRY_COMPARE(m_app->m_viewNoticeText->text(), QString::fromUtf8(kFolderRefusal));
    QVERIFY(!m_app->m_viewNotice->isHidden());
    QVERIFY(!m_app->m_viewNoticeButton->isHidden());
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString::fromUtf8("Open…"));
    verifyNothingTouched(m_app, c);

    // Open… in the bar: File ▸ Open, in that folder.
    QString openedIn;
    onModal([&](QWidget *w) {
        QFileDialog *fd = qobject_cast<QFileDialog *>(w);
        if (fd == nullptr)
            return false;
        openedIn = fd->directory().absolutePath();
        fd->reject();
        return true;
    });
    m_app->m_viewNoticeButton->click();
    QCOMPARE(canon(openedIn), canon(c.folder));
    QVERIFY(m_app->m_viewNotice->isHidden());
    verifyNothingTouched(m_app, c);

    // -o with a show that is gone: said, never made.
    const QString gone = c.dir.filePath("Gone.qlcc");
    m_app->openShowAtStart(gone);
    QTRY_COMPARE(m_app->m_viewNoticeText->text(),
                 QString::fromUtf8("“Gone.qlcc” is not there any more: it was moved, renamed or deleted."));
    QVERIFY(!QFile::exists(gone));
    verifyNothingTouched(m_app, c);
}

/* The copy written half a minute after an edit went through the show's own
   save, which knows a .qlcc by its name -- and "Show.qlcc.autosave" is not
   one: the definitions and scripts the show carries were left out, and a
   recovered show saved again had lost them. Neither copy had the level, the
   features or the tabs. */
void Autosave_Test::aRecoveryCopyCarriesWhatTheShowDoes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Carries.qlcc");
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([this, doc]() {
        ShowLevel::instance()->setLevel(ShowLevel::Standard);
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });

    // A light whose definition is only on this computer.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Autosave"));
    def->setModel(QStringLiteral("Home Made"));
    def->setType(QLCFixtureDef::Dimmer);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Dimmer"));
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    const QString qxf = dir.filePath("home-made.qxf");
    QCOMPARE(def->saveXML(qxf), QFile::NoError);
    def->setDefinitionSourceFile(qxf);
    def->setSource(QLCFixtureDef::Local);
    QVERIFY(doc->fixtureDefCache()->addFixtureDef(def));
    Fixture *f = new Fixture(doc);
    f->setName(QStringLiteral("Mine"));
    f->setFixtureDefinition(def, mode);
    f->setAddress(0);
    QVERIFY(doc->addFixture(f));
    ShowLevel::instance()->setLevel(ShowLevel::Student);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    QVERIFY(contents(show).contains("<Embedded>"));
    QVERIFY(contents(show).contains("Level=\"student\""));

    const QString copy = m_app->autosaveFilePath();
    // The copy after an edit, then the interval's: each the whole show.
    for (int which = 0; which < 2; ++which)
    {
        QFile::remove(copy);
        doc->setModified();
        if (which == 0)
            emit doc->needAutosave();
        else
            m_app->slotAutosave();
        const QByteArray got = contents(copy);
        QVERIFY(!got.isEmpty());
        QVERIFY2(got.contains("<Embedded>") && got.contains("Home Made"),
                 which == 0 ? "after an edit" : "on the interval");
        QVERIFY2(got.contains("Level=\"student\""), which == 0 ? "after an edit" : "on the interval");
    }
}

void Autosave_Test::aSavedShowsNewerAutosaveIsOfferedAndRecovered()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Recover.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this, doc]() {
        App::s_askRecoveryOffscreen = false;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    const QByteArray copy = contents(copyOf(show));

    QString asked;
    onModal([&asked](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("RecoverAutosave"))
            return false;
        asked = box->windowTitle() + "|" + box->text() + "|" + box->informativeText();
        box->findChild<QPushButton *>("Recover")->click();
        return true;
    });
    m_app->slotRecentFileClicked(recentAction(show));

    // A message box has no title on a Mac (Qt leaves it out there)
#ifndef Q_OS_MACOS
    QVERIFY2(asked.startsWith("Recover Unsaved Changes|"), qPrintable(asked));
#endif
    QVERIFY2(asked.contains("|Recover the unsaved changes from "), qPrintable(asked));
    QVERIFY2(asked.contains("qlcconsole stopped before they were saved. Recover.qlcc was last saved"), qPrintable(asked));
    QVERIFY(asked.contains("Open the Saved Show leaves them out, and keeps them beside it as Recover.qlcc.autosave-"));
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "Since the save" }));
    QCOMPARE(m_app->fileName(), show);                  // the show, not the copy
    QVERIFY2(doc->isModified(), "recovered work is not saved yet");
    QCOMPARE(contents(copyOf(show)), copy);       // kept until the save

    // Save writes the show itself, and the copy goes.
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!doc->isModified());
    QVERIFY(!QFile::exists(copyOf(show)));
    doc->clearContents();
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "Since the save" }));
}

void Autosave_Test::openTheSavedShowKeepsTheAutosaveAside()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Aside.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this, doc]() {
        App::s_askRecoveryOffscreen = false;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    const QByteArray copy = contents(copyOf(show));
    const QDateTime when = QFileInfo(copyOf(show)).lastModified();
    const QString kept = RecoveryCopy::keptName(show, when);
    QCOMPARE(QFileInfo(kept).fileName(),
             "Aside.qlcc.autosave-" + when.toString("yyyyMMdd-HHmmss"));

    // The show open now, as File ▸ Open finds it
    QVERIFY(addNamedFixture(doc, "Open now", 0) != nullptr);
    doc->resetModified();

    // File ▸ Open: the file chosen, then the question.
    bool chosen = false;
    bool asked = false;
    onModal([&](QWidget *w) {
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            /* The show is TYPED IN, not picked out of the view: the dialog
               reads its folder on another thread, and on a loaded host that
               read is what never finished inside the minute -- the dialog
               kept reporting the old folder's selection, so the test waited
               it out and Open was cancelled (the gate's longest-standing
               flake: 2026-11-08, 11-16, 11-22). An absolute path in the name
               field is what accept() resolves, with no folder read in it. */
            if (QLineEdit *name = fd->findChild<QLineEdit *>("fileNameEdit"))
                name->setText(show);
            else
                fd->selectFile(show);       // no name field: not Qt's own dialog
            chosen = true;
            static_cast<QDialog *>(fd)->accept();
            return false;
        }
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("RecoverAutosave"))
            return false;
        asked = true;
        shootPrompt(m_app, box, "file-open", true);
        box->findChild<QPushButton *>("OpenSavedShow")->click();
        return true;
    });
    QCOMPARE(m_app->slotFileOpen(), QFile::NoError);

    QVERIFY(chosen);
    QVERIFY(asked);
    QCOMPARE(fixtureNames(doc), QStringList{ "Saved" });
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(!doc->isModified());
    QVERIFY2(!QFile::exists(copyOf(show)), "moved aside, not written over");
    QVERIFY(QFile::exists(kept));
    QCOMPARE(contents(kept), copy);
}

void Autosave_Test::atStartUpItIsAskedInTheStartUpWindow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("StartUp.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    StartupWindow *window = new StartupWindow(3);
    auto tidy = qScopeGuard([this, doc, window]() {
        App::s_askRecoveryOffscreen = false;
        m_app->m_startupWindow = nullptr;
        delete window;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    window->beginStep("Loading");
    window->show();
    m_app->m_startupWindow = window;

    // Inline: buttons in the start-up window, no second window.
    QStringList offered;
    QTimer poll;
    poll.setInterval(10);
    connect(&poll, &QTimer::timeout, this, [&]() {
        QWidget *row = window->findChild<QWidget *>("StartupQuestion");
        // Its layout shows it by a posted event: a tick can come before that.
        if (row == nullptr || !row->isVisible())
            return;
        poll.stop();
        QVERIFY(qobject_cast<QMessageBox *>(modalOrFixtureEditor()) == nullptr);
        for (QPushButton *b : row->findChildren<QPushButton *>())
            offered << b->text();
        QLabel *label = row->findChild<QLabel *>();
        QVERIFY(label != nullptr && label->text().startsWith("Recover the unsaved changes from "));
        // What each answer does, whole: it was one line of the log, cut off.
        QLabel *more = row->findChild<QLabel *>("StartupQuestionDetail");
        QVERIFY(more != nullptr && more->isVisible());
        QVERIFY2(more->text().contains("Open the Saved Show leaves them out, and keeps them beside it as "),
                 qPrintable(more->text()));
        QCoreApplication::processEvents();
        for (QLabel *l : { label, more })
        {
            const QRect at(l->mapTo(window, QPoint(0, 0)), l->size());
            QVERIFY2(l->height() >= l->heightForWidth(l->width()) && window->rect().contains(at),
                     qPrintable(QString("%1 px of %2: %3").arg(l->height()).arg(l->heightForWidth(l->width())).arg(l->text())));
        }
        shootPrompt(m_app, window, "startup", false);
        for (QPushButton *b : row->findChildren<QPushButton *>())
            if (b->text() == QLatin1String("Recover"))
                b->click();
    });
    poll.start();
    QString recover;
    const App::RecoveryChoice choice = m_app->askAboutAutosave(show, &recover);
    QCOMPARE(offered, (QStringList{ "Recover", "Open the Saved Show", "Cancel" }));
    QCOMPARE(choice, App::RecoverAutosave);
    // Answered: the log is back in its place.
    QVERIFY(window->findChild<QWidget *>("StartupQuestion") == nullptr);
    QCOMPARE(recover, copyOf(show));
    QCOMPARE(m_app->loadShowFile(show, recover), QFile::NoError);
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "Since the save" }));
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(doc->isModified());
    // And the show says what it opened, with the way to keep it.
    QVERIFY(m_app->m_viewNotice->property("wanted").toBool());
    QCOMPARE(m_app->m_viewNoticeText->text(), QString("Your unsaved changes are back: Save keeps them."));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Save"));
}

void Autosave_Test::cancelOpensNothing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Cancel.qlcc");
    const QString open = dir.filePath("Open.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this, doc]() {
        App::s_askRecoveryOffscreen = false;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    const QByteArray copy = contents(copyOf(show));
    const QDateTime stamp = QFileInfo(copyOf(show)).lastModified();
    QVERIFY(addNamedFixture(doc, "Open now", 0) != nullptr);
    QCOMPARE(m_app->saveXML(open), QFile::NoError);
    QCOMPARE(m_app->fileName(), open);

    onModal([](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("RecoverAutosave"))
            return false;
        box->findChild<QPushButton *>("Cancel")->click();
        return true;
    });
    m_app->slotRecentFileClicked(recentAction(show));

    QCOMPARE(fixtureNames(doc), QStringList{ "Open now" });
    QCOMPARE(m_app->fileName(), open);
    QCOMPARE(contents(copyOf(show)), copy);
    QCOMPARE(QFileInfo(copyOf(show)).lastModified(), stamp);
    QCOMPARE(QDir(dir.path()).entryList(QStringList() << "Cancel.qlcc.autosave-*").size(), 0);
}

void Autosave_Test::anOlderOrSameAutosaveIsNotOffered()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Older.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this, doc]() {
        App::s_askRecoveryOffscreen = false;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    // Any box that came up would be a failure: say so and close it.
    bool boxed = false;
    QTimer watch;
    watch.setInterval(10);
    connect(&watch, &QTimer::timeout, this, [&boxed]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor()))
        {
            boxed = true;
            box->reject();
        }
    });
    watch.start();

    // An older build's and another computer's, older than the show and not
    // made from it: the show has moved on, so not offered, and left alone.
    makeShowWithNewerAutosave(m_app, show);
    const QDateTime now = QDateTime::currentDateTime();
    const QString old = show + ".autosave";
    QByteArray elsewhere = contents(copyOf(show));
    elsewhere.replace("AutosaveOf=\"", "AutosaveOf=\"0");
    QByteArray unmarked = elsewhere;
    unmarked.replace(" AutosaveBy=\"", " Was=\"");
    elsewhere.replace("AutosaveBy=\"", "AutosaveBy=\"0");
    QVERIFY(QFile::remove(copyOf(show)));
    writeFile(old, unmarked);
    writeFile(show + ".ender.autosave", elsewhere);
    setModified(old, now.addSecs(-300));
    setModified(show + ".ender.autosave", now.addSecs(-300));
    QVERIFY(RecoveryCopy::read(show + ".ender.autosave").fromAnotherComputer());
    QCOMPARE(RecoveryCopy::beside(show).size(), 2);
    QCOMPARE(RecoveryCopy::pending(show).size(), 0);
    QString recover;
    QCOMPARE(m_app->askAboutAutosave(show, &recover), App::NoRecovery);
    QCOMPARE(contents(old), unmarked);
    QCOMPARE(contents(show + ".ender.autosave"), elsewhere);

    // Newer but the same as the show: nothing to recover, removed.
    QVERIFY(QFile::remove(old));
    QVERIFY(QFile::copy(show, old));
    setModified(old, now.addSecs(60));
    QCOMPARE(m_app->askAboutAutosave(show, &recover), App::NoRecovery);
    QVERIFY(!QFile::exists(old));

    // None at all, and none for an untitled show
    QVERIFY(QFile::remove(show + ".ender.autosave"));
    QCOMPARE(m_app->askAboutAutosave(show, &recover), App::NoRecovery);
    QCOMPARE(m_app->askAboutAutosave(QString(), &recover), App::NoRecovery);
    QVERIFY(recover.isEmpty());

    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
    QVERIFY(!boxed);
}

void Autosave_Test::theAutosaveIsNotWrittenOverBeforeTheChoice()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Held.qlcc");
    const QString other = dir.filePath("Other.qlcc");
    Doc *doc = m_app->doc();
    auto tidy = qScopeGuard([this, doc]() {
        App::s_askRecoveryOffscreen = false;
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    const QByteArray copy = contents(copyOf(show));

    // While the question is open: no autosave is written, of any show.
    App::s_askRecoveryOffscreen = true;
    QVERIFY(addNamedFixture(doc, "Edited while asked", 0) != nullptr);
    m_app->setFileName(show);
    bool keptWhileAsked = false;
    onModal([this, &show, &copy, &keptWhileAsked](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("RecoverAutosave"))
            return false;
        m_app->slotAutosave();
        m_app->slotDocAutosave();
        m_app->removeAutosaveFile();
        keptWhileAsked = contents(copyOf(show)) == copy && RecoveryCopy::beside(show).size() == 1;
        box->findChild<QPushButton *>("Cancel")->click();
        return true;
    });
    QString recover;
    QCOMPARE(m_app->askAboutAutosave(show, &recover), App::CancelOpen);
    QVERIFY(keptWhileAsked);
    QCOMPARE(contents(copyOf(show)), copy);

    // Nobody to ask: the show opens, and what it finds is neither offered,
    // written over nor removed. This session's own copy goes beside it.
    App::s_askRecoveryOffscreen = false;
    m_app->clearDocument();
    QCOMPARE(m_app->askAboutAutosave(show, &recover), App::NoRecovery);
    QCOMPARE(m_app->loadShowFile(show), QFile::NoError);
    QCOMPARE(fixtureNames(doc), QStringList{ "Saved" });
    QVERIFY(addNamedFixture(doc, "Edited here", 20) != nullptr);
    m_app->slotAutosave();
    m_app->slotDocAutosave();
    QCOMPARE(contents(copyOf(show)), copy);
    const QString own = m_app->autosaveFilePath();
    QCOMPARE(own, RecoveryCopy::fileName(show, 2));
    QVERIFY(contents(own).contains("Edited here"));
    m_app->removeAutosaveFile();
    QVERIFY(QFile::exists(copyOf(show)));
    QVERIFY(!QFile::exists(own));

    // Another show is not held: its autosave is written as always.
    m_app->setFileName(other);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(copyOf(other)));
}

/* The question Save asks, answered with the button named @a button;
   what it said goes to @a said. */
static void answerChanged(const QString &button, QString *said)
{
    onModal([button, said](QWidget *w) {
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("ShowChangedOnDisk"))
            return false;
        *said = box->text() + "|" + box->informativeText();
        if (button.isEmpty())
            box->button(QMessageBox::Cancel)->click();
        else
            box->findChild<QPushButton *>(button)->click();
        return true;
    });
}

void Autosave_Test::aShowChangedOnDiskIsNeverSavedOver()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Two.qlcc");
    const QStringList others = { "Two (other copy *).qlcc" };
    Doc *doc = m_app->doc();
    auto tidy = qScopeGuard([this, doc]() {
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "Mine", 0) != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);

    // The other computer saves; this one goes on editing.
    QByteArray theirs = contents(show);
    theirs.replace("Mine", "Hers");
    writeFile(show, theirs);
    QVERIFY(addNamedFixture(doc, "Mine too", 10) != nullptr);

    // Nobody to ask (a save by signal calls this): fails, and writes nothing.
    QCOMPARE(m_app->saveXML(show), QFile::WriteError);
    QVERIFY(m_app->showChangedOnDisk());
    QCOMPARE(contents(show), theirs);
    QVERIFY(doc->isModified());
    QVERIFY(!QFile::exists(show + ".temp"));

    // Cancel
    QString said;
    answerChanged(QString(), &said);
    m_app->slotFileSave();
    QVERIFY2(said.contains("Two.qlcc was changed by another computer"), qPrintable(said));
    QCOMPARE(contents(show), theirs);
    QVERIFY(doc->isModified());

    // Save As offers a free name, and leaves theirs alone.
    const QString mine = dir.filePath("Two (2).qlcc");
    said.clear();
    QString offered;
    onModal([&](QWidget *w) {
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            QLineEdit *name = fd->findChild<QLineEdit *>("fileNameEdit");
            offered = name != nullptr ? name->text() : QString();
            if (name != nullptr)
                name->setText(mine);
            static_cast<QDialog *>(fd)->accept();
            return true;
        }
        QMessageBox *box = qobject_cast<QMessageBox *>(w);
        if (box == nullptr || box->objectName() != QLatin1String("ShowChangedOnDisk"))
            return false;
        said = box->text();
        box->findChild<QPushButton *>("SaveAs")->click();
        return false;
    });
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!said.isEmpty());
    QCOMPARE(QFileInfo(offered).fileName(), QString("Two (2).qlcc"));
    QCOMPARE(m_app->fileName(), mine);
    QVERIFY(!doc->isModified());
    QCOMPARE(contents(show), theirs);
    QVERIFY(contents(mine).contains("Mine too"));

    // Replace: ours has the name, theirs is kept beside it.
    QByteArray again = contents(mine);
    again.replace("Mine too", "Hers too");
    writeFile(mine, again);
    doc->setModified();
    answerChanged("Replace", &said);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!doc->isModified());
    QVERIFY(contents(mine).contains("Mine too"));
    const QStringList kept = QDir(dir.path()).entryList({ "Two (2) (other copy *).qlcc" });
    QCOMPARE(kept.size(), 1);
    QCOMPARE(contents(dir.filePath(kept.first())), again);
    QCOMPARE(QDir(dir.path()).entryList(others).size(), 0);

    // And the next one is an ordinary save.
    doc->setModified();
    QCOMPARE(m_app->saveXML(mine), QFile::NoError);
}

void Autosave_Test::onlyAnotherVersionAsks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Same.qlcc");
    Doc *doc = m_app->doc();
    auto tidy = qScopeGuard([this, doc]() {
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "One", 0) != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    doc->clearContents();
    QCOMPARE(m_app->loadXML(show), QFile::NoError);

    // Synced again, the same contents under another date
    writeFile(show, contents(show));
    setModified(show, QDateTime::currentDateTime().addSecs(3600));
    QVERIFY(!m_app->showChangedOnDisk());
    QVERIFY(addNamedFixture(doc, "Two", 10) != nullptr);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!doc->isModified());

    // Our own saves, one after the other
    doc->setModified();
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);

    // Gone from the disk: the save puts it back.
    QVERIFY(QFile::remove(show));
    doc->setModified();
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(contents(show).contains("Two"));
}

void Autosave_Test::aRecoveredAutosaveKnowsWhatItWasMadeFrom()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Base.qlcc");
    Doc *doc = m_app->doc();
    auto tidy = qScopeGuard([this, doc]() {
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
    });
    makeShowWithNewerAutosave(m_app, show);
    // Nothing changed since: an ordinary save.
    QCOMPARE(m_app->loadShowFile(show, copyOf(show)), QFile::NoError);
    QVERIFY(!m_app->showChangedOnDisk());
    QVERIFY(contents(copyOf(show)).contains("AutosaveOf") && contents(copyOf(show)).contains("AutosaveBy"));
    QVERIFY(!contents(show).contains("Autosave"));

    // The other computer saved between this one's autosave and its crash.
    doc->clearContents();
    QByteArray theirs = contents(show);
    theirs.replace("Saved", "Hers.");
    writeFile(show, theirs);
    QCOMPARE(m_app->loadShowFile(show, copyOf(show)), QFile::NoError);
    QVERIFY(m_app->showChangedOnDisk());
    QCOMPARE(m_app->saveXML(show), QFile::WriteError);
    QCOMPARE(contents(show), theirs);
}

void Autosave_Test::aChangeOnDiskIsSaidBeforeTheSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Early.qlcc");
    Doc *doc = m_app->doc();
    auto tidy = qScopeGuard([this, doc]() {
        doc->setMode(Doc::Design);
        doc->clearContents();
        doc->resetModified();
        m_app->setFileName(QString());
        m_app->showViewNotice(QString(), QString(), nullptr);
    });
    doc->clearContents();
    QVERIFY(addNamedFixture(doc, "One", 0) != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    m_app->m_viewNoticeText->setText("nothing");
    m_app->slotLookForOtherChanges();
    QCOMPARE(m_app->m_viewNoticeText->text(), QString("nothing"));

    writeFile(show, contents(show) + "<!-- hers -->");
    // Never over a running show
    doc->setMode(Doc::Operate);
    m_app->m_viewNoticeText->setText("nothing");
    m_app->slotLookForOtherChanges();
    QCOMPARE(m_app->m_viewNoticeText->text(), QString("nothing"));
    doc->setMode(Doc::Design);
    m_app->slotLookForOtherChanges();
    QVERIFY2(m_app->m_viewNoticeText->text().contains("Another computer changed Early.qlcc"),
             qPrintable(m_app->m_viewNoticeText->text()));
    // Once
    m_app->m_viewNoticeText->setText("nothing");
    setModified(show, QDateTime::currentDateTime().addSecs(60));
    m_app->slotLookForOtherChanges();
    QCOMPARE(m_app->m_viewNoticeText->text(), QString("nothing"));
}

/*****************************************************************************
 * Two computers, one synced folder
 *****************************************************************************/

/* A show saved with "Saved" in it, beside it nothing. */
static void makeSavedShow(App *app, const QString &show)
{
    app->clearDocument();
    QVERIFY(addNamedFixture(app->doc(), "Saved", 0) != nullptr);
    QCOMPARE(app->saveXML(show), QFile::NoError);
    app->clearDocument();
}

/* @a show opened on the computer @a on, "By <on>" added and not saved, its
   recovery copy written, and the app gone (a crash). */
static void editAndCrash(App *app, const QString &show, const QByteArray &on)
{
    OnComputer computer(on);
    app->clearDocument();
    QCOMPARE(app->loadXML(show), QFile::NoError);
    QVERIFY(addNamedFixture(app->doc(), "By " + on, 100) != nullptr);
    app->slotAutosave();
    QVERIFY(contents(RecoveryCopy::fileName(show)).contains("By " + on));
    app->clearDocument();
}

/* The other computer saves: @a show with "Saved" as "<name>". */
static void savedElsewhere(const QString &show, const QByteArray &name)
{
    QByteArray theirs = contents(show);
    QVERIFY(theirs.contains("Saved"));
    theirs.replace("Saved", name);
    writeFile(show, theirs);
}

void Autosave_Test::eachComputerWritesItsOwnRecoveryCopy()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Shared.qlcc");
    auto tidy = qScopeGuard([this]() { m_app->clearDocument(); });
    makeSavedShow(m_app, show);
    editAndCrash(m_app, show, "dink");
    if (QTest::currentTestFailed())
        return;
    const QString dinks = show + ".dink.autosave";
    const QByteArray dinksWork = contents(dinks);
    QVERIFY(!dinksWork.isEmpty());

    // ender has the show open too, and autosaves as often as it likes.
    OnComputer ender("ender");
    const QString enders = show + ".ender.autosave";
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QVERIFY(addNamedFixture(m_app->doc(), "By ender", 200) != nullptr);
    m_app->slotAutosave();
    m_app->slotDocAutosave();
    QVERIFY(contents(enders).contains("By ender"));
    QVERIFY(!QFile::exists(show + ".autosave"));
    QCOMPARE(contents(dinks), dinksWork);

    // Saved there: its own copy goes, dink's work stays.
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!m_app->doc()->isModified());
    QVERIFY(!QFile::exists(enders));
    QCOMPARE(contents(dinks), dinksWork);

    // Let go there ("Don't save"), and closed there with nothing to save: it stays too.
    QVERIFY(addNamedFixture(m_app->doc(), "Thrown away", 220) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(enders));
    answerNextMessageBox(QMessageBox::Discard);
    QVERIFY(m_app->saveModifiedDoc("Close"));
    QVERIFY(!QFile::exists(enders));
    m_app->doc()->resetModified();
    m_app->removeAutosaveFile();                // what ~App does
    QCOMPARE(contents(dinks), dinksWork);
}

void Autosave_Test::aCopyWithNothingNewIsLeftAlone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Still.qlcc");
    auto tidy = qScopeGuard([this]() { m_app->clearDocument(); });
    makeSavedShow(m_app, show);
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QVERIFY(addNamedFixture(m_app->doc(), "One", 10) != nullptr);
    m_app->slotAutosave();
    const QString copy = m_app->autosaveFilePath();
    const QDateTime stopped = QDateTime::currentDateTime().addSecs(-3600);
    setModified(copy, stopped);
    const QDateTime when = QFileInfo(copy).lastModified();

    // Left open for an hour: its date is still when the work stopped.
    m_app->slotAutosave();
    m_app->slotAutosave();
    QCOMPARE(QFileInfo(copy).lastModified(), when);
    QVERIFY(!QFile::exists(copy + ".temp"));

    // One more change: written.
    QVERIFY(addNamedFixture(m_app->doc(), "Two", 20) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFileInfo(copy).lastModified() > when);
    QVERIFY(contents(copy).contains("Two"));
    // Taken away by somebody: written again, changed or not.
    QVERIFY(QFile::remove(copy));
    m_app->slotAutosave();
    QVERIFY(contents(copy).contains("Two"));
}

void Autosave_Test::anotherComputersWorkIsSaidToBeThat()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Theirs.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this]() {
        App::s_askRecoveryOffscreen = false;
        m_app->clearDocument();
    });
    makeSavedShow(m_app, show);
    editAndCrash(m_app, show, "dink");
    if (QTest::currentTestFailed())
        return;
    const QString dinks = show + ".dink.autosave";
    const QByteArray dinksWork = contents(dinks);
    const QDateTime now = QDateTime::currentDateTime();
    setModified(show, now.addSecs(-120));
    setModified(dinks, now.addSecs(-60));

    OnComputer ender("ender");
    Asked asked;
    answerRecovery(m_app, "OpenSavedShow", &asked, "another-computer");
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 1);
    QVERIFY2(asked.text.startsWith("Recover the changes dink has not saved, from "), qPrintable(asked.text));
    QVERIFY2(!asked.text.contains("without"), qPrintable(asked.text));
    QVERIFY2(asked.detail.contains("Open the Saved Show leaves the changes dink made where they are."),
             qPrintable(asked.detail));
    QCOMPARE(asked.preferred, QString("OpenSavedShow"));
    QCOMPARE(fixtureNames(doc), QStringList{ "Saved" });
    QVERIFY(!doc->isModified());
    QCOMPARE(contents(dinks), dinksWork);           // where it was, for dink
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 2);

    // Recovered here, on purpose: this computer writes its own from then on.
    answerRecovery(m_app, "Recover", &asked);
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 2);
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "By dink" }));
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(doc->isModified());
    m_app->slotAutosave();
    QVERIFY(contents(show + ".ender.autosave").contains("By dink"));
    QCOMPARE(contents(dinks), dinksWork);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!QFile::exists(show + ".ender.autosave"));
    QCOMPARE(contents(dinks), dinksWork);
    QVERIFY(contents(show).contains("By dink"));

    // The show has moved on: dink's is not asked about here again...
    QCOMPARE(RecoveryCopy::pending(show).size(), 0);
    // ...but dink still asks about its own.
    OnComputer dink("dink");
    QCOMPARE(RecoveryCopy::pending(show).size(), 1);
}

void Autosave_Test::workFromAnOlderVersionIsSaidToBeThat_data()
{
    QTest::addColumn<int>("copyAge");
    // The app here was left open and wrote after the other one saved, or it
    // crashed before: that one was never offered, and then written over.
    QTest::newRow("newer than the show") << -60;
    QTest::newRow("older than the show") << -600;
}

void Autosave_Test::workFromAnOlderVersionIsSaidToBeThat()
{
    QFETCH(int, copyAge);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Behind.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this]() {
        App::s_askRecoveryOffscreen = false;
        m_app->clearDocument();
    });
    makeSavedShow(m_app, show);
    editAndCrash(m_app, show, "dink");
    savedElsewhere(show, "Hers.");
    if (QTest::currentTestFailed())
        return;
    const QByteArray theirs = contents(show);
    const QString dinks = show + ".dink.autosave";
    const QByteArray dinksWork = contents(dinks);
    const QDateTime now = QDateTime::currentDateTime();
    setModified(show, now.addSecs(-120));
    setModified(dinks, now.addSecs(copyAge));

    OnComputer dink("dink");
    Asked asked;
    answerRecovery(m_app, "Recover", &asked, "older-version");
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 1);
    const QString saved = QLocale().toString(QFileInfo(show).lastModified(), QLocale::ShortFormat);
    QVERIFY2(asked.text.startsWith("Recover the unsaved changes from ")
             && asked.text.endsWith(", without what was saved in the show at " + saved + "?"),
             qPrintable(asked.text));
    QVERIFY2(asked.detail.contains("another computer or app has saved the show since"), qPrintable(asked.detail));
    QCOMPARE(asked.preferred, QString("OpenSavedShow"));

    // Recovered on purpose: Save doesn't write over what the other one saved.
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "By dink" }));
    QVERIFY(m_app->showChangedOnDisk());
    QCOMPARE(m_app->saveXML(show), QFile::WriteError);
    QCOMPARE(contents(show), theirs);

    // The safe answer: the saved show, and the work kept beside it.
    m_app->clearDocument();
    const QDateTime when = QFileInfo(dinks).lastModified();
    answerRecovery(m_app, "OpenSavedShow", &asked);
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 2);
    QCOMPARE(fixtureNames(doc), QStringList{ "Hers." });
    QVERIFY(!QFile::exists(dinks));
    const QStringList kept = QDir(dir.path()).entryList({ "Behind.qlcc.autosave-*" });
    QCOMPARE(kept, QStringList{ "Behind.qlcc.autosave-" + when.toString("yyyyMMdd-HHmmss") });
    QCOMPARE(contents(dir.filePath(kept.first())), dinksWork);
    QCOMPARE(RecoveryCopy::pending(show).size(), 0);
}

void Autosave_Test::anOlderBuildsAutosaveIsStillOffered()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Legacy.qlcc");
    const QString old = show + ".autosave";
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    auto tidy = qScopeGuard([this]() {
        App::s_askRecoveryOffscreen = false;
        m_app->clearDocument();
    });
    // As 0.7's builds until now wrote it: the one name for every computer,
    // saying what it was made from but not by whom.
    makeShowWithNewerAutosave(m_app, show);
    QByteArray work = contents(copyOf(show));
    work.replace(" AutosaveBy=\"", " Was=\"");
    QVERIFY(QFile::remove(copyOf(show)));
    writeFile(old, work);
    Asked asked;
    answerRecovery(m_app, "Recover", &asked);
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 1);
    QVERIFY2(!asked.text.contains("without"), qPrintable(asked.text));
    QCOMPARE(asked.preferred, QString("Recover"));
    QCOMPARE(fixtureNames(doc), (QStringList{ "Saved", "Since the save" }));
    QVERIFY(QFile::exists(old));                    // until its work is somewhere else
    m_app->slotAutosave();
    QVERIFY(contents(copyOf(show)).contains("Since the save"));
    QVERIFY(!QFile::exists(old));
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{ "Legacy.qlcc" });

    makeShowWithNewerAutosave(m_app, show);
    QVERIFY(QFile::remove(copyOf(show)));
    // One from 0.6, which doesn't say what it was made from either.
    work.replace(" AutosaveOf=\"", " Of=\"");
    writeFile(old, work);
    QVERIFY(RecoveryCopy::read(old).base.isEmpty());
    answerRecovery(m_app, "Recover", &asked, "older-build");
    m_app->slotRecentFileClicked(recentAction(show));
    QCOMPARE(asked.times, 2);
    QVERIFY2(asked.detail.contains("don't say which computer they were made on"), qPrintable(asked.detail));
    QCOMPARE(asked.preferred, QString("OpenSavedShow"));
    // Saved before the next autosave: it goes then.
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{ "Legacy.qlcc" });

    // Recovered, and written again since by a Mac with that build: its own.
    writeFile(old, work);
    QCOMPARE(m_app->loadShowFile(show, old), QFile::NoError);
    writeFile(old, work + "\n");
    m_app->slotAutosave();
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(contents(old), work + "\n");
}

void Autosave_Test::theAppOpenTwiceKeepsACopyEach()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Twice.qlcc");
    auto tidy = qScopeGuard([this]() { m_app->clearDocument(); });
    makeSavedShow(m_app, show);
    editAndCrash(m_app, show, "dink");              // the other window, on the same computer
    if (QTest::currentTestFailed())
        return;
    OnComputer dink("dink");
    const QByteArray other = contents(show + ".dink.autosave");
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QVERIFY(addNamedFixture(m_app->doc(), "This window", 200) != nullptr);
    m_app->slotAutosave();
    QCOMPARE(contents(show + ".dink.autosave"), other);
    QVERIFY(contents(show + ".dink-2.autosave").contains("This window"));
    // The other one is saved and closed; this one stays with its own file.
    QVERIFY(QFile::remove(show + ".dink.autosave"));
    QVERIFY(addNamedFixture(m_app->doc(), "Again", 220) != nullptr);
    m_app->slotAutosave();
    QCOMPARE(RecoveryCopy::beside(show).size(), 1);
    QVERIFY(contents(show + ".dink-2.autosave").contains("Again"));
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(RecoveryCopy::beside(show).size(), 0);
}

void Autosave_Test::whichFilesAreAShowsRecoveryCopies()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Show.qlcc");
    const QStringList its = { "Show.qlcc.autosave", "Show.qlcc.dink.autosave", "Show.qlcc.dink-2.autosave",
                              "Show.qlcc.sync-conflict-20261229-101112-ABCDEFG.autosave" };
    const QStringList not_ = { "Show.qlcc", "Show.qlcc.autosave.temp", "Show.qlcc.dink.autosave.temp",
                               "Show.qlcc.autosave-20261229-101112", "Show.qlcc.qxw.dink.autosave",
                               "Show.qlccx.dink.autosave", "Show 2.qlcc.dink.autosave",
                               ".syncthing.Show.qlcc.dink.autosave.tmp", "Show.qlcc.venues.xml" };
    for (const QString &name : its + not_)
        writeFile(dir.filePath(name), "<Workspace/>");
    QStringList found;
    for (const RecoveryCopy &copy : RecoveryCopy::beside(show))
        found << QFileInfo(copy.path).fileName();
    found.sort();
    QStringList expected = its;
    expected.sort();
    QCOMPARE(found, expected);

    // A computer with no name a file can have, and one with the app's own dots
    qputenv("QLC_COMPUTER_NAME", "...");
    QVERIFY(RecoveryCopy::fileName(show).startsWith(show + "."
                                                    + QString::fromLatin1(RecoveryCopy::thisComputerId())));
    qunsetenv("QLC_COMPUTER_NAME");
    // Nothing of the computer but a short hash is in the file.
    QCOMPARE(RecoveryCopy::thisComputerId().size(), 12);
}

/*****************************************************************************
 * A show never given a name
 *****************************************************************************/

void Autosave_Test::anUnnamedShowRecoveredIsNotOpenedOver()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString last = dir.filePath("Last.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    const QString unnamed = App::unnamedAutosave();
    auto tidy = qScopeGuard([this, unnamed]() {
        App::s_askRecoveryOffscreen = false;
        m_app->m_openingAtStart.clear();
        m_app->hideViewNotice();
        m_app->clearDocument();
        QFile::remove(unnamed);
    });
    makeSavedShow(m_app, last);
    const QByteArray lastShow = contents(last);
    QVERIFY(addNamedFixture(doc, "Never saved", 0) != nullptr);
    m_app->slotAutosave();
    QVERIFY(QFile::exists(unnamed));
    m_app->clearDocument();

    // The next start, with the last show to open.
    m_app->m_openingAtStart = last;
    Asked asked;
    answerRecovery(m_app, "Recover", &asked, "unnamed");
    m_app->checkAutosaveRecovery();
    m_app->openShowAtStart(last);
    QCOMPARE(asked.times, 1);
    QVERIFY2(asked.text.contains("never given a name, instead of opening Last.qlcc?"), qPrintable(asked.text));
    QCOMPARE(asked.preferred, QString("Recover"));
    QCOMPARE(fixtureNames(doc), QStringList{ "Never saved" });
    QVERIFY2(m_app->fileName().isEmpty(), "the two are not one show");
    QVERIFY(doc->isModified());
    QTRY_VERIFY2(m_app->m_viewNoticeText->text().contains("Last.qlcc was not opened"),
                 qPrintable(m_app->m_viewNoticeText->text()));
    QCOMPARE(contents(last), lastShow);
    // Let go of, its copy goes with it.
    m_app->removeAutosaveFile();
    QVERIFY(!QFile::exists(unnamed));

    // Opened later, by hand, it opens.
    m_app->clearDocument();
    m_app->openShowAtStart(last);
    QCOMPARE(fixtureNames(doc), QStringList{ "Saved" });
    QCOMPARE(m_app->fileName(), last);
}

void Autosave_Test::anUnnamedShowNotRecoveredIsKept()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString last = dir.filePath("Last.qlcc");
    Doc *doc = m_app->doc();
    App::s_askRecoveryOffscreen = true;
    const QString unnamed = App::unnamedAutosave();
    auto tidy = qScopeGuard([this, unnamed]() {
        App::s_askRecoveryOffscreen = false;
        m_app->clearDocument();
        QFile::remove(unnamed);
    });
    makeSavedShow(m_app, last);
    QVERIFY(addNamedFixture(doc, "Never saved", 0) != nullptr);
    m_app->slotAutosave();
    const QByteArray work = contents(unnamed);
    QVERIFY(!work.isEmpty());
    m_app->clearDocument();

    // The app opened again with nobody to ask, and closed with nothing done.
    App::s_askRecoveryOffscreen = false;
    m_app->checkAutosaveRecovery();
    m_app->removeAutosaveFile();                // what ~App does
    QCOMPARE(contents(unnamed), work);
    App::s_askRecoveryOffscreen = true;

    Asked asked;
    answerRecovery(m_app, "DontRecover", &asked);
    m_app->checkAutosaveRecovery();
    m_app->openShowAtStart(last);
    QCOMPARE(asked.times, 1);
    QVERIFY2(asked.text.endsWith("that was never given a name?"), qPrintable(asked.text));
    QCOMPARE(m_app->fileName(), last);
    QVERIFY(!QFile::exists(unnamed));               // not asked again
    const QFileInfo was(unnamed);
    const QStringList kept = was.dir().entryList({ was.fileName() + "-*" });
    QCOMPARE(kept.size(), 1);
    QVERIFY(asked.detail.contains(kept.first()));
    QCOMPARE(contents(was.dir().filePath(kept.first())), work);
    QVERIFY(was.dir().remove(kept.first()));
}

void Autosave_Test::aWebLoadThatIsNotAShowKeepsTheShow()
{
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([doc]() { doc->clearContents(); });
    Fixture *f = new Fixture(doc);
    f->setName("Kept");
    f->setChannels(1);
    QVERIFY(doc->addFixture(f));

    m_app->slotLoadDocFromMemory(QString());
    QCOMPARE(doc->fixtures().size(), 1);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("doesn't have a Workspace tag"));
    m_app->slotLoadDocFromMemory("<!DOCTYPE html><html><body>not a show</body></html>");
    QCOMPARE(doc->fixtures().size(), 1);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("doesn't have a Workspace tag"));
    m_app->slotLoadDocFromMemory("<?xml version=\"1.0\"?><Workspace><Engine/></Workspace>");   // no DTD
    QCOMPARE(doc->fixtures().size(), 1);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("XML has errors"));
    m_app->slotLoadDocFromMemory("<?xml version=\"1.0\"?><!DOCTYPE Workspace<<<");
    QCOMPARE(doc->fixtures().size(), 1);
    QCOMPARE(doc->fixtures().first()->name(), QString("Kept"));
    QVERIFY(!doc->loadedFromWeb());
}

void Autosave_Test::aWebLoadReplacesTheShowAndIsMarkedFromTheWeb()
{
    Doc *doc = m_app->doc();
    doc->clearContents();
    auto tidy = qScopeGuard([doc]() { doc->clearContents(); doc->setLoadedFromWeb(false); });

    // A show of three fixtures, as a file
    QTemporaryDir dir;
    const QString path = dir.filePath("Web.qxw");
    for (int i = 0; i < 3; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QString("Web %1").arg(i + 1));
        f->setChannels(2);
        f->setAddress(quint32(i) * 2);
        QVERIFY(doc->addFixture(f));
    }
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString xml = QString::fromUtf8(file.readAll());
    file.close();

    // The open show is something else
    doc->clearContents();
    Fixture *other = new Fixture(doc);
    other->setName("Before");
    other->setChannels(1);
    QVERIFY(doc->addFixture(other));

    m_app->slotLoadDocFromMemory(xml);
    QCOMPARE(doc->fixtures().size(), 3);
    QCOMPARE(doc->fixtures().first()->name(), QString("Web 1"));
    QVERIFY(doc->loadedFromWeb());                  // its scripts run no programs

    // Opened from a file, or a new show: the operator's again
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QVERIFY(!doc->loadedFromWeb());
    m_app->slotLoadDocFromMemory(xml);
    QVERIFY(doc->loadedFromWeb());
    m_app->clearDocument();
    QVERIFY(!doc->loadedFromWeb());
}

/* A show with a Show Tree list "Main" of three cues, saved as @a show; the
   App is in Operate with GO run @a gos times through the one run path. */
static void runShowInOperate(App *app, const QString &show, int gos)
{
    Doc *doc = app->doc();
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Main");
    st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");
    st->addCue(list, 1, "Three");
    st->setCurrentProduction(prod);
    QCOMPARE(app->saveXML(show), QFile::NoError);
    doc->setMode(Doc::Operate);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    Chaser *main = doc->showControl()->cueList(QString());
    QVERIFY(main != nullptr);
    for (int i = 0; i < gos; ++i)
    {
        QVERIFY(doc->showControl()->run(go, ShowControl::RouteRunTab));
        // Seconds apart on the night: here, until the cue is playing.
        QTRY_VERIFY(main->isRunning() && main->currentStepIndex() == i);
    }
    QCoreApplication::processEvents();          // written once the GO is done
}

void Autosave_Test::aCrashLeavesTheLiveCueACleanCloseDoesNot()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Resume.qlcc");
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    auto tidy = qScopeGuard([this, doc]() {
        doc->setMode(Doc::Design);
        m_app->clearDocument();
    });
    CueResume *resume = CueResume::of(doc);
    QVERIFY(resume != nullptr);
    // Beside the untitled autosave, in this test's own home.
    const QString record = CueResume::defaultPath();
    QCOMPARE(resume->path(), record);
    QCOMPARE(QFileInfo(record).absolutePath(), QFileInfo(m_app->autosaveFilePath()).absolutePath());
    QVERIFY(record.startsWith(m_home.path()));

    runShowInOperate(m_app, show, 2);
    if (QTest::currentTestFailed())
        return;
    QVERIFY(QFile::exists(record));
    QFile f(record);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray left = f.readAll();         // what a crash now leaves
    f.close();
    QVERIFY(left.contains("Resume.qlcc"));
    // Never in the show file itself.
    QVERIFY(!contents(show).contains("resume"));

    // A clean close (another show opened, File ▸ New): nothing to resume.
    doc->setMode(Doc::Design);
    m_app->clearDocument();
    QVERIFY(!QFile::exists(record));
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QVERIFY(!resume->hasOffer());

    // The crash: the record left as it was, the show opened again.
    m_app->clearDocument();
    {
        QFile w(record);
        QVERIFY(w.open(QIODevice::WriteOnly));
        w.write(left);
    }
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    QVERIFY(resume->hasOffer());
    QVERIFY(!resume->offerShown());                 // the app opens in Design
    QCOMPARE(resume->offerText(), QString("The show was at cue 2 (Main) when it stopped. Load it?"));
    doc->setMode(Doc::Operate);
    QVERIFY(resume->offerShown());
    Chaser *main = doc->showControl()->cueList(QString());
    QVERIFY(main != nullptr);
    QCOMPARE(resume->accept(), 1);
    QCOMPARE(doc->showControl()->loadedStep(main->id()), 1);
    QVERIFY(!main->isRunning());                    // LOADed, not played
    doc->setMode(Doc::Design);
}

/* Operate no longer goes to the Run tab, the only place that offers the cue
   a crash left: from another tab a notice says it and goes there. */
void Autosave_Test::afterACrashOperatePointsToTheRunTab()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Point.qlcc");
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    auto tidy = qScopeGuard([this, doc]() {
        doc->setMode(Doc::Design);
        m_app->clearDocument();
    });
    runShowInOperate(m_app, show, 2);
    if (QTest::currentTestFailed())
        return;
    const QString record = CueResume::defaultPath();
    QFile f(record);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray left = f.readAll();
    f.close();
    auto crashed = [&]() {
        doc->setMode(Doc::Design);
        m_app->clearDocument();
        QFile w(record);
        if (w.open(QIODevice::WriteOnly))
            w.write(left);
        w.close();
        return m_app->loadXML(show) == QFile::NoError && CueResume::of(doc)->hasOffer();
    };
    QTabWidget *tabs = m_app->m_tab;
    auto front = [tabs]() { return tabs->tabBar()->tabData(tabs->currentIndex()).toString(); };
    auto noticed = [this]() {
        return m_app->m_viewNotice->property("wanted").toBool()
               && m_app->m_viewNoticeText->text().contains("The show was at cue 2");
    };

    // From the Show Tree: it stays, and says so; the button goes to Run.
    QVERIFY(crashed());
    m_app->showContext("Show Tree");
    m_app->slotModeOperate();
    QCOMPARE(doc->mode(), Doc::Operate);
    QCOMPARE(front(), QString("Show Tree"));
    QVERIFY(noticed());
    m_app->m_viewNoticeButton->click();
    QCOMPARE(front(), QString("Run"));
    QVERIFY(!noticed());                            // the Run tab's own offer now
    QVERIFY(CueResume::of(doc)->offerShown());

    // A GO instead: the offer goes, and its notice too.
    QVERIFY(crashed());
    m_app->showContext("Show Tree");
    m_app->slotModeOperate();
    QVERIFY(noticed());
    doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey);
    QTRY_VERIFY(!CueResume::of(doc)->offerShown());
    QTRY_VERIFY(!noticed());

    // Already on Run: no second line about it.
    QVERIFY(crashed());
    m_app->showContext("Run");
    m_app->slotModeOperate();
    QVERIFY(CueResume::of(doc)->offerShown());
    QVERIFY(!noticed());
}

/* Opened again after the stop, in Design: the line at the top says where the
   show was at once, and its button goes there. It was said only once somebody
   went to Operate. */
void Autosave_Test::afterACrashDesignSaysWhereTheShowWas()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Where.qlcc");
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    auto tidy = qScopeGuard([this, doc]() {
        doc->setMode(Doc::Design);
        m_app->clearDocument();
    });
    runShowInOperate(m_app, show, 2);
    if (QTest::currentTestFailed())
        return;
    const QString record = CueResume::defaultPath();
    QFile f(record);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray left = f.readAll();
    f.close();
    doc->setMode(Doc::Design);
    m_app->clearDocument();
    QFile w(record);
    QVERIFY(w.open(QIODevice::WriteOnly));
    w.write(left);
    w.close();

    m_app->showContext("Show Tree");
    QCOMPARE(m_app->loadShowFile(show, QString()), QFile::NoError);
    m_app->pointToCueResume();
    QCOMPARE(doc->mode(), Doc::Design);
    auto said = [this]() {
        return m_app->m_viewNotice->property("wanted").toBool() ? m_app->m_viewNoticeText->text() : QString();
    };
    QVERIFY2(said().contains("The show was at cue 2") && said().contains("when it stopped. In Operate, Run offers to pick up there."),
             qPrintable(said()));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Go to Operate"));
    // On Run, where the show was being run, whatever page it was saved on; still in Design.
    QCOMPARE(m_app->m_tab->tabBar()->tabData(m_app->m_tab->currentIndex()).toString(), QString("Run"));
    // On any tab, while it is Design.
    m_app->showContext("Fixtures");
    QVERIFY(said().contains("The show was at cue 2"));

    m_app->m_viewNoticeButton->click();
    QTRY_COMPARE(doc->mode(), Doc::Operate);
    QCOMPARE(m_app->m_tab->tabBar()->tabData(m_app->m_tab->currentIndex()).toString(), QString("Run"));
    QVERIFY(CueResume::of(doc)->offerShown());              // the Run tab's own, with Load as Standby
    QVERIFY2(!said().contains("The show was at cue 2"), qPrintable(said()));
}

/* The two lines a show can open with after a crash: where it was (and that the
   unsaved work is back), and another computer's version found beside it. The
   second took the first one's place. */
void Autosave_Test::theCrashLineStaysBesideAnotherComputersVersion()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Both.qlcc");
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    auto tidy = qScopeGuard([this, doc]() {
        doc->setMode(Doc::Design);
        m_app->clearDocument();
    });
    runShowInOperate(m_app, show, 2);
    if (QTest::currentTestFailed())
        return;
    const QString record = CueResume::defaultPath();
    QFile f(record);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray left = f.readAll();
    f.close();
    doc->setMode(Doc::Design);
    m_app->clearDocument();
    QFile w(record);
    QVERIFY(w.open(QIODevice::WriteOnly));
    w.write(left);
    w.close();
    // What another computer saved, put beside it by a sync program: not this one's.
    QFile other(dir.filePath("Both.sync-conflict-20270109-211405-ABCDEFG.qlcc"));
    QVERIFY(other.open(QIODevice::WriteOnly));
    QByteArray theirs = contents(show);
    theirs.replace("\"One\"", "\"Uno\"");
    QVERIFY(theirs != contents(show));
    other.write(theirs);
    other.close();

    QCOMPARE(m_app->loadShowFile(show, QString()), QFile::NoError);
    QTest::qWait(50);
    const QString said = m_app->m_viewNotice->property("wanted").toBool() ? m_app->m_viewNoticeText->text() : QString();
    QVERIFY2(said.startsWith("The show was at cue 2") && said.contains("Another computer's version of Both.qlcc")
             && said.contains("Earlier Saves"), qPrintable(said));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Go to Operate"));
    QVERIFY(!m_app->m_viewNoticeButton2->isHidden());
    QCOMPARE(m_app->m_viewNoticeButton2->text(), QString("Open the Other Version"));
    // Said once: the next look, half a minute on, changes nothing.
    m_app->slotLookForOtherChanges();
    QCOMPARE(m_app->m_viewNoticeText->text(), said);

    // Its first button is still the way back to the show.
    m_app->m_viewNoticeButton->click();
    QTRY_COMPARE(doc->mode(), Doc::Operate);
    QVERIFY(CueResume::of(doc)->offerShown());
    QVERIFY(!m_app->m_viewNotice->property("wanted").toBool() || m_app->m_viewNoticeText->text() != said);
}

/* "Do you wish to save the current workspace?" with Yes and No: No threw the
   work away. The question names the show, each button says what it does. */
void Autosave_Test::theSaveQuestionNamesTheShowAndItsButtons()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    // The app's translator, installed as it starts, tells every window in the first turn of the loop: not the
    // question's buttons.
    QApplication::processEvents();
    auto tidy = qScopeGuard([this, doc]() {
        doc->resetModified();
        m_app->clearDocument();
        m_app->setFileName(QString());
    });
    QString text, more, preferred;
    QStringList buttons;
    auto ask = [&](const std::function<bool()> &by) {
        QTimer poll;
        poll.setInterval(10);
        connect(&poll, &QTimer::timeout, this, [&]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box == nullptr || !box->isVisible())
                return;
            poll.stop();
            text = box->text();
            more = box->informativeText();
            preferred = box->defaultButton() != nullptr ? box->defaultButton()->text().remove('&') : QString();
            buttons.clear();
            for (QAbstractButton *b : box->buttons())
                buttons << b->text().remove('&');
            buttons.sort();
            box->button(QMessageBox::Cancel)->click();
        });
        poll.start();
        return by();
    };

    // A show with a file: by its name.
    QVERIFY(addNamedFixture(doc, "Changed", 0) != nullptr);
    m_app->setFileName(dir.filePath("Dance Night.qlcc"));
    QVERIFY(!ask([this]() { return m_app->slotFileNew(); }));
    QCOMPARE(text, QString("Save the changes to Dance Night?"));
    QVERIFY2(more.contains("If you don't save, what you changed since the last save is gone."), qPrintable(more));
    QCOMPARE(buttons, (QStringList{ "Cancel", "Don't Save", "Save" }));
    QCOMPARE(preferred, QString("Save"));
    QCOMPARE(fixtureNames(doc), QStringList{ "Changed" });      // cancelled: nothing went

    // One that has none.
    m_app->setFileName(QString());
    QVERIFY(!ask([this]() { return m_app->slotFileNew(); }));
    QCOMPARE(text, QString("Save this new show?"));
    QVERIFY2(more.contains("It has no file yet. If you don't save it, it is gone."), qPrintable(more));
}

void Autosave_Test::quittingLeavesNothingToResume()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    m_app->clearDocument();
    runShowInOperate(m_app, dir.filePath("Quit.qlcc"), 1);
    if (QTest::currentTestFailed())
        return;
    const QString record = CueResume::defaultPath();
    QVERIFY(QFile::exists(record));
    // Quit: closeEvent() only lets it go in Design.
    m_app->doc()->setMode(Doc::Design);
    // With a venue applied: it is put away after what listens to it has gone.
    VenueCorrections *venues = m_app->doc()->programmer()->venueCorrections();
    QVERIFY(venues->setActiveVenue(venues->addVenue("Hall")));
    QVERIFY(venues->isActive());
    delete m_app;
    m_app = nullptr;
    QVERIFY(!QFile::exists(record));
}

/* The app started on a show, from the Finder or on the last one, put Fixtures
   in front whatever the show opened on: after a crash too, where only the
   Run tab has the way back. File ▸ Open never did. */
void Autosave_Test::startedOnAShowItOpensOnItsPageAndOnRunAfterACrash()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath("Again.qlcc");
    auto front = [](App *app) {
        return app->m_tab->tabBar()->tabData(app->m_tab->currentIndex()).toString();
    };
    delete m_app;                                       // (null already, after the test above)
    m_app = new App();
    m_app->startup(QString());
    QCOMPARE(front(m_app), QString("Fixtures"));
    m_app->doc()->showControl()->setGoGuardMs(0);
    m_app->showContext("Show Tree");
    runShowInOperate(m_app, show, 2);
    if (QTest::currentTestFailed())
        return;
    const QString record = CueResume::defaultPath();
    const QByteArray left = contents(record);           // what a crash now leaves
    QVERIFY(!left.isEmpty());
    m_app->doc()->setMode(Doc::Design);
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;

    QFile w(record);
    QVERIFY(w.open(QIODevice::WriteOnly));
    w.write(left);
    w.close();
    m_app = new App();
    m_app->startup(show);
    QCOMPARE(front(m_app), QString("Run"));
    QCOMPARE(m_app->doc()->mode(), Doc::Design);
    QVERIFY2(m_app->m_viewNoticeText->text().startsWith("The show was at cue 2"),
             qPrintable(m_app->m_viewNoticeText->text()));
    delete m_app;                                       // closed, this time
    m_app = nullptr;

    m_app = new App();
    m_app->startup(show);
    QCOMPARE(front(m_app), QString("Show Tree"));
    delete m_app;
    m_app = nullptr;
}

QTEST_MAIN(Autosave_Test)

