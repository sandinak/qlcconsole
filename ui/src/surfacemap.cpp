/*
  Q Light Controller Plus - qlcconsole
  surfacemap.cpp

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

#include <QRegularExpression>
#include <QPainterPath>
#include <cmath>
#include <algorithm>
#include <QFileDialog>
#include <QMessageBox>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QHeaderView>
#include <QLineEdit>
#include <QCollator>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QLabel>
#include <QApplication>
#include <QTimer>
#include <QFrame>

#include "apputil.h"
#include "sortmemory.h"
#include "surfacemap.h"
#include "surfacelamps.h"
#include "flowlayout.h"
#include "surfaceratings.h"
#include "helpbrowser.h"
#include "boardtransport.h"
#include "surfacekeylabels.h"
#include "controlowners.h"
#include "inputoutputmap.h"
#include "qlcinputprofile.h"
#include "showfeatures.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "outputrulekeeper.h"
#include "spotterstatus.h"
#include "blackoutkeyguard.h"
#include "surfacepages.h"
#include "pageset.h"
#include "inputpatch.h"
#include "universe.h"
#include "showsettingsdialog.h"
#include "showoperate.h"
#include "hitbuttons.h"
#include "showtreecontroller.h"
#include "speedmasters.h"
#include "fixturegroup.h"
#include "doc.h"

namespace
{
/** How long a press or a move stays lit on the map (ms). */
const int kHighlightMs = 900;
const int kMargin = 8;

/* The board is drawn as the hardware is: dark, whatever the app's theme. */
const QColor kBoard(0x26, 0x28, 0x2b);
const QColor kSectionText(0xb8, 0xbc, 0xc2);
/* A control with no job is hollow: barely over the board, a thin edge, its printed name. One with
   a job is a solid cap in its colour with a bright edge and white bold words, so what is used is
   seen even where a key is too small to read. */
const QColor kFree(0x2b, 0x2d, 0x31);
const QColor kFreeEdge(0x62, 0x67, 0x6e);
const QColor kFreeText(0xb0, 0xb5, 0xbc);
const QColor kShow(0x1f, 0x7a, 0x8c);
const QColor kBoardOwn(0x5b, 0x70, 0x96);
const QColor kPage(0x6a, 0x58, 0xb4);       // a surface page's control (Design): violet, apart from GO's green
const QColor kDeskJob(0x33, 0x7a, 0x5d);    // this computer's console key (Q431): the desk's, apart from GO's green
const QColor kHighlight(0xff, 0xff, 0xff);

QColor roleColour(const QString &role)
{
    if (role == QLatin1String("go"))
        return QColor(0x1e, 0x9e, 0x3e);
    if (role == QLatin1String("back"))
        return QColor(0x2f, 0x6f, 0xd6);
    if (role == QLatin1String("stop"))
        return QColor(0xd3, 0x2f, 0x2f);
    if (role == QLatin1String("gm"))
        return QColor(0xd9, 0x8a, 0x00);
    return QColor();
}

DeskRecord::Role roleOfKey(const QString &key, bool *ok)
{
    *ok = true;
    for (DeskRecord::Role r : DeskRecord::roles())
        if (DeskRecord::roleKey(r) == key)
            return r;
    *ok = false;
    return DeskRecord::Stop;
}

/** "GO", "Back", "STOP", "GM": what the map writes on a role's control. */
QString roleWord(const QString &key)
{
    if (key == QLatin1String("gm"))
        return SurfaceMapView::tr("GM");
    bool ok = false;
    const DeskRecord::Role r = roleOfKey(key, &ok);
    return ok ? DeskRecord::roleName(r) : QString();
}

/** The job picker's Blackout, with the hold the Blackout key guard asks (Q369). */
QString blackoutJobText(BlackoutKeyGuard::Mode mode)
{
    switch (mode)
    {
        case BlackoutKeyGuard::AlwaysGuarded:
            return SurfaceMaps::tr("Blackout (Hold 1 s)");
        case BlackoutKeyGuard::NeverGuarded:
            return SurfaceMaps::tr("Blackout");
        case BlackoutKeyGuard::GuardedInOperate:
        default:
            return SurfaceMaps::tr("Blackout (Hold 1 s in Operate)");
    }
}

/** One owner as the tooltip says it. */
QString ownerLine(Doc *doc, const ControlOwners::Owner &o)
{
    QString line = QStringLiteral("%1 (%2)").arg(o.thing, o.where);
    if (o.kind == ControlOwners::Trigger)
        line += QStringLiteral(" · ") + ControlOwners::placeName(doc, o.place);
    return line;
}

/** @p f made small enough (not under 8 px) that @p text's longest word
 *  fits @p width: a long word is never cut off by the cell's edge. */
/* What a job that takes Shift does with and without it. */
QString guardedLine(ControlMap::TargetType type)
{
    if (type == ControlMap::UpdateCueTarget)
        return QObject::tr("Held with Shift it does its job. Alone, in Design, it is Replay: the cue you are "
                           "editing plays again.");
    return QObject::tr("Held with Shift it does its job. Alone it does nothing: the footer says so.");
}

/* A board job in the few words a mixer board's key has room for ("Sub GO",
   "Front"): the job's kind is the key's row (MUTE, the fader) or its colour;
   the table and the tooltip say it whole. Empty: none shorter. */
QString briefJob(Doc *doc, const ControlMap::Target &t)
{
    switch (t.type)
    {
        case ControlMap::GroupLevelTarget:
        {
            // The fader says its group; its keys say their job (UX-16).
            const FixtureGroup *g = doc->fixtureGroup(t.id);
            return g != nullptr ? g->name() : QString();
        }
        case ControlMap::FlashGroupTarget:
            return doc->fixtureGroup(t.id) != nullptr ? QObject::tr("Flash") : QString();
        case ControlMap::SubGoTarget: return QObject::tr("Sub GO");
        case ControlMap::PreviousSongTarget: return QObject::tr("◀ Song");
        case ControlMap::NextSongTarget: return QObject::tr("Song ▶");
        case ControlMap::BlindTarget: return QObject::tr("Blind");
        case ControlMap::CycleTimelineTarget: return QObject::tr("Cycle");
        case ControlMap::EditLiveStoreTarget: return QObject::tr("Store");
        case ControlMap::RecordCueTarget: return QObject::tr("Record");
        case ControlMap::UpdateCueTarget: return QObject::tr("Update");
        case ControlMap::DesignOperateTarget: return QObject::tr("Operate");
        case ControlMap::FireHitTarget: return QObject::tr("Hit");
        case ControlMap::HitButtonTarget: return HitButtons::shortText(int(t.id));
        case ControlMap::BlackoutTarget: return QObject::tr("Blackout");
        case ControlMap::FadeStopTarget: return QObject::tr("Fade");
        case ControlMap::ClearSelectionTarget: return QObject::tr("Clear");
        case ControlMap::SpotterStatusTarget:
        {
            // The pad says its spotter: the state is its colour and blink, and the footer's word.
            // By the spotter's id: a removed one says so, never the next in the list.
            ControlMap *map = doc->controlMap();
            const int i = map != nullptr ? map->spotterIndex(t.id) : -1;
            return i >= 0 ? doc->outputRuleKeeper()->spotterPeople().at(i).name : QObject::tr("gone");
        }
        default: return QString();
    }
}

/* The font a step smaller at a time until the whole line fits, never
   below 8 px (the map's smallest): a mixer board's keys, before any cut. */
QFont fittedLine(QFont f, const QString &text, double width)
{
    while (f.pixelSize() > 8 && QFontMetricsF(f).horizontalAdvance(text) > width)
        f.setPixelSize(f.pixelSize() - 1);
    return f;
}

QFont fitted(QFont f, const QString &text, double width)
{
    QString longest;
    for (const QString &w : text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        if (w.size() > longest.size())
            longest = w;
    while (f.pixelSize() > 8 && QFontMetricsF(f).horizontalAdvance(longest) > width)
        f.setPixelSize(f.pixelSize() - 1);
    return f;
}

/** True if @p words can be read whole on a key at 8 px or more: a role's words
 *  (bold, two lines at a "+") in @p inner, another job's on one line in @p key. */
bool fitsOnKey(QFont f, const QString &words, const QRectF &inner, const QRectF &key, bool role)
{
    f.setPixelSize(8);
    f.setBold(role);
    const QFontMetricsF fm(f);
    if (!role)
        return fm.horizontalAdvance(words) <= key.width() - 2;
    if (fm.horizontalAdvance(words) <= inner.width())
        return true;
    const QStringList lines = QString(words).replace(QLatin1Char('+'), QStringLiteral("+ ")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &l : lines)
        if (fm.horizontalAdvance(l) > inner.width())
            return false;
    return lines.size() * fm.height() <= inner.height() + 0.5;
}

/** A key with one side cut round (the X-Touch's bank and arrow keys): @p side
 *  "left", "right", "up" or "down"; the other corners as any key's. */
QPainterPath capPath(const QRectF &r, const QString &side, double rad)
{
    const bool across = side == QLatin1String("left") || side == QLatin1String("right");
    const double big = qMin(across ? r.width() : r.height(), (across ? r.height() : r.width()) / 2.0);
    // One outline round it: the two corners on that side as round as they go, the others as a key's.
    const bool l = side == QLatin1String("left"), t = side == QLatin1String("up");
    const bool rt = side == QLatin1String("right"), b = !l && !t && !rt;
    const double tl = l || t ? big : rad, tr = rt || t ? big : rad, br = rt || b ? big : rad, bl = l || b ? big : rad;
    QPainterPath path;
    path.moveTo(r.left() + tl, r.top());
    path.arcTo(QRectF(r.right() - 2 * tr, r.top(), 2 * tr, 2 * tr), 90, -90);
    path.arcTo(QRectF(r.right() - 2 * br, r.bottom() - 2 * br, 2 * br, 2 * br), 0, -90);
    path.arcTo(QRectF(r.left(), r.bottom() - 2 * bl, 2 * bl, 2 * bl), 270, -90);
    path.arcTo(QRectF(r.left(), r.top(), 2 * tl, 2 * tl), 180, -90);
    path.closeSubpath();
    return path;
}

bool isShowKind(ControlOwners::Kind k)
{
    return k != ControlOwners::Desk && k != ControlOwners::Pmj && k != ControlOwners::Pad
           && k != ControlOwners::Keyboard && k != ControlOwners::Shift && k != ControlOwners::StopChord;
}
}

/*****************************************************************************
 * SurfaceMapView
 *****************************************************************************/

