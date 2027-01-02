/*
  Q Light Controller
  rgbscript_test.cpp

  Copyright (C) Heikki Junnila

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
#include <QSemaphore>
#include <atomic>
#include <thread>

#include "../common/stdprelude.h"
#define private public
#include "rgbscript_test.h"
#include "rgbscriptscache.h"

  #include "rgbscriptv4.h"
#undef private

#include "doc.h"

#include "../common/resource_paths.h"

void RGBScript_Test::initTestCase()
{
    m_doc = new Doc(this);
}

void RGBScript_Test::cleanupTestCase()
{
    delete m_doc;
}

void RGBScript_Test::initial()
{
    RGBScript script(m_doc);
    QVERIFY(script.s_jsThread == NULL);
    QCOMPARE(script.m_apiVersion, 0);
    QCOMPARE(script.m_fileName, QString());
    QCOMPARE(script.m_contents, QString());
}

void RGBScript_Test::directories()
{
    QDir dir = RGBScriptsCache::systemScriptsDirectory();
    QCOMPARE(dir.filter(), QDir::Files);
    QCOMPARE(dir.nameFilters(), QStringList() << QString("*.js"));
#if defined(__APPLE__) || defined(Q_OS_MAC)
    QString path("%1/../%2");
    QCOMPARE(dir.path(), path.arg(QCoreApplication::applicationDirPath())
                             .arg("Resources/RGBScripts"));
#elif defined(WIN32) || defined(Q_OS_WIN)
    QVERIFY(dir.path().endsWith("RGBScripts"));
#else
    QVERIFY(dir.path().endsWith("qlcconsole/rgbscripts"));
#endif

    dir = RGBScriptsCache::userScriptsDirectory();
    QCOMPARE(dir.filter(), QDir::Files);
    QCOMPARE(dir.nameFilters(), QStringList() << QString("*.js"));
#if defined(__APPLE__) || defined(Q_OS_MAC)
    QVERIFY(dir.path().endsWith("Library/Application Support/qlcconsole/RGBScripts"));
#elif defined(WIN32) || defined(Q_OS_WIN)
    QVERIFY(dir.path().endsWith("RGBScripts"));
#else
    QVERIFY(dir.path().endsWith(".qlcconsole/rgbscripts"));
#endif
}

void RGBScript_Test::scripts()
{
    QDir dir(INTERNAL_SCRIPTDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*.js"));
    QVERIFY(dir.entryList().size() > 0);

    // Prepare check that file is registered for delivery
    QString proFilePath = dir.filePath("CMakeLists.txt");
    QFile proFile(proFilePath);
    QVERIFY(proFile.open(QIODevice::ReadWrite));
    QTextStream pro (&proFile);

    // Catch syntax / JS engine errors explicitly in the test.
    foreach (QString file, dir.entryList()) {
        RGBScript* script = new RGBScript(m_doc);
        QFile absFile(dir.absoluteFilePath(file));
        QVERIFY(script->load(absFile.fileName()));

        qDebug() << "Searching '" + file + "' in CMakeLists.txt";

        // Check that the script is listed in the cmake file.
        if (file != "empty.js") {
            QString searchString = "    " + file;
            QString line;
            bool foundInProFile = false;
            do {
                line = pro.readLine();
                if (line.contains(searchString, Qt::CaseSensitive)) {
                    foundInProFile = true;
                }
            } while (!line.isNull() && foundInProFile == false);

            QVERIFY(foundInProFile);
        }
    }
    proFile.close();

    QVERIFY(m_doc->rgbScriptsCache()->load(dir));
    QVERIFY(m_doc->rgbScriptsCache()->names().size() > 0);
}

void RGBScript_Test::script()
{
    QVERIFY(m_doc->rgbScriptsCache()->load(QDir(INTERNAL_SCRIPTDIR)));

    RGBScript* s = m_doc->rgbScriptsCache()->script("A script that should not exist");
    QCOMPARE(s->fileName(), QString());
    QCOMPARE(s->m_contents, QString());
    QCOMPARE(s->apiVersion(), 0);
    QCOMPARE(s->author(), QString());
    QCOMPARE(s->name(), QString());
    QVERIFY(s->m_script.isUndefined() == true);
    QVERIFY(s->m_rgbMap.isUndefined() == true);
    QVERIFY(s->m_rgbMapStepCount.isUndefined() == true);
    s = m_doc->rgbScriptsCache()->script("Stripes");
    QVERIFY(s->fileName().endsWith("stripes.js"));
    QVERIFY(s->m_contents.isEmpty() == false);
    QVERIFY(s->apiVersion() > 0);
    QCOMPARE(s->author(), QString("Massimo Callegari"));
    QCOMPARE(s->name(), QString("Stripes"));
    QVERIFY(s->m_script.isUndefined() == false);
    QVERIFY(s->m_rgbMap.isUndefined() == false);
    QVERIFY(s->m_rgbMapStepCount.isUndefined() == false);
    delete s;
}

void RGBScript_Test::evaluateException()
{
    // Should be    function()
    QString code("( function { return 5; } )()");
    RGBScript s(m_doc);
    s.m_contents = code;
    QCOMPARE(s.evaluate(), false);
}

void RGBScript_Test::evaluateNoRgbMapFunction()
{
    // No rgbMap() function present
    QString code("( function() { return 5; } )()");
    RGBScript s(m_doc);
    RGBMap map;
    s.m_contents = code;
    QCOMPARE(s.evaluate(), false);
    s.rgbMap(QSize(5, 5), 1, 0, map);
    QCOMPARE(map, RGBMap());
}

void RGBScript_Test::evaluateNoRgbMapStepCountFunction()
{
    // No rgbMapStepCount() function present
    QString code("( function() { var foo = new Object; foo.rgbMap = function() { return 0; }; return foo; } )()");
    RGBScript s(m_doc);
    s.m_contents = code;
    QCOMPARE(s.evaluate(), false);
    QCOMPARE(s.rgbMapStepCount(QSize(5, 5)), -1);
}

void RGBScript_Test::evaluateInvalidApiVersion()
{
    // No apiVersion property
    QString code("( function() { var foo = new Object; foo.rgbMap = function() { return 0; }; foo.rgbMapStepCount = function(width, height) { return 0; }; return foo; } )()");
    RGBScript s(m_doc);
    s.m_contents = code;
    QCOMPARE(s.evaluate(), false);
}

void RGBScript_Test::rgbMapStepCount()
{
    RGBScript* s = m_doc->rgbScriptsCache()->script("Stripes");
    QCOMPARE(s->rgbMapStepCount(QSize(10, 15)), 10);
    delete s;
}

void RGBScript_Test::rgbMapColorArray()
{
    RGBMap map;
    RGBScript* s = m_doc->rgbScriptsCache()->script("Alternate");
    QCOMPARE(s->evaluate(), true);
    QVector<uint> rawRgbColors = {
            QColor(Qt::red).rgb() & 0x00ffffff,
            QColor(Qt::green).rgb() & 0x00ffffff
    };
    QSize mapSize = QSize(5, 5);

    s->rgbMapSetColors(rawRgbColors);
    s->rgbMap(mapSize, 0, 0, map);
    QVERIFY(map.isEmpty() == false);

    // check that both initial colors are used in the same step
    for (int y = 0; y < mapSize.height(); y++)
    {
        for (int x = 0; x < mapSize.width(); x++)
        {
            // qDebug() << "y: " << y << " x: " << x << " C: " << Qt::hex << map[y][x];
            if (x % 2 == 0)
                QCOMPARE(map[y][x], rawRgbColors[1]);
            else
                QCOMPARE(map[y][x], rawRgbColors[0]);
        }
    }
    delete s;
}

void RGBScript_Test::rgbMap()
{
    RGBMap map;
    RGBScript* s = m_doc->rgbScriptsCache()->script("Stripes");
    QVector<uint> rawRgbColors = {
        QColor(Qt::red).rgb(),
        uint(0)
    };
    s->rgbMap(QSize(3, 4), 0, 0, map);
    // verify that an array within an array has been returned
    QVERIFY(map.isEmpty() == false);

    s->setProperty("orientation", "Vertical");
    QVERIFY(s->property("orientation") == "Vertical");

    for (int step = 0; step < 5; step++)
    {
        RGBMap map;
        s->rgbMap(QSize(5, 5), rawRgbColors[0], step, map);
        for (int y = 0; y < 5; y++)
        {
            for (int x = 0; x < 5; x++)
            {
                if (y == step)
                    QCOMPARE(map[y][x], rawRgbColors[0]);
                else
                    QCOMPARE(map[y][x], rawRgbColors[1]);
            }
        }
    }
    delete s;
}

void RGBScript_Test::propertiesOnScriptThread()
{
    /* A script's engine is its thread's alone: loadProperties() (runScripts
       calls it from here) read the script on the caller's thread, beside the
       maps the scripts' thread was making -- a crash in the engine's GC on
       CI. It now runs on the scripts' thread, so while that thread is held
       it cannot return. */
    QScopedPointer<RGBScript> s(m_doc->rgbScriptsCache()->script("Stripes"));
    QVERIFY(s->apiVersion() >= 2);

    QSemaphore entered, held;
    QVERIFY(RGBScript::runOnScriptThread([&entered, &held]() {
        entered.release();
        held.tryAcquire(1, 5000);
    }));
    QVERIFY(entered.tryAcquire(1, 5000));

    std::atomic<bool> done { false };
    bool loaded = false;
    std::thread caller([&]() {
        loaded = s->loadProperties();
        done.store(true, std::memory_order_release);
    });
    QThread::msleep(300);
    const bool ranBesideTheScriptsThread = done.load(std::memory_order_acquire);
    held.release();
    caller.join();
    QVERIFY2(!ranBesideTheScriptsThread,
             "loadProperties() ran on its caller's thread while the scripts' thread was busy");
    QVERIFY(loaded);
    QVERIFY(!s->properties().isEmpty());

    /* The GUI's calls while maps run ahead on the scripts' thread (what a
       running matrix does): none of them may touch the engine beside it */
    std::atomic<int> queued { 0 };
    std::atomic<int> made { 0 };
    /* A failed check returns: the jobs, which use these, run first */
    struct Drain { ~Drain() { RGBScript::waitForScriptThread(); } } drain;
    RGBScript *script = s.data();
    QElapsedTimer t;
    t.start();
    int round = 0;
    while (t.elapsed() < 1500)
    {
        while (queued.load(std::memory_order_acquire) < 4)
        {
            queued.fetch_add(1, std::memory_order_acq_rel);
            const int step = round % 8;
            QVERIFY(RGBScript::runOnScriptThread([script, step, &queued, &made]() {
                RGBMap map;
                script->rgbMap(QSize(16, 16), 0xff0000, step, map);
                if (!map.isEmpty())
                    made.fetch_add(1, std::memory_order_relaxed);
                queued.fetch_sub(1, std::memory_order_acq_rel);
            }));
        }
        QVERIFY(script->loadProperties());
        QVERIFY(!script->properties().isEmpty());
        const QString orientation = (round % 2) ? "Vertical" : "Horizontal";
        QVERIFY(script->setProperty("orientation", orientation));
        QCOMPARE(script->property("orientation"), orientation);
        QVERIFY(script->propertiesAsStrings().contains("orientation"));
        QVERIFY(script->acceptColors() >= 0);
        QVERIFY(!script->name().isEmpty());
        round++;
    }
    RGBScript::waitForScriptThread();
    QCOMPARE(queued.load(), 0);
    QVERIFY(made.load() > 0);
}

