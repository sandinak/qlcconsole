/*
  Q Light Controller Plus - Unit test
  cuelistclip_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "showmanager.h"
#include "multitrackview.h"
#include "sequenceitem.h"
#include "cuelistitem.h"
#include "trackitem.h"
#include "headeritems.h"
#include "functionstreewidget.h"
#undef private
#undef protected

#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QtMath>
#include <QGraphicsScene>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include <QLabel>
#include <QAction>
#include <QBuffer>
#include <QDir>

#include "cuelistclip_test.h"
#include "showtreecontroller.h"
#include "functionparent.h"
#include "timelinecues.h"
#include "timecodecues.h"
#include "cuelistclip.h"
#include "showcontrol.h"
#include "showfunction.h"
#include "mastertimer.h"
#include "chaser.h"
#include "audio.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

void CueListClip_Test::init()
{
    m_doc = new Doc(this);
    m_calls.clear();
    // Every GO lands here, with where the timeline's clock was.
    m_doc->showControl()->setRunHandler([this](const ShowControl::Request &r, ShowControl::Route route) {
        m_calls << Call{ r.cue, r.chaser, int(route), m_doc->timelineCues()->clock()->position() };
        return m_doc->showControl()->execute(r);
    });

    m_show = new Show(m_doc);
    m_show->setName("Song 1");
    m_doc->addFunction(m_show);
    Track *music = new Track();
    music->setName("Music");
    m_show->addTrack(music);
    m_cuesTrack = new Track();
    m_cuesTrack->setName("Cues");
    m_show->addTrack(m_cuesTrack);

    m_prod = m_doc->showTree()->addProduction("Dance Hysteria");
    m_manager = new ShowManager(nullptr, m_doc);
    m_manager->updateShowsCombo();
    QCOMPARE(m_manager->m_show, m_show);
}

void CueListClip_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    delete m_manager;
    m_manager = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

quint32 CueListClip_Test::makeList(const QString &name, int cues, const QList<int> &timesMs)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(m_prod, name);
    m_cues.clear();
    for (int i = 0; i < cues; ++i)
    {
        m_cues << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
        if (i < timesMs.size() && timesMs.at(i) >= 0)
            st->setCueTimecode(m_cues.last(), timesMs.at(i));
    }
    st->clearUndo();
    return list;
}

quint32 CueListClip_Test::chaserOf(quint32 list) const
{
    return m_doc->showTree()->cueList(list)->chaser;
}

CueListItem *CueListClip_Test::clipItem() const
{
    for (ShowItem *it : m_manager->m_showview->m_items)
        if (CueListItem *c = qobject_cast<CueListItem *>(it))
            return c;
    return nullptr;
}

static Track *trackNamed(Show *show, const QString &name)
{
    for (Track *t : show->tracks())
        if (t->name() == name)
            return t;
    return nullptr;
}

void CueListClip_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        QCoreApplication::processEvents();
        m_doc->masterTimer()->timerTick();
        QCoreApplication::processEvents();      // the queued starts and playhead
    }
}

void CueListClip_Test::press(CueListItem *item, qreal x, qreal y, Qt::KeyboardModifiers mods, qreal toX)
{
    if (toX < 0)
        toX = x;
    auto send = [&](QEvent::Type type, qreal px) {
        QGraphicsSceneMouseEvent ev(type);
        ev.setPos(QPointF(px, y));
        ev.setScenePos(item->mapToScene(QPointF(px, y)));
        ev.setButton(type == QEvent::GraphicsSceneMouseMove ? Qt::NoButton : Qt::LeftButton);
        ev.setButtons(type == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
        ev.setButtonDownPos(Qt::LeftButton, QPointF(x, y));
        ev.setButtonDownScenePos(Qt::LeftButton, item->mapToScene(QPointF(x, y)));
        ev.setModifiers(mods);
        ev.setAccepted(false);
        item->scene()->sendEvent(item, &ev);
    };
    send(QEvent::GraphicsSceneMousePress, x);
    send(QEvent::GraphicsSceneMouseMove, (x + toX) / 2);
    send(QEvent::GraphicsSceneMouseMove, toX);
    send(QEvent::GraphicsSceneMouseRelease, toX);
}

/****************************************************************************
 * P1: the side panel and the clip
 ****************************************************************************/

