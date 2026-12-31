/*
  Q Light Controller Plus - qlcconsole fork
  earliersaves_test.h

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

#ifndef EARLIERSAVES_TEST_H
#define EARLIERSAVES_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

/** File ▸ Earlier Saves: the last ten saves of a show and one a day, kept in a
 *  folder beside it that may be synced between computers (EarlierSave). */
class EarlierSaves_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void cleanup();

    /** Byte for byte, with the save's own date, named by it */
    void theReplacedSaveIsKeptAsItWas();
    /** The oldest goes; another show's, and one renamed by hand, never do */
    void onlyTheLastTenAreKept();
    /** Ten quick saves don't push out yesterday's: the last one of each day
     *  stays, for the last 14 days with one, under the last ten in the list */
    void theLastOfEachDayIsKeptToo();
    /** Two computers of one synced folder, in two time zones as well */
    void twoComputersKeepOneFile();
    void whichFilesAreEarlierSaves();
    void todayYesterdayAndTheDay();
    /** As the app counts them, for every show in test-workspaces */
    void theCuesAreCountedAsTheAppDoes();

    /** Through the app: each save keeps the one it replaces; a save of the
     *  same, an autosave and a new name keep nothing */
    void savingKeepsTheSaveBefore();
    void saveAsOverAnotherShowKeepsThatOne();
    /** A save is never held up by it, and it is said once */
    void whatCannotBeKeptIsSaidAndTheShowIsSaved();
    /** The list: the last save on top and ticked, then the others, each
     *  with its cues; what each does */
    void theMenuListsThem();
    /** Opened as the show, not saved: the show's file says what it said until
     *  Save, which keeps that one too; its folder is the show's */
    void anEarlierSaveOpensAsTheShow();
    /** From one to the next with nothing changed: no question. A change asks,
     *  and Save keeps the one that was asked for */
    void lookingThroughThemAsksNothingUntilSomethingChanges();
    /** Opened from the folder itself: File ▸ Open, and -o at the start */
    void openedFromItsFolderItIsStillTheShow();
    void aShowThatCannotBeReadOffersTheSaveBefore();
    void notInOperate();
    /** Two computers saved the show while apart: the version a sync program
     *  put beside it is found by its name, listed, and said until opened */
    void whichFilesWereSavedApart();
    void aVersionSavedApartIsSaidAndOpens();
    void aVersionSavedApartComesWhileTheShowIsOpen();

private:
    App *m_app = nullptr;
    QTemporaryDir m_home;
    QByteArray m_realHome;
    QByteArray m_realProfile;
};

#endif