void RGBScript_Test::runScripts()
{
    QSize mapSize = QSize(7, 11); // Use different numbers for x and y for the test
    QSize mapSizePlus = QSize(12, 22); // Prepare a larger matrix to check behaviour on matrix change
    QVector<uint> rawRgbColors = {
        // QColor(Qt::red).rgb() is 0xffff0000 due to the alpha channel
        // This test also wants to test that there is no color space overrun.
        QColor(Qt::red).rgb() & 0xffffff,
        uint(0)
    };

    // Iterate the list of scripts
    QStringList names = m_doc->rgbScriptsCache()->names();
    foreach (QString name, names)
    {
        qDebug() << "Evaluating script" << name;
        QScopedPointer<RGBScript> s(m_doc->rgbScriptsCache()->script(name));
        QString fileName = s->fileName();
        // Qt paths use '/' on every platform, Windows included.
        QString scriptName = QFileInfo(fileName).fileName();

        // Check naming conventions
        QVERIFY(fileName.endsWith(".js"));
        // Check that basename and extension are lowercase
        QVERIFY(scriptName.toLower() == scriptName);
        // Verify that the basename only uses lower case characters
        QString baseName = scriptName;
        baseName.truncate(scriptName.size() - 3);
        QVERIFY(QRegularExpression("[a-z]+").match(baseName).hasMatch());

        QVERIFY(!s->m_script.isUndefined());
        QVERIFY(!s->m_rgbMap.isUndefined());
        QVERIFY(!s->m_rgbMapStepCount.isUndefined());

        { // limit the scope of this map to keep it clean for future executions
            RGBMap map;
            s->rgbMapSetColors(rawRgbColors);
            s->rgbMap(mapSize, 0, 0, map);
            QVERIFY(map.isEmpty() == false);
        }

        QVERIFY(s->apiVersion() >= 1 && s->apiVersion() <= 3);
        QVERIFY(!s->author().isEmpty());
        QVERIFY(!s->name().isEmpty());
        QVERIFY(s->type() == RGBAlgorithm::Script);
        if (s->apiVersion() <= 2)
            QVERIFY(s->acceptColors() >= 0 && s->acceptColors() <= 2);
        else
            QVERIFY(s->acceptColors() >= 0 && s->acceptColors() <= 5);

        int steps = s->rgbMapStepCount(mapSize);
        //qDebug() << "steps: " << steps;
        QVERIFY(steps > 0);

        // Run a few steps with the standard set of parameters.
        int realsteps = (steps > 5) ? 5 : steps;
        RGBMap rgbMap;
        for (int step = 0; step < realsteps; step++)
        {
            s->rgbMapSetColors(rawRgbColors);
            s->rgbMap(mapSize, rawRgbColors[0], step, rgbMap);
            QVERIFY(rgbMap.isEmpty() == false);
            // Check that the color values are limited to a valid range
            for (int y = 0; y < mapSize.height(); y++)
            {
                for (int x = 0; x < mapSize.width(); x++)
                {
                    QVERIFY(rgbMap[y][x] <= 0xffffff);
                }
            }
        }
        // Prepare a reference RGB map
        // "random" catches the random*.js scripts by name. A handful of other
        // scripts are non-reproducible by design: their visual state (noise
        // permutation table, particle/twinkle simulation, fractal zoom/drift
        // phase) evolves unconditionally on every rgbMap() call rather than
        // being derived from the step argument, so two calls for the same
        // step are not guaranteed to match. They need the same exclusion.
        bool randomScript = fileName.contains("random", Qt::CaseInsensitive) ||
                             fileName.contains("aurora", Qt::CaseInsensitive) ||
                             fileName.contains("connectdots", Qt::CaseInsensitive) ||
                             fileName.contains("fractal", Qt::CaseInsensitive) ||
                             fileName.contains("spark", Qt::CaseInsensitive) ||
                             fileName.contains("twinklefox", Qt::CaseInsensitive);
        RGBMap rgbRefMap;
        if (1 < s->acceptColors() && 2 < steps && ! randomScript) {
            // When more than 2 colors are accepted, the steps shall be reproducible to allow back and forth color fade.
            s->rgbMapSetColors(rawRgbColors);
            s->rgbMap(mapSizePlus, rawRgbColors[0], 0, rgbRefMap);
        }
        // Switch to the larger map and step a few times.
        for (int step = 0; step < realsteps; step++)
        {
            s->rgbMapSetColors(rawRgbColors);
            s->rgbMap(mapSizePlus, rawRgbColors[0], step, rgbMap);
            // Check that the color values are limited to a valid range
            for (int y = 0; y < mapSizePlus.height(); y++)
            {
                for (int x = 0; x < mapSizePlus.width(); x++)
                {
                    if (s->acceptColors() > 0)
                    {
                        // verify that the alpha channel is zero
                        QVERIFY((rgbMap[y][x] & 0xff000000) == 0);
                        QVERIFY((rgbMap[y][x] >> 16) <= 0x0000ff);
                        if (!randomScript && 0 == step && 1 < s->acceptColors() && 2 < steps)
                        {
                            // if more than one color is accepted  and the script has more than two steps - one per color,
                            // the color fade shall be relative and reproducible to the step
                            // as otherwise, the color fade cannot be aligned on stage and depends on e.g. matrix sizes or script settings.
                            QVERIFY(rgbMap[y][x] == rgbRefMap[y][x]);
                        }
                    }
                    else
                    {
                        QVERIFY(rgbMap[y][x] <= 0x00ffffff);
                    }
                }
            }
        }

        // Validate the parameters
        if (s->apiVersion() >= 2)
        {
            // Get the scripts properties and build test matrix
            QVERIFY(s->loadProperties());
            QList<RGBScriptProperty> properties = s->properties();
            foreach (RGBScriptProperty property, properties)
            {
                // Consider to even mix the properties for testing,
                // do not just test one combination with each value
                QVERIFY(! property.m_name.isEmpty());
                QVERIFY(! property.m_displayName.isEmpty());
                QVERIFY(! property.m_readMethod.isEmpty());
                QVERIFY(! property.m_writeMethod.isEmpty());
                QList<RGBScriptProperty> properties = s->properties();
                qDebug() << property.m_name;
                // Unknown, new and RGBScriptProperty::None are not valid
                QVERIFY(property.m_type == RGBScriptProperty::List ||
                        property.m_type == RGBScriptProperty::Range ||
                        property.m_type == RGBScriptProperty::Float ||
                        property.m_type == RGBScriptProperty::String);
                // Check property specificities
                switch (property.m_type)
                {
                case RGBScriptProperty::List:
                    // Verify the list is valid
                    QVERIFY(property.m_listValues.size() > 1);
                    QVERIFY(property.m_listValues.removeDuplicates() == 0);
                    // Verify the default value is valid
                    QVERIFY(property.m_listValues.contains(s->property(property.m_name)));
                    foreach (QString value, property.m_listValues)
                    {
                        // Test with all values from the list
                        qDebug() << property.m_name << value;
                        s->setProperty(property.m_name, value);
                        qDebug() << "  Readback" << s->property(property.m_name);
                        QVERIFY(s->property(property.m_name) == value);
                        for (int step = 0; step < realsteps; step++)
                        {
                            RGBMap map;
                            s->rgbMapSetColors(rawRgbColors);
                            s->rgbMap(mapSize, rawRgbColors[0], step, map);
                            QVERIFY(map.isEmpty() == false);
                            // Check that the color values are limited to a valid range
                            for (int y = 0; y < mapSize.height(); y++)
                            {
                                for (int x = 0; x < mapSize.width(); x++)
                                {
                                    QVERIFY(map[y][x] <= 0xffffff);
                                }
                            }
                        }
                    }
                    break;
                case RGBScriptProperty::Range:
                    QVERIFY(property.m_rangeMinValue < property.m_rangeMaxValue);
                    // Verify the default value is in the valid range
                    qDebug() << "  Default: " << s->property(property.m_name).toInt()
                           << " Min: " << property.m_rangeMinValue << " Max: " << property.m_rangeMaxValue;
                    QVERIFY(s->property(property.m_name).toInt() >= property.m_rangeMinValue);
                    QVERIFY(s->property(property.m_name).toInt() <= property.m_rangeMaxValue);
                    // test with min and max value from the list
                    qDebug() << property.m_name << QString::number(property.m_rangeMinValue);

                    s->setProperty(property.m_name, QString::number(property.m_rangeMinValue));
                    qDebug() << "  Readback" << s->property(property.m_name);
                    QVERIFY(s->property(property.m_name) == QString::number(property.m_rangeMinValue));
                    for (int step = 0; step < realsteps; step++)
                    {
                        RGBMap map;
                        s->rgbMapSetColors(rawRgbColors);
                        s->rgbMap(mapSize, rawRgbColors[0], step, map);
                        QVERIFY(map.isEmpty() == false);
                        // Check that the color values are limited to a valid range
                        for (int y = 0; y < mapSize.height(); y++)
                        {
                            for (int x = 0; x < mapSize.width(); x++)
                            {
                                QVERIFY(map[y][x] <= 0xffffff);
                            }
                        }
                    }
                    qDebug() << property.m_name << QString::number(property.m_rangeMaxValue);
                    s->setProperty(property.m_name, QString::number(property.m_rangeMaxValue));
                    qDebug() << "  Readback: " << s->property(property.m_name);
                    QVERIFY(s->property(property.m_name) == QString::number(property.m_rangeMaxValue));
                    for (int step = 0; step < realsteps; step++)
                    {
                        RGBMap map;
                        s->rgbMapSetColors(rawRgbColors);
                        s->rgbMap(mapSize, rawRgbColors[0], step, map);
                        QVERIFY(map.isEmpty() == false);
                        // Check that the color values are limited to a valid range
                        for (int y = 0; y < mapSize.height(); y++)
                        {
                            for (int x = 0; x < mapSize.width(); x++)
                            {
                                QVERIFY(map[y][x] <= 0xffffff);
                            }
                        }
                    }
                    break;
                case RGBScriptProperty::Float:
                    // Test with an integer value
                    s->setProperty(property.m_name, QString::number(-1024));
                    qDebug() << "  Readback: " << s->property(property.m_name);
                    QVERIFY(s->property(property.m_name) == QString::number(-1024));
                    for (int step = 0; step < realsteps; step++)
                    {
                        RGBMap map;
                        s->rgbMapSetColors(rawRgbColors);
                        s->rgbMap(mapSize, rawRgbColors[0], step, map);
                        QVERIFY(map.isEmpty() == false);
                        // Check that the color values are limited to a valid range
                        for (int y = 0; y < mapSize.height(); y++)
                        {
                            for (int x = 0; x < mapSize.width(); x++)
                            {
                                QVERIFY(map[y][x] <= 0xffffff);
                            }
                        }
                    }
                    break;
                case RGBScriptProperty::String:
                    // Test with an integer value
                    s->setProperty(property.m_name, QString("QLC+"));
                    qDebug() << "  Readback: " << s->property(property.m_name);
                    QVERIFY(s->property(property.m_name) == QString("QLC+"));
                    for (int step = 0; step < realsteps; step++)
                    {
                        RGBMap map;
                        s->rgbMapSetColors(rawRgbColors);
                        s->rgbMap(mapSize, rawRgbColors[0], step, map);
                        QVERIFY(map.isEmpty() == false);
                        // Check that the color values are limited to a valid range
                        for (int y = 0; y < mapSize.height(); y++)
                        {
                            for (int x = 0; x < mapSize.width(); x++)
                            {
                                QVERIFY(map[y][x] <= 0xffffff);
                            }
                        }
                    }
                    break;
                default:
                    qDebug() << "Untested property: " << property.m_name;
                    QVERIFY(false);
                    break;
                }
            }
        }
    }
}

