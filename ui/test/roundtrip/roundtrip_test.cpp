/*
  Q Light Controller Plus - qlcconsole fork
  roundtrip_test.cpp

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
#include <QXmlStreamReader>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QMap>
#include <QDir>
#include <QDirIterator>
#ifdef Q_OS_LINUX
#include <cerrno>
#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "roundtrip_test.h"
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "qlcfixturedefcache.h"
#include "qlcmodifierscache.h"
#include "rgbscriptscache.h"
#include "doc.h"
#include "mastertimer.h"
#include "function.h"
#include "functionparent.h"
#include "../../../tools/showfuzz/mutate.h"

void RoundTrip_Test::initTestCase()
{
    // A home and settings of its own, before App exists (autosave_test says why).
    QVERIFY(m_home.isValid());
    m_realHome = qgetenv("HOME");
    m_realProfile = qgetenv("USERPROFILE");
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));

    m_app = new App();
    m_app->init();
    Doc *doc = m_app->doc();
    QVERIFY(doc->fixtureDefCache()->loadMap(QDir(QLC_TEST_RESOURCE_ROOT "fixtures")));
    QVERIFY(doc->modifiersCache()->load(QDir(QLC_TEST_RESOURCE_ROOT "modifierstemplates"), true));
    QVERIFY(doc->rgbScriptsCache()->load(QDir(QLC_TEST_RESOURCE_ROOT "rgbscripts")));

    // What an open or a save may ask is answered with its default.
    QTimer *t = new QTimer(m_app);
    connect(t, &QTimer::timeout, t, []() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            box->accept();
    });
    t->start(20);
}

void RoundTrip_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
    qputenv("HOME", m_realHome);
    if (m_realProfile.isEmpty())
        qunsetenv("USERPROFILE");
    else
        qputenv("USERPROFILE", m_realProfile);
}

/* Each element's text and each attribute, with where it stands, and how many
   there are: in any order, for a save may put things in another. */
static QMap<QString, int> saidIn(const QByteArray &xml, QString *error)
{
    QMap<QString, int> said;
    QStringList at;
    QXmlStreamReader r(xml);
    while (!r.atEnd())
    {
        switch (r.readNext())
        {
            case QXmlStreamReader::StartElement:
            {
                QString name = r.name().toString();
                const QXmlStreamAttributes attributes = r.attributes();
                const QString id = attributes.value(QLatin1String("ID")).toString();
                if (!id.isEmpty())
                    name += QLatin1Char('#') + id;
                at << name;
                const QString path = at.join(QLatin1Char('/'));
                ++said[path];
                for (const QXmlStreamAttribute &a : attributes)
                    ++said[path + QLatin1Char('@') + a.name().toString() + QLatin1Char('=') + a.value().toString()];
                break;
            }
            case QXmlStreamReader::Characters:
                if (!r.isWhitespace())
                    ++said[at.join(QLatin1Char('/')) + QLatin1Char('=') + r.text().toString().trimmed()];
                break;
            case QXmlStreamReader::EndElement:
                at.removeLast();
                break;
            default:
                break;
        }
    }
    if (r.hasError())
        *error = r.errorString();
    return said;
}

void RoundTrip_Test::nothingIsLost_data()
{
    QTest::addColumn<QString>("path");
    // Four in the gate; ROUNDTRIP_ALL=folder takes every one, and leaves what was saved there.
    const QStringList few { "PadBench.qlcc", "hazard-arming.qlcc", "surfacetesting.qxw", "Theatre-Stage.qlcc" };
    const bool all = !qEnvironmentVariableIsEmpty("ROUNDTRIP_ALL");
    const QDir root(QStringLiteral(QLC_TEST_RESOURCE_ROOT ".."));
    for (const char *folder : { "test-workspaces", "resources/templates/shows", "resources/samples" })
    {
        const QDir dir(root.filePath(QLatin1String(folder)));
        for (const QString &file : dir.entryList({ "*.qlcc", "*.qxw" }, QDir::Files, QDir::Name))
            if (all ? !file.startsWith(QLatin1String("DanceHysteria"))      // an early copy of a real show: left alone
                    : few.contains(file))
                QTest::newRow(qPrintable(file)) << dir.absoluteFilePath(file);
    }
}

