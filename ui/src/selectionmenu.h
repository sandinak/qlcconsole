/*
  Q Light Controller Plus
  selectionmenu.h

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

#ifndef SELECTIONMENU_H
#define SELECTIONMENU_H

#include <QCoreApplication>
#include <QList>

#include "qlcui_export.h"

class QMenu;
class Workbench;
class Doc;

/** @addtogroup ui
 * @{
 */

/**
 * "Use in Cue ▸": what is picked becomes a layer of a cue, on every context
 * menu where lights are right-clicked (docs/design/CONTEXT_MENUS.md):
 *
 * - what is open now, named: the cue in the Show Tree's Workbench, or what
 *   Build has loaded;
 * - **New Layer in Cue 12**: a new layer on them there, selected and ready
 *   to edit; **Add to Cue Layer “Front Wash”**: them added to the layer selected
 *   there. One undo step each; greyed, with the reason, with nothing open;
 * - **Recent Cues ▸** and **Choose a Cue…** (CueChooser): a new layer in
 *   that cue, without leaving the page.
 */
class QLC_UI_EXPORT SelectionMenu
{
    Q_DECLARE_TR_FUNCTIONS(SelectionMenu)

public:
    /** The Workbench the actions go to: the Show Tree's docked one while it
     *  shows, else the Build tab's (null: none). */
    static Workbench *currentWorkbench();

    /** Add "Use in Cue ▸" to @a menu for @a fixtures (empty: the programmer
     *  selection). @a bench: where the first two go (null:
     *  currentWorkbench()). Returns the submenu. */
    static QMenu *addTo(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, Workbench *bench = nullptr);

    static QString title();

    /** A new layer on @a fixtures in cue @a cueId (a layer for each whole
     *  group), one undo step, said on the notice line. */
    static bool newLayerIn(Doc *doc, quint32 cueId, const QList<quint32> &fixtures);

    /** Cue @a cueId was opened or used: first in Recent Cues ▸. */
    static void noteCue(Doc *doc, quint32 cueId);
    /** The cues of @a doc last opened or used that still exist, latest first. */
    static QList<quint32> recentCues(Doc *doc);
    /** 'Cue 12 “Verse 1”' */
    static QString cueText(Doc *doc, quint32 cueId);
};

/** @} */

#endif
