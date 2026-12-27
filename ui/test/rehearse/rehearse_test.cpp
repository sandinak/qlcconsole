/*
  Q Light Controller Plus - Unit test
  rehearse_test.cpp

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
#include "rehearsebar.h"
#undef private
#undef protected

#include <QTemporaryDir>
#include <QToolButton>
#include <QMenu>
#include <QTableWidget>
#include <QPushButton>
#include <QShortcut>
#include <QAction>
#include <QLabel>
#include <QFile>
#include <QDir>
#include <QThread>
#include <QAtomicInt>

#include "rehearse_test.h"
#include "showtreecontroller.h"
#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "operatorvoice.h"
#include "videoprovider.h"
#include "showcontrol.h"
#include "showfunction.h"
#include "mastertimer.h"
#include "rehearsal.h"
#include "rehearsalrun.h"
#include "outputrulekeeper.h"
#include "programmercontroller.h"
#include "chaser.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

static const QStringList kNames = { "House to half", "Witch Appears", "Lightning" };
static const QList<int> kTimes = { 4000, 9000, 15000 };

void Rehearse_Test::initTestCase()
{
    static QTemporaryDir home;
    QVERIFY(home.isValid());
    qputenv("HOME", home.path().toLocal8Bit());
    QCoreApplication::setOrganizationName(QStringLiteral("rehearse_test"));
}

void Rehearse_Test::init()
{
    m_doc = new Doc(this);
    m_handled = 0;
    // Every command that gets past Rehearse lands here, as the App's would.
    m_doc->showControl()->setRunHandler([this](const ShowControl::Request &r, ShowControl::Route) {
        ++m_handled;
        return m_doc->showControl()->execute(r);
    });

    m_show = new Show(m_doc);
    m_show->setName("Macbeth Act 1");
    m_doc->addFunction(m_show);
    Track *music = new Track();
    music->setName("Music");
    m_show->addTrack(music);
    m_cuesTrack = new Track();
    m_cuesTrack->setName("Cues");
    m_show->addTrack(m_cuesTrack);

    m_prod = m_doc->showTree()->addProduction("Macbeth");
    m_manager = new ShowManager(nullptr, m_doc);
    m_manager->updateShowsCombo();
    QCOMPARE(m_manager->m_show, m_show);
}

void Rehearse_Test::cleanup()
{
    if (m_manager->rehearsal() != nullptr)
        m_manager->endRehearsal(false);
    if (m_manager->rehearseReport() != nullptr)
        delete m_manager->rehearseReport();
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    delete m_manager;
    m_manager = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

quint32 Rehearse_Test::makeList(const QString &name, const QStringList &names, const QList<int> &timesMs)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(m_prod, name);
    m_cues.clear();
    for (int i = 0; i < names.count(); ++i)
    {
        m_cues << st->addCue(list, i - 1, names.at(i));
        if (i < timesMs.size() && timesMs.at(i) >= 0)
            st->setCueTimecode(m_cues.last(), timesMs.at(i));
    }
    st->clearUndo();
    return list;
}

quint32 Rehearse_Test::chaserOf(quint32 list) const
{
    return m_doc->showTree()->cueList(list)->chaser;
}

void Rehearse_Test::clip(quint32 list, Track *track)
{
    m_manager->slotFunctionDropped(chaserOf(list), 0, track != nullptr ? track : m_cuesTrack);
    m_manager->setStatus(QString());
}

void Rehearse_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        QCoreApplication::processEvents();
        m_doc->masterTimer()->timerTick();
        QCoreApplication::processEvents();
    }
}

/****************************************************************************
 * The calls
 ****************************************************************************/

void Rehearse_Test::theCallsAreTheClipsCues()
{
    const quint32 list = makeList("Act 1", kNames + QStringList({ "Skipped", "Untimed" }),
                                  kTimes + QList<int>({ 20000, -1 }));
    // A list on no track is not called.
    QVERIFY(Rehearsal::callsOf(m_doc, m_show).isEmpty());

    ShowTreeController *st = m_doc->showTree();
    Cue skipped = *st->cue(m_cues.at(3));
    skipped.skip = true;
    QVERIFY(st->setCue(skipped));
    // Listed out of order in time: the calls come in time order.
    st->setCueTimecode(m_cues.at(0), 12000);
    clip(list);

    const QList<Rehearsal::Call> calls = Rehearsal::callsOf(m_doc, m_show);
    QCOMPARE(calls.count(), 3);
    QCOMPARE(calls.at(0).name, QString("Witch Appears"));
    QCOMPARE(calls.at(0).ms, 9000);
    QCOMPARE(calls.at(1).name, QString("House to half"));
    QCOMPARE(calls.at(1).ms, 12000);
    QCOMPARE(calls.at(2).name, QString("Lightning"));
    QCOMPARE(calls.at(0).chaser, chaserOf(list));
    QCOMPARE(calls.at(0).listName, QString("Act 1"));
    QCOMPARE(calls.at(0).number, st->cueNumber(*st->cueList(list), 1));
    QCOMPARE(Rehearsal::standbyText(calls.at(0)), QString("Standby %1 Witch Appears").arg(calls.at(0).number));
    QCOMPARE(Rehearsal::goText(calls.at(0)), QString("GO %1").arg(calls.at(0).number));

    // A track filter (the seam for Train tracks, Q444 B) picks the tracks.
    QVERIFY(Rehearsal::callsOf(m_doc, m_show, [](const Track *t) { return t->name() == "Music"; }).isEmpty());
    QCOMPARE(Rehearsal::callsOf(m_doc, m_show, [](const Track *t) { return t->name() == "Cues"; }).count(), 3);
}

