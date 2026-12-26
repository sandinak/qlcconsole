/*
  Q Light Controller Plus - Unit test
  keylabels_test.cpp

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

#include <QApplication>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QDir>
#include <QFile>
#include <QtTest>
#include <QAbstractButton>
#include <QMessageBox>
#include <QLabel>
#include <QPainter>
#include <QThread>
#include <QTimer>
#include <functional>
#include <QHash>
#include <QJsonObject>
#include <QJsonDocument>

#include "keylabels_test.h"
#include "surfacekeylabels.h"
#include "surfacelayout.h"
#include "measurementunits.h"
#include "ptouchprinter.h"
#include "hitbuttons.h"
#include "pageset.h"

namespace
{
using KL = SurfaceKeyLabels;

const QString kXTouch = QStringLiteral("Behringer X-Touch");

/** The X-Touch's jobs as the app gives them (its F-keys, its view keys picking the mode). */
QString xTouchJob(quint32 ch)
{
    static const QHash<quint32, QString> jobs = {
        { 182, QStringLiteral("Sub GO") }, { 183, QStringLiteral("◀ Song") }, { 184, QStringLiteral("Song ▶") },
        { 185, QStringLiteral("Blind") }, { 186, QStringLiteral("Store") }, { 187, QStringLiteral("Blackout") },
        { 188, QStringLiteral("Fade") }, { 189, QStringLiteral("Clear") },
        { 190, QStringLiteral("Cues") }, { 191, QStringLiteral("Timeline") },
    };
    return jobs.value(ch);
}

QList<KL::Strip> stripsOf(const SurfaceLayout &layout, const std::function<QString(quint32)> &job)
{
    return KL::stripsOf(KL::pagesOf(layout, PageSet(), job));
}

QList<KL::Page> pagesOfBoard(const QString &profile, const QStringList &names = { QStringLiteral("Now") })
{
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
    QList<KL::Page> out;
    const QList<KL::Page> one = KL::pagesOf(layout, PageSet(), [](quint32) { return QString(); });
    for (const QString &n : names)
    {
        KL::Page p = one.first();
        p.name = n;
        out << p;
    }
    return out;
}

KL::Options optionsFor(KL::Paper paper, KL::Cover cover = KL::Auto)
{
    KL::Options o;
    o.paper = paper;
    o.cover = cover;
    return o;
}

/** The cuts of every label page of @p plan (not strips). */
QList<KL::Cut> keyCuts(const QList<KL::OutPage> &plan)
{
    QList<KL::Cut> out;
    for (const KL::OutPage &op : plan)
        if (op.kind == KL::OutPage::Labels)
            for (const KL::Cut &c : op.cuts)
                if (!c.strip)
                    out << c;
    return out;
}

QList<KL::Cut> ofSize(const QList<KL::Cut> &cuts, double w, double h, double tol = 0.5)
{
    QList<KL::Cut> out;
    for (const KL::Cut &c : cuts)
        if (qAbs(c.mm.width() - w) <= tol && qAbs(c.mm.height() - h) <= tol)
            out << c;
    return out;
}

QList<double> distinct(QList<double> v, double tol)
{
    std::sort(v.begin(), v.end());
    QList<double> out;
    for (double x : v)
        if (out.isEmpty() || x - out.last() > tol)
            out << x;
    return out;
}

QString pdfOf(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()) : QString();
}
}

void KeyLabels_Test::thePdfIsOnTheChosenPaper()
{
    const QList<KL::Page> pages = pagesOfBoard(QStringLiteral("Akai APC40 mkII"),
                                               { QStringLiteral("Run"), QStringLiteral("Build") });
    QTemporaryDir dir;
    struct Case { KL::Paper paper; double w, h; };
    for (const Case &c : { Case{ KL::Letter, 612, 792 }, Case{ KL::A4, 595.3, 841.9 } })
    {
        const QString path = dir.filePath(QStringLiteral("sheet%1.pdf").arg(int(c.paper)));
        QString error;
        QVERIFY2(KL::writeSheet(path, QStringLiteral("APC40"), pages, optionsFor(c.paper), &error), qPrintable(error));
        const QString pdf = pdfOf(path);
        QVERIFY(pdf.startsWith(QStringLiteral("%PDF")));
        QRegularExpression box(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)"));
        const QRegularExpressionMatch m = box.match(pdf);
        QVERIFY2(m.hasMatch(), "no media box");
        QVERIFY2(qAbs(m.captured(1).toDouble() - c.w) < 1.5, qPrintable(m.captured(1)));
        QVERIFY2(qAbs(m.captured(2).toDouble() - c.h) < 1.5, qPrintable(m.captured(2)));
        // One PDF page for each page of the plan.
        const int planned = int(KL::plan(pages, optionsFor(c.paper)).size());
        int made = 0;
        QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("/Type\\s*/Page(?![A-Za-z])")).globalMatch(pdf);
        while (it.hasNext())
        {
            it.next();
            ++made;
        }
        QCOMPARE(made, planned);
    }
}

void KeyLabels_Test::eachMeasuredPadIsCutAtItsRealSize()
{
    struct Board
    {
        QString profile;
        double w, h, pitchX, pitchY;
        int count;
        QString what;
    };
    const QList<Board> boards = {
        { QStringLiteral("Akai APC Mini mk2"), 21, 10, 24, 15, 64, QStringLiteral("APC mini mk2 pad") },
        { QStringLiteral("Akai APC64"), 20, 20, 23, 23, 64, QStringLiteral("APC64 pad") },
        { QStringLiteral("Akai APC40 mkII"), 27, 10, 31, 14, 40, QStringLiteral("APC40 mkII clip pad") },
        { QStringLiteral("Akai APC40 mkII"), 16.5, 10, 31, 14, 8, QStringLiteral("APC40 mkII clip-stop key") },
    };
    for (KL::Paper paper : { KL::Letter, KL::A4 })
    {
        const QSizeF avail(KL::paperMm(paper).width() - 2 * KL::marginMm(),
                           KL::paperMm(paper).height() - 2 * KL::marginMm());
        for (const Board &b : boards)
        {
            const QList<KL::Page> pages = pagesOfBoard(b.profile);
            QVERIFY2(pages.first().unitMm > 0 || pages.first().surface != 0, qPrintable(b.what));
            const QList<KL::OutPage> plan = KL::plan(pages, optionsFor(paper));
            const QList<KL::Cut> pads = ofSize(keyCuts(plan), b.w, b.h, 0.5);
            QCOMPARE(int(pads.size()), b.count);
            for (const KL::OutPage &op : plan)
                for (const KL::Cut &c : op.cuts)
                    if (op.kind == KL::OutPage::Labels && !c.strip)
                    {
                        QVERIFY2(c.mm.right() <= avail.width() + 0.01 && c.mm.bottom() <= avail.height() + 0.01,
                                 qPrintable(b.what));
                    }
            // The real pitch: neighbouring columns (and rows) are one pitch apart.
            QList<double> xs, ys;
            for (const KL::Cut &c : pads)
            {
                xs << c.mm.x();
                ys << c.mm.y();
            }
            const QList<double> cols = distinct(xs, 0.3);
            QVERIFY2(cols.size() >= 2, qPrintable(b.what));
            for (int i = 1; i < cols.size(); ++i)
                QVERIFY2(qAbs(cols.at(i) - cols.at(i - 1) - b.pitchX) <= 0.5, qPrintable(b.what));
            // Within one column, the rows that follow one another.
            double minDy = 1e9;
            for (const KL::Cut &a : pads)
                for (const KL::Cut &c : pads)
                    if (qAbs(a.mm.x() - c.mm.x()) < 0.3 && c.mm.y() > a.mm.y() + 0.3)
                        minDy = qMin(minDy, c.mm.y() - a.mm.y());
            if (b.count > 8)
                QVERIFY2(qAbs(minDy - b.pitchY) <= 0.5, qPrintable(QStringLiteral("%1: %2").arg(b.what).arg(minDy)));
        }
    }
}

