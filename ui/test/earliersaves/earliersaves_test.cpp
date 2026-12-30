/*
  Q Light Controller Plus - qlcconsole fork
  earliersaves_test.cpp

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

#include <QtTest>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScopeGuard>
#include <QSettings>
#include <QTimeZone>

#include <ctime>
#include <functional>

#include "earliersaves_test.h"
#include "../common/fixtureeditor.h"
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "changejournal.h"
#include "cuechooser.h"
#include "doc.h"
#include "earliersaves.h"
#include "fixture.h"
#include "qlcfile.h"
#include "recoverycopy.h"
#include "showtreecontroller.h"

namespace
{
QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &what, const QDateTime &when = QDateTime())
{
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    QCOMPARE(f.write(what), qint64(what.size()));
    QVERIFY(f.flush());
    if (when.isValid())
        QVERIFY(f.setFileTime(when, QFileDevice::FileModificationTime));
}

/* The save at @a path, as made @a secs ago: a test's come within one second. */
void setSaved(const QString &path, qint64 secs)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(-secs), QFileDevice::FileModificationTime));
}

QStringList savedNames(const QString &show)
{
    QStringList names;
    for (const EarlierSave &save : EarlierSave::of(show))
        names << QFileInfo(save.path).fileName();
    return names;
}

/* Every question that comes up while this lives, answered by @a answers in
   turn (a button's object name, "Save", "Don't Save", "Yes", "No", "Cancel", "OK"), the last one
   from then on; none given: the box is closed. */
class Answers
{
public:
    explicit Answers(const QStringList &all = QStringList())
        : answers(all)
    {
        m_timer.setInterval(10);
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
            if (box == nullptr || box == m_last)
                return;
            m_last = box;
            said << box->text() + QLatin1Char('\n') + box->informativeText();
            if (onBox)
                onBox(box);
            const QString answer = answers.isEmpty() ? QString()
                                   : answers.size() == 1 ? answers.first() : answers.takeFirst();
            QAbstractButton *button = answer.isEmpty() ? nullptr : box->findChild<QPushButton *>(answer);
            const QList<QPair<QString, QMessageBox::StandardButton> > standard = {
                { "Yes", QMessageBox::Yes }, { "No", QMessageBox::No },
                { "Save", QMessageBox::Save }, { "Don't Save", QMessageBox::Discard },
                { "Cancel", QMessageBox::Cancel }, { "OK", QMessageBox::Ok } };
            for (const auto &s : standard)
                if (button == nullptr && s.first == answer)
                    button = box->button(s.second);
            m_last.clear();
            if (button != nullptr)
                button->click();
            else
                box->reject();
        });
        m_timer.start();
    }

    QStringList answers;
    QStringList said;
    std::function<void(QMessageBox *)> onBox;

private:
    QTimer m_timer;
    QPointer<QMessageBox> m_last;
};

Fixture *addNamed(App *app, const QString &name)
{
    Doc *doc = app->doc();
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setChannels(2);
    f->setAddress(quint32(doc->fixtures().size()) * 2);
    return doc->addFixture(f) ? f : nullptr;
}

QStringList fixtures(App *app)
{
    QStringList names;
    for (Fixture *f : app->doc()->fixtures())
        names << f->name();
    names.sort();
    return names;
}

/* A show with a save per name of @a names, each adding a light of that name;
   the last one is the show's file, opened as anybody opens it. The first was
   saved an hour ago, each a minute after the one before. */
void makeShow(App *app, const QString &show, const QStringList &names)
{
    app->clearDocument();
    for (int i = 0; i < names.size(); ++i)
    {
        QVERIFY(addNamed(app, names.at(i)) != nullptr);
        QCOMPARE(app->saveXML(show), QFile::NoError);
        setSaved(show, 3600 - 60 * i);
    }
    app->clearDocument();
    QCOMPARE(app->loadXML(show), QFile::NoError);
    QTest::qWait(50);
    QVERIFY(!app->doc()->isModified());
}

QStringList rows(App *app)
{
    emit app->menuBar()->findChild<QMenu *>("fileMenu")->aboutToShow();
    QMenu *menu = app->m_earlierSavesMenu;
    emit menu->aboutToShow();
    QStringList out;
    for (QAction *a : menu->actions())
        out << (a->isSeparator() ? QStringLiteral("--") : (a->isChecked() ? "✓ " : "") + a->text());
    return out;
}

/* The menu's row of @a path, chosen. */
void choose(App *app, const QString &path)
{
    rows(app);
    for (QAction *a : app->m_earlierSavesMenu->actions())
        if (!a->isSeparator() && QFileInfo(a->data().toString()) == QFileInfo(path))
        {
            a->trigger();
            QCoreApplication::processEvents();
            QTest::qWait(50);
            return;
        }
    QFAIL(qPrintable("no row for " + path));
}

/* QLC_AUTOSAVE_SHOTS: the app with @a over on it, for a person to look at:
   a box in the middle, or the Earlier Saves list open out of the File menu. */
void shoot(App *app, QWidget *over, const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_AUTOSAVE_SHOTS");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    app->resize(1280, 800);
    app->show();
    for (int i = 0; i < 10; ++i)
        QCoreApplication::processEvents();
    const qreal scale = 2;
    const auto draw = [scale](QWidget *w) {
        QPixmap pm(w->size() * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        w->render(&pm);
        return pm;
    };
    QPixmap shot = draw(app);
    QPainter p(&shot);
    if (QMenu *menu = qobject_cast<QMenu *>(over))
    {
        QMenu *file = app->menuBar()->findChild<QMenu *>("fileMenu");
        file->adjustSize();
        menu->adjustSize();
        file->setActiveAction(menu->menuAction());
        const QRect bar = app->menuBar()->actionGeometry(file->menuAction());
        const QPoint at = app->menuBar()->mapTo(app, bar.bottomLeft());
        p.drawPixmap(at, draw(file));
        p.drawPixmap(at + file->actionGeometry(menu->menuAction()).topRight(), draw(menu));
        menu->hide();
    }
    else if (over != nullptr)
    {
        over->ensurePolished();
        over->adjustSize();
        p.drawPixmap(QPoint((1280 - over->width()) / 2, 250), draw(over));
    }
    p.end();
    QVERIFY(shot.save(dir + "/earlier-" + name + ".png"));
}
}

