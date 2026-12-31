/*
  Q Light Controller Plus
  timelineviewer_test.cpp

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

#include <QtTest>
#include <QFileInfo>
#include <QGraphicsProxyWidget>
#include <QLineEdit>
#include <QInputDialog>
#include <QFileDialog>
#include <QPointer>
#include <QContextMenuEvent>
#include <QScopeGuard>
#include <QStatusBar>
#include <QAction>
#include <QComboBox>
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QMenu>
#include <QMenuBar>
#include <QScreen>
#include <QSplitter>
#include <QSettings>
#include <QToolBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>
#include <QLabel>
#include <QGraphicsView>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QVideoWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QVideoSink>
#include <functional>

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "timelineviewer_test.h"
#include "operatelock.h"
#include "showtreecontroller.h"
#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "rehearsal.h"
#include "showsettingsdialog.h"
#include "videoprovider.h"
#include "showfunction.h"
#include "viewerdock.h"
#include "functionstreewidget.h"
#include "stagepane.h"
#include "structurestudioview.h"
#include "track.h"
#include "video.h"
#include "show.h"
#include "mastertimer.h"

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "videoviewer.h"
#include "doc.h"
#include "app.h"
#include "showmanager.h"
#include "multitrackview.h"
#include "showitem.h"
#include "trackitem.h"
#include "videoitem.h"
#include "videofilmstrip.h"
#undef private
#undef protected

namespace
{
/* Events, and on macOS the main run loop's queue too: the offscreen
   platform's event loop is not Core Foundation's, and AVFoundation (Qt's
   macOS media backend) answers on the main dispatch queue. In the app the
   Cocoa event loop runs it. */
void pump(int ms)
{
    QElapsedTimer t;
    t.start();
    do
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
#ifdef Q_OS_MACOS
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.001, false);
#endif
        if (ms > 0)
            QThread::msleep(2);
    } while (t.elapsed() < ms);
}

bool waitUntil(const std::function<bool()> &done, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < timeoutMs)
    {
        if (done())
            return true;
        pump(10);
    }
    return done();
}

void settle()
{
    for (int i = 0; i < 4; ++i)
        pump(10);
}

/* The colour in the middle of @p image: the clip is red, green, blue, a
   second each */
QChar colourAt(const QImage &image)
{
    if (image.isNull())
        return QLatin1Char('-');
    const QColor c = image.pixelColor(image.width() / 2, image.height() / 2);
    if (c.red() > 150 && c.green() < 100 && c.blue() < 100)
        return QLatin1Char('R');
    if (c.green() > 150 && c.red() < 100 && c.blue() < 100)
        return QLatin1Char('G');
    if (c.blue() > 150 && c.red() < 100 && c.green() < 100)
        return QLatin1Char('B');
    return QLatin1Char('?');
}

int leafItems(const QMenu *menu)
{
    int n = 0;
    for (QAction *a : menu->actions())
    {
        if (a->isSeparator() || !a->isVisible())
            continue;
        n += a->menu() != nullptr ? leafItems(a->menu()) : 1;
    }
    return n;
}

int menuItems(App *app)
{
    app->updateWindowMenu();
    int total = 0;
    for (QAction *top : app->menuBar()->actions())
        if (top->menu() != nullptr && top->isVisible())
            total += leafItems(top->menu());
    return total;
}

QVideoWidget *audienceOutput()
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (QVideoWidget *vw = qobject_cast<QVideoWidget *>(w))
            if (vw->isVisible())
                return vw;
    return nullptr;
}

/* A measurement, in the test's output and, with QLC_SHOT_DIR (the pool
   copies that back), in viewer-measurements.txt there */
void measured(const QString &line)
{
    qInfo("%s", qPrintable(line));
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() || !QDir().mkpath(dir))
        return;
    QFile f(QDir(dir).filePath(QStringLiteral("viewer-measurements.txt")));
    if (f.open(QIODevice::Append | QIODevice::Text))
        f.write((line + QLatin1Char('\n')).toUtf8());
}

/* What is at @p p in @p view: each item's kind, z and scene rect */
QString itemsAt(QGraphicsView *view, const QPoint &p)
{
    QStringList out;
    for (QGraphicsItem *it : view->items(p))
    {
        QString kind = QString::number(it->type());
        if (QGraphicsObject *o = it->toGraphicsObject())
            kind = QString::fromLatin1(o->metaObject()->className());
        else if (dynamic_cast<ShowItem *>(it) != nullptr)
            kind = QStringLiteral("ShowItem");
        else if (dynamic_cast<TrackItem *>(it) != nullptr)
            kind = QStringLiteral("TrackItem");
        const QRectF r = it->sceneBoundingRect();
        out << QStringLiteral("%1 z%2 [%3,%4 %5x%6]").arg(kind).arg(it->zValue())
                   .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    }
    return QStringLiteral("viewport %1, scene at %2,%3: ").arg(QPoint(p.x(), p.y()).x())
               .arg(view->mapToScene(p).x()).arg(view->mapToScene(p).y()) + out.join(QStringLiteral("; "));
}

void saveShot(QWidget *w, const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty() && QDir().mkpath(dir))
        w->grab().save(QDir(dir).filePath(name));
}

ShowManager *sm()
{
    return ShowManager::instance();
}

VideoViewer *viewer()
{
    return sm()->viewerDock()->viewer();
}
}

void TimelineViewer_Test::initTestCase()
{
    static QTemporaryDir home;
    QVERIFY(home.isValid());
    qputenv("HOME", home.path().toLocal8Bit());
    qputenv("USERPROFILE", home.path().toLocal8Bit());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    ShowSettingsDialog::setTestMode(true);
    QVERIFY(QFile::exists(QStringLiteral(TIMELINEVIEWER_CLIP)));

    /* Can Qt Multimedia decode the clip here? On macOS it must (the app's
       own platform); elsewhere (a Linux build without a media backend, say)
       the decoding cases skip and say why. */
    {
        VideoViewer probe;
        probe.resize(160, 90);
        probe.show();
        probe.setSource(QStringLiteral(TIMELINEVIEWER_CLIP));
        QStringList seen;
        if (probe.m_player != nullptr)
            connect(probe.m_player, &QMediaPlayer::mediaStatusChanged, this,
                    [&seen](QMediaPlayer::MediaStatus st) { seen << QString::number(int(st)); });
        probe.showFrameAt(1500);
        m_canDecode = waitUntil([&]() { return colourAt(probe.frame()) == QLatin1Char('G'); }, 10000);
        if (!m_canDecode)
            m_whyNot = QStringLiteral("no frame of the test clip in 10 s (frames %1, colour %2, statuses %3, "
                                      "duration %4, video %5, state %6, error \"%7\", platform %8)")
                           .arg(probe.framesShown()).arg(colourAt(probe.frame()))
                           .arg(seen.join(QLatin1Char(',')))
                           .arg(probe.m_player != nullptr ? probe.m_player->duration() : -1)
                           .arg(probe.m_player != nullptr && probe.m_player->hasVideo() ? 1 : 0)
                           .arg(probe.m_player != nullptr ? int(probe.m_player->playbackState()) : -1)
                           .arg(probe.error(), QGuiApplication::platformName());
    }
#if defined(Q_OS_MACOS) && QT_VERSION < QT_VERSION_CHECK(6, 12, 0)
    /* Up to Qt 6.11 the macOS backend decodes offscreen, so a viewer that
       shows nothing there is a bug */
    QVERIFY2(m_canDecode, qPrintable(QStringLiteral("macOS must decode the test clip: ") + m_whyNot));
#elif defined(Q_OS_MACOS)
    /* Qt 6.12's macOS backend delivers no frame at all on the offscreen
       platform (it plays to EndOfMedia with none), so the decoding cases
       skip there and say so; Qt 6.11 and the Linux leg still check them */
    if (!m_canDecode)
        m_whyNot = QStringLiteral("Qt %1's macOS media backend gives no frames offscreen: ").arg(qVersion()) + m_whyNot;
#endif

    m_app = new App();
    m_app->init();
    m_app->resize(1280, 800);
    m_app->showNormal();
    settle();
    QVERIFY(sm() != nullptr);
    QVERIFY(sm()->viewerDock() != nullptr);
}

void TimelineViewer_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void TimelineViewer_Test::init()
{
    if (sm()->m_show != nullptr && sm()->m_show->isRunning())
    {
        sm()->slotStopPlayback();
        settle();
    }
    if (m_app->doc()->mode() != Doc::Design)
        m_app->doc()->setMode(Doc::Design);
    m_app->doc()->resetModified();
    m_app->clearDocument();
    m_app->resize(1280, 800);
    bringShowsForward();
    settle();
    m_show = nullptr;
    m_video = nullptr;
}

void TimelineViewer_Test::bringShowsForward()
{
    if (!App::workspaceViewTabs(m_app->workspaceView()).contains(QStringLiteral("Shows")))
        m_app->setWorkspaceView(App::EverythingView, false);
    for (int i = 0; i < m_app->m_tab->count(); ++i)
        if (m_app->m_tab->tabBar()->tabData(i).toString() == QLatin1String("Shows"))
            m_app->m_tab->setCurrentIndex(i);
    settle();
}

ShowFunction *TimelineViewer_Test::makeShowWithClip(const QString &trackName, quint32 start,
                                                    const QString &source)
{
    Doc *doc = m_app->doc();
    m_show = new Show(doc);
    m_show->setName(QStringLiteral("Viewer test"));
    if (!doc->addFunction(m_show))
        return nullptr;
    Track *track = new Track();
    track->setName(trackName);
    m_show->addTrack(track);
    m_video = new Video(doc);
    m_video->setSourceUrl(source.isEmpty() ? QStringLiteral(TIMELINEVIEWER_CLIP) : source);
    if (!doc->addFunction(m_video))
        return nullptr;

    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(m_show->id()));
    settle();
    if (sm()->m_show != m_show)
        return nullptr;
    sm()->slotFunctionDropped(m_video->id(), start, m_show->tracks().first());
    ShowFunction *sf = m_show->tracks().first()->showFunctions().value(0);
    if (sf != nullptr)
        sf->setDuration(3000);
    settle();
    return sf;
}

void TimelineViewer_Test::moveTo(quint32 ms)
{
    sm()->m_showview->moveCursor(ms);
    emit sm()->m_showview->timeChanged(ms);
}

bool TimelineViewer_Test::waitForFrameAt(qint64 clipMs, int slackMs, int timeoutMs)
{
    return waitUntil([&]() {
        const qint64 at = viewer()->framePosition();
        return at >= 0 && qAbs(at - clipMs) <= slackMs;
    }, timeoutMs);
}

void TimelineViewer_Test::theFirstVideoOpensTheViewer()
{
    // A show with no video: no viewer.
    Show *empty = new Show(m_app->doc());
    empty->setName(QStringLiteral("Lights only"));
    QVERIFY(m_app->doc()->addFunction(empty));
    sm()->updateShowsCombo();
    settle();
    QVERIFY(!sm()->viewerShown());
    QVERIFY(!sm()->viewerDock()->isVisible());

    ShowFunction *sf = makeShowWithClip();
    QVERIFY(sf != nullptr);
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->viewerDock()->isVisible());
    // Above the tracks, in the Shows tab, not a window of its own.
    QVERIFY(!sm()->viewerDock()->isBrokenOut());
    QCOMPARE(sm()->viewerDock()->window(), static_cast<QWidget *>(m_app));
    const QPoint dockAt = sm()->viewerDock()->mapTo(m_app, QPoint(0, 0));
    const QPoint tracksAt = sm()->m_showview->mapTo(m_app, QPoint(0, 0));
    QVERIFY2(dockAt.y() < tracksAt.y(), "the viewer is not above the tracks");
    QVERIFY(sm()->viewerDock()->height() >= 60);

    // Hidden by its ×, a second video placed leaves it hidden.
    QToolButton *hide = sm()->viewerDock()->findChild<QToolButton *>(QStringLiteral("viewerHide"));
    QVERIFY(hide != nullptr);
    hide->click();
    QVERIFY(!sm()->viewerShown());
    Video *second = new Video(m_app->doc());
    second->setSourceUrl(QStringLiteral(TIMELINEVIEWER_CLIP));
    QVERIFY(m_app->doc()->addFunction(second));
    sm()->slotFunctionDropped(second->id(), 8000, m_show->tracks().first());
    settle();
    QVERIFY(!sm()->viewerShown());
}

