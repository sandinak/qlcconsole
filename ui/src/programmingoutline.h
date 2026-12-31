/*
  Q Light Controller Plus
  programmingoutline.h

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

#ifndef PROGRAMMINGOUTLINE_H
#define PROGRAMMINGOUTLINE_H

#include <QTreeWidget>
#include <QVariantMap>
#include <QPointer>
#include <QList>
#include <QSet>

#include "workbenchstack.h"
#include "qlcui_export.h"

class QMimeData;
class QTimer;
class Scene;
class Doc;

/** @addtogroup ui_functions
 * @{
 */

/**
 * The outline (docs/design/PROGRAMMING_REDESIGN.md P1), in two modes:
 *
 * - **Navigator** (Build ▸ Scenes ▸ Folders, docs/design/WORKFLOW_DESIGN.md §3.3): every
 *   scene folder -> its scenes, collections and chasers, each scene opening
 *   up into its targets (groups, fixed fixtures) and looks (palettes, an
 *   effect's own colour/dimmer nested under it). Click a row and the
 *   Workbench loads it.
 * - **Stack** (the Workbench's rows, §3.4): one row per layer of what the
 *   Workbench has loaded (a WorkbenchStack): a scene opens up as above,
 *   anything else is a ▣ row that opens.
 *
 * Rows drag between scenes (move; with Option held, copy) and within one
 * (reorder the looks); palettes, groups and fixtures drag in from the
 * sources; scenes and functions drag into folders, and onto the Workbench
 * as layers. Every edit made here is one step on the shared undo history
 * (PaletteOps), so it undoes and redoes from either tab.
 *
 * A view of what the show already holds: no file format of its own.
 */
class QLC_UI_EXPORT ProgrammingOutline final : public QTreeWidget
{
    Q_OBJECT

public:
    enum Kind
    {
        FolderRow = 1,
        SceneRow,
        FunctionRow,    //!< a collection / chaser / EFX ...: a full row, loads in the Workbench
        GroupRow,       //!< a dynamic target
        FixtureRow,     //!< a fixed target
        PaletteRow,     //!< a look
        HintRow,        //!< the empty state
        CueLayerRow,    //!< W3 Stack: a Show Tree cue's layer (id: its place)
        AttributeRow    //!< W3 Stack: one of its attributes (scene: the layer, id: its place)
    };
    enum Role
    {
        KindRole = Qt::UserRole + 20,
        IdRole,         //!< function / group / fixture / palette id
        SceneRole,      //!< the scene a target or look row belongs to
        KeyRole,        //!< stable key, for expansion and selection
        PathRole,       //!< a folder row's path
        LayerRole       //!< Stack: a top row's place among the layers
    };
    enum Mode { Navigator, Stack };
    enum Column { NameCol = 0, BadgeCol = 1 };

    /** A row as the edits take it. */
    struct Row
    {
        int kind = 0;
        quint32 scene = 0xFFFFFFFF;
        quint32 id = 0xFFFFFFFF;
        bool operator==(const Row &o) const
        { return kind == o.kind && scene == o.scene && id == o.id; }
    };

    ProgrammingOutline(Doc *doc, QWidget *parent = nullptr);
    ~ProgrammingOutline();

    /** Stack mode: show @a stack's layers (null: nothing loaded). The
     *  outline doesn't own it. */
    void setStack(WorkbenchStack *stack);
    /** "Focus this cue…" on a Show Tree cue, else "Focus this look…". */
    QString focusThisText() const;
    WorkbenchStack *stack() const { return m_stack; }
    Mode mode() const { return m_mode; }
    /** Stack mode: the layer @a item is or is in (-1: none). */
    int layerOf(const QTreeWidgetItem *item) const;
    /** Stack mode: the top row of layer @a index. */
    QTreeWidgetItem *layerItem(int index) const;

    /** The drag payload of outline rows. */
    static const char *rowMimeType();

    /** Rebuild now (keeps expansion, selection and scroll). */
    void rebuild();
    /** Rebuild soon, once for a burst of changes. */
    void scheduleRebuild();
    /** The rows are folded away but still what @a beside works with (what is
     *  selected, what a board shows): while it is on screen they keep up as
     *  if they were too. Null: only while they show. */
    void keepUpBeside(QWidget *beside);
    /** Rebuild now what was put off while nothing of it was on screen. */
    void catchUp();

