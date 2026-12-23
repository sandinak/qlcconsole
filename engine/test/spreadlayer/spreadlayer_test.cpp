/*
  Q Light Controller Plus
  spreadlayer_test.cpp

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

#include <QJsonDocument>
#include <cmath>
#include <QJSEngine>
#include <QtTest>
#include <QDir>

#include "../common/stdprelude.h"
#define private public                  // EffectInstance's cells and fixtures
#include "effectinstance.h"
#undef private
#include "monitorproperties.h"
#include "stagetarget.h"
#include "fixturegroup.h"
#include "effectscript.h"
#include "effectruns.h"
#include "spreadlayer.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "spreadlayer_test.h"

static QVector<SpreadLayer::Point> line(int n)
{
    QVector<SpreadLayer::Point> pts;
    for (int i = 0; i < n; ++i)
    {
        SpreadLayer::Point p;
        p.order = i;
        p.col = i;
        pts << p;
    }
    return pts;
}

static SpreadLayer::Settings settings(double amount, SpreadLayer::Direction d = SpreadLayer::Forward,
                                      int wings = 1, int blocks = 1)
{
    SpreadLayer::Settings s;
    s.amount = amount;
    s.direction = d;
    s.wings = wings;
    s.blocks = blocks;
    return s;
}

#define PHASES(...) QVector<double>({ __VA_ARGS__ })

void SpreadLayer_Test::offIsAllTogether()
{
    QCOMPARE(SpreadLayer::phases(line(4), settings(0)), PHASES(0, 0, 0, 0));
    QVERIFY(!settings(0).isActive());
    QVERIFY(SpreadLayer::phases(QVector<SpreadLayer::Point>(), settings(1)).isEmpty());
}

void SpreadLayer_Test::forwardAndReverseRunAcross()
{
    QCOMPARE(SpreadLayer::phases(line(4), settings(1)), PHASES(0, 0.25, 0.5, 0.75));
    QCOMPARE(SpreadLayer::phases(line(4), settings(1, SpreadLayer::Reverse)), PHASES(0.75, 0.5, 0.25, 0));
    // Two cycles across: twice as far each.
    QCOMPARE(SpreadLayer::phases(line(4), settings(2)), PHASES(0, 0.5, 1.0, 1.5));
    QCOMPARE(SpreadLayer::phases(line(1), settings(1)), PHASES(0));
}

void SpreadLayer_Test::fromTheCentreAndFromTheEnds()
{
    // Five: the middle first, then out to both ends together.
    const QVector<double> out = SpreadLayer::phases(line(5), settings(1, SpreadLayer::CentreOut));
    QCOMPARE(out.at(2), 0.0);
    QCOMPARE(out.at(1), out.at(3));
    QCOMPARE(out.at(0), out.at(4));
    QVERIFY(out.at(0) > out.at(1));
    const QVector<double> in = SpreadLayer::phases(line(5), settings(1, SpreadLayer::EndsIn));
    QCOMPARE(in.at(0), 0.0);
    QCOMPARE(in.at(4), 0.0);
    QVERIFY(in.at(2) > in.at(1));
    // Four: the middle two together.
    const QVector<double> four = SpreadLayer::phases(line(4), settings(1, SpreadLayer::CentreOut));
    QCOMPARE(four.at(1), four.at(2));
    QCOMPARE(four.at(0), four.at(3));
}

void SpreadLayer_Test::wingsMirror()
{
    // Two wings of three: each runs out from the middle seam the same way.
    QCOMPARE(SpreadLayer::phases(line(6), settings(1, SpreadLayer::Forward, 2)),
             PHASES(0, 1.0 / 3, 2.0 / 3, 2.0 / 3, 1.0 / 3, 0));
    // More wings than heads: as many as there are.
    QCOMPARE(SpreadLayer::phases(line(2), settings(1, SpreadLayer::Forward, 8)), PHASES(0, 0));
}

void SpreadLayer_Test::blocksShare()
{
    QCOMPARE(SpreadLayer::phases(line(6), settings(1, SpreadLayer::Forward, 1, 2)),
             PHASES(0, 0, 1.0 / 3, 1.0 / 3, 2.0 / 3, 2.0 / 3));
    // Blocks then wings: two wings of two blocks.
    QCOMPARE(SpreadLayer::phases(line(8), settings(1, SpreadLayer::Forward, 2, 2)),
             PHASES(0, 0, 0.5, 0.5, 0.5, 0.5, 0, 0));
}

void SpreadLayer_Test::anAxisPutsThemInItsOwnOrder()
{
    // Listed one way, standing another: stage left to right goes by where they stand.
    QVector<SpreadLayer::Point> pts = line(3);
    pts[0].pos = QVector3D(3, 0, 0);
    pts[1].pos = QVector3D(1, 0, 0);
    pts[2].pos = QVector3D(2, 0, 0);
    SpreadLayer::Settings s = settings(0.75);
    s.axis = SpreadLayer::StageX;
    QCOMPARE(SpreadLayer::phases(pts, s), PHASES(0.5, 0, 0.25));

    // A head layout's columns: the heads of one column share a phase.
    QVector<SpreadLayer::Point> grid;
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < 2; ++c)
        {
            SpreadLayer::Point p;
            p.order = grid.size();
            p.col = c;
            p.row = r;
            grid << p;
        }
    s = settings(1);
    s.axis = SpreadLayer::Columns;
    QCOMPARE(SpreadLayer::phases(grid, s), PHASES(0, 0.5, 0, 0.5));
    s.axis = SpreadLayer::Rows;
    QCOMPARE(SpreadLayer::phases(grid, s), PHASES(0, 0, 0.5, 0.5));
}

void SpreadLayer_Test::outFromAndAroundATarget()
{
    // Four heads round a target at the origin, at different distances.
    // (+Y is downstage, +X stage left.)
    QVector<SpreadLayer::Point> pts = line(4);
    pts[0].pos = QVector3D(0, -3, 0);       // upstage of it, far
    pts[1].pos = QVector3D(1, 0, 0);        // stage left of it, near
    pts[2].pos = QVector3D(0, 2, 0);        // downstage, middling
    pts[3].pos = QVector3D(-4, 0, 0);       // stage right of it, furthest
    const QVector3D target(0, 0, 0);
    SpreadLayer::Settings s = settings(1);
    s.axis = SpreadLayer::FromTarget;
    // Nearest first: 1, 2, 0, 3.
    QCOMPARE(SpreadLayer::phases(pts, s, &target), PHASES(0.5, 0, 0.25, 0.75));
    // Round it from downstage towards stage right: 2, 3, 0, 1.
    s.axis = SpreadLayer::AroundTarget;
    QCOMPARE(SpreadLayer::phases(pts, s, &target), PHASES(0.5, 0.75, 0, 0.25));
    // Reverse runs the sweep the other way round.
    s.direction = SpreadLayer::Reverse;
    QCOMPARE(SpreadLayer::phases(pts, s, &target), PHASES(0.25, 0, 0.75, 0.5));
    // No centre given: the world origin -- here the same as the target above.
    s.direction = SpreadLayer::Forward;
    s.axis = SpreadLayer::FromTarget;
    QCOMPARE(SpreadLayer::phases(pts, s), PHASES(0.5, 0, 0.25, 0.75));
    // A truss of heads with no target sweeps round centre stage, each its own.
    QVector<SpreadLayer::Point> truss = line(4);
    for (int i = 0; i < 4; ++i)
        truss[i].pos = QVector3D(-3 + 2 * i, 4, 6);
    s.axis = SpreadLayer::AroundTarget;
    const QVector<double> round = SpreadLayer::phases(truss, s);
    QCOMPARE(QSet<double>(round.begin(), round.end()).size(), 4);
    QVERIFY(SpreadLayer::needsCentre(SpreadLayer::AroundTarget));
    QVERIFY(!SpreadLayer::needsCentre(SpreadLayer::StageX));
}

void SpreadLayer_Test::theSettingsComeFromTheEffect()
{
    QCOMPARE(SpreadLayer::fromParams({}), SpreadLayer::Settings());
    QMap<QString, double> p;
    p[SpreadLayer::paramName("Amount")] = 1.5;
    p[SpreadLayer::paramName("Axis")] = SpreadLayer::Rows;
    p[SpreadLayer::paramName("Direction")] = SpreadLayer::EndsIn;
    p[SpreadLayer::paramName("Wings")] = 3;
    p[SpreadLayer::paramName("Blocks")] = 0;          // nonsense: one
    const SpreadLayer::Settings s = SpreadLayer::fromParams(p);
    QCOMPARE(s.amount, 1.5);
    QCOMPARE(s.axis, SpreadLayer::Rows);
    QCOMPARE(s.direction, SpreadLayer::EndsIn);
    QCOMPARE(s.wings, 3);
    QCOMPARE(s.blocks, 1);
}

/* Every shipped script that says it takes the host spread reads fixture.phase:
   with the spread on, heads given different phases come out differently, and
   heads given the same phase come out the same. */
