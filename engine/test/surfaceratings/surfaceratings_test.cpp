/*
  Q Light Controller Plus - Unit test
  surfaceratings_test.cpp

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

#include "surfaceratings_test.h"
#include "surfaceratings.h"
#include "surfacelayout.h"

namespace
{
const QString kDocs = QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("../docs/features/control-surfaces.md");
const QString kBegin = QStringLiteral("<!-- ratings:begin (generated from the layouts' \"ratings\"; QLC_REGEN_RATINGS=1 surfaceratings_test rewrites it) -->");
const QString kEnd = QStringLiteral("<!-- ratings:end -->");

/* The doc as text whatever the checkout did to it: Windows' git
   (core.autocrlf, CI's actions/checkout) hands it over with CRLF line ends,
   and an editor may have put a BOM in front. Neither is a different table. */
QString docText(const QByteArray &bytes)
{
    QString text = QString::fromUtf8(bytes);
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    return text;
}

QString readDocs()
{
    QFile f(kDocs);
    return f.open(QIODevice::ReadOnly) ? docText(f.readAll()) : QString();
}

/* What lies between the markers, or a null string with no markers */
QString ratingsBlock(const QString &doc)
{
    const int a = doc.indexOf(kBegin);
    const int b = doc.indexOf(kEnd);
    if (a < 0 || b <= a)
        return QString();
    return doc.mid(a + kBegin.size(), b - a - kBegin.size());
}
}

void SurfaceRatings_Test::everyBoardIsRatedForEveryJob()
{
    const QList<SurfaceRatings::Feature> features = SurfaceRatings::features();
    QCOMPARE(features.size(), 7);
    const QList<SurfaceRatings::Board> boards = SurfaceRatings::all();
    QCOMPARE(boards.size(), 11);
    QSet<int> orders;
    QStringList rated;
    for (const SurfaceRatings::Board &b : boards)
    {
        QVERIFY2(b.isValid(), qPrintable(b.name));
        QVERIFY(!orders.contains(b.order));
        orders.insert(b.order);
        for (const SurfaceRatings::Feature &f : features)
        {
            const SurfaceRatings::Cell c = b.cells.value(f.key);
            QVERIFY2(c.score >= 0 && c.score <= 5, qPrintable(b.name + QLatin1Char(' ') + f.key));
            QVERIFY2(!c.why.isEmpty(), qPrintable(b.name + QLatin1Char(' ') + f.key));
        }
        if (!b.profile.isEmpty())
            rated << b.profile;
    }
    // In table order.
    for (int i = 1; i < boards.size(); ++i)
        QVERIFY(boards.at(i - 1).order < boards.at(i).order);
    // Every built-in layout but the first LPD8 (not in the design) is rated.
    QStringList unrated;
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        const SurfaceLayout l = SurfaceLayout::fromFile(file);
        QVERIFY2(l.isValid(), qPrintable(file));
        QVERIFY(SurfaceRatings::forProfile(l.profileName()).isValid() == rated.contains(l.profileName()));
        if (!rated.contains(l.profileName()))
            unrated << l.name();
    }
    QCOMPARE(unrated, QStringList() << QStringLiteral("Akai LPD8"));
    QVERIFY(!SurfaceRatings::forProfile(QStringLiteral("No such board")).isValid());
}

void SurfaceRatings_Test::theRatingsMatchWhatIsBuilt()
{
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        const SurfaceLayout l = SurfaceLayout::fromFile(file);
        const SurfaceRatings::Board b = SurfaceRatings::forProfile(l.profileName());
        if (!b.isValid())
            continue;
        const SurfaceRatings::Cell stop = b.cells.value(QStringLiteral("stop"));
        // A stop of two keys is said in the stop's own words, and is never rated as a bare key.
        if (!l.guardedStopWords().isEmpty())
        {
            QVERIFY2(stop.why.contains(l.guardedStopWords()), qPrintable(b.name + QLatin1String(": ") + stop.why));
            QVERIFY2(stop.score >= 3, qPrintable(b.name));
        }
        QVERIFY2(!stop.why.contains(QLatin1String("bare")), qPrintable(b.name));
    }
    // The boards whose stop combinations exist now.
    for (const QString &p : { QStringLiteral("Akai APC Mini mk2"), QStringLiteral("Akai APC64"),
                              QStringLiteral("PMJ Black 1"), QStringLiteral("iCON P1-M"), QStringLiteral("Behringer X-Touch"),
                              QStringLiteral("Behringer X-Touch One"),
                              QStringLiteral("Akai APC40 mkII"), QStringLiteral("MaizeDMX Playback Controller") })
    {
        const SurfaceRatings::Board b = SurfaceRatings::forProfile(p);
        QVERIFY2(b.isValid(), qPrintable(p));
        QVERIFY2(b.cells.value(QStringLiteral("stop")).why.contains(QLatin1Char('+')), qPrintable(p));
    }
    // The P1-M has eight faders (the drawing's own count), said as such.
    const SurfaceRatings::Board p1m = SurfaceRatings::forProfile(QStringLiteral("iCON P1-M"));
    QVERIFY(p1m.isValid());
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("iCON P1-M")).countOf(QStringLiteral("fader")), 8);
    QVERIFY(p1m.cells.value(QStringLiteral("groups")).why.startsWith(QStringLiteral("8 ")));
    QVERIFY(!p1m.cells.value(QStringLiteral("groups")).why.contains(QLatin1String("7 ")));
    // Its GM is not 5: fader 8 is group 8 unless Master is lit.
    QVERIFY(p1m.cells.value(QStringLiteral("gm")).score < 5);
    QVERIFY(p1m.cells.value(QStringLiteral("gm")).why.contains(QLatin1String("Master")));
}

