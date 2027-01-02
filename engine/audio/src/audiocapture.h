/*
  Q Light Controller Plus
  audiocapture.h

  Copyright (c) Massimo Callegari
  based on libbeat code by Maximilian Güntner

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

#ifndef AUDIOCAPTURE_H
#define AUDIOCAPTURE_H

#include <stdint.h>
#include <atomic>

#include <QThread>
#include <QVector>
#include <QMutex>
#include <QMap>

#include "qlcengine_export.h"

#ifdef HAS_FFTW3
#include "fftw3.h"
#endif

#define SETTINGS_AUDIO_INPUT_DEVICE   "audio/input"
#define SETTINGS_AUDIO_INPUT_SRATE    "audio/samplerate"
#define SETTINGS_AUDIO_INPUT_CHANNELS "audio/channels"

#define AUDIO_DEFAULT_SAMPLE_RATE     44100
#define AUDIO_DEFAULT_CHANNELS        1
#define AUDIO_MAX_CHANNELS            64
#define AUDIO_DEFAULT_BUFFER_SIZE     2048 // bytes per channel

#define FREQ_SUBBANDS_MAX_NUMBER        32
#define FREQ_SUBBANDS_DEFAULT_NUMBER    16
#define SPECTRUM_MIN_FREQUENCY          40
#define SPECTRUM_MAX_FREQUENCY          5000

class BeatTracker;
class LtcReceiver;

/** @addtogroup engine_audio Audio
 * @{
 */

struct BandsData
{
    int m_registerCounter;
    QVector<double> m_fftMagnitudeBuffer;
};

class QLC_ENGINE_EXPORT AudioCapture : public QThread
{
    Q_OBJECT
public:
    /*!
     * Object constructor.
     * @param parent Parent object.
     */
    AudioCapture(QObject* parent = 0);

    ~AudioCapture();

    int defaultBarsNumber() const;

    /**
     * Request the given number of frequency bands to the
     * audiocapture engine
     */
    void registerBandsNumber(int number);

    /**
     * Cancel a previous request of bars
     */
    void unregisterBandsNumber(int number);

    /** Hand every captured block to an LTC receiver as well (or, with
     *  nullptr, stop). Starts the capture if nothing else has, and keeps
     *  it running while a sink is set. */
    void setLtcSink(LtcReceiver *sink);

    static int minFrequency() { return SPECTRUM_MIN_FREQUENCY; }
    static int maxFrequency() { return SPECTRUM_MAX_FREQUENCY; }

    /** Live capture format — used to estimate the audio input+detection latency
     *  (block latency ≈ blockFrames / sampleRate). */
    unsigned int sampleRate() const { return m_sampleRate; }
    unsigned int blockFrames() const { return m_bufferSize; }

    /*!
     *  Adjusts the audio output volume
     */
    virtual void setVolume(qreal volume) = 0;

protected:
    /*!
     * Prepares object for usage and setups required audio parameters.
     * Subclass should reimplement this function.
     * @param sampleSize Sample rate.
     * @param channels Number of channels.
     * @param bufferSize Audio dat buffer size\
     * @return initialization result (\b true - success, \b false - failure)
     */
    virtual bool initialize() = 0;

    /**
     * What the device gives, which needn't be what was asked for: called by
     * initialize(), before the first readAudio(). The buffers, the beat and
     * the spectrum follow it: a mono buffer read as two (or eight) channels
     * was read past its end.
     */
    void setFormat(unsigned int sampleRate, unsigned int channels);

    virtual void uninitialize() = 0;

    /*!
     * Stops processing audio data, preserving buffered audio data.
     */
    virtual void suspend() = 0;

    /*!
     * Resumes processing audio data.
     */
    virtual void resume() = 0;

    /*!
     * Returns input interface latency in milliseconds.
     */
    virtual qint64 latency() const = 0;

    /*********************************************************************
     * Thread functions
     *********************************************************************/
public:
    /** @reimpl */
    void run() override;

protected:
    void stop();

    /*!
     * Reads \b maxSize samples (every channel's) from \b the input interface
     * device into m_audioBuffer.
     * Returns an array of the bytes read, or an empty array if an error occurred.
     * Subclass should reimplement this function.
     */
    virtual bool readAudio(int maxSize) = 0;

    /** This is called at every processData to fill a single BandsData structure */
    double fillBandsData(int number);

    /** This is the method where captured audio data is processed in this order
     *  1) calculates the signal power, which will be the volume bar
     *  2) perform the FFT
     *  3) retrieve the signal magnitude for each registered number of bands
     */
    void processData();

signals:
    /** Emitted from the capture thread and read later, on the receiver's: the
     *  bands go along by value (shared until the next block is worked out). A
     *  pointer to them was read freed once nobody asked for that many. */
    void dataProcessed(const QVector<double> &spectrumBands, double maxMagnitude, quint32 power);
    void volumeChanged(int volume);
    void beatDetected();

    /** Emitted when capture cannot start (e.g. microphone permission denied on
     *  macOS). Carries a user-facing message. Emitted from the capture thread —
     *  connect with Qt::QueuedConnection to handle it on the GUI thread. */
    void captureError(QString message);

protected:
    QMutex m_mutex;

    /** LTC decoding of each block; read and changed under m_mutex */
    LtcReceiver *m_ltcSink = nullptr;

    std::atomic<bool> m_userStop;
    bool m_pause;
    unsigned int m_bufferSize;      //!< samples of one channel in a block: never changes
    /** Set by setFormat(), on the capture thread, under m_mutex; the rate is
     *  read by the window too */
    unsigned int m_captureSize;     //!< samples of all channels in a block
    std::atomic<unsigned int> m_sampleRate;
    unsigned int m_channels;

    /** Data buffer for audio data coming from the sound card */
    int16_t *m_audioBuffer;
    int16_t *m_audioMixdown;

    quint32 m_signalPower;
    double m_smoothedSignalPower;

    /** **************** FFT variables ********************** */
    double *m_fftInputBuffer;
    void *m_fftOutputBuffer;
#ifdef HAS_FFTW3
    fftw_plan m_plan_forward;
#endif

    /** Map of the registered clients (key is the number of bands) */
    QMap <int, BandsData> m_fftMagnitudeMap;

    /** Reference to the beat tracking processor */
    BeatTracker *m_beatTracker;
};

/** @} */

#endif // AUDIOCAPTURE_H
