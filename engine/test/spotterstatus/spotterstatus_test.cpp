/*
  Q Light Controller Plus - Unit test
  spotterstatus_test.cpp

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

#include <climits>

#include <QtTest>
#include <QSet>

#include "spotterstatus_test.h"
#include "spotterstatus.h"

using S = SpotterStatus;

namespace
{
const QString kMini = QStringLiteral("Akai APC Mini mk2");
const QString kApc40 = QStringLiteral("Akai APC40 mkII");
const QString kLpMk2 = QStringLiteral("Novation Launchpad MK2");
}

void SpotterStatus_Test::everyStateHasAWordAColourAndABlink()
{
    // The phone page's and the Run tab's words (Q414 A).
    const QStringList words = { QStringLiteral("NO PHONE"), QStringLiteral("SAFE"), QStringLiteral("STANDBY"),
                                QStringLiteral("READY"), QStringLiteral("REFUSED"), QStringLiteral("ACTIVE"),
                                QStringLiteral("CUT"), QStringLiteral("ARMED") };
    const QList<S::State> all = S::allStates();
    QCOMPARE(all.size(), int(S::StateCount));
    QCOMPARE(all.size(), words.size());
    QSet<QString> seen;
    for (int i = 0; i < all.size(); ++i)
    {
        QCOMPARE(S::word(all.at(i)), words.at(i));
        QVERIFY(!S::meaning(all.at(i)).isEmpty());
        const S::Look l = S::look(all.at(i));
        QCOMPARE(l.word, words.at(i));
        QVERIFY2(!l.colourName.isEmpty() && !l.patternName.isEmpty(), qPrintable(l.word));
        QVERIFY(!S::lookText(l).isEmpty());
        seen.insert(l.colourName + QLatin1Char('/') + l.patternName);
    }
    // No two states share colour AND blink.
    QCOMPARE(seen.size(), all.size());
    // The one that needs a hand when a call is out flashes red.
    const S::Look urgent = S::look(S::NoPhone, true);
    QVERIFY(urgent.urgent);
    QCOMPARE(urgent.pattern, S::FastFlash);
    QCOMPARE(urgent.colourName, QStringLiteral("red"));
    QVERIFY(!S::look(S::Safe, true).urgent);        // only NO PHONE has one
    // Alternating names its second colour.
    QVERIFY(S::look(S::Refused).altColour.isValid());
}

void SpotterStatus_Test::everyStateIsADistinctLampOnTheColourBoards()
{
    for (S::Dialect d : { S::ApcRgb, S::Apc40Rgb, S::LaunchpadRgb })
    {
        QList<QList<S::PadLamp> > cycles;
        QList<QString> names;
        for (S::State st : S::allStates())
        {
            cycles << S::cycle(S::look(st), d);
            names << S::word(st);
        }
        cycles << S::cycle(S::look(S::NoPhone, true), d);
        names << QStringLiteral("NO PHONE (a call needs them)");
        for (int i = 0; i < cycles.size(); ++i)
        {
            QVERIFY2(!cycles.at(i).isEmpty(), qPrintable(names.at(i)));
            for (int j = i + 1; j < cycles.size(); ++j)
                QVERIFY2(cycles.at(i) != cycles.at(j),
                         qPrintable(QStringLiteral("dialect %1: %2 and %3 are the same lamp")
                                        .arg(int(d)).arg(names.at(i), names.at(j))));
        }
    }
}

void SpotterStatus_Test::aPlainLampSharesFewLooksAndSaysWhich()
{
    /* A lamp with only a level: its dim level may show as on (a Mackie LED
       lights fully at any velocity) or as off (a velocity-coloured pad shows
       nothing at a low one). Either way ACTIVE must be the one steady light,
       and no other state may look like it (safety review B2). */
    for (const bool dimIsOn : { true, false })
    {
        auto shown = [dimIsOn](const QList<S::PadLamp> &c) {
            QString k;
            for (const S::PadLamp &p : c)
                k += (p.value == 0 ? QLatin1Char('0') : p.value == 30 ? (dimIsOn ? QLatin1Char('1') : QLatin1Char('0'))
                                                                      : QLatin1Char('1'));
            return k;
        };
        const QString firing = shown(S::cycle(S::look(S::Firing), S::Plain));
        QCOMPARE(firing, QStringLiteral("1"));
        for (S::State st : S::allStates())
            if (st != S::Firing)
                QVERIFY2(shown(S::cycle(S::look(st), S::Plain)) != firing, qPrintable(S::word(st)));
        QVERIFY(shown(S::cycle(S::look(S::NoPhone, true), S::Plain)) != firing);
    }
    // Dark is NO PHONE alone; no state asks for a dim level; no pattern channel is asked for.
    QCOMPARE(S::cycle(S::look(S::NoPhone), S::Plain), QList<S::PadLamp>({ S::PadLamp() }));
    for (S::State st : S::allStates())
        for (const S::PadLamp &p : S::cycle(S::look(st), S::Plain))
        {
            QVERIFY(p.value == 0 || p.value == 255);
            QCOMPARE(p.midiChannel, -1);
        }
    QVERIFY(!S::dialectNote(S::Plain).isEmpty());
}