void TimelineViewer_Test::aStreamWaitsForOperateOrPlay()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    // The other computer: counts who calls, answers nothing.
    QTcpServer other;
    QVERIFY(other.listen(QHostAddress::LocalHost));
    int calls = 0;
    connect(&other, &QTcpServer::newConnection, this, [&]() {
        while (QTcpSocket *s = other.nextPendingConnection())
        {
            ++calls;
            s->disconnectFromHost();
        }
    });
    const QString url = QStringLiteral("http://127.0.0.1:%1/clip.mp4").arg(other.serverPort());
    Doc *doc = m_app->doc();
    QXmlStreamReader xml(QStringLiteral("<Engine><Function ID=\"7\" Type=\"Video\" Name=\"Camera\">"
                                        "<Source>%1</Source></Function></Engine>").arg(url));
    QVERIFY(xml.readNextStartElement());
    QVERIFY(doc->loadXML(xml, false));
    Video *camera = qobject_cast<Video *>(doc->function(7));
    QVERIFY(camera != nullptr);
    QCOMPARE(camera->sourceUrl(), url);
    // The show opened, and the clip under the playhead: nobody called.
    m_show = new Show(doc);
    QVERIFY(doc->addFunction(m_show));
    m_show->addTrack(new Track());
    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(m_show->id()));
    settle();
    sm()->slotFunctionDropped(camera->id(), 0, m_show->tracks().first());
    settle();
    moveTo(100);
    QTest::qWait(400);
    QCOMPARE(calls, 0);
    QVERIFY(VideoProvider::isWaiting(url));
    // Operate: ready for its cue.
    doc->setMode(Doc::Operate);
    QVERIFY(waitUntil([&]() { return calls > 0; }, 8000));
    QVERIFY(!VideoProvider::isWaiting(url));
    doc->setMode(Doc::Design);

    // One a person types in is opened there and then.
    calls = 0;
    const QString typed = QStringLiteral("http://127.0.0.1:%1/typed.mp4").arg(other.serverPort());
    Video *mine = new Video(doc);
    mine->setSourceUrl(typed);
    QVERIFY(doc->addFunction(mine));
    QVERIFY(!VideoProvider::isWaiting(typed));
    QVERIFY(waitUntil([&]() { return calls > 0; }, 8000));
}

void TimelineViewer_Test::aStoppedPlayheadShowsItsFrame()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip() != nullptr);
    QVERIFY(!m_show->isRunning());
    moveTo(2500);           // 1.5 s into the clip: its green second
    QVERIFY2(waitForFrameAt(1500), qPrintable(QStringLiteral("frame at %1").arg(viewer()->framePosition())));
    QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('G'));
    QVERIFY(!m_show->isRunning());           // nothing played
    QCOMPARE(sm()->viewerDock()->title(), QStringLiteral("Viewer: rgb3s.mp4"));
    // What is on screen, not only the model: the viewer's own pixels.
    const QImage shown = viewer()->grab().toImage();
    QCOMPARE(colourAt(shown), QLatin1Char('G'));
}

void TimelineViewer_Test::aSeekShowsTheFrameThere()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip() != nullptr);
    moveTo(1500);
    QVERIFY(waitForFrameAt(500));
    QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('R'));
    moveTo(3500);           // a jump: 2.5 s in, blue
    QVERIFY2(waitForFrameAt(2500), qPrintable(QStringLiteral("frame at %1").arg(viewer()->framePosition())));
    QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('B'));
    moveTo(2200);           // and back
    QVERIFY2(waitForFrameAt(1200), qPrintable(QStringLiteral("frame at %1").arg(viewer()->framePosition())));
    QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('G'));
}

void TimelineViewer_Test::aScrubShowsFramesAsItGoes()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip() != nullptr);
    moveTo(1000);
    QVERIFY(waitForFrameAt(0));
    const int before = viewer()->framesShown();
    // A drag across the clip: a step every 15 ms, for about 1.2 s.
    QElapsedTimer drag;
    drag.start();
    for (quint32 ms = 1000; ms <= 3400; ms += 30)
    {
        moveTo(ms);
        pump(15);
    }
    const qint64 dragMs = drag.elapsed();
    const int during = viewer()->framesShown() - before;
    QVERIFY2(during >= 3, qPrintable(QStringLiteral("%1 frames shown in a %2 ms drag").arg(during).arg(dragMs)));
    // Where it stops: 2.4 s in, blue.
    QVERIFY2(waitForFrameAt(2400), qPrintable(QStringLiteral("frame at %1").arg(viewer()->framePosition())));
    QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('B'));
    measured(QStringLiteral("scrub: %1 frames shown in a %2 ms drag; most GUI-thread time for one frame %3 us")
                 .arg(during).arg(dragMs).arg(viewer()->maxGuiMicros()));
}

void TimelineViewer_Test::pastItsEndThenALittleOn()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    /* A time past the clip's last frame: its last picture, and the player
       left paused -- not still playing on toward a time it never reaches,
       which then froze every small move after it. */
    VideoViewer v;
    v.resize(160, 90);
    v.show();
    v.setSource(QStringLiteral(TIMELINEVIEWER_CLIP));
    // What the player did, said if it fails: its statuses with the position then.
    QStringList trace;
    connect(v.m_player, &QMediaPlayer::mediaStatusChanged, this, [&](QMediaPlayer::MediaStatus st)
    {
        trace << QStringLiteral("s%1@%2").arg(int(st)).arg(v.m_player->position());
    });
    connect(v.m_player, &QMediaPlayer::playbackStateChanged, this, [&](QMediaPlayer::PlaybackState st)
    {
        trace << QStringLiteral("p%1@%2").arg(int(st)).arg(v.m_player->position());
    });
    v.showFrameAt(5000);
    const bool reached = waitUntil([&]() { return v.framePosition() >= 2800; }, 8000);
    if (!reached)
    {
        const QString why = QStringLiteral("frame at %1, %2 frames, state %3, status %4; duration %5, position %6, "
                                           "target %7, seekTo %8, lastSeek %9, ownPos %10, loaded %11, held %12, "
                                           "creeping %13, error '%14'; player: %15")
                                .arg(v.framePosition()).arg(v.framesShown())
                                .arg(int(v.m_player->playbackState())).arg(int(v.m_player->mediaStatus()))
                                .arg(v.m_player->duration()).arg(v.m_player->position())
                                .arg(v.m_target).arg(v.m_seekTo).arg(v.m_lastSeek).arg(v.m_ownPos)
                                .arg(v.m_loaded).arg(v.m_held).arg(v.m_creeping)
                                .arg(v.m_player->errorString(), trace.join(QLatin1Char(' ')));
        QFAIL(qPrintable(why));
    }
    QCOMPARE(colourAt(v.frame()), QLatin1Char('B'));
    QVERIFY(waitUntil([&]() { return v.m_player->playbackState() != QMediaPlayer::PlayingState; }, 4000));
    // Back a little, then on a little: a new picture each time.
    v.showFrameAt(2100);
    QVERIFY2(waitUntil([&]() { return v.framePosition() >= 0 && qAbs(v.framePosition() - 2100) <= 120; }, 8000),
             qPrintable(QString::number(v.framePosition())));
    v.showFrameAt(2500);
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 2500) <= 120; }, 8000),
             qPrintable(QString::number(v.framePosition())));
    QVERIFY(waitUntil([&]() { return v.m_player->playbackState() != QMediaPlayer::PlayingState; }, 4000));
}

void TimelineViewer_Test::playedOnPastItsEndKeepsItsPicture()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    /* The player played on past the clip's end (a creep to a time near it
       stopped late, on a busy GUI thread): it stays at the time asked for.
       A pause() at EndOfMedia rewinds every Qt backend to 0, which put the
       clip's first picture up and left it there
       (pastItsEndThenALittleOn's "frame at 0 ... position 0" failures). */
    VideoViewer v;
    v.resize(160, 90);
    v.show();
    v.setSource(QStringLiteral(TIMELINEVIEWER_CLIP));
    v.showFrameAt(2500);
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 2500) <= 120; }, 8000),
             qPrintable(QString::number(v.framePosition())));
    QVERIFY(waitUntil([&]() { return !v.m_creeping; }, 4000));
    bool ended = false;
    connect(v.m_player, &QMediaPlayer::mediaStatusChanged, this, [&](QMediaPlayer::MediaStatus st)
    {
        if (st == QMediaPlayer::EndOfMedia)
            ended = true;
    });
    // On past the end, fast, as a creep the GUI thread was late to stop.
    v.m_player->setPlaybackRate(VideoViewer::CreepRate);
    v.m_player->play();
    QVERIFY(waitUntil([&]() { return ended; }, 8000));
    QVERIFY(waitUntil([&]() { return v.m_player->mediaStatus() != QMediaPlayer::EndOfMedia
                                     && v.m_player->playbackState() != QMediaPlayer::PlayingState; }, 4000));
    pump(300);
    const QString state = QStringLiteral("position %1, frame at %2, colour %3")
                              .arg(v.m_player->position()).arg(v.framePosition()).arg(colourAt(v.frame()));
    QVERIFY2(qAbs(v.m_player->position() - 2500) <= 120, qPrintable(state));
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 2500) <= 120; }, 4000), qPrintable(state));
    QCOMPARE(colourAt(v.frame()), QLatin1Char('B'));
    QCOMPARE(v.m_player->playbackRate(), 1.0);
    // And a seek after it lands, as any other.
    v.showFrameAt(1500);
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 1500) <= 120; }, 8000),
             qPrintable(QString::number(v.framePosition())));
    QCOMPARE(colourAt(v.frame()), QLatin1Char('G'));
}

void TimelineViewer_Test::aCreepStoppedLateComesBack()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    /* A short step on is played to (a creep); on a busy GUI thread its
       frames queue up while the player runs on, so it is stopped well past
       the time. It comes back to the time asked for (pastItsEndThenALittleOn
       once showed 2.7 s for 2.5 s under load). */
    VideoViewer v;
    v.resize(160, 90);
    v.show();
    v.setSource(QStringLiteral(TIMELINEVIEWER_CLIP));
    v.showFrameAt(300);
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 300) <= 120; }, 8000),
             qPrintable(QString::number(v.framePosition())));
    QVERIFY(waitUntil([&]() { return !v.m_creeping; }, 4000));
    pump(200);
    v.showFrameAt(700);
    QVERIFY(v.m_creeping);
    QThread::msleep(400);       // the GUI thread busy while it plays on
    QVERIFY2(waitUntil([&]() { return !v.m_creeping; }, 4000), "the creep never stopped");
    pump(500);
    const QString state = QStringLiteral("position %1, frame at %2")
                              .arg(v.m_player->position()).arg(v.framePosition());
    QVERIFY2(waitUntil([&]() { return qAbs(v.framePosition() - 700) <= 120; }, 4000), qPrintable(state));
    QVERIFY2(qAbs(v.m_player->position() - 700) <= 120, qPrintable(state));
    QCOMPARE(colourAt(v.frame()), QLatin1Char('R'));
    QVERIFY(v.m_player->playbackState() != QMediaPlayer::PlayingState);
}