SurfaceMapView::SurfaceMapView(Doc *doc, quint32 universe, const SurfaceLayout &layout, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_universe(universe)
    , m_layout(layout)
    , m_fade(new QTimer(this))
{
    setObjectName(QStringLiteral("surfaceMapView%1").arg(universe));
    setAccessibleName(tr("Map of the %1").arg(layout.name()));
    setMouseTracking(true);
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
    for (int i = 0; i < m_layout.controls().size(); ++i)
        m_cells << Cell();
    m_clock.start();
    // A highlight fades by itself; the timer runs only while one is lit.
    m_fade->setInterval(150);
    connect(m_fade, &QTimer::timeout, this, [this]() {
        bool lit = false;
        for (const Cell &c : std::as_const(m_cells))
            lit = lit || (c.movedAt >= 0 && m_clock.elapsed() - c.movedAt < kHighlightMs);
        if (!lit)
            m_fade->stop();
        update();
    });
    // The page on now labels the board: a page switch, another set, the mode.
    if (SurfacePages *pages = m_doc->controlMap() != nullptr ? m_doc->controlMap()->surfacePages() : nullptr)
    {
        connect(pages, &SurfacePages::pageChanged, this, [this](quint32 u) {
            if (u == m_universe)
                refresh();
        });
        connect(pages, &SurfacePages::setsChanged, this, &SurfaceMapView::refresh);
    }
    refresh();
}

QColor SurfaceMapView::pageColour(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 || m_cells.at(i).group != Page ? QColor() : m_cells.at(i).colour;
}

void SurfaceMapView::setMinCell(int cell)
{
    m_minCell = qBound(12, cell, int(kMinCell));
    updateGeometry();
    update();
}

double SurfaceMapView::scale() const
{
    const QSizeF board = m_layout.size();
    if (board.width() <= 0)
        return m_minCell;
    const double s = (width() - 2 * kMargin) / board.width();
    return qBound(double(m_minCell), s, double(kMaxCell));
}

int SurfaceMapView::heightForWidth(int w) const
{
    const QSizeF board = m_layout.size();
    if (board.width() <= 0)
        return 0;
    const double s = qBound(double(m_minCell), (w - 2 * kMargin) / board.width(), double(kMaxCell));
    return int(board.height() * s) + 2 * kMargin;
}

QSize SurfaceMapView::sizeHint() const
{
    const QSizeF board = m_layout.size();
    const int cell = (kMinCell + kMaxCell) / 2;
    return QSize(int(board.width() * cell) + 2 * kMargin, int(board.height() * cell) + 2 * kMargin);
}

QSize SurfaceMapView::minimumSizeHint() const
{
    // Never squeezed below a legible cell: the page scrolls instead.
    const QSizeF board = m_layout.size();
    return QSize(int(board.width() * m_minCell) + 2 * kMargin, int(board.height() * m_minCell) + 2 * kMargin);
}

QPointF SurfaceMapView::origin() const
{
    // Wider than the board at the largest cell: centred.
    const double used = m_layout.size().width() * scale();
    return QPointF(qMax(double(kMargin), (width() - used) / 2.0), kMargin);
}

QRectF SurfaceMapView::toWidget(const QRectF &grid) const
{
    const double s = scale();
    const QPointF o = origin();
    return QRectF(o.x() + grid.x() * s, o.y() + grid.y() * s, grid.width() * s, grid.height() * s);
}

QRect SurfaceMapView::cellRect(quint32 channel) const
{
    const int i = cellIndex(channel);
    if (i < 0)
        return QRect();
    return toWidget(m_layout.controls().at(i).rect).toRect();
}

void SurfaceMapView::setPageLabels(const QHash<quint32, QString> &labels)
{
    m_pageLabels = labels;
    refresh();
}

/* A STOP that asks for Shift or its chord: said on the control itself ("Shift+STOP", "X9+STOP"),
   the map and the printed label, and in its tooltip. */
void SurfaceMapView::sayStopGuard(const SurfaceLayout::Control &c, Cell &cell, QStringList &lines) const
{
    const DeskRecord *desk = m_doc->deskRecord();
    if (desk == nullptr || cell.role != QLatin1String("stop"))
        return;
    if (desk->chordGuardsStop(m_universe, c.channel))
    {
        const quint32 partner = desk->chordPartnerOf(m_universe, c.channel);
        const int pi = partner != 0xFFFFFFFF ? m_layout.indexOf(partner) : -1;
        if (pi >= 0)
        {
            // The partner's word, not its printed glyphs (the P1-M's "● REC" is "REC").
            QString partnerWord = m_layout.controls().at(pi).face;
            while (!partnerWord.isEmpty() && !partnerWord.at(0).isLetterOrNumber())
                partnerWord.remove(0, 1);
            if (partnerWord.isEmpty())
                partnerWord = m_layout.controls().at(pi).face;
            cell.job = tr("%1+%2").arg(partnerWord, cell.job);
        }
        lines << tr("%1 stops everything (ALL OFF), whatever the board shows. Alone it does nothing: "
                    "the footer says so.").arg(desk->stopWords(m_universe).toHtmlEscaped());
    }
    else if (desk->shiftGuardsStop(m_universe))
    {
        cell.job = tr("Shift+%1").arg(cell.job);
        lines << tr("Held with Shift it stops everything (ALL OFF). Alone it does nothing: the "
                    "footer says so. The footer's Surfaces chip, Stop Needs Shift, can turn this off.");
    }
}

void SurfaceMapView::refresh()
{
    if (m_doc == nullptr)
        return;
    const QList<SurfaceLayout::Control> controls = m_layout.controls();
    QList<quint32> channels;
    for (const SurfaceLayout::Control &c : controls)
        channels << c.channel << c.also;
    // One walk of the show for the whole board (ControlOwners::ownersOn()).
    const QHash<quint32, QList<ControlOwners::Owner>> owners =
        ControlOwners::ownersOn(m_doc, m_universe, channels);
    ControlMap *cm = m_doc->controlMap();
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfacePages *pages = cm != nullptr ? cm->surfacePages() : nullptr;
    const QHash<quint32, QString> pageLabels = pages != nullptr ? pages->labels(m_universe)
                                                                : QHash<quint32, QString>();
    const QString pageName = pages != nullptr ? pages->pageName(m_universe) : QString();

    m_stripBoard = cm != nullptr && cm->transport() != nullptr && cm->transport()->isDrawnBoard(m_universe);
    // A board never plugged in here: what it is given by itself when it first is.
    const QHash<quint32, QString> waiting = desk != nullptr ? desk->jobsWaiting(m_universe) : QHash<quint32, QString>();
    for (int i = 0; i < controls.size(); ++i)
    {
        const SurfaceLayout::Control &c = controls.at(i);
        Cell &cell = m_cells[i];
        cell.brief.clear();
        cell.group = Free;
        cell.role.clear();
        cell.job.clear();
        cell.tip.clear();
        cell.dim = false;
        cell.colour = QColor();
        cell.kept.clear();

        QList<ControlOwners::Owner> mine;
        QList<quint32> hears = QList<quint32>() << c.channel << c.also;
        for (quint32 ch : hears)
            for (const ControlOwners::Owner &o : owners.value(ch))
            {
                bool seen = false;
                for (const ControlOwners::Owner &m : std::as_const(mine))
                    seen = seen || m.sameAs(o);
                if (!seen)
                    mine << o;
            }

        // The board's own role on it (seed false: the PMJ's Go is the Run tab's GO).
        QString builtIn;
        for (const SurfaceLayout::Role &r : m_layout.roles())
            if (!r.seed && c.hears(r.channel))
                builtIn = r.role;

        QStringList lines;
        lines << QStringLiteral("<b>%1</b>").arg(c.face.toHtmlEscaped());
        if (c.kind == SurfaceLayout::Indicator)
            lines << tr("A light on the board: not a knob or a button.");
        const ControlOwners::Owner *deskOwner = nullptr;
        const ControlOwners::Owner *boardOwner = nullptr;
        QList<const ControlOwners::Owner *> show;
        /* A fader that speaks on a second channel (the P1-M's fader 8: group 8,
           or the Grand Master while the board's Master key is lit): its own
           channel's job is what the drawing says; the second is said beside it. */
        bool alsoDesk = false;
        if (c.isFader() && !c.also.isEmpty())
            for (const ControlOwners::Owner &o : owners.value(c.channel))
                alsoDesk = alsoDesk || isShowKind(o.kind);
        for (const ControlOwners::Owner &o : std::as_const(mine))
        {
            if (o.kind == ControlOwners::Desk && alsoDesk)
                lines << tr("With the board's Master key lit this fader is the Grand Master (it sends on the master channel).");
            else if (o.kind == ControlOwners::Desk)
                deskOwner = &o;
            else if (o.kind == ControlOwners::Pmj)
                boardOwner = &o;
            else if (isShowKind(o.kind))
                show << &o;
        }

        /* A mixer board's strips and transport in its mode (BoardTransport, the
           iCON P1-M's Cues / Timeline): what they do now, the other mode in the tip. */
        BoardTransport *bt = cm != nullptr ? cm->transport() : nullptr;
        const BoardTransport::Mode now = bt != nullptr ? bt->mode(m_universe) : BoardTransport::Cues;
        const bool boardOwns = bt != nullptr && bt->owns(m_universe, c.channel);
        const QString boardJob = boardOwns ? bt->jobWords(m_universe, c.channel, now, true) : QString();
        const QString boardWords = boardOwns ? bt->jobWords(m_universe, c.channel, now) : QString();
        const QString otherJob = bt != nullptr
                                     ? bt->jobWords(m_universe, c.channel, now == BoardTransport::Cues
                                                                               ? BoardTransport::Timeline
                                                                               : BoardTransport::Cues)
                                     : QString();
        if (!boardJob.isEmpty())
        {
            cell.group = Board;
            cell.job = boardJob;
            lines << (now == BoardTransport::Timeline ? tr("In the Timeline: %1.") : tr("In Cues: %1."))
                         .arg(boardWords.toHtmlEscaped());
        }
        else if (deskOwner != nullptr && deskOwner->index < 0)
        {
            // This computer's console job (Q431, Q432): where it is kept said on the map.
            cell.group = Desk;
            cell.kept = tr("this computer");
            cell.job = cm != nullptr ? cm->targetName(deskOwner->target) : deskOwner->thing;
            if (m_stripBoard)
                cell.brief = briefJob(m_doc, deskOwner->target);
            if (ControlMap::isGuardedJob(deskOwner->target.type))
            {
                cell.job = tr("Shift+%1").arg(cell.job);
                lines << guardedLine(deskOwner->target.type);
            }
            lines << tr("%1 · this computer: in every show on this computer (Control ▸ Control Surfaces…).")
                         .arg(cm != nullptr ? cm->targetName(deskOwner->target) : deskOwner->thing).toHtmlEscaped();
            // An old show's copy of it on this control: silent (Q433); another job: blocked (Q309).
            if (cm != nullptr)
                for (const ControlMap::Binding &b : cm->bindingsOn(m_universe, c.channel))
                    lines << (b.target == deskOwner->target
                                  ? tr("This show keeps the same job here: it acts once, as this computer's.")
                                  : tr("This show's %1 here is blocked on this computer.").arg(cm->targetName(b.target)))
                                 .toHtmlEscaped();
        }
        else if (deskOwner != nullptr)
        {
            cell.group = Desk;
            cell.kept = tr("this computer");
            cell.role = DeskRecord::roleKey(DeskRecord::Role(deskOwner->index));
            cell.job = roleWord(cell.role);
            lines << tr("This computer's %1: in every show.").arg(DeskRecord::roleName(DeskRecord::Role(deskOwner->index)));
            sayStopGuard(c, cell, lines);
            if (desk != nullptr && cell.role == QLatin1String("go") && desk->shiftGuardsRelease(m_universe))
                lines << tr("After a stop, Shift+%1 releases it: alone it does not.").arg(c.face.toHtmlEscaped());
            if (cell.role == QLatin1String("gm") && desk != nullptr && desk->grandMasterWaiting())
                lines << desk->grandMasterHint().toHtmlEscaped();
        }
        else if (desk != nullptr && c.channel == m_layout.shiftChannel() && desk->hasShift(m_universe))
        {
            cell.group = Board;
            cell.job = tr("Shift");
            lines << tr("The %1's Shift key: held with STOP it stops everything (where STOP asks for it), "
                        "held with GO it releases a stop, and held with a Shift+ job (Fade and stop, "
                        "Clear the selection) it does that job.").arg(m_layout.name().toHtmlEscaped());
            if (c.face.compare(QLatin1String("Shift"), Qt::CaseInsensitive) != 0)
                lines << tr("This board has no Shift key: %1 is its Shift.").arg(c.face.toHtmlEscaped());
        }
        else if (pages != nullptr && pages->owns(m_universe, c.channel))
        {
            // Design: the page on now has it (Q332 a); a show job waits for Operate.
            cell.group = Page;
            cell.job = pageLabels.value(c.channel);
            const PageSet::Binding *b = pages->bindingFor(m_universe, c.channel);
            if (b != nullptr)
                cell.colour = QColor(PageSet::paramColour(b->param));
            lines << tr("Page %1: %2.").arg(pageName.toHtmlEscaped(), cell.job.toHtmlEscaped());
            if (b == nullptr)
                lines << tr("A page key: press it for its page.");
            else if (c.isFader())
                lines << tr("Sets it on the open look or the selected fixtures; a fader picks the value up "
                            "first.");
            else
                lines << tr("Turns it on the open look or the selected fixtures.");
            if (!show.isEmpty())
                lines << tr("In Operate it is the show's again.");
        }
        else if (boardOwner != nullptr || !builtIn.isEmpty() || !c.job.isEmpty())
        {
            cell.group = Board;
            cell.role = builtIn;
            cell.job = !builtIn.isEmpty() ? roleWord(builtIn) : c.job;
            lines << (c.job.isEmpty() && builtIn.isEmpty()
                          ? tr("The %1's own control: no job yet.").arg(m_layout.name())
                          : tr("The %1's own: %2.").arg(m_layout.name(), cell.job));
        }
        else if (const int does = cm != nullptr ? cm->hitJobShown(m_universe, c.channel) : int(HitButtons::Nothing))
        {
            // One of the show's hit buttons: what a trigger placed here does instead is said below.
            cell.group = Show;
            cell.kept = tr("this show");
            cell.job = HitButtons::jobText(does);
            cell.brief = HitButtons::shortText(does);
            lines << (HitButtons::isCueHit(does)
                          ? tr("Hit button: plays hit H%1 of the cue that is on, while held. A cue with no H%1: nothing.")
                          : tr("Hit button: plays the show's hit %1 (a song's, a cue list's or everywhere's), while held."))
                         .arg(HitButtons::numberOf(does));
            lines << tr("The same in the whole show. Click it to give it another job.");
            if (!show.isEmpty())
                lines << tr("Where it is armed, a trigger put here by hand does its job instead:");
        }
        else if (!show.isEmpty())
        {
            cell.group = Show;
            cell.kept = tr("this show");
            cell.job = show.first()->thing;
            // A spotter's pad says its state live in its tooltip (the lamp is its colour and blink).
            if (show.first()->kind == ControlOwners::Trigger
                && show.first()->target.type == ControlMap::SpotterStatusTarget && cm != nullptr)
                if (const ControlMap::Binding *sb = cm->binding(show.first()->target))
                    lines << tr("%1 — %2").arg(cm->targetName(sb->target), SpotterStatus::word(cm->spotterStatusOf(*sb)))
                                 .toHtmlEscaped();
            if (m_stripBoard && show.first()->kind == ControlOwners::Trigger)
                cell.brief = briefJob(m_doc, show.first()->target);
            // What it fired was deleted: a sign to click, not half of "(gone)".
            if (show.first()->kind == ControlOwners::Trigger && cm != nullptr && !cm->targetExists(show.first()->target))
                cell.brief = QStringLiteral("⚠");
            // A job that takes two controls says so on the control (Q355).
            if (show.first()->kind == ControlOwners::Trigger && ControlMap::isGuardedJob(show.first()->target.type))
            {
                cell.job = tr("Shift+%1").arg(cell.job);
                lines << guardedLine(show.first()->target.type);
            }
            if (show.size() > 1)
                cell.job = tr("%1 +%2").arg(cell.job).arg(show.size() - 1);
            // A hit or trigger armed only at a place that is not live now: dimmer.
            bool allAway = cm != nullptr;
            for (const ControlOwners::Owner *o : std::as_const(show))
                allAway = allAway && o->kind == ControlOwners::Trigger && !cm->isPlaceLive(o->place);
            cell.dim = allAway;
            // A console job the show still keeps (an old show's, Q433): said where it lives.
            if (show.first()->kind == ControlOwners::Trigger && ControlMap::isConsoleJob(show.first()->target.type))
                lines << tr("%1 · this show: kept in this show's file; it works here because this computer gives "
                            "this key no job. Moving it to this computer makes it work in every show.")
                             .arg(show.first()->thing).toHtmlEscaped();
            lines << tr("This show:");
        }
        else if (waiting.contains(c.channel))
        {
            // Drawn as it will be with the board here: its words, its colours.
            cell.group = Desk;
            cell.kept = tr("this computer");
            cell.job = waiting.value(c.channel);
            for (const DeskRecord::Role r : DeskRecord::roles())
                if (cell.job == DeskRecord::roleName(r))
                {
                    cell.role = DeskRecord::roleKey(r);
                    cell.job = roleWord(cell.role);
                }
            ControlMap::Target t;
            for (const SurfaceLayout::Role &r : m_layout.consoleRoles())
                if (cell.role.isEmpty() && r.channel == c.channel && ControlMap::consoleJobFromRole(r.role, &t))
                {
                    if (m_stripBoard)
                        cell.brief = briefJob(m_doc, t);
                    if (ControlMap::isGuardedJob(t.type))
                    {
                        cell.job = tr("Shift+%1").arg(cell.job);
                        lines << guardedLine(t.type);
                    }
                }
            lines << tr("%1: this board type's own. The key gets it by itself the first time the board is "
                        "plugged in here, unless you give it another job first.").arg(cell.job.toHtmlEscaped());
            sayStopGuard(c, cell, lines);
        }
        else
        {
            cell.job = m_pageLabels.value(c.channel, pageLabels.value(c.channel));
            if (!cell.job.isEmpty())
                lines << tr("Page %1 in Design: %2.").arg(pageName.toHtmlEscaped(), cell.job.toHtmlEscaped());
            lines << tr("Free: assign it from the thing (right-click a cue list, cue or hit ▸ "
                        "Assign to Control…).");
        }
        // Every show owner is named, the board's and the desk's too.
        for (const ControlOwners::Owner *o : std::as_const(show))
            lines << ownerLine(m_doc, *o).toHtmlEscaped();
        // What it does in the board's other mode (its mode key switches).
        if (!otherJob.isEmpty() && otherJob != boardWords)
            lines << (now == BoardTransport::Timeline ? tr("In Cues: %1.") : tr("In the Timeline: %1."))
                         .arg(otherJob.toHtmlEscaped());
        if (cell.group != Show && !show.isEmpty())
            lines << tr("Kept from this control: %1").arg(show.first()->thing.toHtmlEscaped());
        if (cell.dim && cell.group == Show)
            lines << tr("Not armed here now.");

        uchar sent = 0;
        if (iom != nullptr && iom->lastFeedback(m_universe, c.channel, &sent))
        {
            cell.lamp = sent;
            // A motor fader's cap is where its motor was sent (noteMotor()), unless a hand moved it since.
            if (c.isFader() && c.touch != 0xFFFFFFFF && cell.movedAt < 0)
                cell.value = sent;
        }
        if (c.lamp != SurfaceLayout::NoLamp)
            lines << lampWords(c.channel, boardOwns, deskOwner != nullptr || !show.isEmpty()).toHtmlEscaped();
        cell.tip = lines.join(QStringLiteral("<br>"));
    }
    update();
    emit refreshed();
}

QList<SurfaceMapView::Row> SurfaceMapView::rows() const
{
    QList<Row> out;
    SurfacePages *pages = m_doc->controlMap() != nullptr ? m_doc->controlMap()->surfacePages() : nullptr;
    DeskRecord *desk = m_doc->deskRecord();
    const QList<SurfaceLayout::Control> controls = m_layout.controls();
    for (int i = 0; i < controls.size(); ++i)
    {
        const SurfaceLayout::Control &c = controls.at(i);
        const Cell &cell = m_cells.at(i);
        Row r;
        r.channel = c.channel;
        r.control = c.face;
        r.job = cell.job;
        r.group = cell.group;
        r.kept = cell.kept;
        if (pages != nullptr && pages->pageSet(m_universe).isValid())
        {
            if (cell.group == Page && pages->bindingFor(m_universe, c.channel) != nullptr)
                r.page = pages->pageName(m_universe);
            else if (!pages->keyJob(m_universe, c.channel).isEmpty())
                r.page = tr("Every page");
        }
        if (c.lamp != SurfaceLayout::NoLamp)
            r.lamp = cell.lamp < 0 ? QString() : cell.lamp > 0 ? tr("On") : tr("Off");
        if (c.isFader() && (cell.group == Page || (cell.role == QLatin1String("gm") && desk != nullptr)))
            r.picksUp = tr("Yes");
        out << r;
    }
    return out;
}

QString SurfaceMapView::keyName(quint32 channel) const
{
    const int at = m_layout.indexOf(channel);
    if (at < 0)
        return QString();
    const QList<SurfaceLayout::Control> controls = m_layout.controls();
    const QString face = controls.at(at).face;
    int same = 0, number = 0;
    for (int i = 0; i < controls.size(); ++i)
        // A channel row's eight, never the transport's REC with them.
        if (controls.at(i).face == face && qFuzzyCompare(controls.at(i).rect.y() + 1, controls.at(at).rect.y() + 1))
        {
            ++same;
            number += i <= at ? 1 : 0;
        }
    return same > 1 ? tr("%1 %2").arg(face).arg(number) : face;
}

PageSet SurfaceMapView::pageSet() const
{
    SurfacePages *pages = m_doc->controlMap() != nullptr ? m_doc->controlMap()->surfacePages() : nullptr;
    return pages != nullptr ? pages->pageSet(m_universe) : PageSet();
}

QString SurfaceMapView::lampWords(quint32 channel, bool boardOwns, bool hasJob) const
{
    /* Why its light is on or off now, from what the app sends it (owner
       12-23: MARKER, NUDGE, CYCLE lit outside Timeline, the map silent). A
       light the app keeps off but the board shows lit is another program's. */
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    BoardTransport *bt = cm != nullptr ? cm->transport() : nullptr;
    if (boardOwns && bt != nullptr)
    {
        switch (bt->keyLamp(m_universe, channel))
        {
            case SurfaceLamps::Dark:
                return tr("Its light: off, a press does nothing now.");
            case SurfaceLamps::Live:
                return tr("Its light: on, a press does that now.");
            default:
                return tr("Its light: bright or blinking, what it does is on.");
        }
    }
    if (cm != nullptr && cm->controlLamp(m_universe, channel) != ControlMap::LampOff)
        return tr("Its light: on, its job's (the show's or this computer's).");
    if (hasJob)
        return tr("Its light: its job's.");
    return tr("Its light: kept off here. Lit on the board? Another program lit it (a DAW such as Logic): "
              "switch the board off and on, or press a mode key.");
}

QString SurfaceMapView::jobTextNoPage(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 || m_cells.at(i).group == Page ? QString() : m_cells.at(i).job;
}

QString SurfaceMapView::briefTextNoPage(quint32 channel) const
{
    const int i = cellIndex(channel);
    if (i < 0 || m_cells.at(i).group == Page || m_cells.at(i).brief.isEmpty())
        return QString();
    const Cell &c = m_cells.at(i);
    // A guarded job's brief words keep its Shift, as its whole words do.
    const QString shift = tr("Shift+%1").arg(QString());
    return c.job.startsWith(shift) && !c.brief.startsWith(shift) ? tr("Shift+%1").arg(c.brief) : c.brief;
}

void SurfaceMapView::setSelected(qint64 channel)
{
    if (channel >= 0 && cellIndex(quint32(channel)) < 0)
        channel = -1;
    if (channel >= 0)
        channel = m_layout.controls().at(cellIndex(quint32(channel))).channel;
    if (channel == m_selected)
        return;
    m_selected = channel;
    update();
    emit selectionChanged(m_selected);
}

qint64 SurfaceMapView::controlAt(const QPoint &pos) const
{
    const QList<SurfaceLayout::Control> controls = m_layout.controls();
    for (int i = 0; i < controls.size(); ++i)
        if (toWidget(controls.at(i).rect).contains(pos))
            return controls.at(i).channel;
    // The name printed under a small key picks the key too.
    for (int i = 0; i < controls.size(); ++i)
        if (!controls.at(i).band.isNull() && toWidget(controls.at(i).band).contains(pos))
            return controls.at(i).channel;
    return -1;
}

void SurfaceMapView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton)
    {
        const qint64 ch = controlAt(event->position().toPoint());
        if (ch >= 0)
        {
            setSelected(ch);
            emit menuRequested(quint32(ch), event->globalPosition().toPoint());
            return;
        }
    }
    if (event->button() == Qt::LeftButton)
    {
        const qint64 ch = controlAt(event->position().toPoint());
        if (ch >= 0)
        {
            setSelected(ch);
            emit controlClicked(quint32(ch), event->globalPosition().toPoint());
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void SurfaceMapView::mouseDoubleClickEvent(QMouseEvent *event)
{
    const qint64 ch = event->button() == Qt::LeftButton ? controlAt(event->position().toPoint()) : -1;
    if (ch >= 0)
        emit menuRequested(quint32(ch), event->globalPosition().toPoint());
    else
        QWidget::mouseDoubleClickEvent(event);
}

SurfaceMapView::Group SurfaceMapView::group(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? Free : m_cells.at(i).group;
}

QString SurfaceMapView::shortWord(const QString &word)
{
    static const QList<QPair<QString, QString>> table = {
        { tr("Blackout"), tr("B.Out") }, { tr("Timeline"), tr("Tline") }, { tr("Select"), tr("Sel") },
        { tr("Sub GO"), tr("SubGO") }, { tr("◀ Song"), tr("◀ Song") }, { tr("Song ▶"), tr("Song ▶") },
        { tr("Song"), tr("Song") }, { tr("Flash"), tr("Flash") }, { tr("Release"), tr("Rel") },
        { tr("Store"), tr("Store") }, { tr("Clear"), tr("Clr") }, { tr("Fade"), tr("Fade") },
        { tr("Previous page"), tr("Prev pg") }, { tr("Next page"), tr("Next pg") }, { tr("Scene"), tr("Scn") },
        { tr("Master"), tr("Mstr") }, { tr("Master select"), tr("Mstr") }, { tr("Device"), tr("Dev") },
        { tr("Record"), tr("Rec") }, { tr("RECORD"), tr("REC") }, { tr("Channel"), tr("Chan") },
        { tr("Clip Stop"), tr("Stop") }, { tr("Clip stop"), tr("Stop") }, { tr("STOP ALL CLIPS"), tr("STOP") },
        { tr("Rec Arm"), tr("Arm") }, { tr("Ch. Strip"), tr("Strip") }, { tr("Duplicate"), tr("Dup") },
        { tr("Fixed Length"), tr("Fixed") }, { tr("Quantize"), tr("Quant") }, { tr("Metronome"), tr("Metro") },
        { tr("Tap Tempo"), tr("Tap") }, { tr("Dev. On/Off"), tr("On/Off") }, { tr("Dev. Lock"), tr("Lock") },
        { tr("Clip/Dev. View"), tr("Clip/Dev") }, { tr("Detail View"), tr("Detail") }, { tr("Step Seq"), tr("Seq") },
        { tr("Cue level"), tr("Cue") }, { tr("Stop All Clips"), tr("Stop All") }, { tr("Sends"), tr("Sends") },
        { tr("Saturation"), tr("Sat") }, { tr("Green"), tr("Grn") }, { tr("Amber"), tr("Amb") },
        { tr("White"), tr("Wht") }, { tr("Blue"), tr("Blu") }, { tr("Session"), tr("Sess") }, { tr("Project"), tr("Proj") },
        { tr("Custom"), tr("Cust") }, { tr("SESSION"), tr("SESS") }, { tr("Volume"), tr("Vol") }, { tr("Intensity"), tr("Int") } };
    for (const QPair<QString, QString> &e : table)
        if (e.first == word)
            return e.second;
    return word;
}

/* A printed name as a short word: the whole name if the table has it, else each of its words. */
QString SurfaceMapView::shortFace(const QString &face)
{
    const QString whole = shortWord(face);
    if (whole != face)
        return whole;
    QStringList out;
    for (const QString &t : face.split(QLatin1Char(' ')))
        out << shortWord(t);
    return out.join(QLatin1Char(' '));
}

QString SurfaceMapView::abbreviate(const QString &text)
{
    QStringList out;
    for (const QString &t : text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
    {
        if (t.size() <= 3 || !t.at(0).isLetter())
        {
            out << t;
            continue;
        }
        QString a(t.at(0));
        for (int i = 1; i < t.size(); ++i)
            if (!QStringLiteral("aeiou").contains(t.at(i).toLower()))
                a += t.at(i);
        out << a;
    }
    return out.join(QLatin1Char(' '));
}

/* "Arm 3" is "Arm": a key's number, left off when the word alone is what fits. */
QString SurfaceMapView::dropNumber(const QString &face)
{
    const QString last = face.section(QLatin1Char(' '), -1);
    bool numeric = false;
    last.toInt(&numeric);
    return numeric && face.contains(QLatin1Char(' ')) ? face.section(QLatin1Char(' '), 0, -2) : face;
}

QString SurfaceMapView::wordsOf(int i) const
{
    if (i < 0 || i >= m_cells.size())
        return QString();
    return m_cells.at(i).brief.isEmpty() ? m_cells.at(i).job : m_cells.at(i).brief;
}

QString SurfaceMapView::paintedLabel(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? QString() : m_painted.value(m_layout.controls().at(i).channel);
}

void SurfaceMapView::markCut(quint32 channel, const QString &shown, const QString &words, const QFont &font,
                             double width) const
{
    m_painted.insert(channel, shown);
    // Cut: an ellipsis, or a word wider than the control at the font it got.
    bool cut = shown != words;
    const QFontMetricsF fm(font);
    for (const QString &w : shown.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        cut = cut || fm.horizontalAdvance(w) > width + 0.5;
    if (cut)
        m_elided.insert(channel);
}

QString SurfaceMapView::valueTextOf(int i) const
{
    if (i < 0 || i >= m_cells.size() || m_cells.at(i).value < 0)
        return QString();
    return tr("%1 %").arg(qRound(m_cells.at(i).value * 100.0 / 255.0));
}

QString SurfaceMapView::drawnWords(quint32 channel) const
{
    const int i = cellIndex(channel);
    if (i < 0)
        return QString();
    const QString w = wordsOf(i);
    return w.isEmpty() ? m_layout.controls().at(i).face : w;
}

QString SurfaceMapView::valueText(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i >= 0 && m_layout.controls().at(i).isFader() ? valueTextOf(i) : QString();
}

QString SurfaceMapView::jobText(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? QString() : m_cells.at(i).job;
}

QString SurfaceMapView::toolTipFor(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? QString() : m_cells.at(i).tip;
}

QString SurfaceMapView::kept(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? QString() : m_cells.at(i).kept;
}

QString SurfaceMapView::role(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? QString() : m_cells.at(i).role;
}

bool SurfaceMapView::isDim(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i >= 0 && m_cells.at(i).dim;
}

bool SurfaceMapView::isHighlighted(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i >= 0 && (isHeld(i) || (m_cells.at(i).movedAt >= 0 && m_clock.elapsed() - m_cells.at(i).movedAt < kHighlightMs));
}

bool SurfaceMapView::isHeld(int i) const
{
    /* A key held down stays lit until it is let go (bench 9, build 5414:
       "the Shift chip in the view NEVER CHANGES" while Shift was held):
       a flash that fades while the hand is still on it says nothing. */
    const SurfaceLayout::Control &c = m_layout.controls().at(i);
    return (c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad) && m_cells.at(i).value > 0;
}

int SurfaceMapView::value(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? -1 : m_cells.at(i).value;
}

int SurfaceMapView::lamp(quint32 channel) const
{
    const int i = cellIndex(channel);
    return i < 0 ? -1 : m_cells.at(i).lamp;
}

void SurfaceMapView::noteInput(quint32 universe, quint32 channel, uchar value)
{
    if (universe != m_universe)
        return;
    // A Virtual Console page's bits are not the control's.
    const int i = cellIndex(channel & 0xFFFF);
    if (i < 0)
        return;
    m_cells[i].value = value;
    m_cells[i].movedAt = m_clock.elapsed();
    if (!m_fade->isActive())
        m_fade->start();
    updateControl(i);
}

void SurfaceMapView::updateControl(int i)
{
    // A true-to-scale fader's cap and value stand past its travel, half a cap and a line.
    const SurfaceLayout::Control &c = m_layout.controls().at(i);
    const int past = c.isFader() && !m_layout.faderCapMm().isEmpty() ? int(scale() * 1.3) : 4;
    update(toWidget(c.rect).toAlignedRect().adjusted(-past, -past, past, past));
}

void SurfaceMapView::noteLamp(quint32 universe, quint32 channel, uchar value)
{
    if (universe != m_universe)
        return;
    const int i = cellIndex(channel);
    if (i < 0 || m_cells.at(i).lamp == value)
        return;
    m_cells[i].lamp = value;
    update(toWidget(m_layout.controls().at(i).rect).toAlignedRect().adjusted(-4, -4, 4, 4));
}

void SurfaceMapView::noteMotor(quint32 universe, quint32 channel, uchar value)
{
    if (universe != m_universe)
        return;
    /* A motor fader (it has a touch sensor): the motor puts its cap where
       it was sent, so it is drawn there (the meter beside it is what the
       layer puts out now). The value as sent, not the lamp rule's. */
    const int i = cellIndex(channel);
    if (i < 0)
        return;
    const SurfaceLayout::Control &c = m_layout.controls().at(i);
    if (!c.isFader() || c.touch == 0xFFFFFFFF || channel != c.channel || m_cells.at(i).value == value)
        return;
    m_cells[i].value = value;
    updateControl(i);
}

bool SurfaceMapView::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip)
    {
        QHelpEvent *he = static_cast<QHelpEvent *>(event);
        const QList<SurfaceLayout::Control> controls = m_layout.controls();
        const qint64 under = controlAt(he->pos());
        for (int i = 0; i < controls.size(); ++i)
        {
            if (under >= 0 && controls.at(i).channel == quint32(under))
            {
                QString tip = m_cells.at(i).tip;
                if (m_cells.at(i).value >= 0 && (controls.at(i).isFader() || controls.at(i).turns()))
                    tip += QStringLiteral("<br>") + tr("Now: %1 %").arg(qRound(m_cells.at(i).value * 100.0 / 255.0));
                QToolTip::showText(he->globalPos(), tip, this, toWidget(controls.at(i).rect).toRect());
                return true;
            }
        }
        QToolTip::hideText();
        event->ignore();
        return true;
    }
    return QWidget::event(event);
}

void SurfaceMapView::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    m_elided.clear();
    m_painted.clear();
    m_spilled.clear();
    const double s = scale();
    const QRectF board = toWidget(QRectF(QPointF(0, 0), m_layout.size())).adjusted(-kMargin / 2, -kMargin / 2,
                                                                                   kMargin / 2, kMargin / 2);
    p.setPen(Qt::NoPen);
    p.setBrush(kBoard);
    p.drawRoundedRect(board, 8, 8);

    // The panel's printed groups: an outline round them, the name on its top edge.
    QFont sf = font();
    sf.setPixelSize(qMax(9, int(s * 0.17)));
    sf.setBold(true);
    sf.setCapitalization(QFont::AllUppercase);
    sf.setLetterSpacing(QFont::PercentageSpacing, 104);
    for (const SurfaceLayout::Section &sec : m_layout.sections())
    {
        const QRectF r = toWidget(sec.rect);
        p.setPen(QPen(QColor(0xff, 0xff, 0xff, 46), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r, 6, 6);
        if (sec.label.isEmpty())
            continue;
        // On the outline, a step or two smaller where the name needs it ("FADER BANK" over its four keys).
        QFont fits = sf;
        while (fits.pixelSize() > 8 && QFontMetrics(fits).horizontalAdvance(sec.label) > r.width() - 14)
            fits.setPixelSize(fits.pixelSize() - 1);
        if (QFontMetrics(fits).horizontalAdvance(sec.label) > r.width() - 14)
            fits.setLetterSpacing(QFont::PercentageSpacing, 94);
        p.setFont(fits);
        if (p.fontMetrics().horizontalAdvance(sec.label) > r.width() - 8)
        {
            // Narrower than its name: the name wraps inside the outline, the way a panel prints it.
            p.setPen(kSectionText);
            QFont small = sf;
            small.setPixelSize(qMax(8, int(s * 0.12)));
            small.setLetterSpacing(QFont::PercentageSpacing, 100);
            p.setFont(small);
            p.drawText(r.adjusted(2, 3, -2, 0), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, sec.label);
            continue;
        }
        const QString text = sec.label;
        const double wide = qMin(p.fontMetrics().horizontalAdvance(text) + 8.0, r.width() - 4);
        QRectF chip(r.left() + qMin(6.0, (r.width() - wide) / 2), r.top() - p.fontMetrics().height() / 2.0,
                    wide, p.fontMetrics().height());
        // Keys that start at the outline (the MaizeDMX's) would cover half the name: over it, then.
        for (const SurfaceLayout::Control &c : m_layout.controls())
            if (toWidget(c.rect).adjusted(2, 2, -2, -2).intersects(chip))
            {
                chip.moveBottom(qMax(r.top() - 1, board.top() + chip.height()));
                break;
            }
        p.setPen(Qt::NoPen);
        p.setBrush(kBoard);
        p.drawRect(chip);
        p.setPen(kSectionText);
        p.drawText(chip, Qt::AlignCenter, text);
    }
    paintPrinted(p);
    for (int i = 0; i < m_cells.size(); ++i)
        paintCell(p, i);
    // The control the table has selected.
    const int sel = m_selected >= 0 ? cellIndex(quint32(m_selected)) : -1;
    if (sel >= 0)
    {
        p.setPen(QPen(QColor(0xff, 0xd3, 0x4d), 3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(toWidget(m_layout.controls().at(sel).rect).adjusted(0, 0, 0, 0), 5, 5);
    }
}

QList<int> SurfaceMapView::meterOrder() const
{
    QList<int> out;
    const QList<SurfaceLayout::Printed> &printed = m_layout.printed();
    for (int i = 0; i < printed.size(); ++i)
        if (printed.at(i).kind == QLatin1String("meter"))
            out << i;
    std::stable_sort(out.begin(), out.end(), [&printed](int a, int b) {
        return printed.at(a).rect.left() < printed.at(b).rect.left();
    });
    return out;
}

int SurfaceMapView::litSegments(int level, int segments)
{
    const int v = BoardTransport::mcuMeterValue(level);
    if (v <= 0 || segments < 2)
        return 0;
    // 1-12 over the LEDs under the red one: any light on (more than 0 %) lights the first.
    return qBound(1, int(std::lround(v * (segments - 1) / 12.0)), segments - 1);
}

int SurfaceMapView::meterLit(int strip) const
{
    const QList<int> order = meterOrder();
    if (strip < 0 || strip >= order.size())
        return 0;
    return litSegments(m_meterLevels.value(strip, -1), m_layout.printed().at(order.at(strip)).segments);
}

void SurfaceMapView::setMeterLevels(const QList<int> &levels)
{
    if (levels == m_meterLevels)
        return;
    const QList<int> was = m_meterLevels;
    m_meterLevels = levels;
    // Only the meters that changed are painted again (ten times a second while they move).
    const QList<int> order = meterOrder();
    const QList<SurfaceLayout::Printed> printed = m_layout.printed();
    for (int s = 0; s < order.size(); ++s)
    {
        const SurfaceLayout::Printed &pr = printed.at(order.at(s));
        if (litSegments(was.value(s, -1), pr.segments) != litSegments(levels.value(s, -1), pr.segments))
            update(toWidget(pr.rect).toAlignedRect().adjusted(-2, -2, 2, 2));
    }
}

/* What the board prints and builds in that sends nothing we use: a meter, a
   key of its own (dashed: it works inside the board), a layer key in its
   colour, a screen panel with no job yet. Drawn dimmer than a control. */
void SurfaceMapView::paintPrinted(QPainter &p)
{
    const double s = scale();
    const QList<int> meters = meterOrder();
    QFont f = font();
    f.setPixelSize(qMax(8, int(s * 0.2)));
    p.setFont(f);
    const QList<SurfaceLayout::Printed> printed = m_layout.printed();
    for (int pi = 0; pi < printed.size(); ++pi)
    {
        const SurfaceLayout::Printed &pr = printed.at(pi);
        const QRectF r = toWidget(pr.rect).adjusted(2, 2, -2, -2);
        if (pr.kind == QLatin1String("meter"))
        {
            /* Its LEDs, lowest at the bottom: the top one red, the three
               under it orange, the rest green (the X-Touch's 4 + 3 + 1,
               the P1-M's 8 + 3 + 1). Lit as the board lights them: the
               strip's meter now (setMeterLevels()). */
            const int strip = int(meters.indexOf(pi));
            const int lit = strip >= 0 ? meterLit(strip) : 0;
            const int n = pr.segments;
            p.setPen(Qt::NoPen);
            const double seg = r.height() / double(n);
            for (int k = 0; k < n; ++k)
            {
                const bool on = k < lit;
                const QColor c = k == n - 1 ? (on ? QColor(0xff, 0x3b, 0x30) : QColor(0x6a, 0x2a, 0x2a))
                                 : k >= n - 4 ? (on ? QColor(0xff, 0x9f, 0x1c) : QColor(0x6a, 0x5a, 0x22))
                                              : (on ? QColor(0x3d, 0xdc, 0x6a) : QColor(0x2a, 0x5a, 0x3a));
                p.setBrush(c);
                p.drawRect(QRectF(r.left(), r.bottom() - (k + 1) * seg + 1, r.width(), qMax(1.0, seg - 2)));
            }
            continue;
        }
        if (pr.kind == QLatin1String("strip"))
        {
            // A touch strip's LED column: dots, lowest at the bottom.
            const int n = qMax(4, int(r.height() / qMax(6.0, r.width() * 1.1)));
            const double d = qMin(r.width(), r.height() / n) * 0.7;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x3a, 0x3d, 0x44));
            for (int k = 0; k < n; ++k)
                p.drawEllipse(QPointF(r.center().x(), r.bottom() - (k + 0.5) * r.height() / n), d / 2, d / 2);
            continue;
        }
        QColor fill = kFree;
        QColor text = kFreeText;
        if (pr.kind == QLatin1String("layer") && pr.colour.isValid())
        {
            fill = pr.colour.darker(150);
            text = Qt::white;
        }
        p.setBrush(fill);
        QPen pen(QColor(0xff, 0xff, 0xff, 60), 1);
        if (pr.local)
            pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        if (pr.round)
            p.drawEllipse(r);
        else
            p.drawRoundedRect(r, 4, 4);
        p.setPen(text);
        /* One line, as large as the key's size gives, down to 8 px; then the short word;
           never wrapped through a word or cut with a stop. A key with a name band has it there. */
        const QRectF at = pr.band.isNull() ? r : toWidget(pr.band);
        if (!pr.band.isNull())
            p.setPen(QColor(0xb8, 0xbc, 0xc2));
        const double w = at.width() - (!pr.band.isNull() ? 0 : m_stripBoard ? 2 : 6);
        bool done = false;
        for (const QString &cand : { pr.face, shortFace(pr.face), dropNumber(shortFace(pr.face)) })
        {
            QFont pf = f;
            for (int size = f.pixelSize(); size >= 8 && !done && !cand.isEmpty(); --size)
            {
                pf.setPixelSize(size);
                const QFontMetricsF fm(pf);
                if (fm.horizontalAdvance(cand) > w || (!pr.band.isNull() && size > 8 && fm.ascent() > at.height()))
                    continue;
                p.setFont(pf);
                p.drawText(pr.band.isNull() ? r : at.adjusted(-2, -1, 2, 4),
                           pr.band.isNull() ? int(Qt::AlignCenter) : int(Qt::AlignHCenter | Qt::AlignTop), cand);
                p.setFont(f);
                done = true;
            }
            if (done)
                break;
        }
    }
}

/* What the board prints small by the key as its second job (held with
   Shift): under the key, in the gap the real board leaves there. As large as
   fits, down to 7 px, then its short word; never cut -- the tooltip has it. */
void SurfaceMapView::paintSub(QPainter &p, const SurfaceLayout::Control &c, const QRectF &r)
{
    m_subPainted.remove(c.channel);
    if (c.sub.isEmpty())
        return;
    const double s = scale();
    const double room = r.width() + s * 0.5;
    QFont f = font();
    QString shown = c.sub;
    bool fits = false;
    for (int round = 0; round < 2 && !fits; ++round)
    {
        for (int px = qBound(8, int(s * 0.16), 10); px >= 8; --px)
        {
            f.setPixelSize(px);
            if (QFontMetricsF(f).horizontalAdvance(shown) <= room)
            {
                fits = true;
                break;
            }
        }
        if (!fits)
            shown = shortWord(c.sub);
    }
    if (!fits)
        return;
    const QFontMetricsF fm(f);
    p.save();
    p.setFont(f);
    p.setPen(QColor(0xdc, 0xe1, 0xe8));
    p.drawText(QRectF(r.center().x() - room / 2, r.bottom() + 1, room, fm.height() + 1), Qt::AlignHCenter | Qt::AlignTop, shown);
    p.restore();
    m_subPainted.insert(c.channel, shown);
}

/* A key too small for its words (the APC mini's 7 mm Scene and Track keys) has them
   printed beside it, as the board itself does: to its right, else under it (unless its
   second job is there), on free board only -- never over another control or off the board. */
QRectF SurfaceMapView::freeBeside(const SurfaceLayout::Control &c, const QRectF &r, const QSizeF &need) const
{
    const QRectF board = toWidget(QRectF(QPointF(0, 0), m_layout.size()))
                             .adjusted(-kMargin / 2.0, -kMargin / 2.0, kMargin / 2.0, kMargin / 2.0);
    // Taller than the key: it grows upward, so it stays clear of the words under the next key.
    const qreal y = qMin(r.center().y() - need.height() / 2.0, r.bottom() - need.height());
    QList<QRectF> places = { QRectF(r.right() + 3, y, need.width(), need.height()) };
    if (!m_subPainted.contains(c.channel))
        places << QRectF(r.center().x() - need.width() / 2.0, r.bottom() + 2, need.width(), need.height());
    for (const QRectF &at : std::as_const(places))
    {
        if (!board.contains(at))
            continue;
        bool clear = true;
        for (const SurfaceLayout::Control &o : m_layout.controls())
            if (o.channel != c.channel && at.intersects(toWidget(o.rect)))
            {
                clear = false;
                break;
            }
        if (clear)
            return at;
    }
    return QRectF();
}

/* A key drawn at its real size, its name where the board prints it, under the
   key: the job's words there, as a tape strip over the name would have them,
   else the printed name, dimmer. One line, else two at a space or after a "+",
   from the map's key size down to 8 px; then a shorter form, whole. Nothing
   when none fits: the tooltip and the table have it. */
void SurfaceMapView::paintKeyName(QPainter &p, const SurfaceLayout::Control &c, const QString &words, bool hasJob)
{
    const QRectF band = toWidget(c.band);
    const QString whole = words.isEmpty() ? c.face : words;
    QStringList tries;
    tries << whole;
    if (words.isEmpty())
        tries << shortFace(whole) << dropNumber(whole) << abbreviate(shortFace(whole));
    else
    {
        // "Scene: Stab" keeps its name, never its kind.
        const QString name = words.contains(QStringLiteral(": ")) ? words.section(QStringLiteral(": "), 1) : words;
        tries << name << shortWord(words) << shortWord(name) << words.section(QLatin1Char('+'), -1)
              << name.section(QLatin1Char(' '), 0, 0) << abbreviate(name);
    }
    // A mark alone ("◀" of "◀ Song") says something else: never the short form of a word.
    static const QRegularExpression said(QStringLiteral("[\\p{L}\\p{N}]"));
    if (whole.contains(said))
        tries.removeIf([](const QString &t) { return !t.contains(said); });
    tries.removeAll(QString());
    tries.removeDuplicates();
    QFont f = font();
    f.setBold(hasJob);
    const int startPx = qBound(8, int(scale() * 0.17), 13);
    for (const QString &cand : std::as_const(tries))
    {
        QString two = cand;
        const int plus = int(two.indexOf(QLatin1Char('+')));
        const int space = int(two.indexOf(QLatin1Char(' ')));
        if (plus > 0 && plus < two.size() - 1)
            two.insert(plus + 1, QLatin1Char('\n'));
        else if (space > 0)
            two[space] = QLatin1Char('\n');
        for (int px = startPx; px >= 8; --px)
        {
            f.setPixelSize(px);
            const QFontMetricsF fm(f);
            for (const QString &text : { cand, two })
            {
                const QStringList lines = text.split(QLatin1Char('\n'));
                qreal wide = 0;
                for (const QString &l : lines)
                    wide = qMax(wide, fm.horizontalAdvance(l));
                // The letters fit the gap; the font's own leading may stand over it.
                const qreal high = fm.ascent() + (lines.size() - 1) * fm.height();
                if (wide > band.width() || high > band.height() + 1.5)
                    continue;
                p.setFont(f);
                p.setPen(hasJob ? QColor(Qt::white) : kFreeText);
                p.drawText(QRectF(band.left(), band.top() - 1, band.width(), qMax(band.height(), high + fm.descent() + 2)),
                           Qt::AlignHCenter | Qt::AlignTop, text);
                const QString shown = lines.join(QLatin1Char(' '));
                markCut(c.channel, shown, shown, f, band.width());
                return;
            }
        }
    }
    m_painted.insert(c.channel, QString());
}

void SurfaceMapView::paintCell(QPainter &p, int i)
{
    const SurfaceLayout::Control &c = m_layout.controls().at(i);
    const Cell &cell = m_cells.at(i);
    const double s = scale();
    const QRectF r = toWidget(c.rect).adjusted(2, 2, -2, -2);
    const bool lit = isHeld(i) || (cell.movedAt >= 0 && m_clock.elapsed() - cell.movedAt < kHighlightMs);
    paintSub(p, c, r);

    QColor fill;
    QColor text = Qt::white;
    switch (cell.group)
    {
        case Desk: fill = cell.role.isEmpty() ? kDeskJob : roleColour(cell.role); break;
        case Board: fill = cell.role.isEmpty() ? kBoardOwn : roleColour(cell.role); break;
        case Show: fill = kShow; break;
        case Free: fill = kFree; text = kFreeText; break;
        case Page:
            fill = cell.colour.isValid() ? cell.colour : kPage;
            // Words dark on a light colour (white, amber).
            if (fill.lightness() > 150)
                text = QColor(0x1a, 0x1a, 0x1a);
            break;
    }
    if (!fill.isValid())
        fill = kBoardOwn;
    QColor edge = cell.group == Free ? kFreeEdge : fill.lighter(165);
    if (cell.dim)
    {
        // It has a job, not where the show is now: outlined in its colour, the words as clear.
        edge = fill;
        fill = QColor((kBoard.red() * 3 + fill.red() * 2) / 5, (kBoard.green() * 3 + fill.green() * 2) / 5,
                      (kBoard.blue() * 3 + fill.blue() * 2) / 5);
        text = QColor(0xe6, 0xe9, 0xee);
    }

    if (c.kind == SurfaceLayout::Indicator)
    {
        /* A light only, never a knob: a small lamp in a dark bezel, lit as
           last sent, with a glow when it is on. A knob is a big disc with an
           arc; this is none of that. */
        const double d = qMin(r.width(), r.height()) * 0.55;
        const QRectF dot(r.center().x() - d / 2, r.center().y() - d / 2, d, d);
        const bool on = cell.lamp > 0;
        const QColor lamp(0xff, 0xb0, 0x20);
        if (on)
        {
            QRadialGradient glow(dot.center(), d * 1.1);
            glow.setColorAt(0, QColor(lamp.red(), lamp.green(), lamp.blue(), 150));
            glow.setColorAt(1, QColor(lamp.red(), lamp.green(), lamp.blue(), 0));
            p.setPen(Qt::NoPen);
            p.setBrush(glow);
            p.drawEllipse(dot.center(), d * 1.1, d * 1.1);
        }
        p.setPen(QPen(QColor(0x15, 0x15, 0x15), 2));
        p.setBrush(on ? lamp : QColor(0x3a, 0x3a, 0x3a));
        p.drawEllipse(dot);
        return;
    }

    p.setPen(lit ? QPen(kHighlight, 3) : QPen(edge, cell.group == Free ? 1 : 2));
    p.setBrush(fill);

    QRectF textRect = r.adjusted(3, 2, -3, -2);
    if (c.turns())
    {
        // A knob or an encoder: a round cap filling its place, its value as an arc round it.
        const double d = qMin(r.width(), r.height()) - 4;
        const QRectF disc(r.center().x() - d / 2, r.center().y() - d / 2, d, d);
        p.drawEllipse(disc);
        if (cell.value >= 0)
        {
            p.setPen(QPen(kHighlight, 2));
            const int span = -int(cell.value / 255.0 * 270 * 16);
            p.drawArc(disc.adjusted(-2, -2, 2, 2), 225 * 16, span);
            const double ang = (225 - cell.value / 255.0 * 270) * M_PI / 180.0;
            // The needle is a tick at the rim on a board of knobs, so the knob's name in the middle stays clear of it.
            const QPointF dir(std::cos(ang), -std::sin(ang));
            p.drawLine(disc.center() + (m_stripBoard ? QPointF() : dir * d * 0.32), disc.center() + dir * d * 0.42);
        }
        textRect = disc.adjusted(d * 0.12, d * 0.12, -d * 0.12, -d * 0.12);
        if (d < 34)
            textRect = QRectF();
    }
    else if (c.isFader())
    {
        // A fader: its slot, and the cap where the board last put it.
        p.drawRoundedRect(r, 4, 4);
        const bool vertical = c.kind == SurfaceLayout::Fader;
        const double v = cell.value >= 0 ? cell.value / 255.0 : 0.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 110));
        // True to scale: the fader's place is its cap's travel, so at either end half the cap stands past it.
        const QSizeF cap = vertical && m_layout.unitMm() > 0 ? m_layout.faderCapMm() * (s / m_layout.unitMm()) : QSizeF();
        QRectF slot = !cap.isEmpty() ? QRectF(r.center().x() - 2, r.top(), 4, r.height())
                    : vertical ? QRectF(r.center().x() - 3, r.top() + s * 0.9, 6, r.height() - s * 1.5)
                               : QRectF(r.left() + 8, r.center().y() + 4, r.width() - 16, 5);
        p.drawRoundedRect(slot, 3, 3);
        p.setBrush(lit ? kHighlight : QColor(0xe0, 0xe0, 0xe0));
        if (!cap.isEmpty())
        {
            const QRectF at(r.center().x() - cap.width() / 2, slot.bottom() - v * slot.height() - cap.height() / 2,
                            cap.width(), cap.height());
            QLinearGradient metal(at.topLeft(), at.bottomLeft());
            metal.setColorAt(0, QColor(0xf0, 0xf0, 0xf0));
            metal.setColorAt(0.5, QColor(0x9a, 0x9d, 0xa2));
            metal.setColorAt(1, QColor(0xe2, 0xe2, 0xe2));
            p.setBrush(lit ? QBrush(kHighlight) : QBrush(metal));
            p.drawRoundedRect(at, 3, 3);
            p.setPen(QPen(QColor(0x20, 0x20, 0x20), 1));
            p.drawLine(QPointF(at.left() + 1, at.center().y()), QPointF(at.right() - 1, at.center().y()));
            p.setPen(Qt::NoPen);
        }
        else
        {
            p.setPen(QPen(QColor(0x20, 0x20, 0x20), 1));       // its edge: seen on a white strip too
            p.drawRect(vertical ? QRectF(r.left() + r.width() * 0.2, slot.bottom() - v * slot.height() - 4, r.width() * 0.6, 8)
                                : QRectF(slot.left() + v * slot.width() - 4, slot.top() - 6, 8, 17));
        }
        textRect = vertical ? QRectF(r.left() + 2, r.top() + 2, r.width() - 4, s * 0.85)
                            : QRectF(r.left() + 2, r.top() + 1, r.width() - 4, r.height() / 2);
        // A mixer board's strip name has a band of its own above the slot (the job of the strip, whole).
        if (!c.band.isNull())
            textRect = toWidget(c.band).adjusted(1, 0, -1, 0);
    }
    else if (c.shape == SurfaceLayout::Round)
    {
        const double d = qMin(r.width(), r.height());
        const QRectF disc(r.center().x() - d / 2, r.center().y() - d / 2, d, d);
        p.drawEllipse(disc);
        textRect = d < 30 ? QRectF() : disc.adjusted(d * 0.1, d * 0.1, -d * 0.1, -d * 0.1);
    }
    else
    {
        const double rad = qMin(4.0, qMin(r.width(), r.height()) / 3);
        if (c.cap.isEmpty())
            p.drawRoundedRect(r, rad, rad);
        else
            p.drawPath(capPath(r, c.cap, rad));
    }

    /* A mixer board's strip key keeps its words clear of its light (UX-34):
       the dot's width is not theirs, whether it is lit yet or not. */
    const SurfaceLayout::Strips &strips = m_layout.strips();
    const bool stripKey = strips.sel.contains(c.channel) || strips.mute.contains(c.channel)
                          || strips.solo.contains(c.channel) || strips.rec.contains(c.channel);
    // The light: what the app last sent the board.
    if (c.lamp != SurfaceLayout::NoLamp && cell.lamp >= 0)
    {
        QColor led;
        if (m_layout.lampsOnOff())
            led = cell.lamp > 0 ? QColor(0xe5, 0x39, 0x35) : QColor(0x20, 0x20, 0x20);   // on, as the device's own colour
        else if (c.lamp == SurfaceLayout::Rgb && m_layout.hasLampColours())
            led = m_layout.lampColour(uchar(cell.lamp));
        else
            led = cell.lamp > 0 ? QColor::fromHsv(45, 200, qBound(90, 90 + cell.lamp * 165 / 255, 255))
                                : QColor(0x20, 0x20, 0x20);
        // Drawn to scale, a key under 20 mm wide is as small (the P1-M's transport row).
        const bool small = m_layout.unitMm() > 0 && !c.isFader() && c.rect.width() * m_layout.unitMm() < 20;
        if (m_stripBoard && (stripKey || small || c.shape == SurfaceLayout::Panel || (!c.band.isNull() && !c.isFader())))
        {
            /* A strip key is too small for a dot beside its word: it is lit as a ring round the key
               (nothing when dark), so the word has the whole key. */
            if (cell.lamp > 0)
            {
                p.setPen(QPen(led, 2));
                p.setBrush(Qt::NoBrush);
                if (c.shape == SurfaceLayout::Round)
                    p.drawEllipse(r.adjusted(1, 1, -1, -1));
                else
                    p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 3, 3);
            }
        }
        else
        {
            const double d = qMin(qMax(5.0, s * 0.16), r.height() * 0.45);
            p.setPen(QPen(QColor(0, 0, 0, 160), 1));
            p.setBrush(led);
            p.drawEllipse(QRectF(r.right() - d - 2, r.top() + 2, d, d));
        }
    }

    // A name band over the key is spare room: used only when the words don't fit on the key.
    const bool bandAbove = !c.band.isNull() && c.band.bottom() <= c.rect.top() + 1e-6;
    // The words: the role's in the role's look; else the job, the face small.
    p.setPen(text);
    QFont f = font();
    const bool roleLook = !cell.role.isEmpty() && (cell.group == Desk || cell.group == Board);
    // The control's words stay (bench 2026-11-27: a moved fader lost its name
    // to its percentage); the value is its own small number, under the slot.
    const QString words = wordsOf(i);
    const QString valueWords = valueTextOf(i);
    if (!valueWords.isEmpty() && c.isFader()
        && !(cell.group == Desk && cell.role == QLatin1String("gm") && m_doc->deskRecord() != nullptr
             && m_doc->deskRecord()->grandMasterWaiting()))
    {
        QFont vf = font();
        vf.setPixelSize(qMax(9, int(s * 0.2)));
        p.setFont(vf);
        const bool vertical = c.kind == SurfaceLayout::Fader;
        // Under a true-to-scale fader: clear of its cap at the bottom.
        const double capMm = m_layout.unitMm() > 0 ? m_layout.faderCapMm().height() : 0;
        const double under = r.bottom() + (capMm > 0 ? capMm / 2 * s / m_layout.unitMm() : 0) + 2;
        // Never on the keys under it (the PMJ leaves 5 mm there).
        double room = s * 0.45;
        for (const SurfaceLayout::Control &o : m_layout.controls())
        {
            const QRectF orr = toWidget(o.rect);
            if (orr.top() >= under && orr.left() < r.right() && orr.right() > r.left())
                room = qMin(room, orr.top() - under);
        }
        const QRectF at = vertical && capMm > 0 ? QRectF(r.center().x() - s * 0.6, under, s * 1.2, room)
                        : vertical ? QRectF(r.left(), r.bottom() - s * 0.55, r.width(), s * 0.5)
                                   : QRectF(r.left() + 2, r.bottom() - s * 0.4, r.width() - 4, s * 0.38);
        p.drawText(at, Qt::AlignCenter, valueWords);
        p.setPen(text);
    }
    if (!c.band.isNull() && !c.isFader() && !(bandAbove && fitsOnKey(font(), words.isEmpty() ? c.face : words, textRect, r, roleLook)))
    {
        paintKeyName(p, c, words, roleLook || !words.isEmpty());
        return;
    }
    /* A key smaller than half a grid unit each way (a 7 mm key) cannot hold a word at
       the map's key size: words that do not fit on it go beside it (freeBeside()), on one
       line, else on two broken at a space or after a "+", from the key size down to 8 px. */
    const bool tinyKey = !c.isFader() && !c.turns() && c.shape != SurfaceLayout::Round
                         && c.rect.width() <= 0.45 && c.rect.height() <= 0.45;
    auto drawBeside = [&](const QString &shown, bool bold) {
        if (!tinyKey || shown.isEmpty())
            return false;
        QString two = shown;
        if (two.contains(QLatin1Char('+')))
            two.replace(QLatin1Char('+'), QStringLiteral("+\n"));
        else if (two.indexOf(QLatin1Char(' ')) > 0)
            two[two.indexOf(QLatin1Char(' '))] = QLatin1Char('\n');
        QFont bf = font();
        bf.setBold(bold);
        for (int size = qMax(8, int(s * 0.2)); size >= 8; --size)
        {
            bf.setPixelSize(size);
            const QFontMetricsF fm(bf);
            for (int n = 0; n < (two == shown ? 1 : 2); ++n)
            {
                const QString &lines = n == 0 ? shown : two;
                qreal wide = 0;
                const QStringList parts = lines.split(QLatin1Char('\n'));
                for (const QString &l : parts)
                    wide = qMax(wide, fm.horizontalAdvance(l));
                const QRectF at = freeBeside(c, r, QSizeF(wide + 2, fm.lineSpacing() * parts.size() + 1));
                if (at.isNull())
                    continue;
                p.save();
                p.setFont(bf);
                p.setPen(QColor(0xdc, 0xe1, 0xe8));
                const bool right = at.left() > r.right();
                p.drawText(at, (right ? Qt::AlignLeft : Qt::AlignHCenter) | Qt::AlignVCenter, lines);
                p.restore();
                const QString painted = parts.join(QLatin1Char(' '));
                m_spilled.insert(c.channel, at);
                markCut(c.channel, painted, painted, bf, wide + 2);
                return true;
            }
        }
        return false;
    };
    /* A mixer board's small keys and screen panels: the label is the size of the board's
       printed keys (the map's key size, never under 8 px), one line, stepped down a pixel
       at a time to fit its key. A bound job that still does not fit is its short word
       (shortWord(): a hand-made table, any board's), then its first word, then that cut
       to what fits with a stop; never the printed legend. A key with no job shows what the
       board prints on it (or its name) if that fits, else nothing: the tooltip and the
       table say the rest. */
    if (!c.isFader() && !c.turns() && !textRect.isEmpty())
    {
        const int startPx = qMax(8, int(s * 0.2));
        // A board with a mixer's keys keeps them as they were; any other board leaves its key's edge clear.
        const double w = r.width() - (m_stripBoard ? 2.0 : qBound(3.0, r.width() * 0.1, 8.0));
        auto fontFor = [&](const QString &text, int *px) {
            QFont tf = font();
            // As large as fits; a job's words bold, unless plain ones are 3 px larger; a printed name plain.
            int plain = 0;
            for (int size = startPx; size >= 8; --size)
            {
                tf.setPixelSize(size);
                tf.setBold(false);
                if (plain == 0 && QFontMetricsF(tf).horizontalAdvance(text) <= w)
                    plain = size;
                tf.setBold(cell.group != Free);
                if (plain >= size + 3)
                    break;
                if (QFontMetricsF(tf).horizontalAdvance(text) <= w)
                {
                    *px = size;
                    return tf;
                }
            }
            if (plain > 0)
            {
                tf.setBold(false);
                tf.setPixelSize(plain);
                *px = plain;
                return tf;
            }
            *px = 0;
            tf.setPixelSize(8);
            return tf;
        };
        auto draw = [&](const QString &shown, const QFont &tf) {
            p.setFont(tf);
            p.drawText(r, Qt::AlignCenter, shown);
            markCut(c.channel, shown, shown, tf, w + 2);
        };
        /* A board whose keycaps are the owner's own (the PMJ): the map matches the board, so the key
           reads what is printed on it ("Seq", "O") and its job is a small caption under it ("Blind",
           "Blackout", "coming"), never the job in place of the face. */
        if (m_layout.keySurface() == SurfaceLayout::Keycap && !m_stripBoard && !roleLook && !tinyKey && !c.face.isEmpty())
        {
            QString sub = words;
            if (sub.startsWith(c.face + QStringLiteral(": ")))
                sub = sub.mid(c.face.size() + 2);
            if (sub.compare(c.face, Qt::CaseInsensitive) == 0 || sub.startsWith(c.face + QLatin1Char(' ')))
                sub.clear();
            const int facePx = qMax(8, int(s * 0.2));
            QFont ff = font();
            int fpx = 0;
            for (int size = facePx; size >= 8; --size)
            {
                ff.setPixelSize(size);
                if (QFontMetricsF(ff).horizontalAdvance(c.face) <= w)
                {
                    fpx = size;
                    break;
                }
            }
            if (fpx > 0)
            {
                const QRectF faceRect = sub.isEmpty() ? r : QRectF(r.left(), r.top(), r.width(), r.height() * 0.6);
                p.setFont(ff);
                p.drawText(faceRect, Qt::AlignCenter, c.face);
                markCut(c.channel, c.face, c.face, ff, w + 2);
                if (!sub.isEmpty())
                {
                    QFont sf = font();
                    const QRectF subRect(r.left(), r.top() + r.height() * 0.55, r.width(), r.height() * 0.38);
                    for (const QString &cand : { sub, shortWord(sub) })
                    {
                        bool fit = false;
                        for (int size = qMax(10, int(s * 0.17)); size >= 10; --size)
                        {
                            sf.setPixelSize(size);
                            fit = QFontMetricsF(sf).horizontalAdvance(cand) <= w;
                            if (fit)
                                break;
                        }
                        if (fit)
                        {
                            p.setFont(sf);
                            QColor sc = text;
                            sc.setAlpha(210);
                            p.setPen(sc);
                            p.drawText(subRect, Qt::AlignHCenter | Qt::AlignTop, cand);
                            m_subPainted.insert(c.channel, cand);
                            break;
                        }
                    }
                }
                return;
            }
        }
        const QString read = words.isEmpty() ? c.face : words;
        int px = 0;
        QFont tf = fontFor(read, &px);
        if (px > 0 && !roleLook)
        {
            draw(read, tf);
            return;
        }
        if (px == 0 && !m_stripBoard && !roleLook)
        {
            /* Any other board: the whole word, else its short word (a bound job's, or the
               printed name's), else that without its number, else its first word; never a
               stub with a stop, and nothing at all when none fits (the tooltip has it). */
            QStringList tries;
            if (!words.isEmpty())
            {
                /* "Scene: Stab" keeps its NAME ("Stab"), never its kind ("Scene:"). */
                const QString name = words.contains(QStringLiteral(": ")) ? words.section(QStringLiteral(": "), 1) : words;
                tries << shortWord(words) << name << shortWord(name) << name.section(QLatin1Char(' '), 0, 0) << abbreviate(name);
            }
            else
            {
                const QString tail = c.face.section(QLatin1Char(' '), -1);
                const bool hasDigit = tail.contains(QRegularExpression(QStringLiteral("\\d")));
                // Pads and long-named keys in a row: the number says which ("1-2", "3") more than the word does.
                if (hasDigit && c.face.contains(QLatin1Char(' ')) && (tail.contains(QLatin1Char('-')) || dropNumber(c.face).size() >= 5))
                    tries << shortFace(c.face) << tail;
                tries << shortFace(c.face) << dropNumber(shortFace(c.face)) << shortFace(dropNumber(c.face)) << dropNumber(c.face)
                      << (c.legend.isEmpty() ? QString() : c.legend) << abbreviate(shortFace(c.face))
                      << abbreviate(dropNumber(c.face)) << c.face.section(QLatin1Char(' '), -1) << c.face.left(1);
            }
            // A tiny key: its whole words beside it first, then each shorter form on it, else beside it.
            if (tinyKey)
                tries.prepend(read);
            for (const QString &cand : std::as_const(tries))
            {
                if (cand.isEmpty())
                    continue;
                tf = fontFor(cand, &px);
                if (px > 0)
                {
                    draw(cand, tf);
                    return;
                }
                if (drawBeside(cand, false))
                    return;
            }
            if (c.face.size() <= 2 && words.isEmpty())
            {
                // A glyph on a tiny key ("◀"): drawn at the smallest size, the key is its word.
                tf = font();
                tf.setPixelSize(8);
                draw(c.face, tf);
                return;
            }
            m_painted.insert(c.channel, QString());
            return;
        }
        if (px == 0 && !roleLook)
        {
            if (!words.isEmpty())
            {
                const QString shortForm = shortWord(words);
                tf = fontFor(shortForm, &px);
                if (px > 0)
                {
                    draw(shortForm, tf);
                    return;
                }
                const QString first = shortForm.section(QLatin1Char(' '), 0, 0);
                tf = fontFor(first, &px);
                if (px > 0)
                {
                    draw(first, tf);
                    return;
                }
                for (int n = int(first.size()) - 1; n >= 2; --n)
                {
                    const QString cand = first.left(n) + QLatin1Char('.');
                    tf = fontFor(cand, &px);
                    if (px > 0)
                    {
                        draw(cand, tf);
                        return;
                    }
                }
                m_painted.insert(c.channel, QString());
                return;
            }
            const QString legend = c.legend.isEmpty() ? c.face : c.legend;
            const QRectF lr = r.adjusted(0, 1, 0, -1);
            tf = fontFor(legend, &px);
            if (px > 0 && QFontMetricsF(tf).horizontalAdvance(legend) <= lr.width() - 2)
            {
                p.setFont(tf);
                p.drawText(lr, Qt::AlignCenter, legend);
                markCut(c.channel, legend, legend, tf, lr.width());
            }
            else
                m_painted.insert(c.channel, QString());
            return;
        }
    }
    if (roleLook)
    {
        f.setBold(true);
        // A fader's name band is one line high, a key's face has room round its word.
        const double fill = c.isFader() && !c.band.isNull() ? 0.75 : 0.5;
        f.setPixelSize(qMax(11, int(qMin(textRect.height() * fill, s * 0.34))));
        f = fitted(f, words, textRect.width());
        // A tiny key ("Shift+STOP" on the APC mini's 7 mm Scene 8): the words whole, beside it.
        if (QFontMetricsF(f).horizontalAdvance(words) > textRect.width() && drawBeside(words, true))
            return;
        if (QFontMetricsF(f).horizontalAdvance(words) > textRect.width())
        {
            /* A small key ("Shift+STOP"): on two lines, broken
               after the "+", a step smaller before anything is cut. */
            QString two = QString(words).replace(QLatin1Char('+'), QStringLiteral("+ "));
            f = fitted(f, two, textRect.width());
            /* A line still wider than the key at the smallest size (a font
               wider than the Mac's): the job's own word alone ("STOP"), whole;
               the tooltip says the rest. Never a cut word. */
            bool tooWide = false;
            for (const QString &w : two.split(QLatin1Char(' '), Qt::SkipEmptyParts))
                tooWide = tooWide || QFontMetricsF(f).horizontalAdvance(w) > textRect.width() + 0.5;
            if (tooWide && words.contains(QLatin1Char('+')))
            {
                const QString alone = words.section(QLatin1Char('+'), -1);
                QFont af = fittedLine(f, alone, textRect.width());
                p.setFont(af);
                p.drawText(textRect, Qt::AlignCenter, alone);
                markCut(c.channel, alone, alone, af, textRect.width());
                return;
            }
            while (f.pixelSize() > 8
                   && QFontMetricsF(f).boundingRect(textRect, Qt::TextWordWrap, two).height() > textRect.height() + 0.5)
                f.setPixelSize(f.pixelSize() - 1);
            /* A key too short for two lines even at the smallest size (the
               APC40's STOP ALL CLIPS at 1024 px): the words keep their
               lines and stand over the key's top and bottom edge into the
               free space beside it, never onto another control, rather than
               go unpainted. */
            QRectF twoRect = textRect;
            const qreal need = QFontMetricsF(f).boundingRect(textRect, Qt::TextWordWrap, two).height() + 1.0;
            if (need > textRect.height() + 0.5)
            {
                // The free band over and under the key: up to the nearest control in its column.
                qreal top = rect().top(), bottom = rect().bottom();
                for (const SurfaceLayout::Control &o : m_layout.controls())
                {
                    if (o.channel == c.channel)
                        continue;
                    const QRectF orr = toWidget(o.rect);
                    if (orr.right() <= textRect.left() || orr.left() >= textRect.right())
                        continue;
                    if (orr.bottom() <= r.top() + 0.5)
                        top = qMax(top, orr.bottom() + 1.0);
                    else if (orr.top() >= r.bottom() - 0.5)
                        bottom = qMin(bottom, orr.top() - 1.0);
                }
                if (bottom - top >= need)
                {
                    const qreal y = qBound(top, r.center().y() - need / 2.0, bottom - need);
                    twoRect = QRectF(textRect.left(), y, textRect.width(), need);
                    m_spilled.insert(c.channel, twoRect);
                }
            }
            p.setFont(f);
            p.drawText(twoRect, Qt::AlignCenter | Qt::TextWordWrap, two);
            const bool tall = QFontMetricsF(f).boundingRect(twoRect, Qt::TextWordWrap, two).height() > twoRect.height() + 0.5;
            markCut(c.channel, tall ? QString() : two, two, f, textRect.width());
        }
        else
        {
            p.setFont(f);
            p.drawText(textRect, Qt::AlignCenter, words);
            markCut(c.channel, words, words, f, textRect.width());
        }
        if (cell.group == Desk && cell.role == QLatin1String("gm") && m_doc->deskRecord() != nullptr
            && m_doc->deskRecord()->grandMasterWaiting())
        {
            // Q316: the pick-up, beside the fader.
            QFont h = font();
            h.setPixelSize(qMax(9, int(s * 0.2)));
            p.setFont(h);
            p.drawText(QRectF(r.left(), r.bottom() - s * 0.9, r.width(), s * 0.8), Qt::AlignCenter | Qt::TextWordWrap,
                       tr("Pick up"));
        }
        return;
    }
    const int px = qMax(9, int(s * 0.2));
    f.setPixelSize(px);
    const QString face = c.face;
    // A job that is the control's own name ("Looks" on the PMJ's Looks key) once.
    QString jobWords = words;
    if (!c.turns() && jobWords.compare(face, Qt::CaseInsensitive) == 0)
        jobWords.clear();
    if (c.turns())
    {
        // Under a knob: one line, its job if it has one, else its name.
        QString one = jobWords.isEmpty() ? face : jobWords;
        // A small cap with a long name: its number is enough ("Knob 3" is "3").
        if (QFontMetricsF(f).horizontalAdvance(one) > textRect.width() && jobWords.isEmpty()
            && one.section(QLatin1Char(' '), -1).toInt() > 0)
            one = one.section(QLatin1Char(' '), -1);
        f.setBold(!jobWords.isEmpty());
        f = fitted(f, one, textRect.width());
        p.setFont(f);
        QString shown = QFontMetricsF(f).elidedText(one, Qt::ElideRight, textRect.width());
        if (!m_stripBoard && QFontMetricsF(f).horizontalAdvance(one) > textRect.width())
        {
            // Never a stub with a stop: the short word, else its number, else nothing.
            shown.clear();
            for (const QString &cand : { shortFace(one), dropNumber(one), one.section(QLatin1Char(' '), -1) })
                if (!cand.isEmpty() && QFontMetricsF(f).horizontalAdvance(cand) <= textRect.width())
                {
                    shown = cand;
                    break;
                }
        }
        p.drawText(textRect, Qt::AlignCenter, shown);
        if (!textRect.isEmpty())
            markCut(c.channel, shown, one, f, textRect.width());
        return;
    }
    if (textRect.isEmpty())
        return;     // too small to write on: the tooltip and the table say it
    /* A mixer board's control: its job only (the table has its name): one
       line a step smaller at a time, else two lines, before anything is cut. */
    if (m_stripBoard && !jobWords.isEmpty())
    {
        f.setBold(true);
        const Qt::Alignment vAlign = c.isFader() ? Qt::AlignTop : Qt::AlignVCenter;
        QFont one = fittedLine(f, jobWords, textRect.width());
        if (QFontMetricsF(one).horizontalAdvance(jobWords) <= textRect.width() || !jobWords.contains(QLatin1Char(' ')))
        {
            p.setFont(one);
            p.drawText(textRect, Qt::AlignHCenter | vAlign, jobWords);
            markCut(c.channel, jobWords, jobWords, one, textRect.width());
            return;
        }
        f = fitted(f, jobWords, textRect.width());
        while (f.pixelSize() > 8
               && QFontMetricsF(f).boundingRect(textRect, Qt::TextWordWrap, jobWords).height() > textRect.height() + 0.5)
            f.setPixelSize(f.pixelSize() - 1);
        p.setFont(f);
        p.drawText(textRect, Qt::AlignHCenter | vAlign | Qt::TextWordWrap, jobWords);
        const bool tall = QFontMetricsF(f).boundingRect(textRect, Qt::TextWordWrap, jobWords).height()
                          > textRect.height() + 0.5;
        markCut(c.channel, tall ? QString() : jobWords, jobWords, f, textRect.width());
        return;
    }
    if (textRect.height() < px * 2.4 && !jobWords.isEmpty())
    {
        // A thin key: one line, the job.
        f.setBold(true);
        f = m_stripBoard ? fittedLine(f, jobWords, textRect.width()) : fitted(f, jobWords, textRect.width());
        p.setFont(f);
        const QString shown = QFontMetricsF(f).elidedText(jobWords, Qt::ElideRight, textRect.width());
        p.drawText(textRect, Qt::AlignCenter, shown);
        markCut(c.channel, shown, jobWords, f, textRect.width());
        return;
    }
    if (jobWords.isEmpty())
    {
        f = m_stripBoard ? fittedLine(f, face, textRect.width()) : fitted(f, face, textRect.width());
        p.setFont(f);
        if (textRect.height() < px * 2.4)
        {
            // A thin key: one line, its first word where the rest has no room ("Master fader"), never cut through a letter.
            const QFontMetricsF fm(f);
            const QString first = face.section(QLatin1Char(' '), 0, 0);
            const bool less = fm.horizontalAdvance(face) > textRect.width() && fm.horizontalAdvance(first) <= textRect.width();
            const QString shown = less ? first : fm.elidedText(face, Qt::ElideRight, textRect.width());
            p.drawText(textRect, Qt::AlignCenter, shown);
            markCut(c.channel, shown, face, f, textRect.width());
            return;
        }
        p.drawText(textRect, Qt::AlignCenter | Qt::TextWordWrap, face);
        markCut(c.channel, face, face, f, textRect.width());
        return;
    }
    // Two lines: the face small at the top, the job under it.
    QFont small = f;
    small.setPixelSize(qMax(8, px - 2));
    p.setFont(small);
    const QFontMetricsF sm(small);
    QRectF top(textRect.left(), textRect.top(), textRect.width(), sm.height());
    QString faceShown = sm.elidedText(face, Qt::ElideRight, top.width());
    if (!m_stripBoard && sm.horizontalAdvance(face) > top.width())
    {
        // "Strip 1" in a narrow strip: the short word, its number alone, never a stub.
        faceShown.clear();
        for (const QString &cand : { shortFace(face), dropNumber(face), face.section(QLatin1Char(' '), -1) })
            if (!cand.isEmpty() && sm.horizontalAdvance(cand) <= top.width())
            {
                faceShown = cand;
                break;
            }
    }
    p.drawText(top, Qt::AlignLeft | Qt::AlignTop, faceShown);
    f.setBold(true);
    QString jobShown = jobWords;
    if (!m_stripBoard)
    {
        /* A narrow strip's job: its words if each fits at the smallest size, else the short word
           (Saturation, Sat), else the name of "Kind: Name", else its consonants; never a word cut. */
        const QString name = jobWords.contains(QStringLiteral(": ")) ? jobWords.section(QStringLiteral(": "), 1) : jobWords;
        QFont tf = f;
        tf.setPixelSize(8);
        auto fits = [&](const QString &t) {
            for (const QString &w : t.split(QLatin1Char(' '), Qt::SkipEmptyParts))
                if (QFontMetricsF(tf).horizontalAdvance(w) > textRect.width())
                    return false;
            return true;
        };
        if (!fits(jobWords))
            for (const QString &cand : { shortWord(jobWords), name, shortWord(name), abbreviate(shortWord(name)) })
                if (!cand.isEmpty() && fits(cand))
                {
                    jobShown = cand;
                    break;
                }
    }
    f = fitted(f, jobShown, textRect.width());
    p.setFont(f);
    const QRectF rest(textRect.left(), top.bottom(), textRect.width(), textRect.bottom() - top.bottom());
    const QFontMetricsF fm(f);
    // Elided to the lines that fit; the tooltip has it whole.
    const int lines = qMax(1, int(rest.height() / fm.height()));
    QString shown = jobShown;
    if (fm.boundingRect(rest, Qt::TextWordWrap, jobShown).height() > rest.height() + 0.5)
        shown = fm.elidedText(jobShown, Qt::ElideRight, rest.width() * lines - fm.averageCharWidth() * 2);
    p.drawText(rest, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, shown);
    markCut(c.channel, shown, jobShown, f, textRect.width());
}


