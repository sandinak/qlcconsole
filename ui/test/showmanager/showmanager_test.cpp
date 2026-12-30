/*
  Q Light Controller Plus - Unit test
  showmanager_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QScopeGuard>
#include <functional>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "showmanager.h"
#include "menubutton.h"
#include "multitrackview.h"
#include "sequenceitem.h"
#include "trackitem.h"
#include "showtimelineeditor.h"
#include "showitem.h"
#include "headeritems.h"
#include "transportclick.h"
#include "songtempodialog.h"
#include "audioitem.h"
#undef protected
#undef private

#include "contextmenus.h"
#include "showmanager_test.h"
#include "showfunction.h"
#include "track.h"
#include "scene.h"
#include "sequence.h"
#include <QComboBox>
#include <QGraphicsSceneMouseEvent>
#include "show.h"
#include "showtreecontroller.h"
#include "chaser.h"
#include "genericfader.h"
#include "chaserstep.h"
#include "doc.h"
#include "qlcclipboard.h"
#include "outputrulekeeper.h"
#include "fixturerest.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "fixture.h"
#include "audio.h"
#include "audiorenderer.h"
#include <QInputDialog>
#include <QElapsedTimer>
#include <atomic>
#include <climits>
#include "efx.h"
#include <QBuffer>
#include <QDir>
#include <QDropEvent>
#include <QMimeData>
#include <QTemporaryDir>
#include <QLineEdit>
#include <QMessageBox>
#include <QAbstractButton>
#include <QLabel>
#include <QGraphicsProxyWidget>
#include <QMenu>
#include <QUrl>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include "headeritems.h"
#include "functionstreewidget.h"
#include <QTimer>
#include <QToolButton>
#include <QDoubleSpinBox>
#include <QContextMenuEvent>
#include <QScrollBar>
#include <QSignalSpy>
#include <QApplication>
#include <QPalette>
#include <QToolBar>
#include "controlmap.h"
#include "boardtransport.h"
#include "surfacelayout.h"
#include "timecodesource.h"
#include "video.h"
#include "audioplugincache.h"
#include <QXmlStreamWriter>
#include <QXmlStreamReader>

void ShowManager_Test::init()
{
    m_doc = new Doc(this);
    Scene *a = new Scene(m_doc);
    a->setName("A");
    m_doc->addFunction(a);
    m_sceneA = a->id();
    Scene *b = new Scene(m_doc);
    b->setName("B");
    m_doc->addFunction(b);
    m_sceneB = b->id();

    m_show = new Show(m_doc);
    m_show->setName("Timeline");
    m_doc->addFunction(m_show);
    Track *t = new Track();
    t->setName("Lights");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(m_sceneA);
    sf->setStartTime(1000);
    sf->setDuration(2000);

    m_manager = new ShowManager(nullptr, m_doc);
    m_manager->updateShowsCombo();
    QCOMPARE(m_manager->m_show, m_show);
    QVERIFY(m_manager->m_undoStack.isEmpty());
    QVERIFY(!m_manager->m_undoAction->isEnabled());
}

void ShowManager_Test::cleanup()
{
    Audio::setRendererFactory(Audio::RendererFactory());
    delete m_manager;
    m_manager = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

/* The question Delete show… asks, answered Yes. */
static void deleteTheShow(ShowManager *manager, QString *asked = nullptr)
{
    QTimer::singleShot(0, [asked]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box != nullptr && box->button(QMessageBox::Yes) != nullptr);
        if (asked != nullptr)
            *asked = box->text();
        box->button(QMessageBox::Yes)->click();
    });
    manager->slotDeleteShow();
}

static Show *secondTimeline(Doc *doc, quint32 scene)
{
    Show *second = new Show(doc);
    second->setName("Zugabe");
    doc->addFunction(second);
    Track *t = new Track();
    t->setName("Encore");
    second->addTrack(t);
    ShowFunction *sf = t->createShowFunction(scene);
    sf->setStartTime(500);
    sf->setDuration(4000);
    return second;
}

void ShowManager_Test::deletingTheSecondTimelineShowsTheFirst()
{
    const quint32 second = secondTimeline(m_doc, m_sceneB)->id();
    m_manager->updateShowsCombo();
    m_manager->m_showsCombo->setCurrentIndex(m_manager->m_showsCombo->findData(second));
    QCOMPARE(m_manager->m_show->id(), second);

    QString asked;
    deleteTheShow(m_manager, &asked);
    QVERIFY2(asked.contains("Zugabe") && asked.contains("Undo brings it back"), qPrintable(asked));
    QVERIFY(m_doc->function(second) == nullptr);
    QCOMPARE(m_manager->m_showsCombo->count(), 1);
    QVERIFY2(m_manager->m_show == m_show, "the page has no timeline, though one is left");
    QCOMPARE(m_manager->m_selectedShowIndex, 0);

    // Alive: a drop lands on its track.
    m_manager->slotFunctionDropped(m_sceneB, 5000, m_show->tracks().first());
    QCOMPARE(m_show->tracks().first()->showFunctions().size(), 2);
}

void ShowManager_Test::undoBringsADeletedTimelineBack()
{
    const quint32 second = secondTimeline(m_doc, m_sceneB)->id();
    m_manager->updateShowsCombo();

    // The one shown, and the other.
    for (quint32 id : { second, m_show->id() })
    {
        m_manager->m_showsCombo->setCurrentIndex(m_manager->m_showsCombo->findData(id));
        QCOMPARE(m_manager->m_show->id(), id);
        const QString track = m_manager->m_show->tracks().first()->name();
        deleteTheShow(m_manager);
        QVERIFY(m_doc->function(id) == nullptr);
        QVERIFY(m_manager->m_undoAction->isEnabled());

        m_manager->slotUndo();
        Show *back = qobject_cast<Show *>(m_doc->function(id));
        QVERIFY(back != nullptr);
        QCOMPARE(m_manager->m_show, back);
        QCOMPARE(m_manager->m_showsCombo->currentData().toUInt(), id);
        QCOMPARE(back->tracks().size(), 1);
        QCOMPARE(back->tracks().first()->name(), track);
        QCOMPARE(back->tracks().first()->showFunctions().size(), 1);
        QVERIFY(!m_manager->m_undoAction->isEnabled());
    }
    m_show = qobject_cast<Show *>(m_manager->m_show);

    // The last one: the page is empty, and Undo still brings it back.
    deleteTheShow(m_manager);
    deleteTheShow(m_manager);
    QCOMPARE(m_manager->m_showsCombo->count(), 0);
    QVERIFY(m_manager->m_show == nullptr);
    m_manager->slotUndo();
    QVERIFY(m_manager->m_show != nullptr);
}

void ShowManager_Test::undoTakesBackADrop()
{
    Track *t = m_show->tracks().first();
    m_manager->slotFunctionDropped(m_sceneB, 5000, t);
    t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 2);
    QVERIFY(m_manager->m_undoAction->isEnabled());

    m_manager->m_undoAction->trigger();
    QCOMPARE(m_show->tracks().count(), 1);
    t = m_show->tracks().first();
    QCOMPARE(t->name(), QStringLiteral("Lights"));
    QCOMPARE(t->showFunctions().count(), 1);
    ShowFunction *sf = t->showFunctions().first();
    QCOMPARE(sf->functionID(), m_sceneA);
    QCOMPARE(sf->startTime(), quint32(1000));
    QCOMPARE(sf->duration(), quint32(2000));
    QVERIFY(!m_manager->m_undoAction->isEnabled());      // nothing more to undo
    QVERIFY(m_doc->isModified());
}

void ShowManager_Test::undoPutsAMarkerBack()
{
    m_show->setMarker(1000, 3000, "Verse", QColor("#4a90d9"));
    m_show->setMarkerCueList(1000, m_sceneB);             // any function id is a link
    QCOMPARE(m_show->markerCueList(1000), m_sceneB);

    m_manager->slotMarkerRelabel(1000, "Chorus");
    QCOMPARE(m_show->markers().value(1000).label, QStringLiteral("Chorus"));

    m_manager->slotUndo();
    QVERIFY(m_show->markers().contains(1000));
    QCOMPARE(m_show->markers().value(1000).label, QStringLiteral("Verse"));
    QCOMPARE(m_show->markers().value(1000).end, quint32(3000));
    QCOMPARE(m_show->markerCueList(1000), m_sceneB);
}

void ShowManager_Test::aCueSnapsToAMarker()
{
    MultiTrackView *v = m_manager->m_showview;
    m_show->setMarker(10000, 20000, "Chorus", QColor("#4a90d9"));
    v->setMarkers(m_show->markers());
    const double msPerPx = double(v->getTimeFromPosition(TRACK_WIDTH + 200)) / 200.0;
    QVERIFY(msPerPx > 0);

    bool snapped = false;
    QCOMPARE(v->snapToMarker(10000 + quint32(3 * msPerPx), &snapped), quint32(10000));
    QVERIFY(snapped);
    QCOMPARE(v->snapToMarker(20000 - quint32(2 * msPerPx), &snapped), quint32(20000));   // its end too
    QVERIFY(snapped);
    const quint32 farAway = 10000 + quint32(60 * msPerPx);
    QCOMPARE(v->snapToMarker(farAway, &snapped), farAway);
    QVERIFY(!snapped);
}

/* Five sections inside a dozen seconds, as a song's hits and fills are
   marked: a Stop Here, a cue-list link, short and long names. */
static void addCloseMarkers(Show *show, quint32 cueList)
{
    show->setMarker(0, 6000, QStringLiteral("Intro"), QColor("#e0a820"));
    show->setMarker(6000, 8000, QStringLiteral("Verse 1"), QColor("#4a90d9"));
    show->setMarker(8000, 9500, QStringLiteral("Pre-Chorus build"), QColor("#5aa469"));
    show->setMarker(9500, 10300, QStringLiteral("Chorus big drop"), QColor("#c0504d"));
    show->setMarker(10300, 11300, QStringLiteral("Hit"), QColor("#8e6fb0"));
    show->setMarkerStopHere(10300, true);
    show->setMarker(11300, 30000, QStringLiteral("Bridge"), QColor("#3fa8a0"));
    show->setMarkerCueList(11300, cueList);
}

void ShowManager_Test::closeMarkersShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    addSong(0, 60000);
    addCloseMarkers(m_show, m_sceneB);
    MultiTrackView *v = m_manager->m_showview;
    v->setMarkers(m_show->markers());
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_manager->resize(sz);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        for (const int zoom : { 3, 6 })
        {
            v->m_timeSlider->setValue(zoom);
            v->horizontalScrollBar()->setValue(0);
            for (int i = 0; i < 4; ++i)
                QCoreApplication::processEvents();
            QVERIFY(m_manager->grab().save(QDir(dir).filePath(
                QStringLiteral("markers-close-zoom%1-%2x%3.png").arg(zoom).arg(sz.width()).arg(sz.height()))));
        }
    }
    m_manager->hide();
}

void ShowManager_Test::closeMarkerNamesNeverOverlap()
{
    addSong(0, 60000);
    addCloseMarkers(m_show, m_sceneB);
    MultiTrackView *v = m_manager->m_showview;
    v->setMarkers(m_show->markers());
    m_manager->resize(1024, 640);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    const QFontMetricsF fm(v->markerFont());
    const QList<quint32> keys = m_show->markers().keys();
    for (int zoom = v->m_timeSlider->minimum(); zoom <= v->m_timeSlider->maximum(); ++zoom)
    {
        v->m_timeSlider->setValue(zoom);
        for (const int scroll : { 0, 40 })
        {
            v->horizontalScrollBar()->setValue(scroll);
            const qreal clampLeft = v->mapToScene(0, 0).x() + TRACK_WIDTH;
            const QList<MultiTrackView::MarkerLabel> l = v->markerLabels(m_show->markers(), fm, clampLeft);
            QCOMPARE(l.count(), keys.count());
            for (int i = 0; i < l.count(); ++i)
            {
                const QString tag = QStringLiteral("zoom %1 scroll %2 marker %3").arg(zoom).arg(scroll).arg(l[i].key);
                if (l[i].label.isEmpty())
                    QVERIFY2(l[i].text.isEmpty(), qPrintable(tag));
                else
                {
                    QVERIFY2(fm.horizontalAdvance(l[i].text) <= l[i].label.width() + 0.01, qPrintable(tag + " cut"));
                    QVERIFY2(l[i].label.left() >= clampLeft, qPrintable(tag + " under the track names"));
                    if (i + 1 < l.count())
                        QVERIFY2(l[i].label.right() <= v->getPositionFromTime(l[i + 1].key),
                                 qPrintable(tag + " runs into the next marker"));
                }
                for (int j = 0; j < l.count(); ++j)
                {
                    if (j == i)
                        continue;
                    QVERIFY2(!l[i].label.intersects(l[j].label), qPrintable(tag + " overlaps a name"));
                    QVERIFY2(!l[i].label.intersects(l[j].icon), qPrintable(tag + " overlaps a flag"));
                }
            }
        }
    }

    // Zoomed in, a long section shows its whole name; zoomed out, the short
    // one hides its name and keeps its flag.
    v->horizontalScrollBar()->setValue(0);
    v->m_timeSlider->setValue(v->m_timeSlider->minimum());
    QList<MultiTrackView::MarkerLabel> l = v->markerLabels(m_show->markers(), fm, TRACK_WIDTH);
    QVERIFY(l.first().full);
    QCOMPARE(l.first().text, QStringLiteral("Intro"));
    QVERIFY(l.last().text.endsWith(QStringLiteral("Bridge")));   // ⏵ Bridge: a linked cue list
    v->m_timeSlider->setValue(6);
    l = v->markerLabels(m_show->markers(), fm, TRACK_WIDTH);
    QCOMPARE(l.at(3).key, quint32(9500));
    QVERIFY(l.at(3).text.isEmpty());
    QVERIFY(l.at(3).label.isEmpty());
    QVERIFY(!l.at(3).icon.isEmpty());
    m_manager->hide();
}

void ShowManager_Test::hoveringAMarkerNamesIt()
{
    addSong(0, 60000);
    addCloseMarkers(m_show, m_sceneB);
    MultiTrackView *v = m_manager->m_showview;
    v->setMarkers(m_show->markers());
    m_manager->resize(1024, 640);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    v->m_timeSlider->setValue(3);
    v->horizontalScrollBar()->setValue(0);
    QCoreApplication::processEvents();

    const QString tip = v->markerToolTip(9500);
    QVERIFY2(tip.startsWith(QStringLiteral("Chorus big drop\n")), qPrintable(tip));
    QVERIFY2(tip.contains(QStringLiteral("0:09.5")) && tip.contains(QStringLiteral("0:10.3")), qPrintable(tip));
    QVERIFY(v->markerToolTip(10300).contains(QStringLiteral("Stop Here")));
    QVERIFY(v->markerToolTip(77).isEmpty());

    auto moveTo = [v](const QPointF &scenePt) {
        const QPoint vp = v->mapFromScene(scenePt);
        QMouseEvent me(QEvent::MouseMove, QPointF(vp), QPointF(v->viewport()->mapToGlobal(vp)),
                       Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        v->mouseMoveEvent(&me);
    };
    // In the lane, the middle of the short Chorus section
    const qreal mid = (v->getPositionFromTime(9500) + v->getPositionFromTime(10300)) / 2.0;
    moveTo(QPointF(mid, HEADER_HEIGHT + MARKER_LANE_HEIGHT / 2.0));
    QCOMPARE(v->hoveredMarker(), quint32(9500));
    QVERIFY2(v->toolTip().startsWith(tip), qPrintable(v->toolTip()));

    // On the ruler, at its flag (its name is hidden at this zoom)
    moveTo(QPointF(v->getPositionFromTime(9500) + 1, HEADER_HEIGHT / 2.0));
    QCOMPARE(v->hoveredMarker(), quint32(9500));
    QCOMPARE(v->toolTip(), tip);

    // Away from every marker, then out of the view: nothing lit
    moveTo(QPointF(v->getPositionFromTime(50000), TRACKS_TOP + 5));
    QCOMPARE(v->hoveredMarker(), quint32(UINT_MAX));
    moveTo(QPointF(mid, HEADER_HEIGHT + 4));
    QCOMPARE(v->hoveredMarker(), quint32(9500));
    QEvent leave(QEvent::Leave);
    v->viewportEvent(&leave);
    QCOMPARE(v->hoveredMarker(), quint32(UINT_MAX));
    m_manager->hide();
}

void ShowManager_Test::severalSongsInlineOnATrack()
{
    Audio *a = new Audio(m_doc);
    a->setName("One");
    m_doc->addFunction(a);
    Track *t = new Track();
    t->setName("Music");
    m_show->addTrack(t);
    m_manager->updateMultiTrackView();   // the track's header
    m_manager->m_currentTrack = t;
    ShowFunction *s1 = m_manager->placeAudio(a, t, 60000, 0);
    QVERIFY(s1 != nullptr);
    AudioItem *au = nullptr;
    foreach (ShowItem *it, m_manager->m_showview->m_items)
        if (it->showFunction() == s1)
            au = qobject_cast<AudioItem *>(it);
    QVERIFY(au != nullptr);

    // Trim the end off the first song: its clip is 30 s now.
    au->setDuration(30000, false);
    QCOMPARE(s1->duration(), quint32(30000));
    QVERIFY(au->getWidth() < 60000 / 20);   // shorter on screen too
    // The trimmed-off tail is free ...
    QVERIFY(!m_manager->checkOverlapping(35000, 20000));
    QVERIFY(!m_manager->checkOverlapping(30000, 20000));   // touching is not overlap
    // ... its visible part is not.
    QVERIFY(m_manager->checkOverlapping(10000, 5000));

    Audio *b = new Audio(m_doc);
    b->setName("Two");
    m_doc->addFunction(b);
    ShowFunction *s2 = m_manager->placeAudio(b, t, 20000, 35000);
    QCOMPARE(s2->startTime(), quint32(35000));       // inside the old tail: accepted

    // A third dropped on song one's visible part snaps after it, before song two.
    Audio *c = new Audio(m_doc);
    c->setName("Three");
    m_doc->addFunction(c);
    ShowFunction *s3 = m_manager->placeAudio(c, t, 5000, 10000);
    QCOMPARE(s3->startTime(), quint32(30000));
    // One that does not fit before song two goes after it.
    Audio *d = new Audio(m_doc);
    m_doc->addFunction(d);
    ShowFunction *s4 = m_manager->placeAudio(d, t, 10000, 31000);
    QCOMPARE(s4->startTime(), quint32(55000));
    // The footer names the track by exactly what its header shows.
    QString header;
    foreach (TrackItem *ti, m_manager->m_showview->m_tracks)
        if (ti->getTrack() == t)
            header = ti->m_name;
    QCOMPARE(header, QString("Music"));
    QVERIFY(m_manager->m_statusLabel->text().contains("\"" + header + "\""));

    QCOMPARE(t->showFunctions().count(), 4);
    // Each song keeps its own tempo span, on its clip.
    foreach (ShowFunction *sf, t->showFunctions())
        sf->setTempo(120, 0, ShowFunction::TempoManual);
    const QList<ShowSongTempo> songs = Show::songTemposOf(t->showFunctions());
    QCOMPARE(songs.count(), 4);
    QCOMPARE(songs[0].end, quint32(30000));
    QCOMPARE(songs[1].start, quint32(30000));
    QCOMPARE(songs[1].end, quint32(35000));
    QCOMPARE(songs[2].end, quint32(55000));
}

void ShowManager_Test::aPlaceLeftOfZeroIsTimeZero()
{
    MultiTrackView *v = m_manager->m_showview;
    const qreal zero = v->getPositionFromTime(0);
    // pixels per ms at this zoom (from a long time: positions are whole pixels)
    const qreal perMs = (v->getPositionFromTime(600000) - zero) / 600000.0;
    QVERIFY(perMs > 0);
    QCOMPARE(v->getTimeFromPosition(zero), quint32(0));
    const qint64 tenS = v->getTimeFromPosition(zero + 10000 * perMs);
    QVERIFY2(qAbs(tenS - 10000) <= qint64(2.0 / perMs) + 1, qPrintable(QString::number(tenS)));
    // 20 s before 0 (where the left-trim test drags), and far left of it: 0
    QCOMPARE(v->getTimeFromPosition(zero - 20000 * perMs), quint32(0));
    QCOMPARE(v->getTimeFromPosition(-100000.0), quint32(0));
    // beyond what a quint32 of ms holds: its largest, not wrapped
    QCOMPARE(v->getTimeFromPosition(zero + 5.0e9 * perMs), quint32(UINT_MAX));
}

void ShowManager_Test::aLeftTrimSkipsTheFile()
{
    Audio *song = addSong(5000, 60000);
    Track *t = m_show->tracks().last();
    ShowFunction *sf = t->showFunctions().first();
    AudioItem *au = nullptr;
    foreach (ShowItem *it, m_manager->m_showview->m_items)
        if (it->showFunction() == sf)
            au = qobject_cast<AudioItem *>(it);
    QVERIFY(au != nullptr);
    MultiTrackView *v = m_manager->m_showview;

    // Drag the left edge 10 s to the right.
    const qreal pxPer10s = v->getPositionFromTime(10000) - v->getPositionFromTime(0);
    au->setPos(au->x() + pxPer10s, au->y());
    au->setWidth(au->getWidth() - int(pxPer10s));
    v->slotItemResized(au, true);
    QVERIFY(qAbs(int(sf->startTime()) - 15000) < 100);
    const quint32 off = sf->sourceOffset();
    QVERIFY(qAbs(int(off) - 10000) < 100);
    QVERIFY(qAbs(int(sf->startTime() + sf->duration()) - 65000) < 100);   // the right edge stays (a pixel of rounding)

    // Dragging back past the file's start only goes as far as its start.
    au->setPos(au->x() - 3 * pxPer10s, au->y());
    au->setWidth(au->getWidth() + int(3 * pxPer10s));
    v->slotItemResized(au, true);
    QCOMPARE(sf->sourceOffset(), quint32(0));
    QVERIFY(qAbs(int(sf->startTime()) - 5000) < 100);

    // Back to a trim of exactly 10 s and play from before the clip: the song
    // starts at its clip's start, 10 s into the file.
    sf->setStartTime(15000);
    sf->setSourceOffset(10000);
    sf->setDuration(50000);
    m_manager->updateMultiTrackView();
    m_show->start(m_doc->masterTimer(), FunctionParent::master(), 15000);
    ticks(3);
    QVERIFY(song->isRunning());
    QVERIFY2(song->elapsed() >= 10000 && song->elapsed() < 10300, qPrintable(QString::number(song->elapsed())));
    m_show->stop(FunctionParent::master());
    ticks(3);

    // The offset survives an undo snapshot and a save/reload of the show.
    sf = m_show->tracks().last()->showFunctions().first();
    QCOMPARE(sf->sourceOffset(), quint32(10000));
    m_manager->pushUndoSnapshot();
    m_manager->slotFunctionDropped(m_sceneB, 0, m_show->tracks().first());
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().last()->showFunctions().first()->sourceOffset(), quint32(10000));
}

void ShowManager_Test::aSongsWaveformSitsOnItsOwnBars()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    const QString path = makeWav("one-click.wav", 10, 3000);
    MultiTrackView *v = m_manager->m_showview;
    Audio *a = new Audio(m_doc);
    a->setName("Click");
    QVERIFY(a->setSourceFileName(path));
    m_doc->addFunction(a);
    Track *t = new Track();
    t->setName("Music");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(a->id());
    for (quint32 trim : { 1000u, 0u })
    {
        // the file's 0 at 4 s on the timeline either way
        sf->setStartTime(4000 + trim);
        sf->setSourceOffset(trim);
        sf->setDuration(10000 - trim);
        sf->setTempo(120, 3000, ShowFunction::TempoManual);     // bar 1 on the click (the file's 3 s)
        m_show->setTimeDivision(Show::BPM_4_4, 120);
        m_manager->updateMultiTrackView();
        v->refreshSongTempos();

        AudioItem *au = nullptr;
        foreach (ShowItem *i, v->getItems())
            if (i->showFunction() == sf)
                au = qobject_cast<AudioItem *>(i);
        QVERIFY(au != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(au->peaks().isNull() == false, 10000);

        // The item drawn with its waveform and without it: the click is the
        // column that differs most.
        auto draw = [au](int mode) {
            au->setWaveformMode(mode);
            QImage img(int(au->boundingRect().width()) + 1, int(au->boundingRect().height()) + 1,
                       QImage::Format_ARGB32);
            img.fill(Qt::transparent);
            QPainter p(&img);
            QStyleOptionGraphicsItem opt;
            opt.exposedRect = au->boundingRect();
            au->paint(&p, &opt, nullptr);
            p.end();
            return img;
        };
        const QImage with = draw(1);            // the mixed waveform
        const QImage without = draw(AudioItem::Hidden);
        au->setWaveformMode(1);
        int bestX = -1, best = 0;
        for (int x = 0; x < with.width(); x++)
        {
            int n = 0;
            for (int y = 0; y < with.height(); y++)
                n += with.pixel(x, y) != without.pixel(x, y) ? 1 : 0;
            if (n > best)
            {
                best = n;
                bestX = x;
            }
        }
        QVERIFY(bestX >= 0);
        const double clickX = au->x() + bestX + 0.5;

        // Bar 1's line of the song's own grid (not the show's bar 1 at 0), in the scene
        const double k = v->m_header->pxPerMs();
        double barX = -1;
        v->m_header->forEachGridLine(0, 100000, [&](qreal x, bool major, int label)
        {
            if (major && label == 1 && barX < 0 && x > double(sf->startTime()) * k)
                barX = TRACK_WIDTH + x;
        });
        const double wantX = v->getPositionFromTime(7000);
        qInfo("trim %u: the click drawn at x %.1f, bar 1 at %.1f, 7 s at %.1f",
              trim, clickX, barX, wantX);
        QVERIFY2(qAbs(clickX - wantX) <= 1.5, qPrintable(QString("click at %1, want %2").arg(clickX).arg(wantX)));
        QVERIFY2(qAbs(barX - clickX) <= 1.5, qPrintable(QString("bar 1 at %1, click at %2").arg(barX).arg(clickX)));
    }
}

/* The same picture on any code: three songs on one lane, the first trimmed
   at both ends, built with the model only (no placement helper). */
