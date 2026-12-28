/*
  Q Light Controller Plus
  fixturecard.h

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

#ifndef FIXTURECARD_H
#define FIXTURECARD_H

#include <QString>
#include <QWidget>
#include <QIcon>
#include <QList>

#include "qlcui_export.h"

class QAction;
class QMenu;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * What a light is, at the top of its right-click menu (docs/design/
 * CONTEXT_MENUS.md): its name, large; its model and mode; then a line each
 * for its DMX, where that goes out, whose it is, what it hangs on and the
 * groups it is in. For several lights the same, added up. The names on the
 * rig views and the plot are small; this is where they are read.
 *
 * It only says: a click on it does nothing, and the arrow keys pass it by.
 */
class QLC_UI_EXPORT FixtureCard final : public QWidget
{
    Q_OBJECT

public:
    /** One line: what it is about, and what it is. */
    struct Line
    {
        QString name;           ///< "DMX"
        QString text;           ///< "Universe 1 (Front), channels 101–124"
        bool warning = false;   ///< something to put right (not patched)
    };
    struct Facts
    {
        QIcon icon;
        QString title;          ///< the light's name, or "6 Fixtures"
        QString kind;           ///< "Moving Head · Chauvet Rogue R2 · 24 Channel"
        QList<Line> lines;

        /** All of it, a line each: for a screen reader, and the tests. */
        QString plainText() const;
        /** The text of the line called @p name, or empty. */
        QString text(const QString &name) const;
    };

    /** What there is to say about @p fixtures of @p doc. */
    static Facts facts(Doc *doc, const QList<quint32> &fixtures);

    /** The card on @p fixtures as @p menu's own item (not added to it). */
    static QAction *action(Doc *doc, const QList<quint32> &fixtures, QMenu *menu);
    static QString objectNameOf()   { return QStringLiteral("ctxFixtureCard"); }

    explicit FixtureCard(const Facts &facts, QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    QFont titleFont() const;
    /** Where everything goes, for the font there is now. */
    void layOut();

private:
    Facts m_facts;
    QRect m_iconRect, m_titleRect, m_kindRect;
    QList<QPair<QRect, QRect> > m_lineRects;    ///< name, text
    QSize m_size;
};

/** @} */

#endif
