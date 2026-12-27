/*
  Q Light Controller Plus
  rehearsebar.h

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

#ifndef REHEARSEBAR_H
#define REHEARSEBAR_H

#include <QDialog>
#include <QPointer>
#include <QWidget>

#include "teachingsettings.h"
#include "qlcui_export.h"

class QDoubleSpinBox;
class QTableWidget;
class QPushButton;
class QToolButton;
class QLineEdit;
class QCheckBox;
class QLabel;
class Rehearsal;
class OperatorVoice;

/** @addtogroup ui_shows
 * @{
 */

/**
 * Rehearse's calls on the Shows tab (board Q445, docs/features/shows.md
 * "Rehearse"): a strip above the tracks while a rehearsal runs -- the call
 * ("Standby 3.0.1 Witch Appears", then "GO 3.0.1"), the last GO's result,
 * the running count, a GO button and End. Spoken too when the rehearsal
 * says so (the operator voice). Not a tab and not a player: the Show plays
 * as it always does, and the GO button asks ShowControl::run() like any
 * other GO.
 */
class QLC_UI_EXPORT RehearseBar final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(RehearseBar)

public:
    explicit RehearseBar(QWidget *parent = nullptr);

    /** Follow @p rehearsal (null: none); @p voice speaks the calls when
     *  its settings say so (not owned) */
    void setRehearsal(Rehearsal *rehearsal, OperatorVoice *voice);

    QString callText() const;
    QString resultText() const;
    QString countText() const;
    /** standby, go, idle: what the call strip shows now */
    QString callState() const { return m_state; }

signals:
    /** The bar's GO: a GO from the screen (the one GO path) */
    void goPressed();
    void endPressed();

private:
    void showStandby(int index);
    void showGo(int index);
    void showScored(int index);
    void showStray(const QString &why);
    void setCall(const QString &text, const QString &state);
    void updateCounts();
    void speak(const QString &text, int priority);

private:
    QPointer<Rehearsal> m_rehearsal;
    QPointer<OperatorVoice> m_voice;
    QLabel *m_chip;
    QLabel *m_call;
    QLabel *m_result;
    QLabel *m_counts;
    QLabel *m_who;
    QPushButton *m_go;
    QPushButton *m_end;
    QString m_state;
};

/**
 * Before a rehearsal: who is calling it, what will be called, and how it
 * is scored (the show's own TeachingSettings::Rehearse, changed here).
 */
class QLC_UI_EXPORT RehearseStartDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY(RehearseStartDialog)

public:
    /** @p what: "12 cues of Act 1, from 0:00"; @p list: a cue list on
     *  its own clock (the Run tab), not a Show; @p rig: offer Run on the
     *  rig (on by default: a list in Rehearsal mode) */
    RehearseStartDialog(const QString &what, const TeachingSettings::Rehearse &settings,
                        bool voiceAvailable, QWidget *parent = nullptr, bool list = false,
                        bool rig = false);

    QString student() const;
    TeachingSettings::Rehearse settings() const;
    /** Run on the rig is offered and ticked */
    bool onRig() const;

    /** The name typed last on this computer */
    static QString lastStudent();
    static void setLastStudent(const QString &name);

private:
    QLineEdit *m_student;
    QDoubleSpinBox *m_onTime;
    QDoubleSpinBox *m_missed;
    QDoubleSpinBox *m_standby;
    QCheckBox *m_speak;
    QCheckBox *m_rig = nullptr;
    TeachingSettings::Rehearse m_base;
};

/**
 * After a rehearsal: the report per student (Rehearsal::reportText()), a
 * table of each cue's result, Copy and Save CSV.
 */
class QLC_UI_EXPORT RehearseReportDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY(RehearseReportDialog)

public:
    RehearseReportDialog(const Rehearsal *rehearsal, QWidget *parent = nullptr);

    QString text() const { return m_text; }
    QString csv() const { return m_csv; }
    QTableWidget *table() const { return m_table; }
    /** Write the CSV to @p path; false with the reason in @p why */
    bool saveCsv(const QString &path, QString *why = nullptr) const;
    /** The file name Save offers: "Rehearse-Sam-Song 1.csv" */
    QString suggestedFileName() const { return m_fileName; }

private:
    QString m_text;
    QString m_csv;
    QString m_fileName;
    QTableWidget *m_table;
};

/** @} */

#endif
