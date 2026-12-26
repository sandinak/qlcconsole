/*
  Q Light Controller Plus - qlcconsole
  readycheckpanel.h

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

#ifndef READYCHECKPANEL_H
#define READYCHECKPANEL_H

#include <QColor>
#include <QList>
#include <QPalette>
#include <QWidget>

#include "readycheck.h"
#include "qlcui_export.h"

class QPushButton;
class QToolButton;
class QLabel;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Run tab's ready check (engine: ReadyCheck): the Ready Check button,
 * one line that says who is missing, and a button per person that says how
 * they stand and ticks them by hand. It needs nothing from the tab it is
 * in. Hidden while the show has nobody to ask.
 *
 * In place is a tick on the theme's highlight, never a hazard's or a cue's
 * colour, and always in words too.
 */
class QLC_UI_EXPORT ReadyCheckPanel final : public QWidget
{
    Q_OBJECT

public:
    explicit ReadyCheckPanel(Doc *doc, QWidget *parent = nullptr);

    /** Off: no button per person (a layout that says it on rows of its
     *  own, from Doc::readyCheck()). The line stays. */
    void setListShown(bool shown);
    bool listShown() const { return m_listShown; }

    /** How @p p stands, in words: "✓ House", "Fly rail: no phone"... */
    static QString text(const ReadyCheck::Person &p);
    /** The colours of somebody in place */
    static QColor inPlaceFill(const QPalette &pal) { return pal.color(QPalette::Highlight); }
    /** Black or white, whichever reads on it */
    static QColor onInPlace(const QPalette &pal);

private slots:
    void refresh();

private:
    void rebuild(const QList<ReadyCheck::Person> &people);

    Doc *m_doc;
    bool m_listShown = true;
    QPushButton *m_ask = nullptr;
    QPushButton *m_end = nullptr;
    QLabel *m_line = nullptr;
    QWidget *m_list = nullptr;
    QList<QToolButton *> m_people;
};

/** @} */

#endif