    void setFilterText(const QString &text);
    /** Expand / collapse every row (⌘→ / ⌘←). */
    void expandEverything();
    void collapseEverything();
    /** Open or close @a item and everything under it (⌥-click a triangle). */
    void setSubtreeExpanded(QTreeWidgetItem *item, bool expanded);

    /** The row of @a row, or null. */
    QTreeWidgetItem *itemFor(const Row &row) const;
    QTreeWidgetItem *sceneItem(quint32 sceneId) const;
    /** Make @a row the one selected row (opening what holds it); false: no
     *  such row. Emits itemSelectionChanged(). */
    bool selectRow(const Row &row);

    static Row rowOf(const QTreeWidgetItem *item);
    QList<Row> selectedRows() const;
    /** The folder a new scene made from @a item goes in ("" the top). */
    QString folderFor(const QTreeWidgetItem *item) const;

    /************************************************************************
     * Edits: each one step on the shared history
     ************************************************************************/
    /** Move (or with @a copy, copy) target and look rows into scene
     *  @a toScene. Looks go before look @a atPalette, or nested under it if
     *  it is an effect and they are not; with no @a atPalette they become
     *  base looks (an effect and its own go at the end). Rows of
     *  @a toScene itself reorder its looks. */
    bool moveRows(const QList<Row> &rows, quint32 toScene, quint32 atPalette, bool copy);
    /** Add what a drag from the sources carries (palettes, groups, fixtures)
     *  to @a toScene, looks placed as moveRows() places them. */
    bool addFromSources(const QMimeData *mime, quint32 toScene, quint32 atPalette);
    /** Take target and look rows out of their scenes. */
    bool removeRows(const QList<Row> &rows);
    /** Move look @a row one place up (-1) or down (+1) in its scene. */
    bool shiftLook(const Row &row, int delta);
    /** File functions @a sceneIds (scenes, collections, chasers...) in
     *  @a folder. */
    bool fileScenes(const QList<quint32> &sceneIds, const QString &folder);
    /** Rename function @a sceneId (a scene or any other). */
    bool renameScene(quint32 sceneId, const QString &name);
    /** Stack mode: take layers @a indexes out of what is loaded (the
     *  functions stay). */
    bool removeLayers(const QList<int> &indexes);
    /** Rename folder @a path's last part to @a name: every function filed in
     *  it or under it follows. */
    bool renameFolder(const QString &path, const QString &name);

    /** What dropping @a mime at @a pos would do (empty: nothing), and how
     *  (@a toScene, @a atPalette, @a folder), as the drop takes it. */
    QRect layerMark() const { return m_layerMark; }
    QString dropPlan(const QMimeData *mime, const QPoint &pos, bool copy,
                     quint32 *toScene = nullptr, quint32 *atPalette = nullptr,
                     QString *folder = nullptr) const;

    /** The badge column's width (dragged, remembered). */
    int badgeWidth() const { return m_badgeWidth; }