void CueListClip_Test::theSidePanelListsTheShowTree()
{
    const quint32 list = makeList("Act 1", 2);
    FunctionsTreeWidget *tree = m_manager->m_funcTree;
    QVERIFY(tree->showTreeLists());
    QTreeWidgetItem *group = tree->showTreeGroup();
    QVERIFY(group != nullptr);
    QCOMPARE(tree->indexOfTopLevelItem(group), 0);          // above the functions
    QVERIFY(tree->topLevelItemCount() > 1);                 // and the functions are there
    QCOMPARE(group->childCount(), 1);
    QTreeWidgetItem *prod = group->child(0);
    QCOMPARE(prod->text(0), QStringLiteral("Dance Hysteria"));
    QVERIFY(group->isExpanded() && prod->isExpanded());      // its lists in sight
    QCOMPARE(prod->childCount(), 1);
    QTreeWidgetItem *row = prod->child(0);
    QCOMPARE(row->text(0), QStringLiteral("Act 1"));
    QCOMPARE(tree->itemFunctionId(row), chaserOf(list));     // it drags as its chaser
    QVERIFY(row->flags() & Qt::ItemIsDragEnabled);
    QVERIFY(!(row->flags() & Qt::ItemIsEditable));
    QMimeData *mime = tree->buildMimeData(QList<QTreeWidgetItem *>{ row });
    QVERIFY(mime != nullptr && mime->hasFormat(FunctionsTreeWidget::functionDragMimeType()));
    delete mime;
    QVERIFY(!tree->canDropMimeOn(nullptr, row));

    // The tree changes: the group follows.
    QVERIFY(m_doc->showTree()->renameNode(list, "Act One"));
    row = tree->showTreeGroup()->child(0)->child(0);
    QCOMPARE(row->text(0), QStringLiteral("Act One"));
    makeList("Act 2", 1);
    QCOMPARE(tree->showTreeGroup()->child(0)->childCount(), 2);
    QCOMPARE(tree->showTreeGroup()->child(0)->child(1)->text(0), QStringLiteral("Act 2"));
}

void CueListClip_Test::droppingAListMakesAClip()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 3);
    const quint32 chaser = chaserOf(list);
    m_manager->slotFunctionDropped(chaser, 3000, m_cuesTrack);

    ShowFunction *sf = CueListClip::clipOf(m_show, chaser);
    QVERIFY(sf != nullptr);
    QVERIFY(sf->cueTimes());
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    QCOMPARE(item->listId(), list);
    const CueList *l = st->cueList(list);
    QVERIFY(l->followTimecode);
    QCOMPARE(int(l->timecodeClock), int(TimecodeClock::Timeline));
    QCOMPARE(l->cues.at(0).timecode, 3000);                 // spaced from the drop point
    QCOMPARE(l->cues.at(1).timecode, 3000 + CueListClip::kSpacingMs);
    QCOMPARE(l->cues.at(2).timecode, 3000 + 2 * CueListClip::kSpacingMs);
    QCOMPARE(sf->startTime(), quint32(3000));
    QCOMPARE(sf->duration(), quint32(2 * CueListClip::kSpacingMs + CueListClip::kTailMs));
    QCOMPARE(item->clipLayout().ticks.count(), 3);
    QVERIFY(m_manager->m_statusLabel->text().contains("Act 1"));

    // The placing is one tree step: the tab's Undo takes it back, then the drop.
    QVERIFY(m_manager->m_undoAction->isEnabled());
    m_manager->m_undoAction->trigger();
    QCOMPARE(st->cueList(list)->cues.at(1).timecode, -1);
    QVERIFY(!st->cueList(list)->followTimecode);
    QVERIFY(CueListClip::clipOf(m_show, chaser) != nullptr);
    QVERIFY(m_manager->m_undoAction->isEnabled());
    m_manager->m_undoAction->trigger();
    QVERIFY(CueListClip::clipOf(m_show, chaser) == nullptr);
    m_cuesTrack = trackNamed(m_show, "Cues");

    // A timed list sits at its times, whatever the drop point.
    const quint32 list2 = makeList("Act 2", 2, { 20000, 25000 });
    const quint32 chaser2 = chaserOf(list2);
    m_manager->slotFunctionDropped(chaser2, 1000, m_cuesTrack);
    sf = CueListClip::clipOf(m_show, chaser2);
    QVERIFY(sf != nullptr);
    QCOMPARE(sf->startTime(), quint32(20000));
    QCOMPARE(st->cueList(list2)->cues.at(0).timecode, 20000);

    // A second drop of it is refused, with the reason.
    m_manager->slotFunctionDropped(chaser2, 40000, nullptr);
    int clips = 0;
    for (Track *t : m_show->tracks())
        for (ShowFunction *f : t->showFunctions())
            clips += f->functionID() == chaser2 ? 1 : 0;
    QCOMPARE(clips, 1);
    QVERIFY(m_manager->m_statusLabel->text().contains("already"));

    // Saved and loaded as CueTimes="1".
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    QVERIFY(sf->saveXML(&w));
    w.writeEndDocument();
    buffer.close();
    QVERIFY(buffer.data().contains("CueTimes=\"1\""));
    QXmlStreamReader r(buffer.data());
    r.readNextStartElement();
    ShowFunction back(0);
    QVERIFY(back.loadXML(r));
    QVERIFY(back.cueTimes());
    QCOMPARE(back.functionID(), chaser2);
}

