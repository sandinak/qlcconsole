/*
  Q Light Controller Plus
  edithold.cpp

  A locked thing's editor: opens, says what holds it, and Edit Anyway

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

#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>

#include "edithold.h"
#include "itemlock.h"

static std::function<bool()> s_confirm;

void EditHold::setConfirm(const std::function<bool()> &answer)
{
    s_confirm = answer;
}

EditHold::EditHold(QDialog *dlg, QDialogButtonBox *buttons, const Reason &why, const QList<QWidget *> &fields)
    : QObject(dlg)
    , m_dlg(dlg)
{
    for (QWidget *w : fields)
        if (w != nullptr)
            m_fields << w;

    m_row = new QWidget(dlg);
    m_row->setObjectName(QStringLiteral("editHoldRow"));
    QHBoxLayout *hl = new QHBoxLayout(m_row);
    hl->setContentsMargins(0, 4, 0, 4);
    m_note = new QLabel(m_row);
    m_note->setObjectName(QStringLiteral("featureLockedNote"));
    m_note->setWordWrap(true);
    hl->addWidget(m_note, 1);
    m_anyway = new QPushButton(tr("Edit Anyway…"), m_row);
    m_anyway->setObjectName(QStringLiteral("editAnywayButton"));
    m_anyway->setAutoDefault(false);        // Enter is still OK
    hl->addWidget(m_anyway);
    connect(m_anyway, &QPushButton::clicked, this, &EditHold::editAnyway);

    // At the bottom, just above OK / Cancel.
    if (QFormLayout *form = qobject_cast<QFormLayout *>(dlg->layout()))
    {
        int at = -1;
        QFormLayout::ItemRole role;
        form->getWidgetPosition(buttons, &at, &role);
        form->insertRow(at < 0 ? form->rowCount() : at, m_row);
    }
    else if (QBoxLayout *box = qobject_cast<QBoxLayout *>(dlg->layout()))
    {
        box->insertWidget(box->indexOf(buttons), m_row);    // -1: at the end
    }
    setReason(why);
}

void EditHold::setReason(const Reason &why)
{
    if (why.flags != m_why.flags)
        m_overridden = false;       // locked afresh: asked afresh
    m_why = why;
    apply();
}

QString EditHold::reasonText(const Reason &why)
{
    QStringList by;
    if (why.flags & ItemLock::HeldOwn)
        by << tr("Locked on its own.");
    if (why.flags & ItemLock::HeldLayer)
        by << tr("Its Plot Layer “%1” is locked.").arg(why.layer);
    if (why.flags & ItemLock::HeldPlot)
        by << tr("The whole plot is locked.");
    by << (why.what.isEmpty() ? tr("Position, turn and size are locked for editing.") : why.what);
    if (!why.also.isEmpty())
        by << why.also;
    return by.join(QLatin1Char(' '));
}

void EditHold::apply()
{
    const bool locked = m_why.flags != ItemLock::NotHeld;
    const bool hold = locked && !m_overridden;
    const QString text = reasonText(m_why);

    m_row->setVisible(locked);
    m_anyway->setVisible(hold);
    m_anyway->setEnabled(m_why.override);
    m_anyway->setToolTip(m_why.override ? tr("Change it in this window without unlocking it. Asks first.")
                                        : tr("Not in Operate: switch to Design to change something locked"));
    m_note->setText(hold ? QStringLiteral("\U0001F512 ") + text
                         : QStringLiteral("\U0001F513 ")
                               + tr("Editing anyway, in this window only. “%1” is still locked.").arg(m_why.name));

    if (hold == m_held)
        return;
    m_held = hold;
    for (const QPointer<QWidget> &w : m_fields)
    {
        if (w == nullptr)
            continue;
        if (hold)
        {
            m_was[w] = { w->isEnabledTo(w->parentWidget()), w->toolTip() };
            w->setEnabled(false);
            w->setToolTip(text);
            w->installEventFilter(this);
        }
        else
        {
            const Was was = m_was.take(w);
            w->removeEventFilter(this);
            w->setToolTip(was.tip);
            w->setEnabled(was.enabled);
        }
    }
}

bool EditHold::eventFilter(QObject *obj, QEvent *e)
{
    // Something enabled a held field (a row that follows another): once freed.
    if (e->type() == QEvent::EnabledChange && m_held)
        if (QWidget *w = qobject_cast<QWidget *>(obj))
            if (m_was.contains(w) && w->isEnabledTo(w->parentWidget()))
            {
                m_was[w].enabled = true;
                w->setEnabled(false);
            }
    return QObject::eventFilter(obj, e);
}

void EditHold::editAnyway()
{
    bool yes = false;
    if (s_confirm)
    {
        yes = s_confirm();
    }
    else
    {
        QMessageBox box(QMessageBox::Question, tr("Edit something locked?"),
                        tr("“%1” is locked so it doesn't change by mistake.\n\n"
                           "Edit it anyway? This is for this window only: it stays locked, and "
                           "Cancel or Undo puts it back.").arg(m_why.name),
                        QMessageBox::Yes | QMessageBox::Cancel, m_dlg);
        box.setObjectName(QStringLiteral("editAnywayBox"));
        box.setDefaultButton(QMessageBox::Cancel);
        box.button(QMessageBox::Yes)->setText(tr("Edit Anyway"));
        yes = box.exec() == QMessageBox::Yes;
    }
    if (!yes)
        return;
    m_overridden = true;
    apply();
    if (m_freed)
        m_freed();
}