void ShowManager_Test::songsInlineShots()
{
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shotDir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    Track *t = new Track();
    t->setName("Music");
    m_show->addTrack(t);
    const struct { const char *name; quint32 start, dur, off; } songs[] =
        { { "Opening", 20000, 30000, 10000 }, { "Second", 52000, 60000, 0 }, { "Third", 112000, 45000, 0 } };
    for (const auto &sg : songs)
    {
        Audio *a = new Audio(m_doc);
        a->setName(sg.name);
        m_doc->addFunction(a);
        ShowFunction *sf = t->createShowFunction(a->id());
        sf->setStartTime(sg.start);
        sf->setDuration(sg.dur);
        sf->setSourceOffset(sg.off);
    }
    m_manager->updateMultiTrackView();
    static const QSize sizes[] = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        m_manager->resize(sz);
        m_manager->show();
        QCoreApplication::processEvents();
        QVERIFY(m_manager->grab().save(QDir(shotDir).filePath(
            QString("songs-inline-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
}

void ShowManager_Test::drawsWithoutTheAudioFile()
{
    Audio *a = new Audio(m_doc);
    a->setName("Song");
    m_doc->addFunction(a);
    a->setSourceFileName("/no/such/dir/song.wav");
    Track *t = m_show->tracks().first();
    t->createShowFunction(a->id())->setStartTime(0);
    m_manager->m_showview->setMarkers(QMap<quint32, ShowMarker>{ { 0, ShowMarker(5000, "Intro", QColor("#4a90d9")) } });
    m_manager->updateMultiTrackView();
    QVERIFY(m_manager->m_showview->firstAudioItem() != nullptr);
    m_manager->resize(900, 400);
    const QImage img = m_manager->grab().toImage();
    QVERIFY(!img.isNull());
}

void ShowManager_Test::undoKeepsEveryTracksSettings()
{
    Track *t = m_show->tracks().first();
    t->setHoldLast(true);
    t->setSoloSafe(true);
    t->setPriority(Track::Override);
    t->setIntensity(0.5);
    t->showFunctions().first()->setLocked(true);

    // Any edit, then Undo.
    m_manager->slotFunctionDropped(m_sceneB, 5000, t);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    // A snapshot of a locked track comes back locked (and still holding
    // both items: the lock goes on after they are put back).
    m_show->tracks().first()->setLocked(true);
    m_manager->pushUndoSnapshot();
    m_manager->slotUndo();
    QVERIFY(m_show->tracks().first()->isLocked());
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    m_show->tracks().first()->setLocked(false);
    m_manager->slotUndo();

    t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 1);
    QVERIFY(t->isHoldLast());
    QVERIFY(t->isSoloSafe());
    QCOMPARE(int(t->priority()), int(Track::Override));
    QCOMPARE(t->intensity(), 0.5);
    QVERIFY(t->showFunctions().first()->isLocked());
}

/* CHANGELOG 0.2.2 Fixed, "Shows timeline: Undo keeps each track's
   settings": any Undo used to reset Solo on every track. */
void ShowManager_Test::undoKeepsATracksSolo()
{
    Track *other = new Track();
    other->setName("Sound");
    QVERIFY(m_show->addTrack(other));
    other->createShowFunction(m_sceneB)->setDuration(1000);
    Track *t = m_show->tracks().first();
    t->setSolo(true);
    QVERIFY(!other->isSolo());

    m_manager->slotFunctionDropped(m_sceneB, 5000, t);
    m_manager->slotUndo();

    QCOMPARE(m_show->tracks().count(), 2);
    t = m_show->tracks().first();
    QCOMPARE(t->name(), QStringLiteral("Lights"));
    QCOMPARE(t->showFunctions().count(), 1);
    QVERIFY(t->isSolo());
    QVERIFY(!m_show->tracks().last()->isSolo());
}

void ShowManager_Test::undoStartsFreshForAnotherShowOrDocument()
{
    Track *t = m_show->tracks().first();
    m_manager->slotFunctionDropped(m_sceneB, 5000, t);
    QVERIFY(m_manager->m_undoAction->isEnabled());

    Show *other = new Show(m_doc);
    other->setName("Zed");               // after "Timeline" in the combo
    m_doc->addFunction(other);
    other->addTrack(new Track());
    // As New Show does: pick its place in the combo, then refill it
    m_manager->m_selectedShowIndex = 1;
    m_manager->updateShowsCombo();
    QCOMPARE(m_manager->m_show, other);
    QVERIFY(m_manager->m_undoStack.isEmpty());
    QVERIFY(!m_manager->m_undoAction->isEnabled());

    m_manager->slotFunctionDropped(m_sceneA, 0, other->tracks().first());
    QVERIFY(m_manager->m_undoAction->isEnabled());
    m_manager->slotDocClearing();
    QVERIFY(m_manager->m_undoStack.isEmpty());
    QVERIFY(!m_manager->m_undoAction->isEnabled());
}

void ShowManager_Test::aDeletedFunctionLeavesNoItemBehind()
{
    QCOMPARE(m_manager->m_showview->m_items.count(), 1);
    QVERIFY(m_doc->deleteFunction(m_sceneA));
    QVERIFY(m_manager->m_showview->m_items.isEmpty());
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 0);

    // The next drop on that track (it pushes neighbours aside) is safe
    m_manager->slotFunctionDropped(m_sceneB, 0, m_show->tracks().first());
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
}

void ShowManager_Test::renamingATrackRenamesItsAttribute()
{
    Track *t = m_show->tracks().first();
    const QString was = QString("Lights-%1").arg(t->id());
    QVERIFY(m_show->getAttributeIndex(was) >= 0);
    const int attrs = m_show->attributes().count();

    t->setName("Front");                         // as the in-place edit does
    emit m_manager->m_showview->trackRenamed(t);
    QCOMPARE(m_show->getAttributeIndex(was), -1);
    QVERIFY(m_show->getAttributeIndex(QString("Front-%1").arg(t->id())) >= 0);

    QVERIFY(m_show->removeTrack(t->id()));       // unregisters it by name
    QCOMPARE(m_show->attributes().count(), attrs - 1);
}

void ShowManager_Test::aClickOnAChaseBlockDoesntMoveIt()
{
    Sequence *seq = new Sequence(m_doc);
    seq->setBoundSceneID(m_sceneB);
    m_doc->addFunction(seq);
    seq->addStep(ChaserStep(m_sceneB, 0, 2000, 0));
    Track *t = new Track(m_sceneB);
    t->setName("Chase");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(seq->id());
    sf->setStartTime(1000);
    sf->setDuration(2000);
    m_manager->updateMultiTrackView();

    SequenceItem *item = nullptr;
    foreach (ShowItem *i, m_manager->m_showview->m_items)
        if (SequenceItem *s = qobject_cast<SequenceItem *>(i))
            item = s;
    QVERIFY(item != nullptr);
    m_doc->resetModified();

    const QPointF body(item->boundingRect().width() / 2, 30);   // the cue, below the title strip
    QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
    press.setButton(Qt::LeftButton);
    press.setButtons(Qt::LeftButton);
    press.setPos(body);
    press.setScenePos(item->mapToScene(body));
    item->mousePressEvent(&press);
    QGraphicsSceneMouseEvent release(QEvent::GraphicsSceneMouseRelease);
    release.setButton(Qt::LeftButton);
    release.setPos(body);
    release.setScenePos(item->mapToScene(body));
    item->mouseReleaseEvent(&release);

    QCOMPARE(sf->startTime(), quint32(1000));
    QVERIFY(!m_doc->isModified());
}

void ShowManager_Test::aGeneratedCueListKeepsItsStepsOnATrack()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    st->addCue(list, -1, "Preset");
    st->addCue(list, 0, "Lights up");
    st->addCue(list, 1, "Blackout");
    const quint32 cid = st->cueList(list)->chaser;
    QVERIFY(st->isGenerated(cid));
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(cid));
    QVERIFY(ch != nullptr);
    QVERIFY(ch->stepsCount() >= 2);

    Track *t = new Track(m_sceneB);
    t->setName("Chase");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(cid);
    sf->setStartTime(1000);
    sf->setDuration(4000);
    m_manager->updateMultiTrackView();

    SequenceItem *item = nullptr;
    foreach (ShowItem *i, m_manager->m_showview->m_items)
        if (SequenceItem *s = qobject_cast<SequenceItem *>(i))
            if (s->getChaser() == ch)
                item = s;
    QVERIFY(item != nullptr);
    QVERIFY(item->stepsLocked());

    // A snapshot of every step and the modes.
    const auto snap = [ch]() {
        QString out;
        for (int i = 0; i < ch->stepsCount(); i++)
        {
            const ChaserStep s = ch->steps().at(i);
            out += QString("%1:%2:%3:%4;").arg(s.fid).arg(s.duration).arg(s.fadeIn).arg(s.fadeOut);
        }
        return out + QString::number(ch->durationMode()) + QString::number(ch->fadeInMode());
    };
    const QString before = snap();
    const int undoDepth = m_manager->m_undoStack.size();

    const auto press = [item](const QPointF &at) {
        QGraphicsSceneMouseEvent e(QEvent::GraphicsSceneMousePress);
        e.setButton(Qt::LeftButton);
        e.setButtons(Qt::LeftButton);
        e.setPos(at);
        e.setScenePos(item->mapToScene(at));
        item->mousePressEvent(&e);
        QGraphicsSceneMouseEvent r(QEvent::GraphicsSceneMouseRelease);
        r.setButton(Qt::LeftButton);
        r.setPos(at);
        r.setScenePos(item->mapToScene(at));
        item->mouseReleaseEvent(&r);
    };
    const qreal w = item->boundingRect().width();

    // The fade band, a cue body, the right-edge stretch: each is refused,
    // names the cue list, and changes nothing.
    const QList<QPointF> hits = {QPointF(w / 3, TRACK_HEIGHT * 0.8), QPointF(w / 2, 30),
                                 QPointF(w - 1, 30)};
    for (const QPointF &at : hits)
    {
        press(at);
        QVERIFY2(item->lastRefusal().contains("Act 1"), qPrintable(item->lastRefusal()));
        QVERIFY(item->lastRefusal().contains("Show Tree"));
        QCOMPARE(snap(), before);
    }
    item->setDuration(9000, false);
    item->deleteSelectedCues();
    item->scaleSelectedCues(2.0);
    QCOMPARE(snap(), before);
    QCOMPARE(m_manager->m_undoStack.size(), undoDepth);

    // Moving the clip is still the user's: the title strip is the plain
    // block-move grab, and the clip's start follows.
    press(QPointF(w / 2, 5));
    item->setPos(item->pos() + QPointF(50, 0));
    sf->setStartTime(2000);
    QCOMPARE(sf->startTime(), quint32(2000));
    QCOMPARE(snap(), before);
}

void ShowManager_Test::theItemEditorGoesWithItsFunction()
{
    EFX *efx = new EFX(m_doc);
    efx->setName("Sweep");
    QVERIFY(m_doc->addFunction(efx));

    m_manager->resize(1000, 700);
    m_manager->show();
    m_manager->showRightEditor(efx);
    QPointer<QWidget> ed = m_manager->m_currentEditor;
    QVERIFY(!ed.isNull());
    QCOMPARE(m_manager->m_editorFunctionID, efx->id());

    m_doc->deleteFunction(efx->id());
    QVERIFY(m_manager->m_currentEditor == nullptr);
    QCOMPARE(m_manager->m_editorFunctionID, Function::invalidId());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY2(ed.isNull(), "the item editor outlived its function");
    m_doc->setMode(Doc::Operate);
    m_doc->setMode(Doc::Design);

    // Another show: a function of the same id gets its editor (the id of
    // the last one was kept through the clear).
    EFX *again = new EFX(m_doc);
    QVERIFY(m_doc->addFunction(again));
    m_manager->showRightEditor(again);
    QVERIFY(m_manager->m_currentEditor != nullptr);
    m_doc->clearContents();
    QCOMPARE(m_manager->m_editorFunctionID, Function::invalidId());
    QVERIFY(m_manager->m_currentEditor == nullptr);
}


void ShowManager_Test::playInOperateClaimsAShowRunningFromDesign()
{
    Fixture *f = new Fixture(m_doc);
    f->setChannels(1);
    f->setUniverse(0);
    f->setAddress(0);
    QVERIFY(m_doc->addFixture(f));
    f->setOutputRules(Fixture::ShowOnly);
    m_doc->outputRuleKeeper()->rebuild();
    MasterTimer *timer = m_doc->masterTimer();
    m_manager->slotStartPlayback();         // Play in Design
    timer->timerTick();
    QVERIFY(m_show->isRunning());
    m_doc->setMode(Doc::Operate);
    timer->timerTick();
    QVERIFY(m_show->previewGate()->load()); // left running from Design: held
    m_manager->slotStartPlayback();         // Play in Operate
    timer->timerTick();
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->isPaused() == false);   // not a pause
    QVERIFY(m_show->previewGate()->load() == false);
    m_show->stop(FunctionParent::master());
    timer->timerTick();
    timer->timerTick();
    m_doc->setMode(Doc::Design);
}

/* Review of feat/060-xtouch-modes, finding 1: a fast jog spin while the
   Timeline played in Design restarted the show on every click (boardSeek:
   stop, wait, start, on the GUI thread), stalling the GUI and the video. The
   clicks are gathered: a 50-click spin over half a second restarts the
   running show a few times, not 50, and the playhead lands where the clicks
   add up to. A real Show on a running master timer, not a fake Timeline. */
void ShowManager_Test::aJogSpinRestartsARunningShowOncePerWindow()
{
    BoardTransport *bt = m_doc->controlMap()->transport();
    QVERIFY(bt->hasTimeline());
    // A minute of show: the spin's five seconds never run it off its end.
    Track *bed = new Track();
    bed->setName("Bed");
    m_show->addTrack(bed);
    ShowFunction *long1 = bed->createShowFunction(m_sceneB);
    long1->setStartTime(0);
    long1->setDuration(60000);
    m_manager->updateMultiTrackView();
    MasterTimer *timer = m_doc->masterTimer();
    timer->start();
    qint64 now = 1000000;
    bt->setClock([&now]() { return now; });
    std::atomic<int> starts(0);
    const QMetaObject::Connection counting =
        connect(m_show, &Function::running, this, [&starts](quint32) { ++starts; }, Qt::DirectConnection);
    const auto done = qScopeGuard([&]() {
        disconnect(counting);
        bt->setClock(std::function<qint64()>());
        m_show->stop(FunctionParent::master());
        m_show->stopAndWait();
        timer->stop();
    });
    m_manager->slotStartPlayback();
    QTRY_VERIFY(m_show->isRunning() && starts.load() == 1);
    QVERIFY(!m_show->isPaused());
    const SurfaceLayout xt = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    QVERIFY(xt.isValid());
    const quint32 from = m_manager->m_showview->getTimeFromCursor();
    QElapsedTimer spin;
    spin.start();
    /* 50 clicks in five bursts of ten (the hand's clock: 200 ms apart, x1, a
       tenth of a second each), the GUI busy between them: however late the
       clicks come, the show restarts about once a burst, never once a click,
       and lands where the 50 clicks add up to. */
    for (int burst = 0; burst < 5; ++burst)
    {
        for (int i = 0; i < 10; ++i)
        {
            now += 200;
            bt->jog(0, xt, 1);
        }
        QTest::qWait(30);
    }
    QTest::qWait(250);      // the last window's seek
    const int restarts = starts.load() - 1;
    QVERIFY2(restarts >= 1 && restarts <= 6,
             qPrintable(QStringLiteral("a 50-click spin restarted the show %1 times").arg(restarts)));
    /* Still playing. A seek stops the show and queues it again, so it reads
       stopped until the timer's next tick: on a busy host the last seek can
       have only just gone (CI, 2026-12-24). */
    QTRY_VERIFY(m_show->isRunning());
    // Five seconds on from where it was, plus what it played meanwhile.
    auto landed = [&]() {
        const qint64 to = m_manager->m_showview->getTimeFromCursor();
        return to >= qint64(from) + 5000 - 200 && to <= qint64(from) + 5000 + spin.elapsed() + 500;
    };
    /* The playhead on the screen follows the restarted show's time, which
       arrives queued (a reading of the stopped show's may come first). */
    (void)QTest::qWaitFor([&]() { return landed(); }, 3000);
    QVERIFY2(landed(), qPrintable(QStringLiteral("from %1 to %2 (%3 ms played)")
                                      .arg(from).arg(m_manager->m_showview->getTimeFromCursor()).arg(spin.elapsed())));
}

/* A song on its own track. No file: the Audio function runs, counts its
   elapsed time and pauses like a real one, with no sound card. */
Audio *ShowManager_Test::addSong(quint32 startMs, quint32 durationMs)
{
    Audio *a = new Audio(m_doc);
    a->setName("Song");
    m_doc->addFunction(a);
    Track *t = new Track();
    t->setName("Music");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(a->id());
    sf->setStartTime(startMs);
    sf->setDuration(durationMs);
    m_manager->updateMultiTrackView();
    return a;
}

void ShowManager_Test::theTimelineKeepsThePlayheadCentred()
{
    addSong(0, 600000);
    m_manager->m_showview->setConfiguredLength(600000);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    MultiTrackView *v = m_manager->m_showview;
    QScrollBar *h = v->horizontalScrollBar();

    for (const QSize &sz : sizes)
    {
        m_manager->resize(sz);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        QCoreApplication::processEvents();
        v->horizontalScrollBar()->setValue(0);
        v->resumeFollow();
        QVERIFY(h->maximum() > 0);
        const int centre = TRACK_WIDTH + (v->viewport()->width() - TRACK_WIDTH) / 2;
        auto screenX = [&]() { return int(v->getPositionFromTime(v->m_cursor->getTime())) - h->value(); };

        // From the left: the playhead moves, the view does not.
        v->moveCursor(500);
        QCOMPARE(h->value(), 0);
        QVERIFY(screenX() < centre);

        // Past the middle: it stays there while the timeline scrolls, on
        // every frame (50 Hz: 20 ms steps), no jump of a page.
        int last = -1;
        for (quint32 t = 0; t <= 200000; t += 20)
        {
            v->moveCursor(t);
            if (screenX() >= centre)
            {
                if (last >= 0)
                    QVERIFY2(qAbs(screenX() - centre) <= 1, qPrintable(QString::number(screenX())));
                last = screenX();
            }
            else
                QCOMPARE(h->value(), 0);
        }
        QVERIFY(last >= 0);
        QVERIFY(h->value() > 0);
        if (!dir.isEmpty())
        {
            QCoreApplication::processEvents();
            QVERIFY(m_manager->grab().save(QDir(dir).filePath(
                QString("timeline-follow-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }

        // A hand scroll stops it: the view stays where it was put.
        h->triggerAction(QAbstractSlider::SliderPageStepSub);
        QVERIFY(!v->isFollowing());
        const int held = h->value();
        v->moveCursor(210000);
        QCOMPARE(h->value(), held);

        // A locate brings it back, and the play after it.
        v->resumeFollow();
        QVERIFY(v->isFollowing());
        v->moveCursor(300000);
        QVERIFY(qAbs(screenX() - centre) <= 1);
        h->triggerAction(QAbstractSlider::SliderSingleStepAdd);
        QVERIFY(!v->isFollowing());
        v->setPlayheadTarget(310000);           // a play (the animator was idle)
        QVERIFY(v->isFollowing());
        v->stopPlayhead();
        m_manager->hide();
    }
}

void ShowManager_Test::aHandScrollWorksWhilePlayingAndTheKeysZoom()
{
    addSong(0, 600000);
    m_manager->m_showview->setConfiguredLength(600000);
    m_manager->resize(1440, 900);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    QScrollBar *h = v->horizontalScrollBar();
    QWidget *vp = v->viewport();

    // Playing past the middle, then a wheel scroll back: the view moves
    // and stays (it used to snap back to the playhead on the next tick).
    v->setPlayheadTarget(200000);
    for (quint32 t = 0; t < 200000; t += 20)
        v->moveCursor(t);
    const int playing = h->value();
    QVERIFY(playing > 0);
    QWheelEvent back(QPointF(400, 300), QPointF(400, 300), QPoint(0, 0), QPoint(120, 0),
                     Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(vp, &back);
    QVERIFY(h->value() != playing);
    const int scrolled = h->value();
    for (quint32 t = 200000; t < 202000; t += 20)
        v->moveCursor(t);
    QCOMPARE(h->value(), scrolled);
    v->stopPlayhead();

    // The keys: in, then out, about the playhead.
    v->resumeFollow();
    v->moveCursor(20000);
    const int scale = v->m_timeSlider->value();
    const quint32 t0 = v->m_cursor->getTime();
    const int x0 = int(v->m_cursor->x()) - h->value();
    QAction *in = nullptr, *out = nullptr;
    for (QAction *a : m_manager->actions())
    {
        if (a->shortcut() == QKeySequence("CTRL+RIGHT")) in = a;
        if (a->shortcut() == QKeySequence("CTRL+LEFT")) out = a;
    }
    QVERIFY(in != nullptr && out != nullptr);
    auto timeAt = [&](int vx) { return int(v->getTimeFromPosition(v->mapToScene(QPoint(vx, 100)).x())); };
    const int under0 = timeAt(x0);
    in->trigger();
    QCOMPARE(v->m_timeSlider->value(), scale - 1);
    QCOMPARE(v->m_cursor->getTime(), t0);
    QVERIFY2(qAbs(timeAt(x0) - under0) < 200, "the time under the playhead stays put");
    // Out, twice: about wherever the playhead is by then.
    const int x1 = int(v->m_cursor->x()) - h->value();
    const int under1 = timeAt(x1);
    out->trigger();
    out->trigger();
    QCOMPARE(v->m_timeSlider->value(), scale + 1);
    QVERIFY2(qAbs(timeAt(int(v->m_cursor->x()) - h->value()) - under1) < 400, "...and zooming out");

    // ⌥-scroll about the pointer: the time under it stays under it.
    v->horizontalScrollBar()->setValue(h->maximum() / 2);
    const int px = 700;
    const quint32 under = v->getTimeFromPosition(v->mapToScene(QPoint(px, 100)).x());
    const int before = v->m_timeSlider->value();
    QWheelEvent zoom(QPointF(px, 100), QPointF(px, 100), QPoint(0, 0), QPoint(0, 120),
                     Qt::NoButton, Qt::AltModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(vp, &zoom);
    QCOMPARE(v->m_timeSlider->value(), before - 1);
    const quint32 now = v->getTimeFromPosition(v->mapToScene(QPoint(px, 100)).x());
    QVERIFY2(qAbs(int(now) - int(under)) < 200, qPrintable(QString("%1 vs %2").arg(now).arg(under)));
    m_manager->hide();
}

void ShowManager_Test::ticks(int n)
{
    for (int i = 0; i < n; i++)
    {
        m_doc->masterTimer()->timerTick();
        QCoreApplication::processEvents();
    }
}

static QString chipWord(QToolButton *b)
{
    return b->text().remove(QLatin1Char('&'));
}

/* A click on the chip's own face, not its ▾ */
static void clickChip(QToolButton *b)
{
    QTest::mouseClick(b, Qt::LeftButton, Qt::NoModifier, QPoint(6, b->height() / 2));
}

void ShowManager_Test::thePlayChipStopsTheSongToo()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    QToolButton *chip = m_manager->m_playStopButton;
    QVERIFY(chip != nullptr && chip->isVisible());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
    const QImage playFace = chip->grab().toImage();

    clickChip(chip);
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));   // at once, not a tick later
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    QVERIFY(!song->isPaused());
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));
    QVERIFY(chip->grab().toImage() != playFace);          // the face changes, not only a word

    clickChip(chip);                                      // Stop
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
    ticks(5);
    QVERIFY(!m_show->isRunning());
    QVERIFY(!song->isRunning());                          // the song stopped with the playhead
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));

    // Play again: song and all.
    clickChip(chip);
    ticks(5);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());

    // The ▾ menu's Stop is the same stop.
    m_manager->m_stopAction->trigger();
    ticks(5);
    QVERIFY(!m_show->isRunning());
    QVERIFY(!song->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
    m_manager->hide();
}

void ShowManager_Test::spacePlaysAndStopsTheSong()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    view->setFocus();
    QToolButton *chip = m_manager->m_playStopButton;

    QTest::keyClick(view, Qt::Key_Space);
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));

    QTest::keyClick(view, Qt::Key_Space);
    ticks(5);
    QVERIFY(!m_show->isRunning());
    QVERIFY(!song->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));

    // The chip out of sight (folded into the bar's » on a narrow window):
    // Space still plays and stops.
    chip->hide();
    QTest::keyClick(view, Qt::Key_Space);
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    QTest::keyClick(view, Qt::Key_Space);
    ticks(5);
    QVERIFY(!song->isRunning());
    chip->show();

    // A text field keeps its Space: the BPM box and a line edit type it.
    QLineEdit *field = new QLineEdit(m_manager);
    field->show();
    field->setFocus();
    QTest::keyClicks(field, "a b");
    QCOMPARE(field->text(), QStringLiteral("a b"));
    ticks(3);
    QVERIFY(!m_show->isRunning());
    delete field;
    m_manager->hide();
}

void ShowManager_Test::thePlayChipFollowsAStopFromElsewhere()
{
    Audio *song = addSong(0, 60000);
    QToolButton *chip = m_manager->m_playStopButton;
    m_manager->slotPlayStop();
    ticks(5);
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));

    // A board, a cue, All Off: the show is stopped behind the chip's back.
    m_show->stop(FunctionParent::master());
    ticks(3);
    QVERIFY(!m_show->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
    QVERIFY(!song->isRunning());

    // Started elsewhere (a board's play): the chip says Stop.
    m_show->start(m_doc->masterTimer(), FunctionParent::master(), 0);
    ticks(3);
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));
    m_show->stop(FunctionParent::master());
    ticks(3);

    // The show ends on its own (the song is its last item): Play again.
    m_show->tracks().last()->showFunctions().first()->setDuration(400);
    m_manager->updateMultiTrackView();
    m_manager->m_showview->rewindCursor();
    m_manager->slotPlayStop();
    ticks(3);
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));
    ticks(200);                                           // 4 s: past the 3 s scene
    QVERIFY(!m_show->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
}

void ShowManager_Test::aPauseHoldsTheSongToo()
{
    Audio *song = addSong(0, 60000);
    m_manager->slotStartPlayback();
    ticks(10);
    QVERIFY(song->isRunning());
    m_manager->slotStartPlayback();                       // a board's play/pause: pause
    ticks(3);
    QVERIFY(m_show->isPaused());
    QVERIFY(song->isPaused());
    const quint32 heldAt = song->elapsed();
    ticks(10);
    QCOMPARE(song->elapsed(), heldAt);                    // the song holds with the playhead
    QCOMPARE(chipWord(m_manager->m_playStopButton), QStringLiteral("Play"));
    m_manager->slotStartPlayback();                       // resume
    ticks(5);
    QVERIFY(!song->isPaused());
    QVERIFY(song->elapsed() > heldAt);
    m_manager->slotStopPlayback();
    ticks(3);
    QVERIFY(!song->isRunning());
}

