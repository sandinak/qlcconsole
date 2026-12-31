/*
  Q Light Controller Plus
  throwlayer_test.cpp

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

#include <QComboBox>
#include <QImage>
#include <QScopeGuard>
#include <memory>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "structurestudioview.h"
#undef protected
#undef private

#include "throwlayer_test.h"
#include "../../../engine/test/common/stagerig.h"
#include "../../../engine/test/common/steppedshow.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "fixturegroup.h"
#include "showtreecontroller.h"
#include "showtreeview.h"
#include "stagetarget.h"
#include "effectrows.h"
#include "flightpath.h"
#include "collection.h"
#include "flight.h"

using namespace StageRig;
using namespace ShowTree;

namespace
{
QString rowFor(const QStringList &rows, const QString &label)
{
    for (const QString &r : rows)
        if (r.startsWith(label + " |"))
            return r;
    return QString();
}

StageTarget *target(Doc *doc, const QString &name, const QVector3D &at,
                    StageTarget::Kind kind = StageTarget::Kind::None)
{
    StageTarget *t = doc->monitorProperties()->addStageTarget();
    t->setName(name);
    t->setKind(kind);
    t->setPosition(at);
    return t;
}

/* A cue with a layer of three pars and two spots, and a Throw on it. */
struct Tossed
{
    Doc *doc;
    ShowTreeController *st;
    Truss *pipe;
    QList<Fixture *> pars, spots;
    FixtureGroup *group;
    StageTarget *witch, *mark;
    QLCPalette *fx;
    quint32 list, cue, layer;
    QString key;
    std::unique_ptr<ShowTreeView> view;

    explicit Tossed(Doc *d)
        : doc(d)
        , st(d->showTree())
        , pipe(pipeAt(d, 1))
        , group(new FixtureGroup(d))
        , witch(target(d, "Witch", QVector3D(-3, 0, 0), StageTarget::Kind::Person))
        , mark(target(d, "Curtain", QVector3D(3, 0, 1)))
    {
        for (int k = 0; k < 3; ++k)
            pars << par(doc, pipe, -3.0f + 3.0f * float(k), quint32(40 + 10 * k));
        for (int k = 0; k < 2; ++k)
            spots << spot(doc, pipe, k == 0 ? -1.5f : 1.5f, quint32(100 + 10 * k));
        group->setName("Rig");
        for (const Fixture *f : pars + spots)
            group->assignFixture(f->id());
        doc->addFixtureGroup(group);
        fx = new QLCPalette(QLCPalette::Effect, doc);
        fx->setName("Spell");
        fx->setScriptPath(kScripts + "throw.js");
        doc->addPalette(fx);
        list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
        cue = st->addCue(list, -1, "Toss");
        Target t;
        t.groups << group->id();
        layer = st->addLayer(cue, t);
        view.reset(new ShowTreeView(nullptr, doc));
        view->dropPalettes(cue, layer, { fx->id() });
        key = st->keyForPalette(fx->id());
    }
    /* The layer page's lines, as they are now. */
    QStringList page()
    {
        view->selectNode(cue);
        view->selectNode(layer, cue);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return view->attributeRows();
    }
    QString row(const QString &label) { return rowFor(page(), label); }
};

void shoot(QWidget *w, const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        w->grab().save(dir + "/" + name + ".png");
}
}

void ThrowLayer_Test::init()
{
    m_doc = new Doc(this, 2);
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(kScripts));
}

void ThrowLayer_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void ThrowLayer_Test::itSaysWhoFollowsItAndWhoAnswersIt()
{
    Tossed t(m_doc);
    QCOMPARE(t.row("Runs on"), QString("Runs on | Rig · 2 moving lights follow it, 3 fixed lights answer it | "));
    // It says what each does there, so it has no "Moves" line and no second Colours one.
    const QStringList rows = t.page();
    QVERIFY(rowFor(rows, "Moves").isEmpty());
    QVERIFY(rowFor(rows, "Starts from").isEmpty());

    const auto runsOn = [&t](const QList<Fixture *> &fixtures) {
        Target on;
        for (const Fixture *f : fixtures)
            on.fixtures << f->id();
        return EffectRows::runsOnText(t.doc, t.key, { on }, QStringList("light"));
    };
    // One beam alone is no ball, and it says so; beside a par it is plain.
    QVERIFY2(runsOn({ t.spots.at(0) }).contains("one beam alone shows no ball"), qPrintable(runsOn({ t.spots.at(0) })));
    QVERIFY(runsOn({ t.spots.at(0), t.pars.at(0) }).endsWith("1 moving light follows it, 1 fixed light answers it"));
    // Many names would hide it: a layer of three things says only who does what.
    QList<Target> three;
    for (const Fixture *f : { t.spots.at(0), t.pars.at(0), t.pars.at(1) })
    {
        Target one;
        one.fixtures << f->id();
        three << one;
    }
    QCOMPARE(EffectRows::runsOnText(m_doc, t.key, three, QStringList("light")),
             QString("1 moving light follows it, 2 fixed lights answer it"));
    // It goes by the plot, and lasers take no part.
    Fixture *loose = add(m_doc, "Loose Par", { kDim, kRed, kGreen, kBlue }, 200);
    QVERIFY2(runsOn({ t.pars.at(0), loose }).contains("Loose Par is not on the plot, so it takes no part"),
             qPrintable(runsOn({ t.pars.at(0), loose })));
    Fixture *laser = add(m_doc, "Laser", { kDim }, 220, 1, 200, QLCFixtureDef::Laser);
    m_doc->monitorProperties()->setFixturePosition(laser->id(), 0, 0, QVector3D(1, 1, 3));
    QVERIFY2(runsOn({ laser }).contains("no light here to play it"), qPrintable(runsOn({ laser })));
    QVERIFY(runsOn({ t.pars.at(0), laser }).contains("1 is no light, so it takes no part"));
}