void RoundTrip_Test::nothingIsLost()
{
    QFETCH(QString, path);
    const auto contents = [](const QString &of) {
        QFile f(of);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    QTemporaryDir dir;
    const QString first = dir.filePath("first.qlcc"), second = dir.filePath("second.qlcc");
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QVERIFY2(!m_app->doc()->errorLog().contains("left out"), qPrintable(m_app->doc()->errorLog()));
    QCOMPARE(m_app->saveXML(first), QFile::NoError);
    m_app->clearDocument();     // as File > Open does
    QCOMPARE(m_app->loadXML(first), QFile::NoError);
    QCOMPARE(m_app->saveXML(second), QFile::NoError);
    m_app->clearDocument();

    QString error;
    const QMap<QString, int> was = saidIn(contents(path), &error);
    const QMap<QString, int> one = saidIn(contents(first), &error);
    const QMap<QString, int> two = saidIn(contents(second), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const QString keep = qEnvironmentVariable("ROUNDTRIP_ALL");
    if (!keep.isEmpty())
    {
        QFile::copy(first, keep + QLatin1Char('/') + QFileInfo(path).fileName() + QLatin1String(".1"));
        QFile::copy(second, keep + QLatin1Char('/') + QFileInfo(path).fileName() + QLatin1String(".2"));
        // An older show's: what its first save says in another way, or no more.
        for (auto it = was.constBegin(); it != was.constEnd(); ++it)
            if (one.value(it.key()) < it.value())
                qInfo().noquote() << "OLD" << it.value() - one.value(it.key()) << it.key().left(300);
    }

    QStringList changed;
    for (auto it = one.constBegin(); it != one.constEnd(); ++it)
        if (two.value(it.key()) != it.value())
            changed << QStringLiteral("%1 was there %2 times, now %3").arg(it.key().left(300)).arg(it.value()).arg(two.value(it.key()));
    for (auto it = two.constBegin(); it != two.constEnd(); ++it)
        if (!one.contains(it.key()))
            changed << QStringLiteral("%1 is new").arg(it.key().left(300));
    QVERIFY2(changed.isEmpty(), qPrintable(changed.mid(0, 20).join(QLatin1Char('\n'))));
}

void RoundTrip_Test::numbersNoStageHas_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QString>("number");
    // Between them: trusses, pipes, platforms, scenery, targets, the house.
    QStringList files { "resources/templates/shows/Rock-Band-Stage.qlcc", "resources/templates/shows/Theatre-Stage.qlcc" };
    if (!qEnvironmentVariableIsEmpty("ROUNDTRIP_ALL"))
        files << "test-workspaces/stage-structures-demo.qxw";       // towers too, and 20 s
    for (const QString &file : std::as_const(files))
        for (const char *number : { "nan", "-inf", "1e300" })
            QTest::addRow("%s %s", number, qPrintable(file)) << QStringLiteral(QLC_TEST_RESOURCE_ROOT "../") + file << QString::fromLatin1(number);
}

void RoundTrip_Test::numbersNoStageHas()
{
    QFETCH(QString, path);
    QFETCH(QString, number);
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    const qsizetype from = xml.indexOf(QLatin1String("<Monitor")), to = xml.indexOf(QLatin1String("</Monitor>"));
    QVERIFY(from > 0 && to > from);
    // Each number but those that say which: an ID, a fixture, a layer, a colour.
    static const QRegularExpression value(QStringLiteral(" (\\w+)=\"-?[0-9]+(\\.[0-9]+)?\""));
    static const QRegularExpression which(QStringLiteral("ID|Fixture|Head|Group|Layer|Color|Mode|Type|Kind"));
    QString stage;
    qsizetype at = from;
    int changed = 0;
    for (auto it = value.globalMatch(xml.mid(from, to - from)); it.hasNext(); )
    {
        const QRegularExpressionMatch m = it.next();
        if (m.captured(1).contains(which))
            continue;
        stage += xml.mid(at, from + m.capturedStart() - at) + QStringLiteral(" %1=\"%2\"").arg(m.captured(1), number);
        at = from + m.capturedEnd();
        ++changed;
    }
    QVERIFY(changed > 50);
    xml = xml.left(from) + stage + xml.mid(at);

    QTemporaryDir dir;
    const QString damaged = dir.filePath("Damaged.qlcc"), again = dir.filePath("Again.qlcc");
    QFile d(damaged);
    QVERIFY(d.open(QIODevice::WriteOnly) && d.write(xml.toUtf8()) > 0);
    d.close();
    QCOMPARE(m_app->loadXML(damaged), QFile::NoError);
    QTest::qWait(50);
    QCOMPARE(m_app->saveXML(again), QFile::NoError);
    m_app->clearDocument();

    QFile a(again);
    QVERIFY(a.open(QIODevice::ReadOnly));
    const QString saved = QString::fromUtf8(a.readAll());
    static const QRegularExpression none(QStringLiteral("<[^>]*=\"(-?nan|-?inf|-?[0-9.]+e\\+[0-9]+)\"[^>]*>"));
    QStringList left;
    for (auto it = none.globalMatch(saved); it.hasNext(); )
        left << it.next().captured(0).left(300);
    QVERIFY2(left.isEmpty(), qPrintable(QStringLiteral("%1:\n").arg(left.size()) + left.mid(0, 40).join(QLatin1Char('\n'))));
}

void RoundTrip_Test::damagedShowsNeverStopTheApp()
{
    const QStringList range = qEnvironmentVariable("ROUNDTRIP_DAMAGED").split(QLatin1Char(','));
    if (range.size() != 2)
        QSKIP("ROUNDTRIP_DAMAGED isn't set");
    QList<QByteArray> shows;
    for (const char *file : { "test-workspaces/show-test.qxw", "test-workspaces/hazard-arming.qlcc", "test-workspaces/PadBench.qlcc",
                              "test-workspaces/rainbow-movers.qlcc", "test-workspaces/staff-test.qxw",
                              "resources/samples/Sample.qxw", "resources/templates/shows/Theatre-Stage.qlcc" })
    {
        QFile f(QStringLiteral(QLC_TEST_RESOURCE_ROOT "../") + QLatin1String(file));
        QVERIFY2(f.open(QIODevice::ReadOnly), file);
        shows << f.readAll();
    }
    for (int seed = range.at(0).toInt(); seed < range.at(1).toInt(); ++seed)
    {
        QByteArray xml = shows.at(seed % shows.size());
        for (int i = 0; i < 1 + seed % 7; ++i)
            xml = Mutator(xml, uint(seed * 31 + i)).run();
        QTemporaryDir dir;
        const QString path = dir.filePath("Damaged.qlcc");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size());
        f.close();
        const QString keep = qEnvironmentVariable("ROUNDTRIP_ALL");
        if (!keep.isEmpty())
            QFile::copy(path, keep + QStringLiteral("/damaged-%1.qlcc").arg(seed));
        qInfo() << "damaged show" << seed;
        QElapsedTimer t;
        t.start();
        if (m_app->loadXML(path) == QFile::NoError)
        {
            const qint64 opened = t.elapsed();
            Doc *doc = m_app->doc();
            const QList<Function *> functions = doc->functions();
            for (int i = 0; i < functions.size() && i < 40; ++i)
                functions.at(i)->start(doc->masterTimer(), FunctionParent::master());
            QTest::qWait(150);
            for (Function *function : doc->functions())
                function->stop(FunctionParent::master());
            QCOMPARE(m_app->saveXML(dir.filePath("Again.qlcc")), QFile::NoError);
            m_app->clearDocument();
            QCOMPARE(m_app->loadXML(dir.filePath("Again.qlcc")), QFile::NoError);
            QVERIFY2(m_app->damagedFile().isEmpty(), qPrintable(QStringLiteral("damaged show %1 saves one that can't be read").arg(seed)));
            if (t.elapsed() > 5000)
                qInfo() << "SLOW" << seed << opened << t.elapsed();
        }
        m_app->clearDocument();
    }
}