/* Bench answer M5 (2026-11-30): one Scene key and one Track key of the APC mini
   mk2 are each 7 x 7 mm: the sticker sheet cuts the sixteen of them at that
   size, not at the drawing's old 20 x 10 and 21 x 7. */
void KeyLabels_Test::theMiniSceneAndTrackKeysAreCutAt7mm()
{
    for (KL::Paper paper : { KL::Letter, KL::A4 })
    {
        const QList<KL::Page> pages = pagesOfBoard(QStringLiteral("Akai APC Mini mk2"));
        const QList<KL::Cut> cuts = keyCuts(KL::plan(pages, optionsFor(paper)));
        QCOMPARE(int(ofSize(cuts, 7, 7, 0.1).size()), 16);       // 8 Scene + 8 Track
        QCOMPARE(int(ofSize(cuts, 21, 10, 0.5).size()), 64);     // the pads are as they were
        QVERIFY(ofSize(cuts, 20, 10, 0.5).isEmpty());            // no 20 x 10 scene key
        QVERIFY(ofSize(cuts, 21, 7, 0.5).isEmpty());             // no 21 x 7 track key
    }
}

void KeyLabels_Test::oneLegendPageForEachPageSet()
{
    const QStringList sets = { QStringLiteral("Operate"), QStringLiteral("Design"), QStringLiteral("Timeline") };
    for (const QString &profile : { QStringLiteral("Akai APC40 mkII"), QStringLiteral("Akai APC Mini mk2"),
                                    QStringLiteral("PMJ Black 1") })
    {
        const QList<KL::Page> pages = pagesOfBoard(profile, sets);
        const QList<KL::OutPage> plan = KL::plan(pages, optionsFor(KL::Letter));
        QStringList legends, order;
        for (const KL::OutPage &op : plan)
        {
            order << QStringLiteral("%1:%2").arg(op.kind == KL::OutPage::Legend ? 'L' : 'K').arg(op.set);
            if (op.kind == KL::OutPage::Legend)
            {
                legends << op.set;
                QVERIFY2(op.scale > 0, qPrintable(profile));
            }
        }
        QCOMPARE(legends, sets);
        // Each set's legend is the last of its pages.
        for (const QString &s : sets)
            QVERIFY2(order.lastIndexOf(QStringLiteral("L:") + s) > order.lastIndexOf(QStringLiteral("K:") + s),
                     qPrintable(order.join(' ')));
        // Off, there is none.
        KL::Options o = optionsFor(KL::Letter);
        o.card = false;
        for (const KL::OutPage &op : KL::plan(pages, o))
            QVERIFY(op.kind == KL::OutPage::Labels);
    }
}

void KeyLabels_Test::theLabelTypeFollowsTheSurface()
{
    QCOMPARE(KL::coversFor(SurfaceLayout::Solid), QList<KL::Cover>({ KL::OnTop }));
    QVERIFY(KL::coversFor(SurfaceLayout::Frosted).contains(KL::ClearInk));
    QVERIFY(!KL::coversFor(SurfaceLayout::Frosted).contains(KL::FullCover));
    QVERIFY(KL::coversFor(SurfaceLayout::Keycap).contains(KL::FullCover));
    QCOMPARE(KL::defaultCover(SurfaceLayout::Frosted), KL::OnTop);
    QCOMPARE(KL::defaultCover(SurfaceLayout::Prelabelled), KL::FullCover);
    // Each board says what it is.
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2")).keySurface(), SurfaceLayout::Frosted);
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("Akai APC64")).keySurface(), SurfaceLayout::Frosted);
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("Akai APC40 mkII")).keySurface(), SurfaceLayout::Frosted);
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("Akai LPD8 mk2")).keySurface(), SurfaceLayout::Solid);
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("PMJ Black 1")).keySurface(), SurfaceLayout::Keycap);
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("PreSonus FaderPort 2")).keySurface(), SurfaceLayout::Prelabelled);

    // An LPD8 pad: opaque, 30 mm; asking for clear ink is not honoured.
    {
        const QList<KL::Page> pages = pagesOfBoard(QStringLiteral("Akai LPD8 mk2"));
        const QList<KL::OutPage> plan = KL::plan(pages, optionsFor(KL::Letter, KL::ClearInk));
        QCOMPARE(int(ofSize(keyCuts(plan), 30, 30).size()), 8);
    }

    // The PMJ: its 14 mm window as clear ink (the default), the same on top, the whole 18.5 mm cap as a cover: 54 keys, all one size.
    const QList<KL::Page> pmj = pagesOfBoard(QStringLiteral("PMJ Black 1"));
    QCOMPARE(int(ofSize(keyCuts(KL::plan(pmj, optionsFor(KL::A4))), 14, 14).size()), 54);
    QCOMPARE(int(ofSize(keyCuts(KL::plan(pmj, optionsFor(KL::A4, KL::OnTop))), 14, 14).size()), 54);
    const QList<KL::OutPage> covers = KL::plan(pmj, optionsFor(KL::A4, KL::FullCover));
    QCOMPARE(int(ofSize(keyCuts(covers), 18.5, 18.5).size()), 54);
    // A cover is cut round the cap's centre: the light's, as the window's.
    const QList<KL::Cut> windows = ofSize(keyCuts(KL::plan(pmj, optionsFor(KL::A4, KL::OnTop))), 14, 14);
    QVERIFY(!windows.isEmpty());

    // The ink: on top is boxed, clear ink has no box, a cover is filled.
    const double px = 8;
    const double off = KL::marginMm() * px;         // the preview shows the paper, margin and all
    auto look = [&](KL::Cover cover, bool *filled, int *darkestInside, bool *markOutside) {
        const KL::Options o = optionsFor(KL::A4, cover);
        const QList<KL::OutPage> plan = KL::plan(pmj, o);
        const QImage img = KL::previewPage(QStringLiteral("PMJ"), pmj, o, 0, px);
        KL::Cut cut = plan.first().cuts.first();
        for (const KL::Cut &c : plan.first().cuts)
            if (c.mm.left() > 3 && c.mm.top() > 3)      // one not on the page's edge
            {
                cut = c;
                break;
            }
        const int x = int(off + cut.mm.left() * px + 0.5);
        int dark = 0, darkest = 255;
        for (int y = int(off + cut.mm.top() * px) + 3; y < int(off + cut.mm.bottom() * px) - 3; ++y)
        {
            for (int dx = -1; dx <= 1; ++dx)
                if (qGray(img.pixel(x + dx, y)) < 235)
                    ++dark;
            for (int xx = x + 3; xx < int(off + cut.mm.right() * px) - 3; ++xx)
                darkest = qMin(darkest, qGray(img.pixel(xx, y)));
        }
        if (filled != nullptr)
            *filled = qGray(img.pixel(x + 3, int(off + cut.mm.center().y() * px))) < 80;
        if (darkestInside != nullptr)
            *darkestInside = darkest;
        // A crop mark one millimetre above the corner, on the corner's line.
        if (markOutside != nullptr)
            *markOutside = qGray(img.pixel(x, int(off + cut.mm.top() * px - 1.0 * px))) < 120;
        return dark;
    };
    bool filled = false, mark = false;
    int darkest = 0;
    QVERIFY2(look(KL::OnTop, &filled, &darkest, &mark) > 10, "no box on top");
    QVERIFY(!filled);
    QVERIFY2(!mark, "crop marks on a label that is cut on the line");
    // Clear ink: a cut guide and crop marks, and black words, whatever the job says.
    QVERIFY(look(KL::ClearInk, &filled, &darkest, &mark) > 10);
    QVERIFY(!filled);
    QVERIFY2(mark, "no crop mark at the corner");
    QVERIFY2(darkest < 60, qPrintable(QString::number(darkest)));
    QVERIFY(look(KL::FullCover, &filled, &darkest, &mark) > 10);
    QVERIFY2(filled, "a full cover is not filled");
}

