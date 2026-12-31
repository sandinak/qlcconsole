/*
  Q Light Controller Plus
  videoprovider.cpp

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

#include <QVersionNumber>
 #include <QMediaMetaData>
 #include <QAudioOutput>
#include <QApplication>
#include <QMediaPlayer>
#include <QVideoWidget>
#include <QVideoSink>
#include <QScreen>
#include <QPointer>
#include <QTimer>

#include "videoprovider.h"
#include "showfunction.h"
#include "qlcfile.h"
#include "track.h"
#include "show.h"
#include "doc.h"

VideoProvider *VideoProvider::s_instance = NULL;

VideoProvider::VideoProvider(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    Q_ASSERT(doc != NULL);
    s_instance = this;
    connect(m_doc, SIGNAL(functionAdded(quint32)),
            this, SLOT(slotFunctionAdded(quint32)));
    connect(m_doc, SIGNAL(functionRemoved(quint32)),
            this, SLOT(slotFunctionRemoved(quint32)));
    connect(qApp, &QGuiApplication::screenAdded, this, &VideoProvider::queueScreensChanged);
    connect(qApp, &QGuiApplication::screenRemoved, this, &VideoProvider::queueScreensChanged);
    connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode mode)
    {
        if (mode != Doc::Operate)
            return;
        // Ready before its cue: a stream takes a moment to open.
        for (VideoWidget *vw : std::as_const(m_videoMap))
            vw->openWaiting();
    });
}

void VideoProvider::queueScreensChanged()
{
    if (m_screensQueued)
        return;
    m_screensQueued = true;
    QTimer::singleShot(200, this, [this]()
    {
        m_screensQueued = false;
        for (VideoWidget *vw : std::as_const(m_videoMap))
            vw->screensChanged();
    });
}

VideoProvider::~VideoProvider()
{
    if (s_instance == this)
        s_instance = NULL;
    m_videoMap.clear();
}

QVideoSink *VideoProvider::outputSink(quint32 id)
{
    if (s_instance == NULL)
        return NULL;
    VideoWidget *vw = s_instance->m_videoMap.value(id, NULL);
    return vw != NULL ? vw->playingSink() : NULL;
}

bool VideoProvider::s_inline = false;

void VideoProvider::setInline(bool on)
{
    if (on == s_inline)
        return;
    s_inline = on;
    if (s_instance != NULL)
        s_instance->reroute();
}

bool VideoProvider::isInline()
{
    return s_inline;
}

bool VideoProvider::audienceShown(quint32 id)
{
    if (s_instance == NULL)
        return false;
    VideoWidget *vw = s_instance->m_videoMap.value(id, NULL);
    return vw != NULL && vw->outputWidget() != NULL && vw->outputWidget()->isVisible();
}

bool VideoProvider::isWaiting(const QString &source)
{
    if (s_instance == NULL || !source.contains(QLatin1String("://")))
        return false;
    for (auto it = s_instance->m_videoMap.constBegin(); it != s_instance->m_videoMap.constEnd(); ++it)
    {
        Video *video = qobject_cast<Video *>(s_instance->m_doc->function(it.key()));
        if (video != NULL && it.value()->isWaiting() && video->sourceUrl() == source)
            return true;
    }
    return false;
}

void VideoProvider::reroute()
{
    for (VideoWidget *vw : std::as_const(m_videoMap))
        vw->reroute();
}

QList<quint32> VideoProvider::playingIds() const
{
    QList<quint32> ids;
    for (auto it = m_videoMap.constBegin(); it != m_videoMap.constEnd(); ++it)
        if (it.value()->playingSink() != NULL)
            ids << it.key();
    return ids;
}

void VideoProvider::slotFunctionAdded(quint32 id)
{
    Function *func = m_doc->function(id);
    if (func == NULL)
        return;

    if (func->type() == Function::VideoType)
    {
        VideoWidget *vWidget = new VideoWidget(qobject_cast<Video *>(func));
        m_videoMap[id] = vWidget;
        connect(vWidget, &VideoWidget::outputChanged, this, &VideoProvider::outputChanged);
    }
}

void VideoProvider::slotFunctionRemoved(quint32 id)
{
    if (m_videoMap.contains(id))
    {
        VideoWidget *vw = m_videoMap.take(id);
        delete vw;
    }
}

/*********************************************************************
 * VideoWidget class implementation
 *********************************************************************/

