/*
  Q Light Controller Plus
  showtreeview.h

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

#ifndef SHOWTREEVIEW_H
#define SHOWTREEVIEW_H

#include <functional>
#include <QPointer>
#include <QColor>
#include <QWidget>

#include "contextmenus.h"
#include <QPair>
#include <QList>
#include <QSet>
#include <QRect>
#include <QVariant>

#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "showtreecommand.h"
#include "qlcpalette.h"
#include "effectscript.h"
#include "effectrows.h"
#include "lineplanview.h"

class QMessageBox;
class QStackedWidget;
class QScrollArea;
class QKeyEvent;
class QListWidget;
class ShowTreeCommand;
class QBoxLayout;
class QHBoxLayout;
class QSplitter;
class ShowNotesPane;
class BoardCueEdit;
class ShowNotesList;
class QMimeData;
class QSpinBox;
class QDoubleSpinBox;
class QTreeWidgetItem;
class QFontMetrics;
class LookEditor;
class CallingScriptView;
class QTreeWidget;
class QPushButton;
class QToolButton;
class QGridLayout;
class NoteEdit;
class QComboBox;
class QLineEdit;
class QMimeData;
class QTimer;
class QCheckBox;
class QFormLayout;
class SeveralCuesPage;
class QTextBrowser;
class QLabel;
class QFrame;
class QMenu;
namespace AttributeSections { class Bands; }
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Show Tree tab (docs/design/SHOW_TREE_DESIGN.md §6): the tree of productions, cue
 * lists, cues and layers on the left; the selected cue or layer in the
 * middle (a layer as one row per attribute, inherited values greyed with
 * where they come from); the Library on the right (Recent, Pinned, All),
 * everything in it draggable onto a cue or a layer.
 *
 * Every edit goes through the engine's ShowTreeController (one undo step
 * each, then a bake); this view only shows the tree and turns clicks and
 * drops into those calls.
 */
class ShowTreeView final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(ShowTreeView)
    friend class TreeCueStack;
    friend class ShowTreeView_Test;
    friend class TryBar_Test;

public:
    ShowTreeView(QWidget *parent, Doc *doc);
    ~ShowTreeView();

    enum NodeKind
    {
        NoNode = 0,
        ProductionNode,
        ListNode,
        CueNode,
        LayerNode,          //!< a cue's own layer
        TrackedLayerNode,   //!< carried into the cue (tracked, included, base)
        LookFolderNode,     //!< a folder of a Looks section (R3): IdRole its list, FolderRole its path
        SectionNode,        //!< a song section of a list (Q190): IdRole its list, SectionRole which
        MoveNode,           //!< a target a cue moves, or a move tracked into it: CueRole the cue,
                            //!< TargetRole the target's id, OwnMoveRole which (showtreetargetmoves.cpp)
        HitsNode            //!< the hits living at a place (Q154): IdRole its production's Hits section,
                            //!< ScopeRole the HitScope, PlaceRole the cue / list / production
    };

    /** Item roles in the tree and the Library. */
    enum
    {
        KindRole = Qt::UserRole,
        IdRole = Qt::UserRole + 1,
        CueRole = Qt::UserRole + 2,     //!< a layer row's cue
        TargetRole = Qt::UserRole + 3,  //!< a tracked layer's target signature
        PathRole = Qt::UserRole + 4,    //!< a Library folder's path ("Groups/Movers/Front")
        FolderRole = Qt::UserRole + 5,  //!< a look folder's / palette folder's own path ("Hits")
        SectionRole = Qt::UserRole + 6, //!< a section row's key ("1"), or "#<cue>" for a hand-made one
        ScopeRole = Qt::UserRole + 7,   //!< a Hits row's HitScope (int)
        PlaceRole = Qt::UserRole + 8,   //!< a Hits row's cue, list or production
        /** The flags column's badges drawn in the warning colour ("needs
         *  work", "⚠ cyc"); every other badge -- Mix, Track... -- keeps the
         *  row's own colour (flagPieces()). */
        WarnPiecesRole = Qt::UserRole + 44,
        /** The badges that are an answered warning ("cyc ✓": meant), drawn
         *  green (meantColour()). */
        MeantPiecesRole = Qt::UserRole + 45,
        /** The flags column's badges lit (drawn in litColour()): "follow spot"
         *  while its follow spot is following. */
        LitPiecesRole = Qt::UserRole + 46,
        /** A cue's or layer's follow-spot effect looks (palette ids). */
        FollowPalettesRole = Qt::UserRole + 47,
        /** Q212: the notes mark in the flags column ("✎", "✎ 2" open),
         *  drawn before the badges (flagPieces()); NoteOpenRole: it is for
         *  open notes (the warning colour), else done ones only. */
        NoteMarkRole = Qt::UserRole + 50,
        NoteOpenRole = Qt::UserRole + 51,
        /** Search this tree: a row that matches is 1 (bold, underlined), the
         *  one Enter would open 2 (and a fill); 0 none (treeSearchField()). */
        SearchMarkRole = Qt::UserRole + 52,
        /** A layer's own row: what it holds (groups, fixtures, looks) -- the
         *  text the search matches besides its name. */
        SearchHoldsRole = Qt::UserRole + 53,
        /** A cue's or layer's looks at a glance (A, the Looks column): a
         *  QVariantList of chips, each a QVariantMap -- "kind" (colour,
         *  level, position, more), "colour" (a swatch's), "text", "key"
         *  (the look's key) and "tracked" (carried in: grey, italic). */
        LooksRole = Qt::UserRole + 54,
        /** The row spans its columns (a song section): set on a row built
         *  off the view, made so in it (patchRows()). */
        SpannedRole = Qt::UserRole + 55,
        /** The flags column's badge of a cue or layer that fires a hazard
         *  ("H Spotter 1 + Spotter 2"): drawn as the hazard's red H and
         *  the spotters it needs (hazardBadge()). */
        HazardPieceRole = Qt::UserRole + 56,
        /** A MoveNode row: this cue's own move, not one that tracks in. */
        OwnMoveRole = Qt::UserRole + 57
    };

    /** The colour of a lit badge ("follow spot" while it follows). */
    static QColor litColour();

    /** The warning colour of a badge in the flags column. */
    static QColor warningColour();
    /** The colour of a badge for a warning marked meant: green, lighter
     *  on a dark @a background. */
    static QColor meantColour(const QColor &background);
    /** How a row's flags text is drawn: each ", "-separated badge with its
     *  colour -- warningColour() for one in WarnPiecesRole, the row's own
     *  foreground for the rest. @a background is what the badge is drawn on,
     *  which decides how light the meant green is (default @a normal). */
    static QList<QPair<QString, QColor>> flagPieces(const QModelIndex &index, const QColor &normal,
                                                    const QColor &background = QColor());

    /** The tree's columns (Q104): the name; what a list, a production or a
     *  carried layer says (InfoCol); then a column each for what a cue sets,
     *  tracks and releases (a count on a cue, a dot on a layer), its mode and
     *  its times, and the occasional flags as words. */
    enum TreeColumn
    {
        NameCol = 0, InfoCol, SetsCol, TracksCol, ReleasesCol, ModeCol,
        FlagsCol,
        /** What the cue looks like (A, docs/design/CUE_AT_A_GLANCE.md):
         *  swatches, a level chip and a position chip, shown after InfoCol.
         *  After the flags in the model, so they keep their numbers. */
        LooksCol,
        /** A cue's fade in, a hit's hold and the fade out, in seconds, shown
         *  between ModeCol and FlagsCol. Last in the model: the hidden
         *  columns are remembered by number. */
        FadeInCol, HoldCol, FadeOutCol,
        TreeColumnCount
    };

    /** Library item kinds. */
    enum LibraryKind { LibSection = 100, LibFolder, LibGroup, LibFixture, LibPalette, LibFunction, LibSet, LibTarget,
                       LibReusable, LibPaletteFolder, LibBlocking, LibStage };

    /** The id a Library row puts in Target::sets: a set's own, or a Stage
     *  Group's (ShowTreeController::pickStageGroup()); invalid for others. */
    quint32 setOfRow(const QTreeWidgetItem *item) const;

    QTreeWidget *tree() const { return m_tree; }

    /************************************************************************
     * Cue at a glance (A) and the value popover (B)
     ************************************************************************/
    /** The cues playing now, in any list (the green bar and ▶ on their
     *  rows): looked at four times a second while the tree shows. */
    /** C: where a picked cue previews in Design. On stage (the default):
     *  it plays on the rig. Screens only: it shows in the rig views (Blind)
     *  and the stage keeps what it had -- Operate's blind editing, in
     *  Design. Kept for the session. */
    bool previewScreensOnly() const { return m_screensOnly; }
    void setPreviewScreensOnly(bool on);
    /** Settings ▸ Editing ▸ "Preview in Design": "stage" (default: On
     *  stage), "screens" (Screens only) or "auto" (Screens only while a
     *  list runs for real, On stage when none does; a click on the bar
     *  holds until the next start or stop). */
    static QString previewWhereKey();
    static QString previewWhereSetting();
    /** Store @a where and apply it to the open Show Tree now. */
    static void setPreviewWhereSetting(const QString &where);
    /** Apply the setting (on open, after Settings, and as lists start
     *  and stop when it is "auto"). */
    void applyPreviewWhere(bool force);
    /** C: what the bars say (the tests). */
    QWidget *contextBar(const QString &prefix) const;

    /** S: the stage under the cue page at Student level (null until the
     *  level first asks for it). */
    class StagePane *stagePane() const { return m_stagePane; }
    void syncStagePane();

    bool isLiveCue(quint32 cueId) const { return m_liveCues.contains(cueId); }
    QSet<quint32> liveCues() const { return m_liveCues; }
    /** Look again now (the tests; the timer otherwise). On a new live cue
     *  the tree scrolls to it -- never selecting it -- unless the tree was
     *  touched in the last kRevealQuietMs. */
    void refreshLiveCues();
    /** The live rows alone: the cues that run, and the hits that are on. */
    void markLiveRows();
    /** The tree was clicked, scrolled or keyed: auto-reveal waits. */
    void noteTreeTouched();
    static constexpr int kRevealQuietMs = 10000;
    /** The Looks column's chips of @a item, laid out in @a rect: where each
     *  is drawn (the delegate) and what a click there opens. Chips that
     *  don't fit fold away -- the position first, then the level, the
     *  swatches last. */
    static QList<QPair<QRect, QVariantMap>> layoutLookChips(const QRect &rect, const QVariantList &chips,
                                                           const QFontMetrics &fm);
    /** B: the value popover for @a key of the layer row @a item (an own
     *  layer or one carried in), in the docked picker strip: the value now
     *  and whether it is shared, Cooler / Warmer / Paler / Deeper (Colour)
     *  or -5% / +5% (Dimmer), and where it applies -- This cue (default),
     *  From here on (tracks to …), Everywhere (the shared palette; never
     *  remembered). Apply is one undo step. False: nothing to edit there. */
    bool openValuePopover(QTreeWidgetItem *item, const QString &key);
    enum ValueScope { ScopeThisCue = 0, ScopeFromHere, ScopeEverywhere };
    /** The open popover's pending value, its scope choice and nudges (the
     *  tests drive these as the buttons do). */
    QColor popoverColour() const { return m_popColour; }
    int popoverLevel() const { return m_popLevel; }
    void nudgePopover(const QString &how, bool fine = false);
    void setPopoverScope(int scope);
    int popoverScope() const { return m_popScope; }
    /** The words beside each scope ("tracks to 1.0.15", "6 cues · 2 hits"),
     *  and whether Everywhere is offered (a shared palette). */
    QString popoverScopeText(int scope) const;
    bool popoverOffersEverywhere() const { return m_popShared != QLCPalette::invalidId(); }
    /** The level buttons of a Production / Show row: fold everything under
     *  @a item to its songs / sections, or (@a openAll) open it all. The
     *  selected row stays in view. */
    void foldLevel(QTreeWidgetItem *item, bool openAll);
    /** ⊞ ⊟ over the tree: foldLevel() on every production */
    void foldAll(bool openAll);
    /** Where a level button sits (0 fold to songs, 1 open all) in the tree's
     *  viewport; empty on any row but a Production / Show. */
    QRect levelButtonRect(QTreeWidgetItem *item, int which) const;
    QTreeWidget *library() const { return m_library; }
    /** The programmer's tools under the header (Build has the same). */
    class ProgrammerStrip *programmerStrip() const { return m_programmerStrip; }

    /** Select the tree row of node @a id (a layer: in cue @a cueId). */
    bool selectNode(quint32 id, quint32 cueId = ShowTree::invalidId());
    /** A key pressed on the plot or in the Rig Overview, with lights picked
     *  there: a letter goes in the command line, which takes the keyboard, as
     *  from the tree. True: taken. Never in Operate, where it may be a hit's
     *  key, in Focus Mode, or while another tab is in front. */
    bool takeLetter(QKeyEvent *ev);
    /** @a ev, pressed with @a from (the plot, a rig view) in focus, will be the
     *  line's by takeLetter(), so not a hit's key (KeyTriggers asks). */
    bool wantsLetterOf(QWidget *from, QKeyEvent *ev) const;
    /** Select palette @a paletteId in the Library (the unsaved-changes list's jump). */
    void showPalette(quint32 paletteId) { openLibrary(); selectLibraryPalette(paletteId); }
    NodeKind currentKind() const;
    quint32 currentId() const;
    quint32 currentCueId() const;
    /** Open the current production's calling script (a window of its own; 0.5). */
    CallingScriptView *showCallingScript();

    /** Backwash (Show Review PWR-12, showtreebackwash.cpp): mark every cue
     *  that puts light on the cyc nobody meant -- "⚠ cyc" in its flags, the
     *  fixtures in the tooltip -- from Show Review's last result. */
    void applyBackwashMarks();
    /** The flags column's word for a follow spot. */
    static QString followSpotBadge() { return tr("follow spot"); }
    /** Light the "follow spot" badge of the cue (and layer) whose follow spot is
     *  following now; warn on one with no stick to move it. */
    void refreshFollowBadges();
    /** What the hazard badges say, as one text: every hazard, its name and
     *  its spotters' names. The rows are built again when it changes. */
    QString hazardKey() const;
    /** A spotter given, renamed or a fixture become a hazard: the badges
     *  follow (an arm or a hold changes nothing on a row). */
    void refreshHazardBadges();
    /** The badge of a row that fires @p hazards ("H Spotter 1 + Spotter 2",
     *  "H no spotter"), and its tooltip; empty for none. */
    QString hazardBadge(const QList<quint32> &hazards, QString *tip = nullptr) const;
    /** The open PWR-12 finding cue @a cueId is marked for: its key, or
     *  empty when it has none. */
    QString backwashFindingKey(quint32 cueId) const;
    /** Open Show Review on that finding (a click on the mark). */
    bool openBackwashFinding(quint32 cueId);
    /** A right-click on a cue's warning mark (its flags): the mark's
     *  answers (ShowReviewMarker). False when @a pos is not on a mark. */
    bool backwashMarkMenu(const QPoint &pos);
    /** The warning menu while it is open (tests). */
    QMenu *lastWarningMenu() const { return m_lastWarningMenu; }

    /** Q212 (showtreenotemarks.cpp): the notes pane beside the tree, which
     *  follows the selection; the marks on rows with notes; All notes…. */
    ShowNotesPane *notesPane() const { return m_notesPane; }
    void applyNoteMarks();
    ShowNotesList *showAllNotes();
private:
    /** The marks of the rows under @a root, a tree being built off the
     *  view (buildTree()); the view's own rows when null. */
    void applyBackwashMarksIn(QTreeWidgetItem *root);
    void refreshFollowBadgesIn(QTreeWidgetItem *root);
    void applyNoteMarksIn(QTreeWidgetItem *root);
    /** Every row under @a root (the view's own when null), each before
     *  the rows under it. A QTreeWidgetItemIterator needs a view. */
    QList<QTreeWidgetItem *> treeRows(QTreeWidgetItem *root) const;
    /** Make @a old's rows what @a fresh's are (fresh is emptied): a row
     *  found again by what it is keeps its place, its open state and its
     *  selection and takes the new row's text and data, repainted only
     *  when they changed; new rows go in, rows gone come out. */
    void patchRows(QTreeWidgetItem *old, QTreeWidgetItem *fresh);
    /** The rows on screen while patchRows() runs. */
    QSet<QTreeWidgetItem *> m_onScreen;

    QMenu *m_lastWarningMenu = nullptr;
    void setupBackwashMarks();
    void setupNotes(QSplitter *pageSplit);
    void syncNotesPane(bool fromLibrary);
    ShowNotesPane *m_notesPane = nullptr;
    ShowNotesList *m_notesList = nullptr;
    void backwashLayerMenu(QMenu *menu, quint32 cueId, quint32 layerId);
public:

    /************************************************************************
     * What the mouse does (drops, pickers) -- public for the tests
     ************************************************************************/
