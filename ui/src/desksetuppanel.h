/*
  Q Light Controller Plus - qlcconsole
  desksetuppanel.h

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

#ifndef DESKSETUPPANEL_H
#define DESKSETUPPANEL_H

#include <QStringList>
#include <QWidget>
#include <functional>

#include <QHash>
#include <QSet>
#include "deskrecord.h"
#include "qlcui_export.h"

class QPushButton;
class QToolButton;
class QCheckBox;
class QLabel;
class QTabWidget;
class QTableWidget;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Connections ▸ Control surfaces ▸ This computer's desk: the four static
 * roles (STOP, Grand Master, GO, Back) of DeskRecord, one row each -- what
 * it is on now, an On tick (Q317), Learn… and, once learned, Clear (Undo in
 * its place until the page is left) -- with Export… and Import…
 * of the record (a small file to carry to another computer). Every change
 * asks for the show's PIN when it has one (Q319). No settings of its own.
 */
class QLC_UI_EXPORT DeskSetupPanel final : public QWidget
{
    Q_OBJECT

public:
    /** Both: the roles and the hazards, a tab each (the Desk Set-Up window).
     *  RolesOnly / HazardsOnly: one page, no tab bar of its own -- each is
     *  a tab of Connections ▸ Control surfaces. */
    enum Part { Both, RolesOnly, HazardsOnly };
    explicit DeskSetupPanel(Doc *doc, QWidget *parent = nullptr, Part part = Both);
    ~DeskSetupPanel() override;

    QPushButton *learnButton(DeskRecord::Role role) const { return m_learn[role]; }
    /** "Clear" while @p role is learned, "Undo" just after a Clear, else hidden. */
    QPushButton *clearButton(DeskRecord::Role role) const { return m_clear[role]; }
    QCheckBox *onBox(DeskRecord::Role role) const { return m_on[role]; }
    QLabel *statusLabel(DeskRecord::Role role) const { return m_status[role]; }
    QLabel *learnLine() const { return m_learnLine; }
    QPushButton *exportButton() const { return m_export; }
    QPushButton *importButton() const { return m_import; }
    /** "Hazard hold on APC MINI, the same device as GO…" (hidden when not) */
    QLabel *hazardNote() const { return m_hazardNote; }
    /** The line "This show has no hazard fixtures yet…" (shown while none). */
    QLabel *noHazardsLine() const { return m_noHazards; }
    QTabWidget *tabs() const { return m_tabs; }
    /** Hazard workflow H1: the button to the show's spotters (Show
     *  Settings ▸ Hazards), on the Hazards tab: this window keeps only this
     *  computer's keys. */
    QPushButton *openSpottersButton() const { return m_openSpotters; }
    /** This computer's console keys (board Q431): the box of one fold per
     *  board (hidden while there are none). */
    QWidget *consoleJobsBox() const { return m_jobsBox; }
    /** The fold of the board @p identity (null: none). */
    QToolButton *jobsFold(const QString &identity) const { return m_folds.value(identity); }
    /** "Undo the Move" while a move of an old show's jobs can be undone (Q433 B). */
    QPushButton *undoMoveButton() const { return m_undoMove; }

    /** Bring the Hazards tab to the front (Both). */
    void showHazards();
    /** Whether the show has a hazard, or one of the spotter's three is set.
     *  The rows show either way. */
    bool hazardRowsShown() const { return m_hazardRowsShown; }

    /** Asks for the show's PIN (a test's answer instead of the dialog). */
    static void setPinAsker(const std::function<bool(QWidget *, const QString &why)> &asker);
    /** The file Export… / Import… use (a test's, instead of the file dialog). */
    static void setFileAsker(const std::function<QString(QWidget *, bool save)> &asker);
    /** Import…'s question: whether @p lines (DeskRecord::importReplaces())
     *  may go (a test's answer instead of the box). */
    static void setReplaceAsker(const std::function<bool(QWidget *, const QStringList &lines)> &asker);

public slots:
    void refresh();

protected:
    /** Hidden (another tab, another page, the window): a learn ends. */
    void hideEvent(QHideEvent *event) override;
    /** A key while a role learns: the desk says why a key can't be it. */
    void keyPressEvent(QKeyEvent *event) override;

private:
    /** The PIN asked when the show has one; true when the change may go on. */
    bool unlocked(const QString &why);
    void startLearn(DeskRecord::Role role);
    /** Forget the role's control, or bring back the one just cleared. */
    void clearOrUndo(DeskRecord::Role role);
    /** Whether the role's last Clear can be undone: nothing learned since on
     *  the role, nor any other role on the control it had. */
    bool canUndoClear(DeskRecord::Role role) const;
    void slotExport();
    void slotImport();
    /** Import…: what goes from this computer is named first, and asked. */
    bool askToReplace(const QStringList &lines);
    void refreshJobs();

private:
    Doc *m_doc;
    DeskRecord *m_desk;
    QLabel *m_status[DeskRecord::RoleCount] = {};
    QCheckBox *m_on[DeskRecord::RoleCount] = {};
    QPushButton *m_learn[DeskRecord::RoleCount] = {};
    QPushButton *m_clear[DeskRecord::RoleCount] = {};
    DeskRecord::Binding m_cleared[DeskRecord::RoleCount];   //!< what Clear took, for its Undo
    QLabel *m_learnLine = nullptr;
    QLabel *m_warning = nullptr;
    QLabel *m_hazardNote = nullptr;
    QLabel *m_hazardHead = nullptr;
    QLabel *m_noHazards = nullptr;
    QLabel *m_spotterHead = nullptr;
    QPushButton *m_openSpotters = nullptr;
    QTabWidget *m_tabs = nullptr;
    Part m_part = Both;
    bool m_hazardRowsShown = false;
    QPushButton *m_export = nullptr;
    QPushButton *m_import = nullptr;
    QWidget *m_jobsBox = nullptr;
    QHash<QString, QToolButton *> m_folds;
    QSet<QString> m_openFolds;
    QPushButton *m_undoMove = nullptr;
};

/** @} */

#endif
