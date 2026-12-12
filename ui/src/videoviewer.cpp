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
#include <QCoreApplication>
#include <QUrl>
#include <chrono>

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

/* Read on the output's thread: on show, the last frame's time (steady
   clock, ms), a frame on its way to the GUI thread. The viewer itself only
   on the GUI thread. */
struct VideoViewer::FollowGate
{
    std::atomic<bool> seen { false };
    std::atomic<qint64> lastMs { -1 };
    std::atomic<bool> handOff { false };
    QPointer<VideoViewer> viewer;
};

VideoViewer::VideoViewer(QWidget *parent)
    : QWidget(parent)
    , m_message(tr("No video"))
{
    setObjectName(QStringLiteral("videoViewer"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    // Clicked, it has the focus: Window ▸ Move to Its Own Window acts on it.
    setFocusPolicy(Qt::ClickFocus);
    m_pool.setMaxThreadCount(1);
    m_gate = std::make_shared<FollowGate>();
    m_gate->viewer = this;
    /* One worker kept for good: a new thread would set up Qt's per-thread
       frame conversion again (tens of ms) after every idle half minute. */
    m_pool.setExpiryTimeout(-1);

    m_seekTimer = new QTimer(this);
    m_seekTimer->setSingleShot(true);
    m_seekTimer->setInterval(SeekIntervalMs);
    connect(m_seekTimer, &QTimer::timeout, this, &VideoViewer::slotIssueSeek);

    // A creep that never reaches its time (frames ending early) still stops.
    m_creepGuard = new QTimer(this);
    m_creepGuard->setSingleShot(true);
    m_creepGuard->setInterval(CreepMaxMs / CreepRate + 1000);
    connect(m_creepGuard, &QTimer::timeout, this, [this]() { stopCreeping(); });

    m_staleTimer = new QTimer(this);
    m_staleTimer->setInterval(StaleCheckMs);
    connect(m_staleTimer, &QTimer::timeout, this, &VideoViewer::slotStaleCheck);

    /* A seek with no picture after it: some backends give none while paused
       (macOS's with Qt 6.12, offscreen at least). Then it plays on to the
       time, as a short seek does, and stops there. */
    m_seekGuard = new QTimer(this);
    m_seekGuard->setSingleShot(true);
    m_seekGuard->setInterval(SeekGuardMs);
    connect(m_seekGuard, &QTimer::timeout, this, [this]()
    {
        if (!m_held && (m_followed.isNull() || m_fallback) && m_seekTo >= 0 && m_player != nullptr && m_loaded)
            startCreeping();
    });
}

VideoViewer::~VideoViewer()
{
    // Frames of the followed output stop coming here first.
    if (!m_followed.isNull())
        disconnect(m_followed.data(), nullptr, this, nullptr);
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
        loadPicture();
        update();
        return;
    }

    ensurePlayer();
    m_player->setSource(urlFor(source));
    update();
}

void VideoViewer::loadPicture()
{
    /* Read and scaled on the worker, as frames are: a big still never holds
       up the GUI thread, which also paints the audience's video. */
    const QString source = m_source;
    const QSize target = (size() * devicePixelRatioF()).expandedTo(QSize(64, 36));
    const quint64 generation = m_generation;
    m_pool.start([this, source, target, generation]()
    {
        QImageReader reader(source);
        reader.setAutoTransform(true);
        QImage image = reader.read();
        const QString error = image.isNull() ? reader.errorString() : QString();
        if (!image.isNull())
            image = image.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_RGB32);
        QMetaObject::invokeMethod(this, [this, image, error, generation]()
        {
            if (generation != m_generation)
                return;
            if (image.isNull())
            {
                m_error = error;
                update();
                return;
            }
            conversionDone(image, generation, -1, false);
        }, Qt::QueuedConnection);
    });
}

void VideoViewer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    // A still is read once at the viewer's size: again at the new one.
    if (m_isPicture && !m_source.isEmpty())
        loadPicture();
}

void VideoViewer::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_gate->seen.store(true);
}

void VideoViewer::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_gate->seen.store(false);
}