public:
    /** The Library's right-click menu for @p item (and the selection) into
     *  @p menu: the canon's layout (ContextMenu) */
    void fillLibraryMenu(QMenu *menu, QTreeWidgetItem *item);
    /** The tree's right-click into @p menu (the canon: this place's + Cue,
     *  + Hit, ... on top, then the node's own menu) */
    void fillTreeMenu(QMenu *menu, QTreeWidgetItem *item);
    /** What a place does its own way in a layer's menu; an empty hook
     *  leaves its item out */
    struct LayerMenuPlace
    {
        std::function<void()> open;         ///< Open in Workbench
        std::function<void()> cut, copy, paste;
        std::function<void()> duplicate;    ///< the layer's cue (one layer on a group in a cue)
        std::function<void()> remove;       ///< Delete Layer
        /** How many layers are selected (cut, copy and delete act on all of
         *  them): above 1, the one-layer items are left out and
         *  the labels say how many. */
        int count = 1;
        /** Several carried-in (grey) rows selected, (cue, target): Release
         *  After This Cue and Untrack From This Cue act on all of them. */
        QList<QPair<quint32, ShowTree::Target>> carried;
        /** Own layers selected, (cue, layer): with @a carried they are a
         *  mixed selection when both are there. Cut, copy and delete act on
         *  these only. */
        QList<QPair<quint32, quint32>> ownRefs;
    };
    /** A layer's own menu (the canon's kind block), the same in the tree and
     *  on the Workbench's layer row; @p layerId invalid: carried in, @p
     *  tracked its target */
    int otherUsesOfReusableCues(const QList<quint32> &cueIds) const;
    void fillLayerMenu(ContextMenu &menu, quint32 cueId, quint32 layerId, const ShowTree::Target &tracked,
                       const LayerMenuPlace &place);
    /** The Show Tree's hooks for the canon's palette menu (ContextMenus::palette) */
    ContextMenus::PalettePlace paletteMenuPlace();
    /** A cue's one-off value made a named palette (asks the name) */
    void makePaletteReusable(quint32 paletteId);

    /** Groups / fixtures / group sets dropped on a cue: one layer on all
     *  of them, or (@a separate, ⌥ held) one layer per group -- a set's
     *  members each a layer of their own -- and one on the fixtures. */
    bool dropTargets(quint32 cueId, const QList<quint32> &groups, const QList<quint32> &fixtures,
                     bool separate = false, const QList<quint32> &sets = QList<quint32>());
    /** Groups / fixtures / sets dropped on a layer: added to its target. */
    bool dropTargetsOnLayer(quint32 cueId, quint32 layerId, const QList<quint32> &groups,
                            const QList<quint32> &fixtures, const QList<quint32> &sets = QList<quint32>());
    /** Groups / fixtures / sets dropped on a layer with ⇧ held: a child
     *  layer on them (§3.5) -- or, @a separate (⌥⇧), one child each. Each
     *  must be part of the layer's fixtures; refused (@a why) if not. */
    bool dropChildLayers(quint32 cueId, quint32 parentId, const QList<quint32> &groups,
                         const QList<quint32> &fixtures, const QList<quint32> &sets = QList<quint32>(),
                         bool separate = false, QString *why = nullptr);
    /** New Fixture Group: of what is selected in the Library (a Stage
     *  Group's lights, an old set's members). Returns the first made;
     *  invalid when nothing is selected or it was cancelled. */
    quint32 createGroupFromLibrary();
    /** Turn an old set into a fixture group of the same name in every cue
     *  that uses it, asking first where an effect or a fan will look
     *  different. False when it wasn't done. */
    bool convertSet(quint32 setId);
    /** Everything layer @a layerId lights as one fixture group, which the
     *  layer then uses: one that has exactly those lights if there is one,
     *  else a new one. False when it wasn't done. */
    bool collapseLayer(quint32 cueId, quint32 layerId);
    /** Whether an effect or a fan on @a target changes when its lights are
     *  in @a grp instead: a sentence naming the cues, empty when none. */
    QString orderChange(const ShowTree::Target &target, const QList<quint32> &newOrder) const;
    /** Move to folder: file the groups selected in the Library in group
     *  folder @a path ("" = none) -- reloaded with them still selected.
     *  Returns how many moved. */
    int moveLibraryGroupsToFolder(const QString &path);
    /** MIME type of group sets dragged from the Library (a stream of ids). */
    static const char *setMimeType();
    /** MIME type of stage targets (points, areas, lines) dragged from the
     *  Library: dropped, a Position "Aim at" that target (§3B). */
    static const char *targetMimeType();
    /** MIME type of reusable layers and cues dragged from the Library (a
     *  stream of ids): dropped on a cue, a use of each -- a layer in it, a
     *  cue after it (P4). */
    static const char *reusableMimeType();
    /** Reusables dropped on cue @a cueId: each reusable layer a use in it,
     *  each reusable cue a new cue (a use) after it. One undo step. */
    bool dropReusables(quint32 cueId, const QList<quint32> &reusableIds);
    /** MIME type of blocking sets dragged from the Library (a stream of
     *  ids; 0 is Default): dropped on a cue, the cue's blocking. */
    static const char *blockingMimeType();
    /** Blocking set @a set dropped on cue @a cueId: that cue (or, when it
     *  is one of the selected cues, every selected cue) uses it from there
     *  on, as the cue page's Blocking does. One undo step. */
    bool dropBlocking(quint32 cueId, quint32 set);
    /** The selected cues a drop of Formation @a palettes on @a cueId sets;
     *  empty for a drop that isn't on one of several selected cues. */
    QList<quint32> formationCues(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                                 const QList<quint32> &palettes) const;

    /************************************************************************
     * Reusable layers and cues; Detach a list; Convert to tracking (P4)
     ************************************************************************/
public:
    /** Who uses reusable @a id, as text: each cue ("Full Show 0.0.3
     *  Announcer"), and the VC widgets whose function is one of its uses'
     *  cue or layer ("VC button “Walk-in”"). */
    QStringList reusableUsedBy(quint32 id) const;
    /** The Library's Reusable items, as text ("⟲ BackStage — layer, used
     *  in 2"). */
    QStringList reusableItems() const;
    /** Delete a reusable: when it is used, asks first (its uses become
     *  plain copies). */
    bool deleteReusable(quint32 id);
    /** Convert to tracking… for list @a listId: shows what would change
     *  (the plan) and asks; one undo step. False: cancelled or nothing to
     *  do (the reason in the hint line). */
    bool convertListToTracking(quint32 listId);
    /** Tidy Repeats… for list @a listId (F4): how many values only set
     *  again what tracks in ("= tracked"), the plan, then one undo step that
     *  takes them out -- nothing plays differently. False: cancelled or
     *  nothing to do (the reason in the hint line). */
    bool tidyListRepeats(quint32 listId);
    /** Detach to plain chaser: asks, then the list leaves the tree and its
     *  chaser is the show's own. */
    bool detachListToChaser(quint32 listId);
    /** In place of the confirmation dialogs (tests): @a title, @a text,
     *  @a details; return false to cancel. */
    typedef std::function<bool(const QString &title, const QString &text, const QString &details)> Confirm;
    void setConfirm(const Confirm &confirm) { m_confirm = confirm; }
    /** The reuse line on the cue / layer page, as text (tests). */
    QString reuseLineText() const;

    /** W0: the function a layer row plays as it is (an opaque layer: a raw
     *  scene, EFX, RGB Matrix, Collection or chaser) -- a layer of a cue,
     *  or one carried into it. Function::invalidId() for anything else. */
    quint32 openableFunction(QTreeWidgetItem *item) const;
    /** W0: open function @a functionId in its own editor, in the
     *  Workbench: the one docked here (↩ comes back), else Build's (the
     *  Functions window is hidden). Open on an opaque layer, its
     *  double-click and its page. What is changed there is what the cue
     *  plays. */
    bool openFunction(quint32 functionId);
    /** In place of opening it in Build when nothing is docked (tests). */
    typedef std::function<bool(quint32 functionId)> FunctionOpener;
    void setFunctionOpener(const FunctionOpener &opener) { m_functionOpener = opener; }
    /** A cue list's Rehearse… (REHEARSAL_MODE.md A): the App hands the
     *  list to the Run tab, which rehearses it on its own clock. */
    typedef std::function<bool(quint32 listId)> ListRehearser;
    static void setListRehearser(const ListRehearser &rehearser);
    /** Where else @a functionId plays, besides cue @a cueId: "cue 0.0.3
     *  Announcer", "collection 0.0.4-SHOUT" (W0, the "also in" line). */
    QStringList alsoIn(quint32 functionId, quint32 cueId) const;
    /** In place of exec() for the import sheet (tests): look at it, tick or
     *  untick, press a button. */
    typedef std::function<void(class ImportSheet *sheet)> SheetRunner;
    void setSheetRunner(const SheetRunner &runner) { m_sheetRunner = runner; }
    /** W0: what fires chaser @a chaserId now (VC buttons, VC Cue Lists and
     *  sliders, the main cue list, its cue-list number) fires list
     *  @a listId's chaser instead, in the last undo step (the import's).
     *  How many were moved. */
    int repointToList(quint32 chaserId, quint32 listId);

    /** W5: the show converter (Import chaser… ▸ Convert an old show…, and
     *  the open banner's Convert…). */
    void openConverter();
    /** In place of exec() for the converter (tests). */
    typedef std::function<void(class ShowConverter *converter)> ConverterRunner;
    void setConverterRunner(const ConverterRunner &runner) { m_converterRunner = runner; }
    /** W5: Import in place -- the list takes over from chaser @a chaserId:
     *  the originals filed under Imported/…, what fires the chaser (VC,
     *  timelines, show control) fires the list; one undo step. What
     *  happened, a line each. */
    QStringList importInPlace(quint32 chaserId);
    /** Upgrade this show… (File menu, the Show Tree's header and banner,
     *  the Run tab's empty state, Build's Send to Show Tree…: the one door,
     *  Q76): the converter over every chaser and collection, with Capture
     *  into palettes for raw scenes and Restore original; applied as one
     *  undo step. With @a onlyChaser, only that chaser is ticked and nothing
     *  is captured. The lists it made. */
    QList<quint32> openUpgrade(quint32 onlyChaser = 0xFFFFFFFF);
    /** What Upgrade does: convert @a chasers (in place or beside), then
     *  capture @a scenes into palettes, all one undo step ("Upgrade this
     *  show"). What happened, a line each. */
    QStringList upgradeShow(const QList<quint32> &chasers, bool inPlace, const QList<quint32> &scenes);
    /** Import beside the chaser (the converter's other way): a line. */
    QStringList importBeside(quint32 chaserId);
    /** Send to Show Tree… (Build, on a chaser): Upgrade This Show… with
     *  just @a chaserId ticked (Q76); made, the Show Tree comes forward
     *  with the new list selected. False: not sent
     *  (ShowTreeController::whyNotSend), or nothing was upgraded. */
    bool sendToShowTree(quint32 chaserId, QWidget *parent = nullptr);
    /** Build's Record as a Cue: a new cue that plays function @a functionId
     *  itself (a ▣ layer: an edit of it shows in the cue), named after it,
     *  after the selected cue -- none selected, at the end of the current
     *  production's main list; no list, the first one is made as New (here)
     *  makes it. One undo step. The tree comes forward with it selected:
     *  Design previews it as any cue selected, except over a list that
     *  runs; in Operate what plays goes on. The cue (invalid: none made). */
    quint32 recordAsCue(quint32 functionId);
    /** Shows @a cueId, just made, with nothing on stage changed by it: a
     *  docked Workbench that is live, or docked while a cue list runs (in
     *  Design or Operate), stays on what it has. False when the tree's selection stays there too. */
    bool showMadeCue(quint32 cueId);
    /** W5: Restore original for list @a listId: asks, then the list leaves
     *  the tree, the originals go back to their folders and what fires the
     *  list fires the chaser again; one undo step. */
    bool restoreOriginal(quint32 listId);
    /** W5: Capture into palettes for raw scene @a sceneId (a ▣ row): shows
     *  the plan, asks; one undo step. */
    bool captureIntoPalettes(quint32 sceneId);
    /** W5: the banner an old show opens with ("This show uses chasers…
     *  Convert…"): shown while the show has chasers that look like cue
     *  lists and no Show Tree, until dismissed (for this show). */
    QWidget *bridgeBanner() const;
    void updateBridgeBanner();

    /** Functions dropped on a cue: opaque function layers. */
    bool dropFunctions(quint32 cueId, const QList<quint32> &functions);
    /** Palettes dropped on a layer (or, with no layer, on the cue's looks;
     *  with no layer but a @a target, on a layer only carried into the cue,
     *  which then becomes the cue's own). */
    bool dropPalettes(quint32 cueId, quint32 layerId, const QList<quint32> &palettes,
                      const ShowTree::Target &target = ShowTree::Target());
    /** Groups / fixtures dropped on a layer only carried into the cue
     *  (tracked, included, base): it becomes the cue's own with them added,
     *  keeping what it carried -- one undo step. */
    bool dropTargetsOnTracked(quint32 cueId, const ShowTree::Target &target, const QList<quint32> &groups,
                              const QList<quint32> &fixtures, const QList<quint32> &sets = QList<quint32>());
    /** What a drop of @a mime on (@a cueId, @a layerId) would do, before it
     *  is let go of: "Blue → cue look: reaches 2 of 3 layers". With no layer
     *  but a @a target: onto a layer carried into the cue. */
    QString dropHint(quint32 cueId, quint32 layerId, const QMimeData *mime,
                     bool separate = false, const ShowTree::Target &target = ShowTree::Target(),
                     bool child = false) const;
    /** A drop below the tree's last row, on the selected cue: "New layer
     *  in 1.0.3 Out: Towers" (else what dropHint() says for the cue). */
    QString dropHintBelow(quint32 cueId, const QMimeData *mime, bool separate = false) const;
    /** Return or double-click in the Library: what is selected there acts on
     *  the tree's selection, as a drop on it would -- on a cue: a new layer
     *  (several: one; @a separate, ⌥: one each), a palette a cue look; on a
     *  layer: added to it, a palette its look; functions a function layer.
     *  One undo step. False: nothing to do. */
    bool applyLibrarySelection(bool separate = false);
    /** What Return in the Library would do now (the hint line says it). */
    QString libraryReturnHint(bool separate = false) const;
    /** ⌘F, or / in the tree: to the Library's filter. */
    void focusLibraryFilter();

    /** Search this tree: the field above it (stTreeSearch). Typing narrows
     *  the tree to the rows that match (cue number and name, productions,
     *  cue lists, layer names and what the layers hold) and the rows above
     *  them; Up / Down move through the matches, Return selects the one
     *  marked, Esc puts the tree back. Reads the show only: it never
     *  changes it, the undo stack or the output. */
    QLineEdit *treeSearchField() const { return m_treeSearch; }
    void focusTreeSearch();
    /** Sets the text and filters at once (typing waits a moment first). */
    void setTreeSearch(const QString &text);
    bool treeSearching() const { return m_searching; }
    /** The matching rows, top to bottom, and the marked one's index. */
    QList<QTreeWidgetItem *> treeSearchMatches() const { return m_searchHits; }
    int treeSearchAt() const { return m_searchAt; }
    /** The marked match moves by @a by (wraps). */
    void treeSearchMove(int by);
    /** Selects the marked match, as a click on it would. False: none. */
    bool treeSearchOpen();
    /** Clears the search and puts the expanded rows back; the selection stays. */
    void clearTreeSearch();

    /** Lists only the cues tagged Needs work, under their songs, alone or with
     *  a search. A bar over the tree says so while it is on. A cue whose tag
     *  is cleared meanwhile stays until the filter goes off, and a row
     *  selected from elsewhere (a cue just added) comes into view. */
    void setNeedsWorkOnly(bool on);
    bool isNeedsWorkOnly() const { return m_needsWorkOnly; }
    /** Selects the next (@a by 1) or previous (-1) cue that needs work, as a
     *  click on it would (wraps). */
    void needsWorkMove(int by);

    /** W6: the Library is ONE widget with ONE model, used by this tab and by
     *  Build. Build lends it (lendLibrary()) while it is the tab shown and
     *  gives it back when the Show Tree is: same instance, same Recent and
     *  Pinned, same filter. What Return / double-click do, and the hint
     *  line, are the host's while it is lent. */
    struct LibraryHost
    {
        /** Return / double-click: apply @a mime (the selected items) where
         *  the host's selection is (@a separate: ⌥). */
        std::function<bool(const QMimeData *mime, bool separate)> apply;
        /** What Return would do now ("" nothing). */
        std::function<QString(const QMimeData *mime, bool separate)> hint;
        /** Show the hint line. */
        std::function<void(const QString &text)> showHint;
        /** It was folded to a line @a height high, or opened. */
        std::function<void(bool on, int height)> folded;
        /** The keyboard, when the pane that had it folds. */
        std::function<void()> focusBack;
        /** The pane was taken back (the Show Tree is shown again). */
        std::function<void()> released;
    };
    /** The Library pane: filter, + Palette and the tree. */
    QWidget *libraryPane() const { return m_libraryPane; }
    /** Put the pane into @a into (a layout of the host's) and hand it the
     *  Library's actions. False: it is lent already. */
    bool lendLibrary(QBoxLayout *into, const LibraryHost &host);
    /** Take the pane back into the tab's splitter, first. No-op if it is
     *  home. Calls the host's released(). */
    void returnLibrary();
    bool isLibraryLent() const { return m_libraryHost != nullptr; }

    /** The Library folded away to a strip, here or in Build, wherever it is
     *  now: each place remembers its own on this computer. */
    bool isLibraryFolded() const;
    void setLibraryFolded(bool folded);
    /** Its key (⇧⌘L, in both tabs), and what that does. */
    static QKeySequence libraryFoldKey();
    void toggleLibrary();
    /** For what jumps to the Library: open, folded or not. It folds again on
     *  Esc from it, and nothing remembered changes. */
    void openLibrary();
    /** The Library's selected items as a drag would carry them (the caller
     *  owns it; null: nothing that can be dragged). */
    QMimeData *librarySelectionMime() const;
    /** Palettes, groups and sets in @a mime became Recent (a drop or a
     *  command in Build, as one in the tree does). */
    void noteRecentFromMime(const QMimeData *mime);
    bool acceptsDrop(quint32 cueId, quint32 layerId, const QMimeData *mime,
                     const ShowTree::Target &target = ShowTree::Target(), bool child = false) const;
    /** Why a drop of @a mime here is refused or would change nothing, in
     *  words for the drop hint ("✕ Towers is already in layer Towers");
     *  empty when it would do something (or isn't the tree's to take). */
    QString dropRefusal(quint32 cueId, quint32 layerId, const QMimeData *mime,
                        const ShowTree::Target &target = ShowTree::Target(), bool child = false) const;
    /** Why the last dropMime() that returned false did nothing. */
    QString lastDropFailure() const;
    /** Any drop on (@a cueId, @a layerId or carried-in @a target), as the
     *  tree, the cue page and the layer page take it: palettes set looks,
     *  groups / fixtures make a layer (⌥ @a separate: one each) or join
     *  one, functions play as they are. @a stayOnCue: the cue stays
     *  selected (a drop on the cue page), else the new layer is. */
    bool dropMime(quint32 cueId, quint32 layerId, const QMimeData *mime, bool separate = false,
                  const ShowTree::Target &target = ShowTree::Target(), bool stayOnCue = false,
                  bool child = false);
    /** Step Between (G2, docs/design/G2_PALETTE_STEPS.md): a Palette
     *  Steps effect over @a colours (two or more Colour palettes, in order)
     *  on the layer @a layerId of @a cueId -- or on the carried-in layer
     *  @a carried (brought in), or with neither on the cue's looks. One
     *  undo step. False (and the hint says why) when it can't. */
    bool stepBetween(quint32 cueId, quint32 layerId, const ShowTree::Target &carried,
                     const QList<quint32> &colours);
    /** The colours the last drop offers to step between ("Step between Red
     *  and Blue?" in the hint, once): empty when there is no offer. */
    QList<quint32> stepOffer() const { return m_stepOffer.colours; }
    /** Takes the offer (the hint's link): stepBetween() on its layer. */
    bool takeStepOffer();
    /** The cue page's layer rows, as text ("⤳ Towers  Blue · tracked from 1
     *  One"), and the list itself (it takes drops). */
    QStringList cueLayerItems() const;
    QListWidget *cueLayerList() const { return m_cueLayers; }
    /** While layers are dragged over it: how far down that list the line is
     *  that says where they land (-1: no line). For tests. */
    int cueLayerDropLine() const;
    /** The target of the layer carried into cue @a cueId with @a signature
     *  (empty: none such). */
    ShowTree::Target carriedTarget(quint32 cueId, const QString &signature) const;
    /** Select a layer carried into cue @a cueId, by its target signature. */
    bool selectTracked(quint32 cueId, const QString &signature);
    /** Replay in a right-click menu: cue (or hit) @a cueId, or its layer on
     *  @a target (empty: the whole cue; @a layerId: its own layer), is
     *  selected and played again from the end of the cue before. */
    void replayNode(quint32 cueId, quint32 layerId = 0xFFFFFFFF,
                    const ShowTree::Target &target = ShowTree::Target());
    /** Replay's words, the same on every button and menu item. */
    static QString replayTip(bool design, bool layer);
    /** The arrow on a Replay button: whether a change replays by itself
     *  (ShowTreeController::setAutoReplay()). */
    static void addReplayMenu(QToolButton *button, Doc *doc);
    /** A board's ◀ / ▶ / SEL (BoardTransport::EditHandler::openLayer): layer
     *  @a layerId of cue @a cueId opened in the Workbench -- the cue's own,
     *  or one carried in, found by its target (bench walk XB14, 12-20: ▶
     *  onto a tracked layer opened nothing). */
    bool openLayerForBoard(quint32 cueId, quint32 layerId);
    /** The layer a board reads as open (EditHandler::openLayerId): the one
     *  layer selected, the cue's own or carried in (then its resolved
     *  layer's id, as BoardTransport::editLayers() lists it); invalid when
     *  none or several. */
    quint32 boardOpenLayer() const;

    /** MIME type of cues dragged within the tree (a stream of cue ids). */
    static const char *cueMimeType();
    /** A cue dropped on another of its list: moved to its place, or (with
        @a include, Alt held) included by it. */
    bool dropCue(quint32 cueId, quint32 onCueId, bool include);
    QString cueDropHint(quint32 cueId, quint32 onCueId, bool include) const;
    /** Cues @a cueIds (one list) dropped before (@a after: after) cue
     *  @a onCueId: moved there as a block and numbered between their new
     *  neighbours (ShowTreeController::moveCues). @a why: the refusal. */
    bool dropCues(const QList<quint32> &cueIds, quint32 onCueId, bool after, QString *why = nullptr);
    /** What that drop does ("Move 4 Fog between 2 and 3, as 2.5"), or why
     *  it can't (@a refused true). */
    QString cuesDropHint(const QList<quint32> &cueIds, quint32 onCueId, bool after,
                         bool *refused = nullptr) const;
    /** Renumber this level… of cue @a cueId from @a start in steps of
     *  @a step (ShowTreeController::renumberLevel). With @a ask, a dialog
     *  asks for start and step first, and lists the numbers show control
     *  fires that change when OSC or MSC is listening. */
    bool renumberLevel(quint32 cueId, int start = 1, int step = 1, bool ask = true);
    /** Renumber Song… (2026-11-12): song @a song of list @a listId tidied
     *  part by part (ShowTreeController::renumberSong) from @a start (-1:
     *  the scheme's first, 1 or the hundred's 0) in steps of @a step, point
     *  cues made whole with @a wholePoints. With @a ask, a dialog asks first
     *  and lists the changes, and the show-control question as Renumber
     *  This Level's. */
    bool renumberSong(quint32 listId, const ShowTree::Section &song, int start = -1, int step = 1,
                      bool wholePoints = true, bool ask = true);
    /** Whether @a cues are every cue of one song (sub-cues of them may be
     *  in too): its list and the song. */
    bool cuesAreOneSong(const QList<quint32> &cues, quint32 *listId, ShowTree::Section *song) const;
    /** Inline rename of a cue row ("2.5 Fog"): number and name in one
     *  step; a new number moves the cue to its place, one taken is refused
     *  and said. */
    bool renameCue(quint32 cueId, const QString &number, const QString &name);

    /** A value picked (D21 as changed 2026-10-17): the palette that plays
     *  exactly it (In this cue list, then Recent, then any), else a one-off
     *  -- an inline palette on the layer (or cue), "Make reusable" a click
     *  away on its row. */
    bool setOneOffDimmer(quint32 cueId, quint32 layerId, int percent);
    bool setOneOffColour(quint32 cueId, quint32 layerId, const QColor &colour);
    /** The docked picker (Q61): ⋯ → Level… and Colour… open in a strip
     *  above the command line, inside the window (never a separate window
     *  that can fall behind it). @a editor goes in the strip; Apply (or
     *  Return) runs @a apply and closes it, Cancel (or Esc) closes it and runs @a cancel (a live preview takes itself back).
     *  One at a time: opening another replaces it. */
    void openDockedPicker(const QString &title, QWidget *editor, QWidget *focus,
                          const std::function<void()> &apply, const std::function<void()> &cancel = nullptr);
    /** What the layer plays now for @a key on @a rowTarget (the values of
     *  its first palette): where a picker opens. False: nothing set. */
    bool currentValues(quint32 cueId, const ShowTree::Target &rowTarget, const QString &key, QVariantList *out) const;
    /** The docked picker's Apply / Cancel (tests and keys). */
    void applyDockedPicker();
    void closeDockedPicker();
    bool dockedPickerOpen() const;
    /** The Library's Recent palettes, newest first. */
    QList<quint32> recentPalettes() const;

    /** + Layer: the groups / fixtures selected in the Library as one layer,
     *  or (@a separate: ⌥-click, or its menu) one layer each -- as a drop. */
    bool addLayersFromLibrary(bool separate);
    /** Split a layer into one per group; merge layers of one cue. False /
     *  invalid (and @a why) when refused. */
    bool splitLayer(quint32 cueId, quint32 layerId, QString *why = nullptr);
    quint32 mergeLayers(quint32 cueId, const QList<quint32> &layerIds, QString *why = nullptr);
    /** The cue's own layers selected in the tree, when all are of one cue
     *  (@a cueId); empty otherwise. */
    QList<quint32> selectedLayers(quint32 *cueId = nullptr) const;
    /** Every own layer selected in the tree, of any cue, in tree order:
     *  (cue, layer). Two or more: the page edits them together. */
    QList<QPair<quint32, quint32>> selectedLayerRefs() const;
    /** The layers the page edits together now (two or more; else empty). */
    QList<QPair<quint32, quint32>> multiLayers() const { return m_multi; }
    /** Release on (or off) on every selected layer: one undo step. */
    bool setReleaseOnSelected(bool release);
    /** The cues selected in the tree (cue lists and sub-cues; not looks),
     *  in tree order. */
    QList<quint32> selectedCues() const;
    /** Skip (or, @a skip false, put back) cues @a cueIds: one undo step.
     *  The tree's menu Skip cue / Unskip cue, ⌘/, the command line and the cue
     *  page's Skip all come here. */
    bool setCuesSkipped(const QList<quint32> &cueIds, bool skip);
    /** ⌘/ in the tree: the selected cues skipped -- or, when every one of
     *  them is skipped already, put back. False: no cue selected. */
    bool toggleSkipSelected();
    /** ⌘↑ (@a by -1) / ⌘↓ (1) in the tree: the selected cues of one list, or
     *  hits, one place up or down as a block -- the cue menu's Move Up or
     *  Down. Design mode only. False, the hint saying why: nothing moved. */
    bool shiftSelectedCues(int by);
    /** Mode ▸ (the tree's cue menu, the Workbench's layer menu): List
     *  default / Track / Block / Cue-only for cues @a cueIds, the one they
     *  all have ticked. One undo step. */
    void cueModeMenu(QMenu *menu, const QList<quint32> &cueIds);
    /** Blocking ▸ on a cue's right-click: Tracks (...), Default, each set
     *  (the current one ticked), then New Blocking from Positions Now...
     *  Sets the same value as the cue page's Blocking row, for all of
     *  @p cueIds in one step (ShowTreeController::setCuesBlocking). */
    void cueBlockingMenu(QMenu *menu, const QList<quint32> &cueIds);
    /** What an unset @p cueId tracks: the blocking of the cue before it. */
    quint32 cueTrackedBlocking(quint32 cueId) const;
    /** Cues @a cueIds to mode @a mode: one undo step. */
    bool setCuesMode(const QList<quint32> &cueIds, ShowTree::CueMode mode);
    /** Release (leaving cue @a cueId) on its layer @a layerId -- or, that
     *  invalid, on the layer carried in on @a target, which then becomes the
     *  cue's own. A layer that plays a function as it is, too. */
    bool setLayerReleaseIn(quint32 cueId, quint32 layerId, const ShowTree::Target &target, bool release);
    /** Bring Into This Cue (the grey row's place item): the layer carried in
     *  on @a target becomes the cue's own with the values it carried, so
     *  nothing on stage changes. One undo step; @a why (if given) the reason
     *  it was refused. */
    bool bringIntoCue(quint32 cueId, const ShowTree::Target &target, QString *why = nullptr);
    /** Start Here Instead: the layer's start moves to this cue. @a ask: first
     *  a confirm line naming the cues that will no longer have it. One undo
     *  step. */
    bool startHereInstead(quint32 cueId, const ShowTree::Target &target, bool ask = true,
                          QString *why = nullptr);
    /** The sentence that names them: "1.0.1 Verse and 1.0.2 Chorus will no
     *  longer have Towers" (empty: Start Here can't). */
    QString startHereSentence(quint32 cueId, const ShowTree::Target &target) const;
    /** The confirm box of Start Here Instead, not yet shown */
    QMessageBox *startHereBox(quint32 cueId, const ShowTree::Target &target);
    /** Colour ▸ (the menus and the pages' Text colour button): the text
     *  colours (ShowTree::textColours()), Custom… and None, for cues
     *  @a cueIds or -- @a listId valid -- the cue list. Each one undo step. */
    void colourMenu(QMenu *menu, const QList<quint32> &cueIds, quint32 listId = 0xFFFFFFFF);
    /** Move in black ▸ Use show's (On) / On / Off for list @a listId (Q38). */
    void listMibMenu(QMenu *menu, quint32 listId);
    /** "Use show's (On)": the show's setting as it is now. */
    QString showMibLabel() const;
    /** @a hex ("" none) as the tree shows text on its background. */
    QColor treeTextColour(const QString &hex) const;
    /** Delete the cues and own layers selected in the tree (two or more)
     *  as one undo step; false (nothing done) when fewer, or a cue list
     *  or production is among them. */
    bool deleteSelected();
    /** Songs among the rows selected: asked for by name, then gone with
     *  their cues, one undo step. True: it was about songs, and is done,
     *  left alone, or said why not. */
    bool deleteSongs();

    /************************************************************************
     * Palettes in the Library (R2, P-D8): the everyday operations, through
     * the shared PaletteOps (one undo history with the tree)
     ************************************************************************/
