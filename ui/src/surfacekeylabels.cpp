/*
  Q Light Controller Plus - qlcconsole
  surfacekeylabels.cpp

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

#include <QFileDialog>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QPointer>
#include <QPrinter>
#include <QComboBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QPainter>
#include <QLabel>
#include <QDir>
#include <QFontMetricsF>
#include <QRegularExpression>
#include <QCheckBox>
#include <QLocale>
#include <QSettings>
#include <QMap>
#include <QSet>
#include <algorithm>

#include "surfacekeylabels.h"
#include "surfacelayout.h"
#include "patchlabelsdialog.h"
#include "ptouchprinter.h"
#include "measurementunits.h"
#include "surfacepages.h"
#include "surfacemap.h"
#include "controlmap.h"
#include "boardtransport.h"
#include "pageset.h"
#include "doc.h"

namespace
{
/** @p text in @p rect, fitted (SurfaceKeyLabels::fitLegend(): never an ellipsis); @p mm: device units a millimetre,
 *  @p f: its pixel size the largest. */
void drawFitted(QPainter &p, const QRectF &rect, const QString &text, QFont f, int flags, double mm)
{
    const double maxMm = (f.pixelSize() > 0 ? f.pixelSize() : 12) / mm;
    double used = 0;
    const QStringList lines = SurfaceKeyLabels::fitLegend(text, QSizeF(rect.width() / mm, rect.height() / mm), maxMm, &used);
    f.setPixelSize(qMax(1, int(used * mm)));
    p.setFont(f);
    p.drawText(rect, flags, lines.join(QLatin1Char('\n')));
}

/** The picture says how large it is, so a program that imports it (P-touch Editor) places it at the label's size. */
void atRealSize(QImage &img)
{
    const int dotsAMetre = qRound(SurfaceKeyLabels::kTapeDpi / 0.0254);
    img.setDotsPerMeterX(dotsAMetre);
    img.setDotsPerMeterY(dotsAMetre);
}

QString safeName(const QString &s)
{
    QString out = s;
    out.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("_"));
    return out;
}
}

SurfaceKeyLabels::Paper SurfaceKeyLabels::paperForLocale()
{
    return QLocale().measurementSystem() == QLocale::ImperialUSSystem ? Letter : A4;
}

QSizeF SurfaceKeyLabels::paperMm(Paper paper)
{
    return paper == Letter ? QSizeF(215.9, 279.4) : QSizeF(210, 297);
}

SurfaceKeyLabels::Cover SurfaceKeyLabels::defaultCover(int surface)
{
    switch (surface)
    {
        case SurfaceLayout::Keycap: return ClearInk;
        case SurfaceLayout::Prelabelled: return FullCover;
        default: return OnTop;
    }
}

QList<SurfaceKeyLabels::Cover> SurfaceKeyLabels::coversFor(int surface)
{
    switch (surface)
    {
        case SurfaceLayout::Frosted: return { OnTop, ClearInk };
        case SurfaceLayout::Solid: return { OnTop };
        case SurfaceLayout::Keycap: return { ClearInk, OnTop, FullCover };
        case SurfaceLayout::Prelabelled: return { FullCover, OnTop };
        default: return { OnTop, ClearInk, FullCover };
    }
}

QString SurfaceKeyLabels::coverName(Cover cover)
{
    switch (cover)
    {
        case ClearInk: return QObject::tr("Clear film: the light shows through the letters");
        case FullCover: return QObject::tr("Covers the whole key (hides the old label)");
        default: return QObject::tr("On top of the pad (paper or vinyl)");
    }
}

QList<SurfaceKeyLabels::Page> SurfaceKeyLabels::pages(const SurfaceMapView *view)
{
    if (view == nullptr)
        return QList<Page>();
    return pagesOf(view->layout(), view->pageSet(), [view](quint32 ch) { return view->jobTextNoPage(ch); },
                   [view](quint32 ch) { return view->briefTextNoPage(ch); });
}

QList<SurfaceKeyLabels::Page> SurfaceKeyLabels::pagesOf(const SurfaceLayout &layout, const PageSet &set,
                                                       const std::function<QString(quint32)> &jobText,
                                                       const std::function<QString(quint32)> &briefText)
{
    QList<Page> out;
    const double unit = layout.unitMm();
    auto pageFor = [&](const QString &name, const QHash<quint32, QString> &pageLabels) {
        Page pg;
        pg.name = name;
        pg.board = layout.name();
        pg.size = layout.size();
        pg.unitMm = unit;
        pg.surface = layout.keySurface();
        for (const SurfaceLayout::Control &c : layout.controls())
        {
            const QString text = pageLabels.contains(c.channel) ? pageLabels.value(c.channel) : jobText(c.channel);
            Cell cell;
            cell.rect = c.rect;
            cell.kind = c.kind;
            cell.face = c.face;
            cell.text = text;
            pg.cells << cell;
            if (c.kind != SurfaceLayout::Button && c.kind != SurfaceLayout::Pad)
                continue;
            Key k;
            k.channel = c.channel;
            k.face = c.face;
            k.text = text;
            // A page's own label is its words; the map's brief words are of the job it gives now.
            if (briefText && !pageLabels.contains(c.channel) && !text.isEmpty())
                k.brief = briefText(c.channel);
            k.mm = QSizeF(c.rect.width() * unit, c.rect.height() * unit);
            k.at = c.rect.center();
            k.screen = c.shape == SurfaceLayout::Panel;
            k.group = layout.keySizeIndex(c);
            if (k.group >= 0)
            {
                // What was measured on the board beats the drawing's size.
                const SurfaceLayout::KeySize &rule = layout.keySizes().at(k.group);
                if (rule.mm.width() > 0 && rule.mm.height() > 0)
                    k.mm = rule.mm;
                k.cover = rule.cover;
                k.pitch = rule.pitch;
            }
            if (k.cover.width() <= 0 || k.cover.height() <= 0)
                k.cover = k.mm;
            pg.keys << k;
        }
        for (const SurfaceLayout::Section &sec : layout.sections())
            pg.sections << qMakePair(sec.label, sec.rect);
        for (const SurfaceLayout::LabelStrip &ls : layout.labelStrips())
        {
            QList<Key> row;
            QHash<quint32, Key> above;      // a lower key's channel -> the key over it
            for (int ci = 0; ci < ls.channels.size(); ++ci)
            {
                const quint32 ch = ls.channels.at(ci);
                for (const Key &k : pg.keys)
                    if (k.channel == ch)
                        row << k;
                if (ci < ls.upper.size())
                    for (const Key &k : pg.keys)
                        if (k.channel == ls.upper.at(ci))
                            above.insert(ch, k);
            }
            if (row.size() < 2)
                continue;
            std::sort(row.begin(), row.end(), [](const Key &a, const Key &b) { return a.at.x() < b.at.x(); });
            // The drawing's spacing: the nearest two keys of the whole row.
            double drawn = 0;
            for (int i = 1; i < row.size(); ++i)
            {
                const double d = row.at(i).at.x() - row.at(i - 1).at.x();
                if (d > 0.01 && (drawn <= 0 || d < drawn))
                    drawn = d;
            }
            int first = -1, last = -1;
            for (int i = 0; i < row.size(); ++i)
                if (needsLabel(row.at(i)) || (above.contains(row.at(i).channel) && needsLabel(above.value(row.at(i).channel))))
                {
                    if (first < 0)
                        first = i;
                    last = i;
                }
            if (first < 0 || drawn <= 0 || (ls.pitchMm <= 0 && unit <= 0))
                continue;
            Strip st;
            st.name = ls.name;
            st.page = name;
            st.measured = ls.pitchMm > 0;
            st.pitchMm = st.measured ? ls.pitchMm : drawn * unit;
            st.bandMm = ls.bandMm;
            st.tapeMm = ls.tapeMm;
            st.place = ls.place;
            const double mmPerUnit = st.pitchMm / drawn;
            const double x0 = row.at(first).at.x();
            for (int i = first; i <= last; ++i)
            {
                st.keys << row.at(i);
                if (!ls.upper.isEmpty())
                    st.upper << above.value(row.at(i).channel);
                st.centresMm << (row.at(i).at.x() - x0) * mmPerUnit + st.pitchMm / 2;
            }
            st.lengthMm = (row.at(last).at.x() - x0) * mmPerUnit + st.pitchMm;
            pg.strips << st;
        }
        return pg;
    };
    if (set.isValid())
    {
        for (int i = 0; i < set.pages().size(); ++i)
            out << pageFor(set.pages().at(i).name, set.labels(i));
    }
    else
    {
        out << pageFor(QObject::tr("Now"), QHash<quint32, QString>());
    }
    return out;
}

namespace
{
const double kGap = 2.5;        // between loose cuts, millimetres
const double kBlockGap = 4;     // between grids and strips
const double kHeader = 8;       // the title line
const double kStripH = 12;      // a fader strip's height (a 12 mm TZe tape)

/** @p v's distinct values, those within @p tol of each other one. */
QList<double> clusters(QList<double> v, double tol)
{
    std::sort(v.begin(), v.end());
    QList<double> out;
    for (double x : v)
        if (out.isEmpty() || x - out.last() > tol)
            out << x;
    return out;
}

int indexOf(const QList<double> &c, double v)
{
    int best = 0;
    for (int i = 1; i < c.size(); ++i)
        if (qAbs(c.at(i) - v) < qAbs(c.at(best) - v))
            best = i;
    return best;
}

SurfaceKeyLabels::Cut cutOf(const QRectF &r, const QString &text, const QString &face)
{
    SurfaceKeyLabels::Cut c;
    c.mm = r;
    c.text = text.isEmpty() ? face : text;
    c.grey = text.isEmpty();
    return c;
}
}

