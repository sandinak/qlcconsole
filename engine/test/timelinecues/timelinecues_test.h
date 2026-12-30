/*
  Q Light Controller Plus - Test Unit
  timelinecues_test.h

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

#ifndef TIMELINECUES_TEST_H
#define TIMELINECUES_TEST_H

#include <QObject>
#include <QList>
#include <QString>

class Doc;
class Show;

/* The hand-off between hand cues and the Show timeline (TimelineCues): a
   cue list that follows the timeline's playhead, and cues that play, stop
   and jump it. The MasterTimer is ticked by hand (20 ms a tick), so a
   show of a few seconds plays in a few hundred ticks, the same each run. */
class TimelineCues_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aListFollowsTheTimelinesPlayhead();
    void aPlayingShowIsTheListsTimecode();
    /** Stop on the list: the timeline plays on and its cues wait for a GO
     *  by hand, or the timeline played again. */
    void aStoppedListWaitsWhileTheTimelinePlays();
    void cueActionsPlayStopAndJump();
    void aPlayCueHonoursItsPlace();
    void aBadPlaceIsSaidNotPlayed();
    void theDanceHysteriaRunEndToEnd();
    void handOffTextFollowsTheTimeline();
    void eachActionIsOneUndoStep();
    void commandLineWords();
    void saveAndLoad();
    void anOlderBuildIgnoresTheNewAttributes();
    void placesAndTimes();

private:
    Show *makeShow(const QString &name, quint32 durationMs);
    quint32 makeList(int cues, const QList<int> &timesMs, bool timeline = true, bool follow = true);
    void tick(int n = 1);
    /** Ticks until @a done (at most @a limit ticks); false if it never was. */
    template <typename F> bool tickUntil(F done, int limit = 400);
    void go();
    int timecodeCalls() const;

    Doc *m_doc = nullptr;
    quint32 m_list = 0xFFFFFFFF;
    struct Call { QString cue; quint32 chaser; int route; int command; };
    QList<Call> m_calls;
    QList<quint32> m_cues;
};

#endif
