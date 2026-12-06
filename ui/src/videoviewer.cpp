/*
  Q Light Controller Plus
  videoviewer.cpp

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

#include <QElapsedTimer>
#include <QDateTime>
#include <QImageReader>
#include <QVideoSink>
#include <QPainter>
#include <QTimer>
#include <QUrl>

#include "videoviewer.h"

namespace
{
QUrl urlFor(const QString &source)
{
    return source.contains(QLatin1String("://")) ? QUrl(source) : QUrl::fromLocalFile(source);
}

/* The GUI-thread time of one step, kept as the most seen */
class GuiClock
{
public:
    explicit GuiClock(qint64 *most) : m_most(most) { m_clock.start(); }
    ~GuiClock() { *m_most = qMax(*m_most, m_clock.nsecsElapsed() / 1000); }

private:
    qint64 *m_most;
    QElapsedTimer m_clock;
};
}

VideoViewer::VideoViewer(QWidget *parent)
    : QWidget(parent)
    , m_message(tr("No video"))
{
    setObjectName(QStringLiteral("videoViewer"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    // Clicked, it has the focus: Window ▸ Move to Its Own Window acts on it.
    setFocusPolicy(Qt::ClickFocus);
    m_pool.setMaxThreadCount(1);

    m_seekTimer = new QTimer(this);
    m_seekTimer->setSingleShot(true);
    m_seekTimer->setInterval(SeekIntervalMs);
    connect(m_seekTimer, &QTimer::timeout, this, &VideoViewer::slotIssueSeek);
}

VideoViewer::~VideoViewer()
{
    // A conversion still running posts to this: let it finish first.
    m_pool.waitForDone();
}

void VideoViewer::ensurePlayer()
{
    if (m_player != nullptr)
        return;
    /* Muted: no audio output is set, so this player never makes a sound.
       It only ever sits paused at the time asked for. */
    m_player = new QMediaPlayer(this);
    m_sink = new QVideoSink(this);
    m_player->setVideoSink(m_sink);
    connect(m_sink, &QVideoSink::videoFrameChanged, this, &VideoViewer::slotOwnFrame);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &VideoViewer::slotMediaStatus);
    connect(m_player, &QMediaPlayer::errorOccurred, this, &VideoViewer::slotError);
}

void VideoViewer::setSource(const QString &source)
{
    if (source == m_source)
        return;
    m_source = source;
    ++m_generation;
    m_loaded = false;
    m_target = -1;
    m_lastSeek = -1;
    m_seekTo = -1;
    m_ownPos = -1;
    stopCreeping();
    m_error.clear();
    m_isPicture = false;
    clearPicture();

    if (source.isEmpty())
    {
        if (m_player != nullptr)
            m_player->setSource(QUrl());
        update();
        return;
    }

    // A picture is shown as it is: nothing to decode or seek.
    if (!source.contains(QLatin1String("://")) && !QImageReader::imageFormat(source).isEmpty())
    {
        m_isPicture = true;
        if (m_player != nullptr)
            m_player->setSource(QUrl());
        QImageReader reader(source);
        reader.setAutoTransform(true);
        const QImage image = reader.read();
        if (image.isNull())
            m_error = reader.errorString();
        else
        {
            m_image = image.scaled(size() * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            ++m_framesShown;
            emit frameShown();
        }
        update();
        return;
    }

    ensurePlayer();
    m_player->setSource(urlFor(source));
    update();
}

void VideoViewer::showFrameAt(qint64 ms)
{
    if (m_source.isEmpty() || m_isPicture)
        return;
    m_target = qMax<qint64>(0, ms);
    if (!m_followed.isNull() || !m_loaded)
        return;                 // sent when it loads, or when following ends
    if (!m_seekTimer->isActive())
    {
        // The first of a run goes at once; the rest at most every interval.
        slotIssueSeek();
        m_seekTimer->start();
    }
}

void VideoViewer::slotIssueSeek()
{
    if (m_player == nullptr || !m_loaded || m_target < 0 || !m_followed.isNull())
        return;
    if (m_target == m_lastSeek)
        return;
    qint64 at = m_target;
    const qint64 duration = m_player->duration();
    if (duration > 0 && at >= duration)
        at = duration - 1;      // past its end: its last picture
    m_lastSeek = m_target;
    m_seekTo = at;
    /* A little further on from the picture shown (a playhead dragged
       forward): the paused player plays on to it, muted and fast, instead
       of seeking -- a seek may land a second short and start over. */
    if (m_ownPos >= 0 && at >= m_ownPos && at - m_ownPos <= CreepMaxMs)
    {
        if (at - m_ownPos > CreepToleranceMs)
            startCreeping();
    }
    else
    {
        stopCreeping();
        m_player->setPosition(at);
    }
    // A drag that moved on meanwhile is sent next time.
    if (m_seekTimer->isActive() == false)
        m_seekTimer->start();
}

void VideoViewer::follow(QVideoSink *sink)
{
    if (sink == m_followed.data())
        return;
    if (!m_followed.isNull())
        disconnect(m_followed.data(), nullptr, this, nullptr);
    m_followed = sink;
    ++m_generation;
    stopCreeping();
    m_lastFollowedMs = -1;
    if (sink != nullptr)
    {
        connect(sink, &QVideoSink::videoFrameChanged, this, &VideoViewer::slotFollowedFrame);
        return;
    }
    // Back to decoding here: the picture of the time asked for last.
    m_lastSeek = -1;
    if (m_target >= 0)
        slotIssueSeek();
}

void VideoViewer::setMessage(const QString &text)
{
    if (text == m_message)
        return;
    m_message = text;
    update();
}

void VideoViewer::setCaption(const QString &text)
{
    if (text == m_caption)
        return;
    m_caption = text;
    update();
}

void VideoViewer::clearPicture()
{
    m_image = QImage();
    m_framePosition = -1;
    m_pending = QVideoFrame();
}

void VideoViewer::slotMediaStatus(QMediaPlayer::MediaStatus status)
{
    if (status == QMediaPlayer::LoadedMedia && !m_loaded)
    {
        m_loaded = true;
        // Paused, never playing: a seek then gives the picture there.
        m_player->pause();
        m_lastSeek = -1;
        if (m_target < 0)
            m_target = 0;
        slotIssueSeek();
    }
    else if (status == QMediaPlayer::InvalidMedia)
    {
        if (m_error.isEmpty())
            m_error = m_player->errorString();
        if (m_error.isEmpty())
            m_error = tr("This file can't be shown here");
        emit sourceFailed();
        update();
    }
}

void VideoViewer::slotError(QMediaPlayer::Error error, const QString &text)
{
    if (error == QMediaPlayer::NoError)
        return;
    m_error = text.isEmpty() ? tr("This file can't be shown here") : text;
    emit sourceFailed();
    update();
}

void VideoViewer::slotOwnFrame(const QVideoFrame &frame)
{
    if (!m_followed.isNull() || !frame.isValid())
        return;
    const qint64 pos = frame.startTime() >= 0 ? frame.startTime() / 1000 : m_player->position();
    /* Some backends seek only to a whole second or a key frame (macOS's
       AVFoundation one, from 1.9 s to 1 s): the rest of the way the paused
       player plays, muted and fast, and stops at the time asked for. */
    if (pos >= 0)
        m_ownPos = pos;
    if (m_seekTo >= 0 && pos >= 0)
    {
        if (m_creeping && pos + CreepToleranceMs >= m_seekTo)
            stopCreeping();
        else if (!m_creeping && m_seekTo - pos > CreepToleranceMs && m_seekTo - pos <= CreepMaxMs)
            startCreeping();
    }
    convert(frame, true);
}

void VideoViewer::startCreeping()
{
    if (m_creeping || m_player == nullptr)
        return;
    m_creeping = true;
    m_player->setPlaybackRate(CreepRate);
    m_player->play();
}

void VideoViewer::stopCreeping()
{
    if (!m_creeping)
        return;
    m_creeping = false;
    if (m_player != nullptr)
    {
        m_player->pause();
        m_player->setPlaybackRate(1.0);
    }
}

void VideoViewer::slotFollowedFrame(const QVideoFrame &frame)
{
    GuiClock clock(&m_maxGuiMicros);
    // Nobody sees it: nothing to do (the output plays on regardless).
    if (!frame.isValid() || !isVisible())
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_lastFollowedMs >= 0 && now - m_lastFollowedMs < FollowIntervalMs)
        return;
    m_lastFollowedMs = now;
    convert(frame, false);
}

void VideoViewer::convert(const QVideoFrame &frame, bool own)
{
    if (m_converting)
    {
        // One at a time: this one waits, a newer one replaces it.
        m_pending = frame;
        m_pendingOwn = own;
        return;
    }
    startConversion(frame, own);
}

void VideoViewer::startConversion(const QVideoFrame &frame, bool own)
{
    m_converting = true;
    const QSize target = (size() * devicePixelRatioF()).expandedTo(QSize(64, 36));
    const quint64 generation = m_generation;
    const qint64 posMs = frame.startTime() >= 0 ? frame.startTime() / 1000 : -1;
    /* The frame is shared, not copied; the worker maps and converts it, so
       the GUI thread (which also paints the audience's video) never does. */
    m_pool.start([this, frame, target, generation, posMs, own]()
    {
        QVideoFrame copy(frame);
        QImage image = copy.toImage();
        if (!image.isNull())
            image = image.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_RGB32);
        QMetaObject::invokeMethod(this, [this, image, generation, posMs, own]()
        {
            conversionDone(image, generation, posMs, own);
        }, Qt::QueuedConnection);
    });
}

