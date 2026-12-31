/*
  Q Light Controller Plus
  virtualconsole.h

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#ifndef VIRTUALCONSOLE_H
#define VIRTUALCONSOLE_H

#include <QKeySequence>
#include <QHash>
#include <QPointer>
#include <QWidget>
#include <QFrame>
#include <QList>

#include "vcproperties.h"
#include "doc.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class VirtualConsole;
class QActionGroup;
class QVBoxLayout;
class QScrollArea;
class VCDockArea;
class QKeyEvent;
class QToolBar;
class QToolButton;
class JumpSearch;
class VCWidget;
class VCFrame;
class QAction;
class KeyBind;
class QMenu;

/** @addtogroup ui_vc
 * @{
 */

class VirtualConsole final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(VirtualConsole)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    VirtualConsole(QWidget* parent, Doc* doc);
    ~VirtualConsole();

    /** Get the singleton instance */
    static VirtualConsole* instance();

    /** Match the main window's icon/text display preference
     *  (workspace/tabLabelMode) — mirrors Monitor::applyToolbarLabelMode(). */
    void applyToolbarLabelMode();

    Doc *getDoc();

protected:
    /** Create a new widget ID */
    quint32 newWidgetId();

protected:
    static VirtualConsole* s_instance;
    Doc* m_doc;
    /** The Doc whose Show Review reads this console (gone with it). */
    QPointer<Doc> m_reviewDoc;

private:
    /** Latest assigned widget ID */
    quint32 m_latestWidgetId;

    /*********************************************************************
     * Properties
     *********************************************************************/
public:
    /** Get Virtual Console properties (read-only) */
    VCProperties properties() const;
    /** The Grand Master listens to no input any more (Move It Here took
     *  its control, ControlOwners). Marks the show modified. */
    void clearGrandMasterInput();
    /** Puts the Grand Master's input back (a Move It Here that could not
     *  finish, ControlOwners::releaseAll()). Marks the show modified. */
    void restoreGrandMasterInput(quint32 universe, quint32 channel);
    /** Tell the engine where the show's Grand Master input is
     *  (InputOutputMap::setShowGrandMasterInput()): this computer's console
     *  keys never take it. */
    void syncGrandMasterInput();
    /** The show's Grand Master input is never a button (board Q368): on a
     *  control known to be one (DeskRecord::isKnownButton()) it is dropped,
     *  the show marked modified, and grandMasterDropped() says why (the
     *  Board Log too). postLoad() asks. */
    void dropGrandMasterOnAButton();

private:
    VCProperties m_properties;

    /*********************************************************************
     * Selected widgets
     *********************************************************************/
public:
    enum EditAction { EditNone, EditCut, EditCopy };

    /** Set the edit action for selected widgets */
    void setEditAction(EditAction action);

    /** Get the edit action for selected widgets */
    EditAction editAction() const;

    /** Get a list of currently selected widgets */
    const QList <VCWidget*> selectedWidgets() const;

    /** Either select or unselect a widget */
    void setWidgetSelected(VCWidget* widget, bool selected);

    /** Check, whether the given widget is selected */
    bool isWidgetSelected(VCWidget* widget) const;

    /** Clear the list of selected widgets */
    void clearWidgetSelection();

    /** Reselect widgets (== clear selection and select) */
    void reselectWidgets();

protected:
    /** The widgets that are currently selected */
    QList <VCWidget*> m_selectedWidgets;

    /** The widgets that are currently either copied or cut */
    QList <VCWidget*> m_clipboard;

    /** Indicates, whether the selected widgets should be copied or cut */
    EditAction m_editAction;

    /*********************************************************************
     * Actions, menu- and toolbar
     *********************************************************************/
