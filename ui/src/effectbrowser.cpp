/*
  Q Light Controller Plus
  effectbrowser.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <QCollator>
#include <QStyledItemDelegate>
#include <QStandardItemModel>
#include <QListWidget>
#include <QVBoxLayout>
#include <QComboBox>
#include <QLineEdit>
#include <QSettings>
#include <QPainter>
#include <QPolygonF>
#include <QRadialGradient>
#include <QTabBar>
#include <QToolButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QTimer>
#include <QtMath>
#include <cmath>

#include "apputil.h"
#include "naturalcompare.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "effectbrowser.h"
#include <QCoreApplication>
#include "shrinkablebar.h"
#include "effectorigin.h"
#include "effectscript.h"
#include "doc.h"

#define SETTINGS_RECENT "lookeditor/recentEffects"

namespace
{
// The look editor's effect kinds (lookeditor.cpp): header, script, preset, WLED.
enum { KindHeader = 0, KindScript = 1, KindPreset = 2, KindWled = 3, KindShow = 4 };
const int KindRole = Qt::UserRole + 1;

// List item data.
const int EntryRole = Qt::UserRole + 10;    ///< index into m_entries
const int PathRole  = Qt::UserRole + 11;    ///< preview script path

const int kLights = 16;

/** A script's number, or 0: it may say undefined, or worse. */
double num(const QJSValue &v)
{
    const double d = v.toNumber();
    return std::isfinite(d) ? d : 0.0;
}
const int kStripW = 16 * 6;

/* A matrix effect is previewed on a pixel box, not a strip: fifteen by five,
   rows of RGB pixels and of white ones (RGB, W, RGB, W, RGB) as a Warmdance
   XL-450 is built -- so what its white setting does shows too. */
const int kBoxCols = 15;
const int kBoxRows = 5;
bool boxRowIsWhite(int row) { return row % 2 == 1; }
}

struct EffectBrowser::Run
{
    EffectScript script;
    QJSValue state;
    /** A spin (panSpin / tiltSpin): where each light has turned to,
     *  degrees, and the time it was last drawn. */
    QVector<QPointF> turned;
    double turnedAt = -1.0;
    /** The time it was last drawn, for one that eases by "_dt" (Catch). */
    double tickedAt = -1.0;
};

/** A row: the strip of lights running the effect, its name, what it does. */
class EffectRowDelegate final : public QStyledItemDelegate
{
public:
    EffectRowDelegate(EffectBrowser *browser) : QStyledItemDelegate(browser), m_browser(browser) {}

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &) const override
    {
        return QSize(200, opt.fontMetrics.height() * 2 + 10);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        QStyleOptionViewItem o(opt);
        initStyleOption(&o, index);
        o.text.clear();
        o.icon = QIcon();
        o.widget->style()->drawControl(QStyle::CE_ItemViewItem, &o, p, o.widget);

        const int entry = index.data(EntryRole).toInt();
        if (entry < 0 || entry >= m_browser->m_entries.size())
            return;
        const EffectBrowser::Entry &e = m_browser->m_entries.at(entry);
        p->save();
        const int indent = e.isPreset ? 18 : 0;
        const QRect r = opt.rect.adjusted(6 + indent, 4, -6, -4);

        // What it does, running now: a strip of lights; where heads point,
        // with their trails; or a row of beams.
        const QString path = index.data(PathRole).toString();
        const EffectBrowser::Preview pv = m_browser->m_frames.value(path);
        const int cell = kStripW / kLights;
        const QRect strip(r.left(), r.center().y() - cell / 2 - 1, kStripW, cell + 2);
        if (pv.kind == EffectBrowser::Preview::Matrix)
            paintMatrix(p, QRect(r.left(), r.top() + 1, kStripW, r.height() - 2), pv);
        else if (pv.kind == EffectBrowser::Preview::Position)
            paintPosition(p, QRect(r.left(), r.top() + 1, kStripW, r.height() - 2), pv,
                          m_browser->m_paths.value(path));
        else if (pv.kind == EffectBrowser::Preview::Passes)
            paintPasses(p, QRect(r.left(), r.top() + 1, kStripW, r.height() - 2), pv);
        else if (pv.kind == EffectBrowser::Preview::Gobo || pv.kind == EffectBrowser::Preview::Beam)
            paintBeams(p, QRect(r.left(), r.top() + 1, kStripW, r.height() - 2), pv);
        else
        {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(20, 20, 24));
            p->drawRoundedRect(strip.adjusted(-2, -2, 2, 2), 3, 3);
            for (int i = 0; i < kLights; ++i)
            {
                const QColor c = pv.lights.isEmpty() ? QColor(50, 50, 56) : pv.lights.value(i);
                p->setBrush(c);
                p->drawEllipse(QRectF(strip.left() + i * cell + 0.5, strip.top() + 1.5, cell - 1, cell - 1));
            }
        }

        // Its name, and what it does.
        const bool selected = opt.state & QStyle::State_Selected;
        QColor text = selected ? opt.palette.highlightedText().color() : opt.palette.text().color();
        if (!e.fit.fits)
            text.setAlpha(110);             // doesn't fit these fixtures (Show all)
        const int tx = strip.right() + 12;
        QFont bold = opt.font;
        bold.setBold(!e.isPreset);
        p->setFont(bold);
        p->setPen(text);
        const QRect nameRect(tx, r.top(), r.right() - tx, r.height() / 2);
        QString name = e.label;
        if (m_browser->m_search->text().trimmed().length() > 0 && !e.category.isEmpty())
            name += QStringLiteral("   ·  ") + e.category;
        /* Where it came from: nothing for a built-in, "mine" for one saved
           on this computer, the palette mark for the show's own. */
        int badgeW = 0;
        if (e.origin == EffectOrigin::Mine)
            badgeW = QFontMetrics(opt.font).horizontalAdvance(EffectOrigin::tr("mine")) + 10;
        else if (e.origin == EffectOrigin::ThisShow)
            badgeW = 16;
        const QFontMetrics bfm(bold);
        const QString shown = bfm.elidedText(name, Qt::ElideRight, qMax(20, nameRect.width() - badgeW - 6));
        p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
        if (badgeW > 0)
        {
            const int bx = nameRect.left() + bfm.horizontalAdvance(shown) + 6;
            if (e.origin == EffectOrigin::Mine)
            {
                QFont tiny = opt.font;
                tiny.setPointSizeF(qMax(7.0, tiny.pointSizeF() - 2.0));
                p->setFont(tiny);
                const QRect pill(bx, nameRect.center().y() - QFontMetrics(tiny).height() / 2 - 1,
                                 badgeW - 2, QFontMetrics(tiny).height() + 2);
                QColor fill = opt.palette.highlight().color();
                fill.setAlpha(selected ? 90 : 60);
                p->setPen(Qt::NoPen);
                p->setBrush(fill);
                p->drawRoundedRect(pill, 4, 4);
                p->setPen(text);
                p->drawText(pill, Qt::AlignCenter, EffectOrigin::tr("mine"));
            }
            else
            {
                const QRect mark(bx, nameRect.center().y() - 6, 13, 13);
                QIcon(EffectOrigin::paletteMark()).paint(p, mark);
            }
        }
        QFont tiny = opt.font;
        tiny.setPointSizeF(qMax(8.0, tiny.pointSizeF() - 1.0));
        p->setFont(tiny);
        QColor dim = text;
        dim.setAlpha(150);
        p->setPen(dim);
        const QRect descRect(tx, r.top() + r.height() / 2, r.right() - tx, r.height() / 2);
        // Made from another effect: the grey line says which (hover: how).
        const QString line = e.basedOn.isEmpty() ? e.description : e.basedOn;
        p->drawText(descRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(tiny).elidedText(line, Qt::ElideRight, descRect.width()));
        p->restore();
    }

