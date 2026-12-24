/*
  Q Light Controller Plus
  showsettingsdialog.h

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

#ifndef SHOWSETTINGSDIALOG_H
#define SHOWSETTINGSDIALOG_H

#include <QDialog>
#include <QStringList>
#include <functional>

#include "phoneqrsheet.h"
#include "phonesheetdialog.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;
class HazardSettingsPage;
class CrewSettingsPage;
class HitButtonsPage;
class Doc;

/** What Make Student Handout writes: a copy of the show for students. */
struct HandoutOptions
{
    /** The copy; a .qlcc (its definitions travel with it) */
    QString path;
    /** The copy's PIN (ShowPin::hash()), or empty for none */
    QString pinHash;
    /** Leave out practice venues and their answer key */
    bool dropPractice = true;
    /** Blank the "checked by" names in the sidecar */
    bool dropNames = true;
    /** Real network output stays held in the copy */
    bool holdOutput = true;
    QString lesson;
    QString link;
    /** The copy's level (ShowLevel::Level): Student unless asked (Q341) */
    int level = 0;
};

/** @addtogroup ui UI
 * @{
 */

/**
 * File ▸ Show Settings: settings saved with the show that aren't about
 * its patch or its cues. Two tabs: General (open in Operate, the PIN,
 * Teaching mode) and Hazards (hazard workflow H1, board Q406: the show's
 * spotters and who holds each hazard, HazardSettingsPage). Changes apply
 * on OK. In Operate only the Hazards tab opens, read-only. A third tab,
 * Crew, names the show's crew stations and shows their phones' QRs
 * (CrewSettingsPage, docs/design/CREW_CALLS.md); read-only in Operate too.
 * A fourth, Hit Buttons, is the buttons that always fire hits
 * (HitButtonsPage).
 *
 * What a phone needs works at once, each its own step: a crew station or
 * spotter added, Spotters use their phones, New QR, the crew PIN and the
 * show's PIN (Set PIN…, Remove PIN). Undo (⌘Z) takes back the last; Cancel
 * takes back every one since the window opened (or since Apply), and any
 * phone that paired meanwhile is let go. A refused OK or Apply changes
 * none of them.
 */
class ShowSettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    /** The wrapping text needs more height at the narrowest width than the
     *  layout's plain minimum says. */
    QSize minimumSizeHint() const override;

    enum Page { General, Hazards, Crew, HitButtonsTab };
    explicit ShowSettingsDialog(Doc *doc, QWidget *parent = nullptr, Page page = General);

    QTabWidget *tabs() const { return m_tabs; }
    HazardSettingsPage *hazardsPage() const { return m_hazards; }
    /** The Crew tab: the show's crew stations (docs/design/CREW_CALLS.md) */
    CrewSettingsPage *crewPage() const { return m_crew; }
    /** The Hit Buttons tab: which button fires which hit (HitButtons) */
    HitButtonsPage *hitButtonsPage() const { return m_hitButtons; }
    /** Opened to read only (in Operate): OK applies nothing */
    bool isReadOnly() const { return m_readOnly; }

    /** Open Show Settings on @p page: every hazard surface (the footer
     *  chip, the Run tab, Fixture Properties, Show Review, Control ▸ Control Surfaces…)
     *  opens the Hazards tab this way. The app's opener runs it (modal,
     *  then a handout or reset it asked for); with none (tests), a dialog
     *  is shown and returned. */
    static ShowSettingsDialog *openPage(Doc *doc, QWidget *parent, Page page);
    static void setOpener(const std::function<void(QWidget *, Page)> &opener);

    /** The show has a PIN (set in this window at once, or before) */
    bool pinWillBeSet() const { return !m_newPinHash.isEmpty(); }

    /** The changes that worked at once since the window opened (or since
     *  Apply), oldest first: what Undo and Cancel take back */
    QStringList liveSteps() const;
    /** Undo (⌘Z): take back the last of them. False with none. */
    bool undoLastStep();
    /** Web access started, reachable from the show network (the network
     *  when this computer is on no show network), if it is off: what puts it
     *  back as it was, or nothing when it was on already */
    static std::function<void()> startWebForPhones(Doc *doc);

    /** Print Sheets… (the Crew and Hazards tabs): the window that picks who
     *  gets one, then the sheets or the QR codes printed. What to say on
     *  the page, as printQrCodes(). */
    QString printSheets();
    /** Everyone with a phone, with their sheet, address and QR, in
     *  qrCards()' order */
    QList<PhoneSheetPage> sheetPages() const;
    /** QR Codes Only…: every phone QR the show has now, the crew
     *  stations' then the spotters' ("Crew: House", "Spotter: Alex") */
    QList<PhoneQrSheet::Card> qrCards() const;
    /** Print them (the system's print dialog): what to say on the page --
     *  why nothing was printed (no reachable address, nothing to print, the
     *  printer), how many were, or nothing when cancelled */
    QString printQrCodes();

    /** Ask for a new PIN, twice: the PIN, or empty on Cancel. Says so and
     *  asks again when the two differ or it isn't 4-8 digits. */
    static QString askNewPin(QWidget *parent);
    /** Ask for the PIN @p hash holds. True when it is given; false on
     *  Cancel, or (said) when wrong. */
    static bool askForPin(QWidget *parent, const QString &hash, const QString &why);
    /** Phone GO (Allow GO from the phone Run page) on or off from outside
     *  this dialog -- the Run tab, Before the House Opens (board Q441).
     *  Turning it on in Operate asks the show's PIN when it has one; off
     *  never asks. True when it is as asked now. */
    static bool setPhoneGo(Doc *doc, QWidget *parent, bool on);

    /** The user pressed Make Student Handout (after the settings were
     *  applied): the caller runs the handout dialog next. */
    bool handoutRequested() const { return m_handoutRequested; }

    /** The user pressed Reset to Handout and gave the PIN (if any) and
     *  confirmed: the dialog closed without applying its other changes, and
     *  the caller puts the show back to its handout state. */
    bool resetRequested() const { return m_resetRequested; }

    /** A Teaching show asks before its patch changes (adding, removing or
     *  re-addressing fixtures): true to go on. Always true for a show that
     *  is not in Teaching mode. @p what is the change in a few words. In test
     *  mode the answer is taken from testAnswers() ("yes" goes on, anything
     *  else or nothing stops) and patchQuestions() counts the questions. */
    static bool confirmPatchChange(Doc *doc, QWidget *parent, const QString &what);

    /** The show's connections and fixtures are locked (ShowOperate::
     *  lockPatch()): asks to unlock them for @p what, and true to go on.
     *  Always true for a show that is not locked. confirmPatchChange() asks
     *  this first; on its own it is for a change a Teaching show doesn't ask
     *  about. In test mode as confirmPatchChange(), the PIN's answer after. */
    static bool confirmPatchUnlock(Doc *doc, QWidget *parent, const QString &what);
    /** Unlock them, the show's PIN asked when it has one. True: unlocked. */
    static bool unlockPatch(Doc *doc, QWidget *parent);
    static int &patchQuestions();

    /** Ask for the handout's options (the file, its PIN, what to leave out);
     *  false on Cancel. */
    static bool askHandoutOptions(Doc *doc, QWidget *parent, HandoutOptions *out);

    /** Test seam: with test mode on, nothing is shown. The answers are
     *  given in turn instead of asking (none left, or an empty one, is
     *  Cancel), and a wrong PIN isn't a message box. Make Student Handout
     *  then takes testHandout() as its options. */
    static HandoutOptions &testHandout();
    static void setTestMode(bool on);
    static QStringList &testAnswers();
    /** Test mode: why the last Apply / OK / Remove PIN was refused */
    static QString &lastRefusal();