/*****************************************************************************
 * SurfaceControlTable
 *****************************************************************************/

namespace
{
/** A cell that sorts by what a person reads: "Clip 1-2" before "Clip 1-10". */
class SortItem final : public QTableWidgetItem
{
public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem &other) const override
    {
        static QCollator collator = []() {
            QCollator c;
            c.setNumericMode(true);
            c.setCaseSensitivity(Qt::CaseInsensitive);
            return c;
        }();
        // The layout's own order breaks a tie, so a sort is stable.
        const int cmp = collator.compare(text(), other.text());
        return cmp != 0 ? cmp < 0 : data(Qt::UserRole + 1).toInt() < other.data(Qt::UserRole + 1).toInt();
    }
};
}

QStringList SurfaceControlTable::columns()
{
    return { tr("Control"), tr("Page"), tr("Job"), tr("Lamp"), tr("Picks up"), tr("Kept") };
}

SurfaceControlTable::SurfaceControlTable(SurfaceMapView *view, QWidget *parent)
    : QWidget(parent)
    , m_view(view)
    , m_table(new QTableWidget(this))
    , m_filter(new QLineEdit(this))
{
    setObjectName(QStringLiteral("surfaceTable%1").arg(view->universe()));
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    m_filter->setObjectName(QStringLiteral("surfaceTableFilter%1").arg(view->universe()));
    m_filter->setPlaceholderText(tr("Filter the controls (a name, a job, a page)"));
    m_filter->setClearButtonEnabled(true);
    m_filter->setAccessibleName(tr("Filter the controls"));
    v->addWidget(m_filter);

    m_table->setObjectName(QStringLiteral("surfaceTableView%1").arg(view->universe()));
    m_table->setColumnCount(columns().size());
    m_table->setHorizontalHeaderLabels(columns());
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);      // the job has the room
    m_table->setColumnWidth(0, 170);
    m_table->setColumnWidth(1, 110);
    m_table->setColumnWidth(3, 70);
    m_table->setColumnWidth(4, 90);
    m_table->horizontalHeader()->setSortIndicatorShown(true);
    m_table->setMinimumHeight(120);
    m_table->setMaximumHeight(220);
    m_table->setAccessibleName(tr("What each control does"));
    v->addWidget(m_table);

    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) { setFilter(t); });
    // A person's sort is kept when the rows are read again.
    connect(m_table->horizontalHeader(), &QHeaderView::sortIndicatorChanged, this, [this]() {
        if (!m_syncing)
            m_sorted = m_table->horizontalHeader()->sortIndicatorSection() >= 0;
    });
    // ... and from one start to the next; the board's own order until one is picked.
    SortMemory::remember(m_table->horizontalHeader(), QStringLiteral("controlMap"));
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &SurfaceControlTable::rowSelected);
    connect(m_view, &SurfaceMapView::refreshed, this, &SurfaceControlTable::rebuild);
    connect(m_view, &SurfaceMapView::selectionChanged, this, &SurfaceControlTable::selectionFromMap);
    // The lights change faster than the jobs: read them once a second, while shown.
    QTimer *t = new QTimer(this);
    t->setInterval(1000);
    connect(t, &QTimer::timeout, this, [this]() { if (isVisible()) rebuild(); });
    t->start();
    rebuild();
}

