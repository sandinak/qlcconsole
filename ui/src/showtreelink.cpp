/*
  Q Light Controller Plus
  showtreelink.cpp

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

/* The cue page's Then row (docs/design/CUE_LINK_LOOP.md): what the list goes
   on to after this cue -- the next cue, another one (Link), or an earlier
   one round again, a number of times or until GO (Loop). */

#include <QStandardItemModel>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>

#include "showtreeview.h"
#include "showtreecontroller.h"

using namespace ShowTree;

namespace
{
enum Then { ThenNext = 0, ThenLink, ThenLoop };
}

void ShowTreeView::buildCueThenRow(QWidget *inner, QFormLayout *f)
{
    m_cueThenRow = new QWidget(inner);
    m_cueThenRow->setObjectName("stCueThenRow");
    QVBoxLayout *v = new QVBoxLayout(m_cueThenRow);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    QHBoxLayout *h = new QHBoxLayout();
    h->setContentsMargins(0, 0, 0, 0);
    v->addLayout(h);

    m_cueThen = new QComboBox(m_cueThenRow);
    m_cueThen->setObjectName("stCueThen");
    m_cueThen->addItem(tr("Next cue"), ThenNext);
    m_cueThen->addItem(tr("Go to cue"), ThenLink);
    m_cueThen->addItem(tr("Loop from cue"), ThenLoop);
    m_cueThen->setToolTip(tr("What plays after this cue. Go to cue: that one, not the next. Loop from cue: the cues "
                             "from there to this one again, a number of times or until GO. "
                             "Typed: link 12, loop 3, loop go."));
    m_cueThenCue = new QComboBox(m_cueThenRow);
    m_cueThenCue->setObjectName("stCueThenCue");
    m_cueThenCue->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_cueThenCue->setMinimumContentsLength(8);
    m_cueThenTimes = new QSpinBox(m_cueThenRow);
    m_cueThenTimes->setObjectName("stCueThenTimes");
    // 1 stands for until GO: once through is no loop.
    m_cueThenTimes->setRange(1, Cue::LoopMax);
    m_cueThenTimes->setSpecialValueText(tr("until GO"));
    m_cueThenTimes->setSuffix(tr(" times"));
    m_cueThenTimes->setKeyboardTracking(false);
    m_cueThenTimes->setToolTip(tr("How many times the cues play in all. Until GO: they go round by themselves, and "
                                  "GO at any of them plays the cue after this one."));
    h->addWidget(m_cueThen);
    h->addWidget(m_cueThenCue, 1);
    h->addWidget(m_cueThenTimes);

    m_cueThenHint = new QLabel(m_cueThenRow);
    m_cueThenHint->setObjectName("stCueThenHint");
    m_cueThenHint->setWordWrap(true);
    v->addWidget(m_cueThenHint);
    f->addRow(tr("Then"), m_cueThenRow);

    connect(m_cueThen, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        if (m_inspectorUpdating || m_pageCue == invalidId())
            return;
        const CueList *l = m_st->listOfCue(m_pageCue);
        const int then = m_cueThen->currentData().toInt();
        const int at = l == nullptr ? -1 : l->indexOf(m_pageCue);
        if (at < 0)
            return;
        // A first guess, so one pick is enough: the cue after the next, or
        // the cues that run on by themselves into this one, until GO.
        quint32 to = invalidId();
        if (then == ThenLink)
            to = l->cues.at(at + 2 < l->cues.count() ? at + 2 : at + 1 < l->cues.count() ? at + 1 : 0).id;
        else if (then == ThenLoop)
        {
            to = m_st->loopStartFor(m_pageCue);
            if (to == invalidId() && at > 0)
                to = l->cues.at(at - 1).id;
        }
        if (then == ThenNext || to != invalidId())
            m_st->setCueLink(m_pageCue, to, then == ThenLoop ? Cue::LoopUntilGo : Cue::LoopNone);
        if (m_pageCue != invalidId())
            if (const CueList *now = m_st->listOfCue(m_pageCue))
                showCueThen(*now, now->indexOf(m_pageCue));     // refused: as it was
    });
    connect(m_cueThenCue, QOverload<int>::of(&QComboBox::activated), this, [this]() { commitCueThen(); });
    connect(m_cueThenTimes, QOverload<int>::of(&QSpinBox::valueChanged), this, [this]() { commitCueThen(); });
}

void ShowTreeView::commitCueThen()
{
    if (m_inspectorUpdating || m_pageCue == invalidId())
        return;
    const int then = m_cueThen->currentData().toInt();
    if (then == ThenNext)
        return;
    const int times = m_cueThenTimes->value();
    m_st->setCueLink(m_pageCue, m_cueThenCue->currentData().toUInt(),
                     then == ThenLink ? Cue::LoopNone : times < 2 ? Cue::LoopUntilGo : times);
}

void ShowTreeView::showCueThen(const CueList &list, int index)
{
    if (m_cueThen == nullptr || index < 0 || index >= list.cues.count())
        return;
    const bool was = m_inspectorUpdating;
    m_inspectorUpdating = true;
    const Cue &cue = list.cues.at(index);
    const int then = cue.link == invalidId() ? ThenNext : cue.isLoop() ? ThenLoop : ThenLink;
    m_cueThen->setCurrentIndex(m_cueThen->findData(then));
    // The first cue has none before it to loop from; a list of one, no other.
    if (QStandardItemModel *items = qobject_cast<QStandardItemModel *>(m_cueThen->model()))
    {
        items->item(ThenLink)->setEnabled(list.cues.count() > 1);
        items->item(ThenLoop)->setEnabled(index > 0);
    }
    m_cueThenCue->clear();
    if (then != ThenNext)
        for (int i = 0; i < list.cues.count(); ++i)
            if (i != index && (then == ThenLink || i < index))
                m_cueThenCue->addItem(m_st->cueLabel(list, i), list.cues.at(i).id);
    m_cueThenCue->setCurrentIndex(m_cueThenCue->findData(cue.link));
    m_cueThenCue->setVisible(then != ThenNext);
    m_cueThenTimes->setValue(cue.loop < 2 ? 1 : cue.loop);
    m_cueThenTimes->setVisible(then == ThenLoop);

    // Until GO, and a cue in it waits for GO: it stops there, so say so.
    QStringList waits;
    for (quint32 id : m_st->loopCuesOnGo(cue.id))
        waits << m_st->cueNumber(list, list.indexOf(id));
    m_cueThenHint->setText(waits.isEmpty() ? QString()
        : waits.count() == 1
          ? tr("Cue %1 waits for GO, so the loop stops there. Set it to Auto-follow to go round.").arg(waits.first())
          : tr("Cues %1 wait for GO, so the loop stops there. Set them to Auto-follow to go round.")
                .arg(waits.join(QStringLiteral(", "))));
    m_cueThenHint->setVisible(!waits.isEmpty());
    m_inspectorUpdating = was;
}
