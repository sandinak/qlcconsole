/*
  Q Light Controller Plus
  monitorlayerspanel.cpp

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

#include <QPointer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QGuiApplication>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QHeaderView>
#include <QToolButton>
#include <QPushButton>
#include <QInputDialog>
#include <QLineEdit>
#include <QToolBar>
#include <QLabel>
#include <QMenu>
#include <QStyle>
#include <QKeyEvent>
#include <QDropEvent>
#include <QScrollBar>
#include <QScopedValueRollback>
#include <QPainterPath>
#include <QSet>
#include <QMessageBox>
#include <QPainter>
#include "itemlock.h"
#include <QPixmap>
#include <QTimer>
#include <QMouseEvent>
#include <QToolTip>
#include <QCursor>
#include <QStyledItemDelegate>

// Draw a small rounded colour swatch icon (used for platforms).
static QIcon swatchIcon(const QColor &c)
{
    QPixmap pm(14, 14);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(c.isValid() ? c : QColor(120, 120, 120));
    p.setPen(QPen(QColor(0, 0, 0, 140), 1));
    p.drawRoundedRect(1, 1, 11, 11, 3, 3);
    return QIcon(pm);
}

// Draw a glyph icon in a colour (used for power sources).
static QIcon glyphIcon(const QString &glyph, const QColor &c)
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(c);
    QFont f = p.font();
    f.setPointSizeF(11.0);
    p.setFont(f);
    p.drawText(pm.rect(), Qt::AlignCenter, glyph);
    return QIcon(pm);
}

#include "monitorlayerspanel.h"
#include "blockingview.h"
#include "contextmenus.h"
#include "menusections.h"
#include "groupedits.h"
#include "monitorgraphicsview.h"
#include "plotstack.h"
#include "hanger.h"
#include "monitorproperties.h"
#include "truss.h"
#include "doc.h"
#include "powerdistribution.h"
#include "networktopology.h"
#include "stageplatform.h"
#include "pipe.h"
#include "stand.h"
#include "tower.h"
#include "fixturegroup.h"
#include "createfixturegroup.h"
#include "creategroupsdialog.h"
#include "stagegroupdialog.h"
#include "headtypesdialog.h"
#include <QLineEdit>
#include <QtMath>
#include "stagetarget.h"
#include "treekeepview.h"
#include "truss.h"
#include <algorithm>
#include <climits>
#include <functional>
#include "fixture.h"
#include "scenery.h"
#include "doc.h"
#include "itemicons.h"
#include "editkeys.h"
#include "monitor.h"
#include "rigeditsession.h"
#include "fixturemanager.h"

// A funnel, for "Selected only" (no font has one everywhere).
static QIcon funnelIcon(const QColor &c)
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    QPolygonF f;
    f << QPointF(4, 6) << QPointF(28, 6) << QPointF(18.5, 17) << QPointF(18.5, 27)
      << QPointF(13.5, 24) << QPointF(13.5, 17);
    p.drawPolygon(f);
    pm.setDevicePixelRatio(2.0);
    return QIcon(pm);
}

void LayersTreeWidget::reserveScrollBarRoom()
{
    /* Overlay scroll bars are drawn on top of the list, at its right edge --
       which is where a layer's eye and lock buttons are ("the scroll bar
       draws over the lock button"). How far the bar reaches over the list
       is measured: which styles overlay it differs between styles and Qt
       versions. Padding the buttons does not move the list or the bar, so
       this settles at once. */
    QScrollBar *bar = verticalScrollBar();
    int room = 0;
    if (bar->isVisibleTo(this) && bar->width() > 0)
    {
        const int barLeft = bar->mapTo(this, QPoint(0, 0)).x();
        room = qMax(0, viewport()->geometry().right() + 1 - barLeft);
    }
    if (room == m_scrollRoom)
        return;
    m_scrollRoom = room;
    emit scrollRoomChanged();
}

void LayersTreeWidget::padRowWidget(QWidget *row) const
{
    if (row != nullptr && row->layout() != nullptr)
        row->layout()->setContentsMargins(2, 1, 2 + m_scrollRoom, 1);
}

void LayersTreeWidget::updateGeometries()
{
    QTreeWidget::updateGeometries();
    reserveScrollBarRoom();
}

QTreeWidgetItem *LayersTreeWidget::closedOver(QTreeWidgetItem *item)
{
    QTreeWidgetItem *closed = nullptr;
    for (QTreeWidgetItem *up = item != nullptr ? item->parent() : nullptr; up != nullptr; up = up->parent())
        if (!up->isExpanded())
            closed = up;            // the outermost: the one row that is in sight
    return closed;
}

void LayersTreeWidget::scrollToShown(QTreeWidgetItem *item)
{
    if (QTreeWidgetItem *closed = closedOver(item))
        item = closed;
    if (item != nullptr)
        scrollToItem(item);
}

bool LayersTreeWidget::holdsHiddenSelection(QTreeWidgetItem *item) const
{
    foreach (QTreeWidgetItem *sel, selectedItems())
        if (closedOver(sel) == item)
            return true;
    return false;
}

void LayersTreeWidget::paintEvent(QPaintEvent *e)
{
    // Once a paint, not once a row: a big rig can have hundreds selected.
    m_holdSelection.clear();
    foreach (QTreeWidgetItem *sel, selectedItems())
        if (QTreeWidgetItem *closed = closedOver(sel))
            m_holdSelection.insert(closed);
    QTreeWidget::paintEvent(e);
}

void LayersTreeWidget::drawRow(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    QTreeWidgetItem *item = itemFromIndex(index);
    const bool holds = !item->isSelected() && m_holdSelection.contains(item);
    QColor c = palette().color(QPalette::Highlight);
    if (holds)
    {
        c.setAlpha(70);
        p->fillRect(opt.rect, c);
    }
    QTreeWidget::drawRow(p, opt, index);
    if (holds)
    {
        c.setAlpha(255);
        p->save();
        p->setPen(c);
        p->setBrush(Qt::NoBrush);
        p->drawRect(opt.rect.adjusted(0, 0, -1, -1));
        p->restore();
    }
}

QTreeWidgetItem *LayersTreeWidget::arrowAt(const QPoint &pos) const
{
    QTreeWidgetItem *item = itemAt(pos);
    if (item == nullptr || item->childCount() == 0)
        return nullptr;
    const int x = visualItemRect(item).left();
    return pos.x() < x && pos.x() >= x - indentation() ? item : nullptr;
}

/* Option-click (Alt-click) on a row's arrow opens or closes everything in it,
   as in the Finder: each layer had a button for it beside the arrow ("why do
   we need a collapse/uncollapse button when the arrow is right there?"). */
void LayersTreeWidget::mousePressEvent(QMouseEvent *e)
{
    QTreeWidgetItem *item = e->button() == Qt::LeftButton && (e->modifiers() & Qt::AltModifier)
                                ? arrowAt(qlcEventPos(e)) : nullptr;
    m_arrowPressed = item != nullptr;
    if (item == nullptr)
    {
        QTreeWidget::mousePressEvent(e);
        return;
    }
    MonitorLayersPanel::setSubtreeExpanded(item, !item->isExpanded());
    e->accept();
}

void LayersTreeWidget::mouseReleaseEvent(QMouseEvent *e)
{
    // The other half of that click: some styles open a row on the release.
    if (m_arrowPressed)
        e->accept();
    else
        QTreeWidget::mouseReleaseEvent(e);
    m_arrowPressed = false;
}

void LayersTreeWidget::changeEvent(QEvent *e)
{
    QTreeWidget::changeEvent(e);
    if (e->type() == QEvent::StyleChange)
        reserveScrollBarRoom();
}

// Row-widget glyphs. Emoji render fine on the macOS Qt5 build this fork targets.
static const char *kEyeShown  = "\xF0\x9F\x91\x81";   // 👁
static const char *kEyeHidden = "\xE2\x80\x94";       // — (em dash)
static const char *kLockOn    = "\xF0\x9F\x94\x92";   // 🔒

// Tree-item data roles.
static const int NodeTypeRole = Qt::UserRole;       // MonitorLayersPanel::NodeType
static const int NodeIdRole   = Qt::UserRole + 1;   // layer / group / item id
static const int NodeKindRole = Qt::UserRole + 2;   // item kind (QString)
static const int NodeBadgeRole = Qt::UserRole + 3;  // trailing "what kind of grouping" badge
static const int NodeAwayRole  = Qt::UserRole + 7;  // a fixture group's light that is filed elsewhere
static const int NodeOrderRole = Qt::UserRole + 6;  // place in MonitorGraphicsView::plotOrder()
static const int NodeHoldRole  = Qt::UserRole + 4;  // ItemLock::Hold flags: what holds the object
static const int NodeLockRole  = Qt::UserRole + 8;  // LockMark: the padlock in the lock column

/* What holds a row still, shown apart from the row's own switch (a0).

   Every padlock is in one column, under the layers' lock switches ("might be
   nice if they were inline in the column vs adjacent the title"), drawn by
   the delegate: bright when the row is locked on its own, muted when its
   layer's lock holds it. The plot's lock over a layer is the padlock faded
   on the layer's switch, with a small up-arrow: "held from above". The row's
   own switch stays as it is under that, so lifting the lock above leaves
   exactly what was there. */
enum LockMark { NoLock = 0, OwnLock = 1, LayerLock = 2 };

/** A padlock in a 16 x 16 square at @p at, shackle closed or swung out. */
static void drawPadlock(QPainter *p, const QPointF &at, bool locked, const QColor &ink)
{
    p->save();
    p->translate(at);
    p->setRenderHint(QPainter::Antialiasing);
    // One layer, so a see-through ink is not darker where the parts overlap.
    p->setOpacity(p->opacity() * ink.alphaF());
    const QColor solid(ink.red(), ink.green(), ink.blue());
    // The shackle: over the body, or beside it with one foot still in it.
    const qreal x = locked ? 5.0 : 9.0;
    QPainterPath arch;
    arch.moveTo(x, 7.5);
    arch.lineTo(x, 4.5);
    arch.arcTo(QRectF(x, 1.5, 6.0, 6.0), 180.0, -180.0);
    arch.lineTo(x + 6.0, locked ? 7.5 : 6.0);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(solid, 1.8, Qt::SolidLine, Qt::FlatCap));
    p->drawPath(arch);
    p->setPen(Qt::NoPen);
    p->setBrush(solid);
    p->drawRoundedRect(QRectF(locked ? 3.0 : 1.0, 7.5, 10.0, 7.5), 1.5, 1.5);
    p->restore();
}

/** The ink of a row's padlock on @p palette: amber for its own lock, the
 *  list's text colour, muted, for its layer's. */
static QColor lockMarkInk(const QPalette &palette, int mark)
{
    if (mark == OwnLock)
        return palette.color(QPalette::Base).lightnessF() < 0.5 ? QColor(236, 172, 60) : QColor(178, 118, 16);
    QColor ink = palette.color(QPalette::Text);
    ink.setAlphaF(0.42f);
    return ink;
}

/** A lock switch's own face: a white padlock, shackle closed, or swung out
 *  beside the body when open. The two emoji padlocks read the same at
 *  this size ("can we show an unlocked icon when unlocked"). */
static QIcon padlockIcon(bool locked)
{
    QIcon icon;
    for (const qreal dpr : { 1.0, 2.0 })
    {
        QPixmap pm(QSize(16, 16) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        drawPadlock(&p, QPointF(0, 0), locked, QColor(255, 255, 255, locked ? 255 : 210));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

/** Give lock switch @p b that face. */
static void setPadlock(QToolButton *b, bool locked)
{
    b->setText(QString());
    b->setIcon(padlockIcon(locked));
    b->setIconSize(QSize(16, 16));
}

/** The layer switch's face while the plot holds it: the padlock faded, an
 *  up-arrow on a blue disc in the corner. */
static QIcon heldLockIcon(const QFont &font)
{
    QIcon icon;
    for (const qreal dpr : { 1.0, 2.0 })
    {
        QPixmap pm(QSize(18, 18) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setOpacity(0.45);
        QFont f = font;
        f.setPixelSize(13);
        p.setFont(f);
        p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, QString::fromUtf8(kLockOn));
        p.setOpacity(1.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(70, 130, 210));
        p.drawEllipse(QRectF(9, 9, 9, 9));
        QPen pen(Qt::white, 1.4);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(13.5, 16.0), QPointF(13.5, 11.2));
        p.drawLine(QPointF(11.5, 13.2), QPointF(13.5, 11.2));
        p.drawLine(QPointF(15.5, 13.2), QPointF(13.5, 11.2));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

/** Show @p b, a lock switch whose own state is @p own, as held from above
 *  (@p heldBy names what, for the tooltip). Its checked state is left as
 *  it is: that is its own lock, kept under the hold. */
static void styleHeldLock(QToolButton *b, bool own, const QString &tip)
{
    b->setText(QString());
    b->setIcon(heldLockIcon(b->font()));
    b->setIconSize(QSize(18, 18));
    b->setProperty("lockHold", QStringLiteral("held"));
    b->setProperty("ownLocked", own);
    b->setToolTip(tip);
    // Amber faded when locked on its own too, grey when not: still readable.
    b->setStyleSheet(QString(
        "QToolButton{border:1px dashed rgba(120,165,225,0.9);border-radius:4px;background:%1;}"
        "QToolButton:hover{border:1px solid rgba(255,255,255,0.5);}"
        "QToolButton:disabled{background:rgba(90,90,94,0.25);}")
        .arg(QLatin1String(own ? "rgba(168,120,30,0.45)" : "rgba(64,64,68,0.55)")));
}

/* A folder in this tree can be any of four unrelated things -- the fixtures on
   a truss, the fixtures on a riser, a studio frame, or a plain folder -- and
   until now they all looked alike. Worse, ":/group.png" was set BOTH on a
   truss-anchored group ("truss glyph") and on an engine FixtureGroup ("the
   app's Fixture Group icon"), so the two most easily confused kinds wore the
   same picture.

   The badge says which, in words, on the row. It is appended to the display
   text rather than painted by a delegate because this tree already works that
   way (fixture rows carry a lighting badge), and it is remembered in
   NodeBadgeRole so an inline rename can strip exactly what was added instead
   of guessing at a separator. */
static void setNodeLabel(QTreeWidgetItem *node, const QString &name, const QString &badge)
{
    node->setData(0, NodeBadgeRole, badge);
    node->setText(0, badge.isEmpty() ? name : name + badge);
}

/* A row's name without what this list adds to it: the "  · on riser" badge
   (exactly what setNodeLabel() appended) and a fixture's "  💡 <group>"
   lighting badge. */
static QString bareNodeName(QString text, QString badge)
{
    text = text.trimmed();
    badge = badge.trimmed();
    if (!badge.isEmpty() && text.endsWith(badge))
        text = text.left(text.size() - badge.size()).trimmed();
    const int bulb = text.indexOf(QStringLiteral("💡"));
    if (bulb >= 0)
        text = text.left(bulb).trimmed();
    return text;
}

/* Inline rename starts from the bare name: the editor showed "US2f  · fixture
   group", badge and all, to be deleted by hand. */
class LayersNameDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        QLineEdit *le = qobject_cast<QLineEdit *>(editor);
        if (le == nullptr)
        {
            QStyledItemDelegate::setEditorData(editor, index);
            return;
        }
        le->setText(bareNodeName(index.data(Qt::DisplayRole).toString(),
                                 index.data(NodeBadgeRole).toString()));
        le->selectAll();
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);
        const int mark = index.data(NodeLockRole).toInt();
        const int right = lockRight(option, index);
        if (mark == NoLock || right < 0)
            return;
        const QRectF box(right - kLockSwitch, option.rect.top(), kLockSwitch, option.rect.height());
        drawPadlock(painter, box.center() - QPointF(8.0, 8.0), true, lockMarkInk(option.palette, mark));
    }

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        // A long name stops short of the padlock.
        const int right = lockRight(*option, index);
        if (index.data(NodeLockRole).toInt() == NoLock || right < 0 || option->rect.isEmpty())
            return;
        const int icon = option->icon.isNull() ? 0 : option->decorationSize.width() + 8;
        const int room = right - kLockSwitch - option->rect.left() - icon - 8;
        option->text = option->fontMetrics.elidedText(option->text, Qt::ElideRight, qMax(0, room));
    }

private:
    /** Where the layers' lock switches end, or -1 when not asked for column 0. */
    static int lockRight(const QStyleOptionViewItem &option, const QModelIndex &index)
    {
        const LayersTreeWidget *tree = qobject_cast<const LayersTreeWidget *>(option.widget);
        return tree != nullptr && index.column() == 0 ? tree->rowWidgetRight() : -1;
    }

    static constexpr int kLockSwitch = 20;   // a lock switch's width
};

int LayersTreeWidget::rowWidgetRight() const
{
    // As padRowWidget() lays the switches out: against the column's end.
    return header()->sectionViewportPosition(1) + header()->sectionSize(1) - 2 - m_scrollRoom;
}

namespace
{
    /** A row under a layer, sorted by what it draws over (sortByDrawOrder()). */
    class LayersRow final : public QTreeWidgetItem
    {
    public:
        explicit LayersRow(QTreeWidgetItem *parent) : QTreeWidgetItem(parent) {}
        bool operator<(const QTreeWidgetItem &other) const override
        {
            return data(0, NodeOrderRole).toInt() < other.data(0, NodeOrderRole).toInt();
        }
    };

    /** A row as MonitorProperties::drawOrder() names it; empty for a layer
     *  or a fixture group, which stands where its lights are. */
    QString orderKey(const QTreeWidgetItem *row)
    {
        const int type = row->data(0, NodeTypeRole).toInt();
        const quint32 id = row->data(0, NodeIdRole).toUInt();
        if (type == MonitorLayersPanel::NodeGroup)
            return PlotStack::key(QStringLiteral("group"), id);
        if (type == MonitorLayersPanel::NodeItem)
            return PlotStack::key(row->data(0, NodeKindRole).toString(), id);
        return QString();
    }

    /** The keys of @p row, or of the lights under it for a fixture group. */
    QStringList orderKeys(const QTreeWidgetItem *row)
    {
        QStringList out;
        const QString own = orderKey(row);
        if (!own.isEmpty())
            return { own };
        for (int i = 0; i < row->childCount(); i++)
            if (!row->child(i)->data(0, NodeAwayRole).toBool())     // its place is where it is filed
                out << orderKeys(row->child(i));
        return out;
    }

    int placeInOrder(QTreeWidgetItem *row, const QHash<QString, int> &place)
    {
        /* A fixture group goes by its last light: after the trusses its
           lights hang on, when they are listed there too. */
        const bool lights = orderKey(row).isEmpty() && row->parent() != nullptr && row->childCount() > 0;
        int at = lights ? -1 : place.value(orderKey(row), INT_MAX);
        for (int i = 0; i < row->childCount(); i++)
        {
            const int child = placeInOrder(row->child(i), place);
            if (row->child(i)->data(0, NodeAwayRole).toBool())
                continue;
            at = lights ? qMax(at, child) : qMin(at, child);
        }
        row->setData(0, NodeOrderRole, at);
        return at;
    }
}

