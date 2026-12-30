/*
  Q Light Controller Plus
  statecolours_test.cpp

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

#include <QApplication>
#include <QDirIterator>
#include <QFile>
#include <QLabel>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTextStream>
#include <QtTest>

#include "statecolours_test.h"
#include "statecolours.h"
#include "apputil.h"
#include "app.h"
#include "doc.h"
#include "readylight.h"
#include "valuenudge.h"

namespace
{
/* The palettes a theme is built on: the platform's light one, and macOS in
   Dark mode (what ThemeDefault follows on a dark Mac). */
QPalette nativeLight()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#ececec"));
    p.setColor(QPalette::WindowText, QColor("#000000"));
    p.setColor(QPalette::Base, QColor("#ffffff"));
    p.setColor(QPalette::AlternateBase, QColor("#f5f5f5"));
    p.setColor(QPalette::Text, QColor("#000000"));
    p.setColor(QPalette::Button, QColor("#ececec"));
    p.setColor(QPalette::ButtonText, QColor("#000000"));
    return p;
}

QPalette nativeDark()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#1e1e1e"));
    p.setColor(QPalette::WindowText, QColor("#dfdfdf"));
    p.setColor(QPalette::Base, QColor("#171717"));
    p.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
    p.setColor(QPalette::Text, QColor("#dfdfdf"));
    p.setColor(QPalette::Button, QColor("#3a3a3a"));
    p.setColor(QPalette::ButtonText, QColor("#dfdfdf"));
    return p;
}

struct ThemeCase
{
    const char *name;
    int theme;
    QPalette base;
};

QList<ThemeCase> themeCases()
{
    return {
        { "default-light", App::ThemeDefault, nativeLight() },
        { "default-dark", App::ThemeDefault, nativeDark() },
        { "tan", App::ThemeTan, nativeLight() },
        { "blue", App::ThemeBlue, nativeLight() },
        { "qlc-original", App::ThemeQLCOriginal, nativeLight() },
        { "red-shift", App::ThemeRedShift, nativeLight() },
        { "vscode-dark", App::ThemeVSCodeDark, nativeLight() },
    };
}

/* A stylesheet colour: a hex, or gray/grey, after a colour property, in a
   string literal. What noNewHexColourInAStylesheet counts. */
int stylesheetColours(const QString &line)
{
    static const QRegularExpression literal(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    static const QRegularExpression colour(QStringLiteral(
        "(color|background|border)[^;\"]*:\\s*[^;\"]*(#[0-9a-fA-F]{3,8}\\b|\\bgr[ae]y\\b)"));
    if (line.contains(QLatin1String("colour-ok:")))
        return 0;
    int n = 0;
    QRegularExpressionMatchIterator it = literal.globalMatch(line);
    while (it.hasNext())
        if (colour.match(it.next().captured(1)).hasMatch())
            ++n;
    return n;
}
} // namespace

void StateColours_Test::cleanup()
{
    StateColours::setTheme(App::ThemeDefault);
}

void StateColours_Test::everyRoleReadsInEveryTheme_data()
{
    QTest::addColumn<int>("theme");
    QTest::addColumn<QPalette>("base");
    for (const ThemeCase &c : themeCases())
        QTest::newRow(c.name) << c.theme << c.base;
}

/* A role's text is 4.5:1 or better on every fill a state line sits on:
   Window (the footer, a header), Base (a list), AlternateBase (its other
   rows). */
void StateColours_Test::everyRoleReadsInEveryTheme()
{
    QFETCH(int, theme);
    QFETCH(QPalette, base);
    StateColours::setTheme(theme);
    const QPalette page = App::themePalette(theme, base);
    for (StateColours::Role role : StateColours::roles())
    {
        const QColor t = StateColours::text(role, page);
        for (QPalette::ColorRole fill : { QPalette::Window, QPalette::Base, QPalette::AlternateBase })
        {
            const double c = StateColours::contrast(t, page.color(fill));
            QVERIFY2(c >= 4.5, qPrintable(QStringLiteral("%1 on %2 (%3 on %4): %5:1")
                                          .arg(StateColours::name(role)).arg(int(fill))
                                          .arg(t.name(), page.color(fill).name()).arg(c, 0, 'f', 2)));
        }
    }
}

