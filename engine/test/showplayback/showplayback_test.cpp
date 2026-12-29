/*
  Q Light Controller Plus
  showplayback_test.cpp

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
#include <QFileInfo>
#include <QtTest>

#include "../common/stdprelude.h"
#define protected public
#include "universe.h"
#undef protected
#include "mastertimer.h"
#include "showplayback_test.h"
#include "inputoutputmap.h"
#include "showembedding.h"
#include "functionparent.h"
#include "qlcfixturedefcache.h"
#include "showcontrol.h"
#include "fixturegroup.h"
#include "chaserstep.h"
#include "resource_paths.h"
#include "qlcchannel.h"
#include "qlcfile.h"
#include "fixture.h"
#include "chaser.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "effectruns.h"
#include "doc.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "fadeshape.h"
#include "qlcpalette.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include <QTemporaryDir>

void ShowPlayback_Test::init()
{
    // The shipped effect scripts, from the source tree (the Doc's effect
    // host reads them as it is made).
    EffectScriptCache::setSystemDirectoriesOverride(
        QStringLiteral(SHOWPLAYBACK_SOURCE_DIR "/resources/effectscripts"),
        QStringLiteral(SHOWPLAYBACK_SOURCE_DIR "/resources/rgbscripts"));
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));
    m_show = std::make_unique<SteppedShow>(m_doc);
}

void ShowPlayback_Test::cleanup()
{
    stopAll();
    m_show.reset();
    delete m_doc;
    m_doc = nullptr;
}

bool ShowPlayback_Test::loadShow(const QString &path)
{
    stopAll();
    m_doc->clearContents();
    const QString folder = QFileInfo(path).absolutePath();
    m_doc->setWorkspacePath(folder);
    if (m_doc->showEmbedding()->readWorkspace(path))
        m_doc->showEmbedding()->apply(folder);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QXmlStreamReader r(&file);
    while (!r.atEnd())
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            return m_doc->loadXML(r, false);
    return false;
}

void ShowPlayback_Test::stopAll()
{
    if (m_doc == nullptr)
        return;
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
}

void ShowPlayback_Test::tick(int n)
{
    m_show->step(n);
}

/* Every universe's output, 512 a universe. */
QByteArray ShowPlayback_Test::frame()
{
    QByteArray out;
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    for (Universe *u : ua)
    {
        QByteArray v = *u->postGMValues();
        v.resize(512);
        out += v;
    }
    m_doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

void ShowPlayback_Test::go(Chaser *c)
{
    ShowControl *sc = m_doc->showControl();
    sc->setMainCueList(c->id());
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = c->id();
    sc->execute(r);
}

void ShowPlayback_Test::stop(Chaser *c)
{
    ShowControl::Request r;
    r.command = ShowControl::Stop;
    r.chaser = c->id();
    m_doc->showControl()->execute(r);
}

namespace
{

QList<int> groupAddresses(Doc *doc, const QString &groupName, bool intensityOnly)
{
    QList<int> out;
    for (FixtureGroup *g : doc->fixtureGroups())
    {
        if (g->name() != groupName)
            continue;
        for (quint32 fid : g->fixtureList())
        {
            Fixture *f = doc->fixture(fid);
            if (f == nullptr)
                continue;
            const int base = int(f->universe()) * 512 + int(f->address());
            if (intensityOnly)
            {
                const quint32 ch = f->masterIntensityChannel();
                if (ch != QLCChannel::invalid())
                    out << base + int(ch);
            }
            else
            {
                for (quint32 ch = 0; ch < f->channels(); ++ch)
                    out << base + int(ch);
            }
        }
    }
    return out;
}

QByteArray pick(const QByteArray &frame, const QList<int> &at)
{
    QByteArray out;
    for (int a : at)
        out += a < frame.size() ? frame.at(a) : char(0);
    return out;
}

} // namespace

void ShowPlayback_Test::hisShowPlaysAsItReads()
{
    const QString path = qEnvironmentVariable("QLC_PLAYBACK_SHOW",
        QStringLiteral(SHOWPLAYBACK_SOURCE_DIR "/engine/test/showplayback/data/show.qlcc"));
    if (!QFileInfo::exists(path))
        QSKIP("no show to play (QLC_PLAYBACK_SHOW)");
    QVERIFY(loadShow(path));

    Chaser *list = nullptr;
    for (Function *f : m_doc->functions())
    {
        Chaser *c = qobject_cast<Chaser *>(f);
        if (c && c->stepsCount() > 3 && c->stepAt(0)->cueNumber == QLatin1String("0.0.1"))
            list = c;
    }
    QVERIFY(list != nullptr);

    const QList<int> ust = groupAddresses(m_doc, "USTs", false);
    const QList<int> washes = groupAddresses(m_doc, "AT-W-ALL", false);
    QVERIFY(!ust.isEmpty());
    QVERIFY(!washes.isEmpty());
    qInfo() << "UST channels" << ust.size() << "wash dimmers" << washes;

    QList<QList<QByteArray>> runs;
    for (int run = 1; run <= 2; ++run)
    {
        go(list);                       // 0.0.1 Setup
        QSet<QByteArray> ustFrames;
        for (int t = 0; t < 100; ++t)
        {
            tick();
            if (t >= 10)
                ustFrames.insert(pick(frame(), ust));
        }
        qInfo() << "run" << run << "distinct UST frames in setup" << ustFrames.size();
        QCOMPARE(ustFrames.size(), 1);

        go(list);                       // 0.0.2
        tick(25);
        QList<QByteArray> frames;
        for (int cue = 3; cue <= 7; ++cue)
        {
            go(list);                   // 0.0.3 .. 0.0.7
            for (int t = 0; t < 60; ++t)
            {
                tick();
                frames << pick(frame(), washes);
            }
        }
        runs << frames;
        for (int ch = 0; ch < washes.size(); ++ch)
        {
            QStringList trace;
            QSet<int> seen;
            for (int i = 0; i < frames.size(); ++i)
            {
                if (i % 60 == 0)
                    trace << "|";
                trace << QString::number(uchar(frames.at(i).at(ch)));
                seen.insert(uchar(frames.at(i).at(ch)));
            }
            if (seen.size() > 2 && ch < 20)
                qInfo().noquote() << "run" << run << "wash ch" << ch << trace.join(' ');
        }
        stop(list);
        tick(25);
    }

    /* A GO on a cue that only tracks the breathe through: no step back to
       where it started (a restart drops a level of 70 back to 6). */
    const QList<QByteArray> &first = runs.first();
    for (int cue = 1; cue < 5; ++cue)
    {
        const int at = cue * 60;
        for (int ch = 0; ch < washes.size(); ++ch)
        {
            const int before = uchar(first.at(at - 1).at(ch));
            const int after = uchar(first.at(at + 1).at(ch));
            QVERIFY2(qAbs(after - before) <= 8,
                     qPrintable(QString("cue 0.0.%1, wash channel %2: %3 -> %4 at the GO")
                                .arg(cue + 3).arg(ch).arg(before).arg(after)));
        }
    }
    /* The second run breathes in 0.0.3 as the first did. */
    for (int ch = 0; ch < washes.size(); ++ch)
    {
        QSet<int> one, two;
        for (int i = 0; i < 60; ++i)
        {
            one.insert(uchar(runs.at(0).at(i).at(ch)));
            two.insert(uchar(runs.at(1).at(i).at(ch)));
        }
        if (one.size() >= 10)
            QVERIFY2(two.size() >= 10,
                     qPrintable(QString("wash channel %1 breathes in run 1 (%2 levels), not in run 2 (%3)")
                                .arg(ch).arg(one.size()).arg(two.size())));
    }
}

/****************************************************************************
 * A layer's effect over a child's own level (owner 2026-12-18)
 ****************************************************************************/

namespace
{
/* An effect palette from a one-line script: every cell @p intent. */
QLCPalette *scriptEffect(Doc *doc, QTemporaryDir &dir, const QString &name, const QString &intent)
{
    QFile js(dir.filePath(name + ".js"));
    if (!js.open(QIODevice::WriteOnly))
        return nullptr;
    js.write(QString("(function() { var e = {}; e.apiVersion = 1; e.name = '%1';"
                     " e.tick = function(fixtures) { var out = [];"
                     " for (var i = 0; i < fixtures.length; i++) out.push(%2);"
                     " return out; }; return e; })()").arg(name, intent).toUtf8());
    js.close();
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName(name);
    p->setScriptPath(js.fileName());
    doc->addPalette(p);
    return p;
}

quint32 levelLook(Doc *doc, int level, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, doc);
    p->setName(name);
    p->setValue(level);
    doc->addPalette(p);
    return p->id();
}

quint32 colourLook(Doc *doc, const QColor &c, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Color, doc);
    p->setName(name);
    p->setValue(QLCPalette::colorToString(c, QColor(Qt::black)));
    doc->addPalette(p);
    return p->id();
}

