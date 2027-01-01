#include <QtTest>

#define protected public
#define private public
#include "audiotriggerwidget.h"
#undef private
#undef protected

#include "audiotriggerwidget_test.h"

void AudioTriggerWidget_Test::basics()
{
    AudioTriggerWidget w;
    w.setBarsNumber(2);
    w.setMaxFrequency(1000);
    QCOMPARE(w.m_barsNumber, 2);
    QCOMPARE(w.m_maxFrequency, 1000);
    QCOMPARE(int(w.m_spectrumBands.size()), 2);
}

void AudioTriggerWidget_Test::display()
{
    AudioTriggerWidget w;
    w.setBarsNumber(2);
    // Never shown, never drawn: the levels are what was heard all the same
    w.displaySpectrum({ 1.0, 2.0 }, 2.0, 0x7FFF);
    QCOMPARE(uchar(w.getUcharVolume()), uchar(255));
    QCOMPARE(uchar(w.getUcharBand(0)), uchar(127));
    QCOMPARE(uchar(w.getUcharBand(1)), uchar(255));
    QCOMPARE(uchar(w.getUcharBand(2)), uchar(0));
    // Silence after a sound: the volume falls slowly, no band is the loudest
    w.displaySpectrum({ 0.0, 0.0 }, 0.0, 0x3FFF);
    QCOMPARE(uchar(w.getUcharVolume()), uchar(127));
    QCOMPARE(uchar(w.getUcharBand(1)), uchar(0));
    // Another number of bands: not this one's
    w.displaySpectrum({ 1.0, 1.0, 1.0 }, 1.0, 0x7FFF);
    QCOMPARE(uchar(w.getUcharVolume()), uchar(127));
    w.resize(200, 120);
    QVERIFY(!w.grab().isNull());
}

QTEST_MAIN(AudioTriggerWidget_Test)