void SpreadLayer_Test::everyScriptThatTakesItUsesIt()
{
    QDir dir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts");
    int checked = 0;
    foreach (const QString &file, dir.entryList({ "*.js" }, QDir::Files))
    {
        EffectScript script;
        if (!script.load(dir.filePath(file)) || !script.takesHostSpread())
            continue;
        QJSEngine *e = script.engine();
        auto run = [&](const QVector<double> &phases) {
            QJSValue fixtures = e->newArray(uint(phases.size()));
            for (int i = 0; i < phases.size(); ++i)
            {
                QJSValue f = e->newObject();
                f.setProperty("id", i + 1);
                f.setProperty("head", 0);
                f.setProperty("heads", 1);
                f.setProperty("name", QString("F%1").arg(i + 1));
                for (const char *cap : { "hasRGB", "hasDimmer", "hasPanTilt", "hasColorWheel",
                                         "hasGobo", "hasShutter", "hasZoom" })
                    f.setProperty(cap, true);
                f.setProperty("panRange", 540);
                f.setProperty("tiltRange", 270);
                f.setProperty("lensMin", 10.0);
                f.setProperty("lensMax", 40.0);
                QJSValue pos = e->newObject();
                pos.setProperty("x", double(i));
                pos.setProperty("y", 0.0);
                pos.setProperty("z", 3.0);
                f.setProperty("pos", pos);
                QJSValue grid = e->newObject();
                grid.setProperty("col", i);
                grid.setProperty("row", 0);
                grid.setProperty("cols", int(phases.size()));
                grid.setProperty("rows", 1);
                f.setProperty("grid", grid);
                f.setProperty("aimAt", e->newObject());
                QJSValue target = e->newObject();     // Stage Shape centres on it
                target.setProperty("x", 0.0);
                target.setProperty("y", 2.0);
                target.setProperty("z", 0.0);
                f.setProperty("sceneTarget", target);
                f.setProperty("phase", phases.at(i));
                fixtures.setProperty(quint32(i), f);
            }
            QJSValue inputs = e->newObject();
            inputs.setProperty("_time", 0.37);
            inputs.setProperty("_beat", 0.37);
            inputs.setProperty("_bpm", 120.0);
            inputs.setProperty("_beatCount", 0);
            inputs.setProperty("_beatPos", 0.37);
            inputs.setProperty("_spread", true);
            inputs.setProperty("_spreadAmount", 1.0);
            QJSValue state = script.newState();
            const QJSValue out = script.callTick(fixtures, inputs, e->newObject(), e->newObject(),
                                                 state, e->newObject());
            QStringList per;
            for (int i = 0; i < phases.size(); ++i)
                per << QString::fromUtf8(QJsonDocument::fromVariant(out.property(quint32(i)).toVariant())
                                            .toJson(QJsonDocument::Compact));
            return per;
        };
        const QStringList same = run({ 0.3, 0.3, 0.3 });
        const QStringList spread = run({ 0.0, 0.3, 0.6 });
        QVERIFY2(!same.at(0).isEmpty() && same.at(0) != QLatin1String("{}"),
                 qPrintable(file + ": no output to compare"));
        QVERIFY2(same.at(0) == same.at(1) && same.at(1) == same.at(2),
                 qPrintable(file + ": heads at one phase differ: " + same.join(" | ")));
        QVERIFY2(spread.at(0) != spread.at(1) || spread.at(1) != spread.at(2),
                 qPrintable(file + ": fixture.phase is ignored: " + spread.join(" | ")));
        checked++;
    }
    QVERIFY2(checked >= 23, qPrintable(QString("only %1 scripts take the host spread").arg(checked)));
}