void StateColours_Test::everyFillCarriesItsOwnText()
{
    for (const ThemeCase &c : themeCases())
    {
        StateColours::setTheme(c.theme);
        const QPalette page = App::themePalette(c.theme, c.base);
        for (StateColours::Role role : StateColours::roles())
        {
            const double r = StateColours::contrast(StateColours::onFill(role, page),
                                                    StateColours::fill(role, page));
            QVERIFY2(r >= 4.5, qPrintable(QStringLiteral("%1, %2 chip: %3:1")
                                          .arg(c.name, StateColours::name(role)).arg(r, 0, 'f', 2)));
        }
    }
}

/* Red Shift is for working backstage in the dark: blue stays near zero in
   every role, text and fill, as it does in the theme's palette. */
void StateColours_Test::redShiftKeepsBlueOff()
{
    StateColours::setTheme(App::ThemeRedShift);
    const QPalette page = App::themePalette(App::ThemeRedShift, nativeLight());
    for (StateColours::Role role : StateColours::roles())
        for (const QColor &c : { StateColours::text(role, page), StateColours::fill(role, page) })
            QVERIFY2(c.blue() <= 0xa0 && c.blue() * 2 <= c.red(),
                     qPrintable(QStringLiteral("%1: %2").arg(StateColours::name(role), c.name())));
}

/* On stage and at risk are never the same colour: green against red on
   the normal themes, and still apart in hue on Red Shift. */
void StateColours_Test::liveAndRiskNeverLookAlike()
{
    for (const ThemeCase &c : themeCases())
    {
        StateColours::setTheme(c.theme);
        const QPalette page = App::themePalette(c.theme, c.base);
        for (bool fill : { false, true })
        {
            const QColor live = fill ? StateColours::fill(StateColours::Live, page)
                                     : StateColours::text(StateColours::Live, page);
            const QColor risk = fill ? StateColours::fill(StateColours::Risk, page)
                                     : StateColours::text(StateColours::Risk, page);
            int d = qAbs(live.hslHue() - risk.hslHue());
            d = qMin(d, 360 - d);
            QVERIFY2(d >= 25, qPrintable(QStringLiteral("%1 %2: live %3, risk %4")
                                         .arg(c.name, fill ? "fill" : "text", live.name(), risk.name())));
        }
    }
}

void StateColours_Test::aThemeChangeIsHeard()
{
    QSignalSpy spy(StateColours::instance(), &StateColours::changed);
    StateColours::setTheme(App::ThemeBlue);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(StateColours::theme(), int(App::ThemeBlue));
}

void StateColours_Test::stylesHoldTheRolesColours()
{
    QApplication::setPalette(App::themePalette(App::ThemeBlue, nativeLight()));
    StateColours::setTheme(App::ThemeBlue);
    QVERIFY(StateColours::textStyle(StateColours::Risk).contains(StateColours::text(StateColours::Risk).name()));
    QVERIFY(StateColours::textStyle(StateColours::Warn, true).contains(QLatin1String("bold")));
    const QString chip = StateColours::chipStyle(StateColours::Live);
    QVERIFY(chip.contains(StateColours::fill(StateColours::Live).name()));
    QVERIFY(chip.contains(StateColours::onFill(StateColours::Live).name()));
    QVERIFY(StateColours::outlineStyle(StateColours::Standby, 3).contains(QLatin1String("3px solid")));
}

/* A colour written into a stylesheet bypasses the theme: it reads on the
   dark themes and fails on QLC Original, or the reverse (213 of them, the
   Dec 15 2026 review). A state takes a StateColours role; anything else
   takes the palette (palette(window-text) in a sheet). Each file may hold
   no more than the baseline lists, so the count only goes down: lower the
   baseline when a file loses some. A colour that is not a state and has a
   reason (a swatch of the colour itself): "colour-ok:" on the line. */
