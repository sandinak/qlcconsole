/*
  Q Light Controller Plus
  pixelboxes_test.h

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

#ifndef PIXELBOXES_TEST_H
#define PIXELBOXES_TEST_H

#include <QObject>
#include <QList>

class EffectInstance;
class Doc;
class Fixture;
class QLCPalette;

/* The course rig's pixel boxes and beams, played from the Show Tree
   (docs/course/COURSE_PLAN.md §8 #15, #17, #20): the classroom show's
   XL-450 truss boxes (45 RGB pixels and 30 white ones, no dimmer) and its
   two-arm beams. Offscreen; the universes are read, never sent. */
class PixelBoxes_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Scoped hits (sch): a Once breathe in a hit under a cue, fired,
     *  let go, the cue left and come back to, fired again: it breathes
     *  every time. */
    void aOnceBreatheInACuesHitBreathesEachFire();
    void whitePixelsLightFromALook_data();
    void whitePixelsLightFromALook();
    void dimmerEffectsMoveThePixelBoxes_data();
    void dimmerEffectsMoveThePixelBoxes();
    void oneEffectOverSeveralLayersMovesThePixelBoxes();
    void aCueWideEffectMovesThePixelBoxes();
    void aColourChaseRunsAtItsSpeedOverPixelBoxes();
    void beamsAimedAtALineTiltUp();

    // A Breathe on the step tops at 20% (the user's report, build 2593)
    void aBreatheStartsAtItsFloor();
    void aBreatheOnceEndsOnItsFloor_data();
    void aBreatheOnceEndsOnItsFloor();
    void aBreatheSetToOncePlaysItAgain();
    void aOnceBreatheInEachOfThreeCopiedCues();
    void aOnceBreatheInAHitFiredAgain();
    void aOnceBreatheTrackedThroughStaysDone();
    /** His show (2026-12-03), opened and played with no edit first: the
     *  same, though nothing baked since the open (a GO onto each tracking
     *  cue started the breath over). */
    void aOnceBreatheTrackedThroughStaysDoneInAShowJustOpened();
    /** His show's second run (2026-12-03): a Persist look's Once breathe,
     *  done and parked at a Stop, breathes again at the next run's GO onto
     *  the cue that sets it (it held its floor). */
    void aPersistentOnceBreathesAgainOnTheNextRun();
    /** The other way (review of a5ea76792): a done Once breathe tracked
     *  into a cue that changes the layer's colour -- another scene, so its
     *  engine is let go (a Persist one parked) and taken up again --
     *  stays done: a cue that only tracks it starts nothing. A Once that
     *  does not Persist is made afresh and breathes again: pinned as an
     *  expected failure (known, older than this). */
    void aOnceBreatheTrackedIntoANewColourStaysDone_data();
    void aOnceBreatheTrackedIntoANewColourStaysDone();

private:
    quint32 group(const QString &name) const;
    Fixture *fixture(const QString &name) const;
    quint32 palette(const QString &name) const;
    quint32 effect(const QString &script, const QString &name);
    /** A production of one cue: returns the cue. */
    quint32 oneCue();
    void go();
    void run(int ms);
    /** The tree saved and read back over the same functions, as File ▸
     *  Open leaves it: nothing baked since. */
    bool reopenTree();
    QByteArray sends(const QString &fixture, int from, int n) const;
    /** One frame by hand (the master timer stopped): its tick, then
     *  every universe's frame, as the timer and universe threads run it. */
    void frame();
    /** The effect played at @p ms of its time -- its clock pinned there,
     *  the runner's tick -- and that frame: what the universes then hold. */
    void frameAt(EffectInstance *inst, qint64 ms);
    /** A Breathe (dimmer-phaser at its preset) on the step tops in White at
     *  20%: the cue's one layer. */
    bool breatheOnTheStepTops(double rate, int runs);

    Doc *m_doc = nullptr;
    quint32 m_cue = 0;      //!< oneCue()'s
};

#endif
