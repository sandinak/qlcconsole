/*
  Q Light Controller Plus
  statecolours.h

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

#ifndef STATECOLOURS_H
#define STATECOLOURS_H

#include <QColor>
#include <QList>
#include <QObject>
#include <QPalette>
#include <QString>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The state colours: one place for the few meanings the UI paints, solved
 * for every theme (docs/dev/STATE_COLOURS.md).
 *
 * A state the operator must read -- what is on stage, what GO plays, a
 * warning, a risk the audience will see, a blind edit, a secondary line --
 * takes its colour from a Role here, never from a hex written into a
 * stylesheet. Each role's text colour reads at 4.5:1 or better on the
 * theme's Window, Base and AlternateBase (WCAG 2.1 AA, 1.4.3), and its fill
 * carries its own text colour (onFill) at 4.5:1. Red Shift maps every role
 * into its red-orange range so night vision holds; the roles stay apart by
 * their words, never by colour alone (1.4.1).
 *
 * statecolours_test enforces both: the ratios in every theme, and that no
 * file adds a hex colour to a stylesheet (a per-file ratchet that only goes
 * down).
 */
class QLC_UI_EXPORT StateColours final : public QObject
{
    Q_OBJECT

public:
    enum Role
    {
        Live,       //!< on stage now
        Standby,    //!< GO plays this next
        Warn,       //!< can run, check it
        Risk,       //!< the audience will see it
        Blind,      //!< edits don't reach the stage
        Muted,      //!< secondary text
        Rehearse,   //!< Rehearsal mode: the show runs, editing open (REHEARSAL_MODE.md)
        Safe,       //!< a hazard that can't fire: SAFE, KEPT OFF, LOCKED OUT
        Advanced    //!< the name of a setting only Advanced shows unfolded (FieldRow)
    };
    Q_ENUM(Role)

    /** The application's one instance: changed() is emitted from it. */
    static StateColours *instance();

    /** Every role, in the order above. */
    static QList<Role> roles();
    /** The role's name in lower case, as docs and tests write it ("live"). */
    static QString name(Role role);

    /** The theme the roles are solved for (App::Theme). App::applyTheme()
     *  sets it; a widget never needs to. Emits changed(). */
    static void setTheme(int theme);
    static int theme();
    /** Red Shift is on: no colour of its own anywhere, the booth stays dark. */
    static bool isRedShift();

    /** The role's text colour on @p page (the application palette when none
     *  is given): 4.5:1 or better on its Window, Base and AlternateBase. */
    static QColor text(Role role, const QPalette &page);
    static QColor text(Role role);
    /** The role's fill, for a chip, badge or band. */
    static QColor fill(Role role, const QPalette &page);
    static QColor fill(Role role);
    /** The text colour on fill(): black or white, whichever reads. */
    static QColor onFill(Role role, const QPalette &page);
    static QColor onFill(Role role);

    /** A stylesheet fragment, "color: #rrggbb;" (plus bold). */
    static QString textStyle(Role role, bool bold = false);
    /** A stylesheet fragment for a chip: fill, its text colour, bold. */
    static QString chipStyle(Role role);
    /** A stylesheet fragment for an outline in the role's colour. */
    static QString outlineStyle(Role role, int width = 2);

    /** WCAG 2.x contrast ratio of @p a against @p b. */
    static double contrast(const QColor &a, const QColor &b);

signals:
    /** The theme changed: anything that baked a role into a stylesheet
     *  should ask again. */
    void changed();

private:
    StateColours() = default;
    static int s_theme;
};

/** @} */

#endif