void EarlierSaves_Test::initTestCase()
{
    QVERIFY(m_home.isValid());
    m_realHome = qgetenv("HOME");
    m_realProfile = qgetenv("USERPROFILE");
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));

    m_app = new App();
    m_app->init();
    m_app->resize(1280, 800);
}

void EarlierSaves_Test::cleanupTestCase()
{
    delete m_app;
    qputenv("HOME", m_realHome);
    if (m_realProfile.isEmpty())
        qunsetenv("USERPROFILE");
    else
        qputenv("USERPROFILE", m_realProfile);
}

void EarlierSaves_Test::cleanup()
{
    m_app->clearDocument();
}

void EarlierSaves_Test::theReplacedSaveIsKeptAsItWas()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Spring Show 1.2.qlcc");
    // No show there yet: nothing to keep, and no folder made for it.
    QVERIFY(EarlierSave::keep(show, "new"));
    QVERIFY(!QFile::exists(EarlierSave::folder(show)));

    const QDateTime when(QDate(2027, 1, 9), QTime(21, 14, 5, 678));
    writeFile(show, "first", when);
    // The same again: nothing is replaced.
    QVERIFY(EarlierSave::keep(show, "first"));
    QVERIFY(!QFile::exists(EarlierSave::folder(show)));

    QVERIFY(EarlierSave::keep(show, "second"));
    QCOMPARE(contents(show), QByteArray("first"));      // the save itself is the caller's
    const QList<EarlierSave> saves = EarlierSave::of(show);
    QCOMPARE(saves.size(), 1);
    QCOMPARE(EarlierSave::folder(show), dir.filePath("Earlier Saves"));
    QVERIFY2(QFileInfo(saves.first().path).fileName().startsWith("Spring Show 1.2 2027-01-09 21.14.05"),
             qPrintable(saves.first().path));
    QVERIFY(saves.first().path.endsWith(".qlcc"));
    QCOMPARE(contents(saves.first().path), QByteArray("first"));
    QCOMPARE(saves.first().when, when.addMSecs(-678));
    QCOMPARE(QFileInfo(saves.first().path).lastModified(), when.addMSecs(-678));

    // Another save of that very second is another file.
    writeFile(show, "second", when);
    QVERIFY(EarlierSave::keep(show, "third"));
    QCOMPARE(EarlierSave::of(show).size(), 2);
    QCOMPARE(contents(EarlierSave::of(show).first().path), QByteArray("second"));
    QCOMPARE(EarlierSave::of(show).first().n, 2);

    // An empty file is no save, nor is a name no show has.
    writeFile(show, QByteArray(), when.addSecs(9));
    QVERIFY(EarlierSave::keep(show, "third"));
    const QString copy = dir.filePath("Spring Show 1.2.qlcc.autosave-20270109-211405");
    writeFile(copy, "recovered", when);
    QVERIFY(EarlierSave::keep(copy, "third"));
    QCOMPARE(QDir(EarlierSave::folder(show)).entryList(QDir::Files).size(), 2);
}

void EarlierSaves_Test::onlyTheLastTenAreKept()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Tour.qlcc");
    const QDateTime start(QDate(2027, 1, 9), QTime(19, 0));

    // Not this show's, or not named by the app: never touched.
    QVERIFY(QDir().mkpath(EarlierSave::folder(show)));
    const QDir folder(EarlierSave::folder(show));
    const QStringList others = { "Tour 2 2026-01-01 10.00.00-0500.qlcc", "tour 2026-01-01 10.00.00-0500.qlcc",
                                 "Tour 2026-01-01 10.00.00-0500.qxw", "Tour the good one.qlcc",
                                 "Tour 2026-01-01 10.00.00-0500.sync-conflict-20260101-100000-ABCDEFG.qlcc",
                                 "Tour 2026-01-01 10.00.00-0500 before Bill touched it.qlcc" };
    for (const QString &other : others)
        writeFile(folder.filePath(other), "somebody's");

    for (int i = 0; i < 14; ++i)
    {
        writeFile(show, "save " + QByteArray::number(i), start.addSecs(60 * i));
        QVERIFY(EarlierSave::keep(show, "save " + QByteArray::number(i + 1)));
        QCOMPARE(EarlierSave::of(show).size(), qMin(i + 1, 10));
    }
    QList<EarlierSave> saves = EarlierSave::of(show);
    QCOMPARE(contents(saves.first().path), QByteArray("save 13"));
    QCOMPARE(contents(saves.last().path), QByteArray("save 4"));
    for (const QString &other : others)
        QCOMPARE(contents(folder.filePath(other)), QByteArray("somebody's"));

    // The one about to be opened outlives the save asked for before it.
    const QString wanted = saves.last().path;
    writeFile(show, "save 14", start.addSecs(60 * 14));
    QVERIFY(EarlierSave::keep(show, "save 15", wanted));
    saves = EarlierSave::of(show);
    QCOMPARE(saves.size(), 11);
    QCOMPARE(saves.last().path, wanted);
    QCOMPARE(contents(saves.at(9).path), QByteArray("save 5"));

    // An old file put in the show's place by hand is kept too, whatever its date.
    writeFile(show, "from the backup", start.addDays(-30));
    QVERIFY(EarlierSave::keep(show, "save 16"));
    saves = EarlierSave::of(show);
    QCOMPARE(saves.size(), 11);
    QCOMPARE(contents(saves.at(9).path), QByteArray("save 5"));
    QCOMPARE(contents(saves.last().path), QByteArray("from the backup"));
}