void CueListClip_Test::draggingATickSetsTheCueTimeAndUndoRestoresIt()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 3, { 1000, 5000, 9000 });
    const quint32 chaser = chaserOf(list);
    m_manager->slotFunctionDropped(chaser, 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    const int steps = qobject_cast<Chaser *>(m_doc->function(chaser))->stepsCount();

    const qreal x = item->tickX(m_cues.at(1));
    QVERIFY(x > 0);
    const qreal toX = x + (item->xOf(6500) - item->xOf(5000));
    const qint32 want = item->msAt(toX);
    QVERIFY(qAbs(want - 6500) <= 60);
    press(item, x, CueListItem::kTickTop + 12, Qt::NoModifier, toX);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, want);        // the tree has it
    QCOMPARE(st->cue(m_cues.at(0))->timecode, 1000);        // the others stay
    QCOMPARE(st->cue(m_cues.at(2))->timecode, 9000);
    QCOMPARE(item->tickX(m_cues.at(1)), item->xOf(want));   // and the clip shows it
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(chaser))->stepsCount(), steps);

    // The tab's Undo: the tick, then the list's placing, then the drop.
    m_manager->m_undoAction->trigger();
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 5000);
    QVERIFY(CueListClip::clipOf(m_show, chaser) != nullptr);
    QCOMPARE(clipItem()->tickX(m_cues.at(1)), clipItem()->xOf(5000));
    m_manager->m_undoAction->trigger();
    QVERIFY(!st->cueList(list)->followTimecode);
    m_manager->m_undoAction->trigger();
    QVERIFY(CueListClip::clipOf(m_show, chaser) == nullptr);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 5000);

    // Read-only in Operate: a drag there changes nothing.
    m_cuesTrack = trackNamed(m_show, "Cues");
    m_manager->slotFunctionDropped(chaser, 0, m_cuesTrack);
    item = clipItem();
    m_doc->setMode(Doc::Operate);
    QVERIFY(!item->moveTick(m_cues.at(1), 7000));
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 5000);
    m_doc->setMode(Doc::Design);
}

