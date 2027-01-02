/*
  Q Light Controller Plus
  showtreeplay.cpp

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

/*
 * Play / Stop and Solo on the Show Tree's own cue and layer pages.
 *
 * Until 0.4.0 they were only in the Workbench docked in the tree (W3,
 * 4984db0be): a cue opened on its page -- the usual way in -- had neither,
 * so they seemed to be gone. Here they are on both pages, the same
 * pair as the docked Workbench's:
 *
 *  - Play previews the selected cue (a layer page: the cue, the layer in
 *    context); Stop holds it until Play, or until another cue is picked.
 *  - Replay plays the selected cue again from the end of the cue before,
 *    with its fades and effects (ShowTreeController::replay()); on a layer's
 *    page too. One layer alone is its right-click's Replay This Layer.
 *  - Solo plays only the selected layer of the cue (and its child layers),
 *    as the pad walk's Solo does (ShowTreeController::setPreviewSolo).
 *    Moving to another layer of the cue solos that one; leaving the cue
 *    turns Solo off.
 *  - Operate: only the run is live, what is edited here waits for its GO --
 *    both greyed, saying why.
 *
 * Docked, the pages are lent to the Workbench, which has its own pair: the
 * pages' are hidden there.
 *
 * C (0.7, docs/design/CUE_AT_A_GLANCE.md): the pair sits in one context bar
 * at the top of each page -- EDITING and what is in edit (green: the stage
 * shows it; grey: it doesn't, and the badge says why; amber: a GO holds the
 * stage; blue, BLIND: only while Blind is on), what kind of thing it is, ⓘ for the rest, PREVIEW On
 * stage | Screens only, Play, Solo -- and a STAGE line under it only while
 * the stage shows something else. Clicking that line selects the live cue.
 */

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QEvent>
#include <QButtonGroup>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QPointer>
#include <QTimer>
#include <QToolTip>
#include <QCursor>
#include <QSettings>
#include <QTreeWidget>
#include <QLocale>
#include <QRegularExpression>
#include <utility>

#include "showtreeview.h"
#include "showtreecontroller.h"
#include "workbench.h"
#include "flowlayout.h"
#include "statecolours.h"
#include "boardtransport.h"
#include "controlmap.h"
#include "commandmessage.h"
#include "onview.h"
#include "doc.h"
#include "fadeshape.h"

using namespace ShowTree;

