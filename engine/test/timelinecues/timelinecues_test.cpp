/*
  Q Light Controller Plus - Test Unit
  timelinecues_test.cpp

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
#include <QBuffer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "../common/stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private
#include "timelinecues.h"
#include "timecodecues.h"
#include "timecodesource.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "showcontrol.h"
#include "functionparent.h"
#include "chaser.h"
#include "show.h"
#include "doc.h"
#include "timelinecues_test.h"

using namespace ShowTree;

void TimelineCues_Test::init()
{
    m_doc = new Doc(this);
    m_calls.clear();
    m_cues.clear();
    m_list = invalidId();
    // Every run() lands here, in order; then it is carried out.
    m_doc->showControl()->setRunHandler([this](const ShowControl::Request &r, ShowControl::Route route) {
        m_calls << Call{ r.cue, r.chaser, int(route), int(r.command) };
        return m_doc->showControl()->execute(r);
    });
    QVERIFY(m_doc->timelineCues() != nullptr);
}

void TimelineCues_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    delete m_doc;
    m_doc = nullptr;
}

Show *TimelineCues_Test::makeShow(const QString &name, quint32 durationMs)
{
    Show *show = new Show(m_doc);
    show->setName(name);
    show->setConfiguredDuration(durationMs);
    m_doc->addFunction(show);
    return show;
}

quint32 TimelineCues_Test::makeList(int cues, const QList<int> &timesMs, bool timeline, bool follow)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->productions().isEmpty() ? st->addProduction("P") : st->productions().first().id;
    const quint32 list = st->addCueList(prod, "L");
    m_cues.clear();
    for (int i = 0; i < cues; ++i)
    {
        m_cues << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
        if (i < timesMs.size() && timesMs.at(i) >= 0)
            st->setCueTimecode(m_cues.last(), timesMs.at(i));
    }
    if (timeline)
        st->setListTimecodeClock(list, TimecodeClock::Timeline);
    if (follow)
        st->setListFollowTimecode(list, true);
    m_list = list;
    return list;
}

void TimelineCues_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        QCoreApplication::processEvents();
        m_doc->masterTimer()->timerTick();
        QCoreApplication::processEvents();      // the queued starts, steps and playhead
    }
}

template <typename F> bool TimelineCues_Test::tickUntil(F done, int limit)
{
    for (int i = 0; i < limit; ++i)
    {
        if (done())
            return true;
        tick();
    }
    return done();
}

void TimelineCues_Test::go()
{
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = m_doc->showTree()->cueList(m_list)->chaser;
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteKey));
    tick(2);                                    // the step taken, its action done
}

int TimelineCues_Test::timecodeCalls() const
{
    int n = 0;
    for (const Call &c : m_calls)
        n += c.route == int(ShowControl::RouteTimecode) ? 1 : 0;
    return n;
}

/* The timeline's clock: timed cues fire at their times, untimed ones wait
   for GO; the incoming timecode does nothing to it, and the timeline
   nothing to a list on the incoming timecode. */
void TimelineCues_Test::aListFollowsTheTimelinesPlayhead()
{
    const quint32 list = makeList(3, { -1, 300, 600 });
    const ShowTreeController *st = m_doc->showTree();
    TimecodeCues *clock = m_doc->timelineCues()->clock();
    QCOMPARE(int(clock->clock()), int(TimecodeClock::Timeline));
    QVERIFY(clock->anyFollowing());
    QVERIFY(!m_doc->timecodeCues()->anyFollowing());    // the incoming one has none

    clock->feed(0);
    clock->feed(200);
    QVERIFY(m_calls.isEmpty());                         // cue 1 has no time: GO only
    clock->feed(300);
    QCOMPARE(m_calls.size(), 1);
    QCOMPARE(m_calls.at(0).cue, st->cueNumber(*st->cueList(list), 1));
    QCOMPARE(m_calls.at(0).route, int(ShowControl::RouteTimecode));
    clock->feed(700);
    QCOMPARE(m_calls.size(), 2);
    QCOMPARE(m_calls.at(1).cue, st->cueNumber(*st->cueList(list), 2));

    // The same rules: a jump back re-arms, nothing fires for the jump.
    clock->feed(100);
    QCOMPARE(m_calls.size(), 2);
    clock->feed(320);
    QCOMPARE(m_calls.size(), 3);

    // The incoming timecode leaves a timeline list alone.
    m_doc->timecodeSource()->updateTimeCode(0, 0, 30);
    m_doc->timecodeSource()->updateTimeCode(0, 650, 30);
    QCOMPARE(m_calls.size(), 3);

    // And a list on the incoming timecode is left alone by the timeline.
    m_calls.clear();
    QVERIFY(m_doc->showTree()->setListTimecodeClock(list, TimecodeClock::Incoming));
    QVERIFY(!clock->anyFollowing());
    clock->feed(0);
    clock->feed(900);
    QVERIFY(m_calls.isEmpty());
    m_doc->timecodeSource()->updateTimeCode(0, 100, 30);    // back: re-armed
    m_doc->timecodeSource()->updateTimeCode(0, 400, 30);    // past cue 2's 300
    QCOMPARE(m_calls.size(), 1);
}