void Rehearse_Test::trainTracksAreTheOnesCalled()
{
    clip(makeList("Act 1", kNames, kTimes));
    Track *train = new Track();
    train->setName("Practice");
    m_show->addTrack(train);
    m_manager->updateMultiTrackView();
    clip(makeList("Act 2", { "Storm" }, { 2000 }), train);
    // No Train track: every clip is called.
    QCOMPARE(Rehearsal::callsOf(m_doc, m_show, ShowManager::rehearsalFilter(m_show)).count(), 4);

    train->setPlayMode(Track::PlayTrain);
    const QList<Rehearsal::Call> calls = Rehearsal::callsOf(m_doc, m_show, ShowManager::rehearsalFilter(m_show));
    QCOMPARE(calls.count(), 1);
    QCOMPARE(calls.at(0).name, QString("Storm"));
    QVERIFY(m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    QCOMPARE(m_manager->rehearsal()->calls().count(), 1);
    QCOMPARE(m_manager->rehearsal()->listNames(), QString("Act 2"));
    m_manager->endRehearsal(false);
}

void Rehearse_Test::standbyThenGoThenMissed()
{
    clip(makeList("Act 1", kNames, kTimes));
    Rehearsal r(m_doc, m_show, "Sam");
    TeachingSettings::Rehearse s;
    s.standbyMs = 3000;
    s.missedMs = 2000;
    r.setSettings(s);
    QSignalSpy standby(&r, &Rehearsal::standby);
    QSignalSpy go(&r, &Rehearsal::goCalled);
    QSignalSpy scored(&r, &Rehearsal::scored);
    QVERIFY(r.begin(0));

    r.position(500);
    QCOMPARE(standby.count(), 0);
    r.position(1000);                   // 3 s before 4.0
    QCOMPARE(standby.count(), 1);
    QCOMPARE(standby.at(0).at(0).toInt(), 0);
    QCOMPARE(r.current(), 0);
    QCOMPARE(go.count(), 0);
    r.position(4000);
    QCOMPARE(go.count(), 1);
    r.position(5900);                   // still inside the miss window
    QCOMPARE(scored.count(), 0);
    r.position(6100);                   // 2.1 s late, no GO: missed
    QCOMPARE(scored.count(), 1);
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::Missed);
    QCOMPARE(standby.count(), 2);       // 9.0's standby came at 6.0
    QCOMPARE(r.current(), 1);

    // Ended part-way: a cue whose time passed is missed, one not reached is not.
    r.position(9500);
    r.end();
    QCOMPARE(r.calls().at(1).outcome, Rehearsal::Missed);
    QCOMPARE(r.calls().at(2).outcome, Rehearsal::NotReached);
    QVERIFY(!r.active());

    // From a later playhead: the cues before it are not reached, not missed.
    Rehearsal later(m_doc, m_show, "Sam");
    QVERIFY(later.begin(10000));
    QCOMPARE(later.calls().at(0).outcome, Rehearsal::NotReached);
    QCOMPARE(later.next(), 2);
    later.end();
}

void Rehearse_Test::eachGoIsScored()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    clip(list);
    Rehearsal r(m_doc, m_show, "Sam");
    TeachingSettings::Rehearse s;                       // on time within 0.5 s, missed after 2 s
    s.standbyMs = 2000;
    r.setSettings(s);
    QVERIFY(r.begin(0));
    ShowControl *sc = m_doc->showControl();
    const ShowControl::Request go = { ShowControl::Go, QString(), QString() };

    // Nothing on standby yet: a stray GO, counted.
    r.position(500);
    QVERIFY(sc->run(go, ShowControl::RouteKey));
    QCOMPARE(r.strays(), 1);
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::Pending);

    // A key, 0.3 s after 4.0: on time.
    r.position(4300);
    QVERIFY(sc->run(go, ShowControl::RouteKey));
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::OnTime);
    QCOMPARE(r.calls().at(0).offMs, 300);

    // A pad's GO, naming the list by its chaser, 1.2 s before 9.0: early.
    r.position(7800);
    ShowControl::Request padGo = go;
    padGo.chaser = chaserOf(list);
    QVERIFY(sc->run(padGo, ShowControl::RoutePad));
    QCOMPARE(r.calls().at(1).outcome, Rehearsal::Early);
    QCOMPARE(r.calls().at(1).offMs, -1200);

    // Back is not a GO: refused, counted, nothing scored.
    QVERIFY(sc->run({ ShowControl::Back, QString(), QString() }, ShowControl::RouteKey));
    QCOMPARE(r.strays(), 2);

    // A board's GO (the Control Map), 0.8 s after 15.0: late.
    r.position(15800);
    QVERIFY(sc->run(go, ShowControl::RouteControlMap));
    QCOMPARE(r.calls().at(2).outcome, Rehearsal::Late);
    QCOMPARE(Rehearsal::offText(r.calls().at(2).offMs), QString("+0.8 s"));
    QCOMPARE(r.resultText(r.calls().at(2)), QString("Late (+0.8 s)"));

    // After the last cue: stray.
    QVERIFY(sc->run(go, ShowControl::RouteKey));
    QCOMPARE(r.strays(), 3);
    QCOMPARE(r.count(Rehearsal::OnTime), 1);
    QCOMPARE(r.count(Rehearsal::Early), 1);
    QCOMPARE(r.count(Rehearsal::Late), 1);
    QCOMPARE(r.summary(), QString("On time 1 · Early 1 · Late 1 · Missed 0 · Stray GOs 3"));

    // Another list's GO is not the rehearsal's: it goes on as always.
    const quint32 other = makeList("Staff hits", { "Hit" }, { -1 });
    ShowControl::Request otherGo = go;
    otherGo.chaser = chaserOf(other);
    const int before = m_handled;
    sc->run(otherGo, ShowControl::RoutePad);
    QCOMPARE(m_handled, before + 1);
    r.end();
}

void Rehearse_Test::aGoIsScoredNotSent()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    clip(list);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserOf(list)));
    QVERIFY(chaser != nullptr);
    ShowControl *sc = m_doc->showControl();
    Rehearsal r(m_doc, m_show, "Sam");
    QVERIFY(r.begin(0));
    QVERIFY(sc->rehearsing());

    r.position(4000);
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteWeb));
    tick(2);
    QCOMPARE(m_handled, 0);                     // never reached the handler
    QVERIFY(!chaser->isRunning());              // the list did not move
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::OnTime);

    // The clock's own GO (the laid-out show) is parked: the list never runs.
    ShowControl::Request tc = { ShowControl::Go, QString(), QString() };
    tc.chaser = chaserOf(list);
    QVERIFY(sc->run(tc, ShowControl::RouteTimecode));
    tick(2);
    QCOMPARE(m_handled, 0);
    QVERIFY(!chaser->isRunning());
    // ALL OFF and Stop still go through.
    QVERIFY(sc->allOff(ShowControl::RouteKey));
    QCOMPARE(m_handled, 1);
    sc->run({ ShowControl::Stop, QString(), QString() }, ShowControl::RouteKey);
    QCOMPARE(m_handled, 2);

    // Over: a GO is a GO again.
    r.end();
    QVERIFY(!sc->rehearsing());
    sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey);
    QCOMPARE(m_handled, 3);
}