public:
    /** + Palette: a new palette of @a type in the folder selected in the
     *  Library (else where the show keeps that type), selected there and
     *  opened in the Look Editor. */
    quint32 newPaletteFromLibrary(QLCPalette::PaletteType type);
    /** New folder in the Library (under the selected palette folder). */
    bool newPaletteFolder(const QString &name);
    /** The palette folder the Library's selection is in ("": none). */
    QString libraryPaletteFolder() const;
    /** F2 in the Library: rename the selected palette or palette folder in
     *  place (Return commits, Esc cancels). False: nothing to rename. */
    bool startLibraryRename();
    bool isLibraryRenaming() const { return m_libRenaming; }
    /** ⌫ in the Library: the selected palettes (asks, naming where each is
     *  used), or the selected palette folder (what is in it moves up). */
    bool deleteLibrarySelection();
    /** Palettes dropped on a Library palette folder ("": none). */
    bool dropPalettesOnFolder(const QList<quint32> &paletteIds, const QString &folder);
    /** All → Palettes by type, folders under each (the default), or folders
     *  first, any type in each (feat/palette-folders' view). Remembered. */
    bool paletteGroupByType() const { return m_paletteByType; }
    void setPaletteGroupByType(bool byType);
    /** All → Palettes as text, one row per item, indented two spaces a
     *  level: "Colour", "  01-Song/", "    Blue" (tests). */
    QStringList libraryPaletteRows() const;
    /** The Look Editor's Used by line, as text (tests). */
    QString usedByText() const;

    /************************************************************************
     * The Looks section (R3, P-D5..P-D7)
     ************************************************************************/
public:
    /** + Look: a new look after the selected one (in its folder), or in the
     *  selected Looks section / folder; the section is made the first time.
     *  Selected, its name field focused. */
    quint32 newLook();
    /** + Hit at a place (Q154): under the selected cue or list, in the
     *  selected production, beside the selected hit; @a global: at the top
     *  of the tree, armed everywhere. */
    quint32 newHit(bool global = false);
    /** Where a hit made or dropped on @a item would live (false: nowhere --
     *  an empty spot is global only for + Hit); @a song: a song's key, for
     *  a section row (Section, Q422). */
    bool hitPlaceOf(QTreeWidgetItem *item, ShowTree::HitScope *scope, quint32 *place, QString *song = nullptr) const;
    /** Hits @a cueIds dropped on @a item (⌥: @a copy): moved (copied) to
     *  live there. @a apply false: only whether it would, and @a hint.
     *  False: not a hit drop (a reorder, a folder, a cue drop). */
    bool dropHitsAt(const QList<quint32> &cueIds, QTreeWidgetItem *item, bool copy, bool apply, QString *hint);
    /** Looks dropped on a folder of their Looks section ("": the section
     *  itself, no folder). One undo step. */
    bool dropLooksOnFolder(const QList<quint32> &lookIds, quint32 listId, const QString &folder);
    /** What that drop would do ("Hit 1 → Hits"); empty: refused. */
    QString lookFolderDropHint(const QList<quint32> &lookIds, quint32 listId, const QString &folder) const;
    /** Where a page of hits looks: the production's Hits section (as made),
     *  or the hits of cue or list @a of, of its song @a song, or everywhere's. */
    struct HitPlace
    {
        ShowTree::HitScope scope = ShowTree::HitScope::Production;
        quint32 of = 0xFFFFFFFF;
        QString song;
    };
    /** Where hit @a hitId lives; not a hit: the production's Hits section. */
    HitPlace hitPlaceFor(quint32 hitId) const;
    /** The hits that belong at @a where: in the production, those of Looks
     *  section @a listId in @a folder ("": all), without its cues', lists'
     *  and songs' own. */
    QList<quint32> hitsThere(quint32 listId, const QString &folder, const HitPlace &where) const;
    /** Make VC page (P-D7): a frame on the Virtual Console with one Toggle
     *  button per hit of hitsThere(), captioned with the hit's name,
     *  coloured by its first colour. False (and @a message why) when there
     *  is no VC or no hit. */
    bool makeVcPage(quint32 listId, const QString &folder, QString *message, const HitPlace &where);
    /** The same for the production's own hits. */
    bool makeVcPage(quint32 listId, const QString &folder, QString *message = nullptr)
    {
        return makeVcPage(listId, folder, message, HitPlace());
    }
    /** What fires look @a lookId, as text: its VC buttons, and the game
     *  pad's RT when the hit is assigned to it (Q439). */
    QStringList lookFiredBy(quint32 lookId) const;
    /** The hit page's Fired by row for @a lookId. */
    void setLookFiredByText(quint32 lookId);
    /** Adopt as look (P-D16) scene @a functionId into the selected
     *  production; offers to re-point the VC buttons that fire the scene to
     *  the look. The look (invalid: refused, said in the hint). */
    quint32 adoptAsLook(quint32 functionId);
    /** The folder selected in the tree's Looks section ("": none). */
    QString currentLookFolder() const;

    /************************************************************************
     * Record as new cue: which stage (selected / running / everything lit)
     ************************************************************************/
