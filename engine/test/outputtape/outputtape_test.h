/*
  Q Light Controller Plus - Unit test
  outputtape_test.h

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef OUTPUTTAPE_TEST_H
#define OUTPUTTAPE_TEST_H

#include <QObject>
#include <memory>

class Doc;
class SteppedShow;
class Player;

class OutputTape_Test final : public QObject
{
    Q_OBJECT

public:
    OutputTape_Test();
    ~OutputTape_Test() override;

private slots:
    void init();
    void cleanup();

    /* The tape itself (OutputTape). */
    void aFrameIsKeptOnceAndTheOldGo();
    void onlyLightIsOnTheTape();
    void nothingIsRecordedWithoutOne();

    /* The four effects, on stage. */
    void rewindPlaysItBackwardsThenLetsGo();
    void rewindIsAsLongAsItSays();
    void aCueThatRewindsDoesNotRewindItself();
    void freezeHoldsWhileTheShowGoesOn();
    void freezeRidesBackAndForth();
    void aFollowSpotStaysWithItsPerson();
    void stutterRepeatsTheLastMoment();
    void aFlashComesAgainDimmerToTheDark();
    void anEchoHasNothingFromBeforeTheTape();
    void anEchoKeepsItsColorAndNeverDimsTheLight();
    void anEchoLeavesTheAimAlone();
    void aBarEchoesCellByCell();

    /* What it must never do. */
    void hazardsAndMachinesStayLive();
    void aMachineOnALightsAddressIsNoLight();
    void stopAllAndOperateClearIt();
    void aPatchChangeClearsIt();
    void aSecondPressHasTheShowNotTheFreeze();
    void aHeadGoesBackToWhereItWasLeft();
    void aShutterNothingSetsStaysOpen();
    void theMastersAndTheDeskAreOverIt();
    void otherEffectsDoNotScaleIt();
    void anOverrideHitGoesOverIt();
    void aFadeOutMovesAHeadSmoothly();
    void blindHasNoTape();

private:
    Doc *m_doc = nullptr;
    std::unique_ptr<Player> m_player;
    std::unique_ptr<SteppedShow> m_show;
};

#endif
