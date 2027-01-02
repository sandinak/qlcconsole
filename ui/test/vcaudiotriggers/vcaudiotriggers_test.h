/*
  Q Light Controller Plus - Unit test
  vcaudiotriggers_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef VCAUDIOTRIGGERS_TEST_H
#define VCAUDIOTRIGGERS_TEST_H

#include <QObject>

class Doc;

/* Audio Triggers on the Virtual Console, over an audio input that hears
   nothing (no device is opened). */
class VCAudioTriggers_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Two of them, one switched on: the other deleted. */
    void anIdleOneGoes();
    /** Another audio input chosen while one listens. */
    void anotherInputChosen();
    /** Switched on, on a page nobody has opened yet: the bars have levels. */
    void onAPageNeverOpened();
    /** Bands on their way as it is switched off. */
    void switchedOffWithBandsOnTheirWay();

private:
    Doc *m_doc = nullptr;
};

#endif