void Rehearse_Test::outputAndShowControlAreHeldThenRestored()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    clip(list);
    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControl *sc = m_doc->showControl();
    QVERIFY(!iom->teachingHold());

    // QLab out, caught.
    ShowControl::OutSettings out;
    out.oscEnabled = true;
    out.oscHost = "127.0.0.1";
    sc->setOutSettings(out);
    int sent = 0;
    sc->setOutSender([&sent](const ShowControl::OutMessage &) { ++sent; return true; });
    QSignalSpy held(sc, &ShowControl::outHeld);
    ShowControl::Request tc = { ShowControl::Go, QString(), QString() };
    tc.chaser = chaserOf(list);
    // Another list's GO goes on in a rehearsal, its QLab out held.
    const quint32 staff = makeList("Staff hits", { "Hit" }, { -1 });
    ShowControl::Request staffGo = tc;
    staffGo.chaser = chaserOf(staff);

    {
        Rehearsal r(m_doc, m_show, "Sam");
        QVERIFY(r.begin(0));
        QVERIFY(iom->rehearsalHold());
        QVERIFY(iom->teachingHold());
        QVERIFY(!m_doc->teachingSettings()->enabled());   // the show is not changed
        sc->run(staffGo, ShowControl::RoutePad);
        QCOMPARE(sent, 0);
        QCOMPARE(held.count(), 1);
        QVERIFY(held.at(0).at(0).toString().contains("Rehearse"));
        r.end();
        QVERIFY(!iom->rehearsalHold());
        QVERIFY(!iom->teachingHold());
    }
    // After: a GO sends as before.
    sc->run(tc, ShowControl::RouteTimecode);
    QCOMPARE(sent, 1);

    // A Teaching show: held before, during and after.
    m_doc->teachingSettings()->setEnabled(true);
    QVERIFY(iom->teachingHold());
    {
        Rehearsal r(m_doc, m_show, "Sam");
        QVERIFY(r.begin(0));
        QVERIFY(iom->teachingHold());
        // Destroyed while running: ended, as a closing tab would.
    }
    QVERIFY(!iom->rehearsalHold());
    QVERIFY(iom->teachingHold());
    QVERIFY(!sc->rehearsing());
}

void Rehearse_Test::theReportPerStudent()
{
    clip(makeList("Act 1", kNames, kTimes));
    Rehearsal r(m_doc, m_show, "Sam O'Neil");
    QVERIFY(r.begin(0));
    r.position(4100);
    r.go();
    r.position(9900);
    r.go();
    r.position(30000);
    r.end();

    const QString text = r.reportText();
    QVERIFY2(text.contains("Student: Sam O'Neil"), qPrintable(text));
    QVERIFY(text.contains("Show: Macbeth Act 1"));
    QVERIFY(text.contains("Cue list: Act 1"));
    QVERIFY(text.contains("On time 1 · Early 0 · Late 1 · Missed 1"));
    QVERIFY(text.contains("Witch Appears\t0:09.0\tLate (+0.9 s)"));
    QVERIFY(text.contains("Lightning\t0:15.0\tMissed"));

    const QString csv = r.reportCsv();
    QVERIFY(csv.startsWith("Student,Sam O'Neil\n"));
    QVERIFY(csv.contains("\nCue,Name,Cue list,Time,Result,Off by (s)\n"));
    QVERIFY(csv.contains(",House to half,Act 1,0:04.0,On time,0.10\n"));
    QVERIFY(csv.contains(",Lightning,Act 1,0:15.0,Missed,\n"));

    RehearseReportDialog dlg(&r);
    QCOMPARE(dlg.table()->rowCount(), 3);
    QCOMPARE(dlg.table()->item(1, 3)->text(), QString("Late (+0.9 s)"));
    QCOMPARE(dlg.suggestedFileName(), QString("Rehearse-Sam O'Neil-Macbeth Act 1.csv"));
    QTemporaryDir dir;
    const QString path = QDir(dir.path()).filePath(dlg.suggestedFileName());
    QVERIFY(dlg.saveCsv(path));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(f.readAll()), csv);
    QVERIFY(dlg.findChild<QPushButton *>("rehearseCopy") != nullptr);
    QVERIFY(dlg.findChild<QPushButton *>("rehearseSaveCsv") != nullptr);
}

/****************************************************************************
 * Safety (review of 6e55a0d51)
 ****************************************************************************/

namespace
{
/** Runs @a body on a thread of its own and waits for it */
template <typename F> void onAnotherThread(F body)
{
    QThread *t = QThread::create(body);
    t->start();
    QVERIFY(t->wait(10000));
    delete t;
}
}

void Rehearse_Test::theRigIsClearAfterEnd()
{
    // Short times: the show plays past every cue in a few hundred ticks.
    const quint32 list = makeList("Act 1", kNames, { 400, 900, 1500 });
    clip(list);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserOf(list)));
    QVERIFY(chaser != nullptr);
    QSignalSpy ran(chaser, &Function::running);

    QVERIFY(m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    quint32 reached = 0;
    for (int i = 0; i < 1000 && reached < 1700 && !m_show->stopped(); ++i)
    {
        tick();
        reached = qMax(reached, m_show->runningTime());
    }
    QVERIFY2(reached >= 1500, qPrintable(QString::number(reached)));
    // The clock reached every cue: none of them ran the list for real.
    QCOMPARE(ran.count(), 0);
    QVERIFY(!chaser->isRunning());

    if (m_manager->rehearsal() != nullptr)
        m_manager->endRehearsal(false);
    tick(3);
    // Nothing left on stage: the show stopped, nothing running, output back.
    QVERIFY(m_show->stopped());
    for (Function *f : m_doc->functions())
        QVERIFY2(!f->isRunning(), qPrintable(f->name()));
    QCOMPARE(ran.count(), 0);
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
}