void TimelineViewer_Test::itFoldsAwayWhereThereIsNoVideo()
{
    ShowFunction *sf = makeShowWithClip();
    QVERIFY(sf != nullptr);
    Show *withVideo = m_show;
    QVERIFY(sm()->viewerDock()->isVisible());
    Show *lights = new Show(m_app->doc());
    lights->setName(QStringLiteral("Without a video"));
    QVERIFY(m_app->doc()->addFunction(lights));
    sm()->updateShowsCombo();
    auto pick = [this](Show *show) {
        sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(show->id()));
        settle();
        return sm()->m_show == show;
    };

    // Another timeline, with no video: folded, the tracks have its room; back with the first.
    QVERIFY(pick(lights));
    QVERIFY(!sm()->viewerDock()->isVisible());
    QVERIFY(sm()->m_viewerRow->isHidden());
    QVERIFY(pick(withVideo));
    QVERIFY(sm()->viewerDock()->isVisible());

    // The rig stays, with the whole strip.
    sm()->setRigShown(true);
    QVERIFY(pick(lights));
    QVERIFY(!sm()->viewerDock()->isVisible());
    QVERIFY(sm()->rigPane()->isVisible());
    QVERIFY(sm()->rigPane()->width() >= sm()->m_viewerRow->width() - 4);

    // Saved and opened again on that timeline: folded still, and back with a video.
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("fold.qxw"));
    const quint32 lightsId = lights->id(), videoId = withVideo->id();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    lights = qobject_cast<Show *>(m_app->doc()->function(lightsId));
    withVideo = qobject_cast<Show *>(m_app->doc()->function(videoId));
    QVERIFY(lights != nullptr && withVideo != nullptr);
    QVERIFY(pick(lights));
    QVERIFY(!sm()->viewerDock()->isVisible());
    QVERIFY(pick(withVideo));
    QVERIFY(sm()->viewerDock()->isVisible());
    sm()->setRigShown(false);

    // Its one clip taken off: folded; undone: back.
    m_show = withVideo;
    sm()->pushUndoSnapshot();
    Track *track = m_show->tracks().first();
    track->removeShowFunction(track->showFunctions().first());
    sm()->updateMultiTrackView();
    settle();
    QVERIFY(!sm()->viewerDock()->isVisible());
    sm()->slotUndo();
    settle();
    QVERIFY(sm()->viewerDock()->isVisible());

    // Asked for where there is none (View ▸ Video): there, until another timeline.
    QVERIFY(pick(lights));
    QVERIFY(!sm()->viewerDock()->isVisible());
    QAction *video = sm()->m_viewVideoAction;
    emit qobject_cast<QMenu *>(sm()->m_toolbar->findChild<QToolButton *>(QStringLiteral("timelineViewMenu"))->menu())
        ->aboutToShow();
    QVERIFY(!video->isChecked());
    video->trigger();
    settle();
    QVERIFY(sm()->viewerDock()->isVisible());
    sm()->updateMultiTrackView();
    settle();
    QVERIFY(sm()->viewerDock()->isVisible());

    // Hidden by its ×: hidden on every timeline, a video on it or not.
    sm()->viewerDock()->findChild<QToolButton *>(QStringLiteral("viewerHide"))->click();
    QVERIFY(pick(withVideo));
    QVERIFY(!sm()->viewerDock()->isVisible());
}

void TimelineViewer_Test::noVideoUnderThePlayheadSaysSo()
{
    QVERIFY(makeShowWithClip() != nullptr);
    moveTo(500);            // before the clip
    settle();
    QVERIFY(viewer()->source().isEmpty());
    QVERIFY(viewer()->frame().isNull());
    QCOMPARE(viewer()->message(), QStringLiteral("No video under the playhead"));
    QCOMPARE(sm()->viewerDock()->title(), QStringLiteral("Viewer"));
    moveTo(5000);           // after it
    settle();
    QVERIFY(viewer()->source().isEmpty());
    QCOMPARE(sm()->viewerDock()->title(), QStringLiteral("Viewer"));
}

void TimelineViewer_Test::severalVideosShowTheTopTracksAndSaySo()
{
    QVERIFY(makeShowWithClip(QStringLiteral("Picture")) != nullptr);
    Track *lower = new Track();
    lower->setName(QStringLiteral("Backdrop"));
    m_show->addTrack(lower);
    sm()->updateMultiTrackView();
    Video *other = new Video(m_app->doc());
    other->setSourceUrl(QStringLiteral(TIMELINEVIEWER_CLIP));
    other->setName(QStringLiteral("Backdrop loop"));
    QVERIFY(m_app->doc()->addFunction(other));
    sm()->slotFunctionDropped(other->id(), 1500, m_show->tracks().last());
    m_show->tracks().last()->showFunctions().first()->setDuration(3000);
    QCOMPARE(m_show->tracks().count(), 2);

    moveTo(2000);
    settle();
    QCOMPARE(sm()->videosAt(2000).count(), 2);
    QCOMPARE(sm()->videosAt(2000).first().first->name(), QStringLiteral("Picture"));
    const QString title = sm()->viewerDock()->title();
    QVERIFY2(title.contains(QStringLiteral("rgb3s.mp4")) && title.contains(QStringLiteral("Picture"))
             && title.contains(QStringLiteral("top track's of 2")), qPrintable(title));
    QCOMPARE(viewer()->source(), m_video->sourceUrl());

    // Only the lower one here: it, and no "of 2".
    moveTo(4200);
    settle();
    QCOMPARE(sm()->viewerDock()->title(), QStringLiteral("Viewer: Backdrop loop"));
}

void TimelineViewer_Test::showInViewerOnAClipsRightClick()
{
    ShowFunction *sf = makeShowWithClip();
    QVERIFY(sf != nullptr);
    sm()->setViewerShown(false);
    moveTo(0);
    ShowItem *item = nullptr;
    foreach (ShowItem *it, sm()->m_showview->m_items)
        if (it->showFunction() == sf)
            item = it;
    QVERIFY(item != nullptr);
    QMenu menu;
    sm()->fillContextMenu(&menu, m_show->tracks().first(), item);
    QAction *show = menu.findChild<QAction *>(QStringLiteral("showInViewer"));
    QVERIFY(show != nullptr);
    QCOMPARE(show->text(), QStringLiteral("Show in Viewer"));
    show->trigger();
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->viewerDock()->isVisible());
    // The playhead on the clip (its start, to the pixel).
    const quint32 cursor = sm()->m_showview->getTimeFromCursor();
    QVERIFY2(cursor >= 1000 && cursor < 1200, qPrintable(QString::number(cursor)));
    QCOMPARE(sm()->videosAt(cursor).value(0).second, sf);
    QCOMPARE(viewer()->source(), m_video->sourceUrl());
    if (m_canDecode)
    {
        QVERIFY(waitForFrameAt(cursor - 1000));
        QCOMPARE(colourAt(viewer()->frame()), QLatin1Char('R'));
    }

    // Not on a song or a scene: only a video clip has it.
    QMenu trackMenu;
    sm()->fillContextMenu(&trackMenu, m_show->tracks().first(), nullptr);
    QVERIFY(trackMenu.findChild<QAction *>(QStringLiteral("showInViewer")) == nullptr);
}

void TimelineViewer_Test::itsVisibilityAndSizeAreSaved()
{
    QVERIFY(makeShowWithClip() != nullptr);
    QVERIFY(sm()->viewerShown());
    settle();
    QSplitter *split = sm()->m_viewerSplit;
    const int total = split->sizes().value(0) + split->sizes().value(1);
    split->setSizes(QList<int>() << 210 << total - 210);
    settle();
    QCOMPARE(sm()->viewerHeight(), 210);

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("viewer.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = f.readAll();
        QVERIFY2(xml.contains("<Viewer Visible=\"1\" Height=\"210\""), xml.right(600).constData());
    }

    // A new show: none.
    m_app->clearDocument();
    settle();
    QVERIFY(!sm()->viewerShown());

    // Read back: on show, at its height.
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->viewerDock()->isVisible());
    QVERIFY2(qAbs(sm()->viewerHeight() - 210) <= 4,
             qPrintable(QStringLiteral("height %1").arg(sm()->viewerHeight())));

    // Hidden and saved: hidden when read back, though the show has a video.
    sm()->setViewerShown(false);
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(!sm()->viewerShown());
    QVERIFY(!sm()->viewerDock()->isVisible());

    // A show saved before the viewer (no <Viewer>) with a video: on show.
    QString xml;
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        xml = QString::fromUtf8(f.readAll());
    }
    xml.remove(QRegularExpression(QStringLiteral("<Viewer [^>]*/>")));
    QVERIFY(!xml.contains(QStringLiteral("<Viewer")));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(xml.toUtf8());
    }
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(sm()->viewerShown());
}

void TimelineViewer_Test::itMovesToItsOwnWindowAndBack()
{
    QVERIFY(makeShowWithClip() != nullptr);
    moveTo(2500);
    ViewerDock *dock = sm()->viewerDock();
    QVERIFY(dock->isVisible());

    // The viewer clicked: Window ▸ Move to Its Own Window says it and moves it.
    m_app->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_app));
    QTest::mouseClick(viewer(), Qt::LeftButton);
    settle();
    QVERIFY2(viewer()->hasFocus(), "a click on the viewer gives it the focus");
    QCOMPARE(m_app->focusedPane(), dock);
    m_app->updateWindowMenu();
    QCOMPARE(m_app->m_windowBreakOut->text(), QStringLiteral("Move Viewer to Its Own Window"));
    QVERIFY(m_app->m_windowBreakOut->isEnabled());
    m_app->m_windowBreakOut->trigger();
    settle();
    QVERIFY(dock->isBrokenOut());
    QWidget *win = dock->floatingWindow();
    QVERIFY(win != nullptr && win->isVisible() && win->isWindow());
    QCOMPARE(viewer()->window(), win);
    QVERIFY(!dock->isVisible());                     // the tab closes up the gap
    QVERIFY(sm()->viewerShown());
    QVERIFY(m_app->detachedContexts().isEmpty());    // the viewer moved, not the tab
    QCOMPARE(win->parentWidget(), static_cast<QWidget *>(m_app));   // the main window's menu bar
    if (m_canDecode)
    {
        QVERIFY(waitForFrameAt(1500));
        QCOMPARE(colourAt(viewer()->grab().toImage()), QLatin1Char('G'));
    }

    // Window ▸ Put Back in Main Window ▸ Viewer.
    m_app->updateWindowMenu();
    QVERIFY(m_app->m_windowDockMenu->isEnabled());
    QAction *back = nullptr;
    for (QAction *a : m_app->m_windowDockMenu->actions())
        if (a->text() == QLatin1String("Viewer"))
            back = a;
    QVERIFY(back != nullptr);
    back->trigger();
    settle();
    QVERIFY(!dock->isBrokenOut());
    QVERIFY(dock->isVisible());
    QCOMPARE(viewer()->window(), static_cast<QWidget *>(m_app));

    // Out again, moved and sized; closing its window puts it back.
    dock->breakOut();
    settle();
    win = dock->floatingWindow();
    QVERIFY(win != nullptr);
    const QRect avail = win->screen()->availableGeometry();
    const QRect placed(avail.topLeft() + QPoint(60, 50), QSize(520, 330));
    win->setGeometry(placed);
    settle();
    const QRect was = win->geometry();
    win->close();
    settle();
    QVERIFY(!dock->isBrokenOut());
    QVERIFY(dock->isVisible());
    // ... and comes back where it was.
    dock->breakOut();
    settle();
    QCOMPARE(dock->floatingWindow()->geometry(), was);

    // Saved with the show: out, where it was.
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("viewer-out.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    settle();
    QVERIFY(!dock->isBrokenOut());
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(dock->isBrokenOut());
    QCOMPARE(dock->floatingWindow()->geometry(), was);

    // Window ▸ Put All Back in Main Window takes it back too.
    m_app->updateWindowMenu();
    QVERIFY(m_app->m_windowDockAll->isEnabled());
    m_app->m_windowDockAll->trigger();
    settle();
    QVERIFY(!dock->isBrokenOut());
    QVERIFY(dock->isVisible());

    // Focus elsewhere: the item moves the tab, as it always did.
    sm()->m_showview->setFocus();
    settle();
    QVERIFY(m_app->focusedPane() == nullptr);
    m_app->updateWindowMenu();
    QVERIFY(m_app->m_windowBreakOut->text() != QStringLiteral("Move Viewer to Its Own Window"));
}

