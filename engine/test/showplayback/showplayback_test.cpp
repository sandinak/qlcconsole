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
#include "effectinstance.h"
#include "qlcpalette.h"
#include "scene.h"
#include "showreview.h"
#include "showtreecontroller.h"
#include <QElapsedTimer>
#include <algorithm>
#include "doc.h"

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
    m_doc->masterTimer()->start();
}

void ShowPlayback_Test::cleanup()
{
    stopAll();
    m_doc->masterTimer()->stop();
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
    /* The timer runs on its own thread, as in the app (the effect host's
       stop slot claims the universes: on this thread, under a tick of our
       own, it would wait for itself). Nothing is patched, so no universe
       thread runs their faders: here, a frame per tick. */
    for (int i = 0; i < n; ++i)
    {
        QTest::qWait(int(MasterTimer::tick()));
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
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

/* A show's script effects on the GUI thread, cue by cue: GO through the main
   list, let each cue start (25 ticks), then time the effect host's tick (what
   the GUI thread pays 50 times a second) and each running effect's own
   script. QLC_EFFECT_BENCH=<show>; nothing asserted -- the numbers to watch
   (docs/performance.md). */
void ShowPlayback_Test::hisShowsEffectsCostPerCue()
{
    const QString path = qEnvironmentVariable("QLC_EFFECT_BENCH");
    if (path.isEmpty() || !QFileInfo::exists(path))
        QSKIP("set QLC_EFFECT_BENCH to a show file");
    QVERIFY(loadShow(path));
    Chaser *list = nullptr;
    for (Function *f : m_doc->functions())
    {
        Chaser *c = qobject_cast<Chaser *>(f);
        if (c && c->stepsCount() > 3 && (list == nullptr || c->stepsCount() > list->stepsCount()))
            list = c;
    }
    if (m_doc->showControl()->mainCueList() != Function::invalidId())
        if (Chaser *m = qobject_cast<Chaser *>(m_doc->function(m_doc->showControl()->mainCueList())))
            list = m;
    QVERIFY(list != nullptr);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    const int ticks = qMax(10, qEnvironmentVariableIntValue("QLC_EFFECT_BENCH_TICKS"));
    QStringList report;
    auto say = [&report](const QString &line) { qInfo().noquote() << line; report << line; };
    /* The footer's review re-runs 2 s after any of these (App::initStatusBar):
       how long it takes on this show, and how often a GO sets it off. */
    {
        QElapsedTimer r;
        r.start();
        const ShowReview::Result res = m_doc->showReview()->run();
        say(QString("show review: %1 ms, %2 findings").arg(r.elapsed()).arg(res.findings.size()));
        QStringList slow;
        for (auto it = res.checkMs.constBegin(); it != res.checkMs.constEnd(); ++it)
            if (it.value() >= 10)
                slow << QString("%1 %2 ms").arg(it.key()).arg(it.value());
        say("  checks over 10 ms: " + slow.join(", "));
    }
    int nModified = 0, nFnChanged = 0, nTree = 0, nFxChanged = 0;
    QObject ctx;    // the counters live on this stack: disconnected with it
    QMap<QString, int> others;
    connect(m_doc, &Doc::modified, &ctx, [&nModified](bool) { ++nModified; });
    connect(m_doc, &Doc::functionChanged, &ctx, [&nFnChanged](quint32) { ++nFnChanged; });
    connect(m_doc, &Doc::fixtureChanged, &ctx, [&nFxChanged](quint32) { ++nFxChanged; });
    connect(m_doc->showTree(), &ShowTreeController::changed, &ctx, [&nTree]() { ++nTree; });
    connect(m_doc, &Doc::loaded, &ctx, [&others]() { ++others["loaded"]; });
    connect(m_doc, &Doc::fixtureAdded, &ctx, [&others](quint32) { ++others["fixtureAdded"]; });
    connect(m_doc, &Doc::fixtureRemoved, &ctx, [&others](quint32) { ++others["fixtureRemoved"]; });
    connect(m_doc, &Doc::fixtureGroupAdded, &ctx, [&others](quint32) { ++others["fixtureGroupAdded"]; });
    connect(m_doc, &Doc::fixtureGroupRemoved, &ctx, [&others](quint32) { ++others["fixtureGroupRemoved"]; });
    connect(m_doc, &Doc::fixtureGroupChanged, &ctx, [&others](quint32) { ++others["fixtureGroupChanged"]; });
    connect(m_doc, &Doc::paletteAdded, &ctx, [&others](quint32) { ++others["paletteAdded"]; });
    connect(m_doc, &Doc::paletteRemoved, &ctx, [&others](quint32) { ++others["paletteRemoved"]; });
    connect(m_doc, &Doc::functionAdded, &ctx, [&others](quint32) { ++others["functionAdded"]; });
    connect(m_doc, &Doc::functionRemoved, &ctx, [&others](quint32) { ++others["functionRemoved"]; });
    double worst = 0;
    QString worstCue;
    for (int cue = 0; cue < list->stepsCount(); ++cue)
    {
        go(list);
        tick(25);
        const int at = list->currentStepIndex();
        const QString num = at >= 0 && at < list->stepsCount() ? list->stepAt(at)->cueNumber : QString("?");
        QElapsedTimer clock;
        clock.start();
        for (int i = 0; i < ticks; ++i)
            QMetaObject::invokeMethod(runner, "slotTick", Qt::DirectConnection);
        const double hostMs = double(clock.nsecsElapsed()) / 1e6 / ticks;
        /* And what the MasterTimer thread pays for them each frame
           (EffectScriptRunner::writeDMX(): the writes onto its faders). */
        double dmxMs = 0;
        {
            QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            QElapsedTimer w;
            w.start();
            for (int i = 0; i < ticks; ++i)
                runner->writeDMX(m_doc->masterTimer(), ua);
            dmxMs = double(w.nsecsElapsed()) / 1e6 / ticks;
            m_doc->inputOutputMap()->releaseUniverses(false);
        }
        struct Row { double ms; int writes; QString name; };
        QList<Row> rows;
        for (EffectInstance *inst : runner->m_instances)
        {
            QElapsedTimer one;
            one.start();
            for (int i = 0; i < ticks; ++i)
                inst->runTick();
            const double ms = double(one.nsecsElapsed()) / 1e6 / ticks;
            const QLCPalette *pal = m_doc->palette(inst->effectPaletteId());
            const Function *sc = m_doc->function(inst->sceneId());
            rows << Row { ms, int(inst->dmxWrites().size()),
                          QString("%1 [%2] in %3").arg(pal ? pal->name() : QString("?"),
                                                       pal ? QFileInfo(pal->scriptPath()).completeBaseName() : QString(),
                                                       sc ? sc->name() : QString("?")) };
        }
        std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.ms > b.ms; });
        QStringList top;
        for (int i = 0; i < rows.size() && i < 4; ++i)
            top << QString("%1 ms %2 writes %3").arg(rows.at(i).ms, 0, 'f', 2).arg(rows.at(i).writes).arg(rows.at(i).name);
        say(QString("cue %1: effect host %2 ms a tick (%3 percent of the GUI thread at 50 Hz), "
                                     "its DMX %4 ms a frame on the timer thread, %5 effects; "
                                     "signals since the last cue: modified %6, functionChanged %7, fixtureChanged %8, tree %9; %10")
                             .arg(num).arg(hostMs, 0, 'f', 2).arg(hostMs * 50 / 10.0, 0, 'f', 0)
                             .arg(dmxMs, 0, 'f', 2).arg(rows.size())
                             .arg(nModified).arg(nFnChanged).arg(nFxChanged).arg(nTree)
                             .arg(top.join(QStringLiteral(" | "))));
        if (!others.isEmpty())
        {
            QStringList o;
            for (auto it = others.constBegin(); it != others.constEnd(); ++it)
                o << QString("%1 %2").arg(it.key()).arg(it.value());
            say("  review triggers too: " + o.join(", "));
            others.clear();
        }
        nModified = nFnChanged = nTree = nFxChanged = 0;
        if (hostMs > worst)
        {
            worst = hostMs;
            worstCue = num;
        }
    }
    say(QString("worst cue %1: %2 ms a tick").arg(worstCue).arg(worst, 0, 'f', 2));
    // With QLC_SHOT_DIR (the pool's --shots), the numbers come back as a file.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty() && QDir().mkpath(shots))
    {
#if defined(QT_NO_DEBUG)
        QFile out(QDir(shots).filePath(QStringLiteral("effectbench-release.txt")));
#else
        QFile out(QDir(shots).filePath(QStringLiteral("effectbench-debug.txt")));
#endif
        if (out.open(QIODevice::WriteOnly | QIODevice::Text))
            out.write(report.join(QLatin1Char('\n')).toUtf8() + '\n');
    }
}

QTEST_GUILESS_MAIN(ShowPlayback_Test)