private:
    /* Lights hung and lights on the floor, and the beam one of them has on
       another (Bounce). */
    static void paintPasses(QPainter *p, const QRect &box, const EffectBrowser::Preview &pv)
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(20, 20, 24));
        p->drawRoundedRect(box.adjusted(-2, 0, 2, 0), 3, 3);
        auto on = [&box](const QPointF &at) {
            return QPointF(box.left() + 3 + at.x() * (box.width() - 6), box.top() + 4 + at.y() * (box.height() - 8));
        };
        p->setBrush(QColor(70, 70, 78));
        for (const QPointF &at : pv.spots)
            p->drawEllipse(on(at), 1.5, 1.5);
        for (const QPair<QLineF, double> &b : pv.passes)
        {
            QColor c(255, 235, 200);
            c.setAlphaF(float(qBound(0.0, b.second, 1.0)));
            p->setPen(QPen(c, 2.0, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(on(b.first.p1()), on(b.first.p2()));
        }
        p->restore();
    }

    /* A matrix effect's box: each pixel a square, the white rows' unlit
       pixels a shade warmer than the RGB rows', so the rows read. */
    static void paintMatrix(QPainter *p, const QRect &box, const EffectBrowser::Preview &pv)
    {
        if (pv.cols <= 0 || pv.rows <= 0)
            return;
        const int cell = qMax(2, qMin(box.width() / pv.cols, box.height() / pv.rows));
        const QRect grid(box.left() + (box.width() - cell * pv.cols) / 2,
                         box.top() + (box.height() - cell * pv.rows) / 2,
                         cell * pv.cols, cell * pv.rows);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(20, 20, 24));
        p->drawRoundedRect(grid.adjusted(-2, -2, 2, 2), 3, 3);
        for (int y = 0; y < pv.rows; ++y)
            for (int x = 0; x < pv.cols; ++x)
            {
                QColor c = pv.lights.value(y * pv.cols + x, QColor(30, 30, 34));
                if (c == QColor(30, 30, 34) && boxRowIsWhite(y))
                    c = QColor(38, 36, 34);
                p->setBrush(c);
                p->drawRect(QRectF(grid.left() + x * cell + 0.5, grid.top() + y * cell + 0.5,
                                   cell - 1, cell - 1));
            }
    }

    /* The shape the effect draws (four heads' paths over a few seconds,
       faint), every head where it is now, and those four bright on top --
       a circle reads as a circle, and the spread as heads along it. */
    static void paintPosition(QPainter *p, const QRect &box, const EffectBrowser::Preview &pv,
                              const QVector<QVector<QPointF> > &paths)
    {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(20, 20, 24));
        p->drawRoundedRect(box, 3, 3);
        p->setPen(QPen(QColor(44, 44, 52), 1, Qt::DotLine));
        p->drawLine(box.center().x(), box.top() + 2, box.center().x(), box.bottom() - 2);
        p->drawLine(box.left() + 2, box.center().y(), box.right() - 2, box.center().y());
        p->setRenderHint(QPainter::Antialiasing, true);
        const QRectF in = QRectF(box).adjusted(5, 4, -5, -4);
        static const QColor tints[4] = { QColor(255, 210, 90), QColor(110, 200, 255),
                                         QColor(255, 120, 170), QColor(140, 240, 140) };
        static const int tracked[4] = { 0, 5, 10, 15 };
        const int n = pv.spots.size();

        /* Zoomed to the movement -- a small orbit in 540 degrees of pan would
           be a speck -- one scale both ways, so a circle stays a circle, and
           never closer than a twentieth of the range. */
        QRectF seen;
        auto take = [&seen](const QPointF &q) {
            const QRectF pt(q, QSizeF(1e-6, 1e-6));
            seen = seen.isNull() ? pt : seen.united(pt);
        };
        if (!paths.isEmpty())
        {
            foreach (const QPointF &q, paths.at(0))
                take(q);
        }
        foreach (const QPointF &q, pv.spots)
            take(q);
        const double span = qMax(0.05, qMax(seen.width() / in.width() * in.height(), seen.height()));
        const double scale = in.height() / span;
        const QPointF mid = seen.isNull() ? QPointF(0.5, 0.5) : seen.center();
        auto at = [&](const QPointF &q) {
            return QPointF(in.center().x() + (q.x() - mid.x()) * scale,
                           in.center().y() + (q.y() - mid.y()) * scale);
        };

        // One head's path is the shape (the others run it at their own
        // moment): four of them drawn over each other only scribble.
        if (!paths.isEmpty())
        {
            p->setPen(QPen(QColor(200, 200, 215, 110), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPolygonF line;
            foreach (const QPointF &q, paths.at(0))
                line << at(q);
            p->drawPolyline(line);
        }
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(170, 170, 185, 120));
        for (int h = 0; h < n; ++h)
            p->drawEllipse(at(pv.spots.at(h)), 1.3, 1.3);
        for (int k = 0; k < 4; ++k)
        {
            if (tracked[k] >= n)
                continue;
            p->setBrush(tints[k]);
            p->drawEllipse(at(pv.spots.at(tracked[k])), 2.6, 2.6);
        }
        p->setRenderHint(QPainter::Antialiasing, false);
    }

    /* Eight beams seen end-on: their size (iris, zoom), or which gobo slot
       (its pattern). */
    static void paintBeams(QPainter *p, const QRect &box, const EffectBrowser::Preview &pv)
    {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(20, 20, 24));
        p->drawRoundedRect(box, 3, 3);
        p->setRenderHint(QPainter::Antialiasing, true);
        const int n = qMin(8, pv.beams.size());
        if (n == 0)
            return;
        const double w = double(box.width() - 4) / n;
        const double rMax = qMin(w, double(box.height())) / 2.0 - 1.5;
        for (int i = 0; i < n; ++i)
        {
            const int src = pv.beams.size() <= 8 ? i : i * pv.beams.size() / n;
            const QPointF c(box.left() + 2 + w * (i + 0.5), box.center().y() + 0.5);
            if (pv.kind == EffectBrowser::Preview::Beam)
            {
                const double rr = 1.5 + qBound(0.0, pv.beams.at(src), 1.0) * (rMax - 1.5);
                QRadialGradient g(c, rr);
                g.setColorAt(0.0, QColor(255, 250, 235));
                g.setColorAt(1.0, QColor(255, 240, 210, 60));
                p->setBrush(g);
                p->drawEllipse(c, rr, rr);
                continue;
            }
            // A gobo: the slot's pattern, so a chase reads as patterns moving.
            p->setBrush(QColor(255, 248, 230));
            p->drawEllipse(c, rMax, rMax);
            p->setBrush(QColor(20, 20, 24));
            const int slot = qMax(0, int(std::lround(pv.beams.at(src))));
            const int spokes = 2 + slot % 5;
            for (int k = 0; k < spokes; ++k)
            {
                const double a = (2.0 * M_PI * k) / spokes + slot * 0.4;
                const QPointF d(std::cos(a) * rMax * 0.55, std::sin(a) * rMax * 0.55);
                p->drawEllipse(c + d, rMax * 0.28, rMax * 0.28);
            }
        }
        p->setRenderHint(QPainter::Antialiasing, false);
    }

    EffectBrowser *m_browser;
};