void TimelineViewer_Test::playbackOutputIsUnchanged()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    // An Operate track (Q444 B): the audience screen, as it always was.
    m_show->tracks().first()->setPlayMode(Track::PlayOperate);
    m_video->setFullscreen(true);
    m_video->setScreen(0);

    struct Output
    {
        bool shown = false;
        bool fullScreen = false;
        QRect geometry;
        QString screen;
        bool onTop = false;
        int windows = 0;
        bool playing = false;
        int viewerFrames = 0;
        bool ownPlayed = false;
        bool focusKept = false;
        // The DMX clock over the run: frames, late, dropped
        quint64 dmxFrames = 0, dmxLate = 0, dmxDropped = 0;
    };
    auto run = [&](bool viewerShown) -> Output
    {
        Output o;
        sm()->setViewerShown(viewerShown);
        // The viewer's own picture well on in the clip first...
        moveTo(2000);
        settle();
        if (viewerShown)
            waitForFrameAt(2000, 120, 6000);
        int windowsBefore = 0;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible())
                ++windowsBefore;
        const MasterTimer::FrameTiming dmxBefore = m_app->doc()->masterTimer()->frameTiming();
        // From Play on the viewer's own player never plays (no second decode).
        QList<QMediaPlayer::PlaybackState> ownStates;
        QMetaObject::Connection ownSpy;
        if (viewer()->m_player != nullptr)
            ownSpy = connect(viewer()->m_player, &QMediaPlayer::playbackStateChanged, this,
                             [&](QMediaPlayer::PlaybackState st) { ownStates << st; });
        /* ...then back, and Play at once: the seek back is still out when
           Play is pressed (on macOS it lands on a whole second, short of the
           time), and nothing it brings may play the viewer's own player. */
        moveTo(500);
        activateMain();
        const int framesBefore = viewer()->framesShown();
        sm()->slotStartPlayback();
        // The clip's own output opens and plays (the engine's clock ticks).
        const bool started = waitUntil([&]() {
            return audienceOutput() != nullptr && VideoProvider::outputSink(m_video->id()) != nullptr;
        }, 8000);
        if (started)
            pump(700);
        QVideoWidget *out = audienceOutput();
        if (out != nullptr)
        {
            o.shown = out->isVisible();
            o.fullScreen = out->isFullScreen();
            o.geometry = out->geometry();
            o.screen = out->screen() != nullptr ? out->screen()->name() : QString();
            o.onTop = out->windowFlags().testFlag(Qt::WindowStaysOnTopHint);
        }
        o.playing = VideoProvider::outputSink(m_video->id()) != nullptr;
        // The operator's GO keys keep working: the main window keeps the focus.
        o.focusKept = QApplication::activeWindow() == m_app;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible())
                ++o.windows;
        o.windows -= windowsBefore;
        if (viewerShown)
        {
            // Copying the output's frames, not decoding a second time.
            [&]() {
                QCOMPARE(viewer()->following(), VideoProvider::outputSink(m_video->id()));
                QVERIFY(viewer()->m_player == nullptr
                        || viewer()->m_player->playbackState() != QMediaPlayer::PlayingState);
            }();
        }
        o.viewerFrames = viewer()->framesShown() - framesBefore;
        disconnect(ownSpy);
        o.ownPlayed = ownStates.contains(QMediaPlayer::PlayingState);
        const MasterTimer::FrameTiming dmxAfter = m_app->doc()->masterTimer()->frameTiming();
        o.dmxFrames = dmxAfter.frames - dmxBefore.frames;
        o.dmxLate = dmxAfter.late - dmxBefore.late;
        o.dmxDropped = dmxAfter.dropped - dmxBefore.dropped;
        sm()->slotStopPlayback();
        waitUntil([&]() { return audienceOutput() == nullptr; }, 4000);
        settle();
        return o;
    };

    const Output plain = run(false);
    QVERIFY2(plain.shown && plain.playing, "the clip's output did not play (offscreen media?)");
    const Output withViewer = run(true);

    /* The audience's picture: on its screen, full screen, playing, as
       before. (Its size, not its corner: the offscreen platform puts a
       window shown again a frame's width off where it put it first.) */
    QCOMPARE(withViewer.shown, plain.shown);
    QCOMPARE(withViewer.fullScreen, plain.fullScreen);
    QCOMPARE(withViewer.geometry.size(), plain.geometry.size());
    QCOMPARE(withViewer.screen, plain.screen);
    QCOMPARE(withViewer.onTop, plain.onTop);
    QCOMPARE(withViewer.playing, plain.playing);
    QCOMPARE(withViewer.windows, plain.windows);    // the viewer adds no window
    QVERIFY(plain.fullScreen);
    QVERIFY2(plain.focusKept && withViewer.focusKept, "the audience window took the focus");
    // The viewer showed the playing frames; hidden, it did nothing.
    QCOMPARE(plain.viewerFrames, 0);
    QVERIFY2(!withViewer.ownPlayed, "the viewer's own player played while the show did (a second decode)");
    QVERIFY2(withViewer.viewerFrames >= 2, qPrintable(QStringLiteral("%1 frames").arg(withViewer.viewerFrames)));
    /* The GUI thread (which also paints the audience's video) does only the
       hand-off and the paint; the conversion is on a worker. Measured: */
    measured(QStringLiteral("playing: output %1x%2 full screen %3 on %4 alike with and without the viewer; "
                            "viewer showed %5 of its frames, most GUI-thread time for one frame %6 us")
                 .arg(plain.geometry.width()).arg(plain.geometry.height())
                 .arg(plain.fullScreen ? QStringLiteral("yes") : QStringLiteral("no"), plain.screen)
                 .arg(withViewer.viewerFrames).arg(viewer()->maxGuiMicros()));
    measured(QStringLiteral("DMX clock while playing: without the viewer %1 frames, %2 late, %3 dropped; "
                            "with it %4 frames, %5 late, %6 dropped")
                 .arg(plain.dmxFrames).arg(plain.dmxLate).arg(plain.dmxDropped)
                 .arg(withViewer.dmxFrames).arg(withViewer.dmxLate).arg(withViewer.dmxDropped));
    // The timer thread is the viewer's to leave alone: no more frames lost
    // with it than without (a tenth of the run's frames of slack for a busy host).
    QVERIFY(withViewer.dmxFrames > 0);
    QVERIFY2(withViewer.dmxDropped <= plain.dmxDropped + withViewer.dmxFrames / 10,
             qPrintable(QStringLiteral("%1 DMX frames dropped with the viewer, %2 without")
                            .arg(withViewer.dmxDropped).arg(plain.dmxDropped)));

}

void TimelineViewer_Test::aClipWhoseScreenIsMissingStaysOffTheConsole()
{
    // On no track, as a cue list's clip: its own screen. Needs no decoder.
    Video *video = new Video(m_app->doc());
    video->setName(QStringLiteral("Backdrop"));
    video->setFullscreen(true);
    video->setScreen(QGuiApplication::screens().count());       // one past the last
    QVERIFY(m_app->doc()->addFunction(video));
    VideoWidget *vw = VideoProvider::instance()->widget(video->id());
    QVERIFY(vw != nullptr);
    QVideoWidget *out = vw->outputWidget();
    const QRect desk = QGuiApplication::primaryScreen()->availableGeometry();

    QVERIFY(QMetaObject::invokeMethod(vw, "slotPlaybackVideo"));
    settle();
    QVERIFY(out->isVisible());                  // a rehearsal at home still sees it
    QVERIFY2(!out->isFullScreen(), "the clip is full screen over the console");
    QVERIFY2(!out->windowFlags().testFlag(Qt::WindowStaysOnTopHint), "the clip stays on top of the console");
    QVERIFY(out->width() <= desk.width() * 2 / 3 && out->height() <= desk.height() * 2 / 3);
    QVERIFY2(out->windowTitle().contains("isn't connected"), qPrintable(out->windowTitle()));

    // The projector plugged in (its screen is there now): the picture goes to it.
    video->setScreen(0);
    vw->screensChanged();
    settle();
    QVERIFY(out->isVisible() && out->isFullScreen());
    QVERIFY(out->windowFlags().testFlag(Qt::WindowStaysOnTopHint));

    // And out again while it plays.
    video->setScreen(QGuiApplication::screens().count());
    vw->screensChanged();
    settle();
    QVERIFY(out->isVisible() && !out->isFullScreen());
    QVERIFY(QMetaObject::invokeMethod(vw, "slotStopVideo"));
    settle();
    QVERIFY(!out->isVisible());
    m_app->doc()->deleteFunction(video->id());
}

void TimelineViewer_Test::thePictureMovesWhileTheShowPlays()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    /* A board's jog seeks the stopped show (the viewer shows the frame
       there); then Play: the picture must go on through the clip's colours
       (red, green, blue, a second each), not stay on the one shown. */
    for (Track::PlayMode mode : { Track::PlayBuild, Track::PlayOperate })
    {
        m_show->tracks().first()->setPlayMode(mode);
        const QString what = mode == Track::PlayBuild ? QStringLiteral("Build") : QStringLiteral("Operate");
        sm()->boardSeek(300);
        QVERIFY2(waitUntil([&]() { return colourAt(viewer()->frame()) == QLatin1Char('R'); }, 6000),
                 qPrintable(what + QStringLiteral(": the stopped frame never showed")));
        sm()->slotStartPlayback();
        QVERIFY(waitUntil([&]() { return viewer()->following() != nullptr; }, 6000));
        /* Its frames do not reach the screen (as on the bench: the playhead
           moved and the picture stood still): the viewer's gate takes none. */
        QHideEvent hidden;
        QCoreApplication::sendEvent(viewer(), &hidden);   // (the viewer's own gate: seen = false)
        QString seen;
        const bool moved = waitUntil([&]() {
            const QChar c = colourAt(viewer()->frame());
            if (seen.isEmpty() || seen.right(1) != QString(c))
                seen += c;
            return c == QLatin1Char('B');
        }, 8000);
        sm()->slotStopPlayback();
        QVERIFY2(moved, qPrintable(what + QStringLiteral(": the picture stayed (saw ") + seen + QLatin1Char(')')));
        waitUntil([&]() { return !m_video->isRunning(); }, 4000);
        settle();
    }
}

/* Review 060a (5): held from outside (the show plays, the clip's output
   not open yet) the viewer decodes nothing, even with a followed output
   whose frames stopped and a time to fall back on; a fallback set again
   (following again) lets the stale check count once more. */
void TimelineViewer_Test::anOutsideHoldNeverFallsBackToDecoding()
{
    VideoViewer v;
    v.resize(160, 90);
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    QVideoSink sink;                 // an output that never sends a frame
    v.follow(&sink);
    v.setFallback(QStringLiteral(TIMELINEVIEWER_CLIP), 1500);
    v.hold();
    QTest::qWait(VideoViewer::StaleMs + 3 * VideoViewer::StaleCheckMs);
    QVERIFY2(!v.fallingBack(), "the stale check decoded here through an outside hold");
    QVERIFY(v.m_held);
    QVERIFY(v.heldOutside());
    // Following again with its time: the frames still do not come, so it falls back.
    v.setFallback(QStringLiteral(TIMELINEVIEWER_CLIP), 1500);
    QVERIFY(!v.heldOutside());
    QTRY_VERIFY_WITH_TIMEOUT(v.fallingBack(), 3000);
    v.follow(nullptr);
}

void TimelineViewer_Test::aStuckOutputFallsBack()
{
    VideoViewer v;
    v.resize(320, 180);
    v.show();
    settle();
    QVideoSink output;
    v.follow(&output);
    v.setFallback(QStringLiteral(TIMELINEVIEWER_CLIP), 1500);
    // The same picture, the same time in the clip, over and over.
    QImage still(64, 36, QImage::Format_RGB32);
    still.fill(Qt::magenta);
    // A new frame each time (a sink hands out an equal one only once), at
    // the same time in the clip: a decoder stuck on its first picture.
    auto stuck = [&still]() {
        QVideoFrame f(still);
        f.setStartTime(0);
        return f;
    };
    QElapsedTimer t;
    t.start();
    bool fellBack = false;
    while (t.elapsed() < 2500 && !fellBack)
    {
        output.setVideoFrame(stuck());
        pump(30);
        fellBack = v.fallingBack();
    }
    QVERIFY2(fellBack, "a stuck output's repeated picture kept the viewer from decoding the time itself");
    if (m_canDecode)
    {
        // The time asked for (1.5 s: green), and the stuck one kept off.
        bool green = false;
        t.restart();
        while (t.elapsed() < 6000 && !green)
        {
            output.setVideoFrame(stuck());
            pump(30);
            green = colourAt(v.frame()) == QLatin1Char('G');
        }
        QVERIFY2(green, qPrintable(QStringLiteral("the viewer shows %1, not the clip at 1.5 s")
                                   .arg(colourAt(v.frame()))));
    }
    v.follow(nullptr);
}

void TimelineViewer_Test::playWhileItsClipLoads()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    // A copy: a source the viewer has not loaded before, so it loads anew.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString copy = dir.filePath(QStringLiteral("loading.mp4"));
    QVERIFY(QFile::copy(QStringLiteral(TIMELINEVIEWER_CLIP), copy));
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 1000, copy) != nullptr);
    sm()->setViewerShown(true);
    moveTo(0);              // no video here
    settle();
    QVERIFY(viewer()->source().isEmpty());

    // Onto the clip (it starts loading) and Play before it has loaded.
    moveTo(1500);
    QCOMPARE(viewer()->source(), copy);
    QVERIFY(viewer()->m_player != nullptr);
    QVERIFY(!viewer()->m_loaded);
    QList<QMediaPlayer::PlaybackState> ownStates;
    const QMetaObject::Connection spy =
        connect(viewer()->m_player, &QMediaPlayer::playbackStateChanged, this,
                [&](QMediaPlayer::PlaybackState st) { ownStates << st; });
    sm()->slotStartPlayback();
    // Loaded meanwhile, and the seek guard's time gone by.
    QVERIFY(waitUntil([&]() { return viewer()->m_loaded; }, 8000));
    pump(int(VideoViewer::SeekGuardMs) + 500);
    disconnect(spy);
    QVERIFY2(!ownStates.contains(QMediaPlayer::PlayingState),
             "the viewer's own player played while the show did");
    QVERIFY(viewer()->m_player->playbackState() != QMediaPlayer::PlayingState);
    QCOMPARE(viewer()->m_seekTo, qint64(-1));
    sm()->slotStopPlayback();
    waitUntil([&]() { return audienceOutput() == nullptr; }, 4000);
    settle();
    // Stopped: it decodes here again, the frame under the playhead.
    moveTo(2500);
    QVERIFY(!viewer()->m_held);
    QVERIFY2(waitForFrameAt(1500), qPrintable(QStringLiteral("frame at %1").arg(viewer()->framePosition())));
}

