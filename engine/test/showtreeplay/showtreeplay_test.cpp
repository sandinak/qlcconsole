/*
  Q Light Controller Plus
  showtreeplay_test.cpp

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
#include <QColor>
#include <QtTest>
#include <QRandomGenerator>

#include "../common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "fixturerest.h"
#include "universe.h"
#undef protected
#undef private
#include "../common/savedby061.h"
#include "showtreeplay_test.h"
#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "timecodesource.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "qlcfixturedefcache.h"
#include "showcontrol.h"
#include "crewcalls.h"
#include "fixturegroup.h"
#include "showtreemodel.h"
#include "qlcpalette.h"
#include "collection.h"
#include "chaserstep.h"
#include "chaseraction.h"
#include "resource_paths.h"
#include "qlcfile.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

namespace
{

Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

QByteArray engineXml(Doc *doc)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    doc->saveXML(&w);
    w.writeEndDocument();
    return xml;
}

} // namespace

void ShowTreePlay_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));

    m_fixtures.clear();
    for (int i = 0; i < 8; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
}

void ShowTreePlay_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    delete m_doc;
    m_doc = nullptr;
}

quint32 ShowTreePlay_Test::dimmer(int level, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p->setName(name);
    p->setValue(level);
    m_doc->addPalette(p);
    return p->id();
}

FixtureGroup *ShowTreePlay_Test::group(const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    return g;
}

quint32 ShowTreePlay_Test::oneListProduction(const QString &name, quint32 groupId, int cues, quint32 level,
                                             quint32 *productionId)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(name);
    const quint32 listId = st->addCueList(prod, name + " list");
    for (int i = 0; i < cues; ++i)
    {
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, groupTarget(groupId)), st->lookForPalette(level));
    }
    if (productionId != nullptr)
        *productionId = prod;
    return listId;
}

void ShowTreePlay_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
}

QHash<quint32, uchar> ShowTreePlay_Test::settle(int ticks)
{
    tick(ticks);
    QHash<quint32, uchar> out;
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    for (int i = 0; i < m_fixtures.count(); ++i)
        out.insert(quint32(i), uchar(ua.first()->preGMValues().at(i)));
    m_doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

/****************************************************************************
 * P5: multiple productions
 ****************************************************************************/

/* The current production is what a GO with no list plays: its main list's
   chaser becomes the show's main cue list -- the footer GO, ⌘↩ and show
   control all go through ShowControl. */
void ShowTreePlay_Test::theCurrentProductionIsWhatGoPlays()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    quint32 pa = 0, pb = 0;
    const quint32 la = oneListProduction("Dance", a->id(), 2, full, &pa);
    const quint32 lb = oneListProduction("Corporate", b->id(), 2, full, &pb);

    // The first production made is current (nothing else had GO); the
    // second is not.
    QCOMPARE(st->currentProduction(), pa);
    QCOMPARE(m_doc->currentProduction(), pa);
    QCOMPARE(sc->mainCueList(), st->cueList(la)->chaser);

    QSignalSpy changed(st, &ShowTreeController::currentProductionChanged);
    QVERIFY(m_doc->setCurrentProduction(pb));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(st->currentProduction(), pb);
    QCOMPARE(sc->mainCueList(), st->cueList(lb)->chaser);
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QHash<quint32, uchar> v = settle();
    QCOMPARE(int(v.value(1)), 255);                 // Corporate plays
    QCOMPARE(int(v.value(0)), 0);

    // Switching does not stop what runs; the next GO is the new one's.
    QVERIFY(st->setCurrentProduction(pa));
    QCOMPARE(sc->mainCueList(), st->cueList(la)->chaser);
    QVERIFY(qobject_cast<Chaser *>(m_doc->function(st->cueList(lb)->chaser))->isRunning());
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    v = settle();
    QCOMPARE(int(v.value(0)), 255);
    QCOMPARE(int(v.value(1)), 255);

    // A production that doesn't exist is refused; setting the same one
    // again says nothing.
    QVERIFY(!st->setCurrentProduction(9999));
    QVERIFY(st->setCurrentProduction(pa));
    QCOMPARE(changed.count(), 2);
    // Nothing current again: the main cue list stays what it was.
    QVERIFY(st->setCurrentProduction(invalidId()));
    QCOMPARE(sc->mainCueList(), st->cueList(la)->chaser);
}

/* One source of truth: the main cue list chosen in a chaser editor moves
   the current production with it, a plain chaser unsets it. */
void ShowTreePlay_Test::aMainCueListSetElsewhereMovesTheCurrentProduction()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    quint32 pa = 0, pb = 0;
    oneListProduction("Dance", a->id(), 1, full, &pa);
    const quint32 lb = oneListProduction("Corporate", a->id(), 1, full, &pb);
    const quint32 lb2 = st->addCueList(pb, "Encore");
    st->addCue(lb2, -1, "One");

    sc->setMainCueList(st->cueList(lb2)->chaser);
    QCOMPARE(st->currentProduction(), pb);
    QCOMPARE(st->mainList(pb), lb2);            // that list is its main now

    Chaser *plain = new Chaser(m_doc);
    m_doc->addFunction(plain);
    sc->setMainCueList(plain->id());
    QCOMPARE(st->currentProduction(), invalidId());
    QCOMPARE(sc->mainCueList(), plain->id());

    // Edits in the tree don't take the main cue list back while nothing
    // is current.
    st->addCue(lb, 0, "Two");
    QCOMPARE(sc->mainCueList(), plain->id());
}

void ShowTreePlay_Test::aProductionsMainList()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    quint32 pa = 0;
    const quint32 first = oneListProduction("Dance", a->id(), 1, full, &pa);
    QCOMPARE(st->mainList(pa), first);          // none set: the first list
    const quint32 second = st->addCueList(pa, "Encore");
    st->addCue(second, -1, "One");
    QCOMPARE(st->playableLists(pa), QList<quint32>({ first, second }));
    st->addLook(pa, "Hit");                     // a Looks section is never a main list
    QCOMPARE(st->playableLists(pa).count(), 2);

    QVERIFY(st->setCurrentProduction(pa));
    QCOMPARE(sc->mainCueList(), st->cueList(first)->chaser);

    // One undo step; GO follows at once.
    QVERIFY(st->setMainList(second));
    QCOMPARE(st->undoText(), QString("Main list"));
    QCOMPARE(st->mainList(pa), second);
    QCOMPARE(sc->mainCueList(), st->cueList(second)->chaser);
    QVERIFY(st->undo());
    QCOMPARE(st->mainList(pa), first);
    QCOMPARE(sc->mainCueList(), st->cueList(first)->chaser);
    QVERIFY(st->redo());
    QCOMPARE(sc->mainCueList(), st->cueList(second)->chaser);

    // Its main list deleted: the first one plays.
    QVERIFY(st->removeCueList(second));
    QCOMPARE(st->mainList(pa), first);
    QCOMPARE(sc->mainCueList(), st->cueList(first)->chaser);
    QCOMPARE(st->currentProduction(), pa);
    // A Looks section can't be one.
    QVERIFY(!st->setMainList(st->looksSection(pa)));
}

/* Each production may follow a timecode source of its own while it is
   current; the show's own setting stays as it is (and is what is saved). */
void ShowTreePlay_Test::eachProductionHasItsTimecodeSource()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    TimecodeSource *tc = m_doc->timecodeSource();
    quint32 pa = 0, pb = 0;
    oneListProduction("Dance", a->id(), 1, full, &pa);
    oneListProduction("Corporate", a->id(), 1, full, &pb);
    QVERIFY(st->setCurrentProduction(invalidId()));    // the first was made current
    tc->setSourceUniverse(1);                   // the show's: universe 2

    QVERIFY(st->setProductionTimecode(pa, 2));
    QCOMPARE(st->production(pa)->timecode, 2);
    QCOMPARE(st->undoText(), QString("Timecode source"));
    // Not current: the show's still applies.
    QCOMPARE(tc->effectiveUniverse(), 1);

    QVERIFY(st->setCurrentProduction(pa));
    QCOMPARE(tc->effectiveUniverse(), 2);
    QCOMPARE(tc->sourceUniverse(), 1);          // the show's own is kept
    tc->updateTimeCode(1, 5000, 30);            // the show's universe: ignored now
    QCOMPARE(tc->positionMs(), quint32(0));
    tc->updateTimeCode(2, 6000, 30);
    QCOMPARE(tc->positionMs(), quint32(6000));

    // Corporate has none: the show's setting again.
    QVERIFY(st->setCurrentProduction(pb));
    QCOMPARE(tc->effectiveUniverse(), 1);
    QVERIFY(st->setProductionTimecode(pb, -1));  // any source
    QCOMPARE(tc->effectiveUniverse(), -1);
    // Undo of its setting follows too.
    QVERIFY(st->undo());
    QCOMPARE(tc->effectiveUniverse(), 1);

    // Saved: the show's own source, not the production's.
    QVERIFY(st->setCurrentProduction(pa));
    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains("<Timecode Source=\"1\""));
    QVERIFY(xml.contains("Timecode=\"2\""));
}

void ShowTreePlay_Test::productionsSaveAndLoad()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0, pb = 0;
    oneListProduction("Dance", a->id(), 1, full, &pa);
    oneListProduction("Corporate", a->id(), 1, full, &pb);
    const quint32 encore = st->addCueList(pb, "Encore");
    st->addCue(encore, -1, "One");
    QVERIFY(st->setMainList(encore));
    QVERIFY(st->setProductionTimecode(pb, 3));
    QVERIFY(st->setCurrentProduction(pb));

    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains(QString("Current=\"%1\"").arg(pb).toUtf8()));
    QVERIFY(xml.contains(QString("MainList=\"%1\"").arg(encore).toUtf8()));

    Doc *other = new Doc(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other->loadXML(r, false));
    ShowTreeController *ost = other->showTree();
    QCOMPARE(ost->currentProduction(), pb);
    QCOMPARE(ost->mainList(pb), encore);
    QCOMPARE(ost->production(pb)->timecode, 3);
    QCOMPARE(ost->production(pa)->timecode, -2);
    QCOMPARE(other->showControl()->mainCueList(), ost->cueList(encore)->chaser);
    QCOMPARE(other->timecodeSource()->effectiveUniverse(), 3);
    delete other;

    // An older file (no Current): nothing current.
    QByteArray old = xml;
    old.replace(QString("Current=\"%1\"").arg(pb).toUtf8(), "");
    Doc *third = new Doc(this);
    QXmlStreamReader r3(old);
    r3.readNextStartElement();
    QVERIFY(third->loadXML(r3, false));
    QCOMPARE(third->showTree()->currentProduction(), invalidId());
    QCOMPARE(third->timecodeSource()->effectiveUniverse(), -1);
    delete third;
}

/* Undo is one history across the productions -- and choosing the current
   production is not on it (what GO plays is the operator's choice). */
void ShowTreePlay_Test::oneUndoHistoryAcrossProductions()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0, pb = 0;
    const quint32 la = oneListProduction("Dance", a->id(), 1, full, &pa);
    const quint32 lb = oneListProduction("Corporate", a->id(), 1, full, &pb);
    QVERIFY(st->setCurrentProduction(pa));

    st->addCue(la, 0, "Dance two");
    st->addCue(lb, 0, "Corporate two");
    QVERIFY(st->setCurrentProduction(pb));
    QCOMPARE(st->undoText(), QString("New cue"));
    QVERIFY(st->undo());                        // Corporate's cue
    QCOMPARE(st->cueList(lb)->cues.count(), 1);
    QCOMPARE(st->cueList(la)->cues.count(), 2);
    QCOMPARE(st->currentProduction(), pb);      // untouched by undo
    QVERIFY(st->undo());                        // Dance's
    QCOMPARE(st->cueList(la)->cues.count(), 1);
    QCOMPARE(st->currentProduction(), pb);
    QVERIFY(st->redo());
    QVERIFY(st->redo());
    QCOMPARE(st->cueList(lb)->cues.count(), 2);
    QCOMPARE(m_doc->showControl()->mainCueList(), st->cueList(lb)->chaser);
}

/* Each production has its own Looks section: its looks bake to its own
   collections, under Productions/<name>/Hits. */
void ShowTreePlay_Test::looksSectionsPerProduction()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0, pb = 0;
    oneListProduction("Dance", a->id(), 1, full, &pa);
    oneListProduction("Corporate", a->id(), 1, full, &pb);
    const quint32 hitA = st->addLook(pa, "Hit");
    const quint32 hitB = st->addLook(pb, "Hit");
    QVERIFY(st->looksSection(pa) != st->looksSection(pb));
    QCOMPARE(st->looksIn(st->looksSection(pa), QString()), QList<quint32>({ hitA }));
    QCOMPARE(st->looksIn(st->looksSection(pb), QString()), QList<quint32>({ hitB }));
    st->setLayerLook(hitA, st->addLayer(hitA, groupTarget(a->id())), st->lookForPalette(full));
    st->setLayerLook(hitB, st->addLayer(hitB, groupTarget(a->id())), st->lookForPalette(full));
    const Function *fa = m_doc->function(st->lookFunction(hitA));
    const Function *fb = m_doc->function(st->lookFunction(hitB));
    QVERIFY(fa != nullptr && fb != nullptr && fa != fb);
    QCOMPARE(fa->path(true), QString("Productions/Dance/Hits"));
    QCOMPARE(fb->path(true), QString("Productions/Corporate/Hits"));
    // A look's section is not a list GO plays.
    QVERIFY(!st->playableLists(pa).contains(st->looksSection(pa)));
}

void ShowTreePlay_Test::deletingTheCurrentProduction()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0;
    oneListProduction("Dance", a->id(), 1, full, &pa);
    QVERIFY(st->setCurrentProduction(pa));
    QVERIFY(st->setProductionTimecode(pa, 2));
    QCOMPARE(m_doc->timecodeSource()->effectiveUniverse(), 2);
    QVERIFY(st->removeProduction(pa));
    QCOMPARE(st->currentProduction(), invalidId());
    QCOMPARE(m_doc->timecodeSource()->effectiveUniverse(), -1);
    QCOMPARE(m_doc->showControl()->mainCueList(), quint32(UINT_MAX));
    // Undo brings the production back, not the choice.
    QVERIFY(st->undo());
    QVERIFY(st->production(pa) != nullptr);
    QCOMPARE(st->currentProduction(), invalidId());
}

void ShowTreePlay_Test::productionCommands()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0;
    const quint32 la = oneListProduction("Dance", a->id(), 1, full, &pa);
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = pa;

    ShowTreeCommand::Result r = cmd.run("production \"Corporate Gig\"", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    const quint32 pb = r.context.production;
    QVERIFY(pb != pa);
    QCOMPARE(st->production(pb)->name, QString("Corporate Gig"));
    QCOMPARE(st->currentProduction(), pa);      // the first stays current

    r = cmd.run("production Dance current", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->currentProduction(), pa);
    r = cmd.run("production \"Corporate Gig\" current", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->currentProduction(), pb);
    r = cmd.run("production none", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->currentProduction(), invalidId());

    ctx = ShowTreeCommand::Context();
    ctx.production = pa;
    ctx.list = la;
    r = cmd.run("list \"Encore\"", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    const quint32 encore = r.context.list;
    r = cmd.run("main", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->mainList(pa), encore);
    r = cmd.run("production current", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->currentProduction(), pa);

    QStringList out;
    QVERIFY(cmd.candidates("production", ctx, &out));
    QVERIFY(out.contains("current") && out.contains("Corporate Gig"));
}

/****************************************************************************
 * P6: sub-cues in the tree
 ****************************************************************************/

void ShowTreePlay_Test::go(Chaser *c)
{
    ChaserAction action;
    action.m_action = ChaserNextStep;
    action.m_stepIndex = -1;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    c->setAction(action);
    if (!c->isRunning())
        c->start(m_doc->masterTimer(), FunctionParent::master());
}

QList<quint32> ShowTreePlay_Test::subCueShow()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 half = dimmer(127, "Half");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 listId = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 c2 = st->addCue(listId, 0, "Two");
    const quint32 c3 = st->addCue(listId, 1, "Three");
    st->setTargetLook(c1, groupTarget(a->id()), st->lookForPalette(half));
    st->setTargetLook(c2, groupTarget(a->id()), st->lookForPalette(full));
    st->setTargetLook(c2, groupTarget(b->id()), st->lookForPalette(half));
    const quint32 s1 = st->addSubCue(c2, "Hit");
    const quint32 s2 = st->addSubCue(c2, "Down");
    st->setTargetLook(s1, groupTarget(b->id()), st->lookForPalette(full));
    st->setTargetLook(s2, groupTarget(a->id()), st->lookForPalette(half));
    return { listId, c1, c2, c3, s1, s2 };
}

/* §3C, D9, D25: 2.1 starts from cue 2's output, 2.2 from 2.1's; cue 3
   starts from cue 2's own state, however far Sub GO got. */
