/*
  Q Light Controller Plus
  monitorinventorypanel.h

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

#ifndef MONITORINVENTORYPANEL_H
#define MONITORINVENTORYPANEL_H

#include <QPointer>
#include <QSet>
#include <QTreeWidget>
#include <QWidget>

class QMimeData;
class QLineEdit;
class QLabel;
class Doc;
class MonitorGraphicsView;
class MonitorLayersPanel;

/** @addtogroup ui_mon DMX Monitor
 * @{
 */

/** The tree inside the panel. Drags out the ids of the fixtures under the
 *  selection as "application/x-qlc-fid" -- the format the plot and the
 *  Structure Studio already accept. Takes fixtures dropped on a fixture
 *  group's row, from here or from Plot layers. */
class InventoryTree : public QTreeWidget
{
    Q_OBJECT
public:
    explicit InventoryTree(QWidget *parent = NULL);

    /** Fixture ids under the current selection (a model node stands for all of its fixtures). */
    QList<quint32> selectedFixtureIds() const;

    /** The drag payload for @p ids: the application/x-qlc-fid list the plot
     *  accepts on drop. Caller owns the result. */
    static QMimeData *fixtureMime(const QList<quint32> &ids);

    /** A row's name is being typed in. */
    bool isEditing() const { return state() == QAbstractItemView::EditingState; }

    /** Drops on group rows are taken (Design only). */
    void setTakesDrops(bool on) { m_takesDrops = on; }

signals:
    /** Something was dropped on fixture group @p groupId's row (or a row
     *  under it); @p fromHere: dragged from this list. */
    void droppedOnGroup(quint32 groupId, bool fromHere);

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    // startDrag() rather than mimeData(): mimeData()'s signature differs between
    // Qt5 (list by value) and Qt6 (const reference), so overriding it forks the build.
    void startDrag(Qt::DropActions supportedActions) override;

private:
    /** The fixture group a drop at @p e lands on, or invalid. */
    quint32 groupUnder(QDropEvent *e) const;
    bool m_takesDrops = true;
};

/**
 * The Studio's Inventory panel, docked on the right of the plot: every fixture
 * staged in the show but not yet placed, grouped by model, ready to be dragged
 * onto the plot -- straight onto a truss, riser or tower if that is where it
 * belongs. The left-hand Layers panel is where placed things live; this is
 * where the unplaced ones wait.
 *
 * Under them, Fixture Groups: the ones whose lights are on more than one layer,
 * so on no layer of the Layers panel. Picking one picks its lights on the plot,
 * and its row does what a group's row does there.
 */
class MonitorInventoryPanel : public QWidget
{
    Q_OBJECT

public:
    MonitorInventoryPanel(Doc *doc, MonitorGraphicsView *view, QWidget *parent = NULL);

    /** Rebuild from the Doc: unpatched fixtures that are not on the plot yet. */
    void reload();

    /** Work beside Plot layers: list the fixture groups it has no row for, and
     *  answer its search with what is here. */
    void setLayersPanel(MonitorLayersPanel *layers);

    /** The right-click menu for @p item, built but not shown: a fixture
     *  group's, or a light's under it. Nothing for one that waits. */
    void buildContextMenu(class QMenu *menu, QTreeWidgetItem *item);

    /** Select the rows of the fixture groups @p ids, those listed here. */
    void selectGroups(const QList<quint32> &ids);

    /** Narrow the list to @p text, as typed in the filter. */
    void setFilter(const QString &text);

    /** The names listed here that @p text finds, whatever the filter. */
    QStringList matches(const QString &text) const;

    InventoryTree *tree() const { return m_tree; }

signals:
    /** "Add to inventory..." was pressed. */
    void addRequested();
    /** The panel's own close button. */
    void closeRequested();
    /** How many fixtures wait to be placed, after each reload. */
    void waitingChanged(int waiting);
    /** A fixture group's row was double-clicked: its head layout. */
    void editFixtureGroupRequested(quint32 fixtureGroupId);

private:
    /** reload() at the next idle moment, once for however many asked: filling
     *  the plot says so for each fixture. */
    void queueReload();
    /** A light came, went or changed: reload() now, or queued when it just was. */
    void showChanged();
    /** The fixture groups with a light on the plot and no row in Plot layers,
     *  by name. */
    QList<class FixtureGroup *> groupsAcrossLayers() const;
    /** @p fid is on neither the plot nor it as a drape: it waits. */
    bool isWaiting(const class Fixture *fx, const QSet<quint32> &onPlot) const;
    /** The Fixture Groups section, under the waiting fixtures. */
    void addGroups(const QString &needle, const QSet<QString> &open);
    void updateEditable();
    /** Say in Plot layers what its search finds here. */
    void answerSearch();
    void dropOnGroup(quint32 groupId, bool fromHere);

    Doc *m_doc;
    MonitorGraphicsView *m_view;
    InventoryTree *m_tree;
    QLineEdit *m_filter;
    QLabel *m_count;
    bool m_reloadQueued = false;
    bool m_justReloaded = false;    //!< showChanged(), in this turn of the event loop
    QPointer<MonitorLayersPanel> m_layers;
    QSet<quint32> m_layersListed;   ///< the groups Plot layers had when this was built
    bool m_reloadAfterEdit = false; ///< a reload held back while a name was typed
    bool m_reloading = false;       ///< rows are being rebuilt: not a selection or a rename
    bool m_pickedOnPlot = false;    ///< the selection here put something on the plot's
    bool m_picking = false;         ///< the plot is following this list
    bool m_editable = true;         ///< Design mode
};

/** @} */

#endif
