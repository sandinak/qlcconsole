/*
  Q Light Controller Plus - qlcconsole
  consolejobsoffer.h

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

#ifndef CONSOLEJOBSOFFER_H
#define CONSOLEJOBSOFFER_H

#include <QCoreApplication>
#include <QString>
#include <QHash>
#include <QList>
#include <functional>

#include "qlcui_export.h"

class QMessageBox;
class QWidget;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * The open-time offer (board Q433 B, docs/design/SURFACES_STATIC.md §2.5):
 * a show that still keeps console jobs (Blackout, Blind, Sub GO...) on a
 * board's controls -- an old show, from before they were this computer's --
 * asks, once it has opened, whether to move them to this computer:
 * Move / Not Now / Never for This Show.
 *
 *  - Move: the show's PIN where the desk is locked (Q436), then
 *    DeskRecord::moveShowJobs(): this computer's copy first, the show's taken
 *    off, the show marked modified (the file changes only when it is saved).
 *    One undo step: the next window's Undo, or All Surfaces ▸ Undo the Move.
 *  - Not Now: nothing changes; the show's copies keep the old rule (the same
 *    job on the same control acts once, a clash is blocked and listed, Q309).
 *  - Never for This Show: as Not Now, and this computer does not ask again
 *    for that file (its settings, never the show).
 *
 * Never modal-blocking: the window is opened, not exec()ed. GUI thread.
 */
class QLC_UI_EXPORT ConsoleJobsOffer final
{
    Q_DECLARE_TR_FUNCTIONS(ConsoleJobsOffer)

public:
    enum Choice { Move, NotNow, Never };

    /** Whether the show opened from @p path is to be asked: it keeps at
     *  least one console job this computer could take, and Never was not
     *  chosen for it here. */
    static bool shouldOffer(Doc *doc, const QString &path);
    /** The question, in words ("This show keeps 8 console jobs ..."). */
    static QString questionText(Doc *doc);
    /** The window, opened (not modal-blocking) on @p parent; null when
     *  there is nothing to ask. Its buttons carry out the choice. */
    static QMessageBox *offer(Doc *doc, const QString &path, QWidget *parent);
    /** What a choice does (the buttons, the tests). Move: true when
     *  something moved; @p summary says what. */
    static bool apply(Doc *doc, const QString &path, Choice choice, QWidget *parent, QString *summary = nullptr);
    /** The window after a Move: what moved, with Undo (one step). */
    static QMessageBox *movedBox(Doc *doc, const QString &summary, QWidget *parent);

    /** The show's listeners on @p channels of @p universe other than a
     *  Control Map trigger (which the engine checks itself) and this
     *  computer's own: a Virtual Console widget, a speed master's or
     *  channel group's input, the encoder bank, the show's Grand Master
     *  input -- channel -> what, in words. The one "taken" lookup of Move,
     *  Use Its GO, Back and Grand Master… and a board's first set-up. */
    static QHash<quint32, QString> listenersOn(Doc *doc, quint32 universe, const QList<quint32> &channels);
    /** Give @p doc's desk that lookup (DeskRecord::setTakenProvider()), so
     *  seeding a board's console keys leaves a key the show hears. */
    static void installTakenProvider(Doc *doc);

    /** How the PIN is asked (a test's answer instead of the dialog). */
    using PinAsker = std::function<bool(QWidget *, const QString &why)>;
    static void setPinAsker(const PinAsker &asker);
};

/** @} */

#endif
