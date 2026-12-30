/*
  Q Light Controller Plus - qlcconsole fork
  earliersaves.h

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

#ifndef EARLIERSAVES_H
#define EARLIERSAVES_H

#include <QByteArray>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>

#include "qlcui_export.h"

/** @addtogroup ui_main UI Main
 * @{
 */

/**
 * The saves of a show before the one on disk, in the folder "Earlier Saves"
 * beside it: a save puts the file it replaces there, and keeps the last ten,
 * and besides those the last one of each day, for the last 14 days with one:
 * ten quick saves don't push out yesterday's (the owner's yes, 2026-12-29).
 *
 * Each is that file, byte for byte, named by the show and when it was saved
 * ("Spring Show 2027-01-09 21.14.05-0500.qlcc"), so it opens anywhere. The
 * show's folder may be synced between computers: the name and the date come
 * from the save, not from the computer that puts it there, so two of them
 * keeping the same save write the same file. Only files named that way are
 * listed, and only those are ever removed: one renamed by hand stays.
 */
struct QLC_UI_EXPORT EarlierSave
{
    Q_DECLARE_TR_FUNCTIONS(EarlierSave)

public:
    static constexpr int Kept = 10;
    static constexpr int KeptDays = 14;

    QString path;
    QDateTime when;         //!< when it was saved
    QDate day;              //!< the day it was there, whichever computer asks
    int n = 1;              //!< over 1: another one of the same second
    bool apart = false;     //!< one of savedApart()

    /** The folder's name: the same in every language, for one folder may be
     *  on computers of two */
    static QString folderName();
    /** The folder for @a showFile's */
    static QString folder(const QString &showFile);

    /** Those of @a showFile, the newest first */
    static QList<EarlierSave> of(const QString &showFile);

    /** The versions of @a showFile a sync program put beside it, the newest
     *  first: two computers saved the show before either had the other's
     *  save. The last of the two is the show; the other is only in a file
     *  named so ("Show.sync-conflict-20270109-211405-ABCDEFG.qlcc", "Show
     *  (Dink's conflicted copy 2027-01-09).qlcc"). Not one that was made the
     *  show since: it is the show, or one of(). Never removed here. */
    static QList<EarlierSave> savedApart(const QString &showFile);

    /** The show @a path is an earlier save of, there or not, or savedApart()
     *  of (there only: without it, that file is all there is, a show of its
     *  own); empty when it is not one */
    static QString showOf(const QString &path);

    /** @a showFile is about to be replaced by @a contents: put it with the
     *  earlier saves, and let go of those tooMany() has (never @a inUse).
     *  Nothing to do when there is no show there yet, or it already says
     *  the same. False, with @a why, when it could not be kept. */
    static bool keep(const QString &showFile, const QByteArray &contents, const QString &inUse = QString(),
                     QString *why = nullptr);

    /** Those of @a saves (of()) neither among the last ten nor the last of
     *  one of the last days */
    static QList<EarlierSave> tooMany(const QList<EarlierSave> &saves);

    /** "Today 9:14 PM", "Yesterday 7:02 PM", "Friday 10:30 PM", then the date;
     *  with the seconds to tell two of one minute apart */
    static QString label(const QDateTime &when, const QDateTime &now, bool seconds = false);

    /** The cues in the show at @a path, as the app counts them (hits and
     *  sub-cues aren't among them); -1 when it has no Show Tree, or can't
     *  be read without fetching it from a cloud first */
    static int cueCount(const QString &path);
};

/** @} */

#endif
