/*
  Q Light Controller Plus
  showplayback_test.h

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

#ifndef SHOWPLAYBACK_TEST_H
#define SHOWPLAYBACK_TEST_H

#include <QObject>
#include <QList>
#include <memory>

#include "../common/steppedshow.h"

class Chaser;
class Doc;

/* A real show played from the top, GO by GO, its output sampled tick by
   tick: what is meant to stand still stands still, and an effect a cue
   starts tracks on through the cues after it without starting over. */
class ShowPlayback_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** His show (QLC_PLAYBACK_SHOW; skipped without it): the setup cue's
     *  USTs stand still, AT-Washes' breathe from 0.0.3 runs on through
     *  0.0.4-0.0.7 without starting over, and a second run (Stop, GO from
     *  the top) breathes as the first did. */
    void hisShowPlaysAsItReads();
    /** A layer's dimmer effect scales each light from its own level
     *  (a child's, an RGB bar's child Dimmer); from full with none. */
    void aLayersDimmerEffectScalesFromEachLightsOwnLevel();
    void aLayersDimmerEffectScalesFromEachLightsOwnLevelInAReopenedShow();
    /** ...and so does what is taken out of the Show Tree: a detached cue
     *  list or layer, a cloned cue; at once and in the show opened again. */
    void aLayersDimmerEffectScalesFromEachLightsOwnLevelOutOfTheTree_data();
    void aLayersDimmerEffectScalesFromEachLightsOwnLevelOutOfTheTree();
    /** A child with only a Colour keeps its parent's Dimmer under the
     *  parent's colour effect. */
    void aChildsColourAloneKeepsItsParentsDimmerUnderAnEffect();
    /** Replay in Design: the look before, then the cue with its fades and
     *  effects; one layer, a carried-in one, a hit; and what ends it. */
    void replayPlaysTheCueAgainFromTheEndOfTheOneBefore();
    void replayPlaysOneLayerWithTheRestUp();
    void aReplayedHitStaysOverItsCue();
    void replayStartsAnEffectOver();
    void aChangeReplaysOnceItStops();
    /** A look's own wait and the cue's curve, which the preview leaves out. */
    void replayPlaysALooksWaitAndTheCuesCurve();
    void replayComesFromTheLastSubCueAndPastASkippedOne();
    void replayEndsWhenSomethingElseTakesThePreview();
    void replaySaysWhenThereIsNothingToReplay();
    /** GO from a cue's sub-cue, settled or still fading in, fades into the
     *  next main cue as one main cue does into the next. */
    void goOutOfASubCueFadesAsBetweenCues_data();
    void goOutOfASubCueFadesAsBetweenCues();

private:
    bool loadShow(const QString &path);
    void stopAll();
    void tick(int n = 1);
    QByteArray frame();
    void go(Chaser *c);
    void stop(Chaser *c);
    /** @a function played alone for a second or so: the output then. */
    QByteArray played(quint32 function);
    /** The show saved to @a path and opened again. */
    bool reopen(const QString &path);

private:
    Doc *m_doc = nullptr;
    std::unique_ptr<SteppedShow> m_show;
};

#endif