FixtureGroup *groupOf(Doc *doc, const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    return g;
}

ShowTree::Target groupTarget(quint32 groupId)
{
    ShowTree::Target t;
    t.groups << groupId;
    return t;
}

/* Two RGB bars with no dimmer at 100 and 103, and @a count one-channel
   dimmers at 0, 1, 2... */
void smallRig(Doc *doc, QList<quint32> &dims, QList<quint32> &bars, int count = 3)
{
    for (int i = 0; i < count; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QString("Dim %1").arg(i + 1));
        f->setAddress(quint32(i));
        f->setUniverse(0);
        f->setChannels(1);
        doc->addFixture(f);
        dims << f->id();
    }
    for (int i = 0; i < 2; ++i)
    {
        Fixture *bar = new Fixture(doc);
        bar->setName(QString("Bar %1").arg(i + 1));
        QLCFixtureDef *def = bar->genericRGBPanelDef(1, Fixture::RGB, false);
        QLCFixtureMode *mode = bar->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100);
        bar->setFixtureDefinition(def, mode);
        bar->setUniverse(0);
        bar->setAddress(quint32(100 + i * 3));
        doc->addFixture(bar);
        bars << bar->id();
    }
}
}

/* A dimmer effect on a layer scales each light from that light's own
   level: a child at 20% under a layer at Full breathes between 0 and 20%,
   not up to Full; an RGB bar's colour the same, from its child's Half. A
   light nothing gives a level still scales from full. The effect is x0.25
   so each answer is told apart (the old base gives the Full's 64, a light
   the effect misses keeps its own level). */
void ShowPlayback_Test::aLayersDimmerEffectScalesFromEachLightsOwnLevel()
{
    QList<quint32> dims, bars;
    smallRig(m_doc, dims, bars);
    QTemporaryDir dir;
    QLCPalette *quarter = scriptEffect(m_doc, dir, "Quarter", "{ dimmer: 0.25 }");
    QVERIFY(quarter != nullptr);
    FixtureGroup *all = groupOf(m_doc, "All", { dims[0], dims[1] });
    FixtureGroup *one = groupOf(m_doc, "One", { dims[1] });
    FixtureGroup *alone = groupOf(m_doc, "Alone", { dims[2] });
    FixtureGroup *row = groupOf(m_doc, "Bars", bars);
    FixtureGroup *first = groupOf(m_doc, "Bar 1", { bars[0] });
    const quint32 full = levelLook(m_doc, 255, "Full");
    const quint32 low = levelLook(m_doc, 52, "20%");
    const quint32 half = levelLook(m_doc, 128, "Half");
    const quint32 blue = colourLook(m_doc, Qt::blue, "Blue");

    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 parent = st->addLayer(c1, groupTarget(all->id()));
    QVERIFY(st->setLayerLook(c1, parent, st->lookForPalette(full)));
    QVERIFY(st->setLayerLook(c1, parent, st->lookForPalette(quarter->id())));
    const quint32 child = st->addChildLayer(c1, parent, groupTarget(one->id()));
    QVERIFY(child != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(c1, child, st->lookForPalette(low)));
    const quint32 bare = st->addLayer(c1, groupTarget(alone->id()));
    QVERIFY(st->setLayerLook(c1, bare, st->lookForPalette(quarter->id())));
    const quint32 bp = st->addLayer(c1, groupTarget(row->id()));
    QVERIFY(st->setLayerLook(c1, bp, st->lookForPalette(blue)));
    QVERIFY(st->setLayerLook(c1, bp, st->lookForPalette(full)));
    QVERIFY(st->setLayerLook(c1, bp, st->lookForPalette(quarter->id())));
    const quint32 bc = st->addChildLayer(c1, bp, groupTarget(first->id()));
    QVERIFY(bc != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(c1, bc, st->lookForPalette(half)));

    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(ch != nullptr);
    go(ch);
    tick(25);
    const QByteArray f = frame();
    auto at = [&f](int addr) { return int(uchar(f.at(addr))); };
    auto closeTo = [](int got, int want) { return qAbs(got - want) <= 2; };
    const QString got = QString("All's light %1 (want 64), the effect alone %2 (want 64), Bar 2 blue %3 (want 64), "
                                "the child's 20% light %4 (want 13), Bar 1 at Half blue %5 (want 32)")
                            .arg(at(0)).arg(at(2)).arg(at(105)).arg(at(1)).arg(at(102));
    QVERIFY2(closeTo(at(0), 64) && closeTo(at(2), 64) && closeTo(at(105), 64), qPrintable(got));
    QVERIFY2(closeTo(at(1), 13), qPrintable(got));
    QVERIFY2(closeTo(at(102), 32), qPrintable(got));
    stop(ch);
}