void KeyLabels_Test::aFaderRowHasItsStrip()
{
    struct Board { QString profile; int faders; };
    for (const Board &b : { Board{ QStringLiteral("Akai APC Mini mk2"), 9 }, Board{ QStringLiteral("Akai APC40 mkII"), 9 } })
    {
        const SurfaceLayout layout = SurfaceLayout::forProfile(b.profile);
        int faders = 0;
        for (const SurfaceLayout::Control &c : layout.controls())
            if (c.isFader())
                ++faders;
        QVERIFY2(faders >= 1, qPrintable(b.profile));
        if (layout.unitMm() <= 0)       // no strip without the board's real scale (not yet drawn to size)
            continue;
        for (KL::Paper paper : { KL::Letter, KL::A4 })
        {
            const QList<KL::Page> pages = pagesOfBoard(b.profile);
            const QList<KL::OutPage> plan = KL::plan(pages, optionsFor(paper));
            int parts = 0, strips = 0;
            const double width = KL::paperMm(paper).width() - 2 * KL::marginMm();
            for (const KL::OutPage &op : plan)
                for (const KL::Cut &c : op.cuts)
                    if (c.strip)
                    {
                        ++strips;
                        parts += int(c.parts.size());
                        QVERIFY(qAbs(c.mm.height() - 12) <= 0.5);
                        QVERIFY2(c.mm.width() <= width + 0.01, qPrintable(b.profile));
                        // The cells run along the strip in order, none over another, edge to edge.
                        double at = 0;
                        QVERIFY(!c.parts.isEmpty() && qAbs(c.parts.first().mm.left()) < 0.01);
                        for (const KL::Cut &p : c.parts)
                        {
                            QVERIFY(p.mm.left() >= at - 0.01);
                            at = p.mm.right();
                        }
                        QVERIFY(qAbs(at - c.mm.width()) < 0.01);
                    }
            QVERIFY2(strips >= 1, qPrintable(b.profile));
            QCOMPARE(parts, faders);
            // Off, none.
            KL::Options o = optionsFor(paper);
            o.strips = false;
            for (const KL::OutPage &op : KL::plan(pages, o))
                for (const KL::Cut &c : op.cuts)
                    QVERIFY(!c.strip);
        }
    }
}

void KeyLabels_Test::noLegendIsEverElided()
{
    auto clean = [](const QStringList &lines, const QString &what) {
        QVERIFY2(!lines.isEmpty() && !lines.join(QString()).isEmpty(), qPrintable(what));
        const QString all = lines.join(QLatin1Char(' '));
        QVERIFY2(!all.contains(QStringLiteral("\u2026")) && !all.contains(QStringLiteral("...")), qPrintable(what + ": " + all));
    };
    // The words that were cut: half-inch keys and a long job.
    for (const QString &w : { QStringLiteral("1-Load"), QStringLiteral("10-Down"), QStringLiteral("Groups"),
                              QStringLiteral("Macros"), QStringLiteral("Favorites"), QStringLiteral("Fade and stop (10 s)"),
                              QStringLiteral("Next Song")})
        for (const QSizeF &box : { QSizeF(12.5, 12.5), QSizeF(9.0, 5.0), QSizeF(6.0, 4.0) })
        {
            double used = 0;
            const QStringList lines = KL::fitLegend(w, box, 4.0, &used);
            clean(lines, w);
            QVERIFY2(used >= 6.0 * 25.4 / 72.0 - 0.01, qPrintable(w));      // never under 6 pt
        }
    // A word that fits stays itself; one too wide shrinks first, then wraps, then is abbreviated.
    QCOMPARE(KL::fitLegend(QStringLiteral("GO"), QSizeF(12, 12), 4.0), QStringList({ QStringLiteral("GO") }));
    QCOMPARE(KL::fitLegend(QStringLiteral("Pre Page"), QSizeF(12, 12), 4.0).size(), 1);
    QCOMPARE(KL::fitLegend(QStringLiteral("Pre Page"), QSizeF(7, 10), 4.0), QStringList({ QStringLiteral("Pre"), QStringLiteral("Page") }));
    QCOMPARE(KL::fitLegend(QStringLiteral("10-Down"), QSizeF(5, 4), 4.0).join(QString()).contains(QStringLiteral("Down")), false);

    // Every board, both papers, each ink; a long job on every key.
    const QStringList boards = { QStringLiteral("Akai APC Mini mk2"), QStringLiteral("Akai APC64"),
                                 QStringLiteral("Akai APC40 mkII"), QStringLiteral("Akai LPD8 mk2"),
                                 QStringLiteral("PMJ Black 1"), QStringLiteral("PreSonus FaderPort 2"),
                                 QStringLiteral("MaizeDMX Playback Controller"), QStringLiteral("iCON P1-M"),
                                 QStringLiteral("Behringer X-Touch"), QStringLiteral("Behringer X-Touch One"),
                                 QStringLiteral("KORG nanoKONTROL2") };
    for (const QString &profile : boards)
        for (const QString &job : { QString(), QStringLiteral("Fade and stop (10 s)") })
        {
            const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
            QVERIFY2(layout.isValid(), qPrintable(profile));
            const QList<KL::Page> pages = KL::pagesOf(layout, PageSet(), [job](quint32) { return job; });
            for (KL::Paper paper : { KL::Letter, KL::A4 })
                for (KL::Cover cover : { KL::OnTop, KL::ClearInk, KL::FullCover })
                    for (const KL::OutPage &op : KL::plan(pages, optionsFor(paper, cover)))
                    {
                        for (const KL::Cut &c : op.cuts)
                        {
                            if (c.strip)
                                for (const KL::Cut &part : c.parts)
                                    clean(KL::fitLegend(part.text, KL::legendBoxMm(part.mm, true), 4.0), profile + " strip " + part.text);
                            else
                                clean(KL::fitLegend(c.text, KL::legendBoxMm(c.mm, false), 4.0), profile + " key " + c.text);
                        }
                        if (op.kind == KL::OutPage::Legend)
                            for (const KL::Cell &cell : pages.first().cells)
                                clean(KL::fitLegend(cell.text.isEmpty() ? cell.face : cell.text,
                                                    KL::cardBoxMm(cell, op.scale), 3.2),
                                      profile + " card " + cell.face);
                    }
        }
}