namespace
{
/* The bar's right half (PREVIEW, Play, Solo): never what makes a page
   scroll sideways -- on a narrow page it goes under the left half, at the
   left edge. */
class BarTail final : public QWidget
{
public:
    using QWidget::QWidget;
    QSize minimumSizeHint() const override
    {
        return QSize(0, QWidget::minimumSizeHint().height());
    }
};

/* One row while both halves fit, two when they don't; the second starts at
   the left edge, like every line of the page.

   The move happens after the event, never inside it: a Resize or
   LayoutRequest can arrive while the grid itself is mid-layout (setting
   the bar's minimum size resizes the bar), and taking the tail out of the
   grid then freed the item the layout was walking -- a heap corruption
   only Windows' allocator caught (showtreeworkbench_test, 2026-12-15). */
class BarWrap final : public QObject
{
public:
    BarWrap(QWidget *bar, QGridLayout *grid, QWidget *head, QLabel *name, QLabel *kind, QWidget *tail,
            QWidget *preview, QWidget *after)
        : QObject(bar), m_bar(bar), m_grid(grid), m_head(head), m_name(name), m_kind(kind), m_tail(tail)
        , m_preview(preview), m_after(after)
    {
        bar->installEventFilter(this);
    }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_bar && (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest
                           || e->type() == QEvent::Show))
            schedule();
        return false;
    }
    void schedule()
    {
        if (m_pending)
            return;
        m_pending = true;
        QMetaObject::invokeMethod(this, [this]() { m_pending = false; place(); }, Qt::QueuedConnection);
    }
    void place()
    {
        if (m_bar.isNull() || m_grid.isNull() || m_head.isNull() || m_tail.isNull() || m_preview.isNull()
            || m_after.isNull() || m_name.isNull() || m_kind.isNull())
            return;
        QBoxLayout *row = qobject_cast<QBoxLayout *>(m_tail->layout());
        if (row == nullptr)
            return;
        // The tail's width with PREVIEW in it, wherever PREVIEW is now.
        const int tailWidth = m_tail->sizeHint().width()
                              + (m_split ? m_preview->sizeHint().width() + row->spacing() : 0);
        QHBoxLayout *line = qobject_cast<QHBoxLayout *>(m_head->layout());
        if (line == nullptr)
            return;
        const int nameWidth = oneLine(m_name), kindWidth = oneLine(m_kind);
        /* One row only when both read on one line there. Judged by their
           one-word minimum, the pair was squeezed to a word a line and cut
           off top and bottom (his Mac, 2026-12-25). */
        int others = 0;     // the badge, the info button and the gaps
        for (int i = 0; i < line->count(); ++i)
        {
            const QWidget *w = line->itemAt(i)->widget();
            if (w != nullptr && w != m_name && w != m_kind && !w->isHidden())
                others += w->sizeHint().width() + line->spacing();
        }
        const int headWidth = others + nameWidth + line->spacing() + kindWidth;
        const int need = headWidth + tailWidth + m_grid->horizontalSpacing();
        const bool wrap = m_bar->width() < need;
        /* Under the name and still too wide (a narrow window on macOS, whose
           buttons are wider): PREVIEW and its two buttons go up beside the
           name where that still reads on one line, else on a row of their
           own; the rest stays under them. */
        const bool split = wrap && m_bar->width() < tailWidth;
        const int previewWidth = m_preview->sizeHint().width() + m_grid->horizontalSpacing();
        const bool beside = split && headWidth + previewWidth <= m_bar->width();
        // However many lines they take in the width left, all of them show.
        const int room = !wrap ? m_bar->width() - tailWidth - m_grid->horizontalSpacing()
                         : beside ? m_bar->width() - previewWidth : m_bar->width();
        /* Short of room even so: what it is goes on a row of its own, the
           whole bar wide. Beside the name it took four lines in a font a
           little wider (buildhost, 2026-12-25). */
        const bool below = room < headWidth;
        if (below != m_below)
        {
            m_below = below;
            const bool kindShown = !m_kind->isHidden();
            (below ? static_cast<QLayout *>(line) : m_grid)->removeWidget(m_kind);
            if (below)
                m_grid->addWidget(m_kind, 1, 0, 1, 2);
            else
                line->insertWidget(line->indexOf(m_name) + 1, m_kind);
            m_kind->setVisible(kindShown);
            m_placed = false;       // the rows under it move
        }
        /* Only a share that changed: setting one asks for a new layout even
           where it is the same, and that comes back here. A cue's or layer's
           page laid itself out for ever, a processor's whole time. */
        auto share = [line](const QWidget *w, int width) {
            const int at = line->indexOf(w);
            if (at >= 0 && line->stretch(at) != qMax(1, width))
                line->setStretch(at, qMax(1, width));
        };
        share(m_name, nameWidth);
        if (!below)
            share(m_kind, kindWidth);
        const int kindTall = below ? m_kind->heightForWidth(m_bar->width()) : 0;
        if (kindTall != m_kind->minimumHeight())
            m_kind->setMinimumHeight(kindTall);
        const int tall = line->heightForWidth(qMax(room, m_head->minimumSizeHint().width()));
        if (tall != m_head->minimumHeight())
            m_head->setMinimumHeight(tall);
        if (wrap == m_wrapped && split == m_split && beside == m_beside && m_placed)
            return;
        m_placed = true;
        m_wrapped = wrap;
        const bool shown = !m_preview->isHidden();
        m_grid->removeWidget(m_tail);
        const int row1 = below ? 2 : 1;
        if (split != m_split || beside != m_beside || split)
        {
            (m_split ? static_cast<QLayout *>(m_grid) : row)->removeWidget(m_preview);
            if (beside)
                m_grid->addWidget(m_preview, 0, 1, Qt::AlignRight);
            else if (split)
                m_grid->addWidget(m_preview, row1, 0, 1, 2, Qt::AlignLeft);
            else
                row->insertWidget(row->indexOf(m_after), m_preview);
            m_split = split;
            m_beside = beside;
            // A widget that changes parent is hidden until the next events:
            // the two buttons blinked out as a page was first shown.
            m_preview->setVisible(shown);
        }
        /* On a line of its own it starts at the left edge, under EDITING: at
           the right, with nothing before it, it looked out of place (owner,
           2026-12-27). */
        if (wrap)
            m_grid->addWidget(m_tail, split && !beside ? row1 + 1 : row1, 0, 1, 2, Qt::AlignLeft);
        else
            m_grid->addWidget(m_tail, 0, 1);
    }

private:
    /** The width @a l takes on one line (a wrapping label's own hint is a
     *  guess at a nice block, not that). */
    static int oneLine(const QLabel *l)
    {
        return l->fontMetrics().horizontalAdvance(l->text()) + 2;
    }

    QPointer<QWidget> m_bar;
    QPointer<QGridLayout> m_grid;
    QPointer<QWidget> m_head;
    QPointer<QLabel> m_name;
    QPointer<QLabel> m_kind;
    QPointer<QWidget> m_tail;
    QPointer<QWidget> m_preview;
    QPointer<QWidget> m_after;
    bool m_wrapped = false;
    bool m_split = false;       //!< PREVIEW out of the tail...
    bool m_below = false;       //!< what it is, on a row under the name
    bool m_beside = false;      //!< ...and beside the name
    bool m_placed = false;
    bool m_pending = false;
};
} // namespace

bool ShowTreeView::m_screensOnly = false;

