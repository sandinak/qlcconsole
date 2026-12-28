/*
  Q Light Controller - Fixture Definition Editor
  qlcfixtureeditor.h

  Copyright (C) Heikki Junnila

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

#ifndef QLCFIXTUREEDITOR_H
#define QLCFIXTUREEDITOR_H

#include <QWidget>
#include "ui_fixtureeditor.h"
#include "fixturedefcheck.h"

#include "qlcphysical.h"

class QCloseEvent;
class QString;

class QLCFixtureMode;
class QLCFixtureDef;
class EditPhysical;
class QLCChannel;

/** @addtogroup fixtureeditor Fixture Editor
 * @{
 */

class QLCFixtureEditor final : public QWidget, public Ui_FixtureEditor
{
    Q_OBJECT

public:
    QLCFixtureEditor(QWidget* parent, QLCFixtureDef* fixtureDef,
                     const QString& fileName = QString());
    virtual ~QLCFixtureEditor();

protected:
    void init();
    void closeEvent(QCloseEvent* e) override;

    /*********************************************************************
     * Saving
     *********************************************************************/
public:
    bool save();
    bool saveAs();

    void setFileName(QString path);
    QString fileName() const;

    /** "Manufacturer Model" as typed so far; "New Fixture" before either. */
    QString definitionName() const;

    bool modified() const;
    void setModified(bool modified = true);

protected:
    /** The definition's version on the General tab: it goes up with every
     *  save (QLCFixtureDef::saveNextVersion()). */
    void showVersion();

    /*********************************************************************
     * Problems
     *********************************************************************/
public:
    /** Check the definition as it stands now (FixtureDefCheck::check()). */
    void refreshProblems();
    class ProblemsPanel *problemsPanel() const { return m_problems; }

protected:
    /** Show where @p issue is fixed: its tab, and its channel or mode. */
    void goToIssue(const FixtureDefCheck::Issue &issue);

    class ProblemsPanel *m_problems = nullptr;
    class QTimer *m_problemsTimer = nullptr;

protected:
    /** True if $path lives under QLCFixtureDefCache::systemDefinitionDirectory()
     *  -- system definitions ship with the app and must stay static/
     *  reinstallable, so this must never be a save target. */
    bool isUnderSystemDefinitionDirectory(const QString& path) const;

    /** The path under QLCFixtureDefCache::userDefinitionDirectory() that a
     *  save of m_fixtureDef should redirect to when the original file is a
     *  system definition -- same "<Manufacturer>-<Model>.qxf" naming
     *  saveAs() already uses for a brand-new file, so the result also
     *  becomes the local definition that overrides the system one for this
     *  manufacturer/model (QLCFixtureDefCache loads the user directory
     *  first and skips later duplicates by manufacturer+model). */
    QString localOverridePath() const;

protected:
    QLCFixtureDef* m_fixtureDef;
    QString m_fileName;
    bool m_modified;

    /*********************************************************************
     * General
     *********************************************************************/
protected slots:
    void slotManufacturerTextEdited(const QString &text);
    void slotModelTextEdited(const QString &text);
    void slotAuthorTextEdited(const QString &text);
    void slotTypeActivated(int index);

protected:
    bool checkManufacturerModel();
    void setCaption();
    void ensureNewExtension();
    bool newExtensionReminder();

    /*********************************************************************
     * Channels
     *********************************************************************/
protected slots:
    void slotChannelListSelectionChanged(QTreeWidgetItem *item);
    void slotAddChannel();
    void slotRemoveChannel();
    void slotEditChannel();
    void slotCopyChannel();
    void slotPasteChannel();
    void slotExpandChannels();
    void slotChannelListContextMenuRequested();
    void slotChannelItemExpanded();

protected:
    QLCChannel* currentChannel();
    void refreshChannelList();
    void updateChannelItem(const QLCChannel *channel, QTreeWidgetItem *item);

    /*********************************************************************
     * Modes
     *********************************************************************/
protected slots:
    void slotModeListSelectionChanged(QTreeWidgetItem* item);
    void slotAddMode();
    void slotRemoveMode();
    void slotEditMode();
    void slotCloneMode();
    void slotExpandModes();
    void slotModeListContextMenuRequested();
    void slotModeItemExpanded();

protected:
    QLCFixtureMode* currentMode();
    void refreshModeList();
    void updateModeItem(const QLCFixtureMode *mode, QTreeWidgetItem *item);

    /** True if $edited's channel count/order or head count differs from
     *  $original's -- qlcconsole's Scenes/Chasers store values by channel
     *  INDEX, so this is exactly the kind of change that silently
     *  reinterprets an already-patched fixture's saved show data. */
    bool modeStructureChanged(const QLCFixtureMode *original, const QLCFixtureMode *edited) const;

    /*********************************************************************
     * Aliases
     *********************************************************************/
protected slots:
    void slotAddAliasClicked();
    void slotRemoveAliasClicked();
    void refreshAliasModes();
    void updateAliasModeName(QString oldName, QString newName);
    void refreshAliasModeChannels();

protected:
    void refreshAliasList();
    void refreshAliasAllChannels();
    void refreshAliasTree();
    void checkAliasAddButton();

    /*********************************************************************
     * Clipboard
     *********************************************************************/
public slots:
    void slotClipboardChanged();
    void slotCopyPhysicalClipboard(QLCPhysical clipboard);
    void slotPastePhysicalInfo();

private:
    EditPhysical *m_phyEdit;
    /** The Hazard tab */
    class EditHazard *m_hazardEdit = nullptr;
    QLCPhysical m_physicalClipboard;
};

/** @} */

#endif