void SpreadLayer_Test::turnedNamesTheWayItRuns()
{
    typedef SpreadLayer S;
    // Turning twice gives what was stored, so showing and storing never drift.
    for (int leads = S::LargestPhase; leads <= S::NoLead; ++leads)
        for (int axis = S::Order; axis <= S::AroundTarget; ++axis)
            for (int wings = 1; wings <= 4; ++wings)
                for (int d = S::Forward; d <= S::EndsIn; ++d)
                    QCOMPARE(S::turned(S::turned(S::Direction(d), S::Axis(axis), wings, S::Leads(leads)),
                                       S::Axis(axis), wings, S::Leads(leads)), S::Direction(d));

    /* Every axis, against the phases: the heads in the order the axis is
       named (stage left first, the front first, the top first). Forward has
       to start at the first of them and run to the last. */
    const int n = 8;
    for (int axis = S::Order; axis <= S::AroundTarget; ++axis)
    {
        QVector<S::Point> pts = line(n);
        for (int i = 0; i < n; ++i)
        {
            pts[i].row = i;
            const double a = (i + 0.5) * 2 * M_PI / n;
            switch (axis)
            {
                case S::StageX:       pts[i].pos = QVector3D(float(n - i), 0, 0); break;
                case S::StageY:       pts[i].pos = QVector3D(0, float(n - i), 0); break;
                case S::StageZ:       pts[i].pos = QVector3D(0, 0, float(n - i)); break;
                case S::FromTarget:   pts[i].pos = QVector3D(float(i + 1), 0, 0); break;
                case S::AroundTarget: pts[i].pos = QVector3D(float(-3 * std::sin(a)), float(3 * std::cos(a)), 0); break;
                default: break;
            }
        }
        for (S::Leads leads : { S::LargestPhase, S::SmallestPhase })
        {
            // How soon each head plays: the leading phase is the soonest.
            auto wait = [&](S::Direction name, int wings) {
                S::Settings s = settings(1, S::turned(name, S::Axis(axis), wings, leads), wings);
                s.axis = S::Axis(axis);
                QVector<double> w = S::phases(pts, s);
                for (double &v : w)
                    v = leads == S::LargestPhase ? -v : v;
                return w;
            };
            const QByteArray where = QString("axis %1 leads %2").arg(axis).arg(leads).toUtf8();
            const QVector<double> fwd = wait(S::Forward, 1), rev = wait(S::Reverse, 1);
            for (int i = 1; i < n; ++i)
            {
                QVERIFY2(fwd.at(i) > fwd.at(i - 1), where.constData());
                QVERIFY2(rev.at(i) < rev.at(i - 1), where.constData());
            }
            const QVector<double> out = wait(S::CentreOut, 1), in = wait(S::EndsIn, 1);
            QVERIFY2(out.at(n / 2) < out.at(0) && out.at(n / 2) < out.at(n - 1), where.constData());
            QVERIFY2(in.at(0) < in.at(n / 2) && in.at(n - 1) < in.at(n / 2), where.constData());
            // Two wings: the first part as named, the other its mirror.
            const QVector<double> two = wait(S::Forward, 2);
            for (int i = 1; i < n / 2; ++i)
                QVERIFY2(two.at(i) > two.at(i - 1), where.constData());
            for (int i = 0; i < n; ++i)
                QVERIFY2(qAbs(two.at(i) - two.at(n - 1 - i)) < 1e-9, where.constData());
        }
    }
    // A place, not a moment: nothing to turn.
    QCOMPARE(S::turned(S::Forward, S::Order, 1, S::NoLead), S::Forward);
    QCOMPARE(S::turned(S::CentreOut, S::StageX, 2, S::NoLead), S::CentreOut);
}

