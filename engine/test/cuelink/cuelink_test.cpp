/*
  Q Light Controller Plus
  cuelink_test.cpp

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
#include <QXmlStreamWriter>
#include <QSignalSpy>
#include <QBuffer>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#undef protected
#undef private
#include "cuelink_test.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "showtreemodel.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "qlcpalette.h"
#include "chaserstep.h"
#include "cuesheet.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

using namespace ShowTree;

void CueLink_Test::init()
{
    m_doc = new Doc(this);
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Dim");
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(2);
    m_doc->addFixture(fxi);
    m_group = new FixtureGroup(m_doc);
    m_group->setName("Wash");
    m_doc->addFixtureGroup(m_group);
    m_group->assignFixture(fxi->id());
    m_cues.clear();
}

void CueLink_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    delete m_doc;
    m_doc = nullptr;
}

quint32 CueLink_Test::list(int cues, int holdMs)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    m_list = st->addCueList(prod, "Song");
    Target t;
    t.groups << m_group->id();
    for (int i = 0; i < cues; ++i)
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
        p->setName(QString("L%1").arg(i + 1));
        p->setValue(10 * (i + 1));
        m_doc->addPalette(p);
        const quint32 c = st->addCueNumbered(m_list, QString::number(i + 1), QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(p->id()));
        m_cues << c;
        if (holdMs >= 0)
            hold(i + 1, holdMs);
    }
    st->setCurrentProduction(prod);
    return m_list;
}

void CueLink_Test::hold(int cue, int ms)
{
    Cue c = *m_doc->showTree()->cue(m_cues[cue - 1]);
    c.hold = ms < 0 ? Function::infiniteSpeed() : uint(ms);
    m_doc->showTree()->setCue(c);
}

Chaser *CueLink_Test::chaser() const
{
    return qobject_cast<Chaser *>(m_doc->function(m_doc->showTree()->cueList(m_list)->chaser));
}

void CueLink_Test::go()
{
    m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() });
}

void CueLink_Test::back()
{
    m_doc->showControl()->execute({ ShowControl::Back, QString(), QString() });
}

void CueLink_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
}

int CueLink_Test::at(int ticks)
{
    tick(ticks);
    return chaser()->isRunning() ? chaser()->currentStepIndex() + 1 : 0;
}

QString CueLink_Test::run(int ticks)
{
    QStringList out;
    QSignalSpy spy(chaser(), &Chaser::currentStepChanged);
    tick(ticks);
    for (const QList<QVariant> &s : spy)
        out << QString::number(s.first().toInt() + 1);
    return out.join(' ');
}

int CueLink_Test::level(int channel) const
{
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    const int v = uchar(ua.first()->preGMValues().at(channel));
    m_doc->inputOutputMap()->releaseUniverses(false);
    return v;
}

/****************************************************************************
 * Link
 ****************************************************************************/

void CueLink_Test::aLinkGoesOnToItsCue()
{
    list(5);
    QVERIFY(m_doc->showTree()->setCueLink(m_cues[1], m_cues[3], Cue::LoopNone));
    QCOMPARE(m_doc->showTree()->cueLinkText(m_cues[1]), QString::fromUtf8("\u2192 4"));
    QVERIFY(chaser()->hasLinks());
    go();
    QCOMPARE(at(), 1);
    go();
    QCOMPARE(at(), 2);
    QCOMPARE(chaser()->computeNextStep(1), 3);
    go();
    QCOMPARE(at(), 4);
    QCOMPARE(level(), 40);
    go();
    QCOMPARE(at(), 5);

    // Off again: the next cue.
    QVERIFY(m_doc->showTree()->setCueLink(m_cues[1], invalidId(), Cue::LoopNone));
    QVERIFY(!chaser()->hasLinks());
}

void CueLink_Test::autoFollowTakesTheLink()
{
    list(4);
    hold(1, 100);
    QVERIFY(m_doc->showTree()->setCueLink(m_cues[0], m_cues[2], Cue::LoopNone));
    go();
    QCOMPARE(run(30), QString("1 3"));
}