QWidget *ShowTreeView::makePageRig(QWidget *parent, const QString &prefix)
{
    ContextBar cb;
    QWidget *box = new QWidget(parent);
    box->setObjectName(prefix + QStringLiteral("Rig"));
    QVBoxLayout *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    cb.box = box;

    // One 32 px bar: what is in edit on the left, the preview on the right.
    QWidget *barW = new QWidget(box);
    barW->setObjectName(prefix + QStringLiteral("Context"));
    barW->setMinimumHeight(32);
    QGridLayout *grid = new QGridLayout(barW);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(2);
    cb.bar = barW;
    QWidget *head = new QWidget(barW);
    QHBoxLayout *hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(8);
    BarTail *tail = new BarTail(barW);
    QHBoxLayout *h = new QHBoxLayout(tail);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);
    cb.row = h;
    grid->addWidget(head, 0, 0);
    grid->addWidget(tail, 0, 1);
    grid->setColumnStretch(0, 1);

    cb.editing = new QLabel(tr("EDITING"), head);
    cb.editing->setObjectName(prefix + QStringLiteral("Editing"));
    cb.editing->setToolTip(tr("Green: the stage shows what you edit. Grey: it doesn't (Operate, Screens only, "
                              "or stopped). Amber: a GO took the stage; Play shows this instead. "
                              "Blue: Blind is on."));
    hl->addWidget(cb.editing, 0, Qt::AlignTop);
    cb.name = new QLabel(head);
    cb.name->setObjectName(prefix + QStringLiteral("EditName"));
    QFont bold = cb.name->font();
    bold.setBold(true);
    cb.name->setFont(bold);
    cb.name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    // The whole name: wraps rather than elides (UX-36).
    cb.name->setWordWrap(true);
    hl->addWidget(cb.name, 3);
    cb.kind = new QLabel(head);
    cb.kind->setObjectName(prefix + QStringLiteral("EditKind"));
    cb.kind->setWordWrap(true);
    hl->addWidget(cb.kind, 2);
    cb.info = new QToolButton(head);
    cb.info->setObjectName(prefix + QStringLiteral("Info"));
    cb.info->setText(QStringLiteral("ⓘ"));
    cb.info->setAutoRaise(true);
    cb.info->setAccessibleName(tr("About this cue"));
    connect(cb.info, &QToolButton::clicked, this, [this, b = cb.info]() {
        QToolTip::showText(b->mapToGlobal(QPoint(0, b->height())), contextInfoText(), b);
    });
    hl->addWidget(cb.info, 0, Qt::AlignTop);

    // PREVIEW and its two buttons, together: in the row, or on their own when narrow.
    QWidget *previewGroup = new QWidget(tail);
    previewGroup->setObjectName(prefix + QStringLiteral("PreviewGroup"));
    QHBoxLayout *ph = new QHBoxLayout(previewGroup);
    ph->setContentsMargins(0, 0, 0, 0);
    ph->setSpacing(6);
    h->addWidget(previewGroup);
    QLabel *previewLabel = new QLabel(tr("PREVIEW"), previewGroup);
    previewLabel->setObjectName(prefix + QStringLiteral("PreviewLabel"));
    ph->addWidget(previewLabel);
    QButtonGroup *where = new QButtonGroup(tail);
    where->setExclusive(true);
    cb.onStage = new QToolButton(tail);
    cb.onStage->setObjectName(prefix + QStringLiteral("OnStage"));
    cb.onStage->setText(tr("On stage"));
    cb.onStage->setCheckable(true);
    cb.onStage->setToolTip(tr("A cue you pick plays on the rig (Design)"));
    cb.screens = new QToolButton(tail);
    cb.screens->setObjectName(prefix + QStringLiteral("ScreensOnly"));
    cb.screens->setText(tr("Screens only"));
    cb.screens->setCheckable(true);
    cb.screens->setToolTip(tr("A cue you pick shows in the rig views only: the stage keeps what it has "
                              "(as in Operate). Play puts it on stage."));
    where->addButton(cb.onStage);
    where->addButton(cb.screens);
    connect(cb.screens, &QToolButton::toggled, this, [this](bool on) { setPreviewScreensOnly(on); });
    connect(cb.onStage, &QToolButton::toggled, this, [this](bool on) {
        if (on)
            setPreviewScreensOnly(false);
    });
    ph->addWidget(cb.onStage);
    ph->addWidget(cb.screens);

    QToolButton *play = new QToolButton(tail);
    play->setObjectName(prefix + QStringLiteral("Play"));
    play->setText(tr("Play"));
    play->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(play, &QToolButton::clicked, this, &ShowTreeView::pagePlayClicked);
    h->addWidget(play);

    QToolButton *replay = new QToolButton(tail);
    replay->setObjectName(prefix + QStringLiteral("Replay"));
    replay->setText(tr("Replay"));
    replay->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(replay, &QToolButton::clicked, this, &ShowTreeView::pageReplayClicked);
    addReplayMenu(replay, m_doc);
    h->addWidget(replay);

    QToolButton *solo = new QToolButton(tail);
    solo->setObjectName(prefix + QStringLiteral("Solo"));
    solo->setText(tr("Solo"));
    solo->setCheckable(true);
    solo->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(solo, &QToolButton::toggled, this, &ShowTreeView::pageSoloToggled);
    h->addWidget(solo);
    new BarWrap(barW, grid, head, cb.name, cb.kind, tail, previewGroup, play);
    v->addWidget(barW);

    // STAGE: only while the stage shows something else.
    cb.stage = new QToolButton(box);
    cb.stage->setObjectName(prefix + QStringLiteral("Stage"));
    cb.stage->setAutoRaise(true);
    cb.stage->setToolButtonStyle(Qt::ToolButtonTextOnly);
    cb.stage->setToolTip(tr("What the audience sees now. Click to select it."));
    cb.stage->hide();
    connect(cb.stage, &QToolButton::clicked, this, [this]() {
        quint32 live = invalidId();
        contextStageText(&live);
        if (live != invalidId())
            selectNode(live);
    });
    v->addWidget(cb.stage);

    // HITS: the cue's own, each played while its button is held (Design).
    cb.hits = new QWidget(box);
    cb.hits->setObjectName(prefix + QStringLiteral("Hits"));
    cb.hitsFlow = new FlowLayout(cb.hits, 0, 6, 4);
    cb.hits->hide();
    v->addWidget(cb.hits);

    m_pagePlay << play;
    m_pageSolo << solo;
    m_pageReplay << replay;
    m_contextBars << cb;
    return box;
}

QWidget *ShowTreeView::contextBar(const QString &prefix) const
{
    for (const ContextBar &cb : m_contextBars)
        if (cb.box != nullptr && cb.box->objectName() == prefix + QStringLiteral("Rig"))
            return cb.box;
    return nullptr;
}

