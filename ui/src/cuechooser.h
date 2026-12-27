/*
  Q Light Controller Plus
  cuechooser.h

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

#ifndef CUECHOOSER_H
#define CUECHOOSER_H

#include <QDialog>

#include "qlcui_export.h"

class QDialogButtonBox;
class QTreeWidgetItem;
class QTreeWidget;
class QLineEdit;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/** Pick one cue of a show that has hundreds: production, cue list and song
 *  as the Show Tree files them, and a field that narrows them by number or
 *  by part of a name. The arrow keys move through the cues while typing. */
class QLC_UI_EXPORT CueChooser final : public QDialog
{
    Q_OBJECT

public:
    explicit CueChooser(Doc *doc, const QString &what, QWidget *parent = nullptr);

    /** The cue chosen for @a what ("6 fixtures"); invalid: cancelled. */
    static quint32 choose(Doc *doc, const QString &what, QWidget *parent);
    /** Cues a layer can be put in: not hits or sub-cues. */
    static int cueCount(const Doc *doc);

    quint32 cueId() const;
    QTreeWidget *tree() const { return m_tree; }
    QLineEdit *search() const { return m_search; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void fill(Doc *doc);
    void narrow(const QString &text);
    void moveBy(int step);
    /** The cue rows on show, in order. */
    QList<QTreeWidgetItem *> cueRows() const;

    QLineEdit *m_search;
    QTreeWidget *m_tree;
    QDialogButtonBox *m_buttons;
};

/** @} */

#endif