void SurfaceControlTable::rebuild()
{
    const QList<SurfaceMapView::Row> rows = m_view->rows();
    QHeaderView *h = m_table->horizontalHeader();
    const int sortCol = h->sortIndicatorSection();
    const Qt::SortOrder order = h->sortIndicatorOrder();
    const bool sorted = m_sorted;
    m_syncing = true;
    m_table->setSortingEnabled(false);
    m_table->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i)
    {
        const SurfaceMapView::Row &r = rows.at(i);
        const QStringList cells = { r.control, r.page, r.job.isEmpty() ? tr("Free") : r.job, r.lamp, r.picksUp, r.kept };
        for (int c = 0; c < cells.size(); ++c)
        {
            QTableWidgetItem *it = m_table->item(i, c);
            if (it == nullptr)
            {
                it = new SortItem();
                m_table->setItem(i, c, it);
            }
            it->setText(cells.at(c));
            it->setData(Qt::UserRole, r.channel);
            it->setData(Qt::UserRole + 1, i);
            if (c == 2 && r.job.isEmpty())
                it->setForeground(AppUtil::quietTextColor(palette()));
            else
                it->setForeground(palette().color(QPalette::Text));
        }
    }
    m_table->setSortingEnabled(true);
    if (sorted)
        m_table->sortByColumn(sortCol, order);
    else
        m_table->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    m_syncing = false;
    applyFilter();
    selectionFromMap(m_view->selected());
}

