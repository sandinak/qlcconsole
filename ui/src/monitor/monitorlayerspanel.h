/*
  Q Light Controller Plus
  monitorlayerspanel.h

  A dockable "Layers" side panel for the 2-D Monitor. Presents the map as a
  tree: layers at the top level, group folders nested under their layer
  (group-of-groups supported), and every map item as a leaf under its group or
  directly under its layer. Layers can be added / removed / reordered and each
  carries a visibility + lock toggle; the selected layer is the active one
  (where newly-placed items land). Names of layers and groups are edited inline
  (Enter / F2 / double-click). A multi-selection of items can be grouped or
  moved to a layer from the context menu. Editing is disabled in Operate mode.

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

#ifndef MONITORLAYERSPANEL_H
#define MONITORLAYERSPANEL_H

#include <QWidget>
#include <QString>
#include <QList>
#include <QPair>
#include <QSet>
#include <QColor>
#include <QTreeWidget>
#include <QDropEvent>
#include <QDrag>
#include <QMimeData>
#include <QDataStream>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include "qlceventpos.h"
#include "monitorproperties.h"
#include "rigmenus.h"

class QTreeWidgetItem;
class QToolButton;
class QPoint;
class QEvent;
class Doc;
namespace ContextMenus { struct RigPlace; }
class MonitorGraphicsView;
class MonitorProperties;

/** QTreeWidget subclass that hands drops to us instead of doing its own row
 *  moves. Overriding dropEvent (and NOT calling the base) is the only reliable
 *  way to stop Qt's InternalMove from reparenting/removing rows behind our back
 *  — the event-filter approach raced Qt's own drop machinery. */
class LayersTreeWidget final : public QTreeWidget
{
    Q_OBJECT
public:
    explicit LayersTreeWidget(QWidget *parent = nullptr) : QTreeWidget(parent) {}

    /** The line a drop was on: above or below @p row. No row: dropped on one. */
    struct Beside
    {
        QTreeWidgetItem *row = nullptr;
        bool below = false;
    };

private:
    int m_scrollRoom = 0;           ///< how far the bar lies over the list
    QSet<QTreeWidgetItem *> m_holdSelection;    ///< closed rows over a selected one, for one paint
    bool m_arrowPressed = false;    ///< this press opened or closed a whole branch
    Beside m_dropLine;

public:

    /** A row's name is being typed in. */
    bool isEditing() const { return state() == QAbstractItemView::EditingState; }

    /** Where a drop at @p at lands: on it, or -- with the line above or below
     *  a group's row -- beside it, in what that group is in. ("I tried to
     *  move Fountain SR up a level": every drop between rows went into the
     *  group nearest the pointer, the one it was already in.) */
    QTreeWidgetItem *betweenRows(QTreeWidgetItem *at, bool above, bool below) const;
    /** Keep the line of the drop being handed over, for takeDropLine(). */
    void rememberDropLine(QTreeWidgetItem *at, bool above, bool below);
    Beside takeDropLine() { const Beside b = m_dropLine; m_dropLine = Beside(); return b; }

    /** Where the vertical scroll bar lies over the list (macOS overlay
     *  scroll bars), how far it reaches in: the room the row buttons keep
     *  clear on the right (scrollRoom()), so the bar never covers a layer's
     *  eye and lock. Measured from where Qt put the bar, not predicted from
     *  the style: a bar laid out beside the list (Fusion, Windows) needs
     *  none. (Not a viewport margin: QTreeView resets those.) */
    void reserveScrollBarRoom();
    int scrollRoom() const { return m_scrollRoom; }
    /** A row's buttons, padded clear of the bar. */
    void padRowWidget(QWidget *row) const;
    /** Where those buttons end, in the viewport: the right edge of the lock
     *  column, the last of them. */
    int rowWidgetRight() const;

