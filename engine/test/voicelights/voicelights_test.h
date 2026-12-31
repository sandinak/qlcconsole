/*
  Q Light Controller Plus - Unit test
  voicelights_test.h

  Voices (docs/design/VOICES.md): whoever is singing is lit. Who sings and
  which light goes to whom, with made-up singers (VoiceLights), and the effect
  on a rig with the mics' levels coming in as a mixer sends them.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef VOICELIGHTS_TEST_H
#define VOICELIGHTS_TEST_H

#include <QObject>

class EffectInstance;
class Doc;

class VoiceLights_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* Who sings, and where the lights go (VoiceLights). */
    void aSingerIsLitAndGoesOut();
    void aBreathIsNotTheEnd();
    void aLevelOnTheLineDoesNotFlicker();
    void aNeighboursMicIsNotASinger();
    void louderIsBrighter();
    void noNewsIsNotSilence();
    void enoughVoicesAreEveryone();
    void aLightGoesThereDark();
    void aLightStaysWithItsSinger();
    void everySingerGetsOneBeforeAnyGetsTwo();
    void theNearestThatCanReach();
    void aLightThatLosesSightIsReplaced();
    void moreSingersThanLights();
    void settingsAreHeldToWhatMakesSense();
    void anHourOfAChoirHoldsItsRules();

    /* The effect (voices.js), from the mixer's numbers to the output. */
    void theParOverTheSingerComesUp();
    void aMoverGoesToTheSinger();
    void withoutAMixerTheLayerPlaysAsItIs();
    void withNobodyMicdTheLayerPlaysAsItIs();
    void anAimAtSomebodyIsOnlyForThem();
    void neverBrighterThanTheLayer();
    void itFollowsWhoWalks();
    void itComesInAndGoesWithItsCue();
    void theNextCueTakesTheMoverBack();
    void neverAHazard();
    void theNumbersAreTheObjects();
    void aScriptAsksForLiveInputs();

private:
    static void answerInNumbers(EffectInstance &inst, bool on);
    Doc *m_doc = nullptr;
};

#endif
