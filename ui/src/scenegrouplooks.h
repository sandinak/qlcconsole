/*
  Q Light Controller Plus
  scenegrouplooks.h

  Fork-owned widget: a Scene's LOOKS (palettes) and TARGETS (fixture
  groups = dynamic, individual fixtures = fixed). Add by dragging from the
  Programming tab's sources (or the scene editor); remove with the buttons.
  Embedded in the classic Scene Editor's General tab and in the Programming
  tab's canvas. Kept in its own file so the upstream sceneeditor.* diff
  stays a tiny hook (cherry-pick friendliness).

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef SCENEGROUPLOOKS_H
#define SCENEGROUPLOOKS_H

#include <QWidget>
#include <QList>
#include <QSet>
#include <QHash>
#include <QStringList>

#include "qlcpalette.h"

class QListWidget;
class QListWidgetItem;
class QTreeWidget;
class QTreeWidgetItem;
class QMenu;
class QPushButton;
class QComboBox;
class QLabel;
class Scene;
class Doc;
class Fixture;

/** @addtogroup ui_functions
 * @{
 */

/**
 * Two lists describing what a scene asserts:
 *   - Targets: fixture groups (dynamic — follow membership at run time)
 *     and/or individual fixtures (fixed membership). The scene's looks
 *     apply to every target.
 *   - Looks: QLCPalettes the scene asserts on its targets.
 *
 * Items are added by dropping palettes / groups / fixtures dragged from
 * the sources; routed by MIME type. Emits sceneModified() after any change
 * so a host (e.g. the Programming tab) can refresh a live preview.
 */
class SceneGroupLooks final : public QWidget
{
    Q_OBJECT

public:
    /** @param includeFixtureTargets  when true, individual fixtures are
     *  listed in (and accepted into) Targets. The classic scene editor
     *  leaves it false — it shows fixtures in its own tree — while the
     *  Programming tab sets it true. */
    SceneGroupLooks(Scene *scene, Doc *doc, QWidget *parent = nullptr,
                    bool includeFixtureTargets = false);
    ~SceneGroupLooks();

    /** Repopulate the lists from the scene's current targets/looks. */
    void reload();

    /** The wrapping timing row needs more height at the narrowest width
     *  than the layout's plain minimum says. */
    QSize minimumSizeHint() const override;

    /** Show or hide the Targets and Looks lists. The Programming tab's
     *  outline lists a scene's targets and looks itself, so its scene page
     *  keeps only the timing row (fades, transitions, speed). */
    void setListsVisible(bool visible);

    /************************************************************************
     * What a scene's targets lack, for anything that lists them (this
     * widget and the Programming tab's outline)
     ************************************************************************/
    /** The palette types the scene's looks cover (an effect covers what it
     *  drives; auto-open shutters cover Shutter). */
    static QSet<QLCPalette::PaletteType> coveredTypes(Doc *doc, Scene *scene);
    /** What @a fixture can do that no look covers: "color, pan/tilt"
     *  (empty: nothing). */
    static QStringList missingLooks(Fixture *fixture, const QSet<QLCPalette::PaletteType> &covered);
    /** Heads the scene's Aim looks point at a target they cannot reach:
     *  fixture id -> the names of those targets. */
    static QHash<quint32, QStringList> headsThatCannotReach(Doc *doc, Scene *scene);

    /************************************************************************
     * Scene edits shared with the outline
     ************************************************************************/
    /** Add group @a gid as a dynamic target, folding away a fixed target the
     *  scene's looks then fully cover (its baked values the looks cover go).
     *  False: already there / no such group. */
    static bool addGroupTarget(Doc *doc, Scene *scene, quint32 gid);
    /** Put @a pids (already in the scene, or added here) at @a at in the
     *  scene's look order; -1: as a base look, before the first effect. */
    static void placeLooks(Doc *doc, Scene *scene, const QList<quint32> &pids, int at);
    /** Nest @a pids under effect @a effectPid (right after it); an invalid
     *  effect makes them base looks. True if the order changed. */
    static bool nestLooks(Doc *doc, Scene *scene, const QList<quint32> &pids, quint32 effectPid);
    /** After looks were applied: strip baked values they now control, then
     *  ask (over @a parent) whether to clear baked channels no look covers. */
    static void reconcileAfterPaletteApply(Doc *doc, Scene *scene, QWidget *parent);

signals:
    /** Emitted after the scene's targets/looks were changed here. */
    void sceneModified();

