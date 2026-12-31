/*
  Q Light Controller Plus - Unit test
  bounce_test.h

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef BOUNCE_TEST_H
#define BOUNCE_TEST_H

#include <QObject>

class Doc;

class Bounce_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* The way round (BounceRoute). */
    void whichLightsPassItOn();
    void eachLightShinesOnTheNext();
    void aDrapeInBetweenStopsIt();
    void neverOnTheAudience();
    void aPlaceThatStaysDarkStaysDark();
    void aLightLeftOutSaysWhy();
    void twoArmsPassNothingToEachOther();
    void theSameWayEveryTime();
    void everyHeadHasTimeToTurn();
    void aCurtainThatOpensLeavesTheWayAlone();

    /* The effect (bounce.js). */
    void aBounceABeat();
    void oneBeamFromLightToLight();
    void darkUntilItsBeamIsThere();
    void neverBrighterThanTheLayer();
    void heldBeamsAreAPath();
    void aColorABounce();
    void theLastBounceLandsOnTheAim();
    void withNoWayRoundTheLayerPlaysAsItIs();

    /* In the runner, and in Blind. */
    void aCueFadeShowsNoBeamOnItsWay();
    void theEffectSizeFaderLeavesTheAimAlone();
    void nothingIsWorkedOutWithoutABounce();
    void blindShowsOneBeamToo();

private:
    Doc *m_doc = nullptr;
};

#endif
