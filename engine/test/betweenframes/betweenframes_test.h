/*
  Q Light Controller Plus - Unit test
  betweenframes_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef BETWEENFRAMES_TEST_H
#define BETWEENFRAMES_TEST_H

#include <QObject>

/* The output is worked out on a thread of its own, from the show as it
   stands, while the show is edited: what a frame may be reading changes
   between two frames, never under one (engine/src/betweenframes.h). */
class BetweenFrames_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Each kind of live edit, made while a frame is being worked out: it
     *  waits for that frame. */
    void anEditWaitsForTheFrame_data();
    void anEditWaitsForTheFrame();

    /** An edit inside a claim of the universes, and one inside another. */
    void editsNest();

    /** A fader moves a function's intensity while a running cue takes and
     *  gives back its hold on it. */
    void aFaderWhileACueTakesHold();
};

#endif