void RoundTrip_Test::aSaveCutAnywhereKeepsAWholeShow_data()
{
    QTest::addColumn<bool>("recovery");
    QTest::newRow("Save") << false;
    QTest::newRow("recovery copy") << true;
}

void RoundTrip_Test::aSaveCutAnywhereKeepsAWholeShow()
{
#ifndef Q_OS_LINUX
    QSKIP("Linux only");
#else
    QFETCH(bool, recovery);
    enum How { OneFails = 1, AllFailFromThere = 2, KilledThere = 3 };
    const auto cutAt = reinterpret_cast<void (*)(int, int, int)>(dlsym(RTLD_DEFAULT, "cutshort_at"));
    const auto calls = reinterpret_cast<int (*)()>(dlsym(RTLD_DEFAULT, "cutshort_off"));
    if (cutAt == nullptr || calls == nullptr)
        QSKIP("cutshort isn't preloaded (tools/showfuzz/README.md)");

    QTemporaryDir dir;
    const QString show = dir.filePath("Show/Show.qlcc");
    QVERIFY(QDir().mkpath(QFileInfo(show).path()));
    const auto contents = [&show]() {
        QFile f(show);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto files = [&dir]() {
        QStringList all;
        QDirIterator it(dir.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext())
            all << it.next();
        return all;
    };
    const auto write = [&]() {
        if (!recovery)
            return m_app->saveXML(show);
        m_app->slotAutosave();
        return QFile::NoError;
    };
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(QStringLiteral(QLC_TEST_RESOURCE_ROOT "../test-workspaces/hazard-arming.qlcc")), QFile::NoError);

    int saves = 0;
    for (const How how : { OneFails, AllFailFromThere, KilledThere })
        for (int at = 1; at < 200; ++at)
        {
            QCOMPARE(m_app->saveXML(show), QFile::NoError);
            const QByteArray old = contents();
            const QStringList before = files();
            const QByteArray name = QStringLiteral("Change %1").arg(++saves).toUtf8();
            m_app->doc()->functions().first()->setName(QString::fromUtf8(name));
            m_app->doc()->setModified();

            QFile::FileError error = QFile::NoError;
            bool cut = true;
            if (how == KilledThere)
            {
                const pid_t child = fork();
                if (child == 0)
                {
                    cutAt(at, KilledThere, 0);
                    write();
                    _exit(0);           // it had fewer calls than that
                }
                int status = 0;
                waitpid(child, &status, 0);
                QVERIFY(WIFEXITED(status));
                cut = WEXITSTATUS(status) != 0;
            }
            else
            {
                cutAt(at, how, at % 2 == 0 ? ENOSPC : EACCES);
                error = write();
                cut = calls() >= at;
            }

            const QByteArray now = contents();
            const bool isNew = now.contains(name) && now.trimmed().endsWith("</Workspace>");
            const QByteArray where = QStringLiteral("cut %1 at call %2").arg(how).arg(at).toUtf8();
            QVERIFY2(isNew || now == old, where.constData());
            if (recovery)
                QVERIFY2(now == old, where.constData());            // never the show itself
            else if (how != KilledThere)
            {
                QVERIFY2(isNew == (error == QFile::NoError), where.constData());
                QVERIFY2(isNew || m_app->doc()->isModified(), where.constData());
            }
            // What a kill may leave beside it, out of the next one's way.
            const QStringList after = files();
            for (const QString &file : after)
                if (!before.contains(file) && !file.contains("Earlier Saves"))
                    QFile::remove(file);
            if (!cut)
                break;
        }
    m_app->clearDocument();
#endif
}

QTEST_MAIN(RoundTrip_Test)
