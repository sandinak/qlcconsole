/*
  Q Light Controller Plus - Unit test
  showmanager_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QApplication>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "showmanager.h"
#include "multitrackview.h"
#include "sequenceitem.h"
#undef protected
#undef private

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
#include "doc.h"
#include "audio.h"
#include "efx.h"
#include <QBuffer>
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
    delete m_manager;
    m_manager = nullptr;
    delete m_doc;
    m_doc = nullptr;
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

namespace
{
QString plainName(const QAction *a)
{
    return a->text().remove(QLatin1Char('&'));
}

/** The timeline's action on @p key, or nullptr */
QAction *actionOnKey(ShowManager *manager, const QKeySequence &key)
{
    for (QAction *a : manager->findChildren<QAction *>())
        if (a->shortcuts().contains(key))
            return a;
    return nullptr;
}
}

void ShowManager_Test::noActionAdvertisesAnotherActionsKey()
{
    // The app's edit keys (EditKeys, docs/features/shortcuts.md): an action
    // that shows one of them must be that key's verb.
    const QHash<QKeySequence, QString> editVerbs = {
        { QKeySequence(Qt::CTRL | Qt::Key_D), QStringLiteral("Duplicate") },
        { QKeySequence(Qt::CTRL | Qt::Key_A), QStringLiteral("Select all") },
        { QKeySequence(Qt::CTRL | Qt::Key_C), QStringLiteral("Copy") },
        { QKeySequence(Qt::CTRL | Qt::Key_V), QStringLiteral("Paste") },
        { QKeySequence(Qt::CTRL | Qt::Key_X), QStringLiteral("Cut") },
        { QKeySequence(Qt::CTRL | Qt::Key_Z), QStringLiteral("Undo") },
        { QKeySequence(Qt::CTRL | Qt::Key_F), QStringLiteral("Find") },
    };
    QVERIFY(m_manager->m_addVideoAction != nullptr);
    QVERIFY(m_manager->m_addAudioAction != nullptr);
    QVERIFY2(m_manager->m_addVideoAction->shortcut().isEmpty(),
             "New video advertises a key (it said ⌘D, which is Duplicate)");
    QVERIFY2(m_manager->m_addAudioAction->shortcut().isEmpty(),
             "New audio advertises a key (it said ⌘A, which is Select all)");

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
                         qPrintable(QStringLiteral("%1 advertises %2, which is %3")
                                    .arg(name, seq.toString(), editVerbs.value(seq))));
            QVERIFY2(!owner.contains(seq),
                     qPrintable(QStringLiteral("%1 and %2 both say %3")
                                .arg(owner.value(seq), name, seq.toString())));
            owner.insert(seq, name);
        }
    }
}

void ShowManager_Test::duplicatePutsAClipRightAfterItself()
{
    QAction *dup = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_D));
    QVERIFY2(dup != nullptr, "No timeline action on ⌘D (Duplicate)");
    QCOMPARE(plainName(dup), QStringLiteral("Duplicate"));

    Track *t = m_show->tracks().first();
    QCOMPARE(t->showFunctions().count(), 1);
    ShowFunction *orig = t->showFunctions().first();
    QCOMPARE(m_manager->m_showview->m_items.count(), 1);
    ShowItem *item = m_manager->m_showview->m_items.first();
    QCOMPARE(item->showFunction(), orig);

    item->setSelected(true);
    QTRY_VERIFY(dup->isEnabled());
    dup->trigger();

    t = m_show->tracks().first();
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(t->showFunctions().count(), 2);
    ShowFunction *copy = nullptr;
    for (ShowFunction *sf : t->showFunctions())
        if (sf->startTime() != 1000)
            copy = sf;
    QVERIFY(copy != nullptr);
    QCOMPARE(copy->functionID(), m_sceneA);
    QCOMPARE(copy->duration(), quint32(2000));
    QCOMPARE(copy->startTime(), quint32(1000 + 2000));     // the original's end
    QVERIFY(m_doc->isModified());

    // One ⌘Z takes it back.
    m_manager->slotUndo();
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);

    // A picked track (its header clicked, no clip selected): the track again.
    m_manager->slotTrackClicked(m_show->tracks().first());
    QTRY_VERIFY(dup->isEnabled());
    dup->trigger();
    QCOMPARE(m_show->tracks().count(), 2);
    QCOMPARE(m_show->tracks().at(1)->showFunctions().count(), 1);
    QCOMPARE(m_show->tracks().at(1)->showFunctions().first()->functionID(), m_sceneA);
}

void ShowManager_Test::theDuplicateKeyDuplicatesOnTheTimeline()
{
    QAction *dup = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_D));
    QVERIFY2(dup != nullptr, "No timeline action on ⌘D (Duplicate)");

    m_manager->resize(1024, 640);
    m_manager->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_manager));
    m_manager->activateWindow();
    QTRY_VERIFY(m_manager->isActiveWindow());
    MultiTrackView *view = m_manager->m_showview;
    view->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(view->hasFocus());

    QCOMPARE(view->m_items.count(), 1);
    view->m_items.first()->setSelected(true);
    QTRY_VERIFY(dup->isEnabled());

    // Ctrl is ⌘ on macOS (Qt swaps them), Ctrl elsewhere.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_D, Qt::ControlModifier);

    QTRY_COMPARE(m_show->tracks().first()->showFunctions().count(), 2);
    quint32 latest = 0;
    for (ShowFunction *sf : m_show->tracks().first()->showFunctions())
    {
        QCOMPARE(sf->functionID(), m_sceneA);
        latest = qMax(latest, sf->startTime());
    }
    QCOMPARE(latest, quint32(1000 + 2000));
}

void ShowManager_Test::duplicateWithNothingSelectedDoesNothing()
{
    QAction *dup = actionOnKey(m_manager, QKeySequence(Qt::CTRL | Qt::Key_D));
    QVERIFY2(dup != nullptr, "No timeline action on ⌘D (Duplicate)");

    for (ShowItem *i : m_manager->m_showview->m_items)
        i->setSelected(false);
    m_manager->slotViewClicked(nullptr);     // a click on the empty view
    QTRY_VERIFY(!dup->isEnabled());

    dup->trigger();
    QMetaObject::invokeMethod(m_manager, "slotDuplicate");   // and the slot itself
    QCOMPARE(m_show->tracks().count(), 1);
    QCOMPARE(m_show->tracks().first()->showFunctions().count(), 1);
    QVERIFY(m_manager->m_undoStack.isEmpty());
}

QTEST_MAIN(ShowManager_Test)