void KeyLabels_Test::aRowOfPrintedNamesGetsAStripWhereTheJobsDiffer()
{
    const SurfaceLayout layout = SurfaceLayout::forProfile(kXTouch);
    QVERIFY(layout.isValid());
    /* CONTROL to ENTER and MARKER to SOLO can take one too, once their keys
       have jobs (the owner's board, 12-23: three rows of seven right of the
       faders, 18.33 mm apart; MARKER to SOLO on 9 mm tape). */
    QCOMPARE(layout.labelStrips().size(), 4);
    const QList<KL::Strip> hazard = stripsOf(layout, [](quint32 ch) {
        return ch == 206 ? QStringLiteral("Hazard arm") : ch == 205 ? QStringLiteral("Hazard hold")
             : ch == 207 ? QStringLiteral("Hazard kill") : ch == 215 ? QStringLiteral("H4") : xTouchJob(ch);
    });
    QCOMPARE(hazard.size(), 4);
    QCOMPARE(hazard.at(2).name, QStringLiteral("CONTROL to ENTER"));
    QCOMPARE(hazard.at(2).keys.first().face, QStringLiteral("TOUCH"));
    QCOMPARE(hazard.at(2).keys.last().face, QStringLiteral("GROUP"));
    QVERIFY(qAbs(hazard.at(2).pitchMm - 18.33) < 0.01);
    // Two lines: the SHIFT row's names (no tape fits their 5 mm gap) over the CONTROL row's, on 9 mm.
    const KL::Strip &two = hazard.at(2);
    QVERIFY(two.twoLines());
    QCOMPARE(two.tapeMm, 9);
    QCOMPARE(two.upper.size(), two.keys.size());
    QCOMPARE(two.upper.at(0).face, QStringLiteral("READ"));      // over TOUCH
    {
        const QList<KL::Strip> withSave = stripsOf(layout, [](quint32 ch) {
            return ch == 206 ? QStringLiteral("Hazard arm") : ch == 208 ? QStringLiteral("Save show") : xTouchJob(ch);
        });
        const KL::Strip *row = nullptr;
        for (const KL::Strip &st : withSave)
            if (st.name == QLatin1String("CONTROL to ENTER"))
                row = &st;
        QVERIFY(row != nullptr);
        // LATCH below, SAVE above it a column on: the strip spans both.
        QStringList lower, upper;
        for (int i = 0; i < row->keys.size(); ++i)
        {
            lower << row->keys.at(i).face;
            upper << row->upper.at(i).face;
        }
        QVERIFY2(lower.contains(QStringLiteral("LATCH")) && upper.contains(QStringLiteral("SAVE")),
                 qPrintable(lower.join(QLatin1Char(' ')) + QStringLiteral(" / ") + upper.join(QLatin1Char(' '))));
        // Ink in both halves of the 7 mm print: the upper line and the lower.
        const QImage img = KL::stripLabel(*row, 12).convertToFormat(QImage::Format_Grayscale8);
        if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
            KL::stripLabel(*row, 12).save(qEnvironmentVariable("QLC_SHOT_DIR") + QStringLiteral("/xtouch-two-line-strip.png"));
        QCOMPARE(img.height(), int(7.0 * KL::kTapeDpi / 25.4));
        auto ink = [&img](int y0, int y1) {
            int n = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = 2; x < img.width() - 2; ++x)
                    n += qGray(img.pixel(x, y)) < 128 ? 1 : 0;
            return n;
        };
        const int tick = int(1.2 * KL::kTapeDpi / 25.4) + 1;
        QVERIFY(ink(tick, img.height() / 2) > 40);
        QVERIFY(ink(img.height() / 2, img.height() - tick) > 40);
    }
    QCOMPARE(hazard.at(3).name, QStringLiteral("MARKER to SOLO"));
    QCOMPARE(hazard.at(3).tapeMm, 9);
    QVERIFY(qAbs(hazard.at(3).centresMm.value(1, 99) - hazard.at(3).centresMm.value(0) - 18.33) < 0.01
            || hazard.at(3).keys.size() == 1);
    const QList<KL::Strip> strips = stripsOf(layout, xTouchJob);
    QCOMPARE(strips.size(), 2);

    const KL::Strip &f = strips.at(0);
    QCOMPARE(f.name, QStringLiteral("F1 to F8"));
    QCOMPARE(f.keys.size(), 8);
    QStringList faces, texts;
    for (const KL::Key &k : f.keys)
    {
        faces << k.face;
        texts << KL::stripText(k);
    }
    QCOMPARE(faces, QStringList({ "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8" }));
    QCOMPARE(texts.first(), QStringLiteral("Sub GO"));
    QCOMPARE(texts.last(), QStringLiteral("Clear"));
    // Measured on the owner's X-Touch: F1's centre to F8's 110 mm, the printed names 5 mm high.
    QVERIFY(f.measured);
    QVERIFY(qAbs(7 * f.pitchMm - 110) < 0.1);
    QCOMPARE(f.bandMm, 5.0);
    QVERIFY(qAbs(f.lengthMm - 8 * f.pitchMm) < 0.01);
    for (int i = 0; i < f.centresMm.size(); ++i)
        QVERIFY(qAbs(f.centresMm.at(i) - (i + 0.5) * f.pitchMm) < 0.01);

    // MIDI and INPUTS pick the mode; AUDIO to USER do nothing here, so the strip stops at INPUTS.
    const KL::Strip &m = strips.at(1);
    QCOMPARE(m.name, QStringLiteral("MIDI to USER"));
    QCOMPARE(m.keys.size(), 2);
    QCOMPARE(m.keys.at(0).face, QStringLiteral("MIDI"));
    QCOMPARE(KL::stripText(m.keys.at(0)), QStringLiteral("Cues"));
    QCOMPARE(KL::stripText(m.keys.at(1)), QStringLiteral("Timeline"));
    QVERIFY(qAbs(m.lengthMm - 2 * m.pitchMm) < 0.01);
}

void KeyLabels_Test::noStripWhereTheNamesFit()
{
    const SurfaceLayout layout = SurfaceLayout::forProfile(kXTouch);
    QHash<quint32, QString> faces;
    for (const SurfaceLayout::Control &c : layout.controls())
        faces.insert(c.channel, c.face);
    // No jobs at all; every job its own name, in another case and with other punctuation.
    QVERIFY(stripsOf(layout, [](quint32) { return QString(); }).isEmpty());
    QVERIFY(stripsOf(layout, [&](quint32 ch) { return faces.value(ch).toLower() + QStringLiteral("."); }).isEmpty());
    // Only F3 and F6 differ: the strip runs F3 to F6, F4 and F5 printing their own names.
    const QList<KL::Strip> some = stripsOf(layout, [&](quint32 ch) {
        return ch == 184 ? QStringLiteral("Song ▶") : ch == 187 ? QStringLiteral("Blackout") : faces.value(ch);
    });
    QCOMPARE(some.size(), 1);
    QCOMPARE(some.first().keys.size(), 4);
    QCOMPARE(some.first().keys.first().face, QStringLiteral("F3"));
    QCOMPARE(KL::stripText(some.first().keys.at(1)), QStringLiteral("F4"));
    QVERIFY(qAbs(some.first().lengthMm - 4 * some.first().pitchMm) < 0.01);
    QVERIFY(!KL::needsLabel(some.first().keys.at(1)));
    QVERIFY(KL::needsLabel(some.first().keys.first()));
}

