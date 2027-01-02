/*
  Q Light Controller Plus
  audio.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QCoreApplication>
#include <QDebug>
#include <QFile>

#include "audiodecoder.h"
#include "audiorenderer.h"
#include "audioplugincache.h"

 #include "audiorenderer_qt6.h"

#include "audio.h"
#include "betweenframes.h"
#include <QTimer>
#include "doc.h"
#include "qlcfile.h"

#define KXMLQLCAudioSource QStringLiteral("Source")
#define KXMLQLCAudioDevice QStringLiteral("Device")
#define KXMLQLCAudioVolume QStringLiteral("Volume")

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Audio::Audio(Doc* doc)
  : Function(doc, Function::AudioType)
  , m_doc(doc)
  , m_decoder(NULL)
  , m_audio_out(NULL)
  , m_audioDevice(QString())
  , m_sourceFileName("")
  , m_audioDuration(0)
  , m_volume(1.0)
{
    setName(tr("New Audio"));
    setRunOrder(Audio::SingleShot);

    // Listen to member Function removals
    connect(doc, SIGNAL(functionRemoved(quint32)),
            this, SLOT(slotFunctionRemoved(quint32)));
}

Audio::~Audio()
{
    releasePrimedOutput();
    if (AudioRenderer *playing = m_audio_out)
    {
        playing->stop();
        delete playing;
    }
    if (m_decoder != NULL)
        delete m_decoder;
}

QIcon Audio::getIcon() const
{
    return QIcon(":/audio.png");
}

/*****************************************************************************
 * Copying
 *****************************************************************************/

Function* Audio::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function* copy = new Audio(doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    if (addToDoc == true && doc->addFunction(copy) == false)
    {
        delete copy;
        copy = NULL;
    }

    return copy;
}

bool Audio::copyFrom(const Function* function)
{
    const Audio* aud = qobject_cast<const Audio*> (function);
    if (aud == NULL)
        return false;

    setSourceFileName(aud->m_sourceFileName);
    m_audioDuration = aud->m_audioDuration;

    return Function::copyFrom(function);
}

QStringList Audio::getCapabilities()
{
    return m_doc->audioPluginCache()->getSupportedFormats();
}

/*********************************************************************
 * Properties
 *********************************************************************/
quint32 Audio::totalDuration()
{
    return (quint32)m_audioDuration;
}

void Audio::setTotalDuration(quint32 msec)
{
    qDebug() << "Audio set total duration:" << msec;
    m_audioDuration = msec;

    emit totalDurationChanged();
}

bool Audio::setSourceFileName(QString filename)
{
    /* Every output that reads the old file goes first: one held for a
       count-in, one that plays, and one that still fades out after the song
       was stopped (it went on reading a decoder that was deleted). */
    releasePrimedOutput();
    if (isRunning())
        stop(FunctionParent::master());
    {
        BetweenFrames hold(m_doc);
        AudioRenderer *playing = m_audio_out.exchange(NULL);
        AudioDecoder *last = m_decoder;
        m_decoder = NULL;
        hold.done();
        dropRenderer(playing);
        delete last;
    }

    m_sourceFileName = filename;

    if (QFile(m_sourceFileName).exists())
    {
        setName(QFileInfo(m_sourceFileName).fileName());
    }
    else
    {
        doc()->appendToErrorLog(tr("Audio file <b>%1</b> not found").arg(m_sourceFileName));
        setName(tr("File not found"));
        //m_audioDuration = 0;
        emit changed(id());
        return true;
    }
    emit sourceFilenameChanged();

    AudioDecoder *decoder = m_doc->audioPluginCache()->getDecoderForFile(m_sourceFileName);
    if (decoder == NULL)
        return false;
    {
        BetweenFrames hold(m_doc);
        m_decoder = decoder;
    }

    setDuration(m_decoder->totalTime());
    setTotalDuration(m_decoder->totalTime());

    emit changed(id());

    return true;
}

QString Audio::getSourceFileName()
{
    return m_sourceFileName;
}

AudioDecoder *Audio::getAudioDecoder()
{
    return m_decoder;
}

void Audio::setAudioDevice(QString dev)
{
    m_audioDevice = dev;
}

qreal Audio::volume() const
{
    return m_volume;
}

void Audio::setVolume(qreal volume)
{
    m_volume = volume;
}

QString Audio::audioDevice()
{
    return m_audioDevice;
}

int Audio::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    AudioRenderer *playing = m_audio_out;
    if (playing != NULL && attrIndex == Intensity)
        playing->adjustIntensity(m_volume * getAttributeValue(Function::Intensity));

    return attrIndex;
}