void ShowTreePlay_Test::subCuesTrackFromTheirCueAndAreCueOnly()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 subList = st->subCueList(ids[2]);
    QVERIFY(subList != invalidId());
    const CueList *subs = st->cueList(subList);
    QVERIFY(subs->isSubCues());
    QCOMPARE(subs->subOf, ids[2]);
    QCOMPARE(subs->cues.count(), 2);
    quint32 parent = 0;
    QVERIFY(st->isSubCue(ids[4], &parent));
    QCOMPARE(parent, ids[2]);
    QVERIFY(!st->isSubCue(ids[2]));
    QCOMPARE(st->cueNumber(*subs, 0), QString("2.S1"));
    QCOMPARE(st->cueNumber(*subs, 1), QString("2.S2"));
    QCOMPARE(st->cueLabel(*subs, 0), QString("2.S1 Hit"));

    const FixtureGroup *a = m_doc->fixtureGroups().at(0);
    const FixtureGroup *b = m_doc->fixtureGroups().at(1);

    const QList<ResolvedCue> rs = st->resolved(*subs);
    QCOMPARE(rs.count(), 2);
    // 2.1: A tracked from cue 2, B its own.
    const ResolvedLayer *a1 = rs[0].layer(groupTarget(a->id()));
    const ResolvedLayer *b1 = rs[0].layer(groupTarget(b->id()));
    QVERIFY(a1 != nullptr && b1 != nullptr);
    QVERIFY(a1->values.value(KeyDimmer).origin == Origin::Tracked);
    QCOMPARE(a1->values.value(KeyDimmer).fromCue, ids[2]);
    QVERIFY(b1->own);
    QVERIFY(b1->values.value(KeyDimmer).origin == Origin::Own);
    // 2.S2: B "from sub-cue 2.S1", A its own.
    const ResolvedLayer *b2 = rs[1].layer(groupTarget(b->id()));
    QVERIFY(b2->values.value(KeyDimmer).origin == Origin::Tracked);
    QCOMPARE(b2->values.value(KeyDimmer).fromCue, ids[4]);
    QVERIFY(rs[1].layer(groupTarget(a->id()))->own);

    // Cue 3 starts from cue 2's own state: B Half, A Full (not 2.2's Half).
    const CueList *song = st->cueList(ids[0]);
    const QList<ResolvedCue> main = st->resolved(*song);
    QCOMPARE(main.count(), 3);                  // the sub-cues aren't the list's cues
    const ResolvedLayer *a3 = main[2].layer(groupTarget(a->id()));
    const ResolvedLayer *b3 = main[2].layer(groupTarget(b->id()));
    QCOMPARE(a3->values.value(KeyDimmer).fromCue, ids[2]);
    QCOMPARE(b3->values.value(KeyDimmer).fromCue, ids[2]);
    QCOMPARE(a3->values.value(KeyDimmer).look, main[1].layer(groupTarget(a->id()))->values.value(KeyDimmer).look);
}

void ShowTreePlay_Test::subCuesBakeToAHeldChaser()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const CueList *song = st->cueList(ids[0]);
    const CueList *subs = st->cueList(st->subCueList(ids[2]));
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(song->chaser));
    QVERIFY(outer != nullptr);
    QCOMPARE(outer->stepsCount(), 3);
    Chaser *inner = qobject_cast<Chaser *>(m_doc->function(subs->chaser));
    QVERIFY(inner != nullptr);
    QVERIFY(inner != outer);
    QVERIFY(!inner->isVisible());               // generated, hidden
    QVERIFY(st->isGenerated(inner->id()));
    QCOMPARE(inner->path(true), QString("Productions/Dance/Song"));
    QCOMPARE(inner->name(), QString("2 Two · sub-cues"));
    // Cue 2's step plays them, held on Sub GO.
    QCOMPARE(outer->steps().at(1).fid, inner->id());
    QCOMPARE(outer->steps().at(1).subCues, ChaserStep::SubGo);
    QVERIFY(outer->isSubGoStep(1));
    QCOMPARE(outer->subCueCount(1), 2);
    QCOMPARE(outer->subCue(1, 0), QString("2.S1"));
    QCOMPARE(outer->subCue(1, 1), QString("2.S2"));
    QCOMPARE(outer->steps().at(0).fid, song->cues[0].collection);
    // Step 0 is cue 2's own look (0.7: GO plays it by itself), then each
    // sub-cue a Collection holding its full state; holds wait.
    QCOMPARE(inner->stepsCount(), 3);
    QVERIFY(inner->subCueHead());
    QCOMPARE(inner->steps().at(0).fid, song->cues[1].collection);
    QCOMPARE(inner->steps().at(0).hold, Function::infiniteSpeed());
    QCOMPARE(inner->steps().at(1).fid, subs->cues[0].collection);
    QCOMPARE(inner->steps().at(1).hold, Function::infiniteSpeed());
    const Collection *c21 = qobject_cast<const Collection *>(m_doc->function(subs->cues[0].collection));
    QCOMPARE(c21->name(), QString("2.S1-Hit"));
    QCOMPARE(c21->functions().count(), 2);      // A tracked, B its own
    quint32 list = 0, cue = 0;
    QVERIFY(st->generatedNode(inner->id(), &list, &cue));
    QCOMPARE(list, ids[0]);
    QCOMPARE(cue, ids[2]);

    // Auto-follow on 2.2 (0.5 s): 2.1's hold, and SubGoFollow.
    QVERIFY(st->setSubCueFollow(ids[5], true, 500));
    QCOMPARE(st->undoText(), QString("Auto-follow"));
    QCOMPARE(inner->steps().at(1).hold, 500u);
    QCOMPARE(inner->steps().at(2).hold, Function::infiniteSpeed());
    QCOMPARE(outer->steps().at(1).subCues, ChaserStep::SubGoFollow);
    QVERIFY(st->setSubCueFollow(ids[5], false, 0));
    QCOMPARE(outer->steps().at(1).subCues, ChaserStep::SubGo);

    // A bake straight after changes nothing. (An edit replaces the tree:
    // what `song` pointed at is gone, so by id.)
    const quint32 before = inner->id();
    st->bake();
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser))->steps().at(1).fid, before);

    // A note goes on the step: a sub-cue's on the Sub GO chaser's, a cue's
    // on the list's.
    ShowTree::Cue sub = *st->cue(ids[4]);
    sub.note = "On the downbeat";
    QVERIFY(st->setCue(sub));
    ShowTree::Cue first = *st->cue(ids[1]);
    first.note = "House to half";
    QVERIFY(st->setCue(first));
    Chaser *song2 = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    Chaser *subs2 = qobject_cast<Chaser *>(m_doc->function(st->cueList(st->subCueList(ids[2]))->chaser));
    QVERIFY(song2 != nullptr && subs2 != nullptr);
    QCOMPARE(subs2->steps().at(1).note, QString("On the downbeat"));      // step 0: cue 2's own look
    QVERIFY(subs2->steps().at(2).note.isEmpty());
    QCOMPARE(song2->steps().at(0).note, QString("House to half"));
}

void ShowTreePlay_Test::subGoPlaysThemOnTheRig()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    go(outer);
    QHash<quint32, uchar> v = settle();
    QCOMPARE(int(v[0]), 127);                   // cue 1
    QCOMPARE(int(v[1]), 0);
    go(outer);                                  // cue 2's own look (0.7)
    v = settle();
    QCOMPARE(outer->currentStepIndex(), 1);
    QCOMPARE(outer->currentSubCueIndex(), -1);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
    outer->subGo();                             // 2.1
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 255);
    outer->subGo();                             // 2.2
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(int(v[1]), 255);
    outer->subGo();                             // the end: nothing
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    outer->subBack();                           // 2.1 again
    v = settle();
    QCOMPARE(int(v[0]), 255);
    go(outer);                                  // cue 3: from cue 2's own state
    v = settle();
    QCOMPARE(outer->currentStepIndex(), 2);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
}

/* 0.7 (his words: "a cue is a cue"): GO to cue 2 plays cue 2's own look by
   itself; Sub GO then plays 2.1, then 2.2; at the end (Stop) nothing; Sub
   Back goes back through 2.1 to the cue's own look. */
void ShowTreePlay_Test::goPlaysTheCueAloneThenSubGoStepsEach()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    QVERIFY(outer != nullptr);
    QCOMPARE(outer->subCueCount(1), 2);         // the cue's own look is no sub-cue
    QCOMPARE(outer->subCue(1, 0), QString("2.S1"));
    go(outer);
    settle();
    go(outer);                                  // cue 2, alone
    QHash<quint32, uchar> v = settle();
    QCOMPARE(outer->currentStepIndex(), 1);
    QCOMPARE(outer->currentSubCueIndex(), -1);
    QVERIFY(outer->isOnCueOwnLook());
    QCOMPARE(outer->nextSubCueIndex(), 0);
    QVERIFY(!outer->canSubBack());
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);                   // not 2.1's B Full
    QCOMPARE(st->cueOfStep(ids[0], outer->currentStepIndex(), outer->currentSubCueIndex()), ids[2]);
    outer->subGo();                             // 2.1
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QVERIFY(!outer->isOnCueOwnLook());
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 255);
    outer->subGo();                             // 2.2
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(int(v[1]), 255);
    QCOMPARE(outer->nextSubCueIndex(), -1);     // Stop, the default
    outer->subGo();
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(int(v[0]), 127);
    outer->subBack();                           // 2.1
    settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QVERIFY(outer->canSubBack());
    outer->subBack();                           // the cue's own look
    v = settle();
    QVERIFY(outer->isOnCueOwnLook());
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
    // A jump to 2.2 by number (show control) plays it.
    ShowControl::Request jump;
    jump.command = ShowControl::Go;
    jump.cue = QStringLiteral("2.2");
    jump.chaser = outer->id();
    QVERIFY(m_doc->showControl()->execute(jump));
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(int(v[0]), 127);
    go(outer);                                  // cue 3: from cue 2's own state
    v = settle();
    QCOMPARE(outer->currentStepIndex(), 2);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 127);
}

/* "Looping should be a setting on the subcues": At the end, Stop (Sub GO at
   the last does nothing) or Loop to S1; saved, undone, set by command. */
void ShowTreePlay_Test::subCuesStopOrLoopAtTheEnd()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(!st->subCueLoop(ids[2]));
    QVERIFY(st->setSubCueLoop(ids[4], true));   // from a sub-cue: its cue's
    QCOMPARE(st->undoText(), QString("Sub-cues loop"));
    QVERIFY(st->subCueLoop(ids[2]));
    QVERIFY(!st->setSubCueLoop(ids[2], true));  // nothing changed
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    go(outer);
    settle();
    go(outer);
    settle();
    outer->subGo();
    settle();
    outer->subGo();                             // 2.2, the last
    QHash<quint32, uchar> v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(outer->nextSubCueIndex(), 0);
    outer->subGo();                             // Loop: 2.1 again, not the cue's own look
    v = settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 255);

    // Saved (End="Loop", which an older build ignores) and read back.
    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains("End=\"Loop\""));
    QVERIFY(xml.contains("Start=\"Cue\""));
    QVERIFY(xml.contains("SubCueEnd=\"Loop\""));
    {
        Doc *other = new Doc(this);
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        QVERIFY(other->loadXML(r, false));
        QVERIFY(other->showTree()->subCueLoop(ids[2]));
        QVERIFY(!other->showTree()->subCuesFirstWithGo(ids[2]));
        delete other;
    }

    // Undo: Stop again, and Sub GO at the last does nothing.
    QVERIFY(st->undo());
    QVERIFY(!st->subCueLoop(ids[2]));
    outer->subGo();                             // 2.2
    settle();
    outer->subGo();
    settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);

    // The command line: subend loop | subend stop, on the cue or a sub-cue.
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->productions().first().id;
    ctx.list = ids[0];
    ctx.cue = ids[2];
    ShowTreeCommand::Result r = cmd.run("subend loop", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(st->subCueLoop(ids[2]));
    ctx.list = st->subCueList(ids[2]);         // a sub-cue selected: its cue's
    ctx.cue = ids[5];
    r = cmd.run("subend stop", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!st->subCueLoop(ids[2]));
    ctx.list = ids[0];
    ctx.cue = ids[1];                           // no sub-cues
    r = cmd.run("subend loop", ctx);
    QVERIFY(!r.ok);
}

void ShowTreePlay_Test::reopenAsOlderShow()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    // What a build before 0.7 wrote: no Start= on <SubCues> nor 0.7's mark
    // on its name, chases without the cue's own look as a step.
    QString xml = savedBy061(QString::fromUtf8(engineXml(m_doc)), true);
    xml.remove(QStringLiteral(" (0.7)"));
    Doc *other = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    other->fixtureDefCache()->loadMap(dir);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other->loadXML(r, false));
    delete m_doc;
    m_doc = other;
}

QList<QPair<int, int>> ShowTreePlay_Test::presses(quint32 listId, const QString &keys)
{
    QList<QPair<int, int>> out;
    ShowTreeController *st = m_doc->showTree();
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    if (outer == nullptr)
        return out;
    for (const QChar k : keys)
    {
        if (k == QLatin1Char('g'))
            go(outer);
        else if (k == QLatin1Char('s'))
            outer->subGo();
        else if (k == QLatin1Char('b'))
            outer->subBack();
        const QHash<quint32, uchar> v = settle();
        out << qMakePair(int(v[0]), int(v[1]));
    }
    return out;
}

/* An older show whose cue 2 has a sub-cue first that only stood for its own
   look (Make Sub-cue made it): opened, the stand-in goes -- the cue's own
   look is GO's step now -- and every press plays as it did. */
void ShowTreePlay_Test::anOlderShowsStandInIsDropped()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    // The stand-in: first, nothing of its own, the cue's fades.
    const quint32 stand = st->addSubCue(ids[2], QString(), invalidId());
    QVERIFY(stand != invalidId());
    QVERIFY(st->moveCue(stand, 0));
    QCOMPARE(st->cueList(st->subCueList(ids[2]))->cues.first().id, stand);
    reopenAsOlderShow();
    st = m_doc->showTree();
    const CueList *subs = st->cueList(st->subCueList(ids[2]));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.count(), 2);            // the stand-in went
    QCOMPARE(subs->cues.first().id, ids[4]);
    QVERIFY(!subs->firstWithGo);
    QVERIFY(st->cue(stand) == nullptr);
    QCOMPARE(st->notesOfCue(ids[2]).count(), 1);
    QVERIFY(st->notesOfCue(ids[2]).first().text.contains("only stood for"));
    // Before: GO = the stand-in (cue 2's look), Sub GO 2.2 (Hit), 2.3 (Down).
    const QList<QPair<int, int>> got = presses(ids[0], "ggssg");
    const QList<QPair<int, int>> want = { { 127, 0 }, { 255, 127 }, { 255, 255 }, { 127, 255 }, { 255, 127 } };
    QCOMPARE(got, want);
    // Saved again, it is a show of this build: nothing more to migrate.
    QVERIFY(engineXml(m_doc).contains("Start=\"Cue\""));
}

/* An older show where GO played cue 2 with its first sub-cue 2.1 (Hit, B
   Full): opened, 2.1 is folded into cue 2 -- GO plays what it did, Sub GO
   then 2.2 as before, cue 3 as before -- and a note on cue 2 says so. */
void ShowTreePlay_Test::anOlderShowsFirstSubCueIsFoldedIn()
{
    const QList<quint32> ids = subCueShow();
    reopenAsOlderShow();
    ShowTreeController *st = m_doc->showTree();
    const CueList *subs = st->cueList(st->subCueList(ids[2]));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.count(), 1);            // 2.1 is part of cue 2 now
    QCOMPARE(subs->cues.first().id, ids[5]);
    QVERIFY(!subs->firstWithGo);
    QVERIFY(st->cue(ids[4]) == nullptr);
    QCOMPARE(st->notesOfCue(ids[2]).count(), 1);
    QVERIFY2(st->notesOfCue(ids[2]).first().text.contains("2.S1 Hit played with GO"),
             qPrintable(st->notesOfCue(ids[2]).first().text));
    // A record, not work to do: saved and opened again, cue 2 isn't marked
    // Needs work (the 12-18 train: PadBench's Chorus In was).
    QVERIFY(st->notesOfCue(ids[2]).first().done);
    {
        Doc *again = new Doc(this);
        QXmlStreamReader r(engineXml(m_doc));
        r.readNextStartElement();
        QVERIFY(again->loadXML(r, false));
        QVERIFY(again->showTree()->cue(ids[2]) != nullptr);
        QVERIFY(!again->showTree()->cue(ids[2])->needsWork);
        delete again;
    }
    // As before 0.7: GO cue 1, GO cue 2 (with 2.1: B Full), Sub GO 2.2,
    // Sub GO (the end), Sub Back (2.1's look), GO cue 3 (cue 2's own state).
    const QList<QPair<int, int>> got = presses(ids[0], "ggssbg");
    const QList<QPair<int, int>> want = { { 127, 0 }, { 255, 255 }, { 127, 255 }, { 127, 255 }, { 255, 255 },
                                          { 255, 127 } };
    QCOMPARE(got, want);
}