void ThrowLayer_Test::fromAndToArePickedOnThePage()
{
    Tossed t(m_doc);
    QCOMPARE(t.row("From"), QString("From | Above the target | "));
    QVERIFY2(t.row("To").startsWith("To | Centre stage |"), qPrintable(t.row("To")));

    QComboBox *from = t.view->findChild<QComboBox *>("stEffectThrownFrom:" + t.key);
    QVERIFY(from != nullptr);
    QCOMPARE(from->itemText(0), QString("Above the target"));
    QCOMPARE(from->currentIndex(), 0);
    QComboBox *to = t.view->findChild<QComboBox *>("stEffectStartsFrom:" + t.key);
    QVERIFY(to != nullptr);
    QCOMPARE(to->itemText(0), QString("Centre stage"));

    // Picked by hand, as a person does.
    from->setCurrentIndex(from->findText("Witch"));
    emit from->activated(from->currentIndex());
    QTRY_VERIFY(t.row("From").startsWith("From | Witch |"));
    const QLCPalette *now = EffectRows::playing(m_doc, t.cue, t.layer, Target(), t.key);
    QVERIFY(now != nullptr);
    QCOMPARE(Flight::thrower(m_doc, now), t.witch);
    QVERIFY(EffectRows::setStartsFrom(m_doc, t.cue, t.layer, Target(), t.mark->id()));
    QVERIFY(t.row("To").startsWith("To | Curtain |"));
    QVERIFY(!EffectRows::setThrownFrom(m_doc, t.cue, t.layer, Target(), t.key, t.witch->id()));   // the same again
    t.view->resize(1500, 950);
    shoot(t.view.get(), "throw-layer");

    // The same target at both ends, or one that is off stage: it drops, and says so.
    QVERIFY(EffectRows::setThrownFrom(m_doc, t.cue, t.layer, Target(), t.key, t.mark->id()));
    QVERIFY2(t.row("From").contains("drops from above"), qPrintable(t.row("From")));

    // Undo takes them back, one at a time.
    QVERIFY(t.st->undoShared());
    QVERIFY2(t.row("From").startsWith("From | Witch |"), qPrintable(t.row("From")));
    QVERIFY(t.st->undoShared());
    QVERIFY(t.row("To").startsWith("To | Centre stage |"));
    QVERIFY(t.st->undoShared());
    QCOMPARE(t.row("From"), QString("From | Above the target | "));
}

void ThrowLayer_Test::aLaterCueThrowsItFromSomewhereElse()
{
    Tossed t(m_doc);
    StageTarget *cat = target(m_doc, "Cat", QVector3D(0, 2, 0), StageTarget::Kind::Person);
    QVERIFY(EffectRows::setThrownFrom(m_doc, t.cue, t.layer, Target(), t.key, t.witch->id()));
    const quint32 later = t.st->addCue(t.list, 0, "Again");
    Target rig;
    rig.groups << t.group->id();
    const auto from = [&](quint32 cue) {
        const bool own = cue == t.cue;
        return Flight::thrower(m_doc, EffectRows::playing(m_doc, cue, own ? t.layer : invalidId(), own ? Target() : rig, t.key));
    };
    QCOMPARE(from(later), t.witch);         // tracked
    QVERIFY(EffectRows::setThrownFrom(m_doc, later, invalidId(), rig, t.key, cat->id()));
    QCOMPARE(from(later), cat);
    QVERIFY2(from(t.cue) == t.witch, "a later cue's change reached back to an earlier one");
    QVERIFY(t.row("From").startsWith("From | Witch |"));
}