QList<SurfaceKeyLabels::OutPage> SurfaceKeyLabels::plan(const QList<Page> &pages, const Options &options)
{
    QList<OutPage> out;
    const QSizeF paper = paperMm(options.paper);
    const double W = paper.width() - 2 * marginMm();
    const double H = paper.height() - 2 * marginMm();
    for (const Page &pg : pages)
    {
        Cover cover = options.cover;
        const QList<Cover> offered = coversFor(pg.surface);
        if (cover == Auto || !offered.contains(cover))
            cover = defaultCover(pg.surface);
        double y = 0;
        auto newPage = [&]() {
            OutPage op;
            op.kind = OutPage::Labels;
            op.set = pg.name;
            out << op;
            y = kHeader;
        };
        newPage();
        auto room = [&](double h) {
            if (y + h > H && y > kHeader)
                newPage();
        };

        // The key's cut: its legend window, or the whole cap for a full cover.
        auto sizeOf = [&](const Key &k) { return cover == FullCover ? k.cover : k.mm; };

        // Keys that have a pitch keep their grid: a strip of them is stuck on in one go.
        QMap<int, QList<const Key *>> grids;
        QList<const Key *> loose;
        for (const Key &k : pg.keys)
        {
            if (k.mm.width() <= 0 || k.mm.height() <= 0)
                continue;
            if (k.group >= 0 && k.pitch.width() > 0 && k.pitch.height() > 0)
                grids[k.group] << &k;
            else
                loose << &k;
        }
        for (auto it = grids.begin(); it != grids.end(); ++it)
        {
            const QList<const Key *> &keys = it.value();
            const QSizeF pitch = keys.first()->pitch;
            QList<double> xs, ys;
            for (const Key *k : keys)
            {
                xs << k->at.x();
                ys << k->at.y();
            }
            const QList<double> cols = clusters(xs, 0.15), rows = clusters(ys, 0.15);
            const QSizeF cell = sizeOf(*keys.first());
            const int perChunk = qMax(1, int((W - cell.width()) / pitch.width()) + 1);
            for (int first = 0; first < cols.size(); first += perChunk)
            {
                const int last = qMin(int(cols.size()), first + perChunk);
                const double blockH = (rows.size() - 1) * pitch.height() + cell.height();
                room(blockH);
                for (const Key *k : keys)
                {
                    const int c = indexOf(cols, k->at.x());
                    if (c < first || c >= last)
                        continue;
                    const int r = indexOf(rows, k->at.y());
                    const QSizeF sz = sizeOf(*k);
                    // Centred where the key's own cell would be, so a cap's cover is round its light.
                    const double cx = (c - first) * pitch.width() + k->mm.width() / 2;
                    const double cy = y + r * pitch.height() + k->mm.height() / 2;
                    out.last().cuts << cutOf(QRectF(cx - sz.width() / 2, cy - sz.height() / 2, sz.width(), sz.height()),
                                             k->text, k->face);
                    out.last().cuts.last().room = qMax(1.0, qMin(pitch.width() - sz.width(), pitch.height() - sz.height()));
                }
                y += blockH + kBlockGap;
            }
        }
        // The rest: row by row (clear ink's crop marks need room between the cuts).
        {
            const double gap = cover == ClearInk ? 5.0 : kGap;
            double x = 0, rowH = 0;
            for (const Key *k : loose)
            {
                const QSizeF sz = sizeOf(*k);
                if (x + sz.width() > W && x > 0)
                {
                    x = 0;
                    y += rowH + gap;
                    rowH = 0;
                }
                if (y + sz.height() > H && y > kHeader)
                {
                    newPage();
                    x = 0;
                    rowH = 0;
                }
                out.last().cuts << cutOf(QRectF(x, y, sz.width(), sz.height()), k->text, k->face);
                x += sz.width() + gap;
                rowH = qMax(rowH, sz.height());
            }
            if (rowH > 0)
                y += rowH + kBlockGap;
        }
        // A strip for each row of faders, as wide as the row, in pieces no wider than the paper.
        if (options.strips && pg.unitMm > 0)
        {
            QList<const Cell *> faders;
            for (const Cell &c : pg.cells)
                if (c.kind == SurfaceLayout::Fader || c.kind == SurfaceLayout::CrossFader)
                    faders << &c;
            QList<double> rowY;
            for (const Cell *c : faders)
                rowY << c->rect.center().y();
            const QList<double> rowsAt = clusters(rowY, 0.5);
            for (int r = 0; r < rowsAt.size(); ++r)
            {
                QList<const Cell *> row;
                for (const Cell *c : faders)
                    if (indexOf(rowsAt, c->rect.center().y()) == r)
                        row << c;
                std::sort(row.begin(), row.end(), [](const Cell *a, const Cell *b) {
                    return a->rect.center().x() < b->rect.center().x();
                });
                // Each fader's cell runs half way to its neighbours (contiguous strip).
                QList<QRectF> cells;
                for (int i = 0; i < row.size(); ++i)
                {
                    const double c = row.at(i)->rect.center().x() * pg.unitMm;
                    const double own = qMax(row.at(i)->rect.width() * pg.unitMm, 14.0);
                    const double left = i > 0 ? (c + row.at(i - 1)->rect.center().x() * pg.unitMm) / 2 : -1;
                    const double right = i + 1 < row.size() ? (c + row.at(i + 1)->rect.center().x() * pg.unitMm) / 2 : -1;
                    // Half way to a neighbour, but no further than a fader's own width and a half
                    // from its centre: a lone or far-off fader has a cell of its own, not a stretch.
                    const double half = qMax(own, 14.0);
                    const double l = left >= 0 ? qMax(left, c - half) : c - half;
                    const double rr = right >= 0 ? qMin(right, c + half) : c + half;
                    cells << QRectF(l, 0, rr - l, kStripH);
                }
                int i = 0;
                while (i < row.size())
                {
                    int j = i;
                    const double start = cells.at(i).left();
                    while (j + 1 < row.size() && cells.at(j + 1).right() - start <= W)
                        ++j;
                    room(kStripH);
                    Cut strip;
                    strip.strip = true;
                    strip.mm = QRectF(0, y, cells.at(j).right() - start, kStripH);
                    for (int k = i; k <= j; ++k)
                        strip.parts << cutOf(QRectF(cells.at(k).left() - start, y, cells.at(k).width(), kStripH),
                                             row.at(k)->text, row.at(k)->face);
                    out.last().cuts << strip;
                    y += kStripH + kGap;
                    i = j + 1;
                }
            }
        }
        if (options.card && !pg.cells.isEmpty())
        {
            OutPage card;
            card.kind = OutPage::Legend;
            card.set = pg.name;
            const double top = kHeader + 2, bottom = 10;
            const double aw = W, ah = H - top - bottom;
            const double fit = qMin(aw / pg.size.width(), ah / pg.size.height());
            if (pg.unitMm > 0 && pg.unitMm <= fit)
            {
                card.scale = pg.unitMm;
                card.trueSize = true;
            }
            else
            {
                card.scale = fit;
            }
            out << card;
        }
    }
    return out;
}

bool SurfaceKeyLabels::writeSheet(const QString &path, const QString &title, const QList<Page> &pages, QString *error)
{
    return writeSheet(path, title, pages, Options(), error);
}

bool SurfaceKeyLabels::writeSheet(const QString &path, const QString &title, const QList<Page> &pages,
                                  const Options &options, QString *error)
{
    bool known = false;
    for (const Page &p : pages)
        for (const Key &k : p.keys)
            known = known || (k.mm.width() > 0 && k.mm.height() > 0);
    if (!known)
    {
        if (error != nullptr)
            *error = QObject::tr("This board's key sizes are not known.");
        return false;
    }
    QPdfWriter pdf(path);
    pdf.setTitle(title);
    pdf.setPageSize(QPageSize(options.paper == Letter ? QPageSize::Letter : QPageSize::A4));
    pdf.setPageMargins(QMarginsF(marginMm(), marginMm(), marginMm(), marginMm()), QPageLayout::Millimeter);
    pdf.setResolution(720);
    return paintSheet(&pdf, title, pages, options, error);
}

bool SurfaceKeyLabels::paintSheet(QPagedPaintDevice *device, const QString &title, const QList<Page> &pages,
                                  QString *error)
{
    return paintSheet(device, title, pages, Options(), error);
}

