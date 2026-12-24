/*
  Q Light Controller Plus
  hazardsettingspage.h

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

#ifndef HAZARDSETTINGSPAGE_H
#define HAZARDSETTINGSPAGE_H

#include <QWidget>
#include <QHash>
#include <QPixmap>
#include <functional>

#include "outputrulekeeper.h"
#include "qlcui_export.h"

class QCheckBox;
class QComboBox;
class QDialog;
class QPainter;
class QPrinter;
class QListWidget;
class QScrollArea;
class QListWidgetItem;
class QLineEdit;
class QPushButton;
class QToolButton;
class QLabel;
class QGridLayout;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * File ▸ Show Settings ▸ Hazards (hazard workflow H1, board Q406): the one
 * place a show's spotters are named and given their hazards. The spotters
 * list (the built-in Board operator, who holds with this computer's keys,
 * and the people who hold from their phones: add, rename, remove, each with
 * the hazards they watch, given or taken there too), each
 * hazard's spotters as chips (every one ticked must hold it), and the cues
 * that fire hazards with whom each needs. What a phone needs works at
 * once, each its own step (setStepSink(): Show Settings' Cancel and its
 * Undo take it back): Add (the spotter's QR drawn there and then), the
 * Spotters use their phones tick (web access started if it is off) and New
 * QR. Rename, Remove and the chips edit a copy that Show
 * Settings' OK (or Apply) applies (OutputRuleKeeper::setSpotterPlan()).
 */