/* An older cue whose first sub-cue has a hit of its own: folding would
   change when the hit plays, so the cue keeps the old rule (2.1 plays with
   GO), marked and noted; Make 2 a step of its own says why not, then folds
   once the hit is moved. */
void ShowTreePlay_Test::anOlderCueThatCantFoldKeepsTheOldRule()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(HitScope::Cue, ids[4], "Strobe");
    QVERIFY(hit != invalidId());
    reopenAsOlderShow();
    st = m_doc->showTree();
    const CueList *subs = st->cueList(st->subCueList(ids[2]));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.count(), 2);
    QVERIFY(subs->firstWithGo);
    QVERIFY(st->subCuesFirstWithGo(ids[4]));
    QCOMPARE(st->notesOfCue(ids[2]).count(), 1);
    QVERIFY2(st->notesOfCue(ids[2]).first().text.startsWith("Older show: 2.S1 plays with GO"),
             qPrintable(st->notesOfCue(ids[2]).first().text));
    QVERIFY(st->notesOfCue(ids[2]).first().text.contains("hits of its own"));
    // Saved, it stays so (Start="First"), with no second note.
    QVERIFY(engineXml(m_doc).contains("Start=\"First\""));
    // It plays as before: GO = cue 2 with 2.1.
    QCOMPARE(presses(ids[0], "ggs"), (QList<QPair<int, int>>{ { 127, 0 }, { 255, 255 }, { 127, 255 } }));

    QString msg;
    QVERIFY(!st->makeCueOwnStep(ids[2], &msg));
    QVERIFY2(msg.contains("hits of its own"), qPrintable(msg));
    QVERIFY(st->setHitScope({ hit }, HitScope::Cue, ids[2]));
    QVERIFY(st->makeCueOwnStep(ids[4], &msg));
    QVERIFY2(msg.startsWith("2.S1 Hit is part of 2 now"), qPrintable(msg));
    QCOMPARE(st->undoText(), QString("Make a step of its own"));
    subs = st->cueList(st->subCueList(ids[2]));
    QVERIFY(subs != nullptr && !subs->firstWithGo);
    QCOMPARE(subs->cues.count(), 1);
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    QCOMPARE(presses(ids[0], "ggsg"),
             (QList<QPair<int, int>>{ { 127, 0 }, { 255, 255 }, { 127, 255 }, { 255, 127 } }));
    QVERIFY(!st->makeCueOwnStep(ids[2], &msg));     // done already
    QVERIFY2(msg.contains("a step of its own already"), qPrintable(msg));
}

void ShowTreePlay_Test::autoFollowSubCuesGoOnByThemselves()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setSubCueFollow(ids[5], true, 200));
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    go(outer);
    settle();
    go(outer);                                  // cue 2's own look, then Sub GO 2.1,
    settle(3);                                  // then 2.2 by itself 0.2 s later
    QCOMPARE(outer->currentSubCueIndex(), -1);
    outer->subGo();
    QHash<quint32, uchar> v = settle(3);
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QCOMPARE(int(v[0]), 255);
    v = settle(20);
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(int(v[0]), 127);
    // And it waits there for GO (the last one holds).
    v = settle(30);
    QCOMPARE(outer->currentStepIndex(), 1);
    QCOMPARE(outer->currentSubCueIndex(), 1);
    // Pause holds the auto-follow timer.
    outer->subBack();
    settle(2);
    QCOMPARE(outer->currentSubCueIndex(), 0);
    outer->setPause(true);
    settle(30);
    QCOMPARE(outer->currentSubCueIndex(), 0);
    outer->setPause(false);
    settle(30);
    QCOMPARE(outer->currentSubCueIndex(), 1);
}

/* The hand-over (§4 spike) through a cue with sub-cues: a scene cue 1 and
   2.1 share keeps running across GO (no re-fade, no stop), and one 2.2 and
   cue 3 share keeps running across the GO out of the sub-cues. */
void ShowTreePlay_Test::aSceneSharedThroughSubCuesNeverRefades()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 listId = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 c2 = st->addCue(listId, 0, "Two");
    st->addCue(listId, 1, "Three");
    st->setTargetLook(c1, groupTarget(a->id()), st->lookForPalette(full));
    const quint32 s1 = st->addSubCue(c2, "Hit");
    st->setTargetLook(s1, groupTarget(b->id()), st->lookForPalette(full));
    st->addSubCue(c2, "More");

    const CueList *subs = st->cueList(st->subCueList(c2));
    // A's scene is in cue 1, 2.1, 2.2 and cue 3 (it tracks).
    const quint32 sceneA = st->layerScene(c1, groupTarget(a->id()));
    QVERIFY(sceneA != invalidId());
    QCOMPARE(st->layerScene(subs->cues[0].id, groupTarget(a->id())), sceneA);
    Function *scene = m_doc->function(sceneA);

    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    go(outer);
    settle();
    QVERIFY(scene->isRunning());
    quint32 last = scene->elapsed();
    QSignalSpy stopped(scene, SIGNAL(stopped(quint32)));
    auto watch = [&](int ticks) {
        for (int i = 0; i < ticks; ++i)
        {
            tick();
            QVERIFY(scene->isRunning());
            QVERIFY2(scene->elapsed() > last, "the shared scene restarted");
            last = scene->elapsed();
            QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            const int lvl = uchar(ua.first()->preGMValues().at(0));
            m_doc->inputOutputMap()->releaseUniverses(false);
            QCOMPARE(lvl, 255);
        }
    };
    go(outer);                                  // into 2.1
    watch(10);
    outer->subGo();                             // 2.2
    watch(10);
    go(outer);                                  // out to cue 3
    watch(10);
    QCOMPARE(stopped.count(), 0);
    QCOMPARE(outer->currentStepIndex(), 2);
}

void ShowTreePlay_Test::subCuesSaveLoadUndoAndDelete()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setSubCueFollow(ids[5], true, 1500));
    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains("<SubCues"));
    QVERIFY(xml.contains("Follow=\"Auto\" Wait=\"1500\""));
    QVERIFY(xml.contains("SubCues=\"SubGoFollow\""));

    Doc *other = new Doc(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other->loadXML(r, false));
    ShowTreeController *ost = other->showTree();
    QCOMPARE(ost->subCueList(ids[2]), st->subCueList(ids[2]));
    const CueList *subs = ost->cueList(ost->subCueList(ids[2]));
    QCOMPARE(subs->cues.count(), 2);
    QVERIFY(subs->cues[1].follow);
    QCOMPARE(subs->cues[1].wait, 1500u);
    // No bake on load, and a bake changes nothing.
    QByteArray before;
    {
        QBuffer buf(&before);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        for (Function *f : other->functions())
            f->saveXML(&w);
    }
    ost->bake();
    QByteArray after;
    {
        QBuffer buf(&after);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        for (Function *f : other->functions())
            f->saveXML(&w);
    }
    QCOMPARE(after, before);
    delete other;

    // A sub-cue added is one undo step; so is the first (it makes the list).
    const int n = int(st->cueList(st->subCueList(ids[2]))->cues.count());
    const quint32 s3 = st->addSubCue(ids[2], "Three");
    QCOMPARE(st->undoText(), QString("New sub-cue"));
    QCOMPARE(st->cueList(st->subCueList(ids[2]))->cues.count(), n + 1);
    QVERIFY(st->undo());
    QVERIFY(st->cue(s3) == nullptr);
    const quint32 lone = st->addSubCue(ids[3], "Only");
    QVERIFY(st->subCueList(ids[3]) != invalidId());
    QVERIFY(st->undo());
    QCOMPARE(st->subCueList(ids[3]), invalidId());
    QVERIFY(st->cue(lone) == nullptr);

    // Deleting the last sub-cue: the cue plays plainly again.
    const quint32 innerId = st->cueList(st->subCueList(ids[2]))->chaser;
    QVERIFY(st->removeCue(ids[4]));
    QVERIFY(st->removeCue(ids[5]));
    QCOMPARE(st->subCueList(ids[2]), invalidId());
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    QCOMPARE(outer->steps().at(1).fid, st->cue(ids[2])->collection);
    QCOMPARE(outer->steps().at(1).subCues, ChaserStep::Auto);
    QVERIFY(m_doc->function(innerId) == nullptr);
    // Deleting the cue takes its sub-cues; undo brings both.
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->subCueList(ids[2]) != invalidId());
    QVERIFY(st->removeCue(ids[2]));
    QCOMPARE(st->subCueList(ids[2]), invalidId());
    QVERIFY(st->cue(ids[4]) == nullptr);
    QVERIFY(st->undo());
    QVERIFY(st->cue(ids[4]) != nullptr);
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser))->steps().at(1).subCues,
             ChaserStep::SubGoFollow);
}

/* D23: a new cue never takes a number a sub-cue has. */
void ShowTreePlay_Test::numberingSkipsSubCueNumbers()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 listId = st->addCueList(prod, "Song");
    const quint32 c4 = st->addCueNumbered(listId, "4", "Four");
    st->addCueNumbered(listId, "5", "Five");
    for (int i = 0; i < 5; ++i)
        st->addSubCue(c4, QString("s%1").arg(i + 1));
    QCOMPARE(ShowTreeController::takenNumbers(st->productions(), *st->cueList(listId)),
             QStringList({ "4.S1", "4.S2", "4.S3", "4.S4", "4.S5" }));
    const quint32 between = st->addCue(listId, 0, "Between");
    QCOMPARE(st->cue(between)->number, QString("4.6"));   // 4.5 is a sub-cue's
}

void ShowTreePlay_Test::subCuesAreRefusedWhereTheyCantBe()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QString why;
    // One level only.
    QCOMPARE(st->addSubCue(ids[4], "Deeper", invalidId(), &why), invalidId());
    QVERIFY(why.contains("one level"));
    // Not in a look.
    const quint32 look = st->addLook(st->cueList(ids[0]) == nullptr ? 0 : st->productions().first().id, "Hit");
    QCOMPARE(st->addSubCue(look, "No", invalidId(), &why), invalidId());
    // No mode, base or includes for a sub-cue.
    const quint32 subList = st->subCueList(ids[2]);
    QVERIFY(!st->setCueMode(ids[4], CueMode::Block));
    QVERIFY(!st->setBaseCue(subList, ids[4]));
    QVERIFY(!st->addInclude(ids[5], ids[4], &why));
    QVERIFY(!st->setListMode(subList, ListMode::NonTracking));
    // Convert and Detach leave a list with sub-cues alone.
    QVERIFY(!st->planConvertToTracking(ids[0]).ok);
    QCOMPARE(st->detachList(ids[0]), Function::invalidId());
    // Sub-cues are not a list GO plays, nor running lists.
    quint32 pid = invalidId();
    st->cueList(ids[0], &pid);
    QVERIFY(!st->playableLists(pid).contains(subList));
    // In this cue list counts what the sub-cues use.
    const quint32 full = m_doc->palettes().at(1)->id();
    QVERIFY(st->usageInList(ids[0]).palettes.value(full) >= 2);
}

void ShowTreePlay_Test::subCueCommands()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->productions().first().id;
    ctx.list = ids[0];
    ctx.cue = ids[3];

    ShowTreeCommand::Result r = cmd.run("sub \"Hit\"", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    const quint32 hit = r.context.cue;
    QVERIFY(st->isSubCue(hit));
    QCOMPARE(r.context.list, st->subCueList(ids[3]));
    r = cmd.run("sub + \"Sweep\" follow 0.5", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    const Cue *sweep = st->cue(r.context.cue);
    QVERIFY(sweep->follow);
    QCOMPARE(sweep->wait, 500u);
    r = cmd.run("subgo", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!st->cue(r.context.cue)->follow);
    r = cmd.run("follow 1.5", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->cue(r.context.cue)->wait, 1500u);
    // A layer in a sub-cue, typed as in any cue.
    r = cmd.run("B dimmer Half", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    // cue <number> finds a sub-cue.
    r = cmd.run("cue 2.2", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.cue, ids[5]);
    QCOMPARE(r.context.list, st->subCueList(ids[2]));
    r = cmd.run("cue 3", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.cue, ids[3]);
    // Not on a cue that isn't a sub-cue.
    r = cmd.run("subgo", r.context);
    QVERIFY(!r.ok);
    // One undo step per command.
    const int steps = int(st->cueList(st->subCueList(ids[3]))->cues.count());
    QCOMPARE(steps, 2);
    QStringList out;
    QVERIFY(cmd.candidates("sub \"x\"", r.context, &out));
    QVERIFY(out.contains("follow"));
}

/****************************************************************************
 * 0.4: sub-cue <-> inline cue
 ****************************************************************************/

namespace
{

/** Every cue's stage, by id (sub-cues from their cue's look). */
QHash<quint32, Stage> stagesOf(const ShowTreeController *st)
{
    QHash<quint32, Stage> out;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.looks)
                continue;
            const QList<ResolvedCue> rc = st->resolved(l);
            for (const ResolvedCue &c : rc)
                out.insert(c.cueId, stageOf(c));
        }
    return out;
}

/** The production's XML with the ids a new sub-cue list gets (its own and
    its chaser's) left out: a round trip makes a new list. */
QString productionXml(const ShowTreeController *st)
{
    QString xml;
    QXmlStreamWriter w(&xml);
    w.setAutoFormatting(true);
    for (const Production &p : st->productions())
        saveXML(&w, p);
    static const QRegularExpression subs(QStringLiteral("(<SubCues[^>]*?) ID=\"\\d+\"([^>]*?) Chaser=\"\\d+\""));
    xml.replace(subs, QStringLiteral("\\1\\2"));
    static const QRegularExpression coll(QStringLiteral(" Collection=\"\\d+\""));
    xml.replace(coll, QString());
    return xml;
}

} // namespace

QList<QHash<quint32, uchar>> ShowTreePlay_Test::walk(quint32 listId, const QString &presses)
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(m_doc->showTree()->cueList(listId)->chaser));
    QList<QHash<quint32, uchar>> out;
    if (outer == nullptr)
        return out;
    for (const QChar &c : presses)
    {
        if (c == QLatin1Char('g'))
            go(outer);
        else
            outer->subGo();
        out << settle(20);
    }
    return out;
}

/* Make Main Cues (was Make Inline Cue): 2.1 and 2.2 become cues after 2
   (Cue-only, 2.2 from 2.1's look), GO steps through them and every press
   lights the rig as before; Make Sub-cue puts them back, the same show. One
   undo step each. */
void ShowTreePlay_Test::subCuesBecomeInlineCuesAndBack()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setSubCueFollow(ids[5], true, 200));
    const QString xml = productionXml(st);
    const QHash<quint32, Stage> stages = stagesOf(st);
    const QList<QHash<quint32, uchar>> before = walk(ids[0], "ggssg");  // 1, 2, 2.1, 2.2, 3

    QString msg;
    QVERIFY2(st->makeInlineCues({ ids[5], ids[4] }, &msg), qPrintable(msg));   // in their order
    QVERIFY2(msg.contains("2.1 and 2.2 are cues now"), qPrintable(msg));
    QCOMPARE(st->undoText(), QString("Make main cues"));
    const CueList *list = st->cueList(ids[0]);
    QCOMPARE(list->cues.count(), 5);
    QCOMPARE(list->cues.at(2).id, ids[4]);
    QCOMPARE(list->cues.at(3).id, ids[5]);
    QCOMPARE(st->cueNumber(*list, 2), QString("2.1"));
    QCOMPARE(st->cueNumber(*list, 3), QString("2.2"));
    QCOMPARE(st->subCueList(ids[2]), invalidId());
    // Advance: 2.1 was Sub GO (cue 2 waits for GO), 2.2 auto-followed
    // 0.2 s after 2.1, cue 3 on GO as before.
    QVERIFY(int(list->cues.at(1).hold) < 0);
    QCOMPARE(list->cues.at(2).hold, 200u);
    QVERIFY(int(list->cues.at(3).hold) < 0);
    QVERIFY2(!msg.contains("at once"), qPrintable(msg));
    // Cue-only (sub-cue changes never passed on), 2.2 from 2.1's look.
    QCOMPARE(list->cues.at(3).mode, CueMode::CueOnly);
    QCOMPARE(list->cues.at(3).includes, QList<quint32>({ ids[4] }));
    QCOMPARE(stagesOf(st), stages);
    // GO 1, 2, 2.1 (2.2 follows 0.2 s later by itself), 3.
    const QList<QHash<quint32, uchar>> want { before[0], before[1], before[2], before[4] };
    QCOMPARE(walk(ids[0], "gggg"), want);

    // And back: the same show.
    QVERIFY2(st->makeSubCues({ ids[4], ids[5] }, ids[2], &msg), qPrintable(msg));
    QVERIFY2(msg.contains("sub-cues of 2"), qPrintable(msg));
    QCOMPARE(productionXml(st), xml);
    QCOMPARE(walk(ids[0], "ggssg"), before);

    // One undo step each way.
    QVERIFY(st->undo());
    QCOMPARE(st->cueList(ids[0])->cues.count(), 5);
    QVERIFY(st->undo());
    QCOMPARE(productionXml(st), xml);
}