void SurfaceControlTable::applyFilter()
{
    const QString needle = m_filterText.trimmed();
    for (int r = 0; r < m_table->rowCount(); ++r)
    {
        bool match = needle.isEmpty();
        for (int c = 0; c < m_table->columnCount() && !match; ++c)
            match = m_table->item(r, c) != nullptr
                    && m_table->item(r, c)->text().contains(needle, Qt::CaseInsensitive);
        m_table->setRowHidden(r, !match);
    }
}

int SurfaceControlTable::visibleRows() const
{
    int n = 0;
    for (int r = 0; r < m_table->rowCount(); ++r)
        n += m_table->isRowHidden(r) ? 0 : 1;
    return n;
}

int SurfaceControlTable::rowOfChannel(quint32 channel) const
{
    for (int r = 0; r < m_table->rowCount(); ++r)
        if (m_table->item(r, 0) != nullptr && m_table->item(r, 0)->data(Qt::UserRole).toUInt() == channel)
            return m_table->isRowHidden(r) ? -1 : r;
    return -1;
}

QString SurfaceControlTable::text(int row, int col) const
{
    const QTableWidgetItem *it = m_table->item(row, col);
    return it != nullptr ? it->text() : QString();
}

void SurfaceControlTable::rowSelected()
{
    if (m_syncing)
        return;
    const QList<QTableWidgetItem *> sel = m_table->selectedItems();
    if (sel.isEmpty())
        return;
    m_syncing = true;
    m_view->setSelected(sel.first()->data(Qt::UserRole).toUInt());
    m_syncing = false;
}

void SurfaceControlTable::selectionFromMap(qint64 channel)
{
    if (m_syncing)
        return;
    m_syncing = true;
    if (channel < 0)
    {
        m_table->clearSelection();
    }
    else
    {
        const int row = rowOfChannel(quint32(channel));
        if (row >= 0)
        {
            m_table->selectRow(row);
            m_table->scrollToItem(m_table->item(row, 0));
        }
        else
        {
            m_table->clearSelection();
        }
    }
    m_syncing = false;
}

/*****************************************************************************
 * SurfaceMaps
 *****************************************************************************/

SurfaceMaps::SurfaceMaps(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_box(new QVBoxLayout(this))
{
    setObjectName(QStringLiteral("surfaceMaps"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-surface-map"));
    m_box->setContentsMargins(0, 0, 0, 0);

    auto queueRebuild = [this]() {
        if (m_rebuildQueued)
            return;
        m_rebuildQueued = true;
        QTimer::singleShot(0, this, &SurfaceMaps::rebuild);
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::inputPatchChanged, this, queueRebuild);
    connect(iom, &InputOutputMap::profileChanged, this, queueRebuild);
    connect(iom, &InputOutputMap::universeAdded, this, queueRebuild);
    connect(iom, &InputOutputMap::universeRemoved, this, queueRebuild);
    // A board added, removed or pulled out: drawn all the same.
    connect(iom, &InputOutputMap::offlinePatchesChanged, this, queueRebuild);
    connect(m_doc, &Doc::loaded, this, queueRebuild);
    // A board's use, or a hit button's job.
    if (m_doc->hitButtons() != nullptr)
        connect(m_doc->hitButtons(), &HitButtons::changed, this, queueRebuild);
    // The desk's roles: where GO is on each board, and the Set Up… a board lacks.
    connect(m_doc->deskRecord(), &DeskRecord::changed, this, queueRebuild);
    connect(m_doc->deskRecord(), &DeskRecord::grandMasterWaitingChanged, this, &SurfaceMaps::refresh);
    ControlMap *cm = m_doc->controlMap();
    connect(cm, &ControlMap::bindingsChanged, this, &SurfaceMaps::refresh);
    // A guard changed (here, or a show loaded): the boxes and the jobs follow.
    connect(cm, &ControlMap::shiftGuardsChanged, this, [this]() {
        for (auto it = m_guardBoxes.constBegin(); it != m_guardBoxes.constEnd(); ++it)
        {
            const QSignalBlocker b1(it.value().first), b2(it.value().second);
            it.value().first->setChecked(m_doc->deskRecord()->shiftGuardsStop(it.key()));
            it.value().second->setChecked(m_doc->deskRecord()->shiftGuardsRelease(it.key()));
        }
        refresh();
    });
    // The pages row: the set, the page on now, the show's offer.
    connect(cm->surfacePages(), &SurfacePages::pageChanged, this, &SurfaceMaps::refreshPages);
    // A mixer board's Cues / Timeline switch and its bank: the header and the labels follow.
    connect(cm->transport(), &BoardTransport::modeChanged, this, &SurfaceMaps::refresh);
    connect(cm->transport(), &BoardTransport::pageChanged, this, &SurfaceMaps::refresh);
    connect(cm->surfacePages(), &SurfacePages::setsChanged, this, &SurfaceMaps::refreshPages);
    // Who has a control follows the GO and the selection (Q296): while shown.
    connect(cm, &ControlMap::lampsChanged, this, [this]() {
        if (isVisible())
            refresh();
    });
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &SurfaceMaps::refresh);
    // Live: the board's own input, and what the app sends its lights.
    connect(iom, &InputOutputMap::inputValueChanged, this,
            [this](quint32 u, quint32 ch, uchar v) {
                SurfaceMapView *mv = m_views.value(u);
                if (mv == nullptr)
                    return;
                mv->noteInput(u, ch, v);
                /* A press no control of the drawing hears: named over the
                   drawing, so "nothing lit" says what came instead. */
                QLabel *heard = m_heardLines.value(u);
                if (heard != nullptr && v > 0 && mv->knows(ch) && heard->property("heard").toBool())
                {
                    // A press the map knows: the line is the hint again.
                    heard->setText(heard->property("hint").toString());
                    heard->setStyleSheet(QStringLiteral("color: gray;"));
                    heard->setProperty("heard", false);
                    heard->setVisible(!heard->text().isEmpty());
                }
                if (v > 0 && !mv->knows(ch))
                    if (QLabel *l = heard)
                    {
                        l->setProperty("heard", true);
                        l->show();
                        QString name = m_doc->controlMap()->controlName(u, ch & 0xFFFF);
                        const int dot = name.indexOf(QStringLiteral(" · "));
                        if (dot >= 0)
                            name = name.mid(dot + 3);
                        l->setText(tr("Heard from the board, not on its map: %1. Its Board Log has every "
                                      "message; a key that sends this is in another mode or layer than "
                                      "its profile expects.").arg(name));
                        l->setStyleSheet(QStringLiteral("color: #b9770e;"));
                    }
            });
    // A mixer board's level meters (BoardTransport, never feedbackSent: tens a second).
    connect(cm->transport(), &BoardTransport::metersChanged, this, [this](quint32 u) {
        if (SurfaceMapView *mv = m_views.value(u))
            mv->setMeterLevels(m_doc->controlMap()->transport()->meterLevels(u));
    });
    connect(iom, &InputOutputMap::feedbackSent, this,
            [this, iom](quint32 u, quint32 ch, uchar v, const QVariant &params) {
                if (SurfaceMapView *mv = m_views.value(u))
                {
                    // Drawn by the lamp rule's state: live dim, engaged bright (SurfaceLamps).
                    InputPatch *ip = iom->inputPatch(u);
                    const SurfaceLayout lay = SurfaceLayout::forProfile(ip != nullptr ? ip->profileName() : QString());
                    mv->noteLamp(u, ch, SurfaceLamps::shownValue(lay, ch, v, params));
                    mv->noteMotor(u, ch, v);
                }
            });
    rebuild();
}

QList<quint32> SurfaceMaps::surfaceUniverses(Doc *doc)
{
    QList<quint32> out;
    InputOutputMap *iom = doc != nullptr ? doc->inputOutputMap() : nullptr;
    for (quint32 u = 0; iom != nullptr && u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        // By its profile: a port's name ("USB2.0-MIDI") says nothing of the board.
        if (ip == nullptr || !SurfaceLayout::forProfile(ip->profileName()).isValid())
            continue;
        // The board's other port (X-Touch EXT, its DIN jacks) is never a board of its own.
        if (ip->profile() != nullptr && ip->profile()->isOtherPortOf(ip->inputName()))
            continue;
        out << u;
    }
    return out;
}

QString SurfaceMaps::roleLine(quint32 universe) const
{
    QLabel *l = m_roleLines.value(universe);
    return l != nullptr ? l->text() : QString();
}

QStringList SurfaceMaps::fallbackLines() const
{
    return m_fallback;
}

QWidget *SurfaceMaps::buildBlock(quint32 universe, const SurfaceLayout &layout)
{
    QWidget *block = new QWidget(this);
    block->setObjectName(QStringLiteral("surfaceMapBlock%1").arg(universe));
    QVBoxLayout *v = new QVBoxLayout(block);
    v->setContentsMargins(0, 6, 0, 6);
    if (m_picker && m_showHost != nullptr)
    {
        buildPicked(v, block, universe, layout);
        return block;
    }

    QLabel *title = new QLabel(block);
    title->setObjectName(QStringLiteral("surfaceMapTitle%1").arg(universe));
    title->setTextFormat(Qt::RichText);
    // The "Ratings" link at its end opens the help's table of boards and jobs.
    title->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    connect(title, &QLabel::linkActivated, this, [](const QString &) {
        HelpBrowser::open(QStringLiteral("control-surfaces.md#which-board-for-which-job"));
    });
    v->addWidget(title);
    m_titles.insert(universe, title);
    updateTitle(universe);

    // Where this computer's fixed jobs are on this board, in one line.
    DeskRecord *desk = m_doc->deskRecord();
    const QString here = desk->boardIdentity(universe);
    QStringList parts;
    QList<DeskRecord::Role> missing;
    const QList<SurfaceLayout::Control> controls = layout.controls();
    auto faceOf = [&layout](quint32 ch) {
        return layout.faceHeardOn(ch);
    };
    for (DeskRecord::Role r : { DeskRecord::Go, DeskRecord::Back, DeskRecord::Stop, DeskRecord::GrandMaster })
    {
        const QString word = roleWord(DeskRecord::roleKey(r));
        const DeskRecord::Binding b = desk->binding(r);
        const quint32 builtIn = layout.roleChannel(DeskRecord::roleKey(r));
        bool builtInOnly = false;
        for (const SurfaceLayout::Role &lr : layout.roles())
            if (lr.role == DeskRecord::roleKey(r) && !lr.seed)
                builtInOnly = true;
        if (b.isSet() && !here.isEmpty() && b.identity == here)
        {
            QString part = tr("%1 is %2").arg(word, faceOf(b.channel));
            if (!b.on)
                part = tr("%1 is %2 (off on this computer)").arg(word, faceOf(b.channel));
            parts << part;
        }
        else if (builtInOnly && builtIn != 0xFFFFFFFF)
        {
            parts << tr("%1 is %2").arg(word, faceOf(builtIn));
        }
        else if (b.isSet())
        {
            parts << tr("%1 is on %2").arg(word, b.device);
        }
        else
        {
            missing << r;
        }
    }
    /* This board's own defaults that went to another board's learned role:
       say they are free here (a board is set up once; Learn… moves one). */
    QStringList yielded;
    for (const SurfaceLayout::Role &lr : layout.roles())
    {
        bool ok = false;
        const DeskRecord::Role r = roleOfKey(lr.role, &ok);
        const DeskRecord::Binding b = desk->binding(r);
        if (ok && lr.seed && b.isSet() && b.identity != here)
        {
            const QString face = faceOf(lr.channel);
            yielded << (face.compare(roleWord(lr.role), Qt::CaseInsensitive) == 0
                            ? face : tr("%1 (%2)").arg(face, roleWord(lr.role)));
        }
    }
    QLabel *roles = new QLabel(parts.join(QStringLiteral(" · ")), block);
    roles->setObjectName(QStringLiteral("surfaceMapRoles%1").arg(universe));
    roles->setWordWrap(true);
    QFont bf = roles->font();
    bf.setBold(true);
    roles->setFont(bf);
    v->addWidget(roles);
    m_roleLines.insert(universe, roles);
    if (!yielded.isEmpty())
    {
        QLabel *free = new QLabel(tr("This board's own %1 stay free here: this computer has those roles "
                                     "on another board. Learn… above moves one here.")
                                      .arg(yielded.join(QStringLiteral(", "))), block);
        free->setObjectName(QStringLiteral("surfaceMapYielded%1").arg(universe));
        free->setWordWrap(true);
        v->addWidget(free);
    }

    for (DeskRecord::Role r : std::as_const(missing))
    {
        QHBoxLayout *h = new QHBoxLayout();
        QLabel *none = new QLabel(tr("No %1 on this computer yet.").arg(roleWord(DeskRecord::roleKey(r))), block);
        none->setObjectName(QStringLiteral("surfaceMapMissing%1_%2").arg(universe).arg(DeskRecord::roleKey(r)));
        QPushButton *btn = new QPushButton(tr("Set Up %1…").arg(roleWord(DeskRecord::roleKey(r))), block);
        btn->setObjectName(QStringLiteral("surfaceMapSetUp%1_%2").arg(universe).arg(DeskRecord::roleKey(r)));
        btn->setToolTip(tr("Learn this computer's %1: press the control on the board.").arg(DeskRecord::roleName(r)));
        connect(btn, &QPushButton::clicked, this, [this, r]() { emit deskLearnRequested(int(r)); });
        h->addWidget(none);
        h->addWidget(btn);
        h->addStretch(1);
        v->addLayout(h);
    }

    addOptionsRow(v, block, universe, layout);
    addLegend(v, block, universe);
    if (layout.displayLines() > 0)
    {
        QLabel *screen = new QLabel(tr("Its screen (%1 lines of %2 characters) shows: %3.")
                                        .arg(layout.displayLines()).arg(layout.displayChars())
                                        .arg(layout.displayShows().join(QStringLiteral(" / "))), block);
        screen->setObjectName(QStringLiteral("surfaceMapScreen%1").arg(universe));
        screen->setWordWrap(true);
        v->addWidget(screen);
    }
    addPagesRow(v, block, universe);
    QLabel *hint = new QLabel(tr("Press or move a control on the board: it lights here. Click a control, or "
                                 "its row, to select it; clicking the drawing offers the control a job."), block);
    hint->setObjectName(QStringLiteral("surfaceMapHeard%1").arg(universe));
    hint->setProperty("hint", hint->text());
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: gray;"));
    v->addWidget(hint);
    m_heardLines.insert(universe, hint);

    SurfaceMapView *mv = new SurfaceMapView(m_doc, universe, layout, block);
    QPushButton *labels = new QPushButton(tr("Print Key Labels…"), block);
    connectLabels(labels, mv, block);
    QHBoxLayout *tools = new QHBoxLayout();
    tools->addWidget(labels);
    tools->addStretch(1);
    v->addLayout(tools);
    SurfaceControlTable *table = new SurfaceControlTable(mv, block);
    v->addWidget(table);
    v->addWidget(mv);
    m_views.insert(universe, mv);
    mv->setMeterLevels(m_doc->controlMap()->transport()->meterLevels(universe));
    m_tables.insert(universe, table);
    connect(mv, &SurfaceMapView::controlClicked, this,
            [this, universe](quint32 ch, const QPoint &pos) { showJobMenu(universe, ch, pos); });
    return block;
}

/** The colours of the drawing, in words. */
void SurfaceMaps::addLegend(QVBoxLayout *v, QWidget *block, quint32 universe)
{
    FlowLayout *legend = new FlowLayout(0, 12, 4);
    struct Key { QColor colour; QString text; };
    const QList<Key> keys = {
        { roleColour(QStringLiteral("go")), tr("This computer's desk (GO, Back, STOP, GM)") },
        { kDeskJob, tr("This computer's keys (Blackout, Blind…: every show)") },
        { kBoardOwn, tr("The board's own") },
        { kShow, tr("This show") },
        { kFree, tr("Free") },
    };
    QList<Key> shown = keys;
    if (m_doc->controlMap()->surfacePages()->pageSet(universe).isValid())
        shown.insert(1, Key{ kPage, tr("This page (Design)") });
    for (const Key &k : std::as_const(shown))
    {
        // A swatch and its words stay together when the legend wraps.
        QWidget *pair = new QWidget(block);
        QHBoxLayout *ph = new QHBoxLayout(pair);
        ph->setContentsMargins(0, 0, 0, 0);
        ph->setSpacing(4);
        QLabel *swatch = new QLabel(pair);
        swatch->setFixedSize(14, 14);
        // As the keys are drawn: solid with a job, hollow without.
        swatch->setStyleSheet(QStringLiteral("background: %1; border: %2px solid %3; border-radius: 3px;")
                                  .arg(k.colour.name()).arg(k.colour == kFree ? 1 : 2)
                                  .arg((k.colour == kFree ? kFreeEdge : k.colour.lighter(165)).name()));
        QLabel *t = new QLabel(k.text, pair);
        ph->addWidget(swatch);
        ph->addWidget(t);
        legend->addWidget(pair);
    }
    v->addLayout(legend);
}

/* Control ▸ Control Surfaces…, the Keys tab of the board picked: what it is
   used as, the drawing, and under it how to use it and the colours. The rest
   of the board's settings go to the Options tab, each under where it is kept:
   with this show, or only on this computer. */
void SurfaceMaps::buildPicked(QVBoxLayout *v, QWidget *block, quint32 universe, const SurfaceLayout &layout)
{
    DeskRecord *desk = m_doc->deskRecord();
    const bool isHere = desk->isBoardHere(universe);
    QWidget *show = new QWidget(this);
    show->setObjectName(QStringLiteral("surfaceMapShowOptions%1").arg(universe));
    QWidget *computer = new QWidget(this);
    computer->setObjectName(QStringLiteral("surfaceMapComputerOptions%1").arg(universe));
    QVBoxLayout *sv = new QVBoxLayout(show);
    QVBoxLayout *cv = new QVBoxLayout(computer);
    sv->setContentsMargins(0, 0, 0, 0);
    cv->setContentsMargins(0, 0, 0, 0);
    m_showHost->addWidget(show);
    m_computerHost->addWidget(computer);
    m_showOptions.insert(universe, show);
    m_computerOptions.insert(universe, computer);
    m_parts << show << computer;

    // The top line: Use as, then what is done with the board as a whole.
    FlowLayout *top = new FlowLayout(0, 8, 4);
    addUseAs(top, block, universe);
    QPushButton *test = new QPushButton(tr("Lamp Test…"), block);
    test->setObjectName(QStringLiteral("surfaceMapOptLampTest%1").arg(universe));
    test->setToolTip(isHere ? tr("Light this board's lamps one by one, with what was sent in its log.")
                            : tr("Plug the board in to test its lamps."));
    test->setEnabled(isHere);
    connect(test, &QPushButton::clicked, this, [this, universe]() { emit lampTestRequested(universe); });
    top->addWidget(test);
    QPushButton *labels = new QPushButton(tr("Print Key Labels…"), block);
    top->addWidget(labels);
    v->addLayout(top);

    QLabel *title = new QLabel(block);
    title->setObjectName(QStringLiteral("surfaceMapTitle%1").arg(universe));
    title->setTextFormat(Qt::RichText);
    title->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    connect(title, &QLabel::linkActivated, this, [](const QString &) {
        HelpBrowser::open(QStringLiteral("control-surfaces.md#which-board-for-which-job"));
    });
    top->addWidget(title);
    m_titles.insert(universe, title);

    SurfaceMapView *mv = new SurfaceMapView(m_doc, universe, layout, block);
    mv->setMinCell(22);       // the drawing shrinks to the pane, never a sideways scroll
    v->addWidget(mv);
    m_views.insert(universe, mv);
    mv->setMeterLevels(m_doc->controlMap()->transport()->meterLevels(universe));
    connectLabels(labels, mv, block);
    connect(mv, &SurfaceMapView::menuRequested, this,
            [this, universe](quint32 ch, const QPoint &pos) { showJobMenu(universe, ch, pos); });
    updateTitle(universe);

    // Only a press the drawing does not know; how to use it is on the key line (SurfaceKeyLine).
    QLabel *heard = new QLabel(block);
    heard->setObjectName(QStringLiteral("surfaceMapHeard%1").arg(universe));
    heard->setProperty("hint", QString());
    heard->setWordWrap(true);
    heard->hide();
    v->addWidget(heard);
    m_heardLines.insert(universe, heard);
    addLegend(v, block, universe);
    v->addStretch(1);

    // Saved with the show.
    FlowLayout *sh = new FlowLayout(0, 8, 4);
    addShiftGuards(sh, show, universe, layout);
    addSpotters(sh, show, universe);
    sv->addLayout(sh);
    if (layout.displayLines() > 0)
    {
        QLabel *screen = new QLabel(tr("Its screen (%1 lines of %2 characters) shows: %3.")
                                        .arg(layout.displayLines()).arg(layout.displayChars())
                                        .arg(layout.displayShows().join(QStringLiteral(" / "))), show);
        screen->setObjectName(QStringLiteral("surfaceMapScreen%1").arg(universe));
        screen->setWordWrap(true);
        sv->addWidget(screen);
    }

    // Only on this computer.
    addPagesRow(cv, computer, universe);
    FlowLayout *ch = new FlowLayout(0, 8, 4);
    addSetUpAndLog(ch, computer, universe, isHere);
    cv->addLayout(ch);
}

void SurfaceMaps::connectLabels(QPushButton *labels, SurfaceMapView *mv, QWidget *block)
{
    labels->setObjectName(QStringLiteral("surfaceKeyLabels%1").arg(mv->universe()));
    labels->setToolTip(tr("A sheet of cut-out labels at the board's key sizes, or tape labels for a Brother "
                          "P-touch CUBE (TZe tape in its three widths), with what each key does on each page."));
    connect(labels, &QPushButton::clicked, this, [mv, block]() {
        SurfaceKeyLabelsDialog dlg(mv, block);
        dlg.exec();
    });
}

bool SurfaceMaps::hasSomethingOpen() const
{
    for (QWidget *open : { QApplication::activeModalWidget(), QApplication::activePopupWidget() })
        for (QWidget *w = open; w != nullptr; w = w->parentWidget())
            if (m_parts.contains(w))
                return true;
    return false;
}

void SurfaceMaps::rebuild()
{
    /* A board pulled out while its Key Labels, or a menu or question of its
       drawing, is open: that goes with the drawing, and the app crashed. The
       boards are drawn again once it is shut. */
    if (hasSomethingOpen())
    {
        m_rebuildQueued = true;
        if (!m_rebuildWaits)
        {
            m_rebuildWaits = true;
            QTimer::singleShot(200, this, [this]() {
                m_rebuildWaits = false;
                if (m_rebuildQueued)
                    rebuild();
            });
        }
        return;
    }
    m_rebuildQueued = false;
    // The key picked on each board stays picked: a job given draws the board again.
    QHash<quint32, qint64> picked;
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it)
        picked.insert(it.key(), it.value()->selected());
    for (QWidget *w : std::as_const(m_parts))
    {
        w->hide();
        w->deleteLater();
    }
    m_parts.clear();
    m_views.clear();
    m_tables.clear();
    m_roleLines.clear();
    m_titles.clear();
    m_pageLines.clear();
    m_heardLines.clear();
    m_offers.clear();
    m_setBoxes.clear();
    m_guardBoxes.clear();
    m_allButtons.clear();
    m_blocks.clear();
    m_showOptions.clear();
    m_computerOptions.clear();
    m_fallback.clear();
    while (QLayoutItem *it = m_box->takeAt(0))
        delete it;

    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        // By its profile, whether the board is here or only in the show.
        const QString profileName = iom->boardProfileName(u);
        if (profileName.isEmpty())
            continue;
        const SurfaceLayout layout = SurfaceLayout::forProfile(profileName);
        Universe::OfflinePatch kept;
        if (iom->keptInput(u, &kept))
        {
            // Its other port (X-Touch EXT) is no board, as it is not when it is live.
            const QLCInputProfile *p = iom->profile(profileName);
            if (!layout.isValid() || (p != nullptr && p->isOtherPortOf(kept.uid)))
                continue;
        }
        if (!layout.isValid())
        {
            // No drawing: the board's jobs stay in the rows below.
            m_fallback << tr("%1 on Universe %2: no drawing of this board yet. What its controls do is in "
                             "the rows below.").arg(profileName).arg(u + 1);
            continue;
        }
        QWidget *block = buildBlock(u, layout);
        m_box->addWidget(block);
        m_parts << block;
        m_blocks.insert(u, block);
        if (picked.value(u, -1) >= 0 && m_views.contains(u))
            m_views.value(u)->setSelected(picked.value(u));
    }
    if (!m_fallback.isEmpty())
    {
        QLabel *l = new QLabel(m_fallback.join(QStringLiteral("\n")), this);
        l->setObjectName(QStringLiteral("surfaceMapFallback"));
        l->setWordWrap(true);
        l->setStyleSheet(QStringLiteral("color: gray;"));
        m_box->addWidget(l);
        m_parts << l;
    }
    setVisible(!m_parts.isEmpty());
    applyFilter();
    refreshPages();
    emit rebuilt();
}

