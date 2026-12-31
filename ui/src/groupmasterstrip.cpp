/*
  Q Light Controller Plus
  groupmasterstrip.cpp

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

#include <QMouseEvent>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSlider>
#include <QLabel>

#include "groupmasterstrip.h"
#include "statecolours.h"
#include "boardtransport.h"
#include "groupmasters.h"
#include "fixturegroup.h"
#include "controlmap.h"
#include "doc.h"

#define KPropGroup "groupMasterId"

GroupMasterStrip::GroupMasterStrip(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("groupMasterStrip"));
    setToolTip(tr("Group masters: each scales its fixture group's intensity, as the Grand Master does "
                  "everything's. Double-click a name for full. Fixtures tab ▸ a group ▸ Group master "
                  "adds one."));
    QHBoxLayout *row = new QHBoxLayout(this);
    row->setContentsMargins(4, 0, 0, 0);
    row->setSpacing(6);
    connect(doc->groupMasters(), &GroupMasters::changed, this, &GroupMasterStrip::rebuild);
    connect(doc->groupMasters(), &GroupMasters::levelChanged, this, &GroupMasterStrip::slotLevelChanged);
    /* A board's SOLO (or a Flash key) holding a group at full, or its MUTE
       taking it to black: said on its fader's level. */
    auto showAll = [this]() {
        for (auto it = m_levels.constBegin(); it != m_levels.constEnd(); ++it)
            if (const FixtureGroup *g = m_doc->fixtureGroup(it.key()))
                showLevel(it.key(), g->masterLevel());
    };
    connect(doc->groupMasters(), &GroupMasters::flashedChanged, this, showAll);
    connect(doc->groupMasters(), &GroupMasters::mutedChanged, this, showAll);
    /* The board's strips are laid out here as on the board (bench R1.2):
       a strip given a group, or taken from it, moves the faders. */
    if (ControlMap *cm = doc->controlMap())
    {
        connect(cm, &ControlMap::bindingsChanged, this, &GroupMasterStrip::rebuildIfReordered);
        if (BoardTransport *bt = cm->transport())
            connect(bt, &BoardTransport::modeChanged, this, &GroupMasterStrip::rebuildIfReordered);
    }
    rebuild();
}

QList<quint32> GroupMasterStrip::order() const
{
    /* The groups on a board's strips first, in the board's strip order
       (fader 1 leftmost, as the operator's hand finds it), then the rest
       in id order. */
    QList<quint32> mastered;
    for (const FixtureGroup *grp : m_doc->groupMasters()->groups())
        mastered << grp->id();
    QList<quint32> out;
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr && cm->transport() != nullptr)
        for (const quint32 id : cm->transport()->stripOrderedGroups())
            if (mastered.contains(id))
                out << id;
    for (const quint32 id : std::as_const(mastered))
        if (!out.contains(id))
            out << id;
    return out;
}

void GroupMasterStrip::rebuildIfReordered()
{
    if (order() != m_order)
        rebuild();
}

