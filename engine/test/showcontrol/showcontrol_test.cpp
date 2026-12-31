/*
  Q Light Controller Plus
  showcontrol_test.cpp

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

#include <QXmlStreamReader>
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QSignalSpy>
#include <QtEndian>
#include <QThread>
#include <QSemaphore>
#include <QAtomicInt>
#include <memory>
#include <QtTest>
#include <cstring>

#include "../common/stdprelude.h"
#define private public
#include "timecodesource.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "mastertimer.h"
#include "qlcfile.h"
#define protected public                // Universe::processFaders()
#include "universe.h"
#undef protected
#undef private
#include "inputoutputmap.h"
#include "functionparent.h"
#include "fixturerest.h"
#include "showcontrol.h"
#include "teachingsettings.h"
#include "chaserstep.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

#include "showcontrol_test.h"

namespace
{
QByteArray msc(int device, int format, int command, const QByteArray &data)
{
    QByteArray b;
    b.append(char(0xF0)).append(char(0x7F)).append(char(device)).append(char(0x02))
     .append(char(format)).append(char(command)).append(data).append(char(0xF7));
    return b;
}

void oscPad(QByteArray &b)
{
    do
        b.append('\0');
    while (b.size() % 4 != 0);
}

/** An OSC message: @a address with no arguments, or one int, float or
    string. */
QByteArray osc(const QString &address, const QVariant &arg = QVariant())
{
    QByteArray b = address.toUtf8();
    oscPad(b);
    if (!arg.isValid())
    {
        b.append(',');
        oscPad(b);
        return b;
    }
    QByteArray value;
    char tag;
    if (arg.userType() == QMetaType::Int)
    {
        tag = 'i';
        value.resize(4);
        qToBigEndian<qint32>(arg.toInt(), reinterpret_cast<uchar *>(value.data()));
    }
    else if (arg.userType() == QMetaType::Float || arg.userType() == QMetaType::Double)
    {
        tag = 'f';
        const float f = arg.toFloat();
        quint32 raw;
        std::memcpy(&raw, &f, sizeof raw);
        value.resize(4);
        qToBigEndian<quint32>(raw, reinterpret_cast<uchar *>(value.data()));
    }
    else
    {
        tag = 's';
        value = arg.toString().toUtf8();
        oscPad(value);
    }
    b.append(',').append(tag);
    oscPad(b);
    return b + value;
}

QByteArray bundle(const QList<QByteArray> &messages)
{
    QByteArray b("#bundle");
    b.append('\0');
    b.append(QByteArray(8, '\0'));
    b[15] = 1;                              // "immediately"
    for (const QByteArray &m : messages)
    {
        QByteArray size(4, '\0');
        qToBigEndian<qint32>(m.size(), reinterpret_cast<uchar *>(size.data()));
        b += size + m;
    }
    return b;
}
}

void ShowControl_Test::init()
{
    m_doc = new Doc(this);
}

void ShowControl_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

Chaser *ShowControl_Test::makeList(int steps, const QString &name)
{
    Chaser *c = new Chaser(m_doc);
    c->setName(name);
    // Steps that hold until the next GO.
    c->setDurationMode(Chaser::Common);
    c->setDuration(Function::infiniteSpeed());
    m_doc->addFunction(c);
    for (int i = 0; i < steps; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->setName(QString("%1 step %2").arg(name).arg(i + 1));
        m_doc->addFunction(s);
        c->addStep(ChaserStep(s->id()));
    }
    return c;
}

void ShowControl_Test::aStepsCueIsItsNumberOrItsPosition()
{
    Chaser *c = makeList(3, "Main");
    QCOMPARE(c->stepCue(0), QString("1"));
    QCOMPARE(c->stepCue(2), QString("3"));
    QCOMPARE(c->stepCue(3), QString());

    ChaserStep step = c->steps().at(1);
    step.cueNumber = "12.5";
    c->replaceStep(step, 1);
    QCOMPARE(c->stepCue(1), QString("12.5"));
    QCOMPARE(c->findCue("12.5"), 1);
    QCOMPARE(c->findCue("2"), -1);            // it has a number of its own now
    QCOMPARE(c->findCue("3"), 2);

    c->renumberCues();
    QCOMPARE(c->steps().at(1).cueNumber, QString("2"));
    QCOMPARE(c->findCue("2"), 1);
}

void ShowControl_Test::cuesMatchAsNumbersOrAsText()
{
    QVERIFY(Chaser::cuesMatch("12.5", "12.50"));
    QVERIFY(Chaser::cuesMatch("7", " 7.0 "));
    QVERIFY(!Chaser::cuesMatch("1.1", "1.10.1"));
    QVERIFY(Chaser::cuesMatch("Intro", "intro"));
    QVERIFY(!Chaser::cuesMatch("12", "12a"));
    QVERIFY(!Chaser::cuesMatch("", ""));
}

void ShowControl_Test::cueNumbersAndTheMainListAreSaved()
{
    Chaser *c = makeList(2, "Main");
    c->setCueListNumber("2");
    ChaserStep step = c->steps().at(0);
    step.cueNumber = "0.5";
    c->replaceStep(step, 0);
    m_doc->showControl()->setMainCueList(c->id());

    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        w.writeStartElement("Test");
        QVERIFY(c->saveXML(&w));
        QVERIFY(m_doc->showControl()->saveXML(&w));
        w.writeEndElement();
        w.writeEndDocument();
    }
    QVERIFY(xml.contains("CueList=\"2\""));
    QVERIFY(xml.contains("Cue=\"0.5\""));

    Chaser loaded(m_doc);
    m_doc->showControl()->reset();
    QCOMPARE(m_doc->showControl()->mainCueList(), quint32(UINT_MAX));
    QXmlStreamReader r(xml);
    r.readNextStartElement();               // Test
    r.readNextStartElement();               // Function
    QVERIFY(loaded.loadXML(r));
    r.readNextStartElement();               // ShowControl
    QVERIFY(m_doc->showControl()->loadXML(r));
    QCOMPARE(loaded.cueListNumber(), QString("2"));
    QCOMPARE(loaded.steps().at(0).cueNumber, QString("0.5"));
    QCOMPARE(loaded.stepCue(1), QString("2"));
    QCOMPARE(m_doc->showControl()->mainCueList(), c->id());

    // A step's cue rides along when a step is copied (editors work on copies).
    const ChaserStep copy = ChaserStep::fromVariant(loaded.steps().at(0).toVariant());
    QCOMPARE(copy.cueNumber, QString("0.5"));
}

void ShowControl_Test::aCommandFindsItsList()
{
    ShowControl *sc = m_doc->showControl();
    QCOMPARE(sc->cueList(QString()), (Chaser *)nullptr);

    Chaser *a = makeList(2, "A");
    QCOMPARE(sc->cueList(QString()), a);      // the only one: no setup needed

    Chaser *b = makeList(2, "B");
    QCOMPARE(sc->cueList(QString()), (Chaser *)nullptr);   // two: which?
    sc->setMainCueList(b->id());
    QCOMPARE(sc->cueList(QString()), b);

    a->setCueListNumber("3");
    QCOMPARE(sc->cueList("3"), a);
    QCOMPARE(sc->cueList("3.0"), a);
    QCOMPARE(sc->cueList("4"), (Chaser *)nullptr);
}

void ShowControl_Test::goPlaysTheCueAndThenTheNext()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(4, "Main");
    ChaserStep step = c->steps().at(2);
    step.cueNumber = "12.5";
    c->replaceStep(step, 2);
    ShowControl *sc = m_doc->showControl();
    QSignalSpy said(sc, &ShowControl::commandHandled);

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(c->isRunning());
    QCOMPARE(c->currentStepIndex(), 0);     // from stopped: the first
    QCOMPARE(said.last().at(1).toBool(), true);
    QVERIFY(said.last().at(0).toString().contains("GO cue 1"));

    QVERIFY(sc->execute({ ShowControl::Go, "12.5", QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 2);

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 3);     // running: the next

    c->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
}

void ShowControl_Test::aListTurnedDownStaysThereThroughAGo()
{
    Chaser *list = makeList(3, "Main");
    list->setCueListNumber("1");
    QList<quint32> dims;
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setChannels(1);
        fxi->setAddress(quint32(i));
        m_doc->addFixture(fxi);
        Scene *cue = qobject_cast<Scene *>(m_doc->function(list->stepAt(i)->fid));
        cue->setValue(fxi->id(), 0, 200);
    }
    auto after = [this](int ticks) {
        for (int i = 0; i < ticks; ++i)
        {
            m_doc->masterTimer()->timerTick();
            QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            ua.first()->processFaders();
            m_doc->inputOutputMap()->releaseUniverses(false);
        }
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray v = ua.first()->preGMValues().left(3);
        m_doc->inputOutputMap()->releaseUniverses(false);
        return QList<int> { uchar(v[0]), uchar(v[1]), uchar(v[2]) };
    };
    ShowControl *sc = m_doc->showControl();
    QVERIFY(sc->execute({ ShowControl::Go, "", "1" }));
    QCOMPARE(after(3), (QList<int> { 200, 0, 0 }));
    const int fader = list->requestAttributeOverride(Function::Intensity, 0.5);
    list->adjustAttribute(0.5, fader);
    QCOMPARE(after(2), (QList<int> { 100, 0, 0 }));

    QVERIFY(sc->execute({ ShowControl::Go, "", "1" }));
    QCOMPARE(after(3), (QList<int> { 0, 100, 0 }));
    QVERIFY(sc->execute({ ShowControl::Go, "3", "1" }));
    QCOMPARE(after(3), (QList<int> { 0, 0, 100 }));
    QVERIFY(sc->execute({ ShowControl::Back, "", "1" }));
    QCOMPARE(after(3), (QList<int> { 0, 100, 0 }));

    list->stop(FunctionParent::master());
    after(3);
}