public:
    typedef ShowTreeController::RecordSource RecordSource;
    /** QSettings key of the default for Design (@a perform false) or
     *  Perform: "ask" (default), "selected", "running" or "lit". */
    static QString recordSettingKey(bool perform);
    static QString recordSetting(bool perform);
    /** Record as new cue from @a cueId: when the choices differ the
     *  setting picks, or the dialog asks ("Don't ask again" writes the
     *  setting). The new cue, selected (invalid: cancelled). */
    quint32 recordFrom(quint32 cueId);
    /** Pick among @a choices (two or more) as recordFrom() does. */
    bool chooseRecordSource(quint32 cueId, const QList<RecordSource> &choices, RecordSource *chosen);
    /** In place of the dialog (tests): false cancels; @a dontAsk set writes
     *  the choice as the default for the mode. */
    typedef std::function<bool(const QList<RecordSource> &choices, RecordSource *chosen, bool *dontAsk)> RecordAsker;
    void setRecordAsker(const RecordAsker &asker) { m_recordAsker = asker; }
    /** Clear an attribute on the layer/cue (it inherits again), or set it
     *  None (off here). */
    bool clearAttribute(quint32 cueId, quint32 layerId, const QString &key);
    /** An effect's own Colour/Dimmer looks (they apply inside it only). */
    bool setEffectOwn(quint32 cueId, quint32 layerId, const QString &effectKey,
                      const QList<quint32> &palettes,
                      const ShowTree::Target &target = ShowTree::Target());
    /** A look's timing (its fades, its delay and its curve: @a timing's,
     *  ShowTree::Look::takeTiming()), on its row's ⋯ menu. False when
     *  the layer has no such look, or it is timed so already. */
    bool setLookTiming(quint32 cueId, quint32 layerId, const QString &key, const ShowTree::Look &timing,
                       const ShowTree::Target &target = ShowTree::Target());
    /** An effect's fade in / fade out alone (ms, or Look::FadeFollowCue:
     *  the cue's; Look::FadeSnap: at once); its delay and curve stay. */
    bool setEffectFades(quint32 cueId, quint32 layerId, const QString &effectKey,
                        int fadeIn, int fadeOut,
                        const ShowTree::Target &target = ShowTree::Target());
    /** Fade In / Out ▸ of a look's ⋯ menu: with the cue, at once, its own
     *  times, a delay and a curve. */
    void addLookTiming(QMenu *menu, quint32 cueId, quint32 layerId, const QString &key,
                       const ShowTree::Target &target);
    /** How @a look is timed, where the cue doesn't ("delay 2s, Smooth");
     *  empty: as the cue. */
    static QString timingText(const ShowTree::Look &look);
    /** The look @a key as it plays on @a layerId / @a target in
     *  cue @a cueId (set there, or inherited): false when it has none. */
    bool lookHere(quint32 cueId, quint32 layerId, const QString &key,
                  const ShowTree::Target &target, ShowTree::Look *look) const;
    bool setAttributeNone(quint32 cueId, quint32 layerId, const QString &key);

    /** Set a line parameter look (@a key KeySpread / KeyGrouping /
     *  KeyCross, @a value as typed; empty clears it) on the layer, the
     *  carried-in @a target, or (no layer) the cue. */
    bool setLineParam(quint32 cueId, quint32 layerId, const QString &key, const QString &value,
                      const ShowTree::Target &target = ShowTree::Target());
    /** The Runs menu (Loop / Once / N times) of @p palettes, below @p anchor. */
    void showRunsMenu(const QList<quint32> &palettes, QWidget *anchor);
    /** Set (or clear: back to its default) parameter @a param of effect
     *  @a effectKey on the layer, or the carried-in @a target: it becomes
     *  this cue's own (EffectRows::setParam). One undo step. */
    bool setEffectParam(quint32 cueId, quint32 layerId, const QString &effectKey, const QString &param,
                        double value, const ShowTree::Target &target = ShowTree::Target());
    bool clearEffectParam(quint32 cueId, quint32 layerId, const QString &effectKey, const QString &param,
                          const ShowTree::Target &target = ShowTree::Target());
    /** The layer page's "Contains:" line, as text (tests). */
    QString layerContentsText() const;
    /** The order strip under a line aim's Position row (null: none). */
    QWidget *lineStrip() const;
    /** The plan view under it (D19), a LinePlanView (tests). An area
     *  aim's Position has one too: its cover (AREA_COVER.md). */
    QWidget *linePlan() const;
    /** The Aim palette of a Position look that covers an Area, else null. */
    const QLCPalette *areaAimPalette(const ShowTree::Look &look) const;
    /** Open the order strip and plan in a window of their own (the pop-out;
     *  raises the one there is). */
    void openLinePlanWindow();
    /** The pop-out window, null when closed (tests). */
    LinePlanWindow *linePlanWindow() const { return m_planWindow; }
    /** The attribute rows the inspector shows for the selected layer, as
     *  text: "Colour | Blue | from cue 1" -- for the tests. */
    QStringList attributeRows() const;
    /** The Library's Recent items, newest first, as text. */
    QStringList recentItems() const;
    /** The Library's "In this cue list" items, most used first, as text
     *  ("Towers ×6"). */
    QStringList inListItems() const;
    /** "In this song": its rows (empty and @a header cleared when none). */
    QStringList inSongItems(QString *header = nullptr) const;

    /** "Next cue receives", as the cue page shows it. */
    QString nextCueText() const;
    /** ... for cue @a cueId (empty: not a cue of a list). */
    QString nextCueText(quint32 cueId) const;
    /** The cue page's "Tracked in" list, as text: one line per carried-in
     *  layer ("Towers — tracked from 1 One"), then one per value under it
     *  ("    Colour: Blue"). Empty when nothing tracks in. */
    QString cueTrackedText() const;
    /** What tracks into cue @a cueId, its own changes, what the next cue
     *  receives and whether the last edit changed it: the cue row's
     *  tooltip in the tree. */
    QString cueTrackingTip(quint32 cueId) const;
    /** m_st->resolved(@a list): once per list inside a ResolveScope (the
     *  tree built, the page shown), straight through outside one. */
    QList<ShowTree::ResolvedCue> resolvedOf(const ShowTree::CueList &list) const;
    /** While one lives, resolvedOf() keeps what it worked out; the last to
     *  go (or any change to the tree) lets go of it. */
    class ResolveScope
    {
    public:
        explicit ResolveScope(const ShowTreeView *view);
        ~ResolveScope();
        ResolveScope(const ResolveScope &) = delete;
        ResolveScope &operator=(const ResolveScope &) = delete;
    private:
        const ShowTreeView *m_view = nullptr;
    };
    /** The tree's badge column (the second): its width, kept as the tree
     *  pane is resized, set by dragging the line between the columns and
     *  remembered (QSettings). */
    int badgeColumnWidth() const { return m_badgeWidth; }
    /** The cue page's includes, as text, in order. */
    QStringList includeItems() const;

    /** D22: a tracked value's picker -- where it was set, as a cue label
     *  ("1.0.0 base"); empty when the value is this cue's own. */
    QString updateSourceLabel(quint32 cueId, const ShowTree::Target &target, const QString &key) const;

    /************************************************************************
     * Command line (§6C, optional)
     ************************************************************************/
public:
    /** The command line is always there (bottom of the tab); this gives it
     *  the keyboard, as : in the tree does. */
    void focusCommandLine();
    bool isCommandLineVisible() const;
    /** By the command line: "<did>. Or type: <line>", the line a link that
     *  puts it there. Empty: nothing. */
    bool showTyped(const QString &line, const QString &did = QString());
    /** The line showTyped() shows now; empty: none. */
    QString typedLine() const { return m_typedLine; }
    /** Run a command as if typed and Enter pressed: true when it ran. */
    bool runCommand(const QString &line);
    /** Several lines, pasted (commandpaste.cpp): in order, up to the first
     *  that fails or asks with no y after it. That one and the rest stay in
     *  the line; one Undo takes back those that ran. */
    void runLines(const QString &text);
    static bool isSeveralLines(const QString &text);
    /** A line asked before it replaces something ("Replace 1.0.5
     *  Chorus?…"): the next one answers it (y, n), Esc is a no. */
    bool isCommandAsking() const;
    /** Copy Colour to Cues… on a look's menu: what `copy Towers colour to
     *  <cues>` does -- the same line, the same question before it replaces
     *  one, the same undo step. @a layerIds of cue @a cueId (none: the
     *  cue's own looks), look @a key. False: not done (@a why; empty:
     *  answered no). */
    bool copyLookTo(quint32 cueId, const QList<quint32> &layerIds, const QString &key, const QString &cues,
                    QString *why = nullptr);
    /** Asks for the cues, in the docked picker. @a cues and @a error: typed
     *  before, and why it didn't do. */
    void copyLookToCues(quint32 cueId, const QList<quint32> &layerIds, const QString &key,
                        const QString &cues = QString(), const QString &error = QString());
    /** Where a typed command line runs: the selected production, list,
     *  cue and layers. */
    ShowTreeCommand::Context commandContext();
    /** Select the row of the place @a context is in: its song's, else its
     *  cue list's, else its production's; at the top, none. */
    void selectPlace(const ShowTreeCommand::Context &context);
    /** `open`, `close`: opens or closes the rows of @a r (selected first,
     *  where it went there), and the Layers line on an opened cue's page. */
    void foldPlace(const ShowTreeCommand::Result &r);
    /** Scrolls the tree to have @a row in the middle, as far as it goes: not
     *  at all for a row in the middle half already. @a withBelow: then up as
     *  far as shows what is under it. For a place gone to by typing; a click
     *  or an arrow key moves the tree no more than it has to. */
    void showInMiddle(QTreeWidgetItem *row, bool withBelow = false);
    /** The row of @a song (ShowTree::sectionId()) of @a list; null: none. */
    QTreeWidgetItem *songItem(quint32 list, const QString &song) const;
    /** Select its row, opened down to it. */
    bool selectSong(quint32 list, const QString &song);
    /** After a cue was added where a new song's empty one was: said. */
    void sayFirstOfSong(quint32 cueId);
    /** Clicks, and a board's SELECT and jog, into a half-typed command
     *  (UX-92, showtreeclicks.cpp). */
    class CommandClicks *commandClicks() const { return m_clicks; }
    /** What the row over the command line says now. */
    QString commandMessage() const;
    QLineEdit *commandLine() const { return m_command; }
    /** The help output over the command line (`help`, `?`), hidden until
     *  asked for; Esc closes it. Its text, plain (tests). */
    QString helpOutput() const;
    bool isHelpShown() const;
    /** Every word with examples, there: what `help`, the ? button beside the
     *  line, ? typed first and F1 in the line show. */
    void setHelpShown(bool shown);

    /** ⌘C / ⌘V / ⌘D in the tree (Copy / Paste / Duplicate in its menu):
     *  the selected cues (in list order) or own layers; paste puts cues as
     *  a run after the selected cue, layers into it. One undo step. */
    bool copySelection();
    /** ⌘X: copy, but the paste moves the layers (one undo step) and
     *  empties the clipboard. Layers only; cues move by dragging. */
    bool cutSelection();
    bool pasteClipboard();
    bool duplicateSelection();
    /** Pasted or duplicated cues with no whole number free after the cue they
     *  go by: the cues after make room, or the copies take point numbers
     *  (1.3.1.5) -- the question `copy … after …` asks on the line. */
    enum RoomChoice { RoomCancel, RoomMake, RoomPoints };
    typedef std::function<RoomChoice(const ShowTreeCommand::Room &room)> RoomAsker;
    /** In place of that dialog (tests). */
    void setRoomAsker(const RoomAsker &asker) { m_roomAsker = asker; }
    /** ⌘D and the cue's Duplicate (F4): in a list where the copy would
     *  track, one cue that sets values offers + Cue instead -- a new cue
     *  after it plays the same and still follows later edits to it, where
     *  a copy sets every value again ("= tracked"). On a layer, its cue. The setting (Settings
     *  ▸ Show Tree) or "Don't ask again" answers for it. Anything else:
     *  duplicateSelection(). `dup` typed never asks: it is the copy. */
    bool duplicateOrAddCue();
    enum DuplicateChoice { DuplicateCancel, DuplicateAddCue, DuplicateCopy };
    /** QSettings key of the answer: "ask" (default), "cue" or "copy". */
    static QString duplicateSettingKey();
    static QString duplicateSetting();
    /** In place of the question (tests): @a text the question; @a dontAsk
     *  set writes the answer as the setting. */
    typedef std::function<DuplicateChoice(const QString &text, bool *dontAsk)> DuplicateAsker;
    void setDuplicateAsker(const DuplicateAsker &asker) { m_duplicateAsker = asker; }
    /** Q215: Copy / Paste / Duplicate of a cue list or a production on its
     *  row, and of a reusable cue in the Library (a copy of it there). */
    bool copyListOrProduction();
    bool pasteListOrProduction(const ShowTreeCommand::Clipboard &clip);
    /** A song's, on its row: the copy is a new last song of the cue list
     *  selected (or the selected row's). */
    bool pasteSongs(const ShowTreeCommand::Clipboard &clip);
    bool copyLibraryReusable();
    bool pasteReusableCue();
    bool duplicateLibraryReusable();
    /** ⌘D on the Library's palettes: each selected copied, one undo step;
     *  one copy opens to edit. False: no palette selected. */
    bool duplicateLibraryPalettes();
    bool duplicateReusableCueRow(quint32 id);
    void listClipboardItems(ContextMenu &menu, const QString &what);
    /** Renumber Song… for song @a song of list @a listId (greyed under Manual). */
    /** One line per changed number, "old → new  Name"; a sub-cue is indented under its cue. */
    QString renumberLines(const QList<ShowTreeController::Renumbered> &plan, int most) const;
    void renumberSongItem(ContextMenu &menu, quint32 listId, const ShowTree::Section &song);

    typedef QPair<quint32, quint32> LayerRef;       //!< cue, layer
    /** MIME type of layers dragged within the tree (cue, layer id pairs). */
    static const char *layerMimeType();
    static QList<LayerRef> layersFromMime(const QMimeData *mime);
    /** Where a layer dropped on row (@a cueId, @a layerId; invalid: the cue
     *  itself) goes: @a after for ShowTreeController::moveLayers (the
     *  upper half of a row: before it). False: nowhere. */
    bool layerDropPlace(const QList<LayerRef> &refs, quint32 cueId, quint32 layerId, bool lowerHalf,
                        quint32 *after) const;
    /** What dropping @a refs in cue @a cueId after @a after would do, in
     *  words (empty, @a refused: it can't). @a copy: ⌥ held. */
    QString layerDropHint(const QList<LayerRef> &refs, quint32 cueId, quint32 after, bool copy,
                          bool *refused = nullptr) const;
    /** Move (or, @a copy, copy) @a refs into the cue, one undo step; the
     *  layers now there are selected. */
    bool dropLayers(const QList<LayerRef> &refs, quint32 cueId, quint32 after, bool copy, bool stayOnCue = false);
    /** What dropping @a refs onto the row of layer @a onto (invalid: a layer
     *  carried in) of cue @a cueId would do, in words: they merge into it.
     *  @a refused: it can't, and the words say why. Empty: not a merge (a
     *  copy, layers of another cue, itself): the drop puts them beside it. */
    QString layerMergeHint(const QList<LayerRef> &refs, quint32 cueId, quint32 onto, bool copy, bool *refused) const;
    /** Merge them into it: one undo step, the merged layer selected. */
    bool dropLayersOnto(const QList<LayerRef> &refs, quint32 cueId, quint32 onto, bool stayOnCue = false);
    /** Say why a layer was let go where it can't merge: at the pointer and in
     *  the line under the tree, which the end of the drag has emptied. */
    void sayMergeRefused(const QString &why);
    /** What dragging the selected rows would carry (the caller owns it;
     *  null: nothing draggable) -- for tests. */
    QMimeData *selectionDragMime() const;
    /** The drop indicator a layer drag is showing in the tree's viewport
     *  (a line between rows, or a frame round a cue); null: none. */
    QRect dropIndicator() const;
    /** The cue page's layer row a drag would land on (lit); -1: none. */
    int cueLayerDropRow() const;
private:
    mutable int m_resolveScope = 0;
    mutable QHash<quint32, QList<ShowTree::ResolvedCue>> m_buildResolved;
    void selectLayers(quint32 cueId, const QList<quint32> &layers);
    /** layerMergeHint()'s last answer: a drag asks at every move, and it takes
     *  trying the merge on the whole list. Forgotten when the show changes. */
    struct MergeTried { quint32 cue = 0; QList<quint32> ids; bool ok = false; QString why; };
    mutable MergeTried m_mergeTried;
    QString layerNote(int count, quint32 cueId, bool copied) const;
public:

    /** Open @a paletteId in the Look Editor under the tree. */
    void editPalette(quint32 paletteId);
    /** The palette the Look Editor shows (invalid: none). */
    quint32 editedPalette() const;
    LookEditor *lookEditor() const { return m_lookEditor; }

    /** What the header says about the preview: "▶ On the rig: 1 One". */
    QString previewText() const;

    /************************************************************************
     * D13: what the tree made is changed in the tree
     ************************************************************************/
public:
    /** The Show Tree tab (null: none). */
    static ShowTreeView *instance();
    /** Bring the tab forward with generated function @a functionId's node
     *  selected (a list's chaser: the list; a cue's collection: the cue; a
     *  layer's scene: the layer; an original Import in place kept: the cue
     *  that stands for it, else its list). False: not in the tree. */
    bool reveal(quint32 functionId);
    /** A bar saying generated function @a functionId is the tree's
     *  (ShowTreeController::lockedText() and what it plays) -- or, for an
     *  original Import in place kept, that it is one and which cue to edit
     *  (originalText(), originalWhere()) -- with **Show in Show Tree** and,
     *  for a layer's scene, **Detach to plain scene**;
     *  @a detached is told the new scene. Editors of a generated function
     *  show it in place of (or, a chaser's, above) their controls. */
    static QWidget *lockedBanner(QWidget *parent, Doc *doc, quint32 functionId,
                                 const std::function<void(quint32)> &detached = nullptr);
    /** When any of @a functionIds is generated: says so (a message titled
     *  @a title naming them, with Show in Show Tree) and returns true -- the
     *  caller then leaves them alone (deleting, renaming, adding to). */
    static bool refuseGenerated(QWidget *parent, Doc *doc, const QList<quint32> &functionIds,
                                const QString &title);
    /** Detach the layer generated scene @a sceneId is (where it is a layer
     *  of a cue's own): the new plain scene, invalid when there is none. */
    static quint32 detachGenerated(Doc *doc, quint32 sceneId);

    /** Rename the selected tree row in place, as the Programming tab does
     *  (Return or F2 in the tree): a production, cue list, cue (its name,
     *  not its number) or layer (empty: back to its groups' name). Return
     *  commits, Esc cancels; one undo step. False: nothing to rename. */
    bool startRename();
    bool isRenaming() const { return m_renaming; }

    /************************************************************************
     * ⌘N, New (here): the next thing the selection calls for
     * (showtreenewhere.cpp)
     ************************************************************************/
public:
    /** ⌘N (and Edit ▸ New …), wherever in the tab the focus is: a cue, a
     *  layer or a song section selected -- the next cue after it (numbered
     *  as + Cue numbers one; a sub-cue: the next main cue); a cue list: a
     *  cue at its end; a hit: the next hit; a production, or nothing: a cue
     *  list (no production yet: one). Something other than a cue opened in
     *  the docked Workbench: its + Scene / + Step. One undo step; the new
     *  row selected and renaming in place. While another name is being typed
     *  it is kept, and the new one made just after. Its id (invalid: nothing
     *  made, or not yet). */
    quint32 newHere();
    /** What newHere() would make now ("New Cue After 0.0.3"; empty:
     *  nothing) -- the Edit menu's text. */
    QString newHereLabel() const;

    /************************************************************************
     * W3: Show Tree <-> Workbench (docs/design/WORKFLOW_DESIGN.md §3.4). A cue, look or
     * layer opens in the Workbench, docked in place of the page; ↩ puts
     * the page back with the cue (and layer) selected. (showtreeworkbench.cpp)
     ************************************************************************/
