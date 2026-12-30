/*
  qlcconsole
  rigdelete.h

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

#ifndef RIGDELETE_H
#define RIGDELETE_H

#include <QCoreApplication>
#include <QList>
#include <QString>

#include "qlcui_export.h"

class QWidget;
class Doc;

/** @addtogroup ui_fixtures
 * @{
 */

/** Deleting fixtures and fixture groups from the show, the same wherever it
 *  is asked for (⌫ and Delete… on Fixtures, Delete Fixture Group… in every
 *  right-click menu): one question that says what goes and which cues use it,
 *  then one step that Undo takes back whole, on the page it was done on and
 *  in the Show Tree and Build, whose cues it changed. */
class QLC_UI_EXPORT RigDelete final
{
    Q_DECLARE_TR_FUNCTIONS(RigDelete)

public:
    /** Ask, then delete. False: nothing was. */
    static bool ask(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups, QWidget *parent);

    /** Delete them, no question: one step of undo, said with an Undo button. */
    static bool run(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups);

    /** "Delete the fixture group “Towers”?", "Delete 8 fixtures from the show?" */
    static QString question(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups);
    /** What goes and what stays, the cues that use them, and that Undo brings
     *  them back. */
    static QString details(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups);
};

/** @} */

#endif
