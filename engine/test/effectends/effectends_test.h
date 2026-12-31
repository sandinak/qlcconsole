/*
  Q Light Controller Plus - Unit test
  effectends_test.h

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

#ifndef EFFECTENDS_TEST_H
#define EFFECTENDS_TEST_H

#include <QMutex>
#include <QObject>
#include <memory>

#include "../common/steppedshow.h"

class Doc;
class QLCPalette;

/** How what a cue plays ends: a GO past it, its time over, Stop, Fade and
 *  stop, STOP ALL. One effect plays in several layers of a cue with one
 *  engine, a cue's own Out time would otherwise fade it, and a layer can
 *  have a fade of its own. */
class EffectEnds_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Production A on its last cue, B's first GO: A lets go and its light
     *  goes out; not while A has a cue or a sub-cue to go to, nor for a GO of
     *  a production under way. */
    void aFinishedProductionLetsGo_data();
    void aFinishedProductionLetsGo();

    /** STOP ALL over a cue whose effect plays on @c layers layers, the cue's
     *  Out 5 s: nothing plays on, both lights at 0 at once, and they stay. */
    void stopAllCutsAnEffectOnEveryLayer_data();
    void stopAllCutsAnEffectOnEveryLayer();

    /** A Dimmer look with a fade of its own, on lights with no dimmer
     *  channel, in a cue with no fade out: dark once it is let go of. */
    void aLayersOwnFadeNeverLeavesItLit_data();
    void aLayersOwnFadeNeverLeavesItLit();

    /** The last cue that plays has an auto-follow time: with nothing to
     *  follow it, it stays up, and a GO goes to a cue that turns up. */
    void theLastCueStaysUpWithAnAutoFollow_data();
    void theLastCueStaysUpWithAnAutoFollow();

    /** Back to a cue that only tracks an effect set to run once: it is
     *  over there, on its last frame or let go of. Never played again. */
    void backNeverPlaysAFinishedEffectAgain_data();
    void backNeverPlaysAFinishedEffectAgain();

    /** Fade and stop, over a light an effect holds low: from where it is to
     *  out, never up, in the time asked for whatever the cue's Out. */
    void fadeAndStopFadesWhatAnEffectHolds_data();
    void fadeAndStopFadesWhatAnEffectHolds();
    /** A GO while it fades plays the next cue, its effect too; STOP ALL
     *  while it fades cuts it. */
    void aFadeAndStopIsTakenOverOrCut_data();
    void aFadeAndStopIsTakenOverOrCut();

private:
    /** The two pars' dimmers (channel 1 of each), and the strip's red. */
    struct Level { int a; int b; int strip; };
    /** Every frame sent since the last call. */
    QList<Level> frames();
    /** GO, and the cue it lands on. */
    quint32 go();
    /** The list's @p command, by the way in that holds a GO with nowhere to go. */
    quint32 run(int command);
    /** A breathing effect: @p runs 0 loops, 1 runs once. */
    QLCPalette *breathe(int runs, double low, double high, double rate);
    /** A layer of cue @p cue on @p par (0 or 1; -1 both) with @p look. */
    quint32 layer(quint32 cue, int par, const QLCPalette *look);

    Doc *m_doc = nullptr;
    quint32 m_groups[2] = { 0, 0 };
    quint32 m_both = 0, m_strips = 0, m_list = 0;
    QLCPalette *m_full = nullptr;
    std::unique_ptr<SteppedShow> m_show;
    /** The last frame that went out (the tick's thread only). */
    QByteArray m_sent;
    QMutex m_framesMutex;
    QList<Level> m_frames;
};

#endif // EFFECTENDS_TEST_H