/* What a person is after, by the words they use (UX eval F7): the chips
   above the list, and the words the search treats as the same thing. A
   query that is one of a group's words (or the start of one, three letters
   or more) finds every effect whose name, line or generator has any of its
   words -- "breathe" finds the pulses, "circle" finds Orbit and Stage Shape,
   "sky" finds the sun, the moon and the aurora. */
struct IntentDef
{
    const char *name;
    const char *use;
    QStringList words;
};

static const QList<IntentDef> &intents()
{
    static const QList<IntentDef> all = {
        { QT_TRANSLATE_NOOP("EffectBrowser", "Fire"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: flames, embers, a burning set"),
          { "fire", "flame", "flames", "ember", "embers", "blaze", "fireworks", "firelight" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Candle"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: a candle or lantern that flickers"),
          { "candle", "candles", "flicker", "lantern", "taper" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Breathe"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: a slow swell and fade, ambient or standby"),
          { "breathe", "breath", "breathing", "pulse", "glow", "swell", "standby", "ambient" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Chase"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: a light that runs along the fixtures"),
          { "chase", "chaser", "runner", "follow the leader", "wave" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Strobe"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: hard flashes"),
          { "strobe", "flash", "flashes", "blink", "stagger" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Circle"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: beams trace a circle or a shape on stage"),
          { "circle", "circles", "orbit", "stage shape" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Sweep"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: a beam or colour wipes across the stage"),
          { "sweep", "wipe", "meteor", "wand", "scan" } },
        { QT_TRANSLATE_NOOP("EffectBrowser", "Sky"), QT_TRANSLATE_NOOP("EffectBrowser", "Use when: the sun, the moon, a sunset, clouds, the aurora"),
          { "sky", "sun", "sunset", "sunrise", "moon", "aurora", "cloud", "clouds", "dawn", "dusk", "twinkle", "stars" } },
    };
    return all;
}

/** Whether any of @a words starts a word in @a text. */
static bool hasWord(const QString &text, const QStringList &words)
{
    for (const QString &w : words)
    {
        int at = 0;
        while ((at = text.indexOf(w, at, Qt::CaseInsensitive)) >= 0)
        {
            if (at == 0 || !text.at(at - 1).isLetterOrNumber())
                return true;
            ++at;
        }
    }
    return false;
}

/** The words that mean what @a query means: its intent group's, else none. */
static QStringList synonymsOf(const QString &query)
{
    const QString q = query.trimmed().toLower();
    if (q.isEmpty())
        return QStringList();
    QStringList out;
    for (const IntentDef &d : intents())
    {
        bool hit = q == QString::fromUtf8(d.name).toLower();
        for (const QString &w : d.words)
            hit = hit || w == q || (q.length() >= 3 && w.startsWith(q));
        if (hit)
            out << d.words;
    }
    return out;
}

QString EffectBrowser::Entry::key() const
{
    return QString::number(kind) + QLatin1Char(':') + name;
}

EffectBrowser::EffectBrowser(Doc *doc, QComboBox *source, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_source(source)
{
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search effects…"));
    m_search->setClearButtonEnabled(true);
    v->addWidget(m_search);

    // Intent chips (Fire, Candle, Breathe...): one click filters the list to
    // what is meant, whatever the tab; click it again to let go.
    {
        QWidget *chipRow = new QWidget(this);
        chipRow->setObjectName(QStringLiteral("effectIntentRow"));
        QHBoxLayout *chips = new QHBoxLayout(chipRow);
        chips->setContentsMargins(0, 0, 0, 0);
        chips->setSpacing(2);
        for (const IntentDef &d : intents())
        {
            QToolButton *b = new QToolButton(chipRow);
            b->setObjectName(QStringLiteral("effectIntent") + QString::fromUtf8(d.name));
            b->setText(QCoreApplication::translate("EffectBrowser", d.name));
            b->setToolTip(QCoreApplication::translate("EffectBrowser", d.use));
            b->setCheckable(true);
            b->setAutoRaise(true);
            connect(b, &QToolButton::clicked, this, [this, b](bool on) {
                for (QToolButton *o : m_intentChips)
                    if (o != b)
                        o->setChecked(false);
                m_intent = on ? b->property("intent").toString() : QString();
                refill();
            });
            b->setProperty("intent", QString::fromUtf8(d.name));
            m_intentChips << b;
            chips->addWidget(b);
        }
        chips->addStretch(1);
        v->addWidget(new ShrinkableBar(chipRow, this));
    }

    /* Where effects came from: the ones that come with qlcconsole, the ones
       saved on this computer, the show's own. The row is a ShrinkableBar:
       the browser sits in the Workbench's editor pane beside the effect's
       settings now (board Q263), so it must take a narrow column without
       cutting "Show All Effects" in half (UX-36). */
    QWidget *originRow = new QWidget(this);
    QHBoxLayout *origins = new QHBoxLayout(originRow);
    origins->setContentsMargins(0, 0, 0, 0);
    origins->setSpacing(2);
    const QStringList names = { tr("Built-in"), tr("Mine"), tr("This show") };
    const QStringList tips = {
        tr("The effects that come with qlcconsole"),
        tr("Effects saved on this computer with Save to My Effects…: in any show"),
        tr("This show's effect palettes (Save in This Show…): picking one copies it into the look") };
    const char *objs[] = { "effectOriginBuiltIn", "effectOriginMine", "effectOriginShow" };
    for (int i = 0; i < 3; ++i)
    {
        QToolButton *b = new QToolButton(this);
        b->setObjectName(QLatin1String(objs[i]));
        b->setText(names.at(i));
        b->setToolTip(tips.at(i));
        b->setCheckable(true);
        b->setAutoRaise(true);
        connect(b, &QToolButton::toggled, this, [this]() { refill(); });
        m_origin[i] = b;
        origins->addWidget(b);
    }
    origins->addStretch(1);
    m_showAll = new QToolButton(this);
    m_showAll->setObjectName(QStringLiteral("effectShowAll"));
    m_showAll->setText(tr("Show All Effects"));
    m_showAll->setToolTip(tr("The list holds the effects that fit this look's fixtures. "
                             "Show the others too, greyed, with why they don't fit."));
    m_showAll->setCheckable(true);
    m_showAll->setAutoRaise(true);
    m_showAll->setVisible(false);           // until there are fixtures to fit
    connect(m_showAll, &QToolButton::toggled, this, [this]() { reload(); });
    // Its own line (UX-34): beside the three origins it was cut at a narrow column.
    v->addWidget(new ShrinkableBar(originRow, this));
    QWidget *allRow = new QWidget(this);
    QHBoxLayout *allLay = new QHBoxLayout(allRow);
    allLay->setContentsMargins(0, 0, 0, 0);
    allLay->addWidget(m_showAll);
    allLay->addStretch(1);
    v->addWidget(allRow);
    allRow->setVisible(false);

    m_tabs = new QTabBar(this);
    m_tabs->setExpanding(false);
    m_tabs->setDrawBase(false);
    // Whole names ("Position", not "Positi…"): scroll arrows if they don't fit.
    m_tabs->setElideMode(Qt::ElideNone);
    m_tabs->setUsesScrollButtons(true);
    // Close-set tabs (UX-36): more of them fit a narrow column before it scrolls.
    m_tabs->setStyleSheet(QStringLiteral("QTabBar::tab { padding: 4px 6px; }"));
    v->addWidget(m_tabs);
    AppUtil::centreTabStrip(v, m_tabs);

    m_list = new QListWidget(this);
    m_list->setItemDelegate(new EffectRowDelegate(this));
    m_list->setUniformItemSizes(false);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    /* No floor of its own: the origins row above it grows by a scroll bar's
       height when it has to scroll (ShrinkableBar), and a list that insists
       on a height is then clipped instead of simply being shorter. Its
       sizeHint still asks for a comfortable list wherever there is room. */
    m_list->setMinimumHeight(0);
    v->addWidget(m_list, 1);

    m_fitNote = new QLabel(this);
    m_fitNote->setObjectName(QStringLiteral("effectFitNote"));
    m_fitNote->setWordWrap(true);
    m_fitNote->setVisible(false);
    v->addWidget(m_fitNote);

    m_previewColours << QColor(255, 40, 40) << QColor(40, 80, 255) << QColor(255, 255, 255);
    m_clock.start();
    m_previewTimer = new QTimer(this);
    m_previewTimer->setInterval(80);
    connect(m_previewTimer, &QTimer::timeout, this, &EffectBrowser::tickPreviews);

    connect(m_search, &QLineEdit::textChanged, this, [this]() { refill(); });
    connect(m_tabs, &QTabBar::currentChanged, this, [this]() {
        if (!m_filling)
            refill();
    });
    connect(m_list, &QListWidget::itemClicked, this, &EffectBrowser::pick);
    connect(m_list, &QListWidget::itemActivated, this, &EffectBrowser::pick);
    // Moving the current row picks it (arrow keys). A refill moves it too,
    // but pick() ignores those (m_filling); re-picking what is already
    // picked changes nothing.
    // Not a row made current from none: the list does that by itself when
    // it takes the focus, and picked its first row -- whatever the search
    // still showed from last time ("a new effect palette starts with that
    // effect's name"). A click or Return picks it all the same.
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *now, QListWidgetItem *before) {
        if (m_pickWhileBrowsing && before != nullptr)
            pick(now);
    });
    // The combo changed by other means (the Browse dialog, a look loading).
    connect(m_source, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_filling)
            return;
        for (int i = 0; i < m_list->count(); ++i)
        {
            const int e = m_list->item(i)->data(EntryRole).toInt();
            if (e >= 0 && e < m_entries.size() && m_entries.at(e).comboIndex == m_source->currentIndex())
            {
                m_list->setCurrentRow(i);
                updateFitNote();
                return;
            }
        }
        m_list->clearSelection();
        updateFitNote();
    });

    reload();
}