VideoWidget::VideoWidget(Video *video, QObject *parent)
    : QObject(parent)
    , m_video(video)
    , m_videoPlayer(NULL)
    , m_videoWidget(NULL)
    , m_designSink(NULL)
    , m_toScreen(true)
{
    Q_ASSERT(video != NULL);

    m_videoPlayer = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_videoPlayer->setAudioOutput(m_audioOutput);
    m_videoPlayer->moveToThread(QCoreApplication::instance()->thread());

    if (QLCFile::getQtRuntimeVersion() >= 50700 && m_videoWidget == NULL)
    {
        m_videoWidget = new QVideoWidget;
        m_videoWidget->setStyleSheet("background-color:black;");
        /* The audience window never takes the keyboard from the main
           window: the operator's GO keys keep working while it plays. */
        m_videoWidget->setAttribute(Qt::WA_ShowWithoutActivating);
        m_videoWidget->installEventFilter(this);
        m_videoPlayer->setVideoOutput(m_videoWidget);
    }
    // Design: the picture goes only here, and the Shows viewer follows it.
    m_designSink = new QVideoSink(this);

    connect(m_videoPlayer, SIGNAL(mediaStatusChanged(QMediaPlayer::MediaStatus)),
            this, SLOT(slotStatusChanged(QMediaPlayer::MediaStatus)));
    connect(m_videoPlayer, SIGNAL(metaDataChanged()),
            this, SLOT(slotMetaDataChanged()));
    connect(m_videoPlayer, SIGNAL(durationChanged(qint64)),
            this, SLOT(slotTotalTimeChanged(qint64)));
    // Playing or not: the Shows viewer follows it or lets it go.
    connect(m_videoPlayer, &QMediaPlayer::playbackStateChanged, this,
            [this]() { emit outputChanged(m_video->id()); });

    connect(m_video, SIGNAL(sourceChanged(QString)),
            this, SLOT(slotSourceUrlChanged(QString)));
    connect(m_video, SIGNAL(requestPlayback()),
            this, SLOT(slotPlaybackVideo()));
    connect(m_video, SIGNAL(requestPause(bool)),
            this, SLOT(slotSetPause(bool)));
    connect(m_video, SIGNAL(requestStop()),
            this, SLOT(slotStopVideo()));
    connect(m_video, SIGNAL(requestBrightnessVolumeAdjust(qreal)),
            this, SLOT(slotBrightnessVolumeAdjust(qreal)));
    // Set on the timer thread: queued to this one.
    connect(m_video, &Video::soundMutedChanged, this, &VideoWidget::slotSoundMuted,
            Qt::QueuedConnection);

    setSource(m_video->sourceUrl());
}

void VideoWidget::setSource(const QString &source)
{
    const QUrl url = source.contains("://") ? QUrl(source) : QUrl::fromLocalFile(source);
    /* Setting it opens it. A show being opened, in Design, doesn't call on
       other computers by itself: a stream waits for Operate, or for its
       first play. */
    const Doc *doc = m_video->doc();
    if (!url.isLocalFile() && doc != NULL && doc->loadStatus() == Doc::Loading && doc->mode() == Doc::Design)
    {
        m_waiting = url;
        m_videoPlayer->setSource(QUrl());
        return;
    }
    m_waiting.clear();
    m_videoPlayer->setSource(url);
    qDebug() << "Video source URL:" << url;
}

