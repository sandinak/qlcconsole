/*
  Q Light Controller Plus - Test Unit
  dmxmapgroups_test.h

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

#ifndef DMXMAPGROUPS_TEST_H
#define DMXMAPGROUPS_TEST_H

#include <QObject>

class Doc;

class DmxMapGroups_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Connections ▸ DMX map: each fixture is one run of channels; a run
     *  that wraps onto the next row is a bracket open at the wrap; two
     *  fixtures on one address are an overlap; a free channel is in no run. */
    void runsAreComputedPerFixtureWithWrapAndOverlap();
    /** The name is written at the start of a run when the run is wide
     *  enough; a narrow one gets the id (or nothing), never a clipped name. */
    void theLabelShowsWhenItFits();
    /** The pointer on one channel lights the whole fixture's run (and only
     *  that one); leaving puts it back; a click selects it. */
    void hoveringOneChannelLightsTheWholeFixture();
    /** Shots of the grouped map at three sizes, dark and light theme. */
    void shots();

private:
    Doc *m_doc = nullptr;
};

#endif
