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

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;
class HazardSettingsPage;
class CrewSettingsPage;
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
 */
class ShowSettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    /** The wrapping text needs more height at the narrowest width than the
     *  layout's plain minimum says. */
    QSize minimumSizeHint() const override;

    enum Page { General, Hazards, Crew };
    explicit ShowSettingsDialog(Doc *doc, QWidget *parent = nullptr, Page page = General);

    QTabWidget *tabs() const { return m_tabs; }
    HazardSettingsPage *hazardsPage() const { return m_hazards; }
    /** The Crew tab: the show's crew stations (docs/design/CREW_CALLS.md) */
    CrewSettingsPage *crewPage() const { return m_crew; }
    /** Opened to read only (in Operate): OK applies nothing */
    bool isReadOnly() const { return m_readOnly; }

    /** Open Show Settings on @p page: every hazard surface (the footer
     *  chip, the Run tab, Fixture Properties, Show Review, File ▸ Control Surfaces…)
     *  opens the Hazards tab this way. The app's opener runs it (modal,
     *  then a handout or reset it asked for); with none (tests), a dialog
     *  is shown and returned. */
    static ShowSettingsDialog *openPage(Doc *doc, QWidget *parent, Page page);
    static void setOpener(const std::function<void(QWidget *, Page)> &opener);

    /** The PIN the dialog will set on OK: empty for none. */
    bool pinWillBeSet() const { return !m_newPinHash.isEmpty(); }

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

private slots:
    void slotSetPin();
    void slotRemovePin();
    void slotHandout();
    void slotReset();
    void updateEnabled();

private:
    void updatePinText();
    /** Everything OK does except closing: false when something was refused
     *  (said; test mode keeps it in lastRefusal()) */
    bool applyAll();

private:
    Doc *m_doc;
    QCheckBox *m_openInOperate;
    QCheckBox *m_remoteGo;
    QCheckBox *m_lockDesign;
    QCheckBox *m_teaching;
    QCheckBox *m_allowOutput;
    QCheckBox *m_allowShowControl;
    QCheckBox *m_holdBlindControl;
    QLineEdit *m_lesson;
    QLineEdit *m_link;
    QPushButton *m_handout;
    bool m_handoutRequested = false;
    bool m_resetRequested = false;
    QPushButton *m_reset;
    QTabWidget *m_tabs = nullptr;
    HazardSettingsPage *m_hazards = nullptr;
    CrewSettingsPage *m_crew = nullptr;
    /** Opened while the show ran (Operate): only to read, whatever the
     *  mode at OK (safety re-review S4) */
    bool m_readOnly = false;
    QLabel *m_pinText;
    QPushButton *m_setPin;
    QPushButton *m_removePin;
    QPushButton *m_apply = nullptr;
    /** What OK writes: the hash now (unchanged), a new one, or none */
    QString m_newPinHash;
};

/** @} */

#endif