void GroupMasterStrip::rebuild()
{
    QLayout *row = layout();
    while (QLayoutItem *item = row->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    m_faders.clear();
    m_levels.clear();

    m_order = order();
    for (const quint32 id : std::as_const(m_order))
    {
        FixtureGroup *grp = m_doc->fixtureGroup(id);
        if (grp == nullptr)
            continue;
        QWidget *col = new QWidget(this);
        col->setObjectName(QStringLiteral("groupMaster%1").arg(id));
        QVBoxLayout *v = new QVBoxLayout(col);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(2);

        QLabel *level = new QLabel(col);
        level->setAlignment(Qt::AlignHCenter);
        v->addWidget(level);

        QSlider *fader = new QSlider(Qt::Vertical, col);
        fader->setObjectName(QStringLiteral("groupMasterFader"));
        fader->setRange(0, UCHAR_MAX);
        fader->setProperty(KPropGroup, id);
        fader->setMinimumHeight(120);
        /* Never the keyboard, as the footer's Grand Master: a fader clicked
           kept it, and Down meant for the cue list dimmed the group (Home:
           to nothing). The mouse, the wheel and boards move it. */
        fader->setFocusPolicy(Qt::NoFocus);
        fader->setAccessibleName(tr("%1 master").arg(grp->name()));
        v->addWidget(fader, 1, Qt::AlignHCenter);
        connect(fader, &QSlider::valueChanged, this, [this, id](int value) {
            if (FixtureGroup *g = m_doc->fixtureGroup(id))
                g->setMasterLevel(uchar(value));
        });

        QLabel *name = new QLabel(grp->name(), col);
        name->setAlignment(Qt::AlignHCenter);
        name->setWordWrap(true);
        name->setMaximumWidth(90);
        name->setProperty(KPropGroup, id);
        name->setToolTip(tr("%1: double-click for full").arg(grp->name()));
        name->installEventFilter(this);
        v->addWidget(name);

        row->addWidget(col);
        m_faders.insert(id, fader);
        m_levels.insert(id, level);
        showLevel(id, grp->masterLevel());
    }
    setVisible(!m_order.isEmpty());
}

void GroupMasterStrip::showLevel(quint32 groupId, uchar level)
{
    QSlider *fader = m_faders.value(groupId);
    QLabel *label = m_levels.value(groupId);
    if (fader == nullptr || label == nullptr)
        return;
    /* Held in a Flash the group plays at full: the fader shows it (moved
       with its signal blocked, so the master is not changed), and goes back
       to the master's level when the flash is let go. */
    const bool flashed = m_doc->groupMasters()->isFlashed(groupId);
    const int shown = flashed ? int(UCHAR_MAX) : int(level);
    if (fader->value() != shown && !fader->isSliderDown())
    {
        const QSignalBlocker block(fader);
        fader->setValue(shown);
    }
    /* Held in a Flash (a board's SOLO): at full whatever its master says,
       and said so here -- the rig may be dark on the bench (R1.1). */
    if (flashed)
    {
        label->setText(tr("FLASH"));
        label->setToolTip(tr("Held at full by a Flash (a board's SOLO) while it is held; "
                             "the master is %1% again when it is let go.").arg(qRound(level * 100.0 / UCHAR_MAX)));
        label->setStyleSheet(QStringLiteral("font-weight: bold;"));
        return;
    }
    /* Muted (a board's MUTE, bench XT5): black whatever its master says; the
       fader keeps the master's level, which is back when it is unmuted. */
    if (m_doc->groupMasters()->isMuted(groupId))
    {
        label->setText(tr("MUTED"));
        label->setToolTip(tr("Black: muted by a board's MUTE. MUTE again brings it back at %1%.")
                              .arg(qRound(level * 100.0 / UCHAR_MAX)));
        label->setStyleSheet(StateColours::textStyle(StateColours::Warn, true));
        return;
    }
    label->setToolTip(QString());
    label->setText(QStringLiteral("%1%").arg(qRound(level * 100.0 / UCHAR_MAX)));
    // Below full reads as held back: the operator sees it from the GO button.
    label->setStyleSheet(level < UCHAR_MAX ? QStringLiteral("color: #d08a1c; font-weight: bold;")
                                           : QString());
}

QString GroupMasterStrip::levelText(quint32 groupId) const
{
    const QLabel *label = m_levels.value(groupId);
    return label != nullptr ? label->text() : QString();
}

void GroupMasterStrip::slotLevelChanged(quint32 groupId, uchar level)
{
    showLevel(groupId, level);
}

bool GroupMasterStrip::eventFilter(QObject *obj, QEvent *ev)
{
    if (ev->type() == QEvent::MouseButtonDblClick)
    {
        bool ok = false;
        const quint32 id = obj->property(KPropGroup).toUInt(&ok);
        if (FixtureGroup *g = ok ? m_doc->fixtureGroup(id) : nullptr)
        {
            g->setMasterLevel(UCHAR_MAX);
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}
