/*
  Q Light Controller Plus
  audioitem.cpp

  Copyright (C) Massimo Callegari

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

#include <QApplication>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <qmath.h>
#include <QDebug>
#include <QMenu>
#include <QFontMetrics>

#include "audioitem.h"
#include "trackitem.h"
#include "audiodecoder.h"
#include "audioplugincache.h"
#include "doc.h"

/** How far right of its start time the timeline places an item, px
 *  (MultiTrackView: getPositionFromTime(start) + 2) */
static const double kItemInset = 2.0;

AudioItem::AudioItem(Audio *aud, ShowFunction *func)
    : ShowItem(func)
    , m_audio(aud)
    , m_waveMode(WaveformPeaks::Mixed)
{
    Q_ASSERT(aud != NULL);

    if (func->color().isValid())
        setColor(func->color());
    else
        setColor(ShowFunction::defaultColor(Function::AudioType));

    setIconResource(":/audio.png");

    if (func->duration() == 0)
        func->setDuration(aud->totalDuration());

    calculateWidth();
    connect(m_audio, SIGNAL(changed(quint32)),
            this, SLOT(slotAudioChanged(quint32)));
    connect(m_audio, SIGNAL(nameChanged(quint32)),
            this, SLOT(slotAudioChanged(quint32)));

    /* Waveform actions: hide / mixed / left / right / stereo */
    static const char *names[5] = { QT_TR_NOOP("Hidden"), QT_TR_NOOP("Mixed"),
                                    QT_TR_NOOP("Left Channel"), QT_TR_NOOP("Right Channel"),
                                    QT_TR_NOOP("Both Channels") };
    for (int i = 0; i < 5; i++)
    {
        m_waveActions[i] = new QAction(tr(names[i]), this);
        m_waveActions[i]->setCheckable(true);
        m_waveActions[i]->setChecked(i - 1 == m_waveMode);
        connect(m_waveActions[i], &QAction::triggered, this, [this, i]() { setWaveformMode(i - 1); });
    }

    connect(WaveformService::instance(), &WaveformService::ready,
            this, &AudioItem::slotWaveformReady);
    requestWaveform();

    m_tempoAction = new QAction(tr("Song Tempo…"), this);
    m_tempoAction->setObjectName(QStringLiteral("songTempo"));
    m_tempoAction->setToolTip(tr("The song's tempo and first downbeat: the ruler, count-in, "
                                 "click and snap inside it"));
    connect(m_tempoAction, &QAction::triggered, this, &AudioItem::songTempoRequested);
    connect(TempoService::instance(), &TempoService::detected,
            this, &AudioItem::slotTempoDetected);
    connect(func, &ShowFunction::tempoChanged, this, [this]() { update(); });
}

bool AudioItem::detectTempo(int beatsPerBar, bool replaceManual)
{
    const QString path = m_audio->getSourceFileName();
    Doc *doc = m_audio->doc();
    m_tempoWanted = TempoService::instance()->request(path, beatsPerBar, [doc, path]() -> AudioDecoder *
    {
        return doc->audioPluginCache()->getDecoderForFile(path);
    });
    m_tempoReplaceManual = replaceManual;
    m_tempoBeatsPerBar = beatsPerBar;
    update();
    return m_tempoWanted;
}

void AudioItem::slotTempoDetected(const QString &path, const TempoResult &result)
{
    if (m_tempoWanted == false || path != m_audio->getSourceFileName() || m_function == NULL)
        return;
    m_tempoWanted = false;
    if (m_function->tempoSource() == ShowFunction::TempoManual && m_tempoReplaceManual == false)
    {
        update();
        return;     // a tempo set by hand wins
    }
    if (result.steady)
    {
        // The song's tempo map; a point set by hand stays.
        const QVector<TempoPoint> points = TempoMap::merged(result.points, m_function->tempoPoints(),
                                                            m_tempoBeatsPerBar);
        m_function->setTempo(result.bpm, result.downbeatMs, ShowFunction::TempoDetected);
        m_function->setTempoMap(points, result.steadyFromMs);
        // a waltz's 3 heard in it; else the count it had (or the show's)
        if (result.beatsPerBar > 0)
            m_function->setBeatsPerBar(result.beatsPerBar);
        // Silence before the first downbeat, the clip untrimmed: bar 1 is
        // the first thing heard once the lead-in is skipped (bench A3)
        if (result.silentLeadIn && result.downbeatMs > 0 && m_function->sourceOffset() == 0
            && quint32(result.downbeatMs) < m_function->duration())
            emit silentLeadInFound(result.downbeatMs);
    }
    else
        m_function->setTempo(0, 0, ShowFunction::TempoNone);
    m_audio->doc()->setModified();
    update();
}