void KeyLabels_Test::aMeasuredSpacingWins()
{
    QFile f(QStringLiteral(":/surfacelayouts/Behringer-X-Touch.layout.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    root.insert(QStringLiteral("keys"), QJsonDocument::fromJson(
        R"({"surface": "prelabelled", "strips": [{"name": "F1 to F8", "keys": [182, 183, 184, 185, 186, 187, 188, 189],
            "pitchMm": 19.5, "bandMm": 4}]})").object());
    QString error;
    const SurfaceLayout layout = SurfaceLayout::fromJson(QJsonDocument(root).toJson(), &error);
    QVERIFY2(layout.isValid(), qPrintable(error));
    QCOMPARE(layout.labelStrips().size(), 1);
    const QList<KL::Strip> strips = stripsOf(layout, xTouchJob);
    QCOMPARE(strips.size(), 1);
    QVERIFY(strips.first().measured);
    QCOMPARE(strips.first().pitchMm, 19.5);
    QCOMPARE(strips.first().bandMm, 4.0);
    QVERIFY(qAbs(strips.first().lengthMm - 8 * 19.5) < 0.01);
    QVERIFY(qAbs(strips.first().centresMm.at(7) - 7.5 * 19.5) < 0.01);
}

void KeyLabels_Test::aStripPrintsAtTheTapesSize()
{
    const QList<KL::Strip> strips = stripsOf(SurfaceLayout::forProfile(kXTouch), xTouchJob);
    QCOMPARE(strips.size(), 2);
    const double pxMm = KL::kTapeDpi / 25.4;
    for (int tape : KL::tapeWidths())
    {
        const QImage img = KL::stripLabel(strips.first(), tape);
        QVERIFY(qAbs(img.width() - strips.first().lengthMm * pxMm) <= 1);
        QCOMPARE(img.height(), int(KL::printableMm(tape) * pxMm));
        // Cut lines at both ends, top to bottom; ink in the middle of the first cell (its words).
        for (int y = 0; y < img.height(); ++y)
        {
            QCOMPARE(qGray(img.pixel(0, y)), 0);
            QCOMPARE(qGray(img.pixel(img.width() - 1, y)), 0);
        }
        int ink = 0;
        const int cellW = int(strips.first().pitchMm * pxMm);
        for (int x = 4; x < cellW - 4; ++x)
            for (int y = 0; y < img.height(); ++y)
                ink += qGray(img.pixel(x, y)) == 0 ? 1 : 0;
        QVERIFY2(ink > 20, "the first key's job is printed");
    }
    QTemporaryDir dir;
    QString error;
    const QString pdf = dir.filePath(QStringLiteral("strips.pdf"));
    QVERIFY2(KL::writeStripPdf(pdf, strips, 12, &error), qPrintable(error));
    // A page a strip, as long as the longest by the tape's width.
    const QString text = pdfOf(pdf);
    QCOMPARE(text.count(QRegularExpression(QStringLiteral("/Type\\s*/Page(?![A-Za-z])"))), 2);
    const QStringList pngs = KL::writeStripPngs(dir.path(), strips, 12, &error);
    QCOMPARE(pngs.size(), 2);
    QVERIFY(pngs.first().endsWith(QStringLiteral("F1_to_F8-tape12.png")));
    QVERIFY(QImage(pngs.first()).width() > 0);
    // Nothing to print: said, no PDF.
    QVERIFY(!KL::writeStripPdf(dir.filePath(QStringLiteral("none.pdf")), QList<KL::Strip>(), 12, &error));
    QVERIFY(!error.isEmpty());
}

void KeyLabels_Test::aSavedPictureCarriesItsRealSize()
{
    const QList<KL::Strip> strips = stripsOf(SurfaceLayout::forProfile(kXTouch), xTouchJob);
    QTemporaryDir dir;
    const QStringList pngs = KL::writeStripPngs(dir.path(), strips, 12);
    QCOMPARE(pngs.size(), 2);
    const QImage strip(pngs.first());
    QVERIFY(strip.dotsPerMeterX() > 0);
    const double mm = strip.width() * 1000.0 / strip.dotsPerMeterX();
    QVERIFY2(qAbs(mm - strips.first().lengthMm) < 0.2, qPrintable(QString::number(mm)));
    QVERIFY(qAbs(strip.height() * 1000.0 / strip.dotsPerMeterY() - KL::printableMm(12)) < 0.2);
    // One label a key, the same.
    KL::Key key;
    key.text = QStringLiteral("GO");
    key.mm = QSizeF(20, 10);
    const QStringList one = KL::writeTapePngs(dir.path(), { key }, 12);
    QCOMPARE(one.size(), 1);
    const QImage label(one.first());
    QVERIFY(qAbs(label.width() * 1000.0 / label.dotsPerMeterX() - 20) < 0.2);
}

namespace
{
QByteArray statusOf(int type, int tapeMm = 12, int errors = 0)
{
    // A real PT-P710BT's answer with 24 mm tape in, ready; the rest as asked.
    QByteArray b = QByteArray::fromHex("8020423076300000000018010100000000000000000000000108000000000000");
    b[8] = char(errors & 0xff);
    b[9] = char(errors >> 8);
    b[10] = char(tapeMm);
    b[11] = tapeMm > 0 ? 1 : 0;
    b[18] = char(type);
    return b;
}

/** What the fake printer was sent, and how it behaves; outlives the link. */
struct FakePTouch
{
    int tapeMm = 12;
    int errors = 0;
    bool opens = true;
    bool silent = false;
    bool rubbish = false;
    int vanishAtPage = 0;       //!< unplugged when this page (from 1) comes in
    int hangAtPage = 0;         //!< takes this page and never says it is done
    int errorAtPage = 0;        //!< the tape runs out on this page
    bool leftover = false;      //!< a "completed" from the job before comes first
    QList<QByteArray> pages;
    bool there = true;
    bool closed = false;
    QByteArray out;
    Qt::HANDLE thread = nullptr;
};

class FakeLink final : public PTouch::Link
{
public:
    explicit FakeLink(FakePTouch *p) : m_p(p) {}
    bool open(QString *error) override
    {
        m_p->thread = QThread::currentThreadId();
        if (!m_p->opens)
            *error = QStringLiteral("in use");
        return m_p->opens;
    }
    bool write(const QByteArray &bytes) override
    {
        if (!m_p->there)
            return false;
        if (bytes == PTouch::statusRequest())
        {
            if (m_p->leftover)
                m_p->out += statusOf(PTouch::Completed);
            if (m_p->rubbish)
                m_p->out += QByteArray(32, 'x');
            else if (!m_p->silent)
                m_p->out += statusOf(PTouch::Reply, m_p->tapeMm, m_p->errors);
            return true;
        }
        m_p->pages << bytes;
        const int n = int(m_p->pages.size());
        if (n == m_p->vanishAtPage)
            m_p->there = false;
        else if (n == m_p->errorAtPage)
            m_p->out += statusOf(PTouch::Error, 0, 0x0001);
        else if (n != m_p->hangAtPage)
            m_p->out += statusOf(PTouch::PhaseChange) + statusOf(PTouch::Completed) + statusOf(PTouch::PhaseChange);
        return true;
    }
    QByteArray read(int max, int ms) override
    {
        // In dribs, as USB may: never a whole answer at once.
        const QByteArray b = m_p->out.left(qMin(max, 20));
        m_p->out.remove(0, b.size());
        if (b.isEmpty())
            QThread::msleep(ulong(qMin(ms, 5)));
        return b;
    }
    bool isThere() override { return m_p->there; }
    void close() override { m_p->closed = true; }

private:
    FakePTouch *m_p;
};

QImage bar(int w, int h, const QRect &ink)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.fillRect(ink, Qt::black);
    return img;
}
}