/* The effects whose spread is a wave across the heads. Left out: the ones
   whose phase is a place (spreadLeads "none"). */
void SpreadLayer_Test::everyWaveRunsTheWayItsNameSays_data()
{
    QTest::addColumn<QString>("file");
    QDir dir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts");
    int waves = 0;
    foreach (const QString &file, dir.entryList({ "*.js" }, QDir::Files))
    {
        EffectScript script;
        if (!script.load(dir.filePath(file)) || !script.takesHostSpread()
            || script.spreadLeads() == SpreadLayer::NoLead)
            continue;
        QTest::newRow(qPrintable(file)) << file;
        ++waves;
    }
    QVERIFY(waves >= 20);
}

/* Plays each one and watches which way it goes, by how far each head's
   output lags its neighbour's. */
void SpreadLayer_Test::everyWaveRunsTheWayItsNameSays()
{
    QFETCH(QString, file);
    EffectScript script;
    QVERIFY(script.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + file));
    QJSEngine *e = script.engine();
    const int n = 12;
    const double tick = 0.02;
    const int frames = 260, most = 40;

    QJSValue params = e->newObject();
    foreach (const EffectScript::ParamDef &pd, script.paramDefs())
        if (pd.name == "rate" || pd.name == "speed" || pd.name == "panRate" || pd.name == "tiltRate")
            params.setProperty(pd.name, 0.5);
    if (file == "gobo-chase.js")
        params.setProperty("rate", 3.0);            // six gobos: a cycle every 2 s
    if (file == "matrix-box-chase.js")
    {
        params.setProperty("timing", 1);            // free, not on the beat
        params.setProperty("speed", 6.0);
    }
    if (file == "matrix-noise.js")
    {
        params.setProperty("speed", 0.0);           // the clouds only drift, so there's a way to see
        params.setProperty("drift", 12.0);
    }

    for (SpreadLayer::Direction name : { SpreadLayer::Forward, SpreadLayer::Reverse,
                                         SpreadLayer::CentreOut, SpreadLayer::EndsIn })
    {
        const QVector<double> ph = SpreadLayer::phases(line(n),
            settings(1, SpreadLayer::turned(name, SpreadLayer::Order, 1, script.spreadLeads())));
        QJSValue fixtures = e->newArray(uint(n));
        for (int i = 0; i < n; ++i)
        {
            QJSValue f = e->newObject();
            f.setProperty("id", i + 1);
            f.setProperty("head", 0);
            f.setProperty("heads", 1);
            f.setProperty("name", QString("F%1").arg(i + 1));
            for (const char *cap : { "hasRGB", "hasDimmer", "hasPanTilt", "hasColorWheel",
                                     "hasGobo", "hasShutter", "hasZoom" })
                f.setProperty(cap, true);
            f.setProperty("panRange", 540);
            f.setProperty("tiltRange", 270);
            f.setProperty("lensMin", 10.0);
            f.setProperty("lensMax", 40.0);
            f.setProperty("phase", ph.at(i));
            fixtures.setProperty(quint32(i), f);
        }
        QJSValue state = script.newState();
        // What each head sends, frame by frame: every number, scaled alike.
        QVector<QVector<QMap<QString, double>>> seen(frames);
        for (int t = 0; t < frames; ++t)
        {
            QJSValue inputs = e->newObject();
            inputs.setProperty("_time", t * tick);
            inputs.setProperty("_beat", 0.0);
            inputs.setProperty("_bpm", 0.0);
            inputs.setProperty("_beatCount", 0);
            inputs.setProperty("_beatPos", 0.0);
            inputs.setProperty("_spread", true);
            inputs.setProperty("_spreadAmount", 1.0);
            const QJSValue out = script.callTick(fixtures, inputs, e->newObject(), params,
                                                 state, e->newObject());
            for (int i = 0; i < n; ++i)
            {
                QMap<QString, double> v;
                const QVariantMap m = out.property(quint32(i)).toVariant().toMap();
                for (auto it = m.constBegin(); it != m.constEnd(); ++it)
                    v[it.key()] = it.value().toDouble() * (it.value().toDouble() <= 1.0 ? 255.0 : 1.0);
                seen[t] << v;
            }
        }
        // The shift, in frames, that puts head b's output on head a's.
        auto lag = [&](int a, int b) {
            double best = -1;
            int at = 0;
            for (int k = 0; k <= 2 * most; ++k)
            {
                const int shift = k % 2 != 0 ? (k + 1) / 2 : -(k / 2);      // the nearest first
                double err = 0;
                for (int t = most; t < frames - most; ++t)
                    for (auto it = seen.at(t).at(b).constBegin(); it != seen.at(t).at(b).constEnd(); ++it)
                        err += std::pow(it.value() - seen.at(t - shift).at(a).value(it.key()), 2);
                if (best < 0 || err < best * 0.98 - 1e-6)
                {
                    best = err;
                    at = shift;
                }
            }
            return at;
        };
        const int low = lag(2, 3), high = lag(8, 9);
        const QString says = QString("direction %1: head 4 is %2 frames after head 3, head 10 %3 after head 9")
                                 .arg(int(name)).arg(low).arg(high);
        QVERIFY2(name == SpreadLayer::Forward || name == SpreadLayer::EndsIn ? low > 0 : low < 0,
                 qPrintable(says));
        QVERIFY2(name == SpreadLayer::Forward || name == SpreadLayer::CentreOut ? high > 0 : high < 0,
                 qPrintable(says));
    }
}

