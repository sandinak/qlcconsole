/*
  Q Light Controller Plus - Unit test
  consolejobs_test.h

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

#ifndef CONSOLEJOBS_TEST_H
#define CONSOLEJOBS_TEST_H

#include <QTemporaryDir>
#include <QObject>

class IOPluginStub;
class QMessageBox;
class Doc;

/* Surfaces S3 on the screen (docs/design/SURFACES_STATIC.md, board
   Q432-Q436): the map says where each job is kept (this computer / this
   show), the Desk Roles tab folds each board's console keys, and an old
   show's console jobs are offered at open: Move / Not Now / Never for This
   Show, the move one undo step, the PIN asked where the desk is locked. */
class ConsoleJobs_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void theOfferAsksMoveNotNowOrNever();
    void notNowChangesNothing();
    void moveIsOneUndoStep();
    void neverIsNotAskedAgain();
    void moveAsksThePinWhereTheDeskIsLocked();
    void noOfferWithoutConsoleJobs();
    void theMapSaysWhereEachJobIsKept();
    void aJobGivenOnTheMapIsThisComputers();
    void deskRolesFoldEachBoardsKeys();
    void aBoardWithNoDrawingOffersItsRolesAndNamesTheShowsUse();
    void aConsoleKeyNeverTakesTheVirtualConsolesGrandMaster();
    void moveLeavesAKeyAVirtualConsoleWidgetHears();
    void aBoardsSetUpLeavesAKeyAVirtualConsoleWidgetHears();
    void aShowOpenedWithAVcButtonOnF6KeepsIt();
    void aBoardSeededBeforeTheFirstShowIsOffWhereTheShowHearsTheKey();
    void aKeySeededDuringAShowIsNeverDeletedByTheNext();
    void useItsDeskRolesIsOffInOperate();
    void shots();

private:
    void patchP1m();
    void press(quint32 universe, quint32 channel);
    /** An old show: Blackout on F6 and Blind on F4, kept in the show; this computer has none. */
    void oldShow();
    QMessageBox *openBox(const QString &name) const;
    QString showPath() const;

    Doc *m_doc = nullptr;
    QTemporaryDir m_settings;
    QTemporaryDir m_files;
    IOPluginStub *m_stub = nullptr;
};

#endif
