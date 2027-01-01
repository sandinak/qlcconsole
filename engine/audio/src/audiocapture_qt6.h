/*
  Q Light Controller Plus
  audiocapture_qt6.h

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

#ifndef AUDIOCAPTURE_QT6_H
#define AUDIOCAPTURE_QT6_H

#include "audiocapture.h"

#include <QAudioSource>
#include <QAudioFormat>
#include <QAudioDevice>
#include <atomic>

/** @addtogroup engine_audio Audio
 * @{
 */

class AudioCaptureQt6 final : public AudioCapture
{
    Q_OBJECT
public:
    AudioCaptureQt6(QObject * parent = 0);
    ~AudioCaptureQt6();

    /** @reimpl */
    qint64 latency() const override;

    /** @reimpl */
    void setVolume(qreal volume) override;

    /** @a samples of what a device sends, as the 16-bit ones the rest works
     *  with. False: a kind of sample there is no telling. */
    static bool toInt16(const char *data, QAudioFormat::SampleFormat format, int samples, int16_t *out);

    /** What to ask @a device for: @a rate and @a channels of 16 bits where it
     *  can, or its own rate and channels, of 16 bits where it can. */
    static QAudioFormat formatFor(const QAudioDevice &device, int rate, int channels);

protected:
    /** @reimpl */
    bool initialize() override;

    /** @reimpl */
    virtual void uninitialize() override;

    /** @reimpl */
    void suspend() override;

    /** @reimpl */
    void resume() override;

    /** @reimpl */
    bool readAudio(int maxSize) override;

private:
    QAudioSource *m_audioSource;
    QIODevice *m_input;
    QAudioFormat m_format;
    /** Set by the window, taken by the capture thread, whose the source is */
    std::atomic<double> m_volume { 1.0 };
    double m_sourceVolume = 1.0;
    QByteArray m_currentReadBuffer;
};

/** @} */

#endif // AUDIOCAPTURE_QT6_H
