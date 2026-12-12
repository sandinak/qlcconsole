/*
  Q Light Controller Plus
  videoviewer.h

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

#ifndef VIDEOVIEWER_H
#define VIDEOVIEWER_H

#include <QMediaPlayer>
#include <QVideoFrame>
#include <QVideoSink>
#include <QElapsedTimer>
#include <QThreadPool>
#include <QPointer>
#include <QWidget>
#include <QImage>
#include <atomic>
#include <memory>

#include "qlcui_export.h"


class QTimer;

/** @addtogroup ui_shows
 * @{
 */

/**
 * A preview of a video file: the frame at a time, for a playhead that
 * stands, jumps or is dragged (docs/features/shows.md, "The viewer").
 *
 * It never makes the audience's picture. Two ways to get a frame:
 *  - showFrameAt(): its own muted player, paused, seeks there. Seeks are
 *    throttled and the latest wins, so a drag stays smooth.
 *  - follow(): while the clip plays, the frames its own output already
 *    decodes are copied here, so playing costs no second decode.
 * Frames are converted and scaled on a worker thread, never on the GUI
 * thread that also paints the audience's video.
 *
 * Qt only, no show model: the Shows tab's Viewer uses it, and a later
 * video pane (docs/design/REHEARSAL_VIDEO.md) can.
 */
class QLC_UI_EXPORT VideoViewer final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(VideoViewer)

public:
    explicit VideoViewer(QWidget *parent = nullptr);
    ~VideoViewer();

    /** The file (a path or a URL) to show; empty: none. A picture is shown
     *  as it is. The same source again changes nothing. */
    void setSource(const QString &source);
    QString source() const { return m_source; }

    /** Show the frame at @p ms of the source (decoded here; throttled) */
    void showFrameAt(qint64 ms);

    /** Show the frames @p sink receives (a playing output) instead of
     *  decoding here; nullptr: back to decoding here. */
    void follow(QVideoSink *sink);
    QVideoSink *following() const { return m_followed.data(); }

    /** While following: the clip and the time in it the picture should show
     *  (set again as the playhead moves). When the followed output's frames
     *  stop reaching the screen -- none come, or none can be converted --
     *  for StaleMs, the viewer decodes this time here, as when stopped,
     *  until they come again. A picture that stands still while the
     *  playhead moves is worse than a second decode. */
    void setFallback(const QString &source, qint64 ms);
    /** Decoding here for want of the followed output's frames */
    bool fallingBack() const { return m_fallback; }

    /** Decode nothing here until the next showFrameAt() or follow(nullptr)
     *  (a show playing, its output not open yet): the own player pauses
     *  where it is, the seek asked for is dropped and none is sent, even
     *  when the source finishes loading meanwhile; the picture stays. */
    void hold();
    /** Held by hold() (not by following): the fallback stays off. */
    bool heldOutside() const { return m_heldOutside; }

    /** The quiet line shown when there is no picture ("No video under the
     *  playhead") */
    void setMessage(const QString &text);
    QString message() const { return m_message; }

    /** A line over the picture's foot: what is shown */
    void setCaption(const QString &text);
    QString caption() const { return m_caption; }

    /** The picture on show now (scaled to the viewer); null: none */
    QImage frame() const { return m_image; }
    /** Pictures put on show so far */
    int framesShown() const { return m_framesShown; }
    /** The source time (ms) of the last frame decoded here; -1: none */
    qint64 framePosition() const { return m_framePosition; }
    /** The most GUI-thread time one frame took here, in microseconds
     *  (the conversion runs on a worker: this is the hand-off and paint) */
    qint64 maxGuiMicros() const { return m_maxGuiMicros; }
    /** Why the source could not be shown (empty: it can) */
    QString error() const { return m_error; }

    /** At most this often a followed output's frame is shown, and a seek
     *  sent while the playhead is dragged (ms). An enum, not a static
     *  member: those bound to a reference fail to link on Windows. */
    enum { FollowIntervalMs = 66, SeekIntervalMs = 40, StaleMs = 600, StaleCheckMs = 200 };
    /** A time asked for more than CreepToleranceMs and at most CreepMaxMs
     *  after the frame shown (or after where a seek landed) is played on
     *  to at CreepRate (muted), and the player stops there */
    enum { CreepToleranceMs = 60, CreepMaxMs = 2500, CreepRate = 4 };
    /** A seek that brings no picture in this long plays on to its time */
    enum { SeekGuardMs = 1000 };
    /** A time past the end is shown this far before it: a seek to its very
     *  end gives some backends (Linux's FFmpeg one) its first frame */
    enum { EndMarginMs = 120 };

