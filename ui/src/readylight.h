/*
  Q Light Controller Plus
  readylight.h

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

#ifndef READYLIGHT_H
#define READYLIGHT_H

#include <QObject>
#include <QPointer>
#include <QString>

#include "preshowcheck.h"
#include "statecolours.h"
#include "qlcui_export.h"

class QLabel;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * One "is the show ready?" light (R2, docs/design/RUN_AT_A_GLANCE.md): the
 * Run tab's header and the footer show the same badge, fed by Before the
 * House Opens (PreshowCheck::gather()):
 *
 *  - ◉ READY            every line ready (or not used)
 *  - ▲ CHECK 2          can run: lines to check, none that the audience sees
 *  - ✕ STAGE AT RISK    a line not ready: the audience will see it
 *  - No outputs: preview only, calm: nothing reaches a rig, so nothing on
 *    stage is at risk (setNoOutputs())
 *
 * Word and symbol, never colour alone. A drop while the show is in Operate
 * (Ready to Check, or to At risk) pulses the badges three times and is
 * spoken once (UX-53), never again until it has been ready since (UX-74).
 * Looked at again every few seconds and on every ShowStatus change; the
 * host part of the look never starts a process (SystemTuning::probeHost(),
 * shallow).
 */
class QLC_UI_EXPORT ReadyLight final : public QObject
{
    Q_OBJECT

public:
    enum Verdict { Ready, Check, AtRisk, PreviewOnly };
    Q_ENUM(Verdict)

    explicit ReadyLight(Doc *doc, QObject *parent = nullptr);
    ~ReadyLight() override;

    /** The app's one light (null until the app makes it). */
    static ReadyLight *instance();

    /** Before the House Opens' verdict, as last looked at. */
    Verdict verdict() const { return m_verdict; }
    /** What the badges say now, on the Run tab and in the footer alike:
     *  verdict() raised at once by a footer entry it has not looked at yet,
     *  or PreviewOnly without an output. @a checks: how many to check. */
    Verdict shownVerdict(int *checks = nullptr) const;
    /** Nothing is patched to an output (App::rigHasOutputs()). */
    void setNoOutputs(bool none);
    /** The footer's entries that want a look: not notes, not what was marked
     *  Not a Problem in Show Review, and with no output anywhere not "universes with no output" either (the badge says it). */
    static int toCheckCount(bool noOutputs);
    /** "◉ READY", "▲ CHECK 2", "✕ STAGE AT RISK", "No outputs: preview
     *  only". */
    QString badgeText() const;
    /** The line beside it: "Ready to open the house", "Can run: 2 to
     *  check", the first line the audience will see. */
    QString line() const { return m_line; }
    /** Every line not ready or to check, one each, for a tooltip. */
    QString detail() const { return m_detail; }
    int checkCount() const { return m_checks; }
    StateColours::Role role() const;
    /** The badge's stylesheet: its role's chip. */
    QString badgeStyle() const;

    /** What the verdict is for @a lines (the pure part, for the tests). */
    static Verdict verdictOf(const QList<PreshowCheck::Line> &lines, int *checks = nullptr,
                             QString *line = nullptr, QString *detail = nullptr);
    static QString badgeTextFor(Verdict v, int checks);

    /** Paint @a label as the badge: its words, colours and tooltip, and the
     *  pulse on a drop. Kept current from now on. */
    void attach(QLabel *label);

    /** Look again now (also on a timer, and on ShowStatus changes). */
    void update();
    /** As update(), from @a lines (the tests). */
    void apply(const QList<PreshowCheck::Line> &lines);

    /** Pulses the drop started that are still to come (0 when still). */
    int pulsesLeft() const { return m_pulses; }
    /** What was said on the last drop (empty: nothing yet). */
    QString lastSaid() const { return m_said; }

signals:
    void changed();
    /** The verdict fell while in Operate: @a text is said once. */
    void dropped(const QString &text);

private:
    /** Show Review's answers changed: the footer's entries that are marked
     *  Not a Problem may be others now. */
    void reviewChanged();
    void paint();
    void pulse();

    Doc *m_doc;
    Verdict m_verdict = Ready;
    int m_checks = 0;
    QString m_line;
    QString m_detail;
    bool m_known = false;
    bool m_noOutputs = false;
    QStringList m_accepted;     ///< ShowStatus::acceptedKeys(), as last shown
    /** Said once a drop; again only after being ready since. */
    bool m_saidSinceReady = false;
    QString m_said;
    int m_pulses = 0;
    bool m_pulseOn = false;
    QTimer *m_timer;
    QTimer *m_pulseTimer;
    QList<QPointer<QLabel>> m_labels;
    static ReadyLight *s_instance;
};

/** @} */

#endif
