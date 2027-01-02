/*
  Q Light Controller Plus - Unit test
  audioinput_test.cpp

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

#include "../common/stdprelude.h"       // every std header, before the define

#include <QtTest>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QMap>
#include <QMutex>
#include <QSettings>
#include <QThread>

#define private public
#define protected public
#include "audiocapture.h"
#include "audiocapture_qt6.h"
#include "doc.h"
#include "rgbaudio.h"
#undef private
#undef protected

#include "audioinput_test.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "scene.h"
#include "timecodesource.h"

static const int kFrames = AUDIO_DEFAULT_BUFFER_SIZE;
static const double kTone = 1000.0;

/** An audio input that plays a tone, at its own rate and on its own channels */
class Device final : public AudioCapture
{
public:
    Device(unsigned int rate, unsigned int channels, bool there = true)
        : m_there(there), m_ownRate(rate), m_ownChannels(channels) { }
    ~Device() override { stop(); }

    void setVolume(qreal) override { }
    qint64 latency() const override { return 0; }

    std::atomic<bool> m_there;
    std::atomic<int> m_asked { 0 };     //!< samples asked for in one block

protected:
    bool initialize() override
    {
        if (!m_there)
            return false;
        setFormat(m_ownRate, m_ownChannels);
        return true;
    }
    void uninitialize() override { }
    void suspend() override { }
    void resume() override { }
    bool readAudio(int maxSize) override
    {
        m_asked = maxSize;
        for (int i = 0; i < maxSize; ++i)
            m_audioBuffer[i] = int16_t(20000.0 * std::sin(2.0 * M_PI * kTone * (m_at + i / int(m_ownChannels)) / m_ownRate));
        m_at += maxSize / int(m_ownChannels);
        QThread::msleep(2);
        return true;
    }

private:
    const unsigned int m_ownRate;
    const unsigned int m_ownChannels;
    qint64 m_at = 0;
};

static bool listens(const QWeakPointer<AudioCapture> &input, int bands)
{
    const QSharedPointer<AudioCapture> capture = input.toStrongRef();
    if (capture.isNull())
        return false;
    QMutexLocker locker(&capture->m_mutex);
    return capture->m_fftMagnitudeMap.contains(bands);
}

static bool readsTimecode(const QWeakPointer<AudioCapture> &input)
{
    const QSharedPointer<AudioCapture> capture = input.toStrongRef();
    if (capture.isNull())
        return false;
    QMutexLocker locker(&capture->m_mutex);
    return capture->m_ltcSink != nullptr;
}

void AudioInput_Test::initTestCase()
{
    QVERIFY(m_home.isValid());
    QCoreApplication::setOrganizationName("qlcconsole-test");
    QCoreApplication::setApplicationName("audioinput");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.path());
    const QString resources = QStringLiteral(QLC_TEST_RESOURCE_ROOT);
    EffectScriptCache::setSystemDirectoriesOverride(resources + "effectscripts", resources + "rgbscripts");
}

void AudioInput_Test::whatTheDeviceGives_data()
{
    QTest::addColumn<int>("rate");
    QTest::addColumn<int>("channels");
    QTest::newRow("as asked") << 44100 << 1;
    QTest::newRow("48 kHz only") << 48000 << 1;
    QTest::newRow("a stereo interface") << 48000 << 2;
    QTest::newRow("an eight channel interface") << 96000 << 8;
    QTest::newRow("a headset") << 16000 << 1;
}

void AudioInput_Test::whatTheDeviceGives()
{
    QFETCH(int, rate);
    QFETCH(int, channels);

    const int bars = FREQ_SUBBANDS_DEFAULT_NUMBER;
    Device device{ uint(rate), uint(channels) };
    int blocks = 0, loudest = -1;
    quint32 level = 0;
    QObject here;
    connect(&device, &AudioCapture::dataProcessed, &here,
            [&](const QVector<double> &bands, double, quint32 power) {
        QCOMPARE(int(bands.size()), bars);
        loudest = int(std::max_element(bands.begin(), bands.end()) - bands.begin());
        level = power;
        blocks++;
    });
    device.registerBandsNumber(bars);
    QTRY_VERIFY(blocks > 10);
    device.unregisterBandsNumber(bars);

    // Every channel's samples, into a buffer that holds as many
    QCOMPARE(int(device.m_asked), kFrames * channels);
    QCOMPARE(device.sampleRate(), uint(rate));
    // A block of time, however many channels it has
    QCOMPARE(int(device.blockFrames()), kFrames);
    QVERIFY(level > 0);
    // The tone is where it is, whatever the rate
    const double top = qMin(double(SPECTRUM_MAX_FREQUENCY), rate / 2.0);
    const double low = qMax(1.0, double(SPECTRUM_MIN_FREQUENCY));
    const int band = int(bars * std::log(kTone / low) / std::log(top / low));
    QVERIFY2(qAbs(loudest - band) <= 1, qPrintable(QString("%1, not %2").arg(loudest).arg(band)));
}