void VideoViewer::conversionDone(const QImage &image, quint64 generation, qint64 posMs, bool own)
{
    GuiClock clock(&m_maxGuiMicros);
    m_converting = false;
    if (generation == m_generation && !image.isNull())
    {
        m_image = image;
        m_image.setDevicePixelRatio(devicePixelRatioF());
        if (own)
            m_framePosition = posMs;
        ++m_framesShown;
        update();
        emit frameShown();
    }
    if (m_pending.isValid())
    {
        const QVideoFrame next = m_pending;
        m_pending = QVideoFrame();
        startConversion(next, m_pendingOwn);
    }
}

void VideoViewer::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    const QRect area = rect();

    if (!m_image.isNull())
    {
        QSizeF shown = QSizeF(m_image.size()) / m_image.devicePixelRatio();
        shown.scale(area.size(), Qt::KeepAspectRatio);
        QRectF at(QPointF(0, 0), shown);
        at.moveCenter(QRectF(area).center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(at, m_image);
    }
    else
    {
        // Quiet: a line in grey, where the picture would be.
        const QString text = m_error.isEmpty() ? m_message : m_error;
        p.setPen(palette().color(QPalette::Disabled, QPalette::WindowText).lighter(130));
        p.drawText(area.adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap, text);
    }

    if (!m_caption.isEmpty() && !m_image.isNull())
    {
        const QFontMetrics fm(font());
        const QString text = fm.elidedText(m_caption, Qt::ElideMiddle, area.width() - 16);
        const QRect band(0, area.height() - fm.height() - 8, area.width(), fm.height() + 8);
        p.fillRect(band, QColor(0, 0, 0, 160));
        p.setPen(Qt::white);
        p.drawText(band.adjusted(8, 0, -8, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
    }
}

QSize VideoViewer::sizeHint() const
{
    return QSize(426, 240);
}

QSize VideoViewer::minimumSizeHint() const
{
    return QSize(96, 54);
}
