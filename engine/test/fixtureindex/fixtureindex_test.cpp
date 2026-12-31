/*
  Q Light Controller Plus - qlcconsole
  fixtureindex_test.cpp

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

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDirIterator>
#include <QTimeZone>
#include <QtTest>

#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "fixtureindex.h"
#include "fixtureindex_test.h"

namespace
{
    QByteArray qxf(const QString &man, const QString &model, bool withMode = true)
    {
        QString x = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<!DOCTYPE FixtureDefinition>\n"
            "<FixtureDefinition xmlns=\"http://www.qlcplus.org/FixtureDefinition\">\n"
            " <Creator><Name>Q Light Controller Plus</Name><Version>4.14.4</Version><Author>Test</Author></Creator>\n"
            " <Manufacturer>%1</Manufacturer>\n <Model>%2</Model>\n <Type>Dimmer</Type>\n"
            " <Channel Name=\"Intensity\" Preset=\"IntensityDimmer\"/>\n").arg(man, model);
        if (withMode)
            x += QStringLiteral(" <Mode Name=\"1 Channel\">\n  <Channel Number=\"0\">Intensity</Channel>\n </Mode>\n");
        x += QStringLiteral("</FixtureDefinition>\n");
        return x.toUtf8();
    }

    QJsonObject entryJson(const QString &man, const QString &model, const QByteArray &data,
                          const QString &url = QString())
    {
        QJsonObject o;
        o[QStringLiteral("source")] = QStringLiteral("ofl");
        o[QStringLiteral("manufacturer")] = man;
        o[QStringLiteral("model")] = model;
        o[QStringLiteral("type")] = QStringLiteral("Dimmer");
        o[QStringLiteral("url")] = url.isEmpty() ? QStringLiteral("ofl/x/%1.qxf").arg(model) : url;
        o[QStringLiteral("sha256")] = FixtureIndex::sha256(data);
        o[QStringLiteral("size")] = data.size();
        QJsonObject mode;
        mode[QStringLiteral("name")] = QStringLiteral("1 Channel");
        mode[QStringLiteral("channels")] = 1;
        o[QStringLiteral("modes")] = QJsonArray{mode};
        return o;
    }

    QByteArray indexJson(const QJsonArray &fixtures, int format = FixtureIndex::Format)
    {
        QJsonObject src;
        src[QStringLiteral("name")] = QStringLiteral("Open Fixture Library");
        src[QStringLiteral("license")] = QStringLiteral("MIT");
        src[QStringLiteral("commit")] = QStringLiteral("abc");
        QJsonObject root;
        root[QStringLiteral("format")] = format;
        root[QStringLiteral("generated")] = QStringLiteral("2026-12-16T04:17:00Z");
        root[QStringLiteral("sources")] = QJsonObject{{QStringLiteral("ofl"), src}};
        root[QStringLiteral("fixtures")] = fixtures;
        return QJsonDocument(root).toJson();
    }

    FixtureIndex::Entry entryFor(const QString &man, const QString &model, const QByteArray &data)
    {
        FixtureIndex index;
        index.parse(indexJson(QJsonArray{entryJson(man, model, data)}));
        return index.entries().value(0);
    }
}

void FixtureIndex_Test::init()
{
    m_home = qgetenv("HOME");
    m_profile = qgetenv("USERPROFILE");
    m_root = new QTemporaryDir();
    QVERIFY(m_root->isValid());
    qputenv("HOME", m_root->filePath(QStringLiteral("home")).toUtf8());
    qputenv("USERPROFILE", m_root->filePath(QStringLiteral("home")).toUtf8());
    QDir().mkpath(QLCFixtureDefCache::userDefinitionDirectory().absolutePath());
}

void FixtureIndex_Test::cleanup()
{
    qputenv("HOME", m_home);
    if (m_profile.isEmpty())
        qunsetenv("USERPROFILE");
    else
        qputenv("USERPROFILE", m_profile);
    delete m_root;
    m_root = nullptr;
}

void FixtureIndex_Test::parsesAnIndexAndSkipsIncompleteEntries()
{
    const QByteArray a = qxf(QStringLiteral("Acme"), QStringLiteral("Dim"));
    QJsonObject broken = entryJson(QStringLiteral("Acme"), QStringLiteral("NoHash"), a);
    broken.remove(QStringLiteral("sha256"));
    FixtureIndex index;
    QString error;
    QVERIFY2(index.parse(indexJson(QJsonArray{entryJson(QStringLiteral("Acme"), QStringLiteral("Dim"), a),
                                              broken}), &error), qPrintable(error));
    QCOMPARE(index.entries().size(), 1);
    const FixtureIndex::Entry e = index.entries().first();
    QCOMPARE(e.manufacturer, QStringLiteral("Acme"));
    QCOMPARE(e.modes.size(), 1);
    QCOMPARE(e.modes.first().channels, 1);
    QCOMPARE(index.sources().value(QStringLiteral("ofl")).license, QStringLiteral("MIT"));
    QCOMPARE(FixtureIndex::sourceLabel(e.source), QStringLiteral("Open Fixture Library"));
}

void FixtureIndex_Test::refusesAnotherFormatAndKeepsWhatItHad()
{
    const QByteArray a = qxf(QStringLiteral("Acme"), QStringLiteral("Dim"));
    FixtureIndex index;
    QVERIFY(index.parse(indexJson(QJsonArray{entryJson(QStringLiteral("Acme"), QStringLiteral("Dim"), a)})));
    QString error;
    QVERIFY(!index.parse(indexJson(QJsonArray{}, FixtureIndex::Format + 1), &error));
    QVERIFY(error.contains(QStringLiteral("format")));
    QVERIFY(!index.parse("not json", &error));
    QCOMPARE(index.entries().size(), 1);
}

void FixtureIndex_Test::searchNeedsEveryWordCaseAndPunctuationAside()
{
    const QByteArray d = qxf(QStringLiteral("x"), QStringLiteral("y"));
    FixtureIndex index;
    QVERIFY(index.parse(indexJson(QJsonArray{
        entryJson(QStringLiteral("Chauvet DJ"), QStringLiteral("SlimPAR Pro H USB"), d),
        entryJson(QStringLiteral("Chauvet DJ"), QStringLiteral("Intimidator Spot 360"), d),
        entryJson(QStringLiteral("Martin"), QStringLiteral("ERA 300 Profile"), d)})));
    QCOMPARE(index.search(QStringLiteral("chauvet")).size(), 2);
    QCOMPARE(index.search(QStringLiteral("slim par chauvet")).size(), 1);
    QCOMPARE(index.search(QStringLiteral("era-300")).size(), 1);
    QCOMPARE(index.search(QStringLiteral("chauvet martin")).size(), 0);
    QCOMPARE(index.search(QStringLiteral("a")).size(), 0);
    QCOMPARE(index.search(QStringLiteral("chauvet"), 1).size(), 1);
}

void FixtureIndex_Test::relativeUrlsResolveAgainstTheIndex()
{
    const QUrl idx(QStringLiteral("https://raw.githubusercontent.com/o/r/fixture-library/fixture-index.json"));
    FixtureIndex::Entry rel;
    rel.url = QStringLiteral("ofl/acme/Acme-Dim.qxf");
    QCOMPARE(FixtureIndex::fileUrl(idx, rel).toString(),
             QStringLiteral("https://raw.githubusercontent.com/o/r/fixture-library/ofl/acme/Acme-Dim.qxf"));
    FixtureIndex::Entry abs;
    abs.url = QStringLiteral("https://raw.githubusercontent.com/mcallegari/qlcplus/abc/resources/fixtures/A/B.qxf");
    QCOMPARE(FixtureIndex::fileUrl(idx, abs).toString(), abs.url);
}

void FixtureIndex_Test::aWrongChecksumIsRefused()
{
    const QByteArray a = qxf(QStringLiteral("Acme"), QStringLiteral("Dim"));
    const FixtureIndex::Entry e = entryFor(QStringLiteral("Acme"), QStringLiteral("Dim"), a);
    QVERIFY(FixtureIndex::check(e, a).isEmpty());
    QByteArray tampered = a;
    tampered.replace("Intensity\"", "Intensitx\"");
    QVERIFY(FixtureIndex::check(e, tampered).contains(QStringLiteral("checksum")));
}

void FixtureIndex_Test::aFileThatDoesNotLoadIsRefused()
{
    const QByteArray junk("<FixtureDefinition>");
    QVERIFY(!FixtureIndex::check(entryFor(QStringLiteral("Acme"), QStringLiteral("Dim"), junk), junk).isEmpty());
    const QByteArray noMode = qxf(QStringLiteral("Acme"), QStringLiteral("Dim"), false);
    // The engine reads a definition with no mode as unreadable; either way, refused.
    QVERIFY(!FixtureIndex::check(entryFor(QStringLiteral("Acme"), QStringLiteral("Dim"), noMode), noMode)
                 .isEmpty());
}

void FixtureIndex_Test::aFileForAnotherFixtureIsRefused()
{
    const QByteArray other = qxf(QStringLiteral("Acme"), QStringLiteral("Other"));
    const FixtureIndex::Entry e = entryFor(QStringLiteral("Acme"), QStringLiteral("Dim"), other);
    QVERIFY(FixtureIndex::check(e, other).contains(QStringLiteral("describes")));
}

void FixtureIndex_Test::installWritesTheUserFolderAndLoads()
{
    const QByteArray a = qxf(QStringLiteral("Acme Lights"), QStringLiteral("Dim 1/2"));
    const FixtureIndex::Entry e = entryFor(QStringLiteral("Acme Lights"), QStringLiteral("Dim 1/2"), a);
    QLCFixtureDefCache cache;
    QString error;
    QLCFixtureDef *def = FixtureIndex::install(&cache, e, a, &error);
    QVERIFY2(def != nullptr, qPrintable(error));
    QCOMPARE(def->model(), QStringLiteral("Dim 1/2"));
    const QString path = QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath(
        QStringLiteral("Acme-Lights-Dim-1-2.qxf"));
    QVERIFY(QFile::exists(path));
    QCOMPARE(cache.fixtureDef(QStringLiteral("Acme Lights"), QStringLiteral("Dim 1/2")), def);
}

void FixtureIndex_Test::installNeverOverwritesADefinitionAlreadyHere()
{
    const QByteArray a = qxf(QStringLiteral("Acme"), QStringLiteral("Dim"));
    const FixtureIndex::Entry e = entryFor(QStringLiteral("Acme"), QStringLiteral("Dim"), a);
    QLCFixtureDefCache cache;
    QLCFixtureDef *first = FixtureIndex::install(&cache, e, a);
    QVERIFY(first != nullptr);
    const QString path = QLCFixtureDefCache::userDefinitionDirectory().absoluteFilePath(FixtureIndex::fileName(e));
    QFile f(path);
    QVERIFY(f.open(QIODevice::Append));
    f.write("<!-- edited here -->\n");
    f.close();
    QCOMPARE(FixtureIndex::install(&cache, e, a), first);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll().contains("edited here"));
}

void FixtureIndex_Test::twoLightsWithOneFileNameAreBothKept()
{
    // "Par 56" and "Par-56" are two lights whose files would have one name.
    QLCFixtureDefCache cache;
    const QDir folder = QLCFixtureDefCache::userDefinitionDirectory();
    QByteArray first;
    for (const char *model : { "Par 56", "Par-56", "Par/56" })
    {
        const QByteArray a = qxf(QStringLiteral("Acme"), QString::fromLatin1(model));
        const FixtureIndex::Entry e = entryFor(QStringLiteral("Acme"), QString::fromLatin1(model), a);
        QString error;
        QVERIFY2(FixtureIndex::install(&cache, e, a, &error) != nullptr, qPrintable(error));
        QFile f(folder.absoluteFilePath(QStringLiteral("Acme-Par-56.qxf")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray now = f.readAll();
        if (first.isEmpty())
            first = now;
        QCOMPARE(now, first);
    }
    QCOMPARE(folder.entryList({ QStringLiteral("*.qxf") }, QDir::Files).size(), 3);
    for (const char *model : { "Par 56", "Par-56", "Par/56" })
        QVERIFY(cache.fixtureDef(QStringLiteral("Acme"), QString::fromLatin1(model)) != nullptr);
}

void FixtureIndex_Test::fileNamesAreSafe()
{
    FixtureIndex::Entry e;
    e.manufacturer = QStringLiteral("../U`King");
    e.model = QStringLiteral("Par / Light: B262");
    const QString name = FixtureIndex::fileName(e);
    QCOMPARE(name, QStringLiteral("U-King-Par-Light-B262.qxf"));
    QVERIFY(!name.contains(QLatin1Char('/')));
}

void FixtureIndex_Test::aListOverAWeekOldIsStale()
{
    FixtureIndex index;
    QVERIFY(index.parse(indexJson(QJsonArray{})));   // generated 2026-12-16T04:17:00Z
    QCOMPARE(index.generatedAt(), QDateTime(QDate(2026, 12, 16), QTime(4, 17), QTimeZone::UTC));
    QVERIFY(!index.isStale(QDateTime(QDate(2026, 12, 20), QTime(12, 0), QTimeZone::UTC)));
    QVERIFY(index.isStale(QDateTime(QDate(2026, 12, 24), QTime(12, 0), QTimeZone::UTC)));
    // An index that doesn't say when it was built counts as stale.
    QByteArray undated = indexJson(QJsonArray{});
    undated.replace("2026-12-16T04:17:00Z", "");
    QVERIFY(index.parse(undated));
    QVERIFY(index.isStale(QDateTime(QDate(2026, 12, 17), QTime(0, 0), QTimeZone::UTC)));
}

/* The CI index gate's engine leg: with QLC_FIXTURE_INDEX_DIR set to a built
   index (tools/fixture-index.py build --out) and QLC_FIXTURE_INDEX_QLCPLUS
   to the QLC+ fixtures folder it was built from, every listed file passes
   check(). Skipped in the gate, which has no index. */
