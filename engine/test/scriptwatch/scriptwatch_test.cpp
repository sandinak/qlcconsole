/*
  Q Light Controller Plus - qlcconsole fork
  scriptwatch_test.cpp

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

#include <QtTest>
#include <QJSEngine>
#include <thread>

#include "../common/stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private

#include "scriptwatch_test.h"
#include "effectscript.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "qlcpalette.h"
#include "rgbscriptv4.h"
#include "scene.h"
#include "scriptwatch.h"
#include "doc.h"

/* The allowances as short as a test can wait for: 5 s to read in, 2 s a tick
   and 1 s a map become 1000, 400 and 200 ms. */
static const double kPatience = 0.2;

/* On a thread of its own, as in the app: what it says of functions comes back
   to this one after the tick has let go of the universes. */
static void tick(Doc *doc)
{
    std::thread([doc]() { doc->masterTimer()->timerTick(); }).join();
    QCoreApplication::processEvents();
}

void ScriptWatch_Test::initTestCase()
{
    QVERIFY(m_dir.isValid());
    ScriptWatch::setPatience(kPatience);
}

void ScriptWatch_Test::init()
{
    m_doc = new Doc(this);
}

void ScriptWatch_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

QString ScriptWatch_Test::script(const QString &name, const QString &js)
{
    const QString path = m_dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QString();
    f.write(js.toUtf8());
    return path;
}

void ScriptWatch_Test::onlyWhatRunsTooLongIsStopped()
{
    QJSEngine engine;
    {
        const ScriptWatch watch(&engine);
        QCOMPARE(engine.evaluate(QStringLiteral("var n = 0; for (var i = 0; i < 1000; ++i) n += i; n")).toInt(), 499500);
        QVERIFY(!watch.stopped());
    }
    {
        const ScriptWatch watch(&engine);
        QVERIFY(engine.evaluate(QStringLiteral("while (true) {}")).isError());
        QVERIFY(watch.stopped());
        QVERIFY(watch.why().contains(QStringLiteral("2 seconds")));
    }
    // The engine works on after it.
    QCOMPARE(engine.evaluate(QStringLiteral("1 + 1")).toInt(), 2);

    // Catching everything is no way out of it.
    {
        const ScriptWatch watch(&engine);
        engine.evaluate(QStringLiteral("while (true) { try { while (true) {} } catch (e) {} }"));
        QVERIFY(watch.stopped());
    }
    // Many short ones, longer than the allowance together, are none of its business.
    QElapsedTimer t;
    t.start();
    bool stopped = false;
    while (t.elapsed() < 700)
    {
        const ScriptWatch watch(&engine);
        engine.evaluate(QStringLiteral("1 + 1"));
        stopped = stopped || watch.stopped();
    }
    QVERIFY(!stopped);
}

void ScriptWatch_Test::holdUp(int ms)
{
    QThread::msleep(ms);
}

/* On a busy computer a script waits for its turn more than it runs: a good
   one goes on after its allowance, one that never ends is stopped still. */
void ScriptWatch_Test::oneThatIsHeldUpIsNotStopped()
{
    QJSEngine engine;
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
    engine.globalObject().setProperty(QStringLiteral("host"), engine.newQObject(this));
    QElapsedTimer t;
    t.start();
    {
        // 800 ms, of the 400 a call has here, however long a wait takes: one
        // of 20 ms can be 50 and more on a slow Mac.
        const ScriptWatch watch(&engine);
        const QJSValue end = engine.evaluate(QStringLiteral("var from = Date.now(); while (Date.now() - from < 800) host.holdUp(20); 'end'"));
        QVERIFY2(!watch.stopped(), qPrintable(QStringLiteral("stopped after %1 ms").arg(t.elapsed())));
        QCOMPARE(end.toString(), QStringLiteral("end"));
    }
    t.restart();
    {
        const ScriptWatch watch(&engine);
        QVERIFY(engine.evaluate(QStringLiteral("while (true) host.holdUp(20)")).isError());
        QVERIFY(watch.stopped());
    }
    QVERIFY2(t.elapsed() >= 1800, qPrintable(QString::number(t.elapsed())));    // five times 400
}

