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

#include <QTreeWidget>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The tree down the left of Settings (AppSettings). Its three tops say where
 * a setting is kept -- qlcconsole, This Computer, This Show -- and are pages
 * too: what belongs to the whole of it is there. Under each are its pages,
 * each with its picture; when something on one is off its default, how many
 * ("2 changed"). A page of more than one section has them under it, in the
 * page's own order; the one in front is unfolded, and folds again as another
 * is picked unless it was unfolded by hand.
 */
class QLC_UI_EXPORT SettingsSidebar final : public QTreeWidget
{
    Q_OBJECT

public:
    /** One section of a page: the box's objectName, its title, and whether
     *  it is an Advanced one (named in teal, as on the page) */
    struct Section
    {
        QString name;
        QString title;
        bool advanced = false;
        bool operator==(const Section &o) const
        { return name == o.name && title == o.title && advanced == o.advanced; }
    };

    explicit SettingsSidebar(QWidget *parent = nullptr);

    /** A top, with a quieter line under it (the computer's name, the show's
     *  file) and its mouse-over: page @a id. The pages added next are its. */
    void addHeading(const QString &id, const QString &title);
    void setHeadingLine(const QString &id, const QString &line, const QString &tip);
    QString headingLine(const QString &id) const;
    QString headingTip(const QString &id) const;

    /** A page: @a id also picks its picture */
    void addPage(const QString &id, const QString &title);
    void setChanged(const QString &id, int count);
    int changedOf(const QString &id) const;
    /** The sections under page @a id: a page's only one is the page, and
     *  isn't said again; a top's are above its pages */
    void setSections(const QString &id, const QList<Section> &sections);
    /** The sections' names under page @a id, from the top */
    QStringList sectionsOf(const QString &id) const;

    /** The picked page's id, or the one the picked section is on; empty
     *  with none (a search is on) */
    QString currentPage() const;
    /** The picked section's name; empty with a page itself picked */
    QString currentSection() const;
    void setCurrentPage(const QString &id, const QString &section = QString());

    /** Every page's sections in view, or none (the ⊞ ⊟ over the list) */
    void unfoldAll();
    void foldAll();

    /** The line pictures, drawn in @a ink; a null pixmap for no such page */
    static QPixmap picture(const QString &id, int size, qreal ratio, const QColor &ink);

    QSize sizeHint() const override;

signals:
    /** Picked by hand: a page, or a @a section of it */
    void pageChosen(const QString &id, const QString &section);

protected:
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const override;

private:
    QTreeWidgetItem *itemOf(const QString &id) const;
    static QList<QTreeWidgetItem *> sectionItems(const QTreeWidgetItem *page);
    /** Unfold the page in front, and fold the one it takes over from */
    void unfold(QTreeWidgetItem *page);
    /** A picked section folded away: its page is the picked row */
    void pickPageOfHidden();

private:
    /** The page unfolded because it is in front, not by hand */
    QString m_unfolded;
};

/** @} */

#endif