void CueLink_Test::backGoesToWhereTheLinkCameFrom()
{
    list(5);
    m_doc->showTree()->setCueLink(m_cues[1], m_cues[3], Cue::LoopNone);
    go();
    QCOMPARE(at(), 1);
    go();
    QCOMPARE(at(), 2);
    go();
    QCOMPARE(at(), 4);
    QCOMPARE(chaser()->cameFrom(), 1);
    back();
    QCOMPARE(at(), 2);
    QCOMPARE(level(), 20);
    // And on by the link again.
    go();
    QCOMPARE(at(), 4);
    // Reached by a jump, Back is the cue before, as ever.
    m_doc->showControl()->execute({ ShowControl::Go, "4", QString() });
    QCOMPARE(at(), 4);
    back();
    QCOMPARE(at(), 3);
}

void CueLink_Test::aLinkToASkippedCuePlaysTheNextOne()
{
    list(5);
    m_doc->showTree()->setCueLink(m_cues[0], m_cues[2], Cue::LoopNone);
    m_doc->showTree()->setCuesSkipped({ m_cues[2] }, true);
    go();
    QCOMPARE(at(), 1);
    go();
    QCOMPARE(at(), 4);
}

void CueLink_Test::aSkippedCuesLinkIsNotTaken()
{
    list(5);
    m_doc->showTree()->setCueLink(m_cues[1], m_cues[4], Cue::LoopNone);
    m_doc->showTree()->setCuesSkipped({ m_cues[1] }, true);
    go();
    QCOMPARE(at(), 1);
    go();
    QCOMPARE(at(), 3);
}

/****************************************************************************
 * Loop
 ****************************************************************************/

void CueLink_Test::aCountedLoopPlaysItsTimesThenGoesOn()
{
    list(5, 100);
    hold(5, -1);
    QVERIFY(m_doc->showTree()->setCueLink(m_cues[2], m_cues[1], 3));
    QCOMPARE(m_doc->showTree()->cueLinkText(m_cues[2]), QString::fromUtf8("\u21ba from 2 \u00d73"));
    go();
    QCOMPARE(run(100), QString("1 2 3 2 3 2 3 4 5"));
    QCOMPARE(level(), 50);
}

void CueLink_Test::aCountedLoopGoesRoundOnGoToo()
{
    list(4);
    m_doc->showTree()->setCueLink(m_cues[2], m_cues[1], 2);
    QList<int> seen;
    Chaser::LoopState loop;
    for (int i = 0; i < 6; ++i)
    {
        go();
        seen << at();
        if (i == 0)
            QVERIFY(!chaser()->currentLoop(&loop));
        if (i == 3)
        {
            QVERIFY(chaser()->currentLoop(&loop));
            QCOMPARE(loop.first, 1);
            QCOMPARE(loop.last, 2);
            QCOMPARE(loop.pass, 2);
            QCOMPARE(loop.times, 2);
        }
    }
    QCOMPARE(seen, QList<int>({ 1, 2, 3, 2, 3, 4 }));
    QVERIFY(!chaser()->currentLoop());
}

void CueLink_Test::aLoopUntilGoGoesRoundUntilGo()
{
    list(4, 100);
    hold(4, -1);
    QVERIFY(m_doc->showTree()->setCueLink(m_cues[2], m_cues[0], Cue::LoopUntilGo));
    QCOMPARE(m_doc->showTree()->cueLinkText(m_cues[2]), QString::fromUtf8("\u21ba from 1 until GO"));
    go();
    const QString round = run(200);
    QVERIFY2(round.startsWith("1 2 3 1 2 3 1 2 3 1"), qPrintable(round));
    QVERIFY(!round.contains('4'));
    Chaser::LoopState loop;
    QVERIFY(chaser()->currentLoop(&loop));
    QCOMPARE(loop.times, int(ChaserStep::LinkUntilGo));
    go();
    QCOMPARE(at(), 4);
    QCOMPARE(run(50), QString());
}

