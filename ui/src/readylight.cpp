/*
  Q Light Controller Plus
  readylight.cpp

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

#include <QApplication>
#include <QFontInfo>
#include <QLabel>
#include <QTimer>

#include "readylight.h"
#include "showreview.h"
#include "showstatus.h"
#include "systemtuning.h"
#include "doc.h"

ReadyLight *ReadyLight::s_instance = nullptr;

namespace
{
/* How often the light looks again with nothing changed: the battery and
   a pad can go without ShowStatus hearing. */
const int kLookMs = 5000;
const int kPulseMs = 350;
const int kPulses = 3;
} // namespace

ReadyLight::ReadyLight(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_timer(new QTimer(this))
    , m_pulseTimer(new QTimer(this))
{
    if (s_instance == nullptr)
        s_instance = this;
    m_timer->setInterval(kLookMs);
    connect(m_timer, &QTimer::timeout, this, &ReadyLight::update);
    m_timer->start();
    m_pulseTimer->setInterval(kPulseMs);
    connect(m_pulseTimer, &QTimer::timeout, this, &ReadyLight::pulse);
    /* What was marked Not a Problem in Show Review stays listed and counts
       for nothing: here, in the footer, before the house and on the phones. */
    if (s_instance == this && m_doc != nullptr && m_doc->showReview() != nullptr)
    {
        QPointer<Doc> d(m_doc);
        ShowStatus::instance()->setAcceptedTest([d](const ShowStatus::Entry &e) {
            return !d.isNull() && d->showReview() != nullptr
                   && d->showReview()->footerAccepted(e.key, e.items, e.itemData);
        });
        connect(m_doc->showReview(), &ShowReview::acceptancesChanged, this, &ReadyLight::reviewChanged);
        connect(m_doc->showReview(), &ShowReview::reviewed, this, &ReadyLight::reviewChanged);
        connect(m_doc, &Doc::loaded, this, &ReadyLight::reviewChanged);
        connect(ShowStatus::instance(), &ShowStatus::changed, this, [this]() {
            m_accepted = ShowStatus::instance()->acceptedKeys();
        });
    }
    connect(ShowStatus::instance(), &ShowStatus::changed, this, &ReadyLight::paint);
    connect(ShowStatus::instance(), &ShowStatus::changed, this, &ReadyLight::update, Qt::QueuedConnection);
    connect(StateColours::instance(), &StateColours::changed, this, &ReadyLight::paint);
    if (m_doc != nullptr)
        connect(m_doc, &Doc::modeChanged, this, [this]() {
            // Into Operate: what is true now is the start, not a drop.
            m_saidSinceReady = m_verdict != Ready;
            update();
        });
}

ReadyLight::~ReadyLight()
{
    if (s_instance == this)
    {
        s_instance = nullptr;
        ShowStatus::instance()->setAcceptedTest(ShowStatus::AcceptedTest());
    }
}

ReadyLight *ReadyLight::instance()
{
    return s_instance;
}

ReadyLight::Verdict ReadyLight::verdictOf(const QList<PreshowCheck::Line> &lines, int *checks,
                                          QString *line, QString *detail)
{
    Verdict v = Ready;
    int n = 0;
    QString first, firstCheck;
    QStringList all;
    for (const PreshowCheck::Line &l : lines)
    {
        if (l.explained)            // another line's cause: told and counted there
        {
            v = l.state == PreshowCheck::NotReady ? AtRisk
                : l.state == PreshowCheck::Check && v == Ready ? Check : v;
        }
        else if (l.state == PreshowCheck::NotReady)
        {
            v = AtRisk;
            if (first.isEmpty())
                first = l.text.isEmpty() ? l.title : l.text;
            all << PreshowCheck::stateSymbol(l.state) + QLatin1Char(' ') + (l.text.isEmpty() ? l.title : l.text);
        }
        else if (l.state == PreshowCheck::Check)
        {
            if (v == Ready)
                v = Check;
            ++n;
            if (firstCheck.isEmpty())
                firstCheck = l.text.isEmpty() ? l.title : l.text;
            all << PreshowCheck::stateSymbol(l.state) + QLatin1Char(' ') + (l.text.isEmpty() ? l.title : l.text);
        }
    }
    if (checks != nullptr)
        *checks = n;
    if (line != nullptr)
    {
        if (v == AtRisk)
            *line = first;
        else if (v == Check)
            *line = tr("Can run: %n to check", "", n);
        else
            *line = tr("Ready to open the house");
    }
    if (detail != nullptr)
        *detail = all.join(QLatin1Char('\n'));
    return v;
}

QString ReadyLight::badgeTextFor(Verdict v, int checks)
{
    switch (v)
    {
    case AtRisk: return tr("✕ STAGE AT RISK");
    case Check: return tr("▲ CHECK %1").arg(checks);
    case PreviewOnly:
        return checks == 0 ? tr("No outputs: preview only")
                           : tr("No outputs: preview only · %n to check", "", checks);
    case Ready: break;
    }
    return tr("◉ READY");
}

int ReadyLight::toCheckCount(bool noOutputs)
{
    int n = 0;
    const QList<ShowStatus::Entry> entries = ShowStatus::instance()->allEntries();
    for (const ShowStatus::Entry &e : entries)
        n += ShowStatus::instance()->counts(e) && !(noOutputs && e.key == QLatin1String("universes.nooutput"));
    return n;
}

ReadyLight::Verdict ReadyLight::shownVerdict(int *checks) const
{
    const int footer = toCheckCount(m_noOutputs);
    Verdict v = m_verdict;
    int n = m_checks;
    if (m_noOutputs)
    {
        v = PreviewOnly;
        n = footer;
    }
    else if (footer > 0)
    {
        const QList<ShowStatus::Entry> entries = ShowStatus::instance()->allEntries();
        for (const ShowStatus::Entry &e : entries)
            if (e.severity == ShowStatus::Error && ShowStatus::instance()->counts(e))
                v = AtRisk;
        if (v == Ready)
            v = Check;
        if (v == Check)
            n = qMax(n, footer);
    }
    if (checks != nullptr)
        *checks = n;
    return v;
}

void ReadyLight::reviewChanged()
{
    if (ShowStatus::instance()->acceptedKeys() != m_accepted)
        ShowStatus::instance()->acceptedChanged();      // everyone who shows the entries, this too
}

void ReadyLight::setNoOutputs(bool none)
{
    if (none == m_noOutputs)
        return;
    m_noOutputs = none;
    paint();
}

QString ReadyLight::badgeText() const
{
    int checks = 0;
    const Verdict v = shownVerdict(&checks);
    return badgeTextFor(v, checks);
}

StateColours::Role ReadyLight::role() const
{
    switch (shownVerdict())
    {
    case AtRisk: return StateColours::Risk;
    case Check: return StateColours::Warn;
    case PreviewOnly: return StateColours::Muted;
    case Ready: break;
    }
    return StateColours::Live;
}

QString ReadyLight::badgeStyle() const
{
    if (m_noOutputs)    // calm: a line round it, no fill; the app's plain size, so it is no wider than AT RISK
        return QStringLiteral("QLabel { %1 border: 1px solid palette(mid); border-radius: 4px; padding: 1px 9px; "
                              "font-size: %2px; font-weight: normal; }")
            .arg(StateColours::textStyle(StateColours::Muted))
            .arg(QFontInfo(QApplication::font()).pixelSize());
    return QStringLiteral("QLabel { %1 border-radius: 4px; padding: 2px 10px; }")
        .arg(StateColours::chipStyle(role()));
}

void ReadyLight::attach(QLabel *label)
{
    if (label == nullptr)
        return;
    m_labels << QPointer<QLabel>(label);
    if (!m_known)
        update();
    paint();
}

void ReadyLight::update()
{
    if (m_doc == nullptr)
        return;
    SystemTuning::Probe probe = SystemTuning::probeDoc(m_doc);
    SystemTuning::probeHost(&probe, false);
    apply(PreshowCheck::gather(m_doc, PreshowCheck::hooks(), probe));
}

void ReadyLight::apply(const QList<PreshowCheck::Line> &lines)
{
    int checks = 0;
    QString line, detail;
    const Verdict v = verdictOf(lines, &checks, &line, &detail);
    const Verdict was = m_verdict;
    const bool first = !m_known;
    m_known = true;
    const bool same = v == m_verdict && checks == m_checks && line == m_line && detail == m_detail;
    m_verdict = v;
    m_checks = checks;
    m_line = line;
    m_detail = detail;
    if (v == Ready)
        m_saidSinceReady = false;
    /* A drop while the show runs: three pulses and one line said, once
       until it has been ready again (never on every look). */
    const bool fell = !first && int(v) > int(was);
    if (fell && !m_noOutputs && m_doc != nullptr && m_doc->mode() == Doc::Operate && !m_saidSinceReady)
    {
        m_saidSinceReady = true;
        m_said = v == AtRisk ? tr("Stage at risk: %1").arg(line) : tr("Show check: %1").arg(line);
        m_pulses = kPulses * 2;
        m_pulseOn = true;
        m_pulseTimer->start();
        emit dropped(m_said);
    }
    if (same && !first)
        return;
    paint();
    emit changed();
}

void ReadyLight::pulse()
{
    if (m_pulses <= 0)
    {
        m_pulseTimer->stop();
        m_pulseOn = false;
        paint();
        return;
    }
    --m_pulses;
    m_pulseOn = !m_pulseOn;
    paint();
}

void ReadyLight::paint()
{
    /* A pulse swaps the chip for its outline (the words stay): the badge
       never disappears, never changes size. */
    const QString style = m_pulses > 0 && !m_pulseOn
        ? QStringLiteral("QLabel { %1 border-radius: 4px; padding: 0px 8px; font-weight: bold; }")
              .arg(StateColours::outlineStyle(role()) + StateColours::textStyle(role()))
        : badgeStyle();
    const QString line = m_noOutputs ? tr("Nothing is patched to an output, so nothing reaches a rig: "
                                         "looks play on screen only. Give a universe an output in "
                                         "Connections to light the rig.")
                                    : m_line;
    QString tip = line;
    if (!m_detail.isEmpty() && m_detail != line)
        tip += QStringLiteral("\n\n") + m_detail;
    tip += QStringLiteral("\n\n") + tr("Click for Before the House Opens");
    for (const QPointer<QLabel> &l : std::as_const(m_labels))
    {
        if (l.isNull())
            continue;
        if (l->text() != badgeText())
            l->setText(badgeText());
        if (l->styleSheet() != style)
            l->setStyleSheet(style);
        l->setToolTip(tip);
        l->setAccessibleName(badgeText());
        l->setAccessibleDescription(line);
    }
}
