/*
  Q Light Controller Plus
  throwlayer_test.h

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

#ifndef THROWLAYER_TEST_H
#define THROWLAYER_TEST_H

#include <QObject>

class Doc;

/** A Throw on the Show Tree's layer page, and the way it goes on the plot and
 *  in the rig view. (What it does to the lights: engine/test/throw.) */
class ThrowLayer_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void itSaysWhoFollowsItAndWhoAnswersIt();
    void fromAndToArePickedOnThePage();
    void aLaterCueThrowsItFromSomewhereElse();
    void itsColoursAreTheLightAndTheLanding();
    void itSaysHowFastTheLightsCanFollow();
    void onStaysItGoesWithItsLayer();
    void theWayItGoesIsDrawnInDesign();
    /** docs/images/effects-throw.png, with QLC_SHOT_DIR set. */
    void theHelpPagesPicture();

private:
    Doc *m_doc = nullptr;
};

#endif