/* A Show playing: its playhead reaches the list (queued from the timer, as
   the Shows tab gets it), and stopping it leaves the list waiting. */
void TimelineCues_Test::aPlayingShowIsTheListsTimecode()
{
    Show *show = makeShow("Main", 2000);
    makeList(3, { -1, 100, 400 });
    TimelineCues *tl = m_doc->timelineCues();
    QVERIFY(!tl->feeding());
    QVERIFY(tl->play(show, 0));
    QVERIFY(tickUntil([&]() { return tl->playing(); }));
    QVERIFY(tl->feeding());
    QCOMPARE(tl->show(), show);
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 500; }));
    QCOMPARE(timecodeCalls(), 2);                       // cues 2 and 3; cue 1 waits for GO
    QCOMPARE(m_calls.at(0).cue, m_doc->showTree()->cueNumber(*m_doc->showTree()->cueList(m_list), 1));
    QVERIFY(tl->stop());
    QVERIFY(tickUntil([&]() { return !show->isRunning(); }));
    QVERIFY(!tl->playing());
    QVERIFY(!tl->feeding());                            // nothing connected per tick
    tick(20);
    QCOMPARE(timecodeCalls(), 2);
}

void TimelineCues_Test::aStoppedListWaitsWhileTheTimelinePlays()
{
    Show *show = makeShow("Main", 8000);
    makeList(5, { 100, 1000, 2000, 3000, 4000 });
    TimelineCues *tl = m_doc->timelineCues();
    ShowControl *sc = m_doc->showControl();
    const quint32 ch = m_doc->showTree()->cueList(m_list)->chaser;
    m_doc->setMode(Doc::Operate);
    QVERIFY(tl->play(show, 0));
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 500; }));
    QCOMPARE(timecodeCalls(), 1);

    ShowControl::Request r;
    r.command = ShowControl::Stop;
    r.chaser = ch;
    QVERIFY(sc->run(r, ShowControl::RouteKey));
    const QString said = tl->handOffText(ch);
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 1500; }));
    QCOMPARE(timecodeCalls(), 1);                       // cue 2's time went by
    QVERIFY2(said.endsWith("waits for GO"), qPrintable(said));
    QVERIFY(tl->playing());
    go();                                               // by hand
    QVERIFY(!tl->handOffText(ch).contains("waits for GO"));
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 2500; }));
    QCOMPARE(timecodeCalls(), 2);                       // cue 3, by the timeline

    // Stop All stops the timeline too; played again by hand, its cues play.
    r.command = ShowControl::AllOff;
    QVERIFY(sc->run(r, ShowControl::RouteKey));
    QVERIFY(tickUntil([&]() { return !show->isRunning(); }));
    QVERIFY(sc->timecodeWaits(ch));
    QVERIFY(tl->play(show, 2800));
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 3200; }));
    QVERIFY(!sc->timecodeWaits(ch));
    QCOMPARE(timecodeCalls(), 3);
    m_doc->setMode(Doc::Design);
}