void Audio::slotEndOfStream()
{
    if (!stopped())
        stop(FunctionParent::master());

    releaseOutput();
}

void Audio::releaseOutput()
{
    dropRenderer(m_audio_out.exchange(NULL));
    if (m_decoder != NULL)
        m_decoder->seek(0);
}

void Audio::slotFunctionRemoved(quint32 fid)
{
    Q_UNUSED(fid)
}

/*********************************************************************
 * Save & Load
 *********************************************************************/

bool Audio::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);

    /* Speed */
    saveXMLSpeed(doc);

    /* Playback mode */
    saveXMLRunOrder(doc);

    doc->writeStartElement(KXMLQLCAudioSource);

    if (m_audioDevice.isEmpty() == false)
        doc->writeAttribute(KXMLQLCAudioDevice, m_audioDevice);

    if (m_volume != 1.0)
        doc->writeAttribute(KXMLQLCAudioVolume, QString::number(m_volume));

    doc->writeCharacters(m_doc->normalizeComponentPath(m_sourceFileName));

    doc->writeEndElement();

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

bool Audio::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::AudioType))
    {
        qWarning() << Q_FUNC_INFO << root.attributes().value(KXMLQLCFunctionType).toString()
                   << "is not Audio";
        return false;
    }

    QString fname = name();

    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCAudioSource)
        {
            QXmlStreamAttributes attrs = root.attributes();

            if (attrs.hasAttribute(KXMLQLCAudioDevice))
                setAudioDevice(attrs.value(KXMLQLCAudioDevice).toString());
            if (attrs.hasAttribute(KXMLQLCAudioVolume))
            {
                bool ok = false;
                const double volume = QLCFile::number(attrs.value(KXMLQLCAudioVolume), &ok);
                if (ok)
                    setVolume(qBound(0.0, volume, 1.0));
            }

            setSourceFileName(m_doc->denormalizeComponentPath(root.readElementText()));
        }
        else if (root.name() == KXMLQLCFunctionSpeed)
        {
            loadXMLSpeed(root);
        }
        else if (root.name() == KXMLQLCFunctionRunOrder)
        {
            loadXMLRunOrder(root);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown Audio tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    setName(fname);

    return true;
}

void Audio::postLoad()
{
}

/*********************************************************************
 * Running
 *********************************************************************/
namespace
{
/** A primed output starts a song this close to where it was primed (ms) */
const qint64 kPrimeSlackMs = 30;

Audio::RendererFactory &rendererFactory()
{
    static Audio::RendererFactory f;
    return f;
}
}

void Audio::setRendererFactory(const RendererFactory &factory)
{
    rendererFactory() = factory;
}

AudioRenderer *Audio::makeRenderer()
{
    m_outputsOpened++;
    AudioRenderer *r = rendererFactory() ? rendererFactory()(this)
                                         : new AudioRendererQt6(m_audioDevice, doc());
    /* A song starts on the master timer's thread, which runs no event loop:
       an output that stayed there was never deleted by deleteLater()
       (releaseOutput(), dropRenderer()), so every play of a song kept its
       sound card output until the app quit. The song's own thread has one. */
    if (r != NULL && r->thread() != thread())
        r->moveToThread(thread());
    return r;
}

void Audio::dropRenderer(AudioRenderer *r)
{
    if (r == NULL)
        return;
    r->stop();
    r->deleteLater();
}

bool Audio::primeOutput(quint32 fromMs, quint32 preRollMs)
{
    QMutexLocker locker(&m_primeMutex);
    if (m_decoder == NULL || isRunning())
        return false;
    dropRenderer(m_primed);
    m_primed = NULL;

    // A pre-roll (a count-in): the song plays from @p preRollMs before
    // @p fromMs, heard while it counts; near the file's start the part
    // that is not there is silence first.
    const quint32 lead = qMin(preRollMs, fromMs);
    const quint32 pad = preRollMs - lead;
    m_decoder->seek(fromMs - lead);
    const AudioParameters ap = m_decoder->audioParameters();
    AudioRenderer *r = makeRenderer();
    r->setDecoder(m_decoder);
    r->initialize(ap.sampleRate(), ap.channels(), ap.format());
    r->setUserStop(false);
    r->setHold(true);
    r->start();
    m_primed = r;
    m_primedAt = fromMs;
    m_primedReadFrom = fromMs - lead;
    m_primedPadMs = pad;
    if (lead > 0)
    {
        // heard from the start of the pre-roll (after the silence, if any);
        // all silence: held until the song starts
        auto release = [this, r]()
        {
            QMutexLocker l(&m_primeMutex);
            if (m_primed == r)
                r->releaseHold();
        };
        if (pad == 0)
            r->releaseHold();
        else
            QTimer::singleShot(int(pad), this, release);
    }
    return true;
}