void ShowTreeView::setPreviewScreensOnly(bool on)
{
    if (m_screensOnly == on)
        return;
    m_screensOnly = on;
    if (!on)
        m_previewStopped = false;   // back on stage: what is in edit plays
    else if (currentCueId() != invalidId())
        m_st->markEdited(currentCueId());
    if (Workbench *bench = dockedWorkbench())
        bench->previewWhereChanged();       // it plays the cue while it is docked
    syncPreview();
    updatePageRig();
}

QString ShowTreeView::previewWhereKey()
{
    return QStringLiteral("showtree/previewWhere");
}

QString ShowTreeView::previewWhereSetting()
{
    const QString v = QSettings().value(previewWhereKey(), QStringLiteral("stage")).toString();
    return v == QLatin1String("screens") || v == QLatin1String("auto") ? v : QStringLiteral("stage");
}

void ShowTreeView::setPreviewWhereSetting(const QString &where)
{
    if (where == previewWhereSetting() && QSettings().contains(previewWhereKey()))
        return;
    QSettings().setValue(previewWhereKey(), where);
    if (ShowTreeView *view = instance())
        view->applyPreviewWhere(true);
}

void ShowTreeView::applyPreviewWhere(bool force)
{
    const QString where = previewWhereSetting();
    if (where != QLatin1String("auto"))
    {
        m_previewAutoRunning = -1;
        if (force)
            setPreviewScreensOnly(where == QLatin1String("screens"));
        return;
    }
    // Auto: follow the run. Only a start or a stop switches, so a click on
    // the bar holds until the next one.
    const int running = m_st->listsRunning().isEmpty() ? 0 : 1;
    if (!force && running == m_previewAutoRunning)
        return;
    m_previewAutoRunning = running;
    setPreviewScreensOnly(running == 1);
}

QString ShowTreeView::contextEditingText() const
{
    const quint32 cueId = currentCueId();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    if (list == nullptr)
        return QString();
    return m_st->cueLabel(*list, list->indexOf(cueId));
}

QString ShowTreeView::contextKindText() const
{
    const quint32 cueId = currentCueId();
    const Cue *cue = cueId == invalidId() ? nullptr : m_st->cue(cueId);
    if (cue == nullptr)
        return QString();
    const NodeKind kind = currentKind();
    if (kind == LayerNode || kind == TrackedLayerNode)
    {
        if (QTreeWidgetItem *it = m_tree->currentItem())
            return tr("LAYER · %1").arg(it->text(0).trimmed());
        return tr("LAYER");
    }
    auto secs = [](uint ms) {
        return QLocale().toString(ms / 1000.0, 'g', 4) + tr("s");
    };
    QStringList bits;
    // A hit: no mode, and its Hold is the time it stays up.
    if (m_st->isLook(cueId))
        return QStringList({ tr("HIT"), tr("↑%1 ↓%2").arg(secs(cue->fadeIn), secs(cue->fadeOut)),
                             tr("hold %1").arg(secs(ShowTreeController::hitHoldMs(*cue))) })
            .join(QStringLiteral(" · "));
    bits << tr("CUE");
    switch (cue->mode)
    {
        case CueMode::Track: bits << tr("Track"); break;
        case CueMode::Block: bits << tr("Block"); break;
        case CueMode::CueOnly: bits << tr("Cue-only"); break;
        case CueMode::ListDefault: bits << tr("List default"); break;
    }
    bits << tr("↑%1 ↓%2").arg(secs(cue->fadeIn), secs(cue->fadeOut));
    if (cue->fadeShape != FadeShape::Linear)
        bits.last() += QLatin1Char(' ') + FadeShape::label(cue->fadeShape);
    if (cue->hold >= 0xFFFFFFFE)
        bits << tr("hold GO");
    else
        bits << tr("then %1").arg(secs(cue->hold));
    return bits.join(QStringLiteral(" · "));
}

QString ShowTreeView::contextStageText(quint32 *stageCue) const
{
    if (stageCue != nullptr)
        *stageCue = invalidId();
    const quint32 cueId = currentCueId();
    const ShowTreeController::PreviewState state = m_st->previewState();
    const bool design = !m_doc->isLocked();
    const bool showsEdit = design && !m_screensOnly && cueId != invalidId() && m_st->previewedCue() == cueId
                           && (state == ShowTreeController::PreviewState::Playing
                               || state == ShowTreeController::PreviewState::Dark);
    if (showsEdit)
        return QString();
    // The cue the run plays now, first the current production's main list.
    for (const Production &p : m_st->productions())
        for (const CueList &l : p.lists)
        {
            const quint32 c = m_st->runningCue(l.id);
            if (c == invalidId() || c == cueId)
                continue;
            if (stageCue != nullptr)
                *stageCue = c;
            return tr("STAGE: ● LIVE %1 (%2)").arg(m_st->cueLabel(l, l.indexOf(c)), l.name);
        }
    return QString();
}

QString ShowTreeView::contextInfoText() const
{
    const quint32 cueId = currentCueId();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    const Cue *cue = cueId == invalidId() ? nullptr : m_st->cue(cueId);
    if (list == nullptr || cue == nullptr)
        return QString();
    QStringList lines;
    QString prod;
    for (const Production &p : m_st->productions())
        for (const CueList &l : p.lists)
            if (l.id == list->id)
                prod = p.name;
    lines << (prod.isEmpty() ? tr("In %1").arg(list->name) : tr("In %1 · %2").arg(list->name, prod));
    lines << tr("%n layer(s)", "", int(cue->layers.count()));
    const QString rig = previewText();
    if (!rig.isEmpty())
        lines << rig;
    if (m_lookFiredBy != nullptr && !m_lookFiredBy->text().isEmpty() && m_lookFiredBy->isVisibleTo(m_lookFiredBy->window()))
    {
        QString fired = m_lookFiredBy->text();
        fired.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
        lines << tr("Fired by: %1").arg(fired);
    }
    // The layer page's words, off the page itself (owner, 2026-12-29).
    if (m_pages->currentWidget() == m_layerPage)
    {
        if (!m_layerLacks.isEmpty())
            lines << m_layerLacks;
        lines << tr("Drop a palette on the page to set it, groups or fixtures to add them to the layer.")
              << tr("A grey value comes from the cue or an earlier cue; ⋯ sets one here.");
    }
    return lines.join(QLatin1Char('\n'));
}

