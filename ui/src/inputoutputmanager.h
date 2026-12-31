/*
  Q Light Controller
  inputoutputmanager.h

  Copyright (c) Massimo Callegari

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

#ifndef INPUTOUTPUTMANAGER_H
#define INPUTOUTPUTMANAGER_H

#include <QWidget>
#include <QIcon>

#include "qlcui_export.h"

class InputOutputPatchEditor;
class ControlSurfacesPanel;
class QListWidgetItem;
class QListWidget;
class QSplitter;
class QLineEdit;
class QCheckBox;
class QToolBar;
class QTimer;
class QLabel;
class QIcon;

class InputOutputMap;
class OutputPatch;
class InputPatch;
class Doc;

/** @addtogroup ui_io
 * @{
 */

class QLC_UI_EXPORT InputOutputManager final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(InputOutputManager)

    /*************************************************************************
     * Initialization
     *************************************************************************/
public:
    InputOutputManager(QWidget* parent, Doc* doc);
    virtual ~InputOutputManager();

    /** Get the singleton instance */
    static InputOutputManager* instance();

    /** Which sub-tab opens with the view: Classic QLC+ the stock QLC+ page
     *  (Universes), the others Devices. */
    void showStartPage(bool classic);
    /** The Universes sub-tab at Advanced and in Classic QLC+ only: Devices
     *  does the same job. */
    void syncUniversesPage();

    /** Select @p universe in the list, showing its patch. */
    void selectUniverse(quint32 universe);

    /** Devices, with the Show control & sync branch picked. */
    void showShowControlPage();
    /** Connections ▸ Devices with one show-control section shown
     *  ("surfaces": Control surfaces). */
    void showShowControlSection(const QString &key);

    /** A Set Up… of Control ▸ Control Surfaces… whose place is in Connections
     *  (the Control Map table, Web access, the patch): go there. Every other
     *  key (Virtual Console, speed masters, Grand Master, controller setup)
     *  opens its own window, as it did from this page: over @p from's
     *  window, whose rows are read again after (null: Connections'). */
    void setUpSurface(const QString &key, ControlSurfacesPanel *from = nullptr);
    /** A board with no single feedback output to pair: Connections, on @p universe's input. */
    void patchFeedback(quint32 universe);
    /** A board the show has that is not here (Control Surfaces'
     *  Patch It…): Connections, on @p universe's input, saying how. */
    void patchInput(quint32 universe);

    /** Hand the page the App's show-control listener (created after this). */
    void setShowControlListener(class ShowControlListener *listener);
    void setLiveInputListener(class LiveInputListener *listener);
    /** Devices, on the Show control & sync row @p key ("live"). */
    void showSyncSection(const QString &key);

    /** Match the main window's icon/text display preference
     *  (workspace/tabLabelMode) — mirrors Monitor::applyToolbarLabelMode(). */
    void applyToolbarLabelMode();

signals:
    /** Control surfaces ▸ Virtual console widgets ▸ Set up…: show the tab. */
    void virtualConsoleRequested();
    /** Settings, on @p page (AppSettings::pageIds()) */
    void settingsRequested(const QString &page);
    /** setUpSurface() or patchFeedback() sent the person to Connections: show its tab. */
    void connectionsRequested();

private:
    static InputOutputManager* s_instance;
    InputOutputMap* m_ioMap;

    /*************************************************************************
     * Tree widget
     *************************************************************************/
public slots:
    /** Put the last patch change back. Shared by every Connections page so they cannot
        drift into confirming or refreshing differently. */
    void slotUndoPatch();
    void slotUndoAvailabilityChanged();
    /** Update the input/output mapping list */
    void updateList();

private:
    /** Update the contents of the input universe to the item */
    void updateItem(QListWidgetItem *item, quint32 universe);

    /** The universe the current row stands for (its Qt::UserRole), or
     *  InputOutputMap::invalidUniverse() when there is none. Never the row
     *  number: a row that outlived its universe renamed another one. */
    quint32 currentUniverse() const;

private slots:
    /** Listens to input data and displays a small icon to indicate a
        working connection between a plugin and an input device. */
    void slotInputValueChanged(quint32 universe, quint32 channel, uchar value);

    /** Hides the small icon after a while */
    void slotTimerTimeout();

    /** Displays an editor for the currently selected universe */
    void slotCurrentItemChanged();

    /** Right-click on the universe list — Add/Delete Universe, matching
     *  every other manager tab's right-click CRUD convention. */
    void slotUniverseListContextMenu(const QPoint &pos);

    /** Updates the current item */
    void slotMappingChanged();

    /** Destroy the current audio input instance */
    void slotAudioInputChanged();

    void slotAddUniverse();
    void slotDeleteUniverse();
    void slotUniverseNameChanged(QString name);
    void slotUniverseAdded(quint32 universe);

    /** One row per universe of the map, in order, no more: rows past the
     *  last universe go, missing ones are added. The map adds a universe
     *  with a signal but drops a show's all at once without one (on open),
     *  so the list grew by a show's worth at every open. */
    void syncRows();

    /** A show was opened: every row describes it, and the editor too. */
    void slotDocLoaded();
    void slotPassthroughChanged(bool checked);
    void slotRescanPlugins();

protected:
    /** @reimp */
    void showEvent(QShowEvent* ev) override;

private:
    Doc *m_doc;
    class QTabWidget *m_ioTabs;
    QAction *m_undoPatchAction;
    class ConnectionsTree *m_devicesTree;
    class ShowControlSyncPage *m_showControlPage;
    QSplitter* m_splitter;
    QToolBar *m_toolbar;
    QAction* m_addUniverseAction;
    QAction* m_deleteUniverseAction;
    QLineEdit *m_uniNameEdit;
    QCheckBox *m_uniPassthroughCheck;
    class QComboBox *m_uniSlotCombo = nullptr;  ///< the universe's slot: Tour or House
    QAction* m_rescanAction;
    QListWidget *m_list;
    QLabel *m_onboardingHint; //!< shown when no universe has any input/output patched
    QLabel *m_inputActivityLabel; //!< live "last input: uni/channel = value" readout
    QIcon m_icon;
    QTimer* m_timer;
    InputOutputPatchEditor *m_editor;
    quint32 m_editorUniverse;
};

/** @} */

#endif