void VideoWidget::openWaiting()
{
    if (m_waiting.isEmpty())
        return;
    const QUrl url = m_waiting;
    m_waiting.clear();
    m_videoPlayer->setSource(url);
}

QVideoSink *VideoWidget::playingSink() const
{
    if (m_videoPlayer == NULL || m_videoPlayer->playbackState() != QMediaPlayer::PlayingState)
        return NULL;
    if (!m_toScreen)
        return m_designSink;
    return m_videoWidget != NULL ? m_videoWidget->videoSink() : NULL;
}

void VideoWidget::route(bool toScreen)
{
    if (toScreen == m_toScreen)
        return;
    m_toScreen = toScreen;
    if (toScreen)
    {
        if (m_videoWidget != NULL)
            m_videoPlayer->setVideoOutput(m_videoWidget);
        return;
    }
    m_videoPlayer->setVideoSink(m_designSink);
    if (m_videoWidget != NULL && m_videoWidget->isVisible())
    {
        if (m_videoWidget->isFullScreen())
            m_videoWidget->setFullScreen(false);
        m_videoWidget->hide();
    }
}

Track *VideoWidget::trackOf(Video *video)
{
    if (video == NULL || video->doc() == NULL)
        return NULL;
    Track *found = NULL;
    for (Function *f : video->doc()->functionsByType(Function::ShowType))
    {
        Show *show = qobject_cast<Show *>(f);
        if (show == NULL)
            continue;
        for (Track *t : show->tracks())
        {
            for (ShowFunction *sf : t->showFunctions())
            {
                if (sf->functionID() != video->id())
                    continue;
                if (show->isRunning())
                    return t;
                if (found == NULL)
                    found = t;
            }
        }
    }
    return found;
}

bool VideoWidget::routesToScreen(Video *video)
{
    // A rehearsal (Rehearse, Q445): the viewer only, whatever the mode.
    if (VideoProvider::isInline())
        return false;
    Track *t = trackOf(video);
    if (t == NULL)
        return true;
    switch (t->playMode())
    {
        case Track::PlayOperate:
            return true;
        case Track::PlayTrain:
            /* Train plays here as Build does; Rehearse (Q445 A) calls the
               cues of a Show's Train tracks (ShowManager::rehearsalFilter()). */
        case Track::PlayBuild:
        default:
            return false;
    }
}

void VideoWidget::reroute()
{
    if (m_videoPlayer == NULL || m_videoPlayer->playbackState() != QMediaPlayer::PlayingState)
        return;
    const bool toScreen = routesToScreen(m_video);
    if (toScreen == m_toScreen)
        return;
    route(toScreen);
    if (toScreen)
        showOnScreen();
    emit outputChanged(m_video->id());
}

void VideoWidget::slotSourceUrlChanged(QString url)
{
    setSource(url);
}

void VideoWidget::slotTotalTimeChanged(qint64 duration)
{
    qDebug() << "Video duration: " << duration;
    m_video->setTotalDuration(duration);
}

void VideoWidget::slotStatusChanged(QMediaPlayer::MediaStatus status)
{
    qDebug() << Q_FUNC_INFO << status;
    switch (status)
    {
        case QMediaPlayer::NoMedia:
        case QMediaPlayer::LoadedMedia:
        case QMediaPlayer::BufferingMedia:
        case QMediaPlayer::BufferedMedia:
            //setStatusInfo(QString());
        break;
        case QMediaPlayer::LoadingMedia:
            //setStatusInfo(tr("Loading..."));
        break;
        case QMediaPlayer::StalledMedia:
            //setStatusInfo(tr("Media Stalled"));
        break;
        case QMediaPlayer::EndOfMedia:
        {
            if (m_videoPlayer != NULL)
                m_videoPlayer->stop();

            if (m_video->runOrder() == Video::Loop)
            {
                m_videoPlayer->play();
                break;
            }

            if (m_videoWidget != NULL)
                m_videoWidget->hide();

            m_video->stop(functionParent());
            emit outputChanged(m_video->id());
            break;
        }
        default:
        case QMediaPlayer::InvalidMedia:
            //displayErrorMessage();
        break;
    }
}