void CueListClip_Test::draggingASectionEdgeSetsItsStart()
{
    ShowTreeController *st = m_doc->showTree();
    st->setNumbering(m_prod, Numbering::ShowPartIteration);
    const QStringList numbers = { "1.0.1", "1.0.2", "2.0.1", "2.0.2", "3.0.1" };
    const quint32 list = st->addCueList(m_prod, "Set");
    m_cues.clear();
    for (int i = 0; i < numbers.count(); ++i)
    {
        const quint32 id = st->addCue(list, i - 1, QString("C%1").arg(i));
        Cue c = *st->cue(id);
        c.number = numbers.at(i);
        QVERIFY(st->setCue(c));
        m_cues << id;
    }
    const QList<int> times = { 1000, 3000, 10000, 12000, 20000 };
    for (int i = 0; i < times.count(); ++i)
        st->setCueTimecode(m_cues.at(i), times.at(i));
    QList<Section> secs = st->sections(list);
    QCOMPARE(secs.count(), 3);
    QVERIFY(st->setSectionStart(list, secs.at(0), 0));
    QVERIFY(st->setSectionStart(list, secs.at(1), 9000));
    QVERIFY(st->setSectionStart(list, secs.at(2), 19000));
    st->convertToSectionTimes(list);
    st->clearUndo();

    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    QCOMPARE(item->clipLayout().bands.count(), 3);
    QVERIFY(item->clipLayout().bands.at(1).hasStart);

    // Section 2's edge from 0:09 to 0:13: it and its cues move, the rest stay.
    qreal x = item->bandX(1);
    qreal toX = x + (item->xOf(13000) - item->xOf(9000));
    qint32 want = item->msAt(toX);
    press(item, x, CueListItem::kBandTop + 5, Qt::NoModifier, toX);
    QCOMPARE(st->sections(list).at(1).start, want);
    QCOMPARE(st->cue(m_cues.at(2))->timecode, want + 1000);
    QCOMPARE(st->sections(list).at(2).start, 19000);
    QCOMPARE(st->cue(m_cues.at(4))->timecode, 20000);

    // Shift: the later sections follow.
    item = clipItem();
    x = item->bandX(0);
    toX = x + (item->xOf(2000) - item->xOf(0));
    want = item->msAt(toX);
    press(item, x + 1, CueListItem::kBandTop + 5, Qt::ShiftModifier, toX + 1);
    secs = st->sections(list);
    QVERIFY(qAbs(secs.at(0).start - want) <= 60);
    QVERIFY(qAbs(secs.at(2).start - (19000 + secs.at(0).start)) <= 1);

    // Each one undo step.
    m_manager->m_undoAction->trigger();
    QCOMPARE(st->sections(list).at(0).start, 0);
    QCOMPARE(st->sections(list).at(2).start, 19000);
}

void CueListClip_Test::draggingTheClipShiftsTheList()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 2, { 2000, 6000 });
    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QCOMPARE(item->getStartTime(), quint32(2000));

    // The timeline's move of an item ends in setStartTime().
    item->setStartTime(5000);
    QCOMPARE(st->cue(m_cues.at(0))->timecode, 5000);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 9000);
    QCOMPARE(CueListClip::clipOf(m_show, chaserOf(list))->startTime(), quint32(5000));
    // Never before the timeline's 0.
    item->setStartTime(0);
    QCOMPARE(st->cue(m_cues.at(0))->timecode, 0);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 4000);

    m_manager->m_undoAction->trigger();
    QCOMPARE(st->cue(m_cues.at(0))->timecode, 5000);
    m_manager->m_undoAction->trigger();
    QCOMPARE(st->cue(m_cues.at(0))->timecode, 2000);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 6000);

    // Its right edge doesn't stretch it.
    clipItem()->setDuration(60000, true);
    QCOMPARE(st->cue(m_cues.at(1))->timecode, 6000);
    QCOMPARE(CueListClip::clipOf(m_show, chaserOf(list))->duration(), quint32(4000 + CueListClip::kTailMs));
}

void CueListClip_Test::anEditInTheTreeRedrawsTheClip()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 3, { 2000, 6000, 9000 });
    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);

    QVERIFY(st->setCueTimecode(m_cues.at(1), 7000));
    QCOMPARE(item->tickX(m_cues.at(1)), item->xOf(7000));

    QVERIFY(st->rippleTimecode(m_cues.at(0), 3000));
    ShowFunction *sf = CueListClip::clipOf(m_show, chaserOf(list));
    QCOMPARE(sf->startTime(), quint32(5000));
    QCOMPARE(item->getStartTime(), quint32(5000));
    QVERIFY(qAbs(item->x() - (m_manager->m_showview->getPositionFromTime(5000) + 2)) <= 1);
    QCOMPARE(sf->duration(), quint32(12000 - 5000 + CueListClip::kTailMs));

    // A cue's time taken away: off the clip, counted as GO-only.
    QVERIFY(st->setCueTimecode(m_cues.at(2), -1));
    QCOMPARE(item->clipLayout().ticks.count(), 2);
    QCOMPARE(item->clipLayout().untimed, 1);
    QVERIFY(item->functionName().contains("GO-only"));

    // A tree step made in the Show Tree is not the timeline's to undo.
    QVERIFY(!m_manager->treeStepIsNewer());
}