class QLC_UI_EXPORT HazardSettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit HazardSettingsPage(Doc *doc, QWidget *parent = nullptr);

    /** Where a change that works at once is recorded, with what takes it
     *  back: Show Settings' Cancel and Undo. Without one (the page alone)
     *  nothing is recorded. */
    using StepSink = std::function<void(const QString &what, const std::function<void()> &undo)>;
    void setStepSink(const StepSink &sink) { m_sink = sink; }
    /** Print QR Codes…: what runs it (Show Settings, with both tabs' phones).
     *  It answers what to say on the page (empty: printed or cancelled).
     *  Without one the button is hidden. */
    void setPrinter(const std::function<QString()> &print);
    /** A line on the page's message line (Show Settings' Undo says what it took back) */
    void notify(const QString &text) { say(text); }

    /** Hazard workflow H2 (board Q410 A): "Spotters use their phones".
     *  Ticking it needs a PIN (asked for there and then through the
     *  pinProvider, else refused and said). In the show at once, its own
     *  step: on, web access is started if it is off and made reachable
     *  from the network (the show network only when this computer is on
     *  it). False, said on the page, when refused: the box stays as it was. */
    bool setPhones(bool on);
    bool phones() const { return m_plan.phones; }
    /** How the page finds out whether the show has a PIN, and asks for
     *  one (Show Settings' own Set PIN: true when it ended up with one).
     *  Without them, the show's own PIN is read and none is asked. */
    void setPinProvider(const std::function<bool()> &hasPin, const std::function<bool()> &askPin);
    /** The show's PIN changed (set, changed, removed) */
    void pinChanged();
    /** The plan copied again from the show (after Apply) */
    void reload();
    /** Whether the page holds edits the show does not have yet */
    bool pending() const;

    /** What a spotter's QR says: "http://172.18.2.10:9999/spotter?s=3&t=…",
     *  paired by id and their own secret (never their name). Empty when
     *  this computer has no address a phone can reach, or for an id that
     *  is not a named spotter. */
    QString spotterLink(quint32 id) const;
    /** The same without the secret, as shown as text under the QR:
     *  "http://172.18.2.10:9999/spotter" */
    QString spotterAddress() const;
    /** The spotter's QR is live: the show has this spotter, their token
     *  and the phones on. Only a live one is shown. */
    bool qrLive(quint32 id) const;
    /** A new QR for spotter @p id (a lost card), in the show at once: the
     *  old one stops working and a phone paired by it is let go. */
    bool reissue(quint32 id);

    QCheckBox *phonesCheck() const { return m_phones; }
    QLabel *phonesStatus() const { return m_phonesStatus; }
    QLabel *addressLabel() const { return m_addressLabel; }
    QPushButton *setPinButton() const { return m_setPin; }
    /** Print QR Codes… (the crew stations' and the spotters') */
    QPushButton *printButton() const { return m_print; }
    QPushButton *newQrButton() const { return m_newQr; }
    QComboBox *addressPicker() const { return m_addressPick; }
    /** The picked spotter's QR, in the window their row's QR button opens
     *  (cleared for the Board operator and when no QR is live), and its address as text
     *  under it */
    QLabel *qrLabel() const { return m_qr; }
    QLabel *qrCaption() const { return m_qrCaption; }
    /** The line beside the status for a pending change, a new QR, a save
     *  that is owed */
    QLabel *phonesNote() const { return m_phonesNote; }

    /** What OK applies */
    OutputRuleKeeper::SpotterPlan plan() const { return m_plan; }
    /** Whether the page itself was edited (not whether the show's plan
     *  moved on meanwhile: OK then applies the other tabs alone) */
    bool changed() const;
    /** Read-only (Operate: spotters change in Design) */
    void setReadOnly(bool readOnly);
    bool isReadOnly() const { return m_readOnly; }

    /** Add a spotter called @p name (Add with the name typed): false, said
     *  on the page, for an empty or taken name or one past the most. */
    bool addSpotter(const QString &name);
    bool renameSpotter(quint32 id, const QString &name);
    void removeSpotter(quint32 id);
    /** Tick (or untick) spotter @p id on hazard @p fixtureId's list */
    void setOnList(quint32 fixtureId, quint32 id, bool on);
    /** Hazard @p fixtureId: its spotters must hold as well as arm */
    void setMustHold(quint32 fixtureId, bool on);

    /** The same in Rehearsal: from then on a list of its own there */
    void setOnRehearsalList(quint32 fixtureId, quint32 id, bool on);
    /** Rehearsal's own list opened, or (false) the same as Operate again */
    void setOwnRehearsalList(quint32 fixtureId, bool own);
    /** What hazard @p fixtureId starts as in @p mode, this page's edits first */
    OutputRuleKeeper::Firing startsAs(quint32 fixtureId, OutputRuleKeeper::ShowMode mode) const;
    void setStartsAs(quint32 fixtureId, OutputRuleKeeper::ShowMode mode, OutputRuleKeeper::Firing firing);
    /** OK: the Dry or Live edits into the show (beside plan()) */
    void applyStartsAs();

    /** The chip for spotter @p id on hazard @p fixtureId's row */
    QToolButton *chip(quint32 fixtureId, quint32 id) const;
    /** The same on Rehearsal's own list (none while it is Operate's) */
    QToolButton *rehearsalChip(quint32 fixtureId, quint32 id) const;
    /** The row's words: "needs: Board operator and SL pyro" */
    QLabel *needsLabel(quint32 fixtureId) const;
    /** Let go of what hazard @p fixtureId kept from an older show (its hazard type)
     *  (H3, the one pin): Design only, the show's PIN when it has one;
     *  disarms, logs, one undo step (undoLastClear(), and the Monitor's).
     *  False, said, when refused. */
    bool clearKept(quint32 fixtureId);
    bool undoLastClear();
    /** Tests: run as the PIN dialog of clearKept() returns (the show may
     *  change meanwhile) */
    static void setAfterPinHook(const std::function<void()> &hook);
    /** The row's Clear Kept Protections… button (none when it keeps nothing) */
    QToolButton *clearKeptButton(quint32 fixtureId) const { return m_clearKept.value(fixtureId, nullptr); }

    QListWidget *spotterList() const { return m_list; }
    QListWidget *cueList() const { return m_cues; }
    QLabel *problemLine() const { return m_problems; }
    QLabel *messageLine() const { return m_message; }