void VideoWidget::slotMetaDataChanged()
{
    if (m_video == NULL)
        return;

    QMediaMetaData md = m_videoPlayer->metaData();
    foreach (QMediaMetaData::Key k, md.keys())
    {
        qDebug() << "[Metadata]" << md.metaDataKeyToString(k) << ":" << md.stringValue(k);
        switch (k)
        {
            case QMediaMetaData::Resolution:
                m_video->setResolution(md.value(k).toSize());
            break;
            case QMediaMetaData::VideoCodec:
                m_video->setVideoCodec(md.stringValue(k));
            break;
            case QMediaMetaData::AudioCodec:
                m_video->setAudioCodec(md.stringValue(k));
            break;
            default:
            break;
        }
    }
}

void VideoWidget::slotPlaybackVideo()
{
    if (QLCFile::getQtRuntimeVersion() < 50700 && m_videoWidget == NULL)
    {
        m_videoWidget = new QVideoWidget;
        m_videoWidget->setStyleSheet("background-color:black;");
        m_videoWidget->setAttribute(Qt::WA_ShowWithoutActivating);
        m_videoPlayer->setVideoOutput(m_videoWidget);
    }

    /* A Build or Train track (Q444 B; building the show, a Test play): the
       picture plays only in the Shows viewer, never a window of its own,
       never full screen, never the focus; its sound plays as an audio
       clip's does. An Operate track: the audience screen set on the clip,
       whatever the app's Design / Operate. */
    const bool toScreen = routesToScreen(m_video);
    route(toScreen);
    if (toScreen)
        showOnScreen();

    openWaiting();
    if (m_videoPlayer->isSeekable())
        m_videoPlayer->setPosition(m_video->elapsed());
    else
        m_videoPlayer->setPosition(0);

    // A muted (or solo-silenced) video track: the picture plays, no sound.
    if (m_audioOutput != NULL)
        m_audioOutput->setMuted(m_video->isSoundMuted());
    m_videoPlayer->play();
    emit outputChanged(m_video->id());
}

bool VideoWidget::screenMissing(const Video *video)
{
    return video != NULL && const_cast<Video *>(video)->screen() >= QGuiApplication::screens().count();
}

void VideoWidget::screensChanged()
{
    if (m_toScreen && m_videoWidget != NULL && m_videoWidget->isVisible()
        && screenMissing(m_video) != m_standingIn)
        showOnScreen();
}