/* A point cue that tracks passes its changes on; as a sub-cue it wouldn't,
   so they are carried into the cue after. GO plays cue 2's own look (0.7:
   nothing stands for it), 2.5 is Sub GO. */
void ShowTreePlay_Test::aCueBecomesASubCueCarryingWhatItPassedOn()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 half = dimmer(127, "Half");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 listId = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 c2 = st->addCue(listId, 0, "Two");
    const quint32 c3 = st->addCue(listId, 1, "Three");
    st->setTargetLook(c1, groupTarget(a->id()), st->lookForPalette(half));
    st->setTargetLook(c2, groupTarget(a->id()), st->lookForPalette(full));
    const quint32 point = st->addCue(listId, 1, "Hit");
    st->setTargetLook(point, groupTarget(b->id()), st->lookForPalette(full));
    QCOMPARE(st->cueNumber(*st->cueList(listId), 2), QString("2.5"));
    const QHash<quint32, Stage> stages = stagesOf(st);
    const QList<QHash<quint32, uchar>> before = walk(listId, "gggg");   // 1, 2, 2.5, 3
    QCOMPARE(int(before[3][1]), 255);                                   // B tracks into 3

    QString msg;
    QVERIFY2(st->makeSubCues({ point }, invalidId(), &msg), qPrintable(msg));
    QVERIFY2(msg.contains("2.5 is a sub-cue of 2 now, 2.S5: "), qPrintable(msg));
    QVERIFY2(msg.contains("carried into 3"), qPrintable(msg));
    const CueList *subs = st->cueList(st->subCueList(c2));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.count(), 1);                   // no stand-in for cue 2's look
    QCOMPARE(subs->cues.at(0).id, point);
    QCOMPARE(st->cueNumber(*subs, 0), QString("2.S5"));
    QVERIFY(!subs->cues.at(0).follow);                 // it was GO: Sub GO now
    QVERIFY2(!msg.contains("own look"), qPrintable(msg));
    QVERIFY(!st->cue(c3)->layers.isEmpty());           // B carried into 3
    const QHash<quint32, Stage> now = stagesOf(st);
    for (auto it = stages.constBegin(); it != stages.constEnd(); ++it)
        QCOMPARE(now.value(it.key()), it.value());
    QCOMPARE(walk(listId, "ggsg"), before);

    // Back inline: 2.5 tracks again, cue 3 as before.
    QVERIFY2(st->makeInlineCues({ point }, &msg), qPrintable(msg));
    QCOMPARE(st->subCueList(c2), invalidId());
    QCOMPARE(st->cueList(listId)->cues.count(), 4);
    QCOMPARE(st->cue(point)->mode, CueMode::ListDefault);
    QCOMPARE(st->cueNumber(*st->cueList(listId), 2), QString("2.5"));
    QCOMPARE(walk(listId, "gggg"), before);
}

/* A non-tracking list: each cue plays only its own. As a sub-cue, 2.5 would
   start from cue 2's look, so what cue 2 lights that 2.5 doesn't is turned
   off in it ("Off here"); back inline, that goes again. */
void ShowTreePlay_Test::aBlockCueBecomesASubCueAndBack()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 half = dimmer(127, "Half");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 listId = st->addCueList(prod, "Song", ListMode::NonTracking);
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 c2 = st->addCue(listId, 0, "Two");
    const quint32 c3 = st->addCue(listId, 1, "Three");
    const quint32 c4 = st->addCue(listId, 2, "Four");
    st->setTargetLook(c1, groupTarget(a->id()), st->lookForPalette(half));
    st->setTargetLook(c2, groupTarget(a->id()), st->lookForPalette(full));
    st->setTargetLook(c2, groupTarget(b->id()), st->lookForPalette(half));
    st->setTargetLook(c3, groupTarget(b->id()), st->lookForPalette(full));
    st->setTargetLook(c4, groupTarget(a->id()), st->lookForPalette(half));
    const QString xml = productionXml(st);
    const QList<QHash<quint32, uchar>> before = walk(listId, "gggg");
    QCOMPARE(int(before[2][0]), 0);                     // 3 alone: A dark

    QString msg;
    QVERIFY2(st->makeSubCues({ c3 }, invalidId(), &msg), qPrintable(msg));
    QVERIFY(st->isSubCue(c3));
    QCOMPARE(walk(listId, "ggsg"), before);
    // 3 isn't a number under 2: it is numbered as + Sub-cue does (2.1, the
    // first: nothing stands for cue 2's own look), and keeps that number
    // back in the list.
    QVERIFY2(msg.contains("Numbered as + Sub-cue does"), qPrintable(msg));
    QCOMPARE(st->cueList(st->subCueList(c2))->cues.count(), 1);
    QCOMPARE(st->cueNumber(*st->cueList(st->subCueList(c2)), 0), QString("2.S1"));
    QVERIFY2(st->makeInlineCues({ c3 }, &msg), qPrintable(msg));
    QCOMPARE(productionXml(st).replace("Number=\"2.1\" Name=\"Three\"", "Number=\"3\" Name=\"Three\""), xml);
    QCOMPARE(walk(listId, "gggg"), before);
}

/* Make Main Cue on 2.2 of three (2026-11-12: only the selected move): 2.2
   becomes a cue after 2, 2.1 and 2.3 stay sub-cues of 2. Every cue lights
   as before -- 2.3 gets what 2.2 set carried in, 2.2 what 2.1 set -- and cue
   2 waits for GO, so Sub GO still reaches 2.3. One undo step, back exactly. */
void ShowTreePlay_Test::aMiddleSubCueMovesAloneTheOthersStay()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 s3 = st->addSubCue(ids[2], "Out");
    Cue two = *st->cue(ids[2]);
    two.hold = 3000;
    QVERIFY(st->setCue(two));
    const QString xml = productionXml(st);
    const QHash<quint32, Stage> stages = stagesOf(st);
    const QList<QHash<quint32, uchar>> before = walk(ids[0], "ggsssg"); // 1, 2, 2.1, 2.2, 2.3, 3

    QString msg;
    QVERIFY2(st->makeInlineCues({ ids[5] }, &msg), qPrintable(msg));
    QVERIFY2(msg.contains("2.2 is a cue now"), qPrintable(msg));
    QVERIFY2(msg.contains("2.S3 stays a sub-cue of 2"), qPrintable(msg));
    QVERIFY2(msg.contains("2 waits for GO"), qPrintable(msg));
    QCOMPARE(st->undoText(), QString("Make main cue"));
    const CueList *subs = st->cueList(st->subCueList(ids[2]));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.count(), 2);
    QCOMPARE(subs->cues.at(0).id, ids[4]);
    QCOMPARE(subs->cues.at(1).id, s3);
    QCOMPARE(st->cueNumber(*subs, 1), QString("2.S3"));          // renumbered only where it must
    const CueList *list = st->cueList(ids[0]);
    QCOMPARE(list->cues.count(), 4);
    QCOMPARE(list->cues.at(2).id, ids[5]);
    QCOMPARE(st->cueNumber(*list, 2), QString("2.2"));
    QVERIFY(int(list->cues.at(1).hold) < 0);                     // cue 2 waits for GO
    QCOMPARE(list->cues.at(2).hold, 3000u);                      // 2.2 has cue 2's hold
    QCOMPARE(stagesOf(st), stages);
    // 1, 2, Sub GO 2.1, Sub GO 2.3, GO 2.2, GO 3: each lights as it did.
    const QList<QHash<quint32, uchar>> want { before[0], before[1], before[2], before[4], before[3], before[5] };
    QCOMPARE(walk(ids[0], "ggssgg"), want);

    QVERIFY(st->undo());
    QCOMPARE(productionXml(st), xml);
}

/* Make Sub-cues with several cues selected (2026-11-12): the 2nd..Nth go
   under the first, in order, after the sub-cues it has; a selected cue's own
   sub-cues come along flattened after it (one level). Every cue lights as
   before, one undo step, back exactly. */
void ShowTreePlay_Test::severalCuesGoUnderTheFirstSelected()
{
    const QList<quint32> ids = subCueShow();     // 1, 2 (2.1, 2.2), 3
    ShowTreeController *st = m_doc->showTree();
    const quint32 c4 = st->addCue(ids[0], 2, "Four");
    const FixtureGroup *a = m_doc->fixtureGroups().at(0);
    st->setTargetLook(c4, groupTarget(a->id()), st->lookForPalette(dimmer(200, "Mid")));
    const QString xml = productionXml(st);
    const QHash<quint32, Stage> stages = stagesOf(st);

    QString msg;
    QVERIFY2(st->makeSubCues({ ids[2], c4 }, ids[1], &msg), qPrintable(msg));
    QVERIFY2(msg.contains("are sub-cues of 1"), qPrintable(msg));
    QCOMPARE(st->undoText(), QString("Make sub-cues"));
    const CueList *list = st->cueList(ids[0]);
    QCOMPARE(list->cues.count(), 2);                 // 1 and 3
    QCOMPARE(list->cues.at(1).id, ids[3]);
    const CueList *subs = st->cueList(st->subCueList(ids[1]));
    QVERIFY(subs != nullptr);
    QList<quint32> order;
    for (const Cue &c : subs->cues)
        order << c.id;
    // 2 (GO plays cue 1's own look: nothing stands for it), its 2.1 and
    // 2.2 flattened after it, then 4.
    QCOMPARE(order, QList<quint32>({ ids[2], ids[4], ids[5], c4 }));
    QCOMPARE(st->subCueList(ids[2]), invalidId());   // one level
    const QHash<quint32, Stage> now = stagesOf(st);
    for (auto it = stages.constBegin(); it != stages.constEnd(); ++it)
        QCOMPARE(now.value(it.key()), it.value());
    QVERIFY(st->undo());
    QCOMPARE(productionXml(st), xml);
}

/* Ids stay (a script anchor, a hit under the cue, skip); a taken number is
   renumbered as + Cue would; and what can't be is refused, changing nothing. */
void ShowTreePlay_Test::subCueConversionKeepsIdsAndRefusesWhatItCant()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->productions().first().id;
    QVERIFY(st->setScriptText(prod, "Verse one\nChorus", QString()));
    QVERIFY(st->anchorCue(prod, ids[5], 3, ShowTreeController::ScriptMark::Go));
    const quint32 hit = st->addHit(HitScope::Cue, ids[5], "Flash");
    QVERIFY(hit != invalidId());
    QVERIFY(st->setCuesSkipped({ ids[5] }, true));
    Cue clash;
    QString msg;

    QVERIFY2(st->makeInlineCues({ ids[5] }, &msg), qPrintable(msg));
    QVERIFY(!st->isSubCue(ids[5]));
    QVERIFY(st->cue(ids[5])->skip);
    QCOMPARE(st->cue(hit)->scopeOf, ids[5]);
    QVERIFY(st->callingScript(prod).anchor(ids[5]) != nullptr);
    QVERIFY(st->undo());

    // Refused: Operate, the first cue, a cue under itself, a base cue, a
    // timecode cue, an included cue -- nothing changes.
    const QString xml = productionXml(st);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!st->makeInlineCues({ ids[4] }, &msg));
    QVERIFY(msg.contains("Design"));
    m_doc->setMode(Doc::Design);
    QVERIFY(!st->makeSubCues({ ids[1] }, invalidId(), &msg));
    QVERIFY2(msg.contains("first cue"), qPrintable(msg));
    QVERIFY(!st->makeSubCues({ ids[3] }, ids[4], &msg));      // under a sub-cue
    QVERIFY(!st->makeInlineCues({ ids[3] }, &msg));           // not a sub-cue
    QVERIFY(st->setBaseCue(ids[0], ids[3]));
    QVERIFY(!st->makeSubCues({ ids[3] }, invalidId(), &msg));
    QVERIFY2(msg.contains("base cue"), qPrintable(msg));
    QVERIFY(st->undo());
    QVERIFY(st->setCueTimecode(ids[3], 5000));
    QVERIFY(!st->makeSubCues({ ids[3] }, invalidId(), &msg));
    QVERIFY2(msg.contains("timecode"), qPrintable(msg));
    QVERIFY(st->undo());
    QVERIFY(st->addInclude(ids[3], ids[1]));
    QVERIFY(!st->makeSubCues({ ids[1] }, invalidId(), &msg));
    QVERIFY(st->undo());
    QCOMPARE(productionXml(st), xml);

    // A cue 2.0.5 right after cue 2: 2.1 and 2.2 don't fit there in number
    // order, so they are numbered as + Cue would and the message says so.
    clash = *st->cue(st->addCue(ids[0], 1, "Squeeze"));
    clash.number = "2.0.5";
    QVERIFY2(st->setCue(clash, &msg), qPrintable(msg));
    QVERIFY2(st->makeInlineCues({ ids[4] }, &msg), qPrintable(msg));
    QVERIFY2(msg.contains("2.1 is numbered"), qPrintable(msg));
    const CueList *list = st->cueList(ids[0]);
    for (int i = 1; i < list->cues.count(); ++i)
        QVERIFY(compareCueNumbers(st->cueNumber(*list, i - 1), st->cueNumber(*list, i)) < 0);
}

/* Make Sub-cue ended a cue's crew calls and its Timeline action and said
   nothing (0.7 review, 2026-12-29): it says no, whose they are and what to do. */
void ShowTreePlay_Test::aCueThatCallsTheCrewStaysACue()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    const quint32 station = m_doc->crewCalls()->addStation("Fog");
    QVERIFY(st->setCueCall(ids[3], station, "Fog to half", "Fog out"));
    const QString called = productionXml(st);
    QString msg;
    QVERIFY(!st->makeSubCues({ ids[3] }, invalidId(), &msg));
    QVERIFY2(msg.contains("3 calls the crew (Fog)") && msg.contains("give its calls to 2"), qPrintable(msg));
    QCOMPARE(productionXml(st), called);
    // Typed says the same.
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->productions().first().id;
    ctx.list = ids[0];
    ctx.cue = ids[3];
    const ShowTreeCommand::Result r = cmd.run("sub of", ctx);
    QCOMPARE(productionXml(st), called);
    QVERIFY2(!r.ok, qPrintable(r.message));
    QVERIFY(st->undo());

    QVERIFY(st->setCueTimelineAction(ids[3], TimelineAction::Play, invalidId(), QString()));
    const QString timed = productionXml(st);
    QVERIFY(!st->makeSubCues({ ids[3] }, invalidId(), &msg));
    QVERIFY2(msg.contains("Timeline"), qPrintable(msg));
    QCOMPARE(productionXml(st), timed);
    QVERIFY(st->undo());

    // Rehearse's Called at goes, and it says so; the cue is a sub-cue then.
    QVERIFY(st->setCueCalledAt(ids[3], 62000));
    QVERIFY2(st->makeSubCues({ ids[3] }, invalidId(), &msg), qPrintable(msg));
    QVERIFY(st->isSubCue(ids[3]));
    QCOMPARE(st->cue(ids[3])->calledAt, -1);
    QVERIFY2(msg.contains("Called at"), qPrintable(msg));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(ids[3])->calledAt, 62000);
}

