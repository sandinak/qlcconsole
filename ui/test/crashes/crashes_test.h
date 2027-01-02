/*
  Q Light Controller Plus - qlcconsole
  crashes_test.h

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

#ifndef CRASHES_TEST_H
#define CRASHES_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

class Crashes_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** A show sent from the web page with something open over this one:
     *  what is open is shut first, then the show is opened. */
    void aShowFromTheWebUnderAnOpenWindow_data();
    void aShowFromTheWebUnderAnOpenWindow();
    /** Locate on a light, then another show: its flashing ended on a
     *  universe that was gone, and the app crashed or hung. */
    void anotherShowWhileALightFlashes();
    void aBoardsUndoWaitsForAnOpenWindow();
    void aSceneHeldAsAFlashThenDeleted();
    void anotherShowWhileSimpleDeskPlays();
    void aPlaybackSelectedThenANarrowerWindow();
    void aUniverseDeletedWithLightsInIt();
    void theXYPadsPageWithALightNotPatched();
    /** Fixture Properties: a light on the plot made a Generic dimmer. For a
     *  moment it had no mode at all, and the plot asked it for its heads. */
    void aLightOnThePlotMadeAGenericDimmer();
    /** The beat taken from the audio input, then another show, another
     *  input, and the app shut: the input went and the beat kept using it. */
    void anotherShowWhileTheBeatIsFromTheAudioInput();
    /** Functions tab: a heading or a folder of another kind selected, then
     *  each of the New buttons. */
    void aNewFunctionWithAnotherKindsHeadingSelected_data();
    void aNewFunctionWithAnotherKindsHeadingSelected();
    /** Fixtures ▸ Remap Fixtures…, a cue of the show on a group. */
    void remapWithACueOnAGroup_data();
    void remapWithACueOnAGroup();
    /** RGB Matrix editor: no fixture group, then another pattern. */
    void aMatrixWithItsGroupTakenAway();
    /** Build's list of groups is rebuilt once for many new lights. */
    void manyLightsAtOnce();
    /** The Rig View does not wait for the Timeline's songs to be read. */
    void theRigIsDrawnWhileSongsAreRead();
    /** Expand All in Fixtures: the columns are fitted once, not once a row. */
    void expandAllInABigFixtureList();
    /** Add RGB Panel: its group changes once, not once for each head. */
    void aBigRgbPanel();
    /** View > DMX Monitor open while a show is opened: its boxes are made
     *  once for the lot, not all of them again at each fixture. */
    void aBigShowWithTheDmxMonitorOpen();
    /** A truss of a damaged show, far off the stage, in the rig view. */
    void aPieceFarOffTheStage();
    /** Connections open on the last universe, then a show with fewer. */
    void aShowWithFewerUniversesUnderConnections();
    /** RGB Matrix editor: no fixture group, then another pattern. */

private:
    App *m_app = nullptr;
    QTemporaryDir m_plugins;    // none of this machine's
    QTemporaryDir m_home;
};

#endif