void CueListClip_Test::aCueReadsItsNumberAndName()
{
    // Coup De Gras's numbering: show position . part . iteration.
    ShowTreeController *st = m_doc->showTree();
    st->setNumbering(m_prod, Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(m_prod, "Act 1");
    QList<quint32> ids;
    const QStringList numbers = { "0.0.11", "1.0.2", "2.0.1" };
    const QStringList names = { "Announcer", "Ahhs", "Bows" };
    const QList<int> times = { 1000, 12000, 24000 };
    for (int i = 0; i < numbers.count(); ++i)
    {
        const quint32 id = st->addCue(list, i - 1, names.at(i));
        Cue c = *st->cue(id);
        c.number = numbers.at(i);
        QVERIFY(st->setCue(c));
        QVERIFY(st->setCueTimecode(id, times.at(i)));
        ids << id;
    }
    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    auto labels = [item]() {
        QStringList out;
        for (const auto &l : item->tickLabels())
            out << l.first;
        return out;
    };
    QCOMPARE(labels().mid(0, 2), QStringList({ "0.0.11 Announcer", "1.0.2 Ahhs" }));
    QVERIFY(labels().at(2).startsWith(QStringLiteral("2.0.1")));

    // A rename reads at once.
    Cue c = *st->cue(ids.at(1));
    c.name = QStringLiteral("Ahhs (reprise)");
    QVERIFY(st->setCue(c));
    QCOMPARE(labels().at(1), QStringLiteral("1.0.2 Ahhs (reprise)"));

    // The tooltip over a label gives the whole "number name".
    const QRectF r = item->tickLabels().at(0).second;
    QGraphicsSceneHoverEvent hover(QEvent::GraphicsSceneHoverMove);
    hover.setPos(r.center());
    item->scene()->sendEvent(item, &hover);
    QVERIFY2(item->toolTip().contains(QStringLiteral("0.0.11 Announcer")), qPrintable(item->toolTip()));

    // Close together: the number first, then the name cut; never the name alone.
    QFont small = qApp->font();
    small.setPixelSize(10);
    const QFontMetrics fm(small);
    const qreal pxPerMs = (item->xOf(11000) - item->xOf(1000)) / 10000.0;
    QVERIFY(pxPerMs > 0);
    const qreal room = fm.horizontalAdvance(QStringLiteral("0.0.11 Ann")) + 6;   // a tick 3 px each side
    QVERIFY(st->setCueTimecode(ids.at(1), 1000 + qCeil(room / pxPerMs)));
    const QString first = labels().at(0);
    QVERIFY2(first.startsWith(QStringLiteral("0.0.11 ")) && first.endsWith(QChar(0x2026)), qPrintable(first));
    QVERIFY2(item->tickLabels().at(0).second.right() <= item->xOf(1000 + qCeil(room / pxPerMs)), qPrintable(first));
    // Closer still: the number alone, then nothing (the tooltip has it).
    QVERIFY(st->setCueTimecode(ids.at(1), 1000 + qCeil((fm.horizontalAdvance(QStringLiteral("0.0.11")) + 8) / pxPerMs)));
    QCOMPARE(labels().at(0), QStringLiteral("0.0.11"));

    // The rule, width by width.
    const QString num = QStringLiteral("1.0.2"), name = QStringLiteral("Ahhs and the long goodbye");
    const qreal full = fm.horizontalAdvance(num + QLatin1Char(' ') + name);
    QCOMPARE(CueListItem::tickLabel(fm, num, name, full), num + QLatin1Char(' ') + name);
    const QString cut = CueListItem::tickLabel(fm, num, name, fm.horizontalAdvance(num + QStringLiteral(" Ahhs")) + 2);
    QVERIFY2(cut.startsWith(num + QLatin1Char(' ')) && cut.endsWith(QChar(0x2026)) && cut.size() < full, qPrintable(cut));
    QVERIFY2(fm.horizontalAdvance(cut) <= fm.horizontalAdvance(num + QStringLiteral(" Ahhs")) + 2, qPrintable(cut));
    QCOMPARE(CueListItem::tickLabel(fm, num, name, fm.horizontalAdvance(num) + 2), num);
    QCOMPARE(CueListItem::tickLabel(fm, num, name, fm.horizontalAdvance(num) - 2), QString());
    QCOMPARE(CueListItem::tickLabel(fm, num, QString(), 200), num);
}

void CueListClip_Test::goCuesStandBetweenTheirNeighbours()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 5, { 1000, -1, -1, 41000, 45000 });
    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    QCOMPARE(item->clipLayout().ticks.count(), 3);
    QCOMPARE(item->clipLayout().goCues.count(), 2);
    QCOMPARE(item->clipLayout().untimed, 2);

    // Room for both: a pill each, in cue order, between the timed cues.
    QList<CueListItem::GoMarker> gos = item->goMarkers();
    QCOMPARE(gos.count(), 2);
    for (int i = 0; i < 2; ++i)
    {
        const CueListClip::GoCue &g = item->clipLayout().goCues.at(i);
        QCOMPARE(g.cue, m_cues.at(i + 1));
        QCOMPARE(gos.at(i).cues, QList<int>{ i });
        QVERIFY2(gos.at(i).text.startsWith(QStringLiteral("GO ") + g.number), qPrintable(gos.at(i).text));
    }
    QVERIFY(gos.at(0).rect.left() > item->tickX(m_cues.at(0)));
    QVERIFY(gos.at(0).rect.right() < gos.at(1).rect.left());
    QVERIFY(gos.at(1).rect.right() < item->tickX(m_cues.at(3)));

    // The tooltip says what it is.
    QGraphicsSceneHoverEvent hover(QEvent::GraphicsSceneHoverMove);
    hover.setPos(gos.at(0).rect.center());
    item->scene()->sendEvent(item, &hover);
    QVERIFY2(item->toolTip().contains(QStringLiteral("C2")) && item->toolTip().contains(QStringLiteral("waits for GO")),
             qPrintable(item->toolTip()));

    // A press on it grabs no tick, and gives it no time.
    QCOMPARE(item->tickAt(gos.at(0).rect.center()), -1);
    press(item, gos.at(0).rect.center().x(), gos.at(0).rect.center().y());
    QCOMPARE(st->cue(m_cues.at(1))->timecode, -1);
    QCOMPARE(st->cue(m_cues.at(2))->timecode, -1);

    // Closer: one pill for the two, then a dot; never nothing, never past a neighbour.
    item = clipItem();
    QFont small = qApp->font();
    small.setPixelSize(10);
    const QFontMetrics fm(small);
    const qreal pxPerMs = (item->xOf(11000) - item->xOf(1000)) / 10000.0;
    const QString both = QStringLiteral("GO \u00d72");
    QVERIFY(st->setCueTimecode(m_cues.at(3), 1000 + qCeil((fm.horizontalAdvance(both) + 22) / pxPerMs)));
    gos = item->goMarkers();
    QCOMPARE(gos.count(), 1);
    QCOMPARE(gos.at(0).text, both);
    QCOMPARE(gos.at(0).cues, QList<int>({ 0, 1 }));
    QVERIFY(gos.at(0).rect.left() > item->tickX(m_cues.at(0)));
    QVERIFY(gos.at(0).rect.right() < item->tickX(m_cues.at(3)));
    QVERIFY(st->setCueTimecode(m_cues.at(3), 1000 + qCeil(10 / pxPerMs)));
    QCOMPARE(item->goMarkers().count(), 1);
    QCOMPARE(item->goMarkers().at(0).text, QString());
    QVERIFY(!item->goMarkers().at(0).rect.isEmpty());

    // Given a time it is a tick, and the pill goes.
    QVERIFY(st->setCueTimecode(m_cues.at(3), 41000));
    QVERIFY(st->setCueTimecode(m_cues.at(1), 10000));
    QCOMPARE(item->goMarkers().count(), 1);
    QCOMPARE(item->clipLayout().goCues.at(0).cue, m_cues.at(2));
    QCOMPARE(item->clipLayout().goCues.at(0).from, 10000);
    QCOMPARE(item->clipLayout().goCues.at(0).to, 41000);

    // In a section with a start of its own it stays inside that section.
    st->setNumbering(m_prod, Numbering::ShowPartIteration);
    const QStringList numbers = { "1.0.1", "1.0.2", "2.0.1", "2.0.2", "2.0.3" };
    for (int i = 0; i < numbers.count(); ++i)
    {
        Cue c = *st->cue(m_cues.at(i));
        c.number = numbers.at(i);
        QVERIFY(st->setCue(c));
    }
    const QList<Section> secs = st->sections(list);
    QCOMPARE(secs.count(), 2);
    QVERIFY(st->setSectionStart(list, secs.at(1), 30000));
    const int timed = st->cue(m_cues.at(3))->timecode;
    QCOMPARE(item->clipLayout().goCues.at(0).from, 30000);
    QCOMPARE(item->clipLayout().goCues.at(0).to, timed);
    QVERIFY(item->goMarkers().at(0).rect.left() >= item->bandX(1));
}