EffectBrowser::~EffectBrowser()
{
}

QStringList EffectBrowser::recent()
{
    return QSettings().value(SETTINGS_RECENT).toStringList();
}

void EffectBrowser::setPreviewColours(const QList<QColor> &colours)
{
    m_previewColours = colours;
    if (m_previewColours.isEmpty())
        m_previewColours << QColor(255, 40, 40) << QColor(40, 80, 255) << QColor(255, 255, 255);
}

QStringList EffectBrowser::tabNames() const
{
    QStringList out;
    for (int i = 0; i < m_tabs->count(); ++i)
        out << m_tabs->tabData(i).toString();
    return out;
}

void EffectBrowser::reload()
{
    m_entries.clear();
    m_hasTests = false;
    EffectScriptCache *cache = (m_doc != nullptr && m_doc->effectScriptRunner() != nullptr)
                                   ? m_doc->effectScriptRunner()->cache() : nullptr;
    QString category;
    QString lastScriptPath;
    QString lastScriptLabel;
    QStringList categories;
    for (int i = 0; i < m_source->count(); ++i)
    {
        const int kind = m_source->itemData(i, KindRole).toInt();
        const QString name = m_source->itemData(i).toString();
        if (kind == KindHeader)
        {
            category = m_source->itemText(i).trimmed();
            categories << category;
            continue;
        }
        if (name.isEmpty())
            continue;                       // "(none)"
        Entry e;
        e.comboIndex = i;
        e.kind = kind;
        e.name = name;
        e.label = name;
        e.category = category;
        e.description = m_source->itemData(i, Qt::ToolTipRole).toString();
        e.isPreset = (kind == KindPreset || kind == KindShow);
        e.origin = m_source->itemData(i, EffectOrigin::OriginRole).toInt();
        e.basedOn = m_source->itemData(i, EffectOrigin::BasedOnRole).toString();
        e.diffTip = m_source->itemData(i, EffectOrigin::DiffTipRole).toString();
        if (kind == KindShow)
            e.label = m_source->itemText(i).remove(QStringLiteral("◆")).trimmed();
        if (cache != nullptr)
        {
            if (kind == KindScript)
                e.scriptPath = lastScriptPath = cache->scriptPath(name);
            else if (kind == KindPreset || kind == KindShow)
                e.scriptPath = lastScriptPath;      // its generator, the row above
            else if (kind == KindWled)
            {
                e.scriptPath = cache->scriptPathForWled(name);
                if (e.scriptPath.isEmpty())
                    e.description = tr("Runs on WLED fixtures (no preview yet)");
                else if (e.description.isEmpty())
                    e.description = tr("Runs on WLED fixtures; others run its port");
            }
        }
        if (kind == KindScript && e.description.isEmpty() && cache != nullptr)
            e.description = cache->scriptMeta(name).description;
        if (kind == KindScript)
            lastScriptLabel = e.label;
        if (m_targets.known())
        {
            // A preset or show effect runs through its generator, the script above.
            EffectFit::Need need;
            if (kind == KindWled)
                need = EffectFit::wledNeed();
            else if (cache != nullptr)
            {
                const QString gen = (kind == KindScript || kind == KindPreset || kind == KindShow)
                                        ? e.scriptPath : QString();
                const QString genName = kind == KindScript ? name : lastScriptLabel;
                {
                    const EffectScriptCache::ScriptMeta m = cache->scriptMeta(genName);
                    need = EffectFit::scriptNeed(m.fixtureTypes, gen, m.wled);
                }
            }
            e.fit = EffectFit::fit(need, m_targets);
        }
        /* A test effect (Grid Probe, Step Test Pattern) checks a rig: it is
           listed, greyed with why, only with Show All Effects, so it is not
           picked for a show by mistake (bench 12-22). */
        if (cache != nullptr && (kind == KindScript || e.isPreset)
            && EffectScriptCache::isTestEffect(cache->scriptMeta(kind == KindScript ? name : lastScriptLabel)))
        {
            e.fit.fits = false;
            e.fit.why = tr("A test effect for checking the rig, not for a show: "
                           "listed with Show All Effects");
            m_hasTests = true;
        }
        if (e.isPreset)
            e.generator = lastScriptLabel;
        e.sortName = e.isPreset ? lastScriptLabel + QChar(1) + e.label : e.label;
        m_entries << e;
    }

    // Show All Effects is how to reach the test effects, fixtures or none.
    m_showAll->setVisible(m_targets.known() || m_hasTests);
    m_showAll->parentWidget()->setVisible(m_targets.known() || m_hasTests);

    m_filling = true;
    const QString was = m_tabs->currentIndex() >= 0 ? m_tabs->tabData(m_tabs->currentIndex()).toString() : QString();
    while (m_tabs->count() > 0)
        m_tabs->removeTab(0);
    /* The name itself is the tab's data: what a tab shows has its & doubled
       ("Sound & MIDI" read "Sound _MIDI", the & taken for a shortcut). */
    auto addTab = [this](const QString &name) {
        m_tabs->setTabData(m_tabs->addTab(QString(name).replace(QLatin1Char('&'), QStringLiteral("&&"))), name);
    };
    addTab(tr("Recent"));
    foreach (const QString &c, categories)
    {
        bool any = false;                   // a tab with nothing left to pick goes
        for (const Entry &e : m_entries)
            any = any || (e.category == c && listed(e));
        if (any)
            addTab(c);
        else
            categories.removeAll(c);
    }

    // Open on the tab of what the look has now; else where it was; else the first.
    int open = -1;
    for (const Entry &e : m_entries)
        if (e.comboIndex == m_source->currentIndex() && listed(e))
            open = categories.indexOf(e.category) + 1;
    if (open <= 0)
        open = qMax(0, tabNames().indexOf(was));
    if (open == 0 && recent().isEmpty() && m_tabs->count() > 1)
        open = 1;
    m_tabs->setCurrentIndex(open);
    m_filling = false;
    refill();
}