void SurfaceRatings_Test::theHelpTableIsGeneratedFromTheLayouts()
{
    const QString table = SurfaceRatings::markdownTable();
    QVERIFY(!table.isEmpty());
    QString doc = readDocs();
    QVERIFY2(!doc.isEmpty(), qPrintable(kDocs));
    const int a = doc.indexOf(kBegin);
    const int b = doc.indexOf(kEnd);
    QVERIFY2(a >= 0 && b > a, "the ratings markers are missing from control-surfaces.md");
    const QString have = ratingsBlock(doc);
    const QString want = QLatin1Char('\n') + table + QLatin1Char('\n');
    if (have != want && qEnvironmentVariableIsSet("QLC_REGEN_RATINGS"))
    {
        doc.replace(a + kBegin.size(), b - a - kBegin.size(), want);
        QFile f(kDocs);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(doc.toUtf8());
        return;
    }
    QVERIFY2(have == want, qPrintable(QStringLiteral("docs/features/control-surfaces.md's table is not the layouts'. "
                                                      "Run QLC_REGEN_RATINGS=1 surfaceratings_test. Expected:\n") + want));
}

void SurfaceRatings_Test::theTableCheckReadsAWindowsCheckout()
{
    /* The doc as Windows' checkout writes it (CRLF, and a BOM for good
       measure) is the same table: CI's Windows job failed the check above
       on line ends alone. A real difference still fails. */
    QFile f(kDocs);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(kDocs));
    // LF whichever way this checkout has it (the repo's copy is LF).
    const QByteArray lf = f.readAll().replace("\r\n", "\n");
    QByteArray crlf = lf;
    crlf.replace("\n", "\r\n");
    const QByteArray bom("\xEF\xBB\xBF");
    const QString want = QLatin1Char('\n') + SurfaceRatings::markdownTable() + QLatin1Char('\n');
    QCOMPARE(ratingsBlock(docText(lf)), want);
    QCOMPARE(ratingsBlock(docText(crlf)), want);
    QCOMPARE(ratingsBlock(docText(bom + crlf)), want);
    QCOMPARE(docText(bom + crlf), docText(lf));
    // Not a looser check: one changed score is still caught.
    QByteArray edited = crlf;
    const int at = edited.indexOf("**5**", edited.indexOf("<!-- ratings:begin"));
    QVERIFY(at > 0);
    edited.replace(at, 5, "**4**");
    QVERIFY(ratingsBlock(docText(edited)) != want);
}

void SurfaceRatings_Test::tooltipAndPicks()
{
    const SurfaceRatings::Board p1m = SurfaceRatings::forProfile(QStringLiteral("iCON P1-M"));
    const QString tip = SurfaceRatings::tooltip(p1m);
    for (const SurfaceRatings::Feature &f : SurfaceRatings::features())
        QVERIFY2(tip.contains(f.label), qPrintable(f.label));
    QVERIFY(tip.contains(p1m.name));
    QVERIFY(tip.contains(QStringLiteral("Master")));
    QVERIFY(SurfaceRatings::goodFor(p1m).contains(QStringLiteral("Timeline")));
    QVERIFY(SurfaceRatings::notFor(p1m).isEmpty());
    const SurfaceRatings::Board pmj = SurfaceRatings::forProfile(QStringLiteral("PMJ Black 1"));
    QVERIFY(SurfaceRatings::notFor(pmj).contains(QStringLiteral("Timeline")));
    QVERIFY(!SurfaceRatings::goodFor(pmj).contains(QStringLiteral("Timeline")));
    QVERIFY(tip.contains(QStringLiteral("Good for")));
    QVERIFY(SurfaceRatings::tooltip(pmj).contains(QStringLiteral("Not for")));
}

void SurfaceRatings_Test::theP1mSetupStepIsRight()
{
    // iMap has no Mackie Control preset: the owner picks a DAW preset such as Cubase.
    const QString doc = readDocs();
    QVERIFY(!doc.isEmpty());
    QVERIFY(!doc.contains(QLatin1String("a Mackie Control DAW")));
    QVERIFY(!doc.contains(QLatin1String("says *Mackie Control*")));
    QVERIFY(doc.contains(QLatin1String("Cubase")));
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("iCON P1-M"));
    QVERIFY(!l.setupNote().contains(QLatin1String("Mackie Control preset")));
}

QTEST_GUILESS_MAIN(SurfaceRatings_Test)