void StateColours_Test::noNewHexColourInAStylesheet()
{
    const QString root = QStringLiteral(SOURCE_ROOT_DIR);
    QHash<QString, int> allowed;
    {
        QFile f(root + QStringLiteral("/ui/test/statecolours/stylesheet-colours-baseline.txt"));
        QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(f.fileName()));
        QTextStream in(&f);
        while (!in.atEnd())
        {
            const QString line = in.readLine().trimmed();
            if (line.isEmpty() || line.startsWith('#'))
                continue;
            const QStringList parts = line.split(' ', Qt::SkipEmptyParts);
            QCOMPARE(parts.count(), 2);
            allowed.insert(parts.at(0), parts.at(1).toInt());
        }
    }

    QStringList bad, lower;
    int total = 0;
    QDirIterator it(root + QStringLiteral("/ui/src"), { "*.cpp", "*.h" }, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString path = it.next();
        const QString rel = path.mid(root.length() + 1);
        if (rel == QLatin1String("ui/src/statecolours.cpp") || rel == QLatin1String("ui/src/statecolours.h"))
            continue;
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        QTextStream in(&f);
        int n = 0;
        while (!in.atEnd())
            n += stylesheetColours(in.readLine());
        total += n;
        const int may = allowed.value(rel, 0);
        if (n > may)
            bad << QStringLiteral("%1: %2 (baseline %3)").arg(rel).arg(n).arg(may);
        else if (n < may)
            lower << QStringLiteral("%1 %2").arg(rel).arg(n);
    }
    if (!lower.isEmpty())
        qInfo().noquote() << "Fewer stylesheet colours than the baseline; lower it to:\n  "
                             + lower.join(QStringLiteral("\n  "));
    qInfo().noquote() << QStringLiteral("%1 stylesheet colours left in ui/src").arg(total);
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral(
        "A colour written into a stylesheet. A state (on stage, standby, warning, risk, blind, "
        "secondary text) takes StateColours::textStyle/chipStyle/outlineStyle; anything else "
        "takes the palette, e.g. palette(window-text). A colour that is no state and must be "
        "fixed (a swatch): say why with \"colour-ok:\" on the line.\n  ")
        + bad.join(QStringLiteral("\n  "))));
}

void StateColours_Test::noInformationInTheDisabledInk()
{
    const QString root = QStringLiteral(SOURCE_ROOT_DIR);
    // Read as an ink. "isEnabled() ? Active : Disabled" is a control's own state.
    const QRegularExpression asInk(QStringLiteral("(color|brush)\\(\\s*QPalette::Disabled\\s*,"));
    QStringList bad;
    int files = 0;
    QDirIterator it(root + QStringLiteral("/ui/src"), { "*.cpp", "*.h" }, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString path = it.next();
        ++files;
        // Where a theme is built, and where a greyed control's ink is chosen.
        if (path.endsWith(QLatin1String("ui/src/app.cpp")) || path.endsWith(QLatin1String("ui/src/apputil.cpp")))
            continue;
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        QTextStream in(&f);
        for (int n = 1; !in.atEnd(); ++n)
            if (asInk.match(in.readLine()).hasMatch())
                bad << QStringLiteral("%1:%2").arg(path.mid(root.length() + 1)).arg(n);
    }
    QVERIFY(files > 300);
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("Words in the disabled ink; use AppUtil::quietTextColor():\n  ")
                                       + bad.join(QStringLiteral("\n  "))));
    // And that ink reads in every theme, on the page and in its lists, and is still the quieter one.
    for (const ThemeCase &c : themeCases())
    {
        const QPalette page = App::themePalette(c.theme, c.base);
        const QColor quiet = AppUtil::quietTextColor(page);
        for (QPalette::ColorRole fill : { QPalette::Window, QPalette::Base })
        {
            const double got = StateColours::contrast(quiet, page.color(fill));
            const double full = StateColours::contrast(page.color(QPalette::Text), page.color(fill));
            QVERIFY2(got >= 4.5 && got < full, qPrintable(QStringLiteral("%1: %2 on %3 is %4:1, the text %5:1")
                         .arg(QLatin1String(c.name), quiet.name(), page.color(fill).name())
                         .arg(got, 0, 'f', 2).arg(full, 0, 'f', 2)));
        }
    }
}

