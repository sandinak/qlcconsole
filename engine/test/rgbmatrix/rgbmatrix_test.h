/*
  Q Light Controller
  rgbmatrix_test.h

  Copyright (C) Heikki Junnila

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

#ifndef RGBMATRIX_TEST_H
#define RGBMATRIX_TEST_H

#include <QObject>
#include <QList>

  #include "rgbscriptv4.h"

class Doc;
class RGBMatrix_Test final : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();

    void initial();
    void group();
    /** Its group deleted, and back by an undo under the same number */
    void aDeletedGroupIsLetGoOf();
    void totalDurationWithoutSteps();
    void color();
    void copy();
    void previewMaps();
    void property();
    void loadSave();
    void anUninstalledScriptSurvivesASave();
    void anUninstalledScriptSurvivesInAShowWithANamespace();
    void aMatrixDoesNotStartTheAudioCapture();
    /** A script's next map computed ahead, off the tick: the same output,
     *  frame for frame, as computed at its step */
    void mapsAheadSendTheSameFrames();
    /** A map not ready at its step: the last one stays, counted late, and
     *  the new one goes out the frame it is ready */
    void aLateMapKeepsTheLastOneUntilReady();
    /** A script slower than its steps: the newest map made still goes out */
    void aScriptSlowerThanItsStepsStillMoves();
    /** Started (two colours) while the scripts' thread is busy: the timer
     *  never waits for it; the first frame goes out without the map */
    void aStartingMatrixNeverWaitsForTheScripts();
    /** A colour change queued for the script runs before the script is
     *  deleted with its matrix */
    void aColourChangeRunsBeforeItsScriptGoes();
    /** Deleted while its script makes a map: the delete waits for it */
    void aMatrixDeletedMidMapWaitsForIt();
    void aColourNumberPastTheLimitIsLeftOut();
    /** Running (coverage campaign: preRun/write/postRun were never run):
     *  a Plain matrix writes its colour to every head and follows a change;
     *  stopped, it lets go; a scripted one steps on its duration */
    void aRunningMatrixWritesItsColour();
    void aScriptedMatrixStepsOnItsDuration();
    void aRunningMatrixTakesEditsAtOnce();
    /** Dimmer, white, amber, UV and shutter modes write that channel and no
     *  other; a CMY head gets the colour as CMY; a cell's dimmer opens under
     *  the fixture's master */
    void eachControlModeWritesItsOwnChannel_data();
    void eachControlModeWritesItsOwnChannel();
    void aCellOpensUnderTheMastersDimmer();
    void theControlModeSurvivesASave();
    /** The order of the steps, both ways; a single shot ends by itself */
    void pingPongTurnsAtBothEnds();
    void pingPongOnOneStepStaysLit();
    void aSingleShotStopsAfterItsLastStep_data();
    void aSingleShotStopsAfterItsLastStep();
    void aPersistentMatrixPicksUpWhereItStopped();
    /** Stopped with a fade out: down to nothing over it, then let go */
    void aStoppedMatrixFadesOut();
    /** On beats: a step a beat, and the fades counted in beats too */
    void onBeatsItStepsAndFadesInBeats();

private:
    Doc* m_doc;
};

#endif
