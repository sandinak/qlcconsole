/*
  Q Light Controller Plus - qlcconsole fork
  recoverycopy.h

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

#ifndef RECOVERYCOPY_H
#define RECOVERYCOPY_H

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

#include "qlcui_export.h"

class QXmlStreamWriter;

/** @addtogroup ui_main UI Main
 * @{
 */

/**
 * The recovery copies (autosaves) beside a saved show.
 *
 * Each computer writes its own, Show.qlcc.<computer>.autosave: a show in a
 * synced folder is open on more than one, and one file for all of them was
 * whichever wrote last. Its root says which computer and which run of the
 * app wrote it, and the version of the show it was made from. Builds before
 * this wrote Show.qlcc.autosave, all of them: still offered, never written.
 */
struct QLC_UI_EXPORT RecoveryCopy
{
    QString path;
    /** The show file it was made from, as it was then (QLCFile::fingerprint());
     *  empty in one from an older build */
    QByteArray base;
    /** Who wrote it: the computer's id, the run's, and the computer's name.
     *  Empty in one from an older build */
    QByteArray computerId;
    QByteArray run;
    QString computer;
    QDateTime when;

    bool isNull() const { return path.isEmpty(); }
    bool fromHere() const { return !computerId.isEmpty() && computerId == thisComputerId(); }
    /** False for an older build's: nobody knows whose that is */
    bool fromAnotherComputer() const { return !computerId.isEmpty() && computerId != thisComputerId(); }

    /** What the copy @a path says about itself; null when it is not there */
    static RecoveryCopy read(const QString &path);

    /** Every recovery copy beside @a showFile, a sync program's second copies
     *  included; not those kept aside (keptName()) */
    static QList<RecoveryCopy> beside(const QString &showFile);

    /** Those of beside() with work the show may not have, this computer's
     *  first and the newest first:
     *  - made from the show as it is now, whatever the dates say;
     *  - this computer's, even when another one saved the show later: that
     *    save doesn't have what this one hadn't saved;
     *  - any other when it is newer than the show.
     *  One that is the same file as the show is removed here. */
    static QList<RecoveryCopy> pending(const QString &showFile);

    /** This computer's copy of @a showFile. @a n over 1 when that name is
     *  taken: two computers of one name, or the app open twice. */
    static QString fileName(const QString &showFile, int n = 1);

    /** The name a copy of @a showFile from @a when is kept under when it is
     *  not wanted now (Show.qlcc.autosave-20261106-231502) */
    static QString keptName(const QString &showFile, const QDateTime &when);

    /** The marks above, on the root being written */
    static void writeMarks(QXmlStreamWriter &xml, const QByteArray &base, const QByteArray &run);

    /** This computer's name, as Settings heads its page; QLC_COMPUTER_NAME
     *  stands in for another computer (tests) */
    static QString thisComputer();
    /** Stays when the name changes (a Mac's follows the network it is on) */
    static QByteArray thisComputerId();
};

/** @} */

#endif
