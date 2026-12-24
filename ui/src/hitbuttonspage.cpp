/*
  Q Light Controller Plus - qlcconsole
  hitbuttonspage.cpp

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

#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "hitbuttonspage.h"
#include "programmercontroller.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "padnames.h"
#include "padrun.h"
#include "doc.h"

namespace
{
/** Buttons side by side, so ten keys and ten more don't need scrolling. */
const int kColumns = 2;
}

HitButtonsPage::HitButtonsPage(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("hitButtonsPage"));

    // Only what the show has: a board it doesn't use is no one's business here.
    const HitButtons::Changes changes = m_doc->hitButtons()->changes();
    for (const QString &board : HitButtons::boards())
    {
        bool here = board == HitButtons::padBoard();
        const InputOutputMap *iom = m_doc->inputOutputMap();
        for (quint32 u = 0; !here && u < iom->universesCount(); ++u)
            here = iom->inputPatch(u) != nullptr && iom->inputPatch(u)->profileName() == board;
        for (auto it = changes.cbegin(); !here && it != changes.cend(); ++it)
            here = it.key().first == board;
        if (here)
            m_boards << board;
    }

    QVBoxLayout *v = new QVBoxLayout(this);
    QLabel *what = new QLabel(tr("These buttons always fire the Show Tree's hits, and stay the same for the whole "
                                 "show. H1 is the hit numbered H1 in the cue you are in. Show hit 1 is a hit that "
                                 "belongs to a song, the list or the whole show. A cue with no hit of that number: "
                                 "the button does nothing."), this);
    what->setWordWrap(true);
    v->addWidget(what);

    for (const QString &board : std::as_const(m_boards))
        v->addWidget(boardBox(board));

    if (m_boards.count() == 1)
    {
        QLabel *more = new QLabel(tr("A board with hit buttons (%1) is listed here once the show has it.")
                                      .arg(HitButtons::boards().mid(1).join(QStringLiteral(", "))), this);
        more->setObjectName(QStringLiteral("hitButtonsMore"));
        more->setWordWrap(true);
        v->addWidget(more);
    }

    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("hitButtonsNote"));
    m_note->setWordWrap(true);
    v->addWidget(m_note);

    QHBoxLayout *h = new QHBoxLayout;
    m_defaults = new QPushButton(tr("Back to Defaults"), this);
    m_defaults->setObjectName(QStringLiteral("hitButtonsDefaults"));
    m_defaults->setAutoDefault(false);
    m_defaults->setToolTip(tr("Every button here does what it does in a new show. Nothing changes until OK."));
    connect(m_defaults, &QPushButton::clicked, this, &HitButtonsPage::backToDefaults);
    h->addWidget(m_defaults);
    h->addStretch();
    v->addLayout(h);
    v->addStretch();
    refreshNotes();
}

QWidget *HitButtonsPage::boardBox(const QString &board)
{
    const bool pad = board == HitButtons::padBoard();
    const PadNames::Family family = m_doc->programmer()->padFamily();
    QGroupBox *box = new QGroupBox(pad ? PadNames::expand(tr("Game controller, armed, with {RT} held"), family)
                                       : board, this);
    QVBoxLayout *v = new QVBoxLayout(box);
    if (m_doc->hitButtons()->isBusking(board))
    {
        QLabel *busking = new QLabel(tr("Set to Busking in Control ▸ Control Surfaces…, so these are off."), box);
        busking->setObjectName(QStringLiteral("hitButtonsBusking"));
        busking->setWordWrap(true);
        v->addWidget(busking);
    }
    QGridLayout *grid = new QGridLayout;
    v->addLayout(grid);

    QList<HitButtons::Button> mine;
    for (const HitButtons::Button &b : HitButtons::buttons())
        if (b.board == board)
            mine << b;
    const int rows = int(mine.count() + kColumns - 1) / kColumns;
    for (int i = 0; i < mine.count(); ++i)
    {
        const HitButtons::Button &b = mine.at(i);
        const QString name = pad ? PadRun::hitButtonGlyph(GamepadRole::Role(b.control), family) : b.name;
        QLabel *label = new QLabel(name, box);
        QComboBox *pick = new QComboBox(box);
        pick->setObjectName(QStringLiteral("hitButton%1").arg(b.control));
        pick->setAccessibleName(tr("%1: %2").arg(board, b.name));
        // The wheel scrolls the page, never changes a button under the pointer.
        pick->setFocusPolicy(Qt::StrongFocus);
        pick->installEventFilter(this);
        for (int job : HitButtons::jobs())
            pick->addItem(HitButtons::jobText(job), job);
        pick->setCurrentIndex(pick->findData(m_doc->hitButtons()->job(board, b.control)));
        label->setBuddy(pick);
        // Down one column, then the next: the order the keys sit in.
        const int column = (i / rows) * 3;
        grid->addWidget(label, i % rows, column);
        grid->addWidget(pick, i % rows, column + 1);
        if (column > 0)
            grid->setColumnMinimumWidth(column - 1, 16);
        m_pickers.insert(qMakePair(board, b.control), pick);
        connect(pick, &QComboBox::currentIndexChanged, this, &HitButtonsPage::refreshNotes);
    }
    grid->setColumnStretch(kColumns * 3, 1);
    return box;
}

QComboBox *HitButtonsPage::picker(const QString &board, quint32 control) const
{
    return m_pickers.value(qMakePair(board, control));
}

bool HitButtonsPage::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Wheel && qobject_cast<QComboBox *>(o) != nullptr)
    {
        e->ignore();
        return true;
    }
    return QWidget::eventFilter(o, e);
}

void HitButtonsPage::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    for (QComboBox *pick : std::as_const(m_pickers))
        pick->setEnabled(!readOnly);
    refreshNotes();
}

void HitButtonsPage::backToDefaults()
{
    for (const HitButtons::Button &b : HitButtons::buttons())
        if (QComboBox *pick = picker(b.board, b.control))
            pick->setCurrentIndex(pick->findData(b.job));
}

void HitButtonsPage::refreshNotes()
{
    if (m_defaults == nullptr)
        return;
    bool changed = false;
    QStringList twice;
    for (const QString &board : std::as_const(m_boards))
    {
        QHash<int, QString> on;
        for (const HitButtons::Button &b : HitButtons::buttons())
        {
            const QComboBox *pick = b.board == board ? picker(board, b.control) : nullptr;
            if (pick == nullptr)
                continue;
            const int job = pick->currentData().toInt();
            changed = changed || job != b.job;
            if (job != HitButtons::Nothing && on.contains(job))
                twice << tr("%1 is on %2 and %3 of the %4.").arg(HitButtons::jobText(job), on.value(job), b.name, board);
            on.insert(job, b.name);
        }
    }
    m_note->setText(twice.join(QLatin1Char(' ')));
    m_note->setVisible(!twice.isEmpty());
    m_defaults->setEnabled(changed && !m_readOnly);
}

void HitButtonsPage::apply()
{
    HitButtons *hits = m_doc->hitButtons();
    // What isn't listed here (a board this build doesn't know) stays as it is.
    HitButtons::Changes changes = hits->changes();
    for (auto it = m_pickers.cbegin(); it != m_pickers.cend(); ++it)
        changes.insert(it.key(), it.value()->currentData().toInt());
    hits->setChanges(changes, hits->busking());
}