void CueLink_Test::goAnywhereInTheLoopLeavesIt()
{
    // From its first and its middle cue, not only the last one.
    list(5, 200);
    hold(4, -1);
    m_doc->showTree()->setCueLink(m_cues[2], m_cues[0], Cue::LoopUntilGo);
    go();
    QCOMPARE(at(), 1);
    QCOMPARE(chaser()->computeNextStep(0), 3);              // GO
    QCOMPARE(chaser()->computeNextStep(0, true), 1);        // by itself
    go();
    QCOMPARE(at(), 4);
    m_doc->showControl()->execute({ ShowControl::Go, "2", QString() });
    QCOMPARE(at(), 2);
    go();
    QCOMPARE(at(), 4);
    // Back returns into the loop, where it was left.
    back();
    QCOMPARE(at(), 2);
}

void CueLink_Test::goLeavesALoopAtTheEndOfTheList()
{
    // A pre-show loop that is the whole list: GO after it ends the list.
    list(2, 100);
    m_doc->showTree()->setCueLink(m_cues[1], m_cues[0], Cue::LoopUntilGo);
    go();
    QVERIFY(run(60).startsWith("1 2 1 2"));
    QVERIFY(chaser()->isRunning());
    QCOMPARE(chaser()->computeNextStep(chaser()->currentStepIndex()), -1);
}

void CueLink_Test::aJumpCountsTheLoopFromTheStart()
{
    list(4);
    m_doc->showTree()->setCueLink(m_cues[2], m_cues[1], 2);
    for (int i = 0; i < 4; ++i)
    {
        go();
        tick(3);
    }
    QCOMPARE(at(), 2);                                      // second time round
    m_doc->showControl()->execute({ ShowControl::Go, "2", QString() });
    QCOMPARE(at(), 2);
    Chaser::LoopState loop;
    QVERIFY(chaser()->currentLoop(&loop));
    QCOMPARE(loop.pass, 1);
    go();
    QCOMPARE(at(), 3);
    go();
    QCOMPARE(at(), 2);                                      // round again
}

void CueLink_Test::backUndoesTheCount()
{
    list(4);
    m_doc->showTree()->setCueLink(m_cues[2], m_cues[1], 2);
    for (int i = 0; i < 4; ++i)
    {
        go();
        tick(3);
    }
    QCOMPARE(at(), 2);
    back();                                                 // the GO that went round, taken back
    QCOMPARE(at(), 3);
    Chaser::LoopState loop;
    QVERIFY(chaser()->currentLoop(&loop));
    QCOMPARE(loop.pass, 1);
    go();
    QCOMPARE(at(), 2);
    go();
    QCOMPARE(at(), 3);
    go();
    QCOMPARE(at(), 4);
}

void CueLink_Test::backIntoALoopThatIsOverStaysOver()
{
    list(4);
    m_doc->showTree()->setCueLink(m_cues[2], m_cues[1], 2);
    for (int i = 0; i < 6; ++i)
    {
        go();
        tick(3);
    }
    QCOMPARE(at(), 4);
    back();
    QCOMPARE(at(), 3);
    go();
    QCOMPARE(at(), 4);                                      // not two more times round
}

void CueLink_Test::aLoopWithOneCueLeftHoldsIt()
{
    // Its other cues skipped: the one left stays up, with no dip.
    list(3, 100);
    ShowTreeController *st = m_doc->showTree();
    st->setCueLink(m_cues[1], m_cues[0], Cue::LoopUntilGo);
    st->setCuesSkipped({ m_cues[0] }, true);
    hold(3, -1);
    go();
    QCOMPARE(at(), 2);
    for (int i = 0; i < 40; ++i)
    {
        tick();
        QCOMPARE(level(), 20);
        QCOMPARE(chaser()->currentStepIndex(), 1);
    }
    go();
    QCOMPARE(at(), 3);
}