public:
    /** Open cue (or look) @a cueId in the Workbench, docked here, with its
     *  layer @a layerId -- or the layer carried in on @a trackedSignature
     *  -- selected. False: no such cue. */
    bool openInWorkbench(quint32 cueId, quint32 layerId = 0xFFFFFFFF,
                         const QString &trackedSignature = QString(),
                         const QList<quint32> &alsoLayers = QList<quint32>());
    /** The tree's selection (a cue, a look, a layer -- every layer of several
     *  selected) in the Workbench: an edit there reaches all of them. */
    bool openSelectionInWorkbench();
    /** Open in Workbench answered: the docked Workbench wide enough to
     *  see, its band lit, the hint "… is in the Workbench". */
    void answerOpenInWorkbench();
    /** Function @a functionId (a scene, a collection, a chaser...) in the
     *  Workbench, docked here with no cue (board Q228: Build is not a tab
     *  of the qlcconsole view); ↩ Show Tree comes back. False: no such
     *  function. */
    bool openFunctionInWorkbench(quint32 functionId);
    /** The Library's Effects (effect palettes) brought into sight and
     *  selected: where Build ▸ Effects pointed (App::showEffects()). False:
     *  the show has none. */
    bool showLibraryEffects();
    /** Board Q263: design the effect of layer @a layerId of cue @a cueId
     *  (a carried-in layer: @a target names it) in the docked Workbench's
     *  editor pane -- on that layer's fixtures, In Context / Solo, Keep on
     *  This Layer / Save in This Show, ↩ Show Tree. @a key: the Effect row
     *  it was asked from ("Effect.Color"), empty for a new effect beside
     *  the layer's. There is no modal designer any more. */
    bool designEffectOnLayer(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                             const QString &key = QString());
    /** Board Q264: design effect palette @a paletteId (invalid: a new
     *  effect) in the docked Workbench's editor pane, on the bench -- the
     *  Library's + Palette ▸ Effect and Edit Effect. Try on: the selected
     *  layer's groups, else the selected cue's layers', else the ones the
     *  bench remembers. */
    bool designEffectPalette(quint32 paletteId);
    /** The groups a new effect plays on first (designEffectPalette()). */
    QList<quint32> effectTryOnGroups() const;
private:
    /** A designer in the docked pane: what it keeps shows in the Library at
     *  once, and a new palette's name is opened to type there (as Build ▸
     *  Effects does) when @a nameNewOnes. */
    void followDesignerIntoTheLibrary(class EffectDesigner *designer, bool nameNewOnes);
public:
    /** ↩: the page back, the Workbench handed back, the cue (and the layer
     *  the Workbench had selected) selected in the tree. */
    bool closeWorkbench();
    bool isWorkbenchDocked() const;
    /** The Workbench docked here (null: none). */
    class Workbench *dockedWorkbench() const;
    /** The cue page's tabs (the tree's page and the docked Workbench alike). */
    enum CueTab { CueEditTab = 0, CueTrackingTab, CueTimingTab, CueTabCount };
    void showCueTab(CueTab tab);            //!< switch to it (an action that needs it)
    CueTab cueTab() const;
    /** Forget the tab kept for the session: the next cue page opens on Edit,
     *  More Cue Settings closed (a new show; a test starting clean). */
    static void forgetCueTab();
    /** Redesign B: the cue page is in its Student form (More Cue Settings). */
    bool studentCuePage() const { return m_cueStudent; }
    /** Student or Standard: the cue page's Tune it rows sit behind More Cue
     *  Settings (the 0.7 depth plan); Advanced and Classic show the page as
     *  built. */
    bool foldedCuePage() const { return m_cueFolded; }
    /** D2: whether the cue page's @p row is set away from its default on
     *  this cue, and putting it back (one undo step); false if it can't. */
    bool cueRowSet(QWidget *row) const { return m_cueSet.contains(row); }
    bool resetCueRow(QWidget *row);
    /** Opens or closes More Cue Settings (the session keeps it). */
    void setCueMoreOpen(bool open);
    bool cueTabsShown() const;              //!< the bar is up (more than one tab has content)
    /** The tab that holds the cue page's row of @a w (a field, or a widget
     *  inside one); -1: none (the header, or not the cue page's). */
    int cueTabOf(const QWidget *w) const;
    /** Where the Workbench comes from: Build's (App sets it) -- @a borrow
     *  takes it out of Build, @a giveBack puts it back as it was. Without
     *  one, the tree makes a Workbench of its own (tests). */
    void setWorkbenchLender(const std::function<class Workbench *()> &borrow,
                            const std::function<void(class Workbench *)> &giveBack);

    bool isPinned(int kind, quint32 id) const;
    void setPinned(int kind, quint32 id, bool pinned);

signals:
    /** Move on the Plot…: the Lighting Studio, recording moves in cue @p
     *  cueId with target @p targetId selected. */
    void moveOnPlot(quint32 cueId, quint32 targetId);
    /** Show on the Plot: the Lighting Studio with @p fixtures selected. */
    void showOnPlot(const QList<quint32> &fixtures);
    /** The person deleted cues or layers (Delete, the context menu): the
     *  undo tip (Tips::undoDelete()). Not for a list or production, whose
     *  question already says Undo brings it back. */
    void deletedByHand();

public slots:
    void reload();
    void slotNewProduction();
    void slotNewCueList();
    void slotNewCue();
    void slotAddLayer();
    void slotRecordCue();
    void slotDelete();
    /** Merge layers: the layers selected in the tree (two or more, of one
     *  cue), as the context menu's Merge. */
    void slotMergeSelected();
    void slotUndo();
    void slotRedo();
    /** ⌘Z (not @a undo: ⇧⌘Z). From the command line it says there what it
     *  undid, as `undo` typed does. */
    void undoByKey(bool undo);
    /** The row now selected, to a screen reader: a key in the command line
     *  moved the tree, which hasn't the keyboard. */
    void sayTreeRow();
    /** Import a chaser as a cue list (§7): shows the report, a sheet
     *  (W0) that also offers to fire the list from what fires the chaser. */
    void importChaser(quint32 chaserId, bool showReport = true);
    /** This tab forward (and its window), the tree focused. */
    void bringForward();

    /** A board writes into a cue (BoardCueEdit, showtreeboardedit.cpp):
     *  the layer page's encoder line -- what the board's encoders turn and
     *  what waits for Record into Cue -- and its Drop. */
    QString boardEditLineText() const;
    QWidget *boardEditBar() const { return m_boardEditBar; }
    class QToolButton *boardEditDropButton() const { return m_boardEditDrop; }

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;
    /** A theme change re-colours the cue page's drop area. */
    void changeEvent(QEvent *ev) override;

private:
    /** A cue's target moves (showtreetargetmoves.cpp). */
    void addMoveRows(QTreeWidgetItem *cueItem, quint32 cueId, const QBrush &grey);
    /** Where the targets that cues move stand, and what they are called. */
    QString movesSignature() const;
    QString m_movesSig;
    QTreeWidgetItem *findMove(quint32 cueId, quint32 targetId) const;
    /** The targets of the move rows selected under cue @p cueId. */
    QList<quint32> selectedMoves(quint32 cueId, bool ownOnly) const;
    void fillMoveMenu(class ContextMenu &menu, QTreeWidgetItem *item);
    /** The page of a move row: its track on the stage, whose end is dragged. */
    QWidget *makeMovePage(QWidget *parent);
    void showMovePage(quint32 cueId, quint32 targetId);
    /** One line on a follow spot's layer whose subject its cue moves, with a
     *  link to the move. Other layers say nothing: the move is the target's. */
    void showLayerMoves(quint32 cueId, quint32 layerId);
    /** Which lights follow @p targetId in cue @p cueId, or that none does. */
    QString followersText(quint32 cueId, quint32 targetId) const;
    /** What the picture says about @p targetId's move in cue @p cueId. */
    QString moveText(quint32 cueId, quint32 targetId) const;
    void goToMove(const QString &link);
    QWidget *m_movePage = nullptr;
    QLabel *m_moveTitle = nullptr;
    /** "Target Announcer To": the marks and the stage areas. */
    void fillMoveToMenu(QMenu *menu, quint32 cueId, quint32 targetId);
    QPushButton *m_moveTo = nullptr;
    QLabel *m_moveText = nullptr;
    class TargetTracksView *m_moveView = nullptr;
    QLabel *m_layerMoves = nullptr;

private slots:
    void slotTreeSelectionChanged();
public:
    /** Where the words start in a numbered name ("1.2.0 Chorus" -> 6,
     *  "01-02.03-Chorus" -> 9); 0 when it has no leading number. */
    static int wordsStart(const QString &name);
    /** Blind went on or off: the badge and the lines that name it follow. */
    void blindChanged() { slotPreviewChanged(); }
private slots:
    /** A cue the user picked (docs/design/LIVE_BLIND.md): the latest
     *  action wins over a run's hold. */
    void pickCurrentCue();
    /** Shift + Back: the list's first cue selected (Design, list stopped). */
    void listWentToStart(quint32 chaserId);
    void slotPreviewChanged();
    void slotTreeContextMenu(const QPoint &pos);
    void slotLibraryContextMenu(const QPoint &pos);
    void slotCueEdited();
    void slotListModeChanged(int index);
    void slotListBaseChanged(int index);
    void slotCueBaseToggled(bool on);
    void slotCueMixToggled(bool on);
    void slotCueSkipToggled(bool on);
    void slotCueNoMibToggled(bool on);
    int tcFps() const;
    void slotCueTimecodeEdited();
    /** Called At (Rehearse a list, REHEARSAL_MODE.md A): typed */
    void slotCueCalledAtEdited();
    void slotCueTimecodeLearn();
    void slotListFollowTimecodeToggled(bool on);
    void refreshFocusCallState();
    void slotListMibChanged(int index);
    void slotLayerReleaseToggled(bool on);
    void slotCommandEntered();
    void slotFilterChanged(const QString &text);
    /** Keeps which of the Library's headings are closed */
    void noteShutLibrarySections();
    void slotTreeChanged();
    void reloadLibrary();
    QString targetSignature() const;