void ThrowLayer_Test::itsColoursAreTheLightAndTheLanding()
{
    Tossed t(m_doc);
    QVERIFY2(t.row("Colours").contains("none: a fire's own"), qPrintable(t.row("Colours")));
    const auto colour = [this](const QString &name, const QColor &c) {
        QLCPalette *p = look(m_doc, QLCPalette::Color, QLCPalette::colorToString(c, QColor(Qt::black)));
        p->setName(name);
        return p;
    };
    const QLCPalette *green = colour("Spell Green", QColor(0, 255, 60)), *white = colour("Hot White", kWhite);
    QVERIFY(t.view->dropPalettes(t.cue, t.layer, { green->id(), white->id() }));
    QVERIFY2(t.row("Colours").contains("Spell Green · Hot White"), qPrintable(t.row("Colours")));
    QVERIFY(t.row("Colours").contains("the layer's Colour"));

    // Two swatches by those names; picking the second changes the landing alone.
    bool light = false, landing = false;
    for (const QWidget *w : t.view->findChildren<QWidget *>())
    {
        light = light || w->toolTip().contains("The Light") || w->accessibleName().contains("The Light");
        landing = landing || w->toolTip().contains("The Landing") || w->accessibleName().contains("The Landing");
    }
    QVERIFY(light && landing);
}

void ThrowLayer_Test::itSaysHowFastTheLightsCanFollow()
{
    Tossed t(m_doc);
    QVERIFY(EffectRows::setThrownFrom(m_doc, t.cue, t.layer, Target(), t.key, t.witch->id()));
    QVERIFY(EffectRows::setStartsFrom(m_doc, t.cue, t.layer, Target(), t.mark->id()));
    QVERIFY(EffectRows::setParam(m_doc, t.cue, t.layer, Target(), t.key, "flightTime", 6.0));
    QVERIFY2(t.row("Keeps up").startsWith("Keeps up | Every moving light here, from "), qPrintable(t.row("Keeps up")));
    // Right under Flight Time.
    const QStringList rows = t.page();
    const int at = int(rows.indexOf(rowFor(rows, "Keeps up")));
    QVERIFY2(at > 0 && rows.at(at - 1).startsWith("Flight Time"), qPrintable(rows.join("\n")));
    QVERIFY(EffectRows::setParam(m_doc, t.cue, t.layer, Target(), t.key, "flightTime", 0.2));
    QVERIFY2(t.row("Keeps up").startsWith("Keeps up | Too fast for Spot 1"), qPrintable(t.row("Keeps up")));
    // One that can't point there is named, and the others still say how fast.
    QVERIFY(EffectRows::setParam(m_doc, t.cue, t.layer, Target(), t.key, "flightTime", 6.0));
    Truss *stand = m_doc->monitorProperties()->addTruss();
    stand->setType(Truss::Horizontal);
    stand->setOrigin(QVector3D(-1.0f, 0.0f, 12.0f));
    stand->setDirection(QPointF(1.0, 0.0));
    stand->setLength(2.0f);
    FixtureRigProps rp;
    rp.trussId = stand->id();
    rp.trussOffset = 1.0f;
    rp.mountingType = Truss::FloorMounted;      // standing on it: straight down is out of its reach
    m_doc->monitorProperties()->setFixtureRigProps(t.spots.at(0)->id(), rp);
    QVERIFY2(t.row("Keeps up").startsWith("Keeps up | Spot 110 does, from ")
             && t.row("Keeps up").contains("Spot 100 can't: part of the way is out of its reach"),
             qPrintable(t.row("Keeps up")));
    // Moving lights left alone: nothing to keep up.
    QVERIFY(EffectRows::setParam(m_doc, t.cue, t.layer, Target(), t.key, "movers", 1.0));
    QVERIFY(t.row("Keeps up").isEmpty());
}

void ThrowLayer_Test::onStaysItGoesWithItsLayer()
{
    Tossed t(m_doc);
    QVERIFY2(t.row("Runs").startsWith("Runs | Once"), qPrintable(t.row("Runs")));
    QVERIFY(EffectRows::setParam(m_doc, t.cue, t.layer, Target(), t.key, Flight::landsKey(), Flight::Stays));
    QVERIFY2(t.row("Runs").startsWith("Runs | Once, then stays until its layer goes"), qPrintable(t.row("Runs")));
}

/* A dashed line from who throws it to where it lands, on the plot and in the
   rig view: in Design, with that cue open, and moving with its targets. */