static void shiftDragOnTheRuler(ShowHeaderItem *ruler, qreal x0, qreal x1);

/* Bench X13 (build 6334): pressing the board's STOP twice sent the playhead
   back to the start. STOP only stops (a second one does nothing more); the
   board's << (REW) goes to the previous marker, or the start, so it gets
   there from anywhere in as many presses as there are markers before the
   playhead. */
void ShowManager_Test::aBoardsStopOnlyStopsAndRewGoesToTheStart()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QVERIFY(bt->hasTimeline());
    MultiTrackView *view = m_manager->m_showview;

    // Stopped, the playhead at 5 s: STOP once, STOP again: it stays.
    view->moveCursor(5000);
    const quint32 at = view->getTimeFromCursor();
    QVERIFY(at > 4900);
    bt->m_timeline.stop();
    bt->m_timeline.stop();
    QCOMPARE(view->getTimeFromCursor(), at);

    // Playing: the first STOP stops it where it is, the second does nothing more.
    m_manager->slotStartPlayback();
    ticks(20);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    bt->m_timeline.stop();
    ticks(3);
    QVERIFY(!m_show->isRunning());
    /* The playhead glides to where the show stopped on a timer of its own
       (slotAnimatePlayhead(), 60 Hz): read before it got there, it moved on
       after the second STOP by itself. */
    QTRY_VERIFY(qAbs(double(view->m_playheadTarget) - view->m_playheadDisplay) < 0.5);
    const quint32 stoppedAt = view->getTimeFromCursor();
    QVERIFY(stoppedAt + 100 >= at);
    bt->m_timeline.stop();
    ticks(3);
    QTest::qWait(60);                   // a few of its frames: it stays
    QCOMPARE(view->getTimeFromCursor(), stoppedAt);
    // The screen's Stop too (the ▾ menu, its key): To Start is the way back.
    m_manager->m_stopAction->trigger();
    m_manager->m_stopAction->trigger();
    ticks(3);
    QCOMPARE(view->getTimeFromCursor(), stoppedAt);

    // REW: marker by marker, then the start; it never needs more presses than markers before it.
    m_show->setMarker(1000, 2000, QStringLiteral("One"));
    m_show->setMarker(3000, 4000, QStringLiteral("Two"));
    view->setMarkers(m_show->markers());
    view->moveCursor(5000);
    auto now = [view]() { return int(view->getTimeFromCursor()); };
    QVERIFY(now() > 4900);
    bt->m_timeline.jumpMarker(-1);
    QVERIFY2(qAbs(now() - 3000) < 100, qPrintable(QString::number(now())));
    bt->m_timeline.jumpMarker(-1);
    QVERIFY2(qAbs(now() - 1000) < 100, qPrintable(QString::number(now())));
    bt->m_timeline.jumpMarker(-1);
    QVERIFY2(now() < 100, qPrintable(QString::number(now())));
    bt->m_timeline.jumpMarker(-1);
    QVERIFY(now() < 100);
    // FF: marker by marker, then the end of the show (no marker ahead), then nothing more (his rule, 2026-12-11).
    bt->m_timeline.jumpMarker(1);
    QVERIFY2(qAbs(now() - 1000) < 100, qPrintable(QString::number(now())));
    bt->m_timeline.jumpMarker(1);
    QVERIFY2(qAbs(now() - 3000) < 100, qPrintable(QString::number(now())));
    const int end = int(m_show->totalDuration());
    QVERIFY(end > 4000);
    bt->m_timeline.jumpMarker(1);
    QVERIFY2(qAbs(now() - end) < 100, qPrintable(QStringLiteral("%1 of %2").arg(now()).arg(end)));
    bt->m_timeline.jumpMarker(1);
    QVERIFY2(qAbs(now() - end) < 100, qPrintable(QString::number(now())));
    m_manager->hide();
}

void ShowManager_Test::goToStartFromTheButtonAndReturn()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    QToolButton *start = m_manager->findChild<QToolButton *>(QStringLiteral("transportStart"));
    QVERIFY(start != nullptr && start->isVisible());

    // Stopped: the playhead to 0.
    view->moveCursor(5000);
    QVERIFY(view->getTimeFromCursor() > 4900);           // the cursor is in pixels
    QTest::mouseClick(start, Qt::LeftButton);
    QCOMPARE(view->getTimeFromCursor(), quint32(0));
    QVERIFY(!m_show->isRunning());

    // Playing (Space): the playhead moves with the song.
    view->setFocus();
    QTest::keyClick(view, Qt::Key_Space);
    ticks(60);                                            // 1.2 s in
    QVERIFY(m_show->runningTime() >= 1000);
    QVERIFY(song->isRunning());
    QTRY_VERIFY(view->getTimeFromCursor() > 800);        // the playhead is not frozen
    // Greyed while playing: To Start is for a stopped show.
    QVERIFY(start->isVisible());
    QVERIFY(!start->isEnabled());
    QVERIFY2(start->toolTip().contains(QStringLiteral("stop it first")), qPrintable(start->toolTip()));
    QTest::mouseClick(start, Qt::LeftButton);
    ticks(3);
    QVERIFY(m_show->runningTime() >= 1000);

    // Return while playing: no jump, the song plays on.
    const quint32 before = m_show->runningTime();
    const quint32 songBefore = song->elapsed();
    QTest::keyClick(view, Qt::Key_Return);
    ticks(3);
    QVERIFY(m_show->isRunning());
    QVERIFY2(m_show->runningTime() >= before, qPrintable(QStringLiteral("%1 -> %2")
                                                        .arg(before).arg(m_show->runningTime())));
    QVERIFY(song->elapsed() >= songBefore);

    // Stopped again: Return takes the playhead to the start.
    m_manager->slotStopPlayback();
    ticks(3);
    QVERIFY(!m_show->isRunning());
    QVERIFY(start->isEnabled());
    view->moveCursor(4000);
    QVERIFY(view->getTimeFromCursor() > 3900);
    QTest::keyClick(view, Qt::Key_Return);
    QCOMPARE(view->getTimeFromCursor(), quint32(0));
    QVERIFY(!m_show->isRunning());
    m_manager->hide();
}

/* Every transport control, as found by its name on the manager. */
static QList<QWidget *> transportControls(QWidget *manager)
{
    QList<QWidget *> out;
    for (const char *n : { "transportStart", "transportPlay", "transportCycle", "transportCycleA",
                           "transportCycleB", "transportCountIn", "transportClick" })
        out << manager->findChild<QWidget *>(QString::fromLatin1(n));
    return out;
}

/* Pick the @p index-th choice in a menu button's menu, as a click would:
   the menu fills itself when it opens (aboutToShow), then the item fires. */
static void chooseInMenu(QToolButton *button, int index)
{
    QVERIFY(button != nullptr && button->menu() != nullptr);
    emit button->menu()->aboutToShow();
    const QList<QAction *> acts = button->menu()->actions();
    QVERIFY(index >= 0 && index < acts.size());
    acts.at(index)->trigger();
}

void ShowManager_Test::everyChoiceOnTheBarIsAMenuButton()
{
    /* As the Rig Overview's footer (MenuButton): each choice that was a
       combo is a button reading "Label: Current" whose menu ticks the
       current item. The combo stays as the hidden model, and the button
       follows it: its value, its greyed state and its tip. */
    addSong(0, 60000);
    m_manager->resize(1920, 1080);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    struct Choice { const char *name; QComboBox *model; QString label; };
    const QList<Choice> choices = {
        { "showsMenu", m_manager->m_showsCombo, QString() },
        { "transportCountIn", m_manager->m_countInCombo, QStringLiteral("Count-in") },
        { "transportSnap", m_manager->m_snapCombo, QStringLiteral("Snap") },
        { "transportTimeDivision", m_manager->m_timeDivisionCombo, QStringLiteral("Time division") },
    };
    for (const Choice &c : choices)
    {
        const QString n = QString::fromLatin1(c.name);
        ComboMenuButton *b = m_manager->findChild<ComboMenuButton *>(n);
        QVERIFY2(b != nullptr, c.name);
        QCOMPARE(b->combo(), c.model);
        QVERIFY2(b->isVisible() && !c.model->isVisible(), c.name);
        QCOMPARE(b->popupMode(), QToolButton::InstantPopup);
        // No combo left on the bar.
        for (QComboBox *cb : m_manager->m_toolbar->findChildren<QComboBox *>())
            QVERIFY2(!cb->isVisible(), qPrintable("a combo is still on the bar: " + cb->objectName()));
        auto expect = [&]() {
            return (c.label.isEmpty() ? c.model->currentText()
                                      : c.label + QStringLiteral(": ") + c.model->currentText())
                   + QStringLiteral(" \u25BE");
        };
        QCOMPARE(b->text(), expect());
        // The menu: the model's items, exclusive and ticked on the current one.
        emit b->menu()->aboutToShow();
        const QList<QAction *> acts = b->menu()->actions();
        QCOMPARE(acts.size(), c.model->count());
        for (int i = 0; i < acts.size(); ++i)
        {
            QCOMPARE(acts.at(i)->text(), c.model->itemText(i));
            QVERIFY(acts.at(i)->isCheckable());
            QCOMPARE(acts.at(i)->isChecked(), i == c.model->currentIndex());
        }
        // Choosing in the menu sets the model, and the button reads it.
        if (c.model->count() > 1)
        {
            const int other = c.model->currentIndex() == 0 ? 1 : 0;
            chooseInMenu(b, other);
            QCOMPARE(c.model->currentIndex(), other);
            QCOMPARE(b->text(), expect());
            emit b->menu()->aboutToShow();
            QVERIFY(b->menu()->actions().at(other)->isChecked());
        }
        // Greyed with its model, the model's tip word for word.
        c.model->setEnabled(false);
        QVERIFY(!b->isEnabled());
        c.model->setEnabled(true);
        QVERIFY(b->isEnabled());
        QCOMPARE(b->toolTip(), c.model->toolTip());
        QVERIFY2(!b->toolTip().isEmpty(), c.name);
    }
    // Snap from the menu drives the grid (activated, as a pick in the combo).
    QToolButton *snap = m_manager->m_snapButton;
    chooseInMenu(snap, m_manager->m_snapCombo->findData(int(MultiTrackView::SnapBeat)));
    QVERIFY(m_manager->m_showview->snapToGrid());
    QVERIFY(m_manager->m_snapGridAction->isChecked());
    QCOMPARE(snap->text(), QStringLiteral("Snap: Beat \u25BE"));
    // Cmd+G (the combo set with its signals blocked) still shows on the button.
    m_manager->m_snapGridAction->setChecked(false);
    m_manager->slotToggleSnapToGrid(false);
    QCOMPARE(snap->text(), QStringLiteral("Snap: Off \u25BE"));
    // Following MTC the count-in is greyed and says why, on the button.
    m_manager->setFollowTimecode(true);
    QVERIFY(!m_manager->m_countInButton->isEnabled());
    QCOMPARE(m_manager->m_countInButton->toolTip(), ShowManager::followingTimecodeWhy());
    m_manager->setFollowTimecode(false);
    QVERIFY(m_manager->m_countInButton->isEnabled());
    // The shows list follows a renamed or added show.
    m_show->setName(QStringLiteral("Zebra"));
    m_manager->updateShowsCombo();
    QCOMPARE(m_manager->m_showsButton->text(), m_manager->m_showsCombo->currentText() + QStringLiteral(" \u25BE"));
    m_manager->hide();
}

void ShowManager_Test::theChoicesFitTheBarAt1024()
{
    /* The menu buttons are narrower than the combos were: at 1024 wide the
       Shows bar holds everything with nothing in the toolbar's », the
       count-in and Snap on the transport's row, and the show's name read. */
    addSong(0, 60000);
    m_show->setName(QStringLiteral("04.02.01-Opening Number Reprise (long)"));
    m_manager->updateShowsCombo();
    m_manager->resize(1024, 640);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    for (int i = 0; i < 4; ++i)
    {
        QCoreApplication::processEvents();
        QTest::qWait(10);
    }
    QToolBar *tb = m_manager->m_toolbar;
    for (QAction *a : tb->actions())
    {
        if (a->isSeparator() || !a->isVisible())
            continue;
        QWidget *w = tb->widgetForAction(a);
        QVERIFY(w != nullptr);
        QVERIFY2(w->isVisibleTo(tb), qPrintable("folded into the »: " + a->text() + w->objectName()));
        QVERIFY2(tb->rect().contains(QRect(w->mapTo(tb, QPoint(0, 0)), w->size())),
                 qPrintable("cut off the bar: " + a->text() + w->objectName()));
    }
    for (QWidget *w : QList<QWidget *>{ m_manager->m_showsButton })
    {
        QVERIFY2(w->isVisible() && w->parentWidget() != m_manager->m_morePanel, qPrintable(w->objectName()));
        QVERIFY2(tb->rect().contains(QRect(w->mapTo(tb, QPoint(0, 0)), w->size())), qPrintable(w->objectName()));
    }
    QVERIFY(m_manager->m_showsButton->text().startsWith(QStringLiteral("04.02")));
    // Whole words: no menu button squeezed under its own width (Qt would cut
    // "Count-in: Off" to "Count-... Off"), and the clock clear of To Start.
    for (ComboMenuButton *b : m_manager->findChildren<ComboMenuButton *>())
        if (b->isVisible())
            QVERIFY2(b->width() >= b->sizeHint().width(),
                     qPrintable(QStringLiteral("%1 is %2 wide, needs %3").arg(b->objectName())
                                    .arg(b->width()).arg(b->sizeHint().width())));
    QVERIFY(!m_manager->m_timeLabel->geometry().intersects(m_manager->m_goStartButton->geometry()));
    QVERIFY(m_manager->m_timeLabel->width()
            >= m_manager->m_timeLabel->fontMetrics().horizontalAdvance(m_manager->m_timeLabel->text()));
    m_manager->hide();
}

/* The fold priority: least used first (Time division and tempo, Count-in,
   Click and Snap, A / B, Cycle, To Start); Play / Stop never fold, at any
   width the window allows -- not into the ⋯, not into the toolbar's ». */
void ShowManager_Test::playStopIsTheLastTransportControlToFold()
{
    addSong(0, 60000);
    const QList<QStringList> order = {
        { "transportTimeDivision" }, { "transportCountIn" }, { "transportClick", "transportSnap" },
        { "transportCycleA", "transportCycleB" }, { "transportCycle" }, { "transportStart" } };
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    int lastFoldedGroups = -1;
    for (const int w : { 1800, 1280, 1024, 900, 760, 640, 520, 420 })
    {
        m_manager->resize(w, 600);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        for (int i = 0; i < 6; ++i)
        {
            QCoreApplication::processEvents();
            QTest::qWait(10);
        }
        const QString tag = QStringLiteral("%1 wide").arg(w);
        QToolBar *tb = m_manager->m_toolbar;
        QWidget *play = m_manager->findChild<QWidget *>(QStringLiteral("transportPlay"));
        QVERIFY2(play != nullptr && play->isVisible() && play->width() > 0, qPrintable(tag + ": Play hidden"));
        QVERIFY2(play->parentWidget() != m_manager->m_morePanel, qPrintable(tag + ": Play in the more menu"));
        QVERIFY2(tb->rect().contains(QRect(play->mapTo(tb, QPoint(0, 0)), play->size())),
                 qPrintable(tag + ": Play cut off or in the »"));
        QVERIFY2(m_manager->m_timeLabel->isVisible(), qPrintable(tag + ": clock"));
        // The folded ones are a run from the front of the order: nothing
        // folds while something used less stays on the bar.
        int groups = 0;
        bool seenOnBar = false;
        for (const QStringList &g : order)
        {
            bool folded = false;
            for (const QString &n : g)
            {
                QWidget *c = m_manager->findChild<QWidget *>(n);
                QVERIFY2(c != nullptr, qPrintable(n));
                if (c->parentWidget() == m_manager->m_morePanel)
                    folded = true;
            }
            if (folded)
            {
                QVERIFY2(!seenOnBar, qPrintable(tag + ": " + g.first() + " folded before a less used one"));
                ++groups;
            }
            else
                seenOnBar = true;
        }
        QVERIFY2(lastFoldedGroups < 0 || groups >= lastFoldedGroups, qPrintable(tag + ": narrower folds less"));
        lastFoldedGroups = groups;
        if (w >= 1800)
            QCOMPARE(groups, 0);
        if (w <= 640)
            QVERIFY2(groups >= 1, qPrintable(tag));
        if (!dir.isEmpty())
            QVERIFY(m_manager->grab().save(QDir(dir).filePath(QStringLiteral("transport-fold-%1.png").arg(w))));
    }
    m_manager->resize(1800, 600);
    m_manager->hide();
}

void ShowManager_Test::theTransportStaysOnTheBarInEveryTimecodeMode()
{
    addSong(0, 60000);
    const QString why = ShowManager::followingTimecodeWhy();
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    enum TcMode { NotFollowing, FollowingNoCode, FollowingCodeArriving };
    for (int mode : { NotFollowing, FollowingNoCode, FollowingCodeArriving })
    {
        m_manager->setFollowTimecode(mode != NotFollowing);
        QCOMPARE(m_show->timecodeFollow(), mode != NotFollowing);
        if (mode == FollowingCodeArriving)
            m_doc->timecodeSource()->updateTimeCode(0, 3600000 + 2000, 30);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            m_manager->resize(sz);
            m_manager->show();
            QVERIFY(QTest::qWaitForWindowExposed(m_manager));
            for (int i = 0; i < 4; ++i)
                QCoreApplication::processEvents();
            if (mode == FollowingCodeArriving)
                m_doc->timecodeSource()->updateTimeCode(0, 3600000 + 2100, 30);
            const QString tag = QStringLiteral("%1x%2 mode %3").arg(sz.width()).arg(sz.height()).arg(mode);
            QToolBar *top = m_manager->m_toolbar;
            const QList<QWidget *> controls = transportControls(m_manager);
            for (QWidget *w : controls)
            {
                QVERIFY2(w != nullptr, qPrintable(tag));
                // A / B and Click may sit in the row's ⋯ menu when it is short of room.
                const bool folded = w->parentWidget() != nullptr
                    && w->parentWidget()->objectName() == QLatin1String("transportMorePanel");
                if (folded)
                {
                    QVERIFY2(w->objectName() == QLatin1String("transportCycleA")
                                 || w->objectName() == QLatin1String("transportCycleB")
                                 || w->objectName() == QLatin1String("transportClick")
                                 || w->objectName() == QLatin1String("transportCycle")
                                 || w->objectName() == QLatin1String("transportCountIn")
                                 || w->objectName() == QLatin1String("transportSnap")
                                 || w->objectName() == QLatin1String("transportStart"),
                             qPrintable(tag + " folded into the more menu: " + w->objectName()));
                    QVERIFY2(m_manager->m_moreButton->isVisible(), qPrintable(tag + " no more button"));
                }
                else
                {
                    QVERIFY2(w->isVisible(), qPrintable(tag + " hidden: " + w->objectName()));
                    QVERIFY2(w->width() > 0, qPrintable(tag + " no width: " + w->objectName()));
                    // On the clock's row, inside it, never a second row.
                    QToolBar *bar = nullptr;
                    for (QWidget *p = w->parentWidget(); p != nullptr && bar == nullptr; p = p->parentWidget())
                        bar = qobject_cast<QToolBar *>(p);
                    QVERIFY2(bar == top, qPrintable(tag + " not on the clock's row: " + w->objectName()));
                    QVERIFY2(bar->rect().contains(QRect(w->mapTo(bar, QPoint(0, 0)), w->size())),
                             qPrintable(tag + " cut or folded: " + w->objectName()));
                }
                if (mode == NotFollowing)
                {
                    if (w->objectName() != QLatin1String("transportStart") || !m_show->isRunning())
                        QVERIFY2(w->isEnabled(), qPrintable(tag + " greyed: " + w->objectName()));
                }
                else
                {
                    QVERIFY2(!w->isEnabled(), qPrintable(tag + " not greyed: " + w->objectName()));
                    QCOMPARE(w->toolTip(), why);
                }
            }
            // The clock is on the same row, in the same panel as the buttons.
            QVERIFY(m_manager->m_timeLabel->isVisible());
            QCOMPARE(m_manager->m_timeLabel->parentWidget(), m_manager->m_transportManualWidget);
            QVERIFY(!m_manager->m_bottomToolbar->isVisible());
            if (mode != NotFollowing)
            {
                // The offset setup says what it is set to, in full on a wide row.
                QToolButton *tc = m_manager->m_tcOffsetButton;
                QVERIFY(tc != nullptr && tc->isVisible());
                if (sz.width() >= 1440)
                    QVERIFY2(tc->text().startsWith(QStringLiteral("Timeline 0 = ")), qPrintable(tag + " " + tc->text()));
                QVERIFY(tc->toolTip().contains(QStringLiteral("Timeline 0 = ")));
                if (sz.width() >= 1440)
                    QCOMPARE(m_manager->m_lengthButton->text(), QStringLiteral("Length…"));
                QVERIFY(m_manager->m_followMtcButton->isChecked());
                QVERIFY(m_manager->m_followMtcButton->toolTip().startsWith(QStringLiteral("Following MTC (on)")));
            }
            else
                QVERIFY(m_manager->m_followMtcButton->toolTip().startsWith(QStringLiteral("Follow MTC is off")));
            if (!dir.isEmpty())
                QVERIFY(m_manager->grab().save(QDir(dir).filePath(
                    QStringLiteral("transport-tc%1-%2x%3.png").arg(mode).arg(sz.width()).arg(sz.height()))));
        }
        m_manager->hide();
        m_manager->m_show->stop(FunctionParent::master());
        ticks(3);
    }
    m_manager->setFollowTimecode(false);
}

/* A bar too narrow for everything: the lower-use controls fold into the
   transport's ⋯ one step at a time; Play, To Start, Cycle, the count-in
   and the clock never do, and there is never a second row. */
void ShowManager_Test::aNarrowBarFoldsIntoTheMoreMenuNeverASecondRow()
{
    addSong(0, 60000);
    int lastFolded = -1;
    for (const int w : { 1800, 1100, 950, 850, 760, 700 })
    {
        m_manager->resize(w, 600);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        for (int i = 0; i < 4; ++i)
        {
            QCoreApplication::processEvents();
            QTest::qWait(10);
        }
        const QString tag = QStringLiteral("%1 wide").arg(w);
        QVERIFY2(!m_manager->m_bottomToolbar->isVisible(), qPrintable(tag + ": a second row"));
        QToolBar *top = m_manager->m_toolbar;
        QWidget *panel = m_manager->m_morePanel;
        int folded = 0;
        for (const char *n : { "transportCycleA", "transportCycleB", "transportClick", "transportSnap" })
        {
            QWidget *c = m_manager->findChild<QWidget *>(QString::fromLatin1(n));
            QVERIFY2(c != nullptr, n);
            if (c->parentWidget() == panel)
                ++folded;
        }
        QStringList keep = { "transportPlay" };
        if (w >= 1100)
            keep << "transportStart" << "transportCycle";
        for (const QString &n : keep)
        {
            QWidget *c = m_manager->findChild<QWidget *>(n);
            QVERIFY2(c != nullptr && c->isVisible() && c->parentWidget() != panel, qPrintable(tag + " " + n));
            QVERIFY2(top->rect().contains(QRect(c->mapTo(top, QPoint(0, 0)), c->size())),
                     qPrintable(tag + " cut or folded: " + n));
        }
        QVERIFY2(m_manager->m_timeLabel->isVisible(), qPrintable(tag + " clock"));
        QCOMPARE(m_manager->m_moreButton->isVisible(), folded > 0 || m_manager->m_timeDivisionButton->parentWidget() == panel);
        // Wider never folds more than narrower.
        QVERIFY2(lastFolded < 0 || folded >= lastFolded || w >= 1100, qPrintable(tag));
        lastFolded = folded;
    }
    // Back to wide: all on the row again, the ⋯ gone.
    m_manager->resize(1800, 600);
    for (int i = 0; i < 4; ++i)
    {
        QCoreApplication::processEvents();
        QTest::qWait(10);
    }
    QVERIFY(!m_manager->m_moreButton->isVisible());
    QVERIFY(m_manager->m_snapButton->isVisible() && m_manager->m_snapButton->parentWidget() != m_manager->m_morePanel);
}

/* For the UX review: the dark theme (own clock and following MTC), Cycle on
   and off, and a playing show with To Start greyed, at 1440x900. The
   tooltips are asserted in the tests above (a shot can't show one). */
void ShowManager_Test::shootsTheTransportForReview()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    const QPalette light = QApplication::palette();
    auto shoot = [this, &dir](const QString &name) {
        m_manager->resize(1440, 900);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        for (int i = 0; i < 4; ++i)
            QCoreApplication::processEvents();
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(name + QStringLiteral("-1440x900.png"))));
        // The panel alone, close up.
        QVERIFY(m_manager->m_transportManualWidget->grab().save(
            QDir(dir).filePath(name + QStringLiteral("-panel.png"))));
    };
    addSong(0, 60000);

    // Cycle off, then on.
    shoot(QStringLiteral("review-cycle-off"));
    m_manager->m_cycleAction->setChecked(true);
    QVERIFY(m_manager->m_cycleButton->isChecked());
    shoot(QStringLiteral("review-cycle-on"));
    m_manager->m_cycleAction->setChecked(false);

    // Playing: To Start greyed, the chip says Stop.
    m_manager->slotPlayStop();
    ticks(40);
    QVERIFY(m_show->isRunning());
    QVERIFY(!m_manager->m_goStartButton->isEnabled());
    shoot(QStringLiteral("review-playing-tostart-greyed"));
    m_manager->slotStopPlayback();
    ticks(3);
    m_manager->hide();

    // Dark: a new manager drawn in a dark palette (its icons take it as made).
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(0x32, 0x32, 0x32));
    dark.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    dark.setColor(QPalette::Base, QColor(0x1e, 0x1e, 0x1e));
    dark.setColor(QPalette::AlternateBase, QColor(0x2a, 0x2a, 0x2a));
    dark.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    dark.setColor(QPalette::Button, QColor(0x3c, 0x3c, 0x3c));
    dark.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
    dark.setColor(QPalette::Mid, QColor(0x5a, 0x5a, 0x5a));
    dark.setColor(QPalette::Highlight, QColor(0x2f, 0x7d, 0xe1));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    dark.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x80, 0x80, 0x80));
    dark.setColor(QPalette::Disabled, QPalette::Text, QColor(0x80, 0x80, 0x80));
    dark.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x80, 0x80, 0x80));
    delete m_manager;
    QApplication::setPalette(dark);
    m_manager = new ShowManager(nullptr, m_doc);
    m_manager->updateShowsCombo();
    shoot(QStringLiteral("review-dark-tc0-own-clock"));
    m_manager->m_cycleAction->setChecked(true);
    shoot(QStringLiteral("review-dark-cycle-on"));
    m_manager->m_cycleAction->setChecked(false);
    m_manager->setFollowTimecode(true);
    shoot(QStringLiteral("review-dark-tc1-following-mtc"));
    m_manager->setFollowTimecode(false);
    m_manager->hide();
    delete m_manager;
    QApplication::setPalette(light);
    m_manager = new ShowManager(nullptr, m_doc);
    m_manager->updateShowsCombo();
}