void CueLink_Test::goingRoundByItselfIsNoPress()
{
    /* A cue's hazard fires for a step a GO brought (Chaser::stepRunStamped()),
       and an auto-follow after it. Round a loop with nobody pressing, it
       must not fire again. */
    list(3, 100);
    m_doc->showTree()->setCueLink(m_cues[1], m_cues[0], Cue::LoopUntilGo);
    hold(3, -1);
    go();
    QCOMPARE(at(), 1);
    QVERIFY(chaser()->stepRunStamped(chaser()->currentStepIndex()));
    while (chaser()->currentStepIndex() == 0)
        tick();
    QVERIFY(chaser()->stepRunStamped(chaser()->currentStepIndex()));                        // on from the GO's
    while (chaser()->currentStepIndex() == 1)
        tick();
    QCOMPARE(chaser()->currentStepIndex(), 0);
    QVERIFY(!chaser()->stepRunStamped(chaser()->currentStepIndex()));
    tick(8);
    QVERIFY(!chaser()->stepRunStamped(chaser()->currentStepIndex()));
    go();
    QCOMPARE(at(), 3);
    QVERIFY(chaser()->stepRunStamped(chaser()->currentStepIndex()));
}

void CueLink_Test::aLoopedCueLooksAsFromTheTop()
{
    // Only cue 2 lights the spot: round again to cue 1, it is off as it is
    // when the list plays from the top.
    list(3);
    ShowTreeController *st = m_doc->showTree();
    Fixture *spot = new Fixture(m_doc);
    spot->setAddress(10);
    spot->setUniverse(0);
    spot->setChannels(1);
    m_doc->addFixture(spot);
    FixtureGroup *spots = new FixtureGroup(m_doc);
    m_doc->addFixtureGroup(spots);
    spots->assignFixture(spot->id());
    Target t;
    t.groups << spots->id();
    const Look bright = st->cue(m_cues[2])->layers.first().looks.first();
    st->setLayerLook(m_cues[1], st->addLayer(m_cues[1], t), bright);
    st->setCueLink(m_cues[1], m_cues[0], 2);
    go();
    tick(3);
    QCOMPARE(level(), 10);
    QCOMPARE(level(10), 0);
    go();
    tick(3);
    QCOMPARE(level(), 20);
    QCOMPARE(level(10), 30);
    go();
    tick(3);
    QCOMPARE(chaser()->currentStepIndex(), 0);
    QCOMPARE(level(), 10);
    QCOMPARE(level(10), 0);
}

void CueLink_Test::loopingTheListItselfStillWorks()
{
    // No links: as before, whatever the order.
    list(3, 100);
    chaser()->setRunOrder(Function::Loop);
    go();
    const QString round = run(80);
    QVERIFY2(round.startsWith("1 2 3 1 2 3 1"), qPrintable(round));
    QCOMPARE(chaser()->cameFrom() == -1 || chaser()->cameFrom() == 2, true);
}

/* What comes next as the Run tab, the crew calls and the output rules see
   it: each step once, in the order the list goes on. */
void CueLink_Test::theStepsAheadFollowLinks()
{
    list(6);
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(chaser()->stepsAhead(0), QList<int>({ 0, 1, 2, 3, 4, 5 }));
    st->setCueLink(m_cues[1], m_cues[4], Cue::LoopNone);
    QCOMPARE(chaser()->stepsAhead(0), QList<int>({ 0, 1, 4, 5 }));
    st->setCueLink(m_cues[1], invalidId(), Cue::LoopNone);
    // In the middle of a counted loop: its earlier cues, then on.
    st->setCueLink(m_cues[3], m_cues[1], 2);
    QCOMPARE(chaser()->stepsAhead(2), QList<int>({ 2, 3, 1, 4, 5 }));
    // Back to an earlier cue for good: the list never gets past it.
    st->setCueLink(m_cues[3], m_cues[1], Cue::LoopNone);
    QCOMPARE(chaser()->stepsAhead(2), QList<int>({ 2, 3, 1 }));
}

/****************************************************************************
 * Editing
 ****************************************************************************/