/* The board's options, in place (a footer chip's click lands here): its
   controller setup, a lamp test where it has one, and the Shift guards of a
   board that has a Shift key. The guards are the show's (saved with it). */
void SurfaceMaps::addOptionsRow(QVBoxLayout *v, QWidget *block, quint32 universe, const SurfaceLayout &layout)
{
    FlowLayout *h = new FlowLayout(0, 8, 4);
    addUseAs(h, block, universe);
    addSetUpAndLog(h, block, universe, true);
    addShiftGuards(h, block, universe, layout);
    addSpotters(h, block, universe);
    QPushButton *all = new QPushButton(tr("All Boards"), block);
    all->setObjectName(QStringLiteral("surfaceMapAllBoards%1").arg(universe));
    all->setToolTip(tr("Show the maps of every patched board again."));
    all->setVisible(false);
    connect(all, &QPushButton::clicked, this, &SurfaceMaps::showAll);
    h->addWidget(all);
    m_allButtons.insert(universe, all);
    v->addLayout(h);
}

void SurfaceMaps::addUseAs(FlowLayout *h, QWidget *block, quint32 universe)
{
    /* What this board is for in this show: the defaults of its type and the
       hit buttons, or all its keys free to map (owner 2026-12-24). */
    const QString board = m_doc->inputOutputMap()->boardProfileName(universe);
    if (!board.isEmpty() && m_doc->hitButtons() != nullptr)
    {
        QLabel *word = new QLabel(tr("Use as:"), block);
        QComboBox *use = new QComboBox(block);
        use->setObjectName(QStringLiteral("surfaceMapUse%1").arg(universe));
        use->setAccessibleName(tr("Use this board as"));
        use->addItem(tr("Show console"));
        use->addItem(tr("Busking"));
        use->setItemData(0, tr("Runs the show: this board type's own jobs and the show's hit buttons."), Qt::ToolTipRole);
        use->setItemData(1, tr("Played live: its keys are free for the Virtual Console and your own triggers."), Qt::ToolTipRole);
        use->setToolTip(tr("Show console: this board type's own jobs and the show's hit buttons. Busking: every key "
                           "is free for the Virtual Console and your own triggers; only STOP and the hazard keys "
                           "keep working. Saved with this show. Changes in Design only."));
        use->setCurrentIndex(m_doc->hitButtons()->isBusking(board) ? 1 : 0);
        use->setEnabled(m_doc->mode() != Doc::Operate);
        connect(m_doc, &Doc::modeChanged, use, [use](Doc::Mode mode) { use->setEnabled(mode != Doc::Operate); });
        connect(use, &QComboBox::activated, this, [this, board](int index) {
            m_doc->hitButtons()->setBusking(board, index == 1);
        });
        h->addWidget(word);
        h->addWidget(use);
    }
}

void SurfaceMaps::addSetUpAndLog(FlowLayout *h, QWidget *block, quint32 universe, bool isHere)
{
    QPushButton *setUp = new QPushButton(tr("Controller Setup…"), block);
    setUp->setObjectName(QStringLiteral("surfaceMapOptSetUp%1").arg(universe));
    setUp->setToolTip(tr("This controller's own setup: what it needs set on the device itself."));
    connect(setUp, &QPushButton::clicked, this, [this, universe]() { emit controllerSetupRequested(universe); });
    setUp->setEnabled(isHere);
    if (!isHere)
        setUp->setToolTip(tr("Plug the board in: what is set on the device itself is read from it."));
    h->addWidget(setUp);
    // Every board's lamps can be tested (the PMJ's own test steps its levels).
    if (!m_picker)
    {
        QPushButton *test = new QPushButton(tr("Lamp Test…"), block);
        test->setObjectName(QStringLiteral("surfaceMapOptLampTest%1").arg(universe));
        test->setToolTip(tr("Light this board's lamps one by one, with what was sent in its log."));
        connect(test, &QPushButton::clicked, this, [this, universe]() { emit lampTestRequested(universe); });
        h->addWidget(test);
    }
    {
        QPushButton *log = new QPushButton(tr("Board Log…"), block);
        log->setObjectName(QStringLiteral("surfaceMapOptBoardLog%1").arg(universe));
        log->setToolTip(tr("What this board sent and was sent, to copy into a report."));
        connect(log, &QPushButton::clicked, this, [this, universe]() { emit boardLogRequested(universe); });
        h->addWidget(log);
    }
}

void SurfaceMaps::addShiftGuards(FlowLayout *h, QWidget *block, quint32 universe, const SurfaceLayout &layout)
{
    DeskRecord *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    if (desk != nullptr && desk->hasShift(universe))
    {
        QCheckBox *stop = new QCheckBox(tr("Stop needs Shift"), block);
        stop->setObjectName(QStringLiteral("surfaceMapShiftStop%1").arg(universe));
        /* Read here, set in one place: Connections ▸ Devices, the board's
           universe (board Q392: each board its own). */
        stop->setEnabled(false);
        stop->setToolTip(tr("Whether STOP on this board needs Shift held. Set it in Connections ▸ "
                            "Devices ▸ this board's universe (Stop needs Shift). Saved with this show."));
        stop->setChecked(desk->shiftGuardsStop(universe));
        if (!layout.stopChord().isEmpty())
        {
            // This board's stop is its own chord, always: there is no setting to take it off.
            stop->setEnabled(false);
            stop->setToolTip(tr("%1 stops everything on this board, and nothing else does.")
                                 .arg(desk->stopWords(universe)));
        }
        QCheckBox *rel = new QCheckBox(tr("Releasing a stop needs Shift"), block);
        rel->setObjectName(QStringLiteral("surfaceMapShiftRelease%1").arg(universe));
        rel->setToolTip(tr("After a stop, GO on this board needs Shift too, so a stray press does not "
                           "start the show again. Saved with this show."));
        rel->setChecked(desk->shiftGuardsRelease(universe));
        connect(rel, &QCheckBox::toggled, this, [cm](bool on) {
            cm->setShiftGuardRelease(on ? ControlMap::GuardOn : ControlMap::GuardOff);
        });
        h->addWidget(stop);
        h->addWidget(rel);
        m_guardBoxes.insert(universe, qMakePair(stop, rel));
    }
}

void SurfaceMaps::addSpotters(FlowLayout *h, QWidget *block, quint32 universe)
{
    // Hazard workflow H4 (board Q413 A): the show's spotters on this board's free pads, lamp only.
    if (SpotterStatus::isStatusBoard(m_doc->inputOutputMap()->boardProfileName(universe)))
    {
        QPushButton *put = new QPushButton(tr("Put the Spotters on This Board"), block);
        put->setObjectName(QStringLiteral("surfaceMapOptSpotters%1").arg(universe));
        put->setToolTip(tr("A lamp for each of the show's spotters on this board's free pads, in the order of "
                           "Settings ▸ Hazards: NO PHONE, SAFE, STANDBY, READY, REFUSED, ACTIVE, CUT or ARMED "
                           "(ARMED: its Running hazard runs on its cues), each its own colour and blink; on the iCON P1-M its "
                           "screen's green page writes each spotter's name over the word. Lamps only: pressing one holds, arms and fires nothing. "
                           "Works in Operate. Saved with the show."));
        connect(put, &QPushButton::clicked, this, [this, universe, put]() {
            QString text;
            const bool ok = putSpotters(universe, &text);
            QToolTip::showText(put->mapToGlobal(QPoint(0, put->height())), text, put);
            Q_UNUSED(ok)
        });
        h->addWidget(put);
    }
}

void SurfaceMaps::addPagesRow(QVBoxLayout *v, QWidget *block, quint32 universe)
{
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const PageSet set = pages->pageSet(universe);
    if (!set.isValid())
        return;
    FlowLayout *h = new FlowLayout(0, 8, 4);
    QLabel *word = new QLabel(tr("Pages:"), block);
    QComboBox *box = new QComboBox(block);
    box->setObjectName(QStringLiteral("surfacePageSet%1").arg(universe));
    box->setToolTip(tr("The page set this board uses on this computer: labelled pages of jobs for its "
                       "controls, in Design."));
    box->setAccessibleName(tr("Page set"));
    m_setBoxes.insert(universe, box);
    QPushButton *exp = new QPushButton(tr("Export…"), block);
    exp->setObjectName(QStringLiteral("surfacePagesExport%1").arg(universe));
    exp->setToolTip(tr("Save this page set as a .pageset.json file, to share or to edit."));
    QPushButton *imp = new QPushButton(tr("Import…"), block);
    imp->setObjectName(QStringLiteral("surfacePagesImport%1").arg(universe));
    imp->setToolTip(tr("Add a .pageset.json file made for this board, and use it here."));
    h->addWidget(word);
    h->addWidget(box);
    h->addWidget(exp);
    h->addWidget(imp);
    v->addLayout(h);

    QLabel *line = new QLabel(block);
    line->setObjectName(QStringLiteral("surfacePageLine%1").arg(universe));
    line->setWordWrap(true);
    v->addWidget(line);
    m_pageLines.insert(universe, line);

    // The show's own set, offered when this computer uses another (Q333 b).
    QWidget *offer = new QWidget(block);
    offer->setObjectName(QStringLiteral("surfacePageOffer%1").arg(universe));
    QHBoxLayout *oh = new QHBoxLayout(offer);
    oh->setContentsMargins(0, 0, 0, 0);
    QLabel *otext = new QLabel(offer);
    otext->setObjectName(QStringLiteral("surfacePageOfferText%1").arg(universe));
    otext->setWordWrap(true);
    QPushButton *use = new QPushButton(tr("Use It"), offer);
    use->setObjectName(QStringLiteral("surfacePageOfferUse%1").arg(universe));
    QPushButton *notNow = new QPushButton(tr("Not Now"), offer);
    notNow->setObjectName(QStringLiteral("surfacePageOfferNo%1").arg(universe));
    oh->addWidget(otext, 1);
    oh->addWidget(use);
    oh->addWidget(notNow);
    v->addWidget(offer);
    m_offers.insert(universe, offer);

    /* Refused in Operate where a page key would land on one of this
       computer's console keys: said at the control, and the box shows the
       set the board still has. */
    connect(box, &QComboBox::activated, this, [this, universe, box](int i) {
        SurfacePages *sp = m_doc->controlMap()->surfacePages();
        if (!sp->chooseSet(universe, box->itemData(i).toString()) && !sp->lastRefusal().isEmpty())
        {
            QToolTip::showText(box->mapToGlobal(QPoint(0, box->height())), sp->lastRefusal(), box);
            refreshPages();
        }
    });
    connect(use, &QPushButton::clicked, this, [this, universe, use]() {
        SurfacePages *sp = m_doc->controlMap()->surfacePages();
        sp->useShowSet(universe);
        if (!sp->lastRefusal().isEmpty() && sp->offeredSet(universe).size() > 0)
            QToolTip::showText(use->mapToGlobal(QPoint(0, use->height())), sp->lastRefusal(), use);
    });
    connect(notNow, &QPushButton::clicked, this,
            [this, universe]() { m_doc->controlMap()->surfacePages()->declineShowSet(universe); });
    connect(exp, &QPushButton::clicked, this, [this, universe, block]() {
        const PageSet s = m_doc->controlMap()->surfacePages()->pageSet(universe);
        const QString name = QStringLiteral("%1.%2.pageset.json")
                                 .arg(QString(s.profileName()).replace(QLatin1Char(' '), QLatin1Char('-')), s.name());
        const QString path = QFileDialog::getSaveFileName(block, tr("Export Page Set"),
                                                          QDir::home().absoluteFilePath(name),
                                                          tr("Page sets (*.pageset.json)"));
        if (path.isEmpty())
            return;
        QString why;
        if (!exportPageSet(universe, path, &why))
            QMessageBox::warning(block, tr("Export Page Set"), why);
    });
    connect(imp, &QPushButton::clicked, this, [this, universe, block]() {
        const QString path = QFileDialog::getOpenFileName(block, tr("Import Page Set"), QDir::homePath(),
                                                          tr("Page sets (*.pageset.json)"));
        if (path.isEmpty())
            return;
        QString why;
        if (!importPageSet(universe, path, &why))
            QMessageBox::warning(block, tr("Import Page Set"),
                                 tr("This page set can't be used on this board:\n%1").arg(why));
    });
}