void ShowTreePlay_Test::subCueConversionCommands()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = st->productions().first().id;
    ctx.list = st->subCueList(ids[2]);
    ctx.cue = ids[5];

    ShowTreeCommand::Result r = cmd.run("inline", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!st->isSubCue(ids[5]));
    QCOMPARE(r.context.list, ids[0]);
    QCOMPARE(r.context.cue, ids[5]);
    r = cmd.run("inline", r.context);
    QVERIFY(!r.ok);                                    // not a sub-cue now
    r = cmd.run("sub of 9", r.context);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("No cue 9"), qPrintable(r.message));
    r = cmd.run("sub of 2", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(st->isSubCue(ids[5]));
    QCOMPARE(r.context.list, st->subCueList(ids[2]));
    // `sub of` alone: under the cue before.
    ctx.list = ids[0];
    ctx.cue = ids[3];
    r = cmd.run("sub of", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    quint32 parent = invalidId();
    QVERIFY(st->isSubCue(ids[3], &parent));
    QCOMPARE(parent, ids[2]);
    // A new sub-cue named "of…" still works: `sub "of"`.
    QVERIFY(ShowTreeCommand::word("inline") != nullptr);
}

/****************************************************************************
 * P7: the cue runner
 ****************************************************************************/

/* QLab / OSC / MSC drive the runner through ShowControl (SUBCUES §4):
   /subgo, /subback, GO and LOAD by a sub-cue's number, a request to one
   list by its chaser (a Cue Runner following it). */
void ShowTreePlay_Test::showControlStepsThroughSubCues()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    quint32 pid = invalidId();
    st->cueList(ids[0], &pid);
    QVERIFY(st->setCurrentProduction(pid));
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));

    // OSC addresses parse.
    auto osc = [](const QByteArray &address) {
        QByteArray d = address;
        d.append('\0');
        while (d.size() % 4)
            d.append('\0');
        d.append(",\0\0\0", 4);
        return d;
    };
    QList<ShowControl::Request> rs = ShowControl::parseOsc(osc("/subgo"));
    QCOMPARE(rs.count(), 1);
    QCOMPARE(int(rs.first().command), int(ShowControl::SubGo));
    rs = ShowControl::parseOsc(osc("/qlcconsole/subback"));
    QCOMPARE(int(rs.first().command), int(ShowControl::SubBack));

    // Sub GO on a stopped list: nothing.
    QVERIFY(!sc->execute({ ShowControl::SubGo, QString(), QString() }));
    // GO 2.2 by number: its cue, then that sub-cue.
    QVERIFY(sc->execute({ ShowControl::Go, "2.2", QString() }));
    settle();
    QCOMPARE(outer->currentStepIndex(), 1);
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QCOMPARE(sc->handleOsc(osc("/subback")), 1);
    settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    // From 2.1, Sub Back is the cue's own look (0.7); from there, nothing.
    QVERIFY(sc->execute({ ShowControl::SubBack, QString(), QString() }));
    settle();
    QVERIFY(outer->isOnCueOwnLook());
    QVERIFY(!sc->execute({ ShowControl::SubBack, QString(), QString() }));    // the start
    QVERIFY(sc->execute({ ShowControl::SubGo, QString(), QString() }));
    settle();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QVERIFY(sc->execute({ ShowControl::SubGo, QString(), QString() }));
    settle();
    QCOMPARE(outer->currentSubCueIndex(), 1);
    QVERIFY(!sc->execute({ ShowControl::SubGo, QString(), QString() }));      // the end

    // LOAD 2.1 then GO: there.
    QVERIFY(sc->execute({ ShowControl::Go, "3", QString() }));
    settle();
    QCOMPARE(outer->currentStepIndex(), 2);
    QVERIFY(sc->execute({ ShowControl::Load, "2.1", QString() }));
    QCOMPARE(sc->loadedStep(outer->id()), 1);
    QCOMPARE(sc->loadedSubCue(outer->id()), 0);
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    settle();
    QCOMPARE(outer->currentStepIndex(), 1);
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QCOMPARE(sc->loadedStep(outer->id()), -1);

    // A request to a list by its chaser (not the main one).
    const quint32 other = st->addCueList(pid, "Encore");
    st->addCue(other, -1, "E1");
    Chaser *enc = qobject_cast<Chaser *>(m_doc->function(st->cueList(other)->chaser));
    ShowControl::Request r { ShowControl::Go, QString(), QString() };
    r.chaser = enc->id();
    QVERIFY(sc->execute(r));
    settle();
    QVERIFY(enc->isRunning());
    QCOMPARE(sc->mainCueList(), outer->id());   // still the main one
}

void ShowTreePlay_Test::whatChangesComesFromTheResolvedTracking()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    // Cue 1 -> cue 2: A Half -> Full, B in at Half.
    QCOMPARE(st->changeLine(ids[1], ids[2]), QString("A → Full; B in → Half"));
    // From dark: everything in.
    QCOMPARE(st->changeLine(invalidId(), ids[1]), QString("A in → Half"));
    // Cue 2 -> 2.1: only B.
    QCOMPARE(st->changeLine(ids[2], ids[4]), QString("B → Full"));
    // 2.1 -> 2.2: only A; B unchanged is not listed.
    QCOMPARE(st->changeLine(ids[4], ids[5]), QString("A → Half"));
    // 2.2 -> 3: back to cue 2's own state (sub-cues are cue-only).
    QCOMPARE(st->changeLine(ids[5], ids[3]), QString("A → Full; B → Half"));
    // Nothing differs.
    QCOMPARE(st->changeLine(ids[2], ids[3]), QString());
    // A layer that goes.
    const FixtureGroup *b = m_doc->fixtureGroups().at(1);
    const quint32 c4 = st->addCue(ids[0], 2, "Block");
    QVERIFY(st->setCueMode(c4, CueMode::Block));
    st->setTargetLook(c4, groupTarget(m_doc->fixtureGroups().at(0)->id()),
                      st->lookForPalette(m_doc->palettes().at(0)->id()));
    QCOMPARE(st->changeLine(ids[3], c4), QString("A → Half; %1 out").arg(b->name()));
}

void ShowTreePlay_Test::cueOfStepMapsTheChaserBack()
{
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->cueOfStep(ids[0], 0), ids[1]);
    QCOMPARE(st->cueOfStep(ids[0], 1), ids[2]);
    QCOMPARE(st->cueOfStep(ids[0], 1, 0), ids[4]);
    QCOMPARE(st->cueOfStep(ids[0], 1, 1), ids[5]);
    QCOMPARE(st->cueOfStep(ids[0], 1, 2), invalidId());
    QCOMPARE(st->cueOfStep(ids[0], 9), invalidId());
    quint32 listId = invalidId();
    QVERIFY(st->productionOfChaser(st->cueList(ids[0])->chaser, &listId) != invalidId());
    QCOMPARE(listId, ids[0]);
    // The sub-cues' own chaser is not a list of the production.
    QCOMPARE(st->productionOfChaser(st->cueList(st->subCueList(ids[2]))->chaser), invalidId());
}

/* A new production is current when nothing else has GO -- no production
   current, no chaser as the main cue list -- so a first production plays
   without a trip to Make current. It never takes GO from a choice. */
void ShowTreePlay_Test::aNewProductionIsCurrentWhenNothingElseHasGo()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    QCOMPARE(st->currentProduction(), invalidId());

    // The first: current, and GO plays its list once it has one.
    quint32 pa = 0;
    const quint32 la = oneListProduction("Dance", a->id(), 1, full, &pa);
    QCOMPARE(st->currentProduction(), pa);
    QCOMPARE(sc->mainCueList(), st->cueList(la)->chaser);

    // Another while one is current: not current.
    const quint32 pb = st->addProduction("Corporate");
    QCOMPARE(st->currentProduction(), pa);

    // "None" leaves the main cue list on Dance's list: GO still plays it, so
    // a new production doesn't take it.
    QVERIFY(st->setCurrentProduction(invalidId()));
    const quint32 pc = st->addProduction("Encore");
    QCOMPARE(st->currentProduction(), invalidId());
    QCOMPARE(sc->mainCueList(), st->cueList(la)->chaser);

    // A plain chaser chosen as the main cue list keeps GO too.
    Chaser *plain = new Chaser(m_doc);
    m_doc->addFunction(plain);
    sc->setMainCueList(plain->id());
    st->addProduction("Matinee");
    QCOMPARE(st->currentProduction(), invalidId());
    QCOMPARE(sc->mainCueList(), plain->id());

    // Nothing has GO once that chaser is gone: the next one made is current,
    // and undoing it leaves none.
    m_doc->deleteFunction(plain->id());
    const quint32 pd = st->addProduction("Gala");
    QCOMPARE(st->currentProduction(), pd);
    QVERIFY(st->undo());
    QVERIFY(st->production(pd) == nullptr);
    QCOMPARE(st->currentProduction(), invalidId());
    Q_UNUSED(pb)
    Q_UNUSED(pc)
}

/****************************************************************************
 * The bake re-plans only what changed; hits fade
 ****************************************************************************/

/* What the tree baked, as the rig would play it: per cue, its chaser step
   and its collection's members, each scene by what it lights and plays
   (groups, fixtures, palettes, what each leaves out, its layout spans),
   and the scene each of its layers plays. Ids of generated scenes are left
   out: two bakes that make the same scenes are the same. */
static QString describeScene(const Doc *doc, quint32 fid)
{
    const Function *f = doc->function(fid);
    const Scene *s = qobject_cast<const Scene *>(f);
    if (s == nullptr)
        return f == nullptr ? QString("-") : QString("f%1").arg(fid);
    auto ids = [](QList<quint32> l, bool sort) {
        if (sort)
            std::sort(l.begin(), l.end());
        QStringList out;
        for (quint32 i : l)
            out << QString::number(i);
        return out.join(',');
    };
    QString d = QString("g[%1] f[%2] p[%3]").arg(ids(s->fixtureGroups(), true), ids(s->fixtures(), true),
                                                 ids(s->palettes(), false));
    for (quint32 pid : s->palettes())
    {
        if (!s->excludedFixtures(pid).isEmpty())
            d += QString(" x%1[%2]").arg(pid).arg(ids(s->excludedFixtures(pid), true));
        const Scene::LayoutSpan span = s->layoutSpan(pid);
        if (!span.groups.isEmpty() || !span.fixtures.isEmpty())
            d += QString(" w%1[%2/%3]").arg(pid).arg(ids(span.groups, true), ids(span.fixtures, true));
    }
    return d;
}

static QStringList bakedState(const Doc *doc, ShowTreeController *st)
{
    QStringList out;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            const Chaser *ch = qobject_cast<const Chaser *>(doc->function(l.chaser));
            QList<ShowTree::ResolvedCue> rcs = st->resolved(l);
            for (int i = 0; i < l.cues.count(); ++i)
            {
                const ShowTree::Cue &c = l.cues.at(i);
                QString line = QString("%1/%2:").arg(l.name).arg(c.id);
                if (ch != nullptr && i < ch->stepsCount())
                {
                    const ChaserStep step = ch->steps().at(i);
                    line += QString(" step(%1 %2/%3/%4)").arg(step.fid == c.collection ? "own" : "other")
                                .arg(step.fadeIn).arg(step.hold).arg(step.fadeOut);
                }
                const Collection *coll = qobject_cast<const Collection *>(doc->function(c.collection));
                if (coll != nullptr)
                    for (quint32 fid : coll->functions())
                        line += " {" + describeScene(doc, fid) + "}";
                if (i < rcs.count())
                    for (const ShowTree::ResolvedLayer &rl : rcs.at(i).layers)
                        line += QString(" L%1=").arg(rl.target.signature())
                                + describeScene(doc, st->layerScene(c.id, rl.target));
                out << line;
            }
        }
    return out;
}

/* An edit re-plans only the cues whose resolved state it changes (the
   edited cue, and those tracking from it until a block or a hard value),
   and the show bakes exactly as a full bake would -- over a seeded run of
   random edits: looks, offs, modes, releases, includes, mixing, inserts,
   deletes, moves, skips, undo and redo, and a group's members changing
   under the tree. */
void ShowTreePlay_Test::incrementalBakeMatchesAFullBake()
{
    QList<FixtureGroup *> groups;
    groups << group("A", { m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[3] })
           << group("B", { m_fixtures[2], m_fixtures[3], m_fixtures[4], m_fixtures[5] })
           << group("C", { m_fixtures[4], m_fixtures[5], m_fixtures[6], m_fixtures[7] })
           << group("All", m_fixtures);
    QList<quint32> levels;
    for (int i = 0; i < 4; ++i)
        levels << dimmer(40 + 60 * i, QString("L%1").arg(i));
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Random");
    const quint32 listId = st->addCueList(prod, "Song");
    st->beginBatch("Build");
    for (int i = 0; i < 24; ++i)
    {
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setTargetLook(c, groupTarget(groups.at(i % groups.count())->id()),
                          st->lookForPalette(levels.at(i % levels.count())));
    }
    st->endBatch(true);
    QCOMPARE(st->cueList(listId)->cues.count(), 24);

    QRandomGenerator rng(20261030);
    auto anyCue = [&]() -> quint32 {
        const ShowTree::CueList *l = st->cueList(listId);
        return l->cues.isEmpty() ? ShowTree::invalidId()
                                 : l->cues.at(rng.bounded(int(l->cues.count()))).id;
    };
    auto anyGroup = [&]() { return groups.at(rng.bounded(int(groups.count())))->id(); };
    int planned = 0, cues = 0, edits = 0;
    for (int n = 0; n < 400; ++n)
    {
        const quint32 c = anyCue();
        if (c == ShowTree::invalidId())
            break;
        const int op = rng.bounded(14);
        switch (op)
        {
            case 0: case 1: case 2: case 3:
            {
                // One draw per statement: the order a compiler evaluates
                // call arguments in must not change the sequence.
                const quint32 g = anyGroup();
                const quint32 level = levels.at(rng.bounded(int(levels.count())));
                st->setTargetLook(c, groupTarget(g), st->lookForPalette(level));
            }
            break;
            case 4:
            {
                ShowTree::Look off;
                off.key = ShowTree::KeyDimmer;
                off.none = true;
                st->setTargetLook(c, groupTarget(anyGroup()), off);
            }
            break;
            case 5:
                st->setCueMode(c, ShowTree::CueMode(rng.bounded(4)));
            break;
            case 6:
                st->setTargetRelease(c, groupTarget(anyGroup()), rng.bounded(2) == 1);
            break;
            case 7:
                st->addInclude(c, anyCue());
            break;
            case 8:
                st->setCueMixOverlap(c, rng.bounded(2) == 1);
            break;
            case 9:
            {
                const ShowTree::CueList *l = st->cueList(listId);
                if (rng.bounded(2) == 0 || l->cues.count() < 8)
                {
                    const int at = rng.bounded(int(l->cues.count()));
                    l = nullptr;    // the edits below replace the tree's lists
                    const quint32 added = st->addCue(listId, at, "New");
                    st->setTargetLook(added, groupTarget(anyGroup()), st->lookForPalette(levels.first()));
                }
                else
                    st->removeCue(c);
            }
            break;
            case 10:
                st->moveCue(c, rng.bounded(int(st->cueList(listId)->cues.count())));
            break;
            case 11:
                st->setCuesSkipped({ c }, rng.bounded(3) == 0);
            break;
            case 12:
                if (rng.bounded(2) == 0)
                    st->undo();
                else
                    st->redo();
            break;
            case 13:
            {
                // Under the tree: a group's members change.
                FixtureGroup *g = groups.at(rng.bounded(3));
                const quint32 f = m_fixtures.at(rng.bounded(int(m_fixtures.count())));
                if (g->fixtureList().contains(f) && g->fixtureList().count() > 1)
                    g->resignFixture(f);
                else if (!g->fixtureList().contains(f))
                    g->assignFixture(f);
                st->bake();
            }
            break;
        }
        ++edits;
        if (op != 13)       // the rig changed: every cue is planned again
        {
            planned += st->lastBakePlanned();
            cues += int(st->cueList(listId)->cues.count());
        }
        else
            QCOMPARE(st->lastBakePlanned(), int(st->cueList(listId)->cues.count()));

        const QStringList incremental = bakedState(m_doc, st);
        st->forgetPlans();
        st->bake();
        QCOMPARE(st->lastBakePlanned(), int(st->cueList(listId)->cues.count()));
        const QStringList full = bakedState(m_doc, st);
        if (incremental != full)
        {
            for (int i = 0; i < qMax(incremental.count(), full.count()); ++i)
                if (incremental.value(i) != full.value(i))
                    qWarning().noquote() << "edit" << n << "\n incremental:" << incremental.value(i)
                                         << "\n full:       " << full.value(i);
        }
        QCOMPARE(incremental, full);
    }
    QCOMPARE(edits, 400);
    // An edit re-plans what it reaches, not the list (on 20 cues tracking
    // over 4 overlapping groups, a third of it on average).
    QVERIFY2(planned * 2 < cues, qPrintable(QString("%1 of %2 cues re-planned").arg(planned).arg(cues)));

    // One look changed in the middle of a long tracking run: that cue and
    // the ones it tracks into, not the cues before it.
    // Every edit replaces the tree's lists: work from the ids, never a
    // CueList pointer kept across an edit (it dangles).
    st->forgetPlans();
    st->bake();
    QList<quint32> ids;
    for (const ShowTree::Cue &cue : st->cueList(listId)->cues)
        ids << cue.id;
    QVERIFY(ids.count() >= 8);
    for (quint32 id : ids)
        st->setCueMode(id, ShowTree::CueMode::Track);
    QCOMPARE(st->cueList(listId)->cues.count(), ids.count());
    const quint32 mid = ids.at(ids.count() / 2);
    QVERIFY(st->setTargetLook(mid, groupTarget(groups.first()->id()), st->lookForPalette(levels.last())));
    QVERIFY(st->lastBakePlanned() > 0);
    QVERIFY(st->lastBakePlanned() <= int(ids.count()) - int(ids.count()) / 2);
}

/* A hit fades in and out by its own times (Q180): the collection a VC
   button fires starts its scenes with the hit's fade in, and stops them
   with its fade out. No fade: it snaps, as before. Saved with the show. */