void RGBScript_Test::randomSinglesLightEachPixelOnce_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("fills");

    QTest::newRow("Random Single") << "Random Single" << false;
    QTest::newRow("Random Fill Single") << "Random Fill Single" << true;
}

void RGBScript_Test::randomSinglesLightEachPixelOnce()
{
    QFETCH(QString, name);
    QFETCH(bool, fills);

    const uint colour = 0xabcdef;
    const auto lit = [colour](const RGBMap &map) {
        QSet<int> pixels;
        for (int y = 0; y < map.size(); y++)
        {
            for (int x = 0; x < map[y].size(); x++)
            {
                if (map[y][x] == colour)
                    pixels << y * int(map[y].size()) + x;
                else if (map[y][x] != 0)
                    pixels << -1;       // a colour of its own
            }
        }
        return pixels;
    };

    RGBScript script(m_doc);
    QVERIFY(script.load(QDir(INTERNAL_SCRIPTDIR).filePath(name.toLower().remove(' ') + ".js")));
    QCOMPARE(script.name(), name);
    const QSize small(7, 11);
    QSet<int> seen;
    for (int step = 0; step < 77; step++)
    {
        RGBMap map;
        script.rgbMap(small, colour, step, map);
        QCOMPARE(map.size(), 11);
        const QSet<int> now = lit(map);
        QVERIFY(!now.contains(-1));
        QCOMPARE(now.size(), fills ? step + 1 : 1);
        QVERIFY(!fills || now.contains(seen));
        seen += now;
        QCOMPARE(seen.size(), step + 1);
    }

    // A wall of LEDs: each round starts with a new order.
    for (int step = 0; step < 2; step++)
    {
        RGBMap map;
        script.rgbMap(QSize(160, 90), colour, step, map);
        QCOMPARE(map.size(), 90);
        QCOMPARE(lit(map).size(), fills ? step + 1 : 1);
    }
}

