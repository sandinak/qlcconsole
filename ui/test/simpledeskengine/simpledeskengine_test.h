/*
  Q Light Controller Plus - Test Unit
  simpledeskengine_test.h

  Copyright (c) Massimo Callegari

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

#ifndef SIMPLEDESKENGINE_TEST_H
#define SIMPLEDESKENGINE_TEST_H

#include <QObject>

class Doc;

class SimpleDeskEngine_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void values();
    void cueStack();
    void resetUniverse();
    void xml();
    /** "selecting different WLED isn't changing the fixtures" -- what the
     *  desk holds is said in the footer, and Release lets it go. */
    void heldChannelsAreInTheFooterUntilReleased();
    void aFixturePatchedUnderAHeldChannelLeavesOneChannel();
    /** Closed while it shows: the cue list lets go before the engine */
    void theCueListLetsGoBeforeTheEngine();
    /** Over Park; the levels go with the show that had them */
    void theDeskIsOverParkAndEndsWithTheShow();
    /** A hazard: never above 0, in any mode, armed or not, from any way in;
     *  a held light that becomes one is dropped */
    void aHazardIsNeverRaised();
    /** Its channels: greyed, padlock, the reason, Off; both views */
    void theCueListLetsGoBeforeTheEngine();
    void aHazardsChannelsAreLocked();
    void aLaserWithNoClassIsLocked();
    /** A curtain: moved by hand over a stop's hold; let go of, it stays */
    void operateOnlyLooks();
    void anArmedHazardByHand();
    void itOpensByFixtureWithAScrollBar();
    void aCurtainStaysWhereTheDeskLeftIt();
    /** STOP ALL is over the desk: all of it let go of, its playbacks
     *  stopped; a head and a curtain stay where they are */
    void stopAllLetsGoOfTheDesk();
    /** The footer's words, and letting go of all of it */
    void whatIsHeldIsNamedAndLetGoOf();

private:
    Doc* m_doc;
};

#endif
