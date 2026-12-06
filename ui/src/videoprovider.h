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

#include "video.h"

class Doc;
class QVideoWidget;
class QVideoSink;

class VideoWidget final : public QObject
{
    Q_OBJECT

public:
    VideoWidget(Video *video, QObject *parent = NULL);

    /** The sink of the audience's picture while it plays, else null: the
     *  Shows viewer copies frames from it (it never changes the output) */
    QVideoSink *playingSink() const;

    /** Its audience window is on show (the screen the video is set to) */
    bool audienceShown() const;

protected slots:
    void slotSourceUrlChanged(QString url);
    void slotTotalTimeChanged(qint64 duration);
    void slotStatusChanged(QMediaPlayer::MediaStatus status);
    void slotMetaDataChanged();
    void slotPlaybackVideo();
    void slotSetPause(bool enable);
    void slotStopVideo();
    void slotBrightnessVolumeAdjust(qreal value);

private:
    int getScreenCount();

protected:
    /** reference to the actual Video Function */
    Video *m_video;
    /** output interface to render video data */
    QMediaPlayer *m_videoPlayer;
    /** Qt widget that actually displays the video */
    QVideoWidget *m_videoWidget;
    QAudioOutput *m_audioOutput;
    /** Inline (VideoProvider::setInline()): the frames go here, never to
     *  the audience window; the viewer follows it */
    QVideoSink *m_inlineSink = nullptr;
    bool m_playingInline = false;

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

    /** Rehearse (board Q445): while on, a video that starts plays inline
     *  -- its frames to the Shows viewer only, never to the audience
     *  screen. One that is playing when it changes keeps where it is
     *  until it next starts. */
    static void setInline(bool on);
    static bool isInline();
    /** Video @p id's audience window is on show */
    static bool audienceShown(quint32 id);

protected slots:
    void slotFunctionAdded(quint32 id);
    void slotFunctionRemoved(quint32 id);

private:
    static VideoProvider *s_instance;
    static bool s_inline;
    Doc *m_doc;
    QHash<quint32, VideoWidget *> m_videoMap;
};

#endif // VIDEOPROVIDER_H