/* A cue's Play / Jump / Stop, done as GO reaches it. */
void TimelineCues_Test::cueActionsPlayStopAndJump()
{
    Show *show = makeShow("Main", 3000);
    show->setMarker(200, 800, "Song 1");
    show->setMarker(1200, 1800, "Finale");
    makeList(4, {}, false, false);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Play, invalidId(), "Song 1"));
    QVERIFY(st->setCueTimelineAction(m_cues[1], TimelineAction::Jump, invalidId(), "Finale"));
    QVERIFY(st->setCueTimelineAction(m_cues[2], TimelineAction::Stop));
    QVERIFY(st->setCueTimelineAction(m_cues[3], TimelineAction::Jump, show->id(), "Song 1"));

    go();                                               // cue 1: plays from Song 1
    QVERIFY(tickUntil([&]() { return show->isRunning(); }));
    QCOMPARE(show->elapsed(), quint32(200));            // started at the marker
    QVERIFY(show->runningTime() >= 200 && show->runningTime() < 800);
    go();                                               // cue 2: jumps to Finale, playing on
    QVERIFY(tickUntil([&]() { return show->runningTime() >= 1200; }, 10));
    QVERIFY(show->isRunning());
    go();                                               // cue 3: stops it
    QVERIFY(tickUntil([&]() { return !show->isRunning(); }, 10));
    go();                                               // cue 4: a stopped timeline plays from the marker
    QVERIFY(tickUntil([&]() { return show->isRunning(); }, 10));
    QCOMPARE(show->elapsed(), quint32(200));
}

/* Play names its Show and time; a running one moves and plays on. */
void TimelineCues_Test::aPlayCueHonoursItsPlace()
{
    Show *a = makeShow("Warm-up", 3000);
    Show *b = makeShow("Main", 5000);
    b->setMarker(1000, 2000, "Verse");
    makeList(3, {}, false, false);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Play, a->id(), "0:01.5"));
    QVERIFY(st->setCueTimelineAction(m_cues[1], TimelineAction::Play, b->id(), "Verse"));
    QVERIFY(st->setCueTimelineAction(m_cues[2], TimelineAction::Play, b->id(), "00:00:03:00"));
    go();
    QVERIFY(tickUntil([&]() { return a->isRunning(); }, 10));
    QCOMPARE(a->elapsed(), quint32(1500));
    go();                                               // another Show: one timeline at a time
    QVERIFY(tickUntil([&]() { return b->isRunning() && !a->isRunning(); }, 20));
    QCOMPARE(b->elapsed(), quint32(1000));
    QCOMPARE(m_doc->timelineCues()->show(), b);
    go();                                               // b plays: its playhead moves there
    QVERIFY(tickUntil([&]() { return b->runningTime() >= 3000; }, 10));
}

/* A place the Show doesn't have: said, and nothing plays. */
void TimelineCues_Test::aBadPlaceIsSaidNotPlayed()
{
    Show *show = makeShow("Main", 3000);
    makeList(2, {}, false, false);
    QVERIFY(m_doc->showTree()->setCueTimelineAction(m_cues[0], TimelineAction::Play, invalidId(), "Nowhere"));
    QStringList said;
    connect(m_doc->showControl(), &ShowControl::commandHandled, this,
            [&said](const QString &line, bool) { said << line; });
    go();
    tick(5);
    QVERIFY(!show->isRunning());
    QVERIFY2(!said.isEmpty() && said.last().contains("Nowhere"), qPrintable(said.join(" | ")));
}

/* His case (Dance Hysteria): a hand-cued opening, the music's Show timeline
   takes over, hand cues for the a cappella, the timeline takes over again to
   the end of the show. */