void KeyLabels_Test::aPTouchPageIsWhatThePrinterTakes()
{
    QCOMPARE(PTouch::printDots(12), 70);
    QCOMPARE(PTouch::firstDot(12), 29);
    QCOMPARE(PTouch::printDots(18), 112);
    QCOMPARE(PTouch::firstDot(18), 8);
    QCOMPARE(PTouch::printDots(24), 128);
    // The narrow tapes a board's gaps take, their print as high as the strips are drawn (or a little more).
    QCOMPARE(PTouch::printDots(9), 50);
    QCOMPARE(PTouch::firstDot(9), 39);
    QCOMPARE(PTouch::printDots(6), 32);
    QCOMPARE(PTouch::firstDot(6), 48);
    for (int mm : KL::tapeWidths())
        QVERIFY2(int(KL::printableMm(mm) * KL::kTapeDpi / 25.4) <= PTouch::printDots(mm), qPrintable(QString::number(mm)));
    QCOMPARE(PTouch::printDots(62), 0);

    // 40 columns, the second one inked at the top row alone: 70 high, so it is the tape's first dot.
    const QByteArray page = PTouch::page(bar(40, 70, QRect(1, 0, 1, 1)), 12, 1, true, false);
    QByteArray head = QByteArray(100, '\0') + QByteArray::fromHex("1b40" "1b696101" "1b697a86010c0028000000" "0000"
                                                                  "1b694d40" "1b694b08" "1b69640e00" "4d00");
    QCOMPARE(page.left(head.size()).toHex(), head.toHex());
    QCOMPARE(page.size(), head.size() + 40 * 19 + 1);
    QCOMPARE(page.mid(head.size(), 19).toHex(), QByteArray("471000") + QByteArray(32, '0'));
    // Dot 29 of 128: byte 3, bit 2 (the first dot is a byte's top bit).
    QCOMPARE(page.mid(head.size() + 19, 19).toHex(), QByteArray("471000") + "00000004" + QByteArray(24, '0'));
    QCOMPARE(int(page.back()), 0x0c);       // more to come

    // The next page: no reset, "not the first"; the last feeds out.
    const QByteArray last = PTouch::page(bar(40, 70, QRect()), 12, 1, false, true);
    QCOMPARE(last.left(4).toHex(), QByteArray("1b696101"));
    QCOMPARE(int(last.at(4 + 11)), 1);
    QCOMPARE(int(last.back()), 0x1a);

    // The whole tape's width (a fixture label, 85 dots) loses its margins, not its middle; shorter is centred.
    const QByteArray tall = PTouch::page(bar(40, 85, QRect(0, 42, 1, 1)), 12, 1, false, true);
    const QByteArray low = PTouch::page(bar(40, 63, QRect(0, 31, 1, 1)), 12, 1, false, true);
    const int body = int(head.size()) - 102 + 3;
    for (const QByteArray &p : { tall, low })
    {
        int pin = -1, count = 0;
        for (int i = 0; i < 128; ++i)
            if (quint8(p.at(body + i / 8)) & (0x80 >> (i % 8)))
            {
                pin = i;
                ++count;
            }
        QCOMPARE(count, 1);
        QVERIFY2(qAbs(pin - 63.5) <= 1.0, qPrintable(QString::number(pin)));
    }
    // Shorter than it can print: blank lines to the least it takes.
    QCOMPARE(PTouch::page(bar(5, 70, QRect()), 12, 1, false, true).size(), head.size() - 102 + 31 * 19 + 1);
}

void KeyLabels_Test::thePTouchPrintsAPageAtATime()
{
    FakePTouch p;
    p.leftover = true;
    FakeLink link(&p);
    const QList<QImage> labels = { bar(60, 63, QRect(5, 5, 9, 9)), bar(70, 63, QRect(5, 5, 9, 9)),
                                   bar(80, 63, QRect(5, 5, 9, 9)) };
    QString error;
    int done = 0;
    QVERIFY2(PTouch::print(&link, labels, 12, &error, nullptr, &done, 500, 500), qPrintable(error));
    QCOMPARE(done, 3);
    QCOMPARE(p.pages.size(), 3);
    QCOMPARE(int(p.pages.at(0).back()), 0x0c);
    QCOMPARE(int(p.pages.at(1).back()), 0x0c);
    QCOMPARE(int(p.pages.at(2).back()), 0x1a);
    QVERIFY(p.closed);
}

void KeyLabels_Test::thePTouchSaysWhyItCantPrint()
{
    struct Case { int tape, errors; QString says; };
    const QList<Case> cases = {
        { 24, 0, QStringLiteral("has 24 mm tape in it and these labels are for 12 mm") },
        { 0, 0x0001, QStringLiteral("no tape, or its cover is open") },
        { 12, 0x0001, QStringLiteral("Turn it off and on") },
        { 12, 0x1000, QStringLiteral("cover is open") },
        { 12, 0x0004, QStringLiteral("jammed") },
        { 12, 0x2000, QStringLiteral("too hot") },
    };
    for (const Case &c : cases)
    {
        FakePTouch p;
        p.tapeMm = c.tape;
        p.errors = c.errors;
        FakeLink link(&p);
        QString error;
        QVERIFY(!PTouch::print(&link, { bar(60, 63, QRect()) }, 12, &error, nullptr, nullptr, 500, 500));
        QVERIFY2(error.contains(c.says), qPrintable(error));
        QVERIFY(p.pages.isEmpty());
        QVERIFY(p.closed);
    }
    // A weak battery alone prints: on USB it is charging.
    FakePTouch weak;
    weak.errors = 0x0008;
    FakeLink link(&weak);
    QString error;
    QVERIFY2(PTouch::print(&link, { bar(60, 63, QRect()) }, 12, &error, nullptr, nullptr, 500, 500), qPrintable(error));
}