void CueLink_Test::editingAroundALoopKeepsIt()
{
    list(6);
    ShowTreeController *st = m_doc->showTree();
    st->setCueLink(m_cues[4], m_cues[1], Cue::LoopUntilGo);
    // A cue in the middle, then the first, then the last one deleted.
    st->removeCue(m_cues[2]);
    QCOMPARE(st->cue(m_cues[4])->link, m_cues[1]);
    st->removeCue(m_cues[1]);
    QCOMPARE(st->cue(m_cues[4])->link, m_cues[3]);
    QCOMPARE(st->cue(m_cues[4])->loop, int(Cue::LoopUntilGo));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(m_cues[4])->link, m_cues[1]);
    st->removeCue(m_cues[4]);
    QCOMPARE(st->cue(m_cues[3])->link, m_cues[1]);          // it ends a cue earlier
    QCOMPARE(st->cue(m_cues[3])->loop, int(Cue::LoopUntilGo));
    // One cue left of it: no loop.
    st->removeCue(m_cues[1]);
    QCOMPARE(st->cue(m_cues[3])->link, invalidId());
    QCOMPARE(st->cue(m_cues[3])->loop, int(Cue::LoopNone));
}

void CueLink_Test::aLinkToADeletedCueGoesToTheNext()
{
    list(5);
    ShowTreeController *st = m_doc->showTree();
    st->setCueLink(m_cues[0], m_cues[2], Cue::LoopNone);
    st->removeCue(m_cues[2]);
    QCOMPARE(st->cue(m_cues[0])->link, m_cues[3]);
    // With nothing after it: the next cue.
    st->setCueLink(m_cues[0], m_cues[4], Cue::LoopNone);
    st->removeCue(m_cues[4]);
    QCOMPARE(st->cue(m_cues[0])->link, invalidId());
}

void CueLink_Test::duplicatePasteAndSubCues()
{
    list(4);
    ShowTreeController *st = m_doc->showTree();
    st->setCueLink(m_cues[2], m_cues[1], 4);
    const quint32 dup = st->duplicateCue(m_cues[2]);
    QCOMPARE(st->cue(dup)->link, invalidId());
    QCOMPARE(st->cue(m_cues[2])->loop, 4);
    // The whole loop pasted loops its copies; its last cue alone doesn't.
    const QList<quint32> both = st->pasteCues({ m_cues[1], m_cues[2] }, m_cues[3]);
    QCOMPARE(both.count(), 2);
    QCOMPARE(st->cue(both[1])->link, both[0]);
    QCOMPARE(st->cue(both[1])->loop, 4);
    const QList<quint32> one = st->pasteCues({ m_cues[2] }, m_cues[3]);
    QCOMPARE(st->cue(one[0])->link, invalidId());
    QCOMPARE(st->cue(one[0])->loop, int(Cue::LoopNone));
    // A sub-cue has none.
    const quint32 sub = st->addSubCue(m_cues[0], "Hit");
    QString why;
    QVERIFY(!st->setCueLink(sub, m_cues[1], Cue::LoopNone, &why));
    QVERIFY(!why.isEmpty());
}

void CueLink_Test::refusedLinks()
{
    list(4);
    ShowTreeController *st = m_doc->showTree();
    QString why;
    QVERIFY(!st->setCueLink(m_cues[1], m_cues[1], Cue::LoopNone, &why));    // itself
    QVERIFY(!why.isEmpty());
    why.clear();
    QVERIFY(!st->setCueLink(m_cues[1], m_cues[1], Cue::LoopUntilGo, &why)); // one cue
    QVERIFY(!why.isEmpty());
    why.clear();
    QVERIFY(!st->setCueLink(m_cues[1], m_cues[3], 2, &why));                // forward
    QVERIFY(!why.isEmpty());
    why.clear();
    QVERIFY(!st->setCueLink(m_cues[1], m_cues[0], 1, &why));                // once is no loop
    QVERIFY(!why.isEmpty());
    why.clear();
    const quint32 other = st->addCueList(st->currentProduction(), "Other");
    const quint32 theirs = st->addCueNumbered(other, "1", "X");
    QVERIFY(!st->setCueLink(m_cues[1], theirs, Cue::LoopNone, &why));       // another list's
    QVERIFY(!why.isEmpty());
    QCOMPARE(st->cue(m_cues[1])->link, invalidId());
}