namespace
{
/* A cue whose layers' x0.25 dimmer effect runs over lights of other levels:
   All (dimmers 0-2) at Full, its child One (dimmer 1) at 20%, a lower layer
   Over (dimmer 2) at Half; the bars Blue at Full, Bar 1's child at Half. */
struct ChildLevels
{
    quint32 production = 0, list = 0, cue = 0, parent = 0;
    QString error;
};

ChildLevels childLevelsShow(Doc *doc, QTemporaryDir &dir)
{
    ChildLevels out;
    QList<quint32> dims, bars;
    smallRig(doc, dims, bars);
    QLCPalette *quarter = scriptEffect(doc, dir, "Quarter", "{ dimmer: 0.25 }");
    if (quarter == nullptr)
    {
        out.error = "no effect script";
        return out;
    }
    // A show opened again names its script: found as one in the user's
    // folder is.
    doc->effectScriptRunner()->cache()->addDirectory(QDir(dir.path()));
    FixtureGroup *all = groupOf(doc, "All", { dims[0], dims[1], dims[2] });
    FixtureGroup *one = groupOf(doc, "One", { dims[1] });
    FixtureGroup *over = groupOf(doc, "Over", { dims[2] });
    FixtureGroup *row = groupOf(doc, "Bars", bars);
    FixtureGroup *first = groupOf(doc, "Bar 1", { bars[0] });
    const quint32 full = levelLook(doc, 255, "Full");
    const quint32 low = levelLook(doc, 52, "20%");
    const quint32 half = levelLook(doc, 128, "Half");
    const quint32 blue = colourLook(doc, Qt::blue, "Blue");

    ShowTreeController *st = doc->showTree();
    out.production = st->addProduction("P");
    out.list = st->addCueList(out.production, "L");
    out.cue = st->addCue(out.list, -1, "One");
    auto look = [&](quint32 layer, quint32 palette) {
        if (layer == ShowTree::invalidId() || !st->setLayerLook(out.cue, layer, st->lookForPalette(palette)))
            out.error = "a layer or its look was refused";
    };
    out.parent = st->addLayer(out.cue, groupTarget(all->id()));
    look(out.parent, full);
    look(out.parent, quarter->id());
    look(st->addChildLayer(out.cue, out.parent, groupTarget(one->id())), low);
    look(st->addLayer(out.cue, groupTarget(over->id())), half);
    const quint32 bp = st->addLayer(out.cue, groupTarget(row->id()));
    look(bp, blue);
    look(bp, full);
    look(bp, quarter->id());
    look(st->addChildLayer(out.cue, bp, groupTarget(first->id())), half);
    return out;
}

/* All's light, the child's 20%, the lower layer's Half, Bar 1 at Half, Bar 2:
   each a quarter of its own level. */
bool childLevelsRight(const QByteArray &f, const char *when)
{
    const int addr[] = { 0, 1, 2, 102, 105 }, want[] = { 64, 13, 32, 32, 64 };
    bool ok = true;
    QStringList got;
    for (int i = 0; i < 5; ++i)
    {
        const int v = uchar(f.at(addr[i]));
        got << QString::number(v);
        ok = ok && qAbs(v - want[i]) <= 2;
    }
    if (!ok)
        qWarning().noquote() << when << "got" << got.join(' ') << "want 64 13 32 32 64";
    return ok;
}
}

QByteArray ShowPlayback_Test::played(quint32 function)
{
    Function *f = m_doc->function(function);
    if (f == nullptr)
        return QByteArray(1024, char(1));
    if (Chaser *ch = qobject_cast<Chaser *>(f))
        go(ch);
    else
        f->start(m_doc->masterTimer(), FunctionParent::master());
    tick(25);
    const QByteArray out = frame();
    stopAll();
    return out;
}

bool ShowPlayback_Test::reopen(const QString &path)
{
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    QXmlStreamWriter w(&out);
    w.writeStartDocument();
    w.writeStartElement("Workspace");
    const bool saved = m_doc->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
    out.close();
    return saved && loadShow(path);
}

/* The same in a show saved and opened again, with no edit since: where the
   effect takes each light's level is never in the file, so it is worked out
   as the show opens (a child at 20% breathed up to full until the first
   edit). A lower layer over some of the lights counts as a child does. */
void ShowPlayback_Test::aLayersDimmerEffectScalesFromEachLightsOwnLevelInAReopenedShow()
{
    QTemporaryDir dir;
    const ChildLevels show = childLevelsShow(m_doc, dir);
    QVERIFY2(show.error.isEmpty(), qPrintable(show.error));
    QVERIFY(childLevelsRight(played(m_doc->showTree()->cueList(show.list)->chaser), "as made"));
    QVERIFY(reopen(dir.filePath("reopened.qlcc")));
    QVERIFY(childLevelsRight(played(m_doc->showTree()->cueList(show.list)->chaser), "reopened"));
}

/* ...and in what is taken out of the Show Tree, at once and in the show
   opened again: a cue list detached to a plain chaser (its scenes handed
   over, or copied where another list plays them too), a layer detached to a
   plain scene, and a cue cloned in the Function Manager. */