void EffectBrowser::setTargets(const EffectFit::Targets &targets)
{
    m_targets = targets;
    m_showAll->setVisible(m_targets.known());
    m_showAll->parentWidget()->setVisible(m_targets.known());
    reload();
}

bool EffectBrowser::listed(const Entry &e) const
{
    return e.fit.fits || (m_showAll != nullptr && m_showAll->isChecked())
           || e.comboIndex == m_source->currentIndex();
}

void EffectBrowser::updateFitNote()
{
    QString note;
    if (m_targets.known())
        for (const Entry &e : m_entries)
            if (e.comboIndex == m_source->currentIndex())
            {
                note = e.fit.why;
                break;
            }
    m_fitNote->setText(note);
    m_fitNote->setVisible(!note.isEmpty());
}

void EffectBrowser::refill()
{
    m_filling = true;
    m_list->clear();
    const QString q = m_search->text().trimmed();
    const QString tab = m_tabs->currentIndex() >= 0 ? m_tabs->tabData(m_tabs->currentIndex()).toString() : QString();
    const bool recentTab = (m_tabs->currentIndex() == 0);

    // Where it came from: none checked is all of them.
    bool originOn[3] = { false, false, false };
    bool byOrigin = false;
    for (int k = 0; k < 3; ++k)
    {
        originOn[k] = m_origin[k] != nullptr && m_origin[k]->isChecked();
        byOrigin = byOrigin || originOn[k];
    }
    auto originOk = [&](const Entry &e) { return !byOrigin || originOn[qBound(0, e.origin, 2)]; };

    QList<int> shown;
    const QStringList like = synonymsOf(q);
    QStringList wanted;                     // the chip's words
    if (!m_intent.isEmpty())
        wanted = synonymsOf(m_intent);
    if (!q.isEmpty() || byOrigin || !wanted.isEmpty())
    {
        // Searching (or a where-from or intent filter) looks everywhere,
        // whatever tab is open.
        for (int i = 0; i < m_entries.size(); ++i)
        {
            const Entry &e = m_entries.at(i);
            if (!originOk(e) || !listed(e))
                continue;
            // What it is called and says; a preset also by its generator.
            const QString text = e.label + QLatin1Char(' ') + e.description + QLatin1Char(' ') + e.category
                                 + QLatin1Char(' ') + e.basedOn + QLatin1Char(' ') + e.generator;
            if (!wanted.isEmpty() && !hasWord(text, wanted))
                continue;
            if (q.isEmpty() || text.contains(q, Qt::CaseInsensitive) || hasWord(text, like))
                shown << i;
        }
    }
    else if (recentTab)
    {
        foreach (const QString &key, recent())
            for (int i = 0; i < m_entries.size(); ++i)
                if (m_entries.at(i).key() == key && listed(m_entries.at(i)))
                {
                    shown << i;
                    break;
                }
    }
    else
    {
        for (int i = 0; i < m_entries.size(); ++i)
            if (m_entries.at(i).category == tab && listed(m_entries.at(i)))
                shown << i;
    }

    /* A to Z ("can we put the sets in alpha order?"), numbers as numbers --
       Pulse 2 before Pulse 10 -- and a preset right under its effect. Recent
       stays in the order it was used. */
    if (!recentTab || !q.isEmpty() || byOrigin || !wanted.isEmpty())
    {
        std::stable_sort(shown.begin(), shown.end(), [this](int a, int b) {
            return naturalCompare(m_entries.at(a).sortName, m_entries.at(b).sortName) < 0;
        });
    }

    foreach (int i, shown)
    {
        const Entry &e = m_entries.at(i);
        QListWidgetItem *item = new QListWidgetItem(e.label, m_list);
        item->setData(EntryRole, i);
        item->setData(PathRole, e.scriptPath);
        QString tip = e.diffTip.isEmpty() ? e.description
                                          : e.description.isEmpty() ? e.diffTip
                                                                    : e.description + QStringLiteral("\n\n") + e.diffTip;
        if (!e.fit.why.isEmpty())
            tip = tip.isEmpty() ? e.fit.why : e.fit.why + QStringLiteral("\n\n") + tip;
        item->setToolTip(tip);
        if (e.comboIndex == m_source->currentIndex())
            m_list->setCurrentItem(item);
    }
    m_filling = false;
    updateFitNote();
    tickPreviews();
}

void EffectBrowser::pick(QListWidgetItem *item)
{
    if (item == nullptr || m_filling)
        return;
    const int i = item->data(EntryRole).toInt();
    if (i < 0 || i >= m_entries.size())
        return;
    const Entry &e = m_entries.at(i);

    QStringList r = recent();
    r.removeAll(e.key());
    r.prepend(e.key());
    while (r.size() > 12)
        r.removeLast();
    QSettings().setValue(SETTINGS_RECENT, r);

    if (m_source->currentIndex() != e.comboIndex)
        m_source->setCurrentIndex(e.comboIndex);
}

void EffectBrowser::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_previewTimer->start();
}

void EffectBrowser::hideEvent(QHideEvent *e)
{
    m_previewTimer->stop();
    QWidget::hideEvent(e);
}

void EffectBrowser::tickPreviews()
{
    // Only what can be seen: a scrolled-off preview costs a script run for
    // nothing.
    const QRect view = m_list->viewport()->rect();
    QSet<QString> done;
    for (int i = 0; i < m_list->count(); ++i)
    {
        QListWidgetItem *item = m_list->item(i);
        if (!m_list->visualItemRect(item).intersects(view))
            continue;
        const QString path = item->data(PathRole).toString();
        if (path.isEmpty() || done.contains(path))
            continue;
        done.insert(path);
        const Preview pv = previewFrame(path);
        m_frames.insert(path, pv);
        if (pv.kind == Preview::Position && !m_paths.contains(path))
            m_paths.insert(path, samplePaths(path));       // once: the shape it draws
    }
    // A cache of runs, not of every script ever scrolled past.
    if (m_runs.size() > 48)
    {
        for (auto it = m_runs.begin(); it != m_runs.end(); )
            it = done.contains(it.key()) ? std::next(it) : m_runs.erase(it);
    }
    m_list->viewport()->update();
}

