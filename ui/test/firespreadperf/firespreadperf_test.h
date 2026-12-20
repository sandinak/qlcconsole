/*
  Q Light Controller Plus
  firespreadperf_test.h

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

#ifndef FIRESPREADPERF_TEST_H
#define FIRESPREADPERF_TEST_H

#include <QObject>
#include <QHash>
#include <QByteArray>
#include <QSet>

class App;
class Doc;
class EffectInstance;

/* Fire Spread over a whole real rig (the stage show rigroomlight_test
 * draws: step rows, the wall washers on the step tops, the pixel bars),
 * as the Rig Overview draws it: what a tick of the effect costs, what
 * delivering its values costs, and what a frame of the 45° view costs
 * while the fire's front is spreading and once everything burns. */
class FireSpreadPerf_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** ms per tick of the effect and per frame of the view, reported */
    void costsWhileTheFireSpreads();

    /** A head the front has not reached costs next to nothing to read */
    void anUnreachedHeadCostsNothingToRead();

    /** Burning over the whole rig, a tick of the effect fits the engine's
     *  50 Hz tick with room to spare, and writes each channel once at most
     *  (thread CPU time, the least of up to four runs) */
    void theBurningRigFitsTheEngineTick();

    /** The same burning frame on the engine's side: the runner's publish
     *  (GUI thread) and its writeDMX() -- composed, turned into fade
     *  channels, handed to the faders -- on the MasterTimer thread, every
     *  tick of it (thread CPU time, the least of up to four runs) */
    void theBurningRigReachesTheFadersInTime();
    void numberAnswersWriteWhatObjectsDid_data();
    void numberAnswersWriteWhatObjectsDid();

    /** Burning, every head and every pixel flickers on its own: no bands
     *  or diagonal stripes across a bar or the rig (the Rig Overview and a
     *  dump of each head's values to QLC_SHOT_DIR) */
    void theBurningRigFlickersHeadByHead();

    /** Firelight and Candle Flicker over the same rig: each head its own
     *  flame, no waves or stripes along the heads' order */
    /** Lightning Spread on the same rig, under a violet look: lit as the
     *  burst goes out, dark at rest; the Rig Overview pictured as it goes
     *  (QLC_SHOT_DIR): One Burst and Static Generator. */
    void lightningOnTheRig();
    void flameEffectsFlickerHeadByHead_data();
    void flameEffectsFlickerHeadByHead();

private:
    /** Runs the effect at @a ms and puts what it writes on the fixtures;
     *  returns the fixtures whose values changed */
    int tickTo(qint64 ms, double *tickMs = nullptr, double *applyMs = nullptr);

    App *m_app = nullptr;
    EffectInstance *m_fire = nullptr;
    QHash<int, QByteArray> m_universes;
    QSet<quint32> m_uplights;
    QList<quint32> m_lookFixtures;
    bool m_uplightsDark = false;
};

#endif
