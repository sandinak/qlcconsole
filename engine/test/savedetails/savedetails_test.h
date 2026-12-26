/*
  Q Light Controller Plus - Unit test
  savedetails_test.h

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

#ifndef SAVEDETAILS_TEST_H
#define SAVEDETAILS_TEST_H

#include <QObject>

/** The settings of a show that are saved only when used, so that a test of
 *  a plain show never meets them: each set, saved, opened and saved again.
 *  What comes back is what was set, and the two files are the same. */
class SaveDetails_Test final : public QObject
{
    Q_OBJECT

private slots:
    void aScenesGroupsPlotAndSpans();
    void aTrackAndItsClip();
    void aPalettesFanAndEffectBindings();
    void aPipesParents();
    void markedFixtures();
    void aReusableCueWithEverything();
    void aFixturesForcedChannelsAndModifier();
};

#endif