void RGBScript_Test::connectDotsTreeIsQuick()
{
    QFile file(QDir(INTERNAL_SCRIPTDIR).filePath("connectdots.js"));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(file.readAll());
    const qsizetype from = text.indexOf("  function buildEdgesTree(dots){"), to = text.indexOf("\n  }\n", from);
    QVERIFY(from > 0 && to > from);

    // Each look at a dot's place is counted. Each line joins a new dot to the
    // others by the shortest way there is.
    QJSEngine engine;
    const QJSValue check = engine.evaluate(QStringLiteral(
        "(function(tree, n) {"
        " var looks = 0, dots = [], joined = [0];"
        " function place(v) { return { at: v, valueOf: function() { looks++; return v; } }; }"
        " for (var i = 0; i < n; i++)"
        "   dots.push({ x: place((i * 37) % 101), y: place((i * 53) % 89) });"
        " function far(a, b) { var x = dots[a].x.at - dots[b].x.at, y = dots[a].y.at - dots[b].y.at; return x * x + y * y; }"
        " var lines = tree(dots);"
        " if (lines.length !== n - 1) return 'lines: ' + lines.length;"
        " for (var l = 0; l < lines.length; l++) {"
        "   var best = Infinity;"
        "   if (joined.indexOf(lines[l][0]) < 0 || joined.indexOf(lines[l][1]) >= 0) return 'not a new dot: ' + l;"
        "   for (var a = 0; a < joined.length; a++)"
        "     for (var b = 0; b < n; b++)"
        "       if (joined.indexOf(b) < 0) best = Math.min(best, far(joined[a], b));"
        "   if (far(lines[l][0], lines[l][1]) !== best) return 'not the nearest: ' + l;"
        "   joined.push(lines[l][1]);"
        " }"
        " return looks; })"));
    QVERIFY2(check.isCallable(), qPrintable(check.toString()));
    const QJSValue tree = engine.evaluate(QLatin1Char('(') + text.mid(from, to + 4 - from) + QLatin1Char(')'));
    QVERIFY2(tree.isCallable(), qPrintable(tree.toString()));
    const QJSValue looks = check.call({ tree, 60 });
    QVERIFY2(looks.isNumber(), qPrintable(looks.toString()));
    // Every pair twice at most, two dots of two numbers each
    QVERIFY2(looks.toInt() <= 60 * 60 * 4, qPrintable(looks.toString()));
}