void TimelineViewer_Test::rehearseKeepsVideoOffTheAudienceScreen()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    // An Operate track: Play would put it on the audience screen (Q444 B).
    m_show->tracks().first()->setPlayMode(Track::PlayOperate);
    // A cue list on a second track: what Rehearse calls.
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Viewer test"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Act 1"));
    st->setCueTimecode(st->addCue(list, -1, QStringLiteral("Up")), 1500);
    Track *cues = new Track();
    cues->setName(QStringLiteral("Cues"));
    m_show->addTrack(cues);
    sm()->updateMultiTrackView();
    sm()->slotFunctionDropped(st->cueList(list)->chaser, 0, cues);
    settle();
    moveTo(0);
    sm()->setViewerShown(false);

    QVERIFY2(sm()->rehearseBlockedReason().isEmpty(), qPrintable(sm()->rehearseBlockedReason()));
    QVERIFY(sm()->startRehearsal(QStringLiteral("Sam"), TeachingSettings::Rehearse()));
    QVERIFY(sm()->viewerShown());               // the show has video: the viewer is on show
    QVERIFY(doc->inputOutputMap()->rehearsalHold());
    // The clip plays, to the viewer only.
    const bool playing = waitUntil([&]() { return VideoProvider::outputSink(m_video->id()) != nullptr; }, 8000);
    QVERIFY2(playing, "the clip did not play in the rehearsal");
    pump(500);
    QVERIFY(audienceOutput() == nullptr);
    QVERIFY(!VideoProvider::audienceShown(m_video->id()));
    QCOMPARE(viewer()->following(), VideoProvider::outputSink(m_video->id()));

    sm()->endRehearsal(false);
    settle();
    QVERIFY(!VideoProvider::isInline());
    QVERIFY(!doc->inputOutputMap()->rehearsalHold());
    QVERIFY(!sm()->viewerShown());              // as it was before

    // Played as before afterwards: the audience screen again.
    moveTo(0);
    sm()->slotStartPlayback();
    QVERIFY(waitUntil([&]() { return audienceOutput() != nullptr; }, 8000));
    sm()->slotStopPlayback();
    waitUntil([&]() { return audienceOutput() == nullptr; }, 4000);
    settle();
}

void TimelineViewer_Test::noNewMenuItem()
{
    const int none = menuItems(m_app);
    QVERIFY(makeShowWithClip() != nullptr);
    QVERIFY(sm()->viewerShown());
    QCOMPARE(menuItems(m_app), none);           // docked: nothing added
    sm()->setViewerShown(false);
    QCOMPARE(menuItems(m_app), none);
}

void TimelineViewer_Test::theRigSitsBesideTheViewer()
{
    const int none = menuItems(m_app);
    QVERIFY(makeShowWithClip() != nullptr);
    QVERIFY(sm()->viewerShown());
    QVERIFY(!sm()->rigShown());
    QVERIFY(sm()->rigPane() == nullptr);            // nothing made till asked for

    QToolButton *rig = sm()->viewerDock()->findChild<QToolButton *>(QStringLiteral("viewerRig"));
    QVERIFY(rig != nullptr);
    QCOMPARE(rig->text(), QStringLiteral("Rig"));
    QVERIFY(rig->isVisible());
    QVERIFY(!rig->isChecked());
    rig->click();
    settle();
    QVERIFY(sm()->rigShown());
    QVERIFY(rig->isChecked());
    StagePane *pane = sm()->rigPane();
    QVERIFY(pane != nullptr);
    QVERIFY(pane->isVisible());
    QVERIFY(sm()->viewerDock()->isVisible());
    QCOMPARE(pane->window(), static_cast<QWidget *>(m_app));
    // The Rig Overview's own picture, live.
    QVERIFY(pane->view() != nullptr);
    QVERIFY(pane->view()->liveValues());

    // Side by side: the rig right of the viewer, on the same strip, both
    // above the tracks, each a fair share of the width.
    const QRect dock(sm()->viewerDock()->mapTo(m_app, QPoint(0, 0)), sm()->viewerDock()->size());
    const QRect rigAt(pane->mapTo(m_app, QPoint(0, 0)), pane->size());
    const int tracksTop = sm()->m_showview->mapTo(m_app, QPoint(0, 0)).y();
    QVERIFY2(rigAt.left() >= dock.right(), qPrintable(QStringLiteral("viewer %1,%2 %3x%4, rig %5,%6 %7x%8")
        .arg(dock.x()).arg(dock.y()).arg(dock.width()).arg(dock.height())
        .arg(rigAt.x()).arg(rigAt.y()).arg(rigAt.width()).arg(rigAt.height())));
    QVERIFY(qAbs(rigAt.top() - dock.top()) <= 2);
    QVERIFY(qAbs(rigAt.height() - dock.height()) <= 2);
    QVERIFY(rigAt.bottom() < tracksTop);
    QVERIFY2(rigAt.width() >= 200 && dock.width() >= 200,
             qPrintable(QStringLiteral("viewer %1 wide, rig %2").arg(dock.width()).arg(rigAt.width())));
    QCOMPARE(menuItems(m_app), none);               // no new menu bar item

    // The rig's × hides it; the viewer stays, the button lets go.
    QToolButton *close = pane->findChild<QToolButton *>(QStringLiteral("stagePaneClose"));
    QVERIFY(close != nullptr && close->isVisible());
    close->click();
    settle();
    QVERIFY(!sm()->rigShown());
    QVERIFY(!pane->isVisible());
    QVERIFY(!rig->isChecked());
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->viewerDock()->isVisible());
    // The viewer takes the strip again.
    QVERIFY(sm()->viewerDock()->width() >= sm()->m_viewerRow->width() - 4);
    QCOMPARE(menuItems(m_app), none);

    // The Student-level pane (Run tab, Show Tree) has no ×.
    StagePane student(m_app->doc());
    QToolButton *noClose = student.findChild<QToolButton *>(QStringLiteral("stagePaneClose"));
    QVERIFY(noClose != nullptr);
    QVERIFY(noClose->isHidden());
}

void TimelineViewer_Test::theRigWithoutTheViewer()
{
    // A show with no video: no viewer, the rig from the track area's right-click.
    Show *lights = new Show(m_app->doc());
    lights->setName(QStringLiteral("Lights only"));
    QVERIFY(m_app->doc()->addFunction(lights));
    Track *track = new Track();
    track->setName(QStringLiteral("Cues"));
    lights->addTrack(track);
    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(lights->id()));
    settle();
    QCOMPARE(sm()->m_show, lights);
    QVERIFY(!sm()->viewerShown());
    QVERIFY(sm()->m_viewerRow->isHidden());

    QMenu menu;
    sm()->fillContextMenu(&menu, lights->tracks().first(), nullptr);
    QAction *show = menu.findChild<QAction *>(QStringLiteral("showRig"));
    QVERIFY(show != nullptr);
    QCOMPARE(show->text(), QStringLiteral("Show Rig Above the Tracks"));
    QVERIFY(show->isCheckable() && !show->isChecked());
    show->trigger();
    settle();
    QVERIFY(sm()->rigShown());
    QVERIFY(!sm()->viewerShown());
    QVERIFY(sm()->m_viewerRow->isVisible());
    QVERIFY(sm()->rigPane()->isVisible());
    const QRect rigAt(sm()->rigPane()->mapTo(m_app, QPoint(0, 0)), sm()->rigPane()->size());
    QVERIFY(rigAt.bottom() < sm()->m_showview->mapTo(m_app, QPoint(0, 0)).y());
    QVERIFY(rigAt.height() >= 100);
    // Alone, it has the strip.
    QVERIFY(sm()->rigPane()->width() >= sm()->m_viewerRow->width() - 4);

    // Blank sidebar space has it too, ticked now; unticked it goes.
    QMenu blank;
    sm()->fillContextMenu(&blank, nullptr, nullptr);
    QAction *again = blank.findChild<QAction *>(QStringLiteral("showRig"));
    QVERIFY(again != nullptr && again->isChecked());
    again->trigger();
    settle();
    QVERIFY(!sm()->rigShown());
    QVERIFY(sm()->m_viewerRow->isHidden());

    // A video show: the viewer moved to its own window, the rig stays in the tab.
    QVERIFY(makeShowWithClip() != nullptr);
    sm()->setRigShown(true);
    settle();
    ViewerDock *dock = sm()->viewerDock();
    dock->breakOut();
    settle();
    QVERIFY(dock->isBrokenOut());
    QVERIFY(sm()->rigPane()->isVisible());
    QCOMPARE(sm()->rigPane()->window(), static_cast<QWidget *>(m_app));
    QVERIFY(sm()->m_viewerRow->isVisible());
    QVERIFY(sm()->rigPane()->width() >= sm()->m_viewerRow->width() - 4);
    // Back: side by side again.
    dock->putBack();
    settle();
    QVERIFY(dock->isVisible());
    QVERIFY(sm()->rigPane()->isVisible());
    QVERIFY(sm()->rigPane()->mapTo(m_app, QPoint(0, 0)).x() >= dock->mapTo(m_app, QPoint(dock->width(), 0)).x() - 1);
    // The viewer hidden by its ×: the rig keeps the strip.
    sm()->setViewerShown(false);
    settle();
    QVERIFY(sm()->rigPane()->isVisible());
    QVERIFY(sm()->m_viewerRow->isVisible());
}

void TimelineViewer_Test::theRigIsSavedWithTheShow()
{
    QVERIFY(makeShowWithClip() != nullptr);
    sm()->setRigShown(true);
    settle();
    QSplitter *row = sm()->m_viewerRow;
    const int total = row->sizes().value(0) + row->sizes().value(1);
    QVERIFY(total > 500);
    row->setSizes(QList<int>() << total - 380 << 380);
    settle();
    QCOMPARE(sm()->rigWidth(), 380);
    const int height = sm()->viewerHeight();

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("rig.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = f.readAll();
        QVERIFY2(xml.contains("Rig=\"1\" RigWidth=\"380\""), xml.right(600).constData());
    }

    // A new show: none.
    m_app->clearDocument();
    settle();
    QVERIFY(!sm()->rigShown());
    QVERIFY(sm()->m_viewerRow->isHidden());

    // Read back: beside the viewer, at its width and the strip's height.
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(sm()->rigShown());
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->rigPane()->isVisible());
    QVERIFY2(qAbs(sm()->rigWidth() - 380) <= 4, qPrintable(QStringLiteral("width %1").arg(sm()->rigWidth())));
    QVERIFY2(qAbs(sm()->viewerHeight() - height) <= 4,
             qPrintable(QStringLiteral("height %1 for %2").arg(sm()->viewerHeight()).arg(height)));

    // Hidden and saved: no Rig, hidden when read back.
    sm()->setRigShown(false);
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("Rig=\"1\""));
    }
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(!sm()->rigShown());
    QVERIFY(sm()->viewerShown());

    // A show with no video and the rig on: saved, and read back on.
    m_app->clearDocument();
    settle();
    Show *lights = new Show(m_app->doc());
    lights->setName(QStringLiteral("Lights only"));
    QVERIFY(m_app->doc()->addFunction(lights));
    sm()->updateShowsCombo();
    settle();
    sm()->setRigShown(true);
    settle();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    settle();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    bringShowsForward();
    settle();
    QVERIFY(sm()->rigShown());
    QVERIFY(!sm()->viewerShown());
    QVERIFY(sm()->rigPane()->isVisible());
}