void ShowTreePlay_Test::hitsFadeInAndOut()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 hit = st->addLook(prod, "Stab");
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(a->id())), st->lookForPalette(full));
    Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection));
    QVERIFY(coll != nullptr);

    // No fades: on at once, off at once.
    coll->start(m_doc->masterTimer(), FunctionParent::master());
    QHash<quint32, uchar> v = settle(3);
    QCOMPARE(int(v[0]), 255);
    coll->stop(FunctionParent::master());
    v = settle(3);
    QCOMPARE(int(v[0]), 0);

    // 1 s in, 2 s out.
    ShowTree::Cue c = *st->cue(hit);
    c.fadeIn = 1000;
    c.fadeOut = 2000;
    QVERIFY(st->setCue(c));
    QCOMPARE(coll->hitFadeIn(), 1000u);
    QCOMPARE(coll->hitFadeOut(), 2000u);
    coll->start(m_doc->masterTimer(), FunctionParent::master());
    v = settle(int(MasterTimer::frequency() / 2));          // half a second
    QVERIFY2(v[0] > 60 && v[0] < 200, qPrintable(QString::number(v[0])));
    v = settle(int(MasterTimer::frequency()));
    QCOMPARE(int(v[0]), 255);
    coll->stop(FunctionParent::master());
    v = settle(int(MasterTimer::frequency()));                // one of two seconds
    QVERIFY2(v[0] > 60 && v[0] < 200, qPrintable(QString::number(v[0])));
    v = settle(int(MasterTimer::frequency()) + 10);
    QCOMPARE(int(v[0]), 0);

    // A started-with override (a chaser step, a timeline) still wins.
    coll->start(m_doc->masterTimer(), FunctionParent::master(), 0, 0, 0);
    v = settle(3);
    QCOMPARE(int(v[0]), 255);
    coll->stop(FunctionParent::master());
    settle(3);

    // Undo takes the fades back off the collection.
    QVERIFY(st->undo());
    QCOMPARE(coll->hitFadeIn(), 0u);
    QVERIFY(st->redo());

    // Saved and loaded: the hit keeps them, its collection plays them.
    const QByteArray xml = engineXml(m_doc);
    QVERIFY(xml.contains("FadeIn=\"1000\""));
    Doc *other = new Doc(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other->loadXML(r, false));
    ShowTreeController *st2 = other->showTree();
    const ShowTree::Cue *loaded = st2->cue(hit);
    QVERIFY(loaded != nullptr);
    QCOMPARE(loaded->fadeIn, 1000u);
    QCOMPARE(loaded->fadeOut, 2000u);
    const Collection *lc = qobject_cast<const Collection *>(other->function(loaded->collection));
    QVERIFY(lc != nullptr);
    QCOMPARE(lc->hitFadeIn(), 1000u);
    QCOMPARE(lc->hitFadeOut(), 2000u);
    delete other;
}

/* Scoped hits (Q154): a hit is armed while its place is live -- its cue
   live, its list running (or the current production's main list with
   nothing running), its production current, always at the top. Of a
   button's hits the narrowest armed one fires. Worked out per GO, never
   per frame: hitArmingChanged() comes on a list's start, stop and cue. */
void ShowTreePlay_Test::hitsAreArmedWhileTheirPlaceIsLive()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 pa = 0, pb = 0;
    const quint32 la = oneListProduction("Dance", a->id(), 2, full, &pa);
    const quint32 lb = oneListProduction("Corporate", b->id(), 1, full, &pb);
    const quint32 c1 = st->cueList(la)->cues.at(0).id;
    const quint32 c2 = st->cueList(la)->cues.at(1).id;
    const quint32 onCue2 = st->addHit(HitScope::Cue, c2, "Strobe");
    const quint32 onList = st->addHit(HitScope::List, la, "Red");
    const quint32 onProd = st->addHit(HitScope::Production, pa, "Wash");
    const quint32 everywhere = st->addHit(HitScope::Global, pa, "Blackout");
    const quint32 otherProd = st->addHit(HitScope::Production, pb, "Corp");
    const QList<quint32> button = { everywhere, onProd, onList, onCue2 };
    QCOMPARE(st->currentProduction(), pa);

    // Nothing running: Dance current, its main list "the list we're in".
    QVERIFY(st->isHitArmed(everywhere));
    QVERIFY(st->isHitArmed(onProd));
    QVERIFY(st->isHitArmed(onList));
    QVERIFY(!st->isHitArmed(onCue2));
    QVERIFY(!st->isHitArmed(otherProd));
    QCOMPARE(st->armedHit(button), onList);

    // GO: cue 1 live; GO again: cue 2 live, its hit wins.
    QSignalSpy arming(st, &ShowTreeController::hitArmingChanged);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(la)->chaser));
    QVERIFY(chaser != nullptr);
    go(chaser);
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY(arming.count() > 0);
    QCOMPARE(st->runningCue(la), c1);
    QVERIFY(!st->isHitArmed(onCue2));
    QCOMPARE(st->armedHit(button), onList);
    arming.clear();
    go(chaser);
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY(arming.count() > 0);
    QCOMPARE(st->runningCue(la), c2);
    QVERIFY(st->isHitArmed(onCue2));
    QCOMPARE(st->armedHit(button), onCue2);
    // Ties: the first given.
    QCOMPARE(st->armedHit({ onProd, everywhere }), onProd);

    // Another list of Dance running: Main isn't, nor its hits.
    chaser->stop(FunctionParent::master());
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY(!st->isHitArmed(onCue2));
    QVERIFY(st->isHitArmed(onList));        // stopped: the main list again
    const quint32 encore = st->addCueList(pa, "Encore");
    const quint32 e1 = st->addCue(encore, -1, "E");
    st->setLayerLook(e1, st->addLayer(e1, groupTarget(a->id())), st->lookForPalette(full));
    Chaser *enc = qobject_cast<Chaser *>(m_doc->function(st->cueList(encore)->chaser));
    go(enc);
    settle(3);
    QCoreApplication::processEvents();
    QVERIFY(!st->isHitArmed(onList));
    QCOMPARE(st->armedHit(button), onProd);
    enc->stop(FunctionParent::master());
    settle(3);

    // Corporate current: Dance's production hits disarm; global stays.
    arming.clear();
    QVERIFY(m_doc->setCurrentProduction(pb));
    QVERIFY(arming.count() > 0);
    QVERIFY(!st->isHitArmed(onProd));
    QVERIFY(!st->isHitArmed(onList));
    QVERIFY(st->isHitArmed(otherProd));
    QCOMPARE(st->armedHit(button), everywhere);
    QCOMPARE(st->armedHit({ onProd, onList, onCue2 }), ShowTree::invalidId());
    Q_UNUSED(lb);
}

/****************************************************************************
 * 0.4: override hits
 ****************************************************************************/

/* An override hit wins over the show on its channels, intensity too: a
   blackout hit pulls a cue at full down (a plain hit can't, HTP). Let go,
   the channel fades over the hit's fade out to what the show plays NOW --
   here a cue that GO changed while the hit was held -- not to a snapshot. */
void ShowTreePlay_Test::anOverrideHitPullsIntensityDownAndFadesBackToTheShow()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(128, "Half");
    const quint32 out = dimmer(0, "Out");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 2, full, &prod);
    const quint32 c2 = st->cueList(listId)->cues.at(1).id;
    QVERIFY(st->setTargetLook(c2, groupTarget(a->id()), st->lookForPalette(half)));
    const quint32 hit = st->addHit(HitScope::Production, prod, "Blackout");
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(a->id())), st->lookForPalette(out));
    Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection));
    QVERIFY(coll != nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    MasterTimer *timer = m_doc->masterTimer();

    go(chaser);
    QCOMPARE(int(settle(5)[0]), 255);

    // A plain hit at 0 mixes: the cue's full wins.
    QVERIFY(!coll->hitOverride());
    coll->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 255);
    coll->stop(FunctionParent::master());
    settle(5);

    // Override, 2 s out: fired, the dimmer goes to 0 under the running cue.
    QVERIFY(st->setHitsOverride({ hit }, true));
    QVERIFY(st->isOverrideHit(hit));
    QVERIFY(coll->hitOverride());
    ShowTree::Cue c = *st->cue(hit);
    c.fadeOut = 2000;
    QVERIFY(st->setCue(c));
    coll->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 0);

    // GO while it is held: cue 2 plays half -- under the hit, still dark.
    go(chaser);
    QCOMPARE(int(settle(5)[0]), 0);
    QCOMPARE(st->runningCue(listId), c2);

    // Let go: back to cue 2's 128 (not the 255 the hit came in over), over
    // the hit's 2 s fade out.
    coll->stop(FunctionParent::master());
    QHash<quint32, uchar> v = settle(int(MasterTimer::frequency()));      // 1 of 2 s
    QVERIFY2(v[0] > 40 && v[0] < 90, qPrintable(QString::number(v[0])));
    v = settle(int(MasterTimer::frequency()) + 10);
    QCOMPARE(int(v[0]), 128);

    // Fade in too: from what plays (128) down to 0 over 1 s, not from 0.
    c = *st->cue(hit);
    c.fadeIn = 1000;
    c.fadeOut = 0;
    QVERIFY(st->setCue(c));
    coll->start(timer, FunctionParent::master());
    v = settle(int(MasterTimer::frequency() / 2));
    QVERIFY2(v[0] > 40 && v[0] < 90, qPrintable(QString::number(v[0])));
    v = settle(int(MasterTimer::frequency()));
    QCOMPARE(int(v[0]), 0);
    coll->stop(FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 128);

    // "House lights to full" pulls up as well: an override at full over 128.
    c = *st->cue(hit);
    c.fadeIn = 0;
    QVERIFY(st->setCue(c));
    QVERIFY(st->setLayerLook(hit, st->cue(hit)->layers.first().id, st->lookForPalette(full)));
    coll->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 255);
    coll->stop(FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 128);

    // Gone once let go: no override fader is left in the universe.
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    int left = 0;
    for (const QSharedPointer<GenericFader> &f : ua.first()->faders())
        if (!f.isNull() && f->priority() == Universe::HitOverride)
            ++left;
    m_doc->inputOutputMap()->releaseUniverses(false);
    QCOMPARE(left, 0);
}

/* Two overrides on one channel: the last fired wins; let it go and the one
   under it is back; let both go and the show is. */
void ShowTreePlay_Test::stackedOverridesLastFiredWins()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(128, "Half");
    const quint32 low = dimmer(60, "Low");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 1, full, &prod);
    const quint32 h1 = st->addHit(HitScope::Production, prod, "Half");
    st->setLayerLook(h1, st->addLayer(h1, groupTarget(a->id())), st->lookForPalette(half));
    const quint32 h2 = st->addHit(HitScope::Global, prod, "Low");
    st->setLayerLook(h2, st->addLayer(h2, groupTarget(a->id())), st->lookForPalette(low));
    QVERIFY(st->setHitsOverride({ h1, h2 }, true));
    Collection *one = qobject_cast<Collection *>(m_doc->function(st->cue(h1)->collection));
    Collection *two = qobject_cast<Collection *>(m_doc->function(st->cue(h2)->collection));
    QVERIFY(one != nullptr && two != nullptr);
    QVERIFY(one->hitOverride() && two->hitOverride());
    // Each override hit has scenes of its own, shared with nothing else.
    QVERIFY(!one->functions().isEmpty());
    for (quint32 fid : one->functions())
        QVERIFY(!two->functions().contains(fid));
    MasterTimer *timer = m_doc->masterTimer();
    go(qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)));
    QCOMPARE(int(settle(5)[0]), 255);

    one->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 128);
    two->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 60);           // the last fired, though lower
    two->stop(FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 128);          // back to the earlier override
    two->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 60);
    one->stop(FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 60);           // the one on top stays
    one->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 128);          // fired again: on top again
    one->stop(FunctionParent::master());
    two->stop(FunctionParent::master());
    QCOMPARE(int(settle(5)[0]), 255);          // the show
}

/* Stop all (the master timer's) and ALL OFF (a run command, through the One
   GO path) let go of overrides with everything else. */
void ShowTreePlay_Test::stopAllAndAllOffReleaseOverrides()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(128, "Half");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 1, half, &prod);
    const quint32 hit = st->addHit(HitScope::Production, prod, "House");
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(b->id())), st->lookForPalette(full));
    QVERIFY(st->setHitsOverride({ hit }, true));
    Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    MasterTimer *timer = m_doc->masterTimer();

    // Stop all: the timer stops every function on its next tick.
    go(chaser);
    coll->start(timer, FunctionParent::master());
    QHash<quint32, uchar> v = settle(5);
    QCOMPARE(int(v[0]), 128);
    QCOMPARE(int(v[1]), 255);
    timer->m_stopAllFunctions = true;
    tick(1);
    timer->m_stopAllFunctions = false;
    v = settle(5);
    QVERIFY(!coll->isRunning());
    QCOMPARE(int(v[0]), 0);
    QCOMPARE(int(v[1]), 0);

    // ALL OFF through ShowControl::run(), as the routes send it.
    go(chaser);
    coll->start(timer, FunctionParent::master());
    QCOMPARE(int(settle(5)[1]), 255);
    ShowControl::Request r;
    r.command = ShowControl::AllOff;
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteOther));
    v = settle(5);
    QVERIFY(!coll->isRunning());
    QCOMPARE(int(v[1]), 0);
    QCOMPARE(int(v[0]), 0);
}

/* Fade and stop with a cue previewed in Design (2026-12-23): the preview plays
   over everything, and its fader, faded out by the stop, was never let go --
   its zero stayed over the next GO, in Operate too. */
void ShowTreePlay_Test::fadeAndStopOverAPreviewLeavesTheNextGoLit()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 1, full, &prod);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    MasterTimer *timer = m_doc->masterTimer();

    st->pickCue(st->cueList(listId)->cues.at(0).id);
    QCOMPARE(int(settle(5)[0]), 255);

    // It waits for the timer's thread to stop everything.
    timer->start();
    FixtureRest::stopAll(m_doc, 100);
    timer->stop();
    st->stopPreview();                  // the Show Tree left
    QCOMPARE(int(settle(20)[0]), 0);

    m_doc->setMode(Doc::Operate);
    go(chaser);
    QCOMPARE(int(settle(10)[0]), 255);
    QVERIFY(chaser->isRunning());
    chaser->stop(FunctionParent::master());
    settle(5);
    m_doc->setMode(Doc::Design);
}

/* Saved as Override="1" (absent: a plain hit, as before); undo takes it
   back; the Blind view draws an override only while it is live. */
void ShowTreePlay_Test::overrideHitsSaveLoadUndoAndBlind()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    const quint32 out = dimmer(0, "Out");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 1, full, &prod);
    const quint32 cueId = st->cueList(listId)->cues.at(0).id;
    const quint32 plain = st->addHit(HitScope::Production, prod, "Plain");
    st->setLayerLook(plain, st->addLayer(plain, groupTarget(a->id())), st->lookForPalette(out));
    const quint32 hit = st->addHit(HitScope::Production, prod, "Blackout");
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(a->id())), st->lookForPalette(out));

    QVERIFY(!engineXml(m_doc).contains("Override=\"1\""));
    QVERIFY(st->setHitsOverride({ hit }, true));
    QVERIFY(!st->setHitsOverride({ hit }, true));          // nothing to change
    QVERIFY(!st->setHitsOverride({ cueId }, true));        // a cue is no hit
    QVERIFY(!st->isOverrideHit(cueId));
    QVERIFY(st->undo());
    QVERIFY(!st->isOverrideHit(hit));
    Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection));
    QVERIFY(!coll->hitOverride());
    QVERIFY(st->redo());
    QVERIFY(st->isOverrideHit(hit));
    QVERIFY(coll->hitOverride());

    // Blind: the cue in edit as levels, the override over it only while live.
    QCOMPARE(int(uchar(st->blindLevels(cueId).value(m_fixtures[0]).at(0))), 255);
    coll->start(m_doc->masterTimer(), FunctionParent::master());
    settle(3);
    QCOMPARE(int(uchar(st->blindLevels(cueId).value(m_fixtures[0]).at(0))), 0);
    QCOMPARE(int(uchar(st->cueLevels(cueId).value(m_fixtures[0]).at(0))), 255);
    coll->stop(FunctionParent::master());
    settle(3);
    QCOMPARE(int(uchar(st->blindLevels(cueId).value(m_fixtures[0]).at(0))), 255);

    // Saved and loaded.
    const QByteArray xml = engineXml(m_doc);
    QCOMPARE(xml.count("Override=\"1\""), 1);
    Doc *other = new Doc(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other->loadXML(r, false));
    ShowTreeController *st2 = other->showTree();
    QVERIFY(st2->isOverrideHit(hit));
    QVERIFY(!st2->isOverrideHit(plain));
    const Collection *lc = qobject_cast<const Collection *>(other->function(st2->cue(hit)->collection));
    QVERIFY(lc != nullptr && lc->hitOverride());
    const Collection *pc = qobject_cast<const Collection *>(other->function(st2->cue(plain)->collection));
    QVERIFY(pc != nullptr && !pc->hitOverride());
    // Its scenes are still its own after the load's bake.
    for (quint32 fid : lc->functions())
        QVERIFY(!pc->functions().contains(fid));
    delete other;
}

/* Sub GO's choice of a cue's hits: on by default (nothing saved, so an
   older show takes every hit as before), SubGo="0" when unticked, read
   back; a missing attribute is on; undo takes the tick back. */