void RGBScript_Test::flyingObjectsAreQuick()
{
    QFile file(QDir(INTERNAL_SCRIPTDIR).filePath("flyingobjects.js"));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QJSEngine engine;
    const QJSValue algo = engine.evaluate(QString::fromUtf8(file.readAll()));
    QVERIFY2(algo.isObject() && !algo.isError(), qPrintable(algo.toString()));

    // Two balls of 200, 100, 0: in one place, apart, and half off each corner.
    const QJSValue balls = engine.evaluate(QStringLiteral(
        "(function(algo) {"
        " function map(ax, ay, bx, by) {"
        "   algo.obj[0].x = ax; algo.obj[0].y = ay; algo.obj[1].x = bx; algo.obj[1].y = by;"
        "   for (var i = 0; i < 2; i++) { algo.obj[i].r = 200; algo.obj[i].g = 100; algo.obj[i].b = 0; }"
        "   var m = algo.rgbMap(20, 10, 0, 0);"
        "   if (m.length !== 10 || m.some(function(row) { return row.length !== 20; })) throw new Error('not 20 x 10');"
        "   return m; }"
        " algo.setSelectedAlgo('Ball'); algo.setRandom('Yes'); algo.setNumber(2); algo.setSize(5); algo.rgbMap(20, 10, 0, 0);"
        " var one = map(5, 5, 5, 5), two = map(5, 5, 15, 5), off = map(0, 0, 19, 9);"
        " return [one[5][5], one[0][0], two[5][5], two[5][15], two[5][10], off[0][0], off[9][19], off[0][19]]"
        "   .map(function(v) { return v.toString(16); }).join(' '); })")).call({ algo });
    QCOMPARE(balls.toString(), QStringLiteral("ffc800 0 c86400 c86400 0 c86400 c86400 0"));

    // Each call of Math's is counted, for every place of 10 objects of 40 x 40,
    // all of them whole on the grid: where they start is a matter of chance.
    const QJSValue work = engine.evaluate(QStringLiteral(
        "(function(algo) {"
        " var calls = 0, worst = 0, at = '';"
        " ['abs', 'acos', 'atan', 'cos', 'floor', 'max', 'min', 'round', 'sin', 'sqrt'].forEach(function(name) {"
        "   var was = Math[name]; Math[name] = function(a, b) { calls++; return b === undefined ? was(a) : was(a, b); }; });"
        " algo.setSize(40); algo.setNumber(10); algo.rgbMap(160, 90, 0xff8040, 0);"
        " var shapes = algo.properties[4].split('values:')[1].split('|')[0].split(',');"
        " if (shapes.length < 20) return 'shapes: ' + shapes.length;"
        " shapes.forEach(function(shape) {"
        "   algo.obj.forEach(function(one, i) { one.x = 30 + i * 10; one.y = 45; });"
        "   algo.setSelectedAlgo(shape); calls = 0; algo.rgbMap(160, 90, 0xff8040, 1);"
        "   if (calls > worst) { worst = calls; at = shape; } });"
        " return worst <= 18 * 10 * 42 * 42 ? 'quick' : at + ': ' + worst; })")).call({ algo });
    QCOMPARE(work.toString(), QStringLiteral("quick"));
}

QTEST_MAIN(RGBScript_Test)