void SpotterStatus_Test::theBoardsDoTheirOwnPatternsWhereTheyCan()
{
    // The APCs pulse and blink on their own MIDI channels: one message, no tick.
    const S::Look standby = S::look(S::Standby), armed = S::look(S::Armed), urgent = S::look(S::NoPhone, true);
    QVERIFY(!S::needsTick(standby, S::ApcRgb));
    QCOMPARE(S::cycle(standby, S::ApcRgb).size(), 1);
    QCOMPARE(S::padLamp(standby, S::ApcRgb).midiChannel, 10);
    QCOMPARE(S::padLamp(armed, S::ApcRgb).midiChannel, 15);
    QCOMPARE(S::padLamp(urgent, S::ApcRgb).midiChannel, 12);
    QCOMPARE(S::padLamp(S::look(S::Ready), S::ApcRgb).midiChannel, 6);
    // Two colours by turns: the console steps it, on every board.
    for (S::Dialect d : { S::ApcRgb, S::LaunchpadRgb, S::Plain })
        QVERIFY(S::needsTick(S::look(S::Refused), d));
    QCOMPARE(S::cycle(S::look(S::Refused), S::ApcRgb).size(), 4);
    // The Launchpad pulses itself; its blinks are the console's.
    QVERIFY(!S::needsTick(standby, S::LaunchpadRgb));
    QCOMPARE(S::padLamp(standby, S::LaunchpadRgb).midiChannel, 2);
    QVERIFY(S::needsTick(armed, S::LaunchpadRgb));
    QVERIFY(S::needsTick(urgent, S::LaunchpadRgb));
    QCOMPARE(S::padLamp(S::look(S::Safe), S::LaunchpadRgb).midiChannel, 0);
    // A blink stepped by the console is on and off, the colour then dark.
    const QList<S::PadLamp> blink = S::cycle(armed, S::LaunchpadRgb);
    QCOMPARE(blink.size(), 4);
    QVERIFY(blink.first().value != 0);
    QCOMPARE(blink.at(2).value, uchar(0));
    QVERIFY(!S::dialectNote(S::ApcRgb).isEmpty() && !S::dialectNote(S::LaunchpadRgb).isEmpty());
}