void TimelineCues_Test::theDanceHysteriaRunEndToEnd()
{
    Show *show = makeShow("Dance Hysteria", 2400);
    show->setMarker(200, 1000, "Song 1");
    show->setMarker(1000, 1400, "A cappella");
    show->setMarker(1400, 2400, "Finale");
    //                 1   2   3   4    5    6    7     8   9   10   11    12
    makeList(12, { -1, -1, -1, -1, 400, 700, 1000, -1, -1, -1, 1600, 2000 });
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[3], TimelineAction::Play, invalidId(), "Song 1"));
    QVERIFY(st->setCueTimelineAction(m_cues[6], TimelineAction::Stop));
    QVERIFY(st->setCueTimelineAction(m_cues[9], TimelineAction::Jump, invalidId(), "Finale"));
    const CueList *l = st->cueList(m_list);
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(l->chaser));
    QVERIFY(ch != nullptr);
    TimelineCues *tl = m_doc->timelineCues();
    auto number = [&](int i) { return st->cueNumber(*st->cueList(m_list), i); };

    // The opening by hand: three GOs, the timeline never moves.
    go();
    go();
    go();
    QCOMPARE(ch->currentStepIndex(), 2);
    QVERIFY(!show->isRunning());
    QCOMPARE(tl->handOffText(l->chaser), QString("Waiting for GO — the timeline is stopped"));

    // Cue 4 plays the timeline from Song 1; cues 5 and 6 go on at their times,
    // and cue 7 (at the a cappella) stops it.
    go();
    QVERIFY(tickUntil([&]() { return show->isRunning(); }, 10));
    QCOMPARE(show->elapsed(), quint32(200));
    QVERIFY(tickUntil([&]() { return timecodeCalls() >= 3 && !show->isRunning(); }));
    QCOMPARE(timecodeCalls(), 3);
    QStringList timed;
    for (const Call &c : m_calls)
        if (c.route == int(ShowControl::RouteTimecode))
            timed << c.cue;
    QCOMPARE(timed, QStringList({ number(4), number(5), number(6) }));
    QVERIFY(tickUntil([&]() { return ch->currentStepIndex() == 6; }, 5));

    // The a cappella by hand: two GOs, nothing timed fires meanwhile.
    tick(30);
    QCOMPARE(timecodeCalls(), 3);
    QVERIFY(tl->handOffText(l->chaser).startsWith("Waiting for GO"));
    go();
    go();
    QCOMPARE(ch->currentStepIndex(), 8);
    QVERIFY(!show->isRunning());

    // Cue 10 jumps to the Finale (stopped: it plays from there) and the
    // timeline runs the show out: cues 11 and 12 at their times.
    go();
    QVERIFY(tickUntil([&]() { return show->isRunning(); }, 10));
    QCOMPARE(show->elapsed(), quint32(1400));
    QVERIFY(tl->handOffText(l->chaser).startsWith("Timeline: Finale"));
    QVERIFY(tickUntil([&]() { return !show->isRunning(); }));      // the end of the show
    QCOMPARE(timecodeCalls(), 5);
    timed.clear();
    for (const Call &c : m_calls)
        if (c.route == int(ShowControl::RouteTimecode))
            timed << c.cue;
    QCOMPARE(timed, QStringList({ number(4), number(5), number(6), number(10), number(11) }));
    QVERIFY(tickUntil([&]() { return ch->currentStepIndex() == 11; }, 5));
    QVERIFY(tl->handOffText(l->chaser).startsWith("Waiting for GO"));
}

void TimelineCues_Test::handOffTextFollowsTheTimeline()
{
    Show *show = makeShow("Main", 30000);
    show->setMarker(0, 10000, "Song 1");
    makeList(2, { -1, 9000 });
    TimelineCues *tl = m_doc->timelineCues();
    const quint32 ch = m_doc->showTree()->cueList(m_list)->chaser;
    QVERIFY(tl->follows(ch));
    QCOMPARE(tl->handOffText(ch), QString("Waiting for GO — the timeline is stopped"));
    QVERIFY(tl->play(show, 1000));
    QVERIFY(tickUntil([&]() { return tl->playing() && tl->position() >= 1000; }, 10));
    const QString text = tl->handOffText(ch);
    QVERIFY2(text.startsWith("Timeline: Song 1 ▸ 0:01") && text.contains("next timed cue")
             && text.contains("in 8 s"), qPrintable(text));
    // A list that doesn't follow the timeline says nothing.
    QVERIFY(m_doc->showTree()->setListTimecodeClock(m_list, TimecodeClock::Incoming));
    QVERIFY(!tl->follows(ch));
    QVERIFY(tl->handOffText(ch).isEmpty());
}

void TimelineCues_Test::eachActionIsOneUndoStep()
{
    makeList(2, {}, false, false);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Play, invalidId(), "Song 1"));
    QVERIFY(!st->setCueTimelineAction(m_cues[0], TimelineAction::Play, invalidId(), "Song 1"));   // same: no step
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Stop));
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString());
    QVERIFY(st->undo());
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::Play));
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString("Song 1"));
    QVERIFY(st->undo());
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::None));
    QVERIFY(st->setListTimecodeClock(m_list, TimecodeClock::Timeline));
    QVERIFY(st->undo());
    QCOMPARE(int(st->cueList(m_list)->timecodeClock), int(TimecodeClock::Incoming));
}

