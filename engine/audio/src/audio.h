/*
  Q Light Controller Plus
  audio.h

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

#ifndef AUDIO_H
#define AUDIO_H

#include <QColor>
#include <QMutex>

#include <atomic>
#include <functional>

#include "audiorenderer.h"
#include "audiodecoder.h"
#include "function.h"

class QXmlStreamReader;

/** @addtogroup engine_functions Functions
 * @{
 */

class Audio final : public Function
{
    Q_OBJECT
    Q_DISABLE_COPY(Audio)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    Audio(Doc* doc);
    virtual ~Audio();

    /** @reimp */
    QIcon getIcon() const override;

private:
    Doc *m_doc;
    /*********************************************************************
     * Copying
     *********************************************************************/
public:
    /** @reimp */
    Function* createCopy(Doc* doc, bool addToDoc = true) override;

    /** Copy the contents for this function from another function */
    bool copyFrom(const Function* function) override;

public slots:
    /** Catches Doc::functionRemoved() so that destroyed members can be
        removed immediately. */
    void slotFunctionRemoved(quint32 function);

    /*********************************************************************
     * Capabilities
     *********************************************************************/
public:
    QStringList getCapabilities();

    /*********************************************************************
     * Properties
     *********************************************************************/
public:
    /**
     * Returns the duration of the source audio file loaded
     *
     * @return Duration in milliseconds of the source audio file
     */
    quint32 totalDuration() override;

    /**
     * Set the playback duration of the audio file
     *
     * @param The playback total duration in milliseconds
     */
    void setTotalDuration(quint32 msec) override;

    /**
     * Set the source file name used by this Audio object
     */
    bool setSourceFileName(QString filename);

    /**
     * Retrieve the source file name used by this Audio object
     */
    QString getSourceFileName();

    /**
     * Retrieve the currently associated audio decoder
     */
    AudioDecoder* getAudioDecoder();

    /**
     * Set a specific audio device for rendering. If empty
     * the QLC+ global device will be used
     */
    void setAudioDevice(QString dev);

    /** Get/Set the audio function startup volume */
    qreal volume() const;
    void setVolume(qreal volume);

    /**
     * Retrieve the audio device set for this function
     */
    QString audioDevice();

    int adjustAttribute(qreal fraction, int attributeId) override;

    /*********************************************************************
     * A primed start (bench 1.10b)
     *********************************************************************/
public:
    /** Open the output and read the song ahead from @p fromMs of its file,
     *  silent until it starts there (a count-in's clicks): its first sample
     *  then plays at once, with no device to open. A start elsewhere lets
     *  it go. False: nothing to prime (no file, or running). */
    bool primeOutput(quint32 fromMs, quint32 preRollMs = 0);
    /** Where in the file the primed output began reading, and the silence
     *  it plays first (tests): a pre-roll starts the file @p preRollMs
     *  before @p fromMs, or at its start with the rest as silence */
    quint32 primedReadFrom() const { return m_primedReadFrom; }
    quint32 primedPadMs() const { return m_primedPadMs; }
    /** Let a primed output go (a count-in cancelled, or the song did not
     *  start); not one already playing */
    void releasePrimedOutput();
    /** Primed and not started yet */
    bool hasPrimedOutput() const;
    /** The primed output (tests) */
    AudioRenderer *primedOutput() const;
    /** How many outputs this song opened (tests) */
    int outputsOpened() const { return m_outputsOpened.load(); }

    /** Outputs made by @p factory instead of for the sound card (tests);
     *  empty: the sound card's */
    typedef std::function<AudioRenderer *(Audio *)> RendererFactory;
    static void setRendererFactory(const RendererFactory &factory);

private:
    /** A new output, living in this song's thread whichever thread asks */
    AudioRenderer *makeRenderer();
    /** Stop @p r now; it is deleted by its thread's event loop */
    static void dropRenderer(AudioRenderer *r);

    mutable QMutex m_primeMutex;
    AudioRenderer *m_primed = nullptr;
    quint32 m_primedAt = 0;
    quint32 m_primedReadFrom = 0;
    quint32 m_primedPadMs = 0;
    std::atomic<int> m_outputsOpened{0};

signals:
    void sourceFilenameChanged();

protected slots:
    void slotEndOfStream();

private:
    /** Stop and drop the output and rewind the decoder; the run state is left alone */
    void releaseOutput();

private:
    /** Instance of an AudioDecoder to perform actual audio decoding */
    AudioDecoder *m_decoder;
    /** output interface to render audio data got from m_decoder */
    /** Made and let go of on the output timer's thread, asked of on the
     *  Doc's (a fader, Pause): take it once, then use what was taken. It is
     *  only ever deleted by the Doc's event loop. */
    std::atomic<AudioRenderer *> m_audio_out;
    /** Its fade out at the natural end asked for, this play */
    bool m_endFading = false;
    /** Audio device to use for rendering */
    QString m_audioDevice;
    /** Name of the source audio file */
    QString m_sourceFileName;
    /** Duration of the media object */
    qint64 m_audioDuration;
    /** Startup volume of the audio file */
    qreal m_volume;

    /*********************************************************************
     * Save & Load
     *********************************************************************/
public:
    /** Save function's contents to an XML document */
    bool saveXML(QXmlStreamWriter *doc) const override;

    /** Load function's contents from an XML document */
    bool loadXML(QXmlStreamReader &root) override;

    /** @reimp */
    void postLoad() override;

    /*********************************************************************
     * Running
     *********************************************************************/
public:
    /** @reimpl */
    void preRun(MasterTimer*) override;

    /** @reimpl */
    void setPause(bool enable) override;

    /** @reimpl */
    void write(MasterTimer* timer, QList<Universe*> universes) override;

    /** @reimpl */
    void postRun(MasterTimer* timer, QList<Universe *> universes) override;
};

/** @} */

#endif