void ShowPlayback_Test::aLayersDimmerEffectScalesFromEachLightsOwnLevelOutOfTheTree_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("list") << "list";
    QTest::newRow("list, scenes shared") << "shared";
    QTest::newRow("layer") << "layer";
    QTest::newRow("clone") << "clone";
}

void ShowPlayback_Test::aLayersDimmerEffectScalesFromEachLightsOwnLevelOutOfTheTree()
{
    QFETCH(QString, how);
    QTemporaryDir dir;
    const ChildLevels show = childLevelsShow(m_doc, dir);
    QVERIFY2(show.error.isEmpty(), qPrintable(show.error));
    ShowTreeController *st = m_doc->showTree();
    quint32 plays = st->cueList(show.list)->chaser;
    if (how == "shared")
        QVERIFY(st->duplicateCueList(show.list) != ShowTree::invalidId());
    if (how == "list" || how == "shared")
        QCOMPARE(st->detachList(show.list), plays);
    else if (how == "layer")
        QVERIFY(st->detachLayer(show.cue, show.parent) != Function::invalidId());
    else
    {
        Function *copy = st->plainCopy(st->cueList(show.list)->cue(show.cue)->collection);
        QVERIFY(copy != nullptr);
        plays = copy->id();
    }
    const bool now = childLevelsRight(played(plays), "at once");
    QVERIFY(reopen(dir.filePath("reopened.qlcc")));
    const bool later = childLevelsRight(played(plays), "reopened");
    QVERIFY(now);
    QVERIFY(later);
}

/* ...and a child with only a Colour keeps its parent's Dimmer: a colour
   effect on a layer at Half lights an RGB bar whose child sets only its
   colour at half too, not full. */
void ShowPlayback_Test::aChildsColourAloneKeepsItsParentsDimmerUnderAnEffect()
{
    QList<quint32> dims, bars;
    smallRig(m_doc, dims, bars);
    QTemporaryDir dir;
    QLCPalette *red = scriptEffect(m_doc, dir, "Red", "{ r: 255, g: 0, b: 0 }");
    QVERIFY(red != nullptr);
    FixtureGroup *row = groupOf(m_doc, "Bars", bars);
    FixtureGroup *first = groupOf(m_doc, "Bar 1", { bars[0] });
    const quint32 blue = colourLook(m_doc, Qt::blue, "Blue");
    const quint32 green = colourLook(m_doc, Qt::green, "Green");
    const quint32 half = levelLook(m_doc, 128, "Half");

    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(listId, -1, "One");
    const quint32 parent = st->addLayer(c1, groupTarget(row->id()));
    QVERIFY(st->setLayerLook(c1, parent, st->lookForPalette(blue)));
    QVERIFY(st->setLayerLook(c1, parent, st->lookForPalette(half)));
    QVERIFY(st->setLayerLook(c1, parent, st->lookForPalette(red->id())));
    const quint32 child = st->addChildLayer(c1, parent, groupTarget(first->id()));
    QVERIFY(child != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(c1, child, st->lookForPalette(green)));

    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(ch != nullptr);
    go(ch);
    tick(25);
    const QByteArray f = frame();
    const int bar1 = uchar(f.at(100)), bar2 = uchar(f.at(103));
    const QString got = QString("red: Bar 1 (child, Green only) %1, Bar 2 %2, want 128 both (the layer's Half)")
                            .arg(bar1).arg(bar2);
    QVERIFY2(qAbs(bar2 - 128) <= 2, qPrintable(got));
    QVERIFY2(qAbs(bar1 - 128) <= 2, qPrintable(got));
    stop(ch);
}

namespace
{
/* Dimmers A (0), B (1), C (2). Cue 1: A at Half, C at 20%. Cue 2, one
   second in and out: A at Full, B at Full; C tracks through. */
struct ReplayShow
{
    quint32 list = 0, c1 = 0, c2 = 0, layerA = 0, layerB = 0, layerC = 0;
    quint32 half = 0, full = 0;
    ShowTree::Target a, b, c;
};

ReplayShow replayShow(Doc *doc)
{
    ReplayShow r;
    QList<quint32> dims, bars;
    smallRig(doc, dims, bars);
    r.a = groupTarget(groupOf(doc, "A", { dims[0] })->id());
    r.b = groupTarget(groupOf(doc, "B", { dims[1] })->id());
    r.c = groupTarget(groupOf(doc, "C", { dims[2] })->id());
    r.half = levelLook(doc, 128, "Half");
    r.full = levelLook(doc, 255, "Full");
    const quint32 low = levelLook(doc, 52, "20%");
    ShowTreeController *st = doc->showTree();
    r.list = st->addCueList(st->addProduction("P"), "L", ShowTree::ListMode::Tracking);
    r.c1 = st->addCue(r.list, -1, "One");
    r.c2 = st->addCue(r.list, 0, "Two");
    ShowTree::Cue *two = const_cast<ShowTree::Cue *>(st->cue(r.c2));
    two->fadeIn = two->fadeOut = 1000;
    st->setLayerLook(r.c1, st->addLayer(r.c1, r.a), st->lookForPalette(r.half));
    r.layerC = st->addLayer(r.c1, r.c);
    st->setLayerLook(r.c1, r.layerC, st->lookForPalette(low));
    r.layerA = st->addLayer(r.c2, r.a);
    st->setLayerLook(r.c2, r.layerA, st->lookForPalette(r.full));
    r.layerB = st->addLayer(r.c2, r.b);
    st->setLayerLook(r.c2, r.layerB, st->lookForPalette(r.full));
    return r;
}
}

/* To the end of the cue's fade (its faders run a frame a tick() here). */
#define PLAYED_OUT() \
    do { \
        for (int i_ = 0; i_ < 300 && st->isReplaying(); ++i_) \
            tick(); \
        QVERIFY(!st->isReplaying()); \
    } while (false)

/* "Backs up to the end of the last cue and plays this one." */
#define LEVELS(A, B, C) \
    do { \
        const QByteArray f_ = frame(); \
        QCOMPARE(QString("%1 %2 %3").arg(uchar(f_.at(0))).arg(uchar(f_.at(1))).arg(uchar(f_.at(2))), \
                 QString("%1 %2 %3").arg(A).arg(B).arg(C)); \
    } while (false)