void EarlierSaves_Test::theLastOfEachDayIsKeptToo()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Tour.qlcc");
    // The show as it was at @a when, replaced by the next one.
    const auto saveAt = [&show](const QDateTime &when) {
        writeFile(show, "saved " + when.toString(Qt::ISODate).toUtf8(), when);
        QVERIFY(EarlierSave::keep(show, "the next one"));
    };
    const auto kept = [&show]() {
        QStringList out;
        for (const EarlierSave &save : EarlierSave::of(show))
            out << save.when.toString("d HH:mm");
        return out;
    };

    // Three on the 4th, two on the 6th, then twelve on the 7th.
    const QDate january(2027, 1, 1);
    for (int hour : { 9, 12, 21 })
        saveAt(QDateTime(january.addDays(3), QTime(hour, 0)));
    for (int hour : { 10, 23 })
        saveAt(QDateTime(january.addDays(5), QTime(hour, 0)));
    QCOMPARE(kept().size(), 5);
    for (int i = 0; i < 12; ++i)
        saveAt(QDateTime(january.addDays(6), QTime(19, i)));
    QStringList want;
    for (int i = 11; i >= 2; --i)
        want << QString("7 19:%1").arg(i, 2, 10, QChar('0'));
    QCOMPARE(kept(), want + QStringList({ "6 23:00", "4 21:00" }));

    // The list: the show, the last ten, and the days under a line of their own.
    m_app->clearDocument();
    QVERIFY(addNamed(m_app, "Now") != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    QStringList said = rows(m_app);
    QCOMPARE(said.size(), 1 + 1 + 10 + 1 + 2);
    QCOMPARE(said.at(1), QString("--"));
    QCOMPARE(said.at(12), QString("--"));
    QCOMPARE(said.count("--"), 2);
    for (int i = 0; i < 2; ++i)
        QCOMPARE(QFileInfo(m_app->m_earlierSavesMenu->actions().at(13 + i)->data().toString()),
                 QFileInfo(EarlierSave::of(show).at(10 + i).path));

    // The days are the save's own, wherever the computer that asks is: 11 PM
    // in New York is the next day in London, and stays that evening's last.
    QList<EarlierSave> saves = EarlierSave::of(show);
    const auto dayOf = [&](const QString &name) {
        const QString path = QDir(EarlierSave::folder(show)).filePath(name);
        writeFile(path, name.toUtf8());
        for (const EarlierSave &save : EarlierSave::of(show))
            if (QFileInfo(save.path) == QFileInfo(path))
                return save.day;
        return QDate();
    };
    QCOMPARE(dayOf("Tour 2026-12-20 23.00.00-0500.qlcc"), QDate(2026, 12, 20));
    QCOMPARE(dayOf("Tour 2026-12-21 04.30.00+0000.qlcc"), QDate(2026, 12, 21));

    // Fourteen days with a save, however far apart: from the 15th on, the oldest day goes.
    QDir(EarlierSave::folder(show)).removeRecursively();
    for (int week = 0; week < 20; ++week)
        saveAt(QDateTime(january.addDays(7 * week), QTime(20, 0)));
    saves = EarlierSave::of(show);
    QCOMPARE(saves.size(), 14);
    QCOMPARE(saves.last().day, january.addDays(7 * 6));
}

void EarlierSaves_Test::twoComputersKeepOneFile()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Shared.qlcc");
    const QDateTime when = QDateTime(QDate(2027, 1, 9), QTime(21, 14, 5), QTimeZone::UTC);
    writeFile(show, "theirs", when);
    QVERIFY(EarlierSave::keep(show, "mine"));
    const QStringList once = savedNames(show);
    QCOMPARE(once.size(), 1);

    // The other computer replaces that same save; the folder has it already.
    QVERIFY(EarlierSave::keep(show, "hers"));
    QCOMPARE(savedNames(show), once);

#ifdef Q_OS_UNIX
    /* On the road, in another time zone: the file's name has another clock,
       and it is the same moment. */
    const QByteArray home = qgetenv("TZ");
    const auto back = qScopeGuard([home]() {
        if (home.isEmpty())
            qunsetenv("TZ");
        else
            qputenv("TZ", home);
        tzset();
    });
    const auto keptIn = [&](const char *zone) {
        qputenv("TZ", zone);
        tzset();
        QDir(EarlierSave::folder(show)).removeRecursively();
        QVERIFY(EarlierSave::keep(show, "mine"));
    };
    keptIn("EST5");
    QCOMPARE(savedNames(show), QStringList{ "Shared 2027-01-09 16.14.05-0500.qlcc" });
    qputenv("TZ", "AST4");
    tzset();
    QVERIFY(EarlierSave::keep(show, "hers"));
    QCOMPARE(savedNames(show), QStringList{ "Shared 2027-01-09 16.14.05-0500.qlcc" });
    QCOMPARE(EarlierSave::of(show).first().when.toUTC(), when);
    // Half-hour zones, and ahead of UTC.
    keptIn("IST-5:30");
    QCOMPARE(savedNames(show), QStringList{ "Shared 2027-01-10 02.44.05+0530.qlcc" });
    QCOMPARE(EarlierSave::of(show).first().when.toUTC(), when);
    // Sorted by the moment, not by the clock in the name.
    writeFile(QDir(EarlierSave::folder(show)).filePath("Shared 2027-01-09 17.00.00-0500.qlcc"), "later");
    QCOMPARE(savedNames(show).first(), QString("Shared 2027-01-09 17.00.00-0500.qlcc"));