void ShowControl_Test::loadPutsACueOnStandby()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(4, "Main");
    ShowControl *sc = m_doc->showControl();

    QVERIFY(sc->execute({ ShowControl::Load, "3", QString() }));
    QCOMPARE(sc->loadedStep(c->id()), 2);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(!c->isRunning());               // LOAD doesn't fire

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 2);
    QCOMPARE(sc->loadedStep(c->id()), -1);  // used up

    QVERIFY(!sc->execute({ ShowControl::Load, QString(), QString() }));   // a cue, please

    c->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
}

void ShowControl_Test::pauseResumeStopAndAllOff()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();

    QVERIFY(!sc->execute({ ShowControl::Pause, QString(), QString() }));  // not playing
    QVERIFY(sc->execute({ ShowControl::Go, "2", QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();

    QVERIFY(sc->execute({ ShowControl::Pause, QString(), QString() }));
    QVERIFY(c->isPaused());
    QVERIFY(sc->execute({ ShowControl::Resume, QString(), QString() }));
    QVERIFY(!c->isPaused());

    QVERIFY(!sc->execute({ ShowControl::Stop, "3", QString() }));   // not the one playing
    QVERIFY(c->isRunning());
    QVERIFY(sc->execute({ ShowControl::Stop, "2", QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(!c->isRunning());

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(c->isRunning());
    QVERIFY(sc->execute({ ShowControl::AllOff, QString(), QString() }));
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QVERIFY(!c->isRunning());
}

void ShowControl_Test::stopStopsInPlace_data()
{
    QTest::addColumn<int>("mode");          // 0 Design, 1 Rehearsal, 2 Operate
    QTest::newRow("Design") << 0;
    QTest::newRow("Rehearsal") << 1;
    QTest::newRow("Operate") << 2;
}

/* Owner, 2026-12-23: "stop ALWAYS goes back .. should stop in place". GO
   after Stop brings the same cue back; the beginning is Shift + Back's. */
void ShowControl_Test::stopStopsInPlace()
{
    QFETCH(int, mode);
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(5, "Main");
    ShowControl *sc = m_doc->showControl();
    auto run = [&](ShowControl::Command cmd, const QString &cue = QString()) {
        const bool ok = sc->execute({ cmd, cue, QString() });
        for (int i = 0; i < 5; ++i)
            timer->timerTick();
        return ok;
    };
    if (mode == 1)
        m_doc->setRehearsalMode(true);
    else if (mode == 2)
        m_doc->setMode(Doc::Operate);
    QCOMPARE(m_doc->isRehearsalMode(), mode == 1);

    QVERIFY(run(ShowControl::Go, "3"));
    QVERIFY(run(ShowControl::Stop));
    QVERIFY(!c->isRunning());
    QCOMPARE(sc->standbyStep(c), 2);
    QVERIFY(run(ShowControl::Go));
    QCOMPARE(c->currentStepIndex(), 2);
    // From there the list goes on, and the place is used up.
    QVERIFY(run(ShowControl::Go));
    QCOMPARE(c->currentStepIndex(), 3);
    QCOMPARE(sc->stoppedStep(c->id()), -1);

    // A cue LOADed after the Stop is the later word.
    QVERIFY(run(ShowControl::Stop));
    QVERIFY(run(ShowControl::Load, "2"));
    QVERIFY(run(ShowControl::Go));
    QCOMPARE(c->currentStepIndex(), 1);

    // To the beginning while it plays: it plays on, the first cue is next.
    QVERIFY(run(ShowControl::ToStart));
    QVERIFY(c->isRunning());
    QCOMPARE(c->currentStepIndex(), 1);
    QCOMPARE(sc->standbyStep(c), 0);
    // Stopped: nothing plays, GO starts at the first cue.
    QVERIFY(run(ShowControl::Go, "4"));
    QVERIFY(run(ShowControl::Stop));
    QVERIFY(run(ShowControl::ToStart));
    QVERIFY(!c->isRunning());
    QCOMPARE(sc->standbyStep(c), 0);
    QVERIFY(run(ShowControl::Go));
    QCOMPARE(c->currentStepIndex(), 0);

    // Reset forgets it, as it does the standby.
    QVERIFY(run(ShowControl::Go, "4"));
    QVERIFY(run(ShowControl::Stop));
    QVERIFY(run(ShowControl::Reset));
    QCOMPARE(sc->standbyStep(c), 0);

    // STOP ALL: kept where cues are worked on; Operate starts afresh.
    QVERIFY(run(ShowControl::Go, "4"));
    QVERIFY(run(ShowControl::AllOff));
    QCOMPARE(sc->standbyStep(c), mode == 2 ? 0 : 3);
}

/* What Design and Rehearsal leave never reaches a show; what Operate's own
   Stop left does, through a visit to Design. */
void ShowControl_Test::aShowNeverStartsAtTheCueLastWorkedOn()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(5, "Main");
    ShowControl *sc = m_doc->showControl();
    auto stopAt = [&](const QString &cue) {
        QVERIFY(sc->execute({ ShowControl::Go, cue, QString() }));
        for (int i = 0; i < 5; ++i)
            timer->timerTick();
        QVERIFY(sc->execute({ ShowControl::Stop, QString(), QString() }));
        for (int i = 0; i < 5; ++i)
            timer->timerTick();
        QVERIFY(!c->isRunning());
    };
    stopAt("4");
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 0);
    m_doc->setMode(Doc::Design);
    m_doc->setRehearsalMode(true);
    stopAt("4");
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 0);

    stopAt("3");
    m_doc->setMode(Doc::Design);
    QCOMPARE(sc->standbyStep(c), 2);
    sc->pickPlace(c->id(), 1);
    QCOMPARE(sc->standbyStep(c), 1);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 2);
    sc->pickPlace(c->id(), 1);          // Design's alone
    QCOMPARE(sc->standbyStep(c), 2);
}

/* The review of 0.7 (2026-12-29): a cue LOADed while working on the show was
   still loaded in Operate, and the first GO of the night played it. */
void ShowControl_Test::aShowNeverStartsAtTheCueLoadedWhileWorking()
{
    Chaser *c = makeList(5, "Main");
    ShowControl *sc = m_doc->showControl();
    QVERIFY(sc->execute({ ShowControl::Load, "4", QString() }));
    QCOMPARE(sc->standbyStep(c), 3);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 0);
    m_doc->setMode(Doc::Design);
    QCOMPARE(sc->standbyStep(c), 0);

    // Rehearsal is working on it too.
    m_doc->setRehearsalMode(true);
    QVERIFY(sc->execute({ ShowControl::Load, "4", QString() }));
    QCOMPARE(sc->standbyStep(c), 3);
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 0);

    // One LOADed in the show is the show's: a visit to Design keeps it.
    QVERIFY(sc->execute({ ShowControl::Load, "3", QString() }));
    m_doc->setMode(Doc::Design);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(sc->standbyStep(c), 2);
    // And so is Go to Start in a playing list.
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sc->execute({ ShowControl::Go, "4", QString() }));
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QVERIFY(sc->execute({ ShowControl::ToStart, QString(), QString() }));
    QCOMPARE(sc->standbyStep(c), 0);
}

void ShowControl_Test::timecodeWaitsUntilAGoByHand()
{
    Chaser *a = makeList(3, "A");
    Chaser *b = makeList(3, "B");
    ShowControl *sc = m_doc->showControl();
    MasterTimer *timer = m_doc->masterTimer();
    QSignalSpy changed(sc, &ShowControl::timecodeWaitsChanged);
    const auto run = [&](ShowControl::Command command, Chaser *chaser, ShowControl::Route route) {
        ShowControl::Request r;
        r.command = command;
        r.chaser = chaser != nullptr ? chaser->id() : UINT_MAX;
        const bool done = sc->run(r, route);
        for (int i = 0; i < 3; ++i)
            timer->timerTick();
        return done;
    };
    m_doc->setMode(Doc::Operate);
    QVERIFY(!sc->timecodeWaits(a->id()));

    // Each its own Stop: a GO on the other list is not for this one.
    QVERIFY(run(ShowControl::Go, a, ShowControl::RouteKey));
    QVERIFY(run(ShowControl::Go, b, ShowControl::RouteKey));
    QVERIFY(run(ShowControl::Stop, a, ShowControl::RouteKey));
    QCOMPARE(changed.count(), 1);
    QVERIFY(run(ShowControl::Go, b, ShowControl::RouteRunTab));
    QVERIFY(sc->timecodeWaits(a->id()));
    QVERIFY(!sc->timecodeWaits(b->id()));
    // Timecode's own GO is no hand's (TimecodeCues asks before it sends one).
    QVERIFY(run(ShowControl::Go, a, ShowControl::RouteTimecode));
    QVERIFY(sc->timecodeWaits(a->id()));
    QVERIFY(run(ShowControl::Go, a, ShowControl::RouteOsc));
    QVERIFY(!sc->timecodeWaits(a->id()));

    // Stop All: a GO by hand on any list, and timecode plays them all.
    QVERIFY(run(ShowControl::Stop, a, ShowControl::RouteKey));
    QVERIFY(run(ShowControl::AllOff, nullptr, ShowControl::RouteKey));
    QVERIFY(sc->timecodeWaits());
    QVERIFY(sc->timecodeWaits(b->id()));
    // A visit to Design is not one.
    m_doc->setMode(Doc::Design);
    m_doc->setMode(Doc::Operate);
    QVERIFY(sc->timecodeWaits(b->id()));
    QVERIFY(run(ShowControl::Go, b, ShowControl::RouteKey));
    QVERIFY(!sc->timecodeWaits());
    QVERIFY(!sc->timecodeWaits(b->id()));
    QVERIFY(sc->timecodeWaits(a->id()));        // its own Stop before that
    QVERIFY(run(ShowControl::Go, a, ShowControl::RouteKey));
    QVERIFY(!sc->timecodeWaits(a->id()));

    // Reset is back to the top, not a stop.
    QVERIFY(run(ShowControl::Reset, a, ShowControl::RouteMsc));
    QVERIFY(!sc->timecodeWaits(a->id()));

    // Stopped while working on it: not the show's.
    QVERIFY(run(ShowControl::AllOff, nullptr, ShowControl::RouteKey));
    QVERIFY(run(ShowControl::Go, b, ShowControl::RouteKey));
    m_doc->setMode(Doc::Design);
    QVERIFY(run(ShowControl::AllOff, nullptr, ShowControl::RouteKey));
    QVERIFY(sc->timecodeWaits(b->id()));
    m_doc->setMode(Doc::Operate);
    QVERIFY(!sc->timecodeWaits());
    QVERIFY(!sc->timecodeWaits(b->id()));

    // Another show starts with none.
    QVERIFY(run(ShowControl::AllOff, nullptr, ShowControl::RouteKey));
    sc->reset();
    QVERIFY(!sc->timecodeWaits());
}

