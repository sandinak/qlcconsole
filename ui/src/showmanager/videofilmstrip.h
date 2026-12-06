/*
  Q Light Controller Plus
  videofilmstrip.h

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

#ifndef VIDEOFILMSTRIP_H
#define VIDEOFILMSTRIP_H

#include <QSharedPointer>
#include <QMediaPlayer>
#include <QVideoFrame>
#include <QThreadPool>
#include <QStringList>
#include <QPointer>
#include <QVector>
#include <QObject>
#include <QImage>
#include <QHash>

#include "qlcui_export.h"

class QVideoSink;
class QPainter;
class QTimer;

/** @addtogroup ui_functions
 * @{
 */

/**
 * The thumbnails of a video file along its length, as a video editor's
 * timeline shows them: a few small pictures, evenly spread (the n-th taken
 * at (n + 0.5) / count of the file's length). A picture file has one.
 */
class QLC_UI_EXPORT VideoFilmstrip
{
public:
    VideoFilmstrip() = default;

    bool isEmpty() const { return m_frames.isEmpty(); }
    int count() const { return int(m_frames.count()); }
    /** The file's length (ms); 0: a still */
    qint64 durationMs() const { return m_durationMs; }
    /** Width over height of a thumbnail */
    qreal aspect() const;
    QImage frame(int i) const { return m_frames.value(i); }
    /** The thumbnail nearest @p ms of the file */
    QImage frameAt(qint64 ms) const;

    /** Draw thumbnails side by side into @p target (its left edge is the
     *  file's time 0, one pixel is @p msPerPx; past the file's end it starts
     *  over, as a looped clip does), only those inside @p clip. The cost
     *  follows the visible width, not the clip's length. */
    void paint(QPainter *painter, const QRectF &target, double msPerPx, const QRectF &clip) const;

    /** How many thumbnails a file of @p durationMs gets */
    static int countFor(qint64 durationMs);
    /** The file time (ms) of thumbnail @p i of @p count */
    static qint64 timeOf(int i, int count, qint64 durationMs);
    /** A thumbnail's height (px; drawn at most this high on a 2x screen) */
    enum { ThumbHeight = 90, MaxThumbs = 40 };

private:
    friend class FilmstripService;
    QVector<QImage> m_frames;
    qint64 m_durationMs = 0;
};

/**
 * Builds the filmstrips of video files, one file at a time, and keeps them
 * in memory by path (dropped when the file's size or modification time
 * changes). The file is decoded by a muted player of its own (the media
 * backend's threads), the frames converted and scaled on a worker thread:
 * the GUI thread only asks for times and hands frames on. ready() comes on
 * the GUI thread when a file's strip is done.
 */
class QLC_UI_EXPORT FilmstripService final : public QObject
{
    Q_OBJECT

public:
    typedef QSharedPointer<const VideoFilmstrip> StripPtr;

    static FilmstripService *instance();
    ~FilmstripService();

    /** The ready strip of @p source (a path or a URL), else null and it is
     *  queued (or already being built) */
    StripPtr request(const QString &source);
    /** The strip of @p source if it is ready; never starts anything (safe
     *  from paint()) */
    StripPtr lookup(const QString &source) const;

    /** Files built so far (tests) */
    int builds() const { return m_builds; }
    /** Nothing queued or being built (tests) */
    bool idle() const { return m_current.isEmpty() && m_queue.isEmpty(); }

    /** A thumbnail with no frame this long after its seek takes the last
     *  frame seen (or none), and the next goes on */
    enum { FrameGuardMs = 3000, LoadGuardMs = 10000 };

signals:
    void ready(const QString &source);

private slots:
    void slotMediaStatus(QMediaPlayer::MediaStatus status);
    void slotFrame(const QVideoFrame &frame);

private:
    explicit FilmstripService(QObject *parent = nullptr);
    void startNext();
    void seekNext();
    void takeFrame(const QVideoFrame &frame);
    void finish();
    void frameConverted(quint64 job, int index, const QImage &image);

    struct Entry
    {
        StripPtr strip;
        qint64 size = -1;
        qint64 mtime = -1;
        bool pending = false;
    };
    QHash<QString, Entry> m_entries;
    QStringList m_queue;

    QMediaPlayer *m_player = nullptr;
    QVideoSink *m_sink = nullptr;
    QTimer *m_guard = nullptr;
    QThreadPool m_pool;

    /** The file being built */
    QString m_current;
    quint64 m_job = 0;
    QSharedPointer<VideoFilmstrip> m_building;
    int m_index = -1;           //!< the thumbnail being waited for
    qint64 m_wantMs = -1;       //!< ... its file time
    bool m_loaded = false;
    int m_converting = 0;
    QVideoFrame m_lastFrame;
    int m_builds = 0;
};

/** @} */

#endif
