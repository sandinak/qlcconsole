/*
  Q Light Controller Plus
  hazardviz_test.h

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

#ifndef HAZARDVIZ_TEST_H
#define HAZARDVIZ_TEST_H

#include <QObject>

class Doc;
class Chaser;

/* Hazards on the rig views (HazardViz): the state colours follow the
   OutputRuleKeeper and the next cue (idle / next cue fires it = yellow /
   firing = red); the Rig Overview's Fixture Names option; a burst's effect is
   drawn only while its output is live. A synthetic show: a wash, a CO2 jet
   (Hazard - Burst) and a hazer (Hazard - Running) on a deck, five cues. */
class HazardViz_Test : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void statesFollowTheKeeperAndTheNextCue();
    void aHoldDownBeforeTheCallIsNotYellow();
    void aRunningHazardIsYellowOnlyWhileArmed();
    void oneArmOfTwoIsNotYellow();
    void theViewDrawsTheColoursAndTheBurstOnlyWhileLive();
    void oneColourAWord();
    void fixtureNamesToggle();
    void nothingIsPolledWhileHidden();
    void thePlotAlsoKnowsTheStates();
    /** Design: the cue's hazard drawn SAFE on the plot and the rig view, in
     *  a still picture, with nothing going out; armed or not. */
    void designDrawsTheCueMarkedSafe();
    /** Rehearsal: a hazard nobody cleared is outlined, HELD. */
    void rehearsalOutlinesWhatWasHeld();
    /** An empty spotter list is tagged NO SPOTTER, in Design and out. */
    /** Dry, held through its cue: drawn as it would look, tagged, and off;
     *  the plot and the rig view alike, in Rehearsal and in Operate */
    void aDryRunIsDrawn();
    void nobodyOnItsListIsSaid();
    void theTagKeepsItsSizeAndItsWord();
    void shots();

private:
    void go();
    void tick(int n);
    quint32 id(const char *name) const;
    /** Pixels of @p colour on a ring of @p radius about @p c in @p img. */
    int ringHits(const QImage &img, const QPointF &c, qreal radius, const QColor &colour) const;

    Doc *m_doc = nullptr;
    Chaser *m_chaser = nullptr;
};

#endif