void ShowControl_Test::fadeAndStopIsToldAsStopAllIs()
{
    Chaser *c = makeList(5, "Main");
    ShowControl *sc = m_doc->showControl();
    m_doc->setMode(Doc::Operate);
    QVERIFY(sc->execute({ ShowControl::Go, "4", QString() }));
    MasterTimer *timer = m_doc->masterTimer();
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(c->isRunning());
    QSignalSpy stopped(sc, &ShowControl::cueListStopped);
    bool running = true;
    connect(sc, &ShowControl::cueListStopped, this, [&running, c]() { running = c->isRunning(); });
    timer->start();                             // it waits for the ticks
    FixtureRest::stopAll(m_doc, 1000);
    timer->stop();
    QCOMPARE(stopped.count(), 1);
    QCOMPARE(stopped.first().first().toUInt(), quint32(UINT_MAX));
    QVERIFY(!running);                          // told once it has
}

void ShowControl_Test::aCueThatIsntThereDoesNothing()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(3, "Main");
    makeList(2, "Other");
    ShowControl *sc = m_doc->showControl();
    QSignalSpy said(sc, &ShowControl::commandHandled);

    // Two lists and no main one.
    QVERIFY(!sc->execute({ ShowControl::Go, "1", QString() }));
    QVERIFY(said.last().at(0).toString().contains("no main cue list"));

    sc->setMainCueList(c->id());
    QVERIFY(!sc->execute({ ShowControl::Go, "9", QString() }));
    QVERIFY(said.last().at(0).toString().contains("no such cue"));
    QVERIFY(!sc->execute({ ShowControl::Go, "1", "7" }));
    QVERIFY(said.last().at(0).toString().contains("no cue list 7"));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(!c->isRunning());
}

/** A GO from a board, a phone or a clock is heard while a show opens (its
 *  progress is drawn, and what waits is delivered then). It started a list
 *  that was half read, on the timer's thread, while the rest was put in. */
void ShowControl_Test::nothingStartsWhileAShowIsStillOpening()
{
    makeList(20, "Main");
    QBuffer file;
    QVERIFY(file.open(QIODevice::ReadWrite));
    {
        QXmlStreamWriter xml(&file);
        xml.writeStartDocument();
        QVERIFY(m_doc->saveXML(&xml));
        xml.writeEndDocument();
    }
    file.seek(0);

    Doc another(nullptr);
    ShowControl *sc = another.showControl();
    MasterTimer *timer = another.masterTimer();
    QSignalSpy handled(sc, &ShowControl::commandHandled);
    int asked = 0;
    connect(&another, &Doc::loadProgress, this, [&]() {
        for (Function *f : another.functions())
        {
            if (f->type() != Function::ChaserType)
                continue;
            ++asked;
            ShowControl::Request go;
            go.command = ShowControl::Go;
            go.chaser = f->id();
            QVERIFY(!sc->run(go, ShowControl::RouteControlMap));
            f->start(timer, FunctionParent::master());      // a hit's button
            QVERIFY(!f->isRunning());
            QVERIFY(f->sources().isEmpty());
        }
        QVERIFY(sc->allOff(ShowControl::RouteControlMap));  // never refused
        timer->timerTick();
        QCOMPARE(timer->runningFunctions(), 0);
    });

    QXmlStreamReader xml(&file);
    QVERIFY(xml.readNextStartElement());
    QVERIFY(another.loadXML(xml));
    QVERIFY(asked > 0);
    QVERIFY(handled.first().first().toString().contains("still opening"));
    QCOMPARE(timer->runningFunctions(), 0);

    // Open: the same GO plays.
    const QList<Function*> lists = another.functionsByType(Function::ChaserType);
    QCOMPARE(lists.size(), 1);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = lists.first()->id();
    QVERIFY(sc->run(go, ShowControl::RouteControlMap));
    timer->timerTick();
    QVERIFY(lists.first()->isRunning());
    lists.first()->stopAndWait();
}

void ShowControl_Test::mscIsDecoded()
{
    ShowControl::Request r;

    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x01, QByteArray("12.5\0" "2", 6)), 1, &r));
    QCOMPARE(r.command, ShowControl::Go);
    QCOMPARE(r.cue, QString("12.5"));
    QCOMPARE(r.list, QString("2"));

    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x01, QByteArray()), 1, &r));
    QCOMPARE(r.cue, QString());               // GO with no cue: the next

    QVERIFY(ShowControl::parseMsc(msc(1, 0x7F, 0x02, QByteArray()), 1, &r));
    QCOMPARE(r.command, ShowControl::Pause);  // MSC STOP halts; RESUME goes on
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x03, QByteArray()), 1, &r));
    QCOMPARE(r.command, ShowControl::Resume);
    QVERIFY(ShowControl::parseMsc(msc(1, 0x02, 0x05, QByteArray("4", 1)), 1, &r));
    QCOMPARE(r.command, ShowControl::Load);
    QCOMPARE(r.cue, QString("4"));
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x08, QByteArray()), 1, &r));
    QCOMPARE(r.command, ShowControl::AllOff);
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x0A, QByteArray()), 1, &r));
    QCOMPARE(r.command, ShowControl::Reset);
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x0B, QByteArray("3", 1)), 1, &r));
    QCOMPARE(r.command, ShowControl::Stop);   // GO_OFF

    // TIMED_GO: the time comes first, and is ignored.
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x04, QByteArray("\x00\x00\x05\x00\x00" "7", 6)), 1, &r));
    QCOMPARE(r.command, ShowControl::Go);
    QCOMPARE(r.cue, QString("7"));

    // Without its F0 / F7.
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x01, "8").mid(1).chopped(1), 1, &r));
    QCOMPARE(r.cue, QString("8"));

    // Not ours to carry out: a sound command, an unknown command, not MSC.
    QVERIFY(!ShowControl::parseMsc(msc(1, 0x10, 0x01, "1"), 1, &r));
    QVERIFY(!ShowControl::parseMsc(msc(1, 0x01, 0x06, "1"), 1, &r));     // SET
    QVERIFY(!ShowControl::parseMsc(QByteArray("\xF0\x7F\x01\x01\x01\x00\x00\x00\x00\xF7", 10), 1, &r)); // MTC
    QVERIFY(!ShowControl::parseMsc(QByteArray(), 1, &r));
}

void ShowControl_Test::mscIsOnlyForUs()
{
    ShowControl::Request r;
    QVERIFY(ShowControl::parseMsc(msc(5, 0x01, 0x01, "1"), 5, &r));
    QVERIFY(!ShowControl::parseMsc(msc(6, 0x01, 0x01, "1"), 5, &r));     // another device
    QVERIFY(ShowControl::parseMsc(msc(0x7F, 0x01, 0x01, "1"), 5, &r));   // all-call
    QVERIFY(ShowControl::parseMsc(msc(0x72, 0x01, 0x01, "1"), 5, &r));   // a group
}

void ShowControl_Test::mscFromAPatchedInputFiresTheCue()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();

    // As a patched MIDI input hands it on (Doc wires the map to us).
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, "2"));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(c->isRunning());
    QCOMPARE(c->currentStepIndex(), 1);

    // Turned off, it's ignored.
    sc->setMscEnabled(false);
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, "3"));
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 1);

    // Said to be MSC, from the universe it came in on; GO pressed here isn't.
    sc->setMscEnabled(true);
    QSignalSpy from(sc, &ShowControl::commandFrom);
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, "3"));
    sc->execute({ ShowControl::Go, QString(), QString() });
    QCOMPARE(from.count(), 2);
    QCOMPARE(from.at(0).at(0).value<ShowControl::Source>(), ShowControl::Msc);
    QCOMPARE(from.at(0).at(1).toUInt(), 0u);
    QCOMPARE(from.at(1).at(0).value<ShowControl::Source>(), ShowControl::Local);
    QCOMPARE(from.at(1).at(1).toUInt(), UINT_MAX);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();

    c->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
}