void Rehearse_Test::aChangeOfModeEndsIt()
{
    clip(makeList("Act 1", kNames, kTimes));
    QVERIFY(m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    QVERIFY(m_doc->showControl()->rehearsing());

    // To Operate mid-rehearsal: ended, the show stopped, GO and output back.
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_manager->rehearsal() == nullptr);
    QVERIFY(!m_doc->showControl()->rehearsing());
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(!m_doc->outputRuleKeeper()->rehearsing());
    QVERIFY(m_show->stopped());
    QVERIFY(m_manager->m_statusLabel->text().contains("changed mode"));
    const int before = m_handled;
    m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey);
    QCOMPARE(m_handled, before + 1);            // a real GO, not scored
    m_doc->setMode(Doc::Design);

    // The engine's own Rehearsal ends too, with no Shows tab around it.
    Rehearsal r(m_doc, m_show, "Sam");
    QVERIFY(r.begin(0));
    m_doc->setMode(Doc::Operate);
    QVERIFY(!r.active());
    QVERIFY(!m_doc->showControl()->rehearsing());
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::theEngineEndsItOnAModeChangeShowFirst()
{
    // No Shows tab rehearsal: the engine Rehearsal hears the mode alone.
    clip(makeList("Act 1", kNames, kTimes));
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_show->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    QVERIFY(m_show->isRunning());
    Rehearsal r(m_doc, m_show, "Sam");
    QVERIFY(r.begin(0));
    m_doc->setMode(Doc::Operate);
    // At once, in the same signal: the Show stopped, then the hold let go.
    QVERIFY(!r.active());
    QVERIFY(m_show->stopped());                 // stopped by the Rehearsal itself
    QVERIFY(!iom->rehearsalHold());
    QVERIFY(!m_doc->showControl()->rehearsing());
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::aListNotRehearsedKeepsFollowingTimecode()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    clip(list);
    const quint32 other = makeList("Walk-in", { "Preset" }, { 1000 });   // follows MTC, not on this Show
    Rehearsal r(m_doc, m_show, "Sam");
    QVERIFY(r.begin(0));
    ShowControl::Request tc = { ShowControl::Go, QString(), QString() };

    // The rehearsed list's clock GO: parked.
    tc.chaser = chaserOf(list);
    QVERIFY(r.take(tc, ShowControl::RouteTimecode));
    // Another list's: not the rehearsal's -- it keeps following its clock.
    tc.chaser = chaserOf(other);
    QVERIFY(!r.take(tc, ShowControl::RouteTimecode));
    m_doc->showControl()->run(tc, ShowControl::RouteTimecode);
    QCOMPARE(m_handled, 1);
    QCOMPARE(r.strays(), 0);
    r.end();
}

void Rehearse_Test::aGoOffTheUiThreadIsTakenAlike()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    clip(list);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserOf(list)));
    const quint32 other = makeList("Staff hits", { "Hit" }, { -1 });
    ShowControl *sc = m_doc->showControl();
    Rehearsal r(m_doc, m_show, "Sam");
    TeachingSettings::Rehearse s;
    s.standbyMs = 2000;                         // 9.0 is not on standby at 4.3
    r.setSettings(s);
    r.setClock([]() { return qint64(0); });
    QVERIFY(r.begin(0));
    r.position(4300);

    struct Asked { ShowControl::Command command; quint32 chaser; ShowControl::Route route; };
    const QList<Asked> asked = {
        { ShowControl::Go, 0xFFFFFFFF, ShowControl::RouteMsc },        // the student's GO: scored
        { ShowControl::Back, chaserOf(list), ShowControl::RouteOsc },  // a rehearsed list's Back: a stray
        { ShowControl::SubGo, chaserOf(list), ShowControl::RouteMsc }, // and its Sub GO
        { ShowControl::Go, chaserOf(other), ShowControl::RouteMsc },   // another list's GO: not taken
        { ShowControl::Go, chaserOf(list), ShowControl::RouteTimecode },// the clock's: parked
        { ShowControl::Stop, chaserOf(list), ShowControl::RouteMsc },  // Stop: as always
    };
    // Each asked on the UI thread and off it: the same answer.
    for (const Asked &a : asked)
    {
        ShowControl::Request req = { a.command, QString(), QString() };
        req.chaser = a.chaser;
        bool onUi = false, offUi = true;
        onUi = r.take(req, a.route);
        onAnotherThread([&]() { offUi = r.take(req, a.route); });
        QCOMPARE(offUi, onUi);
    }
    QCoreApplication::processEvents();
    // Two GOs (one each thread): the first scored on time, the second a stray.
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::OnTime);
    QCOMPARE(r.calls().at(0).offMs, 300);
    QCOMPARE(r.strays(), 1 + 2 * 2);

    // Through run(), off the UI thread: the rehearsed list never moves.
    bool ran = false;
    onAnotherThread([&]() {
        ShowControl::Request back = { ShowControl::Back, QString(), QString() };
        back.chaser = chaserOf(list);
        ran = sc->run(back, ShowControl::RouteMsc);
        ShowControl::Request tc = { ShowControl::Go, QString(), QString() };
        tc.chaser = chaserOf(list);
        ran = sc->run(tc, ShowControl::RouteTimecode) && ran;
    });
    QVERIFY(ran);
    tick(3);
    QVERIFY(!chaser->isRunning());
    QCOMPARE(m_handled, 0);
    r.end();

    // Ended while a GO is under way on another thread: never a crash.
    Rehearsal *gone = new Rehearsal(m_doc, m_show, "Sam");
    QVERIFY(gone->begin(0));
    QAtomicInt stop(0);
    QAtomicInt sent(0);
    QThread *t = QThread::create([&]() {
        // Naming no list: with two lists and no main one, a GO after the
        // rehearsal ends goes nowhere.
        const ShowControl::Request go = { ShowControl::Go, QString(), QString() };
        while (!stop.loadAcquire())
        {
            sc->run(go, ShowControl::RouteMsc);
            sent.fetchAndAddRelease(1);
            /* Paced, as any real source is (a pad, MIDI, OSC: far fewer
               than 5000 a second). Unpaced, each GO's queued score wakes the
               main thread through the event dispatcher's pipe faster than
               it drains it (glib's g_wakeup_acknowledge() read loop never
               finds it empty), so the main thread never got back here: a
               test-only livelock, Release under load (2026-12-08). */
            QThread::usleep(200);
        }
    });
    t->start();
    // GOs under way while it is live, as it ends, and after.
    const bool before = QTest::qWaitFor([&]() { return sent.loadAcquire() >= 20; }, 10000);
    delete gone;                                // ends it: the hook cleared
    const int at = sent.loadAcquire();
    const bool after = QTest::qWaitFor([&]() { return sent.loadAcquire() >= at + 20; }, 10000);
    stop.storeRelease(1);
    QVERIFY(t->wait(10000));
    delete t;
    QVERIFY(before);
    QVERIFY(after);
    QCoreApplication::processEvents();
    QVERIFY(!sc->rehearsing());
}