void ShowManager_Test::followingMtcSpaceStartsNothingAndSaysWhy()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    m_manager->setFollowTimecode(true);
    QVERIFY(m_show->timecodeFollow());
    QVERIFY(!m_doc->timecodeSource()->isRunning());      // no timecode arriving
    QSignalSpy said(m_manager, &ShowManager::said);
    MultiTrackView *view = m_manager->m_showview;
    view->moveCursor(3000);
    view->setFocus();

    QTest::keyClick(view, Qt::Key_Space);
    ticks(20);
    QVERIFY2(!m_show->isRunning(), "Space played the show while following MTC");
    QVERIFY2(!song->isRunning(), "Space started the song while following MTC");
    QCOMPARE(m_doc->masterTimer()->runningFunctions(), 0);
    QVERIFY(said.count() >= 1);
    QCOMPARE(said.last().first().toString(), ShowManager::followingTimecodeWhy());
    QVERIFY(said.last().first().toString().contains(QStringLiteral("Turn off Follow MTC")));
    QVERIFY(m_manager->m_statusLabel->isVisible());
    QCOMPARE(m_manager->m_statusLabel->text(), ShowManager::followingTimecodeWhy());

    // Return and C: nothing, said; the playhead and the cycle stay.
    const int saidBefore = said.count();
    QTest::keyClick(view, Qt::Key_Return);
    QVERIFY(view->getTimeFromCursor() > 2900);
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(!m_manager->m_cycleAction->isChecked());
    QCOMPARE(said.count(), saidBefore + 2);

    // The chip is greyed: a click plays nothing; a board's play neither.
    QTest::mouseClick(m_manager->m_playStopButton, Qt::LeftButton, Qt::NoModifier,
                      QPoint(6, m_manager->m_playStopButton->height() / 2));
    m_manager->slotStartPlayback();
    ticks(10);
    QVERIFY(!m_show->isRunning());
    QVERIFY(!song->isRunning());

    // Follow off: Space plays again and the playhead moves with the song.
    m_manager->setFollowTimecode(false);
    view->setFocus();
    QTest::keyClick(view, Qt::Key_Space);
    ticks(50);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    QTRY_VERIFY(view->getTimeFromCursor() > 3500);
    m_manager->slotStopPlayback();
    ticks(3);
    m_manager->hide();
}

void ShowManager_Test::theCycleButtonShowsTheModeAndBoardsToggleIt()
{
    addSong(0, 60000);
    m_manager->resize(1440, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    QToolButton *cycle = m_manager->findChild<QToolButton *>(QStringLiteral("transportCycle"));
    QVERIFY(cycle != nullptr && cycle->isVisible() && cycle->isEnabled());
    QCOMPARE(cycle->toolTip(), QStringLiteral("Cycle A-B (C)"));
    QVERIFY(cycle->isCheckable());
    const QImage offFace = cycle->grab().toImage();

    // A click: on, and its face says so; again: off.
    QTest::mouseClick(cycle, Qt::LeftButton);
    QVERIFY(cycle->isChecked());
    QVERIFY(m_show->cycle());
    QVERIFY(cycle->grab().toImage() != offFace);
    QTest::mouseClick(cycle, Qt::LeftButton);
    QVERIFY(!cycle->isChecked());
    QVERIFY(!m_show->cycle());

    // C both ways (not following).
    view->setFocus();
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(cycle->isChecked());
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(!cycle->isChecked());

    // A Shift-drag A-B on the ruler turns it on; C turns it off.
    ShowHeaderItem *ruler = view->m_header;
    shiftDragOnTheRuler(ruler, view->getPositionFromTime(2000) - TRACK_WIDTH,
                        view->getPositionFromTime(4000) - TRACK_WIDTH);
    QVERIFY(cycle->isChecked());
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(!cycle->isChecked());

    // A board's CYCLE key (its Timeline mode) goes through the handler.
    BoardTransport *bt = m_doc->controlMap()->transport();
    QVERIFY(bt->hasTimeline());
    QVERIFY(!bt->timelineCycleOn());
    QVERIFY(bt->toggleTimelineCycle());
    QVERIFY(cycle->isChecked());
    QVERIFY(bt->timelineCycleOn());
    QVERIFY(bt->toggleTimelineCycle());
    QVERIFY(!cycle->isChecked());

    // The map's Cycle (Timeline) job on any key: a press toggles, the lamp follows.
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Binding b(0, 7, ControlMap::job(ControlMap::CycleTimelineTarget));
    cm->setBinding(b);
    const ControlMap::Binding *bound = cm->binding(ControlMap::job(ControlMap::CycleTimelineTarget));
    QVERIFY(bound != nullptr);
    QCOMPARE(cm->targetName(bound->target), QStringLiteral("Cycle (Timeline)"));
    QCOMPARE(cm->lamp(*bound), ControlMap::LampStandby);
    cm->handleInput(0, 7, 255);
    cm->handleInput(0, 7, 0);
    QVERIFY(cycle->isChecked());
    QCOMPARE(cm->lamp(*bound), ControlMap::LampRunning);
    // The button's click: the lamp follows it too.
    QTest::mouseClick(cycle, Qt::LeftButton);
    QVERIFY(!cycle->isChecked());
    QCOMPARE(cm->lamp(*bound), ControlMap::LampStandby);

    // Following MTC: greyed like the rest, and a board's press changes nothing.
    m_manager->setFollowTimecode(true);
    QVERIFY(!cycle->isEnabled());
    bt->toggleTimelineCycle();
    QVERIFY(!cycle->isChecked());
    m_manager->setFollowTimecode(false);
    QVERIFY(cycle->isEnabled());
    m_manager->hide();
}

static void shiftDragOnTheRuler(ShowHeaderItem *ruler, qreal x0, qreal x1)
{
    auto send = [ruler](QEvent::Type t, qreal x) {
        QGraphicsSceneMouseEvent e(t);
        e.setButton(Qt::LeftButton);
        e.setButtons(t == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
        e.setModifiers(Qt::ShiftModifier);
        e.setPos(QPointF(x, 25));
        e.setScenePos(ruler->mapToScene(QPointF(x, 25)));
        if (t == QEvent::GraphicsSceneMousePress)
            ruler->mousePressEvent(&e);
        else if (t == QEvent::GraphicsSceneMouseMove)
            ruler->mouseMoveEvent(&e);
        else
            ruler->mouseReleaseEvent(&e);
    };
    send(QEvent::GraphicsSceneMousePress, x0);
    send(QEvent::GraphicsSceneMouseMove, (x0 + x1) / 2);
    send(QEvent::GraphicsSceneMouseRelease, x1);
}

void ShowManager_Test::theMarkerKeysAndADoubleClickMoveThePlayhead()
{
    addSong(0, 60000);          // the show runs past its markers (the playhead parks at its end)
    m_show->setMarker(2000, 4000, QStringLiteral("Verse"));
    m_show->setMarker(5000, 8000, QStringLiteral("Chorus"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    view->setFocus();
    auto at = [view]() { return int(view->getTimeFromCursor()); };
    auto closeTo = [](int got, int want) { return qAbs(got - want) < 60; };
    // By name: MultiTrackView is not exported from the ui DLL (dllsignals_test).
    QSignalSpy steps(view, SIGNAL(markerStepRequested(int)));
    auto key = [view](Qt::Key k) { QTest::keyClick(view, k, Qt::AltModifier); };

    view->moveCursor(3000);
    key(Qt::Key_Right);
    QVERIFY2(steps.count() == 1, qPrintable(QStringLiteral("the view saw %1 marker keys; focus %2")
                                               .arg(steps.count())
                                               .arg(QApplication::focusWidget() != nullptr
                                                        ? QString::fromLatin1(QApplication::focusWidget()->metaObject()->className())
                                                        : QStringLiteral("none"))));
    QVERIFY2(closeTo(at(), 5000), qPrintable(QString::number(at())));
    key(Qt::Key_Right);                         // past the last: stays
    QVERIFY2(closeTo(at(), 5000), qPrintable(QString::number(at())));
    key(Qt::Key_Left);
    QVERIFY2(closeTo(at(), 2000), qPrintable(QString::number(at())));
    key(Qt::Key_Left);                          // before the first: the start
    QVERIFY2(closeTo(at(), 0), qPrintable(QString::number(at())));
    // Just after a marker, back goes to the one before it (a DAW's).
    view->moveCursor(5200);
    key(Qt::Key_Left);
    QVERIFY2(closeTo(at(), 2000), qPrintable(QString::number(at())));
    // Well past it, back goes to that marker.
    view->moveCursor(6000);
    key(Qt::Key_Left);
    QVERIFY2(closeTo(at(), 5000), qPrintable(QString::number(at())));

    // Go to Marker (its right-click menu) moves the playhead to it; a
    // double-click now renames it in place (markerDoubleClickRenamesInPlace).
    view->moveCursor(0);
    emit view->markerJumpRequested(2000);
    QVERIFY2(closeTo(at(), 2000), qPrintable(QString::number(at())));
    QVERIFY(view->m_markerEditProxy == nullptr);

    // Playing, a jump plays on from the marker.
    view->moveCursor(0);
    m_manager->slotPlayStop();
    ticks(10);
    QVERIFY(m_show->isRunning());
    key(Qt::Key_Right);
    ticks(2);
    QVERIFY(m_show->isRunning());
    QVERIFY2(m_show->runningTime() >= 2000 && m_show->runningTime() < 2300,
             qPrintable(QString::number(m_show->runningTime())));
    m_manager->slotPlayStop();
    ticks(3);
    m_manager->hide();
}

/* The marker lane point of a time, a few pixels inside its start */
static QPoint markerLanePoint(MultiTrackView *view, quint32 ms, int dx = 12)
{
    return view->mapFromScene(QPointF(view->getPositionFromTime(ms) + dx, HEADER_HEIGHT + 6));
}

/* A pointer move delivered straight to the viewport (QTest::mouseMove goes
   through QCursor::setPos, which a test platform may not report) */
static void movePointer(MultiTrackView *view, const QPoint &p, Qt::MouseButtons down = Qt::NoButton)
{
    QMouseEvent e(QEvent::MouseMove, QPointF(p), QPointF(view->viewport()->mapToGlobal(p)),
                  Qt::NoButton, down, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &e);
}

void ShowManager_Test::markerDoubleClickRenamesInPlace()
{
    addSong(0, 60000);
    m_show->setMarker(2000, 6000, QStringLiteral("Verse"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    const int undo = m_manager->m_undoStack.size();

    // A plain click on a marker is not an edit: no undo step.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerLanePoint(view, 2000, 40));
    QCOMPARE(m_manager->m_undoStack.size(), undo);

    // Double-click: a name box in place.
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerLanePoint(view, 2000, 40));
    QVERIFY(view->markerEditActive());
    QLineEdit *edit = qobject_cast<QLineEdit *>(view->m_markerEditProxy->widget());
    QVERIFY(edit != nullptr);
    QCOMPARE(edit->text(), QStringLiteral("Verse"));

    // Esc cancels: the name and the undo stack are as they were.
    edit->setText(QStringLiteral("Nope"));
    QTest::keyClick(edit, Qt::Key_Escape);
    QVERIFY(!view->markerEditActive());
    QCOMPARE(m_show->markers().value(2000).label, QStringLiteral("Verse"));
    QCOMPARE(m_manager->m_undoStack.size(), undo);

    // Enter commits: one undo step.
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerLanePoint(view, 2000, 40));
    QVERIFY(view->markerEditActive());
    edit = qobject_cast<QLineEdit *>(view->m_markerEditProxy->widget());
    edit->setText(QStringLiteral("Chorus"));
    QTest::keyClick(edit, Qt::Key_Return);
    QVERIFY(!view->markerEditActive());
    QCOMPARE(m_show->markers().value(2000).label, QStringLiteral("Chorus"));
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);
    m_manager->slotUndo();
    QCOMPARE(m_show->markers().value(2000).label, QStringLiteral("Verse"));

    // An empty name does not delete the marker (Delete Marker does that).
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerLanePoint(view, 2000, 40));
    edit = qobject_cast<QLineEdit *>(view->m_markerEditProxy->widget());
    edit->setText(QString());
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(m_show->markers().value(2000).label, QStringLiteral("Verse"));
    m_manager->hide();
}

void ShowManager_Test::markerDragSnapsAndShowsAGrabCursor()
{
    addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);          // a beat every 500 ms
    m_show->setMarker(2000, 4000, QStringLiteral("Verse"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    const quint32 len = 2000;
    // the middle of the marker's body, whatever the zoom
    const int mid = int((view->getPositionFromTime(4000) - view->getPositionFromTime(2000)) / 2);
    QVERIFY(mid > 15);

    // Hover: <-> over the body (move), the split arrow on an edge (length),
    // neither off it.
    movePointer(view, markerLanePoint(view, 2000, mid));
    QCOMPARE(view->viewport()->cursor().shape(), Qt::SizeHorCursor);
    movePointer(view, markerLanePoint(view, 2000, 3));
    QCOMPARE(view->viewport()->cursor().shape(), Qt::SplitHCursor);
    movePointer(view, markerLanePoint(view, 20000, 0));
    QVERIFY(view->viewport()->cursor().shape() != Qt::SizeHorCursor);
    QVERIFY(view->viewport()->cursor().shape() != Qt::SplitHCursor);

    // A drag lands on the snap division when Snap is on: pick a pixel that is
    // off the grid and see it come to the line.
    view->setSnapToGrid(true);
    const QPoint from = markerLanePoint(view, 2000, mid);
    const qreal grab = view->getPositionFromTime(2000) + 60 - view->getPositionFromTime(2000);
    Q_UNUSED(grab)
    // ~3.2 s of the ruler, a few pixels past a beat
    const quint32 rawTime = view->getTimeFromPosition(view->getPositionFromTime(2000) + 60 + 0.0);
    Q_UNUSED(rawTime)
    const int dxPx = int(view->getPositionFromTime(3170) - view->getPositionFromTime(2000));
    const quint32 raw = view->getTimeFromPosition(view->getPositionFromTime(2000) + dxPx);
    const quint32 snapped = view->snapToDivision(raw);
    QVERIFY2(snapped != raw, qPrintable(QString::number(raw)));
    QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, from);
    QCOMPARE(view->viewport()->cursor().shape(), Qt::SizeHorCursor);    // <-> on press, not a fist
    movePointer(view, from + QPoint(dxPx / 2, 0), Qt::LeftButton);
    movePointer(view, from + QPoint(dxPx, 0), Qt::LeftButton);
    const int undo = m_manager->m_undoStack.size();
    QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(dxPx, 0));
    QVERIFY(!m_show->markers().contains(2000));
    QVERIFY2(m_show->markers().contains(snapped), qPrintable(QString::number(snapped)));
    QCOMPARE(m_show->markers().value(snapped).end, snapped + len);
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);        // undoable
    m_manager->slotUndo();
    QVERIFY(m_show->markers().contains(2000));
    QCOMPARE(m_show->markers().value(2000).end, quint32(4000));

    // Snap off: it lands where the pointer put it (to the pixel).
    view->setSnapToGrid(false);
    QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, from);
    movePointer(view, from + QPoint(dxPx / 2, 0), Qt::LeftButton);
    movePointer(view, from + QPoint(dxPx, 0), Qt::LeftButton);
    QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(dxPx, 0));
    QVERIFY(!m_show->markers().contains(2000));
    QVERIFY(m_show->markers().contains(raw) || qAbs(int(m_show->markers().firstKey()) - int(raw)) < 40);
    QVERIFY(m_show->markers().firstKey() != snapped);
    m_manager->hide();
}

static QStringList popupTexts(const std::function<void()> &open)
{
    QStringList texts;
    QTimer::singleShot(150, [&texts]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
            return;
        for (QAction *a : m->actions())
            if (a->isSeparator() == false)
                texts << a->text();
        m->close();
    });
    open();
    return texts;
}

void ShowManager_Test::theMarkerLaneMenuOffersOnlyWhatApplies()
{
    addSong(0, 60000);
    m_show->setMarker(2000, 6000, QStringLiteral("Verse"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    auto menuAt = [view](const QPointF &scene) {
        const QPoint vp = view->mapFromScene(scene);
        QContextMenuEvent ev(QContextMenuEvent::Mouse, vp, view->viewport()->mapToGlobal(vp));
        return popupTexts([&]() { view->contextMenuEvent(&ev); });
    };
    const qreal x = view->getPositionFromTime(2000) + 20;
    const qreal xEmpty = view->getPositionFromTime(30000);

    // Over a marker, in the lane: its own actions.
    QStringList onMarker = menuAt(QPointF(x, HEADER_HEIGHT + 6));
    QVERIFY2(onMarker.contains(QStringLiteral("Rename Marker…")), qPrintable(onMarker.join('|')));
    QVERIFY(onMarker.contains(QStringLiteral("Add Marker Here…")));
    // Empty space in the lane: only what is lane-wide.
    QStringList empty = menuAt(QPointF(xEmpty, HEADER_HEIGHT + 6));
    QCOMPARE(empty, QStringList() << QStringLiteral("Add Marker Here…"));
    // The ruler above a marker is not the marker.
    QStringList ruler = menuAt(QPointF(x, HEADER_HEIGHT - 8));
    QCOMPARE(ruler, QStringList() << QStringLiteral("Add Marker Here…"));
    m_manager->hide();
}

void ShowManager_Test::aDragOnTheCycleStripSetsTheLoopAndItsEdgesMove()
{
    addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);          // a beat every 500 ms
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    ShowHeaderItem *hdr = view->m_header;
    view->setSnapToGrid(true);
    QSignalSpy dragged(view, SIGNAL(cycleRangeDragged(quint32,quint32)));
    auto drag = [hdr](qreal x0, qreal x1, qreal y) {
        auto send = [hdr, y](QEvent::Type t, qreal x) {
            QGraphicsSceneMouseEvent e(t);
            e.setButton(Qt::LeftButton);
            e.setButtons(t == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
            e.setModifiers(Qt::NoModifier);
            e.setPos(QPointF(x, y));
            e.setScenePos(hdr->mapToScene(QPointF(x, y)));
            if (t == QEvent::GraphicsSceneMousePress)
                hdr->mousePressEvent(&e);
            else if (t == QEvent::GraphicsSceneMouseMove)
                hdr->mouseMoveEvent(&e);
            else
                hdr->mouseReleaseEvent(&e);
        };
        send(QEvent::GraphicsSceneMousePress, x0);
        send(QEvent::GraphicsSceneMouseMove, (x0 + x1) / 2);
        send(QEvent::GraphicsSceneMouseRelease, x1);
    };
    auto px = [view](quint32 ms) { return qreal(view->getPositionFromTime(ms)) - TRACK_WIDTH; };

    // No Shift: a drag along the strip sets a loop, on the beat grid.
    drag(px(2130), px(4870), 4);
    QCOMPARE(dragged.count(), 1);
    const quint32 a = dragged.last().at(0).toUInt(), b = dragged.last().at(1).toUInt();
    QCOMPARE(a, view->snapToDivision(a));
    QCOMPARE(b, view->snapToDivision(b));
    QVERIFY2(a >= 2000 && a <= 2250 && b >= 4750 && b <= 5000,
             qPrintable(QString("%1 %2").arg(a).arg(b)));
    QCOMPARE(m_manager->m_cycleStart, a);
    QCOMPARE(m_manager->m_cycleEnd, b);

    // A drag on the numbers (below the strip) is not a loop: it moves the playhead.
    drag(px(8000), px(9000), 25);
    QCOMPARE(dragged.count(), 1);

    // The loop's edge is draggable: its end moves, its start stays.
    drag(px(b), px(8000), 4);
    QCOMPARE(dragged.count(), 2);
    QCOMPARE(dragged.last().at(0).toUInt(), a);
    const quint32 b2 = dragged.last().at(1).toUInt();
    QVERIFY2(b2 >= 7750 && b2 <= 8250, qPrintable(QString::number(b2)));
    m_manager->hide();
}

void ShowManager_Test::aClickOnTheRulerSeeksAPlayingShow()
{
    addSong(0, 60000);
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    m_manager->slotPlayStop();
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->runningTime() < 2000);

    QGraphicsSceneMouseEvent e(QEvent::GraphicsSceneMousePress);
    e.setButton(Qt::LeftButton);
    e.setButtons(Qt::LeftButton);
    const qreal x = qreal(view->getPositionFromTime(20000)) - TRACK_WIDTH;
    e.setPos(QPointF(x, 25));
    e.setScenePos(view->m_header->mapToScene(QPointF(x, 25)));
    view->m_header->mousePressEvent(&e);
    ticks(3);
    QVERIFY(m_show->isRunning());                         // it plays on
    QVERIFY2(m_show->runningTime() >= 19900 && m_show->runningTime() < 20500,
             qPrintable(QString::number(m_show->runningTime())));
    m_manager->slotPlayStop();
    ticks(3);
    m_manager->hide();
}

/* Review 060a (1): in Operate, or with the show locked, a stray click on
   the ruler never jumps a running show; ⌥ and the click does, and the footer
   says so. */
void ShowManager_Test::aClickInOperateDoesNotJumpARunningShow()
{
    addSong(0, 60000);
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    m_doc->setMode(Doc::Operate);
    m_manager->slotStartPlayback();
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->runningTime() < 2000);

    auto clickAt = [view](quint32 ms, Qt::KeyboardModifiers mods) {
        QGraphicsSceneMouseEvent e(QEvent::GraphicsSceneMousePress);
        e.setButton(Qt::LeftButton);
        e.setButtons(Qt::LeftButton);
        e.setModifiers(mods);
        const qreal x = qreal(view->getPositionFromTime(ms)) - TRACK_WIDTH;
        e.setPos(QPointF(x, 25));
        e.setScenePos(view->m_header->mapToScene(QPointF(x, 25)));
        view->m_header->mousePressEvent(&e);
    };

    // A click alone: the show plays on where it was, and the footer says how.
    clickAt(20000, Qt::NoModifier);
    ticks(3);
    QVERIFY(m_show->isRunning());
    QVERIFY2(m_show->runningTime() < 5000, qPrintable(QString::number(m_show->runningTime())));
    QVERIFY2(view->getTimeFromCursor() < 5000, qPrintable(QString::number(view->getTimeFromCursor())));
    QVERIFY2(m_manager->m_statusLabel->text().contains(QStringLiteral("click to jump")),
             qPrintable(m_manager->m_statusLabel->text()));

    // ⌥ and the click: it jumps and plays on.
    clickAt(20000, Qt::AltModifier);
    ticks(3);
    QVERIFY(m_show->isRunning());
    QVERIFY2(m_show->runningTime() >= 19900 && m_show->runningTime() < 20500,
             qPrintable(QString::number(m_show->runningTime())));

    // Design with the show locked: a click alone does not jump it either.
    m_doc->setMode(Doc::Design);
    m_doc->setShowLocked(true);
    const auto unlock = qScopeGuard([this]() { m_doc->setShowLocked(false); });
    clickAt(40000, Qt::NoModifier);
    ticks(3);
    QVERIFY2(m_show->runningTime() < 25000, qPrintable(QString::number(m_show->runningTime())));
    QVERIFY2(m_manager->m_statusLabel->text().contains(QStringLiteral("locked")),
             qPrintable(m_manager->m_statusLabel->text()));
    m_manager->slotStopPlayback();
    ticks(3);
    m_manager->hide();
}

/* A paste where something is already: it said "Overlapping paste not allowed.
   Operation canceled." and nothing about what to do. */
void ShowManager_Test::aPasteWithNoRoomSaysWhatToDo()
{
    m_doc->clipboard()->copyContent(m_show->id(), m_doc->function(m_sceneA));
    Track *t = m_show->tracks().first();
    m_manager->m_currentTrack = t;
    m_manager->m_showview->moveCursor(1500);     // in the middle of A's clip
    QString said;
    QTimer::singleShot(0, this, [&said]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            said = box->text();
            box->close();
        }
    });
    m_manager->slotPaste();
    QVERIFY2(said.contains("Move the playhead"), qPrintable(said));
    QVERIFY2(said.contains("another track"), qPrintable(said));
    QCOMPARE(t->showFunctions().count(), 1);
}

/* Bench R2.10 (build 6432): with no show the timeline said "Click the
   “New Show” button (top-left)", a button that is not there: it is the Show
   button's New show. */
void ShowManager_Test::theEmptyTimelineNamesTheShowMenu()
{
    m_doc->deleteFunction(m_show->id());
    m_show = nullptr;
    m_manager->updateShowsCombo();
    const QString msg = m_manager->m_showview->m_emptyMessage;
    QVERIFY2(msg.contains(QString::fromUtf8("Choose Show \u25b8 New show (top-left)")), qPrintable(msg));
    QVERIFY(!msg.contains("New Show"));
    QCOMPARE(m_manager->m_showButton->text(), QString("Show"));
    QVERIFY(m_manager->m_showButton->menu()->actions().contains(m_manager->m_addShowAction));
}

void ShowManager_Test::aShowCannotGoOnATimelineAndSaysWhy()
{
    Show *other = new Show(m_doc);
    other->setName("full show");
    m_doc->addFunction(other);
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    const int tracks = m_show->tracks().count();
    const int undo = m_manager->m_undoStack.size();

    // Onto an existing track, and onto no track (a new one): refused, with
    // the reason in the footer, and no empty track left behind.
    m_manager->slotFunctionDropped(other->id(), 4000, m_show->tracks().first());
    QVERIFY2(m_manager->m_statusLabel->text().contains(QStringLiteral("full show")),
             qPrintable(m_manager->m_statusLabel->text()));
    QVERIFY(m_manager->m_statusLabel->isVisible() || m_manager->m_statusLabel->text().isEmpty() == false);
    m_manager->slotFunctionDropped(other->id(), 4000, nullptr);
    QCOMPARE(m_show->tracks().count(), tracks);
    QCOMPARE(m_manager->m_undoStack.size(), undo);
    m_manager->hide();
}

