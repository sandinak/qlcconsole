/*
  Q Light Controller Plus
  audiorenderer.cpp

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

#include <QElapsedTimer>
#include <QDebug>
#include <QMutexLocker>
#include <cstring>

#include "audiorenderer.h"
#include "qlcmacros.h"

AudioRenderer::AudioRenderer (QObject* parent)
    : QThread (parent)
    , m_stuck(false)
    , m_looped(false)
    , m_fadeStep(0.0)
    , m_userStop(true)
    , m_pause(false)
    , m_isEos(false)
    , m_intensity(1.0)
    , m_currentIntensity(1.0)
    , m_adec(NULL)
    , m_hold(false)
    , m_primed(false)
    , m_prerollPos(0)
    , audioDataRead(0)
    , pendingAudioBytes(0)
{
}

void AudioRenderer::setHold(bool hold)
{
    m_hold.store(hold);
}

void AudioRenderer::releaseHold()
{
    m_hold.store(false);
}

qint64 AudioRenderer::readSource(unsigned char *data, qint64 maxSize)
{
    if (m_prerollPos < m_preroll.size())
    {
        const qint64 n = qMin(maxSize, qint64(m_preroll.size()) - m_prerollPos);
        memcpy(data, m_preroll.constData() + m_prerollPos, size_t(n));
        m_prerollPos += n;
        if (m_prerollPos >= m_preroll.size())
        {
            m_preroll.clear();
            m_prerollPos = 0;
        }
        return n;
    }
    return m_adec->read((char *)data, maxSize);
}

void AudioRenderer::setDecoder(AudioDecoder *adec)
{
    m_adec = adec;
}

void AudioRenderer::adjustIntensity(qreal fraction)
{
    m_intensity = CLAMP(fraction, 0.0, 1.0);
}

bool AudioRenderer::isLooped()
{
    return m_looped;
}

void AudioRenderer::setLooped(bool looped)
{
    m_looped = looped;
}

bool AudioRenderer::isEos()
{
    return m_isEos;
}

bool AudioRenderer::backendDrainedAtEos() const
{
    return true;
}

/*********************************************************************
 * Fade sequences
 *********************************************************************/

void AudioRenderer::setFadeIn(uint fadeTime)
{
    m_fadeStep = 0;
    m_currentIntensity = 1.0;

    if (fadeTime == 0 || m_adec == NULL)
        return;

    quint32 sampleRate = m_adec->audioParameters().sampleRate();
    int channels = m_adec->audioParameters().channels();
    qreal stepsCount = (qreal)fadeTime * ((qreal)(sampleRate * channels) / 1000);
    m_fadeStep = m_intensity / stepsCount;
    m_currentIntensity = 0;

    qDebug() << Q_FUNC_INFO << "stepsCount:" << stepsCount << ", fadeStep:" << m_fadeStep;
}

void AudioRenderer::setFadeOut(uint fadeTime)
{
    if (fadeTime == 0 || m_adec == NULL)
        return;

    quint32 sampleRate = m_adec->audioParameters().sampleRate();
    int channels = m_adec->audioParameters().channels();
    qreal stepsCount = (qreal)fadeTime * ((qreal)(sampleRate * channels) / 1000);
    m_fadeStep = -(m_intensity / stepsCount);
    m_currentIntensity = m_intensity;

    qDebug() << Q_FUNC_INFO << "stepsCount:" << stepsCount << ", fadeStep:" << m_fadeStep;
}

void AudioRenderer::stop()
{
    setUserStop(true);
    while (this->isRunning())
        usleep(10000);
    m_intensity = 1.0;
    m_currentIntensity = 1.0;
}

void AudioRenderer::setUserStop(bool stop)
{
    m_userStop = stop;
}


/*********************************************************************
 * Thread functions
 *********************************************************************/