void AudioInput_Test::samplesOfEveryKind()
{
    const int16_t want[] = { 0, 16384, -16384, 32512, -32768 };
    const int n = 5;
    int16_t got[n];

    QVERIFY(AudioCaptureQt6::toInt16(reinterpret_cast<const char *>(want), QAudioFormat::Int16, n, got));
    for (int i = 0; i < n; ++i)
        QCOMPARE(got[i], want[i]);

    const uchar bytes[] = { 128, 192, 64, 255, 0 };
    QVERIFY(AudioCaptureQt6::toInt16(reinterpret_cast<const char *>(bytes), QAudioFormat::UInt8, n, got));
    for (int i = 0; i < n; ++i)
        QCOMPARE(got[i], want[i]);

    const qint32 longs[] = { 0, 16384 * 65536, -16384 * 65536, 32512 * 65536, std::numeric_limits<qint32>::min() };
    QVERIFY(AudioCaptureQt6::toInt16(reinterpret_cast<const char *>(longs), QAudioFormat::Int32, n, got));
    for (int i = 0; i < n; ++i)
        QCOMPARE(got[i], want[i]);

    // Too loud is as loud as can be; not a number is silence
    const float floats[] = { 0.5f, -1.0f, 7.0f, -7.0f, std::numeric_limits<float>::quiet_NaN() };
    const int16_t loud[] = { 16383, -32767, 32767, -32767, 0 };
    QVERIFY(AudioCaptureQt6::toInt16(reinterpret_cast<const char *>(floats), QAudioFormat::Float, n, got));
    for (int i = 0; i < n; ++i)
        QCOMPARE(got[i], loud[i]);

    QVERIFY(!AudioCaptureQt6::toInt16(reinterpret_cast<const char *>(floats), QAudioFormat::Unknown, n, got));
    // No device: no format either, and nothing is opened for it
    QVERIFY(!AudioCaptureQt6::formatFor(QAudioDevice(), 44100, 1).isValid());
}

void AudioInput_Test::settingsThatAreNone()
{
    for (const QVariant &none : { QVariant(0), QVariant(-1), QVariant("none") })
    {
        QSettings settings;
        settings.setValue(SETTINGS_AUDIO_INPUT_SRATE, none);
        settings.setValue(SETTINGS_AUDIO_INPUT_CHANNELS, none);
        Device device(44100, 1);
        QCOMPARE(int(device.sampleRate()), AUDIO_DEFAULT_SAMPLE_RATE);
        settings.remove(SETTINGS_AUDIO_INPUT_SRATE);
        settings.remove(SETTINGS_AUDIO_INPUT_CHANNELS);
    }
}

void AudioInput_Test::bandsOutliveWhoAskedForThem()
{
    Device device(44100, 1);
    QList<QVector<double>> got;
    QList<double> loudest;
    QObject here;
    connect(&device, &AudioCapture::dataProcessed, &here,
            [&](const QVector<double> &bands, double max, quint32) { got << bands; loudest << max; });
    device.registerBandsNumber(8);
    QTRY_VERIFY(!got.isEmpty());
    got.clear();
    loudest.clear();
    QThread::msleep(50);                    // some more on their way here
    device.unregisterBandsNumber(8);        // the capture's own are gone
    QCoreApplication::processEvents();
    QVERIFY(!got.isEmpty());
    for (int i = 0; i < got.size(); ++i)
    {
        QCOMPARE(int(got.at(i).size()), 8);
        QCOMPARE(*std::max_element(got.at(i).begin(), got.at(i).end()), loudest.at(i));
    }
}

void AudioInput_Test::theDeviceComesLater()
{
    Device device(44100, 1, false);
    int four = 0;
    QObject here;
    connect(&device, &AudioCapture::dataProcessed, &here,
            [&](const QVector<double> &bands, double, quint32) { four += bands.size() == 4; });
    device.registerBandsNumber(4);          // the beat
    QTRY_VERIFY(!device.isRunning());
    device.m_there = true;
    device.registerBandsNumber(16);         // audio triggers, later
    QTRY_VERIFY(four > 0);
    device.unregisterBandsNumber(16);
    QVERIFY(device.isRunning());
    device.unregisterBandsNumber(4);
    QVERIFY(!device.isRunning());
}

