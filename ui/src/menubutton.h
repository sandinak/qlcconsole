/*
  Q Light Controller Plus - qlcconsole
  menubutton.h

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

#ifndef MENUBUTTON_H
#define MENUBUTTON_H

#include <QToolButton>
#include <QPointer>
#include <functional>

#include "qlcui_export.h"

class QComboBox;
class QMenu;

/* One style app-wide for a choice on a crowded bar (the Rig Overview's
   footer, the Shows timeline's transport): a labelled menu button instead
   of a combo. A combo there costs its widest item plus a label; the button
   costs its own words, and its menu lists the choices as exclusive ticked
   items. The combo stays as the control's model, hidden, with its signals,
   so everything that sets or reads it works as before. */
namespace MenuButton
{
    /** A text button that opens its (empty) menu at once. */
    QLC_UI_EXPORT QToolButton *create(QWidget *parent, const QString &objectName,
                                     const QString &label, const QString &tip);

    /** The combo's items as exclusive ticked actions in @a menu; choosing
        one sets the combo and emits its activated(), as picking the item
        in the combo would. */
    QLC_UI_EXPORT void addComboChoices(QMenu *menu, QComboBox *combo);

    /** A combo that now sits behind @a btn: hidden, kept as the model. The
        menu is rebuilt by @a build each time it opens (after @a before),
        and the button's tip says @a tip and what is chosen now. */
    QLC_UI_EXPORT void hideModel(QComboBox *combo, QToolButton *btn, const QString &tip,
                                const std::function<void(QMenu *)> &build,
                                const std::function<void()> &before = std::function<void()>());
}

/* A whole choice combo as one button reading "Label: Current" with a ▾,
   its menu the combo's items, ticked. The combo is hidden and stays the
   model: the button follows its current item, its enabled state and its
   tooltip (the combo's tooltip is the button's, word for word). */
class QLC_UI_EXPORT ComboMenuButton final : public QToolButton
{
    Q_OBJECT

public:
    ComboMenuButton(QComboBox *combo, const QString &label, QWidget *parent);

    QComboBox *combo() const { return m_combo; }

    /** The words before the value; empty shows the value alone. */
    void setLabel(const QString &label);
    QString label() const { return m_label; }

    /** At most this many pixels of the value, elided at the end (0: no limit). */
    void setMaxValueWidth(int px);

    /** Read the combo again (after it changed with its signals blocked). */
    void sync();

protected:
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QPointer<QComboBox> m_combo;
    QString m_label;
    int m_maxValueWidth = 0;
};

#endif
