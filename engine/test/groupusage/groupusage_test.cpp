/*
  Q Light Controller Plus - Test Unit
  groupusage_test.cpp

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

#include <QSignalSpy>
#include <QtTest>

#include "../common/stdprelude.h"
#include "groupusage_test.h"
#include "fixturegroupusage.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "focuscalls.h"
#include "controlmap.h"
#include "monitorproperties.h"
#include "fixturegroup.h"
#include "rgbmatrix.h"
#include "scene.h"
#include "doc.h"

namespace
{
FixtureGroup *makeGroup(Doc *doc, const QString &name)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    g->setSize(QSize(1, 1));
    doc->addFixtureGroup(g);
    return g;
}

Scene *makeScene(Doc *doc, const QString &name, const QList<quint32> &groups, bool visible = true)
{
    Scene *s = new Scene(doc);
    s->setName(name);
    for (quint32 g : groups)
        s->addFixtureGroup(g);
    doc->addFunction(s);
    s->setVisible(visible);
    return s;
}

QStringList names(const QList<FixtureGroupUsage::Use> &uses, FixtureGroupUsage::Kind kind)
{
    QStringList out;
    for (const FixtureGroupUsage::Use &u : uses)
        if (u.kind == kind)
            out << u.name;
    return out;
}
}

void GroupUsage_Test::init()
{
    m_doc = new Doc(this);
}

void GroupUsage_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void GroupUsage_Test::anUnusedGroupIsZero()
{
    FixtureGroup *g = makeGroup(m_doc, "Washes");
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(g->id()), 0);
    QVERIFY(use->uses(g->id()).isEmpty());
    // A group that is not there has nothing either.
    QCOMPARE(use->count(4242), 0);
}

void GroupUsage_Test::scenesCountOncePerScene()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    FixtureGroup *b = makeGroup(m_doc, "B");
    makeScene(m_doc, "Wash", { a->id(), b->id() });
    // Scoped to A as well as holding it: still one scene.
    Scene *look = makeScene(m_doc, "Look", { a->id() });
    look->setLookScope(Scene::ScopeGroup, a->id());
    // Only scoped.
    Scene *scoped = makeScene(m_doc, "Scoped", {});
    scoped->setLookScope(Scene::ScopeGroup, b->id());
    // The Show Tree's own layer scene is hidden: not a use.
    makeScene(m_doc, "Layer scene", { a->id() }, false);

    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(a->id()), 2);
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::SceneUse), QStringList({ "Look", "Wash" }));
    QCOMPARE(use->count(b->id()), 2);
}

void GroupUsage_Test::anEffectCounts()
{
    FixtureGroup *a = makeGroup(m_doc, "Pixels");
    RGBMatrix *m = new RGBMatrix(m_doc);
    m->setName("Plasma");
    m_doc->addFunction(m);
    m->setFixtureGroup(a->id());
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(a->id()), 1);
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::EffectUse), QStringList({ "Plasma" }));
}

void GroupUsage_Test::showTreeLayersSetsAndLooksCount()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    FixtureGroup *b = makeGroup(m_doc, "B");
    FixtureGroup *c = makeGroup(m_doc, "C");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Main");
    const quint32 set = st->addGroupSet("Towers", { b->id(), c->id() });
    const quint32 cue = st->addCue(list, -1, "Opener");
    ShowTree::Target t;
    t.groups = { a->id(), b->id() };
    QVERIFY(st->addLayer(cue, t, "Front") != ShowTree::invalidId());
    // A layer on A and on the set holding B: one use of B for the cue even
    // though it is there twice (its layer, and the set's).
    ShowTree::Target viaSet;
    viaSet.groups = { a->id() };
    viaSet.sets = { set };
    QVERIFY(st->addLayer(cue, viaSet, "Back") != ShowTree::invalidId());
    const quint32 look = st->addLook(prod, "Hit");
    ShowTree::Target lt;
    lt.groups = { c->id() };
    QVERIFY(st->addLayer(look, lt, "Hit layer") != ShowTree::invalidId());

    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    // A: the cue (two layers on it, one use). B: the cue, and the set.
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::CueUse).size(), 1);
    QVERIFY(names(use->uses(a->id()), FixtureGroupUsage::CueUse).first().contains("Opener"));
    QVERIFY(names(use->uses(a->id()), FixtureGroupUsage::CueUse).first().contains("Front, Back")
            || names(use->uses(a->id()), FixtureGroupUsage::CueUse).first().contains("Back, Front"));
    QCOMPARE(use->count(a->id()), 1);
    QCOMPARE(names(use->uses(b->id()), FixtureGroupUsage::CueUse).size(), 1);
    QCOMPARE(names(use->uses(b->id()), FixtureGroupUsage::SetUse), QStringList({ "Towers" }));
    QCOMPARE(use->count(b->id()), 2);
    // C: the set, the look, and the cue through the set.
    QCOMPARE(names(use->uses(c->id()), FixtureGroupUsage::SetUse), QStringList({ "Towers" }));
    QCOMPARE(names(use->uses(c->id()), FixtureGroupUsage::LookUse).size(), 1);
    QCOMPARE(names(use->uses(c->id()), FixtureGroupUsage::CueUse).size(), 1);
    QCOMPARE(use->count(c->id()), 3);
    Q_UNUSED(look);
}

void GroupUsage_Test::mastersSurfacesAndFocusCallsCount()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(a->id()), 0);

    a->setMaster(true);
    QCOMPARE(use->count(a->id()), 1);
    QCOMPARE(use->uses(a->id()).first().kind, FixtureGroupUsage::MasterUse);

    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm != nullptr);
    cm->setBinding(ControlMap::Binding(5, 3, ControlMap::job(ControlMap::GroupLevelTarget, a->id())));
    cm->setBinding(ControlMap::Binding(5, 4, ControlMap::job(ControlMap::FlashGroupTarget, a->id())));
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::SurfaceUse).size(), 2);
    QCOMPARE(use->count(a->id()), 3);

    FocusCall call;
    call.name = "DH Tspots";
    call.groups = { a->id(), a->id() };
    m_doc->programmer()->focusCalls()->setCalls({ call });
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::FocusUse), QStringList({ "DH Tspots" }));
    QCOMPARE(use->count(a->id()), 4);
}

void GroupUsage_Test::subGroupsAndStageGroupsCount()
{
    FixtureGroup *inner = makeGroup(m_doc, "Inner");
    FixtureGroup *outer = makeGroup(m_doc, "Outer");
    outer->setHeadSubGroup(QLCPoint(0, 0), FixtureGroup::subGroupTagFor(inner->id()));
    outer->setHeadSubGroup(QLCPoint(1, 0), FixtureGroup::subGroupTagFor(inner->id()));
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    // Two heads, one group: one use.
    QCOMPARE(names(use->uses(inner->id()), FixtureGroupUsage::ParentUse), QStringList({ "Outer" }));
    QCOMPARE(use->count(outer->id()), 0);

    MonitorProperties *mp = m_doc->monitorProperties();
    mp->createGroup(7, "Left stack", 1);
    mp->setGroupBinding(7, outer->id(), 0.5f, 0.5f);
    m_doc->setModified();           // as the stage's own edit does
    QCOMPARE(names(use->uses(outer->id()), FixtureGroupUsage::StageUse), QStringList({ "Left stack" }));
}

void GroupUsage_Test::aSourceAddsItsUses()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(a->id()), 0);
    QObject *owner = new QObject;
    const quint32 gid = a->id();
    use->addSource(owner, [gid](QList<QPair<quint32, FixtureGroupUsage::Use>> &out) {
        FixtureGroupUsage::Use u;
        u.kind = FixtureGroupUsage::VirtualConsoleUse;
        u.name = "GM slider";
        out.append({ gid, u });
        out.append({ 9999, u });        // a group that is gone: ignored
    });
    QCOMPARE(use->count(a->id()), 1);
    QCOMPARE(use->count(9999), 0);
    delete owner;
    use->invalidate();
    QCOMPARE(use->count(a->id()), 0);
}

void GroupUsage_Test::theIndexIsCachedAndFollowsEdits()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    Scene *s1 = makeScene(m_doc, "One", { a->id() });
    Scene *s2 = makeScene(m_doc, "Two", { a->id() });
    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->count(a->id()), 2);
    const int built = use->builds();
    // Reading again does not walk the show again.
    for (int i = 0; i < 20; ++i)
        QCOMPARE(use->count(a->id()), 2);
    QCOMPARE(use->builds(), built);

    QSignalSpy spy(use, &FixtureGroupUsage::changed);
    QVERIFY(m_doc->deleteFunction(s1->id()));
    QVERIFY(spy.count() >= 1);
    // Many edits before a read say so once.
    spy.clear();
    s2->setName("Two!");
    m_doc->setModified();
    QCOMPARE(spy.count(), 0);       // already stale, nobody read it yet
    QCOMPARE(use->count(a->id()), 1);
    QCOMPARE(names(use->uses(a->id()), FixtureGroupUsage::SceneUse), QStringList({ "Two!" }));
    QCOMPARE(use->builds(), built + 1);

    // And the next edit after a read tells again.
    m_doc->setModified();
    QCOMPARE(spy.count(), 1);
    QVERIFY(m_doc->deleteFunction(s2->id()));
    QCOMPARE(use->count(a->id()), 0);
}

void GroupUsage_Test::usesAreOrderedByKind()
{
    FixtureGroup *a = makeGroup(m_doc, "A");
    a->setMaster(true);
    makeScene(m_doc, "Zed", { a->id() });
    makeScene(m_doc, "Alpha", { a->id() });
    const QList<FixtureGroupUsage::Use> uses = m_doc->programmer()->groupUsage()->uses(a->id());
    QCOMPARE(uses.size(), 3);
    QCOMPARE(uses.at(0).name, QString("Alpha"));
    QCOMPARE(uses.at(1).name, QString("Zed"));
    QCOMPARE(uses.at(2).kind, FixtureGroupUsage::MasterUse);
}

void GroupUsage_Test::cuesAreCountedThroughTheGroupsThatFollow()
{
    FixtureGroup *sl = makeGroup(m_doc, "SL");
    FixtureGroup *sides = makeGroup(m_doc, "Sides");
    FixtureGroup *all = makeGroup(m_doc, "All");
    FixtureGroup *apart = makeGroup(m_doc, "Apart");
    sides->setFollows({ sl->id() });
    all->setFollows({ sides->id() });
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    auto cueOn = [st, list](const QString &name, const QList<quint32> &groups) {
        const quint32 cue = st->addCue(list, -1, name);
        for (quint32 g : groups)
        {
            ShowTree::Target t;
            t.groups = { g };
            st->addLayer(cue, t, "On it");
        }
    };
    cueOn("One", { sl->id() });
    cueOn("Two", { sides->id(), sl->id() });    // reached twice, one cue
    cueOn("Three", { all->id() });
    cueOn("Four", { apart->id() });

    FixtureGroupUsage *use = m_doc->programmer()->groupUsage();
    QCOMPARE(use->cues({ sl->id() }).size(), 3);
    QCOMPARE(use->cues({ sides->id() }).size(), 2);
    QCOMPARE(use->cues({ all->id() }).size(), 1);
    QCOMPARE(use->cues({ all->id(), apart->id() }).size(), 2);
    QVERIFY(use->cues({ all->id() }).first().name.contains("Three"));
}

QTEST_GUILESS_MAIN(GroupUsage_Test)
