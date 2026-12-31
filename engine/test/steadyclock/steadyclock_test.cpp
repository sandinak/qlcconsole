/*
  Q Light Controller Plus
  steadyclock_test.cpp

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
#include <QElapsedTimer>
#include <QDirIterator>
#include <QFile>

#include "steadyclock.h"
#include "steadyclock_test.h"

void SteadyClock_Test::itGoesForwardAndIsNeverNought()
{
    const qint64 a = SteadyClock::ms();
    // "Never" is 0 all over the code: any span from it is long.
    QVERIFY(a > 3600000);
    QElapsedTimer t;
    t.start();
    QTest::qSleep(20);
    const qint64 went = SteadyClock::ms() - a;
    QVERIFY2(went >= 19 && went <= t.elapsed() + 1, qPrintable(QString::number(went)));
}

/* The computer's clock can be set back in the middle of a show (it reaches a
   network and learns the time). Whatever counts "not again for two seconds"
   on it then waits an hour: a motor fader ignored, a replugged board dark, a
   WLED strip not asked again. So a span is measured on SteadyClock::ms(),
   and each use of the wall clock says why it wants the date: "wall clock:"
   on its line or the two above it. */
void SteadyClock_Test::noSpanIsMeasuredOnTheWallClock()
{
    const QDir root(QStringLiteral(SOURCE_ROOT_DIR));
    if (!root.exists(QStringLiteral("engine/src")))
        QSKIP("the sources are not here");
    QStringList wrong;
    int files = 0;
    for (const char *dir : { "engine/src", "engine/audio", "ui/src", "webaccess/src", "plugins", "main" })
    {
        QDirIterator it(root.filePath(QLatin1String(dir)), { "*.cpp", "*.h", "*.mm" }, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QString path = it.next();
            const QString rel = root.relativeFilePath(path);
            if (rel.contains(QLatin1String("/test/")) || rel.endsWith(QLatin1String("/steadyclock.h")))
                continue;
            QFile f(path);
            QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(rel));
            ++files;
            const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
            for (int i = 0; i < lines.size(); ++i)
            {
                const QString &line = lines.at(i);
                const int at = line.indexOf(QLatin1String("currentMSecsSinceEpoch"));
                const QString before = line.left(qMax(0, at)).trimmed();
                if (at < 0 || before.startsWith(QLatin1Char('*')) || before.contains(QLatin1String("//")))
                    continue;
                bool said = false;
                for (int k = i; k >= qMax(0, i - 2) && !said; --k)
                    said = lines.at(k).contains(QLatin1String("wall clock"));
                if (!said)
                    wrong << QStringLiteral("%1:%2: %3").arg(rel).arg(i + 1).arg(line.trimmed());
            }
        }
    }
    QVERIFY2(files > 500, qPrintable(QString::number(files)));
    QVERIFY2(wrong.isEmpty(), qPrintable(QStringLiteral("use SteadyClock::ms(), or say \"wall clock: why\":\n")
                                         + wrong.join(QLatin1Char('\n'))));
}

QTEST_APPLESS_MAIN(SteadyClock_Test)