void FixtureIndex_Test::everyIndexedDefinitionLoads()
{
    const QString dir = qEnvironmentVariable("QLC_FIXTURE_INDEX_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_FIXTURE_INDEX_DIR not set (the fixture-index workflow sets it)");
    QFile f(QDir(dir).absoluteFilePath(QStringLiteral("fixture-index.json")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    FixtureIndex index;
    QString error;
    QVERIFY2(index.parse(f.readAll(), &error), qPrintable(error));
    QStringList failed;
    int checked = 0;
    for (const FixtureIndex::Entry &e : index.entries())
    {
        const QString qlcplus = qEnvironmentVariable("QLC_FIXTURE_INDEX_QLCPLUS");
        QString path;
        if (QUrl(e.url).isRelative())
            path = QDir(dir).absoluteFilePath(e.url);
        else if (e.source == QLatin1String("qlcplus") && !qlcplus.isEmpty())
            path = QDir(qlcplus).absoluteFilePath(e.file);
        else
            continue;
        QFile q(path);
        if (!q.open(QIODevice::ReadOnly))
        {
            failed << path + QStringLiteral(": missing");
            continue;
        }
        const QString why = FixtureIndex::check(e, q.readAll());
        if (!why.isEmpty())
            failed << path + QStringLiteral(": ") + why;
        ++checked;
    }
    qInfo("%d indexed files checked", checked);
    QVERIFY2(failed.isEmpty(), qPrintable(failed.join(QLatin1Char('\n'))));
}

QTEST_MAIN(FixtureIndex_Test)