/* The instance hands each head its phase, and tells the script it's on. */
void SpreadLayer_Test::theHostSpreadReachesTheScript()
{
    Doc doc(this);
    FixtureGroup *grp = new FixtureGroup(&doc);
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fx = new Fixture(&doc);
        fx->setName(QString("Par %1").arg(i + 1));
        fx->setChannels(1);                  // one head each
        fx->setAddress(quint32(i));
        QVERIFY(doc.addFixture(fx));
    }
    doc.addFixtureGroup(grp);
    QLCPalette *pal = new QLCPalette(QLCPalette::Effect, &doc);
    QVERIFY(doc.addPalette(pal));
    Scene *scene = new Scene(&doc);
    foreach (Fixture *f, doc.fixtures())
        scene->addFixture(f->id());
    doc.addFunction(scene);

    EffectInstance inst(&doc, scene->id(), pal->id());
    auto phases = [&]() {
        int cols = 0, rows = 0;
        const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
        const QJSValue arr = inst.buildFixturesArray(cells, cols, rows);
        QVector<double> out;
        for (int i = 0; i < cells.size(); ++i)
            out << arr.property(quint32(i)).property("phase").toNumber();
        return out;
    };
    QCOMPARE(phases(), PHASES(0, 0, 0, 0));
    QCOMPARE(inst.buildInputsObject().property("_spread").toBool(), false);

    pal->setEffectParamValue(SpreadLayer::paramName("Amount"), 1.0);
    QCOMPARE(phases(), PHASES(0, 0.25, 0.5, 0.75));
    QCOMPARE(inst.buildInputsObject().property("_spread").toBool(), true);
    pal->setEffectParamValue(SpreadLayer::paramName("Direction"), SpreadLayer::Reverse);
    QCOMPARE(phases(), PHASES(0.75, 0.5, 0.25, 0));
}