void ShowPlayback_Test::replayPlaysTheCueAgainFromTheEndOfTheOneBefore()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    st->previewCue(r.c2);
    tick(10);
    LEVELS(255, 255, 52);

    QString why;
    QVERIFY2(st->replay(r.c2, ShowTree::invalidId(), &why), qPrintable(why));
    QVERIFY(st->isReplaying());
    tick(10);
    LEVELS(128, 0, 52);                 // cue 1, at once
    QCOMPARE(st->previewedCue(), r.c2);
    QVERIFY(st->listsRunning().isEmpty());

    // Then cue 2 over its second: partway at some point, never a dip, and
    // what tracks through stands still.
    bool partway = false;
    int lastA = 128, lastB = 0;
    // 2.6 s in all (cue 1 leaves over its 2 s fade out): well over that here.
    for (int i = 0; i < 300 && st->isReplaying(); ++i)
    {
        tick();
        const QByteArray f = frame();
        const int a = uchar(f.at(0)), b = uchar(f.at(1));
        QVERIFY2(a >= lastA && b >= lastB, qPrintable(QString("%1 %2 after %3 %4").arg(a).arg(b).arg(lastA).arg(lastB)));
        QCOMPARE(int(uchar(f.at(2))), 52);
        partway = partway || (a > 140 && a < 240 && b > 20 && b < 235);
        lastA = a;
        lastB = b;
    }
    QVERIFY(partway);
    QVERIFY(!st->isReplaying());
    LEVELS(255, 255, 52);

    // The times were for the way in: an edit shows at once again.
    QVERIFY(st->setLayerLook(r.c2, r.layerB, st->lookForPalette(r.half)));
    tick(8);
    LEVELS(255, 128, 52);

    // The list's first cue comes from nothing.
    st->pickCue(r.c1);
    tick(8);
    LEVELS(128, 0, 52);
    QVERIFY(st->replay(r.c1));
    tick(10);
    LEVELS(0, 0, 0);
    PLAYED_OUT();
    tick(3);
    LEVELS(128, 0, 52);
    st->stopPreview();
}

void ShowPlayback_Test::replayPlaysOneLayerWithTheRestUp()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    st->previewCue(r.c2);
    tick(10);
    // A layer goes back to what its lights had in the cue before.
    QVERIFY(st->replay(r.c2, r.layerA));
    tick(10);
    LEVELS(128, 255, 52);
    PLAYED_OUT();
    tick(3);
    LEVELS(255, 255, 52);
    // One nothing lit before: from dark.
    QVERIFY(st->replay(r.c2, r.layerB));
    tick(10);
    LEVELS(255, 0, 52);
    PLAYED_OUT();
    // One carried in: from before the cue that set it.
    QVERIFY(st->replay(r.c2, r.layerC));
    tick(10);
    LEVELS(255, 255, 0);
    PLAYED_OUT();
    tick(3);
    LEVELS(255, 255, 52);

    // A hit is fired: over the cue it lives under, which stays up, then out
    // by itself. A plain one adds to it (C to Full); an override one takes
    // the lights (B to Half). Picked, it is not on.
    for (bool takes : { false, true })
    {
        const quint32 hit = st->addHit(ShowTree::HitScope::Cue, r.c2, takes ? "Takes" : "Bump");
        QVERIFY(hit != ShowTree::invalidId());
        const quint32 layer = st->addLayer(hit, takes ? r.b : r.c);
        QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(takes ? r.half : r.full)));
        if (takes)
            QVERIFY(st->setHitsOverride({ hit }, true));
        const int b = takes ? 128 : 255, c = takes ? 52 : 255;
        st->pickCue(hit);
        tick(10);
        LEVELS(255, 255, 52);
        for (int again = 0; again < 2; ++again)     // on already: from its start
        {
            QVERIFY(st->replay(hit));
            tick(6);
            LEVELS(255, b, c);
        }
        QVERIFY(m_show->until([&]() { return !st->isHitOn(hit); }, 3000));
        tick(3);
        LEVELS(255, 255, 52);
    }
    st->stopPreview();
}

/* An override hit stays on top of the cue under it, whichever started last:
   the same cue on stage for real underneath, let go of by its Solo, and
   replayed twice. */
void ShowPlayback_Test::aReplayedHitStaysOverItsCue()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, r.c2, "Takes");
    const quint32 layer = st->addLayer(hit, r.b);
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(r.half)));
    QVERIFY(st->setHitsOverride({ hit }, true));
    ShowTree::Cue held = *st->cue(hit);
    held.hold = 3000;                   // up long enough to look at
    st->setCue(held);
    auto replayed = [&]() {
        QVERIFY(st->replay(hit));
        tick(6);
        for (int i = 0; i < 20; ++i)
        {
            tick(2);
            LEVELS(255, 128, 52);       // the cue up all the while
        }
    };

    // The list plays cue 2 for real: its scenes run already.
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(r.list)->chaser));
    QVERIFY(ch != nullptr);
    go(ch);
    tick(10);
    go(ch);
    tick(130);
    QCOMPARE(st->runningCue(r.list), r.c2);
    st->pickCue(hit);
    tick(10);
    LEVELS(255, 255, 52);               // picked, not fired
    replayed();
    if (QTest::currentTestFailed())
        return;
    replayed();
    if (QTest::currentTestFailed())
        return;
    QVERIFY(m_show->until([&]() { return !st->isHitOn(hit); }, 6000));
    // Solo: the hit alone; let go, the cue comes back under it.
    st->setPreviewSolo(hit, layer);
    tick(10);
    LEVELS(0, 128, 0);
    st->setPreviewSolo(ShowTree::invalidId(), ShowTree::invalidId());
    tick(10);
    LEVELS(255, 255, 52);
    replayed();
    if (QTest::currentTestFailed())
        return;
    // A cue replayed after it is whole.
    QVERIFY(st->replay(r.c2));
    PLAYED_OUT();
    tick(3);
    LEVELS(255, 255, 52);
    st->stopPreview();
}

/* An effect plays from its own start, a persistent one too (kept, it would
   carry on from where it had got to). */
