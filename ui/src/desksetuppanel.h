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

#include "deskrecord.h"
#include "qlcui_export.h"

class QPushButton;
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
 * it is on now, an On tick (Q317) and Learn… -- with Export… and Import…
 * of the record (a small file to carry to another computer). Every change
 * asks for the show's PIN when it has one (Q319). No settings of its own.
 */
class QLC_UI_EXPORT DeskSetupPanel final : public QWidget
{
    Q_OBJECT

public:
    /** Both: the Desk Roles and Hazards tabs (the Desk Set-Up window).
     *  RolesOnly / HazardsOnly: one page, no tab bar of its own -- each is
     *  a tab of Connections ▸ Control surfaces. */
    enum Part { Both, RolesOnly, HazardsOnly };
    explicit DeskSetupPanel(Doc *doc, QWidget *parent = nullptr, Part part = Both);
    ~DeskSetupPanel() override;

    QPushButton *learnButton(DeskRecord::Role role) const { return m_learn[role]; }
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
    /** Board Q403 A: each Burst hazard and its spotter (saved with the
     *  show), on the Hazards tab; hidden with no Burst hazard. */
    QTableWidget *spotterTable() const { return m_spotterTable; }
    /** What the spotter box says for this desk's Hazard hold */
    static QString deskHoldText();
    /** Bring the Hazards tab to the front (Both). */
    void showHazards();
    /** Whether the show has a hazard, or one of the spotter's three is set.
     *  The rows show either way. */
    bool hazardRowsShown() const { return m_hazardRowsShown; }

    /** Asks for the show's PIN (a test's answer instead of the dialog). */
    static void setPinAsker(const std::function<bool(QWidget *, const QString &why)> &asker);
    /** The file Export… / Import… use (a test's, instead of the file dialog). */
    static void setFileAsker(const std::function<QString(QWidget *, bool save)> &asker);
    /** Where the app goes for "web" (Connections ▸ Show control & sync ▸
     *  Web access) and "pin" (Show Settings): set by the App. */
    static void setNavigator(const std::function<void(const QString &where)> &navigator);
    /** This computer's addresses a phone can open, for @p port and @p path:
     *  up and running, IPv4, private networks first */
    static QStringList phoneAddresses(const Doc *doc, int port, const QString &path);
    /** The phones' line, buttons and QR under the spotters (tests) */
    QWidget *phonesBox() const { return m_phones; }

signals:
    /** "web" or "pin" asked for (also passed to the navigator) */
    void navigateRequested(const QString &where);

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
    void slotExport();
    void slotImport();
    void refreshSpotters();
    void refreshPhones();

private:
    Doc *m_doc;
    DeskRecord *m_desk;
    QLabel *m_status[DeskRecord::RoleCount] = {};
    QCheckBox *m_on[DeskRecord::RoleCount] = {};
    QPushButton *m_learn[DeskRecord::RoleCount] = {};
    QLabel *m_learnLine = nullptr;
    QLabel *m_warning = nullptr;
    QLabel *m_hazardNote = nullptr;
    QLabel *m_hazardHead = nullptr;
    QLabel *m_noHazards = nullptr;
    QLabel *m_spotterHead = nullptr;
    QTableWidget *m_spotterTable = nullptr;
    QStringList m_spotterSig;
    bool m_applyingSpotter = false;
    QWidget *m_phones = nullptr;
    QLabel *m_webLine = nullptr;
    QLabel *m_webQr = nullptr;
    class QComboBox *m_webPick = nullptr;
    QLabel *m_pinLine = nullptr;
    QPushButton *m_webOn = nullptr;
    QPushButton *m_webCopy = nullptr;
    QPushButton *m_webSettings = nullptr;
    QPushButton *m_setPin = nullptr;
    QTabWidget *m_tabs = nullptr;
    Part m_part = Both;
    bool m_hazardRowsShown = false;
    QPushButton *m_export = nullptr;
    QPushButton *m_import = nullptr;
};

/** @} */

#endif