/* MSC from one chosen input only -- the port, by name -- or from all. */
void ShowControl_Test::mscOnlyOnTheChosenInput()
{
    QDir dir(QStringLiteral("../iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(!m_doc->ioPluginCache()->plugins().isEmpty());
    QLCIOPlugin *stub = m_doc->ioPluginCache()->plugins().at(0);
    const QStringList inputs = stub->inputs();
    QVERIFY(inputs.size() >= 3);

    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), inputs.at(0), 0));
    QVERIFY(iom->setInputPatch(1, stub->name(), inputs.at(1), 1));
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    QSignalSpy from(sc, &ShowControl::commandFrom);

    // All inputs: either one.
    QCOMPARE(sc->mscUniverses(), QList<quint32>({ 0, 1 }));
    emit iom->inputSysExReceived(0, msc(1, 0x01, 0x01, "1"));
    emit iom->inputSysExReceived(1, msc(1, 0x01, 0x01, "2"));
    QCOMPARE(from.count(), 2);

    // The second port only: the first is ignored.
    sc->setMscInput(stub->name(), inputs.at(1));
    QVERIFY(!sc->acceptsMscFrom(0));
    QVERIFY(sc->acceptsMscFrom(1));
    QCOMPARE(sc->mscUniverses(), QList<quint32>({ 1 }));
    emit iom->inputSysExReceived(0, msc(1, 0x01, 0x01, "3"));
    QCOMPARE(from.count(), 2);
    emit iom->inputSysExReceived(1, msc(1, 0x01, 0x01, "3"));
    QCOMPARE(from.count(), 3);
    QCOMPARE(from.last().at(1).toUInt(), 1u);

    // A port not patched in this show: nothing answered, no fall-back to all.
    sc->setMscInput(stub->name(), inputs.at(2));
    QVERIFY(sc->mscUniverses().isEmpty());
    emit iom->inputSysExReceived(0, msc(1, 0x01, 0x01, "1"));
    emit iom->inputSysExReceived(1, msc(1, 0x01, 0x01, "1"));
    QCOMPARE(from.count(), 3);

    // Moved to another universe, the port is still the port.
    QVERIFY(iom->setInputPatch(3, stub->name(), inputs.at(2), 2));
    QCOMPARE(sc->mscUniverses(), QList<quint32>({ 3 }));
    emit iom->inputSysExReceived(3, msc(1, 0x01, 0x01, "1"));
    QCOMPARE(from.count(), 4);

    sc->setMscInput(QString(), QString());
    QCOMPARE(sc->mscUniverses(), QList<quint32>({ 0, 1, 3 }));

    c->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
}

/* The timecode source is a universe of the show's patch: saved with it,
   back on load, and one naming no universe of the show is "any". */
void ShowControl_Test::theTimecodeSourceIsSavedWithTheShow()
{
    auto save = [](Doc *doc) {
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        doc->saveXML(&w);
        w.writeEndDocument();
        return xml;
    };
    auto load = [](Doc *doc, const QByteArray &xml) {
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        return doc->loadXML(r, true);
    };

    // "Any" isn't written at all.
    QVERIFY(!save(m_doc).contains("<Timecode"));

    m_doc->timecodeSource()->setSourceUniverse(2);
    const QByteArray xml = save(m_doc);
    QVERIFY2(xml.contains("<Timecode Source=\"2\"/>"), xml.constData());

    Doc other(this);
    QSignalSpy changed(other.timecodeSource(), &TimecodeSource::sourceUniverseChanged);
    QVERIFY(load(&other, xml));
    QCOMPARE(other.timecodeSource()->sourceUniverse(), qint32(2));
    QCOMPARE(changed.count(), 1);           // the chip and Connections follow

    // A new show starts on "any".
    other.clearContents();
    QCOMPARE(other.timecodeSource()->sourceUniverse(), qint32(-1));

    // A universe this show doesn't have: ignored.
    QByteArray bad = xml;
    bad.replace("<Timecode Source=\"2\"/>", "<Timecode Source=\"99\"/>");
    Doc third(this);
    QVERIFY(load(&third, bad));
    QCOMPARE(third.timecodeSource()->sourceUniverse(), qint32(-1));
    bad.replace("<Timecode Source=\"99\"/>", "<Timecode Source=\"x\"/>");
    Doc fourth(this);
    QVERIFY(load(&fourth, bad));
    QCOMPARE(fourth.timecodeSource()->sourceUniverse(), qint32(-1));
}

void ShowControl_Test::oscIsDecoded()
{
    auto one = [](const QByteArray &d) {
        const QList<ShowControl::Request> l = ShowControl::parseOsc(d);
        return l.count() == 1 ? l.first() : ShowControl::Request{ ShowControl::Reset, "none", "none" };
    };

    // QLab's own: /go with no argument.
    ShowControl::Request r = one(osc("/go"));
    QCOMPARE(r.command, ShowControl::Go);
    QCOMPARE(r.cue, QString());
    QCOMPARE(r.list, QString());

    QCOMPARE(one(osc("/go", 12.5f)).cue, QString("12.5"));
    QCOMPARE(one(osc("/go", 4.2f)).cue, QString("4.2"));     // not 4.199999809
    QCOMPARE(one(osc("/go", 7)).cue, QString("7"));
    QCOMPARE(one(osc("/go", QString("A1"))).cue, QString("A1"));
    QCOMPARE(one(osc("/go/3")).cue, QString("3"));
    QCOMPARE(one(osc("/cue/4.5/start")).cue, QString("4.5"));
    QCOMPARE(one(osc("/cue/4/GO")).command, ShowControl::Go);
    QCOMPARE(one(osc("/cue/4/load")).command, ShowControl::Load);
    QCOMPARE(one(osc("/load", 4)).cue, QString("4"));
    QCOMPARE(one(osc("/cue/4/stop")).command, ShowControl::Stop);

    r = one(osc("/qlcconsole/list/2/go/5"));
    QCOMPARE(r.command, ShowControl::Go);
    QCOMPARE(r.list, QString("2"));
    QCOMPARE(r.cue, QString("5"));

    QCOMPARE(one(osc("/pause", 1.0f)).cue, QString());    // a button's 1 isn't a cue
    QCOMPARE(one(osc("/resume")).command, ShowControl::Resume);
    QCOMPARE(one(osc("/stop")).command, ShowControl::Stop);
    QCOMPARE(one(osc("/reset")).command, ShowControl::Reset);
    QCOMPARE(one(osc("/panic")).command, ShowControl::AllOff);
    QCOMPARE(one(osc("/alloff")).command, ShowControl::AllOff);

    QVERIFY(ShowControl::parseOsc(osc("/fader/1", 0.5f)).isEmpty());
    QVERIFY(ShowControl::parseOsc(osc("/cue/4/explode")).isEmpty());
    QVERIFY(ShowControl::parseOsc(QByteArray("junk")).isEmpty());
    QVERIFY(ShowControl::parseOsc(QByteArray()).isEmpty());

    const QList<ShowControl::Request> both =
        ShowControl::parseOsc(bundle({ osc("/load", 2), osc("/go") }));
    QCOMPARE(both.count(), 2);
    QCOMPARE(both.at(0).command, ShowControl::Load);
    QCOMPARE(both.at(1).command, ShowControl::Go);
}

void ShowControl_Test::aBundleSizeIsCheckedAgainstWhatIsThere()
{
    // One good message, then a size that isn't true: the good one is heard.
    const QByteArray good = bundle({ osc("/go") });
    for (const quint32 size : { 0x7FFFFFFFu, 0x7FFFFFF0u, 0x80000000u, 0xFFFFFFFFu, 0u, 1000u, 9u })
    {
        QByteArray d = good;
        const quint32 be = qToBigEndian(size);
        d.append(reinterpret_cast<const char *>(&be), 4);
        d.append(8, '\0');
        const QList<ShowControl::Request> l = ShowControl::parseOsc(d);
        QVERIFY2(l.count() == 1, qPrintable(QString::number(size, 16)));
        QCOMPARE(l.first().command, ShowControl::Go);
    }
}

void ShowControl_Test::oscFiresTheCue()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(3, "Main");
    Chaser *other = makeList(3, "Other");
    other->setCueListNumber("2");
    m_doc->showControl()->setMainCueList(c->id());

    QSignalSpy from(m_doc->showControl(), &ShowControl::commandFrom);
    QCOMPARE(m_doc->showControl()->handleOsc(osc("/cue/3/start")), 1);
    QCOMPARE(m_doc->showControl()->handleOsc(osc("/list/2/go")), 1);
    QCOMPARE(from.count(), 2);
    QCOMPARE(from.at(0).at(0).value<ShowControl::Source>(), ShowControl::Osc);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 2);
    QVERIFY(other->isRunning());
    QCOMPARE(other->currentStepIndex(), 0);

    QCOMPARE(m_doc->showControl()->handleOsc(osc("/panic")), 1);
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QVERIFY(!c->isRunning());
    QVERIFY(!other->isRunning());
}