    /** Emitted when the selected look changes (invalidId if none). */
    void lookSelected(quint32 paletteId);

    /** Emitted with the fixed-fixture targets currently selected (empty if
     *  none / only groups are selected). Multiple = edit them together. */
    void fixturesSelected(const QList<quint32> &fixtureIds);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    /** Place just-dropped looks where they were aimed -- and, failing that,
     *  as a BASE look rather than inside whatever effect happens to be
     *  last. Order decides nesting here, so appending is not neutral. */
    void placeDroppedLooks(const QList<quint32> &pids, const QPoint &dropPos);
    /** Catch the look-list's internal drag-drop drop so we can sync the palette
     *  order afterwards — QTreeWidget's internal move emits rowsRemoved/Inserted,
     *  not rowsMoved, so we can't rely on a model signal for this. */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /** The right-click menus: this scene's own on top, then the light's,
     *  group's or palette's own, as everywhere (ContextMenus). */
    void fillTargetMenu(QMenu *out);
    void fillLookMenu(QMenu *out, QTreeWidgetItem *clicked);
    /** Palettes @p pids go back to the step's fade in, out or both. */
    void resetLookFades(const QList<quint32> &pids, bool in, bool out);

private slots:
    /** Re-check what the Aim looks can reach after the rig or a target moved;
     *  coalesced, and rebuilds only if the answer changed. */
    void scheduleReachCheck();
    void slotRemoveTarget();
    void slotRemoveLook();
    void slotMoveLookUp();
    void slotMoveLookDown();
    /** Sync the scene's palette order from the list after an internal drag. */
    void slotLooksReordered();
    void slotLookSelectionChanged();
    void slotLookDoubleClicked(QTreeWidgetItem *item, int column);
    /** A look's In/Out fade cell was edited: push it to the scene. */
    void slotLookFadeEdited(QTreeWidgetItem *item, int column);
    /** Right-click a look (fillLookMenu()). */
    void slotLookContextMenu(const QPoint &pos);
    void slotTargetSelectionChanged();
    void slotTargetContextMenu(const QPoint &pos);
    /** The Scope combo changed: push the choice to the scene. */
    void slotScopeChanged(int index);

private:
    QString lookLabel(quint32 paletteId) const;

    /** Move the selected look(s) by @a delta rows (-1 = up, +1 = down) and
     *  push the new precedence order down to the scene. Mirrors the
     *  Collection/Chaser editor move idiom. */
    void moveSelectedLooks(int delta);

    /** Read the current list order and apply it as the scene's palette
     *  precedence (used by both the buttons and internal drag-drop). */
    void applyLookOrderFromList();

    /** Re-home look palettes @p pids in the ordered list: nest them right after
     *  @p effectPid (feed that effect), or — when @p effectPid is invalid — place
     *  them before the first effect (a static fixture base). Rebuilds the tree. */
    void moveLooksToTarget(const QList<quint32> &pids, quint32 effectPid);

    /** After applying look(s): strip baked values the applied palettes now
     *  control (palette paramount), then offer to clear any remaining baked
     *  channels no applied look covers. */
    void reconcileAfterPaletteApply();

private:
    QHash<quint32, QStringList> headsThatCannotReach() const;
    /** The lists' widgets, hidden by setListsVisible(false). */
    QList<QWidget *> m_listWidgets;
    bool m_listsVisible = true;

    Scene *m_scene;
    Doc *m_doc;
    bool m_includeFixtureTargets;
    QHash<quint32, QStringList> m_cannotReach;   //!< as shown by the last reload()
    bool m_reachCheckPending = false;
    bool m_nameReloadPending = false;   ///< a fixed target was renamed

    QLabel *m_targetsLabel;     //!< "Targets (N fixtures)"
    QLabel *m_unpatchedNote;    //!< some targets are in the inventory: no DMX
    QComboBox *m_scopeCombo;    //!< declared look scope — see Scene::LookScope
    QTreeWidget *m_targetList;  //!< groups + fixtures grouped by type
    QTreeWidget *m_lookList;
    /** Under the list: what in the stack won't do what it seems. */
    class QLabel *m_stackNotes = nullptr;
    /** Mark the looks LookStackCheck has something to say about. */
    void markStackIssues();    //!< Look | In | Out (In/Out editable per look)
    QPushButton *m_removeTargetButton;
    QPushButton *m_removeLookButton;
    QPushButton *m_moveLookUpButton;
    QPushButton *m_moveLookDownButton;
};

/** @} */

#endif