namespace
{
/** One cut: the style of the label type. @p mm: device units a millimetre. */
void drawCut(QPainter &p, const SurfaceKeyLabels::Cut &c, SurfaceKeyLabels::Cover cover, double mm, double dx, double dy)
{
    const QRectF r(dx + c.mm.x() * mm, dy + c.mm.y() * mm, c.mm.width() * mm, c.mm.height() * mm);
    // Clear film is read against the light: black, whatever the words (the darkest ink a printer has).
    const QColor ink = (c.grey && cover != SurfaceKeyLabels::ClearInk) ? QColor(0x99, 0x99, 0x99) : QColor(Qt::black);
    if (cover == SurfaceKeyLabels::ClearInk)
    {
        // Ink only: a light cut guide, and dark crop marks outside the corners and a tick at each
        // edge's middle (as long as the room between keys allows; never into the next key's).
        p.setPen(QPen(QColor(0x99, 0x99, 0x99), 0.12 * mm, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
        p.setPen(QPen(QColor(0x22, 0x22, 0x22), 0.2 * mm));
        const double m = 0.4 * mm, l = qBound(0.6, (c.room - 0.8) / 2 - 0.4, 2.0) * mm;
        for (const QPointF &pt : { r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight() })
        {
            const double sx = pt.x() < r.center().x() ? -1 : 1, sy = pt.y() < r.center().y() ? -1 : 1;
            p.drawLine(QPointF(pt.x() + sx * m, pt.y()), QPointF(pt.x() + sx * (m + l), pt.y()));
            p.drawLine(QPointF(pt.x(), pt.y() + sy * m), QPointF(pt.x(), pt.y() + sy * (m + l)));
        }
        p.drawLine(QPointF(r.center().x(), r.top() - m), QPointF(r.center().x(), r.top() - m - l * 0.6));
        p.drawLine(QPointF(r.left() - m, r.center().y()), QPointF(r.left() - m - l * 0.6, r.center().y()));
    }
    else if (cover == SurfaceKeyLabels::FullCover && !c.strip)
    {
        p.setPen(QPen(QColor(0x66, 0x66, 0x66), 0.15 * mm));
        p.setBrush(QColor(0x22, 0x22, 0x22));
        p.drawRect(r);
        p.setBrush(Qt::NoBrush);
    }
    else
    {
        p.setPen(QPen(QColor(0x66, 0x66, 0x66), 0.15 * mm, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    }
    if (c.strip)
    {
        for (const SurfaceKeyLabels::Cut &part : c.parts)
        {
            const QRectF pr(dx + part.mm.x() * mm, dy + part.mm.y() * mm, part.mm.width() * mm, part.mm.height() * mm);
            if (cover != SurfaceKeyLabels::ClearInk && pr.left() > r.left() + 0.1 * mm)
            {
                p.setPen(QPen(QColor(0xaa, 0xaa, 0xaa), 0.1 * mm, Qt::DotLine));
                p.drawLine(pr.topLeft(), pr.bottomLeft());
            }
            QFont f;
            f.setPixelSize(int(qMin(pr.height() * 0.4, 4.0 * mm)));
            f.setBold(!part.grey);
            p.setPen((part.grey && cover != SurfaceKeyLabels::ClearInk) ? QColor(0x99, 0x99, 0x99) : QColor(Qt::black));
            drawFitted(p, pr.adjusted(0.6 * mm, 0.5 * mm, -0.6 * mm, -0.5 * mm), part.text, f, Qt::AlignCenter, mm);
        }
        return;
    }
    QFont f;
    f.setPixelSize(int(qMin(r.height() * 0.42, 4.0 * mm)));
    f.setBold(!c.grey);
    p.setPen(cover == SurfaceKeyLabels::FullCover ? (c.grey ? QColor(0xbb, 0xbb, 0xbb) : QColor(Qt::white)) : ink);
    drawFitted(p, r.adjusted(0.4 * mm, 0.3 * mm, -0.4 * mm, -0.3 * mm), c.text, f, Qt::AlignCenter, mm);
}

/** A legend card: the board's drawing with each control's job written on it. */
void drawCard(QPainter &p, const SurfaceKeyLabels::Page &pg, const SurfaceKeyLabels::OutPage &op, double mm)
{
    const double s = op.scale * mm;    // device units a grid unit
    const double top = (kHeader + 2) * mm;
    const double left = 0;
    auto R = [&](const QRectF &g) { return QRectF(left + g.x() * s, top + g.y() * s, g.width() * s, g.height() * s); };
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0x33, 0x33, 0x33), 0.3 * mm));
    p.drawRect(QRectF(left, top, pg.size.width() * s, pg.size.height() * s));
    for (const QPair<QString, QRectF> &sec : pg.sections)
    {
        p.setPen(QPen(QColor(0xaa, 0xaa, 0xaa), 0.15 * mm, Qt::DashLine));
        p.drawRect(R(sec.second));
        if (!sec.first.isEmpty())
        {
            QFont f;
            f.setPixelSize(int(2.2 * mm));
            f.setItalic(true);
            p.setFont(f);
            p.setPen(QColor(0x88, 0x88, 0x88));
            p.drawText(R(sec.second).adjusted(0.5 * mm, 0, 0, 0).topLeft() - QPointF(0, 0.4 * mm), sec.first);
        }
    }
    for (const SurfaceKeyLabels::Cell &c : pg.cells)
    {
        const QRectF r = R(c.rect);
        const bool round = c.kind == SurfaceLayout::Knob || c.kind == SurfaceLayout::Encoder;
        p.setPen(QPen(QColor(0x44, 0x44, 0x44), 0.2 * mm));
        if (c.kind == SurfaceLayout::Fader || c.kind == SurfaceLayout::CrossFader)
        {
            // The slot, with the job written across its top.
            const double band = qMin(r.height(), 8 * mm);    // the name's, clear of the slot
            p.drawLine(QPointF(r.center().x(), r.top() + band), QPointF(r.center().x(), r.bottom()));
            p.drawRect(r);
        }
        else if (round)
        {
            p.drawEllipse(r);
        }
        else
        {
            p.drawRoundedRect(r, 0.6 * mm, 0.6 * mm);
        }
        QFont f;
        f.setPixelSize(int(qMin(qMin(r.height() * 0.4, r.width() * 0.4), 3.2 * mm)));
        f.setBold(!c.text.isEmpty());
        p.setPen(c.text.isEmpty() ? QColor(0x99, 0x99, 0x99) : QColor(Qt::black));
        QRectF t = r.adjusted(0.2 * mm, 0.2 * mm, -0.2 * mm, -0.2 * mm);
        if (c.kind == SurfaceLayout::Fader || c.kind == SurfaceLayout::CrossFader)
            t = QRectF(r.left(), r.top(), r.width(), qMin(r.height(), 8 * mm));
        drawFitted(p, t, c.text.isEmpty() ? c.face : c.text, f, Qt::AlignCenter, mm);
    }
}

void drawOutPage(QPainter &p, const QString &title, const QList<SurfaceKeyLabels::Page> &pages,
                 const SurfaceKeyLabels::Options &options, const SurfaceKeyLabels::OutPage &op, double mm, double width,
                 bool continued)
{
    QFont head;
    head.setPixelSize(int(4.2 * mm));
    head.setBold(true);
    p.setFont(head);
    p.setPen(Qt::black);
    const SurfaceKeyLabels::Page *pg = nullptr;
    for (const SurfaceKeyLabels::Page &c : pages)
        if (c.name == op.set)
            pg = &c;
    SurfaceKeyLabels::Cover cover = options.cover;
    const int surface = pg != nullptr ? pg->surface : 0;
    if (cover == SurfaceKeyLabels::Auto || !SurfaceKeyLabels::coversFor(surface).contains(cover))
        cover = SurfaceKeyLabels::defaultCover(surface);
    QString line;
    if (op.kind == SurfaceKeyLabels::OutPage::Legend)
        line = QObject::tr("%1 · %2: legend card").arg(title, op.set)
               + QStringLiteral(" · ")
               + (op.trueSize ? QObject::tr("the board at its real size") : QObject::tr("scaled to fit inside the margins"));
    else
        line = QObject::tr("%1 · %2: key labels").arg(title, op.set)
               + QStringLiteral(" · ")
               + (cover == SurfaceKeyLabels::ClearInk ? QObject::tr("ink only on clear film or tape, cut at the marks")
                  : cover == SurfaceKeyLabels::FullCover ? QObject::tr("full covers, cut on the line")
                                                         : QObject::tr("cut on the line"))
               + (continued ? QObject::tr(" (continued)") : QString())
               + QStringLiteral(" · ") + QObject::tr("print at 100%, not fit to page");
    // A long line is made smaller, not cut off at the paper's edge.
    while (head.pixelSize() > int(2.2 * mm) && QFontMetricsF(head).horizontalAdvance(line) > width)
    {
        head.setPixelSize(head.pixelSize() - 1);
        p.setFont(head);
    }
    p.drawText(QRectF(0, 0, width, 6 * mm), Qt::AlignLeft | Qt::AlignVCenter, line);
    if (op.kind == SurfaceKeyLabels::OutPage::Legend)
    {
        if (pg != nullptr)
            drawCard(p, *pg, op, mm);
        return;
    }
    for (const SurfaceKeyLabels::Cut &c : op.cuts)
        drawCut(p, c, cover, mm, 0, 0);
}
}

bool SurfaceKeyLabels::paintSheet(QPagedPaintDevice *device, const QString &title, const QList<Page> &pages,
                                  const Options &options, QString *error)
{
    QPainter p(device);
    if (!p.isActive())
    {
        if (error != nullptr)
            *error = QObject::tr("The labels can't be drawn.");
        return false;
    }
    const double mm = device->logicalDpiX() / 25.4;
    const QList<OutPage> out = plan(pages, options);
    QString lastSet;
    for (int i = 0; i < out.size(); ++i)
    {
        if (i > 0)
            device->newPage();
        const bool again = out.at(i).kind == OutPage::Labels && i > 0 && out.at(i - 1).kind == OutPage::Labels
                           && out.at(i - 1).set == out.at(i).set;
        drawOutPage(p, title, pages, options, out.at(i), mm, device->width(), again);
    }
    p.end();
    return true;
}

QImage SurfaceKeyLabels::previewPage(const QString &title, const QList<Page> &pages, const Options &options,
                                     int outPage, double pxPerMm)
{
    const QList<OutPage> out = plan(pages, options);
    if (outPage < 0 || outPage >= out.size())
        return QImage();
    const QSizeF paper = paperMm(options.paper);
    QImage img(int(paper.width() * pxPerMm), int(paper.height() * pxPerMm), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    // The paper's edge and the printable area, as a printer leaves it.
    p.setPen(QPen(QColor(0xcc, 0xcc, 0xcc), 1));
    p.drawRect(0, 0, img.width() - 1, img.height() - 1);
    p.translate(marginMm() * pxPerMm, marginMm() * pxPerMm);
    drawOutPage(p, title, pages, options, out.at(outPage), pxPerMm, (paper.width() - 2 * marginMm()) * pxPerMm, false);
    p.end();
    return img;
}

QString SurfaceKeyLabels::abbreviated(const QString &text)
{
    static const QList<QPair<QString, QString>> table = {
        { QStringLiteral("Down"), QStringLiteral("Dn") }, { QStringLiteral("Load"), QStringLiteral("Ld") },
        { QStringLiteral("Groups"), QStringLiteral("Grps") }, { QStringLiteral("Group"), QStringLiteral("Grp") },
        { QStringLiteral("Macros"), QStringLiteral("Macs") }, { QStringLiteral("Macro"), QStringLiteral("Mac") },
        { QStringLiteral("Favorites"), QStringLiteral("Fav") }, { QStringLiteral("Effects"), QStringLiteral("Fx") },
        { QStringLiteral("Page"), QStringLiteral("Pg") }, { QStringLiteral("Master"), QStringLiteral("Mstr") },
        { QStringLiteral("Cont"), QStringLiteral("Ct") }, { QStringLiteral("Looks"), QStringLiteral("Lks") } };
    // Word by word, the hyphens and spaces kept.
    QString out, word;
    auto flush = [&]() {
        if (word.isEmpty())
            return;
        QString w = SurfaceMapView::shortWord(word);
        if (w == word)
            for (const QPair<QString, QString> &e : table)
                if (e.first == word)
                    w = e.second;
        out += w;
        word.clear();
    };
    for (const QChar c : text)
    {
        if (c == QLatin1Char(' ') || c == QLatin1Char('-'))
        {
            flush();
            out += c;
        }
        else
        {
            word += c;
        }
    }
    flush();
    return out;
}

QStringList SurfaceKeyLabels::fitLegend(const QString &text, const QSizeF &boxMm, double maxMm, double *usedMm)
{
    const double printMin = 6.0 * 25.4 / 72.0;      // 6 pt, the smallest that prints and reads
    const double k = 40;                            // measuring pixels a millimetre
    // The largest size (maxMm down to the printable minimum) at which the lines fit the box; 0: none.
    auto size = [&](const QStringList &lines) {
        for (double s = qMax(maxMm, printMin); s >= printMin - 1e-6; s -= 0.1)
        {
            QFont f;
            f.setBold(true);
            f.setPixelSize(qMax(1, int(s * k)));
            const QFontMetricsF fm(f);
            double w = 0;
            for (const QString &l : lines)
                w = qMax(w, fm.horizontalAdvance(l));
            if (w / k <= boxMm.width() + 0.01 && lines.size() * fm.lineSpacing() / k <= boxMm.height() + 0.01)
                return s;
        }
        return 0.0;
    };
    // One line, or two broken at a space or a hyphen (the break that leaves the larger size, the even one).
    auto best = [&](const QString &t, QStringList *lines) {
        double bestS = size(QStringList(t));
        *lines = QStringList(t);
        if (bestS > 0)
            return bestS;
        int bestGap = 1 << 20;
        for (int i = 1; i < t.size() - 1; ++i)
        {
            const bool space = t.at(i) == QLatin1Char(' ');
            if (!space && t.at(i) != QLatin1Char('-'))
                continue;
            const QStringList two = { t.left(space ? i : i + 1).trimmed(), t.mid(i + 1).trimmed() };
            if (two.first().isEmpty() || two.last().isEmpty())
                continue;
            const double s = size(two);
            const int gap = qAbs(two.first().size() - two.last().size());
            if (s > bestS + 1e-6 || (s > 0 && qAbs(s - bestS) < 1e-6 && gap < bestGap))
            {
                bestS = s;
                bestGap = gap;
                *lines = two;
            }
        }
        return bestS;
    };
    QStringList lines;
    double s = best(text, &lines);
    if (s <= 0)
    {
        const QString shorter = abbreviated(text);
        if (shorter != text)
            s = best(shorter, &lines);
        if (s <= 0)
        {
            // The shortest that fits: the abbreviation's first letters, at the printable minimum.
            QString t = shorter;
            while (t.size() > 1 && size(QStringList(t)) <= 0)
                t.chop(1);
            lines = QStringList(t);
            s = printMin;
        }
    }
    if (usedMm != nullptr)
        *usedMm = qMin(s, maxMm > 0 ? qMax(maxMm, printMin) : s);
    return lines;
}

QSizeF SurfaceKeyLabels::legendBoxMm(const QRectF &cutMm, bool stripCell)
{
    return stripCell ? QSizeF(cutMm.width() - 1.2, cutMm.height() - 1.0) : QSizeF(cutMm.width() - 0.8, cutMm.height() - 0.6);
}

QSizeF SurfaceKeyLabels::cardBoxMm(const Cell &cell, double scale)
{
    const double w = cell.rect.width() * scale, h = cell.rect.height() * scale;
    const bool fader = cell.kind == SurfaceLayout::Fader || cell.kind == SurfaceLayout::CrossFader;
    return fader ? QSizeF(w, qMin(h, 8.0)) : QSizeF(w - 0.4, h - 0.4);
}

namespace
{
QString plainWords(const QString &s)
{
    QString out;
    for (const QChar c : s)
        if (c.isLetterOrNumber())
            out += c.toLower();
    return out;
}
}

bool SurfaceKeyLabels::needsLabel(const Key &key)
{
    return !key.text.trimmed().isEmpty() && plainWords(key.text) != plainWords(key.face);
}

QString SurfaceKeyLabels::stripText(const Key &key)
{
    if (key.text.trimmed().isEmpty())
        return QString();
    return key.brief.trimmed().isEmpty() ? key.text.trimmed() : key.brief.trimmed();
}

QList<SurfaceKeyLabels::Strip> SurfaceKeyLabels::stripsOf(const QList<Page> &pages)
{
    QList<Strip> out;
    QSet<QString> seen;
    for (const Page &pg : pages)
        for (const Strip &st : pg.strips)
        {
            QString key = st.name;
            for (const Key &k : st.keys)
                key += QLatin1Char('\x1f') + stripText(k);
            for (const Key &k : st.upper)
                key += QLatin1Char('\x1e') + stripText(k);
            if (seen.contains(key))
                continue;
            seen.insert(key);
            out << st;
        }
    return out;
}

QImage SurfaceKeyLabels::stripLabel(const Strip &strip, int tapeMm)
{
    tapeMm = tapeFor(strip, tapeMm);
    const double pxMm = kTapeDpi / 25.4;
    const int w = qMax(8, int(qRound(strip.lengthMm * pxMm)));
    const int h = qMax(8, int(printableMm(tapeMm) * pxMm));
    QImage img(w, h, QImage::Format_Mono);
    img.fill(1);
    img.setColor(0, qRgb(0, 0, 0));
    img.setColor(1, qRgb(255, 255, 255));
    atRealSize(img);
    QPainter p(&img);
    p.setRenderHint(QPainter::TextAntialiasing, false);
    p.setPen(QColor(Qt::black));
    // Cut here: a line at each end, the whole height.
    p.drawLine(0, 0, 0, h - 1);
    p.drawLine(w - 1, 0, w - 1, h - 1);
    // Where one key ends and the next begins: a tick at each edge, to line the strip up by.
    const int tick = qMax(2, int(1.2 * pxMm));
    for (int i = 1; i < strip.centresMm.size(); ++i)
    {
        const int x = qRound((strip.centresMm.at(i - 1) + strip.centresMm.at(i)) / 2 * pxMm);
        p.drawLine(x, 0, x, tick);
        p.drawLine(x, h - 1 - tick, x, h - 1);
    }
    // The words fit the printed names' band when it is known, else most of the tape.
    const double tapeH = printableMm(tapeMm);
    const double textH = strip.bandMm > 0 ? qMin(strip.bandMm, tapeH)
                         : qMax(tapeH - 2.6, qMin(tapeH - 0.8, 3.4));    // a 6 mm tape: nearly all of it
    QFont f;
    f.setBold(true);
    f.setPixelSize(qMax(4, int(qMin(textH, 5.0) * pxMm)));
    const double cellW = qMax(4.0, strip.pitchMm - 1.6);
    if (strip.twoLines())
    {
        /* Two rows on one strip (the X-Touch's SHIFT row, whose names' gap no
           tape fits, over the CONTROL row's): ▲ the key above, ▼ this one,
           one size along the strip. */
        const double lineH = (tapeH - 0.6) / 2;
        auto words = [](const QString &arrow, const Key &k) {
            const QString t = stripText(k);
            return t.isEmpty() ? QString() : arrow + QLatin1Char(' ') + t;
        };
        const QString up = QStringLiteral("\u25B2"), down = QStringLiteral("\u25BC");
        double size2 = lineH;
        for (int i = 0; i < strip.keys.size(); ++i)
            for (const QString &t : { words(down, strip.keys.at(i)), words(up, strip.upper.value(i)) })
            {
                if (t.isEmpty())
                    continue;
                double used = 0;
                fitLegend(t, QSizeF(cellW, lineH), size2, &used);
                if (used > 0)
                    size2 = qMin(size2, used);
            }
        f.setPixelSize(qMax(4, int(size2 * pxMm)));
        for (int i = 0; i < strip.keys.size() && i < strip.centresMm.size(); ++i)
        {
            const double x = (strip.centresMm.at(i) - cellW / 2) * pxMm;
            const QString top = words(up, strip.upper.value(i)), bottom = words(down, strip.keys.at(i));
            if (!top.isEmpty())
                drawFitted(p, QRectF(x, 0.15 * pxMm, cellW * pxMm, lineH * pxMm), top, f, Qt::AlignCenter, pxMm);
            if (!bottom.isEmpty())
                drawFitted(p, QRectF(x, (tapeH - lineH - 0.15) * pxMm, cellW * pxMm, lineH * pxMm), bottom, f,
                           Qt::AlignCenter, pxMm);
        }
        p.end();
        return img;
    }
    // One size along the strip: the size the longest words need (no cell louder than the next).
    double sizeMm = f.pixelSize() / pxMm;
    for (const Key &k : strip.keys)
    {
        const QString text = stripText(k);
        if (text.isEmpty())
            continue;
        double used = 0;
        fitLegend(text, QSizeF(cellW, textH), sizeMm, &used);
        if (used > 0)
            sizeMm = qMin(sizeMm, used);
    }
    f.setPixelSize(qMax(4, int(sizeMm * pxMm)));
    for (int i = 0; i < strip.keys.size() && i < strip.centresMm.size(); ++i)
    {
        const QString text = stripText(strip.keys.at(i));
        if (text.isEmpty())
            continue;
        const QRectF cell((strip.centresMm.at(i) - cellW / 2) * pxMm, (tapeH - textH) / 2 * pxMm,
                          cellW * pxMm, textH * pxMm);
        drawFitted(p, cell, text, f, Qt::AlignCenter, pxMm);
    }
    p.end();
    return img;
}

QList<int> SurfaceKeyLabels::tapeWidths()
{
    return { 6, 9, 12, 18, 24 };
}

double SurfaceKeyLabels::printableMm(int tapeMm)
{
    // The P-touch's print head on each tape: 6 mm 32 dots (4.5 mm), 9 mm 50 (7 mm), 12 mm 70 (a little under 10).
    return tapeMm >= 24 ? 18.0 : tapeMm >= 18 ? 12.0 : tapeMm >= 12 ? 9.0 : tapeMm >= 9 ? 7.0 : 4.5;
}

int SurfaceKeyLabels::tapeFor(const Strip &strip, int chosenMm)
{
    return strip.tapeMm > 0 ? strip.tapeMm : chosenMm;
}

QList<QPair<int, QList<SurfaceKeyLabels::Strip>>> SurfaceKeyLabels::byTape(const QList<Strip> &strips, int chosenMm)
{
    QList<QPair<int, QList<Strip>>> out;
    for (const Strip &st : strips)
    {
        const int mm = tapeFor(st, chosenMm);
        int at = -1;
        for (int i = 0; i < out.size(); ++i)
            if (out.at(i).first == mm)
                at = i;
        if (at < 0)
        {
            // The chosen tape first (most rows, no swap to start), the others after it widest first.
            int pos = int(out.size());
            if (mm == chosenMm)
                pos = 0;
            else
                for (int i = 0; i < out.size(); ++i)
                    if (out.at(i).first != chosenMm && out.at(i).first < mm)
                    {
                        pos = i;
                        break;
                    }
            out.insert(pos, qMakePair(mm, QList<Strip>()));
            at = pos;
        }
        out[at].second << st;
    }
    return out;
}

QString SurfaceKeyLabels::loadLine(const QList<Strip> &strips, int chosenMm)
{
    const QList<QPair<int, QList<Strip>>> groups = byTape(strips, chosenMm);
    QStringList parts;
    for (int i = 0; i < groups.size(); ++i)
    {
        QStringList rows;
        for (const Strip &st : groups.at(i).second)
            rows << st.name;
        // units-ok: the tape's product size, as sold
        parts << (i == 0 ? QObject::tr("Load %1 mm tape: %2.") : QObject::tr("Then %1 mm: %2."))
                     .arg(groups.at(i).first).arg(rows.join(QStringLiteral(", ")));
    }
    return parts.join(QLatin1Char(' '));
}

QString SurfaceKeyLabels::placeLine(const QList<Strip> &strips)
{
    QStringList above, below;
    for (const Strip &st : strips)
        if (st.place == QLatin1String("above"))
            above << st.name;
        else if (st.place == QLatin1String("below"))
            below << st.name;
    QStringList out;
    if (!above.isEmpty())
        out << QObject::tr("Stick these just above their keys: %1.").arg(above.join(QStringLiteral(", ")));
    if (!below.isEmpty())
        out << QObject::tr("Stick these just below their keys: %1.").arg(below.join(QStringLiteral(", ")));
    return out.join(QLatin1Char(' '));
}

QHash<QString, QStringList> SurfaceKeyLabels::stripWords(const QList<Strip> &strips)
{
    QHash<QString, QStringList> out;
    for (const Strip &st : strips)
    {
        QStringList words;
        for (const Key &k : st.keys)
            words << k.face + QLatin1Char('=') + stripText(k);
        for (const Key &k : st.upper)
            if (!k.face.isEmpty())
                words << k.face + QLatin1Char('=') + stripText(k);
        out.insert(st.name, words);
    }
    return out;
}

double SurfaceKeyLabels::tapeLengthMm(const Key &key)
{
    return qMax(8.0, key.mm.width());
}

QImage SurfaceKeyLabels::tapeLabel(const Key &key, int tapeMm)
{
    const double pxMm = kTapeDpi / 25.4;
    const int w = qMax(8, int(tapeLengthMm(key) * pxMm));
    const int h = qMax(8, int(printableMm(tapeMm) * pxMm));
    QImage img(w, h, QImage::Format_Mono);
    img.fill(1);
    img.setColor(0, qRgb(0, 0, 0));
    img.setColor(1, qRgb(255, 255, 255));
    atRealSize(img);
    QPainter p(&img);
    p.setRenderHint(QPainter::TextAntialiasing, false);
    p.setPen(QColor(Qt::black));
    QFont f;
    f.setPixelSize(int(h * 0.5));
    f.setBold(true);
    drawFitted(p, QRectF(1, 1, w - 2, h - 2), key.text.isEmpty() ? key.face : key.text, f, Qt::AlignCenter, pxMm);
    p.end();
    return img;
}

bool SurfaceKeyLabels::paintTape(QPagedPaintDevice *device, const QList<Key> &keys, int tapeMm, QString *error)
{
    if (keys.isEmpty())
    {
        if (error != nullptr)
            *error = QObject::tr("There is nothing to label.");
        return false;
    }
    QPainter p(device);
    if (!p.isActive())
    {
        if (error != nullptr)
            *error = QObject::tr("The labels can't be drawn.");
        return false;
    }
    const double dpmm = device->logicalDpiX() / 25.4;
    bool first = true;
    for (const Key &k : keys)
    {
        if (!first)
            device->newPage();
        first = false;
        const QImage img = tapeLabel(k, tapeMm);
        // The page is the tape's width by the longest label: each label from the top left.
        p.drawImage(QRectF(0, (tapeMm - printableMm(tapeMm)) / 2 * dpmm, tapeLengthMm(k) * dpmm,
                           printableMm(tapeMm) * dpmm), img);
    }
    p.end();
    return true;
}

static QPageLayout tapePage(double longest, int tapeMm)
{
    return QPageLayout(QPageSize(QSizeF(qMax(8.0, longest), tapeMm), QPageSize::Millimeter), QPageLayout::Landscape,
                       QMarginsF(0, 0, 0, 0));
}

static QPageLayout tapeLayout(const QList<SurfaceKeyLabels::Key> &keys, int tapeMm)
{
    double longest = 8;
    for (const SurfaceKeyLabels::Key &k : keys)
        longest = qMax(longest, SurfaceKeyLabels::tapeLengthMm(k));
    return tapePage(longest, tapeMm);
}

static QPageLayout stripLayout(const QList<SurfaceKeyLabels::Strip> &strips, int tapeMm)
{
    double longest = 8;
    for (const SurfaceKeyLabels::Strip &st : strips)
        longest = qMax(longest, st.lengthMm);
    // The first strip's tape (byTape() puts the strips of one tape together).
    return tapePage(longest, strips.isEmpty() ? tapeMm : SurfaceKeyLabels::tapeFor(strips.first(), tapeMm));
}

bool SurfaceKeyLabels::paintStrips(QPagedPaintDevice *device, const QList<Strip> &strips, int tapeMm, QString *error)
{
    if (strips.isEmpty())
    {
        if (error != nullptr)
            *error = QObject::tr("No row of this board's keys needs a strip: every key's job is the name printed on it.");
        return false;
    }
    QPainter p(device);
    if (!p.isActive())
    {
        if (error != nullptr)
            *error = QObject::tr("The labels can't be drawn.");
        return false;
    }
    const double dpmm = device->logicalDpiX() / 25.4;
    bool first = true;
    int pageTape = strips.isEmpty() ? tapeMm : tapeFor(strips.first(), tapeMm);
    double longest = 8;
    for (const Strip &st : strips)
        longest = qMax(longest, st.lengthMm);
    for (const Strip &st : strips)
    {
        const int mm = tapeFor(st, tapeMm);
        if (!first)
        {
            // A row of another tape (9 mm for a narrow gap): its own page height.
            if (mm != pageTape)
            {
                device->setPageLayout(tapePage(longest, mm));
                pageTape = mm;
            }
            device->newPage();
        }
        first = false;
        const QImage img = stripLabel(st, mm);
        p.drawImage(QRectF(0, (mm - printableMm(mm)) / 2 * dpmm, st.lengthMm * dpmm,
                           printableMm(mm) * dpmm), img);
    }
    p.end();
    return true;
}

bool SurfaceKeyLabels::writeStripPdf(const QString &path, const QList<Strip> &strips, int tapeMm, QString *error)
{
    QPdfWriter pdf(path);
    pdf.setTitle(QObject::tr("Label strips"));
    pdf.setPageLayout(stripLayout(strips, tapeMm));
    pdf.setResolution(kTapeDpi * 4);
    return paintStrips(&pdf, strips, tapeMm, error);
}

QStringList SurfaceKeyLabels::writeStripPngs(const QString &dir, const QList<Strip> &strips, int tapeMm, QString *error)
{
    QStringList made;
    QDir().mkpath(dir);
    for (const Strip &st : strips)
    {
        const QString page = st.page.isEmpty() || st.page == QObject::tr("Now") ? QString() : safeName(st.page) + QLatin1Char('-');
        const QString path = QStringLiteral("%1/%2%3-tape%4.png").arg(dir, page, safeName(st.name)).arg(tapeFor(st, tapeMm));
        if (!stripLabel(st, tapeMm).save(path))
        {
            if (error != nullptr)
                *error = QObject::tr("%1 can't be written.").arg(path);
            return made;
        }
        made << path;
    }
    return made;
}

void SurfaceKeyLabels::setUpStripPrinter(QPrinter *printer, const QList<Strip> &strips, int tapeMm)
{
    const QList<PatchLabelsDialog::InstalledPrinter> installed = PatchLabelsDialog::installedPrinters();
    if (const PatchLabelsDialog::InstalledPrinter *b = PatchLabelsDialog::brotherPrinter(installed))
        printer->setPrinterName(b->name);
    printer->setDocName(QObject::tr("Label strips"));
    printer->setPageLayout(stripLayout(strips, tapeMm));
    printer->setFullPage(true);
}

void SurfaceKeyLabels::setUpPrinter(QPrinter *printer, const QList<Key> &keys, int tapeMm)
{
    const QList<PatchLabelsDialog::InstalledPrinter> installed = PatchLabelsDialog::installedPrinters();
    if (const PatchLabelsDialog::InstalledPrinter *b = PatchLabelsDialog::brotherPrinter(installed))
        printer->setPrinterName(b->name);
    printer->setDocName(QObject::tr("Key labels"));
    printer->setPageLayout(tapeLayout(keys, tapeMm));
    printer->setFullPage(true);
}

bool SurfaceKeyLabels::writeTapePdf(const QString &path, const QList<Key> &keys, int tapeMm, QString *error)
{
    QPdfWriter pdf(path);
    pdf.setTitle(QObject::tr("Key labels"));
    pdf.setPageLayout(tapeLayout(keys, tapeMm));
    pdf.setResolution(kTapeDpi * 4);
    return paintTape(&pdf, keys, tapeMm, error);
}

QStringList SurfaceKeyLabels::writeTapePngs(const QString &dir, const QList<Key> &keys, int tapeMm, QString *error)
{
    QStringList made;
    QDir().mkpath(dir);
    int n = 0;
    for (const Key &k : keys)
    {
        const QString path = QStringLiteral("%1/%2-%3-tape%4.png")
                                 .arg(dir).arg(++n, 3, 10, QLatin1Char('0')).arg(safeName(k.face)).arg(tapeMm);
        if (!tapeLabel(k, tapeMm).save(path))
        {
            if (error != nullptr)
                *error = QObject::tr("%1 can't be written.").arg(path);
            return made;
        }
        made << path;
    }
    return made;
}

/*****************************************************************************
 * The dialog
 *****************************************************************************/

SurfaceKeyLabelsDialog::SurfaceKeyLabelsDialog(const SurfaceMapView *view, QWidget *parent)
    : QDialog(parent)
    , m_pages(SurfaceKeyLabels::pages(view))
    , m_title(view != nullptr ? view->layout().name() : QString())
    , m_profile(view != nullptr ? view->layout().profileName() : QString())
    , m_mode(view != nullptr ? LabelStripOffer::modeOf(view->doc(), view->universe()) : QString())
    , m_stock(new QComboBox(this))
    , m_tapeKind(new QComboBox(this))
    , m_tapeKindLabel(new QLabel(tr("Labels:"), this))
    , m_page(new QComboBox(this))
    , m_paper(new QComboBox(this))
    , m_cover(new QComboBox(this))
    , m_strips(new QCheckBox(tr("Fader strips"), this))
    , m_card(new QCheckBox(tr("Legend card"), this))
    , m_paperLabel(new QLabel(tr("Paper:"), this))
    , m_coverLabel(new QLabel(tr("Ink:"), this))
    , m_outputLabel(new QLabel(tr("Output:"), this))
    , m_stockLine(new QLabel(this))
    , m_sizes(new QLabel(this))
    , m_preview(new QLabel(this))
    , m_printStatus(new QLabel(this))
{
    setObjectName(QStringLiteral("surfaceKeyLabelsDialog"));
    setWindowTitle(tr("Print Key Labels"));
    QVBoxLayout *v = new QVBoxLayout(this);
    QHBoxLayout *h = new QHBoxLayout();
    h->addWidget(m_outputLabel);
    m_stock->setObjectName(QStringLiteral("keyLabelStock"));
    m_stock->addItem(tr("Sheet, cut to the keys (PDF)"), 0);
    for (int mm : SurfaceKeyLabels::tapeWidths())
        m_stock->addItem(tr("%1 mm TZe tape (Brother P-touch CUBE)").arg(mm), mm);     // units-ok: the tape's product size, as sold
    h->addWidget(m_stock, 1);
    v->addLayout(h);
    // On tape: a strip over a row of the board's printed names, or one label a key.
    QHBoxLayout *kh = new QHBoxLayout();
    kh->addWidget(m_tapeKindLabel);
    m_tapeKind->setObjectName(QStringLiteral("keyLabelTapeKind"));
    m_tapeKind->addItem(tr("A strip over each row of printed names that differ"), true);
    m_tapeKind->addItem(tr("One label a key"), false);
    m_tapeKind->setToolTip(tr("A strip goes over the names printed beside a row of keys (the X-Touch's F1 to F8), "
                              "from the first key whose job here is not its printed name to the last."));
    kh->addWidget(m_tapeKind, 1);
    v->addLayout(kh);
    if (SurfaceKeyLabels::stripsOf(m_pages).isEmpty())
        m_tapeKind->setCurrentIndex(1);
    QHBoxLayout *ph = new QHBoxLayout();
    ph->addWidget(new QLabel(tr("Page:"), this));
    m_page->setObjectName(QStringLiteral("keyLabelPage"));
    m_page->addItem(tr("Every page"), -1);
    for (int i = 0; i < m_pages.size(); ++i)
        m_page->addItem(m_pages.at(i).name, i);
    ph->addWidget(m_page, 1);
    v->addLayout(ph);
    // The paper and the label type: what the board's keys are stuck on decides which are offered.
    QHBoxLayout *sh = new QHBoxLayout();
    sh->addWidget(m_paperLabel);
    m_paper->setObjectName(QStringLiteral("keyLabelPaper"));
    m_paper->addItem(tr("US Letter"), SurfaceKeyLabels::Letter);
    m_paper->addItem(tr("A4"), SurfaceKeyLabels::A4);
    m_paper->setCurrentIndex(m_paper->findData(SurfaceKeyLabels::paperForLocale()));
    sh->addWidget(m_paper);
    sh->addWidget(m_coverLabel);
    m_cover->setObjectName(QStringLiteral("keyLabelCover"));
    const int surface = m_pages.isEmpty() ? 0 : m_pages.first().surface;
    for (SurfaceKeyLabels::Cover c : SurfaceKeyLabels::coversFor(surface))
        m_cover->addItem(SurfaceKeyLabels::coverName(c), c);
    m_cover->setCurrentIndex(m_cover->findData(SurfaceKeyLabels::defaultCover(surface)));
    sh->addWidget(m_cover, 1);
    v->addLayout(sh);
    QHBoxLayout *ch = new QHBoxLayout();
    m_strips->setObjectName(QStringLiteral("keyLabelStrips"));
    m_strips->setChecked(true);
    m_strips->setToolTip(tr("One strip a row of faders, cut to sit under them."));
    m_card->setObjectName(QStringLiteral("keyLabelCard"));
    m_card->setChecked(true);
    m_card->setToolTip(tr("One page for each page of the board: the board drawn with each control's job on it, to laminate and keep beside it."));
    ch->addWidget(m_strips);
    ch->addWidget(m_card);
    ch->addStretch(1);
    v->addLayout(ch);
    m_stockLine->setObjectName(QStringLiteral("keyLabelStockLine"));
    m_stockLine->setWordWrap(true);
    v->addWidget(m_stockLine);
    m_sizes->setObjectName(QStringLiteral("keyLabelSizes"));
    m_sizes->setWordWrap(true);
    v->addWidget(m_sizes);
    m_preview->setObjectName(QStringLiteral("keyLabelPreview"));
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumHeight(60);
    v->addWidget(m_preview);
    m_printStatus->setObjectName(QStringLiteral("keyLabelPrintStatus"));
    m_printStatus->setWordWrap(true);
    m_printStatus->hide();
    v->addWidget(m_printStatus);
    QDialogButtonBox *buttons = new QDialogButtonBox(this);
    QPushButton *pdf = buttons->addButton(tr("Save PDF…"), QDialogButtonBox::ActionRole);
    QPushButton *png = buttons->addButton(tr("Save PNGs…"), QDialogButtonBox::ActionRole);
    QPushButton *print = buttons->addButton(tr("Print…"), QDialogButtonBox::ActionRole);
    pdf->setObjectName(QStringLiteral("keyLabelSavePdf"));
    png->setObjectName(QStringLiteral("keyLabelSavePngs"));
    print->setObjectName(QStringLiteral("keyLabelPrint"));
    buttons->addButton(QDialogButtonBox::Close);
    v->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(pdf, &QPushButton::clicked, this, &SurfaceKeyLabelsDialog::slotSavePdf);
    connect(png, &QPushButton::clicked, this, &SurfaceKeyLabelsDialog::slotSavePngs);
    connect(print, &QPushButton::clicked, this, &SurfaceKeyLabelsDialog::slotPrint);
    connect(m_stock, &QComboBox::currentIndexChanged, this, &SurfaceKeyLabelsDialog::update);
    connect(m_tapeKind, &QComboBox::currentIndexChanged, this, &SurfaceKeyLabelsDialog::update);
    connect(m_page, &QComboBox::currentIndexChanged, this, &SurfaceKeyLabelsDialog::update);
    connect(m_paper, &QComboBox::currentIndexChanged, this, &SurfaceKeyLabelsDialog::update);
    connect(m_cover, &QComboBox::currentIndexChanged, this, &SurfaceKeyLabelsDialog::update);
    connect(m_strips, &QCheckBox::toggled, this, &SurfaceKeyLabelsDialog::update);
    connect(m_card, &QCheckBox::toggled, this, &SurfaceKeyLabelsDialog::update);
    update();
}

int SurfaceKeyLabelsDialog::tapeMm() const
{
    return m_stock->currentData().toInt();
}

void SurfaceKeyLabelsDialog::setTapeMm(int mm)
{
    const int i = m_stock->findData(mm);
    if (i >= 0)
        m_stock->setCurrentIndex(i);
}

bool SurfaceKeyLabelsDialog::rowStrips() const
{
    return tapeMm() > 0 && m_tapeKind->currentData().toBool();
}

void SurfaceKeyLabelsDialog::setRowStrips(bool on)
{
    m_tapeKind->setCurrentIndex(m_tapeKind->findData(on));
}

QList<SurfaceKeyLabels::Strip> SurfaceKeyLabelsDialog::strips() const
{
    QList<SurfaceKeyLabels::Page> chosen;
    const int page = m_page->currentData().toInt();
    for (int i = 0; i < m_pages.size(); ++i)
        if (page < 0 || page == i)
            chosen << m_pages.at(i);
    QList<SurfaceKeyLabels::Strip> out;
    for (const SurfaceKeyLabels::Strip &st : SurfaceKeyLabels::stripsOf(chosen))
        if (m_onlyRows.isEmpty() || m_onlyRows.contains(st.name))
            out << st;
    // The rows of one tape together: one swap a width.
    QList<SurfaceKeyLabels::Strip> sorted;
    for (const auto &g : SurfaceKeyLabels::byTape(out, tapeMm() > 0 ? tapeMm() : 12))
        sorted << g.second;
    return sorted;
}

void SurfaceKeyLabelsDialog::setOnlyRows(const QStringList &rows)
{
    m_onlyRows = rows;
    update();
}

QString SurfaceKeyLabelsDialog::loadLine() const
{
    return SurfaceKeyLabels::loadLine(strips(), tapeMm() > 0 ? tapeMm() : 12);
}

void SurfaceKeyLabelsDialog::notePrinted() const
{
    if (rowStrips())
        LabelStripOffer::notePrinted(m_profile, m_mode, strips());
}

SurfaceKeyLabels::Options SurfaceKeyLabelsDialog::options() const
{
    SurfaceKeyLabels::Options o;
    o.paper = SurfaceKeyLabels::Paper(m_paper->currentData().toInt());
    o.cover = SurfaceKeyLabels::Cover(m_cover->currentData().toInt());
    o.strips = m_strips->isChecked();
    o.card = m_card->isChecked();
    return o;
}

void SurfaceKeyLabelsDialog::setPaper(SurfaceKeyLabels::Paper paper)
{
    const int i = m_paper->findData(paper);
    if (i >= 0)
        m_paper->setCurrentIndex(i);
}

void SurfaceKeyLabelsDialog::setCover(SurfaceKeyLabels::Cover cover)
{
    const int i = m_cover->findData(cover);
    if (i >= 0)
        m_cover->setCurrentIndex(i);
}

QList<SurfaceKeyLabels::Cover> SurfaceKeyLabelsDialog::covers() const
{
    QList<SurfaceKeyLabels::Cover> out;
    for (int i = 0; i < m_cover->count(); ++i)
        out << SurfaceKeyLabels::Cover(m_cover->itemData(i).toInt());
    return out;
}

QString SurfaceKeyLabelsDialog::stockLine() const
{
    const QString onTop = SurfaceKeyLabels::coverName(SurfaceKeyLabels::OnTop);
    const QString clear = SurfaceKeyLabels::coverName(SurfaceKeyLabels::ClearInk);
    const QString cover = SurfaceKeyLabels::coverName(SurfaceKeyLabels::FullCover);
    if (rowStrips())
    {
        QStringList names;
        for (const SurfaceKeyLabels::Strip &st : strips())
            names << st.name;
        if (names.isEmpty())
            return tr("No row of this board's printed names needs a strip: each key there does what its name says, or nothing.");
        const QString where = SurfaceKeyLabels::placeLine(strips());
        return (where.isEmpty()
                    ? tr("A strip to stick over the names printed beside the keys, where the keys do other jobs here: %1. "
                         "Cut at the lines at each end; the ticks mark where one key ends. %2")
                          .arg(names.join(QStringLiteral(", ")))
                    : tr("A strip for each row of keys that do other jobs here than their names say. %1 "
                         "Cut at the lines at each end; the ticks mark where one key ends. %2").arg(where))
            .arg(loadLine());
    }
    if (tapeMm() > 0)
        return tr("One label a key on TZe tape. Use clear TZe tape on a pad or key that lights, so the light shows through.");
    switch (m_pages.isEmpty() ? 0 : m_pages.first().surface)
    {
        case SurfaceLayout::Frosted:
            return tr("These pads light up under a frosted cover. \u201c%1\u201d keeps the pad's colour round the label; \u201c%2\u201d lets the whole pad light through.")
                .arg(onTop, clear);
        case SurfaceLayout::Solid:
            return tr("These pads do not light up: \u201c%1\u201d, plain and dark on light.").arg(onTop);
        case SurfaceLayout::Keycap:
            return tr("These keys light up and their caps come off. \u201c%1\u201d on a clear cap, centred on the light; \u201c%2\u201d to hide a printed legend.")
                .arg(clear, cover);
        case SurfaceLayout::Prelabelled:
            return tr("These keys already carry the maker's label. \u201c%1\u201d where our job differs from it.").arg(cover);
        default:
            return QString();
    }
}

QList<SurfaceKeyLabels::Key> SurfaceKeyLabelsDialog::keys() const
{
    QList<SurfaceKeyLabels::Key> out;
    const int page = m_page->currentData().toInt();
    for (int i = 0; i < m_pages.size(); ++i)
    {
        if (page >= 0 && page != i)
            continue;
        const SurfaceKeyLabels::Page &pg = m_pages.at(i);
        /* On tape, a board that comes with its keys named gets a label only
           where the job is another, and none on a touch screen's keys. */
        if (tapeMm() > 0 && pg.surface == SurfaceLayout::Prelabelled)
        {
            for (const SurfaceKeyLabels::Key &k : pg.keys)
                if (!k.screen && SurfaceKeyLabels::needsLabel(k))
                    out << k;
        }
        else
            out << pg.keys;
    }
    return out;
}

QString SurfaceKeyLabelsDialog::sizeLine() const
{
    if (rowStrips())
    {
        const QList<SurfaceKeyLabels::Strip> st = strips();
        if (st.isEmpty())
            return QString();
        QStringList lengths;
        bool measured = true;
        for (const SurfaceKeyLabels::Strip &s : st)
        {
            lengths << tr("%1: %2 long").arg(s.name, MeasurementUnits::formatLength(s.lengthMm));
            measured = measured && s.measured;
        }
        QString line = tr("%n strip(s): %1, keys %2 apart, %3 high at %4 dpi.", "", int(st.size()))
                           .arg(lengths.join(QStringLiteral(", ")), MeasurementUnits::formatLength(st.first().pitchMm),
                                MeasurementUnits::formatLength(
                                    SurfaceKeyLabels::printableMm(SurfaceKeyLabels::tapeFor(st.first(), tapeMm()))))
                           .arg(SurfaceKeyLabels::kTapeDpi);
        if (!measured)
            line += QStringLiteral(" ") + tr("The spacing is the drawing's, not measured on the board: hold the first strip to the keys before printing the rest.");
        return line;
    }
    const QList<SurfaceKeyLabels::Key> k = keys();
    if (k.isEmpty() && tapeMm() > 0)
        return tr("No key of this board needs a label: each does what its name says, or nothing.");
    if (k.isEmpty() || k.first().mm.width() <= 0)
        return tr("This board's key sizes are not known.");
    QSizeF smallest = k.first().mm, largest = k.first().mm;
    for (const SurfaceKeyLabels::Key &key : k)
    {
        smallest = QSizeF(qMin(smallest.width(), key.mm.width()), qMin(smallest.height(), key.mm.height()));
        largest = QSizeF(qMax(largest.width(), key.mm.width()), qMax(largest.height(), key.mm.height()));
    }
    auto one = [](const QSizeF &s) {
        return tr("%1 × %2").arg(MeasurementUnits::formatLength(s.width()), MeasurementUnits::formatLength(s.height()));
    };
    QString line = tr("%1 keys, from %2 to %3 (check one with a rule).")
                       .arg(k.size()).arg(one(smallest), one(largest));
    if (tapeMm() > 0)
        line += QStringLiteral(" ") + tr("One label a key, %1 high, at %2 dpi.")
                    .arg(MeasurementUnits::formatLength(SurfaceKeyLabels::printableMm(tapeMm()))).arg(SurfaceKeyLabels::kTapeDpi);
    return line;
}

void SurfaceKeyLabelsDialog::update()
{
    m_sizes->setText(sizeLine());
    m_stockLine->setText(stockLine());
    m_stockLine->setVisible(!m_stockLine->text().isEmpty());
    const bool sheet = tapeMm() == 0;
    // Tape has no paper, ink or strips: they are not shown (not greyed) so nothing there is a dead end.
    for (QWidget *w : QList<QWidget *>{ m_paper, m_cover, m_strips, m_card, m_paperLabel, m_coverLabel })
        w->setVisible(sheet);
    m_tapeKind->setVisible(!sheet);
    m_tapeKindLabel->setVisible(!sheet);
    const QList<SurfaceKeyLabels::Key> k = keys();
    if (rowStrips())
    {
        const QList<SurfaceKeyLabels::Strip> st = strips();
        if (st.isEmpty())
            m_preview->clear();
        else
        {
            const QImage img = SurfaceKeyLabels::stripLabel(st.first(), tapeMm()).convertToFormat(QImage::Format_RGB32);
            m_preview->setPixmap(QPixmap::fromImage(img.width() > 560 ? img.scaledToWidth(560, Qt::SmoothTransformation) : img));
        }
    }
    else if (!k.isEmpty() && tapeMm() > 0)
    {
        // The first label with a job, as the tape would print it.
        SurfaceKeyLabels::Key sample = k.first();
        for (const SurfaceKeyLabels::Key &key : k)
            if (!key.text.isEmpty())
            {
                sample = key;
                break;
            }
        m_preview->setPixmap(QPixmap::fromImage(SurfaceKeyLabels::tapeLabel(sample, tapeMm()).convertToFormat(QImage::Format_RGB32)));
    }
    else if (sheet)
    {
        // The first page of the PDF, as it will print (the page's own sheet, or the first of every page).
        QList<SurfaceKeyLabels::Page> chosen;
        const int page = m_page->currentData().toInt();
        for (int i = 0; i < m_pages.size(); ++i)
            if (page < 0 || page == i)
                chosen << m_pages.at(i);
        QImage img = SurfaceKeyLabels::previewPage(m_title, chosen, options(), 0, 2.0);
        if (!img.isNull())
            m_preview->setPixmap(QPixmap::fromImage(img.scaledToHeight(qMin(img.height(), 220), Qt::SmoothTransformation)));
        else
            m_preview->clear();
    }
    else
    {
        m_preview->clear();
    }
}

bool SurfaceKeyLabelsDialog::savePdf(const QString &path, QString *error) const
{
    if (rowStrips())
    {
        // Each row on its own tape's page (a narrow gap's 9 mm after the 12 mm rows).
        const bool ok = SurfaceKeyLabels::writeStripPdf(path, strips(), tapeMm(), error);
        if (ok)
            notePrinted();
        return ok;
    }
    if (tapeMm() > 0)
        return SurfaceKeyLabels::writeTapePdf(path, keys(), tapeMm(), error);
    QList<SurfaceKeyLabels::Page> chosen;
    const int page = m_page->currentData().toInt();
    for (int i = 0; i < m_pages.size(); ++i)
        if (page < 0 || page == i)
            chosen << m_pages.at(i);
    return SurfaceKeyLabels::writeSheet(path, m_title, chosen, options(), error);
}

bool SurfaceKeyLabelsDialog::savePngs(const QString &dir, QStringList *made, QString *error) const
{
    const int mm = tapeMm() > 0 ? tapeMm() : 12;
    QString err;
    if (rowStrips())
    {
        const QList<SurfaceKeyLabels::Strip> st = strips();
        const QStringList files = SurfaceKeyLabels::writeStripPngs(dir, st, mm, &err);
        if (made != nullptr)
            *made = files;
        if (st.isEmpty() || files.size() != st.size())
        {
            if (error != nullptr)
                *error = st.isEmpty() ? tr("No row of this board's keys needs a strip.") : err;
            return false;
        }
        notePrinted();
        return true;
    }
    const QStringList files = SurfaceKeyLabels::writeTapePngs(dir, keys(), mm, &err);
    if (made != nullptr)
        *made = files;
    if (files.size() != keys().size())
    {
        if (error != nullptr)
            *error = err;
        return false;
    }
    return true;
}

void SurfaceKeyLabelsDialog::slotSavePdf()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Key Labels"),
                                                      QDir::home().absoluteFilePath(
                                                          QStringLiteral("%1-key-labels.pdf").arg(safeName(m_title))),
                                                      tr("PDF files (*.pdf)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!savePdf(path, &error))
        QMessageBox::warning(this, tr("Save Key Labels"), tr("Could not save %1:\n%2").arg(path, error));
}

void SurfaceKeyLabelsDialog::slotSavePngs()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Save Key Labels as Pictures"), QDir::homePath());
    if (dir.isEmpty())
        return;
    QString error;
    if (!savePngs(dir, nullptr, &error))
        QMessageBox::warning(this, tr("Save Key Labels"), tr("Could not save the pictures:\n%1").arg(error));
}

namespace
{
QList<QImage> stripPictures(const QList<SurfaceKeyLabels::Strip> &strips, int chosenMm)
{
    QList<QImage> out;
    for (const SurfaceKeyLabels::Strip &st : strips)
        out << SurfaceKeyLabels::stripLabel(st, chosenMm);
    return out;
}

/** "Load 9 mm TZe tape in the printer for SAVE to ENTER." */
QString loadText(const QPair<int, QList<SurfaceKeyLabels::Strip>> &group)
{
    QStringList rows;
    for (const SurfaceKeyLabels::Strip &st : group.second)
        rows << st.name;
    // units-ok: the tape's product size, as sold
    return SurfaceKeyLabelsDialog::tr("Load %1 mm TZe tape in the printer for %2.").arg(group.first)
        .arg(rows.join(QStringLiteral(", ")));
}
}

QList<QImage> SurfaceKeyLabelsDialog::tapePictures() const
{
    if (rowStrips())
        return stripPictures(strips(), tapeMm());
    QList<QImage> out;
    if (tapeMm() > 0)
    {
        for (const SurfaceKeyLabels::Key &k : keys())
            out << SurfaceKeyLabels::tapeLabel(k, tapeMm());
    }
    return out;
}

bool SurfaceKeyLabelsDialog::printStrips(QPrinter *printer, const QList<SurfaceKeyLabels::Strip> &strips, int mm,
                                         QString *error)
{
    return SurfaceKeyLabels::paintStrips(printer, strips, mm, error);
}

void SurfaceKeyLabelsDialog::pTouchStrips(const TapeGroups &groups, const QString &before)
{
    if (groups.isEmpty())
        return;
    const int mm = groups.first().first;
    const QList<SurfaceKeyLabels::Strip> rows = groups.first().second;
    QStringList lead;
    if (!before.isEmpty())
        lead << before;
    // More than one tape in this print: say which goes in now, and again if it fails.
    const bool swaps = groups.size() > 1 || !before.isEmpty();
    if (swaps)
        lead << loadText(groups.first());
    const QPointer<SurfaceKeyLabelsDialog> self(this);
    const QString profile = m_profile, mode = m_mode;
    const PTouchUi::Answer a = PTouchUi::print(
        this, stripPictures(rows, mm), mm, tr("Save PNGs…"), m_printStatus, lead.join(QLatin1Char('\n')),
        [self, groups, profile, mode, rows, swaps](bool ok, const QString &message) {
            // What came out is kept with the dialog closed too.
            if (ok)
                LabelStripOffer::notePrinted(profile, mode, rows);
            if (self.isNull() || !self->isVisible())
                return;
            if (ok)
                self->pTouchStrips(groups.mid(1), tr("Printed."));
            else if (swaps)
                self->pTouchStrips(groups, message);
        });
    if (a == PTouchUi::SaveInstead)
        slotSavePngs();
    else if (a == PTouchUi::SystemDialog)
        systemPrintStrips(groups);
}

void SurfaceKeyLabelsDialog::systemPrintStrips(const TapeGroups &groups)
{
    /* A print job a tape: the printer's tape is loaded by hand, so each
       width is asked for before its rows (12 mm, then 9 mm for a narrow gap). */
    QPrinter printer(QPrinter::HighResolution);
    for (int i = 0; i < groups.size(); ++i)
    {
        if (groups.size() > 1
            && QMessageBox::question(this, tr("Print Label Strips"), loadText(groups.at(i)),
                                     QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok)
            break;
        SurfaceKeyLabels::setUpStripPrinter(&printer, groups.at(i).second, groups.at(i).first);
        if (i == 0)
        {
            QPrintDialog dlg(&printer, this);
            dlg.setWindowTitle(tr("Print Key Labels"));
            if (dlg.exec() != QDialog::Accepted)
                return;
        }
        QString error;
        if (!printStrips(&printer, groups.at(i).second, groups.at(i).first, &error))
        {
            QMessageBox::warning(this, tr("Print Key Labels"), tr("Could not print the labels:\n%1").arg(error));
            break;
        }
        LabelStripOffer::notePrinted(m_profile, m_mode, groups.at(i).second);
    }
}

void SurfaceKeyLabelsDialog::slotPrint()
{
    const bool toPTouch = tapeMm() > 0 && PatchLabelsDialog::printsOverUsb();
    if (rowStrips())
    {
        const TapeGroups groups = SurfaceKeyLabels::byTape(strips(), tapeMm());
        if (toPTouch && !groups.isEmpty())
            pTouchStrips(groups);
        else
            systemPrintStrips(groups);
        return;
    }
    if (toPTouch)
    {
        const PTouchUi::Answer a = PTouchUi::print(this, tapePictures(), tapeMm(), tr("Save PNGs…"), m_printStatus);
        if (a == PTouchUi::SaveInstead)
            slotSavePngs();
        if (a != PTouchUi::SystemDialog)
            return;
    }
    QPrinter printer(QPrinter::HighResolution);
    if (tapeMm() > 0)
        SurfaceKeyLabels::setUpPrinter(&printer, keys(), tapeMm());
    else
    {
        printer.setPageSize(QPageSize(options().paper == SurfaceKeyLabels::Letter ? QPageSize::Letter : QPageSize::A4));
        printer.setPageMargins(QMarginsF(SurfaceKeyLabels::marginMm(), SurfaceKeyLabels::marginMm(),
                                         SurfaceKeyLabels::marginMm(), SurfaceKeyLabels::marginMm()),
                               QPageLayout::Millimeter);
    }
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("Print Key Labels"));
    if (dlg.exec() != QDialog::Accepted)
        return;
    QString error;
    bool ok = false;
    if (tapeMm() > 0)
    {
        ok = SurfaceKeyLabels::paintTape(&printer, keys(), tapeMm(), &error);
    }
    else
    {
        QList<SurfaceKeyLabels::Page> chosen;
        const int page = m_page->currentData().toInt();
        for (int i = 0; i < m_pages.size(); ++i)
            if (page < 0 || page == i)
                chosen << m_pages.at(i);
        ok = SurfaceKeyLabels::paintSheet(&printer, m_title, chosen, options(), &error);
    }
    if (!ok)
        QMessageBox::warning(this, tr("Print Key Labels"), tr("Could not print the labels:\n%1").arg(error));
}

/*****************************************************************************
 * The offer on first connect
 *****************************************************************************/

QString LabelStripOffer::settingKey(const QString &profile)
{
    return QStringLiteral("controlsurfaces/labelstrips/%1").arg(profile);
}

bool LabelStripOffer::due(const QString &profile)
{
    return QSettings().value(settingKey(profile)).toString().isEmpty();
}

QString LabelStripOffer::wordsKey(const QString &profile)
{
    return QStringLiteral("controlsurfaces/labelstripwords/%1").arg(profile);
}

QString LabelStripOffer::modeOf(Doc *doc, quint32 universe)
{
    ControlMap *cm = doc != nullptr ? doc->controlMap() : nullptr;
    BoardTransport *bt = cm != nullptr ? cm->transport() : nullptr;
    if (bt == nullptr || !bt->isBoard(universe))
        return QString();
    return QString::number(int(bt->mode(universe)));
}

void LabelStripOffer::notePrinted(const QString &profile, const QString &mode, const QList<SurfaceKeyLabels::Strip> &strips)
{
    if (profile.isEmpty() || strips.isEmpty())
        return;
    QSettings settings;
    QVariantMap kept = settings.value(wordsKey(profile)).toMap();
    const QHash<QString, QStringList> words = SurfaceKeyLabels::stripWords(strips);
    for (auto it = words.constBegin(); it != words.constEnd(); ++it)
    {
        QVariantMap row;
        row.insert(QStringLiteral("mode"), mode);
        row.insert(QStringLiteral("words"), it.value());
        kept.insert(it.key(), row);
    }
    settings.setValue(wordsKey(profile), kept);
    // Printed: the first-connect offer is answered.
    if (settings.value(settingKey(profile)).toString().isEmpty())
        settings.setValue(settingKey(profile), QStringLiteral("printed"));
}

QStringList LabelStripOffer::changes(const QString &profile, const QString &mode,
                                     const QList<SurfaceKeyLabels::Strip> &now, QStringList *rows)
{
    QStringList out;
    const QVariantMap kept = QSettings().value(wordsKey(profile)).toMap();
    if (kept.isEmpty())
        return out;     // printed before the words were kept: nothing to tell a change by
    auto split = [](const QString &w, QString *face) {
        const int eq = int(w.indexOf(QLatin1Char('=')));
        if (face != nullptr)
            *face = eq < 0 ? w : w.left(eq);
        return eq < 0 ? QString() : w.mid(eq + 1);
    };
    for (const SurfaceKeyLabels::Strip &st : now)
    {
        if (!kept.contains(st.name))
        {
            // A row that needs a strip now and had none printed (a key given a job since).
            out << tr("%1: needs a strip now").arg(st.name);
            if (rows != nullptr)
                *rows << st.name;
            continue;
        }
        const QVariantMap row = kept.value(st.name).toMap();
        if (row.value(QStringLiteral("mode")).toString() != mode)
            continue;       // read in another of the board's modes: its keys say other things there
        const QStringList was = row.value(QStringLiteral("words")).toStringList();
        QHash<QString, QString> wasByFace;
        for (const QString &w : was)
        {
            QString face;
            const QString text = split(w, &face);
            wasByFace.insert(face, text);
        }
        bool changed = false;
        QList<SurfaceKeyLabels::Key> all = st.keys;
        for (const SurfaceKeyLabels::Key &k : st.upper)
            if (!k.face.isEmpty())
                all << k;
        for (const SurfaceKeyLabels::Key &k : std::as_const(all))
        {
            const QString text = SurfaceKeyLabels::stripText(k);
            const QString before = wasByFace.value(k.face);
            if (text == before)
                continue;
            changed = true;
            if (before.isEmpty())
                out << tr("%1: %2, had nothing").arg(k.face, text);
            else if (text.isEmpty())
                out << tr("%1: no job now, was %2").arg(k.face, before);
            else
                out << tr("%1: %2, was %3").arg(k.face, text, before);
        }
        // The strip's ends moved (a key at an end given or losing a job).
        if (!changed && was.size() != all.size())
            changed = true;
        if (changed && rows != nullptr)
            *rows << st.name;
    }
    return out;
}

LabelStripOffer *LabelStripOffer::offer(Doc *doc, quint32 universe, const QString &profile, QWidget *parent)
{
    if (doc == nullptr || profile.isEmpty())
        return nullptr;
    // Don't Ask Again: never, a reprint included. Printed: only when a key's job changed since.
    const QString answered = QSettings().value(settingKey(profile)).toString();
    if (answered == QLatin1String("never"))
        return nullptr;
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
    if (!layout.isValid() || layout.labelStrips().isEmpty())
        return nullptr;
    // One window a board.
    if (parent != nullptr)
        for (LabelStripOffer *o : parent->findChildren<LabelStripOffer *>(QString(), Qt::FindDirectChildrenOnly))
            if (o->m_profile == profile && o->isVisible())
            {
                o->raise();
                return o;
            }
    LabelStripOffer *o = new LabelStripOffer(doc, universe, layout, parent);
    if (o->strips().isEmpty() || (!answered.isEmpty() && o->m_changedRows.isEmpty()))
    {
        delete o;
        return nullptr;
    }
    o->show();
    return o;
}

LabelStripOffer::LabelStripOffer(Doc *doc, quint32 universe, const SurfaceLayout &layout, QWidget *parent)
    : QDialog(parent)
    , m_profile(layout.profileName())
    , m_view(new SurfaceMapView(doc, universe, layout, this))
{
    setObjectName(QStringLiteral("labelStripOffer"));
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setModal(false);
    m_view->hide();
    const QString board = layout.shortName();
    setWindowTitle(tr("Print Label Strips"));
    QStringList rows;
    for (const SurfaceKeyLabels::Strip &st : strips())
        rows << st.name;
    const bool printed = !due(m_profile);
    if (printed)
        m_changed = changes(m_profile, modeOf(doc, universe), strips(), &m_changedRows);
    QVBoxLayout *v = new QVBoxLayout(this);
    QLabel *text = new QLabel(printed
                                  ? tr("Since the %1's label strips were printed, these keys do other jobs: %2. "
                                       "Print new strips for %3?")
                                        .arg(board, m_changed.join(QStringLiteral("; ")),
                                             m_changedRows.join(QStringLiteral(", ")))
                                  : tr("Some of the %1's keys do other jobs here than their printed names say (%2). "
                                       "Print label strips on TZe tape for them?")
                                        .arg(board, rows.join(QStringLiteral(", "))), this);
    text->setObjectName(QStringLiteral("labelStripOfferText"));
    text->setWordWrap(true);
    v->addWidget(text);
    QDialogButtonBox *buttons = new QDialogButtonBox(this);
    QPushButton *print = buttons->addButton(tr("Print Label Strips…"), QDialogButtonBox::AcceptRole);
    QPushButton *later = buttons->addButton(tr("Not Now"), QDialogButtonBox::RejectRole);
    QPushButton *never = buttons->addButton(tr("Don't Ask Again"), QDialogButtonBox::DestructiveRole);
    print->setObjectName(QStringLiteral("labelStripOfferPrint"));
    later->setObjectName(QStringLiteral("labelStripOfferNotNow"));
    never->setObjectName(QStringLiteral("labelStripOfferNever"));
    print->setAutoDefault(false);
    connect(print, &QPushButton::clicked, this, &LabelStripOffer::print);
    connect(later, &QPushButton::clicked, this, &LabelStripOffer::notNow);
    connect(never, &QPushButton::clicked, this, &LabelStripOffer::never);
    v->addWidget(buttons);
}

QList<SurfaceKeyLabels::Strip> LabelStripOffer::strips() const
{
    QList<SurfaceKeyLabels::Strip> out;
    for (const SurfaceKeyLabels::Strip &st : SurfaceKeyLabels::stripsOf(SurfaceKeyLabels::pages(m_view)))
        if (st.measured)
            out << st;
    return out;
}

void LabelStripOffer::print()
{
    m_answer = Print;
    QSettings().setValue(settingKey(m_profile), QStringLiteral("printed"));
    hide();
    SurfaceKeyLabelsDialog *dlg = new SurfaceKeyLabelsDialog(m_view, parentWidget());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setTapeMm(12);
    dlg->setRowStrips(true);
    // A reprint: only the rows whose keys changed.
    dlg->setOnlyRows(m_changedRows);
    // The dialog reads the board's map: it lives as long as the dialog does.
    m_view->setParent(dlg);
    dlg->open();
    close();
}

void LabelStripOffer::notNow()
{
    m_answer = NotNow;
    close();
}

void LabelStripOffer::never()
{
    m_answer = Never;
    QSettings().setValue(settingKey(m_profile), QStringLiteral("never"));
    close();
}