void KeyLabels_Test::aPTouchThatMisbehavesEndsThePrint()
{
    const QList<QImage> labels = { bar(60, 63, QRect()), bar(60, 63, QRect()) };
    auto run = [&](FakePTouch &p, int *done) {
        FakeLink link(&p);
        QString error;
        if (PTouch::print(&link, labels, 12, &error, nullptr, done, 200, 200))
            return QStringLiteral("printed");
        return error;
    };
    int done = -1;
    { FakePTouch p; p.vanishAtPage = 2; QVERIFY(run(p, &done).contains("went away")); QCOMPARE(done, 1); QVERIFY(p.closed); }
    { FakePTouch p; p.hangAtPage = 1; QVERIFY(run(p, &done).contains("doesn't answer")); QCOMPARE(done, 0); QCOMPARE(p.pages.size(), 1); }
    { FakePTouch p; p.silent = true; QVERIFY(run(p, &done).contains("doesn't answer")); QVERIFY(p.pages.isEmpty()); }
    { FakePTouch p; p.rubbish = true; QVERIFY(run(p, &done).contains("makes no sense")); QVERIFY(p.pages.isEmpty()); }
    { FakePTouch p; p.errorAtPage = 2; QVERIFY(run(p, &done).contains("no tape")); QCOMPARE(done, 1); }
    { FakePTouch p; p.opens = false; QCOMPARE(run(p, &done), QStringLiteral("in use")); }
    // Asked to stop (the app quits) while the printer says nothing.
    FakePTouch p;
    p.hangAtPage = 1;
    FakeLink link(&p);
    QString error;
    QVERIFY(!PTouch::print(&link, labels, 12, &error, [&p]() { return !p.pages.isEmpty(); }, &done, 60000, 60000));
    QVERIFY(error.contains("stopped"));
}

void KeyLabels_Test::printAsksThenPrintsOrSaysHowToConnect()
{
    FakePTouch p;
    QStringList said;
    // The button @p name of the box that comes up, once.
    auto press = [&said](const QString &name) {
        QTimer::singleShot(0, qApp, [&said, name]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box == nullptr)
                return;
            said << box->text() + QLatin1Char(' ') + box->informativeText();
            QAbstractButton *b = box->findChild<QAbstractButton *>(name);
            if (b != nullptr)
                b->click();
            else
                box->reject();
        });
    };
    QWidget parent;
    QLabel status(&parent);
    const QList<QImage> labels = { bar(891, 63, QRect(5, 5, 9, 9)) };

    PTouch::setLinkForTest([&p]() { return new FakeLink(&p); }, true);
    press(QStringLiteral("ptouchPrint"));
    QCOMPARE(PTouchUi::print(&parent, labels, 12, QStringLiteral("Save PNGs…"), &status), PTouchUi::Printing);
    QVERIFY(said.value(0).contains(QStringLiteral("Print 1 label")));
    QVERIFY(said.value(0).contains(MeasurementUnits::formatLength(891 * 25.4 / 180 + 4)));
    QTRY_COMPARE(status.text(), QStringLiteral("Printed."));
    QCOMPARE(p.pages.size(), 1);
    QVERIFY(p.thread != QThread::currentThreadId());
    QTRY_VERIFY(!PTouchJob::isPrinting());

    // Why not, on the dialog.
    p.tapeMm = 24;
    press(QStringLiteral("ptouchPrint"));
    PTouchUi::print(&parent, labels, 12, QStringLiteral("Save PNGs…"), &status);
    QTRY_VERIFY(status.text().contains(QStringLiteral("has 24 mm tape")));
    QTRY_VERIFY(!PTouchJob::isPrinting());

    // The dialog closed mid-print: the job ends by itself.
    p.tapeMm = 12;
    {
        QLabel gone;
        press(QStringLiteral("ptouchPrint"));
        QCOMPARE(PTouchUi::print(&parent, labels, 12, QString(), &gone), PTouchUi::Printing);
    }
    QTRY_VERIFY(!PTouchJob::isPrinting());
    QCOMPARE(p.pages.size(), 2);

    // Asked, and not wanted: nothing goes out.
    press(QStringLiteral("none"));
    QCOMPARE(PTouchUi::print(&parent, labels, 12, QString(), &status), PTouchUi::Cancelled);
    QCOMPARE(p.pages.size(), 2);

    // None on USB.
    PTouch::setLinkForTest([&p]() { return new FakeLink(&p); }, false);
    said.clear();
    press(QStringLiteral("ptouchSave"));
    QCOMPARE(PTouchUi::print(&parent, labels, 12, QStringLiteral("Save PNGs…"), &status), PTouchUi::SaveInstead);
    QVERIFY(said.value(0).contains(QStringLiteral("USB cable, or pair it")));
    QVERIFY(said.value(0).contains(QStringLiteral("P-touch Editor")));
    press(QStringLiteral("ptouchOther"));
    QCOMPARE(PTouchUi::print(&parent, labels, 12, QStringLiteral("Save PNGs…"), &status), PTouchUi::SystemDialog);
    QCOMPARE(p.pages.size(), 2);

    // Paired, not on USB: over Bluetooth, and it says so.
    PTouch::setLinkForTest([&p]() { return new FakeLink(&p); }, false, true);
    said.clear();
    press(QStringLiteral("ptouchPrint"));
    QCOMPARE(PTouchUi::print(&parent, labels, 12, QString(), &status), PTouchUi::Printing);
    QVERIFY(said.value(0).contains(QStringLiteral("Over Bluetooth")));
    QTRY_COMPARE(status.text(), QStringLiteral("Printed."));
    QCOMPARE(p.pages.size(), 3);
    QTRY_VERIFY(!PTouchJob::isPrinting());
    PTouch::setLinkForTest(nullptr, false);
}

namespace
{
const QString kMaize = QStringLiteral("MaizeDMX Playback Controller");
const QString kP1m = QStringLiteral("iCON P1-M");
const QString kNano = QStringLiteral("KORG nanoKONTROL2");

/** Jobs as the app gives them: the show's hit buttons out of the box, the desk's keys. */
std::function<QString(quint32)> otherBoardJob(const QString &profile)
{
    return [profile](quint32 ch) -> QString {
        for (const HitButtons::Button &b : HitButtons::buttons())
            if (b.board == profile && b.control == ch)
                return HitButtons::shortText(b.job);
        if (profile == kNano)
            return ch == 41 ? QStringLiteral("GO") : ch == 43 ? QStringLiteral("Back") : QString();
        static const QHash<quint32, QString> p1m = {
            { 176, QStringLiteral("◀ 1") }, { 177, QStringLiteral("1 ▶") }, { 174, QStringLiteral("◀ 8") },
            { 175, QStringLiteral("8 ▶") }, { 178, QStringLiteral("Timeline") },
        };
        return p1m.value(ch);
    };
}
}