void CueLink_Test::savedReadBackAndUndone()
{
    list(5);
    ShowTreeController *st = m_doc->showTree();
    auto saved = [&]() {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly | QIODevice::Text);
        QXmlStreamWriter w(&buffer);
        st->saveXML(&w);
        return buffer.data();
    };
    const QByteArray plain = saved();
    QVERIFY(!plain.contains("Link=") && !plain.contains("Loop="));      // nothing for a show without
    st->setCueLink(m_cues[0], m_cues[2], Cue::LoopNone);
    st->setCueLink(m_cues[2], m_cues[1], 3);
    st->setCueLink(m_cues[4], m_cues[3], Cue::LoopUntilGo);
    const QByteArray xml = saved();
    QVERIFY(xml.contains("Loop=\"3\"") && xml.contains("Loop=\"go\""));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(m_cues[4])->link, invalidId());

    QXmlStreamReader rd(xml);
    rd.readNextStartElement();
    QVERIFY(st->loadXML(rd));
    QCOMPARE(st->cue(m_cues[0])->link, m_cues[2]);
    QVERIFY(st->cue(m_cues[0])->isLink());
    QCOMPARE(st->cue(m_cues[2])->link, m_cues[1]);
    QCOMPARE(st->cue(m_cues[2])->loop, 3);
    QCOMPARE(st->cue(m_cues[4])->link, m_cues[3]);
    QCOMPARE(st->cue(m_cues[4])->loop, int(Cue::LoopUntilGo));

    // The chaser's step too: what an Operate-only read of the show plays.
    ChaserStep step(7);
    step.linkTo = 5;
    step.linkTimes = ChaserStep::LinkUntilGo;
    QBuffer buffer;
    buffer.open(QIODevice::ReadWrite | QIODevice::Text);
    QXmlStreamWriter w(&buffer);
    QVERIFY(step.saveXML(&w, 0, false));
    buffer.seek(0);
    QXmlStreamReader sr(&buffer);
    sr.readNextStartElement();
    ChaserStep back;
    int number = -1;
    QVERIFY(back.loadXML(sr, number, m_doc));
    QCOMPARE(back.linkTo, 5u);
    QCOMPARE(back.linkTimes, int(ChaserStep::LinkUntilGo));
}

/****************************************************************************
 * The command line and the cue sheet
 ****************************************************************************/

void CueLink_Test::typed_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("cue");           // the one it is on
    QTest::addColumn<int>("link");          // 0: none
    QTest::addColumn<int>("loop");
    QTest::newRow("link") << "link 5" << 3 << 5 << 0;
    QTest::newRow("link cue") << "link 1" << 3 << 1 << 0;
    QTest::newRow("loop range") << "loop 1 thru 5" << 5 << 1 << -1;
    QTest::newRow("loop range n") << "loop 1 thru 5 3" << 5 << 1 << 3;
    QTest::newRow("loop range go") << "loop 2 thru 4 go" << 4 << 2 << -1;
    // Cue 1 and 2 follow on into the selected cue 3.
    QTest::newRow("loop n") << "loop 3" << 3 << 1 << 3;
    QTest::newRow("loop go") << "loop go" << 3 << 1 << -1;
    QTest::newRow("loop") << "loop" << 3 << 1 << -1;
}

void CueLink_Test::typed()
{
    QFETCH(QString, line);
    QFETCH(int, cue);
    QFETCH(int, link);
    QFETCH(int, loop);
    list(5);
    hold(1, 1000);
    hold(2, 1000);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->currentProduction();
    ctx.list = m_list;
    ctx.cue = m_cues[2];
    ShowTreeCommand::Result r = cmd.run(line, ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!r.message.isEmpty());
    const Cue *c = st->cue(m_cues[cue - 1]);
    QCOMPARE(c->link, link == 0 ? invalidId() : m_cues[link - 1]);
    QCOMPARE(c->loop, loop);
    // One step to undo; and off says so by its own word only.
    ctx.cue = c->id;
    const bool isLoop = loop != 0;
    QVERIFY(!cmd.run(isLoop ? "link off" : "loop off", ctx).ok);
    QVERIFY(cmd.run(isLoop ? "loop off" : "link off", ctx).ok);
    QCOMPARE(st->cue(m_cues[cue - 1])->link, invalidId());
    QVERIFY(st->undo());
    QCOMPARE(st->cue(m_cues[cue - 1])->loop, loop);
}

