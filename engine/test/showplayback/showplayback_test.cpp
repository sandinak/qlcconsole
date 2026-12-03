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

QTEST_GUILESS_MAIN(ShowPlayback_Test)