/* Bench R2.10 (build 6432), UNCONFIRMED there: the Functions sidebar lists
   shows (so one can be dragged), and the drop says why, word for word: of
   another show and of the show itself; no track or undo step is left. */
void ShowManager_Test::benchTheSidebarListsShowsAndADroppedShowSaysWhy()
{
    Show *other = new Show(m_doc);
    other->setName("Second show");
    m_doc->addFunction(other);
    m_show->setName("full show");
    m_manager->updateMultiTrackView();
    m_manager->m_funcTree->updateTree();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    QVERIFY2(m_manager->m_funcTree->functionItem(other) != nullptr, "the sidebar does not list a show");
    QVERIFY(m_manager->m_funcTree->functionItem(m_show) != nullptr);
    const int tracks = m_show->tracks().count();
    const int undo = m_manager->m_undoStack.size();

    m_manager->slotFunctionDropped(other->id(), 4000, m_show->tracks().first());
    QCOMPARE(m_manager->m_statusLabel->text(),
             QString::fromUtf8("\"Second show\" is a show: a timeline holds scenes, cue lists, effects, "
                               "collections, songs and videos, not another show. Add what is in it instead."));
    m_manager->slotFunctionDropped(other->id(), 4000, nullptr);
    m_manager->slotFunctionDropped(m_show->id(), 4000, nullptr);
    QCOMPARE(m_manager->m_statusLabel->text(), QString("\"full show\" can't go on its own timeline."));
    QCOMPARE(m_show->tracks().count(), tracks);
    QCOMPARE(m_manager->m_undoStack.size(), undo);
    m_manager->hide();
}

void ShowManager_Test::aDropBelowTheLastTrackMakesANewTrack()
{
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    const int tracks = m_show->tracks().count();
    const int undo = m_manager->m_undoStack.size();
    QMimeData md;
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out << m_sceneB;
    md.setData("application/x-qlcplus-functions", data);
    const QPoint vp = v->mapFromScene(QPointF(TRACK_WIDTH + 200, TRACKS_TOP + TRACK_HEIGHT * (tracks + 1) + 5));
    QDropEvent drop(QPointF(vp), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dropEvent(&drop);
    QCOMPARE(m_show->tracks().count(), tracks + 1);       // automatic, no prompt
    QCOMPARE(m_show->tracks().last()->showFunctions().count(), 1);
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);    // one undo step
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().count(), tracks);
    m_manager->hide();
}

void ShowManager_Test::markersFollowACueInTheTimeline()
{
    // The "Lights" track has scene A's clip at 1000 ms.
    m_show->setMarker(500, 900, QStringLiteral("Before A"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    ShowFunction *clip = m_show->tracks().first()->showFunctions().first();
    QCOMPARE(clip->functionID(), m_sceneA);

    // The menu's cues: one per Function on the timeline.
    const QList<QPair<quint32, QString> > cues = view->followableCues();
    QCOMPARE(cues.count(), 1);
    QCOMPARE(cues.first().first, m_sceneA);

    const int undo = m_manager->m_undoStack.size();
    emit view->markerFollowRequested(500, m_sceneA);
    QCOMPARE(m_show->markers().value(500).followFunction, m_sceneA);
    QCOMPARE(m_show->markers().value(500).followOffset, qint64(-500));
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);

    // The clip moves (a drag ends in slotShowItemMoved): the marker goes along.
    clip->setStartTime(4000);
    m_manager->slotShowItemMoved(view->getItems().first(), 4000, true);
    QVERIFY(!m_show->markers().contains(500));
    QCOMPARE(m_show->markers().value(3500).end, quint32(3900));
    QVERIFY(view->m_markers.contains(3500));

    // Unbind: it stays and no longer follows.
    emit view->markerUnfollowRequested(3500);
    QCOMPARE(m_show->markers().value(3500).followFunction, Function::invalidId());
    clip->setStartTime(6000);
    m_manager->slotShowItemMoved(view->getItems().first(), 6000, true);
    QVERIFY(m_show->markers().contains(3500));

    // Dragging a bound marker keeps it bound, from its new offset.
    emit view->markerFollowRequested(3500, m_sceneA);
    QCOMPARE(m_show->markers().value(3500).followOffset, qint64(-2500));
    emit view->markerMovedRequested(3500, 5000, 5400, QStringLiteral("Before A"), QColor());
    QCOMPARE(m_show->markers().value(5000).followFunction, m_sceneA);
    QCOMPARE(m_show->markers().value(5000).followOffset, qint64(-1000));

    // Undo brings back the binding with the marker.
    m_manager->slotUndo();
    QCOMPARE(m_show->markers().value(3500).followFunction, m_sceneA);

    // The cue is deleted: the marker stays at its last time, free.
    clip = nullptr;
    Track *t = m_show->tracks().first();
    t->removeShowFunction(t->showFunctions().first());
    m_manager->updateMultiTrackView();
    QVERIFY(m_show->markers().contains(3500));
    QCOMPARE(m_show->markers().value(3500).followFunction, Function::invalidId());
    m_manager->hide();
}

/* Review 060a (4): a clip placed or moved by any edit -- its start typed,
   a duplicate that is now the cue's first clip -- takes its followed markers
   with it in the same undo step; rebuilding the view alone never marks the
   show modified. */
void ShowManager_Test::followedMarkersMoveWithEveryClipEdit()
{
    // Scene A's clip at 1000 ms; a marker 500 ms before it follows it.
    m_show->setMarker(500, 900, QStringLiteral("Before A"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    emit view->markerFollowRequested(500, m_sceneA);
    QCOMPARE(m_show->markers().value(500).followFunction, m_sceneA);

    // The start typed (the clip's Timings): the marker moves at once.
    ShowItem *item = view->getItems().first();
    const int undo = m_manager->m_undoStack.size();
    m_manager->slotShowItemStartTimeChanged(item, 6000);
    QVERIFY2(m_show->markers().contains(5500), "the marker did not follow a typed start");
    QVERIFY(view->m_markers.contains(5500));
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);    // one step, marker in it
    m_manager->slotUndo();
    QVERIFY(m_show->markers().contains(500));
    QCOMPARE(m_show->tracks().first()->showFunctions().first()->startTime(), quint32(1000));

    // A rebuild with nothing moved leaves the show unmodified.
    m_doc->resetModified();
    m_manager->updateMultiTrackView();
    QVERIFY(!m_doc->isModified());

    // The clip later on; then the cue dropped before it is its first clip
    // now: the marker goes with it, in the drop's undo step.
    m_manager->slotShowItemStartTimeChanged(view->getItems().first(), 20000);
    QVERIFY(m_show->markers().contains(19500));
    const int undo2 = m_manager->m_undoStack.size();
    m_manager->slotFunctionDropped(m_sceneA, 4000, m_show->tracks().first());
    QVERIFY2(m_show->markers().contains(3500), "the marker did not go to the cue's new first clip");
    QVERIFY(view->m_markers.contains(3500));
    QCOMPARE(m_manager->m_undoStack.size(), undo2 + 1);
    m_manager->slotUndo();
    QVERIFY(m_show->markers().contains(19500));
    m_manager->hide();
}

void ShowManager_Test::theClickSoundsForABoardsClickAndTheSetting()
{
    addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    TransportClick *click = m_manager->m_click;
    QVERIFY(TransportClick::soundOn());                   // on by default
    QCOMPARE(TransportClick::volume(), 70);

    // CLICK lit on a board (the Click button is off): the beat sounds too.
    QVERIFY(!m_manager->m_clickAction->isChecked());
    QVERIFY(!m_manager->m_boardTransport.isNull());
    m_manager->m_boardTransport->m_click.insert(1);
    QVERIFY(m_manager->m_boardTransport->anyClickOn());
    m_manager->slotPlayStop();
    ticks(110);
    QVERIFY2(click->count() >= 4, qPrintable(QString::number(click->count())));
    QCOMPARE(click->sounded(), click->count());
    QVERIFY(click->accents() >= 1);
    m_manager->slotStopPlayback();
    ticks(3);
    m_manager->m_showview->rewindCursor();

    // Sound off (Settings): the beat is counted and flashes, makes no sound.
    TransportClick::setSoundOn(false);
    const int was = click->count();
    const int soundedWas = click->sounded();
    m_manager->slotPlayStop();
    ticks(110);
    QVERIFY(click->count() > was);
    QCOMPARE(click->sounded(), soundedWas);
    m_manager->slotStopPlayback();
    TransportClick::setSoundOn(true);
    m_manager->m_boardTransport->m_click.clear();
}

void ShowManager_Test::aStopHereMarkerStopsThePlayheadOnIt()
{
    addSong(0, 60000);
    m_show->setMarker(1000, 2000, QStringLiteral("Break"));
    m_manager->updateMultiTrackView();
    m_manager->resize(1400, 600);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *view = m_manager->m_showview;

    // Stop Here from the marker's menu: one undo step.
    const int undo = m_manager->m_undoStack.size();
    emit view->markerStopHereRequested(1000, true);
    QVERIFY(m_show->markerStopHere(1000));
    QCOMPARE(m_manager->m_undoStack.size(), undo + 1);
    QVERIFY(view->m_markers.value(1000).stopHere);

    view->moveCursor(0);
    QSignalSpy here(m_show, SIGNAL(stoppedHere(quint32)));
    m_manager->slotPlayStop();
    ticks(1);                   // it starts on the first tick
    QVERIFY(m_show->isRunning());
    int n = 1;
    while (m_show->isRunning() && n < 120)
    {
        ticks(1);
        ++n;
    }
    QVERIFY2(!m_show->isRunning(), "played through the Stop Here marker");
    QCOMPARE(here.count(), 1);
    QVERIFY2(n <= 1000 / int(MasterTimer::tick()) + 4, qPrintable(QString::number(n)));
    // The playhead on the marker exactly (its pixel within a pixel's rounding),
    // and it stays there: the eased playhead must not pull it back.
    QTest::qWait(120);
    QCOMPARE(view->m_cursor->getTime(), quint32(1000));
    QCOMPARE(view->cursorTime(), quint32(1000));
    QVERIFY2(qAbs(int(view->getTimeFromCursor()) - 1000) < 60,
             qPrintable(QString::number(view->getTimeFromCursor())));
    QCOMPARE(chipWord(m_manager->m_playStopButton), QStringLiteral("Play"));

    // Play carries on from the marker.
    m_manager->slotPlayStop();
    ticks(10);
    QVERIFY(m_show->isRunning());
    QVERIFY2(m_show->runningTime() > 1000, qPrintable(QString::number(m_show->runningTime())));
    m_manager->slotPlayStop();
    ticks(3);

    // Inside a running cycle the cycle wins: it loops over the marker.
    m_manager->m_cycleStart = 500;
    m_manager->m_cycleEnd = 1500;
    m_manager->m_cycleAction->setChecked(true);
    QVERIFY(m_show->cycle());
    view->moveCursor(500);
    m_manager->slotPlayStop();
    ticks(100);
    QVERIFY(m_show->isRunning());
    m_manager->slotPlayStop();
    ticks(3);
    m_manager->m_cycleAction->setChecked(false);

    // Undo takes Stop Here off again.
    m_manager->slotUndo();
    QVERIFY(!m_show->markerStopHere(1000));
    m_manager->hide();
}

void ShowManager_Test::allOffEndsACountIn()
{
    m_show->setTimeDivision(Show::BPM_4_4, 240);        // one bar: a second
    m_manager->m_countInCombo->setCurrentIndex(1);
    MasterTimer *timer = m_doc->masterTimer();
    timer->start();
    std::atomic<int> starts(0);
    const QMetaObject::Connection counting =
        connect(m_show, &Function::running, this, [&starts](quint32) { ++starts; }, Qt::DirectConnection);
    const auto done = qScopeGuard([&]() {
        disconnect(counting);
        m_show->stop(FunctionParent::master());
        m_show->stopAndWait();
        timer->stop();
    });

    // Left alone it rolls.
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    QTRY_VERIFY_WITH_TIMEOUT(starts.load() == 1, 5000);
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    QTRY_VERIFY_WITH_TIMEOUT(!m_show->isRunning(), 5000);

    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    QVERIFY2(!m_manager->countingIn(), "ALL OFF left the count-in counting");
    QTest::qWait(1500);
    QCOMPARE(starts.load(), 1);
}

void ShowManager_Test::fadeAndStopEndsACountIn()
{
    m_show->setTimeDivision(Show::BPM_4_4, 240);        // one bar: a second
    m_manager->m_countInCombo->setCurrentIndex(1);
    m_doc->masterTimer()->start();
    const auto done = qScopeGuard([&]() {
        m_show->stop(FunctionParent::master());
        m_show->stopAndWait();
        m_doc->masterTimer()->stop();
    });
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    FixtureRest::stopAll(m_doc, 1000);
    QVERIFY2(!m_manager->countingIn(), "Fade and stop left the count-in counting");
    QTest::qWait(1500);
    QVERIFY(!m_show->isRunning());
}

void ShowManager_Test::timecodeStartsNothingAfterAStopUntilAGo()
{
    Chaser *list = new Chaser(m_doc);
    list->setName(QStringLiteral("Main"));
    list->setDurationMode(Chaser::Common);
    list->setDuration(Function::infiniteSpeed());
    m_doc->addFunction(list);
    list->addStep(ChaserStep(m_sceneB));
    TimecodeSource *tc = m_doc->timecodeSource();
    const auto lost = [tc]() { return QTest::qWaitFor([tc]() { return !tc->isRunning(); }, 3000); };
    m_doc->setMode(Doc::Operate);
    m_manager->setFollowTimecode(true);
    QSignalSpy said(m_manager, &ShowManager::said);

    tc->updateTimeCode(0, 500, 30);             // it rolls: the timeline with it
    ticks(3);
    QVERIFY(m_show->isRunning());
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    ticks(3);
    QVERIFY(!m_show->isRunning());
    QVERIFY(lost());
    tc->updateTimeCode(0, 700, 30);             // and again, after Stop All
    ticks(3);
    QVERIFY2(!m_show->isRunning(), "timecode started the timeline after Stop All");
    QCOMPARE(said.count(), 1);
    QVERIFY(said.first().first().toString().contains(QStringLiteral("waits for a GO")));

    // A GO by hand: the timecode still rolls, so the timeline goes with it.
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = list->id();
    tc->updateTimeCode(0, 900, 30);
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
    ticks(3);
    QVERIFY(m_show->isRunning());

    // Stopped while the timecode rolls on: a GO is for the list only, and the
    // timeline goes the next time timecode starts.
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    ticks(3);
    tc->updateTimeCode(0, 1100, 30);
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
    ticks(3);
    QVERIFY(!m_show->isRunning());
    QVERIFY(lost());
    tc->updateTimeCode(0, 1300, 30);
    ticks(3);
    QVERIFY(m_show->isRunning());

    m_manager->setFollowTimecode(false);
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    ticks(3);
    m_doc->setMode(Doc::Design);
}

void ShowManager_Test::shootsTheMenusAndMarkersForReview()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_show->setMarker(2000, 6000, QStringLiteral("Verse"));
    m_show->setMarker(8000, 12000, QStringLiteral("Interval"));
    m_show->setMarkerStopHere(8000, true);
    m_manager->updateMultiTrackView();
    m_manager->m_countInCombo->setCurrentIndex(1);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_manager->resize(sz);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        for (int i = 0; i < 4; ++i)
            QCoreApplication::processEvents();
        const QString tag = QStringLiteral("%1x%2").arg(sz.width()).arg(sz.height());
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(QStringLiteral("menus-markers-%1.png").arg(tag))));
        // Each menu open, as a click shows it, with the bar above it.
        for (ComboMenuButton *b : { m_manager->m_snapButton, m_manager->m_countInButton, m_manager->m_showsButton })
        {
            if (!b->isVisible())
                continue;
            QMenu *menu = b->menu();
            emit menu->aboutToShow();
            menu->popup(b->mapToGlobal(QPoint(0, b->height())));
            QCoreApplication::processEvents();
            QPixmap bar = m_manager->grab(QRect(0, 0, sz.width(), 80));
            QPixmap list = menu->grab();
            QPixmap out(qMax(bar.width(), list.width()), bar.height() + list.height());
            out.fill(Qt::black);
            {
                QPainter p(&out);
                p.drawPixmap(0, 0, bar);
                p.drawPixmap(qMax(0, b->mapTo(m_manager, QPoint(0, 0)).x()), bar.height(), list);
            }
            QVERIFY(out.save(QDir(dir).filePath(QStringLiteral("menu-%1-%2.png").arg(b->objectName(), tag))));
            menu->hide();
        }
    }
    m_manager->hide();
}

void ShowManager_Test::theCycleLoopsTheSongBetweenAAndB()
{
    Audio *song = addSong(0, 60000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *view = m_manager->m_showview;
    QToolButton *cycle = m_manager->findChild<QToolButton *>(QStringLiteral("transportCycle"));
    QToolButton *a = m_manager->findChild<QToolButton *>(QStringLiteral("transportCycleA"));
    QToolButton *b = m_manager->findChild<QToolButton *>(QStringLiteral("transportCycleB"));
    QVERIFY(cycle && a && b && cycle->isVisible() && a->isVisible() && b->isVisible());

    // A and B from the playhead; the band shows on the ruler once it's on.
    view->moveCursor(1000);
    QTest::mouseClick(a, Qt::LeftButton);
    view->moveCursor(2000);
    QTest::mouseClick(b, Qt::LeftButton);
    // From the playhead (a pixel's worth of rounding)
    QVERIFY(qAbs(int(m_manager->m_cycleStart) - 1000) < 50);
    QVERIFY(qAbs(int(m_manager->m_cycleEnd) - 2000) < 50);
    ShowHeaderItem *ruler = view->m_header;
    QVERIFY(!ruler->m_cycleOn);
    QVERIFY(!m_show->cycle());
    QTest::mouseClick(cycle, Qt::LeftButton);
    QVERIFY(cycle->isChecked());
    QVERIFY(m_show->cycle());
    QVERIFY(ruler->m_cycleOn);
    QVERIFY(qAbs(qRound(ruler->m_cycleX0) - (int(view->getPositionFromTime(1000)) - TRACK_WIDTH)) <= 2);
    QVERIFY(qAbs(qRound(ruler->m_cycleX1) - (int(view->getPositionFromTime(2000)) - TRACK_WIDTH)) <= 2);

    // Play from A: it loops, the song running all through.
    view->moveCursor(1000);
    m_manager->slotPlayStop();
    int loops = 0;
    quint32 last = 0, highest = 0;
    for (int i = 0; i < 150; ++i)                         // 3 s of a 1 s cycle
    {
        ticks(1);
        const quint32 now = m_show->runningTime();
        if (now + 500 < last)
            loops++;
        last = now;
        highest = qMax(highest, now);
    }
    QVERIFY2(loops >= 2, qPrintable(QString::number(loops)));
    QVERIFY(highest <= m_manager->m_cycleEnd + 20);
    QVERIFY(song->isRunning());
    QVERIFY(song->elapsed() <= 2100);                     // it went back with the playhead
    QVERIFY2(qAbs(int(song->elapsed()) - int(m_show->runningTime())) < 200,   // to A, not to 0:00
             qPrintable(QStringLiteral("song at %1, show at %2").arg(song->elapsed()).arg(m_show->runningTime())));

    // C in the timeline turns it off: it plays on past B.
    view->setFocus();
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(!cycle->isChecked());
    QVERIFY(!m_show->cycle());
    QVERIFY(!ruler->m_cycleOn);
    ticks(80);
    QVERIFY(m_show->runningTime() > 2000);
    m_manager->slotStopPlayback();
    ticks(3);

    // Shift-drag on the ruler: a new cycle, and on.
    const qreal x0 = view->getPositionFromTime(4000) - TRACK_WIDTH;
    const qreal x1 = view->getPositionFromTime(6000) - TRACK_WIDTH;
    shiftDragOnTheRuler(ruler, x0, x1);
    QVERIFY(cycle->isChecked());
    QVERIFY(qAbs(int(m_manager->m_cycleStart) - 4000) < 100);
    QVERIFY(qAbs(int(m_manager->m_cycleEnd) - 6000) < 100);
    QVERIFY(m_show->cycle());

    // C while a marker's name is typed is a C in the name, not the cycle.
    m_show->setMarker(0, 3000, "Verse", QColor("#4a90d9"));
    view->setMarkers(m_show->markers());
    view->startMarkerEdit(0);
    QVERIFY(view->m_markerEditProxy != nullptr);
    view->m_markerEditProxy->setFocus();
    QVERIFY(view->scene()->focusItem() != nullptr);
    QTest::keyClick(view, Qt::Key_C);
    QVERIFY(cycle->isChecked());
    m_manager->hide();
}

void ShowManager_Test::theCountInClicksThenPlays()
{
    Audio *song = addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 240);          // a beat every 250 ms
    m_manager->updateMultiTrackView();
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    QToolButton *countIn = m_manager->findChild<QToolButton *>(QStringLiteral("transportCountIn"));
    QVERIFY(countIn != nullptr && countIn->isVisible());
    chooseInMenu(countIn, m_manager->m_countInCombo->findData(1));      // one bar
    QCOMPARE(m_manager->countInBars(), 1);
    QToolButton *chip = m_manager->m_playStopButton;
    TransportClick *click = m_manager->m_click;
    QCOMPARE(click->count(), 0);

    clickChip(chip);
    QVERIFY(m_manager->countingIn());
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));     // a press stops the count-in
    QCOMPARE(click->count(), 1);                          // the first beat at once, accented
    QCOMPARE(click->accents(), 1);
    QCOMPARE(m_manager->m_timeLabel->text(), QStringLiteral("-1.1"));
    ticks(3);
    QVERIFY(!m_show->isRunning());                        // not yet

    QTRY_VERIFY_WITH_TIMEOUT(!m_manager->countingIn(), 5000);
    QCOMPARE(click->count(), 4);                          // one bar of 4/4
    QCOMPARE(click->accents(), 1);
    ticks(5);
    QVERIFY(m_show->isRunning());
    QVERIFY(song->isRunning());
    QCOMPARE(chipWord(chip), QStringLiteral("Stop"));
    clickChip(chip);
    ticks(3);
    QVERIFY(!song->isRunning());

    // A Stop (Space) during the count-in cancels it: nothing plays.
    chooseInMenu(countIn, m_manager->m_countInCombo->findData(2));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    m_manager->m_showview->setFocus();
    QTest::keyClick(m_manager->m_showview, Qt::Key_Space);
    QVERIFY(m_manager->countingIn());
    QCOMPARE(m_manager->m_timeLabel->text(), QStringLiteral("-2.1"));
    QTest::keyClick(m_manager->m_showview, Qt::Key_Space);
    QVERIFY(!m_manager->countingIn());
    QCOMPARE(chipWord(chip), QStringLiteral("Play"));
    QTest::qWait(600);
    ticks(5);
    QVERIFY(!m_show->isRunning());
    QVERIFY(!song->isRunning());
    m_manager->hide();
}

namespace
{
/** An output with no sound card: says when its first bytes went out */
class FakeOutput : public AudioRenderer
{
public:
    explicit FakeOutput(const QElapsedTimer *clock) : m_clock(clock) {}
    bool initialize(quint32, int, AudioFormat) override { return true; }
    qint64 latency() const override { return 0; }
    void drain() override {}
    void reset() override {}
    void suspend() override {}
    void resume() override {}
    std::atomic<qint64> firstWrite { -1 };
    std::atomic<qint64> written { 0 };

protected:
    qint64 writeAudio(unsigned char *, qint64 maxSize) override
    {
        qint64 none = -1;
        firstWrite.compare_exchange_strong(none, m_clock->elapsed());
        written += maxSize;
        QThread::usleep(20000);     // about as fast as it plays
        return maxSize;
    }

private:
    const QElapsedTimer *m_clock;
};
}

void ShowManager_Test::theCountInPrimesTheSongSoItStartsAtOnce()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    QElapsedTimer clock;
    clock.start();
    QList<FakeOutput *> outputs;
    Audio::setRendererFactory([&](Audio *) -> AudioRenderer * {
        FakeOutput *o = new FakeOutput(&clock);
        outputs.append(o);
        return o;
    });
    Audio *song = new Audio(m_doc);
    m_doc->addFunction(song);
    QVERIFY(song->setSourceFileName(makeWav("primed.wav", 10)));
    Track *t = new Track();
    t->setName("Music");
    m_show->addTrack(t);
    ShowFunction *sf = t->createShowFunction(song->id());
    sf->setStartTime(0);
    sf->setDuration(10000);
    m_show->setTimeDivision(Show::BPM_4_4, 240);          // a beat every 250 ms
    m_manager->updateMultiTrackView();
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->m_countInCombo->setCurrentIndex(m_manager->m_countInCombo->findData(1));

    // Counting in: the song's output is open and read ahead, nothing played.
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    QVERIFY(song->hasPrimedOutput());
    QCOMPARE(song->outputsOpened(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(song->primedOutput() != nullptr && song->primedOutput()->isPrimed(), 2000);
    QVERIFY(song->primedOutput()->prerollBytes() > 0);
    QCOMPARE(outputs.last()->firstWrite.load(), qint64(-1));

    m_manager->slotPlayStop();
    QVERIFY(!song->hasPrimedOutput());

    // The pre-roll (beat 250 ms, a bar of 4 = 1000 ms): the song is heard
    // from a count's length before the beat the playhead lands on.
    m_manager->m_showview->moveCursor(5100);              // lands on 5250
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInFrom, quint32(5250));
    QCOMPARE(song->primedReadFrom(), quint32(4250));      // target minus the count-in
    QCOMPARE(song->primedPadMs(), quint32(0));
    m_manager->slotPlayStop();
    m_manager->m_showview->moveCursor(300);               // lands on 500: only 500 ms of song before it
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInFrom, quint32(500));
    QCOMPARE(song->primedReadFrom(), quint32(0));
    QCOMPARE(song->primedPadMs(), quint32(500));          // the rest is silence first
    m_manager->slotPlayStop();
    m_manager->m_showview->rewindCursor();
    m_manager->slotPlayStop();
    QCOMPARE(song->primedReadFrom(), quint32(0));
    QCOMPARE(song->primedPadMs(), quint32(1000));
    const int openedByCount = song->outputsOpened();
    QCOMPARE(outputs.last()->firstWrite.load(), qint64(-1));   // all silence: nothing out yet

    // The roll at the count's end (its beats on their own clock, never late
    // by more than a timer's lateness), and the primed output starts at once.
    QTRY_VERIFY_WITH_TIMEOUT(!m_manager->countingIn(), 5000);
    const qint64 rolled = m_manager->m_countInRolledAt;
    qInfo("count-in of 4 x 250 ms: rolled at %lld ms", rolled);
    QVERIFY2(rolled >= 995 && rolled <= 1150, qPrintable(QString::number(rolled)));
    qint64 started = -1;
    for (int i = 0; i < 10 && started < 0; i++)
    {
        ticks(1);
        if (song->isRunning())
            started = clock.elapsed();
    }
    QVERIFY(song->isRunning());
    QCOMPARE(song->outputsOpened(), openedByCount);       // none opened at the roll
    QVERIFY(!song->hasPrimedOutput());
    QTRY_VERIFY_WITH_TIMEOUT(outputs.last()->firstWrite.load() >= 0, 2000);
    const qint64 gap = outputs.last()->firstWrite.load() - started;
    qInfo("the song's first bytes out %lld ms after its start", gap);
    QVERIFY2(gap <= 20, qPrintable(QString::number(gap)));
    m_manager->slotPlayStop();
    ticks(3);
    QVERIFY(!song->isRunning());

    // A Stop during the count-in lets the primed output go.
    m_manager->m_showview->rewindCursor();
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    QVERIFY(song->hasPrimedOutput());
    m_manager->slotPlayStop();
    QVERIFY(!m_manager->countingIn());
    QVERIFY(!song->hasPrimedOutput());

    // No count-in: the output is opened as the song starts, as before.
    m_manager->m_countInCombo->setCurrentIndex(m_manager->m_countInCombo->findData(0));
    const int opened = song->outputsOpened();
    m_manager->slotPlayStop();
    for (int i = 0; i < 10 && !song->isRunning(); i++)
        ticks(1);
    QVERIFY(song->isRunning());
    QCOMPARE(song->outputsOpened(), opened + 1);
    m_manager->slotPlayStop();
    ticks(3);
    m_manager->hide();
    Audio::setRendererFactory(Audio::RendererFactory());
}

