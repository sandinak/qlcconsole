/*
  Q Light Controller Plus
  videoprovider.h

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

#ifndef VIDEOPROVIDER_H
#define VIDEOPROVIDER_H

#include <QMediaPlayer>
#include <QObject>
#include <QHash>
#include <QPointer>
#include <QWidget>

#include "video.h"

class Track;

class Doc;
class QVideoWidget;
class QVideoSink;

class VideoWidget final : public QObject
{
    Q_OBJECT

public:
    VideoWidget(Video *video, QObject *parent = NULL);

    /** The sink of the clip's picture while it plays, else null: the
     *  Shows viewer copies frames from it (it never changes the output).
     *  An Operate track's: the audience window's; Build's and Train's: its
     *  own headless one. */
    QVideoSink *playingSink() const;

    /** Whether the picture goes to the audience window (an Operate
     *  track) rather than only to the Shows viewer (Build, Train) */
    bool toScreen() const { return m_toScreen; }

    /** The audience window (tests) */
    QVideoWidget *outputWidget() const { return m_videoWidget; }

    /** Its player is playing (tests) */
    bool isPlaying() const;

    /** Stopped but still loaded (paused), so a start shows its first frame
     *  at once rather than after reopening the media (tests) */
    bool isWarm() const;

    /** Its sound is cut: a muted or solo-silenced video track plays on with
     *  no sound (Video::isSoundMuted()) */
    bool soundMuted() const;

signals:
    /** It started or stopped playing, or its picture moved (screen or
     *  viewer only) */
    void outputChanged(quint32 id);

protected slots:
    void slotSourceUrlChanged(QString url);
    void slotTotalTimeChanged(qint64 duration);
    void slotStatusChanged(QMediaPlayer::MediaStatus status);
    void slotMetaDataChanged();
    void slotPlaybackVideo();
    void slotSetPause(bool enable);
    void slotStopVideo();
    void slotBrightnessVolumeAdjust(qreal value);
    void slotSoundMuted(bool muted);

public:
    /** The picture to where its track's mode says now (a mode changed while
     *  it plays) */
    void reroute();
    /** Where @p video's picture goes: its track's mode (Q444 B; a running
     *  show's track first). A clip on no track (a cue list's, a VC
     *  button's) goes to its screen, as it always has. */
    static bool routesToScreen(Video *video);
    /** The track @p video is placed on (a running show's first), or null */
    static Track *trackOf(Video *video);
    /** The screen set on @p video isn't there (a projector unplugged, or
     *  the show open at home). Its picture then plays in a small window
     *  beside the console, never full screen or on top of it. */
    static bool screenMissing(const Video *video);
    /** A screen was plugged in or out: a picture on show moves to its own
     *  screen, or off the console */
    void screensChanged();
    /** Open the stream a show being opened left for later, if there is one */
    void openWaiting();
    bool isWaiting() const { return !m_waiting.isEmpty(); }

private:
    /** Play @p source (a file, or an address) from now on */
    void setSource(const QString &source);
    int getScreenCount();
    /** The picture to the audience window (true) or only to the headless
     *  sink the Shows viewer follows (false) */
    void route(bool toScreen);
    /** Show the audience window on the clip's screen, as set on the clip,
     *  without taking the focus from the window that has it */
    void showOnScreen();
    /** The audience window activated: the focus back where it was */
    bool eventFilter(QObject *obj, QEvent *event) override;

protected:
    /** reference to the actual Video Function */
    Video *m_video;
    /** output interface to render video data */
    QMediaPlayer *m_videoPlayer;
    /** Qt widget that actually displays the video */
    QVideoWidget *m_videoWidget;
    QAudioOutput *m_audioOutput;
    /** Design's output: frames for the Shows viewer only, no window */
    QVideoSink *m_designSink;
    bool m_toScreen;
    /** On show in the small window (screenMissing()) */
    bool m_standingIn = false;
    /** The window that had the keyboard when the audience window showed */
    QPointer<QWidget> m_focusReturn;
    /** A stream not opened yet (openWaiting()) */
    QUrl m_waiting;

private:
    FunctionParent functionParent() const;
};

class VideoProvider final : public QObject
{
    Q_OBJECT
public:
    VideoProvider(Doc *doc, QObject *parent);
    ~VideoProvider();

    /** The playing output's frames of video @p id (VideoWidget::playingSink()),
     *  null when it isn't playing or there is no provider */
    static QVideoSink *outputSink(quint32 id);

    /** The one provider (null: none, as in most tests) */
    static VideoProvider *instance() { return s_instance; }

    /** The clips playing now (an output open, to the screen or the viewer) */
    QList<quint32> playingIds() const;

    /** Every playing clip to where its track's mode says now */
    void reroute();

    /** Rehearse (board Q445): while on, every clip plays in the Shows
     *  viewer only, whatever its track's mode -- never the audience
     *  screen (routesToScreen() is false); a playing one moves at once */
    static void setInline(bool on);
    static bool isInline();
    /** Video @p id's audience window is on show */
    static bool audienceShown(quint32 id);

    /** Whether @p source is a stream of a show just opened that waits for
     *  Operate or its first play: nothing else opens it before then either */
    static bool isWaiting(const QString &source);

    /** The clip's output (tests) */
    VideoWidget *widget(quint32 id) const { return m_videoMap.value(id, nullptr); }

signals:
    /** A clip started or stopped playing, or its picture moved */
    void outputChanged(quint32 id);

protected slots:
    void slotFunctionAdded(quint32 id);
    void slotFunctionRemoved(quint32 id);

private:
    /** Screens come and go in twos (one resized is out and in): once, after */
    void queueScreensChanged();
    bool m_screensQueued = false;
    static VideoProvider *s_instance;
    static bool s_inline;
    Doc *m_doc;
    QHash<quint32, VideoWidget *> m_videoMap;
};

#endif // VIDEOPROVIDER_H