void VideoViewer::showFrameAt(qint64 ms)
{
    if (m_source.isEmpty() || m_isPicture)
        return;
    m_target = qMax<qint64>(0, ms);
    m_held = false;
    m_heldOutside = false;
    if ((!m_followed.isNull() && !m_fallback) || !m_loaded)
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
    if (m_held || m_player == nullptr || !m_loaded || m_target < 0 || (!m_followed.isNull() && !m_fallback))
        return;
    qint64 at = m_target;
    const qint64 duration = m_player->duration();
    if (duration > 0 && at > duration - EndMarginMs)
        at = qMax<qint64>(0, duration - EndMarginMs);    // at or past its end: its last picture
    // The time sent, so a drag on past a short clip's end sends it once.
    if (at == m_lastSeek)
        return;
    m_lastSeek = at;
    m_seekTo = at;
    m_creepStopped = false;
    m_creepCorrected = false;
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
        m_seekGuard->start();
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
    m_gate->lastMs.store(-1);
    m_fallback = false;
    m_fbSource.clear();
    m_fbMs = -1;
    if (sink == nullptr)
        m_staleTimer->stop();
    m_heldOutside = false;
    if (sink != nullptr)
    {
        holdHere();
        m_followShown.start();
        m_followLastPos = -1;
        m_staleTimer->start();
        /* Direct: run on whatever thread the output hands its frames out on,
           so a frame nobody sees, or one inside the interval, costs nothing
           and is never queued (a queue of the output's frames would hold its
           decoder's buffers while the GUI thread is busy). */
        std::shared_ptr<FollowGate> gate = m_gate;
        connect(sink, &QVideoSink::videoFrameChanged, this,
                [gate, sink](const QVideoFrame &frame) { followedFrame(gate, sink, frame); },
                Qt::DirectConnection);
        return;
    }
    // Back to decoding here: the picture of the time asked for last.
    m_held = false;
    m_lastSeek = -1;
    if (m_target >= 0)
        slotIssueSeek();
}

void VideoViewer::setFallback(const QString &source, qint64 ms)
{
    if (m_followed.isNull())
        return;
    m_fbSource = source;
    m_fbMs = qMax<qint64>(0, ms);
    // Following again with a time to fall back on: the stale check counts.
    if (m_heldOutside)
    {
        m_heldOutside = false;
        m_followShown.restart();
    }
}

void VideoViewer::slotStaleCheck()
{
    if (m_followed.isNull() || m_fbSource.isEmpty() || m_fbMs < 0)
        return;
    /* Held from outside (the show plays, the clip's output not open): decode
       nothing here, fallback or not, till asked again (setFallback(),
       showFrameAt(), follow()); the wait starts over then. */
    if (m_heldOutside)
    {
        m_followShown.restart();
        return;
    }
    // Hidden: nothing is shown, so nothing is wrong (and nothing to decode).
    if (!isVisible())
    {
        m_followShown.restart();
        return;
    }
    const bool stale = !m_followShown.isValid() || m_followShown.elapsed() > StaleMs;
    if (!stale)
    {
        if (m_fallback)
        {
            // The output's pictures came back: they are the show's.
            m_fallback = false;
            holdHere();
        }
        return;
    }
    if (!m_fallback)
    {
        m_fallback = true;
        m_held = false;
        setSource(m_fbSource);
    }
    // The time under the playhead now (the same time again sends nothing).
    m_target = m_fbMs;
    if (m_loaded)
        slotIssueSeek();
}

void VideoViewer::hold()
{
    m_heldOutside = true;
    holdHere();
}