void MonitorLayersPanel::sortByDrawOrder()
{
    // Each level as the plot draws it, top first. The rows keep their state.
    if (m_view == nullptr || !m_props->listOrderDraws())
        return;
    QHash<QString, int> place;
    const QStringList order = m_view->plotOrder();
    for (int i = 0; i < order.size(); i++)
        place.insert(order.at(i), i);
    std::function<void(QTreeWidgetItem *)> sort = [&sort](QTreeWidgetItem *row) {
        if (row->childCount() == 0)
            return;
        row->sortChildren(0, Qt::AscendingOrder);
        for (int i = 0; i < row->childCount(); i++)
            sort(row->child(i));
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *top = m_tree->topLevelItem(i);
        if (top->data(0, NodeTypeRole).toInt() != NodeLayer)
            continue;
        placeInOrder(top, place);
        sort(top);
    }
}

QString MonitorLayersPanel::hintText() const
{
    const QString keys = tr("Enter/F2 renames a layer or group. Multi-select "
                            "items, then right-click to make a group or move.");
    return m_props != nullptr && m_props->listOrderDraws()
        ? tr("The top of the list draws on top. Drag a row to reorder.") + QLatin1Char(' ') + keys : keys;
}

void MonitorLayersPanel::beginListOrder()
{
    /* The first time an older show's list is ordered: from here on it draws
       that way (MonitorGraphicsView::orderPlotByList()). */
    if (m_view == nullptr || m_props->listOrderDraws())
        return;
    m_view->orderPlotByList();
}

void MonitorLayersPanel::placeRows(const QStringList &moved, const QStringList &beside, bool below)
{
    if (moved.isEmpty())
        return;
    if (beside.isEmpty())
    {
        // Dropped on something, not between: it goes by kind in there.
        QStringList kept = m_props->drawOrder();
        foreach (const QString &k, moved)
            kept.removeAll(k);
        m_props->setDrawOrder(kept);
        return;
    }
    QStringList next = beside;
    QStringList order = m_view->plotOrder();
    foreach (const QString &k, moved)
    {
        next.removeAll(k);
        order.removeAll(k);
    }
    int at = -1;
    foreach (const QString &k, next)
    {
        const int i = int(order.indexOf(k));
        if (i >= 0 && (at < 0 || (below ? i > at : i < at)))
            at = i;
    }
    if (at < 0)
        return;                         // beside itself
    if (below)
        ++at;
    for (int i = 0; i < moved.size(); i++)
        order.insert(at + i, moved.at(i));
    m_props->setDrawOrder(order);
}

void MonitorLayersPanel::slotDropped(const QList<QTreeWidgetItem *> &dragged, QTreeWidgetItem *target)
{
    if (!m_editable || dragged.isEmpty() || m_view == nullptr)
        return;
    const LayersTreeWidget::Beside line = m_tree->takeDropLine();
    if (dragged.first()->data(0, NodeTypeRole).toInt() == NodeLayer)
    {
        dropLayer(dragged.first()->data(0, NodeIdRole).toUInt(), line.row != nullptr ? line.row : target, line);
        return;
    }
    QStringList moved;
    foreach (QTreeWidgetItem *row, dragged)
        foreach (const QString &k, orderKeys(row))
            if (!moved.contains(k))
                moved << k;

    /* Within one place: only the order changes, and nothing moves on stage,
       so a locked layer allows it. */
    const QStringList beside = line.row != nullptr ? orderKeys(line.row) : QStringList();   // none: a layer's own row
    bool sameplace = !beside.isEmpty();
    foreach (QTreeWidgetItem *row, dragged)
        sameplace = sameplace && row->parent() == line.row->parent();
    /* All of it one undo: in or out of a fixture group, off a mount, filed
       and placed. No rebuild until it is done, and in a drag not before that
       ends: the rows are still in use. */
    const bool dragging = m_suppressReload;
    m_suppressReload = true;
    m_view->asOneUndo([&]() {
        m_view->withRigUndo([&]() {
            bool in = sameplace;
            if (!sameplace)
                in = handleTreeDrop(dragged, target);
            if (!in)
                return;
            if (!beside.isEmpty())
                beginListOrder();
            placeRows(moved, beside, line.below);
            m_doc->setModified();
        });
    });
    m_suppressReload = dragging;
    if (!dragging)
        QMetaObject::invokeMethod(this, &MonitorLayersPanel::reload, Qt::QueuedConnection);
    m_view->scheduleDrawOrder();
}

void MonitorLayersPanel::dropLayer(quint32 movedId, QTreeWidgetItem *on, const LayersTreeWidget::Beside &line)
{
    QTreeWidgetItem *up = on;
    while (up != nullptr && up->data(0, NodeTypeRole).toInt() != NodeLayer)
        up = up->parent();
    const QList<MonitorProperties::MonitorLayer> ls = m_props->layers();
    // Past the last layer: at the end.
    const quint32 besideId = up != nullptr ? up->data(0, NodeIdRole).toUInt() : ls.last().id;
    int from = -1, to = -1;
    for (int i = 0; i < ls.size(); i++)
    {
        if (ls.at(i).id == movedId) from = i;
        if (ls.at(i).id == besideId) to = i;
    }
    if (from < 0 || to < 0 || from == to)
        return;
    /* On a line beside the layer's own row, or under the last row in it:
       there. On the row, or among what is in the layer: past it, the way the
       layer came. */
    bool below = up == nullptr || from < to;
    if (up != nullptr && line.row == up)
        below = line.below;
    else if (line.row != nullptr && line.below)
    {
        const QTreeWidgetItem *next = m_tree->itemBelow(line.row);
        below = below || next == nullptr || next->parent() == nullptr;
    }
    moveLayer(movedId, besideId, below);
}

int MonitorLayersPanel::rowOfLayer(quint32 id) const
{
    const QList<MonitorProperties::MonitorLayer> ls = m_props->layers();
    for (int i = 0; i < ls.size(); i++)
        if (ls.at(i).id == id)
            return i;
    return -1;
}

void MonitorLayersPanel::moveLayer(quint32 movedId, quint32 besideId, bool below)
{
    auto change = [&]() {
        beginListOrder();
        QList<quint32> ids;
        foreach (const MonitorProperties::MonitorLayer &l, m_props->layers())
            if (l.id != movedId)
                ids << l.id;
        const int at = int(ids.indexOf(besideId));
        if (at < 0)
            return;
        ids.insert(below ? at + 1 : at, movedId);
        m_props->setLayersOrder(ids);
        m_doc->setModified();
    };
    if (m_view != nullptr)
    {
        m_view->withRigUndo(change);
        m_view->scheduleDrawOrder();
    }
    else
        change();
    reload();
    selectLayerNode(movedId);
}

MonitorLayersPanel::MonitorLayersPanel(Doc *doc, MonitorGraphicsView *view, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_view(view)
{
    setProperty("helpTopic", QStringLiteral("other-improvements.md#plot-layers-panel"));
    m_props = m_doc->monitorProperties();

    // Floor width so the splitter can never render the panel at zero px.
    setMinimumWidth(200);

    /* ⌘Z and ⇧⌘Z here too: the keys stay with this list after a drag in it
       ("moving a fixture into a group can't be undone with cmd z"). */
    if (m_view != nullptr)
        m_view->addUndoKeys(this);

    QVBoxLayout *vbox = new QVBoxLayout(this);
    vbox->setContentsMargins(4, 4, 4, 4);
    vbox->setSpacing(4);

    // Title row with an in-panel hide button.
    QHBoxLayout *titleRow = new QHBoxLayout();
    QLabel *title = new QLabel(tr("Plot layers"), this);
    QFont tf = title->font();
    tf.setBold(true);
    title->setFont(tf);
    titleRow->addWidget(title);

    // Expand-all / collapse-all, right of the "Layers" label.
    QToolButton *expandBtn = new QToolButton(this);
    expandBtn->setText("\xE2\x8A\x9E");   // ⊞
    expandBtn->setAutoRaise(true);
    expandBtn->setToolTip(tr("Expand all"));
    connect(expandBtn, &QToolButton::clicked, this, [this]() { m_tree->expandAll(); });
    titleRow->addWidget(expandBtn);

    QToolButton *collapseBtn = new QToolButton(this);
    collapseBtn->setText("\xE2\x8A\x9F");   // ⊟
    collapseBtn->setAutoRaise(true);
    collapseBtn->setToolTip(tr("Collapse all"));
    connect(collapseBtn, &QToolButton::clicked, this, [this]() { m_tree->collapseAll(); });
    titleRow->addWidget(collapseBtn);

    /* Selected only: the list shows what is selected, and what holds it
       (its layer, its structure, its folder) -- off by default. */
    m_selectedOnlyBtn = new QToolButton(this);
    m_selectedOnlyBtn->setObjectName(QStringLiteral("layersSelectedOnly"));
    m_selectedOnlyBtn->setIcon(funnelIcon(palette().color(QPalette::WindowText)));
    m_selectedOnlyBtn->setCheckable(true);
    m_selectedOnlyBtn->setChecked(false);
    m_selectedOnlyBtn->setAutoRaise(true);
    m_selectedOnlyBtn->setToolTip(tr("Selected only: show just what is selected, and what it is on"));
    connect(m_selectedOnlyBtn, &QToolButton::toggled, this, [this]() { applyFilters(); });
    titleRow->addWidget(m_selectedOnlyBtn);

    titleRow->addStretch(1);
    m_hideBtn = new QToolButton(this);
    m_hideBtn->setText("\xC3\x97"); // ×
    m_hideBtn->setAutoRaise(true);
    m_hideBtn->setToolTip(tr("Hide the Plot layers panel"));
    titleRow->addWidget(m_hideBtn);
    vbox->addLayout(titleRow);

    QToolBar *tb = new QToolBar(this);
    tb->setIconSize(QSize(16, 16));
    m_addBtn = new QToolButton(this);
    m_addBtn->setText("+");
    m_addBtn->setToolTip(tr("Add a new layer"));
    tb->addWidget(m_addBtn);

    m_removeBtn = new QToolButton(this);
    m_removeBtn->setText("\xE2\x80\x93"); // – en dash
    m_removeBtn->setToolTip(tr("Delete the selected layer (its items move to Default)"));
    tb->addWidget(m_removeBtn);

    tb->addSeparator();

    m_upBtn = new QToolButton(this);
    m_upBtn->setArrowType(Qt::UpArrow);
    m_upBtn->setToolTip(tr("Move layer up: it draws over the ones below it"));
    tb->addWidget(m_upBtn);

    m_downBtn = new QToolButton(this);
    m_downBtn->setArrowType(Qt::DownArrow);
    m_downBtn->setToolTip(tr("Move layer down: the ones above it draw over it"));
    tb->addWidget(m_downBtn);

    tb->addSeparator();

    m_moveHereBtn = new QToolButton(this);
    m_moveHereBtn->setText(tr("Move Selection Here"));
    m_moveHereBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_moveHereBtn->setToolTip(tr("Assign the canvas selection to the selected layer"));
    tb->addWidget(m_moveHereBtn);

    vbox->addWidget(tb);

    // Search / filter box — find things in a deep tree by name.
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("layersSearch"));
    m_search->setPlaceholderText(tr("Search the tree…"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, &MonitorLayersPanel::filterTree);
    vbox->addWidget(m_search);

    /* What the search finds in the Inventory instead: fixtures waiting to be
       placed, and fixture groups across layers. */
    m_elsewhere = new QLabel(this);
    m_elsewhere->setObjectName(QStringLiteral("layersInInventory"));
    m_elsewhere->setWordWrap(true);
    m_elsewhere->setTextFormat(Qt::RichText);
    m_elsewhere->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_elsewhere->hide();
    connect(m_elsewhere, &QLabel::linkActivated, this, [this]() {
        emit showInInventoryRequested(m_search->text().trimmed());
    });
    connect(m_search, &QLineEdit::textChanged, this, &MonitorLayersPanel::searchChanged);
    vbox->addWidget(m_elsewhere);

    m_tree = new LayersTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(2);
    // Name column fills; the eye/lock column hugs its buttons. Object (group /
    // item) rows span the first column across BOTH columns (setFirstColumnSpanned
    // in reload) so their names get the full width — only LAYER rows reserve the
    // eye/lock column. Long/nested names scroll horizontally instead of eliding.
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setTextElideMode(Qt::ElideNone);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setDropIndicatorShown(true);
    /* Rows already built get the new room when the scroll bar comes,
       goes or changes kind; reload() pads each new one. Deferred: it changes
       the column's width from inside a relayout. */
    connect(m_tree, &LayersTreeWidget::scrollRoomChanged, this, [this]() {
        QTimer::singleShot(0, this, [this]() {
            for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
                m_tree->padRowWidget(m_tree->itemWidget(*it, 1));
            m_tree->header()->resizeSections(QHeaderView::ResizeToContents);
        });
    });
    m_tree->installEventFilter(this);   // Enter-to-rename only
    /* The edit keys every list has (EditKeys): ⌫ takes what is selected
       off the plot (as the plot's ⌫, one undo step), or a layer row's layer
       away (its items move to Default); ⌘D duplicates as the plot does
       (the list's while it has the focus and a selection; Control ▸ Dump
       DMX keeps ⌘D otherwise); ⌘F to the search; Esc lets go of the
       selection, here and on the plot. F2 and ⌘C / ⌘V were here already. */
    {
        EditKeys::Verbs keys;
        keys.remove = [this]() {
            if (!m_editable)
                return;
            if (!selectedObjects().isEmpty())
            {
                if (Monitor *mon = Monitor::instance())
                    QMetaObject::invokeMethod(mon, [mon]() { mon->removeSelectionWithUndo(); },
                                              Qt::QueuedConnection);
            }
            else if (QTreeWidgetItem *cur = m_tree->currentItem())
            {
                if (cur->data(0, NodeTypeRole).toInt() == NodeLayer)
                    QMetaObject::invokeMethod(this, &MonitorLayersPanel::slotRemoveLayer,
                                              Qt::QueuedConnection);
            }
        };
        keys.duplicate = [this]() {
            if (Monitor *mon = Monitor::instance())
                if (m_editable)
                    mon->duplicateSelected();
        };
        keys.find = [this]() { focusSearch(); };
        keys.clearSelection = [this]() {
            m_tree->clearSelection();
            if (m_view != nullptr && m_view->scene() != nullptr)
                m_view->scene()->clearSelection();
        };
        EditKeys::install(m_tree, keys);
    }
    m_tree->viewport()->installEventFilter(this);   // the selection a double-click starts from
    LayersNameDelegate *names = new LayersNameDelegate(m_tree);
    m_tree->setItemDelegate(names);
    // The reload held back while a name was typed in, now it is in.
    connect(names, &QAbstractItemDelegate::closeEditor, this, [this]() {
        if (!m_reloadAfterEdit)
            return;
        m_reloadAfterEdit = false;
        QTimer::singleShot(0, this, &MonitorLayersPanel::reload);
    });
    connect(m_tree, &LayersTreeWidget::itemsDropped,
            this, &MonitorLayersPanel::slotDropped);
    connect(m_tree, &LayersTreeWidget::fixturesDropped,
            this, &MonitorLayersPanel::handleFixtureDrop);
    // Suppress rebuilds during the drag; rebuild once, safely, after it ends.
    connect(m_tree, &LayersTreeWidget::dragStarted, this, [this]() {
        m_suppressReload = true;
        /* Qt may take the dragged rows out of the list as the drag ends (the
           drop's copy action is not what every window system reports back):
           a closed folder came back open, an open group closed. */
        m_dragKeys.clear();
        for (int i = 0; i < m_tree->topLevelItemCount(); i++)
            collectCollapsedNodes(m_tree->topLevelItem(i), m_dragKeys);
        m_dragged = true;
    });
    connect(m_tree, &LayersTreeWidget::dragFinished, this, [this]() {
        m_suppressReload = false;
        reload();
    });
    /* A show from before the order counted: said, with the way to have it. */
    m_orderBtn = new QPushButton(tr("Draw the Plot in This Order"), this);
    m_orderBtn->setObjectName(QStringLiteral("layersDrawInOrder"));
    m_orderBtn->setToolTip(tr("This show was made before the order here counted: its plot draws lights over "
                              "trusses over decks.\nClick, or drag a row, and the top of this list draws on top."));
    connect(m_orderBtn, &QPushButton::clicked, this, [this]() {
        if (m_view == nullptr || !m_editable)
            return;
        m_view->withRigUndo([this]() { beginListOrder(); });
        reload();
    });
    vbox->addWidget(m_orderBtn);
    vbox->addWidget(m_tree, 1);

    m_hintIdle = hintText();
    QLabel *hint = new QLabel(m_hintIdle, this);
    m_hint = hint;
    hint->setObjectName(QStringLiteral("layersHint"));
    hint->setWordWrap(true);
    QFont hf = hint->font();
    hf.setPointSizeF(hf.pointSizeF() - 1.0);
    hint->setFont(hf);
    hint->setEnabled(false);
    vbox->addWidget(hint);

    connect(m_hideBtn,     &QToolButton::clicked, this, &MonitorLayersPanel::closeRequested);
    connect(m_addBtn,      &QToolButton::clicked, this, &MonitorLayersPanel::slotAddLayer);
    connect(m_removeBtn,   &QToolButton::clicked, this, &MonitorLayersPanel::slotRemoveLayer);
    connect(m_upBtn,       &QToolButton::clicked, this, &MonitorLayersPanel::slotMoveUp);
    connect(m_downBtn,     &QToolButton::clicked, this, &MonitorLayersPanel::slotMoveDown);
    connect(m_moveHereBtn, &QToolButton::clicked, this, &MonitorLayersPanel::slotMoveSelectionHere);
    connect(m_tree, &QTreeWidget::itemClicked, this, &MonitorLayersPanel::slotItemClicked);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &MonitorLayersPanel::slotItemDoubleClicked);
    connect(m_tree, &QTreeWidget::itemChanged, this, &MonitorLayersPanel::slotItemChanged);
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &MonitorLayersPanel::updateButtons);
    /* Selecting here selects on the canvas, which is what the tree is for --
       and it is the only way to get hold of an item the projection has buried.
       In Side view every fixture on a left-right truss lands on the same point
       (X is not on screen), so they stack and only the top one can be clicked;
       picking it by name here reaches the rest. */
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        /* Not while the tree is being rebuilt: clearing it "deselects" every
           row, and passing that on emptied the plot's selection whenever a
           fixture changed -- setting Max draw on several fixtures deselected
           them all ("it deselected the fixtures"). */
        if (m_syncingSelection || m_reloading || m_view == nullptr)
            return;
        m_syncingSelection = true;
        m_view->selectMapItems(selectedObjects());
        m_syncingSelection = false;
        if (m_selectedOnlyBtn != nullptr && m_selectedOnlyBtn->isChecked())
            applyFilters();
    });
    connect(m_tree, &QWidget::customContextMenuRequested, this, &MonitorLayersPanel::slotContextMenu);

    if (m_doc != nullptr)
        connect(m_doc, &Doc::modeChanged, this, &MonitorLayersPanel::updateEditableState);

    /* Selecting on the plot selects here too: the list shows where the thing
       you clicked lives (its layer, its structure, its folder). */
    if (m_view != nullptr)
        connect(m_view, &MonitorGraphicsView::mapSelectionChanged, this, [this]() {
            followMapSelection(m_view->selectedMapObjects());
        });

    /* A fixture renamed anywhere shows its new name here. Deferred: a rename
       made IN this list arrives while its row is still being edited, and a
       rebuild there would pull the row out from under the edit. */
    if (m_doc != nullptr)
        connect(m_doc, &Doc::fixtureChanged, this, [this](quint32) {
            if (m_reloadQueued)
                return;
            m_reloadQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_reloadQueued = false;
                reload();
            });
        });

    /* A fixture added or deleted anywhere (Add to Inventory, the Fixtures
       tab): its row, and its groups', come or go. Once for a batch;
       not while a show is read (the plot reloads this list after). Through
       the Doc, so nothing is left to run once it is gone. */
    if (m_doc != nullptr)
    {
        auto changed = [this](quint32) {
            if (m_reloadQueued || m_doc->loadStatus() == Doc::Loading)
                return;
            m_reloadQueued = true;
            QPointer<MonitorLayersPanel> panel(this);
            QTimer::singleShot(0, m_doc, [panel]() {
                if (panel.isNull())
                    return;
                panel->m_reloadQueued = false;
                panel->reload();
            });
        };
        connect(m_doc, &Doc::fixtureAdded, this, changed);
        connect(m_doc, &Doc::fixtureRemoved, this, changed);
    }

    /* Auto fixtures shown as their closest look, or not: the fixture and
       group icons. Coalesced like a rename. */
    if (m_doc != nullptr)
        connect(m_doc, &Doc::stageLooksChanged, this, [this]() {
            if (m_reloadQueued)
                return;
            m_reloadQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_reloadQueued = false;
                reload();
            });
        });

    /* A layer shown or hidden somewhere else -- the Rig Overview's Layers
       menu -- shows here too. Deferred and coalesced like a rename: a toggle
       made HERE also lands here, from inside its own button's signal. */
    if (m_view != nullptr)
        connect(m_view, &MonitorGraphicsView::layerStateChanged, this, [this]() {
            if (m_reloadQueued)
                return;
            m_reloadQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_reloadQueued = false;
                reload();
            });
        });

    updateEditableState();   // sets m_editable and calls reload()
}

