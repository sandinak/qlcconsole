/*
  Q Light Controller Plus
  videofilmstrip.cpp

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

#include <QCoreApplication>
#include <QImageReader>
#include <QVideoSink>
#include <QFileInfo>
#include <QDateTime>
#include <QPainter>
#include <QTimer>
#include <QUrl>

#include <cmath>

#include "videoprovider.h"
#include "videofilmstrip.h"

namespace
{
QUrl urlFor(const QString &source)
{
    return source.contains(QLatin1String("://")) ? QUrl(source) : QUrl::fromLocalFile(source);
}

bool isPicture(const QString &source)
{
    return !source.contains(QLatin1String("://")) && !QImageReader::imageFormat(source).isEmpty();
}

QImage thumbnail(const QImage &image)
{
    if (image.isNull())
        return QImage();
    return image.scaledToHeight(VideoFilmstrip::ThumbHeight, Qt::SmoothTransformation)
                .convertToFormat(QImage::Format_RGB32);
}
}

/*****************************************************************************
 * VideoFilmstrip
 *****************************************************************************/

qreal VideoFilmstrip::aspect() const
{
    for (const QImage &img : m_frames)
        if (!img.isNull() && img.height() > 0)
            return qreal(img.width()) / qreal(img.height());
    return 16.0 / 9.0;
}

QImage VideoFilmstrip::frameAt(qint64 ms) const
{
    if (m_frames.isEmpty())
        return QImage();
    if (m_durationMs <= 0)
        return m_frames.first();
    const int i = int((qBound<qint64>(0, ms, m_durationMs - 1) * m_frames.count()) / m_durationMs);
    return m_frames.value(qBound(0, i, int(m_frames.count()) - 1));
}

int VideoFilmstrip::countFor(qint64 durationMs)
{
    if (durationMs <= 0)
        return 1;
    return qBound(3, int(durationMs / 1000), int(MaxThumbs));
}

qint64 VideoFilmstrip::timeOf(int i, int count, qint64 durationMs)
{
    if (durationMs <= 0 || count <= 0)
        return 0;
    return (qint64(2 * i + 1) * durationMs) / (2 * qint64(count));
}

void VideoFilmstrip::paint(QPainter *painter, const QRectF &target, double msPerPx,
                           const QRectF &clip) const
{
    if (m_frames.isEmpty() || target.height() <= 0 || msPerPx <= 0)
        return;
    const QRectF area = clip.intersected(target);
    if (area.isEmpty())
        return;
    const qreal h = target.height();
    const qreal w = qMax<qreal>(8.0, h * aspect());

    /* Each pass of the file (a looped clip plays it again) starts its own
       row of tiles at its start, as a video editor draws a repeated clip */
    const qreal period = m_durationMs > 0 ? qreal(m_durationMs) / msPerPx : target.width();
    if (period <= 0)
        return;
    painter->save();
    const int firstPass = qMax(0, int(std::floor((area.left() - target.left()) / period)));
    for (int pass = firstPass; ; ++pass)
    {
        const qreal px0 = target.left() + pass * period;
        if (px0 >= area.right() || px0 >= target.right())
            break;
        const QRectF passRect = QRectF(px0, target.top(), period, h).intersected(area);
        if (passRect.isEmpty())
            continue;
        painter->setClipRect(passRect);
        // Only the tiles in sight: the cost follows the visible width.
        const int first = qMax(0, int(std::floor((passRect.left() - px0) / w)));
        const int last = int(std::ceil((passRect.right() - px0) / w));
        for (int k = first; k <= last; ++k)
        {
            const qreal x = px0 + k * w;
            if (x >= passRect.right())
                break;
            const QImage img = frameAt(qint64((k * w + w / 2) * msPerPx));
            if (!img.isNull())
                painter->drawImage(QRectF(x, target.top(), w, h), img);
        }
    }
    painter->restore();
}

/*****************************************************************************
 * FilmstripService
 *****************************************************************************/