void ShowControl_Test::removingTheMainListForgetsIt()
{
    Chaser *c = makeList(1, "Main");
    makeList(1, "Other");
    m_doc->showControl()->setMainCueList(c->id());
    QVERIFY(m_doc->deleteFunction(c->id()));
    QCOMPARE(m_doc->showControl()->mainCueList(), quint32(UINT_MAX));
}

/* A skipped step: GO, Next and Back pass over it; a jump straight to it
   (GO cue 2) still plays it. Saved with the show. */
void ShowControl_Test::skippedStepsArePassedOver()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(5, "Main");
    ShowControl *sc = m_doc->showControl();
    c->setStepSkipped(0, true);
    c->setStepSkipped(2, true);
    QVERIFY(c->isStepSkipped(2));
    QCOMPARE(c->firstPlayableStep(), 1);

    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(c->currentStepIndex(), 1);         // 1 is skipped
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(c->currentStepIndex(), 3);         // past 3
    QVERIFY(sc->execute({ ShowControl::Back, QString(), QString() }));
    tick();
    QCOMPARE(c->currentStepIndex(), 1);         // back past it too
    QVERIFY(sc->execute({ ShowControl::Go, "3", QString() }));
    tick();
    QCOMPARE(c->currentStepIndex(), 2);         // asked for by number: played

    // Every step skipped: GO from stopped has nothing to play.
    c->stop(FunctionParent::master());
    tick();
    for (int i = 0; i < c->stepsCount(); ++i)
        c->setStepSkipped(i, true);
    QCOMPARE(c->firstPlayableStep(), -1);
    QVERIFY(!sc->execute({ ShowControl::Go, QString(), QString() }));

    // Saved, and copied with the step.
    c->setStepSkipped(1, false);
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(c->saveXML(&w));
    }
    QVERIFY(xml.contains("Skip=\"1\""));
    Chaser loaded(m_doc);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(loaded.loadXML(r));
    QVERIFY(loaded.isStepSkipped(0));
    QVERIFY(!loaded.isStepSkipped(1));
    QVERIFY(ChaserStep::fromVariant(loaded.steps().at(0).toVariant()).skip);
}

/* Steps that run on by themselves (a hold) pass over a skipped one too. */
void ShowControl_Test::autoFollowPassesOverSkippedSteps()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(4, "Main");
    c->setDuration(MasterTimer::tick() * 3);     // each step: three ticks
    c->setRunOrder(Function::SingleShot);
    c->setStepSkipped(1, true);

    QList<int> played;
    c->start(timer, FunctionParent::master());
    for (int i = 0; i < 40; ++i)
    {
        timer->timerTick();
        const int now = c->currentStepIndex();
        if (c->isRunning() && now >= 0 && (played.isEmpty() || played.last() != now))
            played << now;
    }
    QCOMPARE(played, QList<int>({ 0, 2, 3 }));
}

/* What GO plays next: the first not skipped; then the next; a LOAD wins. */
void ShowControl_Test::standbyIsWhatGoPlaysNext()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(4, "Main");
    ShowControl *sc = m_doc->showControl();
    c->setStepSkipped(0, true);
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    QCOMPARE(sc->standbyStep(c), 1);
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(sc->standbyStep(c), 2);
    QVERIFY(sc->execute({ ShowControl::Load, "4", QString() }));
    QCOMPARE(sc->standbyStep(c), 3);
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(c->currentStepIndex(), 3);
    QCOMPARE(sc->standbyStep(c), 1);            // looping round, past the skipped one

    QCOMPARE(ShowControl::parseOsc(QByteArray("/back\0\0\0,\0\0\0", 12)).value(0).command,
             ShowControl::Back);

    c->stop(FunctionParent::master());
    tick();
}

/*****************************************************************************
 * Sub-cues (docs/design/SUBCUES_DESIGN.md P3): 4.2 by number, /subgo, /subback, LOAD
 *****************************************************************************/

Chaser *ShowControl_Test::makeSubCueList(Chaser **inner)
{
    Chaser *in = makeList(3, "Inner");
    Chaser *list = makeList(3, "Main");
    ChaserStep step(in->id());
    step.subCues = ChaserStep::SubGo;
    list->replaceStep(step, 1);
    // Two chases: name the main one, as a show with sub-cues has to.
    m_doc->showControl()->setMainCueList(list->id());
    if (inner != nullptr)
        *inner = in;
    return list;
}

void ShowControl_Test::stopAll()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        m_doc->masterTimer()->timerTick();
}

void ShowControl_Test::aSubCueIsFoundByNumber()
{
    Chaser *inner = nullptr;
    Chaser *list = makeSubCueList(&inner);
    QCOMPARE(ShowControl::cueName(list, 1, -1), QString("2"));
    QCOMPARE(ShowControl::cueName(list, 1, 1), QString("2.S2"));

    int step = -1, sub = -1;
    QVERIFY(list->findCueOrSubCue("2.2", &step, &sub));
    QCOMPARE(step, 1);
    QCOMPARE(sub, 1);

    // A main cue numbered "2.1" wins over sub-cue 1 of cue 2.
    ChaserStep third = list->steps().at(2);
    third.cueNumber = "2.1";
    list->replaceStep(third, 2);
    QVERIFY(list->findCueOrSubCue("2.1", &step, &sub));
    QCOMPARE(step, 2);
    QCOMPARE(sub, -1);

    // A sub-cue with a number of its own answers to it.
    ChaserStep own = inner->steps().at(2);
    own.cueNumber = "2.75";
    inner->replaceStep(own, 2);
    QVERIFY(list->findCueOrSubCue("2.75", &step, &sub));
    QCOMPARE(step, 1);
    QCOMPARE(sub, 2);
    QCOMPARE(ShowControl::cueName(list, 1, 2), QString("2.S75"));
}

void ShowControl_Test::goASubCueByNumberPlaysItsCueFirst()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *inner = nullptr;
    Chaser *list = makeSubCueList(&inner);
    ShowControl *sc = m_doc->showControl();
    QSignalSpy said(sc, &ShowControl::commandHandled);
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    // From stopped: cue 2, held at its second sub-cue.
    QVERIFY(sc->execute({ ShowControl::Go, "2.2", QString() }));
    tick();
    QVERIFY(list->isRunning());
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 1);
    QVERIFY(inner->isSubCueHeld());
    QVERIFY(said.last().at(0).toString().startsWith("GO cue 2.S2"));

    // Its cue playing: just the sub-cue.
    QVERIFY(sc->execute({ ShowControl::Go, "2.3", QString() }));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 2);

    // Another cue playing: back to cue 2 first, then the sub-cue.
    QVERIFY(sc->execute({ ShowControl::Go, "3", QString() }));
    tick();
    QCOMPARE(list->currentStepIndex(), 2);
    QVERIFY(!inner->isRunning());
    QVERIFY(sc->execute({ ShowControl::Go, "2.1", QString() }));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 0);

    // Over OSC, QLab's way.
    QCOMPARE(sc->handleOsc(osc("/cue/2.3/go")), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 2);
    QCOMPARE(sc->handleOsc(osc("/go", 2.2f)), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 1);

    // Paused: a GO by number carries on from there -- a main cue, and a
    // sub-cue (the unpause used to take the GO's place, and it was lost).
    list->setPause(true);
    tick();
    QVERIFY(sc->execute({ ShowControl::Go, "3", QString() }));
    tick();
    QVERIFY(!list->isPaused());
    QCOMPARE(list->currentStepIndex(), 2);
    QVERIFY(sc->execute({ ShowControl::Go, "2.2", QString() }));
    tick();
    QCOMPARE(list->currentSubCueIndex(), 1);
    list->setPause(true);
    tick();
    QVERIFY(sc->execute({ ShowControl::Go, "2.3", QString() }));
    tick();
    QVERIFY(!list->isPaused());
    QCOMPARE(list->currentSubCueIndex(), 2);

    // No such sub-cue.
    QVERIFY(!sc->execute({ ShowControl::Go, "2.9", QString() }));
    QCOMPARE(said.last().at(1).toBool(), false);

    stopAll();
}

void ShowControl_Test::oscSubGoAndSubBackAreDecoded()
{
    auto one = [](const QByteArray &d) {
        const QList<ShowControl::Request> l = ShowControl::parseOsc(d);
        return l.count() == 1 ? l.first() : ShowControl::Request{ ShowControl::Reset, "none", "none" };
    };

    QCOMPARE(one(osc("/subgo")).command, ShowControl::SubGo);
    QCOMPARE(one(osc("/subback")).command, ShowControl::SubBack);
    QCOMPARE(one(osc("/SubGo")).command, ShowControl::SubGo);
    QCOMPARE(one(osc("/qlcconsole/subgo")).command, ShowControl::SubGo);
    // A button's 1 isn't a cue: Sub GO steps the cue playing.
    QCOMPARE(one(osc("/subgo", 1.0f)).cue, QString());
    QCOMPARE(one(osc("/subback", 1)).cue, QString());

    const ShowControl::Request r = one(osc("/list/2/subgo"));
    QCOMPARE(r.command, ShowControl::SubGo);
    QCOMPARE(r.list, QString("2"));

    QCOMPARE(ShowControl::commandName(ShowControl::SubGo), QString("SUB GO"));
    QCOMPARE(ShowControl::commandName(ShowControl::SubBack), QString("SUB BACK"));
}