void VideoWidget::showOnScreen()
{
    if (m_videoWidget == NULL)
        return;
    int screen = m_video->screen();
    QList<QScreen*> screens = QGuiApplication::screens();
    if (screens.isEmpty())
        return;
    m_standingIn = screenMissing(m_video);
    QScreen *scr = m_standingIn ? QGuiApplication::primaryScreen() : screens.at(screen);
    QRect rect = scr->availableGeometry();

    // The window that has the keyboard keeps it (the GO keys).
    QPointer<QWidget> active = QApplication::activeWindow();

    m_videoWidget->setWindowFlag(Qt::WindowStaysOnTopHint, !m_standingIn);
    m_videoWidget->setWindowTitle(m_standingIn ? tr("%1 (Screen %2 isn't connected)")
                                                     .arg(m_video->name()).arg(screen + 1)
                                               : m_video->name());

    if (m_standingIn)
    {
        /* The console's own screen: a full-screen picture would cover the
           cue list and GO. Small, in the corner, behind the console once
           that is clicked, so a rehearsal without the projector still
           shows it. */
        const QSize size = QSize(480, 270).boundedTo(rect.size());
        m_videoWidget->setFullScreen(false);
        m_videoWidget->setGeometry(QRect(rect.bottomRight() - QPoint(size.width() + 20, size.height() + 20), size));
    }
    else if (m_video->fullscreen() == false)
    {
        QSize resolution = m_video->resolution();
        m_videoWidget->setFullScreen(false);
        if (resolution.isEmpty())
            m_videoWidget->setGeometry(0, 50, 640, 480);
        else
            m_videoWidget->setGeometry(0, 50, resolution.width(), resolution.height());
        m_videoWidget->move(rect.topLeft());
    }
    else
    {
#if defined(WIN32) || defined(Q_OS_WIN)
        m_videoWidget->setFullScreen(true);
        m_videoWidget->setGeometry(rect);
#else
        m_videoWidget->setGeometry(rect);
        m_videoWidget->setFullScreen(true);
#endif
    }

    m_videoWidget->show();

    /* A platform that activates a window shown regardless (going full
       screen, say, or showing it again later): the focus goes back to the
       window that had it, now and whenever the audience window is
       activated (eventFilter()). */
    if (!active.isNull() && active != m_videoWidget)
        m_focusReturn = active;
    if (!m_focusReturn.isNull() && QApplication::activeWindow() == m_videoWidget)
        m_focusReturn->activateWindow();
}

bool VideoWidget::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_videoWidget && event->type() == QEvent::WindowActivate
        && !m_focusReturn.isNull() && m_videoWidget->isVisible())
    {
        QPointer<QWidget> back = m_focusReturn;
        // After the activation is done with: the keyboard stays with the GO keys.
        QTimer::singleShot(0, this, [back]()
        {
            if (!back.isNull())
                back->activateWindow();
        });
    }
    return QObject::eventFilter(obj, event);
}

void VideoWidget::slotSetPause(bool enable)
{
    if (enable)
        m_videoPlayer->pause();
    else
        m_videoPlayer->play();
}

void VideoWidget::slotStopVideo()
{
    /* Paused, not stopped: stop() lets the media go, and the next start
       then waits ~100 ms more for its first frame (bench 12-15 XT20,
       measured on AVFoundation). The next start seeks to the show's time. */
    if (m_videoPlayer != NULL)
        m_videoPlayer->pause();

    if (m_videoWidget != NULL)
    {
        if (m_video->fullscreen())
            m_videoWidget->setFullScreen(false);
        m_videoWidget->hide();
    }

    m_video->stop(functionParent());
    emit outputChanged(m_video->id());
}

void VideoWidget::slotBrightnessVolumeAdjust(qreal value)
{
    qreal linearVolume = QAudio::convertVolume(value, QAudio::LogarithmicVolumeScale, QAudio::LinearVolumeScale);
    if (m_audioOutput)
        m_audioOutput->setVolume(linearVolume);
}

void VideoWidget::slotSoundMuted(bool muted)
{
    Q_UNUSED(muted)
    // The flag as it is now (a queued change may already be stale).
    if (m_audioOutput != NULL)
        m_audioOutput->setMuted(m_video->isSoundMuted());
}

bool VideoWidget::isPlaying() const
{
    return m_videoPlayer != NULL && m_videoPlayer->playbackState() == QMediaPlayer::PlayingState;
}

bool VideoWidget::isWarm() const
{
    return m_videoPlayer != NULL && m_videoPlayer->playbackState() == QMediaPlayer::PausedState
           && m_videoPlayer->mediaStatus() != QMediaPlayer::NoMedia
           && m_videoPlayer->mediaStatus() != QMediaPlayer::InvalidMedia;
}

bool VideoWidget::soundMuted() const
{
    return m_audioOutput != NULL && m_audioOutput->isMuted();
}

int VideoWidget::getScreenCount()
{
    int screenCount = QGuiApplication::screens().count();

    return screenCount;
}

FunctionParent VideoWidget::functionParent() const
{
    return FunctionParent::master();
}