void SpreadLayer_Test::aSpreadWaveRunOnceDelaysEachHead_data()
{
    QTest::addColumn<int>("runs");
    QTest::newRow("Once") << 1;
    QTest::newRow("3 times") << 3;
    QTest::newRow("Loop") << 0;
}

/* Four pars under Dimmer Phaser (a sine Breathe, 1 s a cycle), spread 0.25
   across them: phases 0, 1/16, 2/16, 3/16. Played frame by frame on the
   instance's own clock (setOffStageClock). The user's show: Once with the
   spread played each head a cut piece of the wave (it started and ended
   part way up). */
void SpreadLayer_Test::aSpreadWaveRunOnceDelaysEachHead()
{
    QFETCH(int, runs);
    Doc doc(this);
    Scene *scene = new Scene(&doc);
    QList<quint32> ids;
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fx = new Fixture(&doc);
        fx->setName(QString("Par %1").arg(i + 1));
        fx->setChannels(1);
        fx->setAddress(quint32(i));
        QVERIFY(doc.addFixture(fx));
        scene->addFixture(fx->id());
        ids << fx->id();
    }
    doc.addFunction(scene);
    QLCPalette *pal = new QLCPalette(QLCPalette::Effect, &doc);
    pal->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/dimmer-phaser.js");
    pal->setEffectParamValue("waveform", 0);
    pal->setEffectParamValue("rate", 1.0);
    pal->setEffectParamValue("minDim", 0.0);
    pal->setEffectParamValue("maxDim", 1.0);
    pal->setEffectParamValue(EffectRuns::runsKey(), runs);
    pal->setEffectParamValue(EffectRuns::atEndKey(), 0);         // Hold
    pal->setEffectParamValue(SpreadLayer::paramName("Amount"), 0.25);
    QVERIFY(doc.addPalette(pal));
    scene->addPalette(pal->id());

    EffectInstance inst(&doc, scene->id(), pal->id());
    QVERIFY(inst.isValid());
    const double offsets[4] = { 0.0, 1.0 / 16, 2.0 / 16, 3.0 / 16 };
    const qint64 stepMs = 5;
    const qint64 totalMs = runs > 0 ? qint64(1000.0 * (runs + offsets[3]) + 0.5) : 3000;

    QVector<QList<int>> seen(4);
    QVector<qint64> firstPeak(4, -1);
    qint64 doneAt = -1;
    for (qint64 ms = 0; ms <= totalMs + 300; ms += stepMs)
    {
        inst.setOffStageClock(ms);
        inst.runTick();
        QVector<int> v(4, 0);
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            if (w.addr >= 0 && w.addr < 4)
                v[w.addr] = w.value;
        for (int h = 0; h < 4; ++h)
        {
            seen[h] << v.at(h);
            if (firstPeak.at(h) < 0 && v.at(h) >= 253)
                firstPeak[h] = ms;
        }
        if (doneAt < 0 && inst.runDone())
            doneAt = ms;
        if (runs == 0)
        {
            // Loop: as before, each head offset in phase from the first.
            for (int h = 0; h < 4; ++h)
            {
                const double p = ms / 1000.0 + offsets[h];
                const int want = qRound(255.0 * (0.5 - 0.5 * std::cos(2 * M_PI * p)));
                QVERIFY2(qAbs(v.at(h) - want) <= 2,
                         qPrintable(QString("loop head %1 at %2 ms: %3, want %4").arg(h).arg(ms).arg(v.at(h)).arg(want)));
            }
        }
    }
    /* Same direction looping or not: the head the spread puts ahead (the
       largest phase, the last par here) peaks first, then each one before
       it. Once used to run it backwards (the largest phase started last). */
    for (int h = 0; h < 4; ++h)
        QVERIFY2(firstPeak.at(h) >= 0, qPrintable(QString("head %1 never peaked").arg(h)));
    for (int h = 3; h > 0; --h)
        QVERIFY2(firstPeak.at(h) < firstPeak.at(h - 1),
                 qPrintable(QString("head %1 peaks at %2 ms, head %3 at %4 ms: the spread runs backwards")
                            .arg(h).arg(firstPeak.at(h)).arg(h - 1).arg(firstPeak.at(h - 1))));
    if (runs == 0)
    {
        QCOMPARE(doneAt, qint64(-1));
        return;
    }

    // The run as a whole ends when the last head has played its cycles.
    QVERIFY2(doneAt >= totalMs && doneAt < totalMs + stepMs,
             qPrintable(QString("done at %1 ms, want %2").arg(doneAt).arg(totalMs)));
    for (int h = 0; h < 4; ++h)
    {
        const QList<int> &s = seen.at(h);
        QString all;
        for (int x : s)
            all += QString::number(x) + QLatin1Char(' ');
        // Starts and ends on its floor, and holds it
        QVERIFY2(s.first() <= 1, qPrintable(QString("head %1 starts %2: %3").arg(h).arg(s.first()).arg(all)));
        QVERIFY2(s.last() <= 1, qPrintable(QString("head %1 ends %2: %3").arg(h).arg(s.last()).arg(all)));
        // Waits at the floor for the phase it is behind the leading head
        const double delay = offsets[3] - offsets[h];
        const int waitFrames = int(1000.0 * delay / stepMs);
        for (int f = 0; f < waitFrames; ++f)
            QVERIFY2(s.at(f) <= 1, qPrintable(QString("head %1 frame %2: %3").arg(h).arg(f).arg(all)));
        // Peaks once a cycle, half a cycle after its start
        int peaks = 0;
        bool high = false;
        for (int x : s)
        {
            if (!high && x >= 250)
            {
                ++peaks;
                high = true;
            }
            else if (x < 128)
                high = false;
        }
        QVERIFY2(peaks == runs, qPrintable(QString("head %1 peaked %2 times: %3").arg(h).arg(peaks).arg(all)));
        const int peakFrame = int((1000.0 * delay + 500.0) / stepMs + 0.5);
        QVERIFY2(s.at(peakFrame) >= 253, qPrintable(QString("head %1 at its peak: %2").arg(h).arg(s.at(peakFrame))));
    }
}