public:
    QMenu* toolsMenu() const;
    QMenu* addMenu() const;

    /** Build the right-click popup for empty canvas (nothing selected), by
     *  the canon (ContextMenu, docs/design/CONTEXT_MENUS.md): Add ▸ on top
     *  -- the action you're actually there for -- then the canvas-level
     *  Background ▸ / Foreground ▸ / Font ▸, and Paste. Cut/Copy/Delete/
     *  Rename/Properties and the Frame/Stacking submenus are omitted
     *  entirely rather than shown disabled, since none of them have a
     *  target with nothing selected. Caller owns the returned menu (delete
     *  after exec()). */
    QMenu* buildEmptyCanvasMenu();

    /** Build the right-click popup for the selected widgets, by the canon:
     *  the last selected widget's own menu on top (a frame's Add ▸, a
     *  button's Icon ▸); then Widget Properties…; Swap Widget (a cue list
     *  or cue runner), Background ▸ … Stacking Order ▸; Cut, Copy, Paste,
     *  Rename…; and Delete Widget… last. The same QActions as the Edit
     *  toolbar button, so their shortcuts and enabled states are shared.
     *  Caller owns the returned menu (delete after exec()). */
    QMenu* buildWidgetMenu();

protected:
    /** Initialize actions */
    void initActions();

    /** Initialize menus and toolbar */
    void initMenuBar();

    /** Enable or disable actions based on current selection */
    void updateActions();

protected:
    QToolBar* m_toolbar;
    QToolButton* m_addButton; //!< "Add" dropdown consolidating New Button/Slider/…/Frame (m_addMenu)
    QToolButton* m_editButton; //!< "Edit" dropdown consolidating Cut/Copy/Paste/…/Font

    QActionGroup* m_addActionGroup;
    QActionGroup* m_editActionGroup;
    QActionGroup* m_bgActionGroup;
    QActionGroup* m_fgActionGroup;
    QActionGroup* m_fontActionGroup;
    QActionGroup* m_frameActionGroup;
    QActionGroup* m_stackingActionGroup;

    QAction* m_addButtonAction;
    QAction* m_addButtonMatrixAction;
    QAction* m_addSliderAction;
    QAction* m_addSliderMatrixAction;
    QAction* m_addKnobAction;
    QAction* m_addSpeedDialAction;
    QAction* m_addXYPadAction;
    QAction* m_addCueListAction;
    QAction* m_addFrameAction;
    QAction* m_addSoloFrameAction;
    QAction* m_addLabelAction;
    QAction* m_addAudioTriggersAction;
    QAction* m_addClockAction;
    QAction* m_addShowControlAction;
    QAction* m_addCueRunnerAction = nullptr;
    QAction* m_addHazardsAction = nullptr;
    QAction* m_editSwapAction = nullptr;
    QAction* m_addAnimationAction;

    QAction* m_toolsSettingsAction;
    QAction* m_functionWizardAction;

    QAction* m_editCutAction;
    QAction* m_editCopyAction;
    QAction* m_editPasteAction;
    QAction* m_editDeleteAction;
    QAction* m_editPropertiesAction;
    QAction* m_editRenameAction;

    QAction* m_bgColorAction;
    QAction* m_bgImageAction;
    QAction* m_bgDefaultAction;

    QAction* m_fgColorAction;
    QAction* m_fgDefaultAction;

    QAction* m_fontAction;
    QAction* m_resetFontAction;

    QAction* m_frameSunkenAction;
    QAction* m_frameRaisedAction;
    QAction* m_frameNoneAction;

    QAction* m_stackingRaiseAction;
    QAction* m_stackingLowerAction;

protected:
    QMenu* m_addMenu;
    // The submenus the right-click menus share (buildWidgetMenu(),
    // buildEmptyCanvasMenu()): kept as members so both use the same QMenu
    // objects.
    QMenu* m_bgMenu;
    QMenu* m_fgMenu;
    QMenu* m_fontMenu;
    QMenu* m_frameMenu = nullptr;
    QMenu* m_stackMenu = nullptr;

    /*********************************************************************
     * Add menu callbacks
     *********************************************************************/