void TimelineViewer_Test::theViewMenuTurnsEachPartOnAndOff()
{
    const int none = menuItems(m_app);
    // A show with no video: nothing above the tracks.
    Show *lights = new Show(m_app->doc());
    lights->setName(QStringLiteral("Lights only"));
    QVERIFY(m_app->doc()->addFunction(lights));
    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(lights->id()));
    settle();
    QVERIFY(!sm()->viewerShown());
    QVERIFY(!sm()->rigShown());

    // On the Timeline's toolbar, by Edit: View, with its three parts.
    QToolButton *view = sm()->m_toolbar->findChild<QToolButton *>(QStringLiteral("timelineViewMenu"));
    QVERIFY(view != nullptr);
    QCOMPARE(view->text(), QStringLiteral("View"));
    QVERIFY(view->menu() != nullptr);
    QStringList items;
    for (QAction *a : view->menu()->actions())
        if (!a->isSeparator())
            items << a->text();
    QCOMPARE(items, QStringList({ QStringLiteral("Video"), QStringLiteral("Rig"), QStringLiteral("Functions List") }));
    QAction *video = view->menu()->findChild<QAction *>(QStringLiteral("viewVideo"));
    QAction *rig = view->menu()->findChild<QAction *>(QStringLiteral("viewRig"));
    QAction *funcs = view->menu()->findChild<QAction *>(QStringLiteral("viewFunctions"));
    QVERIFY(video != nullptr && rig != nullptr && funcs != nullptr);
    emit view->menu()->aboutToShow();
    QVERIFY(!video->isChecked());
    QVERIFY(!rig->isChecked());
    QVERIFY(funcs->isChecked());

    // Rig: on, above the tracks, alone.
    rig->trigger();
    settle();
    QVERIFY(sm()->rigShown());
    QVERIFY(sm()->rigPane()->isVisible());
    // Video: the viewer beside it, saying there is none here.
    video->trigger();
    settle();
    QVERIFY(sm()->viewerShown());
    QVERIFY(sm()->viewerDock()->isVisible());
    QVERIFY(sm()->rigPane()->mapTo(m_app, QPoint(0, 0)).x()
            >= sm()->viewerDock()->mapTo(m_app, QPoint(sm()->viewerDock()->width(), 0)).x() - 1);
    // Ticked as they are, also after the viewer's own × and the rig's.
    emit view->menu()->aboutToShow();
    QVERIFY(video->isChecked() && rig->isChecked());
    sm()->viewerDock()->findChild<QToolButton *>(QStringLiteral("viewerHide"))->click();
    sm()->rigPane()->findChild<QToolButton *>(QStringLiteral("stagePaneClose"))->click();
    settle();
    emit view->menu()->aboutToShow();
    QVERIFY(!video->isChecked() && !rig->isChecked());
    QVERIFY(sm()->m_viewerRow->isHidden());

    // Functions List: off and on, kept per computer.
    QVERIFY(sm()->m_funcTree->isVisible());
    funcs->trigger();
    settle();
    QVERIFY(!sm()->m_funcTree->isVisible());
    QVERIFY(!sm()->functionsListShown());
    QCOMPARE(QSettings().value(QStringLiteral("showmanager/functionsList")).toBool(), false);
    emit view->menu()->aboutToShow();
    QVERIFY(!funcs->isChecked());
    funcs->trigger();
    settle();
    QVERIFY(sm()->m_funcTree->isVisible());
    QCOMPARE(QSettings().value(QStringLiteral("showmanager/functionsList")).toBool(), true);

    QCOMPARE(menuItems(m_app), none);           // no new menu bar item
}

bool TimelineViewer_Test::activateMain()
{
    m_app->raise();
    m_app->activateWindow();
    return waitUntil([&]() { return QApplication::activeWindow() == m_app; }, 2000);
}

namespace
{
bool anyOutputWindow()
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (qobject_cast<QVideoWidget *>(w) != nullptr && w->isVisible())
            return true;
    return false;
}

/* Pump @p ms; false (and what) the moment an audience window shows or the
   main window loses the focus */
bool staysInline(App *app, int ms, QString *what)
{
    QElapsedTimer t;
    t.start();
    do
    {
        pump(10);
        if (anyOutputWindow())
        {
            *what = QStringLiteral("an audience window opened");
            return false;
        }
        if (QApplication::activeWindow() != app)
        {
            *what = QStringLiteral("the main window lost the focus");
            return false;
        }
    } while (t.elapsed() < ms);
    return true;
}

TrackItem *trackItemOf(Track *track)
{
    for (TrackItem *ti : sm()->m_showview->m_tracks)
        if (ti->getTrack() == track)
            return ti;
    return nullptr;
}
}

void TimelineViewer_Test::aBuildTrackPlaysInTheViewerOnly()
{
    QVERIFY(activateMain());
    // Adding the clip (a new track: Build).
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 1000) != nullptr);
    Track *track = m_show->tracks().first();
    QCOMPARE(track->playMode(), Track::PlayBuild);
    QString what;
    QVERIFY2(staysInline(m_app, 200, &what), qPrintable(QStringLiteral("adding: ") + what));
    // The first preview: the playhead on it.
    moveTo(1500);
    QVERIFY2(staysInline(m_app, 300, &what), qPrintable(QStringLiteral("preview: ") + what));

    // Play from before it: the playhead reaches it and it starts.
    moveTo(0);
    settle();
    const int framesBefore = viewer()->framesShown();
    sm()->slotStartPlayback();
    QVERIFY2(waitUntil([&]() { return m_video->isRunning(); }, 6000), "the clip never started");
    QVERIFY2(staysInline(m_app, 900, &what), qPrintable(QStringLiteral("playing: ") + what));
    VideoWidget *out = VideoProvider::instance()->widget(m_video->id());
    QVERIFY(out != nullptr);
    QVERIFY(!out->toScreen());
    QVERIFY(out->outputWidget() == nullptr || !out->outputWidget()->isVisible());
    if (m_canDecode)
    {
        // Its picture is in the viewer: the frames of its own output, copied.
        QVERIFY(waitUntil([&]() { return VideoProvider::outputSink(m_video->id()) != nullptr; }, 4000));
        QCOMPARE(viewer()->following(), VideoProvider::outputSink(m_video->id()));
        QVERIFY(waitUntil([&]() { return viewer()->framesShown() - framesBefore >= 2; }, 4000));
    }
    sm()->slotStopPlayback();
    settle();

    // A Test play (the clip's editor): the viewer too, and never a window.
    moveTo(200);                // off the clip: the viewer shows it anyway
    settle();
    m_video->start(m_app->doc()->masterTimer(), FunctionParent::master());
    QVERIFY(waitUntil([&]() { return m_video->isRunning(); }, 4000));
    QVERIFY2(staysInline(m_app, 700, &what), qPrintable(QStringLiteral("Test play: ") + what));
    if (m_canDecode)
    {
        QVERIFY(waitUntil([&]() { return viewer()->following() != nullptr; }, 4000));
        QVERIFY(sm()->viewerDock()->title().contains(QStringLiteral("(Test)")));
    }
    m_video->stop(FunctionParent::master());
    QVERIFY(waitUntil([&]() { return !m_video->isRunning(); }, 4000));
    settle();
}

void TimelineViewer_Test::eachModesRouting()
{
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    Track *track = m_show->tracks().first();
    m_video->setFullscreen(false);
    for (Track::PlayMode mode : { Track::PlayBuild, Track::PlayTrain, Track::PlayOperate })
    {
        const QString name = Track::playModeName(mode);
        track->setPlayMode(mode);
        moveTo(0);
        QVERIFY(activateMain());
        sm()->slotStartPlayback();
        QVERIFY2(waitUntil([&]() { return m_video->isRunning(); }, 6000), qPrintable(name));
        VideoWidget *out = VideoProvider::instance()->widget(m_video->id());
        QVERIFY(out != nullptr);
        const bool toScreen = mode == Track::PlayOperate;
        if (toScreen)
            QVERIFY2(waitUntil([&]() { return anyOutputWindow(); }, 4000), qPrintable(name));
        else
            pump(500);
        QCOMPARE(out->toScreen(), toScreen);
        QVERIFY2(anyOutputWindow() == toScreen, qPrintable(name));
        pump(200);
        QVERIFY2(QApplication::activeWindow() == m_app, qPrintable(name + QStringLiteral(": the focus was taken")));
        sm()->slotStopPlayback();
        waitUntil([&]() { return !anyOutputWindow() && !m_video->isRunning(); }, 4000);
        settle();
    }

    // Changed while it plays: the picture moves, the focus stays.
    TrackItem *ti = trackItemOf(track);
    QVERIFY(ti != nullptr);
    ti->setPlayMode(Track::PlayBuild);
    moveTo(0);
    QVERIFY(activateMain());
    sm()->slotStartPlayback();
    QVERIFY(waitUntil([&]() { return m_video->isRunning(); }, 6000));
    QVERIFY(waitUntil([&]() { return VideoProvider::outputSink(m_video->id()) != nullptr; }, 4000)
            || !m_canDecode);
    if (VideoProvider::outputSink(m_video->id()) != nullptr)
    {
        QVERIFY(!anyOutputWindow());
        ti->setPlayMode(Track::PlayOperate);
        QVERIFY(waitUntil([&]() { return anyOutputWindow(); }, 3000));
        pump(200);
        QCOMPARE(QApplication::activeWindow(), static_cast<QWidget *>(m_app));
        ti->setPlayMode(Track::PlayBuild);
        QVERIFY(waitUntil([&]() { return !anyOutputWindow(); }, 3000));
    }
    sm()->slotStopPlayback();
    settle();
}

void TimelineViewer_Test::videoMuteCutsSoundAndDisableClearsTheViewer()
{
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    Track *track = m_show->tracks().first();
    track->setPlayMode(Track::PlayBuild);
    TrackItem *ti = trackItemOf(track);
    QVERIFY(ti != nullptr);

    // The right-click menu has Disable, off.
    {
        QMenu menu;
        ti->buildContextMenu(&menu);
        QAction *off = menu.findChild<QAction *>(QStringLiteral("trackDisabled"));
        QVERIFY(off != nullptr);
        QVERIFY(off->isCheckable() && !off->isChecked());
    }

    moveTo(0);
    QVERIFY(activateMain());
    sm()->slotStartPlayback();
    QVERIFY(waitUntil([&]() { return m_video->isRunning(); }, 6000));
    VideoWidget *out = VideoProvider::instance()->widget(m_video->id());
    QVERIFY(out != nullptr);
    QVERIFY(waitUntil([&]() { return out->isPlaying(); }, 4000) || !m_canDecode);
    QVERIFY(!out->soundMuted());

    // Mute: it plays on, its sound cut; the viewer still follows it.
    ti->toggleMute();
    QVERIFY(track->isMute());
    QVERIFY(waitUntil([&]() { return out->soundMuted(); }, 2000));
    pump(300);
    QVERIFY2(m_video->isRunning(), "mute stopped the video");
    if (m_canDecode)
    {
        QVERIFY(out->isPlaying());
        QVERIFY2(viewer()->following() != nullptr, "the viewer stood still on a muted video");
    }
    // Unmute: heard again, never stopped.
    ti->toggleMute();
    QVERIFY(waitUntil([&]() { return !out->soundMuted(); }, 2000));
    QVERIFY(m_video->isRunning());

    // Disable (the menu's): it stops and the viewer lets go of it.
    {
        QMenu menu;
        ti->buildContextMenu(&menu);
        QAction *off = menu.findChild<QAction *>(QStringLiteral("trackDisabled"));
        QVERIFY(off != nullptr);
        off->trigger();
    }
    QVERIFY(track->isDisabled());
    QVERIFY(m_app->doc()->isModified());
    QVERIFY2(waitUntil([&]() { return !m_video->isRunning(); }, 3000), "a disabled track's video plays on");
    QVERIFY(waitUntil([&]() { return viewer()->following() == nullptr; }, 2000));
    QCOMPARE(viewer()->message(), tr("No video under the playhead"));
    // The output stops on the GUI thread, after the function: wait for it.
    QVERIFY(waitUntil([&]() { return !out->isPlaying(); }, 2000));
    /* Bench 12-15 XT20 (start / stop lag): a stopped clip is paused, not
       unloaded, so the next start shows its first frame in ~17 ms instead
       of ~117 (AVFoundation, dink, 2026-12-15). */
    if (m_canDecode)
        QVERIFY2(out->isWarm(), "a stopped clip was unloaded");

    // Enabled again: it comes back where the show is.
    track->setDisabled(false);
    QVERIFY(waitUntil([&]() { return m_video->isRunning(); }, 3000));
    sm()->slotStopPlayback();
    waitUntil([&]() { return !m_video->isRunning(); }, 4000);
    QVERIFY(!m_video->isSoundMuted());
    settle();
}

