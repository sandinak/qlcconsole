/*
  Q Light Controller Plus
  footersave_test.h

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

#ifndef FOOTERSAVE_TEST_H
#define FOOTERSAVE_TEST_H

#include <QObject>
#include <QFile>
#include <QTemporaryDir>

class App;

class FooterSave_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** Saving says "Saved" where it said "Unsaved changes", and nothing else
     *  in the footer moves: not the stage chip, not the power chip, and no
     *  squeezed chip gets its room back for one save */
    void savingLeavesTheFooterWhereItWas();
    /** The same with a scene's edits held by the programmer, whose chip
     *  turns from red to grey "(saved, revertable)" */
    void savingWithEditsInTheProgrammerLeavesTheFooterWhereItWas();

    /** Routine updates (the poll, a Ready check, the rig network, Review,
     *  Timeline) restyle no chip and move none: each changes only on a change */
    void routineUpdatesChangeNoChipAndMoveNone();
    /** An autosave leaves "Unsaved changes" as it was: the hover says when */
    void anAutosaveDoesNotTurnTheDirtyChipOverAndBack();
    /** A chip the footer keeps is laid out whole: the squeezed chips' gaps
     *  are counted before the room is given out, so the readiness chip is
     *  not cut at 1024 with the Follow chip on (gate 043j) */
    void aChipTheFooterKeepsIsLaidOutWhole();
    /** The Load chip has room for its stall text, and the Next cue shortens
     *  to a share of the window, so neither pushes the chips after it out */
    void theLoadAndNextChipsKeepTheirRoom();
    void theTestChannelsChipSaysHowManyAreHeld();
    /** A jump that only looks keeps the Show Tree's cue playing; leaving the
     *  tab any other way stops it, as it always did */
    void aLookingJumpKeepsThePreviewPlaying();

    /** 0.7 review: what is typed on a cue's page and not left yet is in the
     *  file Save writes (it said Saved without it), the field keeps the
     *  keyboard and the cursor, and Close asks about it */
    void savingTakesWhatIsBeingTyped_data();
    void savingTakesWhatIsBeingTyped();
    /** A name typed in the tree's own row, too */
    void savingTakesANameTypedInTheTree();
    /** ...and before anything else happens: Close asks about it, though
     *  nothing else changed since the last save */
    void closeAsksAboutANameTypedInTheTree();
    /** The recovery copy has a note still being typed; half a cue's number
     *  is not put in the show by the autosave's timer */
    void theAutosaveTakesANoteButNotHalfANumber();

    /** No text a person reads is UTF-8 read as Latin-1 ("â–¾" for "▾"):
     *  what the main window's widgets say, and no source that would make it
     *  (a QStringLiteral with \\xE2\\x96... bytes is Latin-1 in a QString) */
    void noTextIsUtf8ReadAsLatin1();

    /** WEB_EDITOR.md: a show whose <ShowTree> the web editor marked opens
     *  rebuilt and unsaved, and the notice bar says so; the same show
     *  without the mark opens saved, with no such notice. Last: it opens
     *  other shows. */
    void aShowEditedOnTheWebOpensUnsavedAndSaysSo();

    /** Board Q419 C: a show with a hazer on [LSO] (armed from a phone) is
     *  saved as <ShowWorkspace MinVersion="0.5.3">, which a 0.5.x loader (it
     *  takes only <Workspace>) refuses; the first such save says so once;
     *  it opens again here with its list; the list gone, it is saved as
     *  <Workspace> again. A show without spotter lists keeps <Workspace>. */
    void aPhoneArmedHazardSavesARootOlderBuildsRefuse();
    /** Q419 C: from now on a show names the release it needs (MinVersion):
     *  above this release, unreadable, or empty is refused (fails closed),
     *  saying which release; refused before the open show is cleared, from
     *  a web-access upload and Import too; one this release meets opens. */
    void aShowNeedingANewerReleaseIsRefused();
    /** Board Q421 B: a jet on [Stage manager] saves as <ShowWorkspace>
     *  (0.5.0 to 0.5.2 would fire it ungated); on the Board operator alone
     *  it saves as <Workspace> and Save warns, once a session, that older
     *  versions play its hazards with no hold or arm (FIX-22 notes it); a
     *  mixed or empty list counts; a light never does. */
    void aBurstOnAPhoneListIsTheQ421Question();
    /** H3 (7th review): a hazard's pin in a venue's stored copy that the
     *  venues file could not take leaves the show modified at once after
     *  Save, so Close ▸ Save finds it unsaved and the close is stopped. */
    void aVenuePinNotWrittenKeepsTheShowUnsavedAfterSave();

private:
    void sweepSaves();
    /** File ▸ Save, its question about missing definitions answered */
    QFile::FileError save();
    /** A cue of its own, on its page in the Show Tree, the show saved */
    quint32 cueOnItsPage();

    App *m_app = nullptr;
    QTemporaryDir m_dir;
};

#endif