void CueLink_Test::typedMistakes()
{
    list(4);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->currentProduction();
    ctx.list = m_list;
    ctx.cue = m_cues[2];
    for (const char *line : { "link", "link 99", "link 3", "link 1 2", "loop 1", "loop 1000", "loop 0", "loop x",
                              "loop 3", "loop 2 thru 2 3", "loop 1 thru 9", "loop 1 thru 3 2 2" })
    {
        const ShowTreeCommand::Result r = cmd.run(line, ctx);
        QVERIFY2(!r.ok && !r.message.isEmpty(), line);
    }
    for (quint32 id : m_cues)
        QCOMPARE(st->cue(id)->link, invalidId());
    ctx.cue = invalidId();
    QVERIFY(!cmd.run("link 2", ctx).ok);
    QVERIFY(!cmd.run("loop 3", ctx).ok);
    // Its cues named: no cue needs to be selected.
    QVERIFY(cmd.run("loop 1 thru 2 2", ctx).ok);
    QCOMPARE(st->cue(m_cues[1])->loop, 2);
    QVERIFY(st->undo());
    // Cues that wait for GO in a loop until GO: done, and it says so.
    ctx.cue = m_cues[2];
    const ShowTreeCommand::Result r = cmd.run("loop 1 thru 3", ctx);
    QVERIFY2(r.ok && r.message.contains("waits for GO"), qPrintable(r.message));
    QCOMPARE(st->loopCuesOnGo(m_cues[2]).count(), 3);
}

/* `loop off` on a cue inside a loop said ✓ and left the loop: a loop is kept
   on its last cue (0.7 review, 2026-12-29). */
void CueLink_Test::loopOffOnAnyCueOfTheLoopEndsIt()
{
    list(8);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->currentProduction();
    ctx.list = m_list;

    // Its first cue, the middle one and its last.
    for (int at : { 2, 3, 4 })
    {
        QVERIFY(cmd.run("loop 2 thru 4 3", ctx).ok);
        QCOMPARE(st->cue(m_cues[3])->loop, 3);
        ctx.cue = m_cues[at - 1];
        const ShowTreeCommand::Result r = cmd.run("loop off", ctx);
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(st->cue(m_cues[3])->link, invalidId());
        QCOMPARE(st->cue(m_cues[3])->loop, int(Cue::LoopNone));
        QVERIFY2(r.message.contains("2 to 4"), qPrintable(r.message));      // which ones
        QVERIFY(st->undo());                        // one step
        QCOMPARE(st->cue(m_cues[3])->loop, 3);
        QVERIFY(st->undo());
    }

    // A loop in a loop: the inner one first.
    QVERIFY(cmd.run("loop 1 thru 6 2", ctx).ok);
    QVERIFY(cmd.run("loop 2 thru 4 3", ctx).ok);
    ctx.cue = m_cues[2];
    QVERIFY(cmd.run("loop off", ctx).ok);
    QCOMPARE(st->cue(m_cues[3])->link, invalidId());
    QCOMPARE(st->cue(m_cues[5])->loop, 2);
    ctx.cue = m_cues[2];
    QVERIFY(cmd.run("loop off", ctx).ok);
    QCOMPARE(st->cue(m_cues[5])->link, invalidId());

    // In none: it says so, and nothing changes.
    QVERIFY(cmd.run("loop 2 thru 4 3", ctx).ok);
    ctx.cue = m_cues[6];
    const ShowTreeCommand::Result none = cmd.run("loop off", ctx);
    QVERIFY2(none.message.contains("isn't in a loop"), qPrintable(none.message));
    QCOMPARE(st->cue(m_cues[3])->loop, 3);
}

void CueLink_Test::aCueSheetNamesTheLink()
{
    list(4);
    m_doc->showTree()->setCueLink(m_cues[1], m_cues[3], Cue::LoopNone);
    const CueSheet sheet = CueSheet::build(m_doc, m_doc->showTree()->currentProduction());
    QCOMPARE(sheet.lists().first().rows.at(0).follow, QString("GO"));
    QCOMPARE(sheet.lists().first().rows.at(1).follow, QString::fromUtf8("GO, \u2192 4"));
}

QTEST_MAIN(CueLink_Test)
