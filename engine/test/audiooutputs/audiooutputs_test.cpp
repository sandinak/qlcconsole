/*
  Q Light Controller Plus
  audiooutputs_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <atomic>
#include <cstring>

#include "../common/stdprelude.h"
#include "audiooutputs_test.h"
#include "audiodecoder.h"
#include "audiorenderer.h"
#include "functionparent.h"
#include "mastertimer.h"
#include "doc.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMutex>

#define private public
#include "audio.h"
#include "audiorenderer_qt6.h"
#undef private

namespace
{
std::atomic<int> s_alive{0};        // outputs made and not deleted
std::atomic<int> s_made{0};
std::atomic<int> s_ended{0};        // plays the song said ended

/** Silence, as long as it is told. */
class SilentDecoder final : public AudioDecoder
{
public:
    explicit SilentDecoder(qint64 bytes) : m_bytes(bytes) { configure(44100, 2, PCM_S16LE); }
    AudioDecoder *createCopy() override { return new SilentDecoder(m_bytes); }
    int priority() const override { return 1; }
    QStringList supportedFormats() override { return QStringList(); }
    bool initialize(const QString &) override { return true; }
    qint64 totalTime() override { return 60000; }
    void seek(qint64) override { m_at = 0; }
    qint64 read(char *data, qint64 maxSize) override
    {
        const qint64 n = qBound(qint64(0), m_bytes - m_at, maxSize);
        memset(data, 0, size_t(n));
        m_at += n;
        return n;
    }
    int bitrate() override { return 0; }

private:
    qint64 m_bytes;
    std::atomic<qint64> m_at{0};
};

/** An output that is no sound card. */
class CountedOutput final : public AudioRenderer
{
public:
    CountedOutput() { ++s_alive; ++s_made; }
    ~CountedOutput() override { stop(); --s_alive; }
    bool initialize(quint32, int, AudioFormat) override { return true; }
    qint64 latency() const override { return 0; }
    void drain() override {}
    void reset() override {}
    void suspend() override {}
    void resume() override {}

protected:
    qint64 writeAudio(unsigned char *, qint64 maxSize) override
    {
        QThread::usleep(1000);
        return maxSize;
    }
};

/** A steady tone's level, as long as it is told. */
class SteadyDecoder final : public AudioDecoder
{
public:
    explicit SteadyDecoder(qint64 bytes) : m_bytes(bytes) { configure(44100, 2, PCM_S16LE); }
    AudioDecoder *createCopy() override { return new SteadyDecoder(m_bytes); }
    int priority() const override { return 1; }
    QStringList supportedFormats() override { return QStringList(); }
    bool initialize(const QString &) override { return true; }
    qint64 totalTime() override { return m_bytes * 1000 / (44100 * 4); }
    void seek(qint64) override { m_at = 0; }
    qint64 read(char *data, qint64 maxSize) override
    {
        const qint64 n = qBound(qint64(0), m_bytes - m_at, maxSize) & ~qint64(1);
        const qint16 level = 10000;
        for (qint64 i = 0; i < n; i += 2)
            memcpy(data + i, &level, 2);
        m_at += n;
        return n;
    }
    int bitrate() override { return 0; }

private:
    qint64 m_bytes;
    std::atomic<qint64> m_at{0};
};

std::atomic<int> s_first{-1};       // the level of the first sample out
std::atomic<int> s_last{-1};        // and of the last
std::atomic<bool> s_rose{false};    // louder again than a sample before it

/** An output that takes the sound at the rate it plays. */
class PacedOutput final : public AudioRenderer
{
public:
    ~PacedOutput() override { stop(); }
    bool initialize(quint32, int, AudioFormat) override { return true; }
    qint64 latency() const override { return 0; }
    void drain() override {}
    void reset() override {}
    void suspend() override {}
    void resume() override {}

protected:
    qint64 writeAudio(unsigned char *data, qint64 size) override
    {
        if (size < 2)
            return size;                // the end of it: no sample
        if (!m_clock.isValid())
            m_clock.start();
        qint16 v = 0;
        memcpy(&v, data, 2);
        if (s_first.load() < 0)
            s_first = v;
        memcpy(&v, data + size - 2, 2);
        s_last = v;
        for (qint64 i = 0; i + 1 < size; i += 2)
        {
            memcpy(&v, data + i, 2);
            if (v > m_level)
                s_rose = true;
            m_level = v;
        }
        m_bytes += size;
        const qint64 due = m_bytes * 1000 / (44100 * 4) - m_clock.elapsed();
        if (due > 0)
            QThread::msleep(ulong(due));
        return size;
    }

private:
    QElapsedTimer m_clock;
    qint64 m_bytes = 0;
    qint16 m_level = 32767;
};