void ShowManager_Test::theCountInLandsOnTheNextBeat()
{
    addSong(60000, 60000);                                // a song after, so the start is the show's grid
    m_show->setTimeDivision(Show::BPM_4_4, 120);          // a beat 500 ms, a bar 2 s
    m_manager->updateMultiTrackView();
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->m_countInCombo->setCurrentIndex(m_manager->m_countInCombo->findData(1));

    m_manager->m_showview->moveCursor(2700);              // between beats 2 and 3 of bar 2 (2500, 3000)
    QCOMPARE(m_manager->nextBeatAt(2700), quint32(3000));
    QCOMPARE(m_manager->nextBeatAt(3000), quint32(3000));
    QCOMPARE(m_manager->nextBeatAt(2990), quint32(3000)); // a hair before a beat is on it
    QCOMPARE(m_manager->nextBeatAt(3001), quint32(3001)); // and a hair after (stays)
    QCOMPARE(m_manager->nextBeatAt(3100), quint32(3500));
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    QCOMPARE(m_manager->m_countInFrom, quint32(3000));    // the next beat, not the bar line (4000)
    const qreal px = m_manager->m_showview->getPositionFromTime(1000) - m_manager->m_showview->getPositionFromTime(0);
    QVERIFY(qAbs(int(m_manager->m_showview->getTimeFromCursor()) - 3000) <= int(1000.0 / px) + 1);   // a pixel
    QCOMPARE(m_manager->m_countInTotal, 4);
    m_manager->slotPlayStop();                            // cancel
    QVERIFY(!m_manager->countingIn());

    m_manager->m_showview->moveCursor(6000);              // on a beat: stays
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInFrom, quint32(6000));
    QTRY_VERIFY_WITH_TIMEOUT(!m_manager->countingIn(), 5000);
    ticks(5);
    QVERIFY(m_show->isRunning());
    m_manager->slotPlayStop();
    ticks(3);
    m_manager->hide();
}

void ShowManager_Test::theShowKeepsPlayingWhenTheTabIsLeft()
{
    Audio *song = addSong(0, 600000);
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    QWidget other;                                        // another tab
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        m_manager->show();
        m_manager->m_showview->rewindCursor();
        m_manager->slotStartPlayback();
        ticks(10);
        QVERIFY(m_show->isRunning());
        QVERIFY(song->isRunning());
        m_manager->hide();
        other.show();
        ticks(10);
        QVERIFY2(m_show->isRunning(), mode == Doc::Design ? "Design: stopped on leaving the tab"
                                                          : "Operate: stopped on leaving the tab");
        QVERIFY(song->isRunning());
        other.hide();
        m_manager->show();
        ticks(5);
        QVERIFY(m_show->isRunning());
        QVERIFY(song->isRunning());
        // where it plays, not back at 0 (the playhead glides there)
        QTRY_VERIFY_WITH_TIMEOUT(m_manager->m_showview->getTimeFromCursor() > 0, 2000);
        m_manager->slotStopPlayback();
        ticks(3);
        QVERIFY(!m_show->isRunning());
    }
    m_doc->setMode(Doc::Design);
    m_manager->hide();
}

void ShowManager_Test::aSilentLeadInIsSkippedSoBarOneIsFirst()
{
    addSong(4000, 60000);
    Track *t = m_show->tracks().last();
    ShowFunction *sf = t->showFunctions().first();
    sf->setTempo(120, 40, ShowFunction::TempoDetected);   // bar 1 40 ms into the file
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    AudioItem *au = nullptr;
    foreach (ShowItem *it, m_manager->m_showview->m_items)
        if (it->showFunction() == sf)
            au = qobject_cast<AudioItem *>(it);
    QVERIFY(au != nullptr);
    QCOMPARE(m_manager->positionText(4000), QStringLiteral("0.4"));   // before: bar 1 is after the clip's start

    emit au->silentLeadInFound(40);
    QCOMPARE(sf->sourceOffset(), quint32(40));
    QCOMPARE(sf->startTime(), quint32(4000));             // the clip where it was
    QCOMPARE(sf->duration(), quint32(59960));
    QCOMPARE(m_manager->positionText(4000), QStringLiteral("1.1"));   // bar 1 at its start
    QVERIFY(m_manager->m_statusLabel->text().contains("silence before bar 1"));

    m_manager->slotUndo();                                // one step back
    sf = m_show->tracks().last()->showFunctions().first();
    QCOMPARE(sf->sourceOffset(), quint32(0));
    QCOMPARE(sf->duration(), quint32(60000));
    QCOMPARE(sf->tempoBpm(), 120.0);                      // the tempo stays

    // Already trimmed, or on a locked track: left alone.
    au = nullptr;
    foreach (ShowItem *it, m_manager->m_showview->m_items)
        if (it->showFunction() == sf)
            au = qobject_cast<AudioItem *>(it);
    QVERIFY(au != nullptr);
    sf->setSourceOffset(500);
    m_manager->skipSilentLeadIn(au, 40);
    QCOMPARE(sf->sourceOffset(), quint32(500));
    sf->setSourceOffset(0);
    m_show->tracks().last()->setLocked(true);
    m_manager->skipSilentLeadIn(au, 40);
    QCOMPARE(sf->sourceOffset(), quint32(0));
}

void ShowManager_Test::aSongInThreeCountsInThree()
{
    QVERIFY(!m_manager->m_clickAction->isChecked());     // the click is off until asked for
    addSong(10000, 60000);
    ShowFunction *sf = m_show->tracks().last()->showFunctions().first();
    sf->setTempo(120, 0, ShowFunction::TempoManual);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    QCOMPARE(m_manager->positionText(10000 + 3 * 500), QStringLiteral("1.4"));   // the show's 4
    sf->setBeatsPerBar(3);
    m_manager->m_showview->refreshSongTempos();
    QCOMPARE(m_manager->beatsPerBarAt(10000), 3);
    QCOMPARE(m_manager->beatsPerBarAt(5000), 4);          // outside it, the show's
    QCOMPARE(m_manager->positionText(10000 + 3 * 500), QStringLiteral("2.1"));
    QCOMPARE(m_manager->positionText(10000 + 7 * 500), QStringLiteral("3.2"));
    QCOMPARE(m_manager->nextBarAt(10000 + 500), quint32(10000 + 3 * 500));

    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->m_countInCombo->setCurrentIndex(m_manager->m_countInCombo->findData(1));
    m_manager->m_showview->moveCursor(10000);
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInTotal, 3);              // one bar of 3
    m_manager->slotPlayStop();
    // 3/4: between beats 2 and 3 of a bar goes to beat 3, not the next bar
    QCOMPARE(m_manager->nextBeatAt(10000 + 800), quint32(10000 + 1000));
    QCOMPARE(m_manager->nextBeatAt(10000 + 1000), quint32(10000 + 1000));
    m_manager->m_showview->moveCursor(10000 + 800);
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInFrom, quint32(10000 + 1000));
    QCOMPARE(m_manager->m_countInTotal, 3);
    m_manager->slotPlayStop();
    m_manager->hide();
}

void ShowManager_Test::theClickTicksEveryBeat()
{
    addSong(0, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);          // a beat every 500 ms
    m_manager->updateMultiTrackView();
    QToolButton *clickButton = m_manager->findChild<QToolButton *>(QStringLiteral("transportClick"));
    QVERIFY(clickButton != nullptr);
    TransportClick *click = m_manager->m_click;

    // Off: silent.
    m_manager->slotPlayStop();
    ticks(60);
    QCOMPARE(click->count(), 0);
    m_manager->slotStopPlayback();
    ticks(3);
    m_manager->m_showview->rewindCursor();

    clickButton->click();
    QVERIFY(clickButton->isChecked());
    m_manager->slotPlayStop();
    ticks(110);                                           // 2.2 s: beats 0, 1, 2, 3, 4
    QVERIFY2(click->count() >= 4 && click->count() <= 5, qPrintable(QString::number(click->count())));
    QVERIFY(click->accents() >= 1 && click->accents() <= 2);
    m_manager->slotStopPlayback();
    ticks(3);
    const int was = click->count();
    ticks(60);
    QCOMPARE(click->count(), was);                        // stopped: no click
}

void ShowManager_Test::thePositionReadsInBarsWithATempo()
{
    m_manager->slotUpdateTime(2500);
    QCOMPARE(m_manager->m_timeLabel->text(), QStringLiteral("00:00:02.50"));
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->slotUpdateTime(2500);                      // beat 5: bar 2, beat 2
    QCOMPARE(m_manager->m_timeLabel->text(), QStringLiteral("2.2"));
    QCOMPARE(m_manager->m_timeLabel->toolTip(), QStringLiteral("00:00:02.50"));
    m_show->setTimeDivision(Show::BPM_3_4, 120);
    m_manager->slotUpdateTime(2500);                      // beat 5 of 3/4: bar 2, beat 3
    QCOMPARE(m_manager->m_timeLabel->text(), QStringLiteral("2.3"));
}

void ShowManager_Test::shootsTheTransportBar()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    addSong(0, 60000);
    m_show->setMarker(0, 8000, "Verse", QColor("#4a90d9"));
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    m_manager->m_showview->setMarkers(m_show->markers());
    m_manager->m_showview->moveCursor(2000);
    m_manager->slotSetCycleA();
    m_manager->m_showview->moveCursor(6000);
    m_manager->slotSetCycleB();
    m_manager->m_cycleAction->setChecked(true);
    m_manager->m_clickAction->setChecked(true);
    m_manager->m_countInCombo->setCurrentIndex(2);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_manager->resize(sz);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        QCoreApplication::processEvents();
        const QString tag = QString("%1x%2").arg(sz.width()).arg(sz.height());
        // Every transport control on the bar, none folded away.
        for (QWidget *w : QList<QWidget *>{ m_manager->m_goStartButton, m_manager->m_playStopButton,
                                            m_manager->m_cycleButton, m_manager->m_cycleAButton,
                                            m_manager->m_cycleBButton, m_manager->m_countInButton,
                                            m_manager->m_clickButton, m_manager->m_snapButton })
            QVERIFY2(w->isVisible() && w->width() > 0, qPrintable(tag + " " + w->objectName()));
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(QString("transport-bar-%1.png").arg(tag))));
    }
    m_manager->hide();
}

/* The audio item of the "Music" track addSong() made */
static ShowFunction *songItemOf(Show *show)
{
    foreach (Track *t, show->tracks())
        if (t->name() == QLatin1String("Music") && t->showFunctions().isEmpty() == false)
            return t->showFunctions().first();
    return nullptr;
}

static AudioItem *audioItemOf(MultiTrackView *view)
{
    foreach (ShowItem *i, view->getItems())
        if (AudioItem *a = qobject_cast<AudioItem *>(i))
            return a;
    return nullptr;
}

void ShowManager_Test::aSongCountsBarsInItsOwnTempo()
{
    addSong(10000, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);          // the show: a beat every 500 ms
    m_manager->updateMultiTrackView();
    ShowFunction *sf = songItemOf(m_show);
    QVERIFY(sf != nullptr);
    sf->setTempo(100, 370, ShowFunction::TempoDetected);  // the song: 600 ms, bar 1 at 10.37 s
    QCOMPARE(m_manager->m_showview->songTempos().count(), 1);
    AudioItem *au = audioItemOf(m_manager->m_showview);
    QVERIFY(au != nullptr);
    QCOMPARE(au->tempoText(), QStringLiteral("100 BPM"));

    QLabel *pos = m_manager->m_timeLabel;
    m_manager->slotUpdateTime(9000);                      // before the song: beat 18 of the show
    QCOMPARE(pos->text(), QStringLiteral("5.3"));
    m_manager->slotUpdateTime(10370);                     // the song's first downbeat
    QCOMPARE(pos->text(), QStringLiteral("1.1"));
    m_manager->slotUpdateTime(10370 + 5 * 600 + 10);      // its beat 5: bar 2, beat 2
    QCOMPARE(pos->text(), QStringLiteral("2.2"));
    m_manager->slotUpdateTime(10100);                     // the lead-in: the beat before bar 1
    QCOMPARE(pos->text(), QStringLiteral("0.4"));
    m_manager->slotUpdateTime(71000);                     // after it: the show's beat 142
    QCOMPARE(pos->text(), QStringLiteral("36.3"));

    // The count-in runs at the tempo where Play rolls from.
    m_manager->m_countInCombo->setCurrentIndex(m_manager->m_countInCombo->findData(1));
    m_manager->m_showview->moveCursor(20000);
    m_manager->slotPlayStop();
    QVERIFY(m_manager->countingIn());
    QCOMPARE(m_manager->m_countInTimer->interval(), 600);
    m_manager->slotPlayStop();                            // a Stop cancels it
    QVERIFY(!m_manager->countingIn());
    m_manager->m_showview->moveCursor(5000);
    m_manager->slotPlayStop();
    QCOMPARE(m_manager->m_countInTimer->interval(), 500);
    m_manager->slotPlayStop();
    QVERIFY(!m_manager->countingIn());

    // The cycle's default four bars are the song's.
    m_manager->m_cycleStart = m_manager->m_cycleEnd = 0;
    m_manager->m_showview->moveCursor(20000);
    m_manager->slotSetCycleA();
    QCOMPARE(m_manager->m_cycleEnd - m_manager->m_cycleStart, 16u * 600);

    // A song with no steady tempo counts in the show's.
    sf->setTempo(0, 0, ShowFunction::TempoNone);
    QCOMPARE(au->tempoText(), QStringLiteral("No steady tempo"));
    m_manager->slotUpdateTime(10370);
    QCOMPARE(pos->text(), QStringLiteral("6.1"));         // the show's beat 20
}

void ShowManager_Test::theRulerFollowsTheSongsTempo()
{
    addSong(6000, 30000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    ShowFunction *sf = songItemOf(m_show);
    sf->setTempo(80, 0, ShowFunction::TempoManual);       // 750 ms a beat from 6 s
    MultiTrackView *v = m_manager->m_showview;
    m_manager->resize(1600, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    QCoreApplication::processEvents();

    const double k = v->m_header->pxPerMs();
    const QImage img = v->viewport()->grab().toImage();
    const int y = v->mapFromScene(QPointF(TRACK_WIDTH, 27)).y();
    // The ruler's white marks along one row, as scene x
    QList<double> marks;
    int runStart = -1;
    for (int x = 0; x <= img.width(); x++)
    {
        const QColor c = x < img.width() ? img.pixelColor(x, y) : QColor(Qt::black);
        const bool bright = c.red() > 200 && c.green() > 200 && c.blue() > 200;
        if (bright && runStart < 0)
            runStart = x;
        else if (!bright && runStart >= 0)
        {
            // a mark, where one is drawn over one pixel or two
            marks << v->mapToScene(QPoint((runStart + x - 1) / 2, y)).x();
            runStart = -1;
        }
    }
    auto spacing = [&](double fromMs, double toMs) -> double
    {
        QList<double> in;
        for (double x : marks)
        {
            const double ms = (x - TRACK_WIDTH) / k;
            if (ms > fromMs && ms < toMs)
                in << x;
        }
        if (in.count() < 4)
            return -1;
        return (in.last() - in.first()) / (in.count() - 1);
    };
    const double show = spacing(500, 5800);
    const double inSong = spacing(6200, 20000);
    QVERIFY2(qAbs(show - 500 * k) < 1.0, qPrintable(QString("show %1 px, want %2").arg(show).arg(500 * k)));
    QVERIFY2(qAbs(inSong - 750 * k) < 1.0, qPrintable(QString("song %1 px, want %2").arg(inSong).arg(750 * k)));

    // The grid lines under it are the same lines.
    QList<qreal> lines;
    v->m_header->forEachGridLine(6000 * k, 8900 * k, [&](qreal x, bool, int) { lines << x; });
    QCOMPARE(lines.count(), 4);                           // 6, 6.75, 7.5, 8.25 s
    m_manager->hide();
}

void ShowManager_Test::theSnapMenuSnapsToTheSongsBeats()
{
    addSong(10000, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    songItemOf(m_show)->setTempo(100, 370, ShowFunction::TempoDetected);
    MultiTrackView *v = m_manager->m_showview;
    QToolButton *snapButton = m_manager->findChild<QToolButton *>(QStringLiteral("transportSnap"));
    QVERIFY(snapButton != nullptr);
    QComboBox *snap = m_manager->m_snapCombo;
    QCOMPARE(snap->currentData().toInt(), -1);            // off, as before
    QVERIFY(!v->snapToGrid());

    // Chosen in the Snap button's menu, as a click does.
    auto choose = [&](int division)
    {
        chooseInMenu(snapButton, snap->findData(division));
    };
    choose(MultiTrackView::SnapBeat);
    QVERIFY(v->snapToGrid());
    QVERIFY(m_manager->m_snapGridAction->isChecked());
    QCOMPARE(v->snapToDivision(10370 + 610), 10970u);     // the song's beat
    QCOMPARE(v->snapToDivision(5240), 5000u);             // the show's outside it
    choose(MultiTrackView::SnapBar);
    QCOMPARE(v->snapToDivision(10370 + 1000), 10370u);    // the song's bar 1
    QCOMPARE(v->snapToDivision(10370 + 1300), 12770u);    // its bar 2
    QCOMPARE(v->snapToDivision(5240), 6000u);
    choose(MultiTrackView::SnapHalf);
    QCOMPARE(v->snapToDivision(10370 + 280), 10670u);
    choose(MultiTrackView::SnapQuarter);
    QCOMPARE(v->snapToDivision(10370 + 160), 10520u);
    choose(-1);
    QVERIFY(!v->snapToGrid());
    QVERIFY(!m_manager->m_snapGridAction->isChecked());
    m_manager->m_snapGridAction->trigger();               // Cmd+G: on, at the last division
    QVERIFY(v->snapToGrid());
    QCOMPARE(snap->currentData().toInt(), int(MultiTrackView::SnapQuarter));
    choose(MultiTrackView::SnapBeat);

    // A dropped time: on the beat; Shift held leaves it.
    const double msPerPx = double(v->getTimeFromPosition(TRACK_WIDTH + 200)) / 200.0;
    const quint32 nearBeat = 10970 + quint32(3 * msPerPx);
    QCOMPARE(v->snapTimeMs(nearBeat), 10970u);
    QTest::keyPress(v, Qt::Key_Shift, Qt::ShiftModifier);
    QCOMPARE(v->snapTimeMs(nearBeat), nearBeat);
    QTest::keyRelease(v, Qt::Key_Shift, Qt::NoModifier);
    QCOMPARE(v->snapTimeMs(nearBeat), 10970u);

    // An item dragged into the song lands on its beat; Shift-dragged, where dropped.
    ShowItem *item = nullptr;
    foreach (ShowItem *i, v->getItems())
        if (i->functionID() == m_sceneA)
            item = i;
    QVERIFY(item != nullptr);
    auto drag = [&](quint32 toMs, Qt::KeyboardModifiers mods) -> quint32
    {
        item->m_pos = item->pos();
        item->setPos(v->getPositionFromTime(toMs) + 2, item->y());
        QGraphicsSceneMouseEvent ev(QEvent::GraphicsSceneMouseRelease);
        ev.setModifiers(mods);
        v->slotItemMoved(&ev, item);
        return item->showFunction()->startTime();
    };
    QCOMPARE(drag(10370 + 610 * 3, Qt::NoModifier), 10370u + 1800);
    QCOMPARE(drag(5240, Qt::NoModifier), 5000u);
    const quint32 free = drag(5240, Qt::ShiftModifier);
    QVERIFY2(free != 5000 && qAbs(qint64(free) - 5240) <= qint64(msPerPx) + 1, qPrintable(QString::number(free)));
}

void ShowManager_Test::aSongTempoIsOneUndoAndASetOneWins()
{
    addSong(0, 60000);
    MultiTrackView *v = m_manager->m_showview;
    AudioItem *au = audioItemOf(v);
    QVERIFY(au != nullptr);
    QVERIFY(au->tempoText().isEmpty());                   // never looked at
    QVERIFY(au->tempoAction() != nullptr);
    const int undos = m_manager->m_undoStack.count();

    // Song Tempo...: 96 typed.
    bool seen = false;
    QTimer poll;
    connect(&poll, &QTimer::timeout, [&]()
    {
        SongTempoDialog *d = qobject_cast<SongTempoDialog *>(QApplication::activeModalWidget());
        if (d == nullptr)
            return;
        poll.stop();
        seen = true;
        d->findChild<QDoubleSpinBox *>(QStringLiteral("tempoBpm"))->setValue(96);
        d->accept();
    });
    poll.start(20);
    au->tempoAction()->trigger();
    QVERIFY(seen);
    ShowFunction *sf = songItemOf(m_show);
    QCOMPARE(sf->tempoBpm(), 96.0);
    QCOMPARE(sf->tempoSource(), ShowFunction::TempoManual);
    au = audioItemOf(v);
    QCOMPARE(au->tempoText(), QStringLiteral("96 BPM (set)"));
    QCOMPARE(m_manager->m_undoStack.count(), undos + 1);
    QVERIFY(m_manager->m_statusLabel->text().contains(QStringLiteral("96.00 BPM")));

    // A detection that comes in later doesn't replace it ...
    TempoResult found;
    found.steady = true;
    found.bpm = 128;
    found.downbeatMs = 370;
    const QString path = au->getAudio()->getSourceFileName();
    au->m_tempoWanted = true;
    emit TempoService::instance()->detected(path, found);
    QCOMPARE(sf->tempoBpm(), 96.0);
    QCOMPARE(sf->tempoSource(), ShowFunction::TempoManual);
    QVERIFY(!au->tempoPending());
    // ... but a detected one is, and none says so on the item.
    sf->setTempo(90, 0, ShowFunction::TempoDetected);
    au->m_tempoWanted = true;
    emit TempoService::instance()->detected(path, found);
    QCOMPARE(sf->tempoBpm(), 128.0);
    QCOMPARE(sf->downbeatMs(), 370);
    found.steady = false;
    au->m_tempoWanted = true;
    emit TempoService::instance()->detected(path, found);
    QCOMPARE(sf->tempoSource(), ShowFunction::TempoNone);
    QCOMPARE(au->tempoText(), QStringLiteral("No steady tempo"));

    // Undo: the song as it was before Song Tempo...
    m_manager->slotUndo();
    sf = songItemOf(m_show);
    QVERIFY(sf != nullptr);
    QCOMPARE(sf->tempoSource(), ShowFunction::TempoUnknown);
    QCOMPARE(sf->tempoBpm(), 0.0);
}

void ShowManager_Test::theTimelineFollowsTheSongsTempoMap()
{
    addSong(10000, 60000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    ShowFunction *sf = songItemOf(m_show);
    QVERIFY(sf != nullptr);
    // 100 BPM from bar 1 at 0.37 s (show 10.37 s), 150 BPM from beat 10
    // (6.37 s into the song: show 16.37 s)
    sf->setTempo(100, 370, ShowFunction::TempoDetected);
    QVector<TempoPoint> pts;
    TempoPoint a, b;
    a.ms = 370; a.bpm = 100;
    b.ms = 6370; b.bpm = 150;
    pts << a << b;
    sf->setTempoMap(pts, 370);
    MultiTrackView *v = m_manager->m_showview;
    QCOMPARE(v->songTempos().count(), 1);
    QVERIFY(v->songTempos().first().map.varies());
    AudioItem *au = audioItemOf(v);
    QCOMPARE(au->tempoText(), QStringLiteral("100–150 BPM"));

    // The position: bars counted on through the change
    QLabel *pos = m_manager->m_timeLabel;
    m_manager->slotUpdateTime(16370 - 10);                 // beat 9 (0-based), bar 3 beat 2
    QCOMPARE(pos->text(), QStringLiteral("3.2"));
    m_manager->slotUpdateTime(16370 + 10);                 // beat 10: bar 3 beat 3
    QCOMPARE(pos->text(), QStringLiteral("3.3"));
    m_manager->slotUpdateTime(16370 + 6 * 400 + 10);       // beat 16: bar 5 beat 1
    QCOMPARE(pos->text(), QStringLiteral("5.1"));
    // The beat there, as the count-in and the cycle's four bars take it
    QCOMPARE(m_manager->beatMsAt(12000), 600.0);
    QCOMPARE(m_manager->beatMsAt(20000), 400.0);

    // The ruler's lines: 600 ms apart before the change, 400 after
    m_manager->resize(1600, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    const double k = v->m_header->pxPerMs();
    QList<qreal> lines;
    v->m_header->forEachGridLine(14000 * k, 18000 * k, [&](qreal x, bool, int) { lines << (x - 1) / k; });
    QList<qreal> want;
    for (double ms : { 14570.0, 15170.0, 15770.0, 16370.0, 16770.0, 17170.0, 17570.0, 17970.0 })
        want << ms;
    QCOMPARE(lines.count(), want.count());
    for (int i = 0; i < want.count(); i++)
        QVERIFY2(qAbs(lines[i] - want[i]) < 1.0, qPrintable(QString("%1: %2 vs %3").arg(i).arg(lines[i]).arg(want[i])));
    m_manager->hide();

    // Snap: the beat there, the bar counted through the change
    QComboBox *snap = m_manager->m_snapCombo;
    auto choose = [&](int division)
    {
        const int i = snap->findData(division);
        snap->setCurrentIndex(i);
        emit snap->activated(i);
    };
    choose(MultiTrackView::SnapBeat);
    QCOMPARE(v->snapToDivision(15770 + 250), 15770u);      // a 600 ms beat
    QCOMPARE(v->snapToDivision(16770 + 250), 17170u);      // a 400 ms one
    choose(MultiTrackView::SnapBar);
    QCOMPARE(v->snapToDivision(17500), 17170u);            // bar 4: beat 12
    choose(-1);

    // Undo puts the map back
    m_manager->pushUndoSnapshot();
    sf->setTempoMap(QVector<TempoPoint>(), 0);
    QVERIFY(!v->songTempos().first().map.varies());
    m_manager->slotUndo();
    sf = songItemOf(m_show);
    QCOMPARE(sf->tempoPoints().count(), 2);
    QCOMPARE(sf->tempoSteadyFromMs(), 370);
}

void ShowManager_Test::shootsTheSongTempo()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    addSong(4000, 50000);
    m_show->setTimeDivision(Show::BPM_4_4, 120);
    m_manager->updateMultiTrackView();
    songItemOf(m_show)->setTempo(92, 370, ShowFunction::TempoDetected);
    // A tempo map: 92 BPM, then 120 from 12.37 s into the song
    QVector<TempoPoint> map;
    TempoPoint p1, p2;
    p1.ms = 370; p1.bpm = 92;
    p2.ms = 12370; p2.bpm = 120;
    map << p1 << p2;
    songItemOf(m_show)->setTempoMap(map, 370);
    QComboBox *snap = m_manager->m_snapCombo;
    snap->setCurrentIndex(snap->findData(int(MultiTrackView::SnapBeat)));
    emit snap->activated(snap->currentIndex());
    m_manager->m_showview->moveCursor(9000);
    m_manager->slotUpdateTime(9000);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_manager->resize(sz);
        m_manager->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_manager));
        QCoreApplication::processEvents();
        const QString tag = QString("%1x%2").arg(sz.width()).arg(sz.height());
        QVERIFY2(m_manager->m_snapButton->isVisible() && m_manager->m_snapButton->width() > 0, qPrintable(tag));
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(QString("song-tempo-%1.png").arg(tag))));
    }
    m_manager->hide();

    SongTempoDialog d(QStringLiteral("/no/such/song.wav"), []() -> AudioDecoder * { return nullptr; },
                      4, 120, 4630, nullptr);
    d.setTempo(92, 370, ShowFunction::TempoDetected);
    d.setTempoMap(map, 370);
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    QVERIFY(d.grab().save(QDir(dir).filePath(QStringLiteral("song-tempo-dialog.png"))));
    d.hide();
}