void ShowTreeView::refreshPageInfo()
{
    const QString text = contextInfoText();
    for (const ContextBar &cb : std::as_const(m_contextBars))
        cb.info->setToolTip(text);
}

int ShowTreeView::contextEditingRole() const
{
    const quint32 cueId = currentCueId();
    const ShowTreeController::PreviewState state = m_st->previewState();
    // Blue is Blind's alone: being in Operate, or off the stage, is not it.
    if (OnView::blindOn(m_doc))
        return StateColours::Blind;
    if (m_doc->isLocked())
        return StateColours::Muted;
    if (state == ShowTreeController::PreviewState::Held || m_st->isTrying())
        return StateColours::Warn;
    const bool showsEdit = !m_screensOnly && cueId != invalidId() && m_st->previewedCue() == cueId
                           && (state == ShowTreeController::PreviewState::Playing
                               || state == ShowTreeController::PreviewState::Dark);
    return showsEdit ? StateColours::Live : StateColours::Muted;
}

QString ShowTreeView::contextEditingBadge() const
{
    if (m_st->isTrying() && !m_doc->isLocked())
        return tr("TRYING · NOT RECORDED");
    switch (contextEditingRole())
    {
        case StateColours::Blind:
            return tr("EDITING · BLIND");
        case StateColours::Muted:
            break;
        default:
            return tr("EDITING");
    }
    if (!m_doc->isLocked())
        return m_screensOnly ? tr("EDITING · SCREENS ONLY") : tr("EDITING · NOT ON STAGE");
    // Operate: the cue that is live now can be the one in edit.
    const quint32 cueId = currentCueId();
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    if (list != nullptr && m_st->runningCue(list->id) == cueId)
        return tr("EDITING · SHOWS ON NEXT GO");
    return tr("EDITING · NOT ON STAGE");
}

QWidget *ShowTreeView::makeTryBar()
{
    m_tryBar = new QWidget(this);
    m_tryBar->setObjectName(QStringLiteral("stTryBar"));
    QHBoxLayout *row = new QHBoxLayout(m_tryBar);
    row->setContentsMargins(6, 2, 6, 2);
    QLabel *chip = new QLabel(tr("TRYING"), m_tryBar);
    chip->setStyleSheet(QStringLiteral("QLabel { %1 border-radius: 3px; padding: 1px 6px; }")
                            .arg(StateColours::chipStyle(StateColours::Warn)));
    row->addWidget(chip);
    m_tryText = new QLabel(m_tryBar);
    m_tryText->setObjectName(QStringLiteral("stTryText"));
    m_tryText->setTextFormat(Qt::PlainText);
    m_tryText->setWordWrap(true);
    row->addWidget(m_tryText, 1);
    const auto button = [this, row](const QString &text, const QString &name, const QString &tip, const QString &line) {
        QPushButton *b = new QPushButton(text, m_tryBar);
        b->setObjectName(name);
        b->setToolTip(tip);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, [this, line]() { runCommand(line); });
        row->addWidget(b);
    };
    button(tr("Keep"), QStringLiteral("stTryKeep"), tr("Record what you are trying in this cue. Or type: keep"),
           QStringLiteral("keep"));
    button(tr("Let Go"), QStringLiteral("stTryLetGo"),
           tr("Put the cue back as it is recorded. Or press Esc, or type: try off"), QStringLiteral("try off"));
    m_tryBar->hide();
    return m_tryBar;
}

void ShowTreeView::updateTryBar()
{
    if (m_tryBar == nullptr)
        return;
    const bool on = m_st->isTrying() && !m_doc->isLocked();
    if (on)
    {
        const ShowTreeController::PreviewState state = m_st->previewState();
        const QString where = OnView::blindOn(m_doc) || (m_screensOnly && !isWorkbenchDocked()) ? tr("on the screens only")
                              : state == ShowTreeController::PreviewState::Held ? tr("not on stage until you press Play")
                              : state == ShowTreeController::PreviewState::Playing || state == ShowTreeController::PreviewState::Dark
                                  ? tr("on stage")
                                  : tr("not on stage");
        const QString text = tr("%1 · %2, not recorded").arg(m_commander->triedText(), where);
        if (m_tryText->text() != text)
            m_tryText->setText(text);
    }
    m_tryBar->setVisible(on);
}

void ShowTreeView::sayTryEnded()
{
    if (m_st->isTrying())
    {
        const CueList *list = m_st->listOfCue(m_st->triedCue());
        m_triedOn = list == nullptr ? QString() : m_st->cueNumber(*list, list->indexOf(m_st->triedCue()));
        return;
    }
    const QString on = std::exchange(m_triedOn, QString());
    if (on.isEmpty() || m_tryEndSaid)
        return;
    m_tryEndedOn = on;
    m_tryEndedOver = m_commandMsg->text();
    QTimer::singleShot(0, this, &ShowTreeView::sayLetGo);
}