    /************************************************************************
     * W2: Chaser from selection
     ************************************************************************/
public:
    /** The scenes and functions selected, in the order they were picked
     *  (Chaser from selection: order = selection). */
    QList<quint32> selectedFunctionsInOrder() const;

signals:
    /** Return on a row: go to its page. */
    void pageRequested();
    /** What a drag over the outline would do, or a refusal ("" clears). */
    void hintChanged(const QString &text);
    /** Scenes an edit here changed (the tab re-plays the one it shows). */
    void scenesEdited(const QList<quint32> &sceneIds);
    void newSceneRequested(const QString &folder);
    void duplicateRequested(const QList<quint32> &sceneIds);
    void deleteScenesRequested(const QList<quint32> &sceneIds);
    /** Stack mode: double-click, ⌥Return or Open on a layer: load it in
     *  the Workbench (↩ comes back). */
    void openRequested(quint32 functionId);
    /** Stack mode: the layers changed (added, removed, reordered). */
    void layersEdited();
    void editGroupLayoutRequested(quint32 groupId);
    /** Refine on the controller, from a scene row, group row or fixture row
     *  (Stack mode): the scene, and the group or fixture (invalid: none). */
    void refineRequested(quint32 sceneId, quint32 groupId, quint32 fixtureId);
    void revealPaletteRequested(quint32 paletteId);
    /** Edit Palette on a look row (Stack mode): in the Workbench's Look Editor. */
    void editPaletteRequested(quint32 paletteId);
    /** Chaser from selection: @a functionIds as its steps, in @a folder. */
    void chaserRequested(const QList<quint32> &functionIds, const QString &folder);
    /** Send to Show Tree… on a chaser row. */
    void sendToShowTreeRequested(quint32 chaserId);
    /** Navigator right-click, before it shows: the tab adds its own
     *  (New function ▸, Function Wizard…, Startup function…). */
    void extendMenu(class QMenu *menu);
    /** Delete folder on a folder row: what is filed in @a path moves up. */
    void removeFolderRequested(const QString &path);

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override;
    QStringList mimeTypes() const override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void startDrag(Qt::DropActions actions) override;
    void paintEvent(QPaintEvent *event) override;

public:
    /** The right-click menu for @p clicked (and the selection) into @p menu,
     *  laid out by the canon (ContextMenu) */
    void fillContextMenu(class QMenu *menu, QTreeWidgetItem *clicked);

private slots:
    void slotContextMenu(const QPoint &pos);
    void slotItemChanged(QTreeWidgetItem *item, int column);

private:
    QString key(const QTreeWidgetItem *item) const;
    void addSceneRows(QTreeWidgetItem *sceneItem, Scene *scene);
    void rebuildNavigator(QList<Scene *> &scenes);
    void rebuildStack();
    /** W3: a CueLayer of the stack and its attribute rows. */
    void addCueLayerRows(const WorkbenchStack::Layer &layer, int index);
    /** What dropping outline rows of scenes / functions does in Stack mode
     *  (layers added or reordered); @a layerAt: before that layer (-1 end). */
    QString stackDropPlan(const QMimeData *mime, const QPoint &pos, bool internal, int *layerAt) const;
    void decorateScene(QTreeWidgetItem *item, Scene *scene);
    QTreeWidgetItem *folderItem(const QString &path, QHash<QString, QTreeWidgetItem *> &folders);
    bool defaultExpanded(const QTreeWidgetItem *item) const;
    void applyFilter();
    void fitColumns();
    void saveExpansion();
    QString settingsKey() const;
    /** The look rows @a rows stand for in their scene's order, an effect
     *  row bringing its own (nested) looks. */
    QList<quint32> lookIdsOf(const QList<Row> &rows, quint32 sceneId) const;
    /** Rows (or their keys) to select once the next rebuild is done. */
    void selectKeys(const QStringList &keys);
    /** Edits done here: rebuild now, select @a keys, say which scenes. */
    void finishEdit(const QList<quint32> &sceneIds, const QStringList &keys = QStringList());

    Doc *m_doc;
    Mode m_mode = Navigator;
    WorkbenchStack *m_stack = nullptr;
    QTimer *m_rebuildTimer;
    bool m_building = false;
    bool m_hintOnly = false;    //!< only the empty-state sentence is shown
    bool m_dirty = true;
    QPointer<QWidget> m_beside;         //!< keepUpBeside()
    QString m_filter;
    QVariantMap m_expanded;      //!< row key -> open, as last left
    int m_badgeWidth = 0;
    bool m_fittingColumns = false;

    // W2
    void trackSelectionOrder();
    /** Cue layers dragged over @a pos: the layer they go onto or above (-1:
     *  the end). True: onto its row, so they merge. */
    bool layerDropAt(const QPoint &pos, const QMimeData *mime, bool copy, int *layer, QString *plan) const;
    /** Their mark: a row lit (they merge) or a line between two; null: none. */
    void setLayerMark(const QRect &rect);
    QRect m_layerMark;
    QString m_mergeRefused;          //!< why the merge under the pointer can't be made
    /** Scenes / functions dropped on a chaser row: its steps (W2). */
    QString chaserDropPlan(const QList<quint32> &functionIds, quint32 chaserId) const;
    QStringList m_selectionOrder;    //!< keys of selected rows, as picked
};

/** @} */

#endif
