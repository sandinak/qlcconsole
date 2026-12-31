/*
  Q Light Controller Plus - qlcconsole
  connectionstree.cpp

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

#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHostInfo>
#include <QLabel>
#include <QTimer>
#include <QElapsedTimer>
#include <QCheckBox>
#include <QSettings>
#include <QScrollBar>
#include <QPointer>
#include <QPushButton>
#include <QHBoxLayout>
#include <QApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QCursor>
#include <QHash>
#include <QSet>
#include <QBrush>
#include <QColor>
#include <QSysInfo>

#include <QStyledItemDelegate>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QTreeWidgetItemIterator>
#include <QToolButton>
#include <QShowEvent>
#include <QResizeEvent>
#include <QComboBox>
#include <QCompleter>
#include <QLineEdit>
#include <QSpinBox>
#include <QStyle>
#include <QRegularExpression>
#include <QFontMetrics>
#include <QPainter>
#include <QShortcut>
#include <QCollator>
#include <QHostAddress>
#include <algorithm>

#include "connectionstree.h"
#include "rdmdevicesdialog.h"
#include "qlcinputprofile.h"
#include "controlsurfacespanel.h"
#include "surfaceautopatch.h"
#include "surfacesetup.h"
#include "controlsurfaceswindow.h"
#include "shrinkablebar.h"
#include "connectioneditor.h"
#include "networkroute.h"
#include "treefold.h"
#include "universeoutputview.h"
#include "testchannels.h"
#include "patchlistdialog.h"
#include "deviceprofile.h"
#include "qlcioplugin.h"
#include "ioplugincache.h"
#include "inputdevicenotices.h"
#include "inputoutputmap.h"
#include "patchundo.h"
#include "patchlock.h"
#include "inputoutputmanager.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "universe.h"
#include "apputil.h"
#include "fixture.h"
#include "wleddiscovery.h"
#include "wledconfigcheck.h"
#include "olanodecheck.h"
#include "wleddevicesdialog.h"
#include <QLineEdit>
#include "doc.h"
#include "qlcconfig.h"
#include "showlevel.h"

/* What a row represents, and enough identity to act on it. Kept on the item
   rather than inferred from depth, because "device" and "universe" are both
   children of a line and depth alone cannot tell them apart. */
#define ROLE_KIND       (Qt::UserRole + 1)
#define ROLE_PLUGIN     (Qt::UserRole + 2)
#define ROLE_LINE       (Qt::UserRole + 3)
#define ROLE_UNIVERSE   (Qt::UserRole + 4)
#define ROLE_OUTPUT     (Qt::UserRole + 5)
#define ROLE_ADDRESS    (Qt::UserRole + 6)
#define ROLE_PORTADDR   (Qt::UserRole + 7)
#define ROLE_LINENAME   (Qt::UserRole + 8)
/* An output row under a universe sent two ways (KIND_OUTPUT_LEG): which
   output, as ConnectionEditor::setLeg() takes it. */
#define ROLE_LEGPICK    (Qt::UserRole + 9)
#define ROLE_LEGINDEX   (Qt::UserRole + 10)
#define ROLE_LEGID      (Qt::UserRole + 11)
/* On a By universe row's Target: the names in its hover (the node with its
   IP, the interface), which the search reads too. */
#define ROLE_NAMES      (Qt::UserRole + 12)

#define KIND_PLUGIN   1
#define KIND_LINE     2
#define KIND_DEVICE   3
#define KIND_PORT     4
#define KIND_UNIVERSE 5
/* A universe that exists but has nothing patched to it at all -- freshly
   added, or simply never wired up. The rest of this tree is rooted at
   plugins, so a universe like that has no branch to hang off; this kind
   marks the synthetic row that gives it one anyway (see refresh()). */
#define KIND_UNPATCHED_UNIVERSE 6
/* A universe that IS patched, but whose patch is pending -- the interface
   it names (an ArtNet IP, most often) is not one this machine currently
   has, most commonly a workspace opened on a different network than it was
   built for (see OutputPatch::isPending()). Deliberately a different kind
   from KIND_UNPATCHED_UNIVERSE: this one has a real mapping worth keeping
   and showing, not an absence to fill in. */
#define KIND_PENDING_UNIVERSE 7
/* The tree's own root row -- "this machine", everything else nests under
   it. Right-clicking it is the one place "add a protocol" belongs: unlike
   a specific protocol's own row, this one always exists. */
#define KIND_HOST 8
/* Show control & sync: the branch, and a row per link (OSC in, MIDI Show
   Control in, MIDI timecode) with its key in ROLE_PLUGIN. Picking one shows
   its settings on the right (ShowControlSyncPage). */
#define KIND_SHOWCONTROL_BRANCH 9
#define KIND_SHOWCONTROL 10
/* Under Control surfaces: a board recognised as a surface (12), a MIDI/HID
   input patched with no profile (13), and a grey line saying why a branch is
   empty (14). */
#define KIND_SURFACE 12
#define KIND_SURFACE_UNSET 13
#define KIND_NOTE 14
/* Under Control surfaces: a device plugged in that no universe has (a
   click: pick its profile, or "Not a control surface"); another port of a
   board, not used; a board the show knows that is not connected. */
#define KIND_SURFACE_DEVICE 15
#define KIND_SURFACE_PORT 16
#define KIND_SURFACE_OFFLINE 17
/* One device of a universe's controller slot (InputOutputMap::setInputSlot()),
   under that universe's input row: its place in the list in ROLE_LINE. */
#define KIND_SLOTDEVICE 11
/* By universe: one of a universe's outputs, a row under it (Q452 A). */
#define KIND_OUTPUT_LEG 18

#define COL_NAME    0
#define COL_DETAIL  1
#define COL_CARRIES 2
/* By universe only: the patch as columns, each shown or hidden by the
   operator (the Overview sub-tab's, folded in here, board Q153); Output is
   always shown there, in Detail's place (Detail is hidden By universe). */
/** "broadcast 172.18.2.255": a broadcast output named by the address it
 *  broadcasts to (the line's own network's), never the line's own IP. */
static QString broadcastText(const QString &lineName, const QString &network = QString())
{
    const QPair<QHostAddress, int> net = QHostAddress::parseSubnet(
        network.isEmpty() ? NetworkRoute::networkForLine(lineName) : network);
    if (net.first.isNull() || net.second <= 0 || net.second >= 32)
        return ConnectionsTree::tr("broadcast");
    const quint32 mask = 0xFFFFFFFFu << (32 - net.second);
    return ConnectionsTree::tr("broadcast %1")
        .arg(QHostAddress((net.first.toIPv4Address() & mask) | ~mask).toString());
}

#define COL_OUTPUT   3
#define COL_IP       4
#define COL_U        5
#define COL_MODE     6
#define COL_INPUT    7
#define COL_PROFILE  8
#define COL_FEEDBACK 9
#define COL_PT       10
#define COL_PROTO    11   // appended: moved beside Output (applyUniverseColumns)
#define COL_COUNT   12

#define SETTINGS_UNIVERSE_COLUMNS "connections/universeColumns2"
// The set saved before Target and P (bench M10): read once, as a start.
#define SETTINGS_UNIVERSE_COLUMNS_V1 "connections/universeColumns"

/** How a protocol is shown to an operator, as opposed to QLCIOPlugin::name()
 *  -- the identity string this same protocol is saved and matched by in the
 *  workspace file and everywhere internally, which stays exactly as it is.
 *  Display-only: a well-known protocol whose common name and its plugin's
 *  own name() differ badly enough to cost someone a "why isn't sACN here"
 *  moment gets that name added in parens, same shape a reader would expect
 *  from a spec citing both. Nothing else changes -- adding an entry here
 *  cannot rename anything the engine or a saved file depends on. */
static QString displayPluginName(const QString &pluginName)
{
    if (pluginName == "E1.31")
        return QObject::tr("E1.31 (sACN)");
    return pluginName;
}

/** A port address the way the port rows and a node's own panel print it. */
static QString portAddressText(quint32 pa)
{
    return UniversePatcher::portAddressText(pa);
}

/** An Art-Net port address, short: the universe alone while net and
 *  subnet are 0 ("1" for 0:0:1, "15" for 0:0:15), else the app's
 *  net:subnet:universe ("0:1:3"). The tooltip and the pane keep 0:0:1. */
static QString shortPortAddress(quint32 pa)
{
    if ((pa & 0x7FF0) == 0)
        return QString::number(pa & 0x0F);
    return UniversePatcher::portAddressText(pa);
}

namespace
{
/* A folded-away grid keeps no scroll bars: with nothing to scroll they would
   sit squeezed to nothing beside it (Linux's bars are not overlays). */
void showGridBars(QSplitter *split)
{
    QScrollArea *area = split != nullptr && split->count() > 1
                            ? qobject_cast<QScrollArea *>(split->widget(1)) : nullptr;
    if (area == nullptr)
        return;
    const Qt::ScrollBarPolicy policy = split->sizes().value(1) > 0 ? Qt::ScrollBarAsNeeded
                                                                   : Qt::ScrollBarAlwaysOff;
    area->setHorizontalScrollBarPolicy(policy);
    area->setVerticalScrollBarPolicy(policy);
}
}

/* A list whose rows are what gets picked: bringing an item into view moves
   it up or down, never sideways. QTreeView::scrollTo() also scrolls to show
   the item's CELL -- and the rebuild re-sets the current row on column 0, so
   with the list scrolled right to read Detail, every rebuild (the one held
   off until a right-click menu closes, and every five-second one) jumped it
   back to the left ("every time I open the right click menu in connections
   the connections list scrolls right"). Left/Right on a row-selecting tree
   scroll the bar themselves, so nothing here needs scrollTo to go sideways. */
namespace {
/* The frozen name column's rows are as tall as the list's: a row's height is
   the tallest of its shown cells, and the overlay shows only the name. */
class FrozenRowHeight : public QStyledItemDelegate
{
public:
    FrozenRowHeight(QTreeView *owner, QObject *parent)
        : QStyledItemDelegate(parent), m_owner(owner) {}
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        const int columns = index.model() != nullptr ? index.model()->columnCount(index.parent()) : 0;
        for (int c = 1; c < columns; c++)
        {
            if (m_owner->isColumnHidden(c))
                continue;
            const QModelIndex cell = index.sibling(index.row(), c);
            if (QAbstractItemDelegate *d = m_owner->itemDelegateForIndex(cell))
                size.setHeight(qMax(size.height(), d->sizeHint(option, cell).height()));
        }
        return size;
    }
private:
    QTreeView *m_owner;
};

/* The name column, frozen: an overlay over the list's left edge showing
   only column 0 of the same model and selection, so the name stays put
   while the list scrolls right (Qt's "Frozen Column" example). It never
   scrolls by itself: the list's vertical bar drives it, wheel turns go to
   the list, and the keyboard stays with the list (its focus proxy). */
class FrozenNameView : public QTreeView
{
public:
    FrozenNameView(QTreeView *owner)
        : QTreeView(owner), m_owner(owner) {}
    bool editFrozen(const QModelIndex &index, EditTrigger trigger, QEvent *event)
    {
        return QTreeView::edit(index, trigger, event);
    }
    bool editing() const { return state() == EditingState; }
    void scrollTo(const QModelIndex &index, ScrollHint hint = EnsureVisible) override
    {
        m_owner->scrollTo(index, hint);       // the list scrolls; this follows
    }
protected:
    void paintEvent(QPaintEvent *ev) override
    {
        QTreeView::paintEvent(ev);
        /* Its edge, so the columns sliding under it read as going under. */
        QPainter p(viewport());
        p.setPen(palette().color(QPalette::Mid));
        p.drawLine(viewport()->width() - 1, 0, viewport()->width() - 1, viewport()->height());
    }
private:
    QTreeView *m_owner;
};

class RowTree : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;
    ~RowTree() override
    {
        delete m_frozen;                // before the model it shares goes
        m_frozen = nullptr;
    }
    void scrollTo(const QModelIndex &index, ScrollHint hint = EnsureVisible) override
    {
        const int side = horizontalScrollBar()->value();
        QTreeWidget::scrollTo(index, hint);
        horizontalScrollBar()->setValue(side);
    }

    /** By universe: the name (column 0) stays put while the list scrolls
     *  right ("keep the universe name visible when scrolling"). Shown only
     *  while the list is scrolled away from its left edge. */
    void setFrozenFirstColumn(bool on)
    {
        m_frozenOn = on;
        if (on && m_frozen == nullptr)
            createFrozen();
        if (on)
            m_frozenSync->start();
        placeFrozen();
    }
    /** Rows shown or hidden (a search): the name beside them follows. */
    void resyncFrozen()
    {
        if (m_frozen != nullptr && m_frozenSync != nullptr)
            m_frozenSync->start();
    }

protected:
    /* A name edited (F2, a double-click, a rename) while the name is frozen
       is edited where it is seen: in the overlay. */
    bool edit(const QModelIndex &index, EditTrigger trigger, QEvent *event) override
    {
        if (index.column() == 0 && m_frozen != nullptr && m_frozen->isVisible())
            return m_frozen->editFrozen(index, trigger, event);
        return QTreeWidget::edit(index, trigger, event);
    }
    void resizeEvent(QResizeEvent *ev) override
    {
        QTreeWidget::resizeEvent(ev);
        placeFrozen();
    }
    bool eventFilter(QObject *watched, QEvent *ev) override
    {
        /* The wheel over the name scrolls the list, either way. */
        if (m_frozen != nullptr && watched == m_frozen->viewport() && ev->type() == QEvent::Wheel)
        {
            QCoreApplication::sendEvent(viewport(), ev);
            return true;
        }
        return QTreeWidget::eventFilter(watched, ev);
    }

private:
    void createFrozen()
    {
        m_frozen = new FrozenNameView(this);
        m_frozen->setObjectName(QStringLiteral("connectionsFrozenName"));
        m_frozen->setModel(model());
        QItemSelectionModel *own = m_frozen->selectionModel();
        m_frozen->setSelectionModel(selectionModel());
        delete own;
        m_frozen->setItemDelegate(new FrozenRowHeight(this, m_frozen));
        m_frozen->setFrameShape(QFrame::NoFrame);
        m_frozen->setFocusPolicy(Qt::ClickFocus);
        m_frozen->setFocusProxy(this);
        m_frozen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_frozen->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_frozen->setContextMenuPolicy(Qt::CustomContextMenu);
        m_frozen->header()->setContextMenuPolicy(Qt::CustomContextMenu);
        m_frozen->header()->setStretchLastSection(false);
        m_frozen->header()->setSectionsMovable(false);
        m_frozen->header()->setSectionResizeMode(QHeaderView::Fixed);
        m_frozen->viewport()->installEventFilter(this);
        m_frozen->hide();

        m_frozenSync = new QTimer(this);
        m_frozenSync->setSingleShot(true);
        m_frozenSync->setInterval(0);
        connect(m_frozenSync, &QTimer::timeout, this, [this]() { syncFrozen(); });

        /* Up and down: the list leads. The overlay's own bar is followed
           only while both have the same range (a wheel, a drag's
           autoscroll), never when its range lags a rebuild's. */
        QScrollBar *mine = verticalScrollBar();
        QScrollBar *its = m_frozen->verticalScrollBar();
        connect(mine, &QScrollBar::valueChanged, its, &QScrollBar::setValue);
        connect(mine, &QScrollBar::rangeChanged, this, [mine, its]() { its->setValue(mine->value()); });
        connect(its, &QScrollBar::rangeChanged, this, [mine, its]() { its->setValue(mine->value()); });
        connect(its, &QScrollBar::valueChanged, this, [mine, its](int v) {
            if (its->maximum() == mine->maximum())
                mine->setValue(v);
            else
                its->setValue(mine->value());
        });

        /* Sideways and the name's width: where it sits, and whether. */
        connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this]() { placeFrozen(); });
        connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { placeFrozen(); });
        connect(header(), &QHeaderView::geometriesChanged, this, [this]() { placeFrozen(); });
        connect(header(), &QHeaderView::sectionResized, this, [this](int logical) {
            if (logical == 0)
                placeFrozen();
            else
                m_frozenSync->start();      // a column shown or hidden: row heights
        });

        /* A branch opened or folded on either side is so on both. */
        connect(this, &QTreeView::expanded, m_frozen, [this](const QModelIndex &i) {
            if (m_frozen->isExpanded(i) == false)
                m_frozen->expand(i);
        });
        connect(this, &QTreeView::collapsed, m_frozen, [this](const QModelIndex &i) {
            if (m_frozen->isExpanded(i))
                m_frozen->collapse(i);
        });
        connect(m_frozen, &QTreeView::expanded, this, [this](const QModelIndex &i) {
            if (isExpanded(i) == false)
                expand(i);
        });
        connect(m_frozen, &QTreeView::collapsed, this, [this](const QModelIndex &i) {
            if (isExpanded(i))
                collapse(i);
        });
        /* A rebuild: everything again once it is through. */
        connect(model(), &QAbstractItemModel::modelReset, m_frozenSync, qOverload<>(&QTimer::start));
        connect(model(), &QAbstractItemModel::rowsInserted, m_frozenSync, qOverload<>(&QTimer::start));
        connect(model(), &QAbstractItemModel::layoutChanged, m_frozenSync, qOverload<>(&QTimer::start));

        /* A click, a double-click and a right-click on the name are the
           list's own, as if made on its name cell. */
        connect(m_frozen, &QAbstractItemView::clicked, this, [this](const QModelIndex &i) {
            if (QTreeWidgetItem *item = itemFromIndex(i))
                emit itemClicked(item, i.column());
        });
        connect(m_frozen, &QAbstractItemView::doubleClicked, this, [this](const QModelIndex &i) {
            if (QTreeWidgetItem *item = itemFromIndex(i))
                emit itemDoubleClicked(item, i.column());
        });
        connect(m_frozen, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
            if (contextMenuPolicy() == Qt::CustomContextMenu)
                emit customContextMenuRequested(
                    viewport()->mapFromGlobal(m_frozen->viewport()->mapToGlobal(pos)));
        });
        /* A click on the name's header sorts as the list's own does, and
           the arrow shows on both. */
        m_frozen->header()->setSectionsClickable(true);
        connect(m_frozen->header(), &QHeaderView::sectionClicked, this, [this](int logical) {
            emit header()->sectionClicked(logical);
        });
        connect(header(), &QHeaderView::sortIndicatorChanged, m_frozen->header(),
                [this](int logical, Qt::SortOrder order) {
            m_frozen->header()->setSortIndicator(logical, order);
        });
        m_frozen->header()->setSortIndicatorShown(header()->isSortIndicatorShown());
        m_frozen->header()->setSortIndicator(header()->sortIndicatorSection(), header()->sortIndicatorOrder());
        connect(m_frozen->header(), &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
            if (header()->contextMenuPolicy() == Qt::CustomContextMenu)
                emit header()->customContextMenuRequested(
                    header()->viewport()->mapFromGlobal(m_frozen->header()->viewport()->mapToGlobal(pos)));
        });
    }

    /** Over column 0 while the list is scrolled right (and the name is no
     *  more than half the list), hidden otherwise -- never while its name
     *  is being typed. */
    void placeFrozen()
    {
        if (m_frozen == nullptr)
            return;
        const int width = columnWidth(0);
        const QRect vp = viewport()->geometry();
        const bool wanted = m_frozenOn && isColumnHidden(0) == false && width > 0
                            && horizontalScrollBar()->value() > 0 && width * 2 <= vp.width();
        if (wanted == false && (m_frozen->isVisible() == false || m_frozen->editing() == false))
        {
            m_frozen->hide();
            return;
        }
        const int headerHeight = header()->isHidden() ? 0 : header()->height();
        m_frozen->header()->setVisible(headerHeight > 0);
        m_frozen->header()->setFixedHeight(headerHeight);
        m_frozen->setColumnWidth(0, width);
        m_frozen->setGeometry(vp.x(), vp.y() - headerHeight, width, vp.height() + headerHeight);
        if (m_frozen->isVisible() == false)
        {
            m_frozen->show();
            m_frozen->raise();
        }
        m_frozen->verticalScrollBar()->setValue(verticalScrollBar()->value());
    }

    /** The overlay set out as the list is: its columns, look, open
     *  branches and row heights. */
    void syncFrozen()
    {
        if (m_frozen == nullptr || m_frozenOn == false)
            return;
        for (int c = 1; c < model()->columnCount(); c++)
            m_frozen->setColumnHidden(c, true);
        m_frozen->setColumnHidden(0, false);
        m_frozen->setRootIsDecorated(rootIsDecorated());
        m_frozen->setIndentation(indentation());
        m_frozen->setIconSize(iconSize());
        m_frozen->setAlternatingRowColors(alternatingRowColors());
        m_frozen->setUniformRowHeights(uniformRowHeights());
        m_frozen->setItemsExpandable(itemsExpandable());
        m_frozen->setExpandsOnDoubleClick(expandsOnDoubleClick());
        m_frozen->setSelectionMode(selectionMode());
        m_frozen->setSelectionBehavior(selectionBehavior());
        m_frozen->setEditTriggers(editTriggers());
        m_frozen->setVerticalScrollMode(verticalScrollMode());
        m_frozen->setTextElideMode(textElideMode());
        for (QTreeWidgetItemIterator it(this); *it; ++it)
        {
            const QModelIndex i = indexFromItem(*it);
            // The rows a search hid are hidden beside it too.
            if (m_frozen->isRowHidden(i.row(), i.parent()) != isRowHidden(i.row(), i.parent()))
                m_frozen->setRowHidden(i.row(), i.parent(), isRowHidden(i.row(), i.parent()));
            if ((*it)->childCount() == 0)
                continue;
            if (m_frozen->isExpanded(i) != isExpanded(i))
                m_frozen->setExpanded(i, isExpanded(i));
        }
        m_frozen->doItemsLayout();
        placeFrozen();
    }

    FrozenNameView *m_frozen = nullptr;
    QTimer *m_frozenSync = nullptr;
    bool m_frozenOn = false;
};
}

/* Keeps the DMX grid's channels a row to its scroll area's width. */
class GridWidthFollower : public QObject
{
public:
    GridWidthFollower(UniverseOutputView *view, QObject *parent)
        : QObject(parent), m_view(view) {}
    bool eventFilter(QObject *watched, QEvent *ev) override
    {
        if (ev->type() == QEvent::Resize)
            m_view->fitWidth(static_cast<QWidget *>(watched)->width());
        return QObject::eventFilter(watched, ev);
    }
private:
    UniverseOutputView *m_view;
};

/* A By universe cell's editor: a list for what is picked (protocol, mode,
   input, profile, passthrough), a field for what is typed (IP, universe).
   A pick is made at once; the change itself goes through
   ConnectionsTree::commitCell(), after the editor has closed. */
class PatchCellDelegate : public QStyledItemDelegate
{
public:
    PatchCellDelegate(ConnectionsTree *tree, QObject *parent)
        : QStyledItemDelegate(parent), m_ct(tree) {}

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &index) const override
    {
        if (m_ct->isGridCell(index) == false)
            return nullptr;
        QWidget *w = m_ct->createCellEditor(parent, index);
        if (QComboBox *combo = qobject_cast<QComboBox *>(w))
        {
            PatchCellDelegate *self = const_cast<PatchCellDelegate *>(this);
            QObject::connect(combo, QOverload<int>::of(&QComboBox::activated), combo, [self, combo]() {
                emit self->commitData(combo);
                emit self->closeEditor(combo);
            });
        }
        return w;
    }
    void setEditorData(QWidget *, const QModelIndex &) const override {}
    /* Output, cut short: "⚠ ArtNet 172…62 U15" -- its mark,
       protocol and far-end universe kept, the whole of it on hover. */
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (index.column() == COL_OUTPUT)
            option->textElideMode = Qt::ElideMiddle;
    }
    void setModelData(QWidget *editor, QAbstractItemModel *, const QModelIndex &index) const override
    {
        QString value;
        if (QComboBox *combo = qobject_cast<QComboBox *>(editor))
            value = combo->currentData().isValid() ? combo->currentData().toString()
                                                   : combo->currentText();
        else if (QLineEdit *edit = qobject_cast<QLineEdit *>(editor))
            value = edit->text();
        else
            return;
        if (editor->property("startValue").toString() == value)
            return;                         // left as it was
        const quint32 universe = index.sibling(index.row(), COL_NAME).data(ROLE_UNIVERSE).toUInt();
        const QString legId = index.sibling(index.row(), COL_NAME).data(ROLE_LEGID).toString();
        const int column = index.column();
        QPointer<ConnectionsTree> ct(m_ct);
        /* After the editor has gone: the change rebuilds the list. */
        QTimer::singleShot(0, m_ct, [ct, universe, column, value, legId]() {
            if (ct == nullptr)
                return;
            QString error;
            if (ct->commitCell(universe, column, value, &error, legId) == false && error.isEmpty() == false)
                QMessageBox::warning(ct, ConnectionsTree::tr("Universe %1").arg(universe + 1), error);
        });
    }

private:
    ConnectionsTree *m_ct;
};

namespace
{
/** The bar's one-line hint, the first thing to give way when the bar is
    narrower than its row (1024 wide: Rescan ran off the right edge, UX-34):
    it shortens with "…" and goes when too little is left. All of it is on
    hover either way. */
class GivingHint final : public QLabel
{
public:
    GivingHint(const QString &text, QWidget *parent)
        : QLabel(text, parent), m_full(text)
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }
    QSize sizeHint() const override
    {
        return QSize(fontMetrics().horizontalAdvance(m_full) + 2 * margin() + 2,
                     QLabel::sizeHint().height());
    }
    QSize minimumSizeHint() const override
    {
        return QSize(0, QLabel::minimumSizeHint().height());
    }
    QString fullText() const { return m_full; }

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        QLabel::resizeEvent(e);
        QString shown = fontMetrics().elidedText(m_full, Qt::ElideRight, width());
        if (shown.size() < 8)          // a word and "…" or less: nothing, not a stub
            shown.clear();
        if (shown != text())
            setText(shown);
    }

private:
    const QString m_full;
};
}

ConnectionsTree::ConnectionsTree(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_showUnused(NULL)
    , m_rescan(NULL)
    , m_undo(NULL)
    , m_status(NULL)
    , m_linesBaselined(false)
    , m_populatedOnce(false)
    , m_shownOnce(false)
    , m_arrivalPolled(false)
    , m_rebuilding(false)
    , m_since(new QElapsedTimer)
    , m_tree(NULL)
    , m_refreshTimer(NULL)
    , m_activityTimer(NULL)
{
    Q_ASSERT(doc != NULL);

    /* Every patch question and change goes through here; a change rebuilds
       this view once, whichever list it was asked from. */
    m_patcher = new UniversePatcher(m_doc, this);
    connect(m_patcher, &UniversePatcher::patchChanged, this, &ConnectionsTree::refresh);

    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(6, 6, 6, 6);

    /* One short line, the rest on hover: as a paragraph above everything it
       took the space the list needed ("wasting a lot of space in the
       connections view with the top panel"). */
    QLabel *hint = new GivingHint(tr("Right-click a row for what it can do"), this);
    hint->setObjectName(QStringLiteral("connectionsHint"));
    hint->setStyleSheet(QStringLiteral("QLabel { color: #8a8e99; }"));
    hint->setToolTip(
        tr("How this console is wired, following the signal outward: protocol → "
           "interface → devices heard on it → the universes they carry. "
           "Right-click an interface to patch a universe to it or configure "
           "the protocol; right-click a universe to rename it, set its "
           "feedback line or input profile, unpatch it, or delete it. "
           "Select several universes to patch them onto a device's ports in "
           "the order you clicked them, or unpatch them all at once."));

    /* Default to only what is live: configured or discovered. A stock build
       exposes 14 plugins and dozens of lines, nearly all of them irrelevant --
       loopback addresses, protocols with no hardware, interfaces carrying
       nothing. Listing them buries the two lines that actually matter. The
       toggle exists because a fresh workspace has nothing patched yet, and an
       empty tree would be a dead end when you are trying to patch for the
       first time. */
    m_showUnused = new QCheckBox(tr("Show unused protocols and interfaces"), this);
    m_showUnused->setObjectName("connectionsShowUnused");
    m_showUnused->setChecked(false);
    connect(m_showUnused, SIGNAL(toggled(bool)), this, SLOT(refresh()));

    /* "Rescan", not "Scan": discovery is passive and continuous, so this is an
       accelerator, never a required step. Worst case without it is a node
       appearing up to eight seconds late -- three for the next Art-Net poll,
       five for the next rebuild -- which is a long time to stand at a rack
       wondering whether the cable is in. One click sends one poll per
       interface and redraws immediately. */
    m_rescan = new QPushButton(tr("Rescan"), this);
    m_rescan->setObjectName(QStringLiteral("connRescan"));
    m_rescan->setProperty("patchLockKeepDesign", true);
    m_rescan->setToolTip(tr("Ask every interface for devices now. Discovery is "
                            "continuous anyway; this just skips the wait."));
    connect(m_rescan, SIGNAL(clicked()), this, SLOT(slotRescan()));

    /* Named for what it does, not offered as a bare "Undo". The app already
       made this call once -- the capture action is "Undo Last Store" -- and
       for the same reason: an operator who sees plain "Undo" will press it
       after deleting a fixture, get silence, and stop trusting it. This one
       covers patch changes and says so. */
    m_undo = new QPushButton(tr("Undo Patch Change"), this);
    m_undo->setObjectName(QStringLiteral("connUndo"));
    m_undo->setEnabled(false);
    connect(m_undo, SIGNAL(clicked()), this, SLOT(slotUndoPatch()));

    /* "why is there no patched folder in the connections view?" -- the tree
       is rooted at outputs, so a patched universe is only ever under its
       output. This lists them all, in number order, each saying where it
       goes. */
    m_byUniverse = new QCheckBox(tr("By universe"), this);
    m_byUniverse->setObjectName(QStringLiteral("connectionsByUniverse"));
    m_byUniverse->setToolTip(tr("Every universe in number order, with where each goes and what "
                                "it carries -- rather than the wiring, output by output"));
    m_byUniverse->setChecked(QSettings().value(QStringLiteral("connections/byUniverse"), false).toBool());
    // By universe, the same box shows or hides the universes nothing uses.
    auto labelUnused = [this]() {
        m_showUnused->setText(m_byUniverse->isChecked() ? tr("Show unused universes")
                                                        : tr("Show unused protocols and interfaces"));
    };
    connect(m_byUniverse, &QCheckBox::toggled, this, [this, labelUnused](bool on) {
        QSettings().setValue(QStringLiteral("connections/byUniverse"), on);
        labelUnused();
        applyUniverseColumns();
        refresh();
    });
    labelUnused();

    /* The patch columns By universe can show, ticked here or from the
       list header's right-click; By universe only. */
    m_columnsButton = new QToolButton(this);
    m_columnsButton->setObjectName(QStringLiteral("connectionsColumns"));
    m_columnsButton->setText(tr("Columns"));
    m_columnsButton->setToolTip(tr("Which of the patch's columns to show: output, IP, universe, "
                                   "mode, input, profile, feedback, passthrough. Also on the "
                                   "list header's right-click."));
    m_columnsButton->setPopupMode(QToolButton::InstantPopup);
    {
        QMenu *columnsMenu = new QMenu(m_columnsButton);
        connect(columnsMenu, &QMenu::aboutToShow, this, [this, columnsMenu]() {
            columnsMenu->clear();
            fillColumnsMenu(columnsMenu);
        });
        m_columnsButton->setMenu(columnsMenu);
    }

    // Scrolls sideways rather than holding Connections wide (ShrinkableBar).
    QWidget *barRow = new QWidget(this);
    QHBoxLayout *bar = new QHBoxLayout(barRow);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->addWidget(m_byUniverse);
    bar->addWidget(m_showUnused);
    bar->addWidget(m_columnsButton);
    const int foldAt = bar->count();
    bar->addSpacing(12);
    bar->addWidget(hint);
    bar->addStretch(1);
    /* Test: set single channels from the DMX map to see what a fixture does.
       Held values sit over the show until Test is turned off (or the e-stop,
       or leaving the tab); not in Operate. */
    m_testButton = new QPushButton(tr("Test"), this);
    m_testButton->setObjectName(QStringLiteral("connectionsTest"));
    m_testButton->setCheckable(true);
    m_testButton->setToolTip(tr("Test channels: click or drag a channel's block on the DMX map to set "
                                "its value (double-click to type 0-255, right-click to let it go). "
                                "Values sit on top of what plays; turning Test off lets them all go. "
                                "Not in Operate."));
    connect(m_testButton, &QPushButton::clicked, this, [this](bool on) { setTestMode(on); });
    bar->addWidget(m_testButton);
    bar->addWidget(m_undo);
    bar->addWidget(m_rescan);
    lay->addWidget(new ShrinkableBar(barRow, this));
    m_testBanner = new QLabel(this);
    m_testBanner->setObjectName(QStringLiteral("connectionsTestBanner"));
    m_testBanner->setWordWrap(true);
    m_testBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #f5a623; color: #000; font-weight: bold; padding: 3px 8px; }"));
    m_testBanner->hide();
    lay->addWidget(m_testBanner);
    connect(m_doc->testChannels(), &TestChannels::changed, this, [this]() { updateTestBanner(); });

    if (m_doc->inputOutputMap() != NULL
            && m_doc->inputOutputMap()->patchUndo() != NULL)
    {
        connect(m_doc->inputOutputMap()->patchUndo(), SIGNAL(changed()),
                this, SLOT(slotUndoAvailabilityChanged()));
    }

    /* Discovery is passive: nodes announce themselves roughly once a second.
       On first opening the tab the tree is therefore genuinely incomplete for
       a few seconds, and it looks identical to a finished tree that is simply
       missing a node. Saying so is the difference between "wait" and "go
       investigate the rig". Shown even when the tree already has rows, because
       that is exactly the case where the absence is invisible. */
    m_status = new QLabel(tr("Searching for devices…"), this);
    m_status->setStyleSheet("QLabel { color: #a06000; }");
    bar->insertWidget(bar->indexOf(hint) + 1, m_status);   // on the same row
    m_note = new QLabel(this);
    m_note->setObjectName("connectionsNote");
    m_note->hide();
    bar->insertWidget(bar->indexOf(hint) + 2, m_note);

    m_tree = new RowTree(this);
    bar->insertWidget(foldAt, new TreeFoldButtons(m_tree, barRow, [this]() { foldAll(true); },
                                                  [this]() { foldAll(false); }));
    m_tree->setObjectName("connectionsTree");
    m_tree->setColumnCount(COL_COUNT);
    m_tree->setHeaderLabels(QStringList()
                            << tr("Device") << tr("Detail") << tr("Carries")
                            << tr("Target") << tr("IP") << tr("U") << tr("Mode")
                            << tr("Input") << tr("Profile") << tr("Feedback") << tr("PT") << tr("P"));
    {
        const char *tips[COL_COUNT - COL_OUTPUT] = {
            QT_TR_NOOP("Target: where this universe goes -- the node's IP, broadcast or "
                       "multicast for a network protocol, the device for USB and MIDI. P "
                       "beside it says the protocol, U the universe at the far end. ⚠ in "
                       "red: it cannot be reached now (hover the cell for why)"),
            QT_TR_NOOP("Where it is sent: the node's IP (Art-Net), the unicast address or "
                       "multicast (sACN)"),
            QT_TR_NOOP("The universe on the far end: net:subnet:universe (Art-Net), the sACN "
                       "universe"),
            QT_TR_NOOP("Transmit mode (Art-Net, sACN), or the MIDI output mode"),
            QT_TR_NOOP("Input: the protocol and interface this universe listens to, with "
                       "its Art-Net universe or MIDI channel"),
            QT_TR_NOOP("The input profile on that input"),
            QT_TR_NOOP("Feedback: where values are sent back to, with its address"),
            QT_TR_NOOP("Passthrough: input forwarded straight to the output"),
            QT_TR_NOOP("Protocol, one letter: A Art-Net, S sACN, W WLED, U USB DMX, M MIDI, "
                       "O OSC, L OLA, B Loopback. Click to change it; hover a letter for the name"),
        };
        for (int c = COL_OUTPUT; c < COL_COUNT; c++)
            m_tree->headerItem()->setToolTip(c, tr(tips[c - COL_OUTPUT]));
    }
    /* Extended selection so several universes can be retargeted in one go --
       the ArtNet block-patch case, where sixteen universes leave by one node
       on consecutive ports. Every single-row action keeps working on the row
       under the pointer, NOT on the selection: right-clicking one row while
       twelve are selected must not quietly act on twelve. Only the explicitly
       plural actions (patch, unpatch, retarget N selected universes) read the
       selection, and each says the count in its own name before it does
       anything. */
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setAlternatingRowColors(true);
    m_tree->setRootIsDecorated(true);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(COL_NAME, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(COL_DETAIL, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(COL_CARRIES, QHeaderView::Stretch);
    for (int c = COL_OUTPUT; c < COL_COUNT; c++)
        m_tree->header()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_tree->header()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree->header(), &QHeaderView::customContextMenuRequested,
            this, &ConnectionsTree::slotHeaderMenu);
    /* By universe, a click on a column's header sorts the universes by it
       ("columns should be sortable .. specifically IP"): again for the
       other way, a third time for number order. The wiring is a signal
       path, in its own order: no sort there. */
    m_sortColumn = QSettings().value(QStringLiteral("connections/sortColumn"), -1).toInt();
    if (m_sortColumn < -1 || m_sortColumn >= COL_COUNT)
        m_sortColumn = -1;
    m_sortDescending = QSettings().value(QStringLiteral("connections/sortDescending"), false).toBool();
    m_tree->header()->setSectionsClickable(true);
    connect(m_tree->header(), &QHeaderView::sectionClicked, this, &ConnectionsTree::slotHeaderClicked);
    connect(m_tree, SIGNAL(itemChanged(QTreeWidgetItem *, int)),
            this, SLOT(slotItemChanged(QTreeWidgetItem *, int)));
    /* Only a row's name is edited in place ("clicking to edit the text should
       only work on the device .. not on detail or carries"): those two are
       what the row IS, worked out from the patch, not text to type over. */
    class NoEdit : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;
        QWidget *createEditor(QWidget *, const QStyleOptionViewItem &, const QModelIndex &) const override
        {
            return nullptr;
        }
    };
    for (int c = COL_DETAIL; c < COL_COUNT; c++)
        m_tree->setItemDelegateForColumn(c, new NoEdit(m_tree));
    /* By universe, the patch columns are a grid to set many universes up
       quickly ("I really miss the ability to edit fields in a grid"): a
       click on a selected row's cell edits it, through the same form as the
       pane beside the list. */
    foreach (int c, QList<int>() << COL_OUTPUT << COL_PROTO << COL_IP << COL_U << COL_MODE
                                 << COL_INPUT << COL_PROFILE << COL_PT)
        m_tree->setItemDelegateForColumn(c, new PatchCellDelegate(this, m_tree));
    applyUniverseColumns();
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, SIGNAL(customContextMenuRequested(QPoint)),
            this, SLOT(slotContextMenu(QPoint)));
    /* A click on the selected row, or F2, edits in place; so does a
       double-click on a universe row (slotItemDoubleClicked(): the cell
       under it, never a window -- the pane beside the list is the
       universe's editor). Not a view trigger: on a read-only cell it must
       do nothing. */
    m_tree->setEditTriggers(QAbstractItemView::SelectedClicked | QAbstractItemView::EditKeyPressed);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &ConnectionsTree::slotItemDoubleClicked);
    /* Beside it, what the selected universe is sending ("it would be nice to
       see what's being sent out on a U if selected on the right hand side"). */
    m_output = new UniverseOutputView(m_doc, this);
    m_output->setObjectName("connectionsOutput");
    QScrollArea *outScroll = new QScrollArea(this);
    outScroll->setWidget(m_output);
    outScroll->setWidgetResizable(false);
    /* No floor of its own: layoutSide() gives it four columns or more, or
       none (its handle brings it back), so the page still narrows. */
    outScroll->setMinimumWidth(1);
    m_output->resize(m_output->sizeHint());
    /* Between them, the selected universe's connection -- where it goes,
       its input and feedback -- to read and change in place ("could just
       open the settings for a U when selecting it from the left hand
       side"): the list, its settings, then the DMX grid ("put the DMX
       address grid to the right and the settings in the middle"). */
    m_connPane = ConnectionEditor::createPane(m_doc, this);
    connect(m_connPane, &ConnectionEditor::changed, this, &ConnectionsTree::refresh);
    connect(m_connPane, &ConnectionEditor::footerNote, this, &ConnectionsTree::postNote);
    connect(m_connPane, &ConnectionEditor::showOutputRequested, this,
            [this](quint32 universe, const QString &legId) {
        InputOutputMap *iom = m_doc->inputOutputMap();
        ConnectionEditor::LegPick pick = ConnectionEditor::PickAuto;
        int index = -1;
        if (iom == nullptr || ConnectionEditor::findLeg(iom->universe(universe), legId, &pick, &index) == false)
            return;
        m_connPane->setLeg(universe, pick, index);
        m_paneStack->setCurrentWidget(m_connPane);
        const QList<QTreeWidgetItem *> all = m_tree->findItems(QString(), Qt::MatchContains | Qt::MatchRecursive);
        for (QTreeWidgetItem *it : all)
            if (it->data(COL_NAME, ROLE_LEGID).toString() == legId)
            {
                const QSignalBlocker b(m_tree);
                m_tree->setCurrentItem(it);
                break;
            }
    });
    /* A WLED set up (or not) after its patch: the universe's Output says so. */
    if (WledConfigCheck *check = WledConfigCheck::instance())
        connect(check, &WledConfigCheck::writeChanged, this, [this]() {
            if (m_byUniverse != nullptr && m_byUniverse->isChecked())
                refresh();
        });
    /* An OLA node read (or changed): the universe's Output says what is wrong there. */
    if (OlaNodeCheck *ola = OlaNodeCheck::instance())
        connect(ola, &OlaNodeCheck::changed, this, [this]() {
            if (m_byUniverse != nullptr && m_byUniverse->isChecked())
                refresh();
        });
    m_panePlaceholder = new QLabel(tr("Select a universe on the left to see and change where "
                                      "it goes."), this);
    m_panePlaceholder->setObjectName(QStringLiteral("connectionsPanePlaceholder"));
    m_panePlaceholder->setWordWrap(true);
    m_panePlaceholder->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_panePlaceholder->setMargin(8);
    m_panePlaceholder->setStyleSheet(QStringLiteral("QLabel { color: #8a8e99; }"));
    m_paneStack = new QStackedWidget(this);
    m_paneStack->setObjectName(QStringLiteral("connectionsPaneStack"));
    m_paneStack->addWidget(m_panePlaceholder);
    m_paneStack->addWidget(m_connPane);
    /* At Student the wiring is read, not changed (WORKSPACE_LEVELS.md §2,
       Connections): the universe's pane greyed with its values in view,
       the undo and test buttons greyed, nothing edited in place, and the
       right-click a read-only menu (readOnlyMenu()). Rescan stays: it
       changes nothing, and finds the interface a student just plugged in. */
    ShowLevel::instance()->bind(m_connPane, QStringLiteral("connections.edit"));
    ShowLevel::instance()->bind(m_undo, QStringLiteral("connections.edit"));
    ShowLevel::instance()->bind(m_testButton, QStringLiteral("connections.test"));
    connect(ShowLevel::instance(), &ShowLevel::changed, this, &ConnectionsTree::applyLevel);
    applyLevel();
    /* Its own minimum height would hold the whole page tall; it scrolls.
       Its width: its fields' (layoutSide()). */
    m_paneStack->setMinimumSize(340, 1);
    outScroll->setMinimumHeight(1);
    m_universeSplit = new QSplitter(Qt::Horizontal, this);
    m_universeSplit->setObjectName(QStringLiteral("connectionsUniverseSplit"));
    m_universeSplit->addWidget(m_paneStack);
    m_universeSplit->addWidget(outScroll);
    m_universeSplit->setCollapsible(0, false);
    m_universeSplit->setStretchFactor(0, 1);
    m_universeSplit->setStretchFactor(1, 0);
    m_outScroll = outScroll;
    /* The grid lays its channels out as many to a row as its width holds:
       on a narrow window it is the grid that gives way, never the
       settings. */
    outScroll->viewport()->installEventFilter(new GridWidthFollower(m_output, outScroll));
    /* Output's width follows the list's (fitOutputColumn()). */
    class OutputWidthFollower : public QObject
    {
    public:
        OutputWidthFollower(ConnectionsTree *ct) : QObject(ct), m_ct(ct) {}
        bool eventFilter(QObject *watched, QEvent *ev) override
        {
            if (ev->type() == QEvent::Resize)
                m_ct->fitOutputColumn();
            return QObject::eventFilter(watched, ev);
        }
    private:
        ConnectionsTree *m_ct;
    };
    m_tree->viewport()->installEventFilter(new OutputWidthFollower(this));
    m_side = new QStackedWidget(this);
    m_side->addWidget(m_universeSplit);
    m_outputPage = m_universeSplit;
    /* Search above the list, as Fixtures, Build and the Show Tree have
       ("Connections needs a search bar like the rest do"): a node's name or
       IP, a universe, a protocol. The columns on screen are searched, but
       not Carries, and a row shows whole under a match, so a device found
       shows its ports. */
    QWidget *listPane = new QWidget(this);
    QVBoxLayout *listLay = new QVBoxLayout(listPane);
    listLay->setContentsMargins(0, 0, 0, 0);
    listLay->setSpacing(2);
    m_search = new QLineEdit(listPane);
    m_search->setObjectName(QStringLiteral("connectionsSearch"));
    m_search->setProperty("patchLockKeep", true);   // filters the list; edits nothing
    m_search->setPlaceholderText(tr("Search connections…"));
    m_search->setClearButtonEnabled(true);
    m_search->setToolTip(tr("Show only the rows with these words: a device's name or IP, "
                            "a universe, a protocol. ⌘F comes here."));
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &text) {
        /* Cleared: rebuilt, so the branches open are the ones you had
           open, not the ones the search opened. */
        if (text.trimmed().isEmpty())
            refresh();
        applySearch();
    });
    listLay->addWidget(m_search);
    listLay->addWidget(m_tree, 1);
    // ⌘F: to the search, as ⌘F finds in Fixtures, Build and the Show Tree.
    QShortcut *findSc = new QShortcut(QKeySequence::Find, this);
    findSc->setObjectName(QStringLiteral("connectionsFind"));
    findSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findSc, &QShortcut::activated, this, [this]() {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });

    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    m_outerSplit = split;
    split->addWidget(listPane);
    split->addWidget(m_side);
    split->setCollapsible(1, false);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    lay->addWidget(split, 1);           // every spare pixel goes to the list
    /* Dragged by hand: kept, not laid out again on the next resize. */
    connect(split, &QSplitter::splitterMoved, this, [this]() { m_userSplit = true; });
    connect(m_universeSplit, &QSplitter::splitterMoved, this, [this]() {
        m_userSplit = true;
        showGridBars(m_universeSplit);
    });
    /* Recorded as it happens: see m_selectionOrder. A rebuild clears and
       restores the same selection, which must not reshuffle it. */
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        if (!m_rebuilding)
            syncSelectionOrder();
    });
    /* By universe: a universe's output rows folded away by hand stay so
       across the rebuild every few seconds; open by default. */
    connect(m_tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *it) {
        if (m_rebuilding == false && it != nullptr && it->childCount() > 0
                && it->child(0)->data(COL_NAME, ROLE_KIND).toInt() == KIND_OUTPUT_LEG)
            m_foldedUniverses.insert(it->data(COL_NAME, ROLE_UNIVERSE).toUInt());
    });
    connect(m_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *it) {
        if (m_rebuilding == false && it != nullptr)
            m_foldedUniverses.remove(it->data(COL_NAME, ROLE_UNIVERSE).toUInt());
    });
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        if (m_rebuilding)
            return;                 // a rebuild reselects; keep what is shown
        QTreeWidgetItem *it = m_tree->currentItem();
        if (it == nullptr || !it->isSelected())
            return;
        const int kind = it->data(COL_NAME, ROLE_KIND).toInt();
        if (m_showControlPanel != nullptr
                && (kind == KIND_SHOWCONTROL || kind == KIND_SHOWCONTROL_BRANCH || kind == KIND_SURFACE
                    || (kind == KIND_NOTE && it->data(COL_NAME, ROLE_PLUGIN).toString() == QLatin1String("surfaces"))))
        {
            m_side->setCurrentWidget(m_showControlPanel);
            const QVariant bu = it->data(COL_NAME, ROLE_UNIVERSE);
            emit surfaceBoardPicked(kind == KIND_SURFACE && bu.isValid() && bu.toUInt() != Universe::invalid()
                                    ? bu.toUInt() : UINT_MAX);
            emit showControlRowSelected(kind == KIND_SHOWCONTROL
                                        ? it->data(COL_NAME, ROLE_PLUGIN).toString()
                                        : kind == KIND_SHOWCONTROL_BRANCH ? QString()
                                        : QStringLiteral("surfaces"));
            return;
        }
        m_side->setCurrentWidget(m_outputPage);
        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() && uv.toUInt() != Universe::invalid())
            m_output->setUniverse(uv.toUInt());
        showConnectionOf(it);
    });

    /* Art-Net nodes announce themselves roughly once a second, so a node that
       is powered on (or off) mid-session should appear (or stop being current)
       without the operator hunting for a rescan button. Five seconds is slow
       enough to be invisible and fast enough to feel live. */
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(5000);
    connect(m_refreshTimer, SIGNAL(timeout()), this, SLOT(refresh()));
    /* Deliberately NOT started here -- showEvent() owns the timer, so a
       hidden tab costs nothing. */

    /* An output going into or out of trouble shows within a moment rather
       than at the next five-second tick -- coalesced, since one dead node
       can take many universes with it at once. Only while on screen. */
    m_problemRefresh = new QTimer(this);
    QTimer *problemRefresh = m_problemRefresh;
    problemRefresh->setSingleShot(true);
    problemRefresh->setInterval(250);
    connect(problemRefresh, SIGNAL(timeout()), this, SLOT(refresh()));
    /* By name (see App: on Windows QLCIOPlugin's signal has no single
       exporting DLL, and a member-pointer connection never fires there). */
    if (m_doc != NULL && m_doc->ioPluginCache() != NULL)
    {
        foreach (QLCIOPlugin *plugin, m_doc->ioPluginCache()->plugins())
            connect(plugin, SIGNAL(targetProblemsChanged()), this, SLOT(slotTargetProblemsChanged()));
    }

    /* Live input. Devices is the tab you are on when asking "is that surface
       actually sending anything", and it was the only Connections page that
       could not answer -- the Universes page prints a readout, this had no
       input hookup at all. Tinting the universe row says
       it in the place the question is being asked. */
    if (m_doc->inputOutputMap() != NULL)
    {
        connect(m_doc->inputOutputMap(),
                SIGNAL(inputValueChanged(quint32,quint32,uchar)),
                this, SLOT(slotInputActivity(quint32,quint32,uchar)));
        /* A device coming or going (a controller asleep or back) shows at
           once, not at the next five-second tick. */
        connect(m_doc->inputOutputMap(), SIGNAL(offlinePatchesChanged()),
                this, SLOT(slotTargetProblemsChanged()));
        connect(m_doc->inputOutputMap(), SIGNAL(pluginConfigurationChanged(QString,bool)),
                this, SLOT(slotTargetProblemsChanged()));
        connect(m_doc->inputOutputMap(), SIGNAL(inputSlotChanged(quint32)),
                this, SLOT(slotTargetProblemsChanged()));
        /* A line patched here or anywhere (the bench, 2026-11-27: patching
           the APC64's first port left the list as it was), and a board set
           up by itself: the list follows at once. */
        connect(m_doc->inputOutputMap(), SIGNAL(inputPatchChanged(quint32)),
                this, SLOT(slotTargetProblemsChanged()));
        connect(m_doc->inputOutputMap(), SIGNAL(profileChanged(quint32,QString)),
                this, SLOT(slotTargetProblemsChanged()));
        if (m_doc->surfaceSetup() != nullptr)
            connect(m_doc->surfaceSetup()->autoPatch(), &SurfaceAutoPatch::devicesChanged,
                    this, &ConnectionsTree::slotTargetProblemsChanged);
    }
    // A plugged-in device under Control surfaces: one click, its menu.
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) {
        if (item == nullptr || item->data(COL_NAME, ROLE_KIND).toInt() != KIND_SURFACE_DEVICE)
            return;
        if (QMenu *m = surfaceDeviceMenu(item))
        {
            m->setAttribute(Qt::WA_DeleteOnClose);
            m->popup(QCursor::pos());
        }
    });
    m_activityTimer = new QTimer(this);
    m_activityTimer->setSingleShot(true);
    connect(m_activityTimer, SIGNAL(timeout()), this, SLOT(slotActivityTimeout()));

    m_since->start();
    refresh();
}

/** Tint every row belonging to the universe that just received input.
 *
 *  A universe can occupy several rows at once -- one per output leg, plus a
 *  feedback row under whichever line carries it -- and the input arrived at
 *  the universe, not at any one of them. Lighting all of them is the honest
 *  answer; picking one would be inventing a relationship.
 */
void ConnectionsTree::slotTargetProblemsChanged()
{
    if (isVisible() && m_problemRefresh != nullptr)
        m_problemRefresh->start();
}

void ConnectionsTree::slotInputActivity(quint32 universe, quint32 channel,
                                        uchar value)
{
    /* Free when the tab is not on screen, which is most of the time and every
       MIDI event during a show. */
    if (isVisible() == false)
        return;

    const QString tip = tr("Input active — channel %1 = %2").arg(channel).arg(value);
    bool found = false;
    QList<QTreeWidgetItem *> stack;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        stack << m_tree->topLevelItem(i);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() && uv.toUInt() == universe)
        {
            it->setBackground(COL_DETAIL, QBrush(QColor(66, 133, 244, 150)));
            it->setToolTip(COL_DETAIL, tip);
            found = true;
        }
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);
    }

    if (found == false)
        return;

    m_activeUniverses.insert(universe);
    /* Restarted on every event, so a stream of MIDI holds the tint steady
       instead of strobing it. */
    m_activityTimer->start(300);
}

void ConnectionsTree::slotActivityTimeout()
{
    if (m_activeUniverses.isEmpty())
        return;

    QList<QTreeWidgetItem *> stack;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        stack << m_tree->topLevelItem(i);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() && m_activeUniverses.contains(uv.toUInt()))
        {
            /* Back to no tint rather than to a remembered one: refresh()
               owns the row's normal appearance and may have rebuilt it
               underneath us in the meantime. */
            it->setBackground(COL_DETAIL, QBrush());
            it->setToolTip(COL_DETAIL, QString());
        }
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);
    }
    m_activeUniverses.clear();
}

bool ConnectionsTree::s_arrivalScanEnabled = true;

void ConnectionsTree::setArrivalScanEnabled(bool enable)
{
    s_arrivalScanEnabled = enable;
}

bool ConnectionsTree::arrivalScanEnabled()
{
    return s_arrivalScanEnabled;
}

void ConnectionsTree::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    /* The pane's Slot may have been set on the Universes toolbar meanwhile. */
    if (m_connPane != nullptr)
        m_connPane->reloadIfClean();

    /* The constructor may have run at startup, minutes before anyone opened
       this tab, so "how long have we been searching" has to be measured from
       here or the amber banner is already expired on arrival. */
    if (m_shownOnce == false)
    {
        m_shownOnce = true;
        m_since->restart();
    }

    /* One poll on first arrival, so an unpatched interface has had a chance
       to answer before the operator concludes it is empty -- but only an
       arrival the operator made: not the tab a show reopens on at startup,
       nor a headless run (pb3: those broadcast ArtPoll onto a show network
       with nothing patched), nor the window coming back from minimised
       (a spontaneous show). */
    if (m_arrivalPolled == false && s_arrivalScanEnabled && ev->spontaneous() == false)
    {
        m_arrivalPolled = true;
        slotRescan();
    }
    else
    {
        refresh();
    }

    m_refreshTimer->start();
}

bool ConnectionsTree::setTestMode(bool on)
{
    QString why;
    TestChannels *t = m_doc->testChannels();
    const bool done = t->setOn(on, &why);
    if (!done)
    {
        // Said in the banner, not a window: why Test is not allowed now.
        m_testBanner->setText(why);
        m_testBanner->show();
        QTimer::singleShot(15000, this, [this]() {
            if (!m_doc->testChannels()->isOn())
                m_testBanner->hide();
        });
    }
    else
    {
        updateTestBanner();
    }
    m_testButton->setChecked(t->isOn());
    m_output->setTestMode(t->isOn());
    return done;
}

void ConnectionsTree::updateTestBanner()
{
    TestChannels *t = m_doc->testChannels();
    // The engine ended it (the e-stop, Operate, a new show): the button follows.
    m_testButton->setChecked(t->isOn());
    m_output->setTestMode(t->isOn());
    if (t->isOn())
    {
        m_testBanner->setText(t->bannerText());
        m_testBanner->show();
    }
    else if (!t->endedBecause().isEmpty())
    {
        // Ended by itself (the patch moved under it): said, until it is turned on again.
        m_testBanner->setText(t->endedBecause());
        m_testBanner->show();
    }
    else
    {
        m_testBanner->hide();
    }
}

void ConnectionsTree::hideEvent(QHideEvent *ev)
{
    // Leaving the tab ends Test mode: nothing is held behind the operator's back.
    if (m_doc != nullptr && m_doc->testChannels() != nullptr && m_doc->testChannels()->isOn())
        m_doc->testChannels()->setOn(false);
    m_refreshTimer->stop();
    /* "New" means new since you last looked. Leaving the tab is the natural
       end of looking; anything still unpatched next time is just unpatched. */
    m_newLines.clear();
    QWidget::hideEvent(ev);
}

void ConnectionsTree::slotUndoAvailabilityChanged()
{
    if (m_undo == NULL || m_doc->inputOutputMap() == NULL)
        return;
    PatchUndo *pu = m_doc->inputOutputMap()->patchUndo();
    if (pu == NULL)
        return;

    m_undo->setEnabled(pu->canUndo());
    /* The label names the specific change, so the button says what pressing it
       will actually put back rather than making the operator remember. */
    m_undo->setToolTip(pu->canUndo()
        ? tr("Put back: %1").arg(pu->summary())
        : tr("Nothing to undo. Covers patch changes only — not adding or "
             "removing universes."));
}

/** The button routes through InputOutputManager's action rather than doing the
 *  work itself: one confirmation, one set of surfaces refreshed afterwards,
 *  and no way for the three tabs to drift apart on either. */
void ConnectionsTree::slotUndoPatch()
{
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->slotUndoPatch();
}

/** Ask every plugin to go looking, then redraw.
 *
 *  QLCIOPlugin::rescan() is the existing hot-plug hook -- USB plugins
 *  re-enumerate, and ArtNet sends one ArtPoll per interface INCLUDING the
 *  interfaces with nothing patched, which are the ones its periodic poll
 *  never touches. Plugins that have nothing to re-examine inherit a no-op.
 */
void ConnectionsTree::slotRescan()
{
    IOPluginCache *cache = m_doc->ioPluginCache();
    if (cache != NULL)
    {
        foreach (QLCIOPlugin *plugin, cache->plugins())
        {
            if (plugin != NULL)
                plugin->rescan();
        }
    }

    probeUnheardTargets();
    refresh();
}

/** Ask every address we believe in, but have never heard from, whether it is
 *  there.
 *
 *  Discovery is broadcast-shaped, so it answers "what is on my segment" and
 *  cannot answer "is that node alive". A target on another subnet -- declared
 *  by hand, or named by a patch -- never sees a broadcast poll, so it sits
 *  amber and "not heard from" forever whether it is powered up or in a flight
 *  case. Probing each one directly is the difference between the tint meaning
 *  "no answer" and meaning "no question asked".
 *
 *  Only the ones we have NOT heard from: a node already answering broadcasts
 *  needs no unicast, and polling every known node individually would multiply
 *  the traffic this deliberately keeps low.
 */
void ConnectionsTree::probeUnheardTargets()
{
    IOPluginCache *cache = m_doc->ioPluginCache();
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (cache == NULL || iomap == NULL)
        return;

    foreach (QLCIOPlugin *plugin, cache->plugins())
    {
        if (plugin == NULL)
            continue;

        QSet<QString> heard;
        foreach (const QLCIOPlugin::Device &d, plugin->discoveredDevices())
            heard.insert(d.address);

        QSet<QString> wanted;

        /* Hand-declared targets. */
        foreach (const InputOutputMap::ManualTarget &mt, iomap->manualTargets())
        {
            if (mt.plugin == plugin->name())
                wanted.insert(mt.address);
        }

        /* Addresses a patch is aimed at. A workspace built on the rig and
           opened elsewhere is full of these, and they are the ones somebody is
           squinting at wondering whether the rig is plugged in. */
        foreach (Universe *uni, iomap->universes())
        {
            if (uni == NULL)
                continue;
            for (int i = 0; i < uni->outputPatchesCount(); i++)
            {
                OutputPatch *op = uni->outputPatch(i);
                if (op == NULL || op->plugin() == NULL
                        || op->plugin()->name() != plugin->name())
                    continue;
                const QString ip = op->getPluginParameters()
                                   .value("outputIP").toString();
                if (ip.isEmpty() == false)
                    wanted.insert(ip);
            }
        }

        foreach (const QString &addr, wanted)
        {
            if (heard.contains(addr) == false)
                plugin->probeTarget(addr);
        }
    }
}

ConnectionsTree::~ConnectionsTree()
{
    delete m_since;
}

QList<quint32> ConnectionsTree::universesOn(const QString &pluginName, quint32 line,
                                            bool output) const
{
    QList<quint32> list;
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return list;

    foreach (Universe *uni, iomap->universes())
    {
        if (output)
        {
            /* A universe may carry several output patches, so check them all
               rather than only index 0 -- otherwise a universe fanned out to
               two nodes shows under one of them and silently not the other. */
            for (int i = 0; i < uni->outputPatchesCount(); i++)
            {
                OutputPatch *op = uni->outputPatch(i);
                if (op != NULL && op->plugin() != NULL
                        && op->plugin()->name() == pluginName && op->output() == line)
                {
                    list << uni->id();
                    break;
                }
            }
        }
        else
        {
            InputPatch *ip = uni->inputPatch();
            if (ip != NULL && ip->plugin() != NULL
                    && ip->plugin()->name() == pluginName && ip->input() == line)
                list << uni->id();
        }
    }
    return list;
}

QList<quint32> ConnectionsTree::feedbackOn(const QString &pluginName,
                                           quint32 line) const
{
    QList<quint32> list;
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return list;

    foreach (Universe *uni, iomap->universes())
    {
        OutputPatch *fb = iomap->feedbackPatch(uni->id());
        if (fb != NULL && fb->plugin() != NULL
                && fb->plugin()->name() == pluginName && fb->output() == line)
            list << uni->id();
    }
    return list;
}

void ConnectionsTree::refresh()
{
    if (m_tree == NULL || m_doc == NULL)
        return;

    /* Never rebuild under someone's hands. The periodic refresh tears down
       every row, which destroys an open editor mid-word -- so renaming a target
       became a race against a five second timer.
       QAbstractItemView::state() would say this directly but is protected, so
       detect the editor by focus: an open item editor is a focused widget
       parented into the view.
       Excluding m_tree and its viewport themselves matters: the tree's own
       RESTING focus state after any right-click (context menu, then any
       modal dialog it opened) is the tree or its viewport having focus --
       not a child editor -- and every CRUD action here ends in refresh().
       Without this exclusion, that resting state matched the same
       ancestor check and silently skipped the rebuild right after almost
       every action, which is a very different bug from the one this guard
       exists to prevent: the row just never visibly updated at all,
       looking like the action itself had silently failed. Only an ACTUAL
       inline editor -- a QLineEdit parented deeper into the view than the
       viewport, created for an editable cell -- still blocks it. */
    QWidget *focus = QApplication::focusWidget();
    if (focus != NULL && focus != m_tree && focus != m_tree->viewport()
            && m_tree->isAncestorOf(focus))
        return;

    /* Nor while a menu or dialog is up ("I can't select and patch cause it
       jumps"): a right-click menu holds the row it was opened on, and a
       rebuild under it tore that row down, so Patch... acted on nothing.
       The next tick, or the action's own refresh, catches up. */
    if (QApplication::activePopupWidget() != NULL || QApplication::activeModalWidget() != NULL)
        return;

    if (m_byUniverse != NULL && m_byUniverse->isChecked())
    {
        buildUniverseList();
        return;
    }
    m_tree->setRootIsDecorated(true);           // the wiring is a tree

    /* Remember which branches are OPEN, keyed by full path, so the rebuild
       every five seconds restores exactly what was on screen.
       An earlier version saved the expanded set, matched it back with
       findItems() on the DISPLAY NAME, and then called expandToDepth() anyway
       -- so a closed branch reopened itself within five seconds and
       identically-named rows under different parents dragged each other open.
       Full paths fix both: they are unique, and they are compared against
       nothing but themselves.
       Not from a searched list: the search opened those branches, and
       clearing it brings back the ones that were open before. */
    if (m_populatedOnce && m_searchShown == false)
        rememberExpanded();

    /* ...and where you were and what you had picked. The rebuild every five
       seconds used to drop the selection and scroll back to the top, so a
       universe clicked a moment ago was gone, and the list jumped under the
       pointer. Kept by full path, like the open branches. */
    const QPoint scroll(m_tree->horizontalScrollBar()->value(),
                        m_tree->verticalScrollBar()->value());
    const QHash<QString, bool> folds = searchFolds();
    QSet<QString> selectedPaths;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
        selectedPaths.insert(itemPath(it));
    const QString currentPath = m_tree->currentItem() != NULL ? itemPath(m_tree->currentItem())
                                                             : QString();

    m_rebuilding = true;
    m_tree->clear();

    /* Root of everything below: a visible "this is all local to THIS
       machine" boundary, and the one place "add a protocol" belongs --
       right-clicking a specific protocol only works once that protocol
       already has a row, which "Show unused" deliberately withholds by
       default (see refresh()'s own comment on that below). This root
       always exists and is always right-clickable, checkbox or not. */
    QTreeWidgetItem *hostItem = new QTreeWidgetItem(m_tree);
    hostItem->setData(COL_NAME, ROLE_KIND, KIND_HOST);
    hostItem->setExpanded(true);

    const bool showAll = (m_showUnused != NULL && m_showUnused->isChecked());

    /* Which lines exist this time round, so the ones that were not here last
       time can be spotted. */
    QSet<QString> curLines;

    IOPluginCache *cache = m_doc->ioPluginCache();
    if (cache == NULL)
    {
        /* Bailing out with m_rebuilding still set would suppress
           slotItemChanged for the rest of the session -- inline renames would
           silently stop committing. */
        m_rebuilding = false;
        return;
    }

    /* "This Host" on its own said nothing useful -- once it had a real job
       (see the KIND_HOST comment above), it earned a real answer to "which
       machine, running what". The identity that actually matters when a
       show file was built somewhere else: which host this is, and which
       I/O plugins it has to work with (their versions, where a plugin
       reports one, live in its own pluginInfo() tooltip already -- shown
       here is just which ones exist to try). */
    {
        const QString hostName = QHostInfo::localHostName();
        hostItem->setText(COL_NAME, hostName.isEmpty() ? tr("This Host") : hostName);

        QStringList pluginNames;
        foreach (QLCIOPlugin *p, cache->plugins())
            if (p != NULL)
                pluginNames << displayPluginName(p->name());
        hostItem->setText(COL_DETAIL,
            tr("qlcconsole %1 · %2 I/O plugin%3")
                .arg(APPVERSION).arg(pluginNames.count())
                .arg(pluginNames.count() == 1 ? QString() : QString("s")));

        setRowTooltip(hostItem, tr(
            "<b>%1</b><br>"
            "qlcconsole %2<br>"
            "Qt %3<br>"
            "%4<br><br>"
            "I/O plugins: %5")
                .arg(hostName.isEmpty() ? tr("(hostname unavailable)") : hostName)
                .arg(APPVERSION)
                .arg(QT_VERSION_STR)
                .arg(QSysInfo::prettyProductName())
                .arg(pluginNames.isEmpty() ? tr("none") : pluginNames.join(", ")));
    }

    /* Every universe with a pending output patch (see
       OutputPatch::isPending()), grouped by which plugin and which missing
       interface identity it is waiting for -- computed up front so the
       per-plugin loop below can give each group a row right where a real
       interface would sit, instead of the universe having nowhere to go
       until a separate, isolated pass at the very end. A protocol problem
       belongs on that protocol's own branch. */
    QMap<QString, QMap<QString, QList<Universe *> > > pendingByPluginThenInterface;
    QSet<quint32> pendingUniverseIds;
    QMap<QString, QMap<QString, QList<Universe *> > > absentInputsByPluginThenDevice;
    if (m_doc->inputOutputMap() != NULL)
    {
        foreach (Universe *u, m_doc->inputOutputMap()->universes())
        {
            if (u == NULL)
                continue;
            for (int i = 0; i < u->outputPatchesCount(); i++)
            {
                OutputPatch *op = u->outputPatch(i);
                if (op != NULL && op->isPending())
                {
                    // F3: a held patch with no name is "line N of <plugin>", never "None".
                    pendingByPluginThenInterface[op->pluginName()][op->deviceText()] << u;
                    pendingUniverseIds.insert(u->id());
                    break;   // one ghost row per universe is enough
                }
            }
            /* A device input kept while its device is away (a pad asleep,
               a MIDI surface unplugged): drawn as that device's line, not
               connected, under its plugin (InputOutputMap::
               followInputDevices()). */
            foreach (const Universe::OfflinePatch &rec, u->offlinePatches())
            {
                if (rec.tag != Universe::InputPatchTag || rec.uid.isEmpty())
                    continue;
                QLCIOPlugin *p = cache->plugin(rec.plugin);
                if (p == NULL || p->linesAreHardware() == false)
                    continue;
                absentInputsByPluginThenDevice[rec.plugin][rec.uid] << u;
                pendingUniverseIds.insert(u->id());
            }
        }
    }

    foreach (QLCIOPlugin *plugin, cache->plugins())
    {
        if (plugin == NULL)
            continue;

        QTreeWidgetItem *pitem = new QTreeWidgetItem(hostItem);
        pitem->setText(COL_NAME, displayPluginName(plugin->name()));
        /* What the plugin says about itself. It was written to be read -- the
           Detailed tab renders it in a browser pane -- and the protocol row is
           where somebody asks "what IS E1.31, and is it working", so hovering
           it should answer rather than sending them to another tab. Same
           source as that pane, so the two cannot disagree. */
        if (m_doc->inputOutputMap() != NULL)
        {
            const QString desc =
                m_doc->inputOutputMap()->pluginDescription(plugin->name());
            if (desc.isEmpty() == false)
                setRowTooltip(pitem, desc);
        }
        pitem->setData(COL_NAME, ROLE_KIND, KIND_PLUGIN);
        pitem->setData(COL_NAME, ROLE_PLUGIN, plugin->name());

        QList<QLCIOPlugin::Device> devices = plugin->discoveredDevices();

        const QStringList outLines = plugin->outputs();
        const QStringList inLines = plugin->inputs();
        const int lineCount = qMax(outLines.count(), inLines.count());

        for (int line = 0; line < lineCount; line++)
        {
            const QString label = line < outLines.count() ? outLines.at(line)
                                  : inLines.at(line);

            QList<quint32> outUnis = universesOn(plugin->name(), quint32(line), true);
            QList<quint32> inUnis = universesOn(plugin->name(), quint32(line), false);
            /* A line can carry nothing but feedback -- a MIDI control surface
               being lit is exactly that -- and counting only in/out patches
               filtered those lines out of the view entirely. */
            QList<quint32> fbUnis = feedbackOn(plugin->name(), quint32(line));

            int devicesHere = 0;
            foreach (const QLCIOPlugin::Device &d, devices)
                if (d.line == quint32(line))
                    devicesHere++;

            /* Hand-declared targets count as devices for the liveness test
               below. Without this a target typed onto an otherwise empty
               interface was stored, and then never drawn: the line carried no
               patch and nothing had been heard on it, so it was filtered out
               before the manual rows were ever reached, taking them with it.
               Declaring something and having it vanish is worse than not being
               able to declare it. */
            if (m_doc->inputOutputMap() != NULL)
            {
                foreach (const InputOutputMap::ManualTarget &mt,
                         m_doc->inputOutputMap()->manualTargets())
                {
                    if (mt.plugin != plugin->name())
                        continue;
                    const quint32 ml = mt.line < quint32(lineCount) ? mt.line : 0;
                    if (ml == quint32(line))
                        devicesHere++;
                }
            }

            /* A line that was not here on the last pass has just been plugged
               in. Only Art-Net implements discoveredDevices(), so a USB widget
               never counts as "something was heard on it" -- it arrives with
               nothing patched, fails the liveness test below, and vanishes
               into the hidden set at the exact moment its owner is standing
               there watching for it. Appearing IS the event; treat it as one.
               It stays visible while the tab is open (hideEvent re-baselines)
               so it does not blink out five seconds later. */
            const QString lineKey = plugin->name() + "|" + label;
            curLines.insert(lineKey);
            if (m_linesBaselined && m_knownLines.contains(lineKey) == false)
                m_newLines.insert(lineKey);
            const bool isNew = m_newLines.contains(lineKey);

            /* "Live" means something is patched to it or something was heard on
               it. An interface that is merely present is not interesting. */
            /* For a plugin whose lines ARE its hardware, existing is enough.
               The DMXKing was enumerated at startup -- the log shows the widget
               found, opened and its serial read -- and then hidden, because it
               had nothing patched and DMX USB has no discoveredDevices() to
               make it count as "heard". Newness could not save it either: it
               was already there when the tree took its first baseline. The
               liveness rule was written for protocols that synthesise a line
               per network interface, and those plugins had simply inherited
               it. */
            if (showAll == false && isNew == false
                    && m_pinnedLines.contains(lineKey) == false
                    && plugin->linesAreHardware() == false
                    && outUnis.isEmpty() && inUnis.isEmpty()
                    && fbUnis.isEmpty() && devicesHere == 0)
                continue;

            QTreeWidgetItem *litem = new QTreeWidgetItem(pitem);
            /* Name the NIC as well as the address. "172.18.2.17" says nothing
               about which cable that is; "vlan0" is the thing an operator can
               act on -- unplug it, check its link light, compare it against
               the switch port. Same "name (identity)" shape as the target
               rows below, and the address stays visible because it is what
               the patch actually stores. */
            const QString ifname = plugin->lineDescription(quint32(line),
                                                           line < outLines.count());
            /* An operator-supplied name wins over the NIC name: "FOH rack" is
               what they call it, "vlan0" is what the OS calls it, and the
               address stays visible either way because that is what the patch
               stores and what gets typed into a node's front panel. */
            const QString lalias = m_doc->inputOutputMap()
                ? m_doc->inputOutputMap()->lineAlias(plugin->name(), label)
                : QString();
            const QString lshown = lalias.isEmpty() ? ifname : lalias;
            litem->setText(COL_NAME, lshown.isEmpty()
                           ? label : tr("%1 (%2)").arg(lshown).arg(label));
            litem->setData(COL_NAME, ROLE_LINENAME, label);
            litem->setFlags(litem->flags() | Qt::ItemIsEditable);
            litem->setData(COL_NAME, ROLE_KIND, KIND_LINE);
            litem->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
            litem->setData(COL_NAME, ROLE_LINE, quint32(line));

            QStringList roles;
            if (line < outLines.count()) roles << tr("output");
            if (line < inLines.count()) roles << tr("input");
            /* Patches follow the network, not the interface (NetworkRoute):
               say which network this line puts them on. */
            const QString lineNet = NetworkRoute::networkForLine(label);
            litem->setText(COL_DETAIL, lineNet.isEmpty() ? roles.join(", ")
                : tr("%1 · network %2").arg(roles.join(", "), lineNet));

            /* Plugins already write a description of a line for their own
               config dialogs -- widget type and serial for DMX USB, the port
               and packet counters for Art-Net. It is the best answer available
               to "what IS this thing", and it was reachable only by opening a
               different dialog. */
            QStringList lineInfo;
            if (m_doc->inputOutputMap() != NULL)
            {
                /* The same per-line status the Detailed pane shows -- packet
                   counters, widget type, what the far end reported. */
                if (line < inLines.count())
                {
                    const QString in = m_doc->inputOutputMap()
                        ->inputPluginStatus(plugin->name(), quint32(line));
                    if (in.isEmpty() == false)
                        lineInfo << in;
                }
                if (line < outLines.count())
                {
                    const QString out = m_doc->inputOutputMap()
                        ->outputPluginStatus(plugin->name(), quint32(line));
                    if (out.isEmpty() == false)
                        lineInfo << out;
                }
            }
            if (lineInfo.isEmpty())
            {
                /* Fall back to what the plugin will say directly, so a plugin
                   the map has nothing on is not left with a blank row. */
                if (line < outLines.count())
                    lineInfo << plugin->outputInfo(quint32(line));
                if (lineInfo.isEmpty() && line < inLines.count())
                    lineInfo << plugin->inputInfo(quint32(line));
            }
            lineInfo.removeAll(QString());
            if (lineInfo.isEmpty() == false)
                setRowTooltip(litem, lineInfo.join("<br>"));

            const int total = outUnis.count() + inUnis.count() + fbUnis.count();
            litem->setText(COL_CARRIES, total == 0 ? tr("nothing patched")
                                                   : tr("%1 universes").arg(total));
            if (isNew)
            {
                litem->setText(COL_DETAIL, roles.isEmpty()
                    ? tr("just appeared")
                    : tr("%1 · just appeared").arg(roles.join(", ")));
                litem->setBackground(COL_NAME, QBrush(QColor(46, 125, 50, 40)));
            }

            /* Port rows, keyed by "node address|port address", so a universe
               can be filed under the port it is actually aimed at. */
            QHash<QString, QTreeWidgetItem *> portRows;
            /* Node rows synthesised for targets nothing has answered from. */
            QHash<QString, QTreeWidgetItem *> ghostNodes;
            /* Port rows under unheard targets, so a configured node has the
               same node -> port -> universe shape as a discovered one. */
            QHash<QString, QTreeWidgetItem *> ghostPorts;

            /* Devices heard on this line. Most plugins report none -- for a
               USB widget or a MIDI port the line already IS the device, and
               inventing a second level for it would only add depth. */
            /* A node can be heard more than once on one line -- it answers on
               every interface it has, and the replies arrive from different
               source addresses while carrying the same node identity. Key on
               what identifies the hardware, not on who delivered the packet. */
            InputOutputMap *iomapForAlias = m_doc->inputOutputMap();
            QSet<QString> seenDevices;
            /* Addresses alone, not the address|MAC key above: a hand-declared
               target has no MAC, so that key could never match and the manual
               row would sit next to the real one as a duplicate. */
            QSet<QString> seenAddresses;
            foreach (const QLCIOPlugin::Device &dev, devices)
            {
                if (dev.line != quint32(line))
                    continue;

                /* Our own console answers ArtPoll like any other node, so it
                   turns up as a device on its own interface -- "ArtNet ->
                   172.18.2.17 -> Q Light Controller Plus on 172.18.2.17".
                   That is just us looking in a mirror; the interface row
                   already represents this machine. */
                if (dev.address == label)
                    continue;

                const QString devKey = dev.address + "|" + dev.hardwareId;
                if (seenDevices.contains(devKey))
                    continue;
                seenDevices.insert(devKey);
                seenAddresses.insert(dev.address);

                QTreeWidgetItem *ditem = new QTreeWidgetItem(litem);
                const QString alias = iomapForAlias
                    ? iomapForAlias->targetAlias(dev.address) : QString();
                const QString shown = alias.isEmpty()
                    ? (dev.name.isEmpty() ? dev.address : dev.name) : alias;
                /* Always carry the address alongside the name. A name is what
                   an operator recognises; the address is what they have to
                   type into a node's front panel or a ping. Showing one
                   without the other means looking somewhere else. Display and
                   edit values differ deliberately, so the inline editor offers
                   the bare name rather than something with "(1.2.3.4)" glued
                   on that would be saved back verbatim. */
                ditem->setText(COL_NAME, shown == dev.address ? shown
                                   : tr("%1 (%2)").arg(shown).arg(dev.address));
                ditem->setData(COL_NAME, ROLE_ADDRESS, dev.address);
                ditem->setFlags(ditem->flags() | Qt::ItemIsEditable);
                ditem->setData(COL_NAME, ROLE_KIND, KIND_DEVICE);

                QStringList detail;
                /* What has to be done first goes first: a node heard but not
                   on any network this computer is on (a new one, still on its
                   factory address) cannot be patched to until its IP is set. */
                if (dev.attention.isEmpty() == false) detail << dev.attention;
                if (dev.address.isEmpty() == false) detail << dev.address;
                if (dev.hardwareId.isEmpty() == false) detail << dev.hardwareId;
                if (dev.detail.isEmpty() == false) detail << dev.detail;
                detail << (dev.rdmCapable ? tr("RDM") : tr("no RDM"));
                ditem->setText(COL_DETAIL, detail.join(" \u00b7 "));
                /* Same tint vocabulary as the universe rows: green means the
                   path is real, amber means it is only configured. Applied to
                   the node as well as its universes so availability reads at
                   the level someone actually asks about it -- "is that node
                   there", not "is that universe reachable". A node needing
                   attention is there but not usable yet: amber. */
                ditem->setBackground(COL_NAME, dev.attention.isEmpty()
                                     ? QBrush(QColor(46, 125, 50, 40))
                                     : QBrush(QColor(245, 166, 35, 40)));
                if (dev.attention.isEmpty() == false)
                    ditem->setForeground(COL_DETAIL, QBrush(QColor("#a06000")));
                setRowTooltip(ditem, propertyTooltip(
                    shown == dev.address ? dev.address
                                         : tr("%1 (%2)").arg(shown).arg(dev.address),
                    dev.properties));

                /* Ports can share a port address -- OLA advertises swOut=0 on
                   all four of its ports until they are configured. A packet
                   carries only the port address, so ports sharing one are
                   genuinely indistinguishable on the wire: anything sent to
                   that address reaches all of them. Say so on the row instead
                   of pretending the choice is meaningful, and file matches
                   under the FIRST such port. Keying the lookup without this
                   silently kept the LAST port, which is why patching to
                   "port 1" landed under "port 4". */
                QSet<quint32> seenPortAddr;
                for (int p = 0; p < dev.portLabels.count(); p++)
                {
                    const quint32 pa = p < dev.portUniverses.count()
                                       ? dev.portUniverses.at(p) : 0;
                    const bool shared = seenPortAddr.contains(pa);
                    seenPortAddr.insert(pa);

                    QTreeWidgetItem *pt = new QTreeWidgetItem(ditem);
                    pt->setText(COL_NAME, tr("port %1").arg(dev.portNumbers.value(p, p + 1)));
                    /* "port" is the socket on the box, numbered as the node
                       numbers it; "universe" is the Art-Net port-address it
                       listens to (the plugin's "ArtNet Universe"), as
                       net:subnet:universe. Two numbers, two names. */
                    const QString uniText = p < dev.portUniverses.count()
                        ? tr("universe %1").arg(portAddressText(pa)) : dev.portLabels.at(p);
                    pt->setText(COL_DETAIL, shared
                        ? tr("%1  (same address as an earlier port)").arg(uniText)
                        : uniText);
                    pt->setData(COL_NAME, ROLE_KIND, KIND_PORT);
                    pt->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                    pt->setData(COL_NAME, ROLE_LINE, quint32(line));
                    pt->setData(COL_NAME, ROLE_ADDRESS, dev.address);
                    if (p < dev.portUniverses.count())
                    {
                        pt->setData(COL_NAME, ROLE_PORTADDR, pa);
                        const QString key = QString("%1|%2").arg(dev.address).arg(pa);
                        if (portRows.contains(key) == false)
                            portRows.insert(key, pt);
                    }
                }
            }

            /* Targets declared by hand. Rendered with exactly the shape of a
               discovered node -- device > port > universe -- because from the
               operator's side it IS one: something at an address, with ports,
               carrying universes. The only honest difference is that nothing
               has answered from it, which the amber tint already says, so
               giving it a separate visual language would imply a distinction
               that does not exist once the node is plugged in.

               Discovery wins on a clash: once the real node answers, its live
               port list and firmware replace the typed-in guess rather than
               appearing beside it. */
            if (iomapForAlias != NULL)
            {
                foreach (const InputOutputMap::ManualTarget &mt,
                         iomapForAlias->manualTargets())
                {
                    if (mt.plugin != plugin->name())
                        continue;
                    /* A line index saved against a different set of NICs can
                       point past the end; show it rather than lose it. */
                    const quint32 mline = mt.line < quint32(lineCount) ? mt.line : 0;
                    if (mline != quint32(line))
                        continue;
                    if (seenAddresses.contains(mt.address))
                        continue;
                    seenAddresses.insert(mt.address);

                    QTreeWidgetItem *ditem = new QTreeWidgetItem(litem);
                    const QString alias = iomapForAlias->targetAlias(mt.address);
                    ditem->setText(COL_NAME, alias.isEmpty() ? mt.address
                                       : tr("%1 (%2)").arg(alias).arg(mt.address));
                    ditem->setText(COL_DETAIL,
                                   tr("%1 · declared by hand · not heard from")
                                   .arg(mt.address));
                    ditem->setData(COL_NAME, ROLE_KIND, KIND_DEVICE);
                    ditem->setData(COL_NAME, ROLE_ADDRESS, mt.address);
                    ditem->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                    ditem->setData(COL_NAME, ROLE_LINE, quint32(line));
                    ditem->setFlags(ditem->flags() | Qt::ItemIsEditable);
                    ditem->setBackground(COL_NAME, QBrush(QColor(160, 96, 0, 40)));

                    for (int p = 0; p < mt.ports.count(); p++)
                    {
                        const quint32 pa = mt.ports.at(p);
                        QTreeWidgetItem *pt = new QTreeWidgetItem(ditem);
                        pt->setText(COL_NAME, tr("port %1").arg(p + 1));
                        pt->setText(COL_DETAIL, tr("universe %1").arg(portAddressText(pa)));
                        pt->setData(COL_NAME, ROLE_KIND, KIND_PORT);
                        pt->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                        pt->setData(COL_NAME, ROLE_LINE, quint32(line));
                        pt->setData(COL_NAME, ROLE_ADDRESS, mt.address);
                        pt->setData(COL_NAME, ROLE_PORTADDR, pa);
                        const QString key = QString("%1|%2").arg(mt.address).arg(pa);
                        if (portRows.contains(key) == false)
                            portRows.insert(key, pt);
                    }
                }
            }

            /* Feedback is a patch to THIS line as much as an output is, so a
               universe fed back here gets a row here -- otherwise a MIDI line
               lighting a control surface shows an empty interface and the
               relationship is only visible as a note on some ArtNet row
               elsewhere. The same universe legitimately appears twice: once
               under the port its DMX leaves by, once under the line its
               feedback returns on. Those are two different cables. */
            foreach (quint32 fbId, fbUnis)
            {
                Universe *fu = m_doc->inputOutputMap()
                               ? m_doc->inputOutputMap()->universe(fbId) : NULL;
                if (fu == NULL)
                    continue;
                QTreeWidgetItem *fitem = new QTreeWidgetItem(litem);
                fitem->setText(COL_NAME, tr("%1: %2").arg(fu->id() + 1).arg(fu->name()));
                fitem->setText(COL_DETAIL, tr("feedback"));
                fitem->setFlags(fitem->flags() | Qt::ItemIsEditable);
                fitem->setData(COL_NAME, ROLE_KIND, KIND_UNIVERSE);
                fitem->setData(COL_NAME, ROLE_UNIVERSE, fbId);
                fitem->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                fitem->setData(COL_NAME, ROLE_LINE, quint32(line));
                fitem->setData(COL_NAME, ROLE_OUTPUT, true);
            }

            /* Universes as rows, not as a summary string: they are the thing
               you patch and unpatch, so they need to be selectable. */
            InputOutputMap *iomap = m_doc->inputOutputMap();
            for (int pass = 0; pass < 2; pass++)
            {
                const bool output = (pass == 0);
                foreach (quint32 uniId, output ? outUnis : inUnis)
                {
                    Universe *uni = iomap ? iomap->universe(uniId) : NULL;
                    if (uni == NULL)
                        continue;
                    /* A universe belongs under the port it physically leaves
                       by, not beside it: "which socket does universe 5 come
                       out of" is the question this view exists to answer.
                       Only output patches carry a target; inputs and patches
                       aimed at a broadcast address (or at a node we have not
                       heard from) have no port to sit under, so they stay on
                       the interface. */
                    QTreeWidgetItem *parentItem = litem;
                    QString targetText;
                    const bool oneWay = plugin->name() == QLatin1String("DDP");
                    if (output)
                    {
                        QString addr;
                        quint32 portAddr = 0;
                        if (patchTarget(uniId, plugin->name(), quint32(line),
                                        addr, portAddr))
                        {
                            QTreeWidgetItem *pr =
                                portRows.value(QString("%1|%2").arg(addr).arg(portAddr));
                            if (pr != NULL)
                            {
                                parentItem = pr;
                            }
                            else
                            {
                                /* Aimed at a node nothing has been heard from.
                                   The patch is real, so give the address a row
                                   of its own and hang the universe under it --
                                   the shape then matches a discovered node, and
                                   the difference between "configured" and
                                   "actually there" is a label rather than a
                                   different place in the tree. That difference
                                   is usually the thing being diagnosed: a
                                   universe under a silent node is precisely a
                                   node that is off, unplugged or misaddressed. */
                                QTreeWidgetItem *ghost = ghostNodes.value(addr);
                                if (ghost == NULL)
                                {
                                    ghost = new QTreeWidgetItem(litem);
                                    const QString galias = iomap
                                        ? iomap->targetAlias(addr) : QString();
                                    ghost->setText(COL_NAME, galias.isEmpty() ? addr
                                            : tr("%1 (%2)").arg(galias).arg(addr));
                                    ghost->setData(COL_NAME, ROLE_KIND, KIND_DEVICE);
                                    ghost->setData(COL_NAME, ROLE_ADDRESS, addr);
                                    ghost->setFlags(ghost->flags() | Qt::ItemIsEditable);
                                    /* Lead with the address, as a discovered
                                       node's row does, so both kinds of target
                                       read the same way and the only difference
                                       is whether it answered. */
                                    /* DDP is one way: a device it goes to
                                       never answers on it, so its silence
                                       says nothing -- not a warning. */
                                    if (oneWay)
                                        ghost->setText(COL_DETAIL,
                                            tr("%1 · sent by DDP, which doesn't answer back").arg(addr));
                                    else
                                    {
                                        ghost->setText(COL_DETAIL,
                                            tr("%1 · not heard from").arg(addr));
                                        ghost->setBackground(COL_NAME,
                                            QBrush(QColor(245, 166, 35, 40)));
                                        ghost->setForeground(COL_DETAIL,
                                                             QBrush(QColor("#a06000")));
                                    }
                                    ghostNodes.insert(addr, ghost);
                                }
                                /* Same three levels as a discovered node. A
                                   node we have heard from showed
                                   node -> port -> universe while a configured
                                   one showed node -> universe, so two things
                                   that are the same shape on the rig looked
                                   different here purely because one had
                                   answered. The port address is known from the
                                   patch, so there is no reason to flatten it. */
                                const QString gpKey =
                                    QString("%1|%2").arg(addr).arg(portAddr);
                                QTreeWidgetItem *gport = ghostPorts.value(gpKey);
                                if (gport == NULL)
                                {
                                    gport = new QTreeWidgetItem(ghost);
                                    /* Which socket on the box is not known --
                                       nothing has answered to say -- so no
                                       "port N" is invented from the address
                                       (that read "port 2" for universe 0:0:1
                                       while the patch said "port 1"). */
                                    gport->setText(COL_NAME,
                                        tr("universe %1").arg(portAddressText(portAddr)));
                                    gport->setData(COL_NAME, ROLE_KIND, KIND_PORT);
                                    gport->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                                    gport->setData(COL_NAME, ROLE_LINE, quint32(line));
                                    gport->setData(COL_NAME, ROLE_ADDRESS, addr);
                                    gport->setData(COL_NAME, ROLE_PORTADDR, portAddr);
                                    ghostPorts.insert(gpKey, gport);
                                }
                                parentItem = gport;
                            }
                        }
                    }

                    QTreeWidgetItem *uitem = new QTreeWidgetItem(parentItem);
                    uitem->setFlags(uitem->flags() | Qt::ItemIsEditable);
                    /* Name plus id: names are free-form and duplicated across
                       shows, and when someone is checking a patch against a
                       plot they need the authoritative number. */
                    uitem->setText(COL_NAME, tr("%1: %2").arg(uni->id() + 1)
                                                          .arg(uni->name()));
                    /* Show feedback and profile state on the row itself.
                       Both were previously only visible by opening the
                       per-universe editor, which meant the answer to "is LED
                       feedback actually wired up" required going somewhere
                       else. */
                    QStringList udetail;
                    udetail << (output ? tr("output") : tr("input"));
                    if (targetText.isEmpty() == false)
                        udetail << targetText;

                    /* Broadcast vs unicast changes what a patch means: a
                       broadcast target reaches every node on the segment and
                       has nothing to be "unreachable", while a unicast target
                       is a specific box that can be off. Same field, entirely
                       different diagnosis, so name it. */
                    if (output)
                    {
                        QString a;
                        quint32 pa = 0;
                        if (patchTarget(uniId, plugin->name(), quint32(line), a, pa))
                        {
                            const bool bcast = a.endsWith(QLatin1String(".255"))
                                               || a == QLatin1String("255.255.255.255");
                            udetail << (bcast ? tr("broadcast %1").arg(a) : tr("unicast"));
                        }
                        else if (plugin->supportsOutputTargets())
                        {
                            /* patchTarget() returning false here means no
                               target was ever set -- which for a protocol
                               that HAS a target concept IS the broadcast
                               default (see its own "broadcast: no single
                               node to sit under" comment), not merely
                               nothing worth saying. Leaving the row blank
                               read as if broadcast were an absence of
                               choice rather than the choice actually in
                               effect. */
                            udetail << broadcastText(label);
                        }

                        /* Transmit mode belongs on the row it applies to: it is
                           the difference between sending on change and sending
                           every tick, which is orders of magnitude of packet
                           rate, and it is set per patch rather than globally. */
                        for (int i = 0; i < uni->outputPatchesCount(); i++)
                        {
                            OutputPatch *op = uni->outputPatch(i);
                            if (op != NULL && op->plugin() != NULL
                                    && op->plugin()->name() == plugin->name()
                                    && op->output() == quint32(line))
                            {
                                const QMap<QString, QVariant> pp =
                                    op->getPluginParameters();
                                if (pp.contains("transmitMode"))
                                    udetail << pp.value("transmitMode").toString().toLower();
                                break;
                            }
                        }
                    }
                    if (output == false)
                    {
                        InputPatch *ip = uni->inputPatch();
                        if (ip != NULL && ip->profileName().isEmpty() == false)
                            udetail << tr("profile: %1").arg(ip->profileName());
                    }
                    /* Deliberately NOT naming the feedback transport here.
                       Writing "feedback: MIDI" on a row sitting under an
                       Art-Net port reads as though MIDI travels over Art-Net --
                       and since MIDI over a network is a real thing (RTP-MIDI),
                       that is a plausible misreading rather than a pedantic
                       one. The feedback relationship is shown where it
                       physically lives: as a row under the MIDI line itself. */
                    uitem->setText(COL_DETAIL, udetail.join(" \u00b7 "));
                    uitem->setData(COL_NAME, ROLE_KIND, KIND_UNIVERSE);
                    uitem->setData(COL_NAME, ROLE_UNIVERSE, uniId);
                    uitem->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                    uitem->setData(COL_NAME, ROLE_LINE, quint32(line));
                    uitem->setData(COL_NAME, ROLE_OUTPUT, output);

                    /* Colour by whether the path is complete, so a glance
                       separates "this will output" from "this is aimed at
                       something that has never answered". Kept as a background
                       tint rather than text colour: the row already uses text
                       colour for the over-512 warning, and two meanings on one
                       channel is how colour coding stops meaning anything. */
                    if (parentItem != litem && !oneWay)
                    {
                        const bool heard = (parentItem->parent() != NULL)
                            && ghostNodes.values().contains(parentItem->parent()) == false;
                        uitem->setBackground(COL_NAME, QBrush(heard
                            ? QColor(46, 125, 50, 40)      // reachable
                            : QColor(245, 166, 35, 40)));  // configured, silent
                    }

                    /* The usage figure the By universe rows show: how full the
                       universe is. A patch row without it answers "where does
                       this go" but not "is there anything in it". */
                    setCarriesFixtures(uitem, uniId);

                    int nfx = 0, nheads = 0, lastCh = 0;
                    foreach (Fixture *fx, m_doc->fixtures())
                    {
                        if (fx == NULL || !fx->isPatched() || fx->universe() != uniId)
                            continue;
                        nfx++;
                        nheads += qMax(1, fx->heads());
                        lastCh = qMax(lastCh, int(fx->address() + fx->channels()));
                    }

                    /* The row can only ever show the ONE patch it sits under.
                       A universe fanned out to three nodes therefore appears
                       three times, each row honestly describing its own leg
                       and none of them saying there are others -- which is
                       exactly the thing you want to know before unpatching
                       one. The tooltip is where the whole universe fits. */
                    QList<QPair<QString, QString> > uprops;
                    typedef QPair<QString, QString> Prop;
                    uprops << Prop(tr("Universe"), QString::number(uniId + 1));
                    uprops << Prop(tr("Name"), uni->name());
                    for (int oi = 0; oi < uni->outputPatchesCount(); oi++)
                    {
                        OutputPatch *op = uni->outputPatch(oi);
                        if (op == NULL)
                            continue;
                        const QMap<QString, QVariant> pp = op->getPluginParameters();
                        QString where;
                        if (NetworkRoute::isAddressIdentity(op->outputName())
                                && ConnectionEditor::kindOf(op->plugin()) == ConnectionEditor::KindTargets)
                        {
                            /* The far end only: this computer's own interface
                               address says nothing about where it goes. */
                            where = QString("%1: %2").arg(op->pluginName(),
                                pp.contains("outputIP") ? pp.value("outputIP").toString()
                                                        : broadcastText(op->outputName(), op->pendingNetwork()));
                        }
                        else
                        {
                            where = QString("%1: %2").arg(op->pluginName())
                                        .arg(op->outputName());
                            if (pp.contains("outputIP"))
                                where += tr(" → %1").arg(pp.value("outputIP").toString());
                        }
                        if (pp.contains("outputUni"))
                            where += tr(" universe %1").arg(portAddressText(pp.value("outputUni").toUInt()));
                        uprops << Prop(uni->outputPatchesCount() > 1
                                       ? tr("Output %1").arg(oi + 1) : tr("Output"),
                                       where);
                    }
                    if (uni->outputPatchesCount() == 0)
                        uprops << Prop(tr("Output"), tr("none"));
                    if (uni->inputPatch() != NULL)
                    {
                        uprops << Prop(tr("Input"),
                                       QString("%1: %2")
                                           .arg(uni->inputPatch()->pluginName())
                                           .arg(uni->inputPatch()->inputName()));
                        if (uni->inputPatch()->profileName().isEmpty() == false)
                            uprops << Prop(tr("Profile"),
                                           uni->inputPatch()->profileName());
                    }
                    if (uni->feedbackPatch() != NULL)
                        uprops << Prop(tr("Feedback"),
                                       QString("%1: %2")
                                           .arg(uni->feedbackPatch()->pluginName())
                                           .arg(uni->feedbackPatch()->outputName()));
                    uprops << Prop(tr("Fixtures"), QString::number(nfx));
                    if (nheads != nfx)
                        uprops << Prop(tr("Heads"), QString::number(nheads));
                    uprops << Prop(tr("Channels used"),
                                   tr("%1 of 512").arg(lastCh));
                    setRowTooltip(uitem, propertyTooltip(
                        tr("%1: %2").arg(uniId + 1).arg(uni->name()), uprops));
                }
            }
        }
        /* A patch pending on THIS plugin (see OutputPatch::isPending()) has
           no real line to hang off -- that is the whole reason it is
           pending -- so give it a ghost one anyway, shaped exactly like a
           real interface row, marked as an error, right where a real one
           would sit. Before the emptiness check below: a protocol with
           nothing BUT pending patches must not have pitem deleted out from
           under the rows just added to it. */
        if (pendingByPluginThenInterface.contains(plugin->name()))
        {
            const QMap<QString, QList<Universe *> > &byIface =
                pendingByPluginThenInterface.value(plugin->name());
            for (QMap<QString, QList<Universe *> >::const_iterator it = byIface.constBegin();
                 it != byIface.constEnd(); ++it)
            {
                QTreeWidgetItem *ghostLine = new QTreeWidgetItem(pitem);
                ghostLine->setText(COL_NAME, it.key());
                QString ghostNet, heldWhy, deviceWhy;
                bool byConnection = false;
                foreach (Universe *u, it.value())
                    for (int i = 0; i < u->outputPatchesCount(); i++)
                        if (u->outputPatch(i) != NULL && u->outputPatch(i)->isPending())
                        {
                            if (ghostNet.isEmpty())
                                ghostNet = u->outputPatch(i)->pendingNetwork();
                            if (heldWhy.isEmpty())
                            {
                                heldWhy = u->outputPatch(i)->heldReason();
                                byConnection = u->outputPatch(i)->heldByConnection();
                            }
                            if (deviceWhy.isEmpty())
                                deviceWhy = u->outputPatch(i)->reconnectHeld();
                        }
                /* Held by the rig network gate (InputOutputMap::
                   transmitGateActive()): the line may well be right here,
                   it is just not on one of the show's rig networks, or this
                   computer sends no DMX on its connection. */
                /* Held off a USB interface (reviews 11-12): the row is named
                   after the device it was patched to, and says why. */
                ghostLine->setText(COL_DETAIL, deviceWhy.isEmpty() == false
                    ? tr("kept off — %1").arg(deviceWhy)
                    : byConnection
                    ? tr("held: %1 (Settings ▸ Network ▸ Send DMX on)").arg(heldWhy)
                    : heldWhy.isEmpty() == false
                    ? tr("held: %1 — kept, resumes on the rig network").arg(heldWhy)
                    : ghostNet.isEmpty()
                    ? tr("not present — kept, will reconnect")
                    : tr("network %1 not present — kept, will reconnect").arg(ghostNet));
                const QBrush errBrush(QColor(220, 90, 90));
                ghostLine->setForeground(COL_NAME, errBrush);
                ghostLine->setForeground(COL_DETAIL, errBrush);
                if (deviceWhy.isEmpty() == false)
                    setRowTooltip(ghostLine, tr(
                        "<b>%1</b><br>%2<br><br>Lasers, foggers and flame need a network output "
                        "(Art-Net, sACN or WLED) in this version. A universe with Show-only fixtures "
                        "is held off %1, and while it is, no other universe opens on %1 either. "
                        "Patch that universe to a network output, or take the Show-only rule off: "
                        "the patches here come back as before.")
                        .arg(it.key().toHtmlEscaped(), deviceWhy.toHtmlEscaped()));
                else
                setRowTooltip(ghostLine, tr(
                    "<b>%1</b><br>No interface on this machine reaches the network "
                    "these universes were patched to -- typically a laptop away from "
                    "the show network. The patches are kept exactly as they are and "
                    "saved unchanged; nothing is sent meanwhile. They reconnect by "
                    "themselves as soon as any interface on that network (or a route "
                    "to its targets) appears -- this machine joining the show VLAN, "
                    "or the show opened on another console there. No re-patching "
                    "needed.").arg(it.key().toHtmlEscaped()));

                /* Same target/port breakout a resolved patch on this
                   interface would show -- device, then port, with the
                   universe folded onto its port -- built from the SAME
                   plugin parameters (outputIP/outputUni) a resolved patch
                   reads. The interface being unreachable does not erase the
                   rest of the address: it is sitting right there on the
                   patch, unused until the network is back. One device row
                   per target address, same as the live/manual-target case
                   above folds multiple ports under one node. */
                QHash<QString, QTreeWidgetItem *> ghostDevices;
                foreach (Universe *u, it.value())
                {
                    OutputPatch *pendingOp = NULL;
                    for (int i = 0; i < u->outputPatchesCount(); i++)
                    {
                        OutputPatch *cand = u->outputPatch(i);
                        if (cand != NULL && cand->isPending())
                        { pendingOp = cand; break; }
                    }

                    const QMap<QString, QVariant> params = pendingOp != NULL
                        ? pendingOp->getPluginParameters() : QMap<QString, QVariant>();
                    const QString targetAddr = params.value("outputIP").toString();

                    QTreeWidgetItem *parentForUniverse = ghostLine;
                    if (targetAddr.isEmpty() == false)
                    {
                        QTreeWidgetItem *ditem = ghostDevices.value(targetAddr);
                        if (ditem == NULL)
                        {
                            ditem = new QTreeWidgetItem(ghostLine);
                            ditem->setText(COL_NAME, targetAddr);
                            ditem->setText(COL_DETAIL, tr("unreachable — interface not present"));
                            ditem->setForeground(COL_NAME, errBrush);
                            ditem->setForeground(COL_DETAIL, errBrush);
                            ghostDevices.insert(targetAddr, ditem);
                        }

                        const quint32 portAddr = params.value("outputUni", u->id()).toUInt();
                        QTreeWidgetItem *pt = new QTreeWidgetItem(ditem);
                        pt->setText(COL_NAME, tr("universe %1").arg(portAddressText(portAddr)));
                        pt->setForeground(COL_NAME, errBrush);
                        parentForUniverse = pt;
                    }

                    QTreeWidgetItem *uitem = new QTreeWidgetItem(parentForUniverse);
                    uitem->setFlags(uitem->flags() | Qt::ItemIsEditable);
                    uitem->setText(COL_NAME, tr("%1: %2").arg(u->id() + 1).arg(u->name()));
                    uitem->setText(COL_DETAIL, targetAddr.isEmpty() ? tr("output · broadcast")
                                                                     : tr("output"));
                    uitem->setData(COL_NAME, ROLE_KIND, KIND_PENDING_UNIVERSE);
                    uitem->setData(COL_NAME, ROLE_UNIVERSE, u->id());
                    setCarriesFixtures(uitem, u->id());
                }
                ghostLine->setText(COL_CARRIES, tr("%1 universe%2")
                                        .arg(it.value().count())
                                        .arg(it.value().count() == 1 ? QString() : QString("s")));
            }
        }

        /* A device a universe's input is patched to, away right now: its
           line, greyed and saying so, where it sits when it is here -- not
           silently missing. It turns back into the real line, universe and
           all, when the device reappears. */
        if (absentInputsByPluginThenDevice.contains(plugin->name()))
        {
            const QMap<QString, QList<Universe *> > &byDevice =
                absentInputsByPluginThenDevice.value(plugin->name());
            const QBrush absentBrush(QColor(138, 142, 153));
            for (QMap<QString, QList<Universe *> >::const_iterator it = byDevice.constBegin();
                 it != byDevice.constEnd(); ++it)
            {
                QTreeWidgetItem *ghostLine = new QTreeWidgetItem(pitem);
                ghostLine->setText(COL_NAME, it.key());
                /* Not expected here: another desk's (never on this computer)
                   or another venue's own (SurfaceAutoPatch::belongsElsewhere()). */
                const bool otherDesk = !SurfaceAutoPatch::expectedHere(m_doc, it.key());
                ghostLine->setText(COL_DETAIL, otherDesk
                    ? tr("input · another desk's or venue's — not used here, kept for it")
                    : tr("input · not connected — kept, reconnects by itself"));
                ghostLine->setForeground(COL_NAME, absentBrush);
                ghostLine->setForeground(COL_DETAIL, absentBrush);
                ghostLine->setData(COL_NAME, ROLE_LINENAME, it.key());
                ghostLine->setData(COL_NAME, ROLE_PLUGIN, plugin->name());
                setRowTooltip(ghostLine, otherDesk ? tr(
                    "<b>%1</b><br>Not used here: this computer has never had it (another "
                    "desk's), or had it only at another venue (that room's own board). The "
                    "show keeps its patch for it -- nothing is missing here. Plug it in here "
                    "and it is patched again by itself.")
                    .arg(it.key().toHtmlEscaped()) : tr(
                    "<b>%1</b><br>Not connected: switched off, asleep, out of range or "
                    "unplugged. Its universe stays patched to it -- profile and controller "
                    "roles too -- and picks it up again by itself the moment it is back, "
                    "on whichever line it then appears.").arg(it.key().toHtmlEscaped()));
                foreach (Universe *u, it.value())
                {
                    QTreeWidgetItem *uitem = new QTreeWidgetItem(ghostLine);
                    uitem->setFlags(uitem->flags() | Qt::ItemIsEditable);
                    uitem->setText(COL_NAME, tr("%1: %2").arg(u->id() + 1).arg(u->name()));
                    uitem->setText(COL_DETAIL, tr("input · not connected"));
                    uitem->setForeground(COL_NAME, absentBrush);
                    uitem->setForeground(COL_DETAIL, absentBrush);
                    uitem->setData(COL_NAME, ROLE_KIND, KIND_PENDING_UNIVERSE);
                    uitem->setData(COL_NAME, ROLE_UNIVERSE, u->id());
                    uitem->setData(COL_NAME, ROLE_OUTPUT, false);
                    setCarriesFixtures(uitem, u->id());
                }
                ghostLine->setText(COL_CARRIES, tr("%1 universe%2")
                                        .arg(it.value().count())
                                        .arg(it.value().count() == 1 ? QString() : QString("s")));
            }
        }

        /* "Show unused" means what it says: unchecked hides an idle
           protocol entirely, same as it always hid an idle line -- that IS
           the decluttering the checkbox exists for, and it stays off by
           default on purpose. Reaching "Add an interface…"/"Add a
           target…" for a protocol with nothing on it yet is exactly what
           ticking the checkbox is FOR: reveal everything for as long as
           the session needs it, act on what was hidden, untick it again
           when done. That already works -- the fix here is not to bypass
           the checkbox, it is to make sure ticking it is the whole story. */
        if (pitem->childCount() == 0)
        {
            if (showAll == false)
                delete pitem;
            else
                pitem->setText(COL_DETAIL, tr("no lines"));
        }
    }

    /* Depth 2 so discovered devices AND their ports are visible: the port
       row is where the Net:Sub:Universe address lives, which is the whole
       reason for drilling in. */
    /* One port carrying one universe is the overwhelmingly common case, and
       giving it two rows -- a port row saying almost nothing, and a child row
       under it -- spends a whole level of indentation to state a one-to-one
       relationship. Fold the universe onto the port line and use the width
       instead. Ports with several universes keep their children: that is the
       collision case, it is a fault, and it must stay conspicuous rather than
       being flattened into a tidy single line. */
    {
        QList<QTreeWidgetItem *> stack;
        for (int i = 0; i < m_tree->topLevelItemCount(); i++)
            stack << m_tree->topLevelItem(i);
        while (stack.isEmpty() == false)
        {
            QTreeWidgetItem *it = stack.takeFirst();

            /* Decide about this row BEFORE queueing its children. Queueing
               first and then deleting a folded child left that child on the
               stack as a dangling pointer, which crashed on the next
               iteration. */
            QTreeWidgetItem *fold = NULL;
            if (it->data(COL_NAME, ROLE_KIND).toInt() == KIND_PORT
                    && it->childCount() == 1
                    && it->child(0)->data(COL_NAME, ROLE_KIND).toInt() == KIND_UNIVERSE)
                fold = it->child(0);

            for (int c = 0; c < it->childCount(); c++)
                if (it->child(c) != fold)
                    stack << it->child(c);

            if (fold == NULL)
                continue;
            QTreeWidgetItem *u = fold;

            /* Port address stays first in Detail -- it is the port's own
               identity -- with the universe's state appended after it. */
            const QString portAddr = it->text(COL_DETAIL);
            it->setText(COL_NAME, tr("%1 → %2").arg(it->text(COL_NAME))
                                               .arg(u->text(COL_NAME)));
            it->setText(COL_DETAIL, portAddr.isEmpty()
                        ? u->text(COL_DETAIL)
                        : QString("%1 · %2").arg(portAddr).arg(u->text(COL_DETAIL)));
            it->setText(COL_CARRIES, u->text(COL_CARRIES));
            it->setBackground(COL_NAME, u->background(COL_NAME));
            it->setForeground(COL_CARRIES, u->foreground(COL_CARRIES));

            /* Carry the universe's identity so the row still answers to the
               universe actions -- rename, unpatch, delete -- as well as the
               port ones. */
            it->setData(COL_NAME, ROLE_UNIVERSE, u->data(COL_NAME, ROLE_UNIVERSE));
            it->setData(COL_NAME, ROLE_OUTPUT, u->data(COL_NAME, ROLE_OUTPUT));
            delete it->takeChild(0);
        }
    }

    /* Roll each port's universes up into its Carries cell. A port row that
       says nothing while its children say plenty is the sort of gap that makes
       people distrust the whole view. Done after the tree is built, since the
       universes are attached as they are found. */
    {
        QList<QTreeWidgetItem *> stack;
        for (int i = 0; i < m_tree->topLevelItemCount(); i++)
            stack << m_tree->topLevelItem(i);
        while (stack.isEmpty() == false)
        {
            QTreeWidgetItem *it = stack.takeFirst();
            const int k = it->data(COL_NAME, ROLE_KIND).toInt();
            if ((k == KIND_PORT || k == KIND_DEVICE) && it->childCount() > 0)
            {
                QStringList names;
                for (int c = 0; c < it->childCount(); c++)
                    if (it->child(c)->data(COL_NAME, ROLE_KIND).toInt() == KIND_UNIVERSE)
                        names << it->child(c)->text(COL_NAME);
                if (names.isEmpty() == false)
                {
                    it->setText(COL_CARRIES, names.count() > 3
                                ? tr("%1 universes").arg(names.count())
                                : names.join(", "));

                    /* A DEVICE that carries something is wired up. Tint it, very
                       gently, so a patched node reads at a glance in a tree that
                       is otherwise a wall of identical rows -- the question being
                       asked of this page is usually "is that thing actually
                       patched", and answering it should not need reading the
                       third column of every line.
                     *
                       Deliberately faint: a strong fill would fight the
                       foreground colours this tree already uses to say things
                       that matter more (a red CARRIES means two universes are
                       colliding on one port). Subtle enough to scan, quiet
                       enough not to compete. */
                    if (k == KIND_DEVICE)
                    {
                        const QBrush wired(QColor(70, 150, 110, 34));
                        it->setBackground(COL_NAME, wired);
                        it->setBackground(COL_DETAIL, wired);
                        it->setBackground(COL_CARRIES, wired);
                    }

                    /* Two universes aimed at one physical DMX port is a fault,
                       not a layout: both streams arrive at the same socket and
                       whichever the node merges or drops is arbitrary. It is
                       also easy to create by accident and invisible in a
                       per-universe view, since each universe looks fine on its
                       own -- the collision only exists between them. */
                    if (k == KIND_PORT && names.count() > 1)
                    {
                        it->setForeground(COL_CARRIES, QBrush(QColor(220, 90, 90)));
                        it->setToolTip(COL_CARRIES,
                            tr("More than one universe is aimed at this port. "
                               "Both will be sent to the same physical DMX "
                               "output."));
                    }
                }
            }
            for (int c = 0; c < it->childCount(); c++)
                stack << it->child(c);
        }
    }

    /* A controller slot: under its universe's input row, every device it
       may use, in order -- the one in use, those standing by, those not
       here. Right-click one to move it up or down or take it out. */
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        QSet<quint32> listed;
        QList<QTreeWidgetItem *> stack;
        for (int i = 0; i < m_tree->topLevelItemCount(); i++)
            stack << m_tree->topLevelItem(i);
        while (stack.isEmpty() == false)
        {
            QTreeWidgetItem *it = stack.takeFirst();
            for (int c = 0; c < it->childCount(); c++)
                stack << it->child(c);
            const int k = it->data(COL_NAME, ROLE_KIND).toInt();
            const QVariant out = it->data(COL_NAME, ROLE_OUTPUT);
            if ((k != KIND_UNIVERSE && k != KIND_PENDING_UNIVERSE)
                    || out.isValid() == false || out.toBool())
                continue;
            const quint32 u = it->data(COL_NAME, ROLE_UNIVERSE).toUInt();
            const QList<Universe::InputSlotDevice> devs = iom->inputSlot(u);
            if (devs.isEmpty() || listed.contains(u))
                continue;
            listed.insert(u);
            const int live = iom->inputSlotLive(u);
            const QBrush idleBrush(QColor(138, 142, 153));
            for (int d = 0; d < devs.count(); d++)
            {
                const Universe::InputSlotDevice &dev = devs.at(d);
                QLCIOPlugin *dp = m_doc->ioPluginCache()->plugin(dev.plugin);
                const bool here = d == live
                        || (dev.anyGamepad == false && dp != NULL && dp->inputs().contains(dev.uid));
                QTreeWidgetItem *row = new QTreeWidgetItem(it);
                row->setText(COL_NAME, tr("%1. %2").arg(d + 1)
                             .arg(dev.anyGamepad ? tr("Any game controller") : dev.uid));
                QStringList detail;
                detail << (d == live ? tr("in use")
                           : here ? tr("connected — standing by")
                           : tr("not connected"));
                if (dev.profile.isEmpty() == false)
                    detail << tr("profile: %1").arg(dev.profile);
                row->setText(COL_DETAIL, detail.join(QStringLiteral(" \u00b7 ")));
                if (d != live)
                {
                    row->setForeground(COL_NAME, idleBrush);
                    row->setForeground(COL_DETAIL, idleBrush);
                }
                row->setData(COL_NAME, ROLE_KIND, KIND_SLOTDEVICE);
                row->setData(COL_NAME, ROLE_UNIVERSE, u);
                row->setData(COL_NAME, ROLE_LINE, d);
                row->setData(COL_NAME, ROLE_PLUGIN, dev.plugin);
                row->setData(COL_NAME, ROLE_ADDRESS, dev.anyGamepad ? QString() : dev.uid);
                setRowTooltip(row, tr(
                    "<b>%1</b><br>One of the controllers universe %2's input may come "
                    "from. The first one in this list that is connected drives it; "
                    "each keeps its own input and controller profile, and the show's "
                    "controls work from whichever it is. Right-click to change the "
                    "order or take it out, choose Test Controller and Jobs\u2026 to see each "
                    "control light as you press it and set what it is for (Run cues, Follow "
                    "spot, Focus), or Check Mapping\u2026 to walk it through every control.")
                    .arg((dev.anyGamepad ? tr("Any game controller") : dev.uid).toHtmlEscaped())
                    .arg(u + 1));
            }
        }
    }

    /* Summarise each protocol on its own row. The top-level row previously
       said nothing at all, so the one line that is always visible when a
       branch is collapsed carried no information -- which is the line most
       worth reading when scanning for "is anything wrong over there". */

    /* Devices actually HEARD from, as opposed to configured-but-silent
       ghosts. Drives the banner below: "searching" should end when something
       has been found, not when a stopwatch says so. */
    int heardDevices = 0;
    /* Every universe id that already has a row somewhere in the tree above,
       so the "unpatched" pass below can tell what still needs one. */
    QSet<quint32> patchedUniverses;
    for (int i = 0; i < hostItem->childCount(); i++)
    {
        QTreeWidgetItem *top = hostItem->child(i);
        if (top->data(COL_NAME, ROLE_KIND).toInt() != KIND_PLUGIN)
            continue;

        int nodes = 0, unheard = 0;
        int ifaces = 0, unis = 0;
        QList<QTreeWidgetItem *> stack;
        for (int c = 0; c < top->childCount(); c++)
        {
            stack << top->child(c);
            ifaces++;
        }
        while (stack.isEmpty() == false)
        {
            QTreeWidgetItem *it = stack.takeFirst();
            const int k = it->data(COL_NAME, ROLE_KIND).toInt();
            // A DDP device can't answer: neither heard nor silent.
            if (k == KIND_DEVICE && it->text(COL_DETAIL).contains(tr("doesn't answer back")))
                ;
            else if (k == KIND_DEVICE)
            {
                nodes++;
                if (it->text(COL_DETAIL).contains(tr("not heard from")))
                    unheard++;
            }
            /* A folded row is a port AND a universe, so count it as both. */
            if (k == KIND_UNIVERSE
                    || (k == KIND_PORT && it->data(COL_NAME, ROLE_UNIVERSE).isValid()))
            {
                unis++;
                const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
                if (uv.isValid())
                    patchedUniverses.insert(uv.toUInt());
            }
            /* Pending universes (see refresh()'s ghost-interface pass just
               above this ArtNet-shaped example) sit under this SAME
               protocol's row, real patches against it, just not routable
               yet -- a protocol row that carries nothing but pending
               patches must not roll up to "0 universes". Left out of
               patchedUniverses on purpose: pendingUniverseIds (computed
               earlier in refresh()) already excludes these from the
               "Unpatched" folder; this is a display count, not a second
               tracking set for the same thing. */
            else if (k == KIND_PENDING_UNIVERSE)
            {
                unis++;
            }
            for (int c = 0; c < it->childCount(); c++)
                stack << it->child(c);
        }

        QStringList parts;
        parts << tr("%1 interfaces").arg(ifaces);
        if (nodes > 0)
            parts << (unheard > 0 ? tr("%1 nodes (%2 silent)").arg(nodes).arg(unheard)
                                  : tr("%1 nodes").arg(nodes));
        top->setText(COL_DETAIL, parts.join(" · "));
        top->setText(COL_CARRIES, unis > 0 ? tr("%1 universes").arg(unis) : QString());
        if (unheard > 0)
            top->setForeground(COL_DETAIL, QBrush(QColor("#a06000")));

        heardDevices += (nodes - unheard);
    }

    /* A universe with nothing patched to it never appeared above at all --
       the tree is rooted at plugins, and an unpatched universe has no
       plugin/line/port to be a child of. Without this, Universe 1 (the one
       every new workspace starts with, patched to nothing) and any universe
       just added via "Add Universe" both looked like they had silently
       failed to appear. List what is left over once every id already
       drawn above is excluded -- patched (drawn under its real line),
       pending (drawn under its plugin's ghost line, just above), or
       genuinely never patched, which is what is left here. */
    if (m_doc->inputOutputMap() != NULL)
    {
        QList<Universe *> unpatched;
        foreach (Universe *u, m_doc->inputOutputMap()->universes())
        {
            if (u != NULL && patchedUniverses.contains(u->id()) == false
                    && pendingUniverseIds.contains(u->id()) == false)
                unpatched << u;
        }

        if (unpatched.isEmpty() == false)
        {
            QTreeWidgetItem *folder = new QTreeWidgetItem(hostItem);
            folder->setText(COL_NAME, tr("Unpatched"));
            folder->setText(COL_DETAIL, tr("not connected to any interface"));
            foreach (Universe *u, unpatched)
            {
                QTreeWidgetItem *uitem = new QTreeWidgetItem(folder);
                uitem->setFlags(uitem->flags() | Qt::ItemIsEditable);
                uitem->setText(COL_NAME, tr("%1: %2").arg(u->id() + 1).arg(u->name()));
                QStringList kept;
                foreach (const Universe::OfflinePatch &p, u->offlinePatches())
                    kept << tr("%1 %2 \"%3\"")
                            .arg(p.tag == Universe::InputPatchTag ? tr("input")
                                 : p.tag == Universe::FeedbackPatchTag ? tr("feedback")
                                 : tr("output"))
                            .arg(p.plugin, p.uid.isEmpty() ? p.plugin : p.uid);
                if (kept.isEmpty())
                {
                    uitem->setText(COL_DETAIL, tr("not patched"));
                }
                else
                {
                    uitem->setText(COL_DETAIL, tr("offline: %1 not present — kept, will reconnect")
                                                   .arg(kept.join(", ")));
                    uitem->setForeground(COL_DETAIL, QBrush(QColor(138, 142, 153)));
                    setRowTooltip(uitem, tr("This universe's patch names an interface, device "
                        "or plugin this machine does not have. It is kept and saved "
                        "unchanged, and reconnects by itself when it appears."));
                }
                uitem->setData(COL_NAME, ROLE_KIND, KIND_UNPATCHED_UNIVERSE);
                uitem->setData(COL_NAME, ROLE_UNIVERSE, u->id());
                setCarriesFixtures(uitem, u->id());
            }
            folder->setText(COL_CARRIES, tr("%1 universes").arg(unpatched.count()));
        }
    }

    /* An empty tree is ambiguous -- "nothing is connected" and "the view is
       broken" look identical. Say which. */
    if (hostItem->childCount() == 0)
    {
        QTreeWidgetItem *none = new QTreeWidgetItem(hostItem);
        /* Discovery is passive: nodes announce themselves about once a second,
           so for the first few seconds an empty tree means "not yet", not
           "nothing is there". Saying the latter immediately on opening the tab
           is simply wrong, and it is wrong at exactly the moment someone is
           deciding whether the rig is plugged in. */
        if (m_since->elapsed() < 6000)
        {
            none->setText(COL_NAME, tr("Searching…"));
            none->setText(COL_DETAIL,
                tr("Listening for devices announcing themselves."));
        }
        else
        {
            none->setText(COL_NAME, tr("Nothing connected"));
            none->setText(COL_DETAIL, showAll
                ? tr("No I/O plugins are available.")
                : tr("No interface has a universe patched to it and no devices "
                     "were heard. Tick \"Show unused\" to patch one."));
        }
        none->setFirstColumnSpanned(false);
    }

    /* Depth is protocol > interface > device > port > universe. Open the
       first two levels and stop: that is the whole shape of the rig on one
       screen -- every protocol, every interface, and the count of what hangs
       off each -- without the hundreds of port and universe rows that a real
       show expands to. Opening everything by default meant arriving at a wall
       of leaves and closing your way back out to find the question you came
       in with. Anything the operator opens is remembered and restored below,
       so this is the starting point, not a ceiling.

       Rows that did not exist on the previous pass are not in m_expanded and
       therefore arrive closed, which is the right default for a node that has
       just appeared. */
    addShowControlRows();

    QList<QTreeWidgetItem *> stack;
    QList<int> depths;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        stack << m_tree->topLevelItem(i);
        depths << 0;
    }
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        const int depth = depths.takeFirst();
        if (it->childCount() > 0)
        {
            it->setExpanded(m_populatedOnce
                            ? m_expanded.contains(itemPath(it))
                            : depth <= 2);   // was <= 1; "This Host" adds one level
        }
        for (int c = 0; c < it->childCount(); c++)
        {
            stack << it->child(c);
            depths << depth + 1;
        }
    }
    explainBranches();
    m_knownLines = curLines;
    m_linesBaselined = true;
    m_populatedOnce = true;

    if (selectedPaths.isEmpty() == false || currentPath.isEmpty() == false)
    {
        QList<QTreeWidgetItem *> all;
        for (int i = 0; i < m_tree->topLevelItemCount(); i++)
            all << m_tree->topLevelItem(i);
        while (all.isEmpty() == false)
        {
            QTreeWidgetItem *it = all.takeFirst();
            const QString path = itemPath(it);
            if (path == currentPath)
                m_tree->setCurrentItem(it, 0, QItemSelectionModel::NoUpdate);
            if (selectedPaths.contains(path))
                it->setSelected(true);
            for (int c = 0; c < it->childCount(); c++)
                all << it->child(c);
        }
    }
    applySearch(folds);
    markOutputProblems();
    m_rebuilding = false;
    restoreScroll(scroll);

    /* The banner answers exactly one question -- "is an empty-looking tree
       still filling in?" -- so it belongs on screen only while that question
       is open. Keeping it up for a fixed six seconds after devices are
       already listed made a finished tree look unfinished, which is the same
       ambiguity it exists to remove, pointing the other way. */
    if (m_status != NULL)
        m_status->setVisible(heardDevices == 0 && m_since->elapsed() < 6000);
    if (m_connPane != nullptr)
        m_connPane->reloadIfClean();
}

void ConnectionsTree::markOutputProblems()
{
    InputOutputMap *io = m_doc != NULL ? m_doc->inputOutputMap() : NULL;
    if (io == NULL)
        return;
    const bool byUniverse = m_byUniverse != NULL && m_byUniverse->isChecked();

    QList<QTreeWidgetItem *> stack;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        stack << m_tree->topLevelItem(i);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);

        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        const int kind = it->data(COL_NAME, ROLE_KIND).toInt();
        if (uv.isValid() == false || it->data(COL_NAME, ROLE_OUTPUT).toBool() == false
                || (kind != KIND_UNIVERSE && kind != KIND_PORT))
            continue;
        Universe *u = io->universe(uv.toUInt());
        if (u == NULL)
            continue;

        /* In the wiring tree a row IS one patch (plugin + line); in the
           universe list it is the universe, every leg of it. */
        const QString pluginName = it->data(COL_NAME, ROLE_PLUGIN).toString();
        const QVariant line = it->data(COL_NAME, ROLE_LINE);
        QStringList problems;
        for (int i = 0; i < u->outputPatchesCount(); i++)
        {
            OutputPatch *op = u->outputPatch(i);
            if (op == NULL || op->plugin() == NULL)
                continue;
            if (byUniverse == false
                    && (op->plugin()->name() != pluginName
                        || (line.isValid() && op->output() != line.toUInt())))
                continue;
            problems << op->plugin()->outputProblems(op->output(), u->id());
        }
        if (problems.isEmpty())
            continue;

        /* By universe, on its Output cell: Detail is not shown there. */
        if (byUniverse && kind == KIND_UNIVERSE)
            markUnreachable(it, problems);
        else
        {
            it->setText(COL_DETAIL, it->text(COL_DETAIL).isEmpty()
                        ? problems.join(QStringLiteral(" · "))
                        : QString("%1 · %2").arg(it->text(COL_DETAIL), problems.join(QStringLiteral(" · "))));
            it->setForeground(COL_DETAIL, QBrush(QColor(220, 90, 90)));
        }
        QStringList escaped;
        foreach (const QString &p, problems)
            escaped << p.toHtmlEscaped();
        setRowTooltip(it, escaped.join(QStringLiteral("<br>")));
    }
}

/** Stable identity for a row: its name plus every ancestor's, so two rows that
 *  share a display name under different parents are not confused. */
/* Back to where the list was, both ways (x sideways, y down). The scroll
   range is only known once the new rows are laid out, which can be after
   this returns -- so again then. Sideways matters as much as down: the
   columns size to their contents, so emptying the list for the rebuild
   narrows the range and clamps a list scrolled right to read Detail. */
void ConnectionsTree::restoreScroll(const QPoint &value)
{
    m_tree->horizontalScrollBar()->setValue(value.x());
    m_tree->verticalScrollBar()->setValue(value.y());
    QPointer<QTreeWidget> tree(m_tree);
    QTimer::singleShot(0, this, [tree, value]() {
        if (tree == nullptr)
            return;
        if (tree->horizontalScrollBar()->value() != value.x())
            tree->horizontalScrollBar()->setValue(value.x());
        if (tree->verticalScrollBar()->value() != value.y())
            tree->verticalScrollBar()->setValue(value.y());
    });
}

QString ConnectionsTree::itemPath(QTreeWidgetItem *item)
{
    QStringList parts;
    while (item != NULL)
    {
        parts.prepend(item->text(COL_NAME));
        item = item->parent();
    }
    return parts.join("/");
}

/** Expand or collapse an item and everything beneath it. */
static void setExpandedDeep(QTreeWidgetItem *item, bool expanded)
{
    /* "Below" means the descendants. Collapsing the row you invoked it from
       makes the branch vanish from under the cursor, which is never what was
       asked for -- and leaves nothing to expand back from in place. */
    QList<QTreeWidgetItem *> stack;
    for (int c = 0; c < item->childCount(); c++)
        stack << item->child(c);
    item->setExpanded(true);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        if (it->childCount() > 0)
            it->setExpanded(expanded);
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);
    }
}

void ConnectionsTree::foldAll(bool open)
{
    /* Row by row, not QTreeView::expandAll(): the name column that stays put
       and the universes folded by hand follow each row's own signal. The
       wiring's top row stays open, as with Collapse All Below. */
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *top = m_tree->topLevelItem(i);
        if (top->childCount() == 0)
            continue;
        if (top->child(0)->data(COL_NAME, ROLE_KIND).toInt() == KIND_OUTPUT_LEG)
            top->setExpanded(open);
        else
            setExpandedDeep(top, open);
    }
}

/** True when this plugin can aim a patch at a node/port, not just a line. */
static bool pluginSupportsTargetsIn(Doc *doc, const QString &pluginName)
{
    if (doc == NULL || doc->ioPluginCache() == NULL)
        return false;
    foreach (QLCIOPlugin *p, doc->ioPluginCache()->plugins())
    {
        if (p != NULL && p->name() == pluginName)
            return p->supportsOutputTargets();
    }
    return false;
}

void ConnectionsTree::slotContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (!ShowLevel::shown(QStringLiteral("connections.edit")))
    {
        QMenu *ro = readOnlyMenu(item);
        ro->exec(m_tree->viewport()->mapToGlobal(pos));
        delete ro;
        return;
    }
    if (item == NULL)
    {
        // Empty space — "add a universe" isn't a property of any existing
        // row, so this (previously a no-op) is exactly where it belongs.
        // Was a documented "read-only on purpose" surface; Branson asked
        // directly to be able to manage universes from here too.
        InputOutputMap *iom = m_doc->inputOutputMap();
        if (iom == NULL)
            return;
        /* Add only, same reasoning as the universal actions everywhere else
           in this menu (see appendUniversalMenuActions()): "Delete Universe
           'X'…" on a click that has nothing to do with X in particular reads
           as if THIS is what's being deleted, when it silently drops
           whichever universe is last regardless of where the click landed.
           Deleting already has a real, contextual home -- right-click that
           exact universe's own row. */
        QMenu menu(this);
        QAction *add = menu.addAction(QIcon(":/edit_add.png"), tr("Add Universe"));
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (chosen == add)
            addUniverse();
        return;
    }

    const int kind = item->data(COL_NAME, ROLE_KIND).toInt();
    // Show control is set up on the right, not by menu.
    if (kind == KIND_SHOWCONTROL || kind == KIND_SHOWCONTROL_BRANCH)
        return;
    if (kind == KIND_SURFACE_DEVICE)
    {
        if (QMenu *m = surfaceDeviceMenu(item))
        {
            m->exec(m_tree->viewport()->mapToGlobal(pos));
            delete m;
        }
        return;
    }
    const QString plugin = item->data(COL_NAME, ROLE_PLUGIN).toString();
    const quint32 line = item->data(COL_NAME, ROLE_LINE).toUInt();

    QMenu menu(this);

    /* The plural actions, offered above everything else and named with their
       own count so they can never be mistaken for the single-row entries
       below them. Everything else in this menu acts on the row under the
       pointer, whatever else happens to be selected. Handled centrally in
       handleUniversalMenuAction(), so every per-kind branch below honours
       them without having to remember to. */
    m_pluralRetarget = NULL;
    m_pluralPatch = NULL;
    m_pluralUnpatch = NULL;
    m_pluralModes.clear();
    m_pluralUniverses = orderedSelectedUniverses();
    m_pluralLegs.clear();
    if (m_pluralUniverses.count() > 1)
    {
        /* "select 4 U and set patch to an artnet device that has 4 ports ..
           it should put them in selected order on those ports" -- and
           "select 4 U and unpatch .. it should remove all of them at the
           same time". Both used to act on the one row under the pointer. */
        m_pluralPatch = menu.addAction(
            UniversePatcher::patchSelectionText(m_pluralUniverses.count()));
        m_pluralLegs = selectedUnpatchLegs();
        QSet<quint32> withPatch;
        foreach (const UnpatchLeg &l, m_pluralLegs)
            withPatch.insert(l.universe);
        if (withPatch.isEmpty() == false)
            m_pluralUnpatch = menu.addAction(
                UniversePatcher::unpatchSelectionText(withPatch.count()));
    }
    {
        QString selPlug;
        QList<quint32> selLines;
        const QList<quint32> selUnis = selectedUniverses(selPlug, selLines);
        if (selUnis.count() > 1 && pluginSupportsTargetsIn(m_doc, selPlug))
            m_pluralRetarget = menu.addAction(tr("Retarget %1 Selected Universes…")
                                                  .arg(selUnis.count()));
    }
    /* The transmit mode of every selected Art-Net or sACN universe at once
       (the Overview grid set it down a selection). */
    if (m_pluralUniverses.count() > 1 && m_doc->inputOutputMap() != NULL)
    {
        bool targets = false, sacn = false;
        foreach (quint32 u, m_pluralUniverses)
        {
            Universe *uni = m_doc->inputOutputMap()->universe(u);
            for (int i = 0; uni != NULL && i < uni->outputPatchesCount(); i++)
            {
                OutputPatch *op = uni->outputPatch(i);
                const ConnectionEditor::Kind k = ConnectionEditor::kindOf(op != NULL ? op->plugin() : NULL);
                targets = targets || k == ConnectionEditor::KindTargets;
                sacn = sacn || k == ConnectionEditor::KindSacn;
            }
        }
        if (targets || sacn)
        {
            QMenu *modes = menu.addMenu(tr("Transmit Mode of %1 Selected Universes")
                                            .arg(m_pluralUniverses.count()));
            QStringList names;
            if (targets)
                names << QStringLiteral("Standard");
            names << QStringLiteral("Full") << QStringLiteral("Partial");
            foreach (const QString &n, names)
            {
                QAction *a = modes->addAction(n);
                a->setData(n);
                m_pluralModes << a;
            }
        }
    }
    const bool plural = (m_pluralPatch != NULL || m_pluralUnpatch != NULL
                         || m_pluralRetarget != NULL || m_pluralModes.isEmpty() == false);
    if (plural)
        menu.addSeparator();

    /* Collapse/Expand and Add/Delete Universe are the same regardless of
       what got right-clicked, so they read as generic, root-level actions
       rather than something this particular row can do. Built here but not
       ADDED to the menu until appendUniversalMenuActions() runs, right
       before whichever exec() below actually fires, which puts them on top
       (the right-click canon: the place and the view first, then the row's
       own items with Delete last). */
    QAction *collapseAll = NULL;
    QAction *expandAll = NULL;
    QAction *addUniv = NULL;
    QAction *delUniv = NULL;

    /* Resolved before the per-kind menus below, each of which exec()s its own
       menu and returns. Universe rows of every kind keep their own single-row
       actions under the plural ones. */
    if (plural && kind != KIND_UNIVERSE && kind != KIND_PORT
            && kind != KIND_UNPATCHED_UNIVERSE && kind != KIND_PENDING_UNIVERSE)
    {
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *pick = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        handleUniversalMenuAction(pick, item, collapseAll, expandAll, addUniv, delUniv);
        return;
    }

    if (kind == KIND_HOST)
    {
        /* The one place "add a protocol" always works. A specific
           protocol's own row only exists to right-click once it already
           has something under it, or "Show unused" is ticked (see
           refresh()) -- deliberately, that is real decluttering, not a
           bug. This is the way around needing either: list every
           compiled-in protocol here, regardless of whether it currently
           has a row of its own, and reveal whichever one is chosen the
           same way that protocol's own "Add an interface…" would
           (revealInterface() is shared code, not a re-implementation). */
        QMenu *addProtoMenu = NULL;
        /* Keyed by DISPLAY name (see displayPluginName()) so the menu sorts
           the way it reads, not by the internal identity string underneath
           it -- and actionToPlugin resolves the choice back to a plugin by
           the QAction itself, not by re-matching its text, so a display
           name is free to differ from QLCIOPlugin::name() without breaking
           the lookup. */
        QMap<QString, QLCIOPlugin *> protoByDisplayName;
        if (m_doc->ioPluginCache() != NULL)
        {
            foreach (QLCIOPlugin *cand, m_doc->ioPluginCache()->plugins())
            {
                if (cand == NULL)
                    continue;
                const bool candOut = (cand->capabilities() & QLCIOPlugin::Output)
                                     && cand->outputs().isEmpty() == false;
                const bool candIn = (cand->capabilities() & QLCIOPlugin::Input)
                                    && cand->inputs().isEmpty() == false;
                if (candOut || candIn)
                    protoByDisplayName.insert(displayPluginName(cand->name()), cand);
            }
        }
        QMap<QAction *, QLCIOPlugin *> actionToPlugin;
        if (protoByDisplayName.isEmpty() == false)
        {
            addProtoMenu = menu.addMenu(tr("Add a Protocol"));
            for (QMap<QString, QLCIOPlugin *>::const_iterator it = protoByDisplayName.constBegin();
                 it != protoByDisplayName.constEnd(); ++it)
                actionToPlugin.insert(addProtoMenu->addAction(it.key()), it.value());
        }

        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (chosen == NULL)
            return;
        if (actionToPlugin.contains(chosen))
            revealInterface(actionToPlugin.value(chosen));
        return;
    }

    if (kind == KIND_PLUGIN)
    {
        /* This level is protocol CRUD only: what interfaces (by IP/NIC) this
           protocol uses. Nothing about a specific target or a universe
           belongs here -- that starts one level down, on an interface row,
           and goes deeper from there. Everything below was previously
           reachable directly from here as a shortcut; removed so the menu
           at every level only offers what that level actually owns. */
        QLCIOPlugin *p = NULL;
        if (m_doc->ioPluginCache() != NULL)
        {
            foreach (QLCIOPlugin *cand, m_doc->ioPluginCache()->plugins())
                if (cand != NULL && cand->name() == plugin)
                    p = cand;
        }

        /* A network interface is a host NIC that exists whether or not this
           tree currently shows it -- refresh()'s liveness filter hides one
           with nothing patched or heard on it until something changes that.
           There is nothing to fabricate (the interface list IS whatever
           NICs the OS reports, see ArtNetPlugin::outputs()), only something
           to stop hiding, hence "Add" here really means "reveal and keep
           visible" -- m_pinnedLines, checked by that same filter. */
        const bool canOutHere = (p != NULL)
            && (p->capabilities() & QLCIOPlugin::Output) && p->outputs().isEmpty() == false;
        const bool canInHere = (p != NULL)
            && (p->capabilities() & QLCIOPlugin::Input) && p->inputs().isEmpty() == false;
        QAction *addIface = (canOutHere || canInHere)
            ? menu.addAction(tr("Add an Interface…")) : NULL;

        /* "Create a connection, then patch a universe to it separately" --
           the same thing "Add a target on this interface…" already does,
           just reachable without first revealing (or already knowing)
           which interface row to right-click. Resolves the interface
           itself (the only one, or asks -- same as "Add an interface…",
           and pins it visible the same way) before asking for the target
           address, so this is genuinely "add interface + add target" in
           one step, not a shortcut around either. Target-capable protocols
           only: a DMX-USB/MIDI line has no target to declare, the line
           itself IS the destination. */
        QAction *addTgtHere = (canOutHere && p != NULL && p->supportsOutputTargets())
            ? menu.addAction(tr("Add a Target…")) : NULL;

        /* Superseded by per-row CRUD everywhere below: this dialog is a
           second, differently-shaped editor for the exact same target IP /
           ArtNet universe number / transmit mode that a target or port row
           already edits directly, and now duplicates a strict-hierarchy
           tree instead of standing in front of it. Kept for plugins with
           no per-patch equivalent at all -- DMX-USB/MIDI widget settings
           (speed, mode, ...) are genuinely per PHYSICAL WIDGET, not
           per-patch, and have no tree row to live on. */
        QAction *cfg = (p != NULL && p->canConfigure() && p->supportsOutputTargets() == false)
            ? menu.addAction(tr("Configure %1…").arg(plugin)) : NULL;

        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *pick0 = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(pick0, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (pick0 == NULL)
            return;   // menu dismissed -- cfg may be NULL too, and must not "match" this
        if (pick0 == cfg)
            configurePlugin(plugin);
        else if (addIface != NULL && pick0 == addIface)
            revealInterface(p);
        else if (addTgtHere != NULL && pick0 == addTgtHere)
            addTargetOnNewInterface(p);
        return;
    }

    if (kind == KIND_DEVICE)
    {
        const QString addr = item->data(COL_NAME, ROLE_ADDRESS).toString();
        if (addr.isEmpty())
            return;
        InputOutputMap *iom = m_doc->inputOutputMap();
        const bool manual = (iom != NULL && iom->isManualTarget(addr));

        QAction *ren = menu.addAction(tr("Rename Target…"));
        /* Network settings of a discovered device (an Art-Net node's IP) --
           the plugin owns the dialog and its confirmation. */
        QTreeWidgetItem *lineItem = item->parent();
        QLCIOPlugin *devPlugin = (lineItem != NULL && m_doc->ioPluginCache() != NULL)
            ? m_doc->ioPluginCache()->plugin(lineItem->data(COL_NAME, ROLE_PLUGIN).toString())
            : NULL;
        QAction *setIp = (devPlugin != NULL && devPlugin->canConfigureDevice(addr))
            ? menu.addAction(tr("Set Node IP Address…")) : NULL;
        /* Ports can only be added to a target we invented. A discovered node
           reports its own ports in every ArtPollReply, so a hand-added port
           there would be overwritten within seconds -- offering it would be
           offering something that cannot stick. */
        QAction *addPort = manual
            ? menu.addAction(tr("Add a Port…")) : NULL;
        QAction *rdm = rdmPlugin(devPlugin) != NULL && manual == false
            ? menu.addAction(tr("Find RDM Devices…")) : NULL;
        if (rdm != NULL)
            rdm->setObjectName(QStringLiteral("connFindRdm"));
        QAction *forget = NULL;
        if (manual)
        {
            menu.addSeparator();
            forget = menu.addAction(tr("Delete Target…"));
        }

        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *pick1 = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(pick1, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (pick1 == ren)
            renameTarget(addr);
        else if (setIp != NULL && pick1 == setIp)
        {
            devPlugin->configureDevice(addr);
            refresh();
        }
        else if (addPort != NULL && pick1 == addPort)
            addManualPort(addr);
        else if (rdm != NULL && pick1 == rdm)
            openRdmDevices(devPlugin, lineItem->data(COL_NAME, ROLE_LINE).toUInt(), addr, -1);
        else if (forget != NULL && pick1 == forget)
            forgetTarget(addr);
        return;
    }

    if (kind == KIND_PORT)
    {
        const QString addr = item->data(COL_NAME, ROLE_ADDRESS).toString();
        const quint32 portAddr = item->data(COL_NAME, ROLE_PORTADDR).toUInt();

        /* A folded row is a port AND the universe on it, so it has to answer
           to both sets of actions -- otherwise collapsing the rows would have
           quietly removed the ability to rename or unpatch. */
        const QVariant uniVar = item->data(COL_NAME, ROLE_UNIVERSE);
        if (uniVar.isValid())
        {
            const quint32 uni = uniVar.toUInt();
            QAction *ren = menu.addAction(tr("Rename Universe…"));
        QAction *plist = menu.addAction(tr("Patch List for U%1…").arg(uni + 1));
            QAction *retgt = (item->data(COL_NAME, ROLE_OUTPUT).toBool()
                              && pluginSupportsTargetsIn(m_doc, plugin))
                ? menu.addAction(UniversePatcher::retargetText(plugin)) : NULL;
            QAction *unp = menu.addAction(tr("Unpatch from This Interface"));
            QLCIOPlugin *portPlugin = rdmPlugin(plugin);
            QAction *rdm = portPlugin != NULL && addr.isEmpty() == false
                ? menu.addAction(tr("Find RDM Devices…")) : NULL;
            if (rdm != NULL)
                rdm->setObjectName(QStringLiteral("connFindRdm"));
            menu.addSeparator();
            QAction *del = menu.addAction(tr("Delete Universe…"));
        del->setObjectName(QStringLiteral("connDeleteUniverse"));
            appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
            QAction *c = menu.exec(m_tree->viewport()->mapToGlobal(pos));
            if (handleUniversalMenuAction(c, item, collapseAll, expandAll, addUniv, delUniv))
                return;
            if (rdm != NULL && c == rdm)
            {
                openRdmDevices(portPlugin, line, addr, qint64(portAddr));
                return;
            }
            if (retgt != NULL && c == retgt)
                retargetPatch(uni, plugin, line);
            else if (c == ren)
                renameUniverse(uni);
            else if (c == plist)
                openPatchList(uni);
            else if (c == unp)
                unpatchFromLine(uni, plugin, line,
                                item->data(COL_NAME, ROLE_OUTPUT).toBool());
            else if (c == del)
                deleteUniverse(uni);
            return;
        }

        InputOutputMap *iom = m_doc->inputOutputMap();
        const bool manual = (iom != NULL && iom->isManualTarget(addr));

        QAction *p = menu.addAction(tr("Patch a Universe to This Port…"));
        QLCIOPlugin *portPlugin = manual ? NULL : rdmPlugin(plugin);
        QAction *rdm = portPlugin != NULL && addr.isEmpty() == false
            ? menu.addAction(tr("Find RDM Devices…")) : NULL;
        if (rdm != NULL)
            rdm->setObjectName(QStringLiteral("connFindRdm"));
        QAction *rmPort = NULL;
        if (manual)
        {
            menu.addSeparator();
            rmPort = menu.addAction(tr("Delete Port"));
        }
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *pick2 = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(pick2, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (pick2 == p)
            patchUniverseToPort(plugin, line, addr, portAddr);
        else if (rdm != NULL && pick2 == rdm)
            openRdmDevices(portPlugin, line, addr, qint64(portAddr));
        else if (rmPort != NULL && pick2 == rmPort)
        {
            iom->removeManualPort(addr, portAddr);
            m_doc->setModified();
            refresh();
        }
        return;
    }

    if (kind == KIND_LINE)
    {
        /* Only offer what this line can actually carry. A plugin advertises
           its capabilities and its input/output line lists separately, and
           offering an output patch on an input-only line produced a menu entry
           that silently did nothing. */
        QLCIOPlugin *p = NULL;
        if (m_doc->ioPluginCache() != NULL)
        {
            foreach (QLCIOPlugin *cand, m_doc->ioPluginCache()->plugins())
                if (cand != NULL && cand->name() == plugin)
                    p = cand;
        }
        if (p == NULL)
            return;

        const bool canOut = (p->capabilities() & QLCIOPlugin::Output)
                            && int(line) < p->outputs().count();
        const bool canIn = (p->capabilities() & QLCIOPlugin::Input)
                           && int(line) < p->inputs().count();

        /* "Add a target" is how you describe hardware this machine cannot
           discover for itself: a node on a subnet we have no interface on, so
           a broadcast poll never reaches it and it never replies, or a node
           that simply is not plugged in yet. Note what this does NOT claim to
           do -- it cannot create a local interface, because the interface
           list is whatever NICs exist. Reaching a remote node is a unicast
           destination on a patch (ARTNET_OUTPUTIP), which is a property of
           the target, not a new line. So the target is the thing you add,
           and it hangs under the interface the traffic leaves by. */
        /* Both of these ask "which node, and which port on it", which is only
           a question Art-Net can answer -- a patch there carries outputIP and
           outputUni. A DMX USB line has no far end to name: the line IS the
           widget and the cable IS the destination, so prompting for a target
           address was asking something unanswerable and then storing the
           answer where nothing would ever read it. */
        const bool targets = canOut && p->supportsOutputTargets();

        QAction *nameLine = menu.addAction(tr("Rename Interface…"));

        /* This level is interface CRUD only, scoped to targets -- a target
           is the thing that hangs off an interface, same as a universe hangs
           off a target's port. Patching a universe directly from here used
           to be offered as a shortcut; removed for a target-capable
           protocol so patching always goes interface -> target -> port,
           never skipping a level. A line with no target concept at all
           (DMX-USB, MIDI: the line IS the endpoint, there is nothing
           further down) keeps patching here instead, since for those
           this IS the bottom of the hierarchy. */
        QAction *addTgt = targets
            ? menu.addAction(tr("Add a Target on This Interface…")) : NULL;
        QAction *addTgtLib = targets
            ? menu.addAction(tr("Add a Target from Device Library…")) : NULL;
        QAction *pOut = (canOut && targets == false)
            ? menu.addAction(tr("Patch a Universe Here (output)…")) : NULL;
        QAction *pIn = (canIn && targets == false)
            ? menu.addAction(tr("Patch a Universe Here (input)…")) : NULL;
        /* Feedback is the lamps and motor faders on a board: only a line of
           a plugin that can send it back, with an output on this line. */
        QAction *pFb = (canOut && targets == false
                        && (p->capabilities() & QLCIOPlugin::Feedback))
            ? menu.addAction(tr("Patch a Universe Here (feedback)…")) : NULL;

        /* "This got bound to lo0 by mistake, move every universe on it to
           the real NIC" used to mean re-patching each affected universe by
           hand, one at a time, through the Universes page. Everything
           else about each patch (target IP, transmit mode, ...) lives on
           the OutputPatch object itself and survives a plain line change
           untouched -- Universe::setOutputPatch() reuses the same patch and
           only updates plugin+line, see OutputPatch::set() -- so only the
           line index needs touching here, for every affected universe at
           once. */
        const QList<quint32> boundHere = canOut ? universesOn(plugin, line, true) : QList<quint32>();
        QAction *reroute = boundHere.isEmpty() == false
            ? menu.addAction(tr("Reroute %1 Universe%2 to Another Interface…")
                                 .arg(boundHere.count())
                                 .arg(boundHere.count() == 1 ? QString() : QString("s")))
            : NULL;

        /* Symmetric "D" for the protocol row's "Add an interface": once a
           pinned interface is idle again -- nothing patched, nothing heard
           -- it can go back to being hidden by default rather than staying
           pinned forever. Only offered when there is nothing here to lose:
           if anything is genuinely live, the liveness filter keeps it
           visible regardless of the pin, so unpinning would be a no-op. */
        const QString lineName = item->data(COL_NAME, ROLE_LINENAME).toString();
        const bool isPinned = m_pinnedLines.contains(plugin + "|" + lineName);
        const bool idle = boundHere.isEmpty()
            && (canIn == false || universesOn(plugin, line, false).isEmpty());
        QAction *unpin = (isPinned && idle)
            ? menu.addAction(tr("Stop Showing This Interface")) : NULL;

        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (chosen == nameLine)
            renameLine(plugin, lineName);
        else if (reroute != NULL && chosen == reroute)
            rerouteLine(plugin, line, boundHere);
        else if (unpin != NULL && chosen == unpin)
        {
            m_pinnedLines.remove(plugin + "|" + lineName);
            refresh();
        }
        else if (addTgt != NULL && chosen == addTgt)
            addManualTarget(plugin, line);
        else if (addTgtLib != NULL && chosen == addTgtLib)
            addTargetFromLibrary(plugin, line);
        else if (pOut != NULL && chosen == pOut)
            patchUniverseTo(plugin, line, true);
        else if (pIn != NULL && chosen == pIn)
            patchUniverseTo(plugin, line, false);
        else if (pFb != NULL && chosen == pFb)
            patchUniverseTo(plugin, line, false, true);
        return;
    }

    if (kind == KIND_UNPATCHED_UNIVERSE)
    {
        /* No plugin/line/port context exists for this row -- that is the
           whole reason it is here -- so "Patch to..." asks for everything
           the interface -> target -> port chain would normally have
           supplied by being clicked through: which protocol, which
           interface, and (for a target-capable protocol) which address and
           port. Same destination as patching from a port row, just reached
           by starting from the universe instead of from the wire. */
        const quint32 uni = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        /* Where it goes is set in the pane beside the list (selecting the
           row shows it there): no window for it here. */
        QAction *ren = menu.addAction(tr("Rename Universe…"));
        QAction *plist = menu.addAction(tr("Patch List for U%1…").arg(uni + 1));
        FeedbackMenu fb = addFeedbackActions(menu, uni);
        menu.addSeparator();
        QAction *del = menu.addAction(tr("Delete Universe…"));
        del->setObjectName(QStringLiteral("connDeleteUniverse"));
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (handleFeedbackAction(chosen, fb, uni))
            return;
        if (chosen == ren)
            renameUniverse(uni);
        else if (chosen == plist)
            openPatchList(uni);
        else if (chosen == del)
            deleteUniverse(uni);
        return;
    }

    if (kind == KIND_SLOTDEVICE)
    {
        InputOutputMap *iom = m_doc->inputOutputMap();
        const quint32 uni = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        const int index = item->data(COL_NAME, ROLE_LINE).toInt();
        const QList<Universe::InputSlotDevice> devs = iom->inputSlot(uni);
        QAction *up = menu.addAction(tr("Move Up (preferred)"));
        up->setEnabled(index > 0);
        QAction *down = menu.addAction(tr("Move Down"));
        down->setEnabled(index + 1 < devs.count());
        bool hasAny = false;
        foreach (const Universe::InputSlotDevice &d, devs)
            hasAny = hasAny || d.anyGamepad;
        QAction *any = NULL;
        if (hasAny == false)
            any = menu.addAction(tr("Also Take Any Game Controller (last)"));
        menu.addSeparator();
        /* What the controller does (its jobs, its test, Check Mapping) is
           set in Control ▸ Control Surfaces… (board Q417 A); the patch stays here. */
        QAction *setUp = menu.addAction(tr("Set Up in Control Surfaces\u2026"));
        setUp->setObjectName(QStringLiteral("connControllerSetUp"));
        setUp->setToolTip(tr("Open Control \u25B8 Control Surfaces\u2026 on this controller: its jobs on this "
                             "computer (Run cues, Follow spot, Focus), a live picture of it, its sticks "
                             "and Check Mapping"));
        menu.addSeparator();
        QAction *remove = menu.addAction(tr("Remove from Universe %1").arg(uni + 1));
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        bool changed = false;
        if (chosen != NULL && chosen == setUp)
        {
            ControlSurfacesWindow::openController(m_doc, this,
                                                  item->data(COL_NAME, ROLE_PLUGIN).toString(),
                                                  item->data(COL_NAME, ROLE_ADDRESS).toString());
            return;
        }
        if (chosen == up)
            changed = iom->moveInputSlotDevice(uni, index, index - 1);
        else if (chosen == down)
            changed = iom->moveInputSlotDevice(uni, index, index + 1);
        else if (chosen != NULL && chosen == any)
            changed = iom->addInputSlotDevice(uni, item->data(COL_NAME, ROLE_PLUGIN).toString(),
                                              QString());
        else if (chosen == remove)
            changed = iom->removeInputSlotDevice(uni, index);
        if (changed)
        {
            m_doc->setModified();
            refresh();
        }
        return;
    }

    if (kind == KIND_PENDING_UNIVERSE)
    {
        /* This universe IS patched -- see refresh()'s "Interface not
           present" folder -- just to an interface not currently reachable.
           Nothing here should look like ordinary patch editing (retarget,
           transmit mode, ...): none of that can mean anything until the
           interface exists again, and offering it invited configuring a
           destination that has no effect. Only "give up on it" is real. */
        const quint32 uni = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        /* Patch it to an interface that IS here: the pane beside the list,
           which says what it is waiting for and replaces it. */
        QAction *ren = menu.addAction(tr("Rename Universe…"));
        QAction *plist = menu.addAction(tr("Patch List for U%1…").arg(uni + 1));
        menu.addSeparator();
        QAction *forget = menu.addAction(tr("Unpatch…"));
        menu.addSeparator();
        QAction *del = menu.addAction(tr("Delete Universe…"));
        del->setObjectName(QStringLiteral("connDeleteUniverse"));
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (chosen == ren)
            renameUniverse(uni);
        else if (chosen == plist)
            openPatchList(uni);
        else if (chosen == forget)
            forgetPendingPatch(uni);
        else if (chosen == del)
            deleteUniverse(uni);
        return;
    }

    if (kind == KIND_OUTPUT_LEG)
    {
        /* One output of a universe sent two ways: this one goes, the others
           stay (a live one closed to its own node, a kept one forgotten). */
        const quint32 uni = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        QAction *rm = menu.addAction(tr("Remove This Output"));
        rm->setObjectName(QStringLiteral("connRemoveOutput"));
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (chosen != NULL && chosen == rm)
            removeOutputLeg(uni, item->data(COL_NAME, ROLE_LEGID).toString());
        return;
    }

    if (kind == KIND_UNIVERSE)
    {
        const quint32 uni = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        const bool output = item->data(COL_NAME, ROLE_OUTPUT).toBool();
        const bool byUniverse = m_byUniverse != NULL && m_byUniverse->isChecked();
        Universe *legsOf = m_doc->inputOutputMap() != NULL ? m_doc->inputOutputMap()->universe(uni) : NULL;
        const QList<OutputLegCells> legs = byUniverse ? outputLegCells(legsOf) : QList<OutputLegCells>();

        /* Everything about this patch -- where it goes, the interface, the
           protocol's own settings (target, transmit mode, MIDI mode, sACN
           priority...), the universe's input, profile, feedback and
           passthrough -- is the pane beside the list, filled in when the row
           is selected. It used to be a dozen entries here, each its own small
           dialog, then one window ("Edit Connection…") the pane repeated. */
        QAction *ren = menu.addAction(tr("Rename Universe…"));
        QAction *plist = menu.addAction(tr("Patch List for U%1…").arg(uni + 1));
        /* Wording matters here: a universe can be patched to several lines, so
           removing it from THIS one must not read as deleting the universe.
           Conflating the two would quietly destroy a fan-out. */
        /* By universe, a universe sent two or more ways: each output is a
           row of its own with Remove This Output; "this interface" would be
           only the first's. */
        QAction *unp = legs.count() > 1 ? NULL : menu.addAction(tr("Unpatch from This Interface"));
        /* Another output beside this one: the pane, on a new one that sends
           nothing until Send To says where. */
        QAction *another = byUniverse ? menu.addAction(tr("Add Another Output…")) : NULL;
        if (another != NULL)
            another->setObjectName(QStringLiteral("connAddOutput"));
        /* The fixes for what the universe's row warns about, one click each;
           never done by themselves. */
        int duplicate = -1, broadcast = -1;
        for (int n = 0; n < legs.count(); n++)
        {
            if (duplicate < 0 && legs.at(n).duplicateOf >= 0)
                duplicate = n;
            if (broadcast < 0 && legs.at(n).broadcast && legs.at(n).warnings.isEmpty() == false)
                broadcast = n;
        }
        QAction *rmDup = duplicate >= 0 ? menu.addAction(tr("Remove the Duplicate Output")) : NULL;
        QAction *rmBc = broadcast >= 0 && broadcast != duplicate
                        ? menu.addAction(tr("Remove the Broadcast Output")) : NULL;
        /* RDM through where this universe goes: the way to a wired line
           (a USB Pro), and to a node by its patch */
        QLCIOPlugin *uniPlugin = output ? rdmPlugin(plugin) : NULL;
        QAction *rdm = uniPlugin != NULL ? menu.addAction(tr("Find RDM Devices…")) : NULL;
        if (rdm != NULL)
            rdm->setObjectName(QStringLiteral("connFindRdm"));

        FeedbackMenu fb = addFeedbackActions(menu, uni);
        menu.addSeparator();
        QAction *del = menu.addAction(tr("Delete Universe…"));
        del->setObjectName(QStringLiteral("connDeleteUniverse"));
        appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
        QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv))
            return;
        if (chosen == NULL)
            return;
        if (handleFeedbackAction(chosen, fb, uni))
            return;
        if (another != NULL && chosen == another)
        {
            addAnotherOutput(uni);
            return;
        }
        if (rdm != NULL && chosen == rdm)
        {
            openRdmUniverse(uniPlugin, line, uni);
            return;
        }
        if (rmDup != NULL && chosen == rmDup)
        {
            removeOutputLeg(uni, legs.at(duplicate).id);
            return;
        }
        if (rmBc != NULL && chosen == rmBc)
        {
            removeOutputLeg(uni, legs.at(broadcast).id);
            return;
        }
        if (chosen == ren)
            renameUniverse(uni);
        else if (chosen == plist)
            openPatchList(uni);
        else if (unp != NULL && chosen == unp)
            unpatchFromLine(uni, plugin, line, output);
        else if (chosen == del)
            deleteUniverse(uni);
        return;
    }

    /* Falls through here for a row with no per-kind menu of its own -- the
       "Unpatched" folder heading is the one example today, added by
       refresh() with no ROLE_KIND at all since it is not a plugin/line/
       device/universe, just a grouping label. Every kind branch above
       exec()s the menu itself and returns; without this, a kind that
       matches none of them built a menu and never showed it -- right-
       clicking the row did nothing, silently. */
    appendUniversalMenuActions(menu, item, collapseAll, expandAll, addUniv, delUniv);
    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    handleUniversalMenuAction(chosen, item, collapseAll, expandAll, addUniv, delUniv);
}

QLCIOPlugin *ConnectionsTree::rdmPlugin(const QString &name) const
{
    if (m_doc->ioPluginCache() == NULL)
        return NULL;
    return rdmPlugin(m_doc->ioPluginCache()->plugin(name));
}

QLCIOPlugin *ConnectionsTree::rdmPlugin(QLCIOPlugin *p)
{
    return (p != NULL && (p->capabilities() & QLCIOPlugin::RDM)) ? p : NULL;
}

/* The QLC+ universe whose output goes to Port-Address @a pa at @a address
   on @a p's @a line (Art-Net's own default: the universe's number), or -1 */
static qint64 patchedUniverseFor(Doc *doc, QLCIOPlugin *p, quint32 line,
                                 const QString &address, quint32 pa)
{
    InputOutputMap *io = doc != NULL ? doc->inputOutputMap() : NULL;
    if (io == NULL)
        return -1;
    qint64 broadcast = -1;
    for (quint32 u = 0; u < io->universesCount(); u++)
    {
        for (int i = 0; i < io->outputPatchesCount(u); i++)
        {
            OutputPatch *op = io->outputPatch(u, i);
            if (op == NULL || op->plugin() != p || op->output() != line)
                continue;
            const QMap<QString, QVariant> pp = op->getPluginParameters();
            const quint32 out = pp.contains(QStringLiteral("outputUni"))
                    ? pp.value(QStringLiteral("outputUni")).toUInt() : u;
            if (out != pa)
                continue;
            const QString ip = pp.value(QStringLiteral("outputIP")).toString().trimmed();
            if (ip == address)
                return qint64(u);
            if (ip.isEmpty() && broadcast < 0)
                broadcast = qint64(u);   // sent to everyone: this node too
        }
    }
    return broadcast;
}

void ConnectionsTree::openRdmDevices(QLCIOPlugin *p, quint32 line, const QString &address,
                                     qint64 selectPort)
{
    if (p == NULL)
        return;
    RdmDevicesDialog *dlg = new RdmDevicesDialog(m_doc, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);

    /* Every port of the node, as the node reports them, so one window shows
       the whole node (DMX-Workshop's per-output view) */
    int select = -1;
    QSet<quint32> added;
    for (const QLCIOPlugin::Device &dev : p->discoveredDevices())
    {
        if (dev.address != address)
            continue;
        for (int i = 0; i < dev.portLabels.count() && i < dev.portUniverses.count(); i++)
        {
            const quint32 pa = dev.portUniverses.at(i);
            if (added.contains(pa))
                continue;   // ports sharing a Port-Address are one on the wire
            added.insert(pa);
            const quint32 devLine = dev.line == QLCIOPlugin::invalidLine() ? line : dev.line;
            const int idx = dlg->addNodePort(p, devLine, address, dev.name,
                                             dev.portNumbers.value(i, i + 1), pa,
                                             patchedUniverseFor(m_doc, p, devLine, address, pa));
            if (selectPort >= 0 && pa == quint32(selectPort))
                select = idx;
        }
        break;
    }
    /* A port the node has not described (yet): that one alone */
    if (selectPort >= 0 && added.contains(quint32(selectPort)) == false)
        select = dlg->addNodePort(p, line, address, QString(), 1, quint32(selectPort),
                                  patchedUniverseFor(m_doc, p, line, address, quint32(selectPort)));
    if (dlg->portCount() == 0)
    {
        delete dlg;
        return;
    }
    if (select >= 0)
        dlg->selectPort(select);
    dlg->show();
}

void ConnectionsTree::openRdmUniverse(QLCIOPlugin *p, quint32 line, quint32 universe)
{
    if (p == NULL)
        return;
    RdmDevicesDialog *dlg = new RdmDevicesDialog(m_doc, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    Universe *u = m_doc->inputOutputMap() != NULL ? m_doc->inputOutputMap()->universe(universe) : NULL;
    const QString name = u != NULL && u->name().isEmpty() == false
            ? tr("U%1 %2").arg(universe + 1).arg(u->name()) : tr("U%1").arg(universe + 1);
    dlg->addUniversePort(p, line, universe, tr("%1 (by its patch)").arg(name));
    dlg->show();
}

bool ConnectionsTree::isUniverseRow(const QTreeWidgetItem *item)
{
    if (item == NULL)
        return false;
    const int kind = item->data(COL_NAME, ROLE_KIND).toInt();
    return kind == KIND_UNIVERSE || kind == KIND_UNPATCHED_UNIVERSE
           || kind == KIND_PENDING_UNIVERSE;
}

void ConnectionsTree::slotItemDoubleClicked(QTreeWidgetItem *item, int column)
{
    // editItem() below goes past the edit triggers the lock takes away.
    if (isUniverseRow(item) == false || PatchLock::lockedAt(this))
        return;
    if (!ShowLevel::shown(QStringLiteral("connections.edit")))
    {
        ShowLevel::instance()->offer(QStringLiteral("connections.edit"));
        return;
    }
    /* No window: the universe's whole connection is in the pane beside the
       list once the row is selected ("do not need to pop a window on double
       click of a universe if we have an editing window right there").
       What a double-click does is edit the cell under it in place: a By
       universe patch cell is a field, the name is renamed. Anything else
       (Carries, a read-only column) does nothing more than select. */
    const QModelIndex cell = m_tree->indexFromItem(item, column);
    if (isGridCell(cell) == false
            && (column != COL_NAME || (item->flags() & Qt::ItemIsEditable) == 0))
        return;
    /* Once the double-click (and its release) is through: inside it, the
       view is still handling the click. */
    const QPersistentModelIndex at(cell);
    QPointer<QTreeWidget> tree(m_tree);
    QTimer::singleShot(0, this, [tree, at]() {
        if (tree != nullptr && at.isValid())
        {
            tree->setCurrentIndex(at);
            tree->edit(at);
        }
    });
}

bool ConnectionsTree::pickPluginLine(QLCIOPlugin *p, bool output, quint32 &lineOut,
                                     int current)
{
    return m_patcher->pickPluginLine(p, output, lineOut, current);
}

void ConnectionsTree::revealInterface(QLCIOPlugin *p)
{
    if (p == NULL)
        return;

    const bool candOut = (p->capabilities() & QLCIOPlugin::Output) && p->outputs().isEmpty() == false;
    const bool candIn = (p->capabilities() & QLCIOPlugin::Input) && p->inputs().isEmpty() == false;

    bool useOutput = candOut;
    if (candOut && candIn)
    {
        bool ok = false;
        QStringList dirs;
        dirs << tr("Output") << tr("Input");
        const QString d = QInputDialog::getItem(this, tr("Add an interface"),
            tr("Output or input?"), dirs, 0, false, &ok);
        if (ok == false)
            return;
        useOutput = (d == dirs.at(0));
    }

    quint32 ln = 0;
    if (pickPluginLine(p, useOutput, ln) == false)
        return;

    const QStringList lines = useOutput ? p->outputs() : p->inputs();
    const QString label = lines.value(int(ln));
    if (label.isEmpty() == false)
    {
        m_pinnedLines.insert(p->name() + "|" + label);
        refresh();
    }
}

void ConnectionsTree::addTargetOnNewInterface(QLCIOPlugin *p)
{
    if (p == NULL)
        return;

    quint32 ln = 0;
    if (pickPluginLine(p, true, ln) == false)
        return;

    const QString label = p->outputs().value(int(ln));
    if (label.isEmpty() == false)
        m_pinnedLines.insert(p->name() + "|" + label);
    addManualTarget(p->name(), ln);   // prompts for the address; refreshes itself
}

void ConnectionsTree::patchUniverseTo(const QString &pluginName, quint32 line,
                                      bool output, bool feedback)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    QStringList names;
    QList<quint32> ids;
    foreach (Universe *uni, iomap->universes())
    {
        /* Feedback goes back to the board an input came from: only a
           universe with an input has anywhere to send it from. */
        if (feedback && uni->inputPatch() == NULL)
            continue;
        names << uni->name();
        ids << uni->id();
    }
    if (feedback && ids.isEmpty())
    {
        QMessageBox::information(this, tr("Patch feedback"),
                                 tr("No universe has an input yet. Patch the board's "
                                    "input to a universe first."));
        return;
    }
    const QString newLabel = tr("<new universe>");
    if (feedback == false)
        names << newLabel;

    bool ok = false;
    const QString pick = QInputDialog::getItem(
        this, tr("Patch universe"),
        tr("Patch which universe to %1?").arg(pluginName),
        names, 0, false, &ok);
    if (ok == false || pick.isEmpty())
        return;

    quint32 uniId = InputOutputMap::invalidUniverse();
    if (pick == newLabel)
    {
        /* Creating a universe changes the LIST, so the whole list is held --
           a patch-only capture could not undo the creation itself. */
        if (iomap->patchUndo() != NULL)
            iomap->patchUndo()->captureUniverses(tr("add a universe"));
        if (iomap->addUniverse() == false)
            return;
        QList<Universe *> all = iomap->universes();
        if (all.isEmpty())
            return;
        uniId = all.last()->id();
    }
    else
    {
        const int idx = names.indexOf(pick);
        if (idx < 0 || idx >= ids.count())
            return;
        uniId = ids.at(idx);
    }

    if (feedback)
    {
        setFeedback(uniId, pluginName, line);
        return;
    }

    bool done = false;
    QString targetAddr;
    quint32 targetPort = 0;
    if (output && pluginSupportsTargetsIn(m_doc, pluginName))
    {
        /* Where on this interface it goes, asked before anything changes. */
        if (askTargetPort(tr("Patch universe"), pluginName, line, uniId, true,
                          targetAddr, targetPort) == false)
        {
            refresh();
            return;
        }
    }
    if (output)
    {
        /* Replace, not append.
         *
           This used to add a patch at outputPatchesCount(), on the reasoning
           that a universe may legitimately fan out to several nodes. It can, in
           the engine -- but every other surface shows and edits ONE output per
           universe, so a universe quietly grew a second interface here and
           nothing else in the app ever mentioned it again. A universe now sends
           to one line, which is also what the engine enforces, so appending
           would simply be refused. */
        done = iomap->setOutputPatch(uniId, pluginName, QString(), line, false, 0);
        if (done && targetAddr.isEmpty() == false)
            applyTarget(uniId, pluginName, line, targetAddr, targetPort);
    }
    else
    {
        /* A universe has exactly one input patch, but nothing in the engine
           stops two universes subscribing to the SAME line -- and then every
           event arrives twice, once per universe, with nothing on screen
           explaining why one button press fired two cues. For MIDI that is
           essentially always a mistake; for other input protocols it is at
           least worth knowing. Warn rather than forbid: the engine permits it,
           and inventing a rule the rest of the app does not enforce would only
           move the surprise somewhere else. */
        const QList<quint32> clash = iomap->universesWithInputOn(pluginName, line);
        QStringList clashNames;
        foreach (quint32 cid, clash)
        {
            if (cid == uniId)
                continue;
            Universe *cu = iomap->universe(cid);
            clashNames << (cu != NULL ? tr("%1: %2").arg(cu->id() + 1).arg(cu->name())
                                      : tr("universe %1").arg(cid + 1));
        }
        if (clashNames.isEmpty() == false)
        {
            if (QMessageBox::warning(this, tr("Patch universe"),
                    tr("%1 already feeds %2.\n\nEvery message on this input "
                       "will arrive on both universes, firing anything bound "
                       "to it twice. Patch it anyway?")
                        .arg(pluginName).arg(clashNames.join(", ")),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                    != QMessageBox::Yes)
            {
                refresh();
                return;
            }
        }
        /* Phase R: what the show's controls on this universe move to, said
           before they move; Cancel leaves the patch. */
        const QStringList lines = iomap->pluginInputs(pluginName);
        const QString device = int(line) < lines.count() ? lines.at(int(line)) : pluginName;
        if (InputDeviceNotices::confirmRepatch(this, m_doc, uniId, device) == false)
        {
            refresh();
            return;
        }
        done = iomap->setInputPatch(uniId, pluginName, QString(), line);
        /* A board's lamps go back to it: paired (with a note and an undo
           step) when it has no feedback, else moved off the line the board
           patched here before left it on. Both go to feedbackLineFor(). */
        if (done && autoPairFeedback(uniId).isEmpty())
            iomap->feedbackFollowsInput(uniId);
        // Never a second, stale feedback to it left on a universe without an input.
        if (done)
            iomap->dropOrphanFeedback(uniId);
    }

    if (done == false)
        QMessageBox::warning(this, tr("Patch universe"),
                             output && iomap->lastPatchRefusal().isEmpty() == false
                             ? iomap->lastPatchRefusal()
                             : tr("Could not patch that universe to %1.").arg(pluginName));
    else
        m_doc->setModified();
    refresh();
}

void ConnectionsTree::forgetPendingPatch(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    if (QMessageBox::question(this, tr("Forget patch"),
            tr("Stop waiting for this universe's interface and unpatch it?\n\n"
               "The interface itself is unaffected -- this only clears what "
               "this universe was pointed at."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    tr("forget pending patch on universe %1").arg(universe + 1));

    // Pending outputs and any input/feedback patch kept offline alike.
    iomap->forgetOfflinePatches(universe);

    m_doc->setModified();
    refresh();
}

void ConnectionsTree::unpatchFromLine(quint32 universe, const QString &pluginName,
                                      quint32 line, bool output)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    /* The row is the universe's feedback on this line (a board's lamps), not
       a DMX output there: Unpatch takes the feedback off (bench 5: the
       FaderPort's feedback could not be unpatched; this unpatched the
       universe's first DMX output instead). */
    if (output)
    {
        Universe *uni = iomap->universe(universe);
        bool dmxHere = false;
        for (int i = 0; uni != NULL && i < uni->outputPatchesCount(); i++)
        {
            OutputPatch *op = uni->outputPatch(i);
            dmxHere = dmxHere || (op != NULL && op->plugin() != NULL
                                  && op->plugin()->name() == pluginName && op->output() == line);
        }
        OutputPatch *fb = iomap->feedbackPatch(universe);
        if (dmxHere == false && fb != NULL && fb->isPatched() && fb->pluginName() == pluginName
                && fb->output() == line)
        {
            setFeedback(universe, QString(), 0);
            return;
        }
    }
    /* The input's own port's feedback goes with it: a board unpatched
       keeps no lamps patched (and patched again, never two). */
    const InputOutputMap::FeedbackLine ownFeedback = output ? InputOutputMap::FeedbackLine()
                                                            : iomap->feedbackLineFor(universe);

    // What stops working with it, said first (phase R). The undo step is
    // taken only once the change is going ahead: PatchUndo holds one step,
    // and a Cancel must leave the previous one undoable.
    if (output == false
            && InputDeviceNotices::confirmRepatch(this, m_doc, universe, QString()) == false)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    tr("unpatch universe %1").arg(universe + 1));

    /* Patching to an empty plugin name is how this map clears a patch. */
    if (output)
    {
        Universe *uni = iomap->universe(universe);
        int index = 0;
        if (uni != NULL)
        {
            for (int i = 0; i < uni->outputPatchesCount(); i++)
            {
                OutputPatch *op = uni->outputPatch(i);
                if (op != NULL && op->plugin() != NULL
                        && op->plugin()->name() == pluginName && op->output() == line)
                {
                    index = i;
                    break;
                }
            }
        }
        iomap->setOutputPatch(universe, QString(), QString(), 0, false, index);
    }
    else
    {
        iomap->setInputPatch(universe, QString(), QString(), 0);
        OutputPatch *fb = iomap->feedbackPatch(universe);
        if (ownFeedback.plugin.isEmpty() == false && fb != NULL && fb->isPatched()
                && fb->pluginName() == ownFeedback.plugin && fb->output() == ownFeedback.line)
        {
            iomap->setOutputPatch(universe, KOutputNone, QString(), 0, true);
            postNote(tr("%1 unpatched from universe %2, its feedback with it")
                         .arg(ownFeedback.name).arg(universe + 1));
        }
    }
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::renameUniverse(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Rename universe"), tr("Universe name:"),
        QLineEdit::Normal, uni->name(), &ok);
    if (ok == false || name.isEmpty())
        return;

    iomap->setUniverseName(int(universe), name);
    m_doc->setModified();
    refresh();
}

bool ConnectionsTree::handleUniversalMenuAction(QAction *chosen, QTreeWidgetItem *item,
    QAction *collapseAll, QAction *expandAll, QAction *addUniv, QAction *delUniv)
{
    if (chosen == NULL)
        return false;
    if (m_pluralRetarget != NULL && chosen == m_pluralRetarget)
    {
        retargetSelection(QString());
        return true;
    }
    if (m_pluralPatch != NULL && chosen == m_pluralPatch)
    {
        patchSelectionTo(m_pluralUniverses);
        return true;
    }
    if (m_pluralUnpatch != NULL && chosen == m_pluralUnpatch)
    {
        unpatchLegs(m_pluralLegs);
        return true;
    }
    if (m_pluralModes.contains(chosen))
    {
        setTransmitModeOn(m_pluralUniverses, chosen->data().toString());
        return true;
    }
    if (chosen == collapseAll || chosen == expandAll)
    {
        setExpandedDeep(item, chosen == expandAll);
        return true;
    }
    if (chosen == addUniv)
    {
        addUniverse();
        return true;
    }
    if (delUniv != NULL && chosen == delUniv)
    {
        InputOutputMap *iomap = m_doc->inputOutputMap();
        if (iomap != NULL)
            deleteUniverse(iomap->universesCount() - 1);
        return true;
    }
    return false;
}

void ConnectionsTree::applyLevel()
{
    const bool edit = ShowLevel::shown(QStringLiteral("connections.edit"));
    m_tree->setEditTriggers(edit ? (QAbstractItemView::SelectedClicked | QAbstractItemView::EditKeyPressed)
                                 : QAbstractItemView::NoEditTriggers);
    // At Student the pane is read: its hint says so.
    if (m_panePlaceholder != nullptr)
        m_panePlaceholder->setText(edit ? tr("Select a universe on the left to see and change where "
                                             "it goes.")
                                        : tr("Select a universe on the left to see where it goes."));
}

QMenu *ConnectionsTree::readOnlyMenu(QTreeWidgetItem *item)
{
    /* What a student may do here: read the paperwork. The rest is one
       greyed line that says its level and, clicked, offers the switch. */
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("connectionsReadOnlyMenu"));
    menu->setToolTipsVisible(true);
    const QVariant uniVar = item != nullptr ? item->data(COL_NAME, ROLE_UNIVERSE) : QVariant();
    if (uniVar.isValid())
    {
        const quint32 uni = uniVar.toUInt();
        menu->addAction(tr("Patch List for U%1…").arg(uni + 1), this, [this, uni]() { openPatchList(uni); });
        menu->addSeparator();
    }
    QAction *edit = menu->addAction(tr("Patch, Rename, Add or Delete…"));
    edit->setObjectName(QStringLiteral("connectionsEditLine"));
    ShowLevel::instance()->bind(edit, QStringLiteral("connections.edit"));
    return menu;
}

void ConnectionsTree::openPatchList(quint32 universe)
{
    /* The patch list, only this universe's fixtures: not modal, so the
       tree stays usable beside it. */
    PatchListDialog::open(m_doc, this, int(universe));
}

void ConnectionsTree::appendUniversalMenuActions(QMenu &menu, QTreeWidgetItem *item,
    QAction *&collapseAll, QAction *&expandAll, QAction *&addUniv, QAction *&delUniv)
{
    // delUniv stays NULL from here (see the comment on addUniv below) -- kept
    // as a parameter purely so callers share one signature with
    // handleUniversalMenuAction() and don't need their own special case.
    Q_UNUSED(delUniv)

    /* The right-click canon (docs/design/CONTEXT_MENUS.md): what this place
       offers and the list's own view go on top, then the row's own items,
       with its Delete last. These are put in front of what the row added. */
    QList<QAction *> top;

    /* Deep branches are quick to open and tedious to close one triangle at a
       time, and the plugin and device rows had no menu at all -- so the rows
       most worth collapsing were the ones you could not act on. */
    if (item->childCount() > 0)
    {
        collapseAll = new QAction(tr("Collapse All Below"), &menu);
        expandAll = new QAction(tr("Expand All Below"), &menu);
        QMenu *view = new QMenu(tr("View"), &menu);     // two items of the list's own view (UX-80)
        view->addAction(collapseAll);
        view->addAction(expandAll);
        top << view->menuAction();
    }

    /* Add Universe, on EVERY row, not just empty space -- empty space was
       never a real route to it once every universe is patched to
       something, which is most of the time on a working rig: the tree
       fills its viewport and there is no empty space left to right-click.
       It reads fine anywhere because it does not reference anything
       specific to the row it is on.

       Delete Universe is deliberately NOT offered here: "Delete Universe
       'X'…" on an ArtNet row read as if deleting it were an ArtNet action.
       It has real, contextual homes: the universe's own row (KIND_UNIVERSE/
       UNPATCHED/PENDING offer "Delete Universe…", last), or empty space,
       which offers Add and Delete together. @p delUniv stays NULL here. */
    addUniv = new QAction(QIcon(":/edit_add.png"), tr("Add Universe"), &menu);
    addUniv->setObjectName(QStringLiteral("connAddUniverse"));
    top << addUniv;

    QAction *before = menu.actions().isEmpty() ? nullptr : menu.actions().first();
    for (QAction *a : top)
    {
        if (a == addUniv && top.size() > 1)
            menu.insertSeparator(before);
        menu.insertAction(before, a);
    }
    if (before != nullptr)
        menu.insertSeparator(before);
}

void ConnectionsTree::rerouteLine(const QString &pluginName, quint32 oldLine,
                                  const QList<quint32> &universes)
{
    if (universes.isEmpty())
        return;

    QLCIOPlugin *p = NULL;
    if (m_doc->ioPluginCache() != NULL)
    {
        foreach (QLCIOPlugin *cand, m_doc->ioPluginCache()->plugins())
            if (cand != NULL && cand->name() == pluginName)
                p = cand;
    }
    if (p == NULL)
        return;

    quint32 newLine = 0;
    if (pickPluginLine(p, true, newLine, int(oldLine)) == false)
        return;
    if (newLine == oldLine)
        return;

    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    const QString oldName = p->lineDescription(oldLine, true);
    const QString newName = p->lineDescription(newLine, true);
    if (QMessageBox::question(this, tr("Reroute interface"),
            tr("Move %1 universe%2 from \"%3\" to \"%4\"?")
                .arg(universes.count())
                .arg(universes.count() == 1 ? QString() : QString("s"))
                .arg(oldName).arg(newName),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(universes,
            tr("reroute %1 from \"%2\" to \"%3\"").arg(pluginName).arg(oldName).arg(newName));

    QStringList refused;
    foreach (quint32 uniId, universes)
    {
        Universe *u = iomap->universe(uniId);
        if (u == NULL)
            continue;
        for (int i = 0; i < u->outputPatchesCount(); i++)
        {
            OutputPatch *op = u->outputPatch(i);
            if (op != NULL && op->plugin() != NULL
                    && op->plugin()->name() == pluginName && op->output() == oldLine)
            {
                if (iomap->setOutputPatch(uniId, pluginName, QString(), newLine, false, i) == false
                    && iomap->lastPatchRefusal().isEmpty() == false)
                    refused << tr("%1: %2").arg(u->name(), iomap->lastPatchRefusal());
                break;
            }
        }
    }

    m_doc->setModified();
    refresh();
    // N1: a universe with Show-only fixtures stays where it was.
    if (refused.isEmpty() == false)
        QMessageBox::warning(this, tr("Reroute interface"), refused.join("\n\n"));
}

void ConnectionsTree::addUniverse()
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    // Creating a universe changes the whole list, same as the "new
    // universe" branch of patchUniverseTo() above — a patch-only capture
    // could not undo the creation itself.
    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->captureUniverses(tr("add a universe"));

    if (iomap->addUniverse() == false)
    {
        if (iomap->patchUndo() != NULL)
            iomap->patchUndo()->clear();
        return;
    }

    iomap->startUniverses();
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::deleteUniverse(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    /* Only the LAST universe can go: removeUniverse() refuses anything else
       rather than leave a gap in the numbering, which the whole patch API
       depends on (see InputOutputMap_Test::universeIdAlwaysEqualsItsArrayIndex).
       Say so BEFORE asking, rather than asking a question that cannot be
       honoured -- this used to warn about fixtures losing output, take a Yes,
       spend an undo step, and then do nothing at all, with no feedback. */
    if (universe + 1 != iomap->universesCount())
    {
        QMessageBox::information(this, tr("Delete universe"),
            tr("Only the last universe can be deleted — removing one from the "
               "middle would renumber the others and repoint every patch after "
               "it.\n\nDelete universe %1 first, and work back.")
                .arg(iomap->universesCount()));
        return;
    }

    /* Deleting a universe orphans every fixture patched into it -- they keep
       their universe id and simply lose output -- so this IS undoable, and the
       warning says which part is recoverable. */
    if (QMessageBox::question(
            this, tr("Delete universe"),
            tr("Delete \"%1\" completely?\n\nAny fixtures patched into it will "
               "lose their output until it is restored.").arg(uni->name()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->captureUniverses(tr("delete universe \"%1\"")
                                                 .arg(uni->name()));

    if (iomap->removeUniverse(int(universe)) == false)
    {
        /* Guarded above, so reaching here means the rule changed underneath
           us. Do not leave a spent undo step and a modified flag behind for a
           deletion that did not happen. */
        if (iomap->patchUndo() != NULL)
            iomap->patchUndo()->clear();
        QMessageBox::warning(this, tr("Delete universe"),
                             tr("\"%1\" could not be deleted.").arg(uni->name()));
        return;
    }

    m_doc->setModified();
    refresh();
}

void ConnectionsTree::setFeedback(quint32 universe, const QString &pluginName,
                                  quint32 line)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    /* Feedback is an output patch flagged as feedback; an empty plugin name
       clears it. */
    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    pluginName.isEmpty()
                                    ? tr("remove feedback on universe %1").arg(universe + 1)
                                    : tr("patch feedback on universe %1").arg(universe + 1));
    iomap->setOutputPatch(universe, pluginName, QString(), line, true, 0);
    m_doc->setModified();
    refresh();
    if (pluginName.isEmpty() == false)
    {
        const QStringList outs = iomap->pluginOutputs(pluginName);
        postNote(tr("Feedback goes back to %1")
                     .arg(int(line) < outs.count() ? outs.at(int(line)) : pluginName));
    }
}

ConnectionsTree::FeedbackMenu ConnectionsTree::addFeedbackActions(QMenu &menu, quint32 uni)
{
    /* Feedback: only where it can act. A universe with an input and no
       feedback offers the lines that can carry it; one that has it offers
       to drop it. */
    FeedbackMenu fb;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == NULL || iom->inputPatch(uni) == NULL || iom->inputPatch(uni)->plugin() == NULL)
        return fb;
    if (iom->feedbackPatch(uni) != NULL)
    {
        fb.remove = menu.addAction(tr("Remove Feedback"));
        return fb;
    }
    const QList<InputOutputMap::FeedbackLine> lines = iom->feedbackLines();
    if (lines.isEmpty())
        return fb;
    fb.send = menu.addMenu(tr("Send Feedback To…"));
    foreach (const InputOutputMap::FeedbackLine &fl, lines)
    {
        QAction *a = fb.send->addAction(tr("%1: %2").arg(fl.plugin, fl.name));
        a->setData(QVariantList() << fl.plugin << fl.line);
    }
    return fb;
}

bool ConnectionsTree::handleFeedbackAction(QAction *chosen, const FeedbackMenu &fb, quint32 uni)
{
    if (chosen == NULL)
        return false;
    if (fb.remove != NULL && chosen == fb.remove)
    {
        setFeedback(uni, QString(), 0);
        return true;
    }
    if (fb.send != NULL && chosen->data().canConvert<QVariantList>()
        && chosen->data().toList().count() == 2)
    {
        const QVariantList d = chosen->data().toList();
        setFeedback(uni, d.at(0).toString(), d.at(1).toUInt());
        return true;
    }
    return false;
}

void ConnectionsTree::showFeedbackNeeded(quint32 universe)
{
    selectUniverseInput(universe);
    postNote(tr("No single output matches this board. Right-click the board's output %1 "
                "Patch a Universe Here (feedback)…").arg(QString::fromUtf8("\u25b8")));
}

void ConnectionsTree::showInputNeeded(quint32 universe)
{
    selectUniverseInput(universe);
    postNote(tr("Universe %1's board is not here. Plug it in: it takes its patch back by itself. "
                "On another port: right-click that port %2 Patch a Universe Here (input)…")
                 .arg(universe + 1).arg(QString::fromUtf8("\u25b8")));
}

void ConnectionsTree::selectUniverseInput(quint32 universe)
{
    refresh();
    QTreeWidgetItem *best = NULL;
    QTreeWidgetItemIterator it(m_tree);
    for (; *it != NULL; ++it)
    {
        QTreeWidgetItem *i = *it;
        const int k = i->data(COL_NAME, ROLE_KIND).toInt();
        if ((k != KIND_UNIVERSE && k != KIND_UNPATCHED_UNIVERSE)
            || i->data(COL_NAME, ROLE_UNIVERSE).toUInt() != universe)
            continue;
        if (best == NULL || (i->data(COL_NAME, ROLE_OUTPUT).toBool() == false
                             && best->data(COL_NAME, ROLE_OUTPUT).toBool()))
            best = i;
    }
    if (best != NULL)
    {
        for (QTreeWidgetItem *p = best->parent(); p != NULL; p = p->parent())
            p->setExpanded(true);
        m_tree->setCurrentItem(best);
        m_tree->scrollToItem(best);
    }
}

QString ConnectionsTree::noteText() const
{
    return m_note != NULL ? m_note->text() : QString();
}

quint32 ConnectionsTree::selectedUniverse() const
{
    QTreeWidgetItem *cur = m_tree->currentItem();
    if (cur == NULL)
        return UINT_MAX;
    const int k = cur->data(COL_NAME, ROLE_KIND).toInt();
    if (k != KIND_UNIVERSE && k != KIND_UNPATCHED_UNIVERSE && k != KIND_PENDING_UNIVERSE)
        return UINT_MAX;
    return cur->data(COL_NAME, ROLE_UNIVERSE).toUInt();
}

void ConnectionsTree::postNote(const QString &text)
{
    if (m_note == NULL)
        return;
    m_note->setText(text);
    m_note->setVisible(text.isEmpty() == false);
    QPointer<QLabel> note(m_note);
    QTimer::singleShot(15000, this, [note, text]() {
        if (note != NULL && note->text() == text)
            note->hide();
    });
}

QString ConnectionsTree::autoPairFeedback(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return QString();
    /* Nothing to pair: say nothing, and capture nothing. */
    if (iomap->feedbackPatch(universe) != NULL || iomap->feedbackLineFor(universe).plugin.isEmpty())
        return QString();
    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    tr("pair feedback on universe %1").arg(universe + 1));
    const QString dev = iomap->pairFeedback(universe);
    if (dev.isEmpty() == false)
        postNote(tr("Feedback goes back to %1").arg(dev));
    return dev;
}

void ConnectionsTree::setProfile(quint32 universe, const QString &profileName)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    if (iomap->setInputProfile(universe, profileName) == false)
        QMessageBox::warning(this, tr("Input profile"),
                             tr("That universe has no input patch to apply a "
                                "profile to."));
    else
        m_doc->setModified();
    refresh();
}

void ConnectionsTree::configurePlugin(const QString &pluginName)
{
    if (m_doc->ioPluginCache() == NULL)
        return;
    foreach (QLCIOPlugin *p, m_doc->ioPluginCache()->plugins())
    {
        if (p != NULL && p->name() == pluginName)
        {
            p->configure();
            refresh();
            return;
        }
    }
}

bool ConnectionsTree::patchTarget(quint32 universe, const QString &pluginName,
                                  quint32 line, QString &address,
                                  quint32 &portAddress) const
{
    return m_patcher->patchTarget(universe, pluginName, line, address, portAddress);
}

void ConnectionsTree::patchUniverseToPort(const QString &pluginName, quint32 line,
                                          const QString &deviceAddress,
                                          quint32 portAddress)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    QStringList names;
    QList<quint32> ids;
    foreach (Universe *uni, iomap->universes())
    {
        names << uni->name();
        ids << uni->id();
    }
    const QString newLabel = tr("<new universe>");
    names << newLabel;

    bool ok = false;
    const QString pick = QInputDialog::getItem(
        this, tr("Patch to port"),
        tr("Patch which universe to %1 universe %2?")
            .arg(deviceAddress).arg(portAddressText(portAddress)),
        names, 0, false, &ok);
    if (ok == false || pick.isEmpty())
        return;

    quint32 uniId = InputOutputMap::invalidUniverse();
    if (pick == newLabel)
    {
        /* Creating a universe changes the LIST, so the whole list is held --
           a patch-only capture could not undo the creation itself. */
        if (iomap->patchUndo() != NULL)
            iomap->patchUndo()->captureUniverses(tr("add a universe"));
        if (iomap->addUniverse() == false)
            return;
        QList<Universe *> all = iomap->universes();
        if (all.isEmpty())
            return;
        uniId = all.last()->id();
    }
    else
    {
        const int idx = names.indexOf(pick);
        if (idx < 0 || idx >= ids.count())
            return;
        uniId = ids.at(idx);
    }

    const int index = iomap->outputPatchesCount(uniId);
    if (iomap->setOutputPatch(uniId, pluginName, QString(), line, false, index) == false)
    {
        QMessageBox::warning(this, tr("Patch to port"),
                             iomap->lastPatchRefusal().isEmpty() == false
                             ? iomap->lastPatchRefusal()
                             : tr("Could not patch that universe to %1.").arg(pluginName));
        return;
    }

    /* Patching alone only chooses an interface; without these the data goes
       wherever the plugin defaults to (broadcast) rather than to this node's
       port, and the tree would show it as untargeted. */
    applyTarget(uniId, pluginName, line, deviceAddress, portAddress);
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::setTransmitMode(quint32 universe, const QString &pluginName,
                                      quint32 line, const QString &mode)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    for (int i = 0; i < uni->outputPatchesCount(); i++)
    {
        OutputPatch *op = uni->outputPatch(i);
        if (op != NULL && op->plugin() != NULL
                && op->plugin()->name() == pluginName && op->output() == line)
        {
            op->setPluginParameter("transmitMode", mode);
            m_doc->setModified();
            break;
        }
    }
    refresh();
}

/** Read a plugin parameter off this universe's patch on this line.
 *
 *  Returns an invalid QVariant when the parameter is not set, which is NOT the
 *  same as zero: absent means the plugin's own default, and a caller that
 *  cannot tell the difference will show a value the rig is not using.
 */
QVariant ConnectionsTree::patchParameter(quint32 universe, const QString &pluginName,
                                         quint32 line, bool output,
                                         const QString &prop) const
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return QVariant();

    if (output == false)
    {
        InputPatch *ip = uni->inputPatch();
        if (ip == NULL || ip->plugin() == NULL
                || ip->plugin()->name() != pluginName || ip->input() != line)
            return QVariant();
        const QMap<QString, QVariant> params = ip->getPluginParameters();
        return params.contains(prop) ? params.value(prop) : QVariant();
    }

    for (int i = 0; i < uni->outputPatchesCount(); i++)
    {
        OutputPatch *op = uni->outputPatch(i);
        if (op == NULL || op->plugin() == NULL)
            continue;
        if (op->plugin()->name() != pluginName || op->output() != line)
            continue;
        const QMap<QString, QVariant> params = op->getPluginParameters();
        return params.contains(prop) ? params.value(prop) : QVariant();
    }
    return QVariant();
}

/** Set a plugin parameter on this universe's patch on this line. */
void ConnectionsTree::setPatchParameter(quint32 universe, const QString &pluginName,
                                        quint32 line, bool output,
                                        const QString &prop, const QVariant &value)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    tr("change %1 on universe %2")
                                        .arg(prop).arg(universe + 1));

    if (output == false)
    {
        InputPatch *ip = uni->inputPatch();
        if (ip != NULL && ip->plugin() != NULL
                && ip->plugin()->name() == pluginName && ip->input() == line)
        {
            ip->setPluginParameter(prop, value);
            m_doc->setModified();
            refresh();
        }
        return;
    }

    for (int i = 0; i < uni->outputPatchesCount(); i++)
    {
        OutputPatch *op = uni->outputPatch(i);
        if (op == NULL || op->plugin() == NULL)
            continue;
        if (op->plugin()->name() != pluginName || op->output() != line)
            continue;
        op->setPluginParameter(prop, value);
        emit iomap->outputPatchChanged(universe);
        m_doc->setModified();
        refresh();
        return;
    }
}

/** Repoint the feedback patch of a universe.
 *
 *  Feedback stores its destination under the SAME keys as an output patch --
 *  outputIP and outputUni -- because it is an output patch; it just happens to
 *  carry values back to a control surface rather than to a fixture. Which is
 *  why this can reuse applyTarget's sibling logic rather than inventing a
 *  parallel one.
 */
void ConnectionsTree::retargetFeedback(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    OutputPatch *fb = uni ? uni->feedbackPatch() : NULL;
    if (fb == NULL)
        return;

    const QMap<QString, QVariant> params = fb->getPluginParameters();

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(QList<quint32>() << universe,
                                    tr("retarget feedback on universe %1")
                                        .arg(universe + 1));

    bool ok = false;
    const QString addr = QInputDialog::getText(
        this, tr("Feedback target"),
        tr("Send feedback to which address? Leave empty to broadcast:"),
        QLineEdit::Normal, params.value("outputIP").toString(), &ok).trimmed();
    if (ok == false)
        return;

    if (addr.isEmpty())
    {
        // Address and port back to broadcast in one step (review 21).
        fb->setPluginParameters({}, { QStringLiteral("outputIP"), QStringLiteral("outputUni") });
        m_doc->setModified();
        refresh();
        return;
    }

    const quint32 cur = params.value("outputUni", universe).toUInt();
    const QString curTxt = QString("%1:%2:%3").arg((cur >> 8) & 0x7F)
                           .arg((cur >> 4) & 0x0F).arg(cur & 0x0F);
    const QString txt = QInputDialog::getText(
        this, tr("Feedback target"),
        tr("Feedback port address on %1, as net:subnet:universe:").arg(addr),
        QLineEdit::Normal, curTxt, &ok).trimmed();
    if (ok == false)
        return;

    const QStringList parts = txt.split(':');
    bool okNet = false, okSub = false, okUni = false;
    const uint net = parts.value(0).toUInt(&okNet);
    const uint sub = parts.value(1).toUInt(&okSub);
    const uint u = parts.value(2).toUInt(&okUni);
    if (parts.count() != 3 || !okNet || !okSub || !okUni
            || net > 127 || sub > 15 || u > 15)
    {
        QMessageBox::warning(this, tr("Feedback target"),
            tr("\"%1\" is not a port address. Expected net:subnet:universe, "
               "with net 0-127 and subnet and universe 0-15.").arg(txt));
        return;
    }

    fb->setPluginParameter("outputIP", addr);
    fb->setPluginParameter("outputUni", quint32((net << 8) | (sub << 4) | u));
    m_doc->setModified();
    refresh();
}
quint32 ConnectionsTree::universeOnTarget(const QString &pluginName, quint32 line,
                                          const QString &address, quint32 portAddress,
                                          quint32 exceptUniverse) const
{
    return m_patcher->universeOnTarget(pluginName, line, address, portAddress,
                                       exceptUniverse);
}

bool ConnectionsTree::applyTarget(quint32 universe, const QString &pluginName,
                                  quint32 line, const QString &address,
                                  quint32 portAddress)
{
    return m_patcher->applyTarget(universe, pluginName, line, address, portAddress);
}

void ConnectionsTree::retargetPatch(quint32 universe, const QString &pluginName,
                                    quint32 line)
{
    m_patcher->retargetPatch(universe, pluginName, line);
}

/** The universes currently selected, in row order.
 *
 *  Returns them only when they agree on one plugin, and reports each one's
 *  line alongside. A selection spanning two protocols has no single meaning
 *  for "aim these at a node" -- the caller refuses rather than guessing which
 *  half was meant.
 */
QList<quint32> ConnectionsTree::selectedUniverses(QString &pluginName,
                                                  QList<quint32> &lines) const
{
    QList<quint32> unis;
    lines.clear();
    pluginName.clear();

    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
    {
        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() == false)
            continue;
        if (it->data(COL_NAME, ROLE_OUTPUT).toBool() == false)
            continue;   // inputs and feedback have no port to number up

        const quint32 u = uv.toUInt();
        if (unis.contains(u))
            continue;   // a universe fanned out appears on several rows

        const QString plug = it->data(COL_NAME, ROLE_PLUGIN).toString();
        if (pluginName.isEmpty())
            pluginName = plug;
        else if (plug != pluginName)
        {
            lines.clear();
            unis.clear();
            pluginName.clear();
            return unis;
        }

        unis << u;
        lines << it->data(COL_NAME, ROLE_LINE).toUInt();
    }
    return unis;
}

/** Aim every selected universe at one node, numbering the ports upward.
 *
 *  This is the whole reason for multi-select. Sixteen universes leaving by one
 *  node on consecutive ports is an ordinary rig and sixteen separate dialogs
 *  is not an ordinary way to describe it. The port address increments per
 *  universe in the order they were selected (see m_selectionOrder).
 *
 *  Undo is captured for the entire set as one step, so a wrong node address
 *  costs one button press rather than sixteen corrections -- which is the
 *  condition on which this feature is worth having at all.
 */
void ConnectionsTree::retargetSelection(const QString &pluginName)
{
    Q_UNUSED(pluginName)

    QString plug;
    QList<quint32> lines;
    QList<quint32> unis = selectedUniverses(plug, lines);
    if (unis.count() < 2 || plug.isEmpty())
        return;

    /* Numbered in the order they were picked, same as "Patch N selected
       universes to…" -- not the order the tree happens to list them in. */
    {
        const QList<quint32> picked = orderedSelectedUniverses();
        QList<quint32> u2, l2;
        foreach (quint32 u, picked)
        {
            const int i = unis.indexOf(u);
            if (i >= 0)
            {
                u2 << u;
                l2 << lines.at(i);
            }
        }
        if (u2.count() == unis.count())
        {
            unis = u2;
            lines = l2;
        }
    }

    bool ok = false;
    /* The devices this interface lists come first, as in every other patch
       question here; the first port to number up from then starts at that
       device's first free one. */
    QString addr;
    /* Never 0:0:0 by default: that is a real rig's universe somewhere. The
       first universe's own number, as the plugin sends it untold. */
    QString firstText = portAddressText(unis.first());
    const QList<TargetChoice> known = visibleTargets(plug, lines.first());
    if (known.isEmpty() == false)
    {
        QStringList labels;
        foreach (const TargetChoice &t, known)
            labels << (t.ports.isEmpty() ? t.label
                       : tr("%1 — %n port(s)", "", int(t.ports.count())).arg(t.label));
        const QString other = tr("Another address…");
        labels << other;
        const QString pick = QInputDialog::getItem(this,
            tr("Retarget %1 universes").arg(unis.count()),
            tr("Send all %1 selected universes to which device?").arg(unis.count()),
            labels, 0, false, &ok);
        if (ok == false)
            return;
        const int idx = labels.indexOf(pick);
        if (idx >= 0 && idx < known.count())
        {
            const TargetChoice &t = known.at(idx);
            addr = t.address;
            foreach (quint32 pa, t.ports)
            {
                const quint32 owner = universeOnTarget(plug, lines.first(), addr, pa,
                                                       InputOutputMap::invalidUniverse());
                if (owner == InputOutputMap::invalidUniverse() || unis.contains(owner))
                {
                    firstText = portAddressText(pa);
                    break;
                }
            }
        }
    }
    if (addr.isEmpty())
    {
        addr = QInputDialog::getText(
            this, tr("Retarget %1 universes").arg(unis.count()),
            tr("Send all %1 selected universes to which address?").arg(unis.count()),
            QLineEdit::Normal, QString(), &ok).trimmed();
        if (ok == false || addr.isEmpty())
            return;
    }

    const QString txt = QInputDialog::getText(
        this, tr("Retarget %1 universes").arg(unis.count()),
        tr("Art-Net universe for the FIRST of them: a number (15) or "
           "net:subnet:universe (0:0:15).\nThe rest follow on consecutive ports."),
        QLineEdit::Normal, firstText, &ok).trimmed();
    if (ok == false)
        return;

    quint32 first = 0;
    if (UniversePatcher::parsePortAddress(txt, first) == false)
    {
        QMessageBox::warning(this, tr("Retarget %1 universes").arg(unis.count()),
                             UniversePatcher::portAddressError(txt));
        return;
    }

    /* Art-Net port addresses are a packed 15-bit field, so incrementing runs
       off the end at 0x7FFF rather than wrapping into a neighbour's net.
       Refuse up front instead of silently aiming the tail of the selection
       somewhere absurd. */
    if (quint32(first + unis.count() - 1) > 0x7FFF)
    {
        QMessageBox::warning(this, tr("Retarget %1 universes").arg(unis.count()),
            tr("Numbering %1 universes up from %2 runs past the last Art-Net "
               "port address. Start lower.").arg(unis.count()).arg(txt));
        return;
    }

    const quint32 last = first + quint32(unis.count() - 1);
    if (QMessageBox::question(this, tr("Retarget %1 universes").arg(unis.count()),
            tr("Aim %1 universes at %2, on ports %3:%4:%5 through %6:%7:%8?")
                .arg(unis.count()).arg(addr)
                .arg((first >> 8) & 0x7F).arg((first >> 4) & 0x0F).arg(first & 0x0F)
                .arg((last >> 8) & 0x7F).arg((last >> 4) & 0x0F).arg(last & 0x0F),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes)
        return;

    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap != NULL && iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(unis, tr("retarget %1 universes to %2")
                                              .arg(unis.count()).arg(addr));

    int applied = 0, taken = 0;
    for (int i = 0; i < unis.count(); i++)
    {
        const quint32 port = first + quint32(i);
        if (applyTarget(unis.at(i), plug, lines.at(i), addr, port))
            applied++;
        else if (universeOnTarget(plug, lines.at(i), addr, port, unis.at(i))
                 != InputOutputMap::invalidUniverse())
            taken++;
    }

    m_doc->setModified();
    refresh();

    if (applied != unis.count())
    {
        /* A run that collides part-way is the common case -- numbering upward
           from a start that overlaps universes already on the node -- and it is
           worth saying so, because the fix is to start somewhere else rather
           than to go hunting for an unpatched universe. */
        if (taken > 0)
            QMessageBox::warning(this, tr("Retarget %1 universes").arg(unis.count()),
                tr("%1 of %2 were repointed. %3 stopped because another universe "
                   "already sends to that port on %4 -- start the numbering "
                   "somewhere clear of what is already there.")
                    .arg(applied).arg(unis.count()).arg(taken).arg(addr));
        else
            QMessageBox::warning(this, tr("Retarget %1 universes").arg(unis.count()),
                tr("%1 of %2 were repointed; the rest are no longer patched to %3.")
                    .arg(applied).arg(unis.count()).arg(plug));
    }
}

/*********************************************************************
 * Multi-universe patch / unpatch
 *********************************************************************/

QList<ConnectionsTree::TargetChoice>
ConnectionsTree::visibleTargets(const QString &pluginName, quint32 line) const
{
    return m_patcher->visibleTargets(pluginName, line);
}

QList<ConnectionsTree::TargetPortChoice>
ConnectionsTree::targetPortChoices(const QString &pluginName, quint32 line,
                                   quint32 universe) const
{
    return m_patcher->targetPortChoices(pluginName, line, universe);
}

bool ConnectionsTree::askTargetPort(const QString &title, const QString &pluginName,
                                    quint32 line, quint32 universe, bool allowBroadcast,
                                    QString &address, quint32 &port)
{
    return m_patcher->askTargetPort(title, pluginName, line, universe, allowBroadcast,
                                    address, port);
}

void ConnectionsTree::syncSelectionOrder()
{
    /* Everything selected now, in list order. QTreeWidgetItemIterator walks
       in display order, and a fanned-out universe on several rows is still
       one universe. */
    QList<quint32> now;
    for (QTreeWidgetItemIterator it(m_tree, QTreeWidgetItemIterator::Selected); *it; ++it)
    {
        const QVariant uv = (*it)->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() == false || uv.toUInt() == Universe::invalid())
            continue;
        if (now.contains(uv.toUInt()) == false)
            now << uv.toUInt();
    }

    /* Keep the picking order of what is still selected, then append what is
       new. One ctrl-click adds one; a shift-click range adds several at once,
       which only the list can order. A plain click replaces the selection,
       so the order starts again from it. */
    QList<quint32> order;
    foreach (quint32 u, m_selectionOrder)
        if (now.contains(u))
            order << u;
    foreach (quint32 u, now)
        if (order.contains(u) == false)
            order << u;
    m_selectionOrder = order;
}

QList<quint32> ConnectionsTree::orderedSelectedUniverses()
{
    syncSelectionOrder();
    return m_selectionOrder;
}

ConnectionsTree::OrderedPatch ConnectionsTree::planOrderedPatch(
        const QList<quint32> &universes, const QString &pluginName, quint32 line,
        const QString &address, const QList<quint32> &ports,
        const QStringList &portNames, bool linesAsPorts) const
{
    return m_patcher->planOrderedPatch(universes, pluginName, line, address, ports,
                                       portNames, linesAsPorts);
}

int ConnectionsTree::applyOrderedPatch(const OrderedPatch &plan)
{
    return m_patcher->applyOrderedPatch(plan);
}

void ConnectionsTree::patchSelectionTo(const QList<quint32> &universes)
{
    m_patcher->patchSelectionTo(universes);
}

QList<ConnectionsTree::UnpatchLeg> ConnectionsTree::selectedUnpatchLegs() const
{
    QList<UnpatchLeg> legs;
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return legs;

    for (QTreeWidgetItemIterator it(m_tree, QTreeWidgetItemIterator::Selected); *it; ++it)
    {
        QTreeWidgetItem *item = *it;
        const QVariant uv = item->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() == false || uv.toUInt() == Universe::invalid())
            continue;
        Universe *u = iomap->universe(uv.toUInt());
        if (u == NULL)
            continue;

        UnpatchLeg leg;
        leg.universe = uv.toUInt();
        const int kind = item->data(COL_NAME, ROLE_KIND).toInt();
        if (kind == KIND_PENDING_UNIVERSE)
        {
            leg.pending = true;
        }
        else if (kind == KIND_UNIVERSE || kind == KIND_PORT)
        {
            /* A feedback row is the universe's route BACK to a controller,
               not its output; "unpatch these universes" is not a request to
               cut that. */
            if (item->text(COL_DETAIL) == tr("feedback"))
                continue;
            leg.pluginName = item->data(COL_NAME, ROLE_PLUGIN).toString();
            leg.line = item->data(COL_NAME, ROLE_LINE).toUInt();
            leg.output = item->data(COL_NAME, ROLE_OUTPUT).toBool();
            bool exists = false;
            if (leg.output)
            {
                for (int i = 0; i < u->outputPatchesCount() && !exists; i++)
                {
                    OutputPatch *op = u->outputPatch(i);
                    exists = (op != NULL && op->plugin() != NULL
                              && op->plugin()->name() == leg.pluginName
                              && op->output() == leg.line);
                }
            }
            else
            {
                exists = (u->inputPatch() != NULL);
            }
            if (exists == false)
                continue;
        }
        else
        {
            continue;       // not patched: nothing to remove
        }

        bool dup = false;
        foreach (const UnpatchLeg &l, legs)
            dup = dup || (l.universe == leg.universe && l.pending == leg.pending
                          && l.pluginName == leg.pluginName && l.line == leg.line
                          && l.output == leg.output);
        if (dup == false)
            legs << leg;
    }
    return legs;
}

void ConnectionsTree::unpatchLegs(const QList<UnpatchLeg> &legs)
{
    m_patcher->unpatchLegs(legs);
}

/** Declare a target discovery cannot find.
 *
 *  The address is the identity -- it is what a patch points at and the only
 *  handle a node that has never answered has -- so it is required and the
 *  name is not. A name typed here is stored as an ordinary target alias, the
 *  same field the inline rename writes, so when the real node does show up it
 *  arrives already labelled instead of reverting to a bare IP.
 */
QString ConnectionsTree::addManualTarget(const QString &pluginName, quint32 line)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return QString();

    bool ok = false;
    const QString addr = QInputDialog::getText(
        this, tr("Add target"),
        tr("Address of the target (an IP, or a hostname this console can "
           "resolve). If the real address isn't known yet, any placeholder "
           "text works too -- retarget the universe once it is:"),
        QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok == false)
        return QString();
    if (addr.isEmpty())
    {
        QMessageBox::information(this, tr("Add target"),
            tr("A target needs some address or placeholder text to be known "
               "by -- nothing was declared."));
        return QString();
    }

    if (iomap->isManualTarget(addr))
    {
        QMessageBox::information(this, tr("Add target"),
            tr("%1 is already declared.").arg(addr));
        return QString();
    }

    /* Names are kept by address. An address declared again -- a new box
       given an old box's IP -- opens on the name it already has, to keep
       or change; what is typed is the name, and an empty one clears it.
       Left alone, an empty answer kept the old box's name unseen, and every
       universe sent there read as that box ("why does U07 read FART2(SR)"). */
    const QString name = QInputDialog::getText(
        this, tr("Add target"),
        tr("A name for %1 — optional:").arg(addr),
        QLineEdit::Normal, iomap->targetAlias(addr), &ok).trimmed();

    iomap->addManualTarget(pluginName, line, addr);
    if (ok)
        iomap->setTargetAlias(addr, name);

    /* Declaring a target is exactly the moment someone wants to know whether
       it is actually there. Leaving that to the next periodic rescan (up to
       five seconds, or however long until "Rescan" is clicked by hand) made
       "add a target by IP" look like it had silently done nothing. */
    if (m_doc->ioPluginCache() != NULL)
    {
        foreach (QLCIOPlugin *p, m_doc->ioPluginCache()->plugins())
            if (p != NULL && p->name() == pluginName && p->supportsOutputTargets())
                p->probeTarget(addr);
    }

    m_doc->setModified();
    refresh();
    return addr;
}

/** Same target-declaration flow as addManualTarget(), except the ports come
 *  from a device profile someone picked instead of "Add port..." typed by
 *  hand once per port -- the two calls a profile saves are exactly the ones
 *  a manual patch-ahead already needed, just batched. */
void ConnectionsTree::addTargetFromLibrary(const QString &pluginName, quint32 line)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    QList<DeviceProfile> matching;
    foreach (const DeviceProfile &dp, loadDeviceProfiles())
        if (dp.protocol == pluginName)
            matching << dp;

    if (matching.isEmpty())
    {
        QMessageBox::information(this, tr("Add target from library"),
            tr("No device profiles are available for %1.").arg(pluginName));
        return;
    }

    QStringList labels;
    foreach (const DeviceProfile &dp, matching)
        labels << tr("%1 %2 (%3 port%4)").arg(dp.manufacturer, dp.model)
                      .arg(dp.ports.count()).arg(dp.ports.count() == 1 ? QString() : QString("s"));

    bool ok = false;
    const QString picked = QInputDialog::getItem(this, tr("Add target from library"),
        tr("Device:"), labels, 0, false, &ok);
    if (ok == false)
        return;

    const int idx = labels.indexOf(picked);
    if (idx < 0)
        return;
    const DeviceProfile &dp = matching.at(idx);

    const QString addr = addManualTarget(pluginName, line);
    if (addr.isEmpty())
        return;

    foreach (quint32 portAddr, dp.ports)
        iomap->addManualPort(addr, portAddr);

    m_doc->setModified();
    refresh();
}

/** Add a port to a hand-declared target.
 *
 *  Asked for in Art-Net's own net:sub:universe terms rather than as a raw
 *  number, because that is what is printed on the node's display and typed
 *  into its front panel; converting in your head from the packed 15-bit form
 *  is a step that exists only because of how the protocol stores it.
 */
void ConnectionsTree::addManualPort(const QString &address)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    bool ok = false;
    const QString txt = QInputDialog::getText(
        this, tr("Add port"),
        tr("Art-Net universe of the port on %1: a number (15) or net:subnet:universe "
           "(0:0:15):").arg(address), QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok == false || txt.isEmpty())
        return;

    quint32 pa = 0;
    if (UniversePatcher::parsePortAddress(txt, pa) == false)
    {
        QMessageBox::warning(this, tr("Add port"), UniversePatcher::portAddressError(txt));
        return;
    }

    iomap->addManualPort(address, pa);
    m_doc->setModified();
    refresh();
}

/** Drop a hand-declared target.
 *
 *  Patches aimed at this address are left in place on purpose. Removing a
 *  description of where something lives must not silently unpatch a universe
 *  -- that is a different, much larger action, and it has its own menu entry
 *  on the universe itself.
 */
void ConnectionsTree::forgetTarget(const QString &address)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    if (QMessageBox::question(this, tr("Forget target"),
            tr("Forget %1 and its ports?\n\nUniverses patched to it stay "
               "patched; only the description of the target goes away.")
                .arg(address),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes)
        return;

    iomap->removeManualTarget(address);
    /* Its name goes with it unless something still goes by that address --
       a universe sent there, or a device answering from it. Kept, it came
       back on whatever was declared at that address next. */
    bool inUse = false;
    for (quint32 u = 0; inUse == false && u < iomap->universesCount(); u++)
    {
        Universe *uni = iomap->universe(u);
        if (uni == NULL)
            continue;
        QList<OutputPatch *> legs;
        for (int i = 0; i < uni->outputPatchesCount(); i++)
            legs << uni->outputPatch(i);
        legs << uni->feedbackPatch();
        foreach (OutputPatch *op, legs)
        {
            if (op == NULL)
                continue;
            const QMap<QString, QVariant> pp = op->getPluginParameters();
            for (auto it = pp.constBegin(); inUse == false && it != pp.constEnd(); ++it)
                inUse = it.key().startsWith(QLatin1String("outputIP")) && it.value().toString() == address;
        }
    }
    if (inUse == false && m_doc->ioPluginCache() != NULL)
    {
        foreach (QLCIOPlugin *p, m_doc->ioPluginCache()->plugins())
        {
            if (p == NULL)
                continue;
            foreach (const QLCIOPlugin::Device &dev, p->discoveredDevices())
                inUse = inUse || dev.address == address;
        }
    }
    if (inUse == false)
        iomap->setTargetAlias(address, QString());
    m_doc->setModified();
    refresh();
}

/** Render ordered name/value pairs as a tooltip.
 *
 *  A table rather than lines of "key: value" because the values are the part
 *  being scanned -- an operator is looking for the firmware, or for the port
 *  that says SHORT DETECTED -- and ragged left edges make that a search
 *  instead of a glance.
 */
QString ConnectionsTree::propertyTooltip(const QString &title,
                                         const QList<QPair<QString, QString> > &props)
{
    if (props.isEmpty())
        return QString();

    QString html = QString("<b>%1</b><table cellspacing='0' cellpadding='2'>")
                   .arg(title.toHtmlEscaped());
    for (int i = 0; i < props.count(); i++)
    {
        html += QString("<tr><td align='right'><i>%1</i></td><td>%2</td></tr>")
                .arg(props.at(i).first.toHtmlEscaped())
                .arg(props.at(i).second.toHtmlEscaped());
    }
    html += "</table>";
    return html;
}

void ConnectionsTree::setRowTooltip(QTreeWidgetItem *item, const QString &html)
{
    if (item == NULL || html.isEmpty())
        return;
    /* On every column: the pointer lands wherever the row is widest, and a
       tooltip that only exists over one cell reads as no tooltip at all. */
    for (int c = 0; c < 3; c++)
        item->setToolTip(c, html);
}

void ConnectionsTree::setCarriesFixtures(QTreeWidgetItem *item, quint32 universeId) const
{
    if (item == NULL || m_doc == NULL)
        return;

    /* qMax(1, ...) matches how the rest of the app counts heads (see e.g.
       createfixturegroup.cpp) -- a head-less/dimmer fixture still counts
       as one real thing patched in. */
    int nfx = 0, nheads = 0, lastCh = 0;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == NULL || !fx->isPatched() || fx->universe() != universeId)
            continue;
        nfx++;
        nheads += qMax(1, fx->heads());
        lastCh = qMax(lastCh, int(fx->address() + fx->channels()));
    }
    if (nfx == 0)
        return;

    item->setText(COL_CARRIES, nheads != nfx
        ? tr("%1 fx · %2 heads · %3/512").arg(nfx).arg(nheads).arg(lastCh)
        : tr("%1 fx · %2/512").arg(nfx).arg(lastCh));
    if (lastCh > 512)
        item->setForeground(COL_CARRIES, QBrush(QColor(220, 90, 90)));
}

/** Give an interface an operator-facing name. */
void ConnectionsTree::renameLine(const QString &pluginName, const QString &lineName)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL || lineName.isEmpty())
        return;

    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Name interface"),
        tr("A name for %1 — leave empty to clear:").arg(lineName),
        QLineEdit::Normal, iomap->lineAlias(pluginName, lineName), &ok);
    if (ok == false)
        return;

    iomap->setLineAlias(pluginName, lineName, name.trimmed());
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::renameTarget(const QString &address)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Name target"),
        tr("A name for %1 — leave empty to clear:").arg(address),
        QLineEdit::Normal, iomap->targetAlias(address), &ok);
    if (ok == false)
        return;

    iomap->setTargetAlias(address, name.trimmed());
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::patchToNewTarget(const QString &pluginName, quint32 line)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    bool ok = false;
    const QString addr = QInputDialog::getText(
        this, tr("Patch to a new target"),
        tr("Target address (a node IP, or a broadcast address):"),
        QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok == false || addr.isEmpty())
        return;

    const int portAddr = QInputDialog::getInt(
        this, tr("Patch to a new target"),
        tr("Port address on that target:"), 0, 0, 32767, 1, &ok);
    if (ok == false)
        return;

    /* Deliberately no reachability check. A target that is absent on the bench
       is routinely present on the rig, and refusing to configure it here would
       make the console useless for prep. It simply shows as
       "configured - not heard from" until something answers. */
    patchUniverseToPort(pluginName, line, addr, quint32(portAddr));
}

void ConnectionsTree::slotItemChanged(QTreeWidgetItem *item, int column)
{
    /* refresh() rewrites every row, which fires this for each one; without the
       guard a rebuild would write each row's text back as an alias. */
    if (m_rebuilding || item == NULL || column != COL_NAME)
        return;
    const int ekind = item->data(COL_NAME, ROLE_KIND).toInt();
    if (ekind == KIND_OUTPUT_LEG)
    {
        /* "Output 2" is not a name to type over. */
        QTimer::singleShot(0, this, [this]() { refresh(); });
        return;
    }
    if (ekind != KIND_DEVICE && ekind != KIND_LINE && ekind != KIND_UNIVERSE
            && ekind != KIND_PENDING_UNIVERSE && ekind != KIND_UNPATCHED_UNIVERSE)
        return;

    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    /* Universe rows (patched, pending, or unpatched -- same "Rename
       universe..." offered on all three from the context menu) show as
       "<id+1>: <name>", the one authoritative-number-plus-free-form-name
       shape used everywhere in the tree. Strip the number back off rather
       than storing it into the name, which would otherwise bake a stale id
       into the name the moment universes are reordered. */
    if (ekind == KIND_UNIVERSE || ekind == KIND_PENDING_UNIVERSE || ekind == KIND_UNPATCHED_UNIVERSE)
    {
        const quint32 uniId = item->data(COL_NAME, ROLE_UNIVERSE).toUInt();
        Universe *uni = iomap->universe(uniId);
        if (uni == NULL)
            return;

        QString name = item->text(COL_NAME).trimmed();
        const QString prefix = QString("%1: ").arg(uni->id() + 1);
        if (name.startsWith(prefix))
            name.remove(0, prefix.length());
        name = name.trimmed();
        if (name.isEmpty() || name == uni->name())
            return;

        iomap->setUniverseName(int(uniId), name);
        m_doc->setModified();
        refresh();
        return;
    }

    /* Interfaces are named the same way targets are -- same decorated
       "Name (identity)" display, same need to strip the identity back off
       before storing -- but keyed by plugin and line string rather than by
       address. */
    if (ekind == KIND_LINE)
    {
        const QString lineName = item->data(COL_NAME, ROLE_LINENAME).toString();
        const QString plug = item->data(COL_NAME, ROLE_PLUGIN).toString();
        if (lineName.isEmpty() || plug.isEmpty())
            return;

        QString lname = item->text(COL_NAME).trimmed();
        const QString lsuffix = QString(" (%1)").arg(lineName);
        if (lname.endsWith(lsuffix))
            lname.chop(lsuffix.length());
        if (lname == lineName)
            lname.clear();
        lname = lname.trimmed();
        if (lname == iomap->lineAlias(plug, lineName))
            return;

        iomap->setLineAlias(plug, lineName, lname);
        m_doc->setModified();
        refresh();
        return;
    }

    const QString addr = item->data(COL_NAME, ROLE_ADDRESS).toString();
    if (addr.isEmpty())
        return;

    /* QTreeWidgetItem stores DisplayRole and EditRole in the same slot, so the
       editor necessarily shows the decorated "Name (1.2.3.4)" text. Strip the
       address back off rather than saving it into the alias, which would
       otherwise accumulate a new set of parentheses on every edit. */
    QString name = item->text(COL_NAME).trimmed();
    const QString suffix = QString(" (%1)").arg(addr);
    if (name.endsWith(suffix))
        name.chop(suffix.length());
    if (name == addr)
        name.clear();
    name = name.trimmed();
    if (name == iomap->targetAlias(addr))
        return;

    iomap->setTargetAlias(addr, name);
    m_doc->setModified();
    refresh();
}

void ConnectionsTree::buildUniverseList()
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL)
        return;

    // Kept across the rebuild every few seconds: where you were, what you had.
    const QPoint scroll(m_tree->horizontalScrollBar()->value(),
                        m_tree->verticalScrollBar()->value());
    const QHash<QString, bool> folds = searchFolds();
    QSet<quint32> selected;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
        selected.insert(it->data(COL_NAME, ROLE_UNIVERSE).toUInt());
    const quint32 current = m_tree->currentItem() != NULL
        ? m_tree->currentItem()->data(COL_NAME, ROLE_UNIVERSE).toUInt() : Universe::invalid();
    /* An output row picked under its universe: that row again, not its universe's. */
    QString currentLeg;
    if (m_tree->currentItem() != NULL
            && m_tree->currentItem()->data(COL_NAME, ROLE_KIND).toInt() == KIND_OUTPUT_LEG)
        currentLeg = m_tree->currentItem()->data(COL_NAME, ROLE_LEGID).toString();
    QString currentShowControl;
    if (m_tree->currentItem() != NULL && m_tree->currentItem()->isSelected())
    {
        const int ck = m_tree->currentItem()->data(COL_NAME, ROLE_KIND).toInt();
        if (ck == KIND_SHOWCONTROL)
            currentShowControl = m_tree->currentItem()->data(COL_NAME, ROLE_PLUGIN).toString();
        else if (ck == KIND_SHOWCONTROL_BRANCH)
            currentShowControl = QStringLiteral("*");
    }

    m_rebuilding = true;
    m_tree->clear();
    m_tree->setRootIsDecorated(false);

    /* Where an output leg goes, in words (UniversePatcher::outputLegText(),
       which the Fixture Manager's universe menu uses too): "Art-Net → CS1
       (172.18.2.211) · port 1 · universe 0:0:0". */
    QHash<QString, QList<TargetChoice> > targetsByLine;   // asked once per rebuild
    auto legText = [this, &targetsByLine](OutputPatch *op) {
        return m_patcher->outputLegText(op, &targetsByLine);
    };

    /* "an 'active' only view": a universe nothing is patched into and that
       goes nowhere is hidden unless "Show unused universes" is ticked. Only
       hidden -- universes are numbered by position and every patch refers to
       them, so one from the middle can't be removed without renumbering the
       rest. */
    const bool showUnused = m_showUnused != NULL && m_showUnused->isChecked();
    QSet<quint32> carrying;
    foreach (Fixture *fx, m_doc->fixtures())
        if (fx != NULL && fx->isPatched())
            carrying.insert(fx->universe());
    int hidden = 0;
    bool anyOutputRows = false;
    foreach (Universe *u, iomap->universes())
    {
        if (u == NULL)
            continue;
        const bool inUse = carrying.contains(u->id()) || u->outputPatchesCount() > 0
                           || u->inputPatch() != NULL || u->offlinePatches().isEmpty() == false;
        if (!inUse && !showUnused)
        {
            ++hidden;
            continue;
        }
        QTreeWidgetItem *item = new QTreeWidgetItem(m_tree);
        item->setFlags(item->flags() | Qt::ItemIsEditable);       // rename inline
        item->setText(COL_NAME, tr("%1: %2").arg(u->id() + 1).arg(u->name()));
        item->setData(COL_NAME, ROLE_UNIVERSE, u->id());

        QStringList legs;
        OutputPatch *first = NULL;
        for (int i = 0; i < u->outputPatchesCount(); ++i)
        {
            OutputPatch *op = u->outputPatch(i);
            if (op == NULL)
                continue;
            if (first == NULL)
                first = op;
            legs << legText(op);
        }
        /* No Detail here: the Output cell reads where it goes (its whole
           sentence, the node by name, on hover), the Input cell its input. */
        item->setToolTip(COL_OUTPUT, legs.join(QStringLiteral("\n")));
        if (legs.size() > 1)
            setRowTooltip(item, tr("<b>%1</b> goes out %2 ways:<br>%3")
                                    .arg(u->name().toHtmlEscaped()).arg(legs.size())
                                    .arg(legs.join(QStringLiteral("<br>")).toHtmlEscaped()));

        /* The same actions as in the wiring view: a patched one is its (first)
           output leg's universe row, an unpatched one the Unpatched folder's. */
        if (first != NULL && first->plugin() != NULL)
        {
            item->setData(COL_NAME, ROLE_KIND, KIND_UNIVERSE);
            item->setData(COL_NAME, ROLE_PLUGIN, first->plugin()->name());
            item->setData(COL_NAME, ROLE_LINE, first->output());
            item->setData(COL_NAME, ROLE_OUTPUT, true);
        }
        else
        {
            item->setData(COL_NAME, ROLE_KIND, KIND_UNPATCHED_UNIVERSE);
        }
        setCarriesFixtures(item, u->id());
        setUniverseColumns(item, u);
        QTreeWidgetItem *pick = item;
        if (item->childCount() > 0)
        {
            anyOutputRows = true;
            item->setExpanded(m_foldedUniverses.contains(u->id()) == false);
            for (int c = 0; c < item->childCount(); c++)
            {
                QTreeWidgetItem *leg = item->child(c);
                if (current == u->id() && currentLeg.isEmpty() == false
                        && leg->data(COL_NAME, ROLE_LEGID).toString() == currentLeg)
                    pick = leg;
            }
        }
        if (selected.contains(u->id()))
            pick->setSelected(true);
    }
    /* The expander only where a universe has output rows under it. */
    m_tree->setRootIsDecorated(anyOutputRows);
    if (hidden > 0)
    {
        QTreeWidgetItem *note = new QTreeWidgetItem(m_tree);
        note->setText(COL_NAME, tr("%n unused universe(s) hidden", "", hidden));
        note->setToolTip(COL_NAME, tr("Nothing patched into them, no output: tick "
                                      "\"Show unused universes\" to see them."));
        note->setFlags(Qt::ItemIsEnabled);
        note->setForeground(COL_NAME, QBrush(QColor(138, 142, 153)));
        /* Across the row: its words do not widen the name column, which
           would push Output out of a narrow list. */
        note->setFirstColumnSpanned(true);
        note->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
    }

    addShowControlRows();
    if (QTreeWidgetItem *branch = showControlBranch())
    {
        branch->setExpanded(true);          // no expander in this view
        if (currentShowControl == QLatin1String("*"))
        {
            branch->setSelected(true);
            m_tree->setCurrentItem(branch, 0, QItemSelectionModel::NoUpdate);
        }
        for (int c = 0; c < branch->childCount(); c++)
        {
            QTreeWidgetItem *row = branch->child(c);
            if (row->data(COL_NAME, ROLE_PLUGIN).toString() == currentShowControl)
            {
                row->setSelected(true);
                m_tree->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
            }
        }
    }

    if (current != Universe::invalid())
    {
        foreach (QTreeWidgetItem *it, m_tree->selectedItems())
        {
            if (it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == current)
                m_tree->setCurrentItem(it, 0, QItemSelectionModel::NoUpdate);
        }
    }
    sortUniverseRows();
    markOutputProblems();
    explainBranches();
    applySearch(folds);
    m_rebuilding = false;
    m_populatedOnce = true;
    fitOutputColumn();
    layoutSide();
    restoreScroll(scroll);
    if (m_status != NULL)
        m_status->hide();
    if (m_connPane != nullptr)
        m_connPane->reloadIfClean();
}

/*****************************************************************************
 * Show control & sync
 *****************************************************************************/

void ConnectionsTree::setShowControlPanel(QWidget *panel)
{
    if (m_showControlPanel != nullptr || panel == nullptr)
        return;
    m_showControlPanel = panel;
    m_side->addWidget(panel);
    refresh();
}

void ConnectionsTree::setShowControlRows(const QList<QStringList> &rows)
{
    m_showControlRows = rows;
    QTreeWidgetItem *branch = showControlBranch();
    if (branch == nullptr || branch->childCount() != rows.count())
    {
        refresh();
        return;
    }
    const bool was = m_rebuilding;
    m_rebuilding = true;                // not an alias edit
    for (int c = 0; c < branch->childCount(); c++)
        if (rows.at(c).count() >= 3)
            branch->child(c)->setText(COL_DETAIL, rows.at(c).at(2));
    m_rebuilding = was;
}

void ConnectionsTree::selectShowControlRow(const QString &key)
{
    if (showControlBranch() == nullptr)
        refresh();
    QTreeWidgetItem *branch = showControlBranch();
    if (branch == nullptr)
        return;
    QTreeWidgetItem *pick = branch;
    for (int c = 0; c < branch->childCount(); c++)
        if (branch->child(c)->data(COL_NAME, ROLE_PLUGIN).toString() == key)
            pick = branch->child(c);
    branch->setExpanded(true);
    m_tree->clearSelection();
    m_tree->setCurrentItem(pick);
    pick->setSelected(true);
    m_tree->scrollToItem(pick);
}

void ConnectionsTree::clearShowControlSelection()
{
    m_tree->clearSelection();
    m_side->setCurrentWidget(m_outputPage);
    m_tree->setFocus();
}

QTreeWidgetItem *ConnectionsTree::showControlBranch() const
{
    for (int i = m_tree->topLevelItemCount() - 1; i >= 0; i--)
        if (m_tree->topLevelItem(i)->data(COL_NAME, ROLE_KIND).toInt() == KIND_SHOWCONTROL_BRANCH)
            return m_tree->topLevelItem(i);
    return nullptr;
}

void ConnectionsTree::addShowControlRows()
{
    if (m_showControlPanel == nullptr || m_showControlRows.isEmpty())
        return;

    /* Its own branch after the wiring: these links arrive over the inputs
       above (OSC over the network, MSC and timecode on a patched MIDI
       input), but they are settings of this show, not a plugin's line. */
    QTreeWidgetItem *branch = new QTreeWidgetItem(m_tree);
    branch->setText(COL_NAME, tr("Show control & sync"));
    branch->setText(COL_DETAIL, tr("cue commands, live inputs and timecode from outside (QLab, a sound desk), web access"));
    branch->setData(COL_NAME, ROLE_KIND, KIND_SHOWCONTROL_BRANCH);
    branch->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
    branch->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    branch->setIcon(COL_NAME, QIcon(":/input.png"));
    for (const QStringList &r : m_showControlRows)
    {
        if (r.count() < 3)
            continue;
        QTreeWidgetItem *row = new QTreeWidgetItem(branch);
        row->setText(COL_NAME, r.at(1));
        row->setText(COL_DETAIL, r.at(2));
        row->setData(COL_NAME, ROLE_KIND, KIND_SHOWCONTROL);
        row->setData(COL_NAME, ROLE_PLUGIN, r.at(0));
        row->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
        row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        row->setToolTip(COL_NAME, showControlTip(r.at(0)));
        if (r.at(0) == QLatin1String("surfaces"))
            addSurfaceRows(row);
    }
    branch->setToolTip(COL_NAME, tr("Where the show is run from outside: boards, cue commands, "
                                    "live inputs, timecode and web access. Pick a row to set it up."));
}

void ConnectionsTree::explainBranches()
{
    /* Anything that can be empty says why and what to do, and every branch
       says what it is (the UX rules empty-explains and says-what-it-is). */
    auto isBranchKind = [](int k) {
        return k == KIND_HOST || k == KIND_PLUGIN || k == KIND_LINE || k == KIND_SHOWCONTROL_BRANCH
               || k == 0;     // 0: a folder with no kind
    };
    auto explain = [&](QTreeWidgetItem *it) {
        const int k = it->data(COL_NAME, ROLE_KIND).toInt();
        if (it->toolTip(COL_NAME).isEmpty() && isBranchKind(k))
        {
            QString tip;
            switch (k)
            {
                case KIND_HOST: tip = tr("A computer on the network and the interfaces it offers."); break;
                case KIND_PLUGIN: tip = tr("A protocol (Art-Net, sACN, MIDI, DMX USB…): its interfaces, "
                                           "and the universes patched through them."); break;
                case KIND_LINE: tip = tr("One interface of this protocol: a network card, a USB device "
                                         "or a MIDI port. Universes patched to it are below."); break;
                default: tip = it->text(COL_DETAIL).isEmpty()
                                   ? tr("A group of connections: %1.").arg(it->text(COL_NAME))
                                   : it->text(COL_DETAIL);
            }
            it->setToolTip(COL_NAME, tip);
        }
        if (isBranchKind(k) && it->childCount() == 0)
        {
            QString why;
            switch (k)
            {
                case KIND_HOST: why = tr("Nothing found on this computer."); break;
                case KIND_PLUGIN: why = tr("Nothing here: no interface found for this protocol. Check its "
                                           "cable or network, then Rescan."); break;
                case KIND_LINE: why = tr("Nothing patched on this line: right-click it, then Patch a "
                                         "Universe Here."); break;
                default: why = tr("Nothing here yet.");
            }
            QTreeWidgetItem *note = new QTreeWidgetItem(it);
            note->setText(COL_NAME, why);
            note->setData(COL_NAME, ROLE_KIND, KIND_NOTE);
            note->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
            note->setForeground(COL_NAME, AppUtil::quietTextColor(palette()));
            note->setToolTip(COL_NAME, why);
            note->setFlags(Qt::ItemIsEnabled);
        }
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *top = m_tree->topLevelItem(i);
        explain(top);
        for (int c = 0; c < top->childCount(); c++)
            if (top->child(c)->data(COL_NAME, ROLE_KIND).toInt() != KIND_NOTE)
                explain(top->child(c));
    }
}

QString ConnectionsTree::showControlTip(const QString &key)
{
    if (key == QLatin1String("surfaces"))
        return tr("Control surfaces are the boards you run the show from. Each board patched with a profile "
                  "is listed here with its device and the universe it is patched to. What it does (its jobs, "
                  "lamps and map) is set up in Control ▸ Control Surfaces….");
    if (key == QLatin1String("osc"))
        return tr("Cue commands arriving over the network as OSC (QLab, a sound desk).");
    if (key == QLatin1String("msc"))
        return tr("MIDI Show Control: cue commands from a lighting or sound desk over MIDI.");
    if (key == QLatin1String("live"))
        return tr("Numbers other apps send while the show runs, such as how loud each microphone is. Effects use "
                  "them by name; they never fire a cue.");
    if (key == QLatin1String("mtc"))
        return tr("MIDI timecode: the clock a show is locked to, and whether it is arriving.");
    if (key == QLatin1String("web"))
        return tr("The web page and remote the show serves to a tablet or phone.");
    if (key == QLatin1String("map"))
        return tr("The Control Map: which control fires which scene, cue or hit.");
    return QString();
}

void ConnectionsTree::addSurfaceRows(QTreeWidgetItem *parent)
{
    /* Every MIDI or HID input device, the moment it is plugged in, patched
       or not (bench 2026-11-27: "why do we have Control surfaces if an
       attached surface doesn't show up under it?"): the boards set up, each
       with its state, a board's other ports folded under it; the devices
       no universe has, each a click from its profile; the boards the show
       knows that are not connected, greyed. */
    InputOutputMap *iom = m_doc->inputOutputMap();
    int shown = 0;
    const QColor grey = AppUtil::quietTextColor(palette());
    SurfaceSetup *ss = m_doc->surfaceSetup();
    if (iom != NULL)
    {
        for (quint32 u = 0; u < iom->universesCount(); u++)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip == NULL || ip->plugin() == NULL || ip->plugin()->linesAreHardware() == false)
                continue;
            QTreeWidgetItem *row = new QTreeWidgetItem(parent);
            row->setText(COL_NAME, ip->inputName());
            row->setData(COL_NAME, ROLE_UNIVERSE, u);
            const bool connected = ip->plugin()->inputs().contains(ip->inputName());
            if (ip->profile() != NULL)
            {
                row->setData(COL_NAME, ROLE_KIND, KIND_SURFACE);
                row->setData(COL_NAME, ROLE_PLUGIN, QStringLiteral("surfaces"));
                const SurfaceSetup::Spec *spec = ss != nullptr ? ss->specOf(u) : nullptr;
                QString detail = tr("universe %1 · %2 · feedback %3")
                                     .arg(u + 1).arg(ip->profileName())
                                     .arg(iom->feedbackPatch(u) != NULL && iom->feedbackPatch(u)->isPatched()
                                              ? tr("yes") : tr("no"));
                if (spec != nullptr && !spec->init.isEmpty())
                    detail += QStringLiteral(" · ") + tr("init: %1").arg(spec->initText);
                if (!connected)
                    detail += QStringLiteral(" · ") + tr("not connected");
                row->setText(COL_DETAIL, detail);
                row->setToolTip(COL_NAME, tr("A control surface: its jobs, lamps and map are on the right."));
                // Its other ports: part of it, not used.
                for (const QString &line : ip->plugin()->inputs())
                    if (line != ip->inputName() && iom->profileOfOtherPort(line) == ip->profileName())
                    {
                        QTreeWidgetItem *port = new QTreeWidgetItem(row);
                        port->setText(COL_NAME, line);
                        port->setText(COL_DETAIL, tr("part of %1 (not used by qlcconsole)").arg(ip->profileName()));
                        port->setData(COL_NAME, ROLE_KIND, KIND_SURFACE_PORT);
                        port->setData(COL_NAME, ROLE_PLUGIN, QStringLiteral("surfaces"));
                        port->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
                        port->setForeground(COL_NAME, grey);
                        port->setToolTip(COL_NAME, tr("Another port of the same board: qlcconsole uses %1 only. "
                                                      "Nothing to set up here.").arg(ip->inputName()));
                        port->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                    }
            }
            else
            {
                row->setData(COL_NAME, ROLE_KIND, KIND_SURFACE_UNSET);
                row->setText(COL_NAME, tr("%1: not set up").arg(ip->inputName()));
                row->setText(COL_DETAIL, tr("Set Up… universe %1: pick its profile on the right").arg(u + 1));
                row->setToolTip(COL_NAME, tr("This input has no profile, so the app does not know what "
                                             "its controls are. Choose or confirm the profile in the "
                                             "universe's settings on the right."));
            }
            if (!connected)
                row->setForeground(COL_NAME, grey);
            row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            shown++;
        }
        // The boards the show knows that went away (kept offline): greyed.
        for (quint32 u = 0; u < iom->universesCount(); u++)
        {
            Universe *uni = iom->universe(u);
            if (uni == NULL)
                continue;
            for (const Universe::OfflinePatch &op : uni->offlinePatches())
            {
                if (op.tag != Universe::InputPatchTag || op.uid.isEmpty())
                    continue;
                QTreeWidgetItem *row = new QTreeWidgetItem(parent);
                row->setText(COL_NAME, op.uid);
                /* A device of that name is plugged in (patched by hand on
                   another universe, say): this universe waits for its own
                   one, but the board is not "not connected" (bench 5: the
                   iCON P1-M patched by hand and plugged in read so). */
                QLCIOPlugin *opPlugin = m_doc->ioPluginCache() != NULL ? m_doc->ioPluginCache()->plugin(op.plugin) : NULL;
                const bool nameHere = opPlugin != NULL && opPlugin->inputs().contains(op.uid);
                QString liveOn;
                for (quint32 v = 0; nameHere && v < iom->universesCount(); v++)
                {
                    InputPatch *vp = iom->inputPatch(v);
                    if (v != u && vp != NULL && vp->plugin() == opPlugin && vp->inputName() == op.uid)
                        liveOn = liveOn.isEmpty() ? QString::number(v + 1) : liveOn + QStringLiteral(", ") + QString::number(v + 1);
                }
                const QString head = op.profile.isEmpty() ? tr("universe %1").arg(u + 1)
                                                          : tr("universe %1 · %2").arg(u + 1).arg(op.profile);
                if (!nameHere)
                    row->setText(COL_DETAIL, tr("%1 · not connected").arg(head));
                else if (!liveOn.isEmpty())
                    row->setText(COL_DETAIL, tr("%1 · waits for its own device; this one is connected, on universe %2")
                                                 .arg(head, liveOn));
                else
                    row->setText(COL_DETAIL, tr("%1 · waits for its own device; one of that name is connected")
                                                 .arg(head));
                row->setData(COL_NAME, ROLE_KIND, KIND_SURFACE_OFFLINE);
                row->setData(COL_NAME, ROLE_PLUGIN, QStringLiteral("surfaces"));
                row->setData(COL_NAME, ROLE_UNIVERSE, u);
                row->setForeground(COL_NAME, grey);
                row->setForeground(COL_DETAIL, grey);
                row->setToolTip(COL_NAME, nameHere
                    ? tr("Universe %1 waits for the device it was patched to. One of that name is plugged in "
                         "but was not taken there by itself: patch it there in the pane on the right, or "
                         "unplug it and plug it back in.").arg(u + 1)
                    : tr("This show's board is not plugged in. It is set up again by itself when it is."));
                row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                shown++;
            }
        }
        // Plugged in, no universe has it: a click sets it up.
        for (const ControlSurfacesPanel::FreeDevice &d : ControlSurfacesPanel::freeDevices(m_doc))
        {
            if (d.pad)
                continue;   // a game pad is set up under Game controllers
            QTreeWidgetItem *row = new QTreeWidgetItem(parent);
            row->setData(COL_NAME, ROLE_KIND, KIND_SURFACE_DEVICE);
            row->setData(COL_NAME, ROLE_PLUGIN, d.plugin->name());
            row->setData(COL_NAME, ROLE_LINENAME, d.name);
            row->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
            if (!d.profile.isEmpty())
            {
                row->setText(COL_NAME, tr("%1: %2, not set up").arg(d.name, d.profile));
                row->setText(COL_DETAIL, tr("Set Up…: patch it with its profile"));
            }
            else
            {
                row->setText(COL_NAME, tr("%1: not set up").arg(d.name));
                row->setText(COL_DETAIL, d.maybe.isEmpty() ? tr("Set Up…: pick its profile")
                                                           : tr("Set Up…: is it a %1?").arg(d.maybe));
            }
            row->setToolTip(COL_NAME, tr("Plugged in, and no universe has it. Click to pick what it is, or "
                                         "say it is not a control surface."));
            // Its other ports, folded under it.
            for (const QString &line : d.plugin->inputs())
                if (line != d.name && !d.profile.isEmpty() && iom->profileOfOtherPort(line) == d.profile)
                {
                    QTreeWidgetItem *port = new QTreeWidgetItem(row);
                    port->setText(COL_NAME, line);
                    port->setText(COL_DETAIL, tr("part of %1 (not used by qlcconsole)").arg(d.profile));
                    port->setData(COL_NAME, ROLE_KIND, KIND_SURFACE_PORT);
                    port->setData(COL_NAME, ROLE_PLUGIN, QStringLiteral("surfaces"));
                    port->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
                    port->setForeground(COL_NAME, grey);
                    port->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                }
            row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            shown++;
        }
    }
    if (shown == 0)
    {
        QTreeWidgetItem *note = new QTreeWidgetItem(parent);
        note->setText(COL_NAME, tr("No control surface: plug in a board, or patch a MIDI input with a profile."));
        note->setData(COL_NAME, ROLE_KIND, KIND_NOTE);
        note->setData(COL_NAME, ROLE_PLUGIN, QStringLiteral("surfaces"));
        note->setData(COL_NAME, ROLE_UNIVERSE, Universe::invalid());
        note->setForeground(COL_NAME, grey);
        note->setToolTip(COL_NAME, tr("Nothing here yet: a board appears as soon as it is plugged in."));
        note->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }
}

QMenu *ConnectionsTree::surfaceDeviceMenu(QTreeWidgetItem *item)
{
    if (item == nullptr || item->data(COL_NAME, ROLE_KIND).toInt() != KIND_SURFACE_DEVICE)
        return nullptr;
    const QString pluginName = item->data(COL_NAME, ROLE_PLUGIN).toString();
    const QString device = item->data(COL_NAME, ROLE_LINENAME).toString();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceSetup *ss = m_doc->surfaceSetup();
    if (iom == nullptr || ss == nullptr)
        return nullptr;
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("surfaceDeviceMenu"));
    const QString known = iom->profileForDevice(device);
    const QString maybe = iom->profileToAskFor(device);
    QStringList first;
    if (!known.isEmpty())
        first << known;
    if (!maybe.isEmpty())
        first << maybe;
    QPointer<ConnectionsTree> self(this);
    auto use = [self, pluginName, device](const QString &profile) {
        if (self == nullptr)
            return;
        Doc *doc = self->m_doc;
        QLCIOPlugin *plugin = doc->ioPluginCache() != nullptr ? doc->ioPluginCache()->plugin(pluginName) : nullptr;
        if (plugin != nullptr && doc->surfaceSetup() != nullptr)
            doc->surfaceSetup()->autoPatch()->useAs(plugin, device, profile);
        self->refresh();
    };
    for (const QString &p : std::as_const(first))
    {
        QAction *a = menu->addAction(tr("Use as %1").arg(p));
        a->setObjectName(QStringLiteral("surfaceDeviceUse"));
        a->setData(p);
        connect(a, &QAction::triggered, this, [use, p]() { use(p); });
    }
    QMenu *other = menu->addMenu(first.isEmpty() ? tr("Use as") : tr("Another Profile"));
    other->setObjectName(QStringLiteral("surfaceDeviceProfiles"));
    for (const QString &p : iom->profileNames())
    {
        QLCInputProfile *prof = iom->profile(p);
        if (prof == nullptr || first.contains(p) || prof->type() != QLCInputProfile::MIDI)
            continue;
        QAction *a = other->addAction(p);
        a->setData(p);
        connect(a, &QAction::triggered, this, [use, p]() { use(p); });
    }
    menu->addSeparator();
    QAction *no = menu->addAction(tr("Not a Control Surface"));
    no->setObjectName(QStringLiteral("surfaceDeviceNot"));
    no->setToolTip(tr("Hide it here on this computer (a keyboard, a sound card's MIDI port)."));
    connect(no, &QAction::triggered, this, [self, device]() {
        InputOutputMap::setNotSurface(device, true);
        if (self != nullptr)
            self->refresh();
    });
    return menu;
}

/*****************************************************************************
 * By universe: the patch as columns
 *****************************************************************************/

QStringList ConnectionsTree::universeColumnKeys()
{
    /* In column order, COL_OUTPUT on. */
    return QStringList() << QStringLiteral("output") << QStringLiteral("ip")
                         << QStringLiteral("u") << QStringLiteral("mode")
                         << QStringLiteral("input") << QStringLiteral("profile")
                         << QStringLiteral("feedback") << QStringLiteral("pt")
                         << QStringLiteral("proto");
}

QStringList ConnectionsTree::shownUniverseColumns() const
{
    /* The fields a patch is set up with, to edit in place down the list
       ("the fields were useful"); feedback and profile are in the
       universe's settings beside it, and a column away. */
    const QVariant v = QSettings().value(QStringLiteral(SETTINGS_UNIVERSE_COLUMNS));
    if (v.isValid() == false)
    {
        /* The output side: P, Target, U (Mode, rarely changed, is in the
           pane and opt-in here); then the input side, which scrolls in from
           the right. A set saved before Target (bench M10) keeps its input
           side, with U added, and its Mode dropped: it was the lone "S"
           read as a protocol. */
        const QVariant old = QSettings().value(QStringLiteral(SETTINGS_UNIVERSE_COLUMNS_V1));
        if (old.isValid())
        {
            QStringList keys = old.toStringList();
            keys.removeAll(QStringLiteral("ip"));
            keys.removeAll(QStringLiteral("mode"));
            foreach (const QString &k, QStringList() << QStringLiteral("output")
                                                     << QStringLiteral("proto") << QStringLiteral("u"))
                if (keys.contains(k) == false)
                    keys << k;
            return keys;
        }
        return QStringList() << QStringLiteral("output") << QStringLiteral("proto")
                             << QStringLiteral("u")
                             << QStringLiteral("input") << QStringLiteral("pt");
    }
    return v.toStringList();
}

void ConnectionsTree::setUniverseColumnShown(const QString &key, bool shown)
{
    QStringList keys = shownUniverseColumns();
    if (shown && keys.contains(key) == false)
        keys << key;
    else if (shown == false)
        keys.removeAll(key);
    QSettings().setValue(QStringLiteral(SETTINGS_UNIVERSE_COLUMNS), keys);
    applyUniverseColumns();
    // Only a column on screen is sorted by, and searched.
    sortUniverseRows();
    applySearch();
}

void ConnectionsTree::applyUniverseColumns()
{
    if (m_tree == NULL)
        return;
    const bool byUniverse = m_byUniverse != NULL && m_byUniverse->isChecked();
    const QStringList keys = universeColumnKeys();
    const QStringList shown = shownUniverseColumns();
    /* Output is where the universe goes, protocol to the far end's own
       universe, so it is always there, in the place Detail has in the
       wiring view: Detail only said the columns over again in a sentence
       ("86 the detail from the universe listing ... put output column where
       detail was"). Its trouble and its whole text are on the Output cell. */
    for (int c = COL_OUTPUT; c < COL_COUNT; c++)
    {
        /* Target and its protocol's letter always; IP never -- Target
           says it, and edits it (bench M10). */
        const bool on = byUniverse && c != COL_IP
                        && (c == COL_OUTPUT || c == COL_PROTO
                            || shown.contains(keys.value(c - COL_OUTPUT)));
        m_tree->setColumnHidden(c, on == false);
    }
    m_tree->setColumnHidden(COL_DETAIL, byUniverse);
    QHeaderView *header = m_tree->header();
    /* In the wiring the hidden P rests at the end, before Output goes home. */
    if (byUniverse == false && header->visualIndex(COL_PROTO) != COL_COUNT - 1)
        header->moveSection(header->visualIndex(COL_PROTO), COL_COUNT - 1);
    /* Carries describes the row: by universe it is the last column (the
       input side stays next to the output side), in the wiring it follows
       Detail, which is second. */
    {
        if (byUniverse == false && header->visualIndex(COL_DETAIL) != 1)
            header->moveSection(header->visualIndex(COL_DETAIL), 1);
        const int carriesAt = byUniverse ? COL_COUNT - 1 : 2;
        if (header->visualIndex(COL_CARRIES) != carriesAt)
            header->moveSection(header->visualIndex(COL_CARRIES), carriesAt);
    }
    const int at = byUniverse ? COL_DETAIL : COL_OUTPUT;
    if (header->visualIndex(COL_OUTPUT) != at)
        header->moveSection(header->visualIndex(COL_OUTPUT), at);
    /* The protocol's letter sits just before Target ("A 172.18.2.61"),
       then U and Mode after it. */
    if (byUniverse && header->visualIndex(COL_PROTO) != header->visualIndex(COL_OUTPUT) - 1)
    {
        const int from = header->visualIndex(COL_PROTO);
        const int to = header->visualIndex(COL_OUTPUT);
        header->moveSection(from, from > to ? to : to - 1);
    }
    /* The spare width: Carries' in the wiring (its last column); By
       universe, Output's -- the one cell that says where a universe goes,
       elided in the middle when even that is short (PatchCellDelegate), so
       its ⚠, protocol and far-end universe stay. */
    header->setSectionResizeMode(COL_CARRIES, byUniverse ? QHeaderView::ResizeToContents
                                                         : QHeaderView::Stretch);
    header->setSectionResizeMode(COL_OUTPUT, byUniverse ? QHeaderView::Interactive
                                                        : QHeaderView::ResizeToContents);
    fitOutputColumn();
    /* By universe, the name stays put while the list scrolls right to the
       input side; the wiring has no columns to scroll to. */
    if (RowTree *rows = dynamic_cast<RowTree *>(m_tree))
        rows->setFrozenFirstColumn(byUniverse);
    if (m_columnsButton != NULL)
        m_columnsButton->setVisible(byUniverse);
    showSortIndicator();
    layoutSide();
}

void ConnectionsTree::fillColumnsMenu(QMenu *menu)
{
    const QStringList keys = universeColumnKeys();
    const QStringList shown = shownUniverseColumns();
    /* Target and P are always shown, IP never (applyUniverseColumns()):
       not offered. */
    for (int c = COL_OUTPUT + 1; c < COL_COUNT; c++)
    {
        if (c == COL_IP || c == COL_PROTO)
            continue;
        const QString key = keys.value(c - COL_OUTPUT);
        QAction *a = menu->addAction(m_tree->headerItem()->text(c));
        a->setCheckable(true);
        a->setChecked(shown.contains(key));
        a->setToolTip(m_tree->headerItem()->toolTip(c));
        connect(a, &QAction::toggled, this, [this, key](bool on) {
            setUniverseColumnShown(key, on);
        });
    }
}

void ConnectionsTree::slotHeaderMenu(const QPoint &pos)
{
    /* The columns are the universe list's; the wiring has none to choose. */
    if (m_byUniverse == NULL || m_byUniverse->isChecked() == false)
        return;
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("connectionsColumnsMenu"));
    fillColumnsMenu(&menu);
    menu.exec(m_tree->header()->viewport()->mapToGlobal(pos));
}

/*****************************************************************************
 * Search and sort
 *****************************************************************************/

namespace
{
    /** Whether @p item has @p needle in a column on screen. Not in a hidden
     *  one: "st" would find every universe by its Mode, Standard. Not in
     *  Carries: it counts ("2 fx · 384/512"), so "2" found every universe,
     *  and the universes it names have rows of their own. By universe, P is
     *  a letter and Target only an address: they are found by the
     *  protocol's name, and by the node's (a WLED's IP beside its MAC) and
     *  the interface's too. */
    bool hasWords(const QTreeWidgetItem *item, const QString &needle)
    {
        const QTreeWidget *tree = item->treeWidget();
        for (int c = 0; c < item->columnCount(); ++c)
        {
            if (c == COL_CARRIES || (tree != nullptr && tree->isColumnHidden(c)))
                continue;
            if (item->text(c).contains(needle, Qt::CaseInsensitive)
                    || (c == COL_PROTO && item->toolTip(c).contains(needle, Qt::CaseInsensitive))
                    || (c == COL_OUTPUT && item->data(c, ROLE_NAMES).toString()
                                               .contains(needle, Qt::CaseInsensitive)))
                return true;
        }
        return false;
    }

    /** Show @p item when it, a row above it (@p underMatch) or a row under
     *  it has @p needle. A branch is opened only for a match inside it, not
     *  for its own. Returns whether it or a row under it has the words. */
    bool searchRow(QTreeWidgetItem *item, const QString &needle, bool underMatch)
    {
        const bool self = needle.isEmpty() || hasWords(item, needle);
        bool inside = false;
        for (int i = 0; i < item->childCount(); ++i)
            if (searchRow(item->child(i), needle, underMatch || self))
                inside = true;
        item->setHidden((self || inside || underMatch) == false);
        if (needle.isEmpty() == false && inside)
            item->setExpanded(true);    // a match inside a folded branch
        return self || inside;
    }

    /** A cell as the sort reads it, without the ⚠: a universe with several
     *  outputs has its first output's (its own Target reads "2 outputs", its
     *  own U nothing), and one that goes nowhere has none ("not patched" is
     *  no place to sort by). */
    QString sortText(const QTreeWidgetItem *item, int column)
    {
        QString text = item->text(column).trimmed();
        if (column == COL_OUTPUT && item->childCount() > 0)
            text = item->child(0)->text(column).trimmed();
        else if (column == COL_OUTPUT && item->text(COL_PROTO).isEmpty())
            text.clear();
        else if (text.isEmpty() && item->childCount() > 0)
            text = item->child(0)->text(column).trimmed();
        if (text.startsWith(QChar(0x26A0)))
            text = text.mid(1).trimmed();
        return text;
    }

    /** The first IPv4 address in @p text ("broadcast 2.255.255.255" has
     *  one), as a number to sort by: 172.18.2.9 before 172.18.2.211. */
    bool ipv4Of(const QString &text, quint32 *key)
    {
        static const QRegularExpression dotted(QStringLiteral("\\b\\d{1,3}(\\.\\d{1,3}){3}\\b"));
        const QRegularExpressionMatch m = dotted.match(text);
        if (m.hasMatch() == false)
            return false;
        bool ok = false;
        const QHostAddress addr(m.captured(0));
        *key = addr.toIPv4Address(&ok);
        return ok;
    }

    /** U's cell as a number: "15", or net:subnet:universe ("0:1:3" is 19). */
    bool universeNumberOf(const QString &text, quint32 *key)
    {
        quint32 n = 0;
        const QStringList parts = text.split(QLatin1Char(':'));
        for (const QString &part : parts)
        {
            bool ok = false;
            const quint32 v = part.trimmed().toUInt(&ok);
            if (ok == false)
                return false;
            /* net, subnet and universe are 7, 4 and 4 bits; a plain number
               is what it says (an sACN universe goes to 63999). */
            n = n * 16 + v;
        }
        *key = n;
        return true;
    }
}

void ConnectionsTree::rememberExpanded()
{
    m_expanded.clear();
    QList<QTreeWidgetItem *> stack;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        stack << m_tree->topLevelItem(i);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        if (it->childCount() > 0 && it->isExpanded())
            m_expanded.insert(itemPath(it));
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);
    }
}

QHash<QString, bool> ConnectionsTree::searchFolds() const
{
    QHash<QString, bool> folds;
    if (m_searchShown == false || m_search == nullptr || m_search->text().trimmed().isEmpty())
        return folds;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->childCount() > 0)
            folds.insert(itemPath(*it), (*it)->isExpanded());
    return folds;
}

void ConnectionsTree::applySearch(const QHash<QString, bool> &folds)
{
    if (m_tree == nullptr || m_search == nullptr)
        return;
    const QString needle = m_search->text().trimmed();
    /* A search starting in the wiring: what is open now is what clearing
       it brings back (a branch folded a moment ago included). */
    if (needle.isEmpty() == false && m_searchShown == false && m_populatedOnce
            && (m_byUniverse == nullptr || m_byUniverse->isChecked() == false))
        rememberExpanded();
    /* The search's own opening of branches is not a fold by hand
       (m_foldedUniverses), nor a pick. */
    const bool wasRebuilding = m_rebuilding;
    m_rebuilding = true;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        searchRow(m_tree->topLevelItem(i), needle, false);
    if (folds.isEmpty() == false)
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->childCount() > 0)
                (*it)->setExpanded(folds.value(itemPath(*it), (*it)->isExpanded()));
    m_rebuilding = wasRebuilding;
    m_searchShown = needle.isEmpty() == false;
    if (RowTree *rows = dynamic_cast<RowTree *>(m_tree))
        rows->resyncFrozen();
}

void ConnectionsTree::slotHeaderClicked(int column)
{
    if (m_byUniverse == nullptr || m_byUniverse->isChecked() == false)
        return;
    if (column != m_sortColumn)
    {
        m_sortColumn = column;
        m_sortDescending = false;
    }
    else if (m_sortDescending == false)
    {
        m_sortDescending = true;
    }
    else
    {
        m_sortColumn = -1;              // the third click: number order again
        m_sortDescending = false;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("connections/sortColumn"), m_sortColumn);
    settings.setValue(QStringLiteral("connections/sortDescending"), m_sortDescending);
    showSortIndicator();
    sortUniverseRows();
    applySearch();                      // a row taken out and put back shows again
}

int ConnectionsTree::sortColumnInUse() const
{
    if (m_tree == nullptr || m_byUniverse == nullptr || m_byUniverse->isChecked() == false
            || m_sortColumn < 0 || m_tree->isColumnHidden(m_sortColumn))
        return -1;
    return m_sortColumn;
}

void ConnectionsTree::showSortIndicator()
{
    if (m_tree == nullptr)
        return;
    QHeaderView *header = m_tree->header();
    const bool on = sortColumnInUse() >= 0;
    header->setSortIndicatorShown(on);
    if (QTreeView *frozen = m_tree->findChild<QTreeView *>(QStringLiteral("connectionsFrozenName")))
        frozen->header()->setSortIndicatorShown(on);
    if (on)
        header->setSortIndicator(m_sortColumn, m_sortDescending ? Qt::DescendingOrder
                                                                 : Qt::AscendingOrder);
}

void ConnectionsTree::sortUniverseRows()
{
    if (m_tree == nullptr || m_byUniverse == nullptr || m_byUniverse->isChecked() == false)
        return;
    /* The universes are the list's first rows; the note on hidden ones and
       Show control & sync stay below them, in their place. */
    QList<QTreeWidgetItem *> rows;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *it = m_tree->topLevelItem(i);
        const int kind = it->data(COL_NAME, ROLE_KIND).toInt();
        if (kind != KIND_UNIVERSE && kind != KIND_UNPATCHED_UNIVERSE)
            break;
        rows << it;
    }
    if (rows.size() < 2)
        return;

    const int column = sortColumnInUse();
    const bool descending = column >= 0 && m_sortDescending;
    QCollator collator;
    collator.setNumericMode(true);      // "U 10" after "U 9"
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    auto idOf = [](const QTreeWidgetItem *it) { return it->data(COL_NAME, ROLE_UNIVERSE).toUInt(); };
    QList<QTreeWidgetItem *> sorted = rows;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [&](const QTreeWidgetItem *a, const QTreeWidgetItem *b) {
        int cmp = 0;
        if (column == COL_NAME)
        {
            cmp = idOf(a) < idOf(b) ? -1 : idOf(a) > idOf(b) ? 1 : 0;
        }
        else if (column >= 0)
        {
            const QString ta = sortText(a, column);
            const QString tb = sortText(b, column);
            // An empty cell is last whichever way: what is set comes first.
            if (ta.isEmpty() != tb.isEmpty())
                return tb.isEmpty();
            if (column == COL_OUTPUT || column == COL_U)
            {
                /* By number, not as text: .9 before .211, 0:0:15 before
                   0:1:3. An address before words with none ("multicast",
                   a USB device), whichever way. */
                auto numberOf = column == COL_U ? universeNumberOf : ipv4Of;
                quint32 ia = 0, ib = 0;
                const bool ha = numberOf(ta, &ia), hb = numberOf(tb, &ib);
                if (ha != hb)
                    return ha;
                if (ha)
                    cmp = ia < ib ? -1 : ia > ib ? 1 : 0;
            }
            if (cmp == 0)
                cmp = collator.compare(ta, tb);
        }
        if (descending)
            cmp = -cmp;
        if (cmp != 0)
            return cmp < 0;
        return idOf(a) < idOf(b);       // a tie in number order
    });
    if (sorted == rows)
        return;

    /* Taken out and put back: what is open, picked and current, and where
       the list was, are kept by hand. */
    QHash<QTreeWidgetItem *, bool> open;
    for (QTreeWidgetItem *it : rows)
        open.insert(it, it->isExpanded());
    const QList<QTreeWidgetItem *> picked = m_tree->selectedItems();
    QTreeWidgetItem *current = m_tree->currentItem();
    const QPoint scroll(m_tree->horizontalScrollBar()->value(),
                        m_tree->verticalScrollBar()->value());
    const bool wasRebuilding = m_rebuilding;
    m_rebuilding = true;
    for (int i = rows.size() - 1; i >= 0; --i)
        m_tree->takeTopLevelItem(i);
    m_tree->insertTopLevelItems(0, sorted);
    for (QTreeWidgetItem *it : sorted)
        it->setExpanded(open.value(it));
    for (QTreeWidgetItem *it : picked)
        it->setSelected(true);
    if (current != nullptr)
        m_tree->setCurrentItem(current, 0, QItemSelectionModel::NoUpdate);
    m_rebuilding = wasRebuilding;
    restoreScroll(scroll);
}

/** A hardware address as people read it: "e08cfef992e0" (as WLED says
 *  it) -> "e0:8c:fe:f9:92:e0"; anything else as it is. */
static QString macText(const QString &mac)
{
    QString hex = mac.trimmed().toLower();
    hex.remove(QLatin1Char(':')).remove(QLatin1Char('-'));
    static const QRegularExpression twelve(QStringLiteral("^[0-9a-f]{12}$"));
    if (twelve.match(hex).hasMatch() == false)
        return mac.trimmed();
    QStringList pairs;
    for (int i = 0; i < 12; i += 2)
        pairs << hex.mid(i, 2);
    return pairs.join(QLatin1Char(':'));
}

/** A WLED output by the device it goes to, not the plugin's one interface
 *  ("WLED (JSON over Wi-Fi)", the same for every lantern): "WLED: <MAC>"
 *  once its hardware address is known -- it stays the device's through a
 *  new IP, as the show itself files a WLED (WledDiscovery) -- else
 *  "WLED: <IP>", else "WLED". The MAC is a WLED fixture's on that universe
 *  at that IP, else what the lantern said on the network. */
QString ConnectionsTree::wledOutputText(OutputPatch *op, quint32 universe) const
{
    if (op == nullptr)
        return QString();
    const QMap<QString, QVariant> pp = op->getPluginParameters();
    const QString ip = pp.value(QStringLiteral("outputIP")).toString().trimmed();
    QString mac;
    if (ip.isEmpty() == false)
    {
        foreach (Fixture *fx, m_doc->fixtures())
        {
            if (fx != nullptr && fx->universe() == universe && fx->macAddress().isEmpty() == false
                    && (fx->ipAddress().isEmpty() || fx->ipAddress() == ip))
            {
                mac = fx->macAddress();
                break;
            }
        }
        if (mac.isEmpty() && WledDiscovery::instance() != nullptr)
        {
            foreach (const WledDiscovery::Device &d, WledDiscovery::instance()->devices())
            {
                if (d.ip == ip && d.mac.isEmpty() == false)
                {
                    mac = d.mac;
                    break;
                }
            }
        }
    }
    /* Target: the device, by its MAC when known, else its IP (P beside it
       says WLED). */
    QString text = mac.isEmpty() == false ? macText(mac)
                 : ip.isEmpty() == false ? ip
                 : tr("no device yet");
    /* "+ 1 backup": the lanterns mirroring it. */
    const int backups = WledDevicesDialog::fromParameters(pp).count() - 1;
    if (backups > 0)
        text += backups == 1 ? tr(" + 1 backup") : tr(" + %1 backups").arg(backups);
    return text;
}

/** A By universe row whose output cannot be reached now: the Output cell
 *  in the page's trouble red, marked with a ⚠ (never the colour alone) and
 *  saying why on hover. Again on the same row adds the reasons. */
void ConnectionsTree::markUnreachable(QTreeWidgetItem *item, const QStringList &reasons)
{
    if (item == nullptr || reasons.isEmpty())
        return;
    static const QString mark = QStringLiteral("⚠ ");
    const QString text = item->text(COL_OUTPUT);
    // A leg already marked (setUniverseColumns()): the mark stays on it.
    if (text.contains(mark) == false)
        item->setText(COL_OUTPUT, mark + text);
    item->setForeground(COL_OUTPUT, QBrush(QColor(220, 90, 90)));
    static const QString head = tr("Cannot be reached now:");
    QString tip = item->toolTip(COL_OUTPUT);
    if (tip.contains(head) == false)
        tip += (tip.isEmpty() ? QString() : QStringLiteral("\n\n")) + head;
    foreach (const QString &r, reasons)
        if (tip.contains(QStringLiteral("\n• ") + r) == false)
            tip += QStringLiteral("\n• ") + r;
    item->setToolTip(COL_OUTPUT, tip);
}

/** An output that sends, but likely not as meant (the same as another, a
 *  broadcast beside a unicast): the ⚠ and why on hover, in the row's own
 *  colour -- red is for what cannot be reached. */
void ConnectionsTree::markWarning(QTreeWidgetItem *item, const QStringList &reasons)
{
    if (item == nullptr || reasons.isEmpty())
        return;
    static const QString mark = QStringLiteral("⚠ ");
    const QString text = item->text(COL_OUTPUT);
    if (text.contains(mark) == false)
        item->setText(COL_OUTPUT, mark + text);
    static const QString head = tr("Check this output:");
    QString tip = item->toolTip(COL_OUTPUT);
    if (tip.contains(head) == false)
        tip += (tip.isEmpty() ? QString() : QStringLiteral("\n\n")) + head;
    foreach (const QString &r, reasons)
        if (tip.contains(QStringLiteral("\n• ") + r) == false)
            tip += QStringLiteral("\n• ") + r;
    item->setToolTip(COL_OUTPUT, tip);
}

void ConnectionsTree::removeOutputLeg(quint32 universe, const QString &identity)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != NULL ? iom->universe(universe) : NULL;
    if (u == NULL || identity.isEmpty())
        return;
    if (m_connPane != nullptr && m_paneStack != nullptr && m_paneStack->currentWidget() == m_connPane
            && m_connPane->universe() == universe && m_connPane->commitPending() == false)
    {
        /* The pane's edit was refused (a clash with the very output being
           removed, say): the Remove wins, the unsaved edit is let go, said. */
        m_connPane->discardPending();
        postNote(tr("The edit in the pane was not saved: the output is removed instead."));
    }
    /* Found again by what it is, after the pane's edit and whatever the
       kept-patch retry did while the menu was open: never another output
       that has come to sit at the old place in the list. */
    ConnectionEditor::LegPick pick = ConnectionEditor::PickAuto;
    int index = -1;
    if (ConnectionEditor::findLeg(u, identity, &pick, &index) == false)
    {
        postNote(tr("That output changed while the menu was open, so nothing was removed. "
                    "Check it and try again."));
        refresh();
        return;
    }
    const bool record = pick == ConnectionEditor::PickRecord;
    if (iom->patchUndo() != NULL)
        iom->patchUndo()->capture(QList<quint32>() << universe,
                                  tr("remove an output of universe %1").arg(universe + 1));
    if (record)
    {
        u->removeOfflinePatch(index);
        emit iom->offlinePatchesChanged();
    }
    else
        iom->setOutputPatch(universe, QString(), QString(), 0, false, index);
    m_doc->setModified();
    /* The pane on what is left of the universe, never on the output gone. */
    if (m_connPane != nullptr && m_connPane->universe() == universe)
        m_connPane->setUniverse(universe);
    refresh();
    // Said, as every patch change is (bench R4.6: it was silent).
    postNote(tr("Output %1 of universe %2 is removed: Undo Patch Change puts it back.")
                 .arg(index + 1).arg(universe + 1));
}

void ConnectionsTree::addAnotherOutput(quint32 universe)
{
    if (m_connPane == nullptr || m_paneStack == nullptr)
        return;
    if (QTreeWidgetItem *row = [this, universe]() -> QTreeWidgetItem * {
            for (int i = 0; i < m_tree->topLevelItemCount(); i++)
                if (m_tree->topLevelItem(i)->data(COL_NAME, ROLE_UNIVERSE).isValid()
                        && m_tree->topLevelItem(i)->data(COL_NAME, ROLE_UNIVERSE).toUInt() == universe)
                    return m_tree->topLevelItem(i);
            return nullptr;
        }())
    {
        m_tree->setCurrentItem(row);
    }
    if (m_paneStack->currentWidget() == m_connPane && m_connPane->commitPending() == false)
        return;
    m_connPane->setLeg(universe, ConnectionEditor::PickNew);
    m_paneStack->setCurrentWidget(m_connPane);
    m_connPane->m_protocolCombo->setFocus();
}

QList<ConnectionsTree::OutputLegCells> ConnectionsTree::outputLegCells(Universe *u) const
{
    QList<OutputLegCells> legs;
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (u == NULL || iomap == NULL)
        return legs;
    /* The Target cell's: the device itself ("Enttec DMX USB Pro", the
       operator's alias first), the protocol being P's letter beside it. */
    auto deviceText = [iomap](const QString &plugin, const QString &lineName) {
        const QString alias = iomap->lineAlias(plugin, lineName);
        return alias.isEmpty() ? lineName : alias;
    };
    for (int i = 0; i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op == NULL)
            continue;
        OutputLegCells l;
        l.pick = op->isPending() || op->plugin() == NULL ? ConnectionEditor::PickKept
                                                          : ConnectionEditor::PickLive;
        l.index = i;
        l.plugin = op->pluginName();
        QStringList names;
        l.tip = m_patcher->outputLegText(op, nullptr, &names);
        l.names = names.join(QLatin1Char('\n'));
        const QMap<QString, QVariant> pp = op->getPluginParameters();
        l.out = op->pluginName() == QLatin1String("WLED")
                ? wledOutputText(op, u->id())
                : deviceText(op->pluginName(), op->outputName());
        /* A WLED the show could not set up when it was patched: said with
           why, never a bare WLED beside a right IP. */
        if (op->pluginName() == QLatin1String("WLED") && WledConfigCheck::instance() != nullptr)
        {
            foreach (const QString &ip, WledConfigCheck::wledIps(m_doc, u->id()))
            {
                if (WledConfigCheck::instance()->writeFailed(ip))
                    l.trouble << WledConfigCheck::instance()->writeStatus(ip);
            }
        }
        QString destKey = op->outputName();
        switch (ConnectionEditor::kindOf(op->plugin()))
        {
            case ConnectionEditor::KindTargets:
            {
                l.ip = pp.contains(QStringLiteral("outputIP"))
                       ? pp.value(QStringLiteral("outputIP")).toString() : tr("broadcast");
                l.mode = pp.value(QStringLiteral("transmitMode"), QStringLiteral("Standard")).toString();
                /* Target is only where it goes, "172.18.2.62" or
                   "broadcast" -- never this computer's interface IP; P
                   says the protocol, U the far end's universe, the whole
                   sentence on hover.
                   Art-Net's port address is the QLC+ universe's own number
                   until one is set (ArtNetController::addUniverse()). */
                const quint32 pa = pp.value(QStringLiteral("outputUni"), u->id()).toUInt();
                if (pp.contains(QStringLiteral("outputUni"))
                        || op->pluginName() == QLatin1String("ArtNet"))
                    l.uniDefault = shortPortAddress(pa);
                if (pp.contains(QStringLiteral("outputUni")))
                    l.uni = l.uniDefault;
                l.out = l.ip;
                l.broadcast = pp.contains(QStringLiteral("outputIP")) == false;
                l.unicast = !l.broadcast;
                destKey += QLatin1Char('|') + pp.value(QStringLiteral("outputIP")).toString()
                           + QLatin1Char('|') + QString::number(pa);
            }
            break;
            case ConnectionEditor::KindSacn:
            {
                const bool multicast = pp.value(QStringLiteral("multicast"), 1).toInt() != 0;
                const QString ucast = pp.value(QStringLiteral("ucastIP")).toString();
                l.ip = multicast ? tr("multicast") : ucast;
                const QString n = QString::number(pp.value(QStringLiteral("universe"), u->id() + 1).toInt());
                l.uni = n;
                l.mode = pp.value(QStringLiteral("transmitMode"), QStringLiteral("Full")).toString();
                l.out = multicast || ucast.isEmpty() ? tr("multicast") : ucast;
                destKey += QLatin1Char('|') + l.ip + QLatin1Char('|') + n;
            }
            break;
            case ConnectionEditor::KindMidi:
                l.mode = pp.value(QStringLiteral("mode"), QStringLiteral("Control Change")).toString();
            break;
            default:
                destKey += QLatin1Char('|') + pp.value(QStringLiteral("outputIP")).toString();
            break;
        }
        /* An OLA node at that address that does not take what this sends,
           or sends it nowhere (OlaNodeCheck): said on the leg. */
        if (OlaNodeCheck *ola = OlaNodeCheck::instance())
        {
            const bool artnet = op->pluginName() == QLatin1String("ArtNet");
            if (artnet || op->pluginName() == QLatin1String("E1.31"))
            {
                foreach (const OlaNodeCheck::Finding &f, ola->findingsFor(u->id()))
                {
                    if (f.problems.isEmpty() == false && f.target.ip == l.ip
                        && (f.target.protocol == OlaNodeCheck::ArtNet) == artnet)
                        l.trouble << tr("OLA node: %1").arg(f.problems.join(QStringLiteral("; ")));
                }
            }
        }
        l.key = op->pluginName() + QLatin1Char('|') + destKey;
        /* An interface that is not here: kept, waiting for it. */
        if (op->isPending() || op->plugin() == NULL)
            l.trouble << tr("Not connected: %1 not present — kept, will reconnect")
                             .arg(op->outputName().isEmpty() ? op->pluginName() : op->outputName());
        l.id = ConnectionEditor::legIdentity(u, ConnectionEditor::LegPick(l.pick), l.index);
        legs << l;
    }
    /* A patch kept by where it goes, or whose protocol is not here at all. */
    const QList<Universe::OfflinePatch> records = u->offlinePatches();
    for (int r = 0; r < records.count(); r++)
    {
        const Universe::OfflinePatch &p = records.at(r);
        if (p.tag == Universe::InputPatchTag || p.tag == Universe::FeedbackPatchTag)
            continue;
        OutputLegCells l;
        l.pick = ConnectionEditor::PickRecord;
        l.index = r;
        l.plugin = p.plugin;
        const quint32 pa = p.params.value(QStringLiteral("outputUni"), u->id()).toUInt();
        if (p.params.contains(QStringLiteral("outputIP")))
        {
            const QString ip = p.params.value(QStringLiteral("outputIP")).toString();
            l.out = ip;
            l.ip = ip;
            l.uni = shortPortAddress(pa);
            l.unicast = true;
            l.names = iomap->targetAlias(ip);
            l.tip = tr("%1 → %2 · universe %3").arg(p.plugin, ip, portAddressText(pa));
        }
        else
            l.out = p.uid.isEmpty() ? p.plugin : p.uid;
        l.key = p.plugin + QLatin1Char('|') + p.uid + QLatin1Char('|')
                + p.params.value(QStringLiteral("outputIP")).toString() + QLatin1Char('|')
                + QString::number(pa);
        if (p.uid.isEmpty() && p.params.contains(QStringLiteral("outputIP")))
            l.trouble << tr("Not connected: %1 — sends when this computer is on that network")
                             .arg(p.params.value(QStringLiteral("outputIP")).toString());
        else
            l.trouble << tr("Not connected: %1 \"%2\" not present — kept, will reconnect")
                             .arg(p.plugin, p.uid.isEmpty() ? p.plugin : p.uid);
        l.id = ConnectionEditor::legIdentity(u, ConnectionEditor::PickRecord, r);
        legs << l;
    }
    /* Said, with its one-click fix on the universe's menu; never removed by
       itself: an output the same as one before it (protocol, interface,
       destination, universe), and a broadcast beside an output to a node
       (it reaches every node on its network, the office rig's 0:0:0 too). */
    bool anyUnicast = false;
    foreach (const OutputLegCells &l, legs)
        anyUnicast = anyUnicast || l.unicast;
    /* Another universe sending the same universe to the same node: said on
       both, never refused (a swap is two edits); the one that is edited
       last clears it. */
    if (InputOutputMap *iomap = m_doc->inputOutputMap())
        for (int n = 0; n < legs.count(); n++)
        {
            if (legs.at(n).unicast == false || legs.at(n).pick == ConnectionEditor::PickRecord)
                continue;
            OutputPatch *mine = u->outputPatch(legs.at(n).index);
            if (mine == NULL)
                continue;
            const QMap<QString, QVariant> mp = mine->getPluginParameters();
            const QString ip = mp.value(QStringLiteral("outputIP")).toString();
            const quint32 pa = mp.value(QStringLiteral("outputUni"), u->id()).toUInt();
            for (quint32 v = 0; v < iomap->universesCount(); v++)
            {
                Universe *ou = v == u->id() ? NULL : iomap->universe(v);
                for (int k = 0; ou != NULL && k < ou->outputPatchesCount(); k++)
                {
                    OutputPatch *op = ou->outputPatch(k);
                    if (op == NULL || op->pluginName() != mine->pluginName())
                        continue;
                    const QMap<QString, QVariant> pp = op->getPluginParameters();
                    if (pp.value(QStringLiteral("outputIP")).toString() == ip
                            && pp.value(QStringLiteral("outputUni"), v).toUInt() == pa)
                    {
                        legs[n].warnings << tr("Universe %1 also sends to %2 %3: the node gets both. "
                                               "Change one of them (swapping two universes takes "
                                               "two edits; this clears after the second).")
                                                .arg(v + 1).arg(ip, portAddressText(pa));
                        break;
                    }
                }
            }
        }
    for (int n = 0; n < legs.count(); n++)
    {
        for (int m = 0; m < n; m++)
            if (legs.at(m).key == legs.at(n).key)
            {
                legs[n].duplicateOf = m;
                legs[n].warnings << tr("The same as output %1: it sends the same universe to the "
                                       "same place twice. Right-click the universe: Remove the "
                                       "Duplicate Output.").arg(m + 1);
                break;
            }
        if (legs.at(n).broadcast && anyUnicast)
        {
            /* On the same network as one of them: not supported (refused
               when made; a show saved with both is left as it is, said). */
            const ConnectionEditor::LegReach mine = ConnectionEditor::legReach(
                m_doc, u, ConnectionEditor::LegPick(legs.at(n).pick), legs.at(n).index);
            QString sameNet;
            for (int m = 0; sameNet.isEmpty() && m < legs.count(); m++)
                if (m != n && legs.at(m).unicast
                        && ConnectionEditor::broadcastClash(mine, ConnectionEditor::legReach(
                               m_doc, u, ConnectionEditor::LegPick(legs.at(m).pick),
                               legs.at(m).index)).isEmpty() == false)
                    sameNet = legs.at(m).ip;
            if (sameNet.isEmpty() == false)
                legs[n].warnings << tr("Not supported: a broadcast on %1 beside an output to %2 on "
                                       "that network, which gets the same data twice. Right-click "
                                       "the universe: Remove the Broadcast Output.")
                                        .arg(mine.network, sameNet);
            else
                legs[n].warnings << tr("A broadcast beside an output to a node: it reaches every "
                                       "node on its network, not only that one. Right-click it: "
                                       "Remove This Output, unless you mean it.");
        }
    }
    return legs;
}

/** A protocol as one letter (A Art-Net, S sACN, W WLED, D DDP, U a USB DMX
    interface -- DMX USB, uDMX, Peperoni, Velleman --, M MIDI, O OSC, L OLA,
    B Loopback; any other its first letter), the full name for the tooltip. The letter
    says how a universe leaves; Target beside it says where. */
static QString protocolLetter(const QString &plugin)
{
    const QString n = plugin.toLower();
    if (n.contains(QLatin1String("artnet")) || n.contains(QLatin1String("art-net")))
        return QStringLiteral("A");
    if (n.contains(QLatin1String("e1.31")) || n.contains(QLatin1String("sacn")))
        return QStringLiteral("S");
    if (n.contains(QLatin1String("wled")))
        return QStringLiteral("W");
    if (n == QLatin1String("ddp"))
        return QStringLiteral("D");
    if (n.contains(QLatin1String("midi")))
        return QStringLiteral("M");
    if (n.contains(QLatin1String("dmx usb")) || n.contains(QLatin1String("dmxusb"))
            || n == QLatin1String("udmx") || n == QLatin1String("peperoni")
            || n == QLatin1String("velleman"))
        return QStringLiteral("U");
    if (n.contains(QLatin1String("osc")))
        return QStringLiteral("O");
    /* OLA is L (his pick, bench M10: O is OSC); Loopback, the one other
       L, is B. */
    if (n == QLatin1String("ola"))
        return QStringLiteral("L");
    if (n == QLatin1String("loopback"))
        return QStringLiteral("B");
    return plugin.isEmpty() ? QString() : plugin.left(1).toUpper();
}

void ConnectionsTree::setUniverseColumns(QTreeWidgetItem *item, Universe *u) const
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (item == NULL || u == NULL || iomap == NULL)
        return;

    /* "ArtNet · eth0" -- the operator's name for the interface, as every
       line row reads. */
    auto lineText = [iomap](const QString &plugin, const QString &lineName) {
        const QString alias = iomap->lineAlias(plugin, lineName);
        return tr("%1 · %2").arg(displayPluginName(plugin),
                                 alias.isEmpty() ? lineName : alias);
    };
    /* One row per output: a universe sent two or more ways has a row for
       each under it (Q452 A), with its own cells, ⚠ and tooltip, and its
       own Output reads "2 outputs" (⚠ when any of them has one). One
       output: on the universe's row, as always. */
    const QList<OutputLegCells> legs = outputLegCells(u);
    if (legs.isEmpty())
    {
        item->setText(COL_OUTPUT, tr("not patched"));
        item->setForeground(COL_OUTPUT, QBrush(QColor(138, 142, 153)));
        item->setToolTip(COL_OUTPUT, tr("Nothing patched: pick where it goes here, or in the "
                                        "settings beside the list."));
    }
    else if (legs.count() == 1)
    {
        const OutputLegCells &l = legs.first();
        item->setText(COL_OUTPUT, l.out);
        item->setData(COL_OUTPUT, ROLE_NAMES, l.names);
        /* buildUniverseList() has put where it goes in a sentence there
           (the node by its name, its port, the interface it leaves by);
           else the cell's own text. */
        if (item->toolTip(COL_OUTPUT).isEmpty())
            item->setToolTip(COL_OUTPUT, l.tip.isEmpty() ? l.out : l.tip);
        markUnreachable(item, l.trouble);
        markWarning(item, l.warnings);
        item->setText(COL_IP, l.ip);
        // Its own column now, Target no longer saying it: the default too.
        item->setText(COL_U, l.uni.isEmpty() ? l.uniDefault : l.uni);
        // Spelled out: a lone "S" (Standard) beside P read as sACN (bench M10).
        item->setText(COL_MODE, l.mode);
        item->setToolTip(COL_MODE, l.mode);
        item->setText(COL_PROTO, protocolLetter(l.plugin));
        item->setToolTip(COL_PROTO, displayPluginName(l.plugin));
    }
    else
    {
        QStringList all, warned;
        for (int n = 0; n < legs.count(); n++)
        {
            const OutputLegCells &l = legs.at(n);
            QTreeWidgetItem *child = new QTreeWidgetItem(item);
            child->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            child->setText(COL_NAME, tr("Output %1").arg(n + 1));
            child->setData(COL_NAME, ROLE_KIND, KIND_OUTPUT_LEG);
            child->setData(COL_NAME, ROLE_UNIVERSE, u->id());
            child->setData(COL_NAME, ROLE_LEGPICK, l.pick);
            child->setData(COL_NAME, ROLE_LEGINDEX, l.index);
            child->setData(COL_NAME, ROLE_LEGID, l.id);
            child->setToolTip(COL_MODE, l.mode);
            child->setText(COL_PROTO, protocolLetter(l.plugin));
            child->setToolTip(COL_PROTO, displayPluginName(l.plugin));
            child->setFlags(child->flags() | Qt::ItemIsEditable);
            child->setData(COL_NAME, ROLE_PLUGIN, l.plugin);
            child->setText(COL_OUTPUT, l.out);
            child->setData(COL_OUTPUT, ROLE_NAMES, l.names);
            child->setToolTip(COL_OUTPUT, l.tip.isEmpty() ? l.out : l.tip);
            child->setToolTip(COL_NAME, l.tip.isEmpty() ? l.out : l.tip);
            child->setText(COL_IP, l.ip);
            // Beside another output, an Art-Net one's own number is said.
            child->setText(COL_U, l.uni.isEmpty() ? l.uniDefault : l.uni);
            child->setText(COL_MODE, l.mode);
            markUnreachable(child, l.trouble);
            markWarning(child, l.warnings);
            foreach (const QString &t, l.trouble)
                all << tr("Output %1: %2").arg(n + 1).arg(t);
            foreach (const QString &t, l.warnings)
                warned << tr("Output %1: %2").arg(n + 1).arg(t);
        }
        item->setText(COL_OUTPUT, tr("%n outputs", "", legs.count()));
        /* P: each protocol it leaves by, once ("A·S"). */
        QStringList letters, names;
        foreach (const OutputLegCells &l, legs)
        {
            const QString letter = protocolLetter(l.plugin);
            if (letter.isEmpty() == false && letters.contains(letter) == false)
                letters << letter;
            if (names.contains(displayPluginName(l.plugin)) == false)
                names << displayPluginName(l.plugin);
        }
        item->setText(COL_PROTO, letters.join(QStringLiteral("·")));
        item->setToolTip(COL_PROTO, names.join(QStringLiteral(", ")));
        markUnreachable(item, all);
        markWarning(item, warned);
    }

    if (InputPatch *ip = u->inputPatch())
    {
        QString in = lineText(ip->pluginName(), ip->inputName());
        const QMap<QString, QVariant> pp = ip->getPluginParameters();
        if (ip->pluginName() == QLatin1String("ArtNet"))
            in += tr(" · universe %1").arg(pp.value(QStringLiteral("inputUni"), u->id()).toInt());
        else if (ip->pluginName().contains(QLatin1String("MIDI"), Qt::CaseInsensitive))
        {
            /* The MIDI plugin's numbering: 0-15 channel 1-16, 16 all. */
            const int ch = pp.value(QStringLiteral("midichannel"), 16).toInt();
            in += ch >= 16 ? tr(" · all channels") : tr(" · channel %1").arg(ch + 1);
        }
        item->setText(COL_INPUT, in);
        item->setText(COL_PROFILE, ip->profile() != NULL ? ip->profileName() : QString());
    }

    if (OutputPatch *fb = u->feedbackPatch())
    {
        QString text = lineText(fb->pluginName(), fb->outputName());
        const QMap<QString, QVariant> pp = fb->getPluginParameters();
        if (pp.contains(QStringLiteral("outputIP")) || pp.contains(QStringLiteral("outputUni")))
        {
            QStringList where;
            if (pp.contains(QStringLiteral("outputIP")))
                where << pp.value(QStringLiteral("outputIP")).toString();
            if (pp.contains(QStringLiteral("outputUni")))
                where << portAddressText(pp.value(QStringLiteral("outputUni")).toUInt());
            text += tr(" → %1").arg(where.join(QStringLiteral(" · ")));
        }
        item->setText(COL_FEEDBACK, text);
    }

    /* An input or feedback kept for a protocol that is not here. */
    foreach (const Universe::OfflinePatch &p, u->offlinePatches())
    {
        const int col = p.tag == Universe::InputPatchTag ? COL_INPUT
                      : p.tag == Universe::FeedbackPatchTag ? COL_FEEDBACK : -1;
        if (col < 0 || item->text(col).isEmpty() == false)
            continue;
        const QString what = tr("%1 \"%2\"").arg(p.plugin, p.uid.isEmpty() ? p.plugin : p.uid);
        item->setText(col, QStringLiteral("⚠ ") + what);
        item->setForeground(col, QBrush(QColor(220, 90, 90)));
        item->setToolTip(col, tr("%1 not present — kept, will reconnect").arg(what));
    }

    if (u->passthrough())
        item->setText(COL_PT, tr("on"));
}

void ConnectionsTree::setTransmitModeOn(const QList<quint32> &universes, const QString &mode)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    if (iomap == NULL || universes.isEmpty())
        return;
    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->capture(universes, tr("transmit mode %1 on %2 universes")
                                                   .arg(mode).arg(universes.count()));
    bool changed = false;
    foreach (quint32 u, universes)
    {
        Universe *uni = iomap->universe(u);
        for (int i = 0; uni != NULL && i < uni->outputPatchesCount(); i++)
        {
            OutputPatch *op = uni->outputPatch(i);
            if (op == NULL)
                continue;
            const ConnectionEditor::Kind k = ConnectionEditor::kindOf(op->plugin());
            /* sACN has no Standard; leave it as it is. */
            if (k == ConnectionEditor::KindTargets
                    || (k == ConnectionEditor::KindSacn && mode != QLatin1String("Standard")))
            {
                op->setPluginParameter(QStringLiteral("transmitMode"), mode);
                changed = true;
            }
        }
    }
    if (changed)
        m_doc->setModified();
    refresh();
}

/*****************************************************************************
 * The selected universe's connection, and the grid
 *****************************************************************************/

void ConnectionsTree::showConnectionOf(QTreeWidgetItem *item)
{
    if (m_connPane == nullptr || m_paneStack == nullptr || item == nullptr)
        return;
    const QVariant uv = item->data(COL_NAME, ROLE_UNIVERSE);
    if (uv.isValid() == false || uv.toUInt() == Universe::invalid())
        return;
    const quint32 universe = uv.toUInt();
    const int kind = item->data(COL_NAME, ROLE_KIND).toInt();
    /* An output row: the pane edits that output, not the universe's first. */
    if (kind == KIND_OUTPUT_LEG)
    {
        const QString id = item->data(COL_NAME, ROLE_LEGID).toString();
        const bool shownLeg = m_paneStack->currentWidget() == m_connPane;
        if (shownLeg && m_connPane->universe() == universe && m_connPane->legId() == id)
            return;
        if (shownLeg && m_connPane->commitPending() == false)
            return;
        /* Where it is now (the edit just made may have moved it). */
        InputOutputMap *iom = m_doc->inputOutputMap();
        ConnectionEditor::LegPick pick = ConnectionEditor::PickAuto;
        int index = -1;
        if (ConnectionEditor::findLeg(iom != nullptr ? iom->universe(universe) : nullptr, id, &pick, &index) == false)
        {
            m_connPane->setUniverse(universe);
            m_paneStack->setCurrentWidget(m_connPane);
            QTimer::singleShot(0, this, [this]() { refresh(); });
            return;
        }
        m_connPane->setLeg(universe, pick, index);
        m_paneStack->setCurrentWidget(m_connPane);
        return;
    }
    QString plugin;
    quint32 line = 0;
    if (kind == KIND_UNIVERSE && item->data(COL_NAME, ROLE_OUTPUT).toBool())
    {
        plugin = item->data(COL_NAME, ROLE_PLUGIN).toString();
        line = item->data(COL_NAME, ROLE_LINE).toUInt();
    }
    const bool shown = m_paneStack->currentWidget() == m_connPane;
    if (shown && m_connPane->universe() == universe && m_connPane->legPick() == ConnectionEditor::PickAuto
            && m_connPane->m_origPlugin == plugin
            && (plugin.isEmpty() || m_connPane->m_origLine == line))
        return;
    /* What was typed for the one before is made first, not dropped. A
       refusal keeps it there, saying why. */
    if (shown && m_connPane->commitPending() == false)
        return;
    m_connPane->setUniverse(universe, plugin, line);
    m_paneStack->setCurrentWidget(m_connPane);
}

void ConnectionsTree::resizeEvent(QResizeEvent *ev)
{
    QWidget::resizeEvent(ev);
    layoutSide();
    /* Again once the splitters have their new width: sizes set before then
       are scaled to the old one. */
    QTimer::singleShot(0, this, [this]() {
        m_laidOutWidth = 0;
        layoutSide();
    });
}

void ConnectionsTree::layoutSide()
{
    if (m_universeSplit == nullptr || m_outerSplit == nullptr || m_userSplit)
        return;
    /* Left to right: the list, the selected universe's settings, the DMX
       grid. The settings keep their width at every size; the list keeps a
       third or more; the grid has what is left, up to all sixteen columns
       (fewer to a row when it is narrow, gone only when not even four fit:
       its handle at the right edge brings it back). */
    const int w = width() - 12;
    const int wanted = outputSideWidth();
    if (w <= 0 || (w == m_laidOutWidth && wanted == m_laidOutWanted))
        return;
    m_laidOutWidth = w;
    m_laidOutWanted = wanted;
    const int handles = m_outerSplit->handleWidth() + m_universeSplit->handleWidth();
    const int bar = style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 4;
    /* The settings never narrower than their fields need (they'd be cut). */
    const int paneMin = qMax(340, m_connPane->minimumSizeHint().width() + bar);
    m_paneStack->setMinimumSize(paneMin, 1);
    const int pane = qBound(paneMin, w * 27 / 100, qMax(paneMin, 520));
    const int gridFull = UniverseOutputView::widthFor(16) + bar + 8;   // + its frame
    const int gridMin = UniverseOutputView::widthFor(4) + bar;
    int list = qMax(w * 36 / 100, w - pane - gridFull - handles);
    /* The output side (name, Output, P, IP, Mode) is what is worked on:
       it has its width before the grid does; the input side's columns
       scroll in from the right. */
    list = qMax(list, wanted);
    list = qMax(w / 4, qMin(list, w - pane - gridMin - handles));
    /* Short of room, the grid is what goes (its handle brings it back). */
    if (wanted > list)
        list = qMin(wanted, w - pane - handles);
    const int right = w - list - m_outerSplit->handleWidth();
    int grid = qMin(gridFull, right - pane - m_universeSplit->handleWidth());
    if (grid < gridMin)
        grid = 0;
    m_outerSplit->setSizes(QList<int>() << list << right);
    m_universeSplit->setSizes(QList<int>() << right - grid - m_universeSplit->handleWidth() << grid);
    showGridBars(m_universeSplit);
}

int ConnectionsTree::outputColumnNeed() const
{
    int need = m_tree->header()->sectionSizeHint(COL_OUTPUT);
    const QFontMetrics fm(m_tree->font());
    const int indent = m_tree->indentation();
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *row = m_tree->topLevelItem(i);
        need = qMax(need, fm.horizontalAdvance(row->text(COL_OUTPUT)) + 16);
        for (int c = 0; row->isExpanded() && c < row->childCount(); c++)
            need = qMax(need, fm.horizontalAdvance(row->child(c)->text(COL_OUTPUT)) + 16 + indent / 4);
    }
    return need;
}

int ConnectionsTree::outputSideWidth() const
{
    if (m_tree == nullptr || m_byUniverse == nullptr || m_byUniverse->isChecked() == false)
        return 0;
    QHeaderView *h = m_tree->header();
    int wanted = qMin(h->sectionSize(COL_NAME), 220) + qMin(outputColumnNeed(), 220);
    foreach (int c, QList<int>() << COL_PROTO << COL_IP << COL_U << COL_MODE)
        if (m_tree->isColumnHidden(c) == false)
            wanted += h->sectionSize(c);
    return wanted + 2 * m_tree->frameWidth()
           + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 4;
}

void ConnectionsTree::fitOutputColumn()
{
    /* By universe, Output has the width the other columns leave -- ahead of
       them, never under a readable floor -- and no more than its text needs;
       short of that it elides in the middle (PatchCellDelegate). A Stretch
       section would fall to a sliver when the others fill the list. */
    if (m_tree == nullptr || m_byUniverse == nullptr || m_byUniverse->isChecked() == false
            || m_tree->isColumnHidden(COL_OUTPUT))
        return;
    /* The room after the name, P, U and Mode is Target's: their text
       whole, never cut by the list's edge ("Standar"); Target elides in the
       middle first, and the input side scrolls in beyond it. */
    int others = m_tree->header()->sectionSize(COL_NAME);
    /* Carries is the last column By universe (applyUniverseColumns()). */
    foreach (int c, QList<int>() << COL_PROTO << COL_U << COL_MODE)
        if (m_tree->isColumnHidden(c) == false)
            others += m_tree->header()->sectionSize(c);
    const int need = outputColumnNeed();
    const int floor = qMin(need, 120);
    const int room = m_tree->viewport()->width() - others;
    m_tree->setColumnWidth(COL_OUTPUT, qBound(floor, room, qMax(floor, need)));
}

bool ConnectionsTree::isGridCell(const QModelIndex &index) const
{
    if (m_byUniverse == nullptr || m_byUniverse->isChecked() == false || index.isValid() == false)
        return false;
    const QModelIndex name = index.sibling(index.row(), COL_NAME);
    const int kind = name.data(ROLE_KIND).toInt();
    if (kind == KIND_OUTPUT_LEG)
    {
        /* One of a universe's outputs: its protocol, IP, universe on the
           node and mode are fields of its own. */
        const QString pname = name.data(ROLE_PLUGIN).toString();
        QLCIOPlugin *pl = nullptr;
        foreach (QLCIOPlugin *c, m_doc->ioPluginCache()->plugins())
            if (c->name() == pname)
                pl = c;
        const ConnectionEditor::Kind lk = ConnectionEditor::kindOf(pl);
        switch (index.column())
        {
            case COL_PROTO:
                return true;
            case COL_OUTPUT:
                return true;
            case COL_IP: case COL_U:
                return lk == ConnectionEditor::KindTargets || lk == ConnectionEditor::KindSacn;
            case COL_MODE:
                return lk == ConnectionEditor::KindTargets || lk == ConnectionEditor::KindSacn
                       || lk == ConnectionEditor::KindMidi;
            default:
                return false;
        }
    }
    if (kind != KIND_UNIVERSE && kind != KIND_UNPATCHED_UNIVERSE)
        return false;
    const quint32 universe = name.data(ROLE_UNIVERSE).toUInt();
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(universe) : nullptr;
    if (u == nullptr)
        return false;
    QLCIOPlugin *out = nullptr;
    for (int i = 0; out == nullptr && i < u->outputPatchesCount(); i++)
        if (u->outputPatch(i) != nullptr && u->outputPatch(i)->isPending() == false)
            out = u->outputPatch(i)->plugin();
    const ConnectionEditor::Kind k = ConnectionEditor::kindOf(out);
    /* Sent two or more ways: each output is edited on its own row's pane,
       never the first one's from the universe's cell. */
    const bool manyOutputs = index.sibling(index.row(), COL_NAME).model() != nullptr
                             && m_tree->itemFromIndex(name) != nullptr
                             && m_tree->itemFromIndex(name)->childCount() > 0;
    if (manyOutputs && (index.column() == COL_OUTPUT || index.column() == COL_PROTO
                        || index.column() == COL_IP
                        || index.column() == COL_U || index.column() == COL_MODE))
        return false;
    switch (index.column())
    {
        case COL_PROTO: case COL_INPUT: case COL_PT:
            return true;
        case COL_OUTPUT:
            return true;
        case COL_IP: case COL_U:
            return k == ConnectionEditor::KindTargets || k == ConnectionEditor::KindSacn;
        case COL_MODE:
            return k == ConnectionEditor::KindTargets || k == ConnectionEditor::KindSacn
                   || k == ConnectionEditor::KindMidi;
        case COL_PROFILE:
            return u->inputPatch() != nullptr;
        default:
            return false;
    }
}

QWidget *ConnectionsTree::createCellEditor(QWidget *parent, const QModelIndex &index)
{
    const quint32 universe = index.sibling(index.row(), COL_NAME).data(ROLE_UNIVERSE).toUInt();
    const QString shown = index.data(Qt::DisplayRole).toString();
    /* The lists are the form's own, so a cell offers exactly what the pane
       does. */
    ConnectionEditor form(m_doc, universe, QString(), 0, nullptr);
    {
        /* An output row: the form on that output. */
        const QString legId = index.sibling(index.row(), COL_NAME).data(ROLE_LEGID).toString();
        ConnectionEditor::LegPick pick = ConnectionEditor::PickAuto;
        int at = -1;
        if (legId.isEmpty() == false
                && ConnectionEditor::findLeg(m_doc->inputOutputMap()->universe(universe), legId, &pick, &at))
            form.setLeg(universe, pick, at);
    }
    auto copyList = [parent](QComboBox *from, const QString &current) {
        QComboBox *combo = new QComboBox(parent);
        for (int i = 0; i < from->count(); i++)
            combo->addItem(from->itemText(i), from->itemData(i).isValid()
                           ? from->itemData(i).toString() : from->itemText(i));
        combo->setCurrentIndex(qMax(0, combo->findData(current)));
        combo->setProperty("startValue", combo->currentData().toString());
        return combo;
    };
    /* P: the protocols, each by its letter and name ("A  ArtNet"), so the
       list reads as the column does. */
    auto protocolList = [parent, &form]() {
        QComboBox *combo = new QComboBox(parent);
        for (int i = 0; i < form.m_protocolCombo->count(); i++)
        {
            const QString plugin = form.m_protocolCombo->itemData(i).toString();
            const QString letter = protocolLetter(plugin);
            combo->addItem(plugin.isEmpty() ? form.m_protocolCombo->itemText(i)
                                            : tr("%1  %2").arg(letter, displayPluginName(plugin)),
                           plugin);
        }
        combo->setCurrentIndex(qMax(0, combo->findData(form.pickedPluginName())));
        combo->setProperty("startValue", combo->currentData().toString());
        return combo;
    };
    const ConnectionEditor::Kind kind = ConnectionEditor::kindOf(form.pickedPlugin());
    switch (index.column())
    {
        case COL_PROTO:
            return protocolList();
        case COL_OUTPUT:
            /* Target: what the cell shows, edited (bench M10: a protocol
               list over "ArtNet 172.18.2.61 U0" did not look right). */
            if (kind == ConnectionEditor::KindTargets || kind == ConnectionEditor::KindSacn)
            {
                QLineEdit *edit = new QLineEdit(parent);
                const QString text = kind == ConnectionEditor::KindTargets ? form.m_targetIP->text()
                                                                         : form.m_sacnIP->text();
                edit->setPlaceholderText(kind == ConnectionEditor::KindTargets
                    ? tr("A node's IP, or empty: broadcast") : tr("A receiver's IP, or empty: multicast"));
                /* The nodes heard, offered as it is typed (and all of them
                   on the down arrow). */
                QStringList heard;
                foreach (const UniversePatcher::TargetPortChoice &c, form.m_ports)
                    if (c.address.isEmpty() == false && heard.contains(c.address) == false)
                        heard << c.address;
                if (heard.isEmpty() == false)
                {
                    QCompleter *completer = new QCompleter(heard, edit);
                    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
                    edit->setCompleter(completer);
                }
                edit->setText(text);
                edit->setProperty("startValue", text);
                return edit;
            }
            if (kind == ConnectionEditor::KindDevice || kind == ConnectionEditor::KindMidi)
            {
                /* The devices this protocol has here, by line. */
                QComboBox *combo = new QComboBox(parent);
                for (int i = 0; i < form.m_interfaceCombo->count(); i++)
                    combo->addItem(form.m_interfaceCombo->itemText(i), QString::number(i));
                combo->setCurrentIndex(qMax(0, form.m_interfaceCombo->currentIndex()));
                combo->setProperty("startValue", combo->currentData().toString());
                return combo;
            }
            if (kind == ConnectionEditor::KindWled)
            {
                /* The primary lantern's address, typed: never waiting on
                   discovery (this computer may not be on its network, or
                   the lantern not on, while the show is written). Backups
                   stay in the WLED devices window. */
                QLineEdit *edit = new QLineEdit(parent);
                const QString text = wledPrimaryIp(universe, index.sibling(index.row(), COL_NAME)
                                                                  .data(ROLE_LEGID).toString());
                edit->setPlaceholderText(tr("The WLED's IP, e.g. 172.18.2.187"));
                const QStringList known = WledDevicesDialog::suggestionsFor(m_doc, QHash<QString, quint32>());
                if (known.isEmpty() == false)
                {
                    QCompleter *completer = new QCompleter(known, edit);
                    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
                    edit->setCompleter(completer);
                }
                edit->setText(text);
                edit->setProperty("startValue", text);
                return edit;
            }
            return protocolList();          // nowhere yet: first, how it leaves
        case COL_MODE:
        {
            QComboBox *from = form.m_transmitMode;
            if (ConnectionEditor::kindOf(form.pickedPlugin()) == ConnectionEditor::KindSacn)
                from = form.m_sacnMode;
            else if (ConnectionEditor::kindOf(form.pickedPlugin()) == ConnectionEditor::KindMidi)
                from = form.m_midiMode;
            return copyList(from, from->currentText());
        }
        case COL_INPUT:
        {
            QComboBox *combo = new QComboBox(parent);
            for (int i = 0; i < form.m_inputCombo->count(); i++)
                combo->addItem(form.m_inputCombo->itemText(i), form.m_inputCombo->itemText(i));
            combo->setCurrentIndex(form.m_inputCombo->currentIndex());
            combo->setProperty("startValue", combo->currentData().toString());
            return combo;
        }
        case COL_PROFILE:
            return copyList(form.m_profileCombo, form.m_profileCombo->currentData().toString());
        case COL_PT:
        {
            QComboBox *combo = new QComboBox(parent);
            combo->addItem(tr("Off"), QStringLiteral("off"));
            combo->addItem(tr("On"), QStringLiteral("on"));
            combo->setCurrentIndex(form.m_passthrough->isChecked() ? 1 : 0);
            combo->setProperty("startValue", combo->currentData().toString());
            return combo;
        }
        case COL_IP:
        case COL_U:
        {
            QLineEdit *edit = new QLineEdit(parent);
            const ConnectionEditor::Kind k = ConnectionEditor::kindOf(form.pickedPlugin());
            QString text = shown;
            if (index.column() == COL_IP)
            {
                text = k == ConnectionEditor::KindTargets ? form.m_targetIP->text()
                                                          : form.m_sacnIP->text();
                edit->setPlaceholderText(k == ConnectionEditor::KindTargets
                    ? tr("A node's IP, or empty: broadcast") : tr("A receiver's IP, or empty: multicast"));
            }
            else
            {
                text = k == ConnectionEditor::KindTargets ? form.m_targetPort->text()
                                                          : QString::number(form.m_sacnUniverse->value());
                edit->setPlaceholderText(k == ConnectionEditor::KindTargets
                    ? tr("A number (15) or 0:0:15") : tr("sACN universe"));
            }
            edit->setText(text);
            edit->setProperty("startValue", text);
            return edit;
        }
        default:
            return nullptr;
    }
}

OutputPatch *ConnectionsTree::wledPatch(quint32 universe, const QString &legId) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(universe) : nullptr;
    if (u == nullptr)
        return nullptr;
    for (int i = 0; i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op == nullptr || op->pluginName() != QLatin1String("WLED"))
            continue;
        if (legId.isEmpty() == false && ConnectionEditor::legIdentity(
                u, op->isPending() ? ConnectionEditor::PickKept : ConnectionEditor::PickLive, i) != legId)
            continue;
        return op;
    }
    return nullptr;
}

QString ConnectionsTree::wledPrimaryIp(quint32 universe, const QString &legId) const
{
    OutputPatch *op = wledPatch(universe, legId);
    if (op == nullptr)
        return QString();
    const QList<WledDevicesDialog::Device> devices =
        WledDevicesDialog::fromParameters(op->getPluginParameters());
    return devices.isEmpty() ? QString() : devices.first().ip;
}

bool ConnectionsTree::setWledPrimaryIp(quint32 universe, const QString &legId, const QString &value,
                                       QString *error)
{
    OutputPatch *op = wledPatch(universe, legId);
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (op == nullptr || iom == nullptr)
    {
        if (error != nullptr)
            *error = tr("That output changed: nothing was done.");
        return false;
    }
    const QString ip = value.trimmed();
    if (WledDevicesDialog::validAddress(ip) == false)
    {
        if (error != nullptr)
            *error = tr("\"%1\" is not an address a WLED can be reached at: type its IP, "
                        "such as 172.18.2.187.").arg(ip);
        return false;
    }
    /* Every other WLED universe's devices: one lantern, one universe. */
    QHash<QString, quint32> elsewhere;
    for (quint32 n = 0; n < iom->universesCount(); n++)
    {
        Universe *other = iom->universe(n);
        if (n == universe || other == nullptr)
            continue;
        for (int i = 0; i < other->outputPatchesCount(); i++)
        {
            OutputPatch *p = other->outputPatch(i);
            if (p == nullptr || p->pluginName() != QLatin1String("WLED"))
                continue;
            foreach (const WledDevicesDialog::Device &d,
                     WledDevicesDialog::fromParameters(p->getPluginParameters()))
            {
                if (d.ip.isEmpty() == false)
                    elsewhere.insert(d.ip, n);
            }
        }
    }
    QList<WledDevicesDialog::Device> devices =
        WledDevicesDialog::fromParameters(op->getPluginParameters());
    const QList<WledDevicesDialog::Device> before = devices;
    if (devices.isEmpty())
    {
        WledDevicesDialog::Device d;
        d.address = 1;
        d.channels = 15;
        devices << d;
    }
    devices[0].ip = ip;
    if (devices == before)
        return true;                        // as it was: no step
    const QString problem = WledDevicesDialog::problem(devices, elsewhere);
    if (problem.isEmpty() == false)
    {
        if (error != nullptr)
            *error = problem;
        return false;
    }
    if (iom->patchUndo() != nullptr)
        iom->patchUndo()->capture(QList<quint32>() << universe,
                                  tr("WLED address of universe %1").arg(universe + 1));
    WledDevicesDialog::apply(op, devices);
    m_doc->setModified();
    /* As the WLED devices window does: set up for this show now, the pane
       saying how that went -- or, the lantern not reachable yet, saying so
       on the row, the address kept. */
    if (WledConfigCheck *check = WledConfigCheck::instance())
        check->setUpUniverse(universe);
    refresh();
    return true;
}

bool ConnectionsTree::commitCell(quint32 universe, int column, const QString &value, QString *error,
                                 const QString &legId)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(universe) : nullptr;
    if (u == nullptr)
        return false;
    /* The universe's first output leg, as its row and the pane show it. */
    QString plugin;
    quint32 line = 0;
    for (int i = 0; plugin.isEmpty() && i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op != nullptr && op->plugin() != nullptr && op->isPending() == false)
        {
            plugin = op->plugin()->name();
            line = op->output();
        }
    }
    ConnectionEditor form(m_doc, universe, plugin, line, nullptr);
    ConnectionEditor::LegPick pick = ConnectionEditor::PickAuto;
    int at = -1;
    if (legId.isEmpty() == false)
    {
        if (ConnectionEditor::findLeg(u, legId, &pick, &at) == false)
        {
            if (error != nullptr)
                *error = tr("That output changed: nothing was done.");
            return false;
        }
        form.setLeg(universe, pick, at);
    }
    const ConnectionEditor::Kind kind = ConnectionEditor::kindOf(form.pickedPlugin());
    /* Target is the IP for a network protocol, the device for USB and
       MIDI, and, with nothing patched, the protocol to start from. */
    if (column == COL_OUTPUT && kind == ConnectionEditor::KindWled)
        return setWledPrimaryIp(universe, legId, value, error);
    if (column == COL_OUTPUT)
        column = kind == ConnectionEditor::KindTargets || kind == ConnectionEditor::KindSacn ? COL_IP
               : kind == ConnectionEditor::KindNone ? COL_PROTO : COL_OUTPUT;
    switch (column)
    {
        case COL_PROTO:
        {
            const int i = form.m_protocolCombo->findData(value);
            if (i < 0)
                return false;
            form.m_protocolCombo->setCurrentIndex(i);
        }
        break;
        case COL_OUTPUT:
        {
            if (kind != ConnectionEditor::KindDevice && kind != ConnectionEditor::KindMidi)
                return false;
            bool ok = false;
            const int line = value.toInt(&ok);
            if (ok == false || line < 0 || line >= form.m_interfaceCombo->count())
                return false;
            form.m_interfaceCombo->setCurrentIndex(line);
        }
        break;
        case COL_IP:
            if (kind == ConnectionEditor::KindTargets)
            {
                form.m_targetIP->setText(value);
                form.slotTargetTyped();
            }
            else if (kind == ConnectionEditor::KindSacn)
            {
                form.m_sacnIP->setText(value.trimmed());
                form.slotSacnTyped();
            }
        break;
        case COL_U:
            if (kind == ConnectionEditor::KindTargets)
                form.m_targetPort->setText(value);
            else if (kind == ConnectionEditor::KindSacn)
            {
                bool ok = false;
                const int n = value.trimmed().toInt(&ok);
                if (ok == false || n < form.m_sacnUniverse->minimum() || n > form.m_sacnUniverse->maximum())
                {
                    if (error != nullptr)
                        *error = tr("\"%1\" is not an sACN universe: type a number from %2 to %3.")
                                     .arg(value.trimmed()).arg(form.m_sacnUniverse->minimum())
                                     .arg(form.m_sacnUniverse->maximum());
                    return false;
                }
                form.m_sacnUniverse->setValue(n);
            }
        break;
        case COL_MODE:
        {
            QComboBox *c = kind == ConnectionEditor::KindSacn ? form.m_sacnMode
                         : kind == ConnectionEditor::KindMidi ? form.m_midiMode : form.m_transmitMode;
            if (c->findText(value) < 0)
                return false;
            c->setCurrentIndex(c->findText(value));
        }
        break;
        case COL_INPUT:
        {
            const int i = form.m_inputCombo->findText(value);
            if (i < 0)
                return false;
            form.m_inputCombo->setCurrentIndex(i);
        }
        break;
        case COL_PROFILE:
            form.m_profileCombo->setCurrentIndex(qMax(0, form.m_profileCombo->findData(value)));
        break;
        case COL_PT:
            form.m_passthrough->setChecked(value == QLatin1String("on"));
        break;
        default:
            return false;
    }
    /* A protocol that sends to nodes, picked for a universe with nowhere to
       send yet: nothing is applied (never a broadcast by default). The pane
       takes the pick, with Send To next. */
    if (column == COL_PROTO && form.awaitingDestination()
            && m_connPane != nullptr && m_paneStack != nullptr)
    {
        const bool shown = m_paneStack->currentWidget() == m_connPane;
        /* On this row's output, as commitCell's form is: never the
           universe's first output when the pick was on another. */
        if (shown == false || m_connPane->universe() != universe
                || (legId.isEmpty() == false && m_connPane->legId() != legId))
        {
            if (shown && m_connPane->commitPending() == false)
                return false;
            if (legId.isEmpty() == false)
                m_connPane->setLeg(universe, pick, at);
            else
                m_connPane->setUniverse(universe, plugin, line);
            m_paneStack->setCurrentWidget(m_connPane);
        }
        m_connPane->m_protocolCombo->setCurrentIndex(m_connPane->m_protocolCombo->findData(value));
        m_connPane->m_targetIP->setFocus();
        return true;
    }
    if (form.apply() == false)
    {
        if (error != nullptr)
            *error = form.error();
        return false;
    }
    refresh();
    return true;
}