void MonitorLayersPanel::updateEditableState()
{
    m_editable = (m_doc == nullptr) || (m_doc->mode() == Doc::Design);

    m_addBtn->setEnabled(m_editable);
    m_removeBtn->setEnabled(m_editable);
    m_upBtn->setEnabled(m_editable);
    m_downBtn->setEnabled(m_editable);
    m_moveHereBtn->setEnabled(m_editable);
    // F2 starts inline rename; Enter is handled in eventFilter. Double-click is
    // NOT an edit trigger — it opens item editors (see slotItemDoubleClicked).
    m_tree->setEditTriggers(m_editable ? QAbstractItemView::EditKeyPressed
                                       : QAbstractItemView::NoEditTriggers);
    // Drag-to-reparent: enabled only while editing. We intercept the drop
    // ourselves (viewport event filter) rather than let the view move rows.
    m_tree->setDragEnabled(m_editable);
    m_tree->viewport()->setAcceptDrops(m_editable);
    m_tree->setDragDropMode(m_editable ? QAbstractItemView::InternalMove
                                       : QAbstractItemView::NoDragDrop);
    // Default the drag to a COPY at the source, so Qt's startDrag never runs its
    // own "remove the dragged rows" cleanup (which use-after-frees the tree we
    // rebuild ourselves). We do all model changes + the reload.
    m_tree->setDefaultDropAction(Qt::CopyAction);
    reload();   // re-apply per-item editable flags and eye/lock enabled state
}

QList<MonitorLayersPanel::ItemDesc> MonitorLayersPanel::gatherItems() const
{
    QList<ItemDesc> out;
    if (m_props == nullptr)
        return out;

    foreach (quint32 fid, m_props->fixtureItemsID())
    {
        Fixture *f = m_doc->fixture(fid);
        ItemDesc d;
        d.kind    = QStringLiteral("fixture");
        d.id      = fid;
        d.name    = (f != nullptr) ? f->name() : tr("Fixture %1").arg(fid);
        d.layerId = m_props->fixtureLayer(fid);
        d.groupId = m_props->fixtureGroup(fid);
        out << d;
    }
    foreach (Truss *t, m_props->trusses())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("truss");
        d.id      = t->id();
        d.name    = t->name().isEmpty() ? tr("Truss %1").arg(t->id()) : t->name();
        d.layerId = t->layerId();
        d.groupId = t->groupId();
        out << d;
    }
    foreach (StagePlatform *p, m_props->platforms())
    {
        if (m_props->isApronPlatform(p->id()))
            continue;           // the apron's own deck: listed as the apron, below
        ItemDesc d;
        d.kind    = QStringLiteral("platform");
        d.id      = p->id();
        d.name    = p->name().isEmpty() ? tr("Platform %1").arg(p->id()) : p->name();
        d.layerId = p->layerId();
        d.groupId = p->groupId();
        d.color   = p->color();
        out << d;
    }
    foreach (Pipe *b, m_props->pipes())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("pipe");
        d.id      = b->id();
        d.name    = b->name().isEmpty() ? tr("Boom %1").arg(b->id()) : b->name();
        d.layerId = b->layerId();
        d.groupId = b->groupId();
        out << d;
    }
    foreach (Stand *s, m_props->stands())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("stand");
        d.id      = s->id();
        d.name    = s->name().isEmpty() ? tr("Stand %1").arg(s->id()) : s->name();
        d.layerId = s->layerId();
        d.groupId = s->groupId();
        out << d;
    }
    foreach (Scenery *sc, m_props->sceneries())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("scenery");
        d.id      = sc->id();
        d.name    = sc->name().isEmpty() ? Scenery::kindName(sc->kind()) : sc->name();
        d.layerId = sc->layerId();
        d.groupId = sc->groupId();
        d.color   = sc->color();
        out << d;
    }
    /* Hangers sit with what they hang off: its layer and its group. */
    foreach (Hanger *h, m_props->hangers())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("hanger");
        d.id      = h->id();
        d.name    = h->name().isEmpty() ? tr("Hanger %1").arg(h->id() + 1) : h->name();
        d.layerId = h->layerId();
        d.groupId = 0;
        if (h->parentKind() == Hanger::OnTruss)
        {
            if (Truss *t = m_props->truss(h->parentId())) { d.layerId = t->layerId(); d.groupId = t->groupId(); }
        }
        else if (Tower *tw = m_props->tower(h->parentId()))
        {
            d.layerId = tw->layerId();
            d.groupId = tw->groupId();
        }
        out << d;
    }
    foreach (Tower *t, m_props->towers())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("tower");
        d.id      = t->id();
        d.name    = t->name().isEmpty() ? tr("Tower %1").arg(t->id()) : t->name();
        d.layerId = t->layerId();
        d.groupId = t->groupId();
        out << d;
    }
    /* Stage targets. They were omitted here on the grounds that they are
       dynamic aim points, but that only describes them once a scene is USING
       one. At the point of creation a target is placed in the studio like any
       other piece of geometry -- it has a position, a name and a layer, and
       slotAddTarget() has always assigned it one -- so leaving it out of this
       list meant a newly created target appeared nowhere at all and could not
       be renamed, re-layered or found. Being aimed at is shown on the canvas
       (glow + light-path lines), which is where that changes moment to moment. */
    foreach (StageTarget *t, m_props->stageTargets())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("target");
        d.id      = t->id();
        d.name    = t->name().isEmpty() ? tr("Target %1").arg(t->id() + 1) : t->name();
        d.layerId = t->layerId();
        d.groupId = t->groupId();
        out << d;
    }
    PowerDistribution *pd = m_doc->powerDistribution();
    for (int s = 0; s < pd->sources().size(); s++)
    {
        const PowerSource &src = pd->sources().at(s);
        ItemDesc d;
        d.kind    = QStringLiteral("power");
        d.id      = quint32(s);
        d.name    = src.name.isEmpty() ? tr("Power %1").arg(s) : src.name;
        d.layerId = src.layerId;
        d.groupId = src.groupId;
        out << d;
    }
    NetworkTopology *nt = m_doc->networkTopology();
    for (int n = 0; n < nt->nodes().size(); n++)
    {
        const NetworkNode &node = nt->nodes().at(n);
        ItemDesc d;
        d.kind    = QStringLiteral("network");
        d.id      = quint32(n);
        d.name    = node.name.isEmpty() ? tr("Network %1").arg(n) : node.name;
        d.layerId = node.layerId;
        d.groupId = node.groupId;
        out << d;
    }
    foreach (const MonitorProperties::MonitorImage &img, m_props->images())
    {
        ItemDesc d;
        d.kind    = QStringLiteral("image");
        d.id      = img.id;
        d.name    = img.name.isEmpty() ? tr("Image %1").arg(img.id) : img.name;
        d.layerId = img.layerId;
        d.groupId = img.groupId;
        out << d;
    }
    /* The apron, on the main deck's layer: always listed, so a hidden one
       can be found and shown. The stage's lines are what any stage has, not
       something added to a layer: Show > Stage Lines. */
    {
        ItemDesc d;
        d.kind    = QStringLiteral("stage");
        d.id      = quint32(MonitorProperties::ApronPiece);
        d.name    = MonitorProperties::stagePieceName(MonitorProperties::ApronPiece);
        d.layerId = m_props->apronLayerId();
        d.groupId = 0;
        out << d;
    }

    /* A bar sits with what it hangs off, as a hanger does: a bar on T-1
       (ParentTruss), a truss on a stand, a crossbar on a boom, a pipe hung
       from a truss -- and a hanger on a bar. One with no folder of its own
       takes the layer and folder of the structure it is on, up the chain,
       so it is built inside T-1's folder ("T1-S1 and 2 .. which are on the
       bar on t1 .. not under T1"). One put in a folder by hand stays there.
       Only while it is on the same layer: a truss moved to another layer
       takes its hangers with it but not its bars, so a bar left behind is
       listed on the layer it is really on, where its eye works. */
    QHash<QString, int> indexOf;
    for (int i = 0; i < out.size(); i++)
        indexOf.insert(out.at(i).kind + QLatin1Char(':') + QString::number(out.at(i).id), i);
    QList<QPair<int, ItemDesc> > placed;
    for (int i = 0; i < out.size(); i++)
    {
        const ItemDesc &d = out.at(i);
        if (d.groupId != 0)
            continue;
        if (d.kind != QStringLiteral("truss") && d.kind != QStringLiteral("pipe")
            && d.kind != QStringLiteral("hanger"))
            continue;
        QString up = mountParentKey(d.kind, d.id);
        int at = -1;
        for (int depth = 0; depth < 16 && indexOf.contains(up); depth++)
        {
            const ItemDesc &p = out.at(indexOf.value(up));
            if (p.layerId != d.layerId)
                break;      // the chain leaves this layer: stop below it
            at = indexOf.value(up);
            if (p.groupId != 0)
                break;
            up = mountParentKey(p.kind, p.id);
        }
        if (at < 0)
            continue;
        ItemDesc nd = d;
        nd.layerId = out.at(at).layerId;
        nd.groupId = out.at(at).groupId;
        placed << qMakePair(i, nd);
    }
    for (int k = 0; k < placed.size(); k++)
        out[placed.at(k).first] = placed.at(k).second;
    return out;
}

void MonitorLayersPanel::setSubtreeExpanded(QTreeWidgetItem *node, bool expanded)
{
    if (node == nullptr)
        return;
    node->setExpanded(expanded);
    for (int i = 0; i < node->childCount(); ++i)
        setSubtreeExpanded(node->child(i), expanded);
}

/* A row shows when it matches the search and, with "Selected only" on, is
   selected -- or when something under it shows (its layer, its structure,
   its folder). What is in a layer or folder that matches shows too: "Fly"
   left the Fly layer alone, with no arrow to open it. @p hit is set when the
   row or one under it matches by its own name. */
static bool applyTreeFilter(QTreeWidgetItem *node, const QString &t, bool selectedOnly,
                            bool parentMatched, bool *hit)
{
    const bool ownMatch = node->text(0).contains(t, Qt::CaseInsensitive);
    const bool textMatch = ownMatch || parentMatched;
    bool childVisible = false;
    bool childHit = false;
    for (int i = 0; i < node->childCount(); ++i)
        childVisible = applyTreeFilter(node->child(i), t, selectedOnly, textMatch, &childHit)
                       || childVisible;
    const bool visible = (textMatch && (!selectedOnly || node->isSelected())) || childVisible;
    node->setHidden(!visible);
    // Reveal matches inside collapsed branches, and what a match holds; a
    // branch that is only inside a match opens no further by itself.
    if (childVisible && (selectedOnly || (!t.isEmpty() && (ownMatch || childHit))))
        node->setExpanded(true);
    if (ownMatch || childHit)
        *hit = true;
    return visible;
}

void MonitorLayersPanel::filterTree(const QString &text)
{
    if (m_tree == nullptr)
        return;
    const bool searching = !text.trimmed().isEmpty();
    if (searching && !m_searching)
    {
        // The search opens what it finds: remember what was closed before it.
        m_collapsedBeforeSearch.clear();
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            collectCollapsedNodes(m_tree->topLevelItem(i), m_collapsedBeforeSearch);
    }
    else if (!searching && m_searching)
    {
        restoreCollapsedNodes(m_collapsedBeforeSearch);
    }
    m_searching = searching;
    applyFilters();

    // Stay on what is selected, not back at the top.
    TreeKeepView::reveal(m_tree);
}

void MonitorLayersPanel::applyFilters()
{
    if (m_tree == nullptr)
        return;
    const QString t = m_search != nullptr ? m_search->text().trimmed() : QString();
    const bool selectedOnly = m_selectedOnlyBtn != nullptr && m_selectedOnlyBtn->isChecked();
    bool hit = false;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        applyTreeFilter(m_tree->topLevelItem(i), t, selectedOnly, false, &hit);
}

int MonitorLayersPanel::featuresOf(const FixtureGroup *fg, QStringList *names) const
{
    int mounted = 0;
    if (m_view == nullptr)
        return 0;
    QSet<QString> seen;
    foreach (quint32 fid, fg->fixtureList())
    {
        QString kind;
        quint32 id = 0;
        if (!m_view->featureOf(fid, &kind, &id))
            continue;
        ++mounted;
        const QString key = kind + QString::number(id);
        if (!seen.contains(key))
        {
            seen.insert(key);
            *names << m_view->featureName(fid);
        }
    }
    return mounted;
}

QTreeWidgetItem *MonitorLayersPanel::addFixtureGroupNode(QTreeWidgetItem *host, FixtureGroup *fg)
{
    QTreeWidgetItem *fgNode = new LayersRow(host);
    QStringList on;
    const int mounted = featuresOf(fg, &on);
    QString what = tr("  \xc2\xb7 fixture group");
    if (!on.isEmpty() && on.size() <= 2)
    {
        const QString names = on.join(tr(" and "));
        const int all = int(fg->fixtureList().size());
        what += tr("  \xc2\xb7 ") + (mounted == all ? tr("on %1").arg(names)
                                                  : tr("%1 of %2 on %3").arg(mounted).arg(all).arg(names));
    }
    else if (!on.isEmpty())
        what += tr("  \xc2\xb7 on %1 features").arg(on.size());
    setNodeLabel(fgNode, fg->name(), what);
    fgNode->setIcon(0, ItemIcons::groupIcon(m_doc, fg));   // as in every other list
    fgNode->setFirstColumnSpanned(true);
    // Draggable too: dropped on a layer or a folder, its fixtures go there.
    // Renamed in place like every other row (select it, Enter).
    fgNode->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled
                     | (m_editable ? Qt::ItemIsDragEnabled | Qt::ItemIsEditable : Qt::NoItemFlags));
    fgNode->setData(0, NodeTypeRole, int(NodeFixtureGroup));
    fgNode->setData(0, NodeIdRole, fg->id());
    fgNode->setToolTip(0, tr("Fixture Group “%1” — double-click to edit the head "
                             "layout; drop fixtures here to add them").arg(fg->name()));
    m_listedFixtureGroups.insert(fg->id());
    return fgNode;
}

void MonitorLayersPanel::addLocalFixtureGroups(QTreeWidgetItem *host,
        const QSet<quint32> &fixtureSet, QHash<quint32, QList<QTreeWidgetItem *> > &map)
{
    if (host == nullptr || fixtureSet.isEmpty())
        return;
    foreach (FixtureGroup *fg, m_doc->fixtureGroups())
    {
        if (fg == nullptr)
            continue;
        /* Listed where most of its lights are: one of them filed elsewhere
           sent the whole group to the end of the layer ("the group is no
           longer a sub group"). On a bar, tower or pipe it takes all of
           them, so a group across the bars leaves each light on its own. */
        const int hostType = host->data(0, NodeTypeRole).toInt();
        const bool folder = hostType == NodeGroup || hostType == NodeLayer;
        QList<quint32> members, elsewhere;
        for (const QPair<QString, quint32> &m : fixtureGroupMembers(fg->id()))
            (fixtureSet.contains(m.second) ? members : elsewhere) << m.second;
        if (members.size() <= elsewhere.size() || (!folder && !elsewhere.isEmpty()))
            continue;   // spans a wider scope → not local here

        QTreeWidgetItem *fgNode = addFixtureGroupNode(host, fg);
        /* Under EVERY group it is in, not only the first: a fixture split by
           head type is in its RGB group and its W group alike, and listing it
           once left the others looking empty ("it puts the fixture in that
           group but not the other groups"). */
        foreach (quint32 fid, members)
            if (!map.value(fid).contains(fgNode))
                map[fid] << fgNode;
        // The others show under it too, saying where they are.
        foreach (quint32 fid, elsewhere)
        {
            const quint32 g = m_props->fixtureGroup(fid);
            ItemDesc d;
            d.kind = QStringLiteral("fixture");
            d.id = fid;
            d.name = m_doc->fixture(fid) != nullptr ? m_doc->fixture(fid)->name() : tr("Fixture %1").arg(fid);
            d.layerId = m_props->fixtureLayer(fid);
            d.groupId = g;
            addItemLeaf(fgNode, d);
            QTreeWidgetItem *leaf = fgNode->child(fgNode->childCount() - 1);
            leaf->setData(0, NodeAwayRole, true);
            setNodeLabel(leaf, d.name, tr("  \xc2\xb7 in %1")
                         .arg(m_props->hasGroup(g) ? m_props->group(g).name : m_props->layer(d.layerId).name));
        }
    }
}

void MonitorLayersPanel::createFixtureGroupFrom(const QList<quint32> &fixtureIds)
{
    if (fixtureIds.isEmpty())
        return;
    // Shared creator (grid heuristic + physical-order arrangement), consistent
    // with the Fixture Manager and Programming tab.
    if (!CreateGroupsDialog::createFrom(m_doc, fixtureIds, QList<quint32>(), QString(), this).isEmpty())
        reload();
}

int MonitorLayersPanel::lockMark(const QString &kind, quint32 id) const
{
    /* Its own lock is bright, its layer's muted. The plot's lock is shown on
       the layer rows, not repeated on every object. */
    if (m_view == nullptr)
        return NoLock;
    const int h = m_view->itemHolds(kind, id);
    // A fountain's own row has its padlock: not again on each part of it.
    const bool part = m_props->assemblyOf(m_view->objectGroupId(kind, id)) != 0;
    if ((h & ItemLock::HeldOwn) && !part)
        return OwnLock;
    return (h & ItemLock::HeldLayer) ? LayerLock : NoLock;
}

