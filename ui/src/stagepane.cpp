/*
  Q Light Controller Plus
  stagepane.cpp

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
#include <QVBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <QTimer>
#include <QActionGroup>

#include "stagepane.h"
#include "structurestudioview.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "statecolours.h"
#include "showlevel.h"
#include "doc.h"

using namespace ShowTree;

StagePane::StagePane(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("stagePane"));
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);

    // What is live, over the picture.
    m_live = new QLabel(this);
    m_live->setObjectName(QStringLiteral("stagePaneLive"));
    m_live->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_live->setMinimumWidth(1);
    v->addWidget(m_live);

    m_view = new StructureStudioView(doc, StructureStudioView::StageKind, 0, this);
    m_view->setObjectName(QStringLiteral("stagePaneView"));
    m_view->setPlane(StructureStudioView::Angled);
    m_view->setStandOnCentreStage(true);
    m_view->setLocked(true);
    m_view->setLiveValues(true);
    m_view->setMinimumSize(160, 120);
    v->addWidget(m_view, 1);

    // Something keeps the lights off the picture: said, with the way out.
    m_blocked = new QWidget(this);
    m_blocked->setObjectName(QStringLiteral("stagePaneBlocked"));
    {
        QHBoxLayout *h = new QHBoxLayout(m_blocked);
        h->setContentsMargins(6, 2, 6, 2);
        m_blockedText = new QLabel(m_blocked);
        m_blockedText->setObjectName(QStringLiteral("stagePaneBlockedText"));
        m_blockedText->setWordWrap(true);
        h->addWidget(m_blockedText, 1);
        m_blockedFix = new QPushButton(tr("Turn Off"), m_blocked);
        m_blockedFix->setObjectName(QStringLiteral("stagePaneBlockedFix"));
        m_blockedFix->setFocusPolicy(Qt::NoFocus);
        connect(m_blockedFix, &QPushButton::clicked, this, [this]() {
            m_doc->inputOutputMap()->setBlackout(false);
            refresh();
        });
        h->addWidget(m_blockedFix);
    }
    m_blocked->hide();
    v->addWidget(m_blocked);

    // Three controls: View, Fit, the window.
    QHBoxLayout *bar = new QHBoxLayout();
    bar->setContentsMargins(0, 0, 0, 0);
    m_plane = new QToolButton(this);
    m_plane->setObjectName(QStringLiteral("stagePaneViewMenu"));
    m_plane->setPopupMode(QToolButton::InstantPopup);
    m_plane->setToolButtonStyle(Qt::ToolButtonTextOnly);
    {
        QMenu *m = new QMenu(m_plane);
        QActionGroup *g = new QActionGroup(m);
        const QList<QPair<QString, int>> planes = {
            { tr("45°"), int(StructureStudioView::Angled) },
            { tr("Top"), int(StructureStudioView::Top) },
            { tr("Front"), int(StructureStudioView::Front) },
        };
        for (const auto &p : planes)
        {
            QAction *a = m->addAction(p.first);
            a->setCheckable(true);
            a->setChecked(p.second == int(StructureStudioView::Angled));
            a->setData(p.second);
            g->addAction(a);
            connect(a, &QAction::triggered, this, [this, a]() {
                m_plane->setText(tr("View: %1").arg(a->text()));
                setPlaneFromMenu(a->data().toInt());
            });
        }
        m_plane->setMenu(m);
        m_plane->setText(tr("View: %1").arg(planes.first().first));
    }
    bar->addWidget(m_plane);
    m_fit = new QToolButton(this);
    m_fit->setObjectName(QStringLiteral("stagePaneFit"));
    m_fit->setText(tr("Fit"));
    m_fit->setToolTip(tr("The whole rig in the picture"));
    connect(m_fit, &QToolButton::clicked, this, [this]() { m_view->fitToRig(); });
    bar->addWidget(m_fit);
    bar->addStretch(1);
    m_popOut = new QToolButton(this);
    m_popOut->setObjectName(QStringLiteral("stagePanePopOut"));
    m_popOut->setText(tr("Rig Overview ⇱"));
    m_popOut->setToolTip(tr("The Rig Overview in a window of its own, with all its views (⇧⌘R)"));
    connect(m_popOut, &QToolButton::clicked, this, &StagePane::popOutRequested);
    bar->addWidget(m_popOut);
    m_close = new QToolButton(this);
    m_close->setObjectName(QStringLiteral("stagePaneClose"));
    m_close->setAutoRaise(true);
    m_close->setText(QStringLiteral("×"));      // ×
    m_close->setToolTip(tr("Hide the rig"));
    m_close->hide();
    connect(m_close, &QToolButton::clicked, this, &StagePane::closeRequested);
    bar->addWidget(m_close);
    v->addLayout(bar);

    m_timer = new QTimer(this);
    m_timer->setInterval(500);
    connect(m_timer, &QTimer::timeout, this, &StagePane::refresh);
    connect(m_doc->inputOutputMap(), &InputOutputMap::blackoutChanged, this, &StagePane::refresh);
    connect(StateColours::instance(), &StateColours::changed, this, &StagePane::refresh);
    refresh();
}

StagePane::~StagePane()
{
}

bool StagePane::wantedAtThisLevel()
{
    ShowLevel *lv = ShowLevel::instance();
    return lv != nullptr && lv->applies() && lv->effectiveLevel() == ShowLevel::Student;
}

void StagePane::setLiveSource(const std::function<QString(bool *)> &source)
{
    m_liveSource = source;
    refresh();
}

void StagePane::setCloseable(bool closeable)
{
    m_close->setVisible(closeable);
}

void StagePane::setPlaneFromMenu(int plane)
{
    m_view->setPlane(StructureStudioView::Plane(plane));
    m_view->fitToRig();
}

QString StagePane::liveText() const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return QString();
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            const quint32 c = st->runningCue(l.id);
            if (c != invalidId())
                return tr("LIVE · %1").arg(st->cueLabel(l, l.indexOf(c)));
        }
    const quint32 pv = st->previewedCue();
    if (pv != invalidId())
        if (const CueList *l = st->listOfCue(pv))
            return tr("PREVIEW · %1").arg(st->cueLabel(*l, l->indexOf(pv)));
    return tr("Nothing playing");
}

QString StagePane::blockedText() const
{
    if (m_doc->inputOutputMap()->blackout())
        return tr("Not showing the lights: Blackout is on.");
    return QString();
}

void StagePane::refresh()
{
    bool playing = false;
    QString live = m_liveSource ? m_liveSource(&playing) : QString();
    if (live.isEmpty())
    {
        live = liveText();
        playing = live.startsWith(tr("LIVE")) || live.startsWith(tr("PREVIEW"));
    }
    if (m_live->text() != live)
        m_live->setText(live);
    const QString chip = QStringLiteral("QLabel { %1 border-radius: 3px; padding: 1px 6px; }")
                             .arg(playing ? StateColours::chipStyle(StateColours::Live)
                                          : StateColours::outlineStyle(StateColours::Muted)
                                                + StateColours::textStyle(StateColours::Muted));
    if (m_live->styleSheet() != chip)
        m_live->setStyleSheet(chip);
    const QString blocked = blockedText();
    m_blockedText->setText(blocked);
    m_blocked->setVisible(!blocked.isEmpty());
    const QString strip = QStringLiteral("QWidget#stagePaneBlocked { %1 }").arg(StateColours::chipStyle(StateColours::Warn));
    if (m_blocked->styleSheet() != strip)
        m_blocked->setStyleSheet(strip);
}

void StagePane::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    refresh();
    m_timer->start();
}

void StagePane::hideEvent(QHideEvent *ev)
{
    m_timer->stop();
    QWidget::hideEvent(ev);
}