private:
    /** The groups selected in the Library, in order, each once. */
    QList<quint32> selectedLibraryGroups() const;
    /** Select (only) the Library's rows of @a groupIds, their folders
     *  opened, the first scrolled to. Returns how many groups. */
    int selectLibraryGroups(const QList<quint32> &groupIds);
    /** The same for rows of any kind: kind and id. */
    int selectLibraryRows(const QList<QPair<int, quint32> > &rows);
    void buildTree();
    void updateInspector();
    void updateButtons();
    void showCuePage(const ShowTree::CueList &list, int index);
    /** The cues to show on one page: two or more selected, all cues or all
     *  hits, the current one among them; else none. */
    QList<quint32> cuesForOnePage() const;
    void showLayerPage(const ShowTree::CueList &list, int index, const ShowTree::Layer *own,
                       const ShowTree::ResolvedLayer *resolved);
    /** Several layers selected: one page editing them together. */
    void showMultiLayerPage(const QList<QPair<quint32, quint32>> &layers);
    /** Whether (@a cueId, @a layerId) is one of several edited together. */
    bool isMulti(quint32 cueId, quint32 layerId) const;
    /** Run @a one on every layer edited together (one undo step, @a label),
     *  or only on (@a cueId, @a layerId) when it isn't one of them. */
    bool forEachEdited(quint32 cueId, quint32 layerId, const QString &label,
                       const std::function<bool(quint32, quint32)> &one);
    /** @a target: a carried-in layer's (set on it makes it the cue's own);
     *  @a rowTarget: the row's layer, own or not (for "Update cue X"). */
    void attributeMenu(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                       const ShowTree::Target &rowTarget, const QString &key, const QPoint &globalPos);
    /** The look row's menu into @p menu: this row's own items (Set to ▸,
     *  None (off here), Clear (inherit), ...) on top, then the canon's menu
     *  for the palette set there (ContextMenus::palette) */
    void fillAttributeMenu(QMenu *menu, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                           const ShowTree::Target &rowTarget, const QString &key);
    /** Copy Colour to Cues… on a look row (copyLookToCues()). Greyed with the
     *  reason where the look isn't set; \a source: the cue it comes from. */
    void addCopyLook(ContextMenu &menu, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                     const QString &key, const QString &source = QString());
    /** The command line, waiting for a y or n (or not). */
    void showCommandAsking();
    /** The look row's Delete, at the bottom of its menu: takes @p key out of
     *  the layer (or of every selected one). Greyed with the reason when it
     *  isn't set there; @p source: the cue it comes from, if any. */
    void addDeleteLook(ContextMenu &menu, quint32 cueId, quint32 layerId, const QString &key,
                       const QString &source = QString());
    void includesMenu(QMenu *menu, quint32 cueId);
    /** A line's Spread / Grouping / Cross (D16): submenus that set them on
     *  the layer (or the carried-in @a target, or the cue). */
    /** The rows under an effect on the layer page (EffectRows), from grid
     *  row @a row; returns the next free row. */
    int addEffectRows(int row, quint32 cueId, quint32 layerId,
                      const ShowTree::Target &target, const ShowTree::ResolvedLayer &rl, const QString &key);
    /** The value column of effect row @a r: its text, and grey italic when
     *  it isn't this cue's own. A list beside it (@a list) says the value. */
    void showEffectRowValue(QLabel *value, const EffectRows::Row &r, bool list);
    /** A gesture moved settings of effects @a palettes: their rows here show
     *  the new values where they are, the page is not rebuilt. False when
     *  that isn't enough (another page, a row that comes, goes or greys). */
    bool refreshEffectRows(const QList<quint32> &palettes);
    /** Shadow's Mark row, as @a r says it, in the control @a mark made by
     *  effectRowControl() for cue @a cueId: its words, and whether anybody
     *  can be moved. */
    void showShadowMark(QWidget *mark, const EffectRows::Row &r, quint32 cueId);
    /** Its mark for a shadow @a heightCm high, while the Shadow Height
     *  slider of effect @a key still moves. */
    void liveShadowMark(const QString &key, double heightCm);
    /** Somebody moved on the plot: the marks on the page go by it. */
    void refreshShadowMarks();
    /** Whether Shadow's Move ... There moves somebody in cue @a cueId only,
     *  not at home: not in a show with no Blocking, where a move of one cue
     *  would have no row, button or set to see or undo it by. */
    bool movesInCue(quint32 cueId) const;
    /** Shadow's Move ... There: target @a targetId onto the mark in cue
     *  @a cueId, else its home (movesInCue()). One undo step. */
    bool moveOntoMark(quint32 cueId, quint32 targetId, const QVector3D &mark);
    /** The widget an effect row of kind scope / fork / Front and Behind /
     *  Starts from / Mark shows in its value column (null: a plain row). */
    QWidget *effectRowControl(const EffectRows::Row &r, quint32 cueId, quint32 layerId,
                              const ShowTree::Target &target, const QString &key);
    /** Where a change to effect palette @a paletteId on the layer page goes
     *  (the page's This cue / Everywhere; a one-off: this cue). */
    EffectRows::Scope effectScope(quint32 paletteId) const;
    /** Keep what a live effect slider is still playing (before an undo). */
    void commitEffectSliders();
    /** An effect setting's ⋯: values across its range, a typed value, back
     *  to its default. */
    void effectParamMenu(QMenu *menu, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                         const QString &key, const EffectScript::ParamDef &def, double now);
    /** A line's Spread / Grouping / Cross ⋯ (@a onlyKey: one row's), or
     *  the cue's Line ⋯ (empty: a submenu each), by the canon
     *  (ContextMenu): all the row's own, filed on top -- its values (in
     *  Title Case), Clear (inherit), Save as Formation…. With @a onlyKey
     *  Formation: Set to ▸ its palettes, Clear (inherit), Save as
     *  Formation…. */
    void lineParamMenu(QMenu *menu, quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                       const QString &onlyKey = QString());
    /** Save as Formation… into @a menu: the layer's (or the cue's) own
     *  Spread / Grouping / Cross kept as a Formation palette it then uses;
     *  greyed, saying why, when none is set here. */
    void addSaveAsFormation(QMenu *menu, quint32 cueId, quint32 layerId, const ShowTree::Target &target);
    void updateIncludeButtons();
    /** The cue list the selection is in (invalid: none). */
    quint32 currentListId() const;
    bool eventFilter(QObject *obj, QEvent *ev) override;
    /** Esc that nothing took: the docked Workbench backs out (to the page:
     *  ↩ Show Tree), else the Look Editor under the page closes. And Return
     *  in a field of the page: back to the tree. */
    void keyPressEvent(QKeyEvent *ev) override;
    /** @a w is a field of the page (a name, a time) with a value it can take:
     *  Return there gives the keyboard back to the tree. */
    bool isPageField(const QWidget *w) const;
    /** Esc's first job: the docked Workbench backs out a level, else the
     *  Look Editor closes. False: nothing to back out of. */
    bool backOutOneLevel();
    /** Set @a look on the layer, on the carried-in @a target, or the cue. */
    bool applyLook(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                   const ShowTree::Look &look);
    quint32 inlinePalette(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                          QLCPalette::PaletteType type, const QVariantList &values, const QString &value);
    /** The palette playing exactly @a values to reuse, else inlinePalette(). */
    quint32 valuePalette(quint32 cueId, quint32 layerId, const ShowTree::Target &target,
                         QLCPalette::PaletteType type, const QVariantList &values, const QString &value);
    bool askRecordSource(quint32 cueId, const QList<RecordSource> &choices, RecordSource *chosen,
                         bool *dontAsk);
    QString lookText(const ShowTree::Look &look) const;
    QString originText(const ShowTree::ResolvedValue &value) const;
    /** Where a carried-in layer (or one of its values) came from, by
     *  its cue, wherever that cue is ("tracked from 1 One"). */
    QString carriedOrigin(ShowTree::Origin origin, quint32 fromCue) const;
    /** A carried-in layer, for a tooltip or the cue page: its name and
     *  where it came from, then each value ("    Colour: Blue"), with its
     *  own origin when that is another cue. */
    /** A carried layer's span (Q222): "Set in 1.1.1 Setup · tracking 3 cues · ends after 1.1.5". */
    QString trackSpanText(const ShowTreeController::TrackSpan &span) const;
    QString carriedDetail(const ShowTree::ResolvedLayer &layer) const;
    /** The tree's columns: the names get all but the badge column. */
    void fitTreeColumns();
    /** The info and F columns' widest texts, measured when the tree is
     *  built (and when the review marks change F): fitTreeColumns() runs on
     *  every resize and doesn't walk the tree. */
    void measureInfoColumn();
    QString paletteName(quint32 id) const;
    /** A palette's stored value, raw: "DMX 128", "#FF8800", "45°" (empty
     *  for one that has none to say: an aim, an effect, a gobo by name). */
    static QString rawPaletteText(const class QLCPalette *p);
    /** At Advanced, @p look's palettes' raw values (Q343); empty otherwise. */
    QString rawLookText(const ShowTree::Look &look) const;
    /** The Look Editor changed @a paletteId (@a full: its name/icon too). */
    void paletteEdited(quint32 paletteId, bool full);
    void noteRecent(int kind, quint32 id, const QString &label = QString());
    QTreeWidgetItem *findItem(quint32 id, quint32 cueId) const;
    void saveExpanded();
    /** Preview the selected cue (Design mode, tab on screen), else stop. */
    /** @a pick: the cue is newly picked (ShowTreeController::pickCue()),
     *  started once here rather than picked and then previewed again. */
    void syncPreview(bool pick = false);

    // Play / Solo on the cue and layer pages (showtreeplay.cpp)
    /** A page's Play / Stop and Solo row; @a prefix names them
     *  (prefix + "Play", prefix + "Solo"). */
    QWidget *makePageRig(QWidget *parent, const QString &prefix);
    /** The pages' Play / Solo say what plays (Design), greyed in Operate;
     *  the context bar (C) says what is in edit and what is on stage. */
    void updatePageRig();
    /** C: the words of the bar's EDITING line, its role and the STAGE line
     *  (empty: the stage shows what is in edit). */
    QString contextEditingText() const;
    QString contextKindText() const;
    QString contextStageText(quint32 *stageCue = nullptr) const;
    QString contextInfoText() const;
    /** The page bar's ⓘ, as the page is now. */
    void refreshPageInfo();
    /** @p title as the first row of a page, with an ⓘ at its end for how the
     *  page works: its tooltip, shown on a click too. Returns the ⓘ. */
    QToolButton *addPageTitle(QFormLayout *form, QLabel *title, const QString &name);
    static QString cuesText(int count);         //!< "1 cue", "12 cues"
    static QString hitsText(int count);
    int contextEditingRole() const;
    /** The badge beside the cue in edit: "EDITING", and where it shows.
     *  BLIND only while Blind is on (OnView::blindOn()). */
    QString contextEditingBadge() const;
    /** The strip over the command line while a change is tried, not recorded
     *  (`try`): what it is, where it shows, Keep and Let Go. */
    QWidget *makeTryBar();
    void updateTryBar();
    /** The try is over: said, unless the command that ended it says so. */
    void sayTryEnded();
    void sayLetGo();
    /** Lets go of what is tried (Esc); false when nothing is. */
    bool letGoOfTry();
    QWidget *m_tryBar = nullptr;
    QLabel *m_tryText = nullptr;
    QString m_triedOn;              //!< the number of the cue tried on; empty: nothing is
    QString m_tryEndedOn;           //!< for sayLetGo(); empty: said
    QString m_tryEndedOver;         //!< the row when it ended: the try's own words
    bool m_tryEndSaid = false;      //!< try off, keep, undo: their own answer
    void pagePlayClicked();
    /** The page's Replay: the whole cue, on a layer's page too (his pick,
     *  2026-12-23: "replay should [be] cue level"). */
    void pageReplayClicked();
    /** A board's Replay key: the button, on the cue last picked when a song
     *  or a list is selected now (the key is lit for it). */
    void boardReplay();
    /** Replay the cue selected, or only its layer @a layerId; docked, in
     *  the Workbench. */
    /** @a reason: why there was nothing to replay goes there, not in a tooltip. */
    void replayPicked(bool layerOnly, QString *reason = nullptr);
    /** `replay` typed: why not ("" ok). */
    QString replayTyped(bool layerOnly);
    void pageSoloToggled(bool on);
    /** Solo armed on cue @a m_soloCue: the selected layer of it plays
     *  alone (ShowTreeController::setPreviewSolo); left with the cue. */
    void syncSolo(quint32 cueId);

    Doc *m_doc = nullptr;
    /** The Doc's; guarded, so a hide event during teardown (the Doc gone
     *  first) finds it null instead of freed. */
    ShowTreeByHand m_st;                //!< what is changed through it asks first in Operate

    QToolButton *m_newProduction = nullptr;
    QAction *m_importAction = nullptr;          ///< Upgrade This Show… on the bar (Q90)
    QAction *m_newProductionAction = nullptr;   ///< on the bar while there's no production (Q96)
    QToolButton *m_newList = nullptr;
    QToolButton *m_newCue = nullptr;
    QToolButton *m_addLayer = nullptr;
    QToolButton *m_delete = nullptr;
    QToolButton *m_undo = nullptr;
    QToolButton *m_redo = nullptr;
    QToolButton *m_import = nullptr;
    QToolButton *m_record = nullptr;
    QToolButton *m_merge = nullptr;
    QLabel *m_hint = nullptr;
    QString m_lastDropFailure;      //!< why the last refused drop did nothing
    struct StepOffer
    {
        quint32 cue = ShowTree::invalidId();
        quint32 layer = ShowTree::invalidId();
        QList<quint32> colours;
    } m_stepOffer;                  //!< Step Between offered after a second colour's drop
    QToolButton *m_previewPlay = nullptr;   //!< RC8: Play over a running show
    QList<QToolButton *> m_pagePlay;        //!< the cue and layer pages' Play / Stop
    QList<QToolButton *> m_pageSolo;        //!< ...and their Solo
    QList<QToolButton *> m_pageReplay;      //!< ...and their Replay
    bool m_previewStopped = false;          //!< Stop pressed: held until Play or another cue
    /** C: one bar per page (cue, layer): what is in edit, the preview's
     *  place, Play / Solo, and the STAGE line under it. */
    struct ContextBar
    {
        QWidget *box = nullptr;
        QWidget *bar = nullptr;
        QHBoxLayout *row = nullptr;
        QLabel *editing = nullptr;
        QLabel *name = nullptr;
        QLabel *kind = nullptr;
        QToolButton *info = nullptr;
        QToolButton *onStage = nullptr;
        QToolButton *screens = nullptr;
        QToolButton *stage = nullptr;
        QWidget *hits = nullptr;
        QLayout *hitsFlow = nullptr;
    };
    QList<ContextBar> m_contextBars;
    /** The cue in edit's hits, a button each on the context bars. */
    void updateHitButtons();
    /** The key that fires the next hit (ControlMap's Fire Hit job), as its
     *  board prints it ("DROP"); empty: no key has the job. */
    QString fireHitKey() const;
    QStringList m_hitButtonsSig;
    quint32 m_soloCue = 0xFFFFFFFF;         //!< Solo armed on this cue (invalid: off)
    bool m_soloSet = false;                 //!< the controller's Solo is the pages' (not the pad walk's)
    QAction *m_previewPlayAction = nullptr; //!< ...its place on the bar

    QTreeWidget *m_tree = nullptr;
    QWidget *m_treePane = nullptr;              //!< the search field and m_tree
    QLineEdit *m_treeSearch = nullptr;
    QLabel *m_treeSearchNone = nullptr;         //!< "No match for ..." over the tree
    QTimer *m_treeSearchTimer = nullptr;        //!< the debounce
    bool m_searching = false;
    QSet<QString> m_searchOpen;                 //!< the rows open before the search, by key
    QList<QTreeWidgetItem *> m_searchHits;
    int m_searchAt = 0;
    void applyTreeSearch();
    void setupTreeSearch();
    QToolButton *m_needsWorkButton = nullptr;   //!< the filter, with how many there are
    QFrame *m_needsWorkBar = nullptr;           //!< shown while the filter is on
    QLabel *m_needsWorkLabel = nullptr;
    QToolButton *m_needsWorkPrevious = nullptr;
    QToolButton *m_needsWorkNext = nullptr;
    bool m_needsWorkOnly = false;
    QSet<quint32> m_needsWorkKept;              //!< cues listed since the filter went on
    QSet<QString> m_needsWorkShown;             //!< rows selected from elsewhere since, by key
    QSet<QString> m_needsWorkPassed;            //!< what was selected when it went on, by key
    void setupNeedsWorkBar(class QVBoxLayout *column);
    void updateNeedsWorkBar();
    void narrowToNeedsWork();
    bool noteNeedsWorkSelection();
    QSet<QString> selectedRowKeys() const;
    QList<QTreeWidgetItem *> needsWorkRows() const;
    static QString treeSearchKey(const QTreeWidgetItem *item);
    QSet<int> m_hiddenColumns;      ///< flag columns hidden from the header menu (Q104)
    int m_badgeWidth = 0;               //!< the badge column's width
    bool m_badgeChosen = false;         //!< ...set by hand: kept, even with nothing in it
    QString m_hazardKey;                //!< hazardKey() at the last build
    int m_infoNeeds = 0;                //!< the info column's widest text (measureInfoColumn())
    int m_flagsNeeds = 0;               //!< ...and the F column's
    /** Likewise for each times column (FadeInCol, HoldCol, FadeOutCol). */
    QHash<int, int> m_timesNeed;
    bool m_fittingColumns = false;

    // Inspector
    QStackedWidget *m_pages = nullptr;
    QLabel *m_emptyPage = nullptr;
    QWidget *m_listPage = nullptr;
    QScrollArea *m_listScroll = nullptr;   //!< the list page's scroll area, the page in m_pages
    /** P5: the production page (current, main list, timecode) and the
     *  header's switcher of the current production. */
    QWidget *m_prodPage = nullptr;
    QLabel *m_prodTitle = nullptr;
    QToolButton *m_prodAbout = nullptr;     //!< the page's ⓘ: how it works, off the page (UX-77)
    QPushButton *m_prodCurrent = nullptr;
    QComboBox *m_prodMainList = nullptr;
    QComboBox *m_prodTimecode = nullptr;
    QLabel *m_prodInfo = nullptr;
    QComboBox *m_production = nullptr;
    /** The header's "Production:" label and switcher, hidden with one
     *  production (Q75). */
    QWidget *m_productionBox = nullptr;
    /** One production (Q75): it plays on GO; no Current / Main list /
     *  switcher until a second one is added. */
    bool singleProduction() const;
    class MoveInBlackButton *m_moveInBlack = nullptr;
    void showProductionPage(quint32 productionId);
    void updateProductionSwitcher();
    /** The timecode choices: (label, universe) -- the show's, any, each universe. */
    QList<QPair<QString, qint32>> timecodeChoices() const;
public:
    QComboBox *productionSwitcher() const { return m_production; }
    /** Auto move-in-black (MIB) in the bar */
    class MoveInBlackButton *moveInBlackButton() const { return m_moveInBlack; }
private:
    QLabel *m_listTitle = nullptr;
    QToolButton *m_listAbout = nullptr;
    QComboBox *m_listMode = nullptr;
    QComboBox *m_listBase = nullptr;
    QLabel *m_listInfo = nullptr;
    QWidget *m_cuePage = nullptr;
    /** Several cues (or hits) selected: one page for all of them. */
    SeveralCuesPage *m_several = nullptr;
    QLineEdit *m_cueNumber = nullptr;
    QLineEdit *m_cueName = nullptr;
    /** The cue's own note and its Needs work: under the page, over the notes
     *  added to it, whichever tab is up (ShowNotesPane::setCueRow()). */
    QWidget *m_cueNoteRow = nullptr;
    void syncCueNoteRow();
    NoteEdit *m_cueNote = nullptr;
    QComboBox *m_cueMode = nullptr;
    QCheckBox *m_cueBase = nullptr;
    QCheckBox *m_cueMix = nullptr;
    QCheckBox *m_cueSkip = nullptr;
    /** Q328: Fast -- no double-GO guard after the cue (ShowTree::Cue::fast). */
    QCheckBox *m_cueFast = nullptr;
    /** Board Q402: "Spotter may resume" (ShowTree::Cue::spotterResume),
     *  shown on a cue that fires a Burst hazard. */
    QCheckBox *m_cueSpotterResume = nullptr;
    /** Crew calls (docs/design/CREW_CALLS.md): the cue's calls in a line
     *  and Calls… (CueCallsDialog), in the Cueing row. */
    class FieldRow *m_cueCallsRow = nullptr;
    QPushButton *m_cueCallsEdit = nullptr;
    class QLabel *m_cueCalls = nullptr;
    /** Board Q404 B: "Burst limit" (ShowTree::Cue::burstLimit) */
    QDoubleSpinBox *m_cueBurstLimit = nullptr;
    /** Hazard workflow H1: the spotters this cue needs (the union of the
     *  lists of the hazards it fires), derived, never typed */
    QLabel *m_cueSpotters = nullptr;
    /** 0.4: a hit's Override (ShowTree::Cue::override). */
    QCheckBox *m_hitOverride = nullptr;
    /** Q38: "Don't move in black into this cue"; the list's Move in black. */
    QCheckBox *m_cueNoMib = nullptr;
    /** Q211: the cue's blocking (docs/design/BLOCKING.md): tracks, Default
     *  or a set, with New... and Rename... beside it. */
    class FieldRow *m_cueBlockingRow = nullptr;
    QComboBox *m_cueBlocking = nullptr;
    QPushButton *m_cueBlockingRename = nullptr;
    QPushButton *m_cueBlockingNew = nullptr;
    void fillCueBlocking();
    QWidget *m_cueTcRow = nullptr;          //!< "At timecode": the field and Learn
    /** "Called at" (Timing tab): when Rehearse calls the cue (Cue::calledAt) */
    class QLineEdit *m_cueCalledAt = nullptr;
    QLineEdit *m_cueTc = nullptr;
    QPushButton *m_cueTcLearn = nullptr;
    QCheckBox *m_listFollowTc = nullptr;
    QCheckBox *m_cueNeedsWork = nullptr;
    /** The cue page's Focus ▾ (board Q149), filled as it opens. */
    void fillCueFocusMenu(QMenu *menu);
    /** What a venue focus cue is, and where its focus calls have got to. */
    class QLabel *m_cueFocusState = nullptr;
    QComboBox *m_listMib = nullptr;
    /** The pages' Text colour buttons (Colour ▸ menus). */
    QToolButton *m_cueColour = nullptr;
    QToolButton *m_listColour = nullptr;
    /** What a Text colour button shows: @a own, else (dimmed) @a inherited. */
    void showColourButton(QToolButton *button, const QString &own, const QString &inherited);
    QListWidget *m_cueIncludes = nullptr;
    QToolButton *m_includeAdd = nullptr;
    QToolButton *m_includeRemove = nullptr;
    QToolButton *m_includeUp = nullptr;
    QToolButton *m_includeDown = nullptr;
    QDoubleSpinBox *m_cueFadeIn = nullptr;
    QDoubleSpinBox *m_cueFadeOut = nullptr;
    QComboBox *m_cueCurve = nullptr;    //!< the fades' curve (FadeShape)
    QDoubleSpinBox *m_cueHold = nullptr;
    QWidget *m_cueFollowRow = nullptr;
    /* Then (showtreelink.cpp): the cue after this one -- the next, another
       (Link), or back round to an earlier one (Loop). */
    void buildCueThenRow(QWidget *inner);
    void showCueThen(const ShowTree::CueList &list, int index);
    void commitCueThen();
    FieldRow *m_cueThenRow = nullptr;
    QComboBox *m_cueThen = nullptr;
    QComboBox *m_cueThenCue = nullptr;
    QSpinBox *m_cueThenTimes = nullptr;
    QLabel *m_cueThenHint = nullptr;
    QComboBox *m_cueFollowMode = nullptr;
    QDoubleSpinBox *m_cueFollowSecs = nullptr;
    void syncCueFollow();
    /** The Hold box as a cue keeps it, and a cue's (or hit's) in the box. */
    uint holdOnPage(const ShowTree::Cue &c) const;
    void showHoldOnPage(const ShowTree::Cue &c);
    /** P6: a sub-cue's advance (Sub GO / Auto-follow + wait); a cue's
     *  sub-cues line (+ Sub-cue). */
    QComboBox *m_cueAdvance = nullptr;
    QDoubleSpinBox *m_cueWait = nullptr;
    /** Q60: a time typed (or stepped) on the cue page and not yet applied
     *  -- for m_pageCue. Applied before the page shows anything else, so a
     *  click on another cue keeps it; Esc in the field puts it back. */
    bool m_cueTimesDirty = false;
    bool m_cueWaitDirty = false;
    bool m_committingTimes = false;
public:
    /** Q60: apply the cue page's typed times to the cue it shows (true:
     *  something was applied). Done before a click in the tree, before the
     *  page changes, and on Return / focus out. */
    bool commitPendingCueEdits();
private:
    /** Esc in a time field: back to the cue's own value, nothing applied. */
    void revertCueTimes();
    QWidget *m_cueAdvanceRow = nullptr;
    QLabel *m_cueSubCues = nullptr;
    /** 0.7: a cue's sub-cues "At the end" -- Stop / Loop to S1 -- on the
     *  cue's page and each sub-cue's, beside Advance. */
    QComboBox *m_subEnd = nullptr;
public:
    /** "Make 4 a step of its own" on the cue on the page (or a sub-cue's
     *  cue): an older show's cue whose first sub-cue plays with GO. The
     *  hint says what changed, or why not. */
    bool makeCueOwnStep();
private:
    QToolButton *m_newSubCue = nullptr;
    QToolButton *m_newHit = nullptr;