QString MonitorLayersPanel::holdText(const QString &kind, quint32 id) const
{
    if (m_view == nullptr)
        return QString();
    const int h = m_view->itemHolds(kind, id);
    if (h == ItemLock::NotHeld)
        return QString();
    QStringList lines;
    if (h & ItemLock::HeldOwn)
        lines << tr("Locked on its own");
    if (h & ItemLock::HeldMount)
        lines << tr("Mounted on “%1”: moved in its editor").arg(m_view->featureName(id));
    if (h & ItemLock::HeldLayer)
        lines << tr("Locked by layer “%1”")
                 .arg(m_props->layer(m_view->objectLayerId(kind, id)).name);
    if (h & ItemLock::HeldPlot)
        lines << tr("Held by the plot lock (Plot Locked)");
    return lines.join(QLatin1Char('\n'));
}

QString MonitorLayersPanel::lockedLayerOver(const QTreeWidgetItem *row) const
{
    const QTreeWidgetItem *top = row;
    while (top->parent() != nullptr)
        top = top->parent();
    if (top == row || top->data(0, NodeTypeRole).toInt() != NodeLayer)
        return QString();
    const MonitorProperties::MonitorLayer layer = m_props->layer(top->data(0, NodeIdRole).toUInt());
    return layer.locked ? layer.name : QString();
}

void MonitorLayersPanel::annotateHolds()
{
    /* Every object row (and a truss, riser, tower or pipe shown as its
       folder) says in its tooltip what holds it, and keeps the flags for
       anything that asks (NodeHoldRole). Everything on a locked layer has
       a padlock in the lock column, the groups too, and says which layer. */
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        const QString lockedLayer = lockedLayerOver(row);
        if (!lockedLayer.isEmpty())
            row->setData(0, NodeLockRole, int(LayerLock));
        const int type = row->data(0, NodeTypeRole).toInt();
        QString kind;
        quint32 id = 0;
        if (type == NodeItem)
        {
            kind = row->data(0, NodeKindRole).toString();
            id = row->data(0, NodeIdRole).toUInt();
        }
        else if (type == NodeGroup)
        {
            const MonitorProperties::MonitorGroup g = m_props->group(row->data(0, NodeIdRole).toUInt());
            kind = g.anchorKind;
            id = g.anchorId;
        }
        if (kind.isEmpty() || kind == QStringLiteral("stage") || m_view == nullptr)
        {
            // A group, or the apron (which has a lock switch of its own).
            if (kind == QStringLiteral("stage"))
                row->setData(0, NodeLockRole, int(NoLock));
            else if (type == NodeGroup && m_view != nullptr
                     && m_view->groupLocks(row->data(0, NodeIdRole).toUInt()).all())
                row->setData(0, NodeLockRole, int(OwnLock));
            if (!lockedLayer.isEmpty())
                row->setToolTip(0, row->toolTip(0) + QLatin1Char('\n')
                                   + tr("Locked by layer “%1”").arg(lockedLayer));
            continue;
        }
        row->setData(0, NodeHoldRole, m_view->itemHolds(kind, id));
        row->setData(0, NodeLockRole, lockMark(kind, id));
        const QString why = holdText(kind, id);
        if (!why.isEmpty())
            row->setToolTip(0, row->toolTip(0) + QLatin1Char('\n') + why);
    }
}

void MonitorLayersPanel::addItemLeaf(QTreeWidgetItem *parent, const ItemDesc &d)
{
    QTreeWidgetItem *node = new LayersRow(parent);
    setNodeLabel(node, d.name, QString());
    node->setToolTip(0, d.kind == QLatin1String("fixture") ? d.name + QLatin1Char('\n') + m_groupsOf.names(d.id) : d.name);
    node->setFirstColumnSpanned(true);   // full-width name (no eye/lock column)
    node->setData(0, NodeTypeRole, int(NodeItem));
    node->setData(0, NodeIdRole, d.id);
    node->setData(0, NodeKindRole, d.kind);
    // Item leaves are renamable inline (Enter/F2/double-click) — the rename is
    // applied to the underlying map item in slotItemChanged.
    if (m_editable)
        node->setFlags(node->flags() | Qt::ItemIsEditable);
    else
        node->setFlags(node->flags() & ~Qt::ItemIsEditable);
    // A fixture wears the icon it has in every other list.
    if (d.kind == QStringLiteral("fixture"))
        node->setIcon(0, ItemIcons::fixtureIcon(m_doc->fixture(d.id)));
    else if (d.kind == QStringLiteral("image") && m_props->image(d.id).numberLine)
        node->setIcon(0, glyphIcon(QStringLiteral("📏"), QColor(240, 210, 110)));
    else
        node->setIcon(0, kindIcon(d.kind, d.color));
    if (d.kind == QStringLiteral("stage"))
        addStagePieceToggles(node, MonitorProperties::StagePiece(d.id));
    /* A target the blocking shown puts off stage stays in the list, ghosted:
       right-click it for Back on Stage. */
    if (d.kind == QStringLiteral("target") && m_props != nullptr)
        if (const StageTarget *t = m_props->stageTarget(d.id); t != nullptr && !m_props->targetOnStage(t))
        {
            QFont f = node->font(0);
            f.setItalic(true);
            node->setFont(0, f);
            node->setForeground(0, QBrush(QColor(140, 140, 146)));
            node->setToolTip(0, tr("%1: not on stage in %2. Right-click for Back on Stage.")
                                    .arg(d.name, BlockingView::of(m_doc)->blockingName()));
        }
}

/* The apron's row: its own eye and lock, beside the name, as a layer has --
   it is shown and locked by itself as well as with its deck's layer. Not
   renamed, nor dragged to another layer: it goes with the deck. */
void MonitorLayersPanel::addStagePieceToggles(QTreeWidgetItem *node, MonitorProperties::StagePiece piece)
{
    node->setFirstColumnSpanned(false);
    node->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    const bool shown = m_props->stagePieceVisible(piece);
    const bool locked = m_props->stagePieceLocked(piece);
    if (!shown)
        node->setForeground(0, QBrush(QColor(140, 140, 146)));
    node->setToolTip(0, tr("%1: double-click for its properties").arg(MonitorProperties::stagePieceName(piece)));

    QWidget *row = new QWidget(m_tree);
    row->setObjectName(QStringLiteral("stagePieceToggles%1").arg(int(piece)));
    QHBoxLayout *h = new QHBoxLayout(row);
    h->setContentsMargins(2, 1, 2, 1);
    h->setSpacing(3);
    auto style = [](QToolButton *b, bool on, const QString &glyph, const char *onBg, const char *offBg) {
        b->setText(glyph);
        QFont f = b->font(); f.setBold(true); b->setFont(f);
        b->setFixedSize(20, 20);
        b->setStyleSheet(QString(
            "QToolButton{border:none;border-radius:4px;background:%1;}"
            "QToolButton:hover{border:1px solid rgba(255,255,255,0.4);}"
            "QToolButton:disabled{background:rgba(90,90,94,0.25);}")
            .arg(QLatin1String(on ? onBg : offBg)));
    };
    QToolButton *eye = new QToolButton(row);
    eye->setObjectName(QStringLiteral("stagePieceEye"));
    eye->setCheckable(true);
    eye->setChecked(shown);
    eye->setToolTip(shown ? tr("Shown — click to hide") : tr("Hidden — click to show"));
    style(eye, shown, QString::fromUtf8(shown ? kEyeShown : kEyeHidden), "rgb(42,120,60)", "rgb(120,46,46)");
    // Under the layers' own eye and lock switches, whatever their width.
    h->addStretch(1);
    h->addWidget(eye);
    h->addSpacing(23);                    // under the layers' label switch
    QToolButton *lock = new QToolButton(row);
    lock->setObjectName(QStringLiteral("stagePieceLock"));
    lock->setCheckable(true);
    lock->setChecked(locked);
    lock->setEnabled(m_editable);
    lock->setToolTip(locked ? tr("Locked — click to unlock") : tr("Unlocked — click to lock"));
    style(lock, locked, QString(), "rgb(168,120,30)", "rgb(64,64,68)");
    setPadlock(lock, locked);
    lock->setProperty("lockHold", locked ? QStringLiteral("own") : QString());
    lock->setProperty("ownLocked", locked);
    {
        // Held from above by the plot's lock: drawn as the layer rows are.
        const MonitorProperties::MonitorLayer stage = m_props->layer(m_props->apronLayerId());
        if (m_view != nullptr && m_view->layoutLocked())
        {
            const QString by = stage.locked
                ? tr("Held by the plot lock and the “%1” layer's lock.").arg(stage.name)
                : tr("Held by the plot lock.");
            styleHeldLock(lock, locked, by + QLatin1Char('\n')
                + (locked ? tr("Locked on its own as well. Click to unlock it on its own.")
                          : tr("Its own lock is off. Click to lock it on its own as well.")));
        }
        else if (stage.locked)
        {
            // Its layer's: the same padlock as the other rows on that layer.
            const QColor ink = lockMarkInk(m_tree->palette(), locked ? OwnLock : LayerLock);
            QIcon icon;
            for (const qreal dpr : { 1.0, 2.0 })
            {
                QPixmap pm(QSize(16, 16) * dpr);
                pm.setDevicePixelRatio(dpr);
                pm.fill(Qt::transparent);
                QPainter p(&pm);
                drawPadlock(&p, QPointF(0, 0), true, ink);
                p.end();
                icon.addPixmap(pm);
            }
            lock->setIcon(icon);
            lock->setProperty("lockHold", QStringLiteral("held"));
            lock->setToolTip(tr("Locked by layer “%1”").arg(stage.name) + QLatin1Char('\n')
                + (locked ? tr("Locked on its own as well. Click to unlock it on its own.")
                          : tr("Its own lock is off. Click to lock it on its own as well.")));
            lock->setStyleSheet(QStringLiteral(
                "QToolButton{border:none;border-radius:4px;background:transparent;}"
                "QToolButton:hover{border:1px solid rgba(128,128,128,0.6);}"));
        }
    }
    h->addWidget(lock);
    m_tree->padRowWidget(row);
    m_tree->setItemWidget(node, 1, row);

    auto changed = [this]() {
        m_doc->setModified();
        if (m_view != nullptr)
        {
            m_view->updateStageMarks();
            emit m_view->stagePiecesChanged();
        }
        QTimer::singleShot(0, this, &MonitorLayersPanel::reload);   // not under the button
    };
    connect(eye, &QToolButton::toggled, this, [this, piece, changed](bool on) {
        if (m_reloading) return;
        if (m_view != nullptr)
            m_view->showStagePiece(piece, on);
        else
            m_props->setStagePieceVisible(piece, on);
        changed();
    });
    connect(lock, &QToolButton::toggled, this, [this, piece, changed](bool on) {
        if (m_reloading) return;
        m_props->setStagePieceLocked(piece, on);
        changed();
    });
}

QIcon MonitorLayersPanel::kindIcon(const QString &kind, const QColor &color) const
{
    if (kind == QStringLiteral("fixture"))  return QIcon(":/fixture.png");
    // NOT :/group.png -- that is the Fixture Group icon, and a truss wearing it
    // made the two kinds indistinguishable in the tree.
    if (kind == QStringLiteral("truss"))    return glyphIcon(QStringLiteral("🏗"), QColor(150, 200, 235)); // ð truss
    if (kind == QStringLiteral("platform")) return swatchIcon(color);           // colour-coded riser
    if (kind == QStringLiteral("pipe"))     return glyphIcon(QStringLiteral("🎤"), QColor(150, 200, 235)); // 🎤 boom
    if (kind == QStringLiteral("stand"))    return glyphIcon(QStringLiteral("📍"), QColor(150, 200, 235)); // 📍 stand
    if (kind == QStringLiteral("tower"))    return glyphIcon(QStringLiteral("🏯"), QColor(150, 200, 235)); // 🏯 tower
    if (kind == QStringLiteral("hanger"))   return glyphIcon(QStringLiteral("🪝"), QColor(150, 200, 235)); // 🪝 hanger
    if (kind == QStringLiteral("power"))    return glyphIcon(QStringLiteral("⚡"), QColor(235, 185, 0));       // ⚡
    if (kind == QStringLiteral("network"))  return glyphIcon(QStringLiteral("🌐"), QColor(70, 140, 220));  // 🌐 network node
    if (kind == QStringLiteral("target"))   return glyphIcon(QStringLiteral("🎯"), QColor(255, 180, 0));    // 🎯 aim target
    if (kind == QStringLiteral("image"))    return QIcon(":/image.png");
    if (kind == QStringLiteral("stage"))    return glyphIcon(QStringLiteral("📐"), QColor(240, 210, 110)); // 📐 stage piece
    if (kind == QStringLiteral("scenery"))  return swatchIcon(color.isValid() ? color : QColor(226, 228, 236)); // the cloth
    return style()->standardIcon(QStyle::SP_FileIcon);
}

void MonitorLayersPanel::collectCollapsedNodes(QTreeWidgetItem *item, QSet<QString> &out) const
{
    const int type = item->data(0, NodeTypeRole).toInt();
    if ((type == NodeLayer || type == NodeGroup) && item->isExpanded() == false)
        out.insert(QString("%1:%2").arg(type).arg(item->data(0, NodeIdRole).toUInt()));
    /* A fixture group's row is built CLOSED, the opposite of a layer or a
       folder, so what has to survive a rebuild is that it was OPEN. It was
       not recorded at all: any rebuild -- and reload() has ~20 triggers --
       snapped every fixture group shut again ("I can't click on any side
       arrow to open any of the groups"). Marked so it cannot be mistaken
       for a closed folder. */
    if (type == NodeFixtureGroup && item->isExpanded())
        out.insert(QString("open:%1:%2").arg(type).arg(item->data(0, NodeIdRole).toUInt()));
    // A structure with things on it (a bar, a hanger, a tower) closed by hand.
    if (type == NodeItem && item->childCount() > 0 && !item->isExpanded())
        out.insert(QStringLiteral("item:%1:%2").arg(item->data(0, NodeKindRole).toString())
                                               .arg(item->data(0, NodeIdRole).toUInt()));

    for (int i = 0; i < item->childCount(); i++)
        collectCollapsedNodes(item->child(i), out);
}

void MonitorLayersPanel::restoreCollapsedNodes(const QSet<QString> &collapsed)
{
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        const int type = row->data(0, NodeTypeRole).toInt();
        const quint32 id = row->data(0, NodeIdRole).toUInt();
        if (type == NodeLayer || type == NodeGroup)
            row->setExpanded(!collapsed.contains(QString("%1:%2").arg(type).arg(id)));
        else if (type == NodeFixtureGroup)
            row->setExpanded(collapsed.contains(QString("open:%1:%2").arg(type).arg(id)));
        else if (type == NodeItem && row->childCount() > 0)
            row->setExpanded(!collapsed.contains(QStringLiteral("item:%1:%2")
                                                     .arg(row->data(0, NodeKindRole).toString()).arg(id)));
    }
}

bool MonitorLayersPanel::wasNodeCollapsed(NodeType type, quint32 id) const
{
    return m_collapsedKeys.contains(QString("%1:%2").arg(int(type)).arg(id));
}