void CueListClip_Test::goCuesBeforeTheFirstTimeAreHeldAtTheEdge()
{
    const quint32 list = makeList("Act 1", 5, { -1, -1, 5000, 45000, -1 });
    m_manager->slotFunctionDropped(chaserOf(list), 0, m_cuesTrack);
    CueListItem *item = clipItem();
    QVERIFY(item != nullptr);
    QCOMPARE(CueListClip::clipOf(m_show, chaserOf(list))->startTime(), quint32(5000));   // the clip starts at a time
    const QList<CueListItem::GoMarker> gos = item->goMarkers();
    QVERIFY(gos.count() >= 2);
    QVERIFY2(gos.first().text.startsWith(QChar(0x25C2)), qPrintable(gos.first().text));
    QVERIFY(gos.first().cues.contains(0));
    for (const CueListItem::GoMarker &m : gos)
        if (!m.cues.contains(2))
            QVERIFY(m.rect.right() <= item->tickX(m_cues.at(3)) / 2);
    // After the last timed cue: in the tail.
    QCOMPARE(gos.last().cues, QList<int>{ 2 });
    QVERIFY(gos.last().rect.left() > item->tickX(m_cues.at(3)));
    QVERIFY(gos.last().rect.right() <= item->boundingRect().right());

    // No cue timed: the clip says so, with no pills at made-up places.
    for (int i = 2; i < 4; ++i)
        QVERIFY(m_doc->showTree()->setCueTimecode(m_cues.at(i), -1));
    QCOMPARE(item->clipLayout().untimed, 5);
    QVERIFY(item->goMarkers().isEmpty());
}