void TimelineViewer_Test::theModePickerOnTheTrack()
{
    const int itemsBefore = menuItems(m_app);
    QVERIFY(makeShowWithClip() != nullptr);
    Track *track = m_show->tracks().first();
    TrackItem *ti = trackItemOf(track);
    QVERIFY(ti != nullptr);
    QVERIFY2(ti->hasMedia(), "a video track has no mode picker");
    QVERIFY(!ti->playModeRegion().isEmpty());
    // Found without being told: it reads as a drop-down, its widest mode
    // fits at the header's text size, and its tooltip says all three.
    {
        QFont f = qApp->font();
        f.setBold(true);
        f.setPixelSize(12);
        const QFontMetrics fm(f);
        QVERIFY2(fm.horizontalAdvance(QStringLiteral("Operate")) + 22 <= ti->playModeRegion().width(),
                 "Operate and its arrow don't fit the mode button");
        const QString tip = TrackItem::playModePickerTip();
        for (Track::PlayMode m : { Track::PlayBuild, Track::PlayTrain, Track::PlayOperate })
            QVERIFY(tip.contains(TrackItem::playModeTip(m)));
        // Clear of the buttons above and the name below.
        QVERIFY(ti->playModeRegion().top() > 26 && ti->playModeRegion().bottom() < 47);
    }

    // The right-click menu: Play Mode ▸ Build / Train / Operate.
    QMenu menu;
    ti->buildContextMenu(&menu);
    QMenu *modes = menu.findChild<QMenu *>(QStringLiteral("playModeMenu"));
    QVERIFY(modes != nullptr);
    QAction *build = modes->findChild<QAction *>(QStringLiteral("playModeBuild"));
    QAction *train = modes->findChild<QAction *>(QStringLiteral("playModeTrain"));
    QAction *operate = modes->findChild<QAction *>(QStringLiteral("playModeOperate"));
    QVERIFY(build != nullptr && train != nullptr && operate != nullptr);
    QVERIFY(build->isChecked());
    QCOMPARE(train->toolTip(), QStringLiteral("Train: plays here and calls the cues (Rehearse)"));
    operate->trigger();
    QCOMPARE(track->playMode(), Track::PlayOperate);
    QVERIFY(m_app->doc()->isModified());
    train->trigger();
    QCOMPARE(track->playMode(), Track::PlayTrain);

    // An undo snapshot rebuilds the tracks with their mode.
    QCOMPARE(m_show->tracks().first()->playMode(), Track::PlayTrain);

    // Shot: the picker open, its three modes (QLC_SHOT_DIR)
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty() && QDir().mkpath(shotDir))
    {
        track->setPlayMode(Track::PlayBuild);
        m_app->resize(1024, 640);
        settle();
        QMenu picker;
        picker.setToolTipsVisible(true);
        ti->fillPlayModeMenu(&picker);
        QGraphicsView *view = sm()->m_showview;
        const QRectF chip = ti->mapRectToScene(ti->playModeRegion());
        const QPoint at = view->viewport()->mapToGlobal(view->mapFromScene(chip.bottomLeft()));
        picker.popup(at);
        settle();
        QPixmap shot = m_app->grab();
        {
            QPainter p(&shot);
            p.drawPixmap(m_app->mapFromGlobal(at), picker.grab());
        }
        QVERIFY(shot.save(QDir(shotDir).filePath(QStringLiteral("mode-picker-open-1024x640.png"))));
        picker.close();
        m_app->resize(1280, 800);
        settle();
    }

    // No menu bar item (the picker is on the track).
    QCOMPARE(menuItems(m_app), itemsBefore);
}

void TimelineViewer_Test::operateWarnsOfAVideoTrackInBuild()
{
    QVERIFY(makeShowWithClip(QStringLiteral("Big screen")) != nullptr);
    const QString said = QStringLiteral("Big screen is in Build: its video won't reach the audience screen");
    QVERIFY(m_app->videoTracksOffScreenText().contains(said));
    m_app->hideViewNotice();
    m_app->doc()->setMode(Doc::Operate);
    settle();
    QVERIFY(m_app->m_viewNotice->isVisible());
    QVERIFY2(m_app->m_viewNoticeText->text().contains(said), qPrintable(m_app->m_viewNoticeText->text()));
    // It says what to do.
    QVERIFY(m_app->m_viewNoticeText->text().contains(QStringLiteral("set it to Operate on its track header")));
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty() && QDir().mkpath(shotDir))
    {
        m_app->resize(1024, 640);
        settle();
        QVERIFY(m_app->grab().save(QDir(shotDir).filePath(QStringLiteral("operate-notice-1024x640.png"))));
        m_app->resize(1280, 800);
        settle();
    }
    // Once: put away, it isn't said again while in Operate.
    m_app->hideViewNotice();
    m_app->noticeVideoTracksOffScreen();
    QVERIFY(!m_app->m_viewNotice->isVisible());
    m_app->doc()->setMode(Doc::Design);
    settle();

    // An Operate track: nothing to say.
    m_show->tracks().first()->setPlayMode(Track::PlayOperate);
    QVERIFY(m_app->videoTracksOffScreenText().isEmpty());
    m_app->doc()->setMode(Doc::Operate);
    settle();
    QVERIFY(!m_app->m_viewNotice->isVisible() || !m_app->m_viewNoticeText->text().contains(QStringLiteral("Big screen")));
    m_app->doc()->setMode(Doc::Design);
    settle();
}

void TimelineViewer_Test::operateLockSaysWhy()
{
    ShowFunction *sf = makeShowWithClip(QStringLiteral("Locked"), 2000);
    QVERIFY(sf != nullptr);
    // Over the clip's time (2 s to 5 s), in the lane above it; the show's
    // END far off, so its handle is nowhere near.
    m_show->setMarker(2500, 4500, QStringLiteral("Bench"));
    sm()->m_showview->setMarkers(m_show->markers());
    sm()->m_showview->setConfiguredLength(60000);
    settle();

    MultiTrackView *view = sm()->m_showview;
    QWidget *vp = view->viewport();
    QWindow *win = m_app->windowHandle();
    QVERIFY(win != nullptr);
    QVERIFY(!view->m_items.isEmpty());
    ShowItem *clip = view->m_items.first();
    view->centerOn(clip);
    settle();

    // A point of the view's viewport in the main window's coordinates:
    // what the window system hands the app, not an event sent to a widget.
    auto inWindow = [&](const QPointF &scenePos) {
        return vp->mapTo(m_app, view->mapFromScene(scenePos));
    };
    const qreal laneY = (HEADER_HEIGHT + TRACKS_TOP) / 2.0;
    QPoint clipAt, markerAt;
    // Again after each change of mode: Operate's notice above the tabs
    // moves the timeline in the window, and the view may scroll.
    auto locate = [&]() {
        clipAt = inWindow(clip->mapToScene(clip->boundingRect().center()));
        markerAt = inWindow(QPointF((view->getPositionFromTime(2500)
                                     + view->getPositionFromTime(4500)) / 2.0, laneY));
    };
    locate();
    // What is under those points really is the timeline.
    QCOMPARE(m_app->childAt(clipAt), vp);
    QCOMPARE(m_app->childAt(markerAt), vp);
    qInfo("%s", qPrintable(QStringLiteral("operateLock: marker point ") + itemsAt(view, vp->mapFrom(m_app, markerAt))));

    int saidCount = 0;
    QMetaObject::Connection c = connect(sm(), &ShowManager::said, this, [&](const QString &) { ++saidCount; });
    auto cleanup = qScopeGuard([&]() { disconnect(c); m_app->doc()->setMode(Doc::Design); settle(); });
    const QString why = QStringLiteral("Operate: the show is locked. Switch to Design");

    auto drag = [&](const QPoint &from, int dx) {
        QTest::mouseMove(win, from);
        settle();
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 6; ++step)
        {
            QTest::mouseMove(win, from + QPoint(dx * step / 6, 0));
            pump(5);
        }
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, from + QPoint(dx, 0));
        settle();
    };

    m_app->doc()->setMode(Doc::Operate);
    settle();
    QVERIFY(m_app->doc()->isShowLocked());
    m_app->statusBar()->clearMessage();
    locate();
    QCOMPARE(m_app->childAt(clipAt), vp);
    QCOMPARE(m_app->childAt(markerAt), vp);

    // The pointer over a clip and a marker: forbidden (from elsewhere, so
    // each is a move).
    const QPoint emptyLane = inWindow(QPointF(view->getPositionFromTime(5500), laneY));
    QTest::mouseMove(win, emptyLane - QPoint(0, 4));
    settle();
    QTest::mouseMove(win, clipAt);
    settle();
    QCOMPARE(clip->cursor().shape(), Qt::ForbiddenCursor);
    QCOMPARE(vp->cursor().shape(), Qt::ForbiddenCursor);
    QTest::mouseMove(win, markerAt);
    settle();
    QVERIFY2(vp->cursor().shape() == Qt::ForbiddenCursor,
             qPrintable(QStringLiteral("the pointer over a marker is %1; ").arg(int(vp->cursor().shape()))
                        + itemsAt(view, vp->mapFrom(m_app, markerAt))));

    // A clip dragged: it stays, and the footer says why, once.
    const quint32 clipStart = sf->startTime();
    drag(clipAt, 120);
    QCOMPARE(sf->startTime(), clipStart);
    QVERIFY2(m_app->statusBar()->currentMessage().startsWith(why),
             qPrintable(m_app->statusBar()->currentMessage()));
    QVERIFY(m_app->statusBar()->currentMessage().contains(
        OperateLock::modeShortcut().toString(QKeySequence::NativeText)));
    QVERIFY(sm()->m_statusLabel->text().startsWith(why));
    QCOMPARE(saidCount, 1);

    // A marker dragged: it stays, said once more.
    m_app->statusBar()->clearMessage();
    drag(markerAt, 120);
    QVERIFY(m_show->markers().contains(2500));
    QCOMPARE(m_show->markers().value(2500).end, quint32(4500));
    QVERIFY(m_app->statusBar()->currentMessage().startsWith(why));
    QCOMPARE(saidCount, 2);

    // A marker double-clicked: no name field, said.
    QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, markerAt);
    settle();
    QVERIFY(!view->markerEditActive());
    QCOMPARE(saidCount, 3);

    // The marker lane's right-click: no menu (Operate), said.
    QPointer<QMenu> opened;
    QTimer closer;
    connect(&closer, &QTimer::timeout, this, [&]() {
        if (QWidget *pop = QApplication::activePopupWidget())
        {
            opened = qobject_cast<QMenu *>(pop);
            pop->close();
        }
    });
    closer.start(20);
    QContextMenuEvent menuAt(QContextMenuEvent::Mouse, vp->mapFrom(m_app, emptyLane),
                             m_app->mapToGlobal(emptyLane));
    QCoreApplication::sendEvent(vp, &menuAt);
    settle();
    closer.stop();
    QVERIFY(opened.isNull());
    QCOMPARE(saidCount, 4);

    // Design: the same drags move the clip and the marker, and say nothing.
    m_app->doc()->setMode(Doc::Design);
    settle();
    QVERIFY(!m_app->doc()->isShowLocked());
    QVERIFY(clip->cursor().shape() != Qt::ForbiddenCursor);
    locate();
    drag(clipAt, 120);
    QVERIFY2(sf->startTime() > clipStart, qPrintable(QString::number(sf->startTime())));
    locate();
    drag(markerAt, 120);
    QVERIFY(!m_show->markers().contains(2500));
    QCOMPARE(saidCount, 4);
}

