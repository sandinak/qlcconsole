/*
  Q Light Controller Plus
  audiodecoderstub.h

  Copyright (C) Branson Matheson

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

#ifndef AUDIODECODERSTUB_H
#define AUDIODECODERSTUB_H

#include "audiodecoder.h"

/** An audio decoder for the tests: it takes whatever it is handed. */
class AudioDecoderStub final : public AudioDecoder
{
    Q_OBJECT
    Q_INTERFACES(AudioDecoder)
    Q_PLUGIN_METADATA(IID QLCPlusAudioPlugin_iid)

public:
    AudioDecoder *createCopy() override { return new AudioDecoderStub; }
    int priority() const override { return 1; }
    QStringList supportedFormats() override { return { QStringLiteral("*.wav") }; }
    bool initialize(const QString &path) override { return !path.isEmpty(); }
    qint64 totalTime() override { return 0; }
    void seek(qint64 time) override { Q_UNUSED(time) }
    qint64 read(char *data, qint64 maxSize) override { Q_UNUSED(data) Q_UNUSED(maxSize) return 0; }
    int bitrate() override { return 0; }
};

#endif