void ShowTreeView::sayLetGo()
{
    // Last in the row: after a line's own answer, and what sayEdit() has of the change.
    if (m_sayPending)
    {
        QTimer::singleShot(0, this, &ShowTreeView::sayLetGo);
        return;
    }
    const QString on = std::exchange(m_tryEndedOn, QString());
    if (on.isEmpty() || m_st.isNull() || m_st->isTrying() || isCommandRowTaken())
        return;
    const QString words = tr("Let go of the try on %1.").arg(on), now = m_commandMsg->text();
    if (now.isEmpty() || now == m_tryEndedOver)
    {
        ShowTreeCommand::Result r;
        r.ok = true;
        r.message = words;
        showResult(r);
        return;
    }
    const QString both = QStringLiteral("%1 · %2").arg(now, words);
    if (now == m_typedText)
        m_typedText = both;         // it goes when that does
    m_commandMsg->setText(both);
}

bool ShowTreeView::letGoOfTry()
{
    if (!m_st->isTrying())
        return false;
    runCommand(QStringLiteral("try off"));
    return true;
}

void ShowTreeView::updateHitButtons()
{
    /* The hits of the cue in edit, so they can be played over it with no
       board (owner 2026-12-23). Held, as a board's key plays them. */
    const quint32 cueId = currentCueId();
    QList<quint32> hits;
    if (!m_doc->isLocked() && cueId != invalidId())
    {
        quint32 of = cueId;
        if (const CueList *l = m_st->listOfCue(cueId))
        {
            if (l->looks)
                hits << cueId;
            else if (l->isSubCues())
                of = l->subOf;
        }
        if (hits.isEmpty())
            hits = m_st->hitsAt(HitScope::Cue, of);
    }
    QStringList sig;
    for (quint32 h : std::as_const(hits))
        sig << QStringLiteral("%1|%2|%3").arg(h).arg(m_st->hitNumber(h), m_st->cue(h)->name);
    const QString on = QStringLiteral("QToolButton { %1 border-radius: 3px; padding: 2px 6px; }")
                           .arg(StateColours::chipStyle(StateColours::Live));
    /* The one the Fire Hit key (the X-Touch's DROP) fires next, outlined in
       GO's next colour (owner 2026-12-26): the same size, so nothing moves
       as the turn goes on. Only when some key has the job. */
    const QString key = fireHitKey();
    const quint32 next = key.isEmpty() ? invalidId() : m_st->nextHitToFire();
    auto nextStyle = [](const QString &lit) {
        return QStringLiteral("QToolButton { %1 %2 border-radius: 3px; padding: 0px 4px; }")
            .arg(lit, StateColours::outlineStyle(StateColours::Standby, 2));
    };
    const QString onNext = nextStyle(StateColours::chipStyle(StateColours::Live));
    const QString offNext = nextStyle(QString());
    if (sig != m_hitButtonsSig)
    {
        m_hitButtonsSig = sig;
        for (const ContextBar &cb : std::as_const(m_contextBars))
        {
            // Held as it goes (the hit deleted, another cue picked): let go of.
            const QList<QWidget *> old = cb.hits->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
            for (QWidget *w : old)
            {
                if (QToolButton *b = qobject_cast<QToolButton *>(w))
                    if (b->isDown())
                        m_st->releaseHit(b->property("hit").toUInt());
                cb.hitsFlow->removeWidget(w);
                w->hide();
                w->deleteLater();
            }
            if (hits.isEmpty())
                continue;
            QLabel *label = new QLabel(tr("HITS"), cb.hits);
            label->setToolTip(tr("Fire a hit over this cue; hold its button to keep it up"));
            cb.hitsFlow->addWidget(label);
            for (quint32 h : std::as_const(hits))
            {
                QToolButton *b = new QToolButton(cb.hits);
                const QString name = m_st->cue(h)->name.trimmed();
                const QString no = m_st->hitNumber(h);
                const QString text = no.isEmpty() ? (name.isEmpty() ? tr("Hit") : name)
                                                  : (name.isEmpty() ? no : tr("%1 %2").arg(no, name));
                b->setObjectName(QStringLiteral("stHit%1").arg(h));
                b->setProperty("hit", h);
                b->setText(b->fontMetrics().elidedText(text, Qt::ElideRight, 160).replace(QLatin1Char('&'), QStringLiteral("&&")));
                b->setAccessibleName(tr("Play hit %1").arg(text));
                b->setToolTip(tr("Fire %1 over this cue, as a preview: machinery and hazards stay as they are. "
                                 "It plays its Hold and its effect, then fades out by itself; hold the button to "
                                 "keep it up. After a GO it fires for real.").arg(text));
                b->setProperty("tip", b->toolTip());
                connect(b, &QToolButton::pressed, this, [this, h]() { m_st->pressHit(h); });
                connect(b, &QToolButton::released, this, [this, h]() { m_st->releaseHit(h); });
                // Wide enough for its lit look, so it never moves as it is pressed.
                b->setStyleSheet(on);
                b->ensurePolished();
                const int lit = b->sizeHint().width();
                b->setStyleSheet(QString());
                b->ensurePolished();
                b->setMinimumWidth(qMax(lit, b->sizeHint().width()));
                label->setMinimumHeight(qMax(label->minimumHeight(), b->sizeHint().height()));
                cb.hitsFlow->addWidget(b);
                b->show();
            }
            label->show();
        }
    }
    for (const ContextBar &cb : std::as_const(m_contextBars))
    {
        cb.hits->setVisible(!hits.isEmpty());
        for (QToolButton *b : cb.hits->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly))
        {
            const quint32 h = b->property("hit").toUInt();
            const bool isNext = h == next;
            const QString want = m_st->isHitOn(h) ? (isNext ? onNext : on) : (isNext ? offNext : QString());
            if (b->styleSheet() != want)
                b->setStyleSheet(want);
            const QString tip = isNext ? tr("%1 fires this hit next.").arg(key) + QStringLiteral("\n")
                                             + b->property("tip").toString()
                                       : b->property("tip").toString();
            if (b->toolTip() != tip)
            {
                b->setToolTip(tip);
                b->setAccessibleDescription(isNext ? tr("%1 fires this hit next").arg(key) : QString());
            }
        }
    }
}