void MonitorLayersPanel::buildGroupNode(QTreeWidgetItem *parent, quint32 groupId,
                                        const QList<ItemDesc> &items)
{
    const MonitorProperties::MonitorGroup g = m_props->group(groupId);

    // A group EXPLICITLY anchored (by ensureTruss/PlatformGroup) to a truss or
    // riser is presented AS that item — its name + icon, fixtures nested under
    // it. Manually-created groups have no anchor and render as a plain folder
    // (so renaming a platform never lets it "take over" a manual group).
    const QString anchorKind = g.anchorKind;
    const quint32 anchorId   = g.anchorId;
    QString anchorName;
    QColor  anchorColor;
    if (!anchorKind.isEmpty())
    {
        foreach (const ItemDesc &d, items)
            if (d.groupId == groupId && d.kind == anchorKind && d.id == anchorId)
            { anchorName = d.name; anchorColor = d.color; break; }
    }

    // Anchor only applies if the anchor item is actually present in the group.
    const bool anchored = !anchorKind.isEmpty() && !anchorName.isEmpty();

    QTreeWidgetItem *node = new LayersRow(parent);
    if (anchored && anchorKind == QStringLiteral("truss"))
    {
        setNodeLabel(node, anchorName, tr("  \xc2\xb7 on truss"));
        node->setIcon(0, kindIcon(anchorKind, anchorColor));
    }
    else if (anchored && anchorKind == QStringLiteral("platform"))
    {
        setNodeLabel(node, anchorName, tr("  \xc2\xb7 on riser"));
        node->setIcon(0, swatchIcon(anchorColor));      // riser colour swatch
    }
    else if (anchored && anchorKind == QStringLiteral("tower"))
    {
        setNodeLabel(node, anchorName, tr("  \xc2\xb7 on tower"));
        node->setIcon(0, kindIcon(anchorKind, anchorColor));
    }
    else if (anchored && anchorKind == QStringLiteral("pipe"))
    {
        // A standing, vertical pipe is a boom; anything else a pipe.
        const Pipe *pp = m_props->pipe(anchorId);
        const bool boom = pp != nullptr && pp->isVertical();
        setNodeLabel(node, anchorName, (boom ? tr("  \xc2\xb7 on boom") : tr("  \xc2\xb7 on pipe")));
        node->setIcon(0, kindIcon(anchorKind, anchorColor));
    }
    else
    {
        /* A Stage Group: a folder with what is in it, and how much of it is
           locked. A fountain is one object, so it has its own. */
        const MonitorProperties::GroupLocks locks = m_view != nullptr ? m_view->groupLocks(groupId)
                                                                      : m_props->groupLocks(groupId);
        QString badge;
        // All of it: a padlock in the lock column (annotateHolds()).
        if (locks.some() && !locks.all())
            badge = QStringLiteral("  ") + tr("%1 of %2 locked").arg(locks.locked).arg(locks.total);
        if (!g.assembly)
            badge += tr("  \xc2\xb7 stage group");
        setNodeLabel(node, g.name, badge);
        const QString what = m_props->groupContents(groupId);
        node->setIcon(0, g.assembly && what == QLatin1String("fountain") ? ItemIcons::fountainIcon()
                                                                         : ItemIcons::stageGroupIcon(what));
    }
    node->setToolTip(0, node->text(0));
    node->setFirstColumnSpanned(true);   // full-width name (no eye/lock column)
    node->setData(0, NodeTypeRole, int(NodeGroup));
    node->setData(0, NodeIdRole, groupId);
    if (m_editable)
        node->setFlags(node->flags() | Qt::ItemIsEditable);
    else
        node->setFlags(node->flags() & ~Qt::ItemIsEditable);

    foreach (const MonitorProperties::MonitorGroup &c, m_props->childGroups(groupId))
        buildGroupNode(node, c.id, items);

    // This group's direct members, and the set of fixture ids among them.
    QList<ItemDesc> myItems;
    QSet<quint32>   myFixtures;
    foreach (const ItemDesc &d, items)
    {
        if (d.groupId != groupId)
            continue;
        if (d.kind == anchorKind && d.id == anchorId)
            continue;   // the node itself represents this anchor item
        myItems << d;
        if (d.kind == QStringLiteral("fixture"))
            myFixtures.insert(d.id);
    }

    /* A bar (a child Truss hung on this one) becomes its own container here,
       the same way the truss itself does one level up -- "if I add a bar to
       a truss .. that becomes it's own container for lights like the truss
       does". Without this a bar was just another flat leaf beside its own
       fixtures: T1-B1 sat next to Bar 1 as siblings instead of under it. */
    QHash<quint32, QTreeWidgetItem *> barNode;    // bar truss id → its container
    QHash<quint32, quint32> fixtureBar;           // fid → the bar it's mounted on
    foreach (const ItemDesc &d, myItems)
    {
        if (d.kind != QStringLiteral("truss"))
            continue;
        Truss *bt = m_props->truss(d.id);
        if (bt == nullptr || bt->isChildBar() == false)
            continue;
        QTreeWidgetItem *bn = new LayersRow(node);
        setNodeLabel(bn, d.name, tr("  \xc2\xb7 bar"));
        bn->setIcon(0, kindIcon(QStringLiteral("truss"), QColor()));
        bn->setToolTip(0, bn->text(0));
        bn->setFirstColumnSpanned(true);
        bn->setData(0, NodeTypeRole, int(NodeItem));
        bn->setData(0, NodeIdRole, d.id);
        bn->setData(0, NodeKindRole, d.kind);
        bn->setExpanded(!m_collapsedKeys.contains(QStringLiteral("item:truss:%1").arg(d.id)));
        barNode.insert(d.id, bn);
    }
    if (!barNode.isEmpty())
    {
        foreach (quint32 fid, myFixtures)
        {
            const quint32 tid = m_props->fixtureRigProps(fid).trussId;
            if (barNode.contains(tid))
                fixtureBar.insert(fid, tid);
        }
    }

    /* A tower or pipe in a manual group (a "Towers" folder holding SL and SR,
       a "Booms" folder) is a container for what is mounted on it, the way a
       bar is on its truss -- otherwise its fixtures sit in the folder beside
       it, not under it. (One whose group is its own is the group node itself,
       above.) */
    typedef QPair<QString, quint32> HostKey;
    QHash<HostKey, QTreeWidgetItem *> hostNode;   // (kind, id) → its container
    QHash<quint32, HostKey> fixtureHost;          // fid → the tower/pipe it's on
    foreach (quint32 fid, myFixtures)
    {
        const FixtureRigProps rp = m_props->fixtureRigProps(fid);
        HostKey key;
        if (rp.onTower())
            key = HostKey(QStringLiteral("tower"), rp.towerId);
        else if (rp.pipeId != Pipe::invalidId())
            key = HostKey(QStringLiteral("pipe"), rp.pipeId);
        else
            continue;
        if (!(anchorKind == key.first && anchorId == key.second))
            fixtureHost.insert(fid, key);
    }
    foreach (const ItemDesc &d, myItems)
    {
        const HostKey key(d.kind, d.id);
        if ((d.kind != QStringLiteral("tower") && d.kind != QStringLiteral("pipe"))
            || fixtureHost.key(key, UINT_MAX) == UINT_MAX)
            continue;
        QTreeWidgetItem *tn = new LayersRow(node);
        setNodeLabel(tn, d.name, QString());
        tn->setIcon(0, kindIcon(d.kind, d.color));
        tn->setToolTip(0, tn->text(0));
        tn->setFirstColumnSpanned(true);
        tn->setData(0, NodeTypeRole, int(NodeItem));
        tn->setData(0, NodeIdRole, d.id);
        tn->setData(0, NodeKindRole, d.kind);
        tn->setExpanded(!m_collapsedKeys.contains(QStringLiteral("item:%1:%2").arg(d.kind).arg(d.id)));
        hostNode.insert(key, tn);
    }
    // A structure that is not in this group (the fixture was grouped by
    // hand): the fixture stays a plain member here.
    for (auto it = fixtureHost.begin(); it != fixtureHost.end(); )
        it = hostNode.contains(it.value()) ? std::next(it) : fixtureHost.erase(it);

    // LOCAL Fixture Groups whose members are all within this group's fixtures show
    // as 💡 nodes, with those fixtures nested under them -- scoped per bar (so an
    // FG entirely on one bar nests under it) plus once more for whatever is left
    // directly on this truss.
    QHash<quint32, QList<QTreeWidgetItem *> > fixtureFGNode;   // fid → the FG nodes it is listed under
    QSet<quint32> onNoBar = myFixtures;
    foreach (quint32 barId, barNode.keys())
    {
        QSet<quint32> onThisBar;
        foreach (quint32 fid, fixtureBar.keys(barId)) { onThisBar.insert(fid); onNoBar.remove(fid); }
        addLocalFixtureGroups(barNode.value(barId), onThisBar, fixtureFGNode);
    }
    foreach (const HostKey &key, hostNode.keys())
    {
        QSet<quint32> onThisHost;
        foreach (quint32 fid, fixtureHost.keys(key)) { onThisHost.insert(fid); onNoBar.remove(fid); }
        addLocalFixtureGroups(hostNode.value(key), onThisHost, fixtureFGNode);
    }
    addLocalFixtureGroups(node, onNoBar, fixtureFGNode);

    // Members: a bar's own row is replaced by the container built above; a
    // fixture nests under its bar, then under a local FG if it belongs to
    // one (FG is the more specific choice, so it wins); everything else
    // (loose fixtures, non-fixture objects) stays directly under this group.
    foreach (const ItemDesc &d, myItems)
    {
        if (d.kind == QStringLiteral("truss") && barNode.contains(d.id))
            continue;       // this bar is a container now, not a leaf
        if (hostNode.contains(HostKey(d.kind, d.id)))
            continue;       // likewise a tower or pipe carrying fixtures
        QTreeWidgetItem *host = node;
        if (d.kind == QStringLiteral("fixture") && fixtureBar.contains(d.id))
            host = barNode.value(fixtureBar.value(d.id));
        if (d.kind == QStringLiteral("fixture") && fixtureHost.contains(d.id))
            host = hostNode.value(fixtureHost.value(d.id));
        if (d.kind == QStringLiteral("fixture") && fixtureFGNode.contains(d.id))
        {
            foreach (QTreeWidgetItem *fgNode, fixtureFGNode.value(d.id))
                addItemLeaf(fgNode, d);
            continue;
        }
        addItemLeaf(host, d);
    }

    node->setExpanded(!wasNodeCollapsed(NodeGroup, groupId));
}

QString MonitorLayersPanel::mountParentKey(const QString &kind, quint32 id) const
{
    return PlotStack::mountOf(m_props, kind, id);
}

quint32 MonitorLayersPanel::handFolderOf(QTreeWidgetItem *row, const QString &kind, quint32 id) const
{
    /* A structure shown as its own folder ("T-1 · on truss"): the folder
       that one sits in. */
    if (row->data(0, NodeTypeRole).toInt() == NodeGroup)
        return m_props->group(row->data(0, NodeIdRole).toUInt()).parentGroupId;
    if (kind == QLatin1String("truss"))
    {
        const Truss *t = m_props->truss(id);
        return t != nullptr ? t->groupId() : 0;
    }
    if (kind == QLatin1String("pipe"))
    {
        const Pipe *p = m_props->pipe(id);
        return p != nullptr ? p->groupId() : 0;
    }
    /* A light filed in a group by hand is listed there, still mounted: it was
       pulled back under its riser, as if the drop had done nothing. */
    if (kind == QLatin1String("fixture"))
    {
        const quint32 g = m_props->fixtureGroup(id);
        return m_props->group(g).anchorKind.isEmpty() ? g : 0;
    }
    return 0;       // hangers nest as they always have
}

void MonitorLayersPanel::nestByMounts(QTreeWidgetItem *layerNode)
{
    if (layerNode == nullptr)
        return;
    /* Every row in this layer that stands for an object, by "kind:id": a
       leaf or container, or a structure shown as its folder ("T-1 · on
       truss"). The first one found is where things hung on it go. */
    auto rowKey = [this](QTreeWidgetItem *row) {
        const int type = row->data(0, NodeTypeRole).toInt();
        if (type == NodeItem)
            return row->data(0, NodeKindRole).toString() + QLatin1Char(':')
                   + QString::number(row->data(0, NodeIdRole).toUInt());
        if (type == NodeGroup)
        {
            const MonitorProperties::MonitorGroup g = m_props->group(row->data(0, NodeIdRole).toUInt());
            if (!g.anchorKind.isEmpty())
                return g.anchorKind + QLatin1Char(':') + QString::number(g.anchorId);
        }
        return QString();
    };
    QHash<QString, QTreeWidgetItem *> rowOf;
    QList<QTreeWidgetItem *> rows;
    QList<QTreeWidgetItem *> stack;
    for (int i = layerNode->childCount() - 1; i >= 0; --i)
        stack << layerNode->child(i);
    while (!stack.isEmpty())
    {
        QTreeWidgetItem *row = stack.takeLast();
        const QString k = rowKey(row);
        if (!k.isEmpty())
        {
            if (!rowOf.contains(k))
                rowOf.insert(k, row);
            rows << row;
        }
        for (int i = row->childCount() - 1; i >= 0; --i)
            stack << row->child(i);
    }

    bool movedAny = false;
    foreach (QTreeWidgetItem *row, rows)
    {
        QTreeWidgetItem *up = row->parent();
        if (up == nullptr || up->data(0, NodeTypeRole).toInt() == NodeFixtureGroup)
            continue;       // listed under a fixture group: that is where it reads
        QString kind;
        quint32 id = 0;
        if (row->data(0, NodeTypeRole).toInt() == NodeItem)
        {
            kind = row->data(0, NodeKindRole).toString();
            id = row->data(0, NodeIdRole).toUInt();
        }
        else
        {
            const MonitorProperties::MonitorGroup g = m_props->group(row->data(0, NodeIdRole).toUInt());
            kind = g.anchorKind;
            id = g.anchorId;
        }
        QTreeWidgetItem *host = rowOf.value(mountParentKey(kind, id), nullptr);
        if (host == nullptr || host == up || host == row)
            continue;
        /* A bar, pipe or boom put in a folder by hand stays in it: a boom
           on its stand in a "Booms" folder is not pulled out under the
           stand. Only a host inside that same folder takes it. */
        const quint32 ownFolder = handFolderOf(row, kind, id);
        if (ownFolder != 0)
        {
            bool hostInFolder = false;
            for (QTreeWidgetItem *a = host; a != nullptr; a = a->parent())
                if (a->data(0, NodeTypeRole).toInt() == NodeGroup
                    && a->data(0, NodeIdRole).toUInt() == ownFolder)
                    { hostInFolder = true; break; }
            if (!hostInFolder)
                continue;
        }
        bool inside = false;     // never under itself
        for (QTreeWidgetItem *a = host; a != nullptr; a = a->parent())
            if (a == row) { inside = true; break; }
        if (inside)
            continue;
        up->removeChild(row);
        host->addChild(row);
        movedAny = true;
    }
    if (!movedAny)
        return;

    /* A row taken out and put back comes back closed: open every container
       again unless it was closed by hand. */
    for (QTreeWidgetItemIterator it(layerNode->treeWidget()); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        bool mine = false;
        for (QTreeWidgetItem *a = row; a != nullptr; a = a->parent())
            if (a == layerNode) { mine = true; break; }
        if (!mine || row->childCount() == 0)
            continue;
        const int type = row->data(0, NodeTypeRole).toInt();
        if (type == NodeItem)
            row->setExpanded(!m_collapsedKeys.contains(QStringLiteral("item:%1:%2")
                                                       .arg(row->data(0, NodeKindRole).toString())
                                                       .arg(row->data(0, NodeIdRole).toUInt())));
        else if (type == NodeGroup)
            row->setExpanded(!wasNodeCollapsed(NodeGroup, row->data(0, NodeIdRole).toUInt()));
        else if (type == NodeFixtureGroup)
            row->setExpanded(m_collapsedKeys.contains(QString("open:%1:%2").arg(type)
                                                      .arg(row->data(0, NodeIdRole).toUInt())));
    }
}

void MonitorLayersPanel::addFolder(quint32 layerId, quint32 parentGroupId)
{
    if (!m_editable || !m_props->hasLayer(layerId))
        return;
    const quint32 gid = m_props->nextGroupId();
    m_view->withRigUndo([&]() { m_props->createGroup(gid, tr("New Stage Group"), layerId, parentGroupId); });
    m_doc->setModified();
    reload();
    editGroupName(gid);
}

MonitorLayersPanel::~MonitorLayersPanel()
{
    /* A name still being typed is committed as the list closes, which would
       call back into a panel that is already half gone. */
    if (m_tree != nullptr)
        disconnect(m_tree, nullptr, this, nullptr);
}

void MonitorLayersPanel::editGroupName(quint32 gid)
{
    // Its name, ready to type.
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        if (row->data(0, NodeTypeRole).toInt() != NodeGroup || row->data(0, NodeIdRole).toUInt() != gid)
            continue;
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        m_tree->setCurrentItem(row);
        m_tree->scrollToItem(row);
        m_tree->editItem(row, 0);
        break;
    }
}