void KeyLabels_Test::theOtherBoardsHaveTheirStrips()
{
    struct Row { QString name; int keys; double pitch; int tape; QString place, first, last; };
    struct Board { QString profile; QList<Row> rows; };
    const QString above = QStringLiteral("above"), below = QStringLiteral("below");
    const QList<Board> boards = {
        { kMaize, { { QStringLiteral("1 to 10"), 10, 0, 0, above, QStringLiteral("H1"), QStringLiteral("H10") },
                    { QStringLiteral("◁ (Left) 1 to 10"), 10, 0, 0, above, QStringLiteral("Show 1"), QStringLiteral("Show 10") } } },
        { kP1m, { { QStringLiteral("CH to Flip"), 5, 16.43, 6, above, QStringLiteral("◀ 1"), QStringLiteral("Timeline") } } },
        { kNano, { { QStringLiteral("S 1 to S 8"), 8, 27.64, 9, above, QStringLiteral("H1"), QStringLiteral("H8") },
                   { QStringLiteral("R 1 to R 8"), 8, 27.64, 6, below, QStringLiteral("Show 1"), QStringLiteral("Show 8") },
                   { QStringLiteral("REW to REC"), 4, 15.67, 6, above, QStringLiteral("Back"), QStringLiteral("GO") } } },
    };
    for (const Board &b : boards)
    {
        const SurfaceLayout layout = SurfaceLayout::forProfile(b.profile);
        QVERIFY2(layout.isValid(), qPrintable(b.profile));
        const QList<KL::Strip> strips = stripsOf(layout, otherBoardJob(b.profile));
        QCOMPARE(strips.size(), b.rows.size());
        for (int i = 0; i < strips.size(); ++i)
        {
            const KL::Strip &st = strips.at(i);
            const Row &row = b.rows.at(i);
            QCOMPARE(st.name, row.name);
            QCOMPARE(int(st.keys.size()), row.keys);
            QCOMPARE(st.tapeMm, row.tape);
            QCOMPARE(st.place, row.place);
            QCOMPARE(KL::stripText(st.keys.first()), row.first);
            QCOMPARE(KL::stripText(st.keys.last()), row.last);
            QCOMPARE(st.measured, row.pitch > 0);
            if (row.pitch > 0)
            {
                QCOMPARE(st.pitchMm, row.pitch);
                // The strip's cells fall on the drawing's keys, end to end.
                const double drawn = (st.keys.last().at.x() - st.keys.first().at.x()) * layout.unitMm();
                QVERIFY2(qAbs(st.centresMm.last() - st.centresMm.first() - drawn) < 0.5, qPrintable(st.name));
            }
        }
    }
    // Where each goes is said, by side.
    const QString place = KL::placeLine(stripsOf(SurfaceLayout::forProfile(kNano), otherBoardJob(kNano)));
    QVERIFY2(place.contains(QStringLiteral("above their keys: S 1 to S 8, REW to REC")), qPrintable(place));
    QVERIFY2(place.contains(QStringLiteral("below their keys: R 1 to R 8")), qPrintable(place));
    QVERIFY(KL::placeLine(stripsOf(SurfaceLayout::forProfile(kXTouch), xTouchJob)).isEmpty());
    // The P1-M's touch-screen keys are known as such (they take no tape).
    int screens = 0;
    const QList<KL::Page> p1mPages = KL::pagesOf(SurfaceLayout::forProfile(kP1m), PageSet(), otherBoardJob(kP1m));
    for (const KL::Key &k : p1mPages.first().keys)      // a named list: the loop would outlive a temporary's
        screens += k.screen ? 1 : 0;
    QCOMPARE(screens, 15);
}

void KeyLabels_Test::aSixMillimetreTapeIsReadable()
{
    const QList<KL::Strip> strips = stripsOf(SurfaceLayout::forProfile(kNano), otherBoardJob(kNano));
    QCOMPARE(strips.size(), 3);
    const double pxMm = KL::kTapeDpi / 25.4;
    const QImage img = KL::stripLabel(strips.at(1), 12);        // its row's own 6 mm, not the 12 chosen
    QCOMPARE(img.height(), int(4.5 * pxMm));
    // The words' ink, clear of the cut line and the ticks: capitals at least 1.4 mm high (6 pt type).
    int top = img.height(), bottom = 0;
    for (int x = 4; x < int(strips.at(1).pitchMm * pxMm) - 4; ++x)
        for (int y = 0; y < img.height(); ++y)
            if (qGray(img.pixel(x, y)) == 0)
            {
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
    QVERIFY2((bottom - top + 1) / pxMm >= 1.4, qPrintable(QString::number((bottom - top + 1) / pxMm)));
    QVERIFY(top > 0 && bottom < img.height() - 1);      // and not cut off
}

void KeyLabels_Test::samples()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    struct Sample { QString profile, name; KL::Cover cover; };
    const QList<Sample> samples = {
        { QStringLiteral("Akai APC Mini mk2"), QStringLiteral("apcmini"), KL::Auto },
        { QStringLiteral("Akai APC Mini mk2"), QStringLiteral("apcmini-clear"), KL::ClearInk },
        { QStringLiteral("Akai APC64"), QStringLiteral("apc64"), KL::Auto },
        { QStringLiteral("Akai APC40 mkII"), QStringLiteral("apc40"), KL::Auto },
        { QStringLiteral("Akai LPD8 mk2"), QStringLiteral("lpd8"), KL::Auto },
        { QStringLiteral("PMJ Black 1"), QStringLiteral("pmj"), KL::Auto },
        { QStringLiteral("PMJ Black 1"), QStringLiteral("pmj-cover"), KL::FullCover },
        { QStringLiteral("PreSonus FaderPort 2"), QStringLiteral("faderport2"), KL::Auto },
    };
    // The other boards' strips, each row on its own tape.
    for (const QString &profile : { kMaize, kP1m, kNano })
    {
        QString error;
        const QList<KL::Strip> strips = stripsOf(SurfaceLayout::forProfile(profile), otherBoardJob(profile));
        QCOMPARE(KL::writeStripPngs(dir, strips, 12, &error).size(), strips.size());
    }
    // The X-Touch's label strips on each tape.
    for (int tape : KL::tapeWidths())
    {
        const QList<KL::Strip> strips = stripsOf(SurfaceLayout::forProfile(kXTouch), xTouchJob);
        QString error;
        QVERIFY2(KL::writeStripPdf(QStringLiteral("%1/sample-xtouch-strips-tape%2.pdf").arg(dir).arg(tape), strips, tape, &error),
                 qPrintable(error));
        QCOMPARE(KL::writeStripPngs(QStringLiteral("%1/sample-xtouch").arg(dir), strips, tape, &error).size(), strips.size());
    }
    for (const Sample &s : samples)
        for (KL::Paper paper : { KL::Letter, KL::A4 })
        {
            const QList<KL::Page> pages = pagesOfBoard(s.profile, { QStringLiteral("Operate"), QStringLiteral("Design") });
            const QString base = QStringLiteral("%1/sample-%2-%3").arg(dir, s.name, paper == KL::Letter ? QStringLiteral("letter") : QStringLiteral("a4"));
            QString error;
            QVERIFY2(KL::writeSheet(base + QStringLiteral(".pdf"), s.profile, pages, optionsFor(paper, s.cover), &error),
                     qPrintable(s.profile + ": " + error));
            if (paper == KL::Letter)
            {
                const int n = int(KL::plan(pages, optionsFor(paper, s.cover)).size());
                for (int i = 0; i < n && i < 4; ++i)
                    QVERIFY(KL::previewPage(s.profile, pages, optionsFor(paper, s.cover), i, 4)
                                .save(QStringLiteral("%1-p%2.png").arg(base).arg(i + 1)));
            }
        }
}

QTEST_MAIN(KeyLabels_Test)
