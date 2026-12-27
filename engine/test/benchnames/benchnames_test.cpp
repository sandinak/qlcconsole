/*
  Q Light Controller Plus
  benchnames_test.cpp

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

#include <QCoreApplication>
#include <QSettings>
#include <QtTest>

#include "benchnames.h"
#include "qlcconfig.h"
#include "qlcfile.h"

/* A bench build (docs/dev/BENCH_APP.md, -DQLC_BENCH_SUFFIX=xtbench) lives
   beside the real app and shares nothing with it: its own QSettings
   application name, user folder, bundle id and name. A normal build's names
   are what they were. */
class BenchNames_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** With the option: every name its own */
    void aBenchBuildHasItsOwnNames();
    /** With only a suffix, the name is made from it */
    void aBenchNameDefaultsToTheSuffix();
    /** Without it: the real app's names, unchanged */
    void aNormalBuildKeepsItsNames();
    /** QLCFile's helpers make the same names as the build does */
    void qlcFileAgreesWithTheBuild();
    /** The names this test program was built with */
    void thisBuildsNames();
    /** Different settings names are different QSettings stores */
    void benchSettingsAreAnotherStore();
};

void BenchNames_Test::aBenchBuildHasItsOwnNames()
{
    QCOMPARE(QStringLiteral(BN_ON_SETTINGS_NAME), QStringLiteral("qlcconsole-xtbench"));
    QCOMPARE(QStringLiteral(BN_ON_BENCH_NAME), QStringLiteral("X-Touch bench"));
    QCOMPARE(QStringLiteral(BN_ON_BUNDLE_ID), QStringLiteral("com.bransonmatheson.qlcconsole.xtbench"));
    QCOMPARE(QStringLiteral(BN_ON_BUNDLE_NAME), QStringLiteral("qlcconsole X-Touch bench"));
    QCOMPARE(QStringLiteral(BN_ON_USERDATADIR), QStringLiteral(BN_USERDIR "-xtbench"));
#if defined(__APPLE__)
    QCOMPARE(QStringLiteral(BN_ON_USERDATADIR), QStringLiteral("Library/Application Support/qlcconsole-xtbench"));
#elif defined(WIN32) || defined(Q_OS_WIN)
    QCOMPARE(QStringLiteral(BN_ON_USERDATADIR), QStringLiteral("qlcconsole-xtbench"));
#else
    QCOMPARE(QStringLiteral(BN_ON_USERDATADIR), QStringLiteral(".qlcconsole-xtbench"));
#endif
    // Nothing of it is the real app's.
    QVERIFY(QStringLiteral(BN_ON_SETTINGS_NAME) != QStringLiteral(BN_OFF_SETTINGS_NAME));
    QVERIFY(QStringLiteral(BN_ON_BUNDLE_ID) != QStringLiteral(BN_OFF_BUNDLE_ID));
    QVERIFY(QStringLiteral(BN_ON_USERDATADIR) != QStringLiteral(BN_OFF_USERDATADIR));
    QVERIFY(QStringLiteral(BN_ON_USERDATADIR).startsWith(QStringLiteral(BN_OFF_USERDATADIR) + "/") == false);
}

void BenchNames_Test::aBenchNameDefaultsToTheSuffix()
{
    QCOMPARE(QStringLiteral(BN_DEF_BENCH_NAME), QStringLiteral("xtbench bench"));
    QCOMPARE(QStringLiteral(BN_DEF_BUNDLE_NAME), QStringLiteral("qlcconsole xtbench bench"));
}

void BenchNames_Test::aNormalBuildKeepsItsNames()
{
    QCOMPARE(QStringLiteral(BN_OFF_SETTINGS_NAME), QStringLiteral("qlcconsole"));
    QCOMPARE(QStringLiteral(BN_OFF_BENCH_NAME), QString());
    QCOMPARE(QStringLiteral(BN_OFF_BUNDLE_ID), QStringLiteral("com.bransonmatheson.qlcconsole"));
    QCOMPARE(QStringLiteral(BN_OFF_BUNDLE_NAME), QStringLiteral("qlcconsole"));
    QCOMPARE(QStringLiteral(BN_OFF_USERDATADIR), QStringLiteral(BN_USERDIR));
}

void BenchNames_Test::qlcFileAgreesWithTheBuild()
{
    QCOMPARE(QLCFile::settingsName(QStringLiteral(APPNAME), QStringLiteral("xtbench")),
             QStringLiteral(BN_ON_SETTINGS_NAME));
    QCOMPARE(QLCFile::settingsName(QStringLiteral(APPNAME), QString()),
             QStringLiteral(BN_OFF_SETTINGS_NAME));
    QCOMPARE(QLCFile::userDataDirName(QStringLiteral(BN_USERDIR), QStringLiteral("xtbench")),
             QStringLiteral(BN_ON_USERDATADIR));
    QCOMPARE(QLCFile::userDataDirName(QStringLiteral(BN_USERDIR), QString()),
             QStringLiteral(BN_OFF_USERDATADIR));
}

void BenchNames_Test::thisBuildsNames()
{
    // The engine library and this program, built with the same options.
    QCOMPARE(QLCFile::appSettingsName(), QStringLiteral(QLC_SETTINGS_NAME));
    QCOMPARE(QLCFile::benchName(), QStringLiteral(QLC_BENCH_NAME));
    QCOMPARE(QLCFile::isBenchBuild(), QStringLiteral(QLC_BENCH_SUFFIX).isEmpty() == false);
    QCOMPARE(QStringLiteral(USERQLCPLUSDIR),
             QLCFile::userDataDirName(QStringLiteral(BN_USERDIR), QStringLiteral(QLC_BENCH_SUFFIX)));
    if (QLCFile::isBenchBuild() == false)
    {
        // The gate's builds: the real app's names, as before this option.
        QCOMPARE(QLCFile::appSettingsName(), QStringLiteral(APPNAME));
        QCOMPARE(QStringLiteral(USERQLCPLUSDIR), QStringLiteral(BN_USERDIR));
        QVERIFY(QLCFile::benchName().isEmpty());
    }
}

void BenchNames_Test::benchSettingsAreAnotherStore()
{
    // On macOS CFPreferences ignores HOME:
    // only the store's name keeps the two apart. The INI stores the test
    // build points QSettings at (testsettings.cpp), of the test's own name,
    // so nothing the user has is read or written.
    const QString org = QStringLiteral("qlcconsole-benchnames-test");
    QSettings normal(QSettings::IniFormat, QSettings::UserScope, org,
                     QLCFile::settingsName(QStringLiteral(APPNAME), QString()));
    QSettings bench(QSettings::IniFormat, QSettings::UserScope, org,
                    QLCFile::settingsName(QStringLiteral(APPNAME), QStringLiteral("xtbench")));
    normal.clear();
    bench.clear();
    normal.setValue(QStringLiteral("workspace/recent0"), QStringLiteral("/design/show.qlcc"));
    bench.setValue(QStringLiteral("workspace/recent0"), QStringLiteral("/bench/show.qlcc"));
    normal.sync();
    bench.sync();
    QVERIFY(normal.fileName() != bench.fileName());
    QCOMPARE(normal.value(QStringLiteral("workspace/recent0")).toString(), QStringLiteral("/design/show.qlcc"));
    QCOMPARE(bench.value(QStringLiteral("workspace/recent0")).toString(), QStringLiteral("/bench/show.qlcc"));
    normal.clear();
    bench.clear();
    normal.sync();
    bench.sync();
}

QTEST_APPLESS_MAIN(BenchNames_Test)
#include "benchnames_test.moc"