signals:
    /** A new picture is on show */
    void frameShown();
    /** The source could not be loaded (error()) */
    void sourceFailed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

private slots:
    void slotOwnFrame(const QVideoFrame &frame);
    void slotMediaStatus(QMediaPlayer::MediaStatus status);
    void slotError(QMediaPlayer::Error error, const QString &text);
    void slotIssueSeek();
    void slotStaleCheck();

private:
    void ensurePlayer();
    /** A still, read and scaled on the worker */
    void loadPicture();
    /** What the followed output's thread reads: shared, so it outlives the
     *  viewer while a frame is on its way */
    struct FollowGate;
    /** A frame of the followed output, on the thread it came on */
    static void followedFrame(const std::shared_ptr<FollowGate> &gate, QVideoSink *sink,
                              const QVideoFrame &frame);
    /** ... and on the GUI thread, if it is still followed */
    void followedFrameHere(QVideoSink *sink, const QVideoFrame &frame);
    void startCreeping();
    void stopCreeping();
    /** hold() without marking it an outside hold (following, or its frames back). */
    void holdHere();
    void clearPicture();
    /** Hand @p frame to the worker (one at a time; the latest waits) */
    void convert(const QVideoFrame &frame, bool own);
    void startConversion(const QVideoFrame &frame, bool own);
    void conversionDone(const QImage &image, quint64 generation, qint64 posMs, bool own);

private:
    QString m_source;
    bool m_isPicture = false;
    QString m_message;
    QString m_caption;
    QString m_error;

    QMediaPlayer *m_player = nullptr;
    QVideoSink *m_sink = nullptr;
    bool m_loaded = false;
    QTimer *m_seekTimer = nullptr;
    qint64 m_target = -1;       //!< the time asked for
    qint64 m_lastSeek = -1;     //!< the time last asked of the player
    qint64 m_seekTo = -1;       //!< ... in the source (clamped to its end)
    bool m_creeping = false;    //!< playing on from a short seek
    bool m_creepStopped = false;   //!< a creep reached m_seekTo (late frames may follow)
    bool m_creepCorrected = false; //!< ... and one past it was sought back
    bool m_held = false;        //!< hold(): no seek, no creep till asked again
    bool m_heldOutside = false; //!< hold() from outside: no fallback decode either
    qint64 m_ownPos = -1;       //!< the time of the last frame decoded here

    QPointer<QVideoSink> m_followed;
    /** What the followed output does not show: decode it here (setFallback()) */
    QString m_fbSource;
    qint64 m_fbMs = -1;
    bool m_fallback = false;
    QTimer *m_staleTimer = nullptr;
    QElapsedTimer m_followShown;    //!< since the last followed picture reached the screen
    qint64 m_followLastPos = -1;    //!< the time of the last followed picture shown
    std::shared_ptr<FollowGate> m_gate;
    QTimer *m_creepGuard = nullptr;
    QTimer *m_seekGuard = nullptr;

    QImage m_image;
    int m_framesShown = 0;
    qint64 m_framePosition = -1;
    qint64 m_maxGuiMicros = 0;

    /** One conversion at a time; the newest frame waits for it */
    QThreadPool m_pool;
    bool m_converting = false;
    QVideoFrame m_pending;
    bool m_pendingOwn = false;
    /** Bumped when the source or the followed output changes: a picture
     *  from before is dropped */
    quint64 m_generation = 0;
};

/** @} */

#endif