void ShowTreePlay_Test::subGoHitChoiceSavesLoadsAndUndoes()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 listId = oneListProduction("Dance", a->id(), 1, full, &prod);
    const quint32 cueId = st->cueList(listId)->cues.at(0).id;
    const quint32 ooh = st->addHit(HitScope::Cue, cueId, "Ooh");
    const quint32 aah = st->addHit(HitScope::Cue, cueId, "Aah");
    QVERIFY(st->isHitOnSubGo(ooh) && st->isHitOnSubGo(aah));
    QVERIFY(!st->isHitOnSubGo(cueId));                       // a cue is no hit
    QVERIFY(!engineXml(m_doc).contains("SubGo=\"0\""));
    QCOMPARE(st->subGoChosenHits(cueId), QList<quint32>({ ooh, aah }));

    QVERIFY(st->setHitsOnSubGo({ aah }, false));
    QVERIFY(!st->setHitsOnSubGo({ aah }, false));            // nothing to change
    QVERIFY(!st->setHitsOnSubGo({ cueId }, false));          // a cue is no hit
    QCOMPARE(st->subGoChosenHits(cueId), QList<quint32>({ ooh }));
    QCOMPARE(st->subGoHits(cueId), QList<quint32>({ ooh, aah }));
    QCOMPARE(st->subGoText(cueId), QString("Sub GO: fires hit H1 Ooh"));
    QVERIFY2(st->hitSubGoText(aah).startsWith("Sub GO skips this on cue "), qPrintable(st->hitSubGoText(aah)));
    QVERIFY(st->undo());
    QVERIFY(st->isHitOnSubGo(aah));
    QCOMPARE(st->subGoText(cueId), QString("Sub GO: fires H1 Ooh, H2 Aah in turn"));
    QVERIFY(st->redo());
    QVERIFY(!st->isHitOnSubGo(aah));

    // Saved and loaded: only the unticked hit carries it.
    const QByteArray xml = engineXml(m_doc);
    QCOMPARE(xml.count("SubGo=\"0\""), 1);
    {
        Doc *other = new Doc(this);
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        QVERIFY(other->loadXML(r, false));
        QVERIFY(other->showTree()->isHitOnSubGo(ooh));
        QVERIFY(!other->showTree()->isHitOnSubGo(aah));
        delete other;
    }
    // An older show (no attribute at all): every hit is on Sub GO.
    {
        QByteArray old = xml;
        old.replace("SubGo=\"0\"", "");
        Doc *other = new Doc(this);
        QXmlStreamReader r(old);
        r.readNextStartElement();
        QVERIFY(other->loadXML(r, false));
        QVERIFY(other->showTree()->isHitOnSubGo(aah));
        QCOMPARE(other->showTree()->subGoChosenHits(cueId), QList<quint32>({ ooh, aah }));
        delete other;
    }

    // None ticked: the page says so rather than going blank.
    QVERIFY(st->setHitsOnSubGo({ ooh }, false));
    QCOMPARE(st->subGoText(cueId), QString("Sub GO: no hits chosen, it does nothing here"));
}

/****************************************************************************
 * 0.4 coverage
 ****************************************************************************/

/* CHANGELOG 0.4.0 "QLab out ... not for blind or previews": a Design
   preview of a cue (it plays on the rig) and an edit made with the rig in
   Blind send nothing to QLab; the GO that then plays a cue sends it. */
void ShowTreePlay_Test::aPreviewOrBlindEditSendsNothingToQLab()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(128, "Half");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    const quint32 listId = oneListProduction("Dance", a->id(), 2, full);
    const quint32 c1 = st->cueList(listId)->cues.at(0).id;
    const quint32 c2 = st->cueList(listId)->cues.at(1).id;
    QCOMPARE(sc->mainCueList(), st->cueList(listId)->chaser);
    QCOMPARE(m_doc->mode(), Doc::Design);

    QList<ShowControl::OutMessage> got;
    sc->setOutSender([&got](const ShowControl::OutMessage &m) { got << m; return true; });
    ShowControl::OutSettings o;
    o.oscEnabled = true;
    o.oscHost = "127.0.0.1";
    o.mscEnabled = true;
    o.mscOutput = "Out";
    sc->setOutSettings(o);

    // A preview: on the rig, not sent.
    st->previewCue(c2);
    QCOMPARE(int(settle(5)[0]), 255);
    QCOMPARE(st->previewedCue(), c2);
    QVERIFY(got.isEmpty());

    // Blind: the rig muted; picking another cue and editing it sends nothing.
    QVERIFY(m_doc->inputOutputMap()->setOutputInhibited(true));
    st->pickCue(c1);
    QVERIFY(st->setTargetLook(c1, groupTarget(a->id()), st->lookForPalette(half)));
    QCOMPARE(int(settle(5)[0]), 128);
    QVERIFY(got.isEmpty());
    m_doc->inputOutputMap()->setOutputInhibited(false);
    st->stopPreview();
    settle(3);
    QVERIFY(got.isEmpty());

    // The GO: cue 1 on stage, and on to QLab (OSC and MSC).
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QCOMPARE(int(settle(5)[0]), 128);
    QCOMPARE(got.count(), 2);
    QVERIFY(got.at(0).data.startsWith("/cue/1/start"));
    QCOMPARE(got.at(1).kind, ShowControl::OutMessage::Msc);
}

/* CHANGELOG 0.4.0 "Scoped hits": a hit under a cue, held (fired while its
   cue was live) when GO takes the list to the next cue, lets go over its
   Fade out -- the channel ramps down across the ticks to 0. The holder
   lets go on hitArmingChanged() as a VC button does
   (VCButton::slotShowTreeChanged); the ramp is the engine's. */
void ShowTreePlay_Test::aHeldCueHitLetsGoOverItsFadeOutWhenItsCueEnds()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = oneListProduction("Dance", a->id(), 2, full);
    const quint32 c1 = st->cueList(listId)->cues.at(0).id;
    const quint32 c2 = st->cueList(listId)->cues.at(1).id;
    const quint32 hit = st->addHit(HitScope::Cue, c1, "Strobe");
    QVERIFY(hit != ShowTree::invalidId());
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(b->id())), st->lookForPalette(full));
    ShowTree::Cue h = *st->cue(hit);
    h.fadeOut = 1000;
    QVERIFY(st->setCue(h));
    Function *coll = m_doc->function(st->lookFunction(hit));
    QVERIFY(coll != nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);

    // The holder: fires the armed hit, lets go when it is armed no more.
    QObject holder;
    connect(st, &ShowTreeController::hitArmingChanged, &holder, [&]() {
        if (!st->isHitArmed(hit) && coll->isRunning())
            coll->stop(FunctionParent::master());
    });

    go(chaser);
    settle(5);
    QCoreApplication::processEvents();
    QCOMPARE(st->runningCue(listId), c1);
    QCOMPARE(st->armedHit({ hit }), hit);
    coll->start(m_doc->masterTimer(), FunctionParent::master());
    QCOMPARE(int(settle(5)[1]), 255);

    // GO: cue 2 live, the hit's cue over -- it lets go over its 1 s.
    go(chaser);
    tick(2);
    QCoreApplication::processEvents();
    QCOMPARE(st->runningCue(listId), c2);
    QVERIFY(!st->isHitArmed(hit));
    QList<int> ramp;
    const int step = int(MasterTimer::frequency() / 5);       // 200 ms
    for (int i = 0; i < 4; ++i)
        ramp << int(settle(step)[1]);
    for (int i = 1; i < ramp.count(); ++i)
        QVERIFY2(ramp.at(i) < ramp.at(i - 1), qPrintable(QString("not a ramp: %1").arg(
                     QStringList({ QString::number(ramp[0]), QString::number(ramp[1]),
                                   QString::number(ramp[2]), QString::number(ramp[3]) }).join(' '))));
    QVERIFY2(ramp.first() > 128 && ramp.first() < 255, qPrintable(QString::number(ramp.first())));
    QVERIFY2(ramp.last() > 0 && ramp.last() < 128, qPrintable(QString::number(ramp.last())));
    QHash<quint32, uchar> v = settle(int(MasterTimer::frequency() / 2));
    QCOMPARE(int(v[1]), 0);
    QCOMPARE(int(v[0]), 255);                                   // the cue plays on
    QVERIFY(!coll->isRunning());
}

/* CHANGELOG 0.4.0 "Scoped hits": a hit under a list is not armed while
   another list runs, so the button (which fires the armed hit) changes
   nothing on the rig; with its list running the same press lights it. */
void ShowTreePlay_Test::aListHitDoesNothingWhileItsListIsntRunning()
{
    FixtureGroup *a = group("A", { m_fixtures[0] });
    FixtureGroup *b = group("B", { m_fixtures[1] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    const quint32 mainList = oneListProduction("Dance", a->id(), 1, full, &prod);
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 e1 = st->addCue(encore, -1, "E");
    st->setLayerLook(e1, st->addLayer(e1, groupTarget(a->id())), st->lookForPalette(full));
    const quint32 hit = st->addHit(HitScope::List, mainList, "Red");
    st->setLayerLook(hit, st->addLayer(hit, groupTarget(b->id())), st->lookForPalette(full));
    Chaser *enc = qobject_cast<Chaser *>(m_doc->function(st->cueList(encore)->chaser));
    Chaser *main = qobject_cast<Chaser *>(m_doc->function(st->cueList(mainList)->chaser));
    QVERIFY(enc != nullptr && main != nullptr);

    // A button holding the hit: fires the armed one, if any.
    auto press = [&]() {
        const quint32 armed = st->armedHit({ hit });
        if (armed == ShowTree::invalidId())
            return false;
        m_doc->function(st->lookFunction(armed))->start(m_doc->masterTimer(), FunctionParent::master());
        return true;
    };

    go(enc);
    QHash<quint32, uchar> v = settle(5);
    QCoreApplication::processEvents();
    QCOMPARE(int(v[0]), 255);
    QVERIFY(!st->isHitArmed(hit));
    QVERIFY(!press());
    v = settle(5);
    QCOMPARE(int(v[1]), 0);
    QVERIFY(!m_doc->function(st->lookFunction(hit))->isRunning());

    // Its own list running: the same press lights it.
    enc->stop(FunctionParent::master());
    settle(3);
    go(main);
    settle(5);
    QCoreApplication::processEvents();
    QVERIFY(st->isHitArmed(hit));
    QVERIFY(press());
    QCOMPARE(int(settle(5)[1]), 255);
}

/*****************************************************************************
 * Found by the independent evaluation of 0.4.12
 *****************************************************************************/

void ShowTreePlay_Test::theRunningCueWithSubCuesIsFound()
{
    /* runningCue() matches the playing step's function to a cue's
       Collection, but a cue with sub-cues bakes to a step that plays its
       sub-cue chaser (step.fid = the sub-cues' chaser). While such a cue
       plays nothing finds it: a hit scoped to it never arms (the pad's RT
       says "No hit armed"), Record running refuses, the pad's walk in
       Operate says nothing runs, Why is this on? and the calling script
       miss it. */
    const QList<quint32> ids = subCueShow();
    ShowTreeController *st = m_doc->showTree();
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(ids[0])->chaser));
    QVERIFY(outer != nullptr);
    go(outer);
    settle();
    QCOMPARE(st->runningCue(ids[0]), ids[1]);   // cue 1: found
    go(outer);                                  // cue 2, with 2.1
    settle();
    QCOMPARE(outer->currentStepIndex(), 1);
    QVERIFY2(st->runningCue(ids[0]) == ids[2], "cue 2 (it has sub-cues) is playing and runningCue() finds no cue");
}

quint32 ShowTreePlay_Test::levelsList(const QList<int> &levels, QList<quint32> *cues)
{
    // One list, cue i setting fixture 0 (group A) to levels[i]; current.
    FixtureGroup *a = group("A", { m_fixtures[0] });
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Tech");
    const quint32 listId = st->addCueList(prod, "Tech list");
    for (int i = 0; i < levels.count(); ++i)
    {
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, groupTarget(a->id())),
                         st->lookForPalette(dimmer(levels[i], QString("L%1").arg(levels[i]))));
        *cues << c;
    }
    st->setCurrentProduction(prod);
    return listId;
}

void ShowTreePlay_Test::anEarlierCueAddedOrDeletedMidRunKeepsTheCueOnStage()
{
    /* A cue added or deleted earlier in a list that is running: the bake
       used to replace the chaser's steps in place, while the runner keeps a
       step INDEX -- so it then stood on another cue than the one on stage.
       runningCue() and the Run tab named the wrong cue and the next GO
       skipped one (at the end of the list it stopped the list instead of
       playing the last cue). The tracked state (the step started last, the
       steps played) must follow too, or the next GO looks like a jump and
       puts on what a cue that never played sets. */
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    QVERIFY(chaser() != nullptr);
    QSignalSpy stepSaid(chaser(), &Chaser::currentStepChanged);
    for (int i = 0; i < 3; ++i)
    {
        go(chaser());
        settle();
    }
    QCOMPARE(st->runningCue(listId), cues[2]);  // cue 3 on stage
    QCOMPARE(int(settle(5)[0]), 120);

    // A cue added at the top, with a look of its own on an RGB par that it
    // releases: cue 3 stays on stage, and the new cue never played. (The
    // tree's tracking sets the par in every later cue, so this can't show
    // a stale restack; stepsSetMidRunCarryTheTrackedState() does.)
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Generic", "Generic RGB");
    QVERIFY(def != nullptr);
    Fixture *par = new Fixture(m_doc);
    par->setName("Par");
    par->setFixtureDefinition(def, def->mode("RGB Dimmer"));
    par->setAddress(8);
    par->setUniverse(0);
    m_doc->addFixture(par);
    FixtureGroup *b = group("B", { par->id() });
    QLCPalette *redPalette = new QLCPalette(QLCPalette::Color, m_doc);
    redPalette->setName("Red");
    redPalette->setValue(QLCPalette::colorToString(QColor(Qt::red), QColor(Qt::black)));
    m_doc->addPalette(redPalette);
    auto red = [this]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->preGMValues().at(8));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    stepSaid.clear();
    const quint32 top = st->addCue(listId, -1, "Top");
    QVERIFY(top != ShowTree::invalidId());
    const quint32 topLayer = st->addLayer(top, groupTarget(b->id()));
    st->setLayerLook(top, topLayer, st->lookForPalette(redPalette->id()));
    QVERIFY(st->setLayerRelease(top, topLayer, true));
    QHash<quint32, uchar> out = settle(5);
    QCOMPARE(int(out[0]), 120);
    QCOMPARE(red(), 0);
    QCOMPARE(st->runningCue(listId), cues[2]);
    QCOMPARE(chaser()->currentStepIndex(), 3);
    QVERIFY(!stepSaid.isEmpty());               // the Run tab hears it moved
    QCOMPARE(stepSaid.last().at(0).toInt(), 3);

    // The next GO plays cue 4 -- and nothing of the cue that never played.
    go(chaser());
    out = settle(5);
    QCOMPARE(int(out[0]), 160);
    QVERIFY2(red() == 0, qPrintable(QString("GO after a cue was added at the top put on its look "
                                            "(the par's red at %1)").arg(red())));
    QCOMPARE(st->runningCue(listId), cues[3]);

    // Cue 1 deleted: cue 4 stays on stage, named as the one running.
    QVERIFY(st->removeCue(cues[0]));
    out = settle(5);
    QCOMPARE(int(out[0]), 160);
    QVERIFY2(st->runningCue(listId) == cues[3],
             qPrintable(QString("cue 1 deleted while cue 4 plays: runningCue() now says %1")
                            .arg(st->runningCue(listId) == cues[4] ? QStringLiteral("cue 5")
                                                                   : QStringLiteral("no cue"))));
    QVERIFY(chaser()->isRunning());

    // The next GO plays cue 5, the last (it used to stop the list).
    go(chaser());
    out = settle(5);
    QCOMPARE(int(out[0]), 200);
    QCOMPARE(red(), 0);
    QCOMPARE(st->runningCue(listId), cues[4]);
}