void AudioInput_Test::anotherInputChosen()
{
    Doc doc(this);
    doc.m_inputCapture = QSharedPointer<AudioCapture>(new Device(44100, 1));
    QWeakPointer<AudioCapture> input = doc.m_inputCapture;

    doc.timecodeSource()->setSourceUniverse(TimecodeSource::LtcUniverse);
    doc.inputOutputMap()->setBeatGeneratorType(InputOutputMap::Audio);

    Fixture *light = new Fixture(&doc);
    light->setChannels(1);
    QVERIFY(doc.addFixture(light));
    QLCPalette *effect = new QLCPalette(QLCPalette::Effect, &doc);
    effect->setScriptPath(QStringLiteral(QLC_TEST_RESOURCE_ROOT "effectscripts/audio-vu.js"));
    QVERIFY(doc.addPalette(effect));
    Scene *scene = new Scene(&doc);
    scene->addFixture(light->id());
    scene->addPalette(effect->id());
    QVERIFY(doc.addFunction(scene));
    doc.masterTimer()->start();
    scene->start(doc.masterTimer(), FunctionParent::master());
    QTRY_VERIFY(listens(input, 16));
    QVERIFY(listens(input, 4));
    QVERIFY(readsTimecode(input));

    // Settings: another input, twice over
    for (int i = 0; i < 2; ++i)
    {
        doc.restartAudioCapture();
        QVERIFY(input.isNull());                            // the last one closed
        input = doc.m_inputCapture;
        QVERIFY(listens(input, 16));            // the effect
        QVERIFY(listens(input, 4));             // the beat
        QCOMPARE(doc.inputOutputMap()->beatGeneratorType(), InputOutputMap::Audio);
        QVERIFY(readsTimecode(input));
    }

    // The effect lets go of the one it listens to, and nothing else does
    scene->stop(FunctionParent::master());
    QTRY_VERIFY(!listens(input, 16));
    QVERIFY(listens(input, 4));
    QVERIFY(readsTimecode(input));

    // Another show: nothing of this one's listens on
    doc.masterTimer()->stop();
    doc.clearContents();
    QVERIFY(doc.existingAudioInputCapture().isNull());
}

void AudioInput_Test::theGroupChangesUnderTheSpectrum()
{
    Doc doc(this);
    doc.m_inputCapture = QSharedPointer<AudioCapture>(new Device(44100, 1));
    const QWeakPointer<AudioCapture> input = doc.m_inputCapture;

    RGBAudio spectrum(&doc);
    RGBMap map;
    const uint white = 0xFFFFFFFF;
    const auto lit = [&](int width, int height) {
        // The first asks for its bands; then they come
        const int bands = qMin(width, FREQ_SUBBANDS_MAX_NUMBER);
        spectrum.rgbMap(QSize(width, height), white, 0, map);
        if (!listens(input, bands))
            return -1;
        QCoreApplication::processEvents();
        spectrum.slotAudioBarsChanged(QVector<double>(bands, 1.0), 1.0, 0x7FFF);
        spectrum.rgbMap(QSize(width, height), white, 0, map);
        if (map.size() != height)
            return -1;
        int count = 0;
        for (const QVector<uint> &row : map)
        {
            if (row.size() != width)
                return -1;
            count += int(row.size() - row.count(0));
        }
        return count;
    };
    spectrum.setColors(QVector<QColor>() << QColor(Qt::white) << QColor(Qt::red));
    QCOMPARE(lit(8, 4), 32);
    // Lights taken out of the group, as it plays: narrower, lower
    QCOMPARE(lit(3, 2), 6);
    QVERIFY(!listens(input, 8));
    // and put in again
    QCOMPARE(lit(8, 9), 72);
    // Bands on their way from before it changed
    spectrum.slotAudioBarsChanged(QVector<double>(3, 1.0), 1.0, 0x7FFF);
    QCOMPARE(int(spectrum.m_spectrumValues.size()), 8);
    // Wider than there are bands
    QCOMPARE(lit(50, 2), 100);
    // No lights at all
    spectrum.rgbMap(QSize(0, 0), white, 0, map);
    QVERIFY(map.isEmpty());

    spectrum.postRun();
    QVERIFY(!listens(input, FREQ_SUBBANDS_MAX_NUMBER));
}

QTEST_MAIN(AudioInput_Test)