QString AudioItem::tempoText() const
{
    if (m_tempoWanted)
        return tr("Finding the tempo…");
    if (m_function == NULL)
        return QString();
    if (m_function->hasTempo())
    {
        auto number = [](double v) { return QString::number(v, 'f', v == qRound(v) ? 0 : 1); };
        // A tempo that moves: its range (the tempo map is in Song Tempo...)
        const TempoMap map = m_function->tempoMap();
        const QString bpm = map.varies(0.5) ? QStringLiteral("%1–%2").arg(number(map.minBpm()))
                                                                      .arg(number(map.maxBpm()))
                                            : number(m_function->tempoBpm());
        // its own meter when it is not the show's (a waltz: 3/4)
        const QString meter = m_function->beatsPerBar() > 0
                ? QStringLiteral(" · %1/4").arg(m_function->beatsPerBar()) : QString();
        return m_function->tempoSource() == ShowFunction::TempoManual
                ? tr("%1 BPM (set)").arg(bpm) + meter : tr("%1 BPM").arg(bpm) + meter;
    }
    if (m_function->tempoSource() == ShowFunction::TempoNone)
        return tr("No steady tempo");
    return QString();
}

void AudioItem::calculateWidth()
{
    int newWidth = 0;
    // The item is as long as it is on the timeline: a trimmed song is
    // shorter than its file, and the free tail is free for the next song.
    qint64 audio_duration = (m_function != NULL && m_function->duration() != 0)
                            ? qint64(m_function->duration()) : qint64(m_audio->totalDuration());

    if (audio_duration != 0)
        newWidth = ((50/(float)getTimeScale()) * (float)audio_duration) / 1000;
    else
        newWidth = 100;

    if (newWidth < (50 / m_timeScale))
        newWidth = 50 / m_timeScale;
    setWidth(newWidth);
}

void AudioItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(widget);

    float timeScale = 50/(float)m_timeScale;

    ShowItem::paint(painter, option, widget);

    if (m_peaks && m_waveMode != Hidden)
    {
        // ms per pixel: 50 px per second at time scale 1
        const double msPerPx = 20.0 * double(m_timeScale);
        const QColor base = getColor();
        painter->setPen(QPen(base.lightnessF() > 0.55 ? QColor(0, 0, 0, 170) : QColor(255, 255, 255, 190), 1));
        // the file's time 0 sits sourceOffset (the left trim) before the
        // clip's start, and the start itself kItemInset left of the item (the
        // timeline places items that far right of their time): the waveform
        // on the ruler's time, so on the song's own bars at any zoom
        const double off = (m_function != NULL ? m_function->sourceOffset() : 0) / msPerPx + kItemInset;
        m_peaks->paint(painter, QRectF(-off, 2, m_width + off, TRACK_HEIGHT - 4), msPerPx,
                       option->exposedRect.intersected(QRectF(0, 0, m_width, TRACK_HEIGHT)),
                       WaveformPeaks::Mode(m_waveMode));
    }

    if (m_audio->fadeInSpeed() != 0)
    {
        int fadeXpos = (timeScale * (float)m_audio->fadeInSpeed()) / 1000;
        painter->setPen(QPen(Qt::gray, 1));
        painter->drawLine(1, TRACK_HEIGHT - 4, fadeXpos, 2);
    }

    if (m_audio->fadeOutSpeed() != 0)
    {
        int fadeXpos = (timeScale * (float)m_audio->fadeOutSpeed()) / 1000;
        painter->setPen(QPen(Qt::gray, 1));
        painter->drawLine(m_width - fadeXpos, 2, m_width - 1, TRACK_HEIGHT - 4);
    }

    // The song's tempo, bottom right (the icon is top right), where it fits.
    const QString tempo = tempoText();
    if (tempo.isEmpty() == false)
    {
        QFont f = painter->font();
        f.setPixelSize(11);
        f.setBold(true);
        painter->setFont(f);
        const QFontMetrics fm(f);
        const int w = fm.horizontalAdvance(tempo) + 8;
        if (w + 30 < m_width)
        {
            const QRectF box(m_width - w - 3, TRACK_HEIGHT - fm.height() - 10, w, fm.height() + 2);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0, 0, 0, 150));
            painter->drawRoundedRect(box, 3, 3);
            painter->setPen(Qt::white);
            painter->drawText(box, Qt::AlignCenter, tempo);
            painter->setBrush(Qt::NoBrush);
        }
    }

    ShowItem::postPaint(painter);
}

