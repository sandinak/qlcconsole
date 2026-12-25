/*
  Q Light Controller Plus - Unit test
  hitruns_test.h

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

#ifndef HITRUNS_TEST_H
#define HITRUNS_TEST_H

#include <QObject>
#include <QElapsedTimer>
#include <QMutex>
#include <atomic>
#include <memory>
#include <thread>

class Doc;
class QLCPalette;

/** A hit whose effect runs Once: fired twice from its key it plays twice,
 *  pulses in an override hit too, and hands the lights back to the cue. */
class HitRuns_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void aRunsOnceHitPlaysAtEveryPress_data();
    void aRunsOnceHitPlaysAtEveryPress();
    void aLoopingHitPlaysOneCycle_data();
    void aLoopingHitPlaysOneCycle();
    void aLaterOverrideHitCoversTheFirstOnesEffect();
    void aHitEndsByItself_data();
    void aHitEndsByItself();
    void subGoAndFlashPlayTheHitOut();
    void theHitPickedInTheTreeIsNotOnUntilFired();
    void stopAllHoldsReplayAndHitsBack();
    void replayInRehearsalFiresAHit();
    void aHitWithNoIntensityLeavesADarkLightDark_data();
    void aHitWithNoIntensityLeavesADarkLightDark();
    void aHeldHitGoesAtItsRelease_data();
    void aHeldHitGoesAtItsRelease();
    void aCueShownFromAnywhereArmsItsHits();
    void aLayerUnderAFlickerKeepsItsFader();
    void aStartOnlyKeyOnALookPlaysItsRunAgain();

private:
    struct Level { int red; int white; qint64 at; };     // at: ms
    /** Every frame sent since the last call. */
    QList<Level> frames();
    /** Red's highest and lowest over @p ms. */
    void redOver(int ms, int *low, int *high);
    void press();
    void letGo();
    /** The cue on stage: picked in Design, run in Operate. */
    void showCue(bool operate);
    quint32 addHit(const QString &name, quint32 colour, quint32 effect);

    Doc *m_doc = nullptr;
    quint32 m_group = 0, m_list = 0, m_cue = 0, m_hit = 0;
    QLCPalette *m_red = nullptr, *m_blue = nullptr, *m_breathe = nullptr;
    std::unique_ptr<std::thread> m_timer;
    std::atomic<bool> m_stop{false};
    QMutex m_framesMutex;
    QList<Level> m_frames;
};

#endif // HITRUNS_TEST_H