/****************************************************************************
 * P2: the timeline's playhead is the list's clock
 ****************************************************************************/

void CueListClip_Test::playingTheShowFiresTheCuesAtTheirTimes()
{
    const ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 3);
    const quint32 chaser = chaserOf(list);
    m_manager->slotFunctionDropped(chaser, 200, m_cuesTrack);
    const CueList *l = st->cueList(list);
    QCOMPARE(l->cues.at(2).timecode, 200 + 2 * CueListClip::kSpacingMs);

    m_show->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 1000 && m_show->runningTime() < quint32(l->cues.at(2).timecode + 200); ++i)
        tick();
    QVERIFY(m_show->runningTime() >= quint32(l->cues.at(2).timecode));

    QList<Call> gos;
    for (const Call &c : m_calls)
        if (c.route == int(ShowControl::RouteTimecode))
            gos << c;
    QCOMPARE(gos.count(), 3);
    for (int i = 0; i < 3; ++i)
    {
        QCOMPARE(gos.at(i).cue, st->cueNumber(*l, i));
        QCOMPARE(gos.at(i).chaser, chaser);
        const qint64 late = gos.at(i).at - l->cues.at(i).timecode;
        QVERIFY2(late >= 0 && late <= 3 * qint64(MasterTimer::tick()),
                 qPrintable(QString("cue %1 at %2, timed %3").arg(i).arg(gos.at(i).at).arg(l->cues.at(i).timecode)));
    }
    QVERIFY(qobject_cast<Chaser *>(m_doc->function(chaser))->isRunning());   // GO started it
}