QString ShowTreeView::fireHitKey() const
{
    // The key with the Fire Hit job as its board prints it ("DROP"); a key of no board: "Fire Hit".
    ControlMap *cm = m_doc->controlMap();
    if (cm == nullptr)
        return QString();
    QString any;
    for (const ControlMap::Binding &b : cm->fireHitControls())
    {
        const QString face = cm->transport() != nullptr ? cm->transport()->fireHitFace(b.universe) : QString();
        if (!face.isEmpty())
            return face;
        any = tr("Fire Hit");
    }
    return any;
}

void ShowTreeView::updateStageLine()
{
    const QString stage = contextStageText();
    for (const ContextBar &cb : std::as_const(m_contextBars))
    {
        if (cb.stage->text() != stage)
            cb.stage->setText(stage);
        cb.stage->setVisible(!stage.isEmpty());
    }
}

void ShowTreeView::updatePageRig()
{
    if (m_st.isNull() || m_tree == nullptr)
        return;
    const bool design = !m_doc->isLocked();
    const quint32 cueId = currentCueId();
    const bool docked = isWorkbenchDocked();
    updateTryBar();
    updateHitButtons();
    const ShowTreeController::PreviewState state = m_st->previewState();
    const bool playing = cueId != invalidId() && m_st->previewedCue() == cueId && !m_screensOnly
                         && (state == ShowTreeController::PreviewState::Playing
                             || state == ShowTreeController::PreviewState::Dark);
    const bool solo = cueId != invalidId()
                      && (m_soloCue == cueId
                          || (m_st->previewSoloLayer() != invalidId() && m_st->previewedCue() == cueId));
    const bool onLayer = currentKind() == LayerNode || currentKind() == TrackedLayerNode;
    const QString operate = tr("Operate: only the run is live — changes here reach the stage on the "
                               "cue's next GO (a palette the live cue plays too: at once). Switch to Design to preview.");

    for (const ContextBar &cb : std::as_const(m_contextBars))
    {
        cb.box->setVisible(!docked);
        const QString name = contextEditingText();
        if (cb.name->text() != name)
            cb.name->setText(name);
        const QString kind = contextKindText();
        if (cb.kind->text() != kind)
            cb.kind->setText(kind);
        const StateColours::Role role = StateColours::Role(contextEditingRole());
        const QString chip = QStringLiteral("QLabel { %1 border-radius: 3px; padding: 1px 6px; }")
                                 .arg(StateColours::chipStyle(role));
        if (cb.editing->styleSheet() != chip)
            cb.editing->setStyleSheet(chip);
        const QString badge = contextEditingBadge();
        if (cb.editing->text() != badge)
            cb.editing->setText(badge);
        cb.info->setVisible(cueId != invalidId());
        {
            QSignalBlocker b1(cb.onStage), b2(cb.screens);
            cb.onStage->setChecked(!m_screensOnly);
            cb.screens->setChecked(m_screensOnly);
        }
        // Operate never previews: the choice is Design's.
        cb.onStage->setEnabled(design);
        cb.screens->setEnabled(design);
    }
    updateStageLine();
    refreshPageInfo();
    for (QToolButton *play : std::as_const(m_pagePlay))
    {
        play->setEnabled(design && cueId != invalidId());
        play->setText(playing ? tr("Stop") : tr("Play"));
        if (!design)
            play->setToolTip(operate);
        else if (playing)
            play->setToolTip(tr("Stop the preview: it stays off until Play, or until you pick another cue"));
        else if (state == ShowTreeController::PreviewState::Held && m_st->stopHeld())
            play->setToolTip(tr("Everything was stopped: show this cue on the rig again"));
        else if (state == ShowTreeController::PreviewState::Held)
            play->setToolTip(tr("Preview this cue instead of the running show (it runs on, unseen), until "
                                "the next GO"));
        else
            play->setToolTip(onLayer ? tr("Play this cue on the rig, this layer in context")
                                     : tr("Play this cue on the rig"));
    }
    for (QToolButton *button : std::as_const(m_pageReplay))
    {
        button->setEnabled(design && cueId != invalidId());
        button->setToolTip(replayTip(design, solo && onLayer));
    }
    for (QToolButton *button : std::as_const(m_pageSolo))
    {
        button->setEnabled(design && cueId != invalidId());
        QSignalBlocker block(button);
        button->setChecked(solo);
        if (!design)
            button->setToolTip(operate);
        else
            button->setToolTip(onLayer ? tr("Solo: only this layer plays. Select another layer of the cue "
                                            "and it plays alone instead; leaving the cue turns Solo off. "
                                            "Off: the whole cue plays, in context.")
                         : m_st->isLook(cueId)
                                       ? tr("Solo: this hit alone, without the cue under it. Select a layer of "
                                            "it and only that plays; leaving the hit turns Solo off.")
                                       : tr("Solo: select a layer of this cue and only it plays; leaving the "
                                            "cue turns Solo off. Off: the whole cue plays, in context."));
    }
}