void ScriptWatch_Test::anEffectThatNeverReadsInIsRefused()
{
    const QString path = script(QStringLiteral("reads.js"), QStringLiteral("(function() { while (true) {} })()"));
    EffectScript s;
    QVERIFY(!s.load(path));
    QVERIFY(!s.isValid());
    QVERIFY2(s.lastError().contains(QStringLiteral("without coming to an end")), qPrintable(s.lastError()));

    // At once the next time...
    QElapsedTimer t;
    t.start();
    QVERIFY(!s.load(path));
    QVERIFY(t.elapsed() < 500);
    QVERIFY(s.lastError().contains(QStringLiteral("without coming to an end")));

    // ...and read again once it is put right.
    script(QStringLiteral("reads.js"), QStringLiteral("(function() { var e = {}; e.apiVersion = 1; e.name = 'Right';"
                                                      " e.tick = function(f) { return []; }; return e; })()"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(5), QFileDevice::FileModificationTime));
    f.close();
    QVERIFY2(s.load(path), qPrintable(s.lastError()));
    QCOMPARE(s.name(), QStringLiteral("Right"));
}

void ScriptWatch_Test::anEffectWhoseTickNeverEndsIsStoppedAndSaid()
{
    Fixture *fx = new Fixture(m_doc);
    fx->setChannels(1);
    fx->setUniverse(0);
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, m_doc);
    p->setScriptPath(script(QStringLiteral("ticks.js"),
                            QStringLiteral("(function() { var e = {}; e.apiVersion = 1; e.name = 'Ticks';"
                                           " e.tick = function(f) { while (true) {} }; return e; })()")));
    QVERIFY(m_doc->addPalette(p));
    Scene *scene = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(scene));
    scene->addFixture(fx->id());
    scene->addPalette(p->id());

    scene->start(m_doc->masterTimer(), FunctionParent::master());
    tick(m_doc);
    QTRY_VERIFY(!m_doc->effectScriptRunner()->failures().isEmpty());
    QVERIFY2(m_doc->effectScriptRunner()->failures().value(p->id()).contains(QStringLiteral("without coming to an end")),
             qPrintable(m_doc->effectScriptRunner()->failures().value(p->id())));

    // The app goes on: nothing waits for it any more, on the next GO either.
    QElapsedTimer t;
    t.start();
    QTest::qWait(100);
    scene->stop(FunctionParent::master());
    tick(m_doc);
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    tick(m_doc);
    QTest::qWait(100);
    QVERIFY2(t.elapsed() < 350, qPrintable(QString::number(t.elapsed())));
    QVERIFY(m_doc->effectScriptRunner()->failures().contains(p->id()));
    scene->stop(FunctionParent::master());
    tick(m_doc);
}

static int s_said = 0;
static QtMessageHandler s_before = nullptr;
static void countTickErrors(QtMsgType type, const QMessageLogContext &context, const QString &text)
{
    if (text.contains(QLatin1String("tick() error")))
        ++s_said;
    else if (s_before != nullptr)
        s_before(type, context, text);
}

void ScriptWatch_Test::anEffectWhoseTickThrowsIsSaidOnce()
{
    Fixture *fx = new Fixture(m_doc);
    fx->setChannels(1);
    QVERIFY(m_doc->addFixture(fx));
    // It breaks for a while, then answers.
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, m_doc);
    p->setScriptPath(script(QStringLiteral("throws.js"),
                            QStringLiteral("(function() { var e = {}; e.apiVersion = 1; e.name = 'Throws'; var n = 0;"
                                           " e.tick = function(f) { if (++n < 40) return nothing.there; return []; };"
                                           " return e; })()")));
    QVERIFY(m_doc->addPalette(p));
    Scene *scene = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(scene));
    scene->addFixture(fx->id());
    scene->addPalette(p->id());

    s_said = 0;
    s_before = qInstallMessageHandler(countTickErrors);
    auto tidy = qScopeGuard([]() { qInstallMessageHandler(s_before); });
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    tick(m_doc);
    QTRY_VERIFY(m_doc->effectScriptRunner()->failures().value(p->id()).contains(QStringLiteral("ReferenceError")));
    QTRY_VERIFY(m_doc->effectScriptRunner()->failures().isEmpty());
    QCOMPARE(s_said, 1);
    scene->stop(FunctionParent::master());
    tick(m_doc);
}