FilmstripService *FilmstripService::instance()
{
    static QPointer<FilmstripService> s;
    if (s.isNull())
        s = new FilmstripService(QCoreApplication::instance());
    return s.data();
}

FilmstripService::FilmstripService(QObject *parent)
    : QObject(parent)
{
    m_pool.setMaxThreadCount(1);
    m_guard = new QTimer(this);
    m_guard->setSingleShot(true);
    connect(m_guard, &QTimer::timeout, this, [this]()
    {
        if (m_current.isEmpty())
            return;
        if (!m_loaded)
        {
            finish();               // never loaded: an empty strip, not asked again
            return;
        }
        // No frame at its time: the last one seen, or a gap, and on.
        if (m_lastFrame.isValid())
            takeFrame(m_lastFrame);
        else
            seekNext();
    });
}

FilmstripService::~FilmstripService()
{
    ++m_job;
    m_pool.waitForDone();
}

FilmstripService::StripPtr FilmstripService::lookup(const QString &source) const
{
    const auto it = m_entries.constFind(source);
    return it == m_entries.constEnd() ? StripPtr() : it->strip;
}

FilmstripService::StripPtr FilmstripService::request(const QString &source)
{
    if (source.isEmpty() || VideoProvider::isWaiting(source))
        return StripPtr();
    qint64 size = -1, mtime = -1;
    if (!source.contains(QLatin1String("://")))
    {
        const QFileInfo fi(source);
        if (!fi.exists())
            return StripPtr();
        size = fi.size();
        mtime = fi.lastModified().toMSecsSinceEpoch();
    }
    Entry &e = m_entries[source];
    if (e.pending)
        return StripPtr();
    if (!e.strip.isNull() && e.size == size && e.mtime == mtime)
        return e.strip;
    // New, or the file changed: (re)built.
    e.strip.reset();
    e.size = size;
    e.mtime = mtime;
    e.pending = true;
    m_queue.append(source);
    // Never from inside the caller (a paint, a constructor).
    QTimer::singleShot(0, this, &FilmstripService::startNext);
    return StripPtr();
}

void FilmstripService::startNext()
{
    if (!m_current.isEmpty() || m_queue.isEmpty())
        return;
    m_current = m_queue.takeFirst();
    ++m_job;
    m_building.reset(new VideoFilmstrip);
    m_loaded = false;
    m_index = -1;
    m_wantMs = -1;
    m_converting = 0;
    m_lastFrame = QVideoFrame();

    if (isPicture(m_current))
    {
        // A still: one thumbnail, read and scaled on the worker.
        const QString source = m_current;
        const quint64 job = m_job;
        QPointer<FilmstripService> self(this);
        m_pool.start([self, source, job]()
        {
            QImageReader reader(source);
            reader.setAutoTransform(true);
            const QImage img = thumbnail(reader.read());
            QMetaObject::invokeMethod(QCoreApplication::instance(), [self, job, img]()
            {
                if (self.isNull() || job != self->m_job)
                    return;
                if (!img.isNull())
                    self->m_building->m_frames = { img };
                self->finish();
            }, Qt::QueuedConnection);
        });
        return;
    }

    if (m_player == nullptr)
    {
        /* Muted: no audio output is set. Its frames come to the sink on
           whatever thread the backend hands them out; queued here. */
        m_player = new QMediaPlayer(this);
        m_sink = new QVideoSink(this);
        m_player->setVideoSink(m_sink);
        connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &FilmstripService::slotMediaStatus);
        connect(m_sink, &QVideoSink::videoFrameChanged, this, &FilmstripService::slotFrame,
                Qt::QueuedConnection);
    }
    m_guard->start(LoadGuardMs);
    m_player->setSource(urlFor(m_current));
}