void AudioItem::setTimeScale(int val)
{
    ShowItem::setTimeScale(val);
    calculateWidth();
}

void AudioItem::setDuration(quint32 msec, bool stretch)
{
    Q_UNUSED(stretch)
    if (m_function == NULL)
        return;
    // A trim: the clip ends here (never past the file's own end).
    const quint32 off = m_function->sourceOffset();
    const quint32 total = m_audio->totalDuration();
    if (total != 0 && msec + off > total)
        msec = total > off ? total - off : 1;
    if (msec == 0)
        return;
    m_function->setDuration(msec);
    prepareGeometryChange();
    calculateWidth();
    updateTooltip();
}

QString AudioItem::functionName() const
{
    if (m_audio)
        return m_audio->name();
    return QString();
}

Audio *AudioItem::getAudio() const
{
    return m_audio;
}

void AudioItem::requestWaveform()
{
    const QString path = m_audio->getSourceFileName();
    Doc *doc = m_audio->doc();
    m_peaks = WaveformService::instance()->request(path, [doc, path]() -> AudioDecoder *
    {
        return doc->audioPluginCache()->getDecoderForFile(path);
    });
    update();
    emit waveformChanged();
}

void AudioItem::slotWaveformReady(const QString &path)
{
    if (path != m_audio->getSourceFileName())
        return;
    m_peaks = WaveformService::instance()->lookup(path);
    update();
    emit waveformChanged();
}

void AudioItem::setWaveformMode(int mode)
{
    if (mode < Hidden || mode > WaveformPeaks::Stereo)
        mode = WaveformPeaks::Mixed;
    m_waveMode = mode;
    for (int i = 0; i < 5; i++)
        m_waveActions[i]->setChecked(i - 1 == mode);
    update();
    emit waveformChanged();
}

void AudioItem::slotAudioChanged(quint32)
{
    requestWaveform();
    prepareGeometryChange();
    calculateWidth();
    if (m_function)
        m_function->setDuration(m_audio->totalDuration() > m_function->sourceOffset()
                                ? m_audio->totalDuration() - m_function->sourceOffset()
                                : m_audio->totalDuration());
}

void AudioItem::addOwnEntries(QMenu *menu)
{
    if (m_audio->getAudioDecoder() != NULL)
    {
        AudioDecoder *ad = m_audio->getAudioDecoder();
        AudioParameters ap = ad->audioParameters();

        QMenu *wave = menu->addMenu(tr("Waveform"));
        wave->setObjectName(QStringLiteral("waveformMenu"));
        wave->addAction(m_waveActions[0]);
        wave->addAction(m_waveActions[1]);
        if (ap.channels() == 2)
        {
            wave->addAction(m_waveActions[2]);
            wave->addAction(m_waveActions[3]);
            wave->addAction(m_waveActions[4]);
        }
    }

    menu->addAction(m_tempoAction);
}