#endif
}

void EarlierSaves_Test::whichFilesAreEarlierSaves()
{
    const QString in = QDir::tempPath() + "/Shows/Earlier Saves/";
    QCOMPARE(EarlierSave::showOf(in + "Tour 2027-01-09 21.14.05-0500.qlcc"), QDir::tempPath() + "/Shows/Tour.qlcc");
    QCOMPARE(EarlierSave::showOf(in + "Tour 0.4 2027-01-09 21.14.05+0530 (2).qxw"),
             QDir::tempPath() + "/Shows/Tour 0.4.qxw");
    // Named by hand, or somewhere else: a show of its own.
    for (const QString &own : { in + "Tour.qlcc", in + "Tour 2027-01-09 21.14.05.qlcc",
                                in + "Tour 2027-13-09 21.14.05-0500.qlcc",
                                QDir::tempPath() + "/Shows/Tour 2027-01-09 21.14.05-0500.qlcc", QString() })
        QVERIFY2(EarlierSave::showOf(own).isEmpty(), qPrintable(own));

    // A show kept in that folder by hand gets no folder inside it.
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("Earlier Saves"));
    const QString own = dir.filePath("Earlier Saves/The good one.qlcc");
    writeFile(own, "one");
    QVERIFY(EarlierSave::keep(own, "two"));
    QCOMPARE(QDir(dir.filePath("Earlier Saves")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
             QStringList{ "The good one.qlcc" });
}

void EarlierSaves_Test::todayYesterdayAndTheDay()
{
    // US English prints a narrow space before PM.
    const auto said = [](const QDateTime &when, bool seconds = false) {
        const QDateTime now(QDate(2027, 1, 9), QTime(23, 30));
        return EarlierSave::label(when, now, seconds).replace(QChar(0x202f), QLatin1Char(' '));
    };
    QCOMPARE(said(QDateTime(QDate(2027, 1, 9), QTime(21, 14, 5))), QString("Today 9:14 PM"));
    QCOMPARE(said(QDateTime(QDate(2027, 1, 9), QTime(21, 14, 5)), true), QString("Today 9:14:05 PM"));
    QCOMPARE(said(QDateTime(QDate(2027, 1, 8), QTime(23, 59))), QString("Yesterday 11:59 PM"));
    QCOMPARE(said(QDateTime(QDate(2027, 1, 5), QTime(8, 5))), QString("Tuesday 8:05 AM"));
    QCOMPARE(said(QDateTime(QDate(2027, 1, 2), QTime(8, 5))), QString("1/2/27 8:05 AM"));
    // Another computer's clock is ahead: its date, never "Tomorrow".
    QCOMPARE(said(QDateTime(QDate(2027, 1, 10), QTime(0, 5))), QString("1/10/27 12:05 AM"));
}

void EarlierSaves_Test::theCuesAreCountedAsTheAppDoes()
{
    // The repo's: another test makes a folder of that name in the build.
    const QDir dir(QStringLiteral(EARLIERSAVES_SHOWS));
    QVERIFY(dir.exists());
    int counted = 0;
    for (const QString &name : { QString("SubCues-0.6.qlcc"), QString("PadBench.qlcc"),
                                 QString("hazard-arming.qlcc") })
    {
        QTemporaryDir copyDir;
        const QString copy = copyDir.filePath(name);
        QVERIFY2(QFile::copy(dir.filePath(name), copy), qPrintable(name));
        m_app->clearDocument();
        Answers any;
        QCOMPARE(m_app->loadXML(copy), QFile::NoError);
        QTest::qWait(20);
        // Saved by this build: an old show gets its Show Tree as it opens.
        const QString saved = copyDir.filePath("saved.qlcc");
        QCOMPARE(m_app->saveXML(saved), QFile::NoError);
        const int cues = CueChooser::cueCount(m_app->doc());
        QCOMPARE(qMax(0, EarlierSave::cueCount(saved)), cues);
        counted += cues;
    }
    QVERIFY2(counted > 3, qPrintable(QString::number(counted)));

    QTemporaryDir other;
    writeFile(other.filePath("stock.qxw"), "<Workspace/>");
    QCOMPARE(EarlierSave::cueCount(other.filePath("stock.qxw")), -1);
    QCOMPARE(EarlierSave::cueCount(other.filePath("gone.qlcc")), -1);
    writeFile(other.filePath("cut.qlcc"), "<Workspace><ShowTree><CueList><Cue>");
    QCOMPARE(EarlierSave::cueCount(other.filePath("cut.qlcc")), -1);
}