protected:
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void rebuild();
    void rebuildList();
    void rebuildRows();
    /** Spotter @p id's row in the list: name, hazards, phone, buttons */
    QWidget *spotterRow(quint32 id);
    void layoutSpotterRows();
    void layoutHazardRows();
    void refreshPhoneBadges();
    void rebuildCues();
    /** Different for Rehearsal… (@p own) or Same as Operate */
    QToolButton *rehearsalButton(quint32 fixtureId, const QString &text, const QString &tip, bool own);
    QList<quint32> inOrder(const QList<quint32> &list) const;
    bool startsAsPending() const;
    void updateButtons();
    void say(const QString &text);
    void refreshPhones();
    bool hasPin() const;
    /** @p edit made on the show's plan (applied: false and @p why when the
     *  keeper refuses it), this page's and the plan it opened with, so
     *  changed() still means the page's pending edits only. The page's
     *  copy is marked fresh only if it was before (a plan changed elsewhere
     *  since is still refused at OK). */
    bool editLive(const std::function<void(OutputRuleKeeper::SpotterPlan &)> &edit, QString *why = nullptr);
    void step(const QString &what, const std::function<void()> &undo);
    void showQr();
    void phonesSay(const QString &text);
    QString nameOf(quint32 id) const;
    QString namesOf(const QList<quint32> &ids) const;

private:
    Doc *m_doc;
    OutputRuleKeeper::SpotterPlan m_plan;
    /** The plan as the page opened: changed() is the page's own edits */
    OutputRuleKeeper::SpotterPlan m_opened;
    bool m_readOnly = false;
    QListWidget *m_list = nullptr;
    QLineEdit *m_name = nullptr;
    QPushButton *m_add = nullptr;
    /** By spotter id: "Phone here" / "No phone", and the QR button */
    QHash<quint32, QLabel *> m_phoneBadges;
    QHash<quint32, QPushButton *> m_qrButtons;
    /** The window a spotter's QR shows in */
    QDialog *m_qrBox = nullptr;
    QToolButton *m_phonesDetails = nullptr;
    QWidget *m_rowsHost = nullptr;
    QGridLayout *m_rows = nullptr;
    QScrollArea *m_rowsScroll = nullptr;
    QLabel *m_noHazards = nullptr;
    QListWidget *m_cues = nullptr;
    QLabel *m_problems = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_readOnlyLine = nullptr;
    QCheckBox *m_phones = nullptr;
    QLabel *m_phonesStatus = nullptr;
    QLabel *m_addressLabel = nullptr;
    QLabel *m_qr = nullptr;
    QLabel *m_qrCaption = nullptr;
    QLabel *m_phonesNote = nullptr;
    QString m_phonesText;
    QPushButton *m_setPin = nullptr;
    QPushButton *m_print = nullptr;
    QPushButton *m_record = nullptr;
    StepSink m_sink;
    std::function<QString()> m_printer;
    QPushButton *m_newQr = nullptr;
    QComboBox *m_addressPick = nullptr;
    std::function<bool()> m_hasPin;
    std::function<bool()> m_askPin;
    bool m_updating = false;
    QHash<QPair<quint32, quint32>, QToolButton *> m_chips;
    QHash<QPair<quint32, quint32>, QToolButton *> m_rehearsalChips;
    /** Dry or Live as edited here, by fixture and mode, until OK */
    QHash<QPair<quint32, int>, OutputRuleKeeper::Firing> m_startsAs;
    /** Hazards whose Rehearsal list is open here, the same as Operate's or not yet */
    QSet<quint32> m_ownRehearsal;
    QHash<quint32, QLabel *> m_needs;
    QHash<quint32, QToolButton *> m_clearKept;
    std::function<void()> m_lastClearUndo;
};

/** @} */

#endif
