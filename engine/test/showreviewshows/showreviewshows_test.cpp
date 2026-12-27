/*
  Q Light Controller Plus - Unit test
  showreviewshows_test.cpp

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
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTextStream>
#include <QGuiApplication>
#include <QProcess>
#include <QDir>
#include <QDirIterator>
#include <QSet>
#include <algorithm>

#include "showreviewshows_test.h"
#include "showreviewcli.h"

namespace
{
/* Every show the repo ships or tracks (docs/course/shows, resources/samples,
   the shows under the test directories; not test-workspaces, dev scratch) has a file in
   expected/ listing what Show Review finds in it: one line per finding, "CHECK
   severity target,target" (what it is about, not its wording), sorted, open
   findings only. A change that makes a show newly warn, or stop warning,
   fails with the lines gained and lost. To change them on purpose:
       QLC_REVIEW_UPDATE=1 (the test rewrites expected/ and prints each file)
   see docs/dev/REVIEW_GATE.md. FILE-03 (this computer's copy of an embedded
   definition differs) is left out: it depends on the user's own fixtures
   folder. Why the course shows carry what they do (all verified 2026-11-06):
   - PAT-06 (note): the course rig patches no output on purpose.
   - FIX-17, FIX-18 (notes): definitions of the rig, not the lesson.
   - PWR-12 (warning), from 1.3: the audience-tower washes clip the cyc in Verse.
   - No MOV-08: lessons 1.3 and 2.5 mark the movers; a rebuilt show that loses
     those marks fails here.
   - CUE-08 (note) from 2.1, CUE-15 (note) from 2.7, TEACH-01 (note) 3.6's start.
   - CUE-01, CUE-02, VC-03: 3.9's start is broken on purpose (3.9 mends them).
   - FIX-07 (note): the sample's generic dimmers give no power figure.
   - FIX-03 (warning): stage-show carries the Betopper LM70 from before its
     strobe range was corrected. Only the repo's definitions count here. */

/** One show: its path and the name of its expected file. */
struct ShowFile
{
    QString path;
    QString id;         //!< repo-relative path, '/' as "__"
};

QString rootDir() { return QString(REPO_ROOT); }

QString idOf(const QString &path)
{
    QString rel = QDir(rootDir()).relativeFilePath(path);
    rel.replace('/', QLatin1String("__"));
    // .gitignore drops "ui_*": a name may not start that way.
    return QStringLiteral("show__") + rel;
}

bool isShow(const QString &name)
{
    return name.endsWith(QLatin1String(".qlcc")) || name.endsWith(QLatin1String(".qxw"));
}

/** The shows: those git tracks when this is a checkout (a developer's
 *  untracked scratch shows are not the gate's business), else the files. */
QList<ShowFile> allShows()
{
    QStringList paths;
    if (QFileInfo::exists(rootDir() + "/.git"))
    {
        QProcess git;
        git.setWorkingDirectory(rootDir());
        git.start(QStringLiteral("git"), { QStringLiteral("ls-files"), QStringLiteral("-z"), QStringLiteral("--"),
                                           QStringLiteral("*.qlcc"), QStringLiteral("*.qxw") });
        if (git.waitForFinished(15000) && git.exitCode() == 0)
            for (const QByteArray &p : git.readAllStandardOutput().split('\0'))
                if (!p.isEmpty())
                    paths << rootDir() + "/" + QString::fromUtf8(p);
    }
    if (paths.isEmpty())
    {
        // A source archive (the gate's copy): every show file is tracked.
        QDirIterator it(rootDir(), { "*.qlcc", "*.qxw" }, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
            paths << it.next();
    }
    QList<ShowFile> shows;
    for (const QString &p : paths)
    {
        // test-workspaces are dev scratch shows: they change whenever someone works
        // with them, and say nothing about the classroom.
        if (!isShow(p) || p.contains(QLatin1String("/test-workspaces/")) || p.contains(QLatin1String("/build")) || p.endsWith(QLatin1String("notashow.qxw")))
            continue;
        // evo26.qxw is shipped three times as the same import fixture: one copy.
        if (p.endsWith(QLatin1String("/evo26.qxw")) && !p.contains(QLatin1String("engine/test/configimport")))
            continue;
        shows.append({ p, idOf(p) });
    }
    std::sort(shows.begin(), shows.end(), [](const ShowFile &a, const ShowFile &b) { return a.id < b.id; });
    return shows;
}

QString expectedFile(const ShowFile &s)
{
    return QString(EXPECTED_DIR) + "/" + s.id + ".txt";
}

QString readText(const QString &path, bool *ok)
{
    QFile f(path);
    *ok = f.open(QIODevice::ReadOnly | QIODevice::Text);
    return *ok ? QString::fromUtf8(f.readAll()) : QString();
}

QString resourceDir()
{
    return QString(QLC_TEST_RESOURCE_ROOT);
}

/** The open findings of @a path as sorted "CHECK severity targets" lines,
 *  or "UNREADABLE ..." on its own. @a detail gets the messages, to show. */
QString reviewed(const QString &path, QString *detail)
{
    QString text, errors;
    QTextStream out(&text), err(&errors);
    const int code = ShowReviewCli::run({ "--review", path, "--min", "note", "--format", "json" }, out, err, true,
                                        resourceDir());
    out.flush();
    if (code == int(ShowReviewCli::Unreadable))
        return QStringLiteral("UNREADABLE ") + errors;
    const QJsonObject json = QJsonDocument::fromJson(text.toUtf8()).object();
    QStringList lines;
    for (const QJsonValue &v : json.value("findings").toArray())
    {
        const QJsonObject f = v.toObject();
        if (f.value("state").toString() != QLatin1String("open"))
            continue;
        if (f.value("check").toString() == QLatin1String("FILE-03"))
            continue;
        QStringList targets;
        for (const QJsonValue &t : f.value("targets").toArray())
            targets << t.toString();
        targets.sort();
        // A finding about dozens of things: the first few, the count, and a hash of
        // the whole list (a changed list still fails; the file stays readable).
        if (targets.count() > 4)
        {
            const quint16 sum = qChecksum(targets.join(',').toUtf8());
            const int n = targets.count();
            targets = targets.mid(0, 4);
            targets << QStringLiteral("...%1total#%2").arg(n).arg(sum, 4, 16, QLatin1Char('0'));
        }
        lines << QStringLiteral("%1 %2 %3").arg(f.value("check").toString(), f.value("severity").toString(),
                                               targets.join(','));
        if (detail)
            *detail += QStringLiteral("  %1 %2: %3\n").arg(f.value("check").toString(), f.value("severity").toString(),
                                                             f.value("message").toString());
    }
    lines.sort();
    return lines.isEmpty() ? QString() : lines.join('\n') + '\n';
}

QString diff(const QString &want, const QString &got)
{
    const QStringList w = want.split('\n', Qt::SkipEmptyParts), g = got.split('\n', Qt::SkipEmptyParts);
    QString out;
    for (const QString &l : g)
        if (!w.contains(l))
            out += "  + " + l + "   (new)\n";
    for (const QString &l : w)
        if (!g.contains(l))
            out += "  - " + l + "   (gone)\n";
    return out;
}
}