QString SurfaceMaps::heardLine(quint32 universe) const
{
    const QLabel *l = m_heardLines.value(universe);
    return l != nullptr ? l->text() : QString();
}

QString SurfaceMaps::pageLine(quint32 universe) const
{
    const QLabel *l = m_pageLines.value(universe);
    return l != nullptr ? l->text() : QString();
}

QString SurfaceMaps::offerLine(quint32 universe) const
{
    const QWidget *w = m_offers.value(universe);
    if (w == nullptr || w->isHidden())
        return QString();
    const QLabel *l = w->findChild<QLabel *>(QStringLiteral("surfacePageOfferText%1").arg(universe));
    return l != nullptr ? l->text() : QString();
}

bool SurfaceMaps::exportPageSet(quint32 universe, const QString &path, QString *error) const
{
    const PageSet s = m_doc->controlMap()->surfacePages()->pageSet(universe);
    if (!s.isValid())
    {
        if (error != nullptr)
            *error = tr("This board has no page set.");
        return false;
    }
    return s.save(path, error);
}

bool SurfaceMaps::importPageSet(quint32 universe, const QString &path, QString *error)
{
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const PageSet here = pages->pageSet(universe);
    const PageSet incoming = PageSet::fromFile(path, error);
    if (!incoming.isValid())
        return false;
    if (here.isValid() && incoming.profileName() != here.profileName())
    {
        if (error != nullptr)
            *error = tr("It is made for the %1, not this board.").arg(SurfaceLayout::boardName(incoming.profileName()));
        return false;
    }
    PageSet added;
    if (!PageSet::importFile(path, error, &added))
        return false;
    pages->chooseSet(universe, added.name());
    return true;
}

void SurfaceMaps::refreshPages()
{
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    for (auto it = m_pageLines.begin(); it != m_pageLines.end(); ++it)
    {
        const quint32 u = it.key();
        const PageSet set = pages->pageSet(u);
        if (QComboBox *box = m_setBoxes.value(u))
        {
            box->blockSignals(true);
            box->clear();
            for (const PageSet &s : PageSet::forProfile(set.profileName()))
                box->addItem(s.isBuiltIn() ? tr("%1 (built in)").arg(s.name()) : s.name(), s.name());
            box->setCurrentIndex(qMax(0, box->findData(set.name())));
            box->blockSignals(false);
        }
        QStringList keys;
        const SurfaceLayout layout = SurfaceLayout::forProfile(set.profileName());
        auto face = [&layout](quint32 ch) {
            const int i = layout.indexOf(ch);
            return i < 0 ? QString() : layout.controls().at(i).face;
        };
        for (const PageSet::Page &p : set.pages())
            if (p.key != 0xFFFFFFFF && !keys.contains(face(p.key)))
                keys << face(p.key);
        QString how;
        if (!keys.isEmpty())
            how = tr("%1 pick the page").arg(keys.join(QStringLiteral(", ")));
        if (set.nextKey() != 0xFFFFFFFF)
            how += (how.isEmpty() ? QString() : QStringLiteral("; ")) +
                   tr("%1 and %2 step").arg(face(set.previousKey()), face(set.nextKey()));
        if (set.stepper() != 0xFFFFFFFF)
            how += (how.isEmpty() ? QString() : QStringLiteral("; ")) + tr("turn %1 to step").arg(face(set.stepper()));
        QString text = tr("On now: <b>%1</b>").arg(pages->pageText(u).toHtmlEscaped());
        if (!how.isEmpty())
            text += QStringLiteral(" (%1)").arg(how.toHtmlEscaped());
        text += m_doc->mode() == Doc::Design
                    ? tr(". In Design a page edits the open look or the selected fixtures.")
                    : tr(". In Operate the controls are the show's: pages wait for Design.");
        it.value()->setTextFormat(Qt::RichText);
        it.value()->setText(text);
        // A hand-edited set the checker refused: said, not used.
        const QStringList refused = PageSet::refusedFor(set.profileName());
        for (const QString &r : refused)
            text += QStringLiteral("<br><span style=\"color:#c0392b\">%1</span>").arg(r.toHtmlEscaped());
        if (QWidget *offer = m_offers.value(u))
        {
            const QString name = pages->offeredSet(u);
            offer->setVisible(!name.isEmpty());
            if (QLabel *l = offer->findChild<QLabel *>(QStringLiteral("surfacePageOfferText%1").arg(u)))
                l->setText(tr("This show was built with the page set %1 on this board.").arg(name));
        }
    }
}

/*****************************************************************************
 * Clicking a control: a job for it (Q355)
 *****************************************************************************/

namespace
{
SurfaceMaps::PinAsker g_pinAsker = nullptr;

bool askPin(QWidget *parent, const QString &why, Doc *doc)
{
    if (g_pinAsker != nullptr)
        return g_pinAsker(parent, why);
    return ShowSettingsDialog::askForPin(parent, doc->operateSettings()->pinHash(), why);
}
}

void SurfaceMaps::setPinAsker(PinAsker asker)
{
    g_pinAsker = asker;
}

bool SurfaceMaps::unlocked(const QString &why)
{
    // Operate: a job is the running show's, so it asks for the PIN when the show has one.
    if (!m_doc->operateSettings()->hasPin() || m_doc->mode() != Doc::Operate)
        return true;
    return askPin(this, why, m_doc);
}

QList<SurfaceMaps::Job> SurfaceMaps::jobsFor(quint32 universe, quint32 channel) const
{
    QList<Job> out;
    SurfaceMapView *mv = m_views.value(universe);
    if (mv == nullptr)
        return out;
    const int i = mv->layout().indexOf(channel);
    if (i < 0)
        return out;
    const SurfaceLayout::Control &c = mv->layout().controls().at(i);
    if (c.kind == SurfaceLayout::Indicator)
        return out;
    DeskRecord *desk = m_doc->deskRecord();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const QString here = desk->boardIdentity(universe);
    auto isRole = [&](DeskRecord::Role r) {
        const DeskRecord::Binding b = desk->binding(r);
        return b.isSet() && b.identity == here && c.hears(b.channel);
    };
    auto add = [&out](const QString &key, const QString &text, bool checked = false, bool enabled = true,
                      const QString &group = QString()) {
        Job j;
        j.key = key;
        j.text = text;
        j.checked = checked;
        j.enabled = enabled;
        j.group = group;
        out << j;
    };
    ControlMap *cm = m_doc->controlMap();
    /* A board job (Q355) is the control's when the show binds it there; a
       console job (Q431) when this computer keeps it there (or an old
       show's copy still does). */
    auto isJob = [&](ControlMap::TargetType type, quint32 n) {
        if (ControlMap::isConsoleJob(type))
        {
            const QString k = ControlMap::consoleJobKey(ControlMap::job(type, n));
            for (const DeskRecord::Job &j : desk->jobsOf(here))
                if (j.job == k && c.hears(j.channel))
                    return true;
        }
        const ControlMap::Binding *b = cm->binding(ControlMap::job(type, n));
        return b != nullptr && b->universe == universe && c.hears(b->channel);
    };
    const QList<FixtureGroup *> groups = m_doc->fixtureGroups();
    const SpeedMasters *speed = m_doc->speedMasters();
    const int masters = speed != nullptr ? speed->count() : 0;
    const bool key = c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad;
    if (key)
    {
        add(QStringLiteral("go"), tr("GO"), isRole(DeskRecord::Go));
        add(QStringLiteral("back"), tr("Back"), isRole(DeskRecord::Back));
        add(QStringLiteral("stop"), tr("STOP (all off)"), isRole(DeskRecord::Stop));
        add(QStringLiteral("subgo"), tr("Sub GO"), isJob(ControlMap::SubGoTarget, 0));
        // The board's hit keys (HitButtons): one hit each, or the cue's in turn from H1.
        const QString hit = tr("Fire Hit");
        const int does = cm->hitJobShown(universe, c.channel);
        for (const int j : HitButtons::jobs())
            if (j != HitButtons::Nothing)
                add(QStringLiteral("hit:%1").arg(j), HitButtons::jobText(j), j == does, true, hit);
        add(QStringLiteral("firehit"), tr("The cue's hits in turn"), isJob(ControlMap::FireHitTarget, 0), true, hit);
        add(QStringLiteral("song-next"), tr("Next Song"), isJob(ControlMap::NextSongTarget, 0));
        add(QStringLiteral("song-prev"), tr("Previous Song"), isJob(ControlMap::PreviousSongTarget, 0));
        // Jump to cue N: GO that cue of the Run tab's list (a cue trigger).
        const QString jump = tr("Jump to Cue");
        ShowTreeController *st = m_doc->showTree();
        const ShowTree::CueList *list = st != nullptr ? st->cueList(cm->runList()) : nullptr;
        if (list == nullptr || list->cues.isEmpty())
            add(QStringLiteral("cue"), tr("Jump to Cue (the Run tab's list has no cues)"), false, false);
        for (int i = 0; list != nullptr && i < list->cues.size(); ++i)
        {
            const ShowTree::Cue &cue = list->cues.at(i);
            const QString number = st->cueNumber(*list, i);
            add(QStringLiteral("cue:%1").arg(cue.id),
                cue.name.isEmpty() ? tr("Cue %1").arg(number) : tr("Cue %1 %2").arg(number, cue.name),
                isJob(ControlMap::CueTarget, cue.id), true, jump);
        }
        const QString flash = tr("Flash a Group");
        if (groups.isEmpty())
            add(QStringLiteral("flash"), tr("Flash a Group (the show has no fixture groups)"), false, false);
        for (const FixtureGroup *g : groups)
            add(QStringLiteral("flash:%1").arg(g->id()), g->name(), isJob(ControlMap::FlashGroupTarget, g->id()),
                true, flash);
        const QString tap = tr("Tap the Tempo");
        for (int m = 0; m < masters; ++m)
            add(QStringLiteral("tap:%1").arg(m), speed->name(m), isJob(ControlMap::TapTarget, quint32(m)), true, tap);
        add(QStringLiteral("blind"), tr("Blind"), isJob(ControlMap::BlindTarget, 0));
        // Spotter status N (H4): a lamp only, never a hold, an arm or a kill.
        {
            const QString status = tr("Spotter Status (lamp only)");
            const QString refusal = cm->statusJobRefusal(universe, c.channel);
            const OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
            const QList<OutputRuleKeeper::Spotter> people = keeper != nullptr ? keeper->spotterPeople()
                                                                              : QList<OutputRuleKeeper::Spotter>();
            if (!refusal.isEmpty())
                add(QStringLiteral("spotter"), tr("Spotter Status (not on this key)"), false, false);
            else if (people.isEmpty())
                add(QStringLiteral("spotter"), tr("Spotter Status (the show has no spotters)"), false, false);
            for (int i = 0; refusal.isEmpty() && i < people.size(); ++i)
                add(QStringLiteral("spotter:%1").arg(people.at(i).id), tr("%1. %2").arg(i + 1).arg(people.at(i).name),
                    isJob(ControlMap::SpotterStatusTarget, people.at(i).id), true, status);
        }
        add(QStringLiteral("cycle"), tr("Cycle (Timeline)"), isJob(ControlMap::CycleTimelineTarget, 0));
        add(QStringLiteral("store"), tr("Edit Live: Store"), isJob(ControlMap::EditLiveStoreTarget, 0));
        // What the encoders turned on the Show Tree's open layer, kept: Design only.
        add(QStringLiteral("record"), tr("Record into Cue"), isJob(ControlMap::RecordCueTarget, 0));
        /* Blackout follows the Blackout key guard on every board (Q369):
           held for a second where it says (Settings ▸ Control
           Surfaces), so it needs no Shift. */
        add(QStringLiteral("blackout"), blackoutJobText(cm->blackoutGuard()->mode()),
            isJob(ControlMap::BlackoutTarget, 0), c.channel != cm->shiftChannelOf(universe));
        /* The other dangerous ones take two controls: Shift held, as
           Shift+STOP. A board with no Shift cannot have them (the operator rules). */
        const bool shift = m_doc->controlMap()->shiftChannelOf(universe) != 0xFFFFFFFF
                           && c.channel != m_doc->controlMap()->shiftChannelOf(universe);
        const QString needs = tr("needs a Shift key");
        add(QStringLiteral("clear"), shift ? tr("Clear the Selection (Shift+)")
                                           : tr("Clear the Selection (%1)").arg(needs),
            isJob(ControlMap::ClearSelectionTarget, 0), shift);
        add(QStringLiteral("update"), shift ? tr("Update Cue (Shift+)") : tr("Update Cue (%1)").arg(needs),
            isJob(ControlMap::UpdateCueTarget, 0), shift);
        /* The app's Design / Operate switch (bench XT25): one press to
           Operate, Shift+ to leave it (and the screen asks). */
        add(QStringLiteral("mode"), shift ? tr("Design / Operate (Shift+ to leave Operate)")
                                          : tr("Design / Operate (%1)").arg(needs),
            isJob(ControlMap::DesignOperateTarget, 0), shift);
        const QString fade = shift ? tr("Fade and Stop (Shift+)") : tr("Fade and Stop (%1)").arg(needs);
        for (quint32 sec : { 1u, 3u, 5u, 10u, 30u })
            add(QStringLiteral("fadestop:%1").arg(sec), tr("Over %1 s").arg(sec),
                isJob(ControlMap::FadeStopTarget, sec), shift, fade);
        const PageSet set = pages->pageSet(universe);
        if (set.isValid())
        {
            add(QStringLiteral("page-prev"), tr("Page ◀ (previous page)"), set.previousKey() == c.channel);
            add(QStringLiteral("page-next"), tr("Page ▶ (next page)"), set.nextKey() == c.channel);
            for (int p = 0; p < set.pages().size(); ++p)
                add(QStringLiteral("page:%1").arg(p), tr("Page: %1").arg(set.pages().at(p).name),
                    set.pages().at(p).key == c.channel);
        }
    }
    /* The Grand Master is a fader's or a knob's alone (board Q368): never
       a key -- a button would slam the stage to full or black -- nor an
       endless encoder, whose relative steps are no level. */
    if ((c.isFader() || c.kind == SurfaceLayout::Knob) && desk->grandMasterRefusal(universe, channel).isEmpty())
        add(QStringLiteral("gm"), tr("Grand Master"), isRole(DeskRecord::GrandMaster));
    if (c.isFader())
    {
        const QString level = tr("A Group's Level");
        if (groups.isEmpty())
            add(QStringLiteral("level"), tr("A Group's Level (the show has no fixture groups)"), false, false);
        for (const FixtureGroup *g : groups)
            add(QStringLiteral("level:%1").arg(g->id()), g->name(), isJob(ControlMap::GroupLevelTarget, g->id()),
                true, level);
        const QString effects = tr("Effect Speed");
        for (int m = 0; m < masters; ++m)
            add(QStringLiteral("speed:%1").arg(m), speed->name(m), isJob(ControlMap::EffectSpeedTarget, quint32(m)),
                true, effects);
        add(QStringLiteral("size"), tr("Effect Size"), isJob(ControlMap::EffectSizeTarget, 0));
    }
    /* The board's Shift or a stop-chord key (A4): no show job, greyed and
       said -- the same refusal as Assign to Control… (ControlOwners). */
    ControlOwners::Owner boardKey;
    if (ControlOwners::boardKeyOwner(m_doc, universe, c.channel, &boardKey))
    {
        static const QStringList kShowJobs = { QStringLiteral("subgo"), QStringLiteral("hit"), QStringLiteral("firehit"), QStringLiteral("song-next"),
                                               QStringLiteral("song-prev"), QStringLiteral("cue"),
                                               QStringLiteral("flash"), QStringLiteral("tap"),
                                               QStringLiteral("blind"), QStringLiteral("spotter"),
                                               QStringLiteral("cycle"), QStringLiteral("store"),
                                               QStringLiteral("blackout"), QStringLiteral("clear"),
                                               QStringLiteral("fadestop"), QStringLiteral("level"),
                                               QStringLiteral("speed"), QStringLiteral("size"),
                                               QStringLiteral("mode") };
        for (Job &j : out)
            if (kShowJobs.contains(j.key.section(QLatin1Char(':'), 0, 0)))
                j.enabled = false;
        add(QStringLiteral("boardkey"), boardKey.kind == ControlOwners::Shift
                                            ? tr("%1: kept for Shift, no show job").arg(boardKey.thing)
                                            : tr("%1: kept for the stop, no show job").arg(boardKey.thing),
            false, false);
    }
    // Anything else is learned by a press, so the board has to be there.
    if (desk->isBoardHere(universe))
        add(QStringLiteral("other"), tr("Other… (Assign to Control)"));
    else
        add(QStringLiteral("other"), tr("Other… (plug the board in first)"), false, false);
    // No job: what this control has of the desk, the pages or the Control Map.
    bool has = false;
    for (const Job &j : std::as_const(out))
        has = has || j.checked;
    has = has || !cm->bindingsOn(universe, channel).isEmpty();
    add(QStringLiteral("none"), tr("No job"), false, has);
    if (!m_doc->hitButtons()->isDefault(mv->layout().profileName()))
        add(QStringLiteral("hits-default"), tr("All Hit Keys Back to Default"));
    return out;
}

QMenu *SurfaceMaps::jobMenu(quint32 universe, quint32 channel)
{
    SurfaceMapView *mv = m_views.value(universe);
    const QList<Job> jobs = jobsFor(universe, channel);
    if (mv == nullptr || jobs.isEmpty())
        return nullptr;
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("surfaceJobMenu%1").arg(universe));
    const int i = mv->layout().indexOf(channel);
    const SurfaceLayout::Control &c = mv->layout().controls().at(i);
    const QString now = mv->jobText(channel);
    // Where the job is kept, in the desk's words (Q432): "F6 · Blackout · this computer".
    const QString kept = mv->kept(channel);
    QAction *title = menu->addAction(now.isEmpty() ? tr("%1 · Free").arg(c.face)
                                     : kept.isEmpty() ? tr("%1 · %2").arg(c.face, now)
                                                      : tr("%1 · %2 · %3").arg(c.face, now, kept));
    title->setEnabled(false);
    menu->addSeparator();
    auto addJob = [&](const Job &j) {
        QAction *a = menu->addAction(j.text);
        a->setData(j.key);
        a->setCheckable(j.key != QLatin1String("other") && j.key != QLatin1String("none") && j.key != QLatin1String("boardkey")
                        && j.key != QLatin1String("hits-default"));
        a->setChecked(j.checked);
        a->setEnabled(j.enabled);
        connect(a, &QAction::triggered, this, [this, universe, channel, key = j.key]() {
            QString why;
            if (!applyJob(universe, channel, key, &why) && !why.isEmpty())
                QToolTip::showText(QCursor::pos(), why, this);
        });
    };
    bool sep = false;
    QHash<QString, QMenu *> subs;
    for (const Job &j : jobs)
    {
        if (!sep && (j.key == QLatin1String("other")))
        {
            menu->addSeparator();
            sep = true;
        }
        if (j.group.isEmpty())
        {
            addJob(j);
            continue;
        }
        // A job with an N: its choices in a submenu, ticked when one is the control's.
        QMenu *sub = subs.value(j.group);
        if (sub == nullptr)
        {
            sub = menu->addMenu(j.group);
            sub->setObjectName(QStringLiteral("surfaceJobSub"));
            sub->menuAction()->setEnabled(false);   // enabled by a choice that is
            subs.insert(j.group, sub);
        }
        QAction *a = sub->addAction(j.text);
        a->setData(j.key);
        a->setCheckable(true);
        a->setChecked(j.checked);
        a->setEnabled(j.enabled);
        if (j.checked)
            sub->menuAction()->setText(tr("%1: %2").arg(j.group, j.text));
        sub->menuAction()->setEnabled(sub->menuAction()->isEnabled() || j.enabled);
        connect(a, &QAction::triggered, this, [this, universe, channel, key = j.key]() {
            QString why;
            if (!applyJob(universe, channel, key, &why) && !why.isEmpty())
                QToolTip::showText(QCursor::pos(), why, this);
        });
    }
    if (c.turns())
    {
        QAction *note = new QAction(tr("A knob turns what the page says."), menu);
        note->setEnabled(false);
        menu->insertAction(menu->actions().at(2), note);
    }
    if (!m_undo.text.isEmpty())
    {
        menu->addSeparator();
        QAction *u = menu->addAction(tr("Undo: %1").arg(m_undo.text));
        u->setObjectName(QStringLiteral("surfaceJobUndo"));
        connect(u, &QAction::triggered, this, [this]() { undoLast(); });
    }
    return menu;
}

void SurfaceMaps::showJobMenu(quint32 universe, quint32 channel, const QPoint &globalPos)
{
    QMenu *menu = jobMenu(universe, channel);
    if (menu == nullptr)
        return;
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(globalPos);
}

bool SurfaceMaps::putSpotters(quint32 universe, QString *summary)
{
    auto tell = [summary](const QString &text) {
        if (summary != nullptr)
            *summary = text;
    };
    if (!unlocked(tr("Enter the show's PIN to change a control's job.")))
    {
        tell(tr("The show's PIN is needed to change a job in Operate."));
        return false;
    }
    ControlMap *cm = m_doc->controlMap();
    QList<ControlMap::Binding> placed;
    QString text;
    // Each spotter's pad already bound elsewhere: put back where it was by Undo.
    QList<ControlMap::Binding> movedFrom;
    const OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    const QList<OutputRuleKeeper::Spotter> people = keeper != nullptr ? keeper->spotterPeople()
                                                                      : QList<OutputRuleKeeper::Spotter>();
    for (const OutputRuleKeeper::Spotter &p : people)
        if (const ControlMap::Binding *was = cm->binding(ControlMap::spotterStatus(p.id)))
            if (was->universe != universe)
                movedFrom << *was;
    if (!cm->putSpottersOn(universe, &text, &placed))
    {
        tell(text);
        return false;
    }
    tell(text);
    if (!placed.isEmpty())
    {
        m_undo.text = text;
        m_undo.undo = [this, placed, movedFrom]() {
            ControlMap *map = m_doc->controlMap();
            for (const ControlMap::Binding &b : placed)
                map->removeBinding(b.target);
            for (const ControlMap::Binding &b : movedFrom)
                map->setBinding(b);
        };
    }
    refresh();
    return true;
}

bool SurfaceMaps::undoLast()
{
    if (!m_undo.undo)
        return false;
    if (!unlocked(tr("Enter the show's PIN to change a control's job.")))
        return false;
    const std::function<void()> undo = m_undo.undo;
    m_undo = Undo();
    undo();
    refresh();
    return true;
}