/** An output unplugged in the middle of a song, or one that never opens. */
class GoneOutput final : public AudioRenderer
{
public:
    explicit GoneOutput(int takes) : m_takes(takes) {}
    ~GoneOutput() override { stop(); }
    bool initialize(quint32, int, AudioFormat) override { return true; }
    qint64 latency() const override { return 0; }
    void drain() override {}
    void reset() override {}
    void suspend() override {}
    void resume() override {}
    void run() override
    {
        if (m_takes > 0)
            AudioRenderer::run();
    }

protected:
    qint64 writeAudio(unsigned char *, qint64 size) override { return m_takes > 0 && m_takes-- > 1 ? size : 0; }

private:
    int m_takes;
};
}

void AudioOutputs_Test::init()
{
    m_doc = new Doc(this);
    s_alive = 0;
    s_made = 0;
    s_ended = 0;
    Audio::setRendererFactory([](Audio *) -> AudioRenderer * { return new CountedOutput; });
    m_doc->masterTimer()->start();
}

void AudioOutputs_Test::cleanup()
{
    m_doc->masterTimer()->stop();
    delete m_doc;
    m_doc = nullptr;
    Audio::setRendererFactory(Audio::RendererFactory());
}

void AudioOutputs_Test::eachPlaysOutputIsDeleted_data()
{
    QTest::addColumn<qint64>("bytes");
    QTest::addColumn<uint>("fadeOut");
    QTest::newRow("stopped") << (qint64(1) << 30) << 0u;
    QTest::newRow("played to its end") << qint64(32768) << 0u;
    QTest::newRow("faded out") << (qint64(1) << 30) << 60u;
}

void AudioOutputs_Test::eachPlaysOutputIsDeleted()
{
    QFETCH(qint64, bytes);
    QFETCH(uint, fadeOut);
    MasterTimer *mt = m_doc->masterTimer();
    Audio *song = new Audio(m_doc);
    song->m_decoder = new SilentDecoder(bytes);
    song->setFadeOutSpeed(fadeOut);
    QVERIFY(m_doc->addFunction(song));

    // The plays that ended, told by the song: isRunning() is still false for
    // a moment after its output is made, and a start in there is ignored.
    connect(song, qOverload<quint32>(&Function::stopped), song, []() { ++s_ended; }, Qt::DirectConnection);

    const int plays = 5;
    for (int i = 0; i < plays; ++i)
    {
        // The timer's own thread starts and stops it, as a cue does.
        song->start(mt, FunctionParent::master());
        QTRY_COMPARE_WITH_TIMEOUT(s_made.load(), i + 1, 5000);
        if (bytes > 1000000)
            song->stop(FunctionParent::master());
        QTRY_COMPARE_WITH_TIMEOUT(s_ended.load(), i + 1, 5000);
        QVERIFY(!song->isRunning());
        // One may still be fading; the ones before it are gone.
        QTRY_VERIFY_WITH_TIMEOUT(s_alive.load() <= 1, 2000);
    }
    QCOMPARE(s_made.load(), plays);
    if (fadeOut == 0)
        QTRY_COMPARE_WITH_TIMEOUT(s_alive.load(), 0, 2000);

    m_doc->deleteFunction(song->id());
    QTRY_COMPARE_WITH_TIMEOUT(s_alive.load(), 0, 2000);
}