EffectBrowser::Preview EffectBrowser::previewFrame(const QString &path)
{
    QSharedPointer<Run> run = m_runs.value(path);
    if (!m_runs.contains(path))
    {
        run.reset(new Run);
        if (run->script.load(path))
            run->state = run->script.newState();
        else
            run.clear();
        m_runs.insert(path, run);       // a broken one is not retried every frame
    }
    if (run.isNull())
        return Preview();
    Preview pv = previewWith(run.data(), m_clock.elapsed() / 1000.0, m_steered.contains(path));
    if (pv.kind == Preview::Lights && pv.lights.isEmpty())
    {
        m_runs.insert(path, QSharedPointer<Run>());     // it gave nothing usable
        return pv;
    }
    /* Nothing at all with the joystick held still, and it takes one: a
       follow-spot, waiting to be steered. Steer it. */
    bool dark = pv.kind == Preview::Lights;
    foreach (const QColor &c, pv.lights)
        dark = dark && c == QColor(30, 30, 34);
    if (dark && !m_steered.contains(path))
    {
        bool joystick = false;
        for (const EffectScript::InputDef &d : run->script.inputDefs())
            joystick = joystick || d.name == QLatin1String("x");
        if (joystick)
        {
            m_steered.insert(path);
            pv = previewWith(run.data(), m_clock.elapsed() / 1000.0, true);
        }
    }
    return pv;
}

QVector<QVector<QPointF> > EffectBrowser::samplePaths(const QString &path)
{
    /* Where four heads go over the next eight seconds, from a run of its
       own (the live one keeps its state): the shape the effect draws. */
    static const int tracked[4] = { 0, 5, 10, 15 };
    auto sample = [&](bool steer) {
        QVector<QVector<QPointF> > paths(4);
        Run run;
        if (!run.script.load(path))
            return QVector<QVector<QPointF> >();
        run.state = run.script.newState();
        for (int k = 0; k <= 160; ++k)
        {
            const Preview pv = previewWith(&run, k * 0.05, steer);
            if (pv.kind != Preview::Position)
                return QVector<QVector<QPointF> >();
            for (int h = 0; h < 4; ++h)
                if (tracked[h] < pv.spots.size())
                    paths[h] << pv.spots.at(tracked[h]);
        }
        return paths;
    };
    // The joystick held still: the effect's own shape. Nothing moving then?
    // It is the joystick's (a follow-spot): steer it, there and live.
    QVector<QVector<QPointF> > paths = sample(m_steered.contains(path));
    QRectF seen;
    if (!paths.isEmpty())
    {
        foreach (const QPointF &q, paths.at(0))
            seen = seen.isNull() ? QRectF(q, QSizeF(1e-9, 1e-9)) : seen.united(QRectF(q, QSizeF(1e-9, 1e-9)));
    }
    if (!paths.isEmpty() && seen.width() < 1e-3 && seen.height() < 1e-3)
    {
        m_steered.insert(path);
        paths = sample(true);
    }
    return paths;
}

