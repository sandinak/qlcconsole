/*
  Q Light Controller Plus - Unit test
  vcaudiotriggers_test.cpp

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

#include <QFrame>
#include <QMap>
#include <QMutex>
#include <QThread>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "audiobar.h"
#include "audiocapture.h"
#include "doc.h"
#include "vcaudiotriggers.h"
#include "virtualconsole.h"
#undef private
#undef protected

#include "vcaudiotriggers_test.h"

/** An audio input that hears nothing at all */
class Silent final : public AudioCapture
{
public:
    ~Silent() override { stop(); }
    void setVolume(qreal) override { }
    qint64 latency() const override { return 0; }
    static int askedFor(Doc *doc, int bands)
    {
        const QSharedPointer<AudioCapture> capture = doc->existingAudioInputCapture();
        if (capture.isNull())
            return 0;
        QMutexLocker locker(&capture->m_mutex);
        return capture->m_fftMagnitudeMap.contains(bands) ? capture->m_fftMagnitudeMap.value(bands).m_registerCounter : 0;
    }

protected:
    bool initialize() override { return true; }
    void uninitialize() override { }
    void suspend() override { }
    void resume() override { }
    bool readAudio(int) override { return false; }
};

static const int kBars = FREQ_SUBBANDS_DEFAULT_NUMBER;

void VCAudioTriggers_Test::init()
{
    m_doc = new Doc(this);
    new VirtualConsole(NULL, m_doc);
    m_doc->m_inputCapture = QSharedPointer<AudioCapture>(new Silent);
}

void VCAudioTriggers_Test::cleanup()
{
    delete VirtualConsole::instance();
    delete m_doc;
    m_doc = nullptr;
}

void VCAudioTriggers_Test::anIdleOneGoes()
{
    QWidget page;
    VCAudioTriggers *on = new VCAudioTriggers(&page, m_doc);
    VCAudioTriggers *idle = new VCAudioTriggers(&page, m_doc);
    m_doc->setMode(Doc::Operate);
    on->enableCapture(true);
    QCOMPARE(Silent::askedFor(m_doc, kBars), 1);

    delete idle;
    QCOMPARE(Silent::askedFor(m_doc, kBars), 1);
    QVERIFY(m_doc->audioInputCapture()->isRunning());

    // Its number of bars changed as it listens: those it had are let go of
    on->setSpectrumBarsNumber(5);
    on->m_spectrum->setBarsNumber(5);
    on->listen(true);
    QCOMPARE(Silent::askedFor(m_doc, kBars), 0);
    QCOMPARE(Silent::askedFor(m_doc, 5), 1);
    QVERIFY(m_doc->audioInputCapture()->isRunning());

    delete on;
    QCOMPARE(Silent::askedFor(m_doc, 5), 0);
    QVERIFY(!m_doc->audioInputCapture()->isRunning());
}

void VCAudioTriggers_Test::anotherInputChosen()
{
    QWidget page;
    VCAudioTriggers *on = new VCAudioTriggers(&page, m_doc);
    VCAudioTriggers *idle = new VCAudioTriggers(&page, m_doc);
    m_doc->setMode(Doc::Operate);
    on->enableCapture(true);
    const QWeakPointer<AudioCapture> last = m_doc->m_inputCapture;

    m_doc->restartAudioCapture();
    QVERIFY(last.isNull());
    QCOMPARE(Silent::askedFor(m_doc, kBars), 1);
    QVERIFY(on->m_inputCapture.toStrongRef() == m_doc->existingAudioInputCapture());
    QVERIFY(on->m_button->isChecked());
    QVERIFY(idle->m_inputCapture.isNull());

    /* No event loop here: with no device let near it, the real input says so
       in a message box. */
    on->enableCapture(false);
    QCOMPARE(Silent::askedFor(m_doc, kBars), 0);
}

void VCAudioTriggers_Test::onAPageNeverOpened()
{
    QWidget page;
    VCAudioTriggers *on = new VCAudioTriggers(&page, m_doc);
    m_doc->setMode(Doc::Operate);
    on->enableCapture(true);

    QVector<double> bands(kBars, 0.0);
    bands[3] = 2.0;
    bands[4] = 1.0;
    on->slotDisplaySpectrum(bands, 2.0, 0x7FFF);
    QCOMPARE(int(on->m_volumeBar->m_value), 255);
    QCOMPARE(int(on->m_spectrumBars.at(3)->m_value), 255);
    QCOMPARE(int(on->m_spectrumBars.at(4)->m_value), 127);
    QCOMPARE(int(on->m_spectrumBars.at(5)->m_value), 0);

    // Silence: no loudest band to measure by
    on->slotDisplaySpectrum(QVector<double>(kBars, 0.0), 0.0, 100);
    QCOMPARE(int(on->m_volumeBar->m_value), 0);
    QCOMPARE(int(on->m_spectrumBars.at(3)->m_value), 0);
    on->enableCapture(false);
}

void VCAudioTriggers_Test::switchedOffWithBandsOnTheirWay()
{
    QWidget page;
    VCAudioTriggers *on = new VCAudioTriggers(&page, m_doc);
    m_doc->setMode(Doc::Operate);
    on->enableCapture(true);
    on->slotDisplaySpectrum(QVector<double>(kBars, 1.0), 1.0, 0x7FFF);
    QCOMPARE(int(on->m_volumeBar->m_value), 255);

    // Another's, of another number: not for this one
    on->slotDisplaySpectrum(QVector<double>(4, 1.0), 1.0, 0);
    QCOMPARE(int(on->m_volumeBar->m_value), 255);

    on->enableCapture(false);
    on->m_volumeBar->m_value = 7;
    on->slotDisplaySpectrum(QVector<double>(kBars, 1.0), 1.0, 0x7FFF);
    QCOMPARE(int(on->m_volumeBar->m_value), 7);
}

QTEST_MAIN(VCAudioTriggers_Test)