void VideoViewer::holdHere()
{
    m_held = true;
    m_fallback = false;
    stopCreeping();
    m_seekGuard->stop();
    m_seekTimer->stop();
    m_seekTo = -1;
    m_lastSeek = -1;
    if (m_player != nullptr && m_player->playbackState() == QMediaPlayer::PlayingState)
    {
        m_player->pause();
        m_player->setPlaybackRate(1.0);
    }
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
    else if (status == QMediaPlayer::EndOfMedia)
    {
        /* Played on to the end: a creep to a time near it went past (the
           GUI thread late to stop it, or a seek guard's creep from there).
           Qt's backends (FFmpeg's, macOS's AVFoundation one) rewind to 0 on
           a pause() at EndOfMedia, which put the clip's first picture up
           for a time at its end, and every seek after it to the same time
           was skipped. A seek first leaves EndOfMedia, so the pause after
           it stays put: the picture of the time asked for (at most the
           last one), and a paused player for the next seek. */
        m_creeping = false;
        m_creepGuard->stop();
        m_seekGuard->stop();    // creeping again would only end here again
        m_player->setPlaybackRate(1.0);
        m_ownPos = -1;          // the next time asked for is a seek
        const qint64 duration = m_player->duration();
        qint64 at = m_seekTo >= 0 ? m_seekTo : duration - EndMarginMs;
        if (duration > 0)
            at = qMin(at, duration - EndMarginMs);
        at = qMax<qint64>(0, at);
        if (m_seekTo >= 0)
            m_seekTo = at;
        m_player->setPosition(at);
        // (A backend that ignored the seek is still at EndOfMedia: left
        // stopped there, not rewound.)
        if (m_player->mediaStatus() != QMediaPlayer::EndOfMedia)
            m_player->pause();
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
    if ((!m_followed.isNull() && !m_fallback) || !frame.isValid())
        return;
    /* The sink's frames come queued from the backend's thread: one of the
       clip shown before may land after the source was cleared (or a still
       put in its place). It is not this source's picture. */
    if (m_source.isEmpty() || m_isPicture)
        return;
    const qint64 pos = frame.startTime() >= 0 ? frame.startTime() / 1000 : m_player->position();
    // The picture asked for came: no playing on. (A late one of the seek
    // or creep before is not it.)
    if (m_seekTo < 0 || (pos >= 0 && qAbs(pos - m_seekTo) <= CreepToleranceMs))
        m_seekGuard->stop();
    /* Some backends seek only to a whole second or a key frame (macOS's
       AVFoundation one, from 1.9 s to 1 s): the rest of the way the paused
       player plays, muted and fast, and stops at the time asked for. */
    if (pos >= 0)
        m_ownPos = pos;
    if (m_seekTo >= 0 && pos >= 0)
    {
        if (m_creeping && pos + CreepToleranceMs >= m_seekTo)
        {
            stopCreeping();
            m_creepStopped = true;
        }
        else if (!m_creeping && m_seekTo - pos > CreepToleranceMs && m_seekTo - pos <= CreepMaxMs)
            startCreeping();
    }
    /* Stopped late: on a busy GUI thread a creep's frames queue up while
       the player plays on, so after the stop come pictures well past the
       time (2.7 s for 2.5 s), and the player is paused there. (Its
       position() is no help: it is updated on this thread's timer, which
       was as late.) Back to the time asked for by a seek, once per seek. */
    if (m_creepStopped && !m_creeping && !m_creepCorrected && m_seekTo >= 0
        && pos - m_seekTo > CreepToleranceMs)
    {
        m_creepCorrected = true;
        m_player->setPosition(m_seekTo);
    }
    convert(frame, true);
}

void VideoViewer::startCreeping()
{
    if (m_creeping || m_held || m_player == nullptr)
        return;
    m_creeping = true;
    m_creepGuard->start();
    m_player->setPlaybackRate(CreepRate);
    m_player->play();
}

void VideoViewer::stopCreeping()
{
    if (!m_creeping)
        return;
    m_creeping = false;
    m_creepGuard->stop();
    if (m_player != nullptr)
    {
        m_player->pause();
        m_player->setPlaybackRate(1.0);
    }
}

void VideoViewer::followedFrame(const std::shared_ptr<FollowGate> &gate, QVideoSink *sink,
                                const QVideoFrame &frame)
{
    // Any thread: the gate's atomics only, until one frame is handed over.
    if (!frame.isValid() || !gate->seen.load())
        return;
    const qint64 now = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch()).count();
    const qint64 last = gate->lastMs.load();
    if (last >= 0 && now - last < FollowIntervalMs)
        return;
    if (gate->handOff.exchange(true))
        return;             // the last one is not taken yet
    gate->lastMs.store(now);
    // Posted to the application (always there), the viewer looked up there.
    QMetaObject::invokeMethod(QCoreApplication::instance(), [gate, sink, frame]()
    {
        gate->handOff.store(false);
        if (!gate->viewer.isNull())
            gate->viewer->followedFrameHere(sink, frame);
    }, Qt::QueuedConnection);
}

void VideoViewer::followedFrameHere(QVideoSink *sink, const QVideoFrame &frame)
{
    GuiClock clock(&m_maxGuiMicros);
    if (sink != m_followed.data())
        return;             // followed no more
    // Decoding here for want of its pictures: the stuck one stays off.
    const qint64 posMs = frame.startTime() >= 0 ? frame.startTime() / 1000 : -1;
    if (m_fallback && posMs >= 0 && posMs == m_followLastPos)
        return;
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
        /* A followed picture counts only when it moves on: an output that
           stalls and hands out its one frame again (the clip's own player
           stuck on its first frame, the playhead running on) is as stale as
           one that hands out none. */
        if (!own && (posMs < 0 || posMs != m_followLastPos))
            m_followShown.restart();
        if (!own)
            m_followLastPos = posMs;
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