void EarlierSaves_Test::savingKeepsTheSaveBefore()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Weekend.qlcc");
    QVERIFY(addNamed(m_app, "One") != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    // The first save of a show replaces nothing.
    QCOMPARE(QDir(dir.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{ "Weekend.qlcc" });
    const QByteArray first = contents(show);

    // A recovery copy is not a save.
    QVERIFY(addNamed(m_app, "Two") != nullptr);
    m_app->slotAutosave();
    m_app->slotAutosave();
    QVERIFY(savedNames(show).isEmpty());

    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(savedNames(show).size(), 1);
    QCOMPARE(contents(EarlierSave::of(show).first().path), first);
    QVERIFY(contents(show).contains("Two"));
    // The recovery copy went with the save as before, and nothing else is left.
    QCOMPARE(QDir(dir.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
             (QStringList{ "Earlier Saves", "Weekend.qlcc" }));

    // Saved again as it is: not one more.
    m_app->doc()->setModified();
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(savedNames(show).size(), 1);

    // A new name is a new show: it starts with none, and the old one's stay.
    const QString next = dir.filePath("Weekend 2.qlcc");
    QCOMPARE(m_app->saveXML(next), QFile::NoError);
    QCOMPARE(m_app->fileName(), next);
    QVERIFY(savedNames(next).isEmpty());
    QCOMPARE(savedNames(show).size(), 1);
}

void EarlierSaves_Test::saveAsOverAnotherShowKeepsThatOne()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Mine.qlcc"), other = dir.filePath("Other.qlcc");
    QVERIFY(addNamed(m_app, "Of the other") != nullptr);
    QCOMPARE(m_app->saveXML(other), QFile::NoError);
    const QByteArray was = contents(other);
    m_app->clearDocument();
    QVERIFY(addNamed(m_app, "Of mine") != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);

    // Its name picked in Save As (the file dialog asks): wrong, and not lost.
    QCOMPARE(m_app->saveXML(other), QFile::NoError);
    QCOMPARE(savedNames(other).size(), 1);
    QCOMPARE(contents(EarlierSave::of(other).first().path), was);
}

void EarlierSaves_Test::whatCannotBeKeptIsSaidAndTheShowIsSaved()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Full.qlcc");
    QVERIFY(addNamed(m_app, "One") != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    // A file where the folder goes: it can't be made.
    writeFile(EarlierSave::folder(show), "in the way");

    QVERIFY(addNamed(m_app, "Two") != nullptr);
    Answers none;
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(!m_app->doc()->isModified());
    QVERIFY(contents(show).contains("Two"));
    QVERIFY2(m_app->m_viewNoticeText->text().contains("could not be put in File ▸ Earlier Saves"),
             qPrintable(m_app->m_viewNoticeText->text()));
    QCOMPARE(none.said, QStringList());
    QCOMPARE(contents(EarlierSave::folder(show)), QByteArray("in the way"));

    // Not again at every save, until one was kept.
    m_app->hideViewNotice();
    m_app->m_viewNoticeText->clear();
    QVERIFY(addNamed(m_app, "Three") != nullptr);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(m_app->m_viewNoticeText->text().isEmpty());
    QVERIFY(QFile::remove(EarlierSave::folder(show)));
    QVERIFY(addNamed(m_app, "Four") != nullptr);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(savedNames(show).size(), 1);
}

void EarlierSaves_Test::theMenuListsThem()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Listed.qlcc");
    QMenu *menu = m_app->m_earlierSavesMenu;
    QVERIFY(menu != nullptr);
    QCOMPARE(menu->title().remove('&'), QString("Earlier Saves"));

    // No show, and one saved once: grey, and says why.
    rows(m_app);
    QVERIFY(!menu->isEnabled());
    QVERIFY(menu->menuAction()->toolTip().contains("none yet"));
    QVERIFY(addNamed(m_app, "One") != nullptr);
    QCOMPARE(m_app->saveXML(show), QFile::NoError);
    rows(m_app);
    QVERIFY(!menu->isEnabled());

    // Three saves, two in one minute, cues added on the way.
    ShowTreeController *st = m_app->doc()->showTree();
    const quint32 list = st->addCueList(st->addProduction("Main"), "Cues");
    QVERIFY(st->addCue(list, -1, "First") != 0);
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime noon(now.date().addDays(-1), QTime(12, 0, 10));
    const auto saveAt = [&](const QDateTime &when) {
        QCOMPARE(m_app->saveXML(show), QFile::NoError);
        QFile f(show);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(when, QFileDevice::FileModificationTime));
    };
    saveAt(noon);
    st->addCue(list, 0, "Second");
    st->addCue(list, 1, "Third");
    saveAt(noon.addSecs(20));
    st->addCue(list, 2, "Fourth");
    saveAt(noon.addSecs(3600));

    QStringList said = rows(m_app);
    for (QString &row : said)
        row.replace(QChar(0x202f), QLatin1Char(' '));
    QVERIFY(menu->isEnabled());
    // The first save, made just now, has no cues; the show was saved at 1 PM.
    QCOMPARE(said.size(), 5);
    QCOMPARE(said.at(0), QString("✓ Last Save: Yesterday 1:00 PM · 4 Cues"));
    QCOMPARE(said.at(1), QString("--"));
    QVERIFY2(said.at(2).startsWith("Today "), qPrintable(said.at(2)));
    QCOMPARE(said.at(3), QString("Yesterday 12:00:30 PM · 3 Cues"));
    QCOMPARE(said.at(4), QString("Yesterday 12:00:10 PM · 1 Cue"));
    for (QAction *a : menu->actions())
        if (!a->isSeparator())
            QVERIFY(QFile::exists(a->data().toString()) && !a->toolTip().isEmpty());
    // Asked twice, not counted twice.
    emit menu->aboutToShow();
    QCOMPARE(menu->actions().first()->text().count("Cues"), 1);
    shoot(m_app, menu, "menu");
}

