/*
  Q Light Controller - Unit test
  qlci18n_test.cpp

  Copyright (c) Heikki Junnila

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

#include "qlci18n.h"
#include "qlci18n_test.h"

void QLCi18n_Test::defaultLocale()
{
    QCOMPARE(QLCi18n::defaultLocale(), QString());
    QLCi18n::setDefaultLocale("fi_FI");
    QCOMPARE(QLCi18n::defaultLocale(), QString("fi_FI"));
}

void QLCi18n_Test::translationFilePath()
{
    QCOMPARE(QLCi18n::translationFilePath(), QString());
    QLCi18n::setTranslationFilePath("/foo/bar");
    QCOMPARE(QLCi18n::translationFilePath(), QString("/foo/bar"));
}

void QLCi18n_Test::loadTranslation()
{
    // so that
    QString dummy = tr("dummy");

    QLCi18n::setDefaultLocale(QString());
    QLCi18n::setTranslationFilePath(".");

    // Since QLocale::system() is different for people using such locales that
    // don't have QLC translation yet, we just have to accept a failure on those
    // cases.
    QDir dir(QLCi18n::translationFilePath());
    QStringList entries(dir.entryList(QStringList() << QString("*.qm"), QDir::Files));
    QString qm(QString("%1_%2.qm").arg("qlci18n").arg(QLocale::system().name()));
    if (entries.contains(qm) == false)
        QEXPECT_FAIL("", "No translation for this locale. Fail is OK.", Continue);
    QCOMPARE(QLCi18n::loadTranslation("qlci18n"), true);

    // qlci18n_fi_FI.qm SHOULD be there.
    QLCi18n::setDefaultLocale("fi_FI");
    QCOMPARE(QLCi18n::loadTranslation("qlci18n"), true);
}

void QLCi18n_Test::aCountReadsAsAPersonWouldSayIt()
{
    const struct { const char *text; const char *one; const char *many; } said[] = {
        { "%n fixture(s)", "1 fixture", "8 fixtures" },
        { "%n pending patch(es)", "1 pending patch", "8 pending patches" },
        // The verb goes with it, and "their".
        { "%n fixture(s) have no definition on this computer", "1 fixture has no definition on this computer",
          "8 fixtures have no definition on this computer" },
        { "%n fixture(s) in cues have no address: they send no DMX",
          "1 fixture in cues has no address: they send no DMX", "8 fixtures in cues have no address: they send no DMX" },
        { "%n fixture(s) have their definitions back.", "1 fixture has its definitions back.",
          "8 fixtures have their definitions back." },
        { "%n head(s) keep their pan turn", "1 head keeps its pan turn", "8 heads keep their pan turn" },
        { "This show has %n chaser(s) that work like cue lists", "This show has 1 chaser that works like cue lists",
          "This show has 8 chasers that work like cue lists" },
        // Two things of the one count, and a name before it.
        { "%n definition(s) and script(s) came with this show", "1 definition and script came with this show",
          "8 definitions and scripts came with this show" },
        { "Scene “%1”: %n fixture(s). Click to load it", "Scene “%1”: 1 fixture. Click to load it",
          "Scene “%1”: 8 fixtures. Click to load it" },
        // Another number's thing: not known here, so left as it is.
        { "%n cue(s) track: %1 layer(s) are set once", "1 cue tracks: %1 layer(s) are set once",
          "8 cues track: %1 layer(s) are set once" },
        // Nothing to pick.
        { "%n seconds (fast)", "1 seconds (fast)", "8 seconds (fast)" } };

    for (const auto &s : said)
        QCOMPARE(QCoreApplication::translate("Any", s.text, "", 8),
                 QString::fromUtf8(s.text).replace("%n", "8"));       // Qt's own, with no language file

    QLCi18n::installPlurals();
    for (const auto &s : said)
    {
        QCOMPARE(QCoreApplication::translate("Any", s.text, "", 1), QString::fromUtf8(s.one));
        QCOMPARE(QCoreApplication::translate("Any", s.text, "", 8), QString::fromUtf8(s.many));
        QCOMPARE(QCoreApplication::translate("Any", s.text, "", 0),
                 QString::fromUtf8(s.many).replace(QLatin1Char('8'), QLatin1Char('0')));
    }
    // Not counted: the text as it is.
    QCOMPARE(QCoreApplication::translate("Any", "Remove the selected fixture(s)?"),
             QString("Remove the selected fixture(s)?"));
}

QTEST_MAIN(QLCi18n_Test)
