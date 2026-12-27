/*
  Q Light Controller Plus
  palettefade.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef PALETTEFADE_H
#define PALETTEFADE_H

#include <QtGlobal>

/** @addtogroup engine_functions Functions
 * @{
 */

/** One look's own timing in a scene (Scene::setPaletteFade()); on its own so
 *  the Show Tree's plans can hold one without the whole of scene.h. */
struct PaletteFade
{
    int fadeInMs = -1;
    int fadeOutMs = -1;
    /** How long the look waits before it starts to fade in, ms (the
     *  colour waits 2 s, then goes). Its fade out has no wait. */
    uint delayMs = 0;
    /** Its own curve (FadeShape::Shape); FadeShape::Inherit: the
     *  one of the cue that started the scene
     *  (Function::inheritedFadeShape()), else straight. */
    int shape = -1;
    bool isEmpty() const { return fadeInMs == -1 && fadeOutMs == -1 && delayMs == 0 && shape == -1; }
    bool operator==(const PaletteFade &o) const
    { return fadeInMs == o.fadeInMs && fadeOutMs == o.fadeOutMs && delayMs == o.delayMs && shape == o.shape; }
    bool operator!=(const PaletteFade &o) const { return !(*this == o); }
};

/** @} */

#endif