void ShowPlayback_Test::replayStartsAnEffectOver()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    QTemporaryDir dir;
    // Dark for its first second, then lit.
    QLCPalette *late = scriptEffect(m_doc, dir, "Late", "{ dimmer: arguments[1]._time < 1 ? 0 : 1 }");
    QVERIFY(late != nullptr);
    late->setPersistent(true);
    const_cast<ShowTree::Cue *>(st->cue(r.c2))->fadeIn = 0;
    QVERIFY(st->setLayerLook(r.c2, r.layerB, st->lookForPalette(late->id())));
    st->previewCue(r.c2);
    tick(75);
    QCOMPARE(int(uchar(frame().at(1))), 255);
    QVERIFY(st->replay(r.c2));
    tick(35);                           // 0.4 s back, then under a second of it
    QCOMPARE(int(uchar(frame().at(1))), 0);
    tick(60);
    QCOMPARE(int(uchar(frame().at(1))), 255);
    st->stopPreview();
}

void ShowPlayback_Test::replayPlaysALooksWaitAndTheCuesCurve()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const_cast<ShowTree::Cue *>(st->cue(r.c2))->fadeShape = FadeShape::EaseIn;
    ShowTree::Look late = st->lookForPalette(r.full);
    late.delay = 1000;
    late.fadeIn = 0;
    QVERIFY(st->setLayerLook(r.c2, r.layerB, late));
    st->previewCue(r.c2);
    tick(8);
    LEVELS(255, 255, 52);               // picked: where it ends up, no wait
    QVERIFY(st->replay(r.c2));
    qint64 since = -1;
    int waited = 0, half = 0;
    for (int i = 0; i < 300 && st->isReplaying(); ++i)
    {
        tick();
        const QByteArray f = frame();
        if (since < 0 && uchar(f.at(0)) > 128)
            since = m_show->now();
        if (half == 0 && since >= 0 && uchar(f.at(0)) >= 192)
            half = int(m_show->now() - since);
        if (waited == 0 && since >= 0 && uchar(f.at(1)) > 0)
            waited = int(m_show->now() - since);
    }
    QVERIFY(!st->isReplaying());
    LEVELS(255, 255, 52);
    // B waited its second out (counted from A's first step up, a little in).
    QVERIFY2(waited > 600, qPrintable(QString::number(waited)));
    // Eased in, it is past half way late: straight would be at 500 ms.
    QVERIFY2(half > 550, qPrintable(QString::number(half)));
    st->stopPreview();
}

/* "When adjusting it refire once change has stopped." */
void ShowPlayback_Test::aChangeReplaysOnceItStops()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    QTemporaryDir dir;
    // Up for the first 0.3 s of its run, then low.
    QLCPalette *bump = scriptEffect(m_doc, dir, "Bump", "{ dimmer: arguments[1]._time < 0.3 ? 1 : 0.2 }");
    QVERIFY(bump != nullptr);
    bump->setEffectParamValue(EffectRuns::runsKey(), 1);
    bump->setEffectParamValue(EffectRuns::lengthKey(), 600);
    ShowTree::Cue two = *st->cue(r.c2);
    two.fadeIn = two.fadeOut = 0;
    QVERIFY(st->setCue(two));
    QVERIFY(st->setLayerLook(r.c2, r.layerB, st->lookForPalette(bump->id())));
    st->previewCue(r.c2);
    tick(60);
    QCOMPARE(int(uchar(frame().at(1))), 51);        // over, and holding

    // How often B comes up in @a ticks, A (the cue's look) never leaving.
    auto comesUp = [&](int ticks) {
        int ups = 0;
        bool up = uchar(frame().at(1)) > 200, still = true;
        for (int i = 0; i < ticks; ++i)
        {
            tick();
            const QByteArray f = frame();
            const bool now = uchar(f.at(1)) > 200;
            ups += now && !up ? 1 : 0;
            up = now;
            still = still && uchar(f.at(0)) == 255 && uchar(f.at(2)) == 52;
        }
        return still ? ups : -1;
    };
    auto drag = [&]() {
        for (int i = 1; i <= 10; ++i)
        {
            bump->setEffectParamValue("size", i);
            m_doc->effectScriptRunner()->updateEffectParams(bump->id());
            if (comesUp(3) != 0)
                return false;
        }
        return true;
    };
    QSignalSpy replayed(st, &ShowTreeController::replayed);
    QVERIFY(ShowTreeController::autoReplay());
    QVERIFY(drag());                                // nothing while it moves
    QCOMPARE(comesUp(80), 1);                       // once, when it stops
    QCOMPARE(int(uchar(frame().at(1))), 51);

    // Turned off: only the button does.
    st->setAutoReplay(false);
    QVERIFY(drag());
    QCOMPARE(comesUp(50), 0);
    st->setAutoReplay(true);

    // One that loops is never started again.
    bump->setEffectParamValue(EffectRuns::runsKey(), 0);
    m_doc->effectScriptRunner()->updateEffectParams(bump->id());
    comesUp(50);
    QVERIFY(drag());
    QCOMPARE(comesUp(50), 0);
    QCOMPARE(replayed.count(), 0);

    // A new fade time: the cue, once.
    for (uint ms : { 200u, 300u, 400u })
    {
        two = *st->cue(r.c2);
        two.fadeIn = ms;
        QVERIFY(st->setCue(two));
        tick(3);
    }
    QCOMPARE(replayed.count(), 0);
    tick(30);
    QCOMPARE(replayed.count(), 1);
    QCOMPARE(replayed.at(0).at(0).toUInt(), r.c2);
    PLAYED_OUT();
    // A name is not a time, nor is another look or cue.
    two = *st->cue(r.c2);
    two.name = "Second";
    QVERIFY(st->setCue(two));
    QVERIFY(st->setLayerLook(r.c2, r.layerB, st->lookForPalette(r.half)));
    st->previewCue(r.c1);
    tick(40);
    QCOMPARE(replayed.count(), 1);
    st->stopPreview();
}

