/*
  Q Light Controller Plus
  edithold.h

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

#ifndef EDITHOLD_H
#define EDITHOLD_H

#include <functional>

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

class QDialog;
class QDialogButtonBox;
class QLabel;
class QPushButton;
class QWidget;

/** @addtogroup ui_monitor
 * @{
 */

/**
 * What a lock does to an editor. A locked thing's editor opens like any
 * other; the fields that would move, turn or resize it are greyed, and a line
 * above OK / Cancel says what holds it, with Edit Anyway. That asks first and
 * frees the fields in this dialog only: no lock is lifted, so the next time
 * it opens it is held again.
 *
 * Make it last, after everything else that greys the same fields: it puts
 * each back as it found it. A field something enables while it is held stays
 * greyed, and is enabled once it is freed.
 */
class EditHold final : public QObject
{
    Q_OBJECT

public:
    /** What holds the thing, in words. */
    struct Reason
    {
        int flags = 0;          ///< ItemLock::Hold flags; 0: not held
        QString name;           ///< the thing: "Step 3", "4 of these 6 fixtures"
        QString layer;          ///< its layer's name, for ItemLock::HeldLayer
        QString what;           ///< what is held; empty: position, turn and size
        QString also;           ///< a sentence more (what can still be done)
        bool override = true;   ///< Edit Anyway can be used now (not in Operate)
    };

    EditHold(QDialog *dlg, QDialogButtonBox *buttons, const Reason &why, const QList<QWidget *> &fields);

    /** The reason changed while the dialog is open (its own Locked box). */
    void setReason(const Reason &why);
    bool isHeld() const { return m_held; }

    /** Called when Edit Anyway frees the fields. */
    void onFreed(const std::function<void()> &then) { m_freed = then; }

    /** For tests: answers the question instead of showing it; empty: asks. */
    static void setConfirm(const std::function<bool()> &answer);

protected:
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void apply();
    void editAnyway();
    static QString reasonText(const Reason &why);

    struct Was
    {
        bool enabled = true;
        QString tip;
    };
    QDialog *m_dlg;
    Reason m_why;
    QList<QPointer<QWidget> > m_fields;
    QHash<QWidget *, Was> m_was;
    QWidget *m_row;
    QLabel *m_note;
    QPushButton *m_anyway;
    bool m_held = false;
    bool m_overridden = false;
    std::function<void()> m_freed;
};

/** @} */

#endif
