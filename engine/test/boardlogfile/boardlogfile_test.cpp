/*
  Q Light Controller Plus - qlcconsole
  boardlogfile_test.cpp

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

#include <QDir>
#include <QFileInfo>
#include <functional>
#include <QElapsedTimer>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include "boardlogfile_test.h"
#include "boardlogfile.h"
#include "surfaceboardlog.h"
#include "doc.h"
#include <QTemporaryDir>

namespace
{
QStringList logs(const QString &dir, const QString &filter = QStringLiteral("*.log"))
{
    return QDir(dir).entryList({filter}, QDir::Files, QDir::Name);
}

QString slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

bool waitFor(const std::function<bool()> &ok, int ms = 4000)
{
    QElapsedTimer t;
    t.start();
    while (!ok() && t.elapsed() < ms)
        QTest::qWait(20);
    return ok();
}
}

void BoardLogFile_Test::initTestCase()
{
    static QTemporaryDir settings;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
}

void BoardLogFile_Test::linesReachTheFileInOrderWithTimestamps()
{
    QTemporaryDir dir;
    BoardLogWriter w(dir.path());
    const qint64 t0 = QDateTime(QDate(2026, 12, 2), QTime(15, 2, 11, 402)).toMSecsSinceEpoch();
    for (int i = 0; i < 5; ++i)
        w.append(QStringLiteral("APC40"), t0 + i, QStringLiteral("IN   B0 01 %1  CC 1").arg(i));
    w.flush();
    QCOMPARE(logs(dir.path()).size(), 1);
    const QStringList lines = slurp(dir.path() + '/' + logs(dir.path()).first()).split('\n', Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 5);
    for (int i = 0; i < 5; ++i)
    {
        QVERIFY(lines.at(i).startsWith(QStringLiteral("2026-12-02 15:02:11.%1  IN").arg(402 + i)));
        QVERIFY(lines.at(i).contains(QStringLiteral("B0 01 %1").arg(i)));
    }
}

void BoardLogFile_Test::aFileRotatesAndOnlyTheNewestTwentyStay()
{
    QTemporaryDir dir;
    // 100-byte files: a line or two each, so many files in one second.
    BoardLogWriter w(dir.path(), 100, 20);
    for (int i = 0; i < 60; ++i)
    {
        w.append(QStringLiteral("PMJ"), 1000 + i, QStringLiteral("n%1").arg(i, 3, 10, QLatin1Char('0')).leftJustified(80, QLatin1Char('x')));
        w.flush();
    }
    const QStringList files = logs(dir.path());
    QCOMPARE(files.size(), 20);
    // The newest ones: the last line is in the newest file, the first lines are gone.
    const QString newest = slurp(dir.path() + QStringLiteral("/PMJ-latest.txt")).trimmed();
    QVERIFY(slurp(newest).contains(QStringLiteral("n059")));
    QString all;
    for (const QString &f : files)
        all += slurp(dir.path() + '/' + f);
    QVERIFY(all.contains(QStringLiteral("n040")));
    QVERIFY(!all.contains(QStringLiteral("n000")));
    QVERIFY(!all.contains(QStringLiteral("n039")));
    // Another board's files are not counted against it.
    w.append(QStringLiteral("APC"), 1, QStringLiteral("x"));
    w.flush();
    QCOMPARE(logs(dir.path(), QStringLiteral("APC-*.log")).size(), 1);
    QCOMPARE(logs(dir.path(), QStringLiteral("PMJ-*.log")).size(), 20);
    // Old files go at start too.
    for (int i = 0; i < 5; ++i)
        QVERIFY(QFile(dir.path() + QStringLiteral("/PMJ-2020010%1-000000.log").arg(i + 1)).open(QIODevice::WriteOnly));
    BoardLogWriter again(dir.path(), 100, 20);
    QCOMPARE(logs(dir.path(), QStringLiteral("PMJ-*.log")).size(), 20);
    QVERIFY(!QFileInfo::exists(dir.path() + QStringLiteral("/PMJ-20200101-000000.log")));
}

void BoardLogFile_Test::theLatestFileIsNamed()
{
    QTemporaryDir dir;
    BoardLogWriter w(dir.path());
    w.append(QStringLiteral("Mackie C4"), 1, QStringLiteral("x"));
    w.flush();
    const QString latest = slurp(dir.path() + QStringLiteral("/Mackie_C4-latest.txt")).trimmed();
    QVERIFY(!latest.isEmpty());
    QCOMPARE(latest, w.currentFile(QStringLiteral("Mackie C4")));
    QVERIFY(QFileInfo::exists(latest));
}

void BoardLogFile_Test::theDiskIsNotTouchedOnTheCallersThread()
{
    QTemporaryDir dir;
    QSettings().remove(SurfaceBoardLog::keepOnDiskSetting());
    Doc doc(this);
    SurfaceBoardLog log(&doc);
    log.startFileLog(dir.path());
    QVERIFY(log.fileWriter() != nullptr);
    QVERIFY(log.fileWriter()->thread() != QThread::currentThread());
    log.note(0, QStringLiteral("first"));
    log.note(0, QStringLiteral("second"));
    // The note returned with nothing on disk: the write is the writer's, later.
    QVERIFY(logs(dir.path()).isEmpty());
    QVERIFY(waitFor([&]() { return !logs(dir.path()).isEmpty(); }));
    QVERIFY(log.fileWriter()->writerThread() != nullptr);
    QVERIFY(log.fileWriter()->writerThread() != QThread::currentThread());
    const QString f = dir.path() + '/' + logs(dir.path()).first();
    QVERIFY(waitFor([&]() { return slurp(f).contains(QStringLiteral("second")); }));
    const QString text = slurp(f);
    QVERIFY(text.indexOf(QStringLiteral("first")) < text.indexOf(QStringLiteral("second")));
    QVERIFY(logs(dir.path()).first().startsWith(QStringLiteral("universe-1-")));
}

void BoardLogFile_Test::clearWritesAMarkerAndKeepsTheHistory()
{
    QTemporaryDir dir;
    Doc doc(this);
    SurfaceBoardLog log(&doc);
    log.startFileLog(dir.path());
    log.note(0, QStringLiteral("before"));
    log.clear(0);
    log.note(0, QStringLiteral("after"));
    QVERIFY(log.entries(0).size() == 1);   // the window's view is cleared
    QVERIFY(waitFor([&]() { return !logs(dir.path()).isEmpty() && slurp(dir.path() + '/' + logs(dir.path()).first()).contains(QStringLiteral("after")); }));
    const QString text = slurp(dir.path() + '/' + logs(dir.path()).first());
    const int b = text.indexOf(QStringLiteral("before")), c = text.indexOf(QStringLiteral("-- cleared --")),
              a = text.indexOf(QStringLiteral("after"));
    QVERIFY(b >= 0 && b < c && c < a);
}

void BoardLogFile_Test::theSettingOffWritesNothing()
{
    QTemporaryDir dir;
    Doc doc(this);
    SurfaceBoardLog log(&doc);
    log.startFileLog(dir.path());
    log.setKeepOnDisk(false);
    log.note(0, QStringLiteral("nothing"));
    log.clear(0);
    log.notePort(QStringLiteral("a port"));
    QTest::qWait(BoardLogWriter::kFlushMs * 2);
    QVERIFY(logs(dir.path()).isEmpty());
    log.setKeepOnDisk(true);
    log.note(0, QStringLiteral("now"));
    QVERIFY(waitFor([&]() { return !logs(dir.path()).isEmpty(); }));
}

void BoardLogFile_Test::theAppsMessagesAreKept()
{
    QTemporaryDir dir;
    Doc doc(this);
    SurfaceBoardLog log(&doc);
    log.setKeepOnDisk(true);
    log.logMessage(QStringLiteral("no file yet"), true);
    log.startFileLog(dir.path());
    log.setKeepOnDisk(true);
    log.logMessage(QStringLiteral("X-Touch: Lanterns is not a Show Tree cue's layer."), true);
    log.logMessage(QStringLiteral("GO Act 1"), false);
    QVERIFY(waitFor([&]() { return !logs(dir.path()).isEmpty() && slurp(dir.path() + '/' + logs(dir.path()).first()).contains(QStringLiteral("GO Act 1")); }));
    QVERIFY(logs(dir.path()).first().startsWith(QStringLiteral("messages-")));
    const QString text = slurp(dir.path() + '/' + logs(dir.path()).first());
    QVERIFY(text.contains(QStringLiteral("PROBLEM  X-Touch: Lanterns")));
    QVERIFY(!text.contains(QStringLiteral("PROBLEM  GO")));
}

QTEST_MAIN(BoardLogFile_Test)