void MonitorLayersPanel::reload()
{
    if (m_props == nullptr)
        return;

    // Never rebuild the tree while a drag is in flight — Qt's nested drag loop
    // still references the rows we'd delete. The dragFinished handler reloads
    // once the drag has fully unwound.
    if (m_suppressReload)
        return;

    /* Nor while a name is being typed in: clearing the tree closes the editor
       mid-rebuild and the new name is thrown away. Enter commits a beat later
       (the delegate's commit is queued), so a reload already queued -- a
       fixture renamed a moment before -- landed first and the rename was lost.
       Once the editor closes, reload. */
    if (m_tree->isEditing())
    {
        m_reloadAfterEdit = true;
        return;
    }

    m_orderBtn->setVisible(!m_props->listOrderDraws());
    m_orderBtn->setEnabled(m_editable);
    if (m_hint->text() == m_hintIdle)
        m_hint->setText(hintText());
    m_hintIdle = hintText();

    m_groupsOf = GroupMembership(m_doc);

    // Preserve the scroll position: without this, setCurrentItem(active) below
    // scrolls the tree back to the active layer after every reload — so moving
    // an item to a lower layer made that layer scroll out of view ("disappear").
    const int scroll = m_tree->verticalScrollBar()->value();

    // Capture which layer/group nodes are currently collapsed BEFORE clear()
    // discards them, so the rebuild below can restore that instead of
    // hard-expanding everything -- reload() runs on ~20 different triggers
    // (toggling a layer's visibility/lock, renaming, drag-drop, add/remove
    // layer, ...), every one of which used to silently reopen every folder
    // the user had closed.
    m_collapsedKeys.clear();
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        collectCollapsedNodes(m_tree->topLevelItem(i), m_collapsedKeys);
    if (m_dragged)
        m_collapsedKeys = m_dragKeys;       // as they were when the drag began
    m_dragged = false;

    m_reloading = true;
    m_tree->clear();
    m_listedFixtureGroups.clear();

    const QList<ItemDesc> items = gatherItems();
    const quint32 activeId = m_props->activeLayerId();
    const bool plotLocked = m_view != nullptr && m_view->layoutLocked();
    QTreeWidgetItem *activeNode = nullptr;
    QHash<quint32, QTreeWidgetItem *> layerNodes;

    foreach (const MonitorProperties::MonitorLayer &lyr, m_props->layers())
    {
        QTreeWidgetItem *layerNode = new QTreeWidgetItem(m_tree);
        layerNode->setText(0, lyr.name);
        layerNode->setData(0, NodeTypeRole, int(NodeLayer));
        layerNode->setData(0, NodeIdRole, lyr.id);
        layerNode->setSizeHint(0, QSize(0, 24));
        if (m_editable)
            layerNode->setFlags(layerNode->flags() | Qt::ItemIsEditable);
        else
            layerNode->setFlags(layerNode->flags() & ~Qt::ItemIsEditable);
        if (lyr.id == activeId)
        {
            QFont bf = layerNode->font(0);
            bf.setBold(true);
            layerNode->setFont(0, bf);
        }

        // Column 1: compact eye + lock toggles.
        QWidget *row = new QWidget(m_tree);
        QHBoxLayout *h = new QHBoxLayout(row);
        h->setContentsMargins(2, 1, 2, 1);
        h->setSpacing(3);

        // Emoji ignore CSS colour, so signal on/off with a state-coded
        // BACKGROUND (green = visible, red = hidden; amber = locked, grey =
        // unlocked) plus a bold glyph — clearly distinct at a glance.
        auto styleToggle = [](QToolButton *b, bool on, const QString &glyph,
                              const char *onBg, const char *offBg) {
            b->setText(glyph);
            QFont f = b->font(); f.setBold(true); b->setFont(f);
            b->setStyleSheet(QString(
                "QToolButton{border:none;border-radius:4px;background:%1;}"
                "QToolButton:hover{border:1px solid rgba(255,255,255,0.4);}"
                "QToolButton:disabled{background:rgba(90,90,94,0.25);}")
                .arg(QLatin1String(on ? onBg : offBg)));
        };

        QToolButton *eye = new QToolButton(row);
        eye->setObjectName(QStringLiteral("layerEye"));
        eye->setCheckable(true);
        eye->setChecked(lyr.visible);
        eye->setToolTip(lyr.visible ? tr("Visible — click to hide")
                                    : tr("Hidden — click to show"));
        /* Showing, hiding and labels are how you LOOK at the rig, wanted in
           a show as much as while building it: any mode. Locking -- and
           everything that changes the rig -- stays Design only. */
        eye->setFixedSize(20, 20);
        styleToggle(eye, lyr.visible, lyr.visible ? kEyeShown : kEyeHidden,
                    "rgb(42,120,60)", "rgb(120,46,46)");
        h->addWidget(eye);

        QToolButton *lbl = new QToolButton(row);
        lbl->setCheckable(true);
        lbl->setChecked(lyr.labels);
        lbl->setToolTip(lyr.labels ? tr("Labels shown — click to hide")
                                   : tr("Labels hidden — click to show"));
        lbl->setFixedSize(20, 20);
        // "A" = labels on (blue), dimmed when off.
        styleToggle(lbl, lyr.labels, QStringLiteral("A"),
                    "rgb(50,96,150)", "rgb(64,64,68)");
        h->addWidget(lbl);

        QToolButton *lock = new QToolButton(row);
        lock->setObjectName(QStringLiteral("layerLock"));
        lock->setCheckable(true);
        lock->setChecked(lyr.locked);
        lock->setToolTip(lyr.locked ? tr("Locked — click to unlock everything on it")
                                    : tr("Unlocked — click to lock"));
        lock->setEnabled(m_editable);
        lock->setFixedSize(20, 20);
        styleToggle(lock, lyr.locked, QString(), "rgb(168,120,30)", "rgb(64,64,68)");
        setPadlock(lock, lyr.locked);
        lock->setProperty("lockHold", lyr.locked ? QStringLiteral("own") : QString());
        lock->setProperty("ownLocked", lyr.locked);
        /* The plot's lock over this one: held from above, its own switch
           kept under it and still working. */
        if (plotLocked)
            styleHeldLock(lock, lyr.locked, lyr.locked
                ? tr("Locked by the plot, and locked on its own.\n"
                     "Unlocking the plot leaves this layer locked. Click to unlock it on its own.")
                : tr("Locked by the plot — this layer's own lock is off.\n"
                     "Unlocking the plot frees it again. Click to lock it on its own as well."));
        h->addWidget(lock);
        row->setLayout(h);
        m_tree->padRowWidget(row);
        m_tree->setItemWidget(layerNode, 1, row);

        const quint32 lid = lyr.id;
        connect(eye, &QToolButton::toggled, this, [this, lid](bool on) {
            if (m_reloading) return;
            toggleVisible(lid, on);
        });
        connect(lbl, &QToolButton::toggled, this, [this, lid](bool on) {
            if (m_reloading) return;
            m_props->setLayerLabels(lid, on);
            if (m_view) m_view->refreshFixtureLabels();
            m_doc->setModified();
            reload();
        });
        connect(lock, &QToolButton::toggled, this, [this, lid](bool on) {
            if (m_reloading) return;
            toggleLocked(lid, on);
        });

        foreach (const MonitorProperties::MonitorGroup &grp, m_props->groups())
            if (grp.parentGroupId == 0 && grp.layerId == lyr.id)
                buildGroupNode(layerNode, grp.id, items);

        // Loose (un-foldered) objects on this layer.
        QHash<quint32, ItemDesc> looseFixDesc;
        QList<QTreeWidgetItem *> looseRows;     // in the order they are listed
        foreach (const ItemDesc &d, items)
            if (d.groupId == 0 && d.layerId == lyr.id)
            {
                addItemLeaf(layerNode, d);
                looseRows << layerNode->child(layerNode->childCount() - 1);
                if (d.kind == QStringLiteral("fixture"))
                    looseFixDesc.insert(d.id, d);
            }
        // What is hung on what, within this layer.
        nestByMounts(layerNode);

        /* Then any Fixture Group local to the loose fixtures where they now
           hang -- so a group made from loose fixtures (e.g. UST-1..8) is
           visible, under the bar when it is all on one bar. It was worked
           out before the nesting, over every loose fixture on the layer: a
           group spanning the bars of T-1 to T-4 took T1-S1 and T1-S2 out
           of reach of their bar, and they were listed in the group at the
           top of the layer, never under T-1 > Bar 1. A group across bars
           is still listed, under its layer, by the pass after this loop. */
        {
            const QSet<QTreeWidgetItem *> isLoose(looseRows.begin(), looseRows.end());
            QHash<QTreeWidgetItem *, QSet<quint32> > byHost;
            foreach (QTreeWidgetItem *row, looseRows)
            {
                if (row->data(0, NodeKindRole).toString() != QStringLiteral("fixture"))
                    continue;
                const quint32 fid = row->data(0, NodeIdRole).toUInt();
                byHost[row->parent()].insert(fid);
            }
            QHash<quint32, QList<QTreeWidgetItem *> > looseFGNode;
            for (auto it = byHost.begin(); it != byHost.end(); ++it)
            {
                QTreeWidgetItem *host = it.key();
                // The groups go above the loose rows there, as they did.
                int at = host->childCount();
                for (int c = 0; c < host->childCount(); c++)
                    if (isLoose.contains(host->child(c))) { at = c; break; }
                const int before = host->childCount();
                addLocalFixtureGroups(host, it.value(), looseFGNode);
                QList<QTreeWidgetItem *> made;
                while (host->childCount() > before)
                    made << host->takeChild(before);
                for (int k = 0; k < made.size(); k++)
                    host->insertChild(at + k, made.at(k));
            }
            foreach (QTreeWidgetItem *leaf, looseRows)
            {
                if (leaf->data(0, NodeKindRole).toString() != QStringLiteral("fixture"))
                    continue;
                const quint32 fid = leaf->data(0, NodeIdRole).toUInt();
                const QList<QTreeWidgetItem *> fgNodes = looseFGNode.value(fid);
                if (fgNodes.isEmpty())
                    continue;
                leaf->parent()->removeChild(leaf);
                fgNodes.first()->addChild(leaf);
                for (int k = 1; k < fgNodes.size(); k++)
                    addItemLeaf(fgNodes.at(k), looseFixDesc.value(fid));
            }
        }
        /* A row taken out and put back loses its full-width name (the view
           keeps that by position): "Lantern A" under its hanger was cut to
           "Lanter" at the eye/lock column. Every row in the layer that has
           no eye/lock of its own spans again. */
        for (QTreeWidgetItemIterator it(layerNode); *it != nullptr; ++it)
        {
            QTreeWidgetItem *row = *it;
            if (row == layerNode)
                continue;
            bool mine = false;
            for (QTreeWidgetItem *a = row->parent(); a != nullptr; a = a->parent())
                if (a == layerNode) { mine = true; break; }
            if (!mine)
                break;      // past this layer's rows
            if (m_tree->itemWidget(row, 1) == nullptr)
                row->setFirstColumnSpanned(true);
        }
        layerNodes.insert(lyr.id, layerNode);

        layerNode->setExpanded(!wasNodeCollapsed(NodeLayer, lyr.id));
        if (lyr.id == activeId)
            activeNode = layerNode;
    }

    /* Fixture Groups local to no one structure -- a group made across T-1 to
       T-4 -- were in no row at all. Under their layer when all their fixtures
       are on it, their fixtures listed under them as well as where they hang.
       One across layers is on no layer: the Inventory panel lists it (every
       group with a light on the plot that is not in m_listedFixtureGroups),
       beside the fixtures waiting to be placed, so this list is what is on
       the plot, layer by layer, and nothing else. */
    {
        QHash<quint32, ItemDesc> fixtureDesc;
        foreach (const ItemDesc &d, items)
            if (d.kind == QStringLiteral("fixture"))
                fixtureDesc.insert(d.id, d);
        foreach (FixtureGroup *fg, m_doc->fixtureGroups())
        {
            if (fg == nullptr || m_listedFixtureGroups.contains(fg->id()))
                continue;
            QList<ItemDesc> members;
            QSet<quint32> layers;
            foreach (quint32 fid, fg->fixtureList())
                if (fixtureDesc.contains(fid))
                {
                    members << fixtureDesc.value(fid);
                    layers.insert(fixtureDesc.value(fid).layerId);
                }
            QTreeWidgetItem *host = (layers.size() == 1) ? layerNodes.value(*layers.constBegin()) : nullptr;
            if (host == nullptr)
                continue;           // nothing of it on the plot, or across layers
            QTreeWidgetItem *fgNode = addFixtureGroupNode(host, fg);
            foreach (const ItemDesc &d, members)
                addItemLeaf(fgNode, d);
        }
    }

    if (activeNode != nullptr)
        m_tree->setCurrentItem(activeNode);

    // Reopen the fixture groups that were open (see collectCollapsedNodes()).
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        const int type = (*it)->data(0, NodeTypeRole).toInt();
        if (type == NodeFixtureGroup
            && m_collapsedKeys.contains(QString("open:%1:%2").arg(type)
                                            .arg((*it)->data(0, NodeIdRole).toUInt())))
            (*it)->setExpanded(true);
    }

    sortByDrawOrder();

    /* What is selected on the plot is selected here again after the rebuild.
       It opens nothing: with a light selected, a click on a layer's padlock
       or a drop opened everything just closed ("as soon as I unlock stage ..
       the tree opened up .. again"). */
    if (m_view != nullptr)
        followMapSelection(m_view->selectedMapObjects());

    // Restore the scroll position (overriding the scrollTo that setCurrentItem
    // just did), so a reload doesn't jump the view around.
    m_tree->verticalScrollBar()->setValue(scroll);

    /* What holds each object still, in its tooltip. Still under
       m_reloading: each setData() emits itemChanged, and outside the guard
       slotItemChanged() takes it for a rename -- which renamed the fixture,
       reloaded, and did it again for ever. */
    annotateHolds();

    m_reloading = false;

    // A drop asked us to keep its destination layer visible — do it now that the
    // tree is rebuilt (this deliberately overrides the scroll restore above).
    if (m_focusLayerAfterReload >= 0)
    {
        selectLayerNode(quint32(m_focusLayerAfterReload));
        m_focusLayerAfterReload = -1;
    }

    updateButtons();

    // Re-apply the search and "Selected only" to the freshly-rebuilt rows.
    applyFilters();
    emit reloaded();
}

bool MonitorLayersPanel::eventFilter(QObject *obj, QEvent *event)
{
    /* A double-click's first click leaves only its own row selected; what
       was selected before it is what the double-click means to edit. */
    if (obj == m_tree->viewport() && event->type() == QEvent::MouseButtonPress)
        m_pressSelection = selectedObjects();
    if (obj == m_tree && event->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        /* Enter starts a rename -- not the one that ENDS a rename: the
           editor's Return comes on up to the tree, and the edit it is
           committing must be left to finish. */
        if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) && !m_tree->isEditing())
        {
            beginRenameCurrent();
            return true;
        }
    }
    // Drops are handled by LayersTreeWidget::dropEvent → itemsDropped → handleTreeDrop.
    return QWidget::eventFilter(obj, event);
}

QTreeWidgetItem *LayersTreeWidget::betweenRows(QTreeWidgetItem *at, bool above, bool below) const
{
    if (at == nullptr || at->parent() == nullptr)
        return at;
    /* A thing's row: what it is listed in, or a light dropped beside a truss
       would be hung on it. */
    if (at->data(0, NodeTypeRole).toInt() == MonitorLayersPanel::NodeItem
        && at->parent()->data(0, NodeTypeRole).toInt() >= 0
        && (above || (below && (!at->isExpanded() || at->childCount() == 0))))
        return at->parent();
    /* A line beside a closed fixture group is between the two rows, not the
       group: it took the light in ("goes into the group even when the line is
       between the group and tw1"). */
    const int type = at->data(0, NodeTypeRole).toInt();
    if (type != MonitorLayersPanel::NodeGroup && type != MonitorLayersPanel::NodeFixtureGroup)
        return at;
    // Below an open group is above its first row: inside it.
    const bool beside = above || (below && (!at->isExpanded() || at->childCount() == 0));
    return beside ? at->parent() : at;
}

void LayersTreeWidget::rememberDropLine(QTreeWidgetItem *at, bool above, bool below)
{
    m_dropLine = Beside();
    if (at == nullptr || !(above || below))
        return;
    // Below an open row is above the first one in it.
    if (below && at->isExpanded() && at->childCount() > 0)
    {
        m_dropLine.row = at->child(0);
        m_dropLine.below = false;
        return;
    }
    m_dropLine.row = at;
    m_dropLine.below = below;
}

bool MonitorLayersPanel::handleTreeDrop(const QList<QTreeWidgetItem *> &dragged,
                                        QTreeWidgetItem *target)
{
    if (!m_editable || dragged.isEmpty() || m_view == nullptr)
        return false;

    // Dropping fixtures ONTO a Fixture Group node adds them to that lighting group
    // (the direct way to put US #1/#2 back into "US1").
    {
        QTreeWidgetItem *fgTarget = target;
        while (fgTarget != nullptr && fgTarget->data(0, NodeTypeRole).toInt() != NodeFixtureGroup)
            fgTarget = fgTarget->parent();
        if (fgTarget != nullptr)
        {
            const quint32 fgId = fgTarget->data(0, NodeIdRole).toUInt();
            QList<quint32> fids;
            foreach (QTreeWidgetItem *d, dragged)
                if (d->data(0, NodeTypeRole).toInt() == NodeItem
                    && d->data(0, NodeKindRole).toString() == QStringLiteral("fixture"))
                    fids << d->data(0, NodeIdRole).toUInt();
            if (fids.isEmpty())
            {
                const FixtureGroup *fg = m_doc->fixtureGroup(fgId);
                sayAtDrop(tr("“%1” is a Fixture Group: only lights can be dropped into it, so nothing moved. "
                                  "To keep groups together, drop them on a Stage Group.")
                                   .arg(fg != nullptr ? fg->name() : QString()));
                return false;
            }
            FixtureGroup *fg = m_doc->fixtureGroup(fgId);
            if (fg == nullptr)
                return false;
            const GroupEdits::Adding adding(m_doc, fgId);
            foreach (quint32 fid, fids)
                fg->assignFixture(fid);
            m_doc->setModified();
            adding.said();
            return true;
        }
    }

    // Resolve the drop CONTAINER (a group, or a bare layer).
    bool intoGroup = false;
    quint32 containerId = 0;
    quint32 containerLayer = m_props->activeLayerId();
    if (target != nullptr)
    {
        const int t = target->data(0, NodeTypeRole).toInt();
        if (t == NodeGroup)
        {
            intoGroup = true;
            containerId = target->data(0, NodeIdRole).toUInt();
            containerLayer = m_props->group(containerId).layerId;
        }
        else if (t == NodeLayer)
        {
            containerLayer = target->data(0, NodeIdRole).toUInt();
        }
        else // NodeItem — drop into its container
        {
            QTreeWidgetItem *p = target->parent();
            if (p != nullptr && p->data(0, NodeTypeRole).toInt() == NodeGroup)
            {
                intoGroup = true;
                containerId = p->data(0, NodeIdRole).toUInt();
                containerLayer = m_props->group(containerId).layerId;
            }
            else
            {
                QTreeWidgetItem *up = target;
                while (up != nullptr && up->data(0, NodeTypeRole).toInt() != NodeLayer)
                    up = up->parent();
                if (up != nullptr)
                    containerLayer = up->data(0, NodeIdRole).toUInt();
            }
        }
    }

    // A bare (not-yet-grouped) truss/pipe/tower ITEM is also a valid attach
    // target directly -- the group-anchor check below only ever fires once a
    // truss already HAS an anchored group (i.e. already has a fixture on it,
    // see ensureTrussGroup()), so a fresh structural feature with nothing on
    // it yet needed this too: dropping a fixture on it did nothing but move
    // it to that layer, not attach it, until this was added.
    QString directAttachKind;
    quint32 directAttachId = 0;
    auto mountKind = [](const QString &k) {
        return k == QStringLiteral("truss") || k == QStringLiteral("pipe")
            || k == QStringLiteral("tower") || k == QStringLiteral("hanger");
    };
    if (target != nullptr && target->data(0, NodeTypeRole).toInt() == NodeItem)
    {
        const QString k = target->data(0, NodeKindRole).toString();
        QTreeWidgetItem *up = target->parent();
        if (mountKind(k))
        {
            directAttachKind = k;
            directAttachId = target->data(0, NodeIdRole).toUInt();
        }
        /* Onto a row hung on a bar, hanger, tower or boom shown as its own
           row: onto that mount, as dropping in a truss's folder is onto
           the truss. */
        else if (up != nullptr && up->data(0, NodeTypeRole).toInt() == NodeItem
                 && mountKind(up->data(0, NodeKindRole).toString()))
        {
            directAttachKind = up->data(0, NodeKindRole).toString();
            directAttachId = up->data(0, NodeIdRole).toUInt();
        }
    }

    // A drop that can't land says so (never a silent no-op).
    if (intoGroup && !m_props->hasGroup(containerId))
    {
        sayAtDrop(tr("That group is gone, so nothing moved. The list is being redrawn: "
                          "drop on the layer or group again."));
        return false;
    }
    /* Locked is "can't move". Filing what is already on the layer into one of
       its groups moves nothing ("if I drag F1-Leds on to F1 .. it doesn't do
       anything"): only something from another layer, or a mount, is held. */
    auto onlyFiled = [&]() {
        const QString anchor = intoGroup ? m_props->group(containerId).anchorKind : QString();
        if (!directAttachKind.isEmpty() || !anchor.isEmpty())
            return false;
        foreach (QTreeWidgetItem *d, dragged)
        {
            const int type = d->data(0, NodeTypeRole).toInt();
            const quint32 id = d->data(0, NodeIdRole).toUInt();
            if (type == NodeGroup && m_props->group(id).layerId != containerLayer)
                return false;
            if (type == NodeFixtureGroup)
            {
                for (const QPair<QString, quint32> &m : fixtureGroupMembers(id))
                    if (m_props->fixtureLayer(m.second) != containerLayer)
                        return false;
            }
            if (type == NodeItem && m_view->objectLayer(d->data(0, NodeKindRole).toString(), id) != containerLayer)
                return false;
        }
        return true;
    };
    if (m_props->hasLayer(containerLayer) && m_props->layer(containerLayer).locked && !onlyFiled())
    {
        sayAtDrop(tr("Layer \u201c%1\u201d is locked, so nothing moved. Unlock it in Layers first.")
                           .arg(m_props->layer(containerLayer).name));
        return false;
    }

    // Split the drag into item leaves and group nodes.
    QList<QPair<QString, quint32> > leaves;
    QList<quint32> groups;
    foreach (QTreeWidgetItem *d, dragged)
    {
        const int type = d->data(0, NodeTypeRole).toInt();
        if (type == NodeItem)
            leaves << qMakePair(d->data(0, NodeKindRole).toString(), d->data(0, NodeIdRole).toUInt());
        else if (type == NodeGroup)
            groups << d->data(0, NodeIdRole).toUInt();
        else if (type == NodeFixtureGroup)
        {
            // A fixture group goes where it is dropped as its fixtures do.
            for (const QPair<QString, quint32> &m : fixtureGroupMembers(d->data(0, NodeIdRole).toUInt()))
                if (!leaves.contains(m))
                    leaves << m;
        }
        // dragged layer nodes are ignored (use the up/down buttons to reorder)
    }
    foreach (quint32 g, groups)
    {
        if (!intoGroup || g == containerId || !m_props->groupIsIn(containerId, g))
            continue;
        sayAtDrop(tr("“%1” is inside “%2”, so nothing moved.")
                           .arg(m_props->group(containerId).name, m_props->group(g).name));
        return false;
    }

    // Dropping fixture(s) directly onto a truss/pipe/tower ITEM, or onto a
    // truss-, tower- or pipe-anchored GROUP (an already-populated one),
    // attaches them -- explicit attach, since 2D drop-to-bind was removed.
    // A riser's group is mounted through the Face Editor; the direct-item
    // path above covers a not-yet-grouped structure. Non-fixture leaves
    // just reparent as usual.
    const MonitorProperties::MonitorGroup g =
        intoGroup ? m_props->group(containerId) : MonitorProperties::MonitorGroup();
    QString attachKind = directAttachKind;
    quint32 attachId = directAttachId;
    if (attachKind.isEmpty() && intoGroup && g.anchorId != 0
        && (g.anchorKind == QStringLiteral("truss") || g.anchorKind == QStringLiteral("tower")
            || g.anchorKind == QStringLiteral("pipe")))
    {
        attachKind = g.anchorKind;
        attachId = g.anchorId;
    }

    // Asked before anything changes, the fixture groups below included.
    if (!attachKind.isEmpty())
    {
        QList<quint32> lights;
        for (const QPair<QString, quint32> &lf : leaves)
            if (lf.first == QStringLiteral("fixture"))
                lights << lf.second;
        if (!lights.isEmpty() && !m_view->confirmMountMove(lights, attachKind, attachId))
            return false;
    }

    /* A light dragged out of a fixture group's row comes out of that group:
       it stayed in it, wherever it was put. Only the one it was dragged from,
       as a light can be in several; and all of a group's lights together are
       the group being moved. */
    QHash<quint32, QList<quint32> > takenOut;
    foreach (QTreeWidgetItem *d, dragged)
    {
        const QTreeWidgetItem *up = d->parent();
        if (d->data(0, NodeTypeRole).toInt() == NodeItem && up != nullptr && !up->isSelected()
            && up->data(0, NodeTypeRole).toInt() == NodeFixtureGroup)
            takenOut[up->data(0, NodeIdRole).toUInt()] << d->data(0, NodeIdRole).toUInt();
    }
    QStringList out;
    for (auto it = takenOut.constBegin(); it != takenOut.constEnd(); ++it)
    {
        FixtureGroup *fg = m_doc->fixtureGroup(it.key());
        if (fg == nullptr || it.value().size() >= fixtureGroupMembers(it.key()).size())
            continue;
        // Asks first when cues use the group, naming them.
        if (!ContextMenus::removeFromFixtureGroup(m_doc, fg, it.value(), this))
            return false;
        m_doc->setModified();
        const Fixture *one = m_doc->fixture(it.value().first());
        out << (it.value().size() == 1 && one != nullptr
                    ? tr("“%1” is no longer in “%2”. Drop it on that group to put it back.").arg(one->name(), fg->name())
                    : tr("%1 lights are no longer in “%2”. Drop them on that group to put them back.")
                          .arg(it.value().size()).arg(fg->name()));
    }
    if (!out.isEmpty())
        sayAtDrop(out.join(QLatin1Char(' ')));

    if (!leaves.isEmpty())
    {
        if (!attachKind.isEmpty())
        {
            RigStep step(m_view);       // however many lights, one undo step
            QList<QPair<QString, quint32> > nonFixtures;
            for (const QPair<QString, quint32> &lf : leaves)
            {
                if (lf.first != QStringLiteral("fixture"))
                { nonFixtures << lf; continue; }
                if (attachKind == QStringLiteral("truss"))
                    m_view->attachFixtureToTruss(lf.second, attachId);
                else if (attachKind == QStringLiteral("pipe"))
                    m_view->attachFixtureToPipe(lf.second, attachId);
                else if (attachKind == QStringLiteral("tower"))
                    m_view->attachFixtureToTower(lf.second, attachId);
                else if (attachKind == QStringLiteral("hanger"))
                    m_view->attachFixtureToHanger(lf.second, attachId);
            }
            if (!nonFixtures.isEmpty())
            {
                if (intoGroup) m_view->reparentToGroup(nonFixtures, containerId);
                else           m_view->reparentToLayer(nonFixtures, containerLayer);
            }
        }
        else
        {
            m_view->withRigUndo([&]() {
                if (intoGroup) m_view->reparentToGroup(leaves, containerId);
                else           m_view->reparentToLayer(leaves, containerLayer);
            });
        }
    }
    if (!groups.isEmpty())
        m_view->withRigUndo([&]() {
            foreach (quint32 g, groups)
            {
                if (intoGroup) m_view->reparentGroupToGroup(g, containerId);
                else           m_view->reparentGroupToLayer(g, containerLayer);
            }
        });

    // Keep the destination layer in view once the (queued) reload runs.
    m_focusLayerAfterReload = int(containerLayer);

    // NOTE: no synchronous reload() here — that would delete the tree rows Qt's
    // drag machinery is still using (use-after-free / crash). The reparent calls
    // emit mapStructureChanged, which is wired as a QUEUED reload that runs once
    // this drop event has fully unwound.
    return true;
}