EffectBrowser::Preview EffectBrowser::previewWith(Run *run, double t, bool steer)
{
    Preview pv;
    QJSEngine *eng = run->script.engine();
    if (run->script.fixtureTypes().contains(QStringLiteral("matrix")))
        return previewMatrix(run, t);
    QJSValue fixtures = eng->newArray(kLights);
    for (int i = 0; i < kLights; ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty(QStringLiteral("id"), i);
        o.setProperty(QStringLiteral("head"), 0);
        o.setProperty(QStringLiteral("hasRGB"), true);
        o.setProperty(QStringLiteral("hasDimmer"), true);
        o.setProperty(QStringLiteral("hasPanTilt"), true);
        o.setProperty(QStringLiteral("panRange"), 540);
        o.setProperty(QStringLiteral("tiltRange"), 270);
        QJSValue pos = eng->newObject();
        pos.setProperty(QStringLiteral("x"), (i - 7.5) * 0.5);
        pos.setProperty(QStringLiteral("y"), 0.0);
        pos.setProperty(QStringLiteral("z"), 3.0);
        o.setProperty(QStringLiteral("pos"), pos);
        QJSValue grid = eng->newObject();
        grid.setProperty(QStringLiteral("col"), i);
        grid.setProperty(QStringLiteral("row"), 0);
        grid.setProperty(QStringLiteral("cols"), kLights);
        grid.setProperty(QStringLiteral("rows"), 1);
        o.setProperty(QStringLiteral("grid"), grid);
        o.setProperty(QStringLiteral("aimAt"), eng->newObject());
        // An Aim look's target, downstage of the rig: Stage Shape builds on it.
        QJSValue target = eng->newObject();
        target.setProperty(QStringLiteral("x"), 0.0);
        target.setProperty(QStringLiteral("y"), 3.0);
        target.setProperty(QStringLiteral("z"), 0.0);
        o.setProperty(QStringLiteral("sceneTarget"), target);
        // Each light turns endlessly both ways (Free Spin).
        QJSValue spin = eng->newObject();
        for (const char *axis : { "pan", "tilt" })
        {
            QJSValue a = eng->newObject();
            a.setProperty(QStringLiteral("reverses"), true);
            a.setProperty(QStringLiteral("band"), false);
            spin.setProperty(QLatin1String(axis), a);
        }
        o.setProperty(QStringLiteral("spin"), spin);
        fixtures.setProperty(quint32(i), o);
    }
    QJSValue inputs = eng->newObject();
    for (const EffectScript::InputDef &d : run->script.inputDefs())
    {
        // A joystick's X/Y: held in the middle, or -- for an effect that
        // does nothing else (a follow-spot) -- someone steering it slowly.
        if (steer && d.name == QLatin1String("x"))
            inputs.setProperty(d.name, 0.5 + 0.3 * std::sin(t * 0.9 + 1.0));
        else if (steer && d.name == QLatin1String("y"))
            inputs.setProperty(d.name, 0.5 + 0.25 * std::sin(t * 1.4));
        else
            inputs.setProperty(d.name, double(d.defaultValue));
    }
    inputs.setProperty(QStringLiteral("_time"), t);
    inputs.setProperty(QStringLiteral("_bpm"), 120.0);
    inputs.setProperty(QStringLiteral("_beat"), std::fmod(t * 2.0, 1.0));
    inputs.setProperty(QStringLiteral("_beatCount"), int(t * 2.0));
    if (run->script.wantsStartPoint())
    {
        // Out from the middle of the row (Ring).
        QVector<float> from(kLights);
        QVector<qint32> order(kLights);
        for (int i = 0; i < kLights; ++i)
        {
            from[i] = float(std::fabs(i - (kLights - 1) / 2.0) * 0.5);
            order[i] = i;
        }
        std::stable_sort(order.begin(), order.end(), [&from](qint32 a, qint32 b) { return from.at(a) < from.at(b); });
        const auto block = [eng](const auto &v) {
            return eng->toScriptValue(QByteArray(reinterpret_cast<const char *>(v.constData()),
                                                 v.size() * qsizetype(sizeof(v.at(0)))));
        };
        inputs.setProperty(QStringLiteral("_startFrom"), block(from));
        inputs.setProperty(QStringLiteral("_startOrder"), block(order));
        inputs.setProperty(QStringLiteral("_startFar"), double(from.at(order.last())));
    }
    if (run->script.wantsCaught())
    {
        // A moving light's beam sweeping to and fro over the row, blue: what
        // the lights in it catch (Catch, Color Catch).
        QVector<float> caught(kLights * 4, 1.0f);
        const double beam = 7.5 + 8.5 * std::sin(t * 1.3);
        for (int i = 0; i < kLights; ++i)
        {
            const double in = qBound(0.0, 1.6 - std::fabs(i - beam) / 1.5, 1.0);
            caught[i * 4] = float(in);
            caught[i * 4 + 1] = 0.25f;
            caught[i * 4 + 2] = 0.55f;
        }
        inputs.setProperty(QStringLiteral("_caught"),
                           eng->toScriptValue(QByteArray(reinterpret_cast<const char *>(caught.constData()),
                                                         caught.size() * qsizetype(sizeof(float)))));
    }
    if (run->script.wantsBounce())
    {
        // Every other light hung, the rest on the floor, and one way round
        // them all: each light takes every fifth.
        QJSValue route = eng->newObject();
        QJSValue of = eng->newArray(kLights), has = eng->newArray(kLights), turn = eng->newArray(kLights),
                 travel = eng->newArray(kLights), at = eng->newArray(kLights * 3);
        for (int i = 0; i < kLights; ++i)
        {
            of.setProperty(quint32(i), i);
            has.setProperty(quint32(i), true);
            turn.setProperty(quint32(i), (i * 5) % kLights);
            travel.setProperty(quint32(i), 0.0);
            at.setProperty(quint32(i * 3), i * 0.5);
            at.setProperty(quint32(i * 3 + 1), 0.0);
            at.setProperty(quint32(i * 3 + 2), i % 2 == 0 ? 3.0 : 0.0);
        }
        route.setProperty(QStringLiteral("built"), 1);
        route.setProperty(QStringLiteral("of"), of);
        route.setProperty(QStringLiteral("at"), at);
        route.setProperty(QStringLiteral("has"), has);
        route.setProperty(QStringLiteral("turn"), turn);
        route.setProperty(QStringLiteral("travel"), travel);
        inputs.setProperty(QStringLiteral("_bounce"), route);
    }
    if (run->script.sharesLevel())
    {
        inputs.setProperty(QStringLiteral("_dt"), run->tickedAt < 0.0 ? 0.0 : qBound(0.0, t - run->tickedAt, 1.0));
        run->tickedAt = t;
    }

    auto colourJS = [eng](const QColor &c) {
        QJSValue o = eng->newObject();
        o.setProperty(QStringLiteral("r"), c.red());
        o.setProperty(QStringLiteral("g"), c.green());
        o.setProperty(QStringLiteral("b"), c.blue());
        return o;
    };
    QJSValue palettes = eng->newObject();
    QJSValue colours = eng->newArray(quint32(m_previewColours.size()));
    for (int k = 0; k < m_previewColours.size(); ++k)
        colours.setProperty(quint32(k), colourJS(m_previewColours.at(k)));
    QJSValue look = eng->newObject();
    look.setProperty(QStringLiteral("colors"), colours);
    look.setProperty(QStringLiteral("dimmer"), 1.0);
    palettes.setProperty(QStringLiteral("look"), look);
    int nextColour = 0;
    for (const EffectScript::PaletteDef &d : run->script.paletteDefs())
        if (d.type.compare(QLatin1String("color"), Qt::CaseInsensitive) == 0)
            palettes.setProperty(d.name, colourJS(m_previewColours.value(nextColour++ % qMax(1, m_previewColours.size()))));

    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : run->script.paramDefs())
        if (d.type != QLatin1String("path") && d.type != QLatin1String("image"))
            params.setProperty(d.name, double(d.defaultValue));

    const QJSValue result = run->script.callTick(fixtures, inputs, palettes, params, run->state,
                                                 eng->newObject());
    if (!result.isArray())
        return pv;

    /* What kind of effect it is, from what it sends: pan/tilt or an aim
       point is a position effect, a gobo slot a gobo one, an iris or zoom a
       beam one; anything else lights. */
    const QJSValue first = result.property(0);
    const auto has = [&first](const char *k) { return first.isObject() && first.hasProperty(QLatin1String(k)); };
    if (has("panSpin") || has("tiltSpin"))
    {
        /* A spin: each light turned round by its speed -- from 2 rpm at
           the slowest to 60 at the fastest, about what such heads do. */
        pv.kind = Preview::Position;
        if (run->turned.size() != kLights)
            run->turned = QVector<QPointF>(kLights, QPointF(270.0, 135.0));
        const double dt = run->turnedAt < 0.0 ? 0.0 : qBound(0.0, t - run->turnedAt, 0.5);
        run->turnedAt = t;
        auto degPerSec = [](double v) {
            if (v == 0.0)
                return 0.0;
            const double rpm = 2.0 + 58.0 * qMin(1.0, std::fabs(v));
            return (v > 0 ? 1.0 : -1.0) * rpm * 6.0;
        };
        for (int i = 0; i < kLights; ++i)
        {
            const QJSValue o = result.property(quint32(i));
            QPointF &a = run->turned[i];
            if (o.isObject())
            {
                a.rx() += degPerSec(num(o.property(QStringLiteral("panSpin")))) * dt;
                a.ry() += degPerSec(num(o.property(QStringLiteral("tiltSpin")))) * dt;
            }
            const double px = std::fmod(std::fmod(a.x(), 540.0) + 540.0, 540.0) / 540.0;
            const double ty = std::fmod(std::fmod(a.y(), 270.0) + 270.0, 270.0) / 270.0;
            pv.spots << QPointF(px, ty);
        }
        return pv;
    }
    if (run->script.wantsBounce())
    {
        pv.kind = Preview::Passes;
        for (int i = 0; i < kLights; ++i)
        {
            const QPointF from(i / double(kLights - 1), i % 2 == 0 ? 0.0 : 1.0);
            pv.spots << from;
            const QJSValue o = result.property(quint32(i));
            const double up = num(o.property(QStringLiteral("dimmer")));
            if (o.isObject() && up > 0.0)
                pv.passes << qMakePair(QLineF(from, QPointF(num(o.property(QStringLiteral("aimX"))) / 0.5 / (kLights - 1),
                                                            1.0 - num(o.property(QStringLiteral("aimZ"))) / 3.0)), up);
        }
        return pv;
    }
    if (has("pan") || has("tilt") || has("aimX"))
    {
        pv.kind = Preview::Position;
        for (int i = 0; i < kLights; ++i)
        {
            const QJSValue o = result.property(quint32(i));
            QPointF n(0.5, 0.5);
            if (o.isObject() && o.hasProperty(QStringLiteral("aimX")))
                // The heads hang along x, 3 m up: a few metres either way.
                n = QPointF(0.5 + num(o.property(QStringLiteral("aimX"))) / 12.0,
                            0.5 + num(o.property(QStringLiteral("aimY"))) / 12.0);
            else if (o.isObject())
            {
                if (o.hasProperty(QStringLiteral("pan")))
                    n.setX(num(o.property(QStringLiteral("pan"))) / 540.0);
                if (o.hasProperty(QStringLiteral("tilt")))
                    n.setY(num(o.property(QStringLiteral("tilt"))) / 270.0);
            }
            pv.spots << n;
        }
        return pv;
    }
    if (has("gobo") || has("iris") || has("zoom"))
    {
        pv.kind = has("gobo") ? Preview::Gobo : Preview::Beam;
        const char *key = has("gobo") ? "gobo" : has("iris") ? "iris" : "zoom";
        for (int i = 0; i < kLights; ++i)
        {
            const QJSValue o = result.property(quint32(i));
            pv.beams << (o.isObject() ? num(o.property(QLatin1String(key))) : 0.0);
        }
        return pv;
    }

    QVector<QColor> &out = pv.lights;
    out.resize(kLights);
    for (int i = 0; i < kLights; ++i)
    {
        const QJSValue o = result.property(quint32(i));
        if (!o.isObject())
        {
            out[i] = QColor(30, 30, 34);
            continue;
        }
        const bool hasRgb = o.hasProperty(QStringLiteral("r")) || o.hasProperty(QStringLiteral("g"))
                         || o.hasProperty(QStringLiteral("b"));
        const double dim = o.hasProperty(QStringLiteral("dimmer"))
                               ? qBound(0.0, num(o.property(QStringLiteral("dimmer"))), 1.0) : -1.0;
        if (hasRgb)
        {
            // "mix" (Ring): how much of the light is the effect's.
            const QJSValue mix = o.property(QStringLiteral("mix"));
            const double m = (dim < 0.0 ? 1.0 : dim) * (mix.isNumber() ? qBound(0.0, mix.toNumber(), 1.0) : 1.0);
            out[i] = QColor(qBound(0, qRound(qBound(-1.0, num(o.property(QStringLiteral("r"))), 1e6) * m), 255),
                            qBound(0, qRound(qBound(-1.0, num(o.property(QStringLiteral("g"))), 1e6) * m), 255),
                            qBound(0, qRound(qBound(-1.0, num(o.property(QStringLiteral("b"))), 1e6) * m), 255));
        }
        else if (dim >= 0.0)
            out[i] = QColor(qRound(255 * dim), qRound(235 * dim), qRound(200 * dim));
        else if (o.hasProperty(QStringLiteral("a")) || o.hasProperty(QStringLiteral("uv"))
                 || o.hasProperty(QStringLiteral("w")))
        {
            // Amber, UV or white emitters, in their own colours.
            const double a = qBound(0.0, num(o.property(QStringLiteral("a"))) / 255.0, 1.0);
            const double uv = qBound(0.0, num(o.property(QStringLiteral("uv"))) / 255.0, 1.0);
            const double w = qBound(0.0, num(o.property(QStringLiteral("w"))) / 255.0, 1.0);
            out[i] = QColor(qBound(0, qRound(255 * a + 120 * uv + 255 * w), 255),
                            qBound(0, qRound(150 * a + 255 * w), 255),
                            qBound(0, qRound(255 * uv + 255 * w), 255));
        }
        else if (o.hasProperty(QStringLiteral("shutterOpen")))
        {
            // A shutter: open is lit, closed dark.
            const double open = qBound(0.0, num(o.property(QStringLiteral("shutterOpen"))), 1.0);
            out[i] = QColor(qRound(255 * open), qRound(250 * open), qRound(235 * open));
        }
        else if (run->script.wantsCaught())
            // Nothing said: the light as its layer has it, not a dark one.
            out[i] = run->script.fixtureTypes().contains(QStringLiteral("color"))
                     ? m_previewColours.value(0, QColor(Qt::red)) : QColor(255, 235, 200);
        else
            out[i] = QColor(30, 30, 34);
    }
    return pv;
}