void CueListClip_Test::theGeneratedChaserStaysProtected()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", 2, { 3000, 6000 });
    const quint32 chaser = chaserOf(list);
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(chaser));
    m_manager->slotFunctionDropped(chaser, 0, m_cuesTrack);
    QVERIFY(clipItem() != nullptr);

    // Not following: playing past its cues starts nothing (the runner never
    // starts a clip's chaser, the lockstep never steps it).
    QVERIFY(st->setListFollowTimecode(list, false));
    m_show->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 1000 && m_show->runningTime() < 7000; ++i)
        tick();
    QVERIFY(m_show->runningTime() >= 7000);
    QVERIFY(!ch->isRunning());
    QVERIFY(m_calls.isEmpty());
    m_show->stop(FunctionParent::master());
    tick(5);

    // Another Show's playhead leaves a list clipped here alone.
    QVERIFY(st->setListFollowTimecode(list, true));
    Show *other = new Show(m_doc);
    other->setName("Song 2");
    other->setConfiguredDuration(10000);
    m_doc->addFunction(other);
    other->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 1000 && other->runningTime() < 7000; ++i)
        tick();
    QVERIFY(other->runningTime() >= 7000);
    QVERIFY(m_calls.isEmpty());
    other->stop(FunctionParent::master());
    tick(5);

    // An old chaser block of it (a show from before clips) still refuses
    // step edits: the tree's steps are the tree's (P0).
    Track *t = trackNamed(m_show, "Music");
    ShowFunction *block = t->createShowFunction(chaser);
    block->setStartTime(20000);
    m_manager->updateMultiTrackView();
    SequenceItem *seq = nullptr;
    for (ShowItem *it : m_manager->m_showview->m_items)
        if (SequenceItem *s = qobject_cast<SequenceItem *>(it))
            seq = s;
    QVERIFY(seq != nullptr);
    QVERIFY(seq->stepsLocked());
    QVERIFY(clipItem() != nullptr);     // the clip stays a clip
}

/****************************************************************************
 * Shots
 ****************************************************************************/

void CueListClip_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    ShowTreeController *st = m_doc->showTree();
    st->setNumbering(m_prod, Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(m_prod, "Everybody Scream");
    const QStringList numbers = { "1.0.1", "1.0.2", "1.0.3", "2.0.1", "2.0.2", "3.0.1", "3.0.2", "3.0.3" };
    const QStringList names = { "Pre-set", "Lights up", "Verse wash", "Chorus hit", "Strobe chase",
                                "Bridge", "Build", "Blackout" };
    const QList<int> times = { 1000, 3000, 7500, 14000, 18500, 26000, 29000, 34000 };
    QList<quint32> cues;
    for (int i = 0; i < numbers.count(); ++i)
    {
        const quint32 id = st->addCue(list, i - 1, names.at(i));
        Cue c = *st->cue(id);
        c.number = numbers.at(i);
        st->setCue(c);
        st->setCueTimecode(id, times.at(i));
        cues << id;
    }
    QList<Section> secs = st->sections(list);
    const QStringList songNames = { "Verse 1", "Chorus 1", "Bridge" };
    for (int i = 0; i < secs.count() && i < songNames.count(); ++i)
        st->setSectionName(list, secs.at(i), songNames.at(i));
    secs = st->sections(list);
    st->setSectionStart(list, secs.at(0), 500);
    st->setSectionStart(list, secs.at(1), 13000);
    st->setSectionStart(list, secs.at(2), 25000);
    st->convertToSectionTimes(list);
    st->setCueTimecodeAnchor(cues.at(4), true);
    makeList("Encore", 4);

    Audio *a = new Audio(m_doc);
    a->setName("Everybody Scream (song)");
    m_doc->addFunction(a);
    ShowFunction *song = trackNamed(m_show, "Music")->createShowFunction(a->id());
    song->setStartTime(0);
    song->setDuration(38000);
    m_manager->updateMultiTrackView();
    m_manager->slotFunctionDropped(chaserOf(list), 0, trackNamed(m_show, "Cues"));
    QVERIFY(clipItem() != nullptr);
    m_manager->setStatus(QString());

    static const QSize sizes[] = { QSize(1024, 640), QSize(1280, 800), QSize(1440, 900), QSize(1470, 956),
                                   QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        m_manager->resize(sz);
        m_manager->show();
        // the bar fits itself on the next turn of the loop (a queued fit
        // after the resize): shoot what a person sees, not the frame before
        for (int i = 0; i < 4; ++i)
        {
            QCoreApplication::processEvents();
            QTest::qWait(10);
        }
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(
            QString("cuelist-clip-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    QVERIFY(m_manager->m_funcTree->grab().save(QDir(dir).filePath("cuelist-sidepanel.png")));

    // Some cues left for GO: pills between the timed ones.
    for (int i : { 0, 3, 6 })
        st->setCueTimecode(cues.at(i), -1);
    m_manager->resize(1470, 956);
    QCoreApplication::processEvents();
    QTest::qWait(20);
    QVERIFY(m_manager->grab().save(QDir(dir).filePath("cuelist-clip-go-cues.png")));
}

QTEST_MAIN(CueListClip_Test)
