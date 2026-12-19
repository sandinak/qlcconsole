/*
  Q Light Controller Plus
  helpshots.h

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

#ifndef HELPSHOTS_H
#define HELPSHOTS_H

#include <QPointer>
#include <QObject>
#include <QMargins>
#include <QImage>
#include <QList>
#include <QRect>
#include <QRectF>
#include <QStringList>
#include <QPoint>

#include <functional>

class QWidget;
class App;

/**
 * The pictures in the help. When QLC_HELP_SHOTS names a folder, the app runs
 * a fixed list of shots once it has loaded its show: each sets up a view,
 * grabs it (offscreen too) and marks the controls the guide talks about with
 * numbered outlines, then writes "<name>.png" there. The app quits after the
 * last one. QLC_HELP_SHOTS_ONLY=<name substring> runs only those that match.
 * tools/help-shots.sh runs it on the demo show into docs/images.
 *
 * QLC_SITE_REEL names a folder instead for the website's video clips: the
 * same, but each clip is a few seconds of frames (sitereel.cpp;
 * QLC_SITE_REEL_ONLY picks clips). tools/site-reel.sh runs and encodes it.
 */
class HelpShots final : public QObject
{
    Q_OBJECT

public:
    /** Where a callout's number sits; Auto picks by the control's size. */
    enum Place { Auto, Corner, Above, Left, Right, Below };

    /** A numbered outline round a control. */
    struct Callout
    {
        QPointer<QWidget> widget;
        QRect rect;             // in the grabbed widget's coordinates, when no widget
        int number = 0;
        Place place = Auto;
    };

    /** What a shot's setup leaves for the grab. */
    struct Frame
    {
        QPointer<QWidget> grab;
        QList<Callout> callouts;
        QRect crop;             // part of the grab to keep; empty = all of it
        QMargins pad;           // room added round the grab, for numbers outside it
        bool saved = false;     // the setup took the picture itself (a modal dialog)
        /** A window of its own (a popup menu) drawn over the grab at
            @a at, in the grab's coordinates: the grab alone leaves it out. */
        QPointer<QWidget> overlay;
        QPoint overlayAt;
    };

    struct Shot
    {
        QString name;
        std::function<Frame()> setup;
        std::function<void()> cleanup;
    };

    /** With QLC_HELP_SHOTS set, points every QSettings at a fresh, empty
        folder for this run. Call before the QApplication is made. */
    static void isolateSettings();

    /** Starts the shots if QLC_HELP_SHOTS is set; does nothing otherwise. */
    static void runIfRequested(App *app);

    /** Draws @a frame's callouts onto @a image (a grab of frame.grab). A
        number never sits on other text on show; one with no free place
        round its control is named in @a covers (CourseShow_Test fails it). */
    static QImage annotate(const QImage &image, const Frame &frame, QStringList *covers = nullptr);

    /** What a clip of the site's reel shows: @a grab, and @a pip (the Rig
        Overview, say) small in its lower right corner when set. */
    struct ReelView
    {
        QPointer<QWidget> grab;
        QPointer<QWidget> pip;
        /** A pip that comes and goes (a dialog): asked each frame, NULL for
            none; instead of @a pip when set. */
        std::function<QWidget *()> pipNow;
        /** Where the pip sits, as fractions of the frame; empty: lower right. */
        QRectF pipAt;
    };

    /** One clip of the site's reel (sitereel.cpp): @a setup sets the view
        up, @a at moves it on, called each frame with the time into the clip. */
    struct Clip
    {
        QString name;
        int lengthMs = 6000;
        std::function<ReelView()> setup;
        std::function<void(int ms)> at;
        std::function<void()> cleanup;
    };

private:
    HelpShots(App *app, const QString &outDir, const QString &only);

    QList<Shot> shots();
    void next();
    void take(const Shot &shot);
    /** Grabs @a frame, marks it and writes "<name>.png"; false on a failure. */
    bool save(const QString &name, const Frame &frame);

    /** The reel (QLC_SITE_REEL): the clips, and the recording of one into
        "<name>/NNNNN.jpg" with "<name>/frames.txt", an ffmpeg concat list
        holding each frame's time on screen (tools/site-reel.sh encodes it). */
    QList<Clip> clips();
    void nextClip();
    bool record(const Clip &clip);

private:
    App *m_app;
    QString m_outDir;
    QString m_only;
    QList<Shot> m_queue;
    QList<Clip> m_clips;
    int m_failed;
};

#endif