void TimelineCues_Test::commandLineWords()
{
    Show *show = makeShow("Main Show", 120000);
    show->setMarker(5000, 60000, "Song 1");
    show->setMarker(90000, 120000, "Finale");
    makeList(2, {}, false, false);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->productions().first().id;
    ctx.list = m_list;
    ctx.cue = m_cues[0];
    auto run = [&](const QString &line) {
        const ShowTreeCommand::Result r = cmd.run(line, ctx);
        return r;
    };
    const Cue *c = st->cue(m_cues[0]);

    ShowTreeCommand::Result r = run("timeline play from \"Song 1\"");
    QVERIFY2(r.ok, qPrintable(r.message));
    c = st->cue(m_cues[0]);
    QCOMPARE(int(c->timelineAction), int(TimelineAction::Play));
    QCOMPARE(c->timelineAt, QString("Song 1"));
    QCOMPARE(c->timelineShow, invalidId());
    QVERIFY(run("undo").ok);                            // one step
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::None));

    r = run("timeline play \"Main Show\" from 1:23");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->cue(m_cues[0])->timelineShow, show->id());
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString("1:23"));
    r = run("timeline play Song 1");                    // not a Show: a place
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString("Song 1"));

    r = run("timeline jump Finale");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::Jump));
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString("Finale"));
    r = run("timeline jump Nowhere");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("Nowhere"), qPrintable(r.message));
    QCOMPARE(st->cue(m_cues[0])->timelineAt, QString("Finale"));    // unchanged
    QVERIFY(!run("timeline jump").ok);

    r = run("timeline stop");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::Stop));
    r = run("timeline none");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(int(st->cue(m_cues[0])->timelineAction), int(TimelineAction::None));

    // The list follows the Show timeline: both settings, one undo step.
    r = run("timeline follow");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(st->cueList(m_list)->followTimecode);
    QCOMPARE(int(st->cueList(m_list)->timecodeClock), int(TimecodeClock::Timeline));
    QVERIFY(run("undo").ok);
    QVERIFY(!st->cueList(m_list)->followTimecode);
    QCOMPARE(int(st->cueList(m_list)->timecodeClock), int(TimecodeClock::Incoming));

    QVERIFY(!run("timeline rewind").ok);
    QVERIFY(ShowTreeCommand::word("timeline") != nullptr);
    QStringList next;
    QVERIFY(cmd.candidates("timeline ", ctx, &next));
    QVERIFY(next.contains("play") && next.contains("jump") && next.contains("stop"));
    QVERIFY(cmd.candidates("timeline jump ", ctx, &next));
    QVERIFY2(next.contains("Finale"), qPrintable(next.join(",")));
}

namespace
{
QByteArray engineXml(Doc *doc)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    doc->saveXML(&w);
    w.writeEndDocument();
    return xml;
}

Doc *loaded(const QByteArray &xml, QObject *parent)
{
    Doc *other = new Doc(parent);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    if (!other->loadXML(r, false))
    {
        delete other;
        return nullptr;
    }
    return other;
}
}

void TimelineCues_Test::saveAndLoad()
{
    Show *show = makeShow("Main", 3000);
    makeList(3, { -1, 1000, -1 });
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Play, show->id(), "Song 1"));
    QVERIFY(st->setCueTimelineAction(m_cues[2], TimelineAction::Jump, invalidId(), "1:23"));
    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains("TimecodeFrom=\"Timeline\""));
    QVERIFY(xml.contains("Timeline=\"Play\""));
    QVERIFY(xml.contains("TimelineAt=\"Song 1\""));

    Doc *other = loaded(xml, this);
    QVERIFY(other != nullptr);
    const CueList *l = other->showTree()->cueList(m_list);
    QVERIFY(l != nullptr);
    QVERIFY(l->followTimecode);
    QCOMPARE(int(l->timecodeClock), int(TimecodeClock::Timeline));
    QCOMPARE(int(l->cues.at(0).timelineAction), int(TimelineAction::Play));
    QCOMPARE(l->cues.at(0).timelineShow, show->id());
    QCOMPARE(l->cues.at(0).timelineAt, QString("Song 1"));
    QCOMPARE(int(l->cues.at(1).timelineAction), int(TimelineAction::None));
    QCOMPARE(l->cues.at(1).timecode, 1000);
    QCOMPARE(int(l->cues.at(2).timelineAction), int(TimelineAction::Jump));
    QCOMPARE(l->cues.at(2).timelineShow, invalidId());
    QCOMPARE(l->cues.at(2).timelineAt, QString("1:23"));
    // And it saves them again.
    const QByteArray again = engineXml(other);
    QVERIFY(again.contains("TimecodeFrom=\"Timeline\"") && again.contains("Timeline=\"Jump\"")
            && again.contains("TimelineAt=\"1:23\""));
    delete other;

    // A show with none of it writes none of it.
    m_doc->showTree()->setCueTimelineAction(m_cues[0], TimelineAction::None);
    m_doc->showTree()->setCueTimelineAction(m_cues[2], TimelineAction::None);
    m_doc->showTree()->setListTimecodeClock(m_list, TimecodeClock::Incoming);
    const QByteArray plain = engineXml(m_doc);
    QVERIFY(!plain.contains("TimecodeFrom") && !plain.contains("Timeline=") && !plain.contains("TimelineAt"));
}