void TimelineViewer_Test::aNewVideoPlaysThroughTheAppsPath()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    Doc *doc = m_app->doc();
    m_show = new Show(doc);
    m_show->setName(QStringLiteral("New video"));
    QVERIFY(doc->addFunction(m_show));
    Track *track = new Track();
    track->setName(QStringLiteral("Picture"));
    m_show->addTrack(track);
    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(m_show->id()));
    settle();
    QCOMPARE(sm()->m_show, m_show);
    sm()->m_showview->moveCursor(0);
    sm()->m_currentTrack = track;

    /* What Edit ▸ New video does once its file window gives the file
       (ShowManager::slotAddVideo()): the source set before the video is in
       the show, no length given, the clip at the playhead on the track. */
    Video *added = new Video(doc);
    QVERIFY(added->setSourceUrl(QStringLiteral(TIMELINEVIEWER_CLIP)));
    QVERIFY(doc->addFunction(added));
    sm()->addVideoItem(added, track);
    settle();
    QCOMPARE(track->showFunctions().count(), 1);
    ShowFunction *sf = track->showFunctions().first();
    m_video = qobject_cast<Video *>(doc->function(sf->functionID()));
    QVERIFY(m_video != nullptr);
    // Its length comes when it loads, as in the app.
    QVERIFY2(waitUntil([&]() { return sf->duration(doc) >= 2900; }, 15000),
             qPrintable(QStringLiteral("no length: source \"%1\" (%2), clip %3 ms, video %4 ms")
                        .arg(m_video->sourceUrl()).arg(QFile::exists(m_video->sourceUrl()))
                        .arg(sf->duration()).arg(m_video->totalDuration())));
    QCOMPARE(sf->startTime(), quint32(0));

    // The transport's Play, as the chip or Space does it.
    sm()->m_playAction->trigger();
    QString seen;
    bool clipPlayed = false;
    const bool moved = waitUntil([&]() {
        clipPlayed = clipPlayed || VideoProvider::outputSink(m_video->id()) != nullptr;
        const QChar c = colourAt(viewer()->frame());
        if (seen.isEmpty() || seen.right(1) != QString(c))
            seen += c;
        return c == QLatin1Char('B');
    }, 8000);
    sm()->slotStopPlayback();
    waitUntil([&]() { return !m_video->isRunning(); }, 4000);
    settle();
    QVERIFY2(clipPlayed, "the clip's own player never played");
    QVERIFY2(moved, qPrintable(QStringLiteral("the picture stayed (saw %1)").arg(seen)));
}

void TimelineViewer_Test::aMarkerDoubleClickShowsItsNameBox()
{
    QVERIFY(makeShowWithClip(QStringLiteral("Names"), 2000) != nullptr);
    // A long marker: its band runs well past where the name box sits.
    m_show->setMarker(2000, 30000, QStringLiteral("Bench"));
    MultiTrackView *view = sm()->m_showview;
    view->setMarkers(m_show->markers());
    view->setConfiguredLength(60000);
    view->centerOn(QPointF(view->getPositionFromTime(4000), TRACKS_TOP));
    settle();
    QWidget *vp = view->viewport();
    QWindow *win = m_app->windowHandle();
    const qreal laneY = (HEADER_HEIGHT + TRACKS_TOP) / 2.0;
    const QPoint at = vp->mapTo(m_app, view->mapFromScene(QPointF(view->getPositionFromTime(2000) + 40, laneY)));
    QCOMPARE(m_app->childAt(at), vp);

    QTest::mouseMove(win, at);
    settle();
    QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QVERIFY2(view->markerEditActive(), "a double-click on the marker opened no name box");
    QLineEdit *edit = qobject_cast<QLineEdit *>(view->m_markerEditProxy->widget());
    QVERIFY(edit != nullptr);
    QCOMPARE(edit->text(), QStringLiteral("Bench"));

    // On the screen: where the box is, the viewport shows the box, not the
    // marker's band (its default colour). Its right part, past the name's
    // text, pixel by pixel.
    const QRect box = view->mapFromScene(view->m_markerEditProxy->sceneBoundingRect()).boundingRect();
    const QImage shown = vp->grab().toImage();
    const qreal sdpr = shown.devicePixelRatio();
    int same = 0, total = 0;
    QString sample;
    for (int dx = 30; dx >= 4; dx -= 2)
    {
        const QColor a = shown.pixelColor(QPoint(box.left() + edit->width() - dx, box.center().y()) * sdpr);
        const QColor b(224, 168, 32);       // an uncoloured marker's band
        ++total;
        if (qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue()) >= 60)
            ++same;
        else if (sample.isEmpty())
            sample = a.name();
    }
    if (same * 10 < total * 7)
    {
        saveShot(vp, QStringLiteral("namebox-viewport.png"));
        saveShot(m_app, QStringLiteral("namebox-window.png"));
        qWarning("%s", qPrintable(QStringLiteral("box %1,%2 %3x%4 viewport %5x%6 proxy %7: ")
                 .arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height())
                 .arg(vp->width()).arg(vp->height()).arg(view->m_markerEditProxy->isVisible())
                 + itemsAt(view, QPoint(box.left() + edit->width() - 10, box.center().y()))));
    }
    QVERIFY2(same * 10 >= total * 7, qPrintable(QStringLiteral("the name box is painted over: %1 of %2 pixels "
                                                               "are not the marker's band (%3)").arg(same).arg(total).arg(sample)));

    // Typed and Enter: renamed.
    edit->setText(QStringLiteral("Bench2"));
    QTest::keyClick(edit, Qt::Key_Return);
    settle();
    QVERIFY(!view->markerEditActive());
    QCOMPARE(m_show->markers().value(2000).label, QStringLiteral("Bench2"));
}

void TimelineViewer_Test::newShowIsTheOneOnTheTimeline()
{
    Doc *doc = m_app->doc();
    // Two shows, the second in the list on the timeline, with a track.
    Show *first = new Show(doc);
    first->setName(QStringLiteral("full show"));
    QVERIFY(doc->addFunction(first));
    Show *shown = new Show(doc);
    shown->setName(QStringLiteral("zz show"));
    QVERIFY(doc->addFunction(shown));
    Track *old = new Track();
    old->setName(QStringLiteral("Old track"));
    shown->addTrack(old);
    sm()->updateShowsCombo();
    sm()->m_showsCombo->setCurrentIndex(sm()->m_showsCombo->findData(shown->id()));
    settle();
    QCOMPARE(sm()->m_show, shown);
    QCOMPARE(sm()->m_showsCombo->currentIndex(), 1);

    // Show ▸ New Show…, its name window answered: "New Show" sorts between them.
    QTimer namer;
    connect(&namer, &QTimer::timeout, this, [&]() {
        if (QInputDialog *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget()))
        {
            d->setTextValue(QStringLiteral("New Show"));
            d->accept();
        }
    });
    namer.start(50);
    sm()->m_addShowAction->trigger();
    namer.stop();
    settle();

    Show *made = nullptr;
    for (Function *f : doc->functionsByType(Function::ShowType))
        if (f->name() == QLatin1String("New Show"))
            made = qobject_cast<Show *>(f);
    QVERIFY(made != nullptr);
    QCOMPARE(sm()->m_show, made);
    QCOMPARE(sm()->m_showsCombo->currentData().toUInt(), made->id());
    // What the timeline draws is the new show: none of the old one's tracks.
    for (TrackItem *ti : sm()->m_showview->m_tracks)
        QVERIFY2(ti->getTrack() != old, "the timeline still shows the old show's track");
}

void TimelineViewer_Test::aVideoClipShowsAFilmstrip()
{
    if (!m_canDecode)
        QSKIP(qPrintable(QStringLiteral("Qt Multimedia can't decode the test clip on this platform: ") + m_whyNot));
    QVERIFY(makeShowWithClip(QStringLiteral("Picture"), 0) != nullptr);
    VideoItem *item = nullptr;
    for (ShowItem *si : sm()->m_showview->getItems())
        if (VideoItem *vi = qobject_cast<VideoItem *>(si))
            item = vi;
    QVERIFY(item != nullptr);
    QVERIFY2(waitUntil([&]() { return item->filmstrip() && !item->filmstrip()->isEmpty(); }, 20000),
             "no filmstrip in 20 s");
    FilmstripService::StripPtr strip = item->filmstrip();
    // 3 s: three thumbnails, at 0.5, 1.5, 2.5 s: red, green, blue.
    QCOMPARE(strip->count(), 3);
    QString colours;
    for (int i = 0; i < strip->count(); ++i)
        colours += colourAt(strip->frame(i));
    QCOMPARE(colours, QStringLiteral("RGB"));
    QVERIFY(strip->frame(0).height() <= VideoFilmstrip::ThumbHeight);

    // Drawn on the clip: a thumbnail's colour where its tile sits.
    const QRectF r = item->boundingRect();
    QImage img(r.size().toSize(), QImage::Format_RGB32);
    img.fill(Qt::black);
    {
        QPainter p(&img);
        QStyleOptionGraphicsItem opt;
        opt.exposedRect = r;
        item->paint(&p, &opt, nullptr);
    }
    const QColor at = img.pixelColor(qMin(30, img.width() / 2), 50);
    const bool rgb = (at.red() > 150 && at.green() < 100) || (at.green() > 150 && at.red() < 100)
                     || (at.blue() > 150 && at.red() < 100);
    QVERIFY2(rgb, qPrintable(QStringLiteral("no thumbnail drawn on the clip: %1").arg(at.name())));

    // Kept: a second clip of the same file builds nothing again.
    const int builds = FilmstripService::instance()->builds();
    QVERIFY(!FilmstripService::instance()->request(QStringLiteral(TIMELINEVIEWER_CLIP)).isNull());
    QCOMPARE(FilmstripService::instance()->builds(), builds);
}

void TimelineViewer_Test::viewerShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    QVERIFY(QDir().mkpath(dir));
    QVERIFY(makeShowWithClip() != nullptr);
    if (m_canDecode)
        waitUntil([&]() { return !FilmstripService::instance()->lookup(QStringLiteral(TIMELINEVIEWER_CLIP)).isNull(); },
                  20000);
    // Zoomed in, so the filmstrip shows its pictures along the clip.
    sm()->m_showview->stepZoom(12);
    settle();
    for (const QSize &z : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        const QString at = QStringLiteral("%1x%2").arg(z.width()).arg(z.height());
        m_app->resize(z);
        settle();
        moveTo(2500);
        if (m_canDecode)
            waitForFrameAt(1500);
        settle();
        QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("viewer-docked-%1.png").arg(at))));
        // In its own window: the window, and the tab without it.
        sm()->viewerDock()->breakOut();
        settle();
        moveTo(3500);
        if (m_canDecode)
            waitForFrameAt(2500);
        settle();
        QVERIFY(sm()->viewerDock()->floatingWindow()->grab().save(
            QDir(dir).filePath(QStringLiteral("viewer-window-%1.png").arg(at))));
        QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("viewer-out-main-%1.png").arg(at))));
        sm()->viewerDock()->putBack();
        settle();
        // Nothing under the playhead: it says so, quietly.
        moveTo(200);
        settle();
        QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("viewer-novideo-%1.png").arg(at))));
    }
}

void TimelineViewer_Test::rigShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    QVERIFY(QDir().mkpath(dir));
    /* A real rig to look at: the rainbow movers from the repo's
       test workspaces (a bare rig otherwise), the clip on a show of its own */
    const QString rigShow = QFileInfo(QStringLiteral(TIMELINEVIEWER_CLIP)).dir()
                                .filePath(QStringLiteral("../../../test-workspaces/rainbow-movers.qlcc"));
    if (QFile::exists(rigShow))
    {
        QCOMPARE(m_app->loadXML(rigShow), QFile::NoError);
        if (m_app->doc()->mode() != Doc::Design)
            m_app->doc()->setMode(Doc::Design);
        bringShowsForward();
        settle();
    }
    QVERIFY(makeShowWithClip() != nullptr);
    sm()->setRigShown(true);
    for (const QSize &z : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        const QString at = QStringLiteral("%1x%2").arg(z.width()).arg(z.height());
        m_app->resize(z);
        settle();
        moveTo(2500);
        if (m_canDecode)
            waitForFrameAt(1500);
        settle();
        QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("rig-beside-viewer-%1.png").arg(at))));
        sm()->setViewerShown(false);
        settle();
        QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("rig-alone-%1.png").arg(at))));
        sm()->setViewerShown(true);
        settle();
    }
    // The toolbar's View menu, open.
    m_app->resize(QSize(1280, 800));
    settle();
    QToolButton *view = sm()->m_toolbar->findChild<QToolButton *>(QStringLiteral("timelineViewMenu"));
    QVERIFY(view != nullptr);
    QMenu *menu = view->menu();
    QTimer::singleShot(300, menu, [menu, dir]() {
        menu->grab().save(QDir(dir).filePath(QStringLiteral("view-menu.png")));
        menu->window()->grab().save(QDir(dir).filePath(QStringLiteral("view-menu-window.png")));
        menu->close();
    });
    QTimer::singleShot(200, this, [this, dir]() {
        m_app->grab().save(QDir(dir).filePath(QStringLiteral("view-menu-app.png")));
    });
    view->showMenu();
}

QTEST_MAIN(TimelineViewer_Test)
