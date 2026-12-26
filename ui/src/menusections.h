/*
  Q Light Controller Plus
  menusections.h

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

#ifndef MENUSECTIONS_H
#define MENUSECTIONS_H

#include <QObject>
#include <QColor>

#include "qlcui_export.h"

class QAction;
class QPainter;
class QMenu;
class QPalette;

/** @addtogroup ui UI
 * @{
 */

/**
 * The colour of a right-click menu's parts (docs/design/CONTEXT_MENUS.md).
 *
 * What takes something away is written in red, always. With Settings >
 * Appearance > Colour menu sections on, each part has a background too: the
 * shared part a much dimmer version of the selection's own colour (the
 * palette's Highlight, so it follows the theme), since those items act on
 * what is selected; the tab's own part a plain grey; removals a dim red.
 *
 * Painted over the menu once it has painted itself, with composition modes
 * that change only the page (the tint) or only the text (the red): the
 * stylesheet draws the items, and leaves no way to give one a colour.
 */
class QLC_UI_EXPORT MenuSections final : public QObject
{
    Q_OBJECT

public:
    enum Part { Plain, Own, Shared, Removal };

    static bool coloured();
    static void setColoured(bool on);

    /** Paint @p menu's parts from now on, its submenus' too. */
    static void paint(QMenu *menu);

    /** The part @p action is in; a submenu's items are in its own part,
     *  except what takes something away. */
    static Part part(const QMenu *menu, const QAction *action);
    /** The background of @p part on @p page (not valid: the menu's own). */
    static QColor background(Part part, const QPalette &page);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    MenuSections() = default;
    static MenuSections *instance();
    void paintParts(QMenu *menu);

    bool m_painting = false;
};

/** @} */

#endif