private:
    /**
     * Attempt to find the closest parent for new widget that accepts children
     *
     * @return Closest parent VCWidget* that allows children
     */
    VCWidget* closestParent() const;

    /**
     * If a newly created widget belongs to a multipage frame,
     * then assign the current frame page to the widget and
     * inform the frame of the new addition.
     * This shall be called every time a widget is added in a frame.
     */
    void connectWidgetToParent(VCWidget *widget, VCWidget *parent);

    /**
     * If a widget is moved away from a frame (because of
     * a deletion or a cut/paste), this shall be called.
     */
    void disconnectWidgetFromParent(VCWidget *widget, VCWidget *parent);

public slots:
    void slotAddButton();
    void slotAddButtonMatrix();
    void slotAddSlider();
    void slotAddSliderMatrix();
    void slotAddKnob();
    void slotAddSpeedDial();
    void slotAddXYPad();
    void slotAddCueList();
    void slotAddFrame();
    void slotAddSoloFrame();
    void slotAddLabel();
    void slotAddAudioTriggers();
    void slotAddClock();
    void slotAddShowControl();
    void slotAddCueRunner();
    void slotAddHazards();
    void slotAddAnimation();

    /*********************************************************************
     * Tools menu callbacks
     *********************************************************************/
public slots:
    void slotWizard();
    void slotToolsSettings();

public:
    /** The Virtual Console's Settings, over @p parent, open on the page
     *  named @p page ("GrandMaster": where the Grand Master's input is
     *  set up; empty: the first). Applies them on OK. */
    void editSettings(QWidget *parent, const QString &page);

    /*********************************************************************
     * Edit menu callbacks
     *********************************************************************/
public slots:
    void slotEditCut();
    void slotEditCopy();
    void slotEditPaste();
    void slotEditDelete();
    void slotEditRename();
    void slotEditProperties();

    /*********************************************************************
     * Background menu callbacks
     *********************************************************************/
public slots:
    void slotBackgroundColor();
    void slotBackgroundImage();
    void slotBackgroundNone();

    /*********************************************************************
     * Foreground menu callbacks
     *********************************************************************/
public slots:
    void slotForegroundColor();
    void slotForegroundNone();

    /*********************************************************************
     * Font menu callbacks
     *********************************************************************/
public slots:
    void slotFont();
    void slotResetFont();

    /*********************************************************************
     * Frame menu callbacks
     *********************************************************************/
public slots:
    void slotFrameSunken();
    void slotFrameRaised();
    void slotFrameNone();

    /*********************************************************************
     * Stacking menu callbacks
     *********************************************************************/
public slots:
    void slotStackingRaise();
    void slotStackingLower();

    /*********************************************************************
     * Dock Area
     *********************************************************************/
public:
    /** Get a pointer to the dock area that holds the default sliders */
    VCDockArea* dockArea() const;

protected:
    /** Initialize default sliders */
    void initDockArea();

protected:
    /** Dock area that holds the default sliders */
    VCDockArea* m_dockArea;

    /*********************************************************************
     * Contents
     *********************************************************************/
public:
    /** Get the Virtual Console's current contents */
    VCFrame* contents() const;

    /** Reset the Virtual Console contents to an initial state */
    void resetContents();

    void addWidgetInMap(VCWidget* widget);
    void setupWidget(VCWidget *widget, VCWidget *parent);
    /** Put @a widget, made outside the Add menu (the Show Tree's Make VC
     *  page), in @a parent: its id, its page in a multipage frame, shown.
     *  Placing and selecting it is the caller's. */
    void placeWidget(VCWidget *widget, VCWidget *parent);
    /** Swap widget (P7): a Cue List playing a Show Tree list becomes a Cue
     *  Runner on it, a Cue Runner a Cue List of its chaser -- in place
     *  (geometry, page, caption). The new widget (null: not swappable). */
    VCWidget *swapWidget(VCWidget *widget);
    /** Whether the console plays Show Tree content (P45): a Cue Runner, or a
     *  button, Cue List or slider on a function the Show Tree made (a cue
     *  list, a hit) -- what only the Show Tree edits. Classic QLC+ says so
     *  in its footer. */
    bool usesShowTree() const;
    /** Take @a widget (and its children) off the console as Delete does,
     *  without asking (the Show Tree's Make VC page, a look gone). */
    void removeWidget(VCWidget *widget);

    VCWidget *widget(quint32 id);