void ShowControl_Test::oscSubGoAndSubBackStepTheCuePlaying()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *list = makeSubCueList();
    ShowControl *sc = m_doc->showControl();
    QSignalSpy said(sc, &ShowControl::commandHandled);
    QSignalSpy from(sc, &ShowControl::commandFrom);
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    // Stopped: nothing to step.
    QCOMPARE(sc->handleOsc(osc("/subgo")), 0);
    QVERIFY(said.last().at(0).toString().contains("isn't playing"));

    // Cue 1 is a scene: no sub-cues.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(list->currentStepIndex(), 0);
    QCOMPARE(sc->handleOsc(osc("/subgo")), 0);
    QVERIFY(said.last().at(0).toString().contains("cue 1 has no sub-cues"));

    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 0);

    QCOMPARE(sc->handleOsc(osc("/subgo")), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 1);
    QVERIFY(said.last().at(0).toString().startsWith("SUB GO cue 2.S2"));
    QCOMPARE(from.last().at(0).value<ShowControl::Source>(), ShowControl::Osc);

    QCOMPARE(sc->handleOsc(osc("/subgo")), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 2);

    // The last: Sub GO does nothing, and says so.
    QCOMPARE(sc->handleOsc(osc("/subgo")), 0);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 2);
    QVERIFY(said.last().at(0).toString().contains("end of 2"));

    QCOMPARE(sc->handleOsc(osc("/subback")), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 1);
    QCOMPARE(sc->handleOsc(osc("/subback")), 1);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 0);
    QCOMPARE(sc->handleOsc(osc("/subback")), 0);
    QVERIFY(said.last().at(0).toString().contains("first sub-cue"));

    // GO still goes on to cue 3, sub-cues left or not.
    QCOMPARE(sc->handleOsc(osc("/go")), 1);
    tick();
    QCOMPARE(list->currentStepIndex(), 2);

    // In a bundle, as one Network cue can send them.
    QCOMPARE(sc->handleOsc(bundle({ osc("/cue/2/go") })), 1);
    tick();
    QCOMPARE(sc->handleOsc(bundle({ osc("/subgo"), osc("/subgo") })), 2);
    tick();
    QVERIFY(list->currentSubCueIndex() >= 1);

    stopAll();
}

void ShowControl_Test::mscGoAndLoadASubCue()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *list = makeSubCueList();
    ShowControl *sc = m_doc->showControl();
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    ShowControl::Request r;
    QVERIFY(ShowControl::parseMsc(msc(1, 0x01, 0x01, "2.2"), 1, &r));
    QCOMPARE(r.cue, QString("2.2"));

    // MSC has no Sub GO: a numbered GO covers it.
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, "2.2"));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 1);

    // LOAD 2.3, then a GO with no cue plays it.
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x05, "2.3"));
    QCOMPARE(sc->loadedStep(list->id()), 1);
    QCOMPARE(sc->loadedSubCue(list->id()), 2);
    tick();
    QCOMPARE(list->currentSubCueIndex(), 1);    // LOAD doesn't fire
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, QByteArray()));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 2);

    stopAll();
}

void ShowControl_Test::loadASubCuePutsItOnStandby()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *list = makeSubCueList();
    ShowControl *sc = m_doc->showControl();
    QSignalSpy said(sc, &ShowControl::commandHandled);
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    QCOMPARE(sc->standbySubCue(list), -1);
    QCOMPARE(sc->handleOsc(osc("/cue/2.3/load")), 1);
    QCOMPARE(sc->standbyStep(list), 1);
    QCOMPARE(sc->standbySubCue(list), 2);
    tick();
    QVERIFY(!list->isRunning());

    // GO from stopped: cue 2, at that sub-cue; standby used up.
    QCOMPARE(sc->handleOsc(osc("/go")), 1);
    QVERIFY(said.last().at(0).toString().startsWith("GO cue 2.S3"));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 2);
    QCOMPARE(sc->loadedStep(list->id()), -1);
    QCOMPARE(sc->loadedSubCue(list->id()), -1);
    QCOMPARE(sc->standbySubCue(list), -1);
    QCOMPARE(sc->standbyStep(list), 2);         // next: cue 3

    // A main cue LOADed after a sub-cue replaces it.
    QVERIFY(sc->execute({ ShowControl::Load, "2.1", QString() }));
    QVERIFY(sc->execute({ ShowControl::Load, "1", QString() }));
    QCOMPARE(sc->standbyStep(list), 0);
    QCOMPARE(sc->standbySubCue(list), -1);

    // RESET forgets it.
    QVERIFY(sc->execute({ ShowControl::Load, "2.2", QString() }));
    QVERIFY(sc->execute({ ShowControl::Reset, QString(), QString() }));
    QCOMPARE(sc->loadedSubCue(list->id()), -1);

    stopAll();
}

void ShowControl_Test::stopASubCueOnlyWhenItsPlaying()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *list = makeSubCueList();
    ShowControl *sc = m_doc->showControl();
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };

    QVERIFY(sc->execute({ ShowControl::Go, "2.3", QString() }));
    tick();
    QVERIFY(!sc->execute({ ShowControl::Stop, "2.2", QString() }));
    QVERIFY(list->isRunning());
    QVERIFY(sc->execute({ ShowControl::Stop, "2.3", QString() }));
    tick();
    QVERIFY(!list->isRunning());

    stopAll();
}

/*****************************************************************************
 * The one GO path (docs/design/RUN_COMMANDS.md)
 *****************************************************************************/

/* No App: run() is execute(). */
void ShowControl_Test::runWithoutAHandlerExecutes()
{
    MasterTimer *timer = m_doc->masterTimer();
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QVERIFY(!sc->hasRunHandler());
    QSignalSpy handled(sc, &ShowControl::commandHandled);
    QVERIFY(sc->run({ ShowControl::Go, QStringLiteral("2"), QString() }, ShowControl::RouteOther));
    QCOMPARE(handled.count(), 1);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(c->currentStepIndex(), 1);
    stopAll();
}

/* With a handler, every run() goes to it with its route -- and only what
   the handler executes acts. */
void ShowControl_Test::runGoesThroughTheHandlerWithItsRoute()
{
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::Route> routes;
    QList<ShowControl::Command> commands;
    bool pass = false;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        routes << route;
        commands << r.command;
        return pass ? sc->execute(r) : false;
    });
    QVERIFY(sc->hasRunHandler());
    QSignalSpy handled(sc, &ShowControl::commandHandled);

    // Refused by the handler: nothing happens.
    QVERIFY(!sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    QCOMPARE(handled.count(), 0);
    QVERIFY(!c->isRunning());

    pass = true;
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteRunTab));
    QVERIFY(sc->run({ ShowControl::Load, QStringLiteral("2"), QString() }, ShowControl::RoutePad));
    QCOMPARE(handled.count(), 2);
    QCOMPARE(routes, QList<ShowControl::Route>({ ShowControl::RouteKey, ShowControl::RouteRunTab,
                                                  ShowControl::RoutePad }));
    QCOMPARE(commands, QList<ShowControl::Command>({ ShowControl::Go, ShowControl::Go, ShowControl::Load }));

    // The console's routes, and the names the notes use.
    QVERIFY(ShowControl::isConsoleRoute(ShowControl::RouteKey));
    QVERIFY(ShowControl::isConsoleRoute(ShowControl::RouteRunTab));
    QVERIFY(ShowControl::isConsoleRoute(ShowControl::RoutePad));
    for (ShowControl::Route r : { ShowControl::RouteVcRunner, ShowControl::RouteControlMap,
                                  ShowControl::RouteFocusCall, ShowControl::RouteOsc,
                                  ShowControl::RouteMsc, ShowControl::RouteTimecode, ShowControl::RouteOther })
        QVERIFY(!ShowControl::isConsoleRoute(r));
    QCOMPARE(ShowControl::routeName(ShowControl::RouteOsc), QStringLiteral("OSC"));

    sc->setRunHandler(nullptr);
    QVERIFY(!sc->hasRunHandler());
    stopAll();
}

/* OSC and MSC are routes like any other: through run(), still said to come
   from OSC / MSC. */
void ShowControl_Test::oscAndMscComeThroughRun()
{
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::Route> routes;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        routes << route;
        return sc->execute(r);
    });
    QSignalSpy from(sc, &ShowControl::commandFrom);
    QCOMPARE(sc->handleOsc(osc("/cue/2/start")), 1);
    emit m_doc->inputOutputMap()->inputSysExReceived(0, msc(1, 0x01, 0x01, "3"));
    QCOMPARE(routes, QList<ShowControl::Route>({ ShowControl::RouteOsc, ShowControl::RouteMsc }));
    QCOMPARE(from.count(), 2);
    QCOMPARE(from.at(0).at(0).value<ShowControl::Source>(), ShowControl::Osc);
    QCOMPARE(from.at(1).at(0).value<ShowControl::Source>(), ShowControl::Msc);
    sc->setRunHandler(nullptr);
    stopAll();
}

/* The handler is the UI's: a command on another thread skips it and
   executes, as before (the preview hold comes queued, by aboutToTakeStage). */