    /** The outermost closed row @p item is inside, or null: it is in sight. */
    static QTreeWidgetItem *closedOver(QTreeWidgetItem *item);
    /** Scroll to @p item, or to the closed row it is inside: scrollToItem()
     *  would open that. */
    void scrollToShown(QTreeWidgetItem *item);
    /** @p item is closed over something selected, and drawn so. */
    bool holdsHiddenSelection(QTreeWidgetItem *item) const;
    /** The row whose open/close arrow is at @p pos, or null. */
    QTreeWidgetItem *arrowAt(const QPoint &pos) const;

signals:
    /** Emitted on drop: the dragged rows and the row they were dropped onto
     *  (nullptr if dropped on empty space). */
    void itemsDropped(const QList<QTreeWidgetItem *> &dragged, QTreeWidgetItem *target);

    /** Fixtures dropped here from another list, the Inventory. */
    void fixturesDropped(const QList<quint32> &fixtureIds, QTreeWidgetItem *target);

    /** Bracket the whole drag: dragStarted before Qt's nested drag loop, and
     *  dragFinished after it exits. The panel suppresses tree rebuilds in
     *  between (rebuilding mid-drag frees rows Qt is still using) and does a
     *  single reload on dragFinished. */
    void dragStarted();
    void dragFinished();
    /** The bar now reaches a different distance into the list. */
    void scrollRoomChanged();

protected:
    void changeEvent(QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void drawRow(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    /** After every relayout: the bar may have come, gone or moved. */
    void updateGeometries() override;

    // Let the base handle drag-move so the drop INDICATOR is drawn, then force
    // acceptance so a drop is allowed anywhere in the tree.
    void dragEnterEvent(QDragEnterEvent *e) override { QTreeWidget::dragEnterEvent(e); e->acceptProposedAction(); }
    void dragMoveEvent(QDragMoveEvent *e) override { QTreeWidget::dragMoveEvent(e); e->acceptProposedAction(); }

    void dropEvent(QDropEvent *e) override
    {
        // Do the model change via the signal, but DON'T let the base move rows.
        QTreeWidgetItem *at = itemAt(qlcEventPos(e));
        const QString fixtures = QStringLiteral("application/x-qlc-fid");
        if (e->mimeData()->hasFormat(fixtures))
        {
            /* From another list (the Inventory): the fixtures it carries,
               not whatever happens to be selected here. Rows dragged in this
               tree carry none. */
            QList<quint32> ids;
            QByteArray data = e->mimeData()->data(fixtures);
            QDataStream st(&data, QIODevice::ReadOnly);
            while (!st.atEnd())
            {
                quint32 fid = 0;
                st >> fid;
                ids << fid;
            }
            const DropIndicatorPosition line = dropIndicatorPosition();
            rememberDropLine(at, line == AboveItem, line == BelowItem);
            emit fixturesDropped(ids, betweenRows(at, line == AboveItem, line == BelowItem));
            e->setDropAction(Qt::CopyAction);
            e->accept();
            return;
        }
        const DropIndicatorPosition line = dropIndicatorPosition();
        rememberDropLine(at, line == AboveItem, line == BelowItem);
        emit itemsDropped(selectedItems(), betweenRows(at, line == AboveItem, line == BelowItem));
        e->setDropAction(Qt::CopyAction);   // never a Move → Qt won't remove rows
        e->accept();
    }

    void startDrag(Qt::DropActions supportedActions) override
    {
        emit dragStarted();
        QTreeWidget::startDrag(supportedActions);   // runs the nested drag loop + delivers the drop
        emit dragFinished();                        // loop has exited — safe to rebuild now
    }
};

/** \addtogroup ui_mon DMX Monitor
 * @{
 */

class MonitorLayersPanel final : public QWidget
{
    Q_OBJECT

public:
    MonitorLayersPanel(Doc *doc, MonitorGraphicsView *view, QWidget *parent = nullptr);
    ~MonitorLayersPanel() override;

    /** Rebuild the tree from MonitorProperties. Call whenever layers, groups or
     *  items may have changed (e.g. after a workspace load or a group op). */
    void reload();

    /** The right-click menu for @p item (null = blank space), built but not
     *  shown: the item's own section comes from the plot, so the list offers
     *  everything the plot does. */
    void buildContextMenu(class QMenu *menu, QTreeWidgetItem *item);
    /** A Stage Group's row, and a fixture group's: the canon's group menu
     *  (ContextMenus::rig) with the plot's own on top */
    void buildStageGroupMenu(class QMenu *menu, QTreeWidgetItem *item,
                             const QList<QPair<QString, quint32> > &selection);
    /** What is picked with group row @p item, and how this list does it */
    ContextMenus::RigPlace groupRowPlace(QTreeWidgetItem *item, QList<quint32> *groups, QList<quint32> *fixtures);
    /** How a group menu works from the plot's lists, @p fixtures picked with
     *  it: groupRowPlace() without a row, for the Inventory's. */
    ContextMenus::RigPlace listPlace(const QList<quint32> &fixtures);
    void buildFixtureGroupMenu(class QMenu *menu, QTreeWidgetItem *item,
                               const QList<QPair<QString, quint32> > &selection);

    /** The same menu for group @p id wherever its row is: @p groups and
     *  @p fixtures are the rows picked, it among them, @p place how its list
     *  does it, @p item is its row here (null: in the Inventory). */
    void fillFixtureGroupMenu(class QMenu *menu, quint32 id, const QList<quint32> &groups,
                              const QList<quint32> &fixtures,
                              const QList<QPair<QString, quint32> > &selection,
                              ContextMenus::RigPlace place, QTreeWidgetItem *item = nullptr);

    /** The fixture groups that have a row here, under what holds their
     *  lights; the Inventory lists the others that are on the plot. */
    QSet<quint32> listedFixtureGroups() const { return m_listedFixtureGroups; }
    /** The fixtures the picked rows stand for. */
    QList<quint32> selectedFixtureIds() const;
    QString searchText() const;
    /** What the search finds in the Inventory: said under the box, with a
     *  link to it. Empty: nothing said. */
    void setInventoryMatches(const QStringList &names);

    /** Select and scroll to the row for @p kind / @p id ("Show in Layers").
     *  False when the list has no such row. */
    bool revealItem(const QString &kind, quint32 id);
    /** Rename @p kind / @p id's row in place (F2 on the plot). False: no
     *  such row, or the list is read-only. */
    bool renameObject(const QString &kind, quint32 id);
    /** ⌘F: to the search box above the tree. */
    void focusSearch();

    /** Mirror the plot's selection: select exactly the rows for @p objects
     *  (kind, id) and scroll to the first -- without handing the selection
     *  back to the plot. A closed folder stays closed and shows that it holds
     *  something selected; "Show in Plot Layers" (revealItem()) opens it. */
    void followMapSelection(const QList<QPair<QString, quint32> > &objects);

    /** Select the rows of the fixture groups @p ids (the first row of each, as
     *  a group can be listed in several places), and their fixtures on the
     *  plot. */
    void selectFixtureGroups(const QList<quint32> &ids);
    /** Select group @p gid's row and put its name in place to type over. */
    void editGroupName(quint32 gid);


signals:
    /** Emitted when the in-panel close/hide button is clicked. */
    void closeRequested();
    /** Double-clicking a Fixture Group node asks the host to open its head-layout
     *  mapping editor (same dialog as the Programming tab). */
    void editFixtureGroupRequested(quint32 fixtureGroupId);
    /** The rows were rebuilt (listedFixtureGroups() may differ). */
    void reloaded();
    void searchChanged(const QString &text);
    /** "Show" beside what the search finds in the Inventory. */
    void showInInventoryRequested(const QString &text);
    /** Fixture groups were selected here that have their rows in the Inventory. */
    void inventoryGroupsPicked(const QList<quint32> &ids);

protected:
    /** Intercepts Enter/Return on the tree to start inline rename. */
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void slotAddLayer();
    void slotRemoveLayer();
    void slotMoveUp();
    void slotMoveDown();
    void slotMoveSelectionHere();
    void slotItemClicked(QTreeWidgetItem *item, int column);
    void slotItemDoubleClicked(QTreeWidgetItem *item, int column);
    void slotItemChanged(QTreeWidgetItem *item, int column);
    void slotContextMenu(const QPoint &pos);
    void updateEditableState();

public:
    /** Node kinds stashed in a tree item's data. */
    enum NodeType { NodeLayer = 0, NodeGroup = 1, NodeItem = 2, NodeFixtureGroup = 3 };

private:
    GroupMembership m_groupsOf;     ///< the groups each light is in, as of the last reload()

    /** One placeable map item, gathered once per reload. */
    struct ItemDesc
    {
        QString kind;       ///< "fixture" / "truss" / "platform" / "target" / "power"
        quint32 id;
        QString name;
        quint32 layerId;
        quint32 groupId;    ///< immediate group (0 = loose)
        QColor  color;      ///< platform colour (for the tree swatch); else invalid
    };

    QList<ItemDesc> gatherItems() const;
    void buildGroupNode(QTreeWidgetItem *parent, quint32 groupId,
                        const QList<ItemDesc> &items);
    /** Walks the (about-to-be-discarded) tree collecting a key per collapsed
     *  layer/group node, so reload() can restore collapse state afterward
     *  instead of hard-expanding everything -- see m_collapsedKeys. */
    void collectCollapsedNodes(QTreeWidgetItem *item, QSet<QString> &out) const;
    /** Open and close the rows as collectCollapsedNodes() recorded them. */
    void restoreCollapsedNodes(const QSet<QString> &collapsed);
    /** True if the layer/group node identified by (type, id) was collapsed
     *  before the reload() currently in progress captured m_collapsedKeys. */
    bool wasNodeCollapsed(NodeType type, quint32 id) const;
    /** Expand or collapse a node and all of its descendants. */
    friend class LayersTreeWidget;      // Option-click on an arrow
    static void setSubtreeExpanded(QTreeWidgetItem *node, bool expanded);
    /** Hide tree rows that don't match @p text (matches keep their ancestors
     *  and what they hold visible); empty shows everything, opened and closed
     *  as before the search. The selected row stays in view. Applies
     *  "Selected only" too. */
    void filterTree(const QString &text);
    /** The search box and "Selected only", together, on the rows as built. */
    void applyFilters();
    /** What is hung on what, as a tree: within one layer, a row moves under
     *  the row of what it is mounted on -- a lantern under its hanger, the
     *  hanger under its tower or truss, a bar under its truss or stand, a
     *  crossbar under its boom. Rows under a fixture group stay there. */
    void nestByMounts(QTreeWidgetItem *layerNode);
    /** The folder a truss or pipe row was put in by hand (0: none, or
     *  not a truss or pipe), which nestByMounts keeps it in */
    quint32 handFolderOf(QTreeWidgetItem *row, const QString &kind, quint32 id) const;
    /** "kind:id" of what @p kind / @p id is mounted on, or empty. */
    QString mountParentKey(const QString &kind, quint32 id) const;
    /** The padlock a row has in the lock column (NodeLockRole): its own
     *  lock's, bright; its layer's, muted; or none. */
    int lockMark(const QString &kind, quint32 id) const;
    /** What holds @p kind / @p id still, a line each (own, folder, layer,
     *  plot); empty when nothing does. */
    QString holdText(const QString &kind, quint32 id) const;
    /** After a rebuild: each object row's tooltip says what holds it, and
     *  NodeHoldRole keeps the flags, NodeLockRole its padlock. */
    void annotateHolds();
    /** The locked layer @p row is on (its name), or empty: not a layer's own
     *  row, and not when the layer is open. */
    QString lockedLayerOver(const QTreeWidgetItem *row) const;
    /** A new empty folder on @p layerId (inside @p parentGroupId when not 0),
     *  its name ready to type. */
    void addFolder(quint32 layerId, quint32 parentGroupId);
    /** Create a lighting Fixture Group (prompted name) from the given fixtures —
     *  the explicit "make a control group" action (distinct from map Folders). */
    void createFixtureGroupFrom(const QList<quint32> &fixtureIds);
    /** Under @p host, add a 💡 node for every Fixture Group local to @p fixtureSet:
     *  most of its members when @p host is a folder or layer (the others are
     *  listed too, saying where they are), all of them on a bar or other mount.
     *  Records fid → node in @p map so the caller can nest those fixtures. Works for a group's members OR a
     *  layer's loose fixtures. */
    void addLocalFixtureGroups(QTreeWidgetItem *host, const QSet<quint32> &fixtureSet,
                               QHash<quint32, QList<QTreeWidgetItem *> > &map);
    /** The plot objects a fixture group stands for: its fixtures on the plot. */
    QList<QPair<QString, quint32> > fixtureGroupMembers(quint32 fgId) const;
    /** A Fixture Group row (no children). */
    /** How many of @p fg's lights are mounted, and the features' names. */
    int featuresOf(const class FixtureGroup *fg, QStringList *names) const;
    QTreeWidgetItem *addFixtureGroupNode(QTreeWidgetItem *host, class FixtureGroup *fg);
    /** Fixture Groups listed by this reload, so the ones local nowhere -- a
     *  group across several trusses -- can be given a home at the end. */
    QSet<quint32> m_listedFixtureGroups;
    void addItemLeaf(QTreeWidgetItem *parent, const ItemDesc &d);
    /** A stage piece's own eye and lock on its row (Q147). */
    void addStagePieceToggles(QTreeWidgetItem *node, MonitorProperties::StagePiece piece);
    /** The tree icon for an item KIND (fixture/truss/platform/pipe/stand/tower/
     *  image/power). @p color tints the platform swatch. */
    QIcon kindIcon(const QString &kind, const QColor &color) const;

    /** Remove the given (kind,id) leaves from their current group. A fixture
     *  mounted on the group's anchor structure is also detached from that mount
     *  (keeping its world position) so the auto-grouping cannot re-add it. */
    void removeLeavesFromGroup(const QList<QPair<QString, quint32> > &targets);

    /** (kind,id) of every leaf item covered by the current tree selection
     *  (selected leaves plus every leaf under a selected group). */
    /** The selection when the last click began (see eventFilter()). */
    QList<QPair<QString, quint32> > m_pressSelection;
    QList<QPair<QString, quint32> > selectedObjects() const;
    /** The fixture group rows and fixture rows picked, each once, in order:
     *  a mix goes to the canon's menu as groups and fixtures */
    void pickedGroupsAndFixtures(QList<quint32> *groups, QList<quint32> *fixtures) const;
    void collectLeaves(QTreeWidgetItem *node, QList<QPair<QString, quint32> > &out) const;

    /** Perform a drag-to-reparent drop of @p dragged onto @p target (layer /
     *  group / item container). Reparents items and nests/moves groups. */
    /** False: refused, nothing changed. */
    bool handleTreeDrop(const QList<QTreeWidgetItem *> &dragged, QTreeWidgetItem *target);
    /** A drop on the tree: where it goes (handleTreeDrop()), and between
     *  which rows, one undo step. */
    void slotDropped(const QList<QTreeWidgetItem *> &dragged, QTreeWidgetItem *target);
    /** Layer @p movedId dropped on or beside @p on. */
    void dropLayer(quint32 movedId, QTreeWidgetItem *on, const LayersTreeWidget::Beside &line);
    /** Put layer @p movedId right above or below @p besideId. */
    void moveLayer(quint32 movedId, quint32 besideId, bool below);
    int  rowOfLayer(quint32 id) const;
    /** Put the things @p moved (orderKeys()) right above or below the row
     *  @p beside stands for; none: leave them to go by kind. */
    void placeRows(const QStringList &moved, const QStringList &beside, bool below);
    /** The rows of every layer in the order the plot draws them. */
    void sortByDrawOrder();
    /** An older show's list starts to count. */
    void beginListOrder();
    QString hintText() const;
    class QPushButton *m_orderBtn = nullptr;
    /** Fixtures dropped from the Inventory: a group's go where rows of theirs
     *  would; one not on the plot yet is refused. */
    void handleFixtureDrop(const QList<quint32> &fixtureIds, QTreeWidgetItem *target);
    /** The hint line under the tree says why a drop was refused. */
    void sayAtDrop(const QString &text);
    class QLabel *m_hint = nullptr;
    QString m_hintIdle;

    /** Layer id owning the current row (walks up to the top-level layer node). */
    quint32 currentLayerId() const;
    bool currentIsLayer() const;

    void beginRenameCurrent();
    /** Rename the underlying map item (fixture/truss/platform/power). */
    /** False when the plot refused the name (a fixture name already taken). */
    bool renameMapItem(const QString &kind, quint32 id, const QString &name);

    /** Per-item position lock for an object by (kind,id): truss / platform /
     *  image / power. Fixtures have no per-item lock (returns false / no-op). */
    bool objectLocked(const QString &kind, quint32 id) const;
    void setObjectLocked(const QString &kind, quint32 id, bool locked);
    /** True if this kind supports a per-item position lock. */
    bool kindLockable(const QString &kind) const;
    /** Move the layer at @p row by @p delta places in the list. */
    void reorderLayer(int row, int delta);
    /** Select and scroll to the top-level layer node with the given id. */
    void selectLayerNode(quint32 layerId);

    void updateButtons();
    void toggleVisible(quint32 layerId, bool visible);
    void toggleLocked(quint32 layerId, bool locked);

    Doc                 *m_doc;
    MonitorProperties   *m_props;
    MonitorGraphicsView *m_view;
    /** Guards the tree -> canvas selection sync against feeding back. */
    bool m_syncingSelection = false;

    LayersTreeWidget *m_tree;
    class QLineEdit *m_search = nullptr;   //!< filter box above the tree
    class QLabel *m_elsewhere = nullptr;   ///< what it finds in the Inventory
    /** "Selected only": the list shows the selection and what holds it. */
    QToolButton *m_selectedOnlyBtn = nullptr;
    QToolButton *m_addBtn;
    QToolButton *m_removeBtn;
    QToolButton *m_upBtn;
    QToolButton *m_downBtn;
    QToolButton *m_moveHereBtn;
    QToolButton *m_hideBtn;

    /** False in Operate mode: all structural editing is blocked. */
    bool m_editable = true;

    /** True while a tree drag is in flight — reload() is suppressed so we never
     *  rebuild the tree inside Qt's nested drag event loop. */
    bool m_suppressReload = false;
    bool m_reloadQueued = false;   ///< a deferred reload (after a rename) is pending
    bool m_reloadAfterEdit = false; ///< a reload asked for while a name was being typed

    /** After a drop, the (queued) reload scrolls this layer back into view so
     *  the target layer never appears to "vanish". <0 = none. */
    int m_focusLayerAfterReload = -1;

    /** Guards row-widget/selection/edit handlers while reload() repopulates. */
    bool m_reloading = false;

    /** Layer/group nodes the user had collapsed, captured at the start of the
     *  reload() currently in progress (from the tree about to be cleared) and
     *  consulted while rebuilding, so a reload — triggered by ~20 different
     *  things (toggling a layer's visibility/lock, renaming, drag-drop, add/
     *  remove layer, ...) — no longer force-expands every folder the user had
     *  deliberately closed. Keyed "<NodeType>:<id>"; only meaningful during a
     *  single reload() call, not persisted across app runs. */
    QSet<QString> m_collapsedKeys;
    /** The same, from when a drag began, for the reload that ends it. */
    QSet<QString> m_dragKeys;
    bool m_dragged = false;

    /** The same keys, as they were when the search began (m_searching). */
    QSet<QString> m_collapsedBeforeSearch;
    bool m_searching = false;
};

/** @} */

#endif // MONITORLAYERSPANEL_H