void SpotterStatus_Test::theBoardsAreRecognised()
{
    QCOMPARE(S::dialectFor(kMini), S::ApcRgb);
    QCOMPARE(S::dialectFor(kApc40), S::Apc40Rgb);
    QCOMPARE(S::dialectFor(kLpMk2), S::LaunchpadRgb);
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad Pro")), S::LaunchpadRgb);
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad Mini MK3")), S::LaunchpadRgb);
    // The first Launchpad has red and green only: no palette.
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad")), S::Plain);
    // H5: the P1-M's screen says the words; its panels are lit by the board (any LED, not RGB).
    QCOMPARE(S::dialectFor(QStringLiteral("iCON P1-M")), S::LabelledPanel);
    QCOMPARE(S::dialectFor(QStringLiteral("iCON P1-M"), false), S::LabelledPanel);
    QCOMPARE(S::dialectFor(QStringLiteral("PMJ Black 1")), S::Plain);
    // A single-colour key on a colour board is a plain lamp.
    QCOMPARE(S::dialectFor(kMini, false), S::Plain);
    // The APC40 mkII's solid lamp is its channel 0 (6 to 10 pulse there); the mini's is 6.
    QCOMPARE(S::padLamp(S::look(S::Ready), S::Apc40Rgb).midiChannel, 0);
    QCOMPARE(S::padLamp(S::look(S::Ready), S::ApcRgb).midiChannel, 6);
    QCOMPARE(S::padLamp(S::look(S::Standby), S::Apc40Rgb).midiChannel, 10);
    QVERIFY(S::isStatusBoard(kMini) && S::isStatusBoard(kApc40) && S::isStatusBoard(kLpMk2));
    QVERIFY(S::isStatusBoard(QStringLiteral("iCON P1-M")));
    QVERIFY(!S::isStatusBoard(QStringLiteral("PMJ Black 1")));
}

void SpotterStatus_Test::theP1mPanelLightIsOffFlashOrOn()
{
    // Mackie LEDs: velocity 0 off, 1 flash (the board's own), 127 on; the plugin halves what it is sent.
    const uchar off = 0, flash = 2, on = UCHAR_MAX;
    auto lamp = [](S::State st, bool urgent = false) { return S::padLamp(S::look(st, urgent), S::LabelledPanel); };
    QCOMPARE(lamp(S::NoPhone).value, off);
    QCOMPARE(lamp(S::NoPhone, true).value, flash);      // called and nobody answers: needs a hand
    QCOMPARE(lamp(S::Safe).value, off);
    QCOMPARE(lamp(S::Standby).value, flash);
    QCOMPARE(lamp(S::Refused).value, flash);
    QCOMPARE(lamp(S::Ready).value, on);
    QCOMPARE(lamp(S::Firing).value, on);
    QCOMPARE(lamp(S::Armed).value, on);
    QCOMPARE(lamp(S::Cut).value, off);
    // The board flashes it: never the console's tick, one entry, its own MIDI channel.
    for (S::State st : S::allStates())
    {
        QVERIFY(!S::needsTick(S::look(st, true), S::LabelledPanel));
        QCOMPARE(S::cycle(S::look(st), S::LabelledPanel).size(), 1);
        QCOMPARE(lamp(st).midiChannel, -1);
    }
    QVERIFY(S::dialectNote(S::LabelledPanel).contains(QStringLiteral("name")));
}

void SpotterStatus_Test::theColoursAreTheBoardsPalette()
{
    // The velocity is the palette entry; the MIDI plugin halves what it is sent.
    QCOMPARE(S::padLamp(S::look(S::Safe), S::ApcRgb).value, uchar(21 * 2));         // green: only ever SAFE
    QCOMPARE(S::padLamp(S::look(S::Ready), S::ApcRgb).value, uchar(13 * 2));        // yellow
    QCOMPARE(S::padLamp(S::look(S::Armed), S::ApcRgb).value, uchar(13 * 2));        // yellow
    QCOMPARE(S::padLamp(S::look(S::Firing), S::ApcRgb).value, uchar(5 * 2));        // red
    QCOMPARE(S::padLamp(S::look(S::Standby), S::ApcRgb).value, uchar(9 * 2));       // amber
    QCOMPARE(S::padLamp(S::look(S::Cut), S::ApcRgb).value, uchar(2 * 2));           // dim white
    QCOMPARE(S::padLamp(S::look(S::NoPhone), S::ApcRgb).value, uchar(0));
    // Red then white by turns.
    const QList<S::PadLamp> refused = S::cycle(S::look(S::Refused), S::ApcRgb);
    QCOMPARE(refused.at(0).value, uchar(5 * 2));
    QCOMPARE(refused.at(2).value, uchar(3 * 2));
}

QTEST_MAIN(SpotterStatus_Test)