public slots:
    void accept() override;
    /** Cancel: every change that worked at once is taken back first */
    void reject() override;

protected:
    /** Return in a box finishes what is typed there: only a button is
     *  pressed by it, never OK from elsewhere */
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void slotSetPin();
    void slotRemovePin();
    void slotHandout();
    void slotReset();
    void updateEnabled();

private:
    void fitToScreen();
    void updatePinText();
    /** Why no phone QR can be printed now; empty: they can */
    QString noQrReason() const;
    /** Everything OK does except closing: false when something was refused
     *  (said; test mode keeps it in lastRefusal()) */
    bool applyAll();
    /** Set PIN… (General and Hazards): the current PIN asked first (unless
     *  set in this window), then a new one, in the show at once. True when
     *  the show then has a PIN. */
    bool changePin();
    /** The show's PIN to @p hash (empty: none), at once, its own step */
    void setPinNow(const QString &hash);
    /** A change made at once: @p undo takes it back; @p phones when that
     *  can unpair a spotter's phone (Cancel then lets every phone go) */
    void addStep(const QString &what, const std::function<void()> &undo, bool phones);

private:
    Doc *m_doc;
    QCheckBox *m_openInOperate;
    QCheckBox *m_remoteGo;
    QCheckBox *m_lockDesign;
    QCheckBox *m_teaching;
    QCheckBox *m_allowOutput;
    QCheckBox *m_allowShowControl;
    QCheckBox *m_holdBlindControl;
    QCheckBox *m_tipsForStudents = nullptr;
    QLineEdit *m_lesson;
    QLineEdit *m_link;
    QPushButton *m_handout;
    bool m_handoutRequested = false;
    bool m_resetRequested = false;
    QPushButton *m_reset;
    QTabWidget *m_tabs = nullptr;
    HazardSettingsPage *m_hazards = nullptr;
    CrewSettingsPage *m_crew = nullptr;
    HitButtonsPage *m_hitButtons = nullptr;
    /** Opened while the show ran (Operate): only to read, whatever the
     *  mode at OK (safety re-review S4) */
    bool m_readOnly = false;
    QLabel *m_pinText;
    QPushButton *m_setPin;
    QPushButton *m_removePin;
    QPushButton *m_apply = nullptr;
    /** The show's PIN now (it is set at once) */
    QString m_newPinHash;
    /** PINs set in this window: changing one again asks nothing */
    QStringList m_pinsSetHere;
    struct Step
    {
        QString what;
        std::function<void()> undo;
        bool phones = false;
    };
    QList<Step> m_steps;
};

/** @} */

#endif
