/*
  Q Light Controller Plus
  surfacekeyline.cpp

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
#include <QLabel>
#include <QPushButton>
#include <QToolTip>

#include "surfacekeyline.h"
#include "surfacemap.h"
#include "statecolours.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "doc.h"

SurfaceKeyLine::SurfaceKeyLine(SurfaceMaps *maps, QWidget *parent)
    : QWidget(parent)
    , m_maps(maps)
    , m_key(new QLabel(this))
    , m_job(new QLabel(this))
    , m_kept(new QLabel(this))
    , m_change(new QPushButton(tr("Change Its Job…"), this))
    , m_clear(new QPushButton(tr("Clear"), this))
    , m_undo(new QPushButton(tr("Undo"), this))
{
    setObjectName(QStringLiteral("surfaceKeyLine"));
    QHBoxLayout *h = new QHBoxLayout(this);
    h->setContentsMargins(0, 4, 0, 4);
    m_key->setObjectName(QStringLiteral("surfaceKeyLineKey"));
    QFont bold = m_key->font();
    bold.setBold(true);
    m_key->setFont(bold);
    m_job->setObjectName(QStringLiteral("surfaceKeyLineJob"));
    m_job->setWordWrap(true);
    m_kept->setObjectName(QStringLiteral("surfaceKeyLineKept"));
    m_kept->setToolTip(tr("Where the job is kept: in this show's file, or on this computer for every show."));
    m_kept->setStyleSheet(QStringLiteral("border: 1px solid palette(mid); border-radius: 8px; padding: 1px 8px;"));
    m_change->setObjectName(QStringLiteral("surfaceKeyLineChange"));
    m_change->setToolTip(tr("Give this key another job."));
    m_clear->setObjectName(QStringLiteral("surfaceKeyLineClear"));
    m_clear->setToolTip(tr("Take the job off this key. Undo brings it back."));
    m_undo->setObjectName(QStringLiteral("surfaceKeyLineUndo"));
    h->addWidget(m_key);
    h->addWidget(m_job, 1);
    h->addWidget(m_kept);
    h->addWidget(m_change);
    h->addWidget(m_clear);
    h->addWidget(m_undo);

    connect(m_change, &QPushButton::clicked, this, [this]() {
        if (m_view != nullptr && m_view->selected() >= 0)
            m_maps->openJobMenu(m_universe, quint32(m_view->selected()),
                                m_change->mapToGlobal(QPoint(0, m_change->height())));
    });
    connect(m_clear, &QPushButton::clicked, this, [this]() {
        if (m_view == nullptr || m_view->selected() < 0)
            return;
        QString why;
        if (!m_maps->applyJob(m_universe, quint32(m_view->selected()), QStringLiteral("none"), &why) && !why.isEmpty())
            QToolTip::showText(m_clear->mapToGlobal(QPoint(0, m_clear->height())), why, m_clear);
        refresh();
    });
    connect(m_undo, &QPushButton::clicked, this, [this]() {
        m_maps->undoLast();
        refresh();
    });
    connect(StateColours::instance(), &StateColours::changed, this, &SurfaceKeyLine::refresh);
    // The views are made again with each change of the desk: the same board's new one.
    connect(m_maps, &SurfaceMaps::rebuilt, this, [this]() { setBoard(m_universe); });
    refresh();
}

void SurfaceKeyLine::setBoard(quint32 universe)
{
    m_universe = universe;
    SurfaceMapView *view = m_maps->view(universe);
    if (m_view != view)
    {
        if (m_view != nullptr)
            disconnect(m_view, nullptr, this, nullptr);
        m_view = view;
        if (m_view != nullptr)
        {
            connect(m_view, &SurfaceMapView::selectionChanged, this, &SurfaceKeyLine::refresh);
            connect(m_view, &SurfaceMapView::refreshed, this, &SurfaceKeyLine::refresh);
        }
    }
    refresh();
}

QString SurfaceKeyLine::text() const
{
    return m_key->text().isEmpty() ? m_job->text() : m_key->text() + QStringLiteral(" · ") + m_job->text();
}

void SurfaceKeyLine::refresh()
{
    const qint64 ch = m_view != nullptr ? m_view->selected() : -1;
    const int i = ch >= 0 ? m_view->layout().indexOf(quint32(ch)) : -1;
    const bool picked = i >= 0;
    m_key->setVisible(picked);
    m_kept->setVisible(false);
    m_change->setVisible(picked);
    m_clear->setVisible(picked);
    const QString undo = m_maps->undoText();
    m_undo->setVisible(!undo.isEmpty());
    m_undo->setToolTip(tr("Undo: %1").arg(undo));
    m_job->setStyleSheet(QString());
    if (!picked)
    {
        m_key->clear();
        m_job->setText(m_view == nullptr ? QString()
                       : m_view->doc()->deskRecord()->isBoardHere(m_universe)
                           ? tr("Click a key to see its job, or press it on the board. Double-click it to change the job.")
                           : tr("Click a key to see its job, double-click it to change it. What you set here works "
                                "when the board is plugged in."));
        m_job->setStyleSheet(StateColours::textStyle(StateColours::Muted));
        return;
    }
    const SurfaceLayout::Control c = m_view->layout().controls().at(i);
    m_key->setText(m_view->keyName(c.channel));
    const QString job = m_view->jobText(c.channel);
    QString said = job.isEmpty() ? tr("Free: it does nothing yet.") : job;
    // A trigger left when its cue, hit or scene was deleted: said here, and Clear takes it off.
    ControlMap *cm = m_view->doc()->controlMap();
    for (const ControlMap::Binding &b : cm->bindingsOn(m_universe, c.channel))
        if (!cm->targetExists(b.target))
        {
            const QString gone = cm->targetName(b.target);
            said = job.isEmpty() || job.contains(gone)
                       ? tr("⚠ Nothing: what this key fired was deleted. Clear it, or give it another job.")
                       : tr("%1 (⚠ it also has a trigger for something you deleted)").arg(job);
            m_job->setStyleSheet(StateColours::textStyle(StateColours::Warn));
            break;
        }
    m_job->setText(said);
    const QString kept = m_view->kept(c.channel);
    m_kept->setText(kept == SurfaceMapView::tr("this show") ? tr("This show") : kept.isEmpty() ? QString() : tr("This computer"));
    m_kept->setVisible(!kept.isEmpty());
    bool canClear = false;
    bool canChange = false;
    for (const SurfaceMaps::Job &j : m_maps->jobsFor(m_universe, c.channel))
    {
        if (j.key == QLatin1String("none"))
            canClear = j.enabled;
        else
            canChange = canChange || j.enabled;
    }
    m_clear->setEnabled(canClear);
    m_change->setEnabled(canChange);
}