void Rehearse_Test::hazardsAreParked()
{
    clip(makeList("Act 1", kNames, kTimes));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(k != nullptr);
    k->armHazards();
    QVERIFY(k->hazardsArmed());

    Rehearsal r(m_doc, m_show, "Sam");
    QVERIFY(r.begin(0));
    QVERIFY(k->rehearsing());
    QVERIFY(!k->hazardsArmed());                // disarmed as it began
    k->armHazards();                            // the desk's Arm: refused
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->setSpotterArmed(OutputRuleKeeper::kBoardOperator, true));
    QVERIFY(k->hazardLog().join('\n').contains("Arm refused: Rehearse"));
    r.end();
    QVERIFY(!k->rehearsing());
    QVERIFY(!k->hazardsArmed());                // armed again only on purpose
    k->armHazards();
    QVERIFY(k->hazardsArmed());
}

/****************************************************************************
 * The Shows tab
 ****************************************************************************/

void Rehearse_Test::rehearseFromTheShowsTab()
{
    clip(makeList("Act 1", kNames, kTimes));
    // In the play chip's menu, beside Stop.
    QAction *action = m_manager->rehearseAction();
    QVERIFY(action != nullptr);
    QVERIFY(m_manager->m_playStopButton->menu()->actions().contains(action));
    QCOMPARE(action->text(), QString("Rehearse…"));
    const QKeySequence playKey = m_manager->m_playAction->shortcut();
    QVERIFY(!playKey.isEmpty());

    TeachingSettings::Rehearse s;
    s.onTimeMs = 400;
    QVERIFY(m_manager->rehearseBlockedReason().isEmpty());
    QVERIFY(m_manager->startRehearsal("Sam", s));
    Rehearsal *r = m_manager->rehearsal();
    QVERIFY(r != nullptr && r->active());
    r->setClock([]() { return qint64(0); });
    QCOMPARE(m_doc->teachingSettings()->rehearse().onTimeMs, 400);     // saved with the show
    QVERIFY(m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(VideoProvider::isInline());
    QVERIFY(m_show->isRunning() || !m_show->stopped());
    QCOMPARE(action->text(), QString("End Rehearse"));

    // The bar: on screen, saying what is called.
    RehearseBar *bar = m_manager->rehearseBar();
    QVERIFY(bar != nullptr && !bar->isHidden());
    QVERIFY(bar->m_who->text().contains("Sam"));
    QVERIFY(bar->m_who->text().contains("output held"));
    r->position(1000);
    QCOMPARE(bar->callState(), QString("standby"));
    QCOMPARE(bar->callText(), Rehearsal::standbyText(r->calls().at(0)));
    r->position(4000);
    QCOMPARE(bar->callState(), QString("go"));
    QCOMPARE(bar->callText(), Rehearsal::goText(r->calls().at(0)));

    // Space is GO here now, not Play: it is scored and the bar says so.
    QVERIFY(m_manager->m_playAction->shortcut().isEmpty());
    QShortcut *space = nullptr;
    for (QShortcut *sc : m_manager->m_rehearseGoKeys)
        if (sc->key() == QKeySequence(Qt::Key_Space))
            space = sc;
    QVERIFY(space != nullptr && space->isEnabled());
    r->position(4200);
    emit space->activated();
    QCOMPARE(r->calls().at(0).outcome, Rehearsal::OnTime);
    QCOMPARE(m_handled, 0);
    QVERIFY(bar->resultText().contains("On time (+0.2 s)"));
    QVERIFY(bar->countText().startsWith("On time 1"));
    // The bar's own GO, early on the next.
    r->position(7000);
    QCOMPARE(bar->callState(), QString("standby"));
    bar->m_go->click();
    QCOMPARE(r->calls().at(1).outcome, Rehearsal::Early);

    // End Rehearse: everything back, the report open.
    bar->m_end->click();
    QVERIFY(m_manager->rehearsal() == nullptr);
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(!m_doc->showControl()->rehearsing());
    QVERIFY(!VideoProvider::isInline());
    QVERIFY(m_show->stopped());
    QCOMPARE(m_manager->m_playAction->shortcut(), playKey);
    QVERIFY(!space->isEnabled());
    QVERIFY(bar->isHidden());
    QCOMPARE(action->text(), QString("Rehearse…"));
    RehearseReportDialog *report = m_manager->rehearseReport();
    QVERIFY(report != nullptr);
    QVERIFY(report->text().contains("Student: Sam"));
    QVERIFY(report->text().contains("Lightning\t0:15.0\tNot reached"));
    QCOMPARE(report->table()->item(0, 3)->text(), QString("On time (+0.2 s)"));
}

void Rehearse_Test::itSaysWhyItCannotStart()
{
    // Nothing on a track.
    QVERIFY(m_manager->rehearseBlockedReason().contains("nothing to call"));
    QVERIFY(!m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    QVERIFY(m_manager->m_statusLabel->text().contains("nothing to call"));
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());

    clip(makeList("Act 1", kNames, kTimes));
    QVERIFY(m_manager->rehearseBlockedReason().isEmpty());

    // Past the last cue: nothing left to call, and nothing held.
    m_manager->m_showview->moveCursor(60000);
    QVERIFY(!m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    QVERIFY(m_manager->m_statusLabel->text().contains("no cue to call after the playhead"));
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(!m_doc->showControl()->rehearsing());
    m_manager->m_showview->moveCursor(0);

    m_show->setTimecodeFollow(true);
    QVERIFY(m_manager->rehearseBlockedReason().contains("follows timecode"));
    m_show->setTimecodeFollow(false);

    m_doc->setMode(Doc::Operate);
    QVERIFY(m_manager->rehearseBlockedReason().contains("in Operate the show is live"));
    m_doc->setMode(Doc::Design);
    QVERIFY(m_manager->rehearseBlockedReason().isEmpty());
}

void Rehearse_Test::theCallsCanBeSpoken()
{
    clip(makeList("Act 1", kNames, kTimes));
    TeachingSettings::Rehearse s;
    s.speak = true;
    QVERIFY(m_manager->startRehearsal("Sam", s));
    SilentVoice *voice = qobject_cast<SilentVoice *>(m_manager->m_rehearseVoice);
    QVERIFY(voice != nullptr);          // offscreen: the test voice, never heard
    Rehearsal *r = m_manager->rehearsal();
    r->position(0);
    r->position(4000);
    voice->settleNow();
    const QStringList said = voice->said() + voice->queued();
    QVERIFY2(said.contains(Rehearsal::standbyText(r->calls().at(0))), qPrintable(said.join(" | ")));
    QVERIFY2(said.contains(Rehearsal::goText(r->calls().at(0))), qPrintable(said.join(" | ")));
    m_manager->endRehearsal(false);

    // Not asked for: nothing said.
    const int before = voice->said().count() + voice->queued().count();
    QVERIFY(m_manager->startRehearsal("Sam", TeachingSettings::Rehearse()));
    m_manager->rehearsal()->position(4000);
    QCOMPARE(voice->said().count() + voice->queued().count(), before);
    m_manager->endRehearsal(false);
}

/****************************************************************************
 * Shots
 ****************************************************************************/

/****************************************************************************
 * A list on its own, Rehearsal mode
 ****************************************************************************/

void Rehearse_Test::aListIsCalledFromItsOwnTiming()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", { "A", "B", "C", "D" }, { 4000, 9000, 15000, 20000 });
    QCOMPARE(Rehearsal::timingOf(m_doc, list), Rehearsal::Timecode);
    QList<Rehearsal::Call> calls = Rehearsal::callsOfList(m_doc, list, 8000);
    QCOMPARE(calls.count(), 4);
    QCOMPARE(calls.at(0).ms, 8000);                 // the first after the lead
    QCOMPARE(calls.at(1).ms, 13000);
    QCOMPARE(calls.at(3).ms, 24000);
    QCOMPARE(calls.at(0).chaser, chaserOf(list));
    QCOMPARE(calls.at(1).name, QString("B"));

    // Skipped: not called. C follows B by itself (B's hold): not called.
    QVERIFY(st->setCuesSkipped({ m_cues.at(3) }, true));
    Cue b = *st->cue(m_cues.at(1));
    b.hold = 1500;
    st->setCue(b);
    calls = Rehearsal::callsOfList(m_doc, list, 0);
    QCOMPARE(calls.count(), 2);
    QCOMPARE(calls.at(1).name, QString("B"));

    // A calling reference wins over timecode, as a whole.
    QHash<quint32, qint32> ref;
    ref.insert(m_cues.at(0), 0);
    ref.insert(m_cues.at(1), 2500);
    QVERIFY(st->setListCalledAt(list, ref));
    QVERIFY(!st->setListCalledAt(list, ref));        // nothing changes
    QCOMPARE(st->cue(m_cues.at(2))->calledAt, -1);
    QCOMPARE(Rehearsal::timingOf(m_doc, list), Rehearsal::Reference);
    calls = Rehearsal::callsOfList(m_doc, list, 8000);
    QCOMPARE(calls.count(), 2);
    QCOMPARE(calls.at(0).ms, 8000);
    QCOMPARE(calls.at(1).ms, 10500);

    // One cue's time, and undo puts the reference back.
    QVERIFY(st->setCueCalledAt(m_cues.at(1), 4000));
    QCOMPARE(Rehearsal::callsOfList(m_doc, list, 0).at(1).ms, 4000);
    st->undo();
    QCOMPARE(st->cue(m_cues.at(1))->calledAt, 2500);
}

void Rehearse_Test::aListRunsOnItsOwnClock()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);     // 4.0, 9.0, 15.0
    qint64 clock = 0;
    Rehearsal r(m_doc, list, "Sam");
    QVERIFY(r.ownClock());
    QCOMPARE(r.list(), list);
    r.setClock([&clock]() { return clock; });
    TeachingSettings::Rehearse s;
    s.standbyMs = 2000;
    r.setSettings(s);
    QCOMPARE(r.leadMs(), Rehearsal::kCountInMs + 2000);
    QList<int> counted;
    connect(&r, &Rehearsal::countIn, this, [&counted](int left) { counted << left; });
    QList<int> standbys;
    connect(&r, &Rehearsal::standby, this, [&standbys](int i) { standbys << i; });
    int ended = 0;
    connect(&r, &Rehearsal::ended, this, [&ended]() { ++ended; });

    QVERIFY(r.begin(0));
    QVERIFY(m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(m_doc->showControl()->rehearsing());
    // Calls at 5.0, 10.0, 16.0 on the run's clock (the first after the lead).
    QCOMPARE(r.calls().at(0).ms, 5000);
    QCOMPARE(r.calls().at(2).ms, 16000);

    for (qint64 at : { 0, 1200, 2100, 3000 })
    {
        clock = at;
        r.tick();
    }
    QCOMPARE(counted, QList<int>({ 3, 2, 1, 0 }));
    QCOMPARE(standbys, QList<int>({ 0 }));          // Standby 2 s before 5.0

    // GO 0.2 s after the first: on time, and not sent.
    clock = 5200;
    r.tick();
    QVERIFY(m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::OnTime);
    QCOMPARE(r.calls().at(0).offMs, 200);
    QCOMPARE(m_handled, 0);

    // Paused for a minute: nothing is missed, the clock holds.
    r.setPaused(true);
    clock = 65200;
    r.tick();
    QCOMPARE(r.calls().at(1).outcome, Rehearsal::Pending);
    QCOMPARE(r.lastPosition(), qint64(5200));
    r.setPaused(false);
    clock = 65200 + 4800;                            // 10.0 on the run's clock
    r.tick();
    QVERIFY(m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    QCOMPARE(r.calls().at(1).outcome, Rehearsal::OnTime);

    // The last one missed: the run ends itself, output given back.
    clock = 65200 + 4800 + 6000 + s.missedMs + 100;
    r.tick();
    QCOMPARE(r.calls().at(2).outcome, Rehearsal::Missed);
    QVERIFY(!r.active());
    QCOMPARE(ended, 1);
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    QVERIFY(!m_doc->showControl()->rehearsing());
    QCOMPARE(r.summary(), QString("On time 2 · Early 0 · Late 0 · Missed 1"));

    // From a later cue: its count-in first, the ones before not reached.
    Rehearsal from(m_doc, list, "Sam");
    from.setSettings(s);
    from.setClock([&clock]() { return clock; });
    QVERIFY(from.begin(0));
    const qint32 at = from.startOf(2);
    from.end();
    QCOMPARE(at, 16000 - from.leadMs());
    QVERIFY(from.begin(quint32(at)));
    QCOMPARE(from.calls().at(0).outcome, Rehearsal::NotReached);
    QCOMPARE(from.calls().at(2).outcome, Rehearsal::Pending);
    from.end();
}

void Rehearse_Test::aListSaysWhyItCannotStart()
{
    const quint32 none = makeList("Untimed", { "A", "B" }, { -1, -1 });
    QVERIFY(Rehearsal::listBlockedReason(m_doc, none).contains("no timing yet"));
    Rehearsal r(m_doc, none, "Sam");
    QVERIFY(!r.begin(0));
    QVERIFY(!m_doc->showControl()->rehearsing());

    const quint32 list = makeList("Act 1", kNames, kTimes);
    QVERIFY(Rehearsal::listBlockedReason(m_doc, list).isEmpty());
    m_doc->setMode(Doc::Operate);
    QVERIFY(Rehearsal::listBlockedReason(m_doc, list).contains("Operate"));
    m_doc->setRehearsalMode(true);
    QVERIFY(Rehearsal::listBlockedReason(m_doc, list).isEmpty());
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::rehearsalModeIsOperateUnlocked()
{
    QList<Doc::Mode> modes;
    QList<bool> rehearsal;
    connect(m_doc, &Doc::modeChanged, this, [&modes](Doc::Mode m) { modes << m; });
    connect(m_doc, &Doc::rehearsalModeChanged, this, [&rehearsal, this](bool on) {
        // Said after the mode: whoever hears it reads both as they are now.
        QCOMPARE(m_doc->isRehearsalMode(), on);
        rehearsal << on;
    });

    QVERIFY(!m_doc->isLocked());
    m_doc->setRehearsalMode(true);                   // Design -> Rehearsal
    QCOMPARE(m_doc->mode(), Doc::Operate);
    QVERIFY(m_doc->isRehearsalMode());
    QVERIFY(!m_doc->isLocked());
    QVERIFY(!m_doc->programmer()->isShowLocked());
    QCOMPARE(modes, QList<Doc::Mode>({ Doc::Operate }));
    QCOMPARE(rehearsal, QList<bool>({ true }));

    m_doc->setRehearsalMode(true);                   // twice: nothing said
    QCOMPARE(rehearsal.count(), 1);

    m_doc->setRehearsalMode(false);                  // -> plain Operate, locked
    QCOMPARE(m_doc->mode(), Doc::Operate);
    QVERIFY(m_doc->isLocked());
    QVERIFY(m_doc->programmer()->isShowLocked());
    QCOMPARE(modes.count(), 1);                      // Operate all along
    QCOMPARE(rehearsal, QList<bool>({ true, false }));

    m_doc->setRehearsalMode(true);
    m_doc->setMode(Doc::Operate);                    // Operate clears it
    QVERIFY(!m_doc->isRehearsalMode());
    m_doc->setRehearsalMode(true);
    m_doc->setMode(Doc::Design);                     // so does Design
    QCOMPARE(m_doc->mode(), Doc::Design);
    QVERIFY(!m_doc->isRehearsalMode());
    QVERIFY(!m_doc->isLocked());
    QVERIFY(!m_doc->programmer()->isShowLocked());
    QCOMPARE(rehearsal, QList<bool>({ true, false, true, false, true, false }));
}

void Rehearse_Test::rehearsalModeEndsAScoredRehearsal()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);
    m_doc->setRehearsalMode(true);
    Rehearsal r(m_doc, list, "Sam");
    QVERIFY(r.begin(0));
    m_doc->setRehearsalMode(false);                  // Rehearsal -> Operate
    QVERIFY(!r.active());
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    m_doc->setMode(Doc::Design);

    Rehearsal again(m_doc, list, "Sam");
    QVERIFY(again.begin(0));
    m_doc->setRehearsalMode(true);                   // Design -> Rehearsal
    QVERIFY(!again.active());
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::aListRunsOnTheRigInRehearsalMode()
{
    const quint32 list = makeList("Act 1", kNames, kTimes);     // 4.0, 9.0, 15.0
    ShowControl *sc = m_doc->showControl();
    ShowControl::Request go = { ShowControl::Go, QString(), QString() };
    go.chaser = chaserOf(list);
    qint64 clock = 0;
    TeachingSettings::Rehearse s;
    s.standbyMs = 2000;

    // Design: asked for, not taken -- held and scored only.
    {
        Rehearsal r(m_doc, list, "Sam");
        r.setClock([&clock]() { return clock; });
        r.setSettings(s);
        r.setOnRig(true);
        QVERIFY(r.begin(0));
        QVERIFY(!r.onRig());
        QVERIFY(m_doc->inputOutputMap()->rehearsalHold());
        QVERIFY(sc->rehearsalHoldsOut());
        r.end();
    }

    m_doc->setRehearsalMode(true);
    clock = 0;
    Rehearsal r(m_doc, list, "Sam");
    r.setClock([&clock]() { return clock; });
    r.setSettings(s);
    r.setOnRig(true);
    QVERIFY(r.begin(0));
    QVERIFY(r.onRig());
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());     // the rig sees it
    QVERIFY(sc->rehearsing());
    QVERIFY(!sc->rehearsalHoldsOut());                      // QLab / OSC go too
    QVERIFY(m_doc->outputRuleKeeper()->rehearsing());       // hazards stay parked

    // GO on the call: scored on time, and carried out (it reached the runner).
    clock = 5200;
    r.tick();
    QCOMPARE(m_handled, 0);
    sc->run(go, ShowControl::RouteKey);
    QCOMPARE(m_handled, 1);
    QCOMPARE(r.calls().at(0).outcome, Rehearsal::OnTime);
    QVERIFY(r.reportText().contains("Run on the rig"));

    // A stray command is counted, and not taken by the rehearsal.
    ShowControl::Request back = go;
    back.command = ShowControl::Back;
    QVERIFY(!r.take(back, ShowControl::RouteKey));
    QCOMPARE(r.strays(), 1);

    r.end();
    QVERIFY(!sc->rehearsing());
    QVERIFY(!m_doc->outputRuleKeeper()->rehearsing());
    QVERIFY(!m_doc->inputOutputMap()->rehearsalHold());
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::aRunInRehearsalModeBecomesTheTiming()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = makeList("Act 1", kNames, { -1, -1, -1 });
    const quint32 chaser = chaserOf(list);
    RehearsalRun run(m_doc);

    // Design: nothing kept.
    run.noteGo(chaser, -1, 0, 1000);
    QCOMPARE(run.count(list), 0);

    m_doc->setRehearsalMode(true);
    run.noteGo(chaser, -1, 0, 1000);
    run.noteGo(chaser, 0, 1, 3500);
    run.noteGo(chaser, 1, 2, 7000);
    run.noteGo(chaser, 2, 1, 8000);                  // back to one kept: its first time stays
    QCOMPARE(run.count(list), 3);
    QCOMPARE(run.times(list).value(m_cues.at(0)), 0);
    QCOMPARE(run.times(list).value(m_cues.at(1)), 2500);
    QCOMPARE(run.times(list).value(m_cues.at(2)), 6000);

    QCOMPARE(Rehearsal::timingOf(m_doc, list), Rehearsal::NoTiming);
    QVERIFY(run.keep(list));
    QCOMPARE(Rehearsal::timingOf(m_doc, list), Rehearsal::Reference);
    const QList<Rehearsal::Call> calls = Rehearsal::callsOfList(m_doc, list, 0);
    QCOMPARE(calls.count(), 3);
    QCOMPARE(calls.at(2).ms, 6000);
    st->undo();                                      // one step
    QCOMPARE(Rehearsal::timingOf(m_doc, list), Rehearsal::NoTiming);

    // A GO on the stopped list starts a run of its own.
    run.noteGo(chaser, -1, 1, 20000);
    QCOMPARE(run.count(list), 1);
    QCOMPARE(run.times(list).value(m_cues.at(1)), 0);
    QVERIFY(!run.keep(list));                        // one cue: nothing to call by
    m_doc->setMode(Doc::Design);
}

