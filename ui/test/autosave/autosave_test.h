/*
  Q Light Controller Plus
  autosave_test.h

  Copyright (C) Massimo Callegari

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

#ifndef AUTOSAVE_TEST_H
#define AUTOSAVE_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

class Autosave_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaultSettings();
    void enableDisable();
    void intervalSettings();
    void autosaveFilePath();
    void autosaveFilePathWithFileName();
    void aQlccShowSavesAndOpensAgain();
    void aMissingShowFileIsAnErrorNotAnEmptyShow();
    /** A folder is not a show (his report, 2026-12-04): what each open
     *  path says about one, and about a show that is gone */
    void aFolderIsNotAShow();
    /** File ▸ Open: the dialog takes an existing file only, a folder chosen
     *  in it is gone into, and a folder handed back anyway is refused with
     *  the open show kept */
    void fileOpenGoesIntoAFolderAndNeverOpensOne();
    /** Open Recent on an entry that is a folder now: refused before the
     *  save question, Open… starts File ▸ Open in it, nothing is cleared */
    void openRecentOnAFolderRefusesItAndOffersOpenThere();
    /** A file that is no show (empty, another kind, not even text): named and
     *  said before the open show is cleared, which stays with its changes */
    void aFileThatIsNoShowLeavesTheOpenOne();
    /** -o with a folder, or a file that is gone: said in the bar above the
     *  tabs (Open… there), nothing read, nothing written */
    void startUpWithAFolderSaysSoAndOpensNothing();
    /** A modified show's recovery copy is written beside it and loads back
     *  with the change; an unmodified one writes nothing */
    void aModifiedShowWritesARecoveryCopyThatLoadsBack();
    /** Both recovery copies carry the show's definitions, scripts and level */
    void aRecoveryCopyCarriesWhatTheShowDoes();
    void aSaveThatCannotWriteKeepsTheShowAndSaysSo();
    /** A name or note pasted with a character no file can hold (a vertical
     *  tab from Word, half an emoji) saves without it, and so does the
     *  recovery copy: it kept the show from ever being saved again */
    void aPastedInvisibleCharacterNeverStopsASave();
    /** A save puts the new show in the old one's place in one step, by a
     *  temporary name of its own: there is always a show there */
    void thereIsAShowOnDiskAllThroughASave();
    /** An untitled show's recovery copy goes to the user folder, where the
     *  next start looks for it */
    void anUntitledShowsRecoveryCopyIsWhereStartUpLooks();
    /** With nobody to ask (offscreen, QLC_NO_RECOVERY_PROMPT) a recovery
     *  file found at start is left for a later session, the show untouched */
    void aRecoveryFileIsKeptWhenThereIsNobodyToAsk();
    /** Saved, or discarded on purpose: the recovery copy goes */
    void savingOrDiscardingRemovesTheRecoveryCopy();
    /** A show sent over web access (/loadProject): what is not a show
     *  leaves the open one as it was; a show replaces it and is marked as
     *  from the web, until a show is opened from a file */
    /** Opening a saved show whose autosave is newer offers it: Recover
     *  opens the autosave's content as the show (its own name, modified,
     *  Save writes the show) -- from the recent list */
    void aSavedShowsNewerAutosaveIsOfferedAndRecovered();
    /** File ▸ Open: Open the Saved Show opens the show and keeps the
     *  autosave beside it under a timestamped name */
    void openTheSavedShowKeepsTheAutosaveAside();
    /** At start-up (-o) it is asked inline in the start-up window */
    void atStartUpItIsAskedInTheStartUpWindow();
    /** Cancel opens nothing: the open show and the autosave as they were */
    void cancelOpensNothing();
    /** An autosave older than the show, or the same as it, is not offered
     *  (the same one is removed) */
    void anOlderOrSameAutosaveIsNotOffered();
    /** Nothing writes over the autosave before the answer, nor at all when
     *  nobody can be asked (which leaves the files untouched) */
    void theAutosaveIsNotWrittenOverBeforeTheChoice();
    /** Two computers, one synced folder: Save never writes over what the
     *  other one saved. Save As, Replace (the other version kept beside it)
     *  and Cancel; a save that can't ask fails and writes nothing. */
    void aShowChangedOnDiskIsNeverSavedOver();
    /** Same contents with a new date, a file gone, our own saves: no question */
    void onlyAnotherVersionAsks();
    /** A recovered autosave made before the other computer saved asks too */
    void aRecoveredAutosaveKnowsWhatItWasMadeFrom();
    /** Said in Design while the show is open, once a version */
    void aChangeOnDiskIsSaidBeforeTheSave();
    /** Two computers with the show open: neither writes over, nor removes,
     *  the other's recovery copy (saving, letting go, closing) */
    void eachComputerWritesItsOwnRecoveryCopy();
    /** Nothing changed since the last one: not written again */
    void aCopyWithNothingNewIsLeftAlone();
    /** Another computer's: named, the saved show the default, left there */
    void anotherComputersWorkIsSaidToBeThat();
    /** This computer's, with the show saved elsewhere since: offered whatever
     *  its date, said, and the saved show the default */
    void workFromAnOlderVersionIsSaidToBeThat_data();
    void workFromAnOlderVersionIsSaidToBeThat();
    /** Show.qlcc.autosave, from builds that had one for every computer */
    void anOlderBuildsAutosaveIsStillOffered();
    void theAppOpenTwiceKeepsACopyEach();
    void whichFilesAreAShowsRecoveryCopies();
    /** An unnamed show recovered at the start is not mixed with the last one */
    void anUnnamedShowRecoveredIsNotOpenedOver();
    void anUnnamedShowNotRecoveredIsKept();
    void aWebLoadThatIsNotAShowKeepsTheShow();
    void aWebLoadReplacesTheShowAndIsMarkedFromTheWeb();
    /** crash-resume-cue: GOs in Operate leave the cue each list is on
     *  beside the autosave; opening the show after a crash offers it, a
     *  clean close (another show, New) leaves nothing to offer. */
    void aCrashLeavesTheLiveCueACleanCloseDoesNot();
    void afterACrashOperatePointsToTheRunTab();
    /** Opened again in Design: the line at the top says where the show was,
     *  with the way back to Operate. */
    void afterACrashDesignSaysWhereTheShowWas();
    void theCrashLineStaysBesideAnotherComputersVersion();
    /** Save, Don't Save, Cancel, of a show named by its file. */
    void theSaveQuestionNamesTheShowAndItsButtons();
    /** Last: quitting (~App) is a clean close too, with a venue applied.
     *  Deletes the App. */
    void quittingLeavesNothingToResume();
    /** After it: apps of its own, started as main() starts one. */
    void startedOnAShowItOpensOnItsPageAndOnRunAfterACrash();

private:
    App *m_app;
    /** A home and a settings file of the test's own: App reads and writes
     *  both, and the real ones are the user's. */
    QTemporaryDir m_home;
    QByteArray m_realHome;
    QByteArray m_realProfile;
};

#endif

