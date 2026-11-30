/*
  Q Light Controller Plus - Unit test
  surfaceratings_test.h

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

#ifndef SURFACERATINGS_TEST_H
#define SURFACERATINGS_TEST_H

#include <QObject>

class SurfaceRatings_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Eight layouts (every built-in one but the first LPD8) and the pads,
     *  each rated 0-5 with a reason for every job, one table row each. */
    void everyBoardIsRatedForEveryJob();
    /** The ratings say what the layout has: the stop words of a guarded or
     *  chorded stop, the P1-M's eight faders. */
    void theRatingsMatchWhatIsBuilt();
    /** The table in docs/features/control-surfaces.md is the one the JSON
     *  makes. QLC_REGEN_RATINGS=1 rewrites it. */
    void theHelpTableIsGeneratedFromTheLayouts();
    /** ...read the same from a Windows checkout (CRLF line ends, a BOM). */
    void theTableCheckReadsAWindowsCheckout();
    /** The tooltip and the Good for / Not for lines. */
    void tooltipAndPicks();
    /** The P1-M's set-up step: a DAW preset such as Cubase, no Mackie Control preset. */
    void theP1mSetupStepIsRight();
};

#endif