/* An older build reads what it knows and drops the rest: the list it sees
   follows the incoming timecode (with none coming in it waits for GO), and
   its cues are the same cues. What it saves back loads here as a plain
   list again; a word this build doesn't know is no action. */
void TimelineCues_Test::anOlderBuildIgnoresTheNewAttributes()
{
    Show *show = makeShow("Main", 3000);
    makeList(3, { -1, 1000, 2000 });
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCueTimelineAction(m_cues[0], TimelineAction::Play, show->id(), "Song 1"));
    QByteArray xml = engineXml(m_doc);
    // Every attribute an older build knew is still there, as it was.
    QVERIFY(xml.contains("FollowTimecode=\"1\""));
    QVERIFY(xml.contains("Timecode=\"1000\"") && xml.contains("Timecode=\"2000\""));

    // What an older build writes back: the new attributes gone.
    QByteArray old = xml;
    old.replace(" TimecodeFrom=\"Timeline\"", "");
    old.replace(" Timeline=\"Play\"", "");
    old.replace(QByteArray(" TimelineShow=\"") + QByteArray::number(show->id()) + "\"", "");
    old.replace(" TimelineAt=\"Song 1\"", "");
    QVERIFY(!old.contains("Timeline"));
    Doc *other = loaded(old, this);
    QVERIFY(other != nullptr);
    const CueList *l = other->showTree()->cueList(m_list);
    QVERIFY(l != nullptr && l->followTimecode);
    QCOMPARE(int(l->timecodeClock), int(TimecodeClock::Incoming));
    QCOMPARE(l->cues.size(), 3);
    QCOMPARE(int(l->cues.at(0).timelineAction), int(TimelineAction::None));
    QCOMPARE(l->cues.at(1).timecode, 1000);
    QCOMPARE(l->cues.at(2).timecode, 2000);
    delete other;

    // A newer build's word this one doesn't know: no action, the rest loads.
    QByteArray newer = xml;
    newer.replace("Timeline=\"Play\"", "Timeline=\"Rewind\"");
    other = loaded(newer, this);
    QVERIFY(other != nullptr);
    l = other->showTree()->cueList(m_list);
    QCOMPARE(int(l->cues.at(0).timelineAction), int(TimelineAction::None));
    QCOMPARE(l->cues.at(1).timecode, 1000);
    delete other;
}

void TimelineCues_Test::placesAndTimes()
{
    Show *show = makeShow("Main", 600000);
    show->setMarker(5000, 60000, "Song 1");
    quint32 ms = 0;
    QString why;
    QVERIFY(TimelineCues::resolvePlace(show, QString(), &ms));
    QCOMPARE(ms, 0u);
    QVERIFY(TimelineCues::resolvePlace(show, "song 1", &ms));        // a marker, any case
    QCOMPARE(ms, 5000u);
    QVERIFY(TimelineCues::resolvePlace(show, "1:23", &ms));
    QCOMPARE(ms, 83000u);
    QVERIFY(TimelineCues::resolvePlace(show, "1:23.5", &ms));
    QCOMPARE(ms, 83500u);
    QVERIFY(TimelineCues::resolvePlace(show, "83", &ms));
    QCOMPARE(ms, 83000u);
    QVERIFY(TimelineCues::resolvePlace(show, "1:01:23", &ms));
    QCOMPARE(ms, 3683000u);
    QVERIFY(TimelineCues::resolvePlace(show, "00:01:23:15", &ms));
    QCOMPARE(ms, 83500u);
    QVERIFY(!TimelineCues::resolvePlace(show, "1:75", &ms, &why));
    QVERIFY(!TimelineCues::resolvePlace(show, "Bridge", &ms, &why));
    QVERIFY(why.contains("Bridge"));
    QCOMPARE(TimelineCues::placeAt(show, 6000), QString("Song 1"));
    QVERIFY(TimelineCues::placeAt(show, 1000).isEmpty());
    QCOMPARE(TimelineCues::formatTime(83500), QString("1:23"));
    QCOMPARE(TimelineCues::formatTime(3683000), QString("1:01:23"));
}

QTEST_MAIN(TimelineCues_Test)