bool SurfaceMaps::applyJob(quint32 universe, quint32 channel, const QString &key, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    SurfaceMapView *mv = m_views.value(universe);
    const int idx = mv != nullptr ? mv->layout().indexOf(channel) : -1;
    if (idx < 0)
        return refuse(tr("That control is not on this board."));
    const SurfaceLayout::Control c = mv->layout().controls().at(idx);
    DeskRecord *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    SurfacePages *pages = cm->surfacePages();

    if (key == QLatin1String("other"))
    {
        // The thing is assigned from where it is; the control is told which one to press.
        QMessageBox *box = new QMessageBox(QMessageBox::Information, tr("Assign to Control"),
                                           tr("Right-click the cue list, cue, hit, scene or effect, choose "
                                              "Assign to Control…, and press %1 on the board.").arg(c.face), QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->setObjectName(QStringLiteral("surfaceJobOther"));
        box->open();
        return true;
    }
    if (!unlocked(tr("Enter the show's PIN to change a control's job.")))
        return refuse(tr("The show's PIN is needed to change a job in Operate."));

    // One step of Undo: the desk's roles, the board's page keys and the control's triggers, as they were.
    QList<DeskRecord::Binding> roles;
    for (DeskRecord::Role r : DeskRecord::roles())
        roles << desk->binding(r);
    const QList<DeskRecord::Job> deskJobs = desk->jobs();
    const SurfacePages::KeyState keys = pages->keyState(universe);
    const QList<ControlMap::Binding> triggers = cm->bindingsOn(universe, channel);
    /* A board that is not plugged in: its type's own keys are given now, as
       its first plug-in would, so the one changed here stays changed. Its
       type's STOP key is left for STOP: it is given when the board comes. */
    if (!desk->isBoardHere(universe))
    {
        if (key != QLatin1String("stop") && desk->isFirstTime(universe)
            && mv->layout().roleChannel(DeskRecord::roleKey(DeskRecord::Stop)) == c.channel)
            return refuse(tr("%1 is this board's STOP when it is plugged in. Change it then.").arg(c.face));
        if (desk->isLocked())
        {
            if (!askPin(this, tr("Enter the show's PIN to change this computer's console keys."), m_doc))
                return refuse(desk->lockedText());
        }
        desk->setUnlocked(true);
        desk->giveDefaultJobs(universe);
        desk->relock();
    }
    HitButtons *hits = m_doc->hitButtons();
    const QString board = mv->layout().profileName();
    const HitButtons::Changes hitChanges = hits->changes();
    QString text;
    bool ok = false;
    QString reason;
    // A board job moved here from another control: Undo puts it back there.
    QList<ControlMap::Binding> movedFrom;

    /* A board job (Q355): the show's, kept with it. One job per control:
       the desk's role on it, its page key and its other triggers go. */
    ControlMap::Target job;
    const int colon = key.indexOf(QLatin1Char(':'));
    const QString base = colon < 0 ? key : key.left(colon);
    bool okN = colon < 0;
    const quint32 n = colon < 0 ? 0 : key.mid(colon + 1).toUInt(&okN);
    static const QHash<QString, ControlMap::TargetType> kJobs = {
        { QStringLiteral("subgo"), ControlMap::SubGoTarget },
        { QStringLiteral("firehit"), ControlMap::FireHitTarget },
        { QStringLiteral("song-next"), ControlMap::NextSongTarget },
        { QStringLiteral("song-prev"), ControlMap::PreviousSongTarget },
        { QStringLiteral("cue"), ControlMap::CueTarget },
        { QStringLiteral("flash"), ControlMap::FlashGroupTarget },
        { QStringLiteral("tap"), ControlMap::TapTarget },
        { QStringLiteral("blind"), ControlMap::BlindTarget },
        { QStringLiteral("spotter"), ControlMap::SpotterStatusTarget },
        { QStringLiteral("cycle"), ControlMap::CycleTimelineTarget },
        { QStringLiteral("store"), ControlMap::EditLiveStoreTarget },
        { QStringLiteral("record"), ControlMap::RecordCueTarget },
        { QStringLiteral("update"), ControlMap::UpdateCueTarget },
        { QStringLiteral("mode"), ControlMap::DesignOperateTarget },
        { QStringLiteral("blackout"), ControlMap::BlackoutTarget },
        { QStringLiteral("fadestop"), ControlMap::FadeStopTarget },
        { QStringLiteral("clear"), ControlMap::ClearSelectionTarget },
        { QStringLiteral("level"), ControlMap::GroupLevelTarget },
        { QStringLiteral("speed"), ControlMap::EffectSpeedTarget },
        { QStringLiteral("size"), ControlMap::EffectSizeTarget },
    };
    const bool isJobKey = kJobs.contains(base) && okN;
    // One job per control: what the desk, the page keys and the show had on it goes (the PIN where it is asked).
    auto letGo = [&]() {
        if (desk->deskControlOn(universe, c.channel))
        {
            desk->setUnlocked(true);
            for (DeskRecord::Role r : DeskRecord::roles())
            {
                const DeskRecord::Binding b = desk->binding(r);
                if (b.isSet() && b.identity == desk->boardIdentity(universe) && c.hears(b.channel))
                    desk->clear(r);
            }
            desk->relock();
        }
        // This computer's console key on it gives the control up (the PIN where the desk is locked, Q436).
        if (desk->deskJobOn(universe, c.channel))
        {
            if (desk->isLocked()
                && !askPin(this, tr("Enter the show's PIN to change this computer's console keys."), m_doc))
                return false;
            desk->setUnlocked(true);
            desk->clearJob(universe, c.channel);
            desk->relock();
        }
        pages->clearKey(universe, c.channel);
        for (const ControlMap::Binding &b : triggers)
            cm->removeBinding(b.target);
        return true;
    };
    /* A hit (HitButtons): the board's own hit keys, changed for this show. */
    const bool hitKey = base == QLatin1String("hit") && okN;
    if (hitKey)
    {
        if (c.kind != SurfaceLayout::Button && c.kind != SurfaceLayout::Pad)
            return refuse(tr("%1 takes a key.").arg(HitButtons::jobText(int(n))));
        ControlOwners::Owner boardKey;
        if (ControlOwners::boardKeyOwner(m_doc, universe, c.channel, &boardKey))
            return refuse(boardKey.fixedWhy);
        if (!HitButtons::jobs().contains(int(n)))
            return refuse(tr("Unknown job."));
        if (hits->isBusking(board))
            return refuse(tr("This board is set to Busking, so it has no hit keys. Set it to Show console first."));
        // STOP and the hazard keys never give their key up.
        for (DeskRecord::Role r : DeskRecord::roles())
        {
            const DeskRecord::Binding b = desk->binding(r);
            if ((r == DeskRecord::Stop || DeskRecord::isHazardRole(r)) && b.isSet()
                && b.identity == desk->boardIdentity(universe) && c.hears(b.channel))
                return refuse(tr("%1 is %2: give that another key first.").arg(c.face, DeskRecord::roleName(r)));
        }
        if (!letGo())
            return refuse(desk->lockedText());
        hits->setJob(board, c.channel, int(n));
        ok = true;
        text = tr("%1 is %2").arg(c.face, HitButtons::jobText(int(n)));
    }
    /* A console job (board Q431 A, Q432 A): this computer's, kept by its
       kind -- never asked. The desk's rules (DeskRecord::jobRefusal(): never
       a role's control, the Shift, the stop chord, a page key) and its PIN
       (Q436: as every desk change, Q319). */
    const bool consoleKey = isJobKey && ControlMap::isConsoleJob(kJobs.value(base));
    if (hitKey)
        ;   // done above
    else if (consoleKey)
    {
        job = ControlMap::job(kJobs.value(base), n);
        const QString k = ControlMap::consoleJobKey(job);
        /* The desk's GO, Back or Grand Master on the key gives it up (one job
           per control, as for the show's jobs; Undo brings it back). STOP and
           the hazard keys never do: jobRefusal() says so. */
        const QString here = desk->boardIdentity(universe);
        QList<DeskRecord::Role> giving;
        for (DeskRecord::Role r : DeskRecord::roles())
        {
            const DeskRecord::Binding b = desk->binding(r);
            if (b.isSet() && b.identity == here && c.hears(b.channel))
            {
                if (r == DeskRecord::Stop || DeskRecord::isHazardRole(r))
                    return refuse(desk->jobRefusal(universe, c.channel, k));
                giving << r;
            }
        }
        if (desk->isLocked())
        {
            if (!askPin(this, tr("Enter the show's PIN to change this computer's console keys."), m_doc))
                return refuse(desk->lockedText());
        }
        for (DeskRecord::Role r : std::as_const(giving))
        {
            desk->setUnlocked(true);
            desk->clear(r);
        }
        const QString no = desk->jobRefusal(universe, c.channel, k);
        if (!no.isEmpty())
        {
            // Nothing given: the roles it gave up come back.
            for (int i = 0; i < int(giving.size()); ++i)
            {
                desk->setUnlocked(true);
                desk->setBinding(giving.at(i), roles.at(int(giving.at(i))));
            }
            desk->relock();
            return refuse(no);
        }
        desk->setUnlocked(true);
        ok = desk->setJob(universe, c.channel, k, &reason);
        desk->relock();
        if (ok)
        {
            // One job per control: its page job and the show's triggers on it go.
            pages->clearKey(universe, c.channel);
            for (const ControlMap::Binding &b : triggers)
                cm->removeBinding(b.target);
        }
        text = ControlMap::isGuardedJob(job.type) ? tr("%1 is Shift+%2 (this computer)").arg(c.face, cm->targetName(job))
                                                  : tr("%1 is %2 (this computer)").arg(c.face, cm->targetName(job));
    }
    else if (isJobKey)
    {
        job = ControlMap::job(kJobs.value(base), n);
        const bool keyKind = c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad;
        if (ControlMap::isFaderJob(job.type) ? !c.isFader() : !keyKind)
            return refuse(ControlMap::isFaderJob(job.type) ? tr("%1 takes a fader.").arg(cm->targetName(job))
                                                           : tr("%1 takes a key.").arg(cm->targetName(job)));
        if (!cm->targetExists(job))
            return refuse(tr("That is not in the show any more."));
        // The board's Shift or a stop-chord key (A4): Assign to Control…'s own refusal.
        ControlOwners::Owner boardKey;
        if (ControlOwners::boardKeyOwner(m_doc, universe, c.channel, &boardKey))
            return refuse(boardKey.fixedWhy);
        if (job.type == ControlMap::SpotterStatusTarget)
        {
            const QString why2 = cm->statusJobRefusal(universe, c.channel);
            if (!why2.isEmpty())
                return refuse(why2);
        }
        // Blackout on the Shift key would arm with every Shift+STOP (Q369).
        if (job.type == ControlMap::BlackoutTarget && cm->shiftChannelOf(universe) == c.channel)
            return refuse(tr("%1 is this board's Shift key: give Blackout another key.").arg(c.face));
        // Two controls, never one press: a board with a Shift key only.
        if (ControlMap::isGuardedJob(job.type)
            && (cm->shiftChannelOf(universe) == 0xFFFFFFFF || cm->shiftChannelOf(universe) == c.channel))
            return refuse(tr("%1 takes two controls, Shift and the key: this board has no Shift key to "
                             "hold.").arg(cm->targetName(job)));
        if (!letGo())
            return refuse(desk->lockedText());
        if (const ControlMap::Binding *was = cm->binding(job))
            movedFrom << *was;
        cm->setBinding(ControlMap::Binding(universe, c.channel, job, ControlMap::modesFor(job.type).first()));
        ok = cm->binding(job) != nullptr;
        if (!ok)
            reason = tr("That job could not be given to %1.").arg(c.face);
        text = ControlMap::isGuardedJob(job.type) ? tr("%1 is Shift+%2").arg(c.face, cm->targetName(job))
                                                  : tr("%1 is %2").arg(c.face, cm->targetName(job));
    }

    auto assign = [&](DeskRecord::Role r) {
        // The PIN was asked above, for this change: the desk takes it once.
        desk->setUnlocked(true);
        ok = desk->assignRole(r, universe, c.channel, &reason);
        desk->relock();
        // The show's trigger on a desk control is kept, not armed (Q309); the page key leaves.
        if (ok)
            pages->clearKey(universe, c.channel);
        // This computer's console key there gives way to the role (one job per control).
        if (ok)
        {
            desk->setUnlocked(true);
            desk->clearJob(universe, c.channel);
            desk->relock();
        }
        text = tr("%1 is %2").arg(c.face, DeskRecord::roleName(r));
    };
    if (isJobKey || consoleKey || hitKey)
        ;   // done above
    else if (key == QLatin1String("hits-default"))
    {
        hits->backToDefault(board);
        ok = true;
        text = tr("%1's hit keys back to default").arg(mv->layout().shortName());
    }
    else if (key == QLatin1String("go"))
        assign(DeskRecord::Go);
    else if (key == QLatin1String("back"))
        assign(DeskRecord::Back);
    else if (key == QLatin1String("stop"))
        assign(DeskRecord::Stop);
    else if (key == QLatin1String("gm"))
    {
        // A fader or a knob; never a key nor an endless encoder (Q368).
        if (c.kind == SurfaceLayout::Encoder)
            return refuse(tr("The Grand Master takes a fader or a knob: %1 is an endless encoder.").arg(c.face));
        if (!c.isFader() && !c.turns())
            return refuse(tr("The Grand Master takes a fader or a knob: %1 is a button.").arg(c.face));
        if (!desk->grandMasterRefusal(universe, c.channel).isEmpty())
            return refuse(desk->grandMasterRefusal(universe, c.channel));
        assign(DeskRecord::GrandMaster);
    }
    else if ((key == QLatin1String("page-prev") || key == QLatin1String("page-next") || key.startsWith(QLatin1String("page:")))
             && desk->deskControlOn(universe, c.channel))
    {
        return refuse(tr("%1 is one of this computer's desk controls: give it \"No job\" first.").arg(c.face));
    }
    else if ((key == QLatin1String("page-prev") || key == QLatin1String("page-next") || key.startsWith(QLatin1String("page:")))
             && desk->hasJobOn(universe, c.channel))
    {
        // A key never has two jobs: this computer's console key is let go first, by the person.
        return refuse(tr("%1 is one of this computer's console keys: give it \"No job\" first.").arg(c.face));
    }
    else if (key == QLatin1String("page-prev") || key == QLatin1String("page-next"))
    {
        ok = pages->setStepKey(universe, key == QLatin1String("page-next") ? 1 : -1, c.channel);
        if (!ok)
            reason = tr("This board has no pages, or %1 is a desk control.").arg(c.face);
        text = tr("%1 is %2").arg(c.face, key == QLatin1String("page-next") ? tr("Page ▶") : tr("Page ◀"));
    }
    else if (key.startsWith(QLatin1String("page:")))
    {
        const int p = key.mid(5).toInt();
        ok = pages->setPageKey(universe, p, c.channel);
        if (!ok)
            reason = tr("This board has no pages, or %1 is a desk control.").arg(c.face);
        text = tr("%1 brings page %2").arg(c.face, p >= 0 && p < pages->pageSet(universe).pages().size()
                                                       ? pages->pageSet(universe).pages().at(p).name : QString());
    }
    else if (key == QLatin1String("none"))
    {
        ok = true;
        desk->setUnlocked(true);
        for (DeskRecord::Role r : DeskRecord::roles())
        {
            const DeskRecord::Binding b = desk->binding(r);
            if (b.isSet() && b.identity == desk->boardIdentity(universe) && c.hears(b.channel))
                desk->clear(r);
        }
        desk->relock();
        // This computer's console job on it too (the PIN, where the desk is locked: Q436).
        if (!desk->jobsOf(desk->boardIdentity(universe)).isEmpty())
        {
            bool had = false;
            for (const DeskRecord::Job &j : desk->jobsOf(desk->boardIdentity(universe)))
                had = had || c.hears(j.channel);
            if (had && desk->isLocked())
            {
                if (!askPin(this, tr("Enter the show's PIN to change this computer's console keys."), m_doc))
                    return refuse(desk->lockedText());
            }
            for (const DeskRecord::Job &j : desk->jobsOf(desk->boardIdentity(universe)))
                if (c.hears(j.channel))
                {
                    desk->setUnlocked(true);
                    desk->clearJob(j.identity, j.channel);
                }
            desk->relock();
        }
        pages->clearKey(universe, c.channel);
        for (const ControlMap::Binding &b : triggers)
            cm->removeBinding(b.target);
        if (hits->job(board, c.channel) != HitButtons::Nothing)
            hits->setJob(board, c.channel, HitButtons::Nothing);
        text = tr("%1: no job").arg(c.face);
    }
    else
    {
        return refuse(tr("Unknown job."));
    }
    if (!ok)
        return refuse(reason);

    m_undo.text = text;
    m_undo.undo = [this, universe, channel = c.channel, roles, keys, triggers, movedFrom, deskJobs, hitChanges]() {
        // What this control does now goes; what it and the moved job's control had comes back.
        ControlMap *map = m_doc->controlMap();
        for (const ControlMap::Binding &b : map->bindingsOn(universe, channel))
            if (!triggers.contains(b))
                map->removeBinding(b.target);
        for (const ControlMap::Binding &b : movedFrom)
            map->setBinding(b);
        DeskRecord *d = m_doc->deskRecord();
        d->setUnlocked(true);
        int n = 0;
        for (DeskRecord::Role r : DeskRecord::roles())
        {
            d->setUnlocked(true);
            d->setBinding(r, roles.at(n++));
        }
        /* The page keys before the console jobs: a job put back on a key the
           page keys still had would be said to go off there for nothing. */
        m_doc->controlMap()->surfacePages()->setKeyState(universe, keys);
        // This computer's console jobs as they were (the PIN was asked for Undo itself).
        d->setUnlocked(true);
        d->setJobs(deskJobs);
        d->relock();
        for (const ControlMap::Binding &b : triggers)
            m_doc->controlMap()->setBinding(b, true);
        m_doc->hitButtons()->setChanges(hitChanges, m_doc->hitButtons()->busking());
    };
    refresh();
    refreshPages();
    return true;
}

void SurfaceMaps::refresh()
{
    for (SurfaceMapView *mv : std::as_const(m_views))
        mv->refresh();
    for (auto it = m_titles.constBegin(); it != m_titles.constEnd(); ++it)
        updateTitle(it.key());
}

QString SurfaceMaps::titleText(quint32 universe) const
{
    QLabel *l = m_titles.value(universe);
    return l != nullptr ? l->text() : QString();
}

void SurfaceMaps::updateTitle(quint32 universe)
{
    QLabel *title = m_titles.value(universe);
    SurfaceMapView *mv = m_views.value(universe);
    const QString profileName = m_doc->inputOutputMap()->boardProfileName(universe);
    const SurfaceLayout layout = mv != nullptr ? mv->layout() : SurfaceLayout::forProfile(profileName);
    if (title == nullptr)
        return;
    // The window's page names the board over this line already.
    QStringList parts;
    if (!m_picker)
        parts << QStringLiteral("<b>%1</b>").arg(layout.name().toHtmlEscaped())
              << tr("Universe %1").arg(universe + 1).toHtmlEscaped();
    // A mixer board's mode and strips, as its footer chip says them ("Cues · 1-8").
    const QString mode = m_doc->controlMap()->transport()->modeText(universe);
    if (!mode.isEmpty())
        parts << QStringLiteral("<b>%1</b>").arg(mode.toHtmlEscaped());
    if (SurfaceRatings::forProfile(profileName).isValid())
        parts << QStringLiteral("<a href=\"#ratings\">%1</a>").arg(tr("Ratings").toHtmlEscaped());
    title->setText(parts.join(QStringLiteral(" · ")));
    // How well this board does each job (SurfaceRatings, from its layout), as a tooltip.
    title->setToolTip(SurfaceRatings::tooltip(SurfaceRatings::forProfile(profileName)));
}

void SurfaceMaps::showOnly(quint32 universe)
{
    if (m_rebuildQueued)
        rebuild();
    if (!m_blocks.contains(universe))
        return;
    m_only = universe;
    applyFilter();
    showMap(universe);
}

void SurfaceMaps::showAll()
{
    m_only = 0xFFFFFFFF;
    applyFilter();
}

void SurfaceMaps::setBoardPicker(bool on)
{
    m_picker = on;
    rebuild();
}

void SurfaceMaps::setOptionHosts(QVBoxLayout *show, QVBoxLayout *computer)
{
    m_showHost = show;
    m_computerHost = computer;
    if (m_picker)
        rebuild();
}

void SurfaceMaps::openJobMenu(quint32 universe, quint32 channel, const QPoint &globalPos)
{
    showJobMenu(universe, channel, globalPos);
}

bool SurfaceMaps::showBoard(quint32 universe)
{
    if (m_rebuildQueued)
        rebuild();
    if (!m_blocks.contains(universe))
        return false;
    showOnly(universe);
    return true;
}

bool SurfaceMaps::isBoardShown(quint32 universe) const
{
    const QWidget *b = m_blocks.value(universe);
    return b != nullptr && !b->isHidden();
}

void SurfaceMaps::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    // Leaving the page ends "this board alone": Connections lists them all.
    if (m_only != 0xFFFFFFFF && !m_picker)
        showAll();
}

void SurfaceMaps::applyFilter()
{
    const bool one = m_only != 0xFFFFFFFF && m_blocks.contains(m_only);
    for (auto it = m_blocks.constBegin(); it != m_blocks.constEnd(); ++it)
        it.value()->setVisible(!one || it.key() == m_only);
    for (const QMap<quint32, QWidget *> &options : { m_showOptions, m_computerOptions })
        for (auto it = options.constBegin(); it != options.constEnd(); ++it)
            it.value()->setVisible(one && it.key() == m_only);
    for (QPushButton *b : std::as_const(m_allButtons))
        b->setVisible(one && m_blocks.size() > 1 && !m_picker);
    if (QWidget *f = findChild<QWidget *>(QStringLiteral("surfaceMapFallback")))
        f->setVisible(!one);
}

void SurfaceMaps::showMap(quint32 universe)
{
    if (m_rebuildQueued)
        rebuild();
    QWidget *block = m_blocks.value(universe);
    if (block == nullptr)
        return;
    for (QWidget *w = parentWidget(); w != nullptr; w = w->parentWidget())
        if (QScrollArea *scroll = qobject_cast<QScrollArea *>(w))
        {
            // Its top at the top: the name, where GO is, the legend, then the board.
            if (scroll->widget() != nullptr)
                scroll->verticalScrollBar()->setValue(block->mapTo(scroll->widget(), QPoint(0, 0)).y());
            break;
        }
    if (SurfaceMapView *mv = m_views.value(universe))
        mv->setFocus();
}