void MonitorLayersPanel::handleFixtureDrop(const QList<quint32> &fixtureIds, QTreeWidgetItem *target)
{
    if (!m_editable || fixtureIds.isEmpty())
        return;
    /* Fixtures from the Inventory: a group's lights go where their own rows
       would. One still waiting has no place to give it a layer. */
    const QList<quint32> placed = m_props->fixtureItemsID();
    QList<QTreeWidgetItem *> rows;
    foreach (quint32 fid, fixtureIds)
    {
        if (!placed.contains(fid))
            continue;
        QTreeWidgetItem *row = new QTreeWidgetItem;
        row->setData(0, NodeTypeRole, int(NodeItem));
        row->setData(0, NodeKindRole, QStringLiteral("fixture"));
        row->setData(0, NodeIdRole, fid);
        rows << row;
    }
    if (rows.isEmpty())
    {
        sayAtDrop(tr("Not on the plot yet, so it has no layer. Drag it onto the plot itself."));
        return;
    }
    slotDropped(rows, target);
    qDeleteAll(rows);
}

void MonitorLayersPanel::setInventoryMatches(const QStringList &names)
{
    if (names.isEmpty())
    {
        m_elsewhere->hide();
        m_elsewhere->clear();
        return;
    }
    const QString what = names.size() <= 3 ? names.join(QStringLiteral(", ")).toHtmlEscaped()
                                           : tr("%1 matches").arg(names.size());
    m_elsewhere->setText(tr("In the Inventory: %1 \u00b7 <a href=\"show\">Show</a>").arg(what));
    m_elsewhere->show();
}

QString MonitorLayersPanel::searchText() const
{
    return m_search->text().trimmed();
}

QList<quint32> MonitorLayersPanel::selectedFixtureIds() const
{
    QList<quint32> ids;
    for (const QPair<QString, quint32> &o : selectedObjects())
        if (o.first == QLatin1String("fixture"))
            ids << o.second;
    return ids;
}

void MonitorLayersPanel::sayAtDrop(const QString &text)
{
    /* Where it was dropped -- once the drag has ended, or it is put away with
       it -- and in the line under the tree, bold for a few seconds. */
    const QPoint at = QCursor::pos();
    QTimer::singleShot(0, m_tree, [this, text, at]() {
        QToolTip::showText(at, text, m_tree->viewport(), QRect(), 8000);
    });
    if (m_hint == nullptr)
        return;
    m_hint->setEnabled(true);
    QFont f = m_hint->font();
    f.setBold(true);
    m_hint->setFont(f);
    m_hint->setText(text);
    QTimer::singleShot(8000, m_hint, [this, text]() {
        if (m_hint == nullptr || m_hint->text() != text)
            return;
        QFont g = m_hint->font();
        g.setBold(false);
        m_hint->setFont(g);
        m_hint->setEnabled(false);
        m_hint->setText(m_hintIdle);
    });
}

void MonitorLayersPanel::beginRenameCurrent()
{
    if (!m_editable)
        return;
    QTreeWidgetItem *it = m_tree->currentItem();
    if (it == nullptr)
        return;
    // Layers, groups and item leaves are all renamable inline.
    m_tree->editItem(it, 0);
}

void MonitorLayersPanel::slotItemDoubleClicked(QTreeWidgetItem *item, int)
{
    if (item == nullptr)
        return;
    const int type = item->data(0, NodeTypeRole).toInt();
    if (type == NodeFixtureGroup)
    {
        // Open the head-layout mapping editor (host wires this to the same dialog
        // the Programming tab uses).
        emit editFixtureGroupRequested(item->data(0, NodeIdRole).toUInt());
    }
    else if (type == NodeItem)
    {
        // Open the item's editor on the canvas: for every fixture selected
        // when this one was among them.
        const QPair<QString, quint32> me(item->data(0, NodeKindRole).toString(),
                                         item->data(0, NodeIdRole).toUInt());
        if (m_view && me.first == QLatin1String("fixture") && m_pressSelection.size() > 1
                && m_pressSelection.contains(me))
        {
            m_view->selectMapItems(m_pressSelection);
            emit m_view->fixtureDoubleClicked(me.second);
        }
        else if (m_view)
            m_view->requestEditItem(me.first, me.second);
    }
    else if (type == NodeGroup && m_view)
    {
        /* Same rule as the right-click menu, and it has to be the same or the
           two gestures disagree: an auto-group for a truss or riser has no
           studio frame, so the Fixture Studio has nothing in it to change.
           Double-click goes to the STRUCTURE it stands for -- which is what a
           row wearing a truss glyph and reading "on truss" promises.

           Only the menu was gated at first, and double-click is the gesture
           people actually use: "whyyyyy when I click on T-1 .. which has a
           truss glyph .. am I NOT getting the truss editor". */
        const quint32 gid = item->data(0, NodeIdRole).toUInt();
        const MonitorProperties::MonitorGroup g = m_props->group(gid);

        /* An ANCHORED row is the structure. It takes the structure's name, wears
           its glyph and reads "on truss" / "on riser", so activating it has to
           open the structure -- whatever else the group happens to carry.
           hasFrame is NOT the test: an auto-group may well have a frame (T-1 and
           T-2 in stage-structures-demo do), and gating on it sent exactly the
           rows that look most like a truss to the Fixture Studio instead. The
           frame, where there is one, is reachable from the right-click menu as
           "Fixture layout...". */
        if (!g.anchorKind.isEmpty())
        {
            m_view->requestEditItem(g.anchorKind, g.anchorId);
            return;
        }
        // Unanchored: a frame, or a plain folder promoted in place.
        m_view->openStudioGroupForGroup(gid);
        reload();
    }
    else if (m_editable)
    {
        // Layer: double-click starts inline rename.
        m_tree->editItem(item, 0);
    }
}

void MonitorLayersPanel::slotItemChanged(QTreeWidgetItem *item, int column)
{
    if (m_reloading || item == nullptr || column != 0)
        return;
    const int type = item->data(0, NodeTypeRole).toInt();
    const quint32 id = item->data(0, NodeIdRole).toUInt();
    /* Strip the badges before they are baked into the name -- an edit that
       kept them, or one made before the editor started from the bare name. */
    const QString name = bareNodeName(item->text(0), item->data(0, NodeBadgeRole).toString());
    if (name.isEmpty())
        return;

    // One undo step, as every other change to the plot is.
    auto undoably = [this](const std::function<void()> &change) {
        if (m_view != nullptr)
            m_view->withRigUndo(change);
        else
            change();
    };
    if (type == NodeLayer)
    {
        undoably([&]() { m_props->setLayerName(id, name); });
    }
    else if (type == NodeGroup)
    {
        undoably([&]() {
            m_props->setGroupName(id, name);
            // An anchored group shows the anchor item's name — rename it too.
            const MonitorProperties::MonitorGroup g = m_props->group(id);
            if (!g.anchorKind.isEmpty())
                renameMapItem(g.anchorKind, g.anchorId, name);
        });
    }
    else if (type == NodeFixtureGroup)
    {
        FixtureGroup *fg = m_doc->fixtureGroup(id);
        if (fg == nullptr || fg->name() == name)
            return;
        const QString before = fg->name();
        fg->setName(name);
        FixtureManager::recordGroupRename(m_doc, id, before);
        /* It is listed under every structure holding its fixtures: every row
           shows the new name. Not now -- the edited row is still in use. */
        if (!m_reloadQueued)
        {
            m_reloadQueued = true;
            QTimer::singleShot(0, this, [this]() {
                m_reloadQueued = false;
                reload();
            });
        }
    }
    else // NodeItem — rename the underlying map item
    {
        /* Refused (another fixture has that name): the row goes back to the
           name it has. Not now -- the edited row is still in use. */
        bool renamed = false;
        undoably([&]() { renamed = renameMapItem(item->data(0, NodeKindRole).toString(), id, name); });
        if (!renamed)
        {
            if (!m_reloadQueued)
            {
                m_reloadQueued = true;
                QTimer::singleShot(0, this, [this]() {
                    m_reloadQueued = false;
                    reload();
                });
            }
            return;
        }
    }
    m_doc->setModified();
}

bool MonitorLayersPanel::kindLockable(const QString &kind) const
{
    return kind == QStringLiteral("truss") || kind == QStringLiteral("platform")
        || kind == QStringLiteral("image") || kind == QStringLiteral("power")
        || kind == QStringLiteral("network")
        || kind == QStringLiteral("pipe")  || kind == QStringLiteral("stand")
        || kind == QStringLiteral("tower") || kind == QStringLiteral("target")
        || kind == QStringLiteral("scenery");
}

bool MonitorLayersPanel::objectLocked(const QString &kind, quint32 id) const
{
    // An object is locked exactly when its layer is (MonitorGraphicsView).
    return m_view != nullptr && m_view->itemLocked(kind, id);
}

void MonitorLayersPanel::setObjectLocked(const QString &kind, quint32 id, bool locked)
{
    // Locks its whole layer: there is no per-object lock.
    if (m_view != nullptr)
        m_view->setItemLocked(kind, id, locked);
}

bool MonitorLayersPanel::renameMapItem(const QString &kind, quint32 id, const QString &name)
{
    return m_view == nullptr || m_view->renameItem(kind, id, name);
}

void MonitorLayersPanel::collectLeaves(QTreeWidgetItem *node,
                                       QList<QPair<QString, quint32> > &out) const
{
    for (int i = 0; i < node->childCount(); i++)
    {
        QTreeWidgetItem *c = node->child(i);
        const int type = c->data(0, NodeTypeRole).toInt();
        if (type == NodeItem)
            out << qMakePair(c->data(0, NodeKindRole).toString(), c->data(0, NodeIdRole).toUInt());
        else if (type == NodeGroup)
            collectLeaves(c, out);
    }
}

QList<QPair<QString, quint32> > MonitorLayersPanel::fixtureGroupMembers(quint32 fgId) const
{
    /* A fixture group is not a thing on the plot -- its FIXTURES are. So it
       moves to a layer, or anywhere else, as they do ("I can't move USTs
       fixture group to a different layer .. drag/drop or right click move to
       layer"); a row that stood for nothing left Move to Layer with nothing
       to move. Only the members that are on the plot: a layer is a plot
       thing. */
    QList<QPair<QString, quint32> > out;
    FixtureGroup *fg = m_doc->fixtureGroup(fgId);
    if (fg == nullptr)
        return out;
    const QList<quint32> onPlot = m_props->fixtureItemsID();
    foreach (quint32 fid, fg->fixtureList())
        if (onPlot.contains(fid))
            out << qMakePair(QStringLiteral("fixture"), fid);
    return out;
}

void MonitorLayersPanel::pickedGroupsAndFixtures(QList<quint32> *groups,
                                                 QList<quint32> *fixtures) const
{
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
    {
        const int type = it->data(0, NodeTypeRole).toInt();
        const quint32 id = it->data(0, NodeIdRole).toUInt();
        if (type == NodeFixtureGroup && !groups->contains(id))
            groups->append(id);
        else if (type == NodeItem && it->data(0, NodeKindRole).toString() == QLatin1String("fixture")
                 && !fixtures->contains(id))
            fixtures->append(id);
    }
}

QList<QPair<QString, quint32> > MonitorLayersPanel::selectedObjects() const
{
    QList<QPair<QString, quint32> > out;
    QSet<QString> seen;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
    {
        QList<QPair<QString, quint32> > add;
        const int type = it->data(0, NodeTypeRole).toInt();
        if (type == NodeItem)
            add << qMakePair(it->data(0, NodeKindRole).toString(), it->data(0, NodeIdRole).toUInt());
        else if (type == NodeGroup)
            collectLeaves(it, add);
        else if (type == NodeFixtureGroup)
            add << fixtureGroupMembers(it->data(0, NodeIdRole).toUInt());
        // layer nodes contribute nothing on their own
        for (const QPair<QString, quint32> &p : add)
        {
            const QString key = p.first + QLatin1Char(':') + QString::number(p.second);
            if (!seen.contains(key)) { seen.insert(key); out << p; }
        }
    }
    return out;
}

void MonitorLayersPanel::removeLeavesFromGroup(const QList<QPair<QString, quint32> > &targets)
{
    if (targets.isEmpty() || m_view == nullptr)
        return;
    m_view->withRigUndo([&]() { m_view->removeFromFolder(targets); });
    reload();
}

quint32 MonitorLayersPanel::currentLayerId() const
{
    QTreeWidgetItem *it = m_tree->currentItem();
    while (it != nullptr && it->data(0, NodeTypeRole).toInt() != NodeLayer)
        it = it->parent();
    if (it == nullptr)
        return MonitorProperties::defaultLayerId;
    return it->data(0, NodeIdRole).toUInt();
}

bool MonitorLayersPanel::currentIsLayer() const
{
    QTreeWidgetItem *it = m_tree->currentItem();
    return it != nullptr && it->data(0, NodeTypeRole).toInt() == NodeLayer;
}

void MonitorLayersPanel::updateButtons()
{
    const bool isLayer = currentIsLayer();
    const quint32 id = currentLayerId();
    const bool isDefault = (id == MonitorProperties::defaultLayerId);

    m_removeBtn->setEnabled(m_editable && isLayer && !isDefault);
    m_moveHereBtn->setEnabled(m_editable && isLayer && m_view != nullptr && m_view->hasSelection());

    int row = -1, count = 0;
    if (isLayer)
    {
        row = m_tree->indexOfTopLevelItem(m_tree->currentItem());
        count = m_tree->topLevelItemCount();
    }
    m_upBtn->setEnabled(m_editable && row > 0);
    m_downBtn->setEnabled(m_editable && row >= 0 && row < count - 1);
    m_addBtn->setEnabled(m_editable);
}

void MonitorLayersPanel::slotItemClicked(QTreeWidgetItem *item, int)
{
    if (m_reloading || item == nullptr)
        return;

    const int type = item->data(0, NodeTypeRole).toInt();
    const quint32 id = item->data(0, NodeIdRole).toUInt();

    if (type == NodeLayer)
    {
        if (m_props->activeLayerId() != id)
        {
            m_props->setActiveLayerId(id);
            m_doc->setModified();
            reload();
        }
    }
    else if (m_view != nullptr)
    {
        /* The plot follows the list here -- so the list must not then follow
           the plot back. An item the plot cannot select (a fixture stacked out
           of sight inside a tower in plan view: exactly what this list is for
           reaching) came back as "nothing selected", and the row the click
           had just selected was cleared again ("they select and deselect
           immediately .. T1-W which I need to rename"). */
        m_syncingSelection = true;
        /* Cmd/Ctrl- or Shift-click adds a row: itemSelectionChanged has already
           put every selected row on the plot, and the single-row selects below
           would clear it back to the one clicked (the tree kept three rows, the
           plot one). With more than one row, the plot takes them all. */
        const Qt::KeyboardModifiers mods = QGuiApplication::keyboardModifiers();
        const bool several = m_tree->selectedItems().size() > 1
            || (mods & (Qt::ShiftModifier | Qt::ControlModifier | Qt::MetaModifier));
        if (several)
            m_view->selectMapItems(selectedObjects());
        else if (type == NodeGroup)
            m_view->selectItemsInGroup(id);
        else if (type == NodeFixtureGroup)
            /* Its fixtures, as the selection already picked them. Taken as an
               item, it had no kind, selected nothing and cleared the plot a
               moment after the row lit it ("they lighted for a second and
               then went back out"). */
            m_view->selectMapItems(selectedObjects());
        else // NodeItem
            m_view->selectMapItem(item->data(0, NodeKindRole).toString(), id);
        m_syncingSelection = false;
    }
}

void MonitorLayersPanel::slotContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    buildContextMenu(&menu, m_tree->itemAt(pos));
    if (!menu.isEmpty())
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

/* A row that IS an item -- a fixture, a truss, a riser shown as its group --
   gets exactly the menu that item has on the plot, built by the plot, down to
   the order; only "Show on Map" stands where the plot says "Show in Layers".
   Rows that are not one item (a plain folder, a layer, a fixture group) have
   their own few actions, then the same organising section for the selection. */