void ShowControl_Test::aRehearseHookOutlivesItsClearingOffTheThread()
{
    ShowControl *sc = m_doc->showControl();
    Chaser *c = makeList(3, "Main");
    sc->setMainCueList(c->id());

    // What the hook holds: alive while the hook (or a copy run() made) is.
    struct Held
    {
        QAtomicInt *gone;
        ~Held() { gone->storeRelease(1); }
    };
    QAtomicInt gone(0);
    QSemaphore inside, carryOn;
    QAtomicInt took(0);
    {
        std::shared_ptr<Held> held(new Held{ &gone });
        sc->setRehearse([held, &inside, &carryOn, &took](const ShowControl::Request &, ShowControl::Route) {
            inside.release();
            carryOn.acquire();
            // Still here: what it captured has not been destroyed under it.
            took.storeRelease(held->gone->loadAcquire() == 0 ? 1 : -1);
            return true;
        });
    }
    QVERIFY(sc->rehearsing());

    bool ran = false;
    QThread *t = QThread::create([&]() {
        ShowControl::Request go;
        go.command = ShowControl::Go;
        ran = sc->run(go, ShowControl::RouteMsc);
    });
    t->start();
    QVERIFY(inside.tryAcquire(1, 10000));
    // Cleared while the GO is inside the hook: it is not destroyed yet.
    sc->setRehearse(ShowControl::Rehearse());
    QVERIFY(!sc->rehearsing());
    QCOMPARE(gone.loadAcquire(), 0);
    carryOn.release();
    QVERIFY(t->wait(10000));
    delete t;
    QVERIFY(ran);
    QCOMPARE(took.loadAcquire(), 1);
    QCOMPARE(gone.loadAcquire(), 1);            // gone with the GO's copy
    QVERIFY(!c->isRunning());                   // taken: nothing played

    // Cleared: a GO from a thread is carried out again.
    t = QThread::create([&]() {
        ShowControl::Request go;
        go.command = ShowControl::Go;
        ran = sc->run(go, ShowControl::RouteMsc);
    });
    t->start();
    QVERIFY(t->wait(10000));
    delete t;
    QVERIFY(ran);                               // execute()d: the list's GO
    stopAll();
}

void ShowControl_Test::theRehearseHookSeesTheClocksGosButNeverAllOff()
{
    ShowControl *sc = m_doc->showControl();
    Chaser *c = makeList(3, "Main");
    sc->setMainCueList(c->id());
    QList<ShowControl::Route> seen;
    sc->setRehearse([&seen](const ShowControl::Request &r, ShowControl::Route route) {
        seen << route;
        return r.command == ShowControl::Go;
    });
    ShowControl::Request go;
    go.command = ShowControl::Go;
    QVERIFY(sc->run(go, ShowControl::RouteTimecode));
    QCOMPARE(seen, QList<ShowControl::Route>({ ShowControl::RouteTimecode }));
    QVERIFY(!c->isRunning());
    QVERIFY(sc->allOff(ShowControl::RouteKey));
    QCOMPARE(seen.count(), 1);
    sc->setRehearse(ShowControl::Rehearse());
}

void ShowControl_Test::runOffTheThreadExecutesDirectly()
{
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    int handled = 0;
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route) {
        ++handled;
        return sc->execute(r);
    });
    bool ok = false;
    QThread *t = QThread::create([&]() {
        ok = sc->run({ ShowControl::Load, QStringLiteral("2"), QString() }, ShowControl::RouteMsc);
    });
    t->start();
    QVERIFY(t->wait(5000));
    delete t;
    QVERIFY(ok);
    QCOMPARE(handled, 0);
    QCOMPARE(sc->loadedStep(c->id()), 1);
    sc->setRunHandler(nullptr);
}

/* wouldTakeStage(): exactly when execute() says it takes the stage. */
void ShowControl_Test::wouldTakeStageMatchesExecute()
{
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    QSignalSpy takes(sc, &ShowControl::aboutToTakeStage);
    auto check = [&](const ShowControl::Request &r) {
        const bool would = sc->wouldTakeStage(r);
        const int before = takes.count();
        sc->execute(r);
        return would == (takes.count() > before);
    };
    // No main cue list, two lists: nothing plays, nothing taken.
    makeList(1, "Other");
    QVERIFY(!sc->wouldTakeStage({ ShowControl::Go, QString(), QString() }));
    QVERIFY(check({ ShowControl::Go, QString(), QString() }));
    sc->setMainCueList(c->id());
    QVERIFY(sc->wouldTakeStage({ ShowControl::Go, QString(), QString() }));
    QVERIFY(check({ ShowControl::Go, QString(), QString() }));
    QVERIFY(check({ ShowControl::Go, QStringLiteral("9"), QString() }));       // no such cue
    QVERIFY(!sc->wouldTakeStage({ ShowControl::Go, QStringLiteral("9"), QString() }));
    QVERIFY(check({ ShowControl::Back, QString(), QString() }));
    QVERIFY(check({ ShowControl::SubGo, QStringLiteral("9"), QString() }));    // takes no cue
    QVERIFY(check({ ShowControl::Load, QStringLiteral("2"), QString() }));
    QVERIFY(!sc->wouldTakeStage({ ShowControl::Load, QStringLiteral("2"), QString() }));
    QVERIFY(check({ ShowControl::Go, QString(), QStringLiteral("7") }));       // no list 7
    QVERIFY(check({ ShowControl::Stop, QString(), QString() }));
    stopAll();
}

/*****************************************************************************
 * Back on the first cue (from the independent evaluation of 0.4.12)
 *****************************************************************************/

void ShowControl_Test::backOnTheFirstPlayedCueKeepsTheListPlaying()
{
    /* Every Show Tree list is a SingleShot chaser. Back (the pad's LT + B,
       Cmd+Shift+Return, the Run tab) on the first cue it plays asked the
       runner for the step before; there is none, so the list STOPPED -- its
       cue faded out on stage -- while ShowControl reported the cue as
       staying. Now the cue stays, the list plays on, and the line says so;
       nothing is logged as a cue change. The same with the first cue
       skipped and Back from the second, and for a Back sent straight to
       the chaser (a route that doesn't come through ShowControl). */
    MasterTimer *timer = m_doc->masterTimer();
    auto tick = [timer]() { for (int i = 0; i < 3; ++i) timer->timerTick(); };
    ShowControl *sc = m_doc->showControl();
    Chaser *c = makeList(3, "Main");
    c->setRunOrder(Function::SingleShot);      // as every Show Tree list
    QSignalSpy said(sc, &ShowControl::commandHandled);
    int taken = 0;
    QObject counting;                           // goes with the test, whatever fails
    connect(sc, &ShowControl::cueTaken, &counting, [&taken]() { ++taken; });
    for (bool firstSkipped : { false, true })
    {
        c->setStepSkipped(0, firstSkipped);
        QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
        tick();
        const int first = firstSkipped ? 1 : 0;
        QCOMPARE(c->currentStepIndex(), first);    // the first cue played
        said.clear();
        taken = 0;
        QVERIFY(sc->execute({ ShowControl::Back, QString(), QString() }));
        tick();
        const bool running = c->isRunning();
        const int at = c->currentStepIndex();
        // Straight to the chaser: the runner keeps it too.
        ChaserAction back;
        back.m_action = ChaserPreviousStep;
        back.m_stepIndex = -1;
        back.m_masterIntensity = 1.0;
        back.m_stepIntensity = 1.0;
        back.m_fadeMode = Chaser::FromFunction;
        c->setAction(back);
        tick();
        const bool stillRunning = c->isRunning();
        const int stillAt = c->currentStepIndex();
        c->stop(FunctionParent::master());
        tick();
        QVERIFY2(running, qPrintable(QString("Back on the first cue played (step %1%2) stopped the list")
                                         .arg(first + 1).arg(firstSkipped ? ", step 1 skipped" : "")));
        QCOMPARE(at, first);
        QCOMPARE(said.count(), 1);
        QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("is the first: it stays")),
                 qPrintable(said.last().at(0).toString()));
        QCOMPARE(taken, 0);                        // no cue change logged
        QVERIFY2(stillRunning, "Back sent to the chaser on its first cue stopped the list");
        QCOMPARE(stillAt, first);
    }
}

QTEST_MAIN(ShowControl_Test)

/*****************************************************************************
 * QLab out
 *****************************************************************************/

void ShowControl_Test::aGoSendsOscAndMscWithTheCueNumber()
{
    Chaser *c = makeList(3, "Main");
    ChaserStep step = c->steps().at(1);
    step.cueNumber = "12.5";
    c->replaceStep(step, 1);
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());

    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    o.oscPort = 53000;
    o.mscEnabled = true;
    o.mscOutput = "IAC Driver Bus 1";
    o.mscDevice = 3;
    sc->setOutSettings(o);

    ShowControl::Request r;
    r.cue = "12.5";
    QVERIFY(sc->execute(r));
    QCOMPARE(got.count(), 2);
    QCOMPARE(got.at(0).kind, ShowControl::OutMessage::Osc);
    QCOMPARE(got.at(0).host, QString("127.0.0.1"));
    QCOMPARE(got.at(0).port, 53000);
    // "/cue/12.5/start" is 15 bytes: a NUL and padding to 16, then ",\0\0\0"
    QCOMPARE(got.at(0).data, QByteArray("/cue/12.5/start\0,\0\0\0", 20));
    QCOMPARE(got.at(1).kind, ShowControl::OutMessage::Msc);
    QCOMPARE(got.at(1).line, QString("IAC Driver Bus 1"));
    QCOMPARE(got.at(1).data, QByteArray::fromHex("f07f0302010131322e35f7"));

    // And the encoders agree with the decoder.
    ShowControl::Request back;
    QVERIFY(ShowControl::parseMsc(got.at(1).data, 3, &back));
    QCOMPARE(back.command, ShowControl::Go);
    QCOMPARE(back.cue, QString("12.5"));

    // Only digits and points go into a message; nothing left, no message (a
    // GO with no number would be the next cue).
    QCOMPARE(ShowControl::mscGo(3, QString::fromUtf8("1\xc3\xb7" "2.5a\n")), QByteArray::fromHex("f07f03020101" "31322e35" "f7"));
    QVERIFY(ShowControl::mscGo(3, QStringLiteral("Act two")).isEmpty());
    for (const ShowControl::OutMessage &m : sc->outMessagesFor(c, 1, QStringLiteral("Act two")))
        QVERIFY(m.kind != ShowControl::OutMessage::Msc);

    // GO with no cue plays the next one: it is sent too (the cue it played).
    got.clear();
    stopAll();
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    o.oscPath = "/go";
    sc->setOutSettings(o);
    QVERIFY(sc->execute(ShowControl::Request()));       // from stopped: cue 1
    QCOMPARE(got.at(0).data, QByteArray("/go\0,\0\0\0", 8));
    QCOMPARE(got.at(1).data, QByteArray::fromHex("f07f03020101" "31" "f7"));
    got.clear();
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QVERIFY(sc->execute(ShowControl::Request()));       // the next: 12.5
    QCOMPARE(got.at(1).data, QByteArray::fromHex("f07f03020101" "31322e35" "f7"));
    stopAll();
}

