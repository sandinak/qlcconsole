/*
  Q Light Controller Plus
  tipchip.cpp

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

#include <QHBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QStatusBar>
#include <QLabel>
#include <QTimer>
#include <QMenu>

#include "tipchip.h"
#include "tips.h"
#include <QApplication>
#include "footericons.h"
#include "statecolours.h"

TipChip::TipChip(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("tipChip"));
    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->setContentsMargins(6, 0, 2, 0);
    lay->setSpacing(6);

    m_lead = new QLabel(tr("Tip:"), this);
    m_lead->setObjectName(QStringLiteral("tipLead"));
    QFont f = m_lead->font();
    f.setBold(true);
    m_lead->setFont(f);
    lay->addWidget(m_lead);

    m_text = new QLabel(this);
    m_text->setObjectName(QStringLiteral("tipText"));
    /* The footer fits its chips to the window (App::fitStatusBar()): the
       sentence gives way first, whole in its tooltip. */
    m_text->setMinimumWidth(80);
    lay->addWidget(m_text);

    m_showMe = new QPushButton(tr("Show Me"), this);
    m_showMe->setObjectName(QStringLiteral("tipShowMe"));
    m_showMe->setToolTip(tr("Show where this is"));
    m_showMe->setFocusPolicy(Qt::NoFocus);
    connect(m_showMe, &QPushButton::clicked, this, &TipChip::showMe);
    lay->addWidget(m_showMe);

    m_gotIt = new QPushButton(tr("Got It"), this);
    m_gotIt->setObjectName(QStringLiteral("tipGotIt"));
    m_gotIt->setToolTip(tr("Put this tip away. It won't show again on this computer."));
    m_gotIt->setFocusPolicy(Qt::NoFocus);
    connect(m_gotIt, &QPushButton::clicked, this, &TipChip::gotIt);
    lay->addWidget(m_gotIt);

    m_more = new QToolButton(this);
    m_more->setObjectName(QStringLiteral("tipMore"));
    m_more->setText(QStringLiteral("⋯"));
    m_more->setToolTip(tr("Turn off this tip, or all tips"));
    m_more->setFocusPolicy(Qt::NoFocus);
    m_more->setPopupMode(QToolButton::InstantPopup);
    m_menu = new QMenu(m_more);
    m_menu->setObjectName(QStringLiteral("tipMoreMenu"));
    connect(m_menu, &QMenu::aboutToShow, this, &TipChip::fillMenu);
    m_more->setMenu(m_menu);
    fillMenu();
    lay->addWidget(m_more);

    /* A calm outline, never a warning's fill: a tip is not a problem. */
    auto style = [this]() {
        setStyleSheet(QStringLiteral("QFrame#tipChip { %1 border-radius: 3px; }")
                      .arg(StateColours::outlineStyle(StateColours::Muted, 1)));
        /* Its buttons are footer chips: the page's text, moved until it
           reads on the footer (Blind's blue too, FooterChips), on a clear
           face in a thin outline. A native push button drew a light face
           whose words did not read on the light themes (footercontrast:
           Got It 1.2:1 on tan, train/next-m 2026-12-20). */
        const QString ink = QApplication::palette().color(QPalette::WindowText).name();
        const QString sheet = QStringLiteral("%1 { color: %2; %3 border-radius: 3px; padding: 0 6px; }");
        const QString line = StateColours::outlineStyle(StateColours::Muted, 1);
        FooterChips::setStyle(m_showMe, sheet.arg(QStringLiteral("QPushButton"), ink, line));
        FooterChips::setStyle(m_gotIt, sheet.arg(QStringLiteral("QPushButton"), ink, line));
        FooterChips::setStyle(m_more, sheet.arg(QStringLiteral("QToolButton"), ink, line));
        // Its words too: on Blind's blue the page's text alone read 3.5:1 (Linux).
        FooterChips::setStyle(m_lead, QStringLiteral("QLabel { color: %1; }").arg(ink));
        FooterChips::setStyle(m_text, QStringLiteral("QLabel { color: %1; }").arg(ink));
    };
    style();
    connect(StateColours::instance(), &StateColours::changed, this, style);

    /* Never takes the keyboard: Esc and every key stay with the work. */
    setFocusPolicy(Qt::NoFocus);

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        tick(1000, window() != nullptr && window()->isActiveWindow());
    });

    Tips *tips = Tips::instance();
    connect(tips, &Tips::tipShown, this, &TipChip::showTip);
    connect(tips, &Tips::tipWithdrawn, this, &TipChip::withdraw);
    hide();
}

QString TipChip::text() const
{
    return m_text->text();
}

void TipChip::fillMenu()
{
    m_menu->clear();
    if (Tips::instance()->forcedOn())
    {
        QAction *a = m_menu->addAction(tr("Tips Turned On by Your Instructor"));
        a->setObjectName(QStringLiteral("tipInstructorOn"));
        a->setEnabled(false);
        return;
    }
    QAction *one = m_menu->addAction(tr("Don't Show This Tip"), this, &TipChip::dontShowThisTip);
    one->setObjectName(QStringLiteral("tipDontShow"));
    QAction *all = m_menu->addAction(tr("Turn Off Tips"), this, &TipChip::turnOffTips);
    all->setObjectName(QStringLiteral("tipTurnOff"));
}

void TipChip::showTip(const QString &id)
{
    const Tips::Tip t = Tips::row(id);
    if (t.id.isEmpty())
        return;
    m_id = id;
    m_text->setText(t.text);
    m_text->setToolTip(t.text);
    m_upMs = 0;
    m_activeMs = 0;
    m_seen = false;
    fillMenu();
    show();
    m_timer->start();
}

void TipChip::tick(int ms, bool active)
{
    if (m_id.isEmpty())
        return;
    if (!Tips::instance()->mayStay())
    {
        withdraw();
        return;
    }
    m_upMs += ms;
    if (active)
        m_activeMs += ms;
    if (!m_seen && m_activeMs >= seenMs())
    {
        m_seen = true;
        Tips::instance()->setSeen(m_id);
    }
    if (m_upMs >= lifeMs())
        close(m_seen);
}

void TipChip::close(bool seen)
{
    if (m_id.isEmpty())
        return;
    const QString id = m_id;
    if (seen)
        Tips::instance()->setSeen(id);
    m_id.clear();
    m_timer->stop();
    hide();
    Tips::instance()->hidden(id);
}

void TipChip::withdraw()
{
    close(m_seen);
}

void TipChip::gotIt()
{
    close(true);
}

void TipChip::showMe()
{
    const QString id = m_id;
    close(true);
    Tips::instance()->showMe(id);
}

void TipChip::dontShowThisTip()
{
    if (m_id.isEmpty())
        return;
    Tips::instance()->setOff(m_id, true);
    close(true);
}

void TipChip::turnOffTips()
{
    close(true);
    Tips::instance()->setEnabled(false);
    if (QStatusBar *bar = qobject_cast<QStatusBar *>(parentWidget()))
        bar->showMessage(tr("Tips are off. View ▸ Tips or Settings ▸ General turns them back on."), 10000);
}
