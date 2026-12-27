/*
  Q Light Controller Plus
  venuerigui_test.h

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

#ifndef VENUERIGUI_TEST_H
#define VENUERIGUI_TEST_H

#include <QTemporaryDir>
#include <QObject>

class Doc;

class VenueRigUi_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** A group's editor sets its owner; with a venue applied, its fixtures
     *  go into the venue. */
    void aGroupsOwnerIsSetInItsEditor();
    /** The venue page: the slots, the patch buttons, what is not ours, the
     *  clash list, the house rig. */
    void theVenuePageShowsTheUniverses();
    /** The Focus calls dialog's venue manager opens it. */
    void theVenueManagerOpensIt();
    /** The Connections toolbar's Slot picker sets the universe's slot. */
    void theConnectionsSlotPicker();
    /** Apply now on a venue that clashes asks first: Cancel leaves it off
     *  and the patch alone; Apply anyway goes live, the clash unpatched. */
    void aClashingVenueAsksBeforeItIsApplied();

    /* New Venue from a Show (docs/design/VENUE_FROM_SHOW.md) */
    /** From the New Venue dialog's From a Show... to the venue applied: the
     *  file read, the universe suggested, each match confirmed before Make
     *  Venue, the output chosen, the clash list before it is made, the
     *  closing note's Undo; the show never changed */
    /** An unsaved show: the menu itself says to save first. */
    void anUnsavedShowSaysWhyVenuesAreGreyed();
    void aVenueFromAShowEndToEnd();
    /** The venue page of a venue made from a show: its universe, the room's
     *  output chosen there (on the rig at once), Match Groups... */
    void theVenuePageChoosesTheRoomOutput();
    /** The venue page's Room box (docs/design/VENUE_ROLES_DATUM.md): a venue
     *  made before says Not lined up; Line Up the Room moves the house rig
     *  under the show's lines, said in Settings > Units; the drape measured
     *  downstage of the room's cyc; none for a venue of the show's own rig */
    void theVenuePageLinesUpTheRoom();
    /** The venue page's Roles box and Fill Roles (docs/design/
     *  VENUE_ROLES_DATUM.md section 3.5): the rows suggested with why, a
     *  role the room lacks says "none in this room" with Flash off, one
     *  click fills them and makes the standard cues; not applied: off */
    void theRolesBoxFillsTheRoles();
    /** Every universe in use: none is chosen for him, and one that has the
     *  show's fixtures takes a tick that says its output is replaced */
    void aVenueFromAShowWithEveryUniverseInUse();

private:
    Doc *m_doc = nullptr;
    QTemporaryDir *m_dir = nullptr;
};

#endif