void ShowReviewShows_Test::everyShippedShowReviewsAsExpected()
{
    // Loading a show talks a lot (hundreds of lines per show); only the
    // verdicts matter, and QtTest stops printing after its warning limit.
    const QtMessageHandler previous = qInstallMessageHandler(
        [](QtMsgType type, const QMessageLogContext &, const QString &msg) {
            if (type == QtInfoMsg)
                fprintf(stderr, "%s\n", qPrintable(msg));
        });
    struct Restore { QtMessageHandler h; ~Restore() { qInstallMessageHandler(h); } } restore{ previous };

    const bool update = qEnvironmentVariableIsSet("QLC_REVIEW_UPDATE");
    QStringList failures;
    const QList<ShowFile> shows = allShows();
    QVERIFY(shows.count() > 30);
    for (const ShowFile &s : shows)
    {
        QString detail;
        const QString got = reviewed(s.path, &detail);
        QVERIFY2(!got.startsWith(QLatin1String("UNREADABLE")), qPrintable(s.id + " " + got));
        // The shows students open are never blocked; a test show may be, on purpose.
        const bool shipped = s.path.contains(QLatin1String("/docs/course/")) || s.path == QString(SAMPLE_SHOW);
        QVERIFY2(!shipped || !got.contains(QLatin1String(" blocker ")),
                 qPrintable(s.id + " has a blocker\n" + detail));
        bool ok = false;
        const QString want = readText(expectedFile(s), &ok);
        if (update)
        {
            // Written where the source is; also printed, for a run whose copy is thrown away.
            if (!ok || want != got)
            {
                QFile f(expectedFile(s));
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                    f.write(got.toUtf8());
            }
            // Where a gate pool run's shots are collected (--shots DIR), for a copy that is thrown away.
            const QString keep = qEnvironmentVariable("QLC_SHOT_DIR");
            if (!keep.isEmpty())
            {
                QDir(keep).mkpath(QStringLiteral("expected"));
                QFile k(keep + "/expected/" + s.id + ".txt");
                if (k.open(QIODevice::WriteOnly | QIODevice::Truncate))
                    k.write(got.toUtf8());
            }
            fprintf(stderr, "=== EXPECTED %s.txt\n%s=== END\n", qPrintable(s.id), qPrintable(got));
            continue;
        }
        if (!ok)
            failures << QStringLiteral("%1: no expected file (new show?)\n%2").arg(s.id, got.isEmpty() ? QStringLiteral("  (no findings)\n") : got);
        else if (want != got)
            failures << QStringLiteral("%1:\n%2").arg(s.id, diff(want, got));
    }
    QVERIFY2(failures.isEmpty(),
             qPrintable(QStringLiteral("Show Review findings changed in %1 show(s):\n%2\nIf intended: QLC_REVIEW_UPDATE=1 "
                                       "(docs/dev/REVIEW_GATE.md), and say why in the commit.")
                            .arg(failures.count()).arg(failures.join('\n'))));
}

void ShowReviewShows_Test::theTableCoversEveryShippedShow()
{
    QSet<QString> listed;
    const QStringList files = QDir(EXPECTED_DIR).entryList({ "*.txt" }, QDir::Files);
    for (const QString &f : files)
        listed.insert(f);
    QVERIFY(files.count() > 30);
    QSet<QString> ids;
    for (const ShowFile &s : allShows())
    {
        ids.insert(s.id + ".txt");
        QVERIFY2(listed.contains(s.id + ".txt"), qPrintable(s.path + " is tracked but has no expected file"));
    }
    for (const QString &f : files)
        QVERIFY2(ids.contains(f) || qEnvironmentVariableIsSet("QLC_REVIEW_UPDATE"),
                 qPrintable("expected/" + f + " names a show that is gone: delete it"));
    // The ones a student opens first.
    QVERIFY(ids.contains(idOf(QString(SAMPLE_SHOW)) + ".txt"));
    QVERIFY(ids.contains(idOf(QString(COURSE_SHOWS_DIR) + "/ShowChoir-Classroom.qlcc") + ".txt"));
}

QTEST_MAIN(ShowReviewShows_Test)
