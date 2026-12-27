/*
  Q Light Controller Plus - Unit test
  deskjobs_test.h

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

#ifndef DESKJOBS_TEST_H
#define DESKJOBS_TEST_H

#include <QTemporaryDir>
#include <QObject>

class IOPluginStub;
class Doc;

/* Surfaces S3 (docs/design/SURFACES_STATIC.md, board Q431-Q436): a type's
   fixed controls from one source (its profile's <Role>, S3a), the console
   jobs (Blackout, Blind, Sub GO...) this computer's per board (S3b), and
   carried and moved (S3c: the .qlcdesk version 2, an old show's jobs
   moved in one undo step). Each test fails on the code before S3. */
class DeskJobs_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    // S3a: one source
    void noLayoutNamesARoleOrConsoleJob();
    void theLayoutsRolesAreTheProfiles();
    void aBoardWithNoDrawingIsOfferedItsRolesNeverSeeded();

    // S3b: console jobs per computer
    void consoleJobsAreSeededForTheBoard();
    void consoleJobsWorkInEveryShow();
    /** A board writes into a cue: Record into Cue and Update Cue (Shift+)
     *  come on the P1-M's LOOP and FF, the X-Touch's RECORD and REPLACE and
     *  the APC mini mk2's Scene 4 and 5 -- never the P1-M's RECORD, half of
     *  its stop chord. */
    void recordAndUpdateAreSeededOnTheirBoards();
    /** A board seeded before them gets the two once; its other keys stay
     *  as the person left them, and a cleared one stays cleared. */
    void aBoardSeededBeforeGetsRecordAndUpdateOnce();
    /** The X-Touch's MARKER, NUDGE, CYCLE and DROP are the show's hit
     *  buttons (HitButtons), not jobs of this computer; a Fire Hit an earlier
     *  build put on DROP gives way, any other job has the key. */
    void theXTouchsHitKeysAreTheShowsNotJobs();
    /** A board set to Busking: no hit keys, no console jobs; the show's own
     *  triggers work on any key; back to Show console, the hit keys return. */
    void aBuskingBoardHasNoConsoleJobsOrHits();
    /** LOOP keeps the encoders' turns in the open cue; FF alone is refused
     *  (two controls), LATCH + FF updates; in Operate both are refused and
     *  said, and the cue is untouched. */
    void theRecordKeyKeepsTheBoardsTurnsInDesignOnly();
    void aDesignOperateKeyTakesShiftToLeaveOperate();
    void consoleJobsAreNeverWrittenToTheShow();
    void aNewShowHasNoConsoleJobs();
    void twoBoardsEachKeepTheirBlackout();
    void anOldShowsSameJobFiresOnce();
    void anOldShowsOtherJobIsBlocked();
    void anOldShowsJobWorksWhereTheComputerHasNone();
    void aConsoleJobSkipsShowListeners();
    void aConsoleJobIsRefusedOnARoleShiftOrStopChord();
    void theShowsEmergencyStopKeepsItsControl();
    void changingConsoleJobsNeedsThePin();
    void aPageKeyAlwaysWins();
    void inOperateAConsoleKeyOnAPageKeyKeepsWorking();
    void aSecondTurnOffIsSaidAgain();
    void editLiveInOperateNeverTurnsAConsoleKeyOff();
    void aPagesAlsoChannelLeavesAConsoleJob();
    void noConsoleKeyIsLiveUntilTheFirstShowIsReady();
    void useTypeRolesNamesTheBoardARoleLeft();
    void aConsoleJobNeverTakesTheShowsGrandMasterInput();
    void aBoardPluggedInDuringTheShowGetsItsKeysInDesign();

    // S3c: carried and moved
    void exportImportCarriesJobs();
    void movingAnOldShowsJobsIsOneUndoStep();
    void aMovedJobNeverLeavesAGap();
    void moveLeavesAKeyWithAnotherShowTrigger();
    void undoingAMoveKeepsLaterConsoleKeys();
    void neverForThisShowIsKeptByThisComputer();
    void reviewSaysEachBoardsJobs();
    void reviewIssuesLeadToTheBoard();

private:
    /** The iCON P1-M (its shipped profile) on universe 0, the X-Touch on 1 when @p both. */
    void patchBoards(bool both = false);
    void send(quint32 universe, quint32 channel, uchar value);
    /** The APC mini mk2 (its Build page set: Page ▶ on 235) on universe 3. */
    void patchMk2();
    void press(quint32 universe, quint32 channel);

    Doc *m_doc = nullptr;
    QTemporaryDir m_settings;
    IOPluginStub *m_stub = nullptr;
};

#endif