/* Show only (R6-8): a Show that external timecode starts -- and the
   section's linked manual cue list its freeze starts -- is the show only
   when the operator armed the timecode link in Operate in this session.
   Saved on with the show (or switched on in Design): held. All Off
   disarms it. */
void ShowManager_Test::timecodeDrivesAShowOnlyFixtureOnlyWhenArmedInOperate()
{
    Fixture *f = new Fixture(m_doc);
    f->setChannels(1);
    f->setUniverse(0);
    f->setAddress(0);
    QVERIFY(m_doc->addFixture(f));
    f->setOutputRules(Fixture::ShowOnly);
    m_doc->outputRuleKeeper()->rebuild();
    Chaser *talk = new Chaser(m_doc);
    ChaserStep st(m_sceneB);
    st.hold = 100000;
    talk->addStep(st);
    m_doc->addFunction(talk);
    m_show->setMarker(0, 100000, QStringLiteral("Talk"));
    m_show->setMarkerCueList(0, talk->id());
    MasterTimer *timer = m_doc->masterTimer();
    auto stopAll = [this, timer, talk]() {
        m_show->stop(FunctionParent::master());
        talk->stop(FunctionParent::master());
        timer->timerTick();
        timer->timerTick();
    };

    m_show->setTimecodeFollow(true);                // saved on / set in Design
    m_doc->setMode(Doc::Operate);
    QCOMPARE(m_show->timecodeArmEpoch(), quint32(0));
    m_manager->slotTimecodeRunningChanged(true);    // timecode rolls
    timer->timerTick();
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->previewGate()->load());         // not armed: held
    m_manager->slotTimecodeRunningChanged(false);   // the freeze: its talk list
    timer->timerTick();
    QVERIFY(talk->isRunning());
    QVERIFY(talk->previewGate()->load());
    stopAll();

    m_manager->setFollowTimecode(false);            // the operator arms it, in Operate
    m_manager->setFollowTimecode(true);
    QVERIFY(m_show->timecodeArmEpoch() >= GenericFader::liveEpoch());     // a stamp of this session
    m_manager->slotTimecodeRunningChanged(true);
    timer->timerTick();
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->previewGate()->load() == false);
    m_manager->slotTimecodeRunningChanged(false);
    timer->timerTick();
    QVERIFY(talk->isRunning());
    QVERIFY(talk->previewGate()->load() == false);

    m_doc->outputRuleKeeper()->emergencyStop();     // All Off disarms it
    timer->timerTick();
    timer->timerTick();
    QVERIFY(!m_show->isRunning());
    m_manager->slotTimecodeRunningChanged(true);
    timer->timerTick();
    QVERIFY(m_show->isRunning());
    QVERIFY(m_show->previewGate()->load());
    m_manager->slotTimecodeRunningChanged(false);
    timer->timerTick();
    QVERIFY(talk->isRunning());
    QVERIFY(talk->previewGate()->load());
    stopAll();
    m_doc->setMode(Doc::Design);
}

/* Drop from the desktop onto the timeline (Branson: drag/drop for audio, and
   video). */

static QTemporaryDir *dropDir()
{
    static QTemporaryDir dir;
    return &dir;
}

QString ShowManager_Test::makeWav(const QString &name, int seconds, int clickAtMs)
{
    // @p seconds of 8 kHz mono 8-bit silence (a click @p clickAtMs in).
    const int rate = 8000;
    const quint32 bytes = quint32(rate * seconds);
    QByteArray d;
    auto le32 = [&d](quint32 v) { for (int i = 0; i < 4; i++) d.append(char((v >> (8 * i)) & 0xff)); };
    auto le16 = [&d](quint16 v) { d.append(char(v & 0xff)); d.append(char(v >> 8)); };
    d.append("RIFF"); le32(36 + bytes); d.append("WAVEfmt "); le32(16);
    le16(1); le16(1); le32(rate); le32(rate); le16(1); le16(8);
    d.append("data"); le32(bytes); d.append(QByteArray(int(bytes), char(0x80)));
    if (clickAtMs >= 0)
    {
        const int at = d.size() - int(bytes) + clickAtMs * rate / 1000;
        for (int i = 0; i < rate / 50 && at + i < d.size(); i++)        // 20 ms, full scale
            d[at + i] = char((i % 2) ? 0x08 : 0xf8);
    }
    const QString path = dropDir()->filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QString();
    f.write(d);
    return path;
}

bool ShowManager_Test::loadAudioDecoders()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 8; i++, dir.cdUp())
        if (dir.exists("plugins/Audio"))
        {
            m_doc->audioPluginCache()->load(QDir(dir.filePath("plugins/Audio")));
            break;
        }
    return m_doc->audioPluginCache()->getSupportedFormats().contains("*.wav");
}

void ShowManager_Test::dropFiles(const QStringList &files, quint32 timeMs, int row, bool drop,
                                 MultiTrackView *view)
{
    MultiTrackView *v = view ? view : m_manager->m_showview;
    QMimeData md;
    QList<QUrl> urls;
    for (const QString &f : files)
        urls << QUrl::fromLocalFile(f);
    md.setUrls(urls);
    const QPointF sp(v->getPositionFromTime(timeMs), TRACKS_TOP + row * TRACK_HEIGHT + 5);
    const QPoint vp = v->mapFromScene(sp);
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    const QPointF dragPos(vp);   // 6.12 takes QPointF (the QPoint form is deprecated)
#else
    const QPoint dragPos(vp);    // 6.8 / 6.11 have only QPoint
#endif
    QDragEnterEvent enter(dragPos, Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dragEnterEvent(&enter);
    QVERIFY(enter.isAccepted());
    QDragMoveEvent move(dragPos, Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dragMoveEvent(&move);
    if (!drop)
        return;
    QDropEvent dropEv(QPointF(vp), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dropEvent(&dropEv);
}

void ShowManager_Test::droppedAudioLandsOnTheTrack()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    // Name order, not the order given.
    const QString b = makeWav("b-second.wav");
    const QString a = makeWav("a-first.wav");
    MultiTrackView *v = m_manager->m_showview;
    quint32 want = 0;
    Track *trk = nullptr;
    QVERIFY(v->dropTarget(v->mapFromScene(QPointF(v->getPositionFromTime(20000), TRACKS_TOP + 5)),
                          &want, &trk));
    dropFiles(QStringList() << b << a, 20000, 0);

    Track *t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 3);       // the scene + two files
    QCOMPARE(m_doc->functionsByType(Function::AudioType).count(), 2);
    ShowFunction *first = nullptr, *second = nullptr;
    for (ShowFunction *sf : t->showFunctions())
    {
        Function *f = m_doc->function(sf->functionID());
        if (f->name() == "a-first.wav") first = sf;
        if (f->name() == "b-second.wav") second = sf;
    }
    QVERIFY(first && second);
    QCOMPARE(first->startTime(), want);
    QVERIFY(first->duration() > 0);
    QCOMPARE(second->startTime(), first->startTime() + first->duration());
    QVERIFY(m_manager->m_statusLabel->text().contains("Added 2"));

    // One Undo takes both back.
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
}

void ShowManager_Test::droppedAudioBelowTheTracksMakesATrack()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    dropFiles(QStringList() << makeWav("song.wav"), 5000, 3);   // row 3: no such track
    QCOMPARE(m_show->tracks().count(), 2);
    Track *t = m_show->tracks().last();
    QCOMPARE(t->showFunctions().count(), 1);
    QCOMPARE(m_doc->function(t->showFunctions().first()->functionID())->name(),
             QStringLiteral("song.wav"));
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().count(), 1);
}

void ShowManager_Test::aSongDroppedWithNoShowStartsOne()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    m_doc->deleteFunction(m_show->id());
    m_show = nullptr;
    m_manager->updateShowsCombo();
    QVERIFY(m_manager->m_show == nullptr);
    const int shows = m_doc->functionsByType(Function::ShowType).count();
    const QString song = makeWav("Everybody Scream.wav");

    // Cancelled: nothing made.
    QString asked;
    QTimer::singleShot(0, [&asked]() {
        if (QInputDialog *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget()))
        {
            asked = d->textValue();
            d->reject();
        }
    });
    dropFiles(QStringList() << song, 0, 0);
    QCOMPARE(asked, QStringLiteral("Everybody Scream"));
    QCOMPARE(m_doc->functionsByType(Function::ShowType).count(), shows);
    QCOMPARE(m_doc->functionsByType(Function::AudioType).count(), 0);
    QVERIFY(m_manager->m_show == nullptr);

    // Accepted (the name kept): the show, a track and the clip.
    QTimer::singleShot(0, []() {
        if (QInputDialog *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget()))
            d->accept();
    });
    dropFiles(QStringList() << song, 0, 0);
    QCOMPARE(m_doc->functionsByType(Function::ShowType).count(), shows + 1);
    Show *made = m_manager->m_show;
    QVERIFY(made != nullptr);
    QCOMPARE(made->name(), QStringLiteral("Everybody Scream"));
    QCOMPARE(m_manager->m_showsCombo->currentText(), QStringLiteral("Everybody Scream"));
    QCOMPARE(made->tracks().count(), 1);
    QCOMPARE(made->tracks().first()->showFunctions().count(), 1);
    QCOMPARE(m_doc->function(made->tracks().first()->showFunctions().first()->functionID())->type(),
             Function::AudioType);
    QCOMPARE(m_manager->m_showview->m_items.count(), 1);
}

void ShowManager_Test::aClipIsDeletedFromItsMenuOrWithTheDeleteKey()
{
    if (!loadAudioDecoders())
        QSKIP("no wav decoder (libsndfile) in this build");
    dropFiles(QStringList() << makeWav("clip.wav"), 20000, 0);
    Track *t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 2);
    MultiTrackView *v = m_manager->m_showview;
    auto clip = [v]() -> AudioItem * {
        for (ShowItem *it : v->m_items)
            if (AudioItem *a = qobject_cast<AudioItem *>(it))
                return a;
        return nullptr;
    };
    QVERIFY(clip() != nullptr);

    // The right-click: the song's own entries, then every item's, Delete Clip last.
    QMenu menu;
    clip()->buildContextMenu(&menu);
    QStringList names;
    for (QAction *a : menu.actions())
        names << a->objectName();
    QVERIFY(names.contains("songTempo"));
    QVERIFY(names.contains("duplicate"));
    QCOMPARE(menu.actions().last()->objectName(), QStringLiteral("deleteClip"));
    QCOMPARE(menu.actions().last()->text(), QStringLiteral("Delete Clip"));
    QVERIFY(menu.actions().last()->isEnabled());
    // A scene's menu still has Edit ▸ Delete
    for (ShowItem *it : v->m_items)
        if (qobject_cast<AudioItem *>(it) == nullptr)
        {
            QMenu other;
            it->buildContextMenu(&other);
            QCOMPARE(other.actions().last(), m_manager->m_deleteAction);
        }

    // Delete Clip takes the selected clip off; Undo puts it back.
    v->scene()->clearSelection();
    clip()->setSelected(true);
    menu.actions().last()->trigger();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
    QVERIFY(clip() == nullptr);
    QCOMPARE(m_doc->functionsByType(Function::AudioType).count(), 1);   // the song stays
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);

    // ⌫ (the Mac's delete key) on the selected clip
    m_manager->resize(1200, 500);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    v = m_manager->m_showview;
    QVERIFY(clip() != nullptr);
    v->scene()->clearSelection();
    clip()->setSelected(true);
    v->setFocus();
    QTest::keyClick(v, Qt::Key_Backspace);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    // Nothing selected: ⌫ deletes nothing
    v->scene()->clearSelection();
    QTest::keyClick(v, Qt::Key_Backspace);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    m_manager->hide();
}

static QAction *actionOnKey(QWidget *w, const QKeySequence &key)
{
    for (QAction *a : w->findChildren<QAction *>())
        if (a->shortcuts().contains(key))
            return a;
    return nullptr;
}

static QString plainName(const QAction *a)
{
    return a == nullptr ? QStringLiteral("(none)") : a->text().remove(QLatin1Char('&'));
}

/* The title of a window @p press opened (closed again), else empty. */
static QString modalTitleAfter(const std::function<void()> &press)
{
    QString title;
    bool done = false;
    int tries = 0;
    std::function<void()> poll;
    poll = [&]() {
        if (QWidget *w = QApplication::activeModalWidget())
        {
            title = w->windowTitle();
            w->close();
            done = true;
        }
        else if (++tries < 40)
            QTimer::singleShot(10, poll);
        else
            done = true;
    };
    QTimer::singleShot(0, poll);
    press();
    for (int i = 0; i < 100 && !done; ++i)
        QTest::qWait(10);
    return title;
}

void ShowManager_Test::noShowsActionAdvertisesAnotherActionsKey()
{
    // The app's edit keys (EditKeys, docs/features/shortcuts.md): an action
    // that shows one must be that key's verb.
    const QHash<QKeySequence, QString> editVerbs = {
        { QKeySequence(Qt::CTRL | Qt::Key_D), QStringLiteral("Duplicate") },
        { QKeySequence(Qt::CTRL | Qt::Key_A), QStringLiteral("Select all") },
        { QKeySequence(Qt::CTRL | Qt::Key_C), QStringLiteral("Copy") },
        { QKeySequence(Qt::CTRL | Qt::Key_V), QStringLiteral("Paste") },
        { QKeySequence(Qt::CTRL | Qt::Key_X), QStringLiteral("Cut") },
        { QKeySequence(Qt::CTRL | Qt::Key_Z), QStringLiteral("Undo") },
        { QKeySequence(Qt::CTRL | Qt::Key_F), QStringLiteral("Find") },
    };
    QVERIFY2(m_manager->m_addVideoAction->shortcut().isEmpty(),
             qPrintable(QStringLiteral("New video says %1").arg(m_manager->m_addVideoAction->shortcut().toString())));
    QVERIFY2(m_manager->m_addAudioAction->shortcut().isEmpty(),
             qPrintable(QStringLiteral("New audio says %1").arg(m_manager->m_addAudioAction->shortcut().toString())));

    QHash<QKeySequence, QString> owner;
    const QList<QAction *> actions = m_manager->findChildren<QAction *>();
    QVERIFY(actions.contains(m_manager->m_addVideoAction));
    for (QAction *a : actions)
    {
        for (const QKeySequence &seq : a->shortcuts())
        {
            if (seq.isEmpty())
                continue;
            const QString name = plainName(a);
            if (editVerbs.contains(seq))
                QVERIFY2(name.startsWith(editVerbs.value(seq), Qt::CaseInsensitive),
                         qPrintable(QStringLiteral("%1 says %2, which is %3")
                                    .arg(name, seq.toString(), editVerbs.value(seq))));
            QVERIFY2(!owner.contains(seq),
                     qPrintable(QStringLiteral("%1 and %2 both say %3")
                                .arg(owner.value(seq), name, seq.toString())));
            owner.insert(seq, name);
        }
    }
}

void ShowManager_Test::theDuplicateKeyDuplicatesOnTheFocusedTimeline()
{
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    auto videos = [this]() { return m_doc->functionsByType(Function::VideoType).count(); };
    auto clips = [this]() { return m_show->tracks().first()->showFunctions().count(); };
    auto selectTheClip = [v]() {
        v->scene()->clearSelection();
        if (v->m_items.count() == 1)
            v->m_items.first()->setSelected(true);
        return v->selectedItems().count() == 1;
    };
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(clips(), 1);

    // On the focused timeline (Ctrl is ⌘ on macOS).
    QVERIFY(selectTheClip());
    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());
    QString opened = modalTitleAfter([v]() { QTest::keyClick(v, Qt::Key_D, Qt::ControlModifier); });
    QVERIFY2(opened.isEmpty(), qPrintable(QStringLiteral("⌘D on the timeline opened \"%1\"").arg(opened)));
    QCOMPARE(clips(), 2);
    quint32 latest = 0;
    for (ShowFunction *sf : m_show->tracks().first()->showFunctions())
    {
        QCOMPARE(sf->functionID(), m_sceneA);
        latest = qMax(latest, sf->startTime());
    }
    QCOMPARE(latest, quint32(1000 + 2000));       // right after the original
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(videos(), 0);
    m_manager->slotUndo();
    QCOMPARE(clips(), 1);

    // From the Functions list beside it (a function was just dragged from
    // there): still Duplicate, not New video's file window.
    QVERIFY(selectTheClip());
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    m_manager->m_funcTree->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(m_manager->m_funcTree->hasFocus());
    opened = modalTitleAfter([this]() {
        QTest::keyClick(m_manager->m_funcTree, Qt::Key_D, Qt::ControlModifier); });
    QVERIFY2(opened.isEmpty(), qPrintable(QStringLiteral("⌘D on the Shows page opened \"%1\"").arg(opened)));
    QCOMPARE(clips(), 2);
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(videos(), 0);

    // The menu says so.
    QAction *dup = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(plainName(dup), QStringLiteral("Duplicate"));
    QVERIFY(m_manager->m_editButton->menu()->actions().contains(dup));
    m_manager->hide();
}

void ShowManager_Test::duplicateIsDisabledWithNothingSelected()
{
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    v->scene()->clearSelection();
    m_manager->m_currentTrack = nullptr;    // as after its track was deleted

    QAction *dup = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(plainName(dup), QStringLiteral("Duplicate"));
    QMenu *edit = m_manager->m_editButton->menu();
    QVERIFY(edit->actions().contains(dup));
    emit edit->aboutToShow();
    QVERIFY(!dup->isEnabled());

    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());
    const QString opened = modalTitleAfter([v]() { QTest::keyClick(v, Qt::Key_D, Qt::ControlModifier); });
    QVERIFY2(opened.isEmpty(), qPrintable(QStringLiteral("⌘D opened \"%1\"").arg(opened)));
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
    QVERIFY(m_manager->m_undoStack.isEmpty());
    QCOMPARE(m_doc->functionsByType(Function::VideoType).count(), 0);

    // A clip selected: it can act.
    QVERIFY(!v->m_items.isEmpty());
    v->m_items.first()->setSelected(true);
    emit edit->aboutToShow();
    QVERIFY(dup->isEnabled());
    m_manager->hide();
}

void ShowManager_Test::theSelectAllKeySelectsEveryClip()
{
    // Three clips on two tracks.
    m_show->tracks().first()->createShowFunction(m_sceneB)->setStartTime(5000);
    Track *other = new Track();
    other->setName("Sound");
    QVERIFY(m_show->addTrack(other));
    other->createShowFunction(m_sceneB)->setDuration(1000);
    m_manager->updateMultiTrackView();
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    QCOMPARE(v->m_items.count(), 3);
    auto selectOne = [v]() {
        v->scene()->clearSelection();
        v->m_items.first()->setSelected(true);
        return v->selectedItems().count() == 1;
    };

    // On the focused timeline (Ctrl is ⌘ on macOS).
    QVERIFY(selectOne());
    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());
    QString opened = modalTitleAfter([v]() { QTest::keyClick(v, Qt::Key_A, Qt::ControlModifier); });
    QVERIFY2(opened.isEmpty(), qPrintable(QStringLiteral("⌘A on the timeline opened \"%1\"").arg(opened)));
    QCOMPARE(v->selectedItems().count(), 3);
    QVERIFY(m_manager->m_deleteAction->isEnabled());

    // From the Functions list beside it (a function was just dragged from
    // there): the timeline's clips, all of them.
    QVERIFY(selectOne());
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    m_manager->m_funcTree->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(m_manager->m_funcTree->hasFocus());
    opened = modalTitleAfter([this]() {
        QTest::keyClick(m_manager->m_funcTree, Qt::Key_A, Qt::ControlModifier); });
    QVERIFY2(opened.isEmpty(), qPrintable(QStringLiteral("⌘A on the Shows page opened \"%1\"").arg(opened)));
    QCOMPARE(v->selectedItems().count(), 3);

    // A text field on the page keeps its own Select All.
    QVERIFY(selectOne());
    QLineEdit *field = new QLineEdit(QStringLiteral("a name"), m_manager);
    auto dropField = qScopeGuard([field]() { delete field; });
    field->show();
    field->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(field->hasFocus());
    QTest::keyClick(field, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(field->selectedText(), QStringLiteral("a name"));
    QCOMPARE(v->selectedItems().count(), 1);

    // The Edit menu says so; nothing was added or moved.
    QAction *all = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_A));
    QCOMPARE(plainName(all), QStringLiteral("Select All"));
    QVERIFY(m_manager->m_editButton->menu()->actions().contains(all));
    QCOMPARE(m_show->tracks().count(), 2);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    QVERIFY(m_manager->m_undoStack.isEmpty());
    m_manager->hide();
}

/* Answers the question @p press opens with Yes; its text, else empty. */
static QString answerYesAfter(const std::function<void()> &press)
{
    QString text;
    bool done = false;
    int tries = 0;
    std::function<void()> poll;
    poll = [&]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            text = box->text();
            if (QAbstractButton *yes = box->button(QMessageBox::Yes))
                yes->click();
            else
                box->close();
            done = true;
        }
        else if (++tries < 100)
            QTimer::singleShot(10, poll);
        else
            done = true;
    };
    QTimer::singleShot(0, poll);
    press();
    for (int i = 0; i < 100 && !done; ++i)
        QTest::qWait(10);
    return text;
}

/* Three clips on two tracks, the page shown and active. */
static void threeClipsOnTwoTracks(ShowManager *manager, Show *show, quint32 fid)
{
    show->tracks().first()->createShowFunction(fid)->setStartTime(5000);
    Track *other = new Track();
    other->setName("Sound");
    QVERIFY(show->addTrack(other));
    other->createShowFunction(fid)->setDuration(1000);
    manager->updateMultiTrackView();
    manager->resize(1200, 700);
    manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(manager));
    manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(manager));
}

void ShowManager_Test::deleteTakesEverySelectedClipInOneUndo()
{
    threeClipsOnTwoTracks(m_manager, m_show, m_sceneB);
    MultiTrackView *v = m_manager->m_showview;
    auto clips = [this]() {
        int n = 0;
        for (Track *t : m_show->tracks())
            n += t->showFunctions().count();
        return n;
    };
    QCOMPARE(clips(), 3);
    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());

    // ⌘A, then ⌫: asked once, with the count; every clip goes.
    QTest::keyClick(v, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(v->selectedItems().count(), 3);
    const QString asked = answerYesAfter([v]() { QTest::keyClick(v, Qt::Key_Backspace); });
    QVERIFY2(asked.startsWith(QStringLiteral("Delete 3 clips")), qPrintable(asked));
    QCOMPARE(clips(), 0);
    QCOMPARE(m_show->tracks().count(), 2);      // the tracks stay
    QCOMPARE(m_manager->m_undoStack.count(), 1);

    // One ⌘Z on the timeline brings all three back (the question took the
    // window's activation with it).
    m_manager->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_manager));
    v = m_manager->m_showview;
    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());
    QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(clips(), 3);
    QVERIFY(m_manager->m_undoStack.isEmpty());
    m_manager->hide();
}

void ShowManager_Test::copyWithSeveralClipsSelectedSaysItTakesOne()
{
    threeClipsOnTwoTracks(m_manager, m_show, m_sceneB);
    MultiTrackView *v = m_manager->m_showview;
    m_doc->clipboard()->resetContents();
    v->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(v->hasFocus());

    // ⌘A, ⌘C: nothing copied, and the page says why.
    QTest::keyClick(v, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(v->selectedItems().count(), 3);
    QTest::keyClick(v, Qt::Key_C, Qt::ControlModifier);
    QVERIFY(!m_doc->clipboard()->hasFunction());
    QVERIFY(m_manager->m_statusLabel->isVisibleTo(m_manager));
    QVERIFY2(m_manager->m_statusLabel->text().contains(QStringLiteral("3 clips are selected")),
             qPrintable(m_manager->m_statusLabel->text()));

    // One clip: ⌘C copies it, ready to paste.
    v->scene()->clearSelection();
    v->m_items.first()->setSelected(true);
    QTest::keyClick(v, Qt::Key_C, Qt::ControlModifier);
    QVERIFY(m_doc->clipboard()->hasFunction());
    QVERIFY(m_manager->m_pasteAction->isEnabled());
    m_manager->hide();
}

void ShowManager_Test::droppedVideoLandsOnTheTrack()
{
    const QString path = dropDir()->filePath("clip.mp4");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("not really a movie");
    f.close();
    dropFiles(QStringList() << path, 30000, 0);
    QCOMPARE(m_doc->functionsByType(Function::VideoType).count(), 1);
    Track *t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 2);
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
}