/*********************************************************************
 * R2: one ready light
 *********************************************************************/

static PreshowCheck::Line line(const QString &key, PreshowCheck::State state, const QString &text)
{
    PreshowCheck::Line l;
    l.key = key;
    l.state = state;
    l.title = key;
    l.text = text;
    return l;
}

void StateColours_Test::theVerdictIsTheWorstLine()
{
    int checks = -1;
    QString said, detail;
    QCOMPARE(ReadyLight::verdictOf({}, &checks, &said), ReadyLight::Ready);
    QCOMPARE(checks, 0);
    QCOMPARE(said, QString("Ready to open the house"));
    QCOMPARE(ReadyLight::badgeTextFor(ReadyLight::Ready, 0), QString::fromUtf8("◉ READY"));

    // Not used and by hand never count.
    QCOMPARE(ReadyLight::verdictOf({ line("a", PreshowCheck::NotUsed, "x"), line("b", PreshowCheck::ByHand, "y"),
                                     line("c", PreshowCheck::Ready, "z") }, &checks),
             ReadyLight::Ready);

    QCOMPARE(ReadyLight::verdictOf({ line("a", PreshowCheck::Check, "Autosave is off"),
                                     line("b", PreshowCheck::Check, "The pad is asleep") },
                                   &checks, &said, &detail),
             ReadyLight::Check);
    QCOMPARE(checks, 2);
    QCOMPARE(said, QString("Can run: 2 to check"));
    QVERIFY(detail.contains("Autosave is off") && detail.contains("The pad is asleep"));
    QCOMPARE(ReadyLight::badgeTextFor(ReadyLight::Check, 2), QString::fromUtf8("▲ CHECK 2"));

    // One line the audience would see is the verdict, and the line said.
    QCOMPARE(ReadyLight::verdictOf({ line("a", PreshowCheck::Check, "Autosave is off"),
                                     line("outputs", PreshowCheck::NotReady, "Universe 2 reaches no node") },
                                   &checks, &said),
             ReadyLight::AtRisk);
    QCOMPARE(said, QString("Universe 2 reaches no node"));
    QCOMPARE(ReadyLight::badgeTextFor(ReadyLight::AtRisk, 1), QString::fromUtf8("✕ STAGE AT RISK"));
}

void StateColours_Test::aDropInOperatePulsesAndSaysItOnce()
{
    Doc doc(this);
    ReadyLight light(&doc);
    QLabel badge;
    light.apply({});
    light.attach(&badge);
    QCOMPARE(badge.text(), QString::fromUtf8("◉ READY"));
    doc.setMode(Doc::Operate);
    light.apply({});
    QSignalSpy said(&light, &ReadyLight::dropped);

    light.apply({ line("outputs", PreshowCheck::NotReady, "Universe 2 reaches no node") });
    QCOMPARE(said.count(), 1);
    QCOMPARE(said.at(0).at(0).toString(), QString("Stage at risk: Universe 2 reaches no node"));
    QCOMPARE(badge.text(), QString::fromUtf8("✕ STAGE AT RISK"));
    QCOMPARE(light.pulsesLeft(), 6);
    // The badge pulses, never disappears or changes its words.
    QTRY_COMPARE_WITH_TIMEOUT(light.pulsesLeft(), 0, 5000);
    QCOMPARE(badge.text(), QString::fromUtf8("✕ STAGE AT RISK"));
    QCOMPARE(badge.styleSheet(), light.badgeStyle());

    // Looking again finds the same: nothing more is said.
    light.apply({ line("outputs", PreshowCheck::NotReady, "Universe 2 reaches no node") });
    light.apply({ line("outputs", PreshowCheck::NotReady, "Universe 2 reaches no node"),
                  line("pads", PreshowCheck::Check, "The pad is asleep") });
    QCOMPARE(said.count(), 1);

    // Ready again, then a new drop: said again.
    light.apply({});
    QCOMPARE(badge.text(), QString::fromUtf8("◉ READY"));
    light.apply({ line("pads", PreshowCheck::Check, "The pad is asleep") });
    QCOMPARE(said.count(), 2);
    QCOMPARE(said.at(1).at(0).toString(), QString("Show check: Can run: 1 to check"));
}