void Audio::releasePrimedOutput()
{
    QMutexLocker locker(&m_primeMutex);
    dropRenderer(m_primed);
    m_primed = NULL;
}

bool Audio::hasPrimedOutput() const
{
    QMutexLocker locker(&m_primeMutex);
    return m_primed != NULL;
}

AudioRenderer *Audio::primedOutput() const
{
    QMutexLocker locker(&m_primeMutex);
    return m_primed;
}

void Audio::preRun(MasterTimer* timer)
{
    if (m_decoder != NULL)
    {
        uint fadeIn = overrideFadeInSpeed() == defaultSpeed() ? fadeInSpeed() : overrideFadeInSpeed();

        // The last play's, still playing or left by its fade out
        // (postRun()): nothing else lets it go.
        dropRenderer(m_audio_out.exchange(NULL));
        m_endFading = false;

        // Primed where it starts (a count-in): that output, already open and
        // read ahead; primed elsewhere: let it go and open one here.
        AudioRenderer *primed = NULL;
        {
            QMutexLocker locker(&m_primeMutex);
            if (m_primed != NULL && qAbs(qint64(elapsed()) - qint64(m_primedAt)) <= kPrimeSlackMs)
                primed = m_primed;
            else
                dropRenderer(m_primed);
            m_primed = NULL;
        }

        AudioRenderer *playing = primed;
        if (primed == NULL)
        {
            m_decoder->seek(elapsed());
            AudioParameters ap = m_decoder->audioParameters();
            playing = makeRenderer();
            playing->setDecoder(m_decoder);
            playing->initialize(ap.sampleRate(), ap.channels(), ap.format());
        }
        playing->adjustIntensity(m_volume * getAttributeValue(Intensity));
        playing->setFadeIn(elapsed() ? 0 : fadeIn);
        playing->setLooped(runOrder() == Audio::Loop);
        m_audio_out = playing;
        if (primed != NULL)
            primed->releaseHold();
        else
        {
            playing->setUserStop(false);
            playing->start();
        }
    }

    Function::preRun(timer);
}

void Audio::setPause(bool enable)
{
    if (isRunning())
    {
        if (AudioRenderer *playing = m_audio_out)
        {
            if (enable)
                playing->suspend();
            else
                playing->resume();
        }

        Function::setPause(enable);
    }
}

void Audio::write(MasterTimer* timer, QList<Universe *> universes)
{
    Q_UNUSED(timer)
    Q_UNUSED(universes)

    if (isPaused())
        return;

    incrementElapsed();

    AudioRenderer *playing = m_audio_out;
    if (playing != NULL && !playing->isLooped())
    {
        uint fadeout = overrideFadeOutSpeed() == defaultSpeed() ? fadeOutSpeed() : overrideFadeOutSpeed();

        if (fadeout)
        {
            // Once: asked again each tick it started over at full each time,
            // and the song was cut at its end instead of faded.
            if (!m_endFading && totalDuration() - elapsed() <= fadeOutSpeed())
            {
                m_endFading = true;
                playing->setFadeOut(fadeOutSpeed());
            }
        }
        // Or faded to nothing just short of the end: the output has stopped.
        if (playing->isEos() || (m_endFading && !playing->isRunning()))
            slotEndOfStream();
        /* Its output is gone (unplugged), or never opened, and won't say the
           sound ended: over when it would have been. What waits for its end
           goes on. */
        else if ((playing->isStuck() || !playing->isRunning())
                 && totalDuration() > 0 && elapsed() >= totalDuration())
            slotEndOfStream();
    }
}

void Audio::postRun(MasterTimer* timer, QList<Universe*> universes)
{
    // Check whether a fade out is needed "outside" of the natural playback
    // This is the case of a Chaser step
    uint fadeout = overrideFadeOutSpeed() == defaultSpeed() ? fadeOutSpeed() : overrideFadeOutSpeed();

    if (fadeout == 0)
    {
        // Only the output: no stop(). When the timer restarts a running song
        // in place (a show's go to start, its A-B cycle, a timecode jump) it
        // calls postRun then preRun with the song started again, and a stop
        // here would end it on the next tick.
        releaseOutput();
    }
    else
    {
        if (AudioRenderer *playing = m_audio_out)
            playing->setFadeOut(fadeout);
    }

    Function::postRun(timer, universes);
}