/* Scrolled sideways, the track-header column stays pinned at the left
   edge. A drop over it is on a track's name, not the timeline: refused, as
   it is unscrolled. A drop just right of it lands at the time shown there,
   on the row under the pointer, scrolled down as well. (It used to test
   the scene x, so a drop on the column landed on the hidden time behind
   it, and a drop next to it was wrong by nothing only when unscrolled.) */
void ShowManager_Test::aDropOnAScrolledTimelineLandsWhereItIsShown()
{
    for (int i = 0; i < 6; i++)
    {
        Track *t = new Track();
        t->setName(QString("T%1").arg(i));
        m_show->addTrack(t);
    }
    m_manager->updateMultiTrackView();
    m_manager->resize(800, 380);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    MultiTrackView *v = m_manager->m_showview;
    QCOMPARE(v->m_tracks.count(), 7);
    v->horizontalScrollBar()->setValue(600);
    v->verticalScrollBar()->setValue(v->verticalScrollBar()->maximum());
    QCOMPARE(v->horizontalScrollBar()->value(), 600);
    QVERIFY(v->verticalScrollBar()->value() > TRACK_HEIGHT);

    // The last track, on screen after the vertical scroll.
    const int row = v->m_tracks.count() - 1;
    Track *last = v->m_tracks.at(row)->getTrack();
    const int vy = v->mapFromScene(QPointF(0, TRACKS_TOP + row * TRACK_HEIGHT + TRACK_HEIGHT / 2)).y();
    QVERIFY(vy > 0 && vy < v->viewport()->height());

    // On the pinned header column: not the timeline.
    quint32 t = 0;
    Track *trk = nullptr;
    QVERIFY(!v->dropTarget(QPoint(TRACK_WIDTH / 2, vy), &t, &trk));

    // Just right of it: the time shown there, the row under the pointer.
    const QPoint at(TRACK_WIDTH + 40, vy);
    QVERIFY(v->dropTarget(at, &t, &trk));
    QCOMPARE(trk, last);
    const quint32 shown = v->getTimeFromPosition(v->mapToScene(at).x());
    QVERIFY2(qAbs(qint64(t) - qint64(shown)) <= 1000, qPrintable(QString("%1 vs %2").arg(t).arg(shown)));

    // A function dragged from the sidebar onto the column: refused too.
    // By name: MultiTrackView is not exported from the UI library (dllsignals_test).
    QSignalSpy dropped(v, SIGNAL(functionDropped(quint32,quint32,Track*)));
    QMimeData md;
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out << m_sceneB;
    md.setData("application/x-qlcplus-functions", data);
    QDropEvent onColumn(QPointF(TRACK_WIDTH / 2, vy), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dropEvent(&onColumn);
    QCOMPARE(dropped.count(), 0);
    QDropEvent onTimeline(QPointF(at), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
    v->dropEvent(&onTimeline);
    QCOMPARE(dropped.count(), 1);
    QCOMPARE(qvariant_cast<Track *>(dropped.at(0).at(2)), last);
}

void ShowManager_Test::anUnsupportedDropSaysWhy()
{
    const QString path = dropDir()->filePath("notes.txt");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("hello");
    f.close();
    dropFiles(QStringList() << path, 20000, 0);
    QVERIFY(m_manager->m_statusLabel->text().startsWith("Can't use notes.txt:"));
    QVERIFY(!m_manager->m_statusLabel->isHidden());
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
    QVERIFY(!m_manager->m_undoAction->isEnabled());
}

static QAction *named(const QMenu &m, const char *name)
{
    for (QAction *a : m.actions())
        if (a->objectName() == name)
            return a;
    return nullptr;
}

void ShowManager_Test::sidebarMenusOfferWhatCanAct()
{
    MultiTrackView *v = m_manager->m_showview;
    m_manager->updateMultiTrackView();

    QMenu blank;
    v->buildBlankSidebarMenu(&blank);
    for (const char *n : { "addTrack", "addAudio", "addVideo", "addFunction" })
        QVERIFY2(named(blank, n) && named(blank, n)->isEnabled(), n);
    QVERIFY(!named(blank, "rename"));
    QVERIFY(!named(blank, "delete"));

    QMenu track;
    v->trackItemFor(m_show->tracks().first())->buildContextMenu(&track);
    for (const char *n : { "addTrack", "addAudio", "addVideo", "addFunction", "duplicate",
                           "mute", "solo", "lock", "rename", "colour", "moveDown", "delete" })
        QVERIFY2(named(track, n), n);
    QVERIFY(!named(track, "moveUp"));              // already the top row

    QVERIFY(!v->m_items.isEmpty());
    QMenu item;
    v->m_items.first()->buildContextMenu(&item);
    for (const char *n : { "duplicate", "rename", "moveToTrack", "snapToGrid",
                           "showInFunctions", "delete" })
        QVERIFY2(named(item, n), n);
    QVERIFY(!named(item, "addTrack"));
    // The shared toolbar actions, not copies.
    QCOMPARE(named(item, "snapToGrid"), m_manager->m_snapGridAction);
    QCOMPARE(named(item, "delete"), m_manager->m_deleteAction);
    QCOMPARE(named(blank, "addAudio"), m_manager->m_addAudioAction);
}

/* A clip's menu acts on every clip picked with it and says how many; what
   takes one clip is greyed; a sequence's cues are in the same menu; and a
   locked show moves nothing. */
void ShowManager_Test::aClipsMenuActsOnEveryClipPicked()
{
    MultiTrackView *v = m_manager->m_showview;
    Track *track = m_show->tracks().first();
    while (track->showFunctions().size() > 0)
        track->removeShowFunction(track->showFunctions().first());
    Track *other = new Track();
    other->setName("Other");
    m_show->addTrack(other);
    Chaser *seq = new Chaser(m_doc);
    seq->setName("Seq");
    Scene *look = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(look));
    for (int i = 0; i < 3; ++i)
        seq->addStep(ChaserStep(look->id(), 0, 1000, 0));
    QVERIFY(m_doc->addFunction(seq));
    for (quint32 at : { 0u, 5000u })
    {
        ShowFunction *sf = track->createShowFunction(seq->id());
        sf->setStartTime(at);
        sf->setDuration(3000);
    }
    m_manager->updateMultiTrackView();
    QCOMPARE(v->m_items.size(), 2);
    v->scene()->clearSelection();
    ShowItem *first = v->m_items.first();

    {
        first->setSelected(true);
        SequenceItem *cues = qobject_cast<SequenceItem *>(first);
        QVERIFY(cues != nullptr);
        cues->selectCue(1, Qt::NoModifier);
        QMenu menu;
        first->buildContextMenu(&menu);
        const QStringList bad = ContextMenu::checkCanon(&menu);
        QVERIFY2(bad.isEmpty(), qPrintable(bad.join("; ")));
        // The cue's own, and every clip's: it had only the first.
        for (const char *n : { "scaleCues", "deleteCues", "alignToCursor", "lockItem", "moveToTrack",
                               "duplicate", "rename", "showInFunctions" })
            QVERIFY2(named(menu, n) && named(menu, n)->isEnabled(), n);
        QCOMPARE(menu.actions().last(), m_manager->m_deleteAction);
    }

    v->m_items.last()->setSelected(true);
    QMenu menu;
    first->buildContextMenu(&menu);
    const QStringList bad = ContextMenu::checkCanon(&menu);
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join("; ")));
    QCOMPARE(named(menu, "duplicate")->text(), QString("Duplicate 2 Clips"));
    QCOMPARE(menu.actions().last()->text(), QString("Delete 2 Clips…"));
    QVERIFY(!named(menu, "scaleCues") && !named(menu, "deleteCues"));
    for (const char *n : { "rename", "alignToCursor", "clipTimings", "showInFunctions" })
    {
        QVERIFY2(named(menu, n) && !named(menu, n)->isEnabled(), n);
        QCOMPARE(named(menu, n)->toolTip(), QString("Select one clip"));
    }
    named(menu, "lockItem")->trigger();
    QVERIFY(v->m_items.first()->isLocked() && v->m_items.last()->isLocked());
    named(menu, "lockItem")->trigger();
    QVERIFY(!v->m_items.first()->isLocked() && !v->m_items.last()->isLocked());

    named(menu, "duplicate")->trigger();            // spaced as they are, after the last
    QList<quint32> starts;
    for (ShowFunction *sf : track->showFunctions())
        starts << sf->startTime();
    std::sort(starts.begin(), starts.end());
    QCOMPARE(starts, QList<quint32>({ 0, 5000, 8000, 13000 }));
    m_manager->slotUndo();                          // one step
    QCOMPARE(m_show->tracks().first()->showFunctions().size(), 2);

    // Both to the other track, in one step.
    v->scene()->clearSelection();
    for (ShowItem *it : v->m_items)
        it->setSelected(true);
    QMenu again;
    v->m_items.first()->buildContextMenu(&again);
    QMenu *to = again.findChild<QMenu *>("moveToTrack");
    QVERIFY(to != nullptr);
    QCOMPARE(to->title(), QString("Move 2 Clips to Track"));
    for (QAction *a : to->actions())
        if (a->text() == "Other")
            a->trigger();
    QCOMPARE(m_show->tracks().last()->showFunctions().size(), 2);

    // Read-only: nothing here moves or locks a clip.
    v->setEditable(false);
    QMenu held;
    v->m_items.first()->buildContextMenu(&held);
    for (const char *n : { "alignToCursor", "lockItem" })
    {
        QVERIFY2(!named(held, n)->isEnabled(), n);
        QCOMPARE(named(held, n)->toolTip(), QString("The show or its track is locked"));
    }
    QVERIFY(!named(held, "scaleCues") && !named(held, "deleteCues"));
}

void ShowManager_Test::everyRightClickOffersTheEditMenusAddActions()
{
    MultiTrackView *v = m_manager->m_showview;
    m_manager->updateMultiTrackView();
    m_manager->m_funcTree->updateTree();

    // The Edit menu's add entries: New sequence, New audio, New video, Add a track.
    const QList<QAction *> adds = { m_manager->m_addTrackAction, m_manager->m_addSequenceAction,
                                    m_manager->m_addAudioAction, m_manager->m_addVideoAction };
    QMenu edit;
    m_manager->addEditAddActions(&edit);
    QCOMPARE(edit.actions(), adds);
    QVERIFY(m_manager->m_editButton->menu()->actions().mid(0, 4) == adds);

    auto offers = [&](const QMenu &m, const char *what) {
        for (QAction *a : adds)
            QVERIFY2(m.actions().contains(a), what);
    };

    // The Functions sidebar's empty space (the bench's find) and the blank header column.
    QMenu side;
    m_manager->fillFunctionTreeMenu(&side, nullptr);
    offers(side, "sidebar empty space");
    QVERIFY(named(side, "newScene"));              // its own entries stay
    QMenu blank;
    v->buildBlankSidebarMenu(&blank);
    offers(blank, "blank header column");
    QMenu track;
    v->trackItemFor(m_show->tracks().first())->buildContextMenu(&track);
    offers(track, "track header");
    // The track area itself, through the view's own handler.
    QMenu area;
    v->fillContextMenu(&area, m_show->tracks().first(), nullptr);
    offers(area, "track area");

    // An item: the Edit menu's item actions, the same QActions.
    QVERIFY(!v->m_items.isEmpty());
    QMenu item;
    v->m_items.first()->buildContextMenu(&item);
    for (QAction *a : { m_manager->m_copyAction, m_manager->m_pasteAction, m_manager->m_colorAction,
                        m_manager->m_timingsAction, m_manager->m_undoAction,
                        m_manager->m_deleteAction })
        QVERIFY(item.actions().contains(a));

    // New audio from the right-click does what the toolbar's does: the same
    // action, and it opens the audio file dialog.
    QString title;
    QTimer::singleShot(0, [&title]() {
        QWidget *w = QApplication::activeModalWidget();
        if (w != nullptr)
        {
            title = w->windowTitle();
            w->close();
        }
    });
    QAction *audio = nullptr;
    for (QAction *a : side.actions())
        if (a == m_manager->m_addAudioAction)
            audio = a;
    QVERIFY(audio != nullptr);
    audio->trigger();
    QCOMPARE(title, QString("Open Audio File"));
}

void ShowManager_Test::theEmbeddedTimelineTakesTheSameDrops()
{
    ShowTimelineEditor ed(nullptr, m_show, m_doc);
    QVERIFY(ed.m_showview->acceptsFileDrops());

    const QString clip = dropDir()->filePath("embedded.mp4");
    QFile f(clip);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("not really a movie");
    f.close();
    const QString txt = dropDir()->filePath("embedded.txt");
    QFile g(txt);
    QVERIFY(g.open(QIODevice::WriteOnly));
    g.write("hello");
    g.close();

    dropFiles(QStringList() << clip, 30000, 0, true, ed.m_showview);
    QCOMPARE(m_doc->functionsByType(Function::VideoType).count(), 1);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    QVERIFY(ed.m_statusLabel->text().startsWith("Added embedded.mp4"));

    // Below the tracks: a track of its own.
    dropFiles(QStringList() << clip, 5000, 4, true, ed.m_showview);
    QCOMPARE(m_show->tracks().count(), 2);

    dropFiles(QStringList() << txt, 20000, 0, true, ed.m_showview);
    QVERIFY(ed.m_statusLabel->text().startsWith("Can't use embedded.txt:"));
    QCOMPARE(m_doc->functionsByType(Function::VideoType).count(), 2);

    if (loadAudioDecoders())
    {
        dropFiles(QStringList() << makeWav("emb-b.wav") << makeWav("emb-a.wav"), 60000, 0,
                  true, ed.m_showview);
        QCOMPARE(m_doc->functionsByType(Function::AudioType).count(), 2);
    }
}

void ShowManager_Test::shootsTheTimelineDrop()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        return;
    // Audio where a decoder is built; a clip's name otherwise (same drop).
    const bool audio = loadAudioDecoders();
    QStringList files;
    const QString ext = audio ? "wav" : "mp4";
    for (const char *n : { "1-Intro", "2-Verse" })
    {
        if (audio)
            files << makeWav(QString("%1.%2").arg(n, ext));
        else
        {
            const QString p = dropDir()->filePath(QString("%1.%2").arg(n, ext));
            QFile f(p);
            if (f.open(QIODevice::WriteOnly))
                f.write("x");
            files << p;
        }
    }
    const QList<QSize> sizes = { QSize(900, 500), QSize(1280, 720), QSize(1600, 900) };
    for (const QSize &sz : sizes)
    {
        const QString tag = QString("%1x%2").arg(sz.width()).arg(sz.height());
        m_manager->resize(sz);
        m_manager->show();
        QCoreApplication::processEvents();
        MultiTrackView *v = m_manager->m_showview;
        m_manager->slotFilesDragEntered(files);
        dropFiles(files, 8000, 0, false);
        QCoreApplication::processEvents();
        m_manager->grab().save(QDir(dir).filePath("ghost-" + tag + ".png"));
        dropFiles(files, 8000, 0, true);
        QCoreApplication::processEvents();
        m_manager->grab().save(QDir(dir).filePath("dropped-" + tag + ".png"));

        QMenu blank;
        v->buildBlankSidebarMenu(&blank);
        blank.ensurePolished();
        blank.resize(blank.sizeHint());
        blank.grab().save(QDir(dir).filePath("menu-sidebar-" + tag + ".png"));
        QMenu track;
        v->trackItemFor(m_show->tracks().first())->buildContextMenu(&track);
        track.ensurePolished();
        track.resize(track.sizeHint());
        track.grab().save(QDir(dir).filePath("menu-track-" + tag + ".png"));
        {
            QMenu empty;
            m_manager->fillFunctionTreeMenu(&empty, nullptr);
            empty.ensurePolished();
            empty.resize(empty.sizeHint());
            empty.grab().save(QDir(dir).filePath("menu-functions-empty-" + tag + ".png"));
        }
        // The Functions sidebar's right-click, beside the timeline.
        m_manager->m_funcTree->updateTree();
        m_manager->m_funcTree->expandAll();
        if (QTreeWidgetItem *fi = m_manager->m_funcTree->functionItem(m_doc->function(m_sceneB)))
        {
            QMenu side;
            m_manager->fillFunctionTreeMenu(&side, fi);
            side.ensurePolished();
            side.resize(side.sizeHint());
            side.grab().save(QDir(dir).filePath("menu-functions-" + tag + ".png"));
            QPixmap whole = m_manager->grab();
            QPainter p(&whole);
            const QPoint at = m_manager->m_funcTree->viewport()->mapTo(
                m_manager, m_manager->m_funcTree->visualItemRect(fi).center());
            p.drawPixmap(at, side.grab());
            p.end();
            whole.save(QDir(dir).filePath("menu-functions-in-place-" + tag + ".png"));
        }

        m_manager->slotUndo();
    }
}

void ShowManager_Test::addTrackFromTheMenuIsOneUndo()
{
    QMenu blank;
    m_manager->m_showview->buildBlankSidebarMenu(&blank);
    named(blank, "addTrack")->trigger();
    QCOMPARE(m_show->tracks().count(), 2);
    QVERIFY(m_manager->m_undoAction->isEnabled());
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().count(), 1);
}

void ShowManager_Test::renameInPlaceAndMoveUpDown()
{
    Track *other = new Track();
    other->setName("Sound");
    QVERIFY(m_show->addTrack(other));
    m_manager->updateMultiTrackView();
    MultiTrackView *v = m_manager->m_showview;

    TrackItem *ti = v->trackItemFor(m_show->tracks().first());
    ti->m_changeName->trigger();                    // the menu's Rename: inline
    QVERIFY(ti->m_nameProxy != nullptr);
    QLineEdit *e = qobject_cast<QLineEdit *>(ti->m_nameProxy->widget());
    QVERIFY(e);
    e->setText("Front");
    ti->slotRenameCommitted();
    QCOMPARE(m_show->tracks().first()->name(), QStringLiteral("Front"));

    ti = v->trackItemFor(m_show->tracks().first());
    ti->m_moveDown->trigger();
    QCOMPARE(m_show->tracks().first()->name(), QStringLiteral("Sound"));
    QCOMPARE(m_show->tracks().last()->name(), QStringLiteral("Front"));
    ti = v->trackItemFor(m_show->tracks().last());
    ti->m_moveUp->trigger();
    QCOMPARE(m_show->tracks().first()->name(), QStringLiteral("Front"));
}

/* A right-click as the window system delivers it: a QContextMenuEvent to
   the widget under the pointer. The menu that comes up is read (its
   entries' object names) and closed -- or, with @a trigger, that entry is
   chosen. "<no menu>": nothing came up. */
static QStringList rightClick(QWidget *target, const QPoint &pos, const QString &trigger = QString(),
                              QString *text = nullptr)
{
    QStringList names;
    bool seen = false;
    QTimer::singleShot(0, target, [&]() {
        seen = true;
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
        {
            names << QStringLiteral("<no menu>");
            return;
        }
        QAction *pick = nullptr;
        for (QAction *a : m->actions())
        {
            names << a->objectName();
            if (!trigger.isEmpty() && a->objectName() == trigger)
                pick = a;
        }
        if (pick != nullptr && text != nullptr)
            *text = pick->text();
        if (pick != nullptr && pick->isEnabled())
            pick->activate(QAction::Trigger);
        m->close();
    });
    QContextMenuEvent ev(QContextMenuEvent::Mouse, pos, target->mapToGlobal(pos));
    QApplication::sendEvent(target, &ev);
    for (int i = 0; i < 20 && !seen; ++i)
        QCoreApplication::processEvents();
    if (names.isEmpty())
        names << QStringLiteral("<no menu>");
    return names;
}

/* Branson, build 4910: "nothing on right click". The track header's menus,
   reached the way a real right-click reaches them -- through the view's
   viewport, the graphics scene and its items -- not by calling the menu
   builder; and still there with the timeline scrolled sideways (the header
   column is pinned, so where it is in the scene moves). */
void ShowManager_Test::rightClickOnTheTimelineOpensItsMenus()
{
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->updateMultiTrackView();
    MultiTrackView *v = m_manager->m_showview;
    v->setConfiguredLength(30 * 60 * 1000);       // wide enough to scroll
    QCoreApplication::processEvents();

    TrackItem *ti = v->trackItemFor(m_show->tracks().first());
    QVERIFY(ti != nullptr);
    const QPoint onTrack = v->mapFromScene(ti->sceneBoundingRect().center());
    QStringList got = rightClick(v->viewport(), onTrack);
    QVERIFY2(got.contains("duplicate") && got.contains("mute"), qPrintable(got.join(',')));

    const QPoint blank(40, TRACKS_TOP + m_show->tracks().count() * TRACK_HEIGHT + 30);
    QVERIFY(blank.y() < v->viewport()->height());
    got = rightClick(v->viewport(), blank);
    QVERIFY2(got.contains("addTrack"), qPrintable(got.join(',')));

    // Scrolled: the header is still where the person sees it.
    QScrollBar *h = v->horizontalScrollBar();
    QVERIFY(h->maximum() > 0);
    h->setValue(h->maximum() / 2);
    QCoreApplication::processEvents();
    got = rightClick(v->viewport(), blank);
    QVERIFY2(got.contains("addTrack"), qPrintable(got.join(',')));
    got = rightClick(v->viewport(), v->mapFromScene(ti->sceneBoundingRect().center()));
    QVERIFY2(got.contains("duplicate"), qPrintable(got.join(',')));
}

/* Bench R2.1 (build 6432), UNCONFIRMED there: a right-click on empty space
   of a track, the way a real one arrives (the viewport), offers New video;
   it opens "Open Video File". It has no key: Cmd+D is Duplicate
   (theDuplicateKeyDuplicatesOnTheFocusedTimeline). */
void ShowManager_Test::benchNewVideoIsOnAnEmptyTracksMenu()
{
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->updateMultiTrackView();
    MultiTrackView *v = m_manager->m_showview;
    QCoreApplication::processEvents();
    QVERIFY(!m_show->tracks().isEmpty());
    // Far right on the first track's lane: past every clip.
    const QPoint lane(v->viewport()->width() - 40, TRACKS_TOP + TRACK_HEIGHT / 2);
    QStringList got = rightClick(v->viewport(), lane);
    QVERIFY2(got.contains("addVideo"), qPrintable(got.join(',')));
    QCOMPARE(m_manager->m_addVideoAction->text().remove('&'), QString("New video"));
    QVERIFY(m_manager->m_addVideoAction->shortcut().isEmpty());

    // From the lane's menu.
    QCOMPARE(modalTitleAfter([&]() { rightClick(v->viewport(), lane, "addVideo"); }), QString("Open Video File"));
    m_manager->hide();
}

/* Branson, build 4910, the Timeline's "Functions — drag onto a track"
   sidebar: "no add, nothing on right click" (he asked for "right click in
   the sidebar to add things"). A function: add it at the playhead on the
   selected track, or on a new track, or open it. A category: a new one of
   that kind; empty space: every kind. */
void ShowManager_Test::rightClickInTheFunctionsSidebarAdds()
{
    m_manager->resize(1200, 700);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->updateMultiTrackView();
    MultiTrackView *v = m_manager->m_showview;
    FunctionsTreeWidget *tree = m_manager->m_funcTree;
    tree->updateTree();
    tree->expandAll();
    QCoreApplication::processEvents();

    // The track he picked (a right-click on its header selects it).
    Track *lights = m_show->tracks().first();
    rightClick(v->viewport(), v->mapFromScene(v->trackItemFor(lights)->sceneBoundingRect().center()));
    QCOMPARE(m_manager->m_currentTrack, lights);

    QTreeWidgetItem *b = tree->functionItem(m_doc->function(m_sceneB));
    QVERIFY(b != nullptr);
    tree->scrollToItem(b);
    const QPoint onB = tree->visualItemRect(b).center();
    QString label;
    QStringList got = rightClick(tree->viewport(), onB, "addAtPlayhead", &label);
    for (const char *n : { "addAtPlayhead", "addOnNewTrack", "ctxOpenFunction", "ctxDeleteFunction" })
        QVERIFY2(got.contains(n), qPrintable(got.join(',')));
    QVERIFY2(label.contains("Lights"), qPrintable(label));
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    bool hasB = false;
    for (ShowFunction *sf : m_show->tracks().first()->showFunctions())
        hasB = hasB || sf->functionID() == m_sceneB;
    QVERIFY(hasB);

    got = rightClick(tree->viewport(), tree->visualItemRect(tree->functionItem(m_doc->function(m_sceneB))).center(),
                     "addOnNewTrack");
    QCOMPARE(m_show->tracks().count(), 2);
    QCOMPARE(m_show->tracks().last()->showFunctions().count(), 1);

    // The show itself can't go into itself.
    if (QTreeWidgetItem *self = tree->functionItem(m_show))
    {
        tree->scrollToItem(self);
        rightClick(tree->viewport(), tree->visualItemRect(self).center(), "addOnNewTrack");
        QCOMPARE(m_show->tracks().count(), 2);
    }

    // A category: a new one of its kind, nothing else.
    QTreeWidgetItem *scenes = b->parent();
    while (scenes != nullptr && scenes->parent() != nullptr)
        scenes = scenes->parent();
    QVERIFY(scenes != nullptr);
    tree->scrollToItem(scenes);
    const int before = m_doc->functionsByType(Function::SceneType).count();
    got = rightClick(tree->viewport(), tree->visualItemRect(scenes).center(), "newScene");
    QCOMPARE(got, QStringList() << "newScene");
    QCOMPARE(m_doc->functionsByType(Function::SceneType).count(), before + 1);

    // Empty space: every kind.
    QMenu empty;
    m_manager->fillFunctionTreeMenu(&empty, nullptr);
    QStringList kinds;
    for (QAction *a : empty.actions())
        if (a->isSeparator() == false && a->objectName().startsWith("new"))
            kinds << a->objectName();
    QCOMPARE(kinds, QStringList() << "newScene" << "newChaser" << "newCollection" << "newRGBMatrix" << "newEFX");
}

QTEST_MAIN(ShowManager_Test)