void ShowTreePlay_Test::stepsSetMidRunCarryTheTrackedState()
{
    /* Chaser::setSteps() on a running list (the bake's way): the runner's
       tracked state -- the step started last, the steps played -- follows
       the steps. Left on the old indices, the GO after a step added at the
       top looked like a jump, and restack() put on what the new step sets
       though it never played: a channel only it sets (a head's pan, LTP)
       came up at that GO and stayed. Plain Collections: no Show Tree
       tracking carries anything on. A moving head's pan: LTP (a par's
       colour is intensity, HTP, which the restack leaves alone). */
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Clay Paky", "Sharpy");
    QVERIFY(def != nullptr);
    Fixture *head = new Fixture(m_doc);
    head->setName("Spot");
    head->setFixtureDefinition(def, def->mode("Standard"));
    head->setAddress(8);
    head->setUniverse(0);
    m_doc->addFixture(head);
    const quint32 pan = head->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
    QVERIFY(pan != QLCChannel::invalid());
    auto cue = [this](quint32 fixture, quint32 channel, uchar value) {
        Scene *scene = new Scene(m_doc);
        scene->setValue(fixture, channel, value);
        m_doc->addFunction(scene);
        Collection *coll = new Collection(m_doc);
        coll->addFunction(scene->id());
        m_doc->addFunction(coll);
        return coll->id();
    };
    auto panNow = [this, pan]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->preGMValues().at(int(8 + pan)));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    QList<ChaserStep> steps;
    for (int level : { 40, 80, 120, 160 })
    {
        ChaserStep step(cue(m_fixtures[0], 0, uchar(level)), 0, Function::infiniteSpeed(), 0);
        step.duration = Function::infiniteSpeed();
        steps << step;
    }
    Chaser *chaser = new Chaser(m_doc);
    chaser->setRunOrder(Function::SingleShot);
    // As the bake's lists: each step's own times, held until a GO.
    chaser->setFadeInMode(Chaser::PerStep);
    chaser->setFadeOutMode(Chaser::PerStep);
    chaser->setDurationMode(Chaser::PerStep);
    m_doc->addFunction(chaser);
    chaser->setSteps(steps);
    QCOMPARE(chaser->stepsCount(), 4);
    for (int i = 0; i < 3; ++i)
    {
        go(chaser);
        settle();
    }
    QCOMPARE(chaser->currentStepIndex(), 2);
    QCOMPARE(int(settle(5)[0]), 120);

    ChaserStep top(cue(head->id(), pan, 200), 0, Function::infiniteSpeed(), 0);
    top.duration = Function::infiniteSpeed();
    steps.prepend(top);
    chaser->setSteps(steps);
    QCOMPARE(chaser->currentStepIndex(), 3);
    QCOMPARE(int(settle(5)[0]), 120);
    QCOMPARE(panNow(), 0);

    go(chaser);
    QCOMPARE(int(settle(5)[0]), 160);
    QCOMPARE(chaser->currentStepIndex(), 4);
    QVERIFY2(panNow() == 0, qPrintable(QString("GO after a step was added at the top put on what it sets "
                                               "(the head's pan at %1), though it never played").arg(panNow())));
}

void ShowTreePlay_Test::theCueOnStageDeletedHoldsUntilGoThenTheNextPlays()
{
    /* The cue on stage deleted from its running list. The runner kept its
       old index, which now named the cue after it: the next GO skipped that
       one (and restacked, putting on what a cue that never played set).
       Now its light is held as it is -- no cue of the list named as
       running -- and GO plays the cue that slid into its place. */
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    QVERIFY(chaser() != nullptr);
    for (int i = 0; i < 3; ++i)
    {
        go(chaser());
        settle();
    }
    QCOMPARE(st->runningCue(listId), cues[2]);
    QCOMPARE(int(settle(5)[0]), 120);

    QVERIFY(st->removeCue(cues[2]));
    QCOMPARE(int(settle(10)[0]), 120);          // held, not let go of, nothing else started
    QVERIFY(chaser()->isRunning());
    QCOMPARE(st->runningCue(listId), ShowTree::invalidId());
    QCOMPARE(chaser()->currentStepIndex(), 1);  // just before its place
    QCOMPARE(m_doc->showControl()->standbyStep(chaser()), 2);   // NEXT: cue 4

    go(chaser());
    QVERIFY2(int(settle(5)[0]) == 160,
             qPrintable(QString("GO after the cue on stage was deleted played %1, not cue 4")
                            .arg(int(settle(1)[0]))));
    QCOMPARE(st->runningCue(listId), cues[3]);
    go(chaser());
    QCOMPARE(int(settle(5)[0]), 200);
    QCOMPARE(st->runningCue(listId), cues[4]);
}

void ShowTreePlay_Test::backWhileADeletedCueIsHeldPlaysTheCueBeforeIt()
{
    /* A deleted cue held until GO: the list stands on the cue before it.
       Back plays that one (it played the one before that); with the first
       cue deleted there is none, and the held cue stays -- the list never
       stops under it. */
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    for (int i = 0; i < 3; ++i)
    {
        QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
        settle();
    }
    QCOMPARE(st->runningCue(listId), cues[2]);
    QVERIFY(st->removeCue(cues[2]));
    QCOMPARE(int(settle(5)[0]), 120);           // held
    QVERIFY(sc->execute({ ShowControl::Back, QString(), QString() }));
    QVERIFY2(int(settle(5)[0]) == 80, qPrintable(QString("Back while cue 3 was held played %1, not cue 2")
                                                      .arg(int(settle(1)[0]))));
    QCOMPARE(st->runningCue(listId), cues[1]);
    chaser()->stop(FunctionParent::master());
    settle();

    // The first cue deleted while on stage: Back keeps it, the list runs.
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QCOMPARE(int(settle(5)[0]), 40);
    QCOMPARE(st->runningCue(listId), cues[0]);
    QVERIFY(st->removeCue(cues[0]));
    QCOMPARE(int(settle(5)[0]), 40);
    QSignalSpy said(sc, &ShowControl::commandHandled);
    QVERIFY(sc->execute({ ShowControl::Back, QString(), QString() }));
    QCOMPARE(int(settle(5)[0]), 40);
    QVERIFY2(chaser()->isRunning(), "Back with the first cue deleted and held stopped the list");
    QVERIFY(!said.isEmpty());
    QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("it stays until GO")),
             qPrintable(said.last().at(0).toString()));
    // A Back sent straight to the chaser: the same.
    ChaserAction back;
    back.m_action = ChaserPreviousStep;
    back.m_stepIndex = -1;
    back.m_masterIntensity = 1.0;
    back.m_stepIntensity = 1.0;
    back.m_fadeMode = Chaser::FromFunction;
    chaser()->setAction(back);
    QCOMPARE(int(settle(5)[0]), 40);
    QVERIFY(chaser()->isRunning());
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QCOMPARE(int(settle(5)[0]), 80);            // cue 2, now first
    QCOMPARE(st->runningCue(listId), cues[1]);
}

void ShowTreePlay_Test::backGoesPastCuesThatFollowOn()
{
    // 1 GO, 2 GO, 3 and 4 follow on by themselves, 5 GO, 6 GO.
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 20, 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    for (int i : { 2, 3 })
    {
        Cue c = *st->cue(cues[i]);
        c.hold = i == 2 ? 200 : 0;
        QVERIFY(st->setCue(c));
    }
    const ShowControl::Command go = ShowControl::Go, back = ShowControl::Back;
    auto press = [&](ShowControl::Command what, int ticks = 30) {
        return sc->execute({ what, QString(), QString() }) ? int(settle(ticks)[0]) : -1;
    };
    QCOMPARE(press(go), 20);
    QCOMPARE(press(go), 40);
    QCOMPARE(press(go), 160);                   // 3, 4 and 5 by one GO
    QCOMPARE(press(go), 200);
    // Back: 5, then 2, the cue that GO was pressed on, then 1. It went 5, 5, 5.
    QSignalSpy taken(sc, &ShowControl::cueTaken);
    QCOMPARE(press(back), 160);
    QCOMPARE(press(back), 40);
    QCOMPARE(taken.last().at(4).toInt(), 1);    // the log and the crew's phones are told 2, not 4
    QCOMPARE(st->runningCue(listId), cues[1]);
    QCOMPARE(press(back), 20);
    QCOMPARE(press(back), 20);                  // the first: it stays
    QVERIFY(chaser()->isRunning());
    // The next GOs play them all again, as written.
    QCOMPARE(press(go), 40);
    QCOMPARE(press(go, 3), 80);                 // in the middle of it
    QCOMPARE(press(back, 3), 40);               // Back there undoes that GO too
    QCOMPARE(press(go), 160);
    QCOMPARE(st->runningCue(listId), cues[4]);

    // None before it waits: the cue before, as ever (it plays on from there).
    for (int i : { 0, 1 })
    {
        Cue c = *st->cue(cues[i]);
        c.hold = 200;
        QVERIFY(st->setCue(c));
    }
    QCOMPARE(press(back, 1), 120);
    QCOMPARE(press(go), 160);
}

void ShowTreePlay_Test::backIntoALoopThatRunsUntilGo()
{
    // 1 GO, then 2 and 3 go round by themselves until a GO takes it to 4. The
    // last GO was pressed in the loop: Back is into it, not past it to cue 1.
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 20, 40, 80, 120 }, &cues);
    for (int i : { 1, 2 })
    {
        Cue c = *st->cue(cues[i]);
        c.hold = 400;
        QVERIFY(st->setCue(c));
    }
    QVERIFY(st->setCueLink(cues[2], cues[1], Cue::LoopUntilGo));
    auto press = [&](ShowControl::Command what, int ticks) {
        return sc->execute({ what, QString(), QString() }) ? int(settle(ticks)[0]) : -1;
    };
    QCOMPARE(press(ShowControl::Go, 5), 20);
    QCOMPARE(press(ShowControl::Go, 5), 40);
    QCOMPARE(press(ShowControl::Go, 30), 120);
    QCOMPARE(st->runningCue(listId), cues[3]);
    press(ShowControl::Back, 5);
    QVERIFY2(st->runningCue(listId) == cues[1] || st->runningCue(listId) == cues[2],
             "Back went past the loop the last GO was pressed in");
    QCOMPARE(press(ShowControl::Go, 30), 120);
}

void ShowTreePlay_Test::theFirstCueDeletedLeavesTheListsStartingState()
{
    /* The first cue deleted while on stage: the next GO is not the list
       starting again -- it used to take the stage as it stood (the deleted
       cue's held pan in it) as the list's starting state, so a later Back
       brought back a ghost of the deleted cue. Plain Collections, a head's
       pan (LTP). */
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Clay Paky", "Sharpy");
    QVERIFY(def != nullptr);
    Fixture *head = new Fixture(m_doc);
    head->setName("Spot");
    head->setFixtureDefinition(def, def->mode("Standard"));
    head->setAddress(8);
    head->setUniverse(0);
    m_doc->addFixture(head);
    const quint32 pan = head->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
    QVERIFY(pan != QLCChannel::invalid());
    auto cue = [this](const QList<SceneValue> &values) {
        Scene *scene = new Scene(m_doc);
        for (const SceneValue &v : values)
            scene->setValue(v.fxi, v.channel, v.value);
        m_doc->addFunction(scene);
        Collection *coll = new Collection(m_doc);
        coll->addFunction(scene->id());
        m_doc->addFunction(coll);
        ChaserStep step(coll->id(), 0, Function::infiniteSpeed(), 0);
        step.duration = Function::infiniteSpeed();
        return step;
    };
    auto panNow = [this, pan]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->preGMValues().at(int(8 + pan)));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    const quint32 dim = m_fixtures[0];
    QList<ChaserStep> steps;
    steps << cue({ SceneValue(dim, 0, 40), SceneValue(head->id(), pan, 200) })
          << cue({ SceneValue(dim, 0, 80) })
          << cue({ SceneValue(dim, 0, 120), SceneValue(head->id(), pan, 50) })
          << cue({ SceneValue(dim, 0, 160) });
    Chaser *chaser = new Chaser(m_doc);
    chaser->setRunOrder(Function::SingleShot);
    chaser->setFadeInMode(Chaser::PerStep);
    chaser->setFadeOutMode(Chaser::PerStep);
    chaser->setDurationMode(Chaser::PerStep);
    m_doc->addFunction(chaser);
    chaser->setSteps(steps);
    go(chaser);
    QCOMPARE(int(settle(5)[0]), 40);
    QCOMPARE(panNow(), 200);

    steps.removeFirst();                        // cue 1 deleted on stage
    chaser->setSteps(steps);
    QCOMPARE(panNow(), 200);                    // held
    go(chaser);                                 // the new first: no pan
    QCOMPARE(int(settle(5)[0]), 80);
    go(chaser);
    QCOMPARE(int(settle(5)[0]), 120);
    QCOMPARE(panNow(), 50);

    ChaserAction back;
    back.m_action = ChaserPreviousStep;
    back.m_stepIndex = -1;
    back.m_masterIntensity = 1.0;
    back.m_stepIntensity = 1.0;
    back.m_fadeMode = Chaser::FromFunction;
    chaser->setAction(back);
    QCOMPARE(int(settle(5)[0]), 80);
    QVERIFY2(panNow() == 0, qPrintable(QString("Back to the new cue 1 put the deleted cue's pan back "
                                               "(%1), not the stage as the list found it").arg(panNow())));
}

void ShowTreePlay_Test::aHeldDeletedCuesFunctionDeletedLetsGo()
{
    /* A deleted cue held until GO plays a Collection no step names; if
       that Collection is then deleted from the show (Function Manager, a
       clear), the runner lets go of it -- it kept a dangling pointer, used
       on the next write, GO or master change. */
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    for (int i = 0; i < 3; ++i)
    {
        go(chaser());
        settle();
    }
    const quint32 coll = st->cue(cues[2])->collection;
    QVERIFY(m_doc->function(coll) != nullptr);
    QVERIFY(st->removeCue(cues[2]));
    QCOMPARE(int(settle(5)[0]), 120);           // held
    QVERIFY(m_doc->deleteFunction(coll));
    settle(5);
    chaser()->adjustAttribute(0.5, Function::Intensity);
    settle(2);
    chaser()->adjustAttribute(1.0, Function::Intensity);
    go(chaser());
    QCOMPARE(int(settle(5)[0]), 160);           // cue 4
    QCOMPARE(st->runningCue(listId), cues[3]);
}

void ShowTreePlay_Test::undoingTheDeleteOfTheHeldCueMakesItRunAgain()
{
    // Deleted while on stage, held, then the delete undone: the cue is the
    // running one again, and GO plays the cue after it.
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    auto chaser = [&]() { return qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser)); };
    for (int i = 0; i < 3; ++i)
    {
        go(chaser());
        settle();
    }
    QVERIFY(st->removeCue(cues[2]));
    QCOMPARE(int(settle(5)[0]), 120);
    QCOMPARE(st->runningCue(listId), ShowTree::invalidId());
    QVERIFY(st->undo());
    QCOMPARE(int(settle(5)[0]), 120);
    QCOMPARE(st->runningCue(listId), cues[2]);
    go(chaser());
    QCOMPARE(int(settle(5)[0]), 160);
    QCOMPARE(st->runningCue(listId), cues[3]);
}

void ShowTreePlay_Test::aLoadedCueStaysLoadedWhenACueIsAddedBeforeIt()
{
    /* LOAD keeps a step index on standby (ShowControl); a cue added before
       it moved the loaded cue down one, and GO played the cue that slid
       into its place. */
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    QList<quint32> cues;
    const quint32 listId = levelsList({ 40, 80, 120, 160, 200 }, &cues);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    QCOMPARE(sc->mainCueList(), chaser->id());
    QVERIFY(sc->execute({ ShowControl::Load, chaser->stepCue(4), QString() }));
    QCOMPARE(sc->loadedStep(chaser->id()), 4);
    QVERIFY(st->addCue(listId, -1, "Top") != ShowTree::invalidId());
    QCOMPARE(sc->loadedStep(chaser->id()), 5);
    QVERIFY(sc->execute({ ShowControl::Go, QString(), QString() }));
    QCOMPARE(int(settle(5)[0]), 200);           // cue 5, as loaded
    QCOMPARE(st->runningCue(listId), cues[4]);
}

void ShowTreePlay_Test::aMainListPickedElsewhereSurvivesAnUnrelatedUndo()
{
    /* The main cue list picked outside the tree (a chaser editor's "Main
       cue list", an import) moves the production's main list with no undo
       step ("the operator's choice ... not an undo step",
       slotMainCueListChanged()). Every undo snapshot carries MainList, so
       undoing any earlier tree edit restores the old main list, and the
       bake's syncCurrentProduction() points GO back at it. */
    FixtureGroup *a = group("A", { m_fixtures[0] });
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    quint32 pa = 0;
    const quint32 first = oneListProduction("Dance", a->id(), 1, full, &pa);
    const quint32 second = st->addCueList(pa, "Encore");
    st->addCue(second, -1, "One");
    QVERIFY(st->setCurrentProduction(pa));
    QCOMPARE(sc->mainCueList(), st->cueList(first)->chaser);
    st->addCue(first, 0, "Two");                // an ordinary tree edit: one undo step
    sc->setMainCueList(st->cueList(second)->chaser);
    QCOMPARE(st->mainList(pa), second);
    QVERIFY(st->undo());                        // the edit goes...
    QVERIFY2(sc->mainCueList() == st->cueList(second)->chaser,
             "undoing an unrelated tree edit took the main cue list back: GO now plays the old list");
    QCOMPARE(st->mainList(pa), second);
    QVERIFY(st->redo());                        // ...and comes back: still the pick
    QCOMPARE(sc->mainCueList(), st->cueList(second)->chaser);
    // A main list set in the tree is an undo step as any edit.
    QVERIFY(st->setMainList(first));
    QCOMPARE(sc->mainCueList(), st->cueList(first)->chaser);
    QVERIFY(st->undo());
    QCOMPARE(sc->mainCueList(), st->cueList(second)->chaser);
}

QTEST_MAIN(ShowTreePlay_Test)