void EarlierSaves_Test::anEarlierSaveOpensAsTheShow()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Saturday.qlcc");
    makeShow(m_app, show, { "Good", "Bad" });
    const QByteArray bad = contents(show);
    const EarlierSave good = EarlierSave::of(show).first();

    Answers asked;
    choose(m_app, good.path);
    QCOMPARE(asked.said, QStringList());        // nothing to lose
    QCOMPARE(fixtures(m_app), QStringList{ "Good" });
    // It is the show, not yet saved, and its folder is where its pictures are.
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(QDir(m_app->doc()->workspacePath()), QDir(dir.path()));
    QCOMPARE(contents(show), bad);
    QVERIFY(QFile::exists(good.path));
    // Said over the tabs, with the way back; ticked in the list.
    QVERIFY2(m_app->m_viewNoticeText->text().startsWith("This is the save from "),
             qPrintable(m_app->m_viewNoticeText->text()));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Back to the Last Save"));
    QStringList said = rows(m_app);
    QVERIFY2(!said.first().startsWith("✓") && said.last().startsWith("✓"), qPrintable(said.join('\n')));
    // The list of what changed says it, not "other changes".
    const QList<ChangeJournal::Entry> entries = m_app->doc()->changeJournal()->entries();
    QCOMPARE(entries.size(), 1);
    QVERIFY(entries.first().title.contains("Opened the save from")
            || entries.first().what.contains("Opened the save from"));
    // The recent list has the show, not the save.
    for (QAction *a : m_app->m_fileOpenMenu->actions())
        QVERIFY(!a->text().contains("Earlier Saves"));
    shoot(m_app, nullptr, "opened");

    // Back, by the button: nothing changed, nothing asked.
    m_app->m_viewNoticeButton->click();
    QCoreApplication::processEvents();
    QTest::qWait(50);
    QCOMPARE(asked.said, QStringList());
    QCOMPARE(fixtures(m_app), (QStringList{ "Bad", "Good" }));
    QVERIFY(!m_app->doc()->isModified());

    // Again, and saved: it is the show, and the one it replaced is kept too.
    choose(m_app, good.path);
    m_app->slotAutosave();
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(asked.said, QStringList());        // it is no other computer's version
    QVERIFY(!m_app->doc()->isModified());
    QVERIFY(contents(show).contains("Good") && !contents(show).contains("Bad"));
    QCOMPARE(EarlierSave::of(show).size(), 2);
    QCOMPARE(contents(EarlierSave::of(show).first().path), bad);
    QVERIFY(m_app->m_openedSave.isEmpty());
    QVERIFY(!m_app->m_viewNotice->property("wanted").toBool());
    said = rows(m_app);
    QVERIFY(said.first().startsWith("✓ Last Save: "));
    QVERIFY(!QFile::exists(RecoveryCopy::fileName(show)));

    // Closed without saving instead: asked, for the show's file isn't this.
    choose(m_app, EarlierSave::of(show).first().path);
    asked.answers = QStringList{ "Don't Save" };
    QVERIFY(m_app->saveModifiedDoc("Close"));
    QCOMPARE(asked.said.size(), 1);
}

void EarlierSaves_Test::lookingThroughThemAsksNothingUntilSomethingChanges()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Looking.qlcc");
    QStringList names;
    for (int i = 0; i < 11; ++i)
        names << QString("Save %1").arg(i, 2, 10, QLatin1Char('0'));
    makeShow(m_app, show, names);
    QList<EarlierSave> saves = EarlierSave::of(show);
    QCOMPARE(saves.size(), 10);

    Answers asked({ "Cancel", "Save" });
    for (int i : { 0, 4, 9 })
    {
        choose(m_app, saves.at(i).path);
        QCOMPARE(fixtures(m_app).size(), 10 - i);
    }
    QCOMPARE(asked.said, QStringList());

    // Changed: asked. Cancel stays where it is.
    choose(m_app, saves.at(4).path);
    QVERIFY(addNamed(m_app, "Mine") != nullptr);
    choose(m_app, saves.at(9).path);
    QCOMPARE(asked.said.size(), 1);
    QVERIFY(fixtures(m_app).contains("Mine"));

    // Save saves it, which makes one more: the oldest would go, but it is the one wanted.
    choose(m_app, saves.at(9).path);
    QCOMPARE(asked.said.size(), 2);
    QVERIFY(contents(show).contains("Mine"));
    QCOMPARE(fixtures(m_app), QStringList{ "Save 00" });
    QCOMPARE(EarlierSave::of(show).size(), 11);
    for (const EarlierSave &save : saves)
        QVERIFY(QFile::exists(save.path));
}

void EarlierSaves_Test::openedFromItsFolderItIsStillTheShow()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Found.qlcc");
    makeShow(m_app, show, { "Before", "After" });
    const QString before = EarlierSave::of(show).first().path;

    // File ▸ Open.
    QTimer pick;
    pick.setInterval(10);
    connect(&pick, &QTimer::timeout, &pick, [&]() {
        QFileDialog *fd = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (fd == nullptr)
            return;
        pick.stop();
        fd->findChild<QLineEdit *>("fileNameEdit")->setText(before);
        static_cast<QDialog *>(fd)->accept();
    });
    pick.start();
    QCOMPARE(m_app->slotFileOpen(), QFile::NoError);
    QCOMPARE(m_app->fileName(), show);
    QCOMPARE(fixtures(m_app), QStringList{ "Before" });
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(m_app->m_fileOpenMenu->actions().first()->text(), show);

    // -o, or the show it starts on; the show itself deleted by mistake.
    m_app->clearDocument();
    QVERIFY(QFile::remove(show));
    m_app->openShowAtStart(before);
    QTest::qWait(50);
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(fixtures(m_app), QStringList{ "Before" });
    QVERIFY(m_app->m_viewNoticeText->text().startsWith("This is the save from "));
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(contents(show).contains("Before"));
}

