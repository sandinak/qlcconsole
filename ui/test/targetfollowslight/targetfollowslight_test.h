/*
  Q Light Controller Plus - Test Unit
  targetfollowslight_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TARGETFOLLOWSLIGHT_TEST_H
#define TARGETFOLLOWSLIGHT_TEST_H

#include <QObject>

/* A target that follows a floor light (Edit Target, Follows = "Light —"),
 * as the Lighting Studio draws it (docs/design/FLOOR_FOLLOW.md). The engine
 * side is engine/test/floorfollow. */
class TargetFollowsLight_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Bench NF1: Target Here on a riser, Subject "Bound to a structure",
     *  Follows the riser, then Follows an uplight on it: the target is drawn
     *  on the light, and goes with it when the light is moved on the plot. */
    void targetHereOnARiserThenFollowsALight();
    /** Target Here on a riser, Subject None: Follows the riser puts it on
     *  the riser's middle, then Follows the light puts it on the light. */
    void aMarkFollowsTheRiserThenALight();
    /** The same, Subject None, with the light on the riser's front face
     *  (a step bar): on the riser, then on the light. */
    void aTargetOnARiserFollowsALightOnItsFace();
    /** Add Target Position, Subject None, Follows the light: the same. */
    void aNewMarkFollowsALight();
};

#endif