/* What the look editor draws is what the effect gets: each head's phase, and
   the target it spreads round. */
void SpreadLayer_Test::thePreviewSeesWhatTheEffectGets()
{
    Doc doc(this);
    Scene *scene = new Scene(&doc);
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fx = new Fixture(&doc);
        fx->setName(QString("Par %1").arg(i + 1));
        fx->setChannels(1);
        fx->setAddress(quint32(i));
        QVERIFY(doc.addFixture(fx));
        doc.monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(1000.0f * (i + 1), 0, 0));
        scene->addFixture(fx->id());
    }
    StageTarget *st = doc.monitorProperties()->addStageTarget();
    st->setPosition(QVector3D(0, 0, 0));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, &doc);
    aim->setStageTargetId(st->id());
    QVERIFY(doc.addPalette(aim));
    scene->addPalette(aim->id());
    QLCPalette *pal = new QLCPalette(QLCPalette::Effect, &doc);
    QVERIFY(doc.addPalette(pal));
    doc.addFunction(scene);
    pal->setEffectParamValue(SpreadLayer::paramName("Amount"), 0.75);
    pal->setEffectParamValue(SpreadLayer::paramName("Axis"), SpreadLayer::FromTarget);
    pal->setEffectParamValue(SpreadLayer::paramName("Direction"), SpreadLayer::Reverse);

    EffectInstance inst(&doc, scene->id(), pal->id());
    QPointF centre;
    bool hasCentre = false;
    const QList<EffectInstance::SpreadDot> dots = inst.spreadPreview(&centre, &hasCentre);
    QVERIFY(hasCentre);
    QCOMPARE(centre, QPointF(0, 0));
    QCOMPARE(dots.size(), 3);
    // Furthest first, reversed: 0.5, 0.25, 0.
    QCOMPARE(dots.at(0).phase, 0.5);
    QCOMPARE(dots.at(2).phase, 0.0);
    QCOMPARE(dots.at(2).plan, QPointF(3, 0));

    // ...and the effect itself gets the same.
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    const QJSValue arr = inst.buildFixturesArray(cells, cols, rows);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(arr.property(quint32(i)).property("phase").toNumber(), dots.at(i).phase);

    // With no Aim look the centre is centre stage (the grid's middle).
    {
        Scene *bare = new Scene(&doc);
        foreach (quint32 fid, scene->fixtures())
            bare->addFixture(fid);
        doc.addFunction(bare);
        EffectInstance plain(&doc, bare->id(), pal->id());
        QPointF c;
        bool hc = true;
        plain.spreadPreview(&c, &hc);
        QVERIFY(!hc);
        const QVector3D cs = doc.monitorProperties()->stageCentre();
        QCOMPARE(c, QPointF(cs.x(), cs.y()));
    }

    // Moving the target moves the ripple's centre.
    st->setPosition(QVector3D(4, 0, 0));
    const QJSValue moved = inst.buildFixturesArray(cells, cols, rows);
    // The first head is now the furthest from it: reversed, it starts the cycle.
    QCOMPARE(moved.property(0u).property("phase").toNumber(), 0.0);
    QCOMPARE(moved.property(2u).property("phase").toNumber(), 0.5);
}

QTEST_MAIN(SpreadLayer_Test)
