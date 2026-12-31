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
}

void AudioOutputs_Test::init()
{
    m_doc = new Doc(this);
    s_alive = 0;
    s_made = 0;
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

    const int plays = 5;
    for (int i = 0; i < plays; ++i)
    {
        // The timer's own thread starts and stops it, as a cue does.
        song->start(mt, FunctionParent::master());
        QTRY_COMPARE_WITH_TIMEOUT(s_made.load(), i + 1, 5000);
        if (bytes > 1000000)
            song->stop(FunctionParent::master());
        QTRY_VERIFY_WITH_TIMEOUT(!song->isRunning(), 5000);
        // One may still be fading; the ones before it are gone.
        QTRY_VERIFY_WITH_TIMEOUT(s_alive.load() <= 1, 2000);
    }
    QCOMPARE(s_made.load(), plays);
    if (fadeOut == 0)
        QTRY_COMPARE_WITH_TIMEOUT(s_alive.load(), 0, 2000);

    m_doc->deleteFunction(song->id());
    QTRY_COMPARE_WITH_TIMEOUT(s_alive.load(), 0, 2000);
}

void AudioOutputs_Test::anotherFileWhileItFadesOut()
{
    Audio *song = new Audio(m_doc);
    song->m_sourceFileName = QStringLiteral("a song.wav");
    song->m_decoder = new SilentDecoder(Q_INT64_C(1) << 40);
    song->setTotalDuration(3600000);
    song->setFadeOutSpeed(60000);
    QVERIFY(m_doc->addFunction(song));
    song->start(m_doc->masterTimer(), FunctionParent::master());
    QTRY_VERIFY(song->m_audio_out != nullptr && song->m_audio_out->isRunning());
    // As the song's editor does before it takes the file
    QVERIFY(song->stopAndWait());
    QVERIFY(song->m_audio_out->isRunning());        // fading

    song->setSourceFileName(QStringLiteral("/nowhere/another song.wav"));
    QVERIFY(song->m_audio_out == nullptr);
    QVERIFY(song->m_decoder == nullptr);
    QTRY_COMPARE(s_alive.load(), 0);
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

QTEST_MAIN(AudioOutputs_Test)
