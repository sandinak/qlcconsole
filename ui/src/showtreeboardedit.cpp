/*
  Q Light Controller Plus
  showtreeboardedit.cpp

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

/*
 * A board writes into a cue (BoardCueEdit; docs/features/control-surfaces.md,
 * "Record into a cue from a board"): with a layer open on the Show Tree's
 * page, the board's encoders turn that layer -- pending, on stage -- and
 * the board's Record into Cue / Update Cue keep it. The layer page says
 * what the encoders turn and what waits (its encoder line), with Drop.
 * The docked Workbench keeps its own encoder line and its own targets.
 */

#include <QStackedWidget>
#include <QHBoxLayout>
#include <QToolButton>
#include <QLabel>

#include "walktiming.h"
#include "showtreeview.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "doc.h"

using namespace ShowTree;

BoardCueEdit *ShowTreeView::boardCueEdit() const
{
    return m_doc != nullptr && m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
}

QWidget *ShowTreeView::makeBoardEditBar(QWidget *parent)
{
    m_boardEditBar = new QWidget(parent);
    m_boardEditBar->setObjectName("stBoardEditBar");
    QHBoxLayout *h = new QHBoxLayout(m_boardEditBar);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);
    m_boardEditLine = new QLabel(m_boardEditBar);
    m_boardEditLine->setObjectName("stBoardEditLine");
    m_boardEditLine->setWordWrap(true);
    m_boardEditLine->setToolTip(tr("A board's encoders turn the layer open here. What they change waits on "
                                   "stage until the board's Record into Cue keeps it in this cue, or Update "
                                   "Cue keeps it where the cue's values come from. Design only."));
    h->addWidget(m_boardEditLine, 1);
    m_boardEditDrop = new QToolButton(m_boardEditBar);
    m_boardEditDrop->setObjectName("stBoardEditDrop");
    m_boardEditDrop->setText(tr("Drop"));
    m_boardEditDrop->setToolTip(tr("Let the board's changes go: the stage goes back to the cue"));
    connect(m_boardEditDrop, &QToolButton::clicked, this, [this]() {
        if (BoardCueEdit *e = boardCueEdit())
            e->drop();
    });
    h->addWidget(m_boardEditDrop);
    m_boardEditBar->setVisible(false);
    return m_boardEditBar;
}

void ShowTreeView::setupBoardEdit()
{
    BoardCueEdit *edit = boardCueEdit();
    ControlMap *map = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (edit == nullptr || map == nullptr)
        return;
    EncoderBank *enc = map->encoderBank();
    connect(enc, &EncoderBank::adjusted, this, &ShowTreeView::boardEncoderTurned);
    connect(enc, &EncoderBank::bankChanged, this, [this](int) { refreshBoardEditLine(); });
    connect(enc, &EncoderBank::deviceChanged, this, &ShowTreeView::refreshBoardEditLine);
    connect(edit, &BoardCueEdit::changed, this, &ShowTreeView::refreshBoardEditLine);
    connect(edit, &BoardCueEdit::said, this, [this](const QString &text) {
        m_boardEditSaid = text;
        refreshBoardEditLine();
    });
    // Another page (a cue, a list): the encoders turn no layer here.
    connect(m_pages, &QStackedWidget::currentChanged, this, [this]() {
        if (m_pages->currentWidget() != m_layerPage)
            if (BoardCueEdit *e = boardCueEdit())
                e->clearOpenLayer();
    });
    if (m_doc != nullptr)
        connect(m_doc, &Doc::modeChanged, this, [this]() { refreshBoardEditLine(); });
}

void ShowTreeView::setBoardOpenLayer(quint32 cueId, const Target &target)
{
    BoardCueEdit *edit = boardCueEdit();
    if (edit == nullptr)
        return;
    if (cueId != edit->openCue() || !(target == edit->openTarget()))
        m_boardEditSaid.clear();
    edit->setOpenLayer(cueId, target);
    refreshBoardEditLine();
}

void ShowTreeView::boardEncoderTurned(int bank, int slot, int detents, bool fine)
{
    BoardCueEdit *edit = boardCueEdit();
    // The docked Workbench has the encoders (its own line); another tab has them.
    if (edit == nullptr || !isVisible() || isWorkbenchDocked() || m_pages->currentWidget() != m_layerPage)
        return;
    if (edit->openCue() == invalidId())
        return;
    m_boardEditSaid.clear();
    edit->turn(bank, slot, detents, fine);
    refreshBoardEditLine();
}

QString ShowTreeView::boardEditLineText() const
{
    return m_boardEditLine != nullptr ? m_boardEditLine->text() : QString();
}

void ShowTreeView::refreshBoardEditLine()
{
    QLC_WALK_TIME("slot: ShowTreeView::refreshBoardEditLine");
    BoardCueEdit *edit = boardCueEdit();
    ControlMap *map = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (edit == nullptr || map == nullptr || m_boardEditBar == nullptr)
        return;
    const EncoderBank *enc = map->encoderBank();
    const QString line = edit->line();
    const bool pending = edit->hasPending();
    // Said only where a board can turn it: an encoder bank on, or changes waiting.
    const bool show = !line.isEmpty() && (enc->isEnabled() || pending);
    m_boardEditBar->setVisible(show);
    m_boardEditDrop->setVisible(pending);
    if (!show)
    {
        m_boardEditLine->clear();
        return;
    }
    QString text = enc->isEnabled() ? tr("Encoders — %1 · %2").arg(EncoderBank::bankName(enc->bank()), line)
                                    : tr("Board — %1").arg(line);
    if (!m_boardEditSaid.isEmpty())
        text += QStringLiteral(" · ") + m_boardEditSaid;
    m_boardEditLine->setText(text);
}