void ShowPlayback_Test::replayComesFromTheLastSubCueAndPastASkippedOne()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    // 1.1 takes A up to Full: GO leaves cue 1 from there.
    const quint32 sub = st->addSubCue(r.c1, "One, up");
    QVERIFY(sub != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(sub, st->addLayer(sub, r.a), st->lookForPalette(r.full)));
    const quint32 low = levelLook(m_doc, 30, "Low");
    QVERIFY(st->setLayerLook(r.c2, r.layerA, st->lookForPalette(low)));
    st->previewCue(r.c2);
    tick(10);
    QCOMPARE(int(uchar(frame().at(0))), 30);
    QVERIFY(st->replay(r.c2));
    tick(10);
    LEVELS(255, 0, 52);
    // The sub-cue itself: from its cue.
    st->pickCue(sub);
    QVERIFY(!st->isReplaying());
    tick(10);
    QVERIFY(st->replay(sub));
    tick(10);
    LEVELS(128, 0, 52);
    // Skipped, GO never plays it: from the cue itself.
    QVERIFY(st->setCuesSkipped({ sub }, true));
    st->pickCue(r.c2);
    tick(10);
    QVERIFY(st->replay(r.c2));
    tick(10);
    LEVELS(128, 0, 52);
    st->stopPreview();
}

void ShowPlayback_Test::replayEndsWhenSomethingElseTakesThePreview()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    st->previewCue(r.c2);
    tick(10);
    // Another cue picked, on the look before and in the middle of the fade:
    // it is there at once, and stays.
    for (int at : { 5, 45 })
    {
        QVERIFY(st->replay(r.c2));
        tick(at);
        st->pickCue(r.c1);
        QVERIFY(!st->isReplaying());
        tick(8);
        LEVELS(128, 0, 52);
        tick(40);
        LEVELS(128, 0, 52);
        st->pickCue(r.c2);
        tick(8);
        LEVELS(255, 255, 52);
    }
    // Pressed again in the middle: from the start again.
    QVERIFY(st->replay(r.c2));
    tick(45);
    QVERIFY(st->replay(r.c2));
    tick(10);
    LEVELS(128, 0, 52);
    PLAYED_OUT();
    tick(3);
    LEVELS(255, 255, 52);
    // A GO: the run has the stage, and nothing of the replay comes back.
    QVERIFY(st->replay(r.c2));
    tick(5);
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(r.list)->chaser));
    QVERIFY(ch != nullptr);
    go(ch);
    tick(60);
    QVERIFY(!st->isReplaying());
    QCOMPARE(st->runningCue(r.list), r.c1);
    LEVELS(128, 0, 52);
    // Over the run: only what replays shows, and the run goes nowhere.
    st->pickCue(r.c2);
    tick(8);
    QVERIFY(st->replay(r.c2));
    tick(10);
    LEVELS(128, 0, 52);
    PLAYED_OUT();
    tick(3);
    LEVELS(255, 255, 52);
    QCOMPARE(st->runningCue(r.list), r.c1);
    stop(ch);
    st->stopPreview();
}

void ShowPlayback_Test::replaySaysWhenThereIsNothingToReplay()
{
    const ReplayShow r = replayShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 c3 = st->addCue(r.list, 1, "Three");
    st->previewCue(c3);
    tick(8);
    QString why;
    QVERIFY(!st->replay(c3, ShowTree::invalidId(), &why));
    QVERIFY2(why.contains("carried in"), qPrintable(why));
    QVERIFY(!st->isReplaying());
    LEVELS(255, 255, 52);
    // Operate: GO plays the show, not this.
    m_doc->setMode(Doc::Operate);
    QVERIFY(!st->replay(r.c2, ShowTree::invalidId(), &why));
    QVERIFY2(why.contains("Operate"), qPrintable(why));
    m_doc->setMode(Doc::Design);
    st->stopPreview();
}

/****************************************************************************
 * GO out of a cue's sub-cues
 ****************************************************************************/

namespace
{
/* Cue 1 (in 0.5 s, out 3 s), its sub-cues S1 (in 2 s, out 1.5 s) and S2 (in
   1 s, out 1.2 s), cue 2 (in 4 s, out 0.6 s). With plain: S1 and S2 are cues
   of the list instead, Cue-only as a sub-cue is, so GO out of them is an
   ordinary cue change with the same times. */
struct LeaveShow
{
    quint32 list = 0, c1 = 0, s1 = 0, s2 = 0, c2 = 0;
};

LeaveShow leaveShow(Doc *doc, const QList<ShowTree::Target> &t, const QHash<QString, quint32> &p, bool plain,
                    int subs)
{
    LeaveShow r;
    ShowTreeController *st = doc->showTree();
    r.list = st->addCueList(st->addProduction("P"), "L", ShowTree::ListMode::Tracking);
    r.c1 = st->addCue(r.list, -1, "One");
    auto times = [&](quint32 id, uint in, uint out) {
        ShowTree::Cue c = *st->cue(id);
        c.fadeIn = in;
        c.fadeOut = out;
        if (plain && (id == r.s1 || id == r.s2))
        {
            c.mode = ShowTree::CueMode::CueOnly;
            c.includes = QList<quint32>({ id == r.s1 ? r.c1 : r.s1 });
        }
        QVERIFY(st->setCue(c));
    };
    auto look = [&](quint32 cue, int target, const QString &palette) {
        QVERIFY(st->setTargetLook(cue, t.at(target), st->lookForPalette(p.value(palette))));
    };
    look(r.c1, 0, "Half");
    look(r.c1, 5, "Full");          // stays as it is through every cue
    look(r.c1, 6, "Red");
    look(r.c1, 6, "Full");
    look(r.c1, 7, "Wave");          // an effect, tracked through every cue
    r.s1 = plain ? st->addCue(r.list, 0, "S1") : st->addSubCue(r.c1, "S1");
    // As cues, only those that play: GO out of S1 goes to cue 2.
    if (!plain || subs > 1)
        r.s2 = plain ? st->addCue(r.list, 1, "S2") : st->addSubCue(r.c1, "S2", r.s1);
    r.c2 = st->addCue(r.list, plain ? subs : 0, "Two");
    times(r.c1, 500, 3000);
    times(r.s1, 2000, 1500);
    if (r.s2 != 0)
        times(r.s2, 1000, 1200);
    times(r.c2, 4000, 600);
    look(r.s1, 0, "Full");          // up in the sub-cues, down in cue 2
    look(r.s1, 1, "Full");          // the sub-cues' alone
    look(r.s1, 2, "Full");          // Full in both, set in each
    look(r.s1, 4, "Glow");          // an effect, the sub-cues' alone
    look(r.s1, 6, "Blue");
    if (r.s2 != 0)
    {
        look(r.s2, 0, "Most");
        look(r.s2, 8, "Full");      // S2's alone
    }
    look(r.c2, 0, "Low");
    look(r.c2, 2, "Full");
    look(r.c2, 3, "Full");          // cue 2's alone
    look(r.c2, 6, "Green");
    return r;
}
}

