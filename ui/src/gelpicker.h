/*
  Q Light Controller Plus
  gelpicker.h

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

#ifndef GELPICKER_H
#define GELPICKER_H

#include <QDialog>
#include "qlcui_export.h"

class QComboBox;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QCompleter;

/** @addtogroup ui UI
 * @{
 */

/**
 * The swatch book: every gel (Lee, Rosco, GAM, E-Colour+) as a swatch,
 * filtered by book and by what is typed (a number or a name), and the
 * whites by temperature. Picking one closes it with its source
 * ("L201", "3200K"), for QLCPalette::setColourSource().
 */
class QLC_UI_EXPORT GelPicker : public QDialog
{
    Q_OBJECT

public:
    explicit GelPicker(QWidget *parent = nullptr, const QString &current = QString());

    /** What was picked ("L201", "3200K"); empty if nothing was. */
    QString source() const { return m_source; }

    /** The whites the book offers, warm to cool: 2700, 3200, 4300,
     *  5600, 6500 K. */
    static QList<int> whites();

    /** A completer for a "Gel or K" field: every gel's "L201 Full C.T.
     *  Blue", matched anywhere in it, and the whites. */
    static QCompleter *makeCompleter(QObject *parent);

    /** What the person meant by @p text: a gel or temperature's source,
     *  also from a completer's "L201 Full C.T. Blue"; empty if neither. */
    static QString sourceFromText(const QString &text);

private:
    void fill();
    void pick(QListWidgetItem *item);

private:
    QComboBox *m_book;
    QLineEdit *m_search;
    QListWidget *m_list;
    QString m_source;
};

/** @} */

#endif
