/*
  Q Light Controller Plus
  audiocapture_qt6.cpp

  Copyright (c) Massimo Callegari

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

#include <QMediaDevices>
#include <QAudioDevice>
#include <QSettings>
#include <QDebug>
#include <QCoreApplication>

#include "audiocapture_qt6.h"
#if defined(Q_OS_MAC)
 #include "audiocapture_macpermission.h"
#endif

AudioCaptureQt6::AudioCaptureQt6(QObject * parent)
    : AudioCapture(parent)
    , m_audioSource(NULL)
    , m_input(NULL)
{
}

AudioCaptureQt6::~AudioCaptureQt6()
{
    stop();
    Q_ASSERT(m_audioSource == NULL);
}

bool AudioCaptureQt6::initialize()
{
#if defined(Q_OS_MAC)
    // macOS gates microphone access behind TCC. If it isn't granted the Qt
    // backend just streams silence with no error — the classic "no signal"
    // symptom. Check/prompt up front and fail loudly instead.
    MacAudioPermission perm = macCheckAudioInputPermission(true);
    if (perm != MacAudioPermissionAuthorized)
    {
        const QString msg = QString::fromUtf8(macAudioPermissionMessage(perm));
        qWarning() << "[AudioCapture]" << msg;
        emit captureError(msg);
        return false;
    }
#endif

    QSettings settings;
    QString devName = "";
    QAudioDevice audioDevice = QMediaDevices::defaultAudioInput();

    QVariant var = settings.value(SETTINGS_AUDIO_INPUT_DEVICE);
    if (var.isValid() == true)
    {
        devName = var.toString();
        foreach (const QAudioDevice &deviceInfo, QMediaDevices::audioInputs())
        {
            if (deviceInfo.description() == devName)
            {
                audioDevice = deviceInfo;
                break;
            }
        }
    }

    if (audioDevice.isNull())
    {
        qWarning() << "[AudioCapture] No audio input on this computer";
        return false;
    }
    m_format = formatFor(audioDevice, int(m_sampleRate), int(m_channels));
    if (!m_format.isValid())
    {
        qWarning() << "[AudioCapture] No format to read from" << audioDevice.description();
        return false;
    }
    setFormat(uint(m_format.sampleRate()), uint(m_format.channelCount()));

    Q_ASSERT(m_audioSource == NULL);

    m_audioSource = new QAudioSource(audioDevice, m_format);

    if (m_audioSource == NULL)
    {
        qWarning() << "Cannot open audio input stream from device" << audioDevice.description();
        return false;
    }

    m_sourceVolume = m_volume;
    m_audioSource->setVolume(m_sourceVolume);
    m_input = m_audioSource->start();

    if (m_audioSource->state() == QAudio::StoppedState)
    {
        qWarning() << "Could not start input capture on device" << audioDevice.description();
        delete m_audioSource;
        m_audioSource = NULL;
        m_input = NULL;
        return false;
    }

    m_currentReadBuffer.clear();

    return true;
}

void AudioCaptureQt6::uninitialize()
{
    Q_ASSERT(m_audioSource != NULL);

    m_audioSource->stop();
    delete m_audioSource;
    m_audioSource = NULL;
    m_input = NULL;
}

QAudioFormat AudioCaptureQt6::formatFor(const QAudioDevice &device, int rate, int channels)
{
    QAudioFormat format;
    format.setSampleRate(rate);
    format.setChannelCount(channels);
    format.setSampleFormat(QAudioFormat::Int16);
    if (device.isFormatSupported(format))
        return format;

    qWarning() << "[AudioCapture]" << device.description() << "doesn't give" << rate << "Hz," << channels
               << "channel(s), 16 bits: taking what it gives," << device.preferredFormat();
    format = device.preferredFormat();
    format.setSampleFormat(QAudioFormat::Int16);
    return device.isFormatSupported(format) ? format : device.preferredFormat();
}

bool AudioCaptureQt6::toInt16(const char *data, QAudioFormat::SampleFormat format, int samples, int16_t *out)
{
    switch (format)
    {
        case QAudioFormat::Int16:
            memcpy(out, data, size_t(samples) * sizeof(int16_t));
            return true;
        case QAudioFormat::UInt8:
            for (int i = 0; i < samples; i++)
                out[i] = int16_t((int(uchar(data[i])) - 128) * 256);
            return true;
        case QAudioFormat::Int32:
            for (int i = 0; i < samples; i++)
            {
                qint32 v;
                memcpy(&v, data + size_t(i) * sizeof(v), sizeof(v));
                out[i] = int16_t(v / 65536);
            }
            return true;
        case QAudioFormat::Float:
            for (int i = 0; i < samples; i++)
            {
                float v;
                memcpy(&v, data + size_t(i) * sizeof(v), sizeof(v));
                // Not a number: silence
                out[i] = v == v ? int16_t(qBound(-1.0f, v, 1.0f) * 32767.0f) : int16_t(0);
            }
            return true;
        default:
            return false;
    }
}

qint64 AudioCaptureQt6::latency() const
{
    return 0; // TODO
}

void AudioCaptureQt6::setVolume(qreal volume)
{
    if (volume == m_volume.exchange(volume))
        return;

    emit volumeChanged(volume * 100.0);
}

void AudioCaptureQt6::suspend()
{
}

void AudioCaptureQt6::resume()
{
}

bool AudioCaptureQt6::readAudio(int maxSize)
{
    if (m_audioSource == NULL || m_input == NULL)
        return false;

    const double volume = m_volume;
    if (volume != m_sourceVolume)
    {
        m_sourceVolume = volume;
        m_audioSource->setVolume(volume);
    }

    const int bufferSize = maxSize * m_format.bytesPerSample();
    if (bufferSize <= 0)
        return false;

    m_currentReadBuffer += m_input->readAll();

    if (m_currentReadBuffer.size() < bufferSize)
        return false; // not a full frame captured yet

    // Bound capture latency. The OS hands us audio in bursts, and a busy GUI
    // thread can stall this capture thread — either way the backlog would grow
    // and, because we only consume the OLDEST frame each call, we'd process ever-
    // staler audio and the reactive output would drift further behind the music
    // every cycle. If more than a couple of frames have queued, drop the stale
    // whole-frames and keep only the most recent one (whole-frame granularity so
    // the channel interleaving in m_audioBuffer stays aligned).
    const int frames = m_currentReadBuffer.size() / bufferSize;
    if (frames > 2)
        m_currentReadBuffer.remove(0, (frames - 1) * bufferSize);

    toInt16(m_currentReadBuffer.constData(), m_format.sampleFormat(), maxSize, m_audioBuffer);
    m_currentReadBuffer.remove(0, bufferSize);
    return true;
}