void AudioOutputs_Test::aSongFadesOutAtItsOwnEnd()
{
    s_first = -1;
    s_last = -1;
    Audio::setRendererFactory([](Audio *) -> AudioRenderer * { return new PacedOutput; });
    MasterTimer *mt = m_doc->masterTimer();
    Audio *song = new Audio(m_doc);
    song->m_decoder = new SteadyDecoder(44100 * 4 * 2);     // two seconds
    song->setTotalDuration(2000);
    song->setFadeOutSpeed(1000);
    QVERIFY(m_doc->addFunction(song));

    song->start(mt, FunctionParent::master());
    QTRY_VERIFY_WITH_TIMEOUT(song->isRunning(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!song->isRunning(), 8000);
    QCOMPARE(s_first.load(), 10000);
    // It was at nine tenths and more when the song was cut.
    QVERIFY2(s_last.load() < 3000, qPrintable(QString::number(s_last.load())));
    m_doc->deleteFunction(song->id());
}

void AudioOutputs_Test::aFadeOutEndsInSilence()
{
    s_first = -1;
    s_last = -1;
    s_rose = false;
    Audio::setRendererFactory([](Audio *) -> AudioRenderer * { return new PacedOutput; });
    Audio *song = new Audio(m_doc);
    song->m_decoder = new SteadyDecoder(44100 * 4 * 60);
    song->setTotalDuration(60000);
    // Not a whole number of the output's buffers: it reaches nothing inside one.
    song->setFadeOutSpeed(300);
    QVERIFY(m_doc->addFunction(song));

    song->start(m_doc->masterTimer(), FunctionParent::master());
    QTRY_COMPARE_WITH_TIMEOUT(s_first.load(), 10000, 5000);
    song->stop(FunctionParent::master());
    QTRY_VERIFY_WITH_TIMEOUT(!song->isRunning(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!song->m_audio_out.load()->isRunning(), 5000);
    // The rest of the last buffer used to come out at full level.
    QCOMPARE(s_last.load(), 0);
    QVERIFY2(!s_rose.load(), "the sound came back up during its fade out");
    m_doc->deleteFunction(song->id());
}

void AudioOutputs_Test::anotherFileWhileItSounds_data()
{
    QTest::addColumn<bool>("stopped");
    QTest::newRow("as it plays") << false;
    QTest::newRow("as it fades out") << true;
}

void AudioOutputs_Test::anotherFileWhileItSounds()
{
    QFETCH(bool, stopped);
    Audio *song = new Audio(m_doc);
    song->m_sourceFileName = QStringLiteral("a song.wav");
    song->m_decoder = new SilentDecoder(Q_INT64_C(1) << 40);
    song->setTotalDuration(3600000);
    song->setFadeOutSpeed(60000);
    QVERIFY(m_doc->addFunction(song));
    song->start(m_doc->masterTimer(), FunctionParent::master());
    QTRY_VERIFY(song->m_audio_out.load() != nullptr && song->m_audio_out.load()->isRunning());
    if (stopped)
    {
        // As the song's editor does before it takes the file
        QVERIFY(song->stopAndWait());
        QVERIFY(song->m_audio_out.load()->isRunning());     // fading
    }

    song->setSourceFileName(QStringLiteral("/nowhere/another song.wav"));
    QVERIFY(song->m_audio_out.load() == nullptr);
    QVERIFY(song->m_decoder == nullptr);
    QTRY_COMPARE(s_alive.load(), 0);
    QTRY_VERIFY(!song->isRunning());
    m_doc->deleteFunction(song->id());
}

void AudioOutputs_Test::pausedAsItsOutputOpens()
{
    // The real output, not started: there is no sound card open yet
    AudioRendererQt6 output(QString(), m_doc);
    AudioRenderer *asTheSongDoes = &output;
    asTheSongDoes->suspend();
    QVERIFY(output.m_suspended);
    asTheSongDoes->resume();
    QVERIFY(!output.m_suspended);
}

void AudioOutputs_Test::aSongWhoseOutputIsGoneStillEnds_data()
{
    QTest::addColumn<int>("takes");
    QTest::addColumn<uint>("fadeOut");
    QTest::newRow("unplugged") << 5 << 0u;
    QTest::newRow("unplugged, a fade at its end") << 5 << 500u;
    QTest::newRow("never opened") << 0 << 0u;
}

/* The sound output is unplugged in the middle of a song: it takes nothing
   any more and never says the song ended, so the song played on for ever and
   whatever waits for its end waited with it. It ends when it would have. */
void AudioOutputs_Test::aSongWhoseOutputIsGoneStillEnds()
{
    QFETCH(int, takes);
    QFETCH(uint, fadeOut);
    Audio::setRendererFactory([takes](Audio *) -> AudioRenderer * { return new GoneOutput(takes); });
    Audio *song = new Audio(m_doc);
    song->m_decoder = new SteadyDecoder(44100 * 4 * 3);     // three seconds
    song->setTotalDuration(3000);
    song->setFadeOutSpeed(fadeOut);
    QVERIFY(m_doc->addFunction(song));
    QElapsedTimer t;
    song->start(m_doc->masterTimer(), FunctionParent::master());
    QTRY_VERIFY_WITH_TIMEOUT(song->isRunning(), 5000);
    t.start();
    QTRY_VERIFY_WITH_TIMEOUT(!song->isRunning(), 10000);
    QVERIFY2(t.elapsed() > 2000, qPrintable(QString("cut after %1 ms").arg(t.elapsed())));
    m_doc->deleteFunction(song->id());
}

QTEST_MAIN(AudioOutputs_Test)