void ShowPlayback_Test::goOutOfASubCueFadesAsBetweenCues_data()
{
    QTest::addColumn<int>("subGos");
    QTest::addColumn<int>("wait");
    QTest::newRow("from S1, faded in") << 1 << 150;
    QTest::newRow("from S1, still fading in") << 1 << 40;
    QTest::newRow("from S1, just begun") << 1 << 2;
    QTest::newRow("from S2, faded in") << 2 << 150;
    QTest::newRow("from S2, still fading in") << 2 << 20;
}

void ShowPlayback_Test::goOutOfASubCueFadesAsBetweenCues()
{
    QFETCH(int, subGos);
    QFETCH(int, wait);
    QList<quint32> dims, bars;
    smallRig(m_doc, dims, bars, 8);
    QTemporaryDir dir;
    QList<ShowTree::Target> targets;
    for (int i = 0; i < 6; ++i)
        targets << groupTarget(groupOf(m_doc, QString("D%1").arg(i), { dims[i] })->id());
    targets << groupTarget(groupOf(m_doc, "Bar", { bars[0] })->id());
    targets << groupTarget(groupOf(m_doc, "D6", { dims[6] })->id());
    targets << groupTarget(groupOf(m_doc, "D7", { dims[7] })->id());
    QHash<QString, quint32> p;
    p["Low"] = levelLook(m_doc, 60, "Low");
    p["Half"] = levelLook(m_doc, 128, "Half");
    p["Most"] = levelLook(m_doc, 200, "Most");
    p["Full"] = levelLook(m_doc, 255, "Full");
    p["Red"] = colourLook(m_doc, Qt::red, "Red");
    p["Green"] = colourLook(m_doc, Qt::green, "Green");
    p["Blue"] = colourLook(m_doc, Qt::blue, "Blue");
    p["Glow"] = scriptEffect(m_doc, dir, "Glow", "{ dimmer: 1 }")->id();
    p["Wave"] = scriptEffect(m_doc, dir, "Wave", "{ dimmer: 0.5 + 0.4 * Math.sin(arguments[1]._time * 2) }")->id();

    auto run = [&](bool plain) {
        QList<QByteArray> trace;
        const LeaveShow r = leaveShow(m_doc, targets, p, plain, subGos);
        Chaser *ch = qobject_cast<Chaser *>(m_doc->function(m_doc->showTree()->cueList(r.list)->chaser));
        go(ch);
        tick(200);
        for (int i = 0; i < subGos; ++i)
        {
            if (plain)
                go(ch);
            else
                ch->subGo();
            tick(i + 1 < subGos ? 150 : wait);
        }
        trace << frame();
        go(ch);
        for (int i = 0; i < 260; ++i)
        {
            tick();
            trace << frame();
        }
        stop(ch);
        tick(200);
        return trace;
    };
    const QList<QByteArray> sub = run(false);
    const QList<QByteArray> main = run(true);
    auto at = [](const QList<QByteArray> &t, int i, int ch) { return int(uchar(t.at(i).at(ch))); };
    const QList<int> chans { 0, 1, 2, 3, 4, 5, 6, 7, 100, 101, 102 };
    if (qEnvironmentVariableIsSet("QLC_TRACE"))
        for (int i = 0; i < sub.count(); i += (i < 10 ? 1 : 10))
        {
            QString line = QString("%1 ms ").arg(i * 20, 5);
            for (int c : chans)
                line += QString(" %1:%2/%3").arg(c).arg(at(sub, i, c), 3).arg(at(main, i, c), 3);
            qInfo().noquote() << line;
        }

    // The same as GO between two main cues with those times, at every tick
    // (a sub-cue is let go a tick later: it is a chase in the cue's step), so
    // within one tick of its fade.
    for (int i = 0; i < sub.count(); ++i)
        for (int c : chans)
            QVERIFY2(qMin(qAbs(at(sub, i, c) - at(main, i, c)), qAbs(at(sub, i, c) - at(main, qMax(0, i - 1), c))) <= 7,
                     qPrintable(QString("%1 ms after GO, channel %2: %3, between cues %4").arg(i * 20).arg(c)
                                    .arg(at(sub, i, c)).arg(at(main, i, c))));
    // No jump: no level moves more in a tick than its fade would. What is on
    // through all of it never moves, and a light cue 2 has too never dips.
    for (int i = 1; i < sub.count(); ++i)
    {
        for (int c : { 0, 1, 2, 3, 4, 7, 100, 101, 102 })
            QVERIFY2(qAbs(at(sub, i, c) - at(sub, i - 1, c)) <= 7,
                     qPrintable(QString("%1 ms after GO, channel %2 jumps %3 to %4").arg(i * 20).arg(c)
                                    .arg(at(sub, i - 1, c)).arg(at(sub, i, c))));
        QCOMPARE(at(sub, i, 5), 255);
        QVERIFY(at(sub, i, 2) >= at(sub, i - 1, 2));
        QVERIFY(at(sub, i, 3) >= at(sub, i - 1, 3));
    }
    // Which fade time: what cue 2 lights goes there in cue 2's fade in (4 s),
    // what only a sub-cue lit goes out in the fade out of the one that
    // brought it in -- never the main cue's (3 s).
    auto done = [&](int c, int to) {
        for (int i = 0; i < sub.count(); ++i)
            if (qAbs(at(sub, i, c) - to) <= 1)
                return i * 20;
        return -1;
    };
    QVERIFY2(qAbs(done(0, 60) - 4000) <= 120, qPrintable(QString::number(done(0, 60))));
    QVERIFY2(qAbs(done(3, 255) - 4000) <= 120, qPrintable(QString::number(done(3, 255))));
    QVERIFY2(qAbs(done(1, 0) - 1500) <= 120, qPrintable(QString::number(done(1, 0))));
    QVERIFY2(qAbs(done(4, 0) - 1500) <= 120, qPrintable(QString::number(done(4, 0))));
    if (subGos > 1)
        QVERIFY2(qAbs(done(7, 0) - 1200) <= 120, qPrintable(QString::number(done(7, 0))));
}

QTEST_GUILESS_MAIN(ShowPlayback_Test)