void EarlierSaves_Test::aShowThatCannotBeReadOffersTheSaveBefore()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Broken.qlcc");
    makeShow(m_app, show, { "Whole", "Also whole" });
    m_app->clearDocument();
    writeFile(show, "not a show at all");

    App::s_askRecoveryOffscreen = true;
    const auto quiet = qScopeGuard([]() { App::s_askRecoveryOffscreen = false; });
    m_app->updateFileOpenMenu(show);
    QAction *recent = m_app->m_fileOpenMenu->actions().first();
    QCOMPARE(recent->text(), show);

    // Not now: the error as before, and the file as it is.
    {
        Answers answers({ "Cancel", "OK" });
        answers.onBox = [this](QMessageBox *box) {
            if (box->objectName() == "RecoverAutosave")
                shoot(m_app, box, "unreadable");
        };
        m_app->slotRecentFileClicked(recent);
        QCOMPARE(answers.said.size(), 2);
        QVERIFY2(answers.said.first().startsWith("Broken.qlcc can't be read. Open the save before it, from "),
                 qPrintable(answers.said.first()));
        QVERIFY(m_app->fileName().isEmpty());
        QCOMPARE(contents(show), QByteArray("not a show at all"));
    }

    Answers answers({ "OpenEarlierSave" });
    m_app->slotRecentFileClicked(m_app->m_fileOpenMenu->actions().first());
    QTest::qWait(50);
    QCOMPARE(answers.said.size(), 1);
    QCOMPARE(m_app->fileName(), show);
    QCOMPARE(fixtures(m_app), QStringList{ "Whole" });
    QVERIFY(m_app->doc()->isModified());
    // No way back to a file that can't be read.
    QVERIFY(m_app->m_viewNoticeText->text().startsWith("This is the save from "));
    QVERIFY(m_app->m_viewNoticeButton->isHidden());
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QVERIFY(contents(show).contains("Whole"));
}

void EarlierSaves_Test::notInOperate()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Live.qlcc");
    makeShow(m_app, show, { "Then", "Now" });
    QMenu *menu = m_app->m_earlierSavesMenu;
    rows(m_app);
    QVERIFY(menu->isEnabled());
    // Open Recent neither: one click there closed the running show.
    QMenu *recent = m_app->m_fileOpenMenu;
    m_app->updateFileOpenMenu(show);
    QVERIFY(recent->isEnabled());

    m_app->doc()->setMode(Doc::Operate);
    QVERIFY(!recent->isEnabled());
    m_app->updateFileOpenMenu(show);
    QVERIFY(!recent->isEnabled());
    QVERIFY(!menu->isEnabled());
    QVERIFY(menu->menuAction()->toolTip().contains("Operate"));
    rows(m_app);
    QVERIFY(!menu->isEnabled());
    m_app->openSaveOfThisShow(EarlierSave::of(show).first().path);
    QCOMPARE(fixtures(m_app), (QStringList{ "Now", "Then" }));

    m_app->doc()->setMode(Doc::Design);
    QVERIFY(menu->isEnabled());
    QVERIFY(recent->isEnabled());
}

void EarlierSaves_Test::whichFilesWereSavedApart()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Tour 0.4.qlcc");
    writeFile(show, "the show");
    const QDateTime when = QDateTime::currentDateTime().addSecs(-7200);
    const QStringList apart = {
        "Tour 0.4.sync-conflict-20270109-211405-ABCDEFG.qlcc",      // Syncthing
        "Tour 0.4.sync-conflict-20270109-211405.qlcc",              // before it said which computer
        "Tour 0.4 (Dink's conflicted copy 2027-01-09).qlcc",        // Dropbox
        "Tour 0.4 (conflicted copy 2027-01-09 211405).qlcc" };      // Nextcloud
    for (int i = 0; i < apart.size(); ++i)
        writeFile(dir.filePath(apart.at(i)), "another", when.addSecs(-i));
    // Another show's, a person's own copies, what Replace kept, a recovery copy, the venues.
    const QStringList others = { "Tour.sync-conflict-20270109-211405-ABCDEFG.qlcc",
                                 "Tour 0.4.sync-conflict-20270109-211405-ABCDEFG.qxw", "Tour 0.4 2.qlcc",
                                 "Tour 0.4 (1).qlcc", "Tour 0.4 (other copy 20270109-211405).qlcc",
                                 "Tour 0.4.qlcc.dink.sync-conflict-20270109-211405-ABCDEFG.autosave",
                                 "Tour 0.4.venues.sync-conflict-20270109-211405-ABCDEFG.xml" };
    for (const QString &other : others)
        writeFile(dir.filePath(other), "not this one");

    QStringList found;
    for (const EarlierSave &save : EarlierSave::savedApart(show))
    {
        QVERIFY(save.apart);
        found << QFileInfo(save.path).fileName();
    }
    QCOMPARE(found, apart);                     // the newest first
    QCOMPARE(EarlierSave::savedApart(show).first().when.toSecsSinceEpoch(), when.toSecsSinceEpoch());
    QCOMPARE(EarlierSave::savedApart(QString()).size(), 0);
    QCOMPARE(EarlierSave::of(show).size(), 0);

    // Opened from its folder it is that show; with the show gone, one of its own.
    for (const QString &name : apart)
        QCOMPARE(EarlierSave::showOf(dir.filePath(name)), show);
    QVERIFY(QFile::remove(show));
    for (const QString &name : apart)
        QVERIFY(EarlierSave::showOf(dir.filePath(name)).isEmpty());
}