protected:
    /** Place the contents area to the VC view */
    void initContents();

    QList<VCWidget *> getChildren(VCWidget *obj);

protected:
    QVBoxLayout* m_contentsLayout;
    QScrollArea* m_scrollArea;
    VCFrame* m_contents;
    QHash <quint32, VCWidget *> m_widgetsMap;

    /*********************************************************************
     * Search
     *********************************************************************/
public:
    /** The search box in this tab's tools, there in Operate too: a widget
     *  by its name, what it runs, its key or board control, or what it
     *  moves ("curtain", "3.45"). ⌘F. It only looks (JumpSearch). */
    JumpSearch *searchBox() const { return m_search; }
    /** Show widget @p id, a frame's page @p page (-1: the widget itself):
     *  each frame round it is unfolded and turned to its page, as by hand,
     *  the console scrolls to it and a ring marks it for a moment. In
     *  Design it is selected too. It never presses or moves it, and a
     *  saved show stays saved. False: it is gone. */
    bool goToWidget(quint32 id, int page = -1);

private:
    void initSearch();
    void markFound(QWidget *widget);

    JumpSearch* m_search = nullptr;
    QAction* m_searchAction = nullptr;
    /** The toolbar's Design tools, off it in Operate (the search stays). */
    QList<QAction*> m_designTools;
    QPointer<QWidget> m_foundRing;
    /** The search's matches: a widget, and a page of it or -1. */
    QList<QPair<quint32, int> > m_found;

    /*********************************************************************
     * Key press handler
     *********************************************************************/

protected:
    /** Handler for keyboard key press events */
    void keyPressEvent(QKeyEvent* event) override;

    /** @reimp the console's contents have the keyboard when it shows */
    void showEvent(QShowEvent *event) override;

    /** Handler for keyboard key release events */
    void keyReleaseEvent(QKeyEvent* event) override;

    /** Another page is in front: the keys held here are let go of. */
    void hideEvent(QHideEvent *event) override;

    /** What has the keyboard inside the console (a cue list, a fader, a
     *  drop-down) gives the keys the console's widgets have to the console
     *  first; every other key is its own. A text field keeps them all. */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /** Whether a widget has key @a sequence. */
    bool usesKey(const QKeySequence &sequence) const;

    /** The keyboard went elsewhere, or the mode changed: no release will
     *  come for the keys held, so they are let go of now. */
    void releaseKeys();

    /** physical key pressed -> the sequence its press sent. The release
     *  sends the same, whatever happened to Shift or Ctrl meanwhile. */
    QHash<quint32, QKeySequence> m_keysDown;

    /** What eventFilter() watches: the widget inside with the keyboard. */
    QPointer<QWidget> m_keyChild;

signals:
    /** Signal telling that the keySequence was pressed down */
    void keyPressed(const QKeySequence& keySequence);

    /** Signal telling that the keySequence was released */
    void keyReleased(const QKeySequence& keySequence);

    /*********************************************************************
     * Main application mode
     *********************************************************************/
private:
    bool m_liveEdit;

public:
    /** Toggle Virtual Console live editting */
    void toggleLiveEdit();
    bool liveEdit() const;

private:
    /** Enable or disable the Virtual Console edit tools */
    void enableEdit();
    void disableEdit();

public slots:
    /** Slot that catches main application mode changes */
    void slotModeChanged(Doc::Mode mode);

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /** Load properties and contents from an XML tree */
    bool loadXML(QXmlStreamReader &root);

    /** Save properties and contents to an XML document */
    bool saveXML(QXmlStreamWriter *doc);

    /** Do post-load cleanup & checks */
    void postLoad();

signals:
    void loaded();
    /** dropGrandMasterOnAButton() dropped it: @a why for the footer. */
    void grandMasterDropped(const QString &why);
};

/** @} */

#endif
