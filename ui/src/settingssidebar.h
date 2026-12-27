/*
  qlcconsole
  settingssidebar.h

  Copyright (c) qlcconsole contributors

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

#ifndef SETTINGSSIDEBAR_H
#define SETTINGSSIDEBAR_H

#include <QListWidget>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The list down the left of Settings (AppSettings): the pages under three
 * headings that say where a setting is kept -- qlcconsole, This Computer,
 * This Show -- each page with its picture and, when something on it is off
 * its default, how many ("2 changed").
 */
class QLC_UI_EXPORT SettingsSidebar final : public QListWidget
{
    Q_OBJECT

public:
    explicit SettingsSidebar(QWidget *parent = nullptr);

    /** A heading, with a quieter line under it (the computer's name, the
     *  show's file) and its mouse-over. Never picked. */
    void addHeading(const QString &id, const QString &title);
    void setHeadingLine(const QString &id, const QString &line, const QString &tip);
    QString headingLine(const QString &id) const;
    QString headingTip(const QString &id) const;

    /** A page: @a id also picks its picture */
    void addPage(const QString &id, const QString &title);
    void setChanged(const QString &id, int count);
    int changedOf(const QString &id) const;

    /** The picked page's id; empty with none (a search is on) */
    QString currentPage() const;
    void setCurrentPage(const QString &id);

    /** The line pictures, drawn in @a ink; a null pixmap for no such page */
    static QPixmap picture(const QString &id, int size, qreal ratio, const QColor &ink);

    QSize sizeHint() const override;

signals:
    void pageChosen(const QString &id);

private:
    QListWidgetItem *itemOf(const QString &id) const;
};

/** @} */

#endif