void StateColours_Test::aDropInDesignStaysQuiet()
{
    Doc doc(this);
    ReadyLight light(&doc);
    light.apply({});
    QSignalSpy said(&light, &ReadyLight::dropped);
    light.apply({ line("outputs", PreshowCheck::NotReady, "Universe 2 reaches no node") });
    QCOMPARE(said.count(), 0);
    QCOMPARE(light.pulsesLeft(), 0);
    QCOMPARE(light.verdict(), ReadyLight::AtRisk);
}

/*********************************************************************
 * B: the value popover's steps
 *********************************************************************/

void StateColours_Test::warmerAndCoolerMoveAlongTheBlackBodyLine()
{
    // The black body: candle orange, daylight near white, sky blue.
    const QColor candle = ValueNudge::kelvinToRgb(1900);
    QCOMPARE(candle.red(), 255);
    QVERIFY(candle.blue() < 60);
    const QColor day = ValueNudge::kelvinToRgb(6500);
    QVERIFY(day.red() >= 245 && day.green() >= 240 && day.blue() >= 235);
    const QColor sky = ValueNudge::kelvinToRgb(12000);
    QCOMPARE(sky.blue(), 255);
    QVERIFY(sky.red() < 220);

    const QColor white(255, 255, 255);
    const QColor warm = ValueNudge::warmer(white);
    QCOMPARE(warm.red(), 255);
    QVERIFY(warm.blue() < 255 && warm.blue() < warm.green());
    const QColor cool = ValueNudge::cooler(white);
    QCOMPARE(cool.blue(), 255);
    QVERIFY(cool.red() < 255);

    // Each press goes further; Warmer then Cooler comes back (within a step
    // of rounding), the brightest channel kept.
    QVERIFY(ValueNudge::warmer(white, 3).blue() < warm.blue());
    const QColor back = ValueNudge::cooler(warm);
    QVERIFY(qAbs(back.red() - 255) <= 3 && qAbs(back.green() - 255) <= 3 && qAbs(back.blue() - 255) <= 3);
    const QColor lav(180, 140, 255);
    QCOMPARE(qMax(qMax(ValueNudge::warmer(lav).red(), ValueNudge::warmer(lav).green()),
                  ValueNudge::warmer(lav).blue()), 255);
    // Black stays black.
    QCOMPARE(ValueNudge::warmer(QColor(Qt::black)), QColor(Qt::black));
}

void StateColours_Test::palerAndDeeperKeepTheHue()
{
    const QColor red(255, 0, 0);
    const QColor pale = ValueNudge::paler(red);
    QCOMPARE(pale.hsvHue(), 0);
    QCOMPARE(pale.value(), 255);
    QVERIFY(qAbs(pale.hsvSaturation() - 230) <= 1);
    QCOMPARE(ValueNudge::deeper(red), red);
    QCOMPARE(ValueNudge::deeper(pale), red);
    QCOMPARE(ValueNudge::paler(red, 20).hsvSaturation(), 0);
}

void StateColours_Test::levelsStayInRange()
{
    QCOMPARE(ValueNudge::level(50, ValueNudge::kLevelStep), 55);
    QCOMPARE(ValueNudge::level(50, -ValueNudge::kFineLevelStep), 49);
    QCOMPARE(ValueNudge::level(98, 5), 100);
    QCOMPARE(ValueNudge::level(3, -5), 0);
}

QTEST_MAIN(StateColours_Test)