public:
    /** + Sub-cue: a sub-cue of the selected cue (after the selected
     *  sub-cue). Its id (invalid: none). */
    quint32 newSubCue();
    /** What Make Sub-cues / Make Main Cues would do with the selection
     *  around cue @a cueId (the right-clicked or current one). */
    struct CueConvertPlan
    {
        bool offered = false;                       //!< an item at all
        bool toMain = false;                        //!< sub-cues -> main cues
        QList<quint32> ids;                         //!< what moves
        quint32 parent = ShowTree::invalidId();     //!< demote: under this cue
        QString text;                               //!< the menu item's words
        QString why;                                //!< empty: it can
    };
    CueConvertPlan cueConvertPlan(quint32 cueId) const;
    /** Make Main Cues (the selected sub-cues) or Make Sub-cues: two or more
     *  cues selected, the 2nd..Nth under the first; one, under the cue
     *  before it. ShowTreeController::makeInlineCues() / makeSubCues(),
     *  what happened (or why not) said in the hint line. @a toMain: the
     *  direction asked for (⌘[ / ⌘]); -1 either, as the selection says.
     *  @a cueId: the right-clicked cue (invalid: the current one). */
    bool convertSelectedCues(int toMain = -1, quint32 cueId = ShowTree::invalidId());
private:
    QLabel *m_cueLooks = nullptr;
    QListWidget *m_cueLayers = nullptr;
    /** "No layers yet": a cue with none says where they come from. */
    QLabel *m_cueNoLayers = nullptr;
    /** "4 layers here, 4 tracked in ▸": the list above, folded. */
    class LayersFold *m_cueLayersFold = nullptr;
    /** The cue whose Layers line `open` or `close` set; on the next cue's
     *  page it is as it was left. */
    quint32 m_cueLayersPeek = 0xFFFFFFFF;
    /** The list, its folded line or the empty cue's one, as they now are. */
    void showCueLayers();
    QLabel *m_cueNext = nullptr;
    QLabel *m_cueTracked = nullptr;     //!< what tracks in, value by value
    QWidget *m_layerPage = nullptr;
    QLabel *m_layerTitle = nullptr;
    QLabel *m_layerContents = nullptr;
    QCheckBox *m_layerRelease = nullptr;
    /** The "This cue" strip under Play / Solo: what the layer does in this
     *  cue (Release), apart from the preview's tools. */
    QWidget *m_layerThisCue = nullptr;
    ShowTree::Target m_layerReleaseTarget;     //!< a carried-in layer's, for Release
    QGridLayout *m_rows = nullptr;
    QWidget *m_rowsHost = nullptr;
    QStringList m_rowText;
    QString m_layerLacks;       //!< what no light in the open layer can do: the ⓘ's words
    /** The layer page's effects as shown, for refreshEffectRows(). */
    struct EffectRowWidgets
    {
        QPointer<QLabel> value;
        QPointer<QWidget> live;         //!< the slider or the list
        QPointer<QToolButton> more;
        QPointer<QWidget> mark;         //!< Shadow's Mark: its words and Move ... There
        int text = -1;                  //!< its line in m_rowText
    };
    struct EffectBlock
    {
        ShowTree::ResolvedLayer layer;
        QString key, carried;
        QList<ShowTree::Target> span;
        quint32 cueId = ShowTree::invalidId();
        quint32 palette;
        QList<EffectRows::Row> rows;
        QList<EffectRowWidgets> widgets;    //!< one per row; empty where folded away
        QPointer<class MoreFold> fold;
        int foldText = -1;
        bool tuneOpen = true;
    };
    QList<EffectBlock> m_effectBlocks;
    QTimer *m_gestureTimer = nullptr;   //!< a gesture at rest: the page again
    /** Effect palettes whose settings the layer page changes Everywhere
     *  (the rest: This cue, the default), as last chosen on its row. */
    QSet<quint32> m_effectEverywhere;
    /** A live effect slider is moving on a copy it made for this cue: the
     *  tree's change is shown once it lets go (the page would go under it). */
    bool m_holdEffectRows = false;
    bool m_heldTreeChange = false;
    /** The bands behind the layer page's sections (attributesections.h). */
    AttributeSections::Bands *m_bands = nullptr;
    /** The layer page's rows taken down, their sections and stretches too. */
    void clearAttributeRows();
    /** The title cell of @a key's row on the layer page: a new section's
     *  title (its icon, bold, its band begun -- after a header row of its
     *  own when its rows are all children, which moves @a row on), else
     *  @a label, inset when it is a child. @a section: the section open
     *  (-1: none yet). */
    QWidget *sectionTitleCell(int &row, const QString &key, QLabel *label, int &section);
    /** The layer page's line on where lights that can't move point, with a
     *  link that shows them on the plot (LayerReach::whereFixed()): the
     *  Position row itself where nothing in the layer moves (@p ownRow),
     *  else a line under it. False when nobody can say. */
    bool addFixedRow(int &row, const ShowTree::Target &target, const QList<quint32> &fixed, bool ownRow,
                     int *section = nullptr);
    /** What none of @p target's lights has (@p keys): kept for the page's ⓘ
     *  and the Contains line's hover. A line on the page only for lights whose
     *  definition is missing (@p unknown). */
    void addLackingRow(int &row, const QStringList &keys, const ShowTree::Target &target, const QList<quint32> &unknown);
    QPointer<LinePlanWindow> m_planWindow;   //!< the pop-out of the strip and plan
    bool m_planFed = false;                  //!< this inspector pass fed it a line aim

    LookEditor *m_lookEditor = nullptr;
    /** The cue selected when its palette was opened (invalid: none was). */
    quint32 m_paletteCue = ShowTree::invalidId();
    /** Close it; the tree has the keyboard if it was in there. */
    void closePalettePage();
    /** Another cue is selected: the palette opened at the one before closes. */
    void leavePalettePage();

    // Library
    QLineEdit *m_filter = nullptr;
    QTreeWidget *m_library = nullptr;
    class ProgrammerStrip *m_programmerStrip = nullptr;
    QWidget *m_libraryPane = nullptr;       //!< filter, + Palette and m_library
    QSplitter *m_mainSplit = nullptr; //!< Library | tree | page
    QList<int> m_pendingSplit;  //!< the panes' shares, for the split's first real width (applyPendingSplit())
    QByteArray m_splitBeforeLend;
    // Folded away (showtreelibraryfold.cpp)
    QWidget *setupLibraryFold(QWidget *pane);
    void adoptShutLibrary(const QList<int> &sizes);
    bool endLibraryPeek();
    void foldLibrary(bool folded);
    void showLibraryFold();
    int libraryWidth(const QList<int> &sizes) const;
    static QList<int> withLibraryWidth(const QList<int> &sizes, int width);
    void setMainSizes(const QList<int> &sizes);
    void applyPendingSplit();
    void dockedSizesFollowLibrary();
    QWidget *m_libraryBody = nullptr;               //!< the open pane
    class FoldStrip *m_libraryStrip = nullptr;      //!< what is left of it, folded
    class FoldStrip *m_libraryFoldButton = nullptr;
    int m_libraryMinimum = 0;                       //!< the open pane's narrowest
    bool m_libraryFolded[2] = { false, false };     //!< as remembered: here, in Build
    bool m_libraryPeek = false;                     //!< folded, but open for a jump to it
    LibraryHost *m_libraryHost = nullptr;   //!< non-null while Build has the pane
    QList<QPair<int, quint32>> m_recent;
    QList<QPair<int, quint32>> m_pinned;
    /** Library folders open before a filter was typed (it opens more). */
    QSet<QString> m_openWithoutFilter;
    QSet<int> m_libraryShut;                //!< the Library's headings closed by hand, by their order
    bool m_filtering = false;

    QTimer *m_libraryTimer = nullptr;
    QString m_targetSig;   //!< ids, names and kinds of the Library's Targets: rebuild only when they change
    quint32 m_libraryList = 0xFFFFFFFF;    //!< the list "In this cue list" shows
    QStringList usageItems(int order, QString *header) const;
    /** The Library's rows hold their order while things are dragged from it,
     *  until another cue is picked (m_usageCue: the one they are held for). */
    QHash<QString, QList<QPair<int, quint32>>> m_usageOrder;
    quint32 m_usageCue = 0xFFFFFFFF;
    QList<QPair<int, quint32>> m_recentShown;
    bool m_recentHeld = false;
    bool m_libraryStale = false;            //!< a fresh order would differ from the one held
    bool m_libraryDropping = false;         //!< in dropMime(): what it selects is not a pick
    void releaseLibraryOrder(quint32 cue);
    /** Where the Library is scrolled to, by a row in it. */
    struct LibraryPlace
    {
        QList<QPair<int, QString>> path;
        int y = 0;
        int scroll = 0;
    };
    LibraryPlace libraryPlace() const;
    void keepLibraryPlace(const LibraryPlace &place);
    QString m_librarySection;               //!< the song section "In this song" shows (list:key; empty: none)

    // Command line, and opened, the terminal (showtreeterminal.cpp)
    class CommandTerminal *m_terminal = nullptr;
    /** Holds it under the Library and the tree while it is open. */
    class UnderPanes *m_terminalPlace = nullptr;
    /** The Library, the tree and the page are there: open, if it was. */
    void setupTerminal();
    /** Open at the start, as it was when the app quit. */
    void openTerminalAsLeft();
    bool m_terminalLater = false;
    /** Opens the command line to the terminal, or folds it. */
    void setTerminalOpen(bool open);
    void placeTerminal();
    /** Its own window (CommandTerminal::OwnWindow); null: never opened. */
    QPointer<QWidget> m_terminalWindow;
    QWidget *terminalWindow();
    /** What the empty line says; in the terminal, how an earlier one is had first. */
    QString basePlaceholder() const;
    /** An example of the help, or a line run before: in the line (help runs). */
    void typeExample(const QString &line);
    /** Up so many levels of the path, as cd .. does. */
    void goUp(int levels);
    /** The docked picker strip (Q61), its body and what Apply runs. */
    QWidget *m_picker = nullptr;
    class QLabel *m_pickerTitle = nullptr;
    class QHBoxLayout *m_pickerBody = nullptr;
    std::function<void()> m_pickerApply;
    std::function<void()> m_pickerCancel;  //!< a live preview's way back (not on Apply)
    QLineEdit *m_command = nullptr;
    /** Before the line: the production, cue list and song it is in. */
    class CommandPrompt *m_prompt = nullptr;
    /** The part of commandContext() that says where the line is. */
    ShowTreeCommand::Context placeContext() const;
    void updatePrompt();
    // Lights picked on the plot or in the Rig Overview (showtreelights.cpp)
    void setupPickedLights();
    /** Those the line is about, in Design; none: it is about what is selected. */
    QList<quint32> pickedLights() const;
    /** A letter on the plot or a rig view starts a line about them now. */
    bool takesLetters() const;
    /** In the prompt, after the cue; a layer's row gives way to its cue's. */
    void showPickedLights();
    /** Esc, `deselect`. False: none were picked. */
    bool letGoOfLights();
    /** @a r put lights on a group's layer: said, with the way to have it
     *  otherwise. */
    QString asGroupWords(const QString &line, const ShowTreeCommand::Context &ctx, const ShowTreeCommand::Result &r);
    void useJustTheLights();
    quint64 lastStep() const;
    /** A question that has more answers than y and n. */
    static QString choiceWords(const ShowTreeCommand::Result &r);
    QString m_lightsNamed;              //!< the lights in the prompt, as it says them
    QString m_asGroupLine;
    ShowTreeCommand::Context m_asGroupContext;
    quint64 m_asGroupStep = 0;
    QLabel *m_commandMsg = nullptr;
    /** What stands there goes with the next selection, command or this timer
     *  (F12): a command's error, or what an edit reached with nothing else to
     *  say (sayEdit()). */
    bool m_commandMsgError = false;
    /** Lines pasted: a ↵ for each end of line, and how many there are. */
    void countLines(const QString &text);
    QString m_linesSaid;
    bool m_runningLines = false;
    QTimer *m_commandMsgTimer = nullptr;
    void clearCommandError();
    /** `clear`, ⌃L: nothing in the terminal, and nothing over the command line but what waits for an
     *  answer. The show, and the lines run before, stay. */
    void clearCommandOutput();
    /** Another show is opened: the last answer was about the one before, and
     *  what waited for a yes there is not done here. What was typed and
     *  answered stays in the terminal's record. */
    void forgetCommandAnswer();
    /** UX-92: after a change made with the mouse, a key or a board, the line
     *  that would have made it stands by the command line ("Or type: skip
     *  1.0.5 thru 1.0.8", a link that puts it in), while the line is open. */
    void noteEdit(const QList<ShowTree::Production> &before);
    /** The other cues an edit reached (they track from it, include it or use
     *  its palette) are a count in the same row, "Also changed 22 other
     *  cues", and their names on its mouseover: before the line that would
     *  have made it, at the end of a typed line's answer, or by itself for a
     *  few seconds. Never over what waits for an answer. */
    void noteReached();
    void saySoon();
    void sayEdit();
    /** Those words for what was reached since the last time, "" for nothing;
     *  the names go in @a names. */
    QString reachedWords(QStringList *names);
    /** The row has a question, an offer or a proposal in it. */
    bool isCommandRowTaken() const;
    /** Drop it: the tree changed again, or a line was run. */
    void clearTyped();
    /** The line for the edit just made, where the tree doesn't say it: a
     *  renumbering changes many numbers and is one word. */
    void saySelected(const QString &line);
    /** " from 10 step 10": what differs from @a first and 1. */
    static QString renumberWords(int first, int start, int step);
    QList<ShowTree::Production> m_typedBefore;
    bool m_typedPending = false;
    QString m_typedSaid;                    //!< saySelected()'s, till it is shown
    bool m_inCommand = false;
    /** The rows the last line's answer is about (selectedRows()). */
    QList<quint64> m_answerRows;
    QList<quint64> selectedRows() const;
    /** The selection moved, not by the line: its last answer goes. */
    void dropPassedAnswer();
    QString m_typedLine;
    QString m_typedText;                    //!< as it stands there
    QList<ShowTree::Production> m_reachedFrom;  //!< the tree the last time it was said
    QList<quint32> m_reached;               //!< what plays something else since
    QString m_reachedText;                  //!< as it stands there: the mouseover is its
    bool m_reachedByLine = false;           //!< a typed line's, which has its own answer
    bool m_sayPending = false;
    QTextBrowser *m_commandHelp = nullptr;
    QToolButton *m_commandHelpButton = nullptr;
    ShowTreeCommand *m_commander = nullptr;
    /** The command line's front: every line runs through it (AI_ASSIST.md section 4). */
    class OperationRegistry *m_operations = nullptr;
    /** AI Assist in the command line (null without QLC_AI_ASSIST). */
    class AiCommandLine *m_ai = nullptr;
    /** Tab in the command line, and the list of choices it opens over it. */
    class CommandCompleter *m_completer = nullptr;
    /** The lines run before, and the keys that edit this one as a shell's do. */
    class CommandKeys *m_keys = nullptr;
    /** Clicks in the tree and the Library into a half-typed command. */
    class CommandClicks *m_clicks = nullptr;
    void setupCommandClicks();
    QString m_commandPlaceholder;       //!< the line's own, behind "y or n" while it asks
    RecordAsker m_recordAsker;
    Confirm m_confirm;
    DuplicateAsker m_duplicateAsker;
    RoomAsker m_roomAsker;
    RoomChoice askRoom(const QString &verb, const ShowTreeCommand::Room &room);
    /** Copies of @a cues after @a anchor (@a verb: paste, dup), asking for
     *  room first; empty: cancelled. @a said: how they went in, for the hint. */
    QList<quint32> pasteCuesAfter(const QString &verb, const QList<quint32> &cues, quint32 anchor, QString *said);
    /** The plan dialog of Convert to tracking and Tidy repeats: @a text,
     *  @a lines in a list (object name @a listName), Cancel and @a okText.
     *  True: accepted. */
    bool askPlan(const QString &title, const QString &text, const QStringList &lines, const QString &okText,
                 const QString &listName);
    FunctionOpener m_functionOpener;
    SheetRunner m_sheetRunner;
    ConverterRunner m_converterRunner;
    QFrame *m_bridgeBanner = nullptr;
    QLabel *m_bridgeText = nullptr;
    bool m_bridgeDismissed = false;
    QPushButton *m_listRestore = nullptr;
    /** Yes to @a question, asked in Operate before what can't be missed on
     *  stage (ShowTreeCommand::deleteQuestion()…); empty: nothing to ask. */
    bool sure(const QString &question, const QString &details = QString());
    bool confirm(const QString &title, const QString &text, const QString &details = QString(),
                 const QString &yes = QString());
    /** The reuse line's text for a layer (own, in cue @a cueId) or a cue. */
    QString reuseLine(quint32 cueId, quint32 layerId) const;
    void reuseLinkActivated(const QString &link);
    // ⌘N (showtreenewhere.cpp): what newHere() makes, worked out once for
    // the label and the doing.
    struct NewHerePlan;
    NewHerePlan planNewHere() const;

    // W3 (showtreeworkbench.cpp)
    struct WorkbenchDock;
    WorkbenchDock *m_wb = nullptr;
    /* A board writes into a cue (showtreeboardedit.cpp). */
    BoardCueEdit *boardCueEdit() const;
    QWidget *makeBoardEditBar(QWidget *parent);
    void setupBoardEdit();
    void setBoardOpenLayer(quint32 cueId, const ShowTree::Target &target);
    void boardEncoderTurned(int bank, int slot, int detents, bool fine);
    void refreshBoardEditLine();
    QWidget *m_boardEditBar = nullptr;
    QLabel *m_boardEditLine = nullptr;
    class QToolButton *m_boardEditDrop = nullptr;
    QString m_boardEditSaid;
    /** Each effect look's script|preset|WLED effect when last edited: a
     *  change is another effect picked, and its engine is made again. */
    QHash<quint32, QString> m_effectSignatures;
    /** The last cue picked: a selection restored to it is no new pick. */
    quint32 m_lastPickedCue = 0xFFFFFFFF;
    /** The cues selected (a layer's: its cue), each once, the latest last:
     *  where an undo that takes the selected one away goes back to. */
    QList<quint32> m_selectedBefore;
    /** What an undo finds, for selectAfterUndo(). */
    struct BeforeUndo
    {
        bool selected = false;      //!< a cue, or a row in one
        bool lastGone = false;      //!< the cue selected last was deleted
    };
    BeforeUndo beforeUndo() const;
    /** The row selected went with an undo (a copy, a new layer): the cue it
     *  was in, or the one selected before it, is selected again. So is a
     *  deleted cue the undo brought back. False: nothing to do. */
    bool selectAfterUndo(const BeforeUndo &before);
    /** The tree's selection moved while docked: the Workbench follows. */
    void workbenchFollowTree();
    QList<quint32> alsoSelectedLayers(quint32 cueId, quint32 current) const;
    void selectAlsoForWorkbench(quint32 cueId, const QList<quint32> &layers);
    /** The page (the inspector) lent to the docked Workbench's editor pane,
     *  for cue @a cueId's layer @a layerId / carried-in @a signature (none:
     *  the cue's page). */
    QWidget *lendInspector(quint32 cueId, quint32 layerId, const QString &signature,
                           const QList<quint32> &alsoLayers = QList<quint32>());
    void takeBackInspector();
    /** The docked Workbench's width beside the tree. */
    void fitDock();
    /** The Workbench selected a layer (or, none, the cue): the tree too,
     *  without the tree moving the Workbench in turn. */
    void selectForWorkbench(quint32 cueId, quint32 layerId, const QString &signature);
    /** Leaving / coming back to the tab while docked. */
    /** Dock the Workbench in place of the page (Build's, lent; or the
     *  tree's own), wired; nothing loaded yet. True: docked. */
    bool dockWorkbench();
    void suspendWorkbench();
    void resumeWorkbench();
    void destroyWorkbenchDock();
    QLabel *m_layerReuse = nullptr;
    QLabel *m_cueReuse = nullptr;
    QPushButton *m_listConvert = nullptr;
    QPushButton *m_listTidy = nullptr;
    QPushButton *m_listDetach = nullptr;
    QPushButton *m_listScript = nullptr;   // the calling script, from the list's page
    /** @a cues selected in the tree, the first the current one. */
    void selectCues(const QList<quint32> &cues);
    /** Run @a line with @a cues selected, whatever is, and leave the
     *  selection be: the page for several cues' way (UX-92). */
    bool runForCues(const QString &line, const QList<quint32> &cues);
    /** What a line came to, on the command line's message. */
    void showResult(const ShowTreeCommand::Result &result);
    /** A line that failed (@a r): the spell-check's correction goes in the
     *  line, else the assistant is asked (*sent). True: handled. */
    bool oneLineFallback(const QString &line, const ShowTreeCommand::Context &ctx, ShowTreeCommand::Result *r,
                         bool *sent);
    /** The one line's spell-check: what was typed, and what the line holds
     *  in its place (Esc puts it back). */
    QString m_suggestedFrom;
    QString m_suggestedLine;
    QList<quint32> m_expanded;
    quint32 m_pageCue = 0xFFFFFFFF;      //!< the cue the cue page shows
    bool m_reloading = false;
    bool m_renaming = false;
    bool m_restyleQueued = false;       //!< changeEvent(): a rebuild for the new theme is on its way
    int m_buildCount = 0;               //!< buildTree() calls (a test counts them: rows are patched, not reset)
    QList<QPair<quint32, quint32>> m_multi;
    bool m_applyingMulti = false;
    void slotTreeItemRenamed(QTreeWidgetItem *item, int column);
    bool m_inspectorUpdating = false;

    // R2: palettes in the Library
    QToolButton *m_newPalette = nullptr;
    bool m_paletteByType = true;
    bool m_libRenaming = false;
    quint32 m_libraryClip = 0xFFFFFFFF;     //!< Q215: the reusable cue copied in the Library
    QTreeWidgetItem *m_libRenameItem = nullptr;
    /** A palette the designer just saved: its name is opened to type after
     *  the next reloadLibrary(), whichever one comes last (board Q264). */
    quint32 m_libRenameAfterReload = 0xFFFFFFFF;
    void slotLibraryItemRenamed(QTreeWidgetItem *item, int column);
    /** The Look Editor's Used by line for @a paletteId. */
    void updateUsedBy(quint32 paletteId);
    void usedByLinkActivated(const QString &link);
    /** The Library's All → Palettes item for @a paletteId, selected. */
    void selectLibraryPalette(quint32 paletteId);
    /** + Palette's menu, by type: what Programming offers. */
    void fillNewPaletteMenu(QMenu *menu, const QString &folder);
    /** The Library's palette rows, under All. */
    void buildLibraryPalettes(QTreeWidgetItem *all, const std::function<QTreeWidgetItem *(QTreeWidgetItem *, int, quint32)> &add);

    // R3: the Looks section
    QFormLayout *m_cueForm = nullptr;
    // The cue page's tabs, wherever it shows (Edit | Tracking | Timing | Notes).
    class QTabBar *m_cueTabBar = nullptr;
    QHash<QWidget *, int> m_cueRowTab;          //!< a form row's field widget -> its tab
    QHash<QWidget *, bool> m_cueRowWanted;      //!< what the page wants of it, before the tab
    bool m_cueTabsFilter = false;               //!< more than one tab has something to show
    bool m_cueTabsSyncing = false;
    static int s_cueTab;                        //!< the last tab, for the session
    static QString cueTabName(CueTab tab);
    static QString trackedHtml(const QString &text);
    void registerCueTabs();
    void setCueRow(QWidget *w, bool wanted);
    bool inCueTab(QWidget *w) const;
    /* The Edit tab in rows (docs/design/CUE_PAGE_ROWS.md;
       showtreecuepage.cpp): an area each for the cue, its fades, the cueing,
       the blocking (m_cueBlockingRow) and the links, in one order at every
       level. */
    /** The areas and the fold under them; those with a line above. */
    void addCueAreas(QWidget *inner);
    /** Each field on its area, once all of them are made. */
    void layOutCueAreas();
    class FieldLabel *addCueField(FieldRow *row, const QString &name, QWidget *field, int width = 0);
    /** Show or hide a row, or a field of an area (an area with none goes). */
    void showCueField(QWidget *w, bool shown);
    QLabel *cueRowLabel(QWidget *w) const;      //!< a row's name, or a field's
    void nameCueAreas(bool hit);                //!< a hit's page: Hit, Firing
    FieldRow *m_cueAreaCue = nullptr;
    FieldRow *m_cueAreaFades = nullptr;
    FieldRow *m_cueAreaCueing = nullptr;
    FieldRow *m_cueAreaLinks = nullptr;
    QHash<QWidget *, FieldRow *> m_cueFieldRow; //!< a field -> the area it is on
    /* Redesign B (docs/design/STUDENT_CUE_PAGE.md): at Student the Edit tab
       is the cue's name, its timing and its lights; the rest is behind one
       closed "More Cue Settings" row, and Timing's rows are in it. */
    class MoreFold *m_cueMore = nullptr;
    QLabel *m_cueMoreLevel = nullptr;
    QHash<QWidget *, int> m_cueRowTabBase;      //!< their tabs, as built
    QSet<QWidget *> m_cueFoldRows;              //!< behind More Cue Settings (Student, Standard)
    bool m_cueStudent = false;
    bool m_cueFolded = false;                   //!< Student or Standard: Tune it rows behind the fold
    static bool s_cueMoreOpen;                  //!< the fold, for the session
    void applyStudentCuePage();
    bool foldsOnEdit(QWidget *w) const;
    /** D2: @p row's value is not its default on this cue: marked, counted. */
    void markCueRowSet(QWidget *row, bool set);
    bool cueRowResettable(QWidget *row) const;
    QSet<QWidget *> m_cueSet;                   //!< Tune it rows this cue sets (D2)
    bool cueRowShown(QWidget *w) const;
    void updateCueMore();
    void applyCueTabs();
    void updateCueTabTitles(int tracked, bool timing);
    QFormLayout *m_listForm = nullptr;
    QLabel *m_lookFiredBy = nullptr;
    QLabel *m_hitWhen = nullptr;        //!< a hit's place: when it fires (Q154)
    /** A hit's page: Assign to Control… / Trigger: <control>… (the same
     *  dialog, target and place as the right-click's). */
    QToolButton *m_hitLearn = nullptr;
    void refreshHitLearn(quint32 hitId);
    /** What Sub GO does here: a cue's page (its sub-cues, or its hits) and
     *  a hit's ("Sub GO fires this while cue 1.2 is live"); hidden when none. */
    QLabel *m_cueSubGo = nullptr;
    /** The Sub GO row (m_cueSubGo over m_cueSubGoHits), and on a cue with
     *  hits and no sub-cues a tick per hit: those Sub GO takes in turn
     *  (ShowTreeController::setHitsOnSubGo, an undo step each). */
    QWidget *m_cueSubGoRow = nullptr;
    QListWidget *m_cueSubGoHits = nullptr;
    bool m_cueSubGoFilling = false;
    void fillSubGoHits(const QList<quint32> &hits);

    /* "Controls here" (docs/design/CONTROL_MAP_PLACES.md A5;
       showtreecontrolshere.cpp): one read-only line on the page of a cue,
       a song and a cue list, naming each trigger that works there; a name
       opens the Control Map at its row. Hidden when there is none. */
    QLabel *m_cueControls = nullptr;
    QLabel *m_listControls = nullptr;
    QLabel *m_sectionControls = nullptr;
    QLabel *makeControlsHereLabel(QWidget *parent, const QString &objectName);
    /** Fills @a label for the place (ControlMap::PlaceScope @a scope, @a id,
     *  @a song) and shows or hides its row. True: it has something. */
    bool updateControlsHere(QLabel *label, int scope, quint32 id, const QString &song = QString());
    /** Each label again, for the place it shows (a trigger learned or removed). */
    void refreshControlsHere();
    void controlsHereLinkActivated(const QString &link);
    QPushButton *m_listVcPage = nullptr;
    QSet<QString> m_collapsedFolders;      //!< "listId:path" of look folders closed by hand
    /** Whether the selection is in a Looks section (its node, a folder, a
     *  look, a look's layer). */
    bool selectionInLooks() const;
    /** The production the selection is in (invalid: none). */
    quint32 currentProductionId() const;
    /** The place of the Hits row selected (any other row: the production). */
    HitPlace currentHitPlace() const;
    /** "1.1.2 Drop", "everywhere"; empty for the production. */
    QString hitPlaceText(const HitPlace &where) const;
    void showLooksPage(quint32 listId, const QString &folder, const HitPlace &where);
    void lookLinkActivated(const QString &link);
    /** "Move to folder" for looks @a lookIds of Looks section @a listId. */
    void lookFolderMenu(QMenu *menu, quint32 listId, const QList<quint32> &lookIds);

    /************************************************************************
     * Song sections and the numbering scheme (Q190, showtreesections.cpp)
     ************************************************************************/
