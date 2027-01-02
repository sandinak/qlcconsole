/*
  Q Light Controller Plus
  fixturegroupsource.h

  Fork-owned drag-source tree of Fixture Groups and Fixtures, docked next
  to the Scene editor. It is a SOURCE only: items are dragged out onto the
  scene's drop zones (dynamic group targets / static fixture console).
  Creating/editing fixtures and groups stays in the Fixture Manager; this
  tree mirrors them and refreshes off the Doc's change signals.

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef FIXTUREGROUPSOURCE_H
#define FIXTUREGROUPSOURCE_H

#include <QTreeWidget>
#include <QHash>
#include <QTimer>
#include "rigmenus.h"

class QTreeWidgetItem;
class QMimeData;
class QMenu;
class Fixture;
class Doc;

/** @addtogroup ui_functions
 * @{
 */

class FixtureGroupSource final : public QTreeWidget
{
    Q_OBJECT

public:
    FixtureGroupSource(Doc *doc, QWidget *parent = nullptr);

    /** MIME type carrying a stream of fixture-group IDs (quint32). */
    static const char* fixtureGroupMimeType();

    /** MIME type carrying a stream of fixture IDs (quint32). */
    static const char* fixtureMimeType();

    /** The fixture groups a drop carries: dragged groups, then the member
     *  groups of any Show Tree group set dragged in (a scene holds groups,
     *  not sets -- board Q86). A set's own fixtures go to @p setFixtures,
     *  the sets' names to @p setNames. */
    static QList<quint32> droppedGroups(const QMimeData *mime, const Doc *doc,
                                        QList<quint32> *setFixtures = nullptr,
                                        QStringList *setNames = nullptr);
    /** True if the drop carries a Show Tree group set. */
    static bool hasGroupSets(const QMimeData *mime);

    /** Item-data roles / node kinds. */
    enum { IdRole = Qt::UserRole, KindRole = Qt::UserRole + 1,
           PathRole = Qt::UserRole + 2, /*!< folder path (string) */
           NameRole = Qt::UserRole + 3  /*!< plain group name (no count suffix) */ };
    enum NodeKind { CategoryNode = 0, GroupNode = 1, FixtureNode = 2, UniverseNode = 3 };

    /** Select @p rows and nothing else, opened and in view. */
    int selectRows(const QList<QTreeWidgetItem *> &rows);

    /** The right-click menu for the selection and @p at, the row under the
     *  cursor, into @p menu (ContextMenus::rig: the canon's menu) */
    void fillContextMenu(QMenu *menu, QTreeWidgetItem *at);

public slots:
    /** Rebuild the tree from the Doc's fixtures and groups. */
    void reload();

    /** Narrow the tree to rows whose name holds @p text (any case): a row
     *  stays when it or anything under it matches, the branches down to a
     *  match open, and a matching group or folder keeps everything in it.
     *  Empty shows everything. Kept across reload(). */
    void setFilterText(const QString &text);

signals:
    /** A group row was double-clicked (host may visualize/edit it). */
    void groupDoubleClicked(quint32 groupId);

protected:
    /** Provide group/fixture IDs for dragging onto scene drop zones. */
    QMimeData* mimeData(const QList<QTreeWidgetItem*> &items) const override
        { return buildMimeData(items); }
    QMimeData* mimeData(const QList<QTreeWidgetItem*> items) const
        { return buildMimeData(items); }
    /** Enter/Return/F2 on a selected group or universe row starts an inline rename. */
    void keyPressEvent(QKeyEvent *event) override;
private:
    QMimeData* buildMimeData(const QList<QTreeWidgetItem*> &items) const;

    /** Start an inline rename on a group or universe row: arm it editable
     *  (showing the plain name without the "(N fixtures)" suffix, for a
     *  group) and open the editor. Shared by Enter/F2 and the context menu. */
    void beginRename(QTreeWidgetItem *item);
    /** The GroupNode tree item for a group id, or nullptr. */
    QTreeWidgetItem *groupItemById(quint32 id) const;

private slots:
    /** A light or a group came, went or changed: reload(), once at the first
     *  and once at the end of many (999 lights added to the inventory rebuilt
     *  the tree 999 times, each with every light in it). */
    void showChanged();
    /** Commit an inline group or universe rename (fires on editor close). */
    void slotItemChanged(QTreeWidgetItem *item, int column);

    /** Accept group drops onto folders (re-file groups); ignore otherwise. */
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    /** Right-click: move a group into a folder, or create a new fixture group
     *  from the selected fixtures. */
    void slotContextMenu(const QPoint &pos);

    /** Emit groupDoubleClicked when a group row is double-clicked. */
    void slotItemDoubleClicked(QTreeWidgetItem *item, int column);

private:
    /** Get/create the folder item for a "/"-separated path (empty=root). */
    QTreeWidgetItem *folderItem(const QString &path);

    /** Append a draggable fixture leaf under parent. */
    void addFixtureLeaf(QTreeWidgetItem *parent, Fixture *f);

private:
    Doc *m_doc;
    GroupMembership m_groupsOf;     //!< the groups each fixture is in, as of the last reload()
    QHash<QString, QTreeWidgetItem*> m_folderMap; //!< rebuilt each reload()
    QTimer m_more;                  //!< running: the tree was rebuilt in this turn of the event loop
    bool m_moreToSay = false;       //!< and the show changed again since
    bool m_clearing = false;  //!< true while the Doc is clearing/tearing down
    QString m_filter;         //!< setFilterText(), re-applied after reload()
};

/** @} */

#endif
