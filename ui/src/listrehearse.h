/*
  Q Light Controller Plus
  listrehearse.h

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

#ifndef LISTREHEARSE_H
#define LISTREHEARSE_H

#include <QObject>
#include <QPointer>

#include "teachingsettings.h"
#include "qlcui_export.h"

class RehearseReportDialog;
class OperatorVoice;
class RehearseBar;
class QBoxLayout;
class Rehearsal;
class QWidget;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Rehearse a cue list on its own (docs/design/REHEARSAL_MODE.md A): the
 * Run tab's Rehearse… and the Show Tree's list ▸ Rehearse… (which lands on
 * the Run tab). A Rehearsal on the list's own clock, the Shows tab's bar
 * (RehearseBar) put in the host's layout, and its report at the end.
 *
 * The GO needs nothing of its own here: every GO -- the Run tab's, Space,
 * a board's, a pad's, the bar's -- enters through ShowControl::run(), which
 * hands it to the rehearsal while it runs.
 */
class QLC_UI_EXPORT ListRehearse final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(ListRehearse)

public:
    /** The bar goes into @p layout at @p index (shown only while a
     *  rehearsal runs); dialogs are parented to @p host */
    ListRehearse(Doc *doc, QWidget *host, QBoxLayout *layout, int index);
    ~ListRehearse();

    /** Why list @p listId can't be rehearsed now; empty: it can */
    QString blockedReason(quint32 listId) const;
    /** The start box (student, scoring), then begin(). False: refused
     *  (said in @p why) or cancelled. */
    bool start(quint32 listId, QString *why = nullptr);
    /** Begin at once, from call @p fromCall (its count-in first); @p onRig:
     *  each GO goes out for real too (Rehearsal mode only, else ignored) */
    bool begin(quint32 listId, const QString &student, const TeachingSettings::Rehearse &settings,
               int fromCall = 0, QString *why = nullptr, bool onRig = false);
    /** End it; with @p report, the report opens */
    void end(bool report = true);

    bool active() const;
    Rehearsal *rehearsal() const;
    RehearseBar *bar() const { return m_bar; }
    RehearseReportDialog *report() const { return m_report.data(); }

signals:
    /** A rehearsal began or ended */
    void changed();
    /** A line for the status bar */
    void said(const QString &text);

private:
    Doc *m_doc;
    QPointer<QWidget> m_host;
    QPointer<QBoxLayout> m_layout;
    int m_index;
    RehearseBar *m_bar = nullptr;
    QPointer<Rehearsal> m_rehearsal;
    QPointer<RehearseReportDialog> m_report;
    OperatorVoice *m_voice = nullptr;
};

/** @} */

#endif