void FilmstripService::slotMediaStatus(QMediaPlayer::MediaStatus status)
{
    if (m_current.isEmpty())
        return;
    switch (status)
    {
        case QMediaPlayer::LoadedMedia:
        case QMediaPlayer::BufferedMedia:
            if (!m_loaded && m_index < 0)
            {
                m_loaded = true;
                const qint64 duration = qMax<qint64>(0, m_player->duration());
                m_building->m_durationMs = duration;
                m_building->m_frames.resize(VideoFilmstrip::countFor(duration));
                seekNext();
            }
        break;
        case QMediaPlayer::InvalidMedia:
            finish();
        break;
        case QMediaPlayer::EndOfMedia:
            // Played off its end before the time: what was seen last.
            if (m_loaded && m_index >= 0 && m_index < m_building->count())
            {
                if (m_lastFrame.isValid())
                    takeFrame(m_lastFrame);
                else
                    seekNext();
            }
        break;
        default:
        break;
    }
}

void FilmstripService::seekNext()
{
    ++m_index;
    m_lastFrame = QVideoFrame();
    const int count = m_building->count();
    if (m_index >= count)
    {
        m_guard->stop();
        m_player->pause();
        if (m_converting == 0)
            finish();
        return;
    }
    m_wantMs = VideoFilmstrip::timeOf(m_index, count, m_building->m_durationMs);
    /* Seek, then play (muted, fast) to the time: every backend gives
       frames while playing, not all of them after a paused seek, and a
       seek may land short of the time (a key frame). */
    m_player->setPosition(m_wantMs);
    m_player->setPlaybackRate(2.0);
    m_player->play();
    m_guard->start(FrameGuardMs);
}

void FilmstripService::slotFrame(const QVideoFrame &frame)
{
    if (m_current.isEmpty() || !m_loaded || m_index < 0 || m_index >= m_building->count()
        || !frame.isValid())
        return;
    m_lastFrame = frame;
    const qint64 at = frame.startTime() >= 0 ? frame.startTime() / 1000 : m_player->position();
    // A frame still on its way from the time before is not this one's.
    const qint64 spacing = m_building->m_durationMs / qMax(1, m_building->count());
    const qint64 slack = qMin<qint64>(300, spacing / 2);
    if (at >= m_wantMs - slack)
        takeFrame(frame);
}

void FilmstripService::takeFrame(const QVideoFrame &frame)
{
    m_guard->stop();
    const int index = m_index;
    const quint64 job = m_job;
    ++m_converting;
    QPointer<FilmstripService> self(this);
    // Converted and scaled on the worker, never on the GUI thread.
    m_pool.start([self, frame, index, job]()
    {
        QVideoFrame f(frame);
        const QImage img = thumbnail(f.toImage());
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, job, index, img]()
        {
            if (!self.isNull())
                self->frameConverted(job, index, img);
        }, Qt::QueuedConnection);
    });
    seekNext();
}

void FilmstripService::frameConverted(quint64 job, int index, const QImage &image)
{
    if (job != m_job || m_building.isNull())
        return;
    --m_converting;
    if (index >= 0 && index < m_building->count())
        m_building->m_frames[index] = image;
    if (m_index >= m_building->count() && m_converting == 0)
        finish();
}

void FilmstripService::finish()
{
    if (m_current.isEmpty())
        return;
    m_guard->stop();
    if (m_player != nullptr)
    {
        m_player->stop();
        m_player->setSource(QUrl());
    }
    // A gap (no frame at its time) takes its neighbour's picture.
    QVector<QImage> &frames = m_building->m_frames;
    QImage last;
    for (int i = 0; i < frames.count(); ++i)
    {
        if (frames.at(i).isNull())
            frames[i] = last;
        else
            last = frames.at(i);
    }
    last = QImage();
    for (int i = int(frames.count()) - 1; i >= 0; --i)
    {
        if (frames.at(i).isNull())
            frames[i] = last;
        else
            last = frames.at(i);
    }
    if (!frames.isEmpty() && frames.first().isNull())
        frames.clear();             // no picture at all

    const QString done = m_current;
    Entry &e = m_entries[done];
    e.strip = m_building;
    e.pending = false;
    m_building.reset();
    m_current.clear();
    m_converting = 0;
    ++m_job;
    ++m_builds;
    emit ready(done);
    QTimer::singleShot(0, this, &FilmstripService::startNext);
}