void ShowTreeView::pagePlayClicked()
{
    const quint32 cueId = currentCueId();
    if (m_doc->isLocked() || cueId == invalidId() || isWorkbenchDocked())
        return;
    const ShowTreeController::PreviewState state = m_st->previewState();
    const bool playing = m_st->previewedCue() == cueId
                         && (state == ShowTreeController::PreviewState::Playing
                             || state == ShowTreeController::PreviewState::Dark);
    if (playing)
    {
        m_previewStopped = true;
    }
    else
    {
        commitPendingCueEdits();    // a time typed and not yet left plays too
        m_screensOnly = false;      // Play is "on stage" (C)
        m_previewStopped = false;
        m_lastPickedCue = cueId;
        m_st->pickCue(cueId);       // the latest action wins (a hold by GO lets go)
        m_st->resumePreview();      // in Rehearsal only Play does
    }
    syncPreview();
}

QString ShowTreeView::replayTip(bool design, bool layer)
{
    if (!design)
        return tr("Replay is for editing: in Operate, GO plays the cues");
    return layer ? tr("Play this layer again from the end of the cue before, with its fades and effects. "
                      "The rest of the cue stays up.")
                 : tr("Go back to the end of the cue before and play this one again, with its fades and "
                      "effects");
}

void ShowTreeView::addReplayMenu(QToolButton *button, Doc *doc)
{
    QMenu *menu = new QMenu(button);
    menu->setToolTipsVisible(true);
    QAction *byItself = menu->addAction(tr("Replay After a Change"));
    byItself->setObjectName(QStringLiteral("replayAfterChange"));
    byItself->setCheckable(true);
    byItself->setToolTip(tr("Half a second after you stop changing an effect that ends (Once or a number of "
                            "times), it plays again. A new fade time, delay or curve replays the cue. An effect that loops "
                            "just carries on."));
    connect(menu, &QMenu::aboutToShow, byItself, [byItself]() {
        byItself->setChecked(ShowTreeController::autoReplay());
    });
    connect(byItself, &QAction::triggered, button, [doc](bool on) {
        if (doc->showTree() != nullptr)
            doc->showTree()->setAutoReplay(on);
    });
    button->setMenu(menu);
    button->setPopupMode(QToolButton::MenuButtonPopup);
}

void ShowTreeView::pageReplayClicked()
{
    replayPicked(false);
}

void ShowTreeView::boardReplay()
{
    if (currentCueId() == invalidId() && !selectNode(m_st->editedCue()))
        return;
    replayPicked(false);
}

void ShowTreeView::replayPicked(bool layerOnly, QString *reason)
{
    const quint32 cueId = currentCueId();
    if (m_doc->isLocked() || cueId == invalidId())
        return;
    commitPendingCueEdits();        // a time typed and not yet left plays too
    if (Workbench *bench = dockedWorkbench())
    {
        bench->replayPicked(layerOnly);
        return;
    }
    const NodeKind kind = currentKind();
    const quint32 layerId = layerOnly && (kind == LayerNode || kind == TrackedLayerNode) ? currentId()
                                                                                         : invalidId();
    // As Play: it is asking for the stage.
    m_screensOnly = false;
    m_previewStopped = false;
    m_lastPickedCue = cueId;
    syncSolo(cueId);
    QString why;
    if (!m_st->replay(cueId, layerId, &why))
    {
        m_st->pickCue(cueId);
        if (reason != nullptr)
            *reason = why.isEmpty() ? tr("There is nothing to replay.") : why;
        else if (!why.isEmpty())
            QToolTip::showText(QCursor::pos(), why, this);
    }
    updatePageRig();
    slotPreviewChanged();
}

QString ShowTreeView::replayTyped(bool layerOnly)
{
    if (m_doc->isLocked())
        return tr("Replay is for editing: in Operate, GO plays the cues.");
    QString why;
    replayPicked(layerOnly, &why);
    return why;
}

void ShowTreeView::replayNode(quint32 cueId, quint32 layerId, const Target &target)
{
    // The row right-clicked is what is picked from here on, as by a click.
    if (layerId != invalidId())
        selectNode(layerId, cueId);
    else if (!target.isEmpty())
        selectTracked(cueId, target.signature());
    else
        selectNode(cueId);
    replayPicked(layerId != invalidId() || !target.isEmpty());
}

void ShowTreeView::pageSoloToggled(bool on)
{
    const quint32 cueId = currentCueId();
    if (m_doc->isLocked() || cueId == invalidId() || isWorkbenchDocked())
    {
        updatePageRig();
        return;
    }
    m_soloCue = on ? cueId : invalidId();
    if (!on && m_st->previewSoloLayer() != invalidId())
        m_soloSet = true;           // the pad walk's Solo, turned off here
    if (on)
        m_previewStopped = false;   // Solo is asking to hear it
    syncPreview();
}

void ShowTreeView::syncSolo(quint32 cueId)
{
    // Leaving the cue drops Solo.
    if (m_soloCue != invalidId() && m_soloCue != cueId)
        m_soloCue = invalidId();
    if (m_soloCue == invalidId())
    {
        if (m_soloSet)
        {
            m_soloSet = false;
            m_st->setPreviewSolo(invalidId(), invalidId());
        }
        return;
    }
    const NodeKind kind = currentKind();
    const quint32 layerId = kind == LayerNode || kind == TrackedLayerNode ? currentId() : invalidId();
    m_soloSet = true;
    m_st->setPreviewSolo(m_soloCue, layerId);
}
