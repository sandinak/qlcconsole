/*
  Q Light Controller Plus - qlcconsole
  hitbuttonspage.h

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

#ifndef HITBUTTONSPAGE_H
#define HITBUTTONSPAGE_H

#include <QHash>
#include <QPair>
#include <QWidget>

#include "hitbuttons.h"

class QComboBox;
class QLabel;
class QPushButton;
class QVBoxLayout;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * File ▸ Show Settings ▸ Hit Buttons: which button of the game controller and
 * of each of the show's boards fires which hit (HitButtons, saved with the
 * show). One group a board, one line a button, the defaults filled in; only
 * boards the show has are listed. Set on OK or Apply, as the rest of the
 * window. Whether a board runs the show or is played live (Busking) is by
 * the board, in Control ▸ Control Surfaces…; here it is only said.
 */
class HitButtonsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit HitButtonsPage(Doc *doc, QWidget *parent = nullptr);

    /** The boards listed: the game controller, then the show's own. */
    QStringList boards() const { return m_boards; }
    /** The picker of a button; null: it isn't listed. */
    QComboBox *picker(const QString &board, quint32 control) const;
    /** The show was opened to read only (Operate). */
    void setReadOnly(bool readOnly);
    /** What is picked, into the show. */
    void apply();

public slots:
    /** Every button back to what it does out of the box (not set until OK). */
    void backToDefaults();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private slots:
    /** The line under the list (two buttons for one hit), and whether Back to Defaults has anything to do. */
    void refreshNotes();

private:
    QWidget *boardBox(const QString &board);

private:
    Doc *m_doc;
    QStringList m_boards;
    QHash<QPair<QString, quint32>, QComboBox *> m_pickers;
    QLabel *m_note = nullptr;
    QPushButton *m_defaults = nullptr;
    bool m_readOnly = false;
};

/** @} */

#endif