void ThrowLayer_Test::theWayItGoesIsDrawnInDesign()
{
    Tossed t(m_doc);
    QVERIFY(EffectRows::setThrownFrom(m_doc, t.cue, t.layer, Target(), t.key, t.witch->id()));
    QVERIFY(EffectRows::setStartsFrom(m_doc, t.cue, t.layer, Target(), t.mark->id()));
    const Collection *c = qobject_cast<const Collection *>(m_doc->function(t.st->cue(t.cue)->collection));
    QVERIFY(c != nullptr);
    const QList<quint32> open = FlightPath::throwing(m_doc, c->functions());
    QCOMPARE(open.size(), 1);

    QList<FlightPath::Way> ways = FlightPath::ways(m_doc, open);
    QCOMPARE(ways.size(), 1);
    const QVector<QVector3D> line = ways.first().points;
    QVERIFY((line.last() - QVector3D(3, 0, 1)).length() < 0.01f);
    QVERIFY(qAbs(line.first().x() + 3.0f) < 0.01f && line.first().z() > 0.5f);      // from their chest
    QVERIFY(line.at(line.size() / 2).z() > qMax(line.first().z(), line.last().z()));  // the Arc
    // Drag where it lands: the way goes with it.
    t.mark->setPosition(QVector3D(1, -2, 1));
    QVERIFY((FlightPath::ways(m_doc, open).first().points.last() - QVector3D(1, -2, 1)).length() < 0.01f);
    t.mark->setPosition(QVector3D(3, 0, 1));

    // On the plot: the cue open in the Show Tree has its way drawn, another has not.
    QWidget parent;
    Monitor mon(&parent, m_doc);
    parent.resize(1200, 800);
    mon.resize(1200, 800);
    parent.show();
    const quint32 plain = t.st->addCue(t.list, -1, "Plain");
    t.st->markEdited(t.cue);
    QTRY_COMPARE(mon.m_graphicsView->m_throwing, open);
    QCoreApplication::processEvents();
    shoot(&mon, "throw-plot");
    const auto picture = [](QWidget *w) { return w->grab().toImage(); };
    const QImage with = picture(mon.m_graphicsView);
    m_doc->setMode(Doc::Operate);
    QVERIFY(FlightPath::ways(m_doc, open).isEmpty());
    m_doc->setMode(Doc::Design);
    t.st->markEdited(plain);
    QTRY_VERIFY(mon.m_graphicsView->m_throwing.isEmpty());
    QCoreApplication::processEvents();
    QVERIFY2(picture(mon.m_graphicsView) != with, "the plot looks the same with the way it goes and without");

    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    rig.resize(1000, 700);
    rig.setPlane(StructureStudioView::Angled);
    const QImage bare = picture(&rig);
    rig.setThrowing(open);
    QVERIFY2(picture(&rig) != bare, "the rig view looks the same with the way it goes and without");
    shoot(&rig, "throw-rig");
}

/* Half way over: the beams cross on it, the pars under it are up. */
void ThrowLayer_Test::theHelpPagesPicture()
{
    if (qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        QSKIP("a picture for the help page: QLC_SHOT_DIR says where");
    Truss *back = pipeAt(m_doc, -3.5f), *front = pipeAt(m_doc, 1.0f);
    QList<Fixture *> lights;
    for (int k = 0; k < 6; ++k)
        lights << spot(m_doc, back, -3.5f + 1.4f * float(k), quint32(100 + 10 * k));
    for (int k = 0; k < 8; ++k)
        lights << par(m_doc, front, -3.5f + float(k), quint32(10 * k));
    const StageTarget *witch = target(m_doc, "Witch", QVector3D(-3.5f, 1, 0), StageTarget::Kind::Person),
                      *mark = target(m_doc, "Mark", QVector3D(3.5f, 1, 0.5f));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc), *fx = effect(m_doc, "throw.js");
    aim->setStageTargetId(mark->id());
    m_doc->addPalette(aim);
    fx->setEffectParamValue(EffectRuns::runsKey(), 1);
    fx->setEffectTargetBinding(Flight::fromSlot(), witch->id());
    Scene *scene = layer(m_doc, lights, { aim, fx });

    const bool speed = StructureStudioView::moveSpeed();
    StructureStudioView::setMoveSpeed(false);       // the time here is stepped, not the view's own
    const auto asItWas = qScopeGuard([speed]() { StructureStudioView::setMoveSpeed(speed); });
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    rig.setLocked(true);
    rig.setLiveValues(true);
    rig.setAmbient(0.0);
    rig.setPlane(StructureStudioView::Angled);
    rig.setStandOnCentreStage(true);
    rig.resize(1100, 760);
    rig.reload();
    rig.show();

    m_doc->setMode(Doc::Operate);
    SteppedShow show(m_doc);
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(300 + 680);
    const QByteArray now = *m_doc->inputOutputMap()->universe(0)->postGMValues();
    for (Fixture *f : lights)
        f->setChannelValues(now);
    StructureStudioView::Camera cam = rig.camera();
    cam.zoomed = true;                  // a little closer than Fit
    cam.scale *= 1.2;
    cam.origin += QPointF(-20.0, 70.0);
    rig.setCamera(cam);
    rig.m_liveDirty = true;
    QTest::qWait(300);
    shoot(&rig, "effects-throw");
}

QTEST_MAIN(ThrowLayer_Test)