void Rehearse_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR unset");
    ShowTreeController *st = m_doc->showTree();
    st->setNumbering(m_prod, Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(m_prod, "Act 1");
    const QStringList numbers = { "1.0.1", "1.0.2", "2.0.1", "2.0.2", "3.0.1", "3.0.2" };
    const QStringList names = { "House to half", "Preset", "Thunder", "Witches enter", "Witch Appears",
                                "Blackout" };
    const QList<int> times = { 2000, 5000, 9000, 13500, 19000, 26000 };
    for (int i = 0; i < numbers.count(); ++i)
    {
        const quint32 id = st->addCue(list, i - 1, names.at(i));
        Cue c = *st->cue(id);
        c.number = numbers.at(i);
        st->setCue(c);
        st->setCueTimecode(id, times.at(i));
    }
    clip(list);

    QVERIFY(m_manager->startRehearsal("Sam Rivera", TeachingSettings::Rehearse()));
    Rehearsal *r = m_manager->rehearsal();
    r->setClock([]() { return qint64(0); });
    r->position(0);
    r->position(2100);
    r->go();                                        // 2.0 on time
    r->position(4600);
    r->go();                                        // 5.0 early
    r->position(8000);
    m_manager->m_showview->moveCursor(16500);
    r->position(16500);                             // 9.0, 13.5 missed; 19.0 on standby

    static const QSize sizes[] = { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) };
    for (const QSize &sz : sizes)
    {
        m_manager->resize(sz);
        m_manager->show();
        QCoreApplication::processEvents();
        QVERIFY(m_manager->grab().save(QDir(dir).filePath(
            QString("rehearse-standby-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    r->position(19100);
    m_manager->m_showview->moveCursor(19100);
    m_manager->resize(QSize(1280, 800));
    QCoreApplication::processEvents();
    QVERIFY(m_manager->grab().save(QDir(dir).filePath("rehearse-go-1280x800.png")));
    r->go();
    r->position(30000);
    m_manager->endRehearsal(true);
    RehearseReportDialog *report = m_manager->rehearseReport();
    QVERIFY(report != nullptr);
    for (const QSize &sz : sizes)
    {
        // The report as it opens over the tab at each window size.
        report->resize(qMin(560, sz.width() - 40), qMin(420, sz.height() - 60));
        QCoreApplication::processEvents();
        QVERIFY(report->grab().save(QDir(dir).filePath(
            QString("rehearse-report-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }

    RehearseStartDialog start(QStringLiteral("6 cues of Act 1, from 0:00.0"), TeachingSettings::Rehearse(), false);
    start.show();
    QCoreApplication::processEvents();
    QVERIFY(start.grab().save(QDir(dir).filePath("rehearse-start.png")));
}

QTEST_MAIN(Rehearse_Test)