EffectBrowser::Preview EffectBrowser::previewMatrix(Run *run, double t)
{
    Preview pv;
    QJSEngine *eng = run->script.engine();
    const int n = kBoxCols * kBoxRows;
    /* The box's heads as the host hands them over: its 45 RGB heads, then
       its 30 white ones, each where it is in the box. */
    QJSValue fixtures = eng->newArray(quint32(n));
    QVector<QPoint> at;
    for (int row = 0; row < kBoxRows; ++row)
        if (!boxRowIsWhite(row))
            for (int col = 0; col < kBoxCols; ++col)
                at << QPoint(col, row);
    for (int row = 0; row < kBoxRows; ++row)
        if (boxRowIsWhite(row))
            for (int col = 0; col < kBoxCols; ++col)
                at << QPoint(col, row);
    for (int i = 0; i < n; ++i)
    {
        const bool white = boxRowIsWhite(at.at(i).y());
        QJSValue o = eng->newObject();
        o.setProperty(QStringLiteral("id"), 1);
        o.setProperty(QStringLiteral("head"), i);
        o.setProperty(QStringLiteral("heads"), n);
        o.setProperty(QStringLiteral("hasRGB"), true);
        o.setProperty(QStringLiteral("hasDimmer"), true);
        o.setProperty(QStringLiteral("headRGB"), !white);
        o.setProperty(QStringLiteral("headWhite"), white);
        o.setProperty(QStringLiteral("phase"), 0.0);
        QJSValue grid = eng->newObject();
        grid.setProperty(QStringLiteral("col"), at.at(i).x());
        grid.setProperty(QStringLiteral("row"), at.at(i).y());
        grid.setProperty(QStringLiteral("cols"), kBoxCols);
        grid.setProperty(QStringLiteral("rows"), kBoxRows);
        o.setProperty(QStringLiteral("grid"), grid);
        fixtures.setProperty(quint32(i), o);
    }
    QJSValue inputs = eng->newObject();
    inputs.setProperty(QStringLiteral("_time"), t);
    inputs.setProperty(QStringLiteral("_bpm"), 120.0);
    inputs.setProperty(QStringLiteral("_beat"), std::fmod(t * 2.0, 1.0));
    inputs.setProperty(QStringLiteral("_beatPos"), t * 2.0);
    inputs.setProperty(QStringLiteral("_beatCount"), int(t * 2.0));
    QJSValue colours = eng->newArray(quint32(m_previewColours.size()));
    for (int k = 0; k < m_previewColours.size(); ++k)
    {
        QJSValue c = eng->newObject();
        c.setProperty(QStringLiteral("r"), m_previewColours.at(k).red());
        c.setProperty(QStringLiteral("g"), m_previewColours.at(k).green());
        c.setProperty(QStringLiteral("b"), m_previewColours.at(k).blue());
        colours.setProperty(quint32(k), c);
    }
    QJSValue look = eng->newObject();
    look.setProperty(QStringLiteral("colors"), colours);
    look.setProperty(QStringLiteral("dimmer"), 1.0);
    QJSValue palettes = eng->newObject();
    palettes.setProperty(QStringLiteral("look"), look);
    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : run->script.paramDefs())
        if (d.type != QLatin1String("path") && d.type != QLatin1String("image"))
            params.setProperty(d.name, double(d.defaultValue));

    const QJSValue result = run->script.callTick(fixtures, inputs, palettes, params, run->state,
                                                 eng->newObject());
    if (!result.isArray())
        return pv;
    pv.kind = Preview::Matrix;
    pv.cols = kBoxCols;
    pv.rows = kBoxRows;
    pv.lights.fill(QColor(30, 30, 34), n);
    for (int i = 0; i < n; ++i)
    {
        const QJSValue o = result.property(quint32(i));
        if (!o.isObject())
            continue;
        const auto level = [&o](const char *k) {
            return qBound(0, qRound(num(o.property(QLatin1String(k)))), 255);
        };
        QColor c;
        if (o.hasProperty(QStringLiteral("w")) && !o.hasProperty(QStringLiteral("r")))
        {
            const int w = level("w");
            c = QColor(w, qRound(w * 0.96), qRound(w * 0.88));      // a white pixel: a touch warm
        }
        else if (o.hasProperty(QStringLiteral("r")))
        {
            const int w = level("w");
            c = QColor(qMin(255, level("r") + w), qMin(255, level("g") + w), qMin(255, level("b") + w));
        }
        else
            continue;
        if (c.red() + c.green() + c.blue() > 0)
            pv.lights[at.at(i).y() * kBoxCols + at.at(i).x()] = c;
    }
    return pv;
}