public:
    /** Merge lists into one… for production @a productionId: @a listIds in
     *  that order (empty: asks which, every cue list ticked), then says what
     *  was renumbered or couldn't be kept. One undo step. */
    bool mergeListsIntoOne(quint32 productionId, const QList<quint32> &listIds = QList<quint32>());
    /** In place of the Merge dialog (tests): the lists, in order, to merge;
     *  empty cancels. */
    typedef std::function<QList<quint32>(quint32 productionId)> MergePicker;
    void setMergePicker(const MergePicker &picker) { m_mergePicker = picker; }
    /** Running order… for production @a productionId (0.3.1 ro): the songs
     *  in the order the Run and GO play them tonight, dragged, and the ones
     *  left out; no cue is renumbered. Asks (a dialog) unless @a order is
     *  given (tests); @a reset goes back to number order. */
    bool editRunningOrder(quint32 productionId, const QList<ShowTree::RunningSong> &order = QList<ShowTree::RunningSong>(),
                          bool reset = false);
    /** The dialog's rows as they stand when it is accepted (tests): in place
     *  of the dialog, edits the resolved order; null shows the dialog. */
    typedef std::function<QList<ShowTree::RunningSong>(const QList<ShowTree::RunningSong> &)> OrderPicker;
    void setOrderPicker(const OrderPicker &picker) { m_orderPicker = picker; }
    /** The section the selected row is (SectionNode), or the selected cue
     *  is in. False: none. */
    bool currentSection(ShowTree::Section *out) const;
    /** + Section for the list the selection is in (asks for a name unless
     *  @a name is given). The section's first cue. */
    quint32 newSection(const QString &name = QString(), bool ask = true);
private:
    void buildSectionPages();
    void updateNumberingRows(quint32 productionId);
    void updateListSectionHint(quint32 listId);
    void showSectionPage(quint32 listId, const ShowTree::Section &section);
    /** The rows' key for section @a s of list @a listId (expansion, SectionRole). */
    static QString sectionRole(const ShowTree::Section &s);
    static QString sectionKey(quint32 listId, const ShowTree::Section &s);
    QString currentSectionKey() const;
    MergePicker m_mergePicker;
    OrderPicker m_orderPicker;
    QPushButton *m_prodOrder = nullptr;
    QLabel *m_prodOrderInfo = nullptr;
    QComboBox *m_prodNumbering = nullptr;
    QLabel *m_prodNumberingHint = nullptr;
    QPushButton *m_prodMerge = nullptr;
    QPushButton *m_listAddSection = nullptr;
    QLabel *m_listSectionHint = nullptr;
    QWidget *m_sectionPage = nullptr;
    QLabel *m_sectionTitle = nullptr;
    QToolButton *m_sectionAbout = nullptr;
    QLineEdit *m_sectionName = nullptr;
    NoteEdit *m_sectionNote = nullptr;
    NoteEdit *m_listNote = nullptr;
    QCheckBox *m_sectionBlock = nullptr;
    QLabel *m_sectionInfo = nullptr;
    QPushButton *m_sectionRemove = nullptr;
    QPointer<CallingScriptView> m_scriptView;

    /************************************************************************
     * Timecode anchors (Q198, showtreetimecode.cpp): section starts, the
     * Logic marker import, ripple / stretch, Learn section starts
     ************************************************************************/
public:
    /** Import Logic markers… onto list @a listId's sections: the markers of
     *  the MIDI file at @a path (empty: asks for it), a preview through
     *  confirm(), then one undo step. */
    bool importLogicMarkers(quint32 listId, const QString &path = QString());
    /** Convert to section times… (asks through confirm()). */
    bool convertListToSectionTimes(quint32 listId);
    enum RippleMode { RippleInsert, RippleRemove, RippleStretch };
    /** The cue's Ripple timecode…: insert or remove @a ms at cue @a cueId,
     *  or stretch its section to @a ms. One undo step. */
    bool rippleCue(quint32 cueId, RippleMode mode, qint32 ms);
    /** Learn section starts on list @a listId from section @a fromSection:
     *  each learnTap() sets the next one (the button taps with the
     *  timecode coming in). */
    void startLearnSections(quint32 listId, int fromSection = 0);
    bool learnTap(qint32 ms);
    /** The section the next tap sets (empty: not learning). */
    QString learnSection() const;
    void stopLearnSections();
private:
    void buildTimecodeRows();
    void updateListTimecodeRows(const ShowTree::CueList &list);
    void updateCueTimecodeRows(const ShowTree::Cue &cue);
    void updateSectionTimecodeRows(quint32 listId, const ShowTree::Section &section);
    void timecodeMenu(QMenu *menu, quint32 cueId);
    void updateLearnButton();
    QWidget *m_listTcRow = nullptr;
    QPushButton *m_listTcConvert = nullptr;
    QPushButton *m_listTcMarkers = nullptr;
    QPushButton *m_listTcLearn = nullptr;
    QCheckBox *m_cueTcAnchor = nullptr;
    QLabel *m_cueTcBase = nullptr;
    QWidget *m_sectionStartRow = nullptr;
    QLineEdit *m_sectionStart = nullptr;
    QPushButton *m_sectionStartLearn = nullptr;
    QCheckBox *m_sectionFollow = nullptr;
    /** The Show timeline (docs/features/shows.md "Cues on the Show
     *  timeline"): where a list that follows timecode takes it from, and
     *  what a cue does to the timeline (Play / Stop / Jump to marker). */
    void buildTimelineRows();
    void updateListTimelineRows(const ShowTree::CueList &list);
    void updateCueTimelineRows(const ShowTree::Cue &cue);
    void fillCueTimelinePlaces();
    void applyCueTimeline();
    /** What Learn stamps for list @a listId now: the incoming timecode, or
     *  the Show timeline's playhead; false: none now. */
    bool learnPosition(quint32 listId, qint32 *ms) const;
    QComboBox *m_listTcClock = nullptr;
    QWidget *m_cueTlRow = nullptr;
    QComboBox *m_cueTlAction = nullptr;
    QComboBox *m_cueTlShow = nullptr;
    QComboBox *m_cueTlAt = nullptr;
    QWidget *m_cueTlWhere = nullptr;
    QLabel *m_cueTlNote = nullptr;
    quint32 m_learnList = 0xFFFFFFFF;
    int m_learnSection = -1;
    int m_learnCount = 0;
    qint32 m_learnLast = -1;

    /* A and B: the live cues, the tree's last touch, the popover. */
    QSet<quint32> m_liveCues;
    class StagePane *m_stagePane = nullptr;
    class QSplitter *m_pageSplit = nullptr;
    static bool m_screensOnly;
    int m_previewAutoRunning = -1;  //!< "auto": a list was running at the last look (-1: not looked)
    class QTimer *m_liveTimer = nullptr;
    qint64 m_treeTouchedAt = -1;
    /** Highlight, Flash and Park work on the lights of the layers picked. */
    void selectLayersLights();
    QStringList m_lightsOfLayers;   //!< the layer rows selectLayersLights() last read
    /** @a layer has a Colour and its lights no level at all in @a cue. */
    bool hasNoLevel(const ShowTree::ResolvedCue &cue, const ShowTree::ResolvedLayer &layer) const;
    void lookChipsFor(const ShowTree::ResolvedLayer &rl, bool tracked, QVariantList *chips,
                      QStringList *words, bool dark = false) const;
    void applyPopover();
    void refreshPopover();
    quint32 m_popCue = 0xFFFFFFFF;
    quint32 m_popLayer = 0xFFFFFFFF;
    ShowTree::Target m_popTarget;
    QString m_popKey;
    QColor m_popColour;
    QColor m_popWas;
    int m_popLevel = -1;
    int m_popLevelWas = -1;
    int m_popScope = ScopeThisCue;
    quint32 m_popShared = 0xFFFFFFFF;
    QString m_popSharedUse;
    QString m_popTracksTo;
    QPointer<QLabel> m_popNow;
    QPointer<QWidget> m_popSwatch;
    QList<QPointer<class QRadioButton>> m_popScopes;
};

/** @} */

#endif