void EarlierSaves_Test::aVersionSavedApartIsSaidAndOpens()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Apart.qlcc");
    const QString other = dir.filePath("Apart.sync-conflict-20270109-211405-ABCDEFG.qlcc");
    makeShow(m_app, show, { "Theirs" });
    QVERIFY(QFile::rename(show, other));
    makeShow(m_app, show, { "Before", "Ours" });
    const QByteArray theirs = contents(other), ours = contents(show);
    Answers asked;

    // Said each time the show opens, until that version was.
    for (int i = 0; i < 2; ++i)
    {
        m_app->hideViewNotice();
        m_app->clearDocument();
        m_app->openShowAtStart(show);
        QTest::qWait(50);
        const QString said = m_app->m_viewNoticeText->text();
        QVERIFY2(said.startsWith("Two computers saved Apart.qlcc before either had the other's.")
                 && said.contains("Earlier Saves"), qPrintable(said));
        QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Open the Other Version"));
        QVERIFY(!m_app->doc()->isModified());
    }
    // Its own part of the list, under the last save.
    QStringList list = rows(m_app);
    QCOMPARE(list.size(), 5);
    QVERIFY(list.at(0).startsWith("✓ Last Save: "));
    QCOMPARE(list.at(1), QString("--"));
    QVERIFY2(list.at(2).startsWith("Other Version: "), qPrintable(list.at(2)));
    QCOMPARE(list.at(3), QString("--"));
    QVERIFY(m_app->m_earlierSavesMenu->actions().at(2)->toolTip().contains("not in the show"));
    shoot(m_app, m_app->m_earlierSavesMenu, "apart");

    // Opened as the show; nothing on disk changes, and the way back is there.
    m_app->m_viewNoticeButton->click();
    QCoreApplication::processEvents();
    QTest::qWait(50);
    QCOMPARE(asked.said, QStringList());
    QCOMPARE(fixtures(m_app), QStringList{ "Theirs" });
    QCOMPARE(m_app->fileName(), show);
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(contents(show), ours);
    QCOMPARE(m_app->m_viewNoticeButton->text(), QString("Back to the Last Save"));
    QVERIFY(rows(m_app).at(2).startsWith("✓ Other Version: "));

    // Back: said no more, and still listed.
    m_app->m_viewNoticeButton->click();
    QCoreApplication::processEvents();
    QTest::qWait(50);
    QCOMPARE(fixtures(m_app), (QStringList{ "Before", "Ours" }));
    QVERIFY(!m_app->m_viewNoticeText->text().startsWith("Two computers")
            || !m_app->m_viewNotice->property("wanted").toBool());
    QVERIFY(rows(m_app).at(2).startsWith("Other Version: "));

    // Saved as the show: the one it replaces is an earlier save, and that file stays.
    choose(m_app, other);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    QCOMPARE(asked.said, QStringList());
    QVERIFY(contents(show).contains("Theirs"));
    QCOMPARE(contents(EarlierSave::of(show).first().path), ours);
    QCOMPARE(contents(other), theirs);
    /* Then it is missing nowhere: not on another computer that never opened
       it, nor after the next save. */
    QSettings().remove("workspace/savedApartOpened");
    for (int i = 0; i < 2; ++i)
    {
        QCOMPARE(EarlierSave::savedApart(show).size(), 0);
        QVERIFY(!m_app->saySavedApart());
        QVERIFY(!rows(m_app).join('\n').contains("Other Version"));
        QVERIFY(addNamed(m_app, "Later") != nullptr);
        QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    }
    // Opened from its folder all the same: that save, with its time.
    m_app->clearDocument();
    m_app->openShowAtStart(other);
    QTest::qWait(50);
    QCOMPARE(m_app->fileName(), show);
    QCOMPARE(fixtures(m_app), QStringList{ "Theirs" });
    QVERIFY2(!m_app->m_viewNoticeText->text().startsWith("This is the save from ."),
             qPrintable(m_app->m_viewNoticeText->text()));
}

void EarlierSaves_Test::aVersionSavedApartComesWhileTheShowIsOpen()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("Open.qlcc");
    const QString other = dir.filePath("Open.sync-conflict-20270109-211405-ABCDEFG.qlcc");
    makeShow(m_app, show, { "Theirs" });
    const QByteArray theirs = contents(show);
    QVERIFY(QFile::remove(show));               // or it would be one of the earlier saves
    makeShow(m_app, show, { "Ours" });
    m_app->hideViewNotice();
    const auto said = [this]() {
        return m_app->m_viewNotice->property("wanted").toBool() ? m_app->m_viewNoticeText->text() : QString();
    };
    m_app->slotLookForOtherChanges();
    QCOMPARE(said(), QString());

    /* Saved here just now, so the show's own date is new: said at the first
       look all the same. Not in Operate; back in Design, once. */
    QVERIFY(addNamed(m_app, "Ours too") != nullptr);
    QCOMPARE(m_app->slotFileSave(), QFile::NoError);
    writeFile(other, theirs);
    m_app->doc()->setMode(Doc::Operate);
    m_app->slotLookForOtherChanges();
    QVERIFY(!said().startsWith("Two computers"));
    m_app->doc()->setMode(Doc::Design);
    m_app->slotLookForOtherChanges();
    QVERIFY2(said().startsWith("Two computers saved Open.qlcc"), qPrintable(said()));
    m_app->hideViewNotice();
    m_app->slotLookForOtherChanges();
    QCOMPARE(said(), QString());

    // Work in hand: opening it asks first, and Cancel stays.
    QVERIFY(addNamed(m_app, "Mine") != nullptr);
    Answers asked({ "Cancel" });
    choose(m_app, other);
    QCOMPARE(asked.said.size(), 1);
    QVERIFY(fixtures(m_app).contains("Mine"));

    // Another one: both are counted, the newest first.
    const QString later = dir.filePath("Open.sync-conflict-20270110-090000-HIJKLMN.qlcc");
    writeFile(later, theirs, QDateTime::currentDateTime().addSecs(60));
    m_app->slotLookForOtherChanges();
    QVERIFY2(said().contains("2 other versions"), qPrintable(said()));

    /* The show changed too: that comes first, and the open show is the old one. */
    m_app->hideViewNotice();
    QVERIFY(QFile::remove(show));
    writeFile(show, theirs, QDateTime::currentDateTime().addSecs(120));
    writeFile(dir.filePath("Open.sync-conflict-20270111-090000-HIJKLMN.qlcc"), theirs);
    m_app->slotLookForOtherChanges();
    QVERIFY2(said().startsWith("Another computer changed Open.qlcc"), qPrintable(said()));
    m_app->slotLookForOtherChanges();
    QVERIFY2(said().startsWith("Another computer changed Open.qlcc"), qPrintable(said()));
}

QTEST_MAIN(EarlierSaves_Test)