/* A sub-cue is shown as 2.S2; other gear is sent 2.2, as ever (an MSC cue
   number is digits and dots), and may send either. */
void ShowControl_Test::otherGearKeepsTheOldSubCueNumbers()
{
    Chaser *list = makeSubCueList();
    ShowControl *sc = m_doc->showControl();
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    o.mscEnabled = true;
    o.mscOutput = "IAC Driver Bus 1";
    o.mscDevice = 3;
    sc->setOutSettings(o);
    QVERIFY(sc->execute({ ShowControl::Go, "2.S2", QString() }));
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(list->currentSubCueIndex(), 1);
    QCOMPARE(got.count(), 2);
    QVERIFY2(got.at(0).data.startsWith("/cue/2.2/start"), got.at(0).data.constData());
    QCOMPARE(got.at(1).data, QByteArray::fromHex("f07f03020101" "322e32" "f7"));

    QCOMPARE(sc->handleOsc(osc("/cue/2.3/go")), 1);
    m_doc->masterTimer()->timerTick();
    QCOMPARE(list->currentSubCueIndex(), 2);
    QCOMPARE(sc->handleOsc(osc("/cue/2.S1/go")), 1);
    m_doc->masterTimer()->timerTick();
    QCOMPARE(list->currentSubCueIndex(), 0);
    stopAll();
}

/* Q203 (answered 2026-11-03): a real GO is a real GO. Blind hides edits from
   the stage; a GO in a normal show still sends QLab / OSC / MSC. */
void ShowControl_Test::aGoInBlindSendsInANormalShow()
{
    Chaser *c = makeList(3, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    sc->setOutSettings(o);
    QSignalSpy held(sc, &ShowControl::outHeld);

    QVERIFY(m_doc->inputOutputMap()->setOutputInhibited(true));
    QVERIFY(sc->execute(ShowControl::Request()));
    QCOMPARE(got.count(), 1);
    QCOMPARE(held.count(), 0);
    m_doc->inputOutputMap()->setOutputInhibited(false);
    stopAll();
}

/* Q203: Teaching's instructor flags -- show control out is held in a
   Teaching show (default), let through by AllowShowControl; and optionally
   held while Blind. Held is not kept: the next GO sends as normal. */
void ShowControl_Test::teachingHoldsShowControlOutByItsInstructorFlags()
{
    Chaser *c = makeList(4, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    sc->setOutSettings(o);
    QSignalSpy held(sc, &ShowControl::outHeld);
    TeachingSettings *t = m_doc->teachingSettings();
    auto go = [&]() {
        for (int i = 0; i < 3; ++i)
            m_doc->masterTimer()->timerTick();
        return sc->execute(ShowControl::Request());
    };

    // Teaching on, defaults: held, and the reason is named.
    t->setEnabled(true);
    QVERIFY(go());
    QCOMPARE(got.count(), 0);
    QCOMPARE(held.count(), 1);
    QVERIFY2(held.last().at(0).toString().contains("Teaching"), qPrintable(held.last().at(0).toString()));

    // Let through: the next GO sends, nothing from the held one comes late.
    t->setAllowShowControl(true);
    QVERIFY(go());
    QCOMPARE(got.count(), 1);
    QCOMPARE(held.count(), 1);

    // Blind, default: sends. Blind, held: held, named; Blind off: sends again.
    QVERIFY(m_doc->inputOutputMap()->setOutputInhibited(true));
    QVERIFY(go());
    QCOMPARE(got.count(), 2);
    t->setHoldShowControlInBlind(true);
    QVERIFY(go());
    QCOMPARE(got.count(), 2);
    QCOMPARE(held.count(), 2);
    QVERIFY2(held.last().at(0).toString().contains("Blind"), qPrintable(held.last().at(0).toString()));
    m_doc->inputOutputMap()->setOutputInhibited(false);
    QVERIFY(go());
    QCOMPARE(got.count(), 3);

    // Teaching off: the flags do nothing.
    t->setEnabled(false);
    t->setAllowShowControl(false);
    QVERIFY(go());
    QCOMPARE(got.count(), 4);
    stopAll();
}

void ShowControl_Test::aCueWithoutANumberIsLeftOutWhenOnlyNumberedAreSent()
{
    Chaser *c = makeList(3, "Main");
    ChaserStep step = c->steps().at(1);
    step.cueNumber = "20";
    c->replaceStep(step, 1);
    QVERIFY(!c->stepHasCueNumber(0));
    QVERIFY(c->stepHasCueNumber(1));
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.mscEnabled = true;
    o.mscOutput = "Out";
    o.cues = ShowControl::OutNumberedCues;
    sc->setOutSettings(o);

    ShowControl::Request r;
    r.cue = "1";                                  // no number of its own: its position
    QVERIFY(sc->execute(r));
    QVERIFY(got.isEmpty());
    r.cue = "20";
    QVERIFY(sc->execute(r));
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.at(0).data, QByteArray::fromHex("f07f01020101" "3230" "f7"));

    // Every cue: the unnumbered one goes too, by its position.
    got.clear();
    o.cues = ShowControl::OutAllCues;
    sc->setOutSettings(o);
    r.cue = "1";
    QVERIFY(sc->execute(r));
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.at(0).data, QByteArray::fromHex("f07f01020101" "31" "f7"));
    stopAll();
}

void ShowControl_Test::aDisabledSendSendsNothing()
{
    Chaser *c = makeList(2, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;        // everything set, nothing switched on
    o.oscHost = "127.0.0.1";
    o.mscOutput = "Out";
    sc->setOutSettings(o);
    ShowControl::Request r;
    r.cue = "1";
    QVERIFY(sc->execute(r));
    QVERIFY(got.isEmpty());

    // On, but with nowhere to send: nothing either.
    o.oscEnabled = true;
    o.oscHost.clear();
    o.mscEnabled = true;
    o.mscOutput.clear();
    sc->setOutSettings(o);
    r.cue = "2";
    QVERIFY(sc->execute(r));
    QVERIFY(got.isEmpty());
    stopAll();
}

void ShowControl_Test::aGoThatFindsNothingSendsNothing()
{
    Chaser *c = makeList(2, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    sc->setOutSettings(o);

    ShowControl::Request r;
    r.cue = "99";
    QVERIFY(!sc->execute(r));                     // no such cue
    r.cue.clear();
    r.list = "7";
    QVERIFY(!sc->execute(r));                     // no such list
    ShowControl::Request stop;
    stop.command = ShowControl::Stop;
    sc->execute(stop);                            // not a GO
    QVERIFY(got.isEmpty());
}

void ShowControl_Test::aCommandFromOscOrMscIsNotEchoed()
{
    Chaser *c = makeList(2, "Main");
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    sc->setOutSettings(o);

    QCOMPARE(sc->handleOsc(osc("/cue/2/start")), 1);
    sc->handleSysEx(0, msc(1, 1, 1, "1"));
    QVERIFY(got.isEmpty());
    QVERIFY(sc->execute(ShowControl::Request()));  // this console's GO: sent
    QCOMPARE(got.count(), 1);
    stopAll();
}

void ShowControl_Test::theOutSettingsAreSavedWithTheShow()
{
    ShowControl *sc = m_doc->showControl();
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "192.168.1.20";
    o.oscPort = 53001;
    o.oscLine = "192.168.1.5";
    o.oscPath = "/go";
    o.mscEnabled = true;
    o.mscOutput = "IAC Driver Bus 1";
    o.mscDevice = 7;
    o.cues = ShowControl::OutNumberedCues;
    sc->setOutSettings(o);

    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        w.writeStartElement("Test");
        QVERIFY(sc->saveXML(&w));
        w.writeEndElement();
        w.writeEndDocument();
    }
    sc->reset();
    QVERIFY(!(sc->outSettings() == o));
    QXmlStreamReader r(xml);
    r.readNextStartElement();                       // Test
    r.readNextStartElement();                       // ShowControl
    QVERIFY(sc->loadXML(r));
    QVERIFY(sc->outSettings() == o);

    // The defaults are not written: a show without it is as it was.
    sc->reset();
    QByteArray plain;
    {
        QXmlStreamWriter w(&plain);
        QVERIFY(sc->saveXML(&w));
    }
    QVERIFY(plain.isEmpty());
}