void MonitorLayersPanel::buildContextMenu(QMenu *out, QTreeWidgetItem *item)
{
    QMenu &menu = *out;
    if (item == nullptr)
    {
        // Blank space: offer to create a new layer.
        if (m_editable)
            menu.addAction(tr("New Plot Layer"), this, &MonitorLayersPanel::slotAddLayer);
        return;
    }
    if (m_view == nullptr)
        return;

    const int type = item->data(0, NodeTypeRole).toInt();
    const quint32 id = item->data(0, NodeIdRole).toUInt();

    MonitorGraphicsView::MenuPlace place;
    place.inList = true;
    place.selection = selectedObjects();
    place.renameInPlace = [this, item]() { m_tree->editItem(item, 0); };
    pickedGroupsAndFixtures(&place.fixtureGroups, &place.looseFixtures);

    if (type == NodeItem)
    {
        m_view->buildItemMenu(&menu, item->data(0, NodeKindRole).toString(), id, place);
        return;
    }

    if (type == NodeGroup)
    {
        const MonitorProperties::MonitorGroup g = m_props->group(id);
        if (!g.anchorKind.isEmpty())
        {
            // A truss or riser carrying fixtures: it is still that truss or riser.
            m_view->buildItemMenu(&menu, g.anchorKind, g.anchorId, place);
            return;
        }

        buildStageGroupMenu(out, item, place.selection);
        return;
    }

    if (type == NodeFixtureGroup)
    {
        buildFixtureGroupMenu(out, item, place.selection);
        return;
    }

    if (type == NodeLayer && m_editable)
    {
        menu.addAction(tr("Rename Plot Layer…"), this, [this, item]() {
            m_tree->editItem(item, 0);
        });
        menu.addAction(tr("New Plot Layer"), this, &MonitorLayersPanel::slotAddLayer);
        // A folder to file things into, on this layer.
        QAction *folder = menu.addAction(tr("New Stage Group"), this, [this, id]() { addFolder(id, 0); });
        folder->setObjectName(QStringLiteral("layersNewFolder"));
    }

    m_view->populateOrganiseMenu(&menu, place.selection);

    if (type == NodeLayer && m_editable && id != MonitorProperties::defaultLayerId)
    {
        menu.addSeparator();
        ContextMenu::markTakesAway(menu.addAction(tr("Delete Plot Layer"), this, &MonitorLayersPanel::slotRemoveLayer));
    }
    MenuSections::paint(&menu);
}

ContextMenus::RigPlace MonitorLayersPanel::listPlace(const QList<quint32> &fixtures)
{
    ContextMenus::RigPlace place = m_view->rigPlace(fixtures);
    place.parent = this;
    place.editable = m_editable;
    const std::function<void()> redraw = place.changed;
    place.changed = [this, redraw]() {
        redraw();
        reload();
    };
    place.selectGroups = [this](const QList<quint32> &ids) { selectFixtureGroups(ids); };
    return place;
}

/* What the menu of a row of either kind of group is for: every group and
   light picked, the row itself among them. */
ContextMenus::RigPlace MonitorLayersPanel::groupRowPlace(QTreeWidgetItem *item, QList<quint32> *groups,
                                                         QList<quint32> *fixtures)
{
    QList<quint32> stages;
    pickedGroupsAndFixtures(groups, fixtures);
    for (QTreeWidgetItem *sel : m_tree->selectedItems())
    {
        const quint32 sid = sel->data(0, NodeIdRole).toUInt();
        if (sel->data(0, NodeTypeRole).toInt() == NodeGroup && !stages.contains(sid)
            && m_props->group(sid).anchorKind.isEmpty())
            stages << sid;
    }
    const quint32 id = item->data(0, NodeIdRole).toUInt();
    const bool stage = item->data(0, NodeTypeRole).toInt() == NodeGroup;
    // Right-clicked outside the selection: that row alone.
    if (!(stage ? stages : *groups).contains(id))
    {
        groups->clear();
        fixtures->clear();
        stages.clear();
        (stage ? stages : *groups) << id;
    }

    ContextMenus::RigPlace place = listPlace(*fixtures);
    place.stageGroups = stages;
    place.renameInPlace = [this, item](quint32) { m_tree->editItem(item, 0); };
    place.renameStageInPlace = place.renameInPlace;
    if (stage)
        place.newStageInside = [this, id]() { addFolder(m_props->group(id).layerId, id); };
    return place;
}

/* A Stage Group's row: what only the plot offers on top -- its lock, where
   it is, its layer -- then the canon's group menu (ContextMenus::rig). */
void MonitorLayersPanel::buildStageGroupMenu(QMenu *out, QTreeWidgetItem *item,
                                             const QList<QPair<QString, quint32> > &selection)
{
    const quint32 id = item->data(0, NodeIdRole).toUInt();
    QList<quint32> groups, fixtures;
    ContextMenus::RigPlace place = groupRowPlace(item, &groups, &fixtures);
    const QList<quint32> folders = place.stageGroups;
    const int n = int(folders.count());

    ContextMenu menu(out);
    if (m_editable)
    {
        if (groups.isEmpty() && fixtures.isEmpty())
        {
            QList<QPair<QString, quint32> > inside;
            for (quint32 f : folders)
                inside << m_view->objectsInGroup(f);
            m_view->addUnlocks(out, inside, folders);
            place.unlocksShown = true;          // here, with the lock
        }
        MonitorProperties::GroupLocks locks;
        for (quint32 f : folders)
        {
            const MonitorProperties::GroupLocks one = m_view->groupLocks(f);
            locks.locked += one.locked;
            locks.total += one.total;
        }
        if (locks.total > 0 && !locks.all())
            out->addAction(n > 1 ? tr("Lock %1 Stage Groups").arg(n) : tr("Lock Stage Group “%1”").arg(m_props->group(id).name),
                           this, [this, folders]() {
                m_view->withRigUndo([this, folders]() {
                    for (quint32 f : folders)
                        m_view->setGroupLocked(f, true);
                });
            })->setObjectName(QStringLiteral("groupLock"));
        m_view->fillLayerMenu(out, selection);
    }
    out->addAction(tr("Show on Map"), this, [this, id]() {
        if (m_view) m_view->selectItemsInGroup(id);
    });
    const QList<quint32> lights = m_view->fixturesInGroup(id);
    if (!lights.isEmpty())
    {
        QAction *fp = out->addAction(tr("Show Light Footprints"), this, [this, lights]() {
            if (m_view)
                m_view->setFootprintsShown(lights, !m_view->footprintsShown(lights));
        });
        fp->setCheckable(true);
        fp->setChecked(m_view->footprintsShown(lights));
    }
    ContextMenu::fileAsPlace(out);
    ContextMenus::rig(menu, m_doc, groups, fixtures, place);
}

/* A fixture group's row: what only the Plot offers on top -- out of the
   truss it is listed under, its layers and folders -- then the canon's
   fixture-group menu (ContextMenus::rig), the same as in the Fixtures tab,
   Build and the Show Tree. */
void MonitorLayersPanel::buildFixtureGroupMenu(QMenu *out, QTreeWidgetItem *item,
                                               const QList<QPair<QString, quint32> > &selection)
{
    QList<quint32> groups, fixtures;
    const ContextMenus::RigPlace place = groupRowPlace(item, &groups, &fixtures);
    fillFixtureGroupMenu(out, item->data(0, NodeIdRole).toUInt(), groups, fixtures, selection, place, item);
}

void MonitorLayersPanel::fillFixtureGroupMenu(QMenu *out, quint32 id, const QList<quint32> &groups,
                                              const QList<quint32> &fixtures,
                                              const QList<QPair<QString, quint32> > &selection,
                                              ContextMenus::RigPlace place, QTreeWidgetItem *item)
{
    FixtureGroup *fg = m_doc->fixtureGroup(id);
    if (fg == nullptr)
        return;
    ContextMenu menu(out);


    if (m_editable)
    {
        /* Listed under a truss, tower or boom: it can be taken out of it
           ("I can't right click the 3z fixture group and have an option to
           remove from truss .. which it clearly shouldn't be there"). */
        const QList<quint32> lights = fg->fixtureList();
        QStringList features;
        if (m_view != nullptr)
            featuresOf(fg, &features);
        // One that spans features is for lighting: nothing here places it.
        if (m_view != nullptr && !lights.isEmpty() && features.size() < 2)
        {
            /* The whole group onto a feature, and that feature's lock: the
               group itself has none ("lock a fixture group to same .. w/o
               having to do each fixture"). */
            m_view->fillMountMenu(menu.addMenu(ContextMenu::Place, tr("Mount on"), QStringLiteral("mountOn")),
                                  lights);
            QString kind, one;
            quint32 fid = 0, on = 0;
            bool allOn = true;
            for (quint32 f : lights)
            {
                QString k;
                quint32 i = 0;
                if (!m_view->featureOf(f, &k, &i) || (!one.isEmpty() && (k != kind || i != on)))
                {
                    allOn = false;
                    break;
                }
                kind = k;
                on = i;
                fid = f;
                one = m_view->featureName(f);
            }
            // Locked already: its Unlock comes with what else holds them.
            if (allOn && m_view->hasOwnLock(kind, on) && !m_view->itemOwnLocked(kind, on))
                menu.add(ContextMenu::Place, tr("Lock “%1”").arg(m_view->featureName(fid)), [this, kind, on]() {
                    m_view->withRigUndo([this, kind, on]() { m_view->setItemLocked(kind, on, true); });
                })->setObjectName(QStringLiteral("featureLock"));
            QList<QPair<QString, quint32> > theirs;
            for (quint32 f : lights)
                theirs << qMakePair(QStringLiteral("fixture"), f);
            QMenu *staging = new QMenu(out);
            m_view->addUnlocks(staging, theirs, QList<quint32>(), true, true);
            for (QAction *a : staging->actions())
                menu.add(ContextMenu::Place, a);
            place.unlocksShown = true;
        }
        for (QTreeWidgetItem *up = item != nullptr ? item->parent() : nullptr; up != nullptr; up = up->parent())
        {
            if (up->data(0, NodeTypeRole).toInt() != MonitorLayersPanel::NodeGroup)
                continue;
            const MonitorProperties::MonitorGroup host = m_props->group(up->data(0, NodeIdRole).toUInt());
            if (host.anchorKind != QLatin1String("truss") && host.anchorKind != QLatin1String("tower")
                && host.anchorKind != QLatin1String("pipe"))
                continue;
            const QString kind = host.anchorKind;
            const quint32 anchor = host.anchorId;
            const QList<quint32> members = fg->fixtureList();
            menu.addRemoval(tr("Remove from “%1”").arg(up->text(0).section(QStringLiteral("  "), 0, 0)),
                     [this, members, kind, anchor]() {
                if (m_view) m_view->takeOutOfStructure(members, kind, anchor);
                reload();
            });
            break;
        }

        // The plot's layers, for the selection.
        if (m_view != nullptr)
        {
            QMenu *staging = new QMenu(out);
            m_view->fillLayerMenu(staging, selection);
            for (QAction *a : staging->actions())
                menu.add(ContextMenu::Place, a);
        }
    }
    /* Fixture rows picked with it go in too (Group ▸, each group a block),
       as in the Fixtures tab. */
    ContextMenus::rig(menu, m_doc, groups, fixtures, place);
}

bool MonitorLayersPanel::revealItem(const QString &kind, quint32 id)
{
    QTreeWidgetItemIterator it(m_tree);
    for (; *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        const int type = row->data(0, NodeTypeRole).toInt();
        const quint32 rid = row->data(0, NodeIdRole).toUInt();
        bool match = (type == NodeItem && rid == id
                      && row->data(0, NodeKindRole).toString() == kind);
        if (!match && type == NodeGroup)
        {
            const MonitorProperties::MonitorGroup g = m_props->group(rid);
            match = (g.anchorKind == kind && g.anchorId == id);
        }
        if (!match)
            continue;
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        m_tree->clearSelection();
        row->setSelected(true);
        m_tree->setCurrentItem(row);
        m_tree->scrollToItem(row, QAbstractItemView::PositionAtCenter);
        return true;
    }
    return false;
}

bool MonitorLayersPanel::renameObject(const QString &kind, quint32 id)
{
    if (!m_editable || !revealItem(kind, id))
        return false;
    m_tree->setFocus(Qt::ShortcutFocusReason);
    beginRenameCurrent();
    return true;
}

void MonitorLayersPanel::focusSearch()
{
    if (m_search == nullptr)
        return;
    m_search->setFocus(Qt::ShortcutFocusReason);
    m_search->selectAll();
}

void MonitorLayersPanel::selectFixtureGroups(const QList<quint32> &ids)
{
    QSet<quint32> want(ids.begin(), ids.end());
    m_syncingSelection = true;          // one hand-off to the plot, at the end
    m_tree->clearSelection();
    QTreeWidgetItem *first = nullptr;
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        if (row->data(0, NodeTypeRole).toInt() != NodeFixtureGroup)
            continue;
        const quint32 fgId = row->data(0, NodeIdRole).toUInt();
        if (!want.remove(fgId))
            continue;                   // not wanted, or already selected elsewhere
        row->setSelected(true);
        if (first == nullptr)
            first = row;
    }
    if (first != nullptr)
    {
        // Scrolling to a row opens what it is in: go to what is in sight.
        QTreeWidgetItem *closed = LayersTreeWidget::closedOver(first);
        m_tree->setCurrentItem(closed != nullptr ? closed : first, 0, QItemSelectionModel::NoUpdate);
        m_tree->scrollToShown(first);
    }
    if (m_view != nullptr)
    {
        QList<QPair<QString, quint32> > objects = selectedObjects();
        foreach (quint32 fgId, want)
            for (const QPair<QString, quint32> &m : fixtureGroupMembers(fgId))
                if (!objects.contains(m))
                    objects << m;
        m_view->selectMapItems(objects);
    }
    // The ones across layers have their rows in the Inventory.
    emit inventoryGroupsPicked(QList<quint32>(want.begin(), want.end()));
    m_syncingSelection = false;
    updateButtons();
}

void MonitorLayersPanel::followMapSelection(const QList<QPair<QString, quint32> > &objects)
{
    if (m_syncingSelection)
        return;                         // the plot is following US
    QSet<QString> want;
    for (const QPair<QString, quint32> &o : objects)
        want.insert(o.first + QLatin1Char(':') + QString::number(o.second));

    /* One row per object: where it is on the plot (its layer, what it hangs
       on), not each fixture group listing it besides -- or every group a
       fixture is in opened up too. A row under a fixture group only when
       that is the only place it is. */
    auto rank = [](QTreeWidgetItem *row) {
        int r = 0;
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
        {
            const int t = up->data(0, NodeTypeRole).toInt();
            if (t == NodeFixtureGroup)
                r += 1;
        }
        return r;
    };
    QHash<QString, QTreeWidgetItem *> best;
    QList<QString> order;
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it)
    {
        QTreeWidgetItem *row = *it;
        const int type = row->data(0, NodeTypeRole).toInt();
        QString key;
        if (type == NodeItem)
            key = row->data(0, NodeKindRole).toString() + QLatin1Char(':')
                  + QString::number(row->data(0, NodeIdRole).toUInt());
        else if (type == NodeGroup)
        {
            // A structure shown AS its group ("T-1 · on truss") is that row.
            const MonitorProperties::MonitorGroup g = m_props->group(row->data(0, NodeIdRole).toUInt());
            if (!g.anchorKind.isEmpty())
                key = g.anchorKind + QLatin1Char(':') + QString::number(g.anchorId);
        }
        if (key.isEmpty() || !want.contains(key))
            continue;
        if (!best.contains(key))
        {
            best.insert(key, row);
            order << key;
        }
        else if (rank(row) < rank(best.value(key)))
        {
            best.insert(key, row);
        }
    }

    m_syncingSelection = true;
    m_tree->clearSelection();
    QTreeWidgetItem *first = nullptr;
    foreach (const QString &key, order)
    {
        QTreeWidgetItem *row = best.value(key);
        /* What was closed stays closed, drawn as holding something selected
           (LayersTreeWidget::drawRow()). Show in Plot Layers opens the way
           to a row: revealItem(). */
        row->setSelected(true);
        if (first == nullptr)
            first = row;
    }
    if (m_selectedOnlyBtn != nullptr && m_selectedOnlyBtn->isChecked())
        applyFilters();
    if (first != nullptr)
        m_tree->scrollToShown(first);
    m_syncingSelection = false;
    updateButtons();
}

void MonitorLayersPanel::slotAddLayer()
{
    if (!m_editable)
        return;
    auto change = [this]() {
        m_props->setActiveLayerId(m_props->addLayer(tr("Layer %1").arg(m_props->layers().count())));
        m_doc->setModified();
    };
    if (m_view != nullptr)
        m_view->withRigUndo(change);
    else
        change();
    reload();
}

void MonitorLayersPanel::slotRemoveLayer()
{
    if (!m_editable)
        return;
    const quint32 id = currentLayerId();
    // Default stays.
    if (id == MonitorProperties::defaultLayerId)
        return;
    auto change = [this, id]() {
        if (m_view != nullptr)
            m_view->reassignLayerItems(id, MonitorProperties::defaultLayerId);
        m_props->removeLayer(id);
        m_doc->setModified();
    };
    if (m_view == nullptr)
    {
        change();
        reload();
        return;
    }
    // Which layer each thing was on goes with it: one step, and said.
    const QString name = m_props->layer(id).name;
    m_view->withRigUndo(change);
    reload();
    emit m_view->notice(tr("Deleted the plot layer \u201c%1\u201d; what was on it is on \u201c%2\u201d now. "
                           "Undo brings it back.")
                            .arg(name, m_props->layer(MonitorProperties::defaultLayerId).name));
}

void MonitorLayersPanel::slotMoveSelectionHere()
{
    if (m_view == nullptr || !m_editable)
        return;
    int n = 0;
    m_view->withRigUndo([&]() { n = m_view->setSelectedItemsLayer(currentLayerId()); });
    if (n == 0)
        QMessageBox::information(this, tr("Move Selection"),
                                tr("No items are selected on the canvas."));
    reload();
}

void MonitorLayersPanel::selectLayerNode(quint32 layerId)
{
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *n = m_tree->topLevelItem(i);
        if (n->data(0, NodeTypeRole).toInt() == NodeLayer
                && n->data(0, NodeIdRole).toUInt() == layerId)
        {
            m_tree->setCurrentItem(n);
            m_tree->scrollToItem(n);   // keep the moved layer in view
            return;
        }
    }
}

void MonitorLayersPanel::reorderLayer(int row, int delta)
{
    const QList<MonitorProperties::MonitorLayer> ls = m_props->layers();   // sorted
    const int dst = row + delta;
    if (delta == 0 || row < 0 || row >= ls.size() || dst < 0 || dst >= ls.size())
        return;
    moveLayer(ls.at(row).id, ls.at(dst).id, delta > 0);
}

void MonitorLayersPanel::slotMoveUp()
{
    if (!m_editable || !currentIsLayer())
        return;
    reorderLayer(m_tree->indexOfTopLevelItem(m_tree->currentItem()), -1);
}

void MonitorLayersPanel::slotMoveDown()
{
    if (!m_editable || !currentIsLayer())
        return;
    reorderLayer(m_tree->indexOfTopLevelItem(m_tree->currentItem()), +1);
}

void MonitorLayersPanel::toggleVisible(quint32 layerId, bool visible)
{
    m_props->setLayerVisible(layerId, visible);
    m_doc->setModified();
    if (m_view)
        m_view->refreshItemLayerState();
    reload();
}

void MonitorLayersPanel::toggleLocked(quint32 layerId, bool locked)
{
    if (m_view)
    {
        m_view->setLayerLocked(layerId, locked);
    }
    else
    {
        if (locked)
            m_props->setLayerLocked(layerId, true);
        else
            m_props->unlockLayer(layerId);
        m_doc->setModified();
    }
    reload();
}