static QString matrix(const QString &name, const QString &map)
{
    return QStringLiteral("(function() { var algo = {}; algo.apiVersion = 1; algo.name = '%1'; algo.author = 'x';"
                          " algo.rgbMapStepCount = function(w, h) { return 2; };"
                          " algo.rgbMap = function(w, h, rgb, step) { %2 };"
                          " return algo; })()").arg(name, map);
}

void ScriptWatch_Test::aMatrixThatNeverEndsLetsTheOthersRun()
{
    RGBScript never(m_doc), good(m_doc);
    script(QStringLiteral("never.js"), matrix(QStringLiteral("Never"), QStringLiteral("while (true) {}")));
    script(QStringLiteral("good.js"),
           matrix(QStringLiteral("Good"), QStringLiteral("var m = []; for (var y = 0; y < h; y++) { m[y] = [];"
                                                         " for (var x = 0; x < w; x++) m[y][x] = rgb; } return m;")));
    QVERIFY(never.load(m_dir.filePath(QStringLiteral("never.js"))));
    QVERIFY(good.load(m_dir.filePath(QStringLiteral("good.js"))));

    RGBMap map;
    never.rgbMap(QSize(3, 2), 0xff0000, 0, map);
    QVERIFY(map.isEmpty());
    good.rgbMap(QSize(3, 2), 0xff0000, 0, map);
    QCOMPARE(map.size(), 2);
    QCOMPARE(map.at(1).at(2), 0xff0000u);

    // Not run again, by a copy of it either; its name stays, so the matrix saves as it was.
    QElapsedTimer t;
    t.start();
    RGBAlgorithm *copy = never.clone();
    map.clear();
    never.rgbMap(QSize(3, 2), 0xff0000, 1, map);
    copy->rgbMap(QSize(3, 2), 0xff0000, 1, map);
    QVERIFY(map.isEmpty());
    QVERIFY(t.elapsed() < 150);
    QCOMPARE(copy->name(), QStringLiteral("Never"));
    QVERIFY(copy->apiVersion() > 0);
    delete copy;

    // One that never even reads in.
    RGBScript stuck(m_doc);
    script(QStringLiteral("stuck.js"), QStringLiteral("while (true) {}"));
    QVERIFY(!stuck.load(m_dir.filePath(QStringLiteral("stuck.js"))));
    good.rgbMap(QSize(3, 2), 0x00ff00, 0, map);
    QCOMPARE(map.size(), 2);
}

void ScriptWatch_Test::aMapFarBiggerThanTheMatrixIsNotTaken()
{
    // Nor a manifest that says it takes two thousand million inputs.
    EffectScript s;
    QElapsedTimer t;
    t.start();
    QVERIFY2(s.load(script(QStringLiteral("inputs.js"),
                           QStringLiteral("(function() { var e = {}; e.apiVersion = 1; e.name = 'Inputs'; e.inputs = [];"
                                          " e.inputs[2e9] = 'x'; e.tick = function(f) { return []; }; return e; })()"))),
             qPrintable(s.lastError()));
    QVERIFY(t.elapsed() < 2000);

    RGBScript rows(m_doc), cells(m_doc);
    script(QStringLiteral("rows.js"), matrix(QStringLiteral("Rows"), QStringLiteral("var m = []; m[4e8] = []; return m;")));
    script(QStringLiteral("cells.js"),
           matrix(QStringLiteral("Cells"), QStringLiteral("var r = []; r[4e8] = 1; return [r, r];")));
    QVERIFY(rows.load(m_dir.filePath(QStringLiteral("rows.js"))));
    QVERIFY(cells.load(m_dir.filePath(QStringLiteral("cells.js"))));
    RGBMap map;
    rows.rgbMap(QSize(3, 2), 0xff0000, 0, map);
    QVERIFY(map.isEmpty());
    cells.rgbMap(QSize(3, 2), 0xff0000, 0, map);
    QVERIFY(map.isEmpty());
}

QTEST_GUILESS_MAIN(ScriptWatch_Test)