void AudioRenderer::run()
{
    qint64 audioDataWritten;
    audioDataRead = 0;
    bool sourceEofReached = false;
    quint32 eosWaitCycles = 0;
    QElapsedTimer taken;            // since the output last took anything
    taken.start();
    m_stuck.store(false);

    int sampleSize = m_adec->audioParameters().sampleSize();
    if (sampleSize > 2)
        sampleSize = 2;

    // Held (a count-in): the output is open (a backend opens it before
    // this); read half a second ahead, then wait for the go, so the first
    // write is the song's first sample at once.
    if (m_hold.load())
    {
        const AudioParameters ap = m_adec->audioParameters();
        const qint64 half = qint64(ap.sampleRate()) * qint64(ap.channels())
                            * qint64(qMax(1, ap.sampleSize())) / 2;
        const qint64 want = qMin(qMax(half, qint64(8192)), qint64(512 * 1024));
        m_preroll.clear();
        m_prerollPos = 0;
        while (m_hold.load() && !m_userStop && m_preroll.size() < want)
        {
            const qint64 n = m_adec->read((char *)audioData, sizeof(audioData));
            if (n <= 0)
                break;
            m_preroll.append((const char *)audioData, int(n));
        }
        m_primed.store(true);
        while (m_hold.load() && !m_userStop)
            usleep(500);
    }

    while (!m_userStop)
    {
        QMutexLocker locker(&m_mutex);

        if (m_pause == false && m_isEos == false)
        {
            //qDebug() << "Pending audio bytes: " << pendingAudioBytes;
            if (pendingAudioBytes == 0)
            {
                audioDataRead = readSource(audioData, 8192);
                if (audioDataRead == 0)
                {
                    if (m_looped)
                    {
                        m_adec->seek(0);
                        continue;
                    }
                    else
                    {
                        if (sourceEofReached == false)
                        {
                            sourceEofReached = true;
                            qDebug() << "[AudioRenderer] decoder EOF reached, waiting for backend drain";
                        }

                        if (backendDrainedAtEos())
                        {
                            qDebug() << "[AudioRenderer] backend drained, setting EOS";
                            m_isEos = true;
                        }
                        else
                        {
                            eosWaitCycles++;
                            if ((eosWaitCycles % 100) == 0)
                                qDebug() << "[AudioRenderer] waiting EOS drain..." << eosWaitCycles;
                            usleep(5000);
                        }
                    }
                }
                if (m_intensity != 1.0 || m_fadeStep != 0)
                {
                    //qDebug() << "Intensity" << m_intensity << ", current" << m_currentIntensity << ", fadeStep" << m_fadeStep;

                    for (int i = 0; i < audioDataRead; i+=sampleSize)
                    {
                        // Faded out inside this buffer: the rest of it is silent, not at full level.
                        qreal scaleFactor = m_currentIntensity <= 0 ? 0 : m_intensity;
                        if (m_fadeStep != 0)
                        {
                            m_currentIntensity += m_fadeStep;
                            scaleFactor = m_currentIntensity;
                            if ((m_fadeStep > 0 && m_currentIntensity >= m_intensity) ||
                                (m_fadeStep < 0 && m_currentIntensity <= 0))
                                    m_fadeStep = 0;
                        }
                        if (sampleSize >= 2)
                        {
                            short sample = ((short)audioData[i+1] << 8) + (short)audioData[i];
                            sample *= scaleFactor;
                            audioData[i+1] = (sample >> 8) & 0x00FF;
                            audioData[i] = sample & 0x00FF;
                        }
                        /*
                        else if (sampleSize == 3)
                        {
                            long sample = ((long)audioData[i+2] << 16) + ((long)audioData[i+1] << 8) + (short)audioData[i];
                            sample *= scaleFactor;
                            audioData[i+2] = (sample >> 16) & 0x000000FF;
                            audioData[i+1] = (sample >> 8) & 0x000000FF;
                            audioData[i] = sample & 0x000000FF;
                        }
                        else if (sampleSize == 4)
                        {
                            long sample = ((long)audioData[i+3] << 24) + ((long)audioData[i+2] << 16) +
                                          ((long)audioData[i+1] << 8) + (short)audioData[i];
                            sample *= scaleFactor;
                            audioData[i+3] = (sample >> 24) & 0x000000FF;
                            audioData[i+2] = (sample >> 16) & 0x000000FF;
                            audioData[i+1] = (sample >> 8) & 0x000000FF;
                            audioData[i] = sample & 0x000000FF;
                        }
                        */
                        else // this can be PCM_S8 or unknown. In any case perform byte per byte scaling
                            audioData[i] = (unsigned char)((char)audioData[i] * scaleFactor);
                    }
                }
                audioDataWritten = writeAudio(audioData, audioDataRead);
                if (audioDataWritten > 0)
                {
                    taken.restart();
                    m_stuck.store(false);
                }
                if (audioDataWritten < audioDataRead)
                {
                    pendingAudioBytes = audioDataRead - audioDataWritten;
                    usleep(15000);
                }
                if (m_currentIntensity <= 0)
                    setUserStop(true);
            }
            else
            {
                audioDataWritten = writeAudio(audioData + (audioDataRead - pendingAudioBytes), pendingAudioBytes);
                pendingAudioBytes -= audioDataWritten;
                if (audioDataWritten == 0)
                {
                    if (taken.hasExpired(kStuckMs))
                        m_stuck.store(true);
                    usleep(15000);
                }
                else
                {
                    taken.restart();
                    m_stuck.store(false);
                }
            }
            //qDebug() << "[Cycle] read:" << audioDataRead << ", written:" << audioDataWritten << ", pending:" << pendingAudioBytes;
        }
        else
        {
            usleep(15000);
        }
    }

    qDebug() << "Audio renderer thread stopped";

    reset();
}

