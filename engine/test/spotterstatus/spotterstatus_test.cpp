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
                                QStringLiteral("READY"), QStringLiteral("REFUSED"), QStringLiteral("FIRING"),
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
    for (S::Dialect d : { S::ApcRgb, S::LaunchpadRgb })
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
    // A lamp with only a level: the console steps level and blink; a few states share a look.
    QList<QList<S::PadLamp> > cycles;
    for (S::State st : S::allStates())
        cycles << S::cycle(S::look(st), S::Plain);
    QSet<QString> distinct;
    for (const QList<S::PadLamp> &c : std::as_const(cycles))
    {
        QString k;
        for (const S::PadLamp &p : c)
            k += QString::number(p.value) + QLatin1Char(',');
        distinct.insert(k);
    }
    // Eight states, seven looks: READY and ARMED are the same steady light (said in the help).
    QCOMPARE(distinct.size(), 7);
    QCOMPARE(S::cycle(S::look(S::Ready), S::Plain), S::cycle(S::look(S::Armed), S::Plain));
    // Dark is dark, and nothing else is.
    QCOMPARE(S::cycle(S::look(S::NoPhone), S::Plain), QList<S::PadLamp>({ S::PadLamp() }));
    // It never asks for a pattern channel the lamp does not have.
    for (const QList<S::PadLamp> &c : std::as_const(cycles))
        for (const S::PadLamp &p : c)
            QCOMPARE(p.midiChannel, -1);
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
    QCOMPARE(S::dialectFor(kApc40), S::ApcRgb);
    QCOMPARE(S::dialectFor(kLpMk2), S::LaunchpadRgb);
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad Pro")), S::LaunchpadRgb);
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad Mini MK3")), S::LaunchpadRgb);
    // The first Launchpad has red and green only: no palette.
    QCOMPARE(S::dialectFor(QStringLiteral("Novation Launchpad")), S::Plain);
    QCOMPARE(S::dialectFor(QStringLiteral("iCON P1-M")), S::Plain);
    QCOMPARE(S::dialectFor(QStringLiteral("PMJ Black 1")), S::Plain);
    // A single-colour key on a colour board is a plain lamp.
    QCOMPARE(S::dialectFor(kMini, false), S::Plain);
    QVERIFY(S::isStatusBoard(kMini) && S::isStatusBoard(kApc40) && S::isStatusBoard(kLpMk2));
    QVERIFY(!S::isStatusBoard(QStringLiteral("iCON P1-M")));
}

void SpotterStatus_Test::theColoursAreTheBoardsPalette()
{
    // The velocity is the palette entry; the MIDI plugin halves what it is sent.
    QCOMPARE(S::padLamp(S::look(S::Safe), S::ApcRgb).value, uchar(45 * 2));         // blue
    QCOMPARE(S::padLamp(S::look(S::Ready), S::ApcRgb).value, uchar(21 * 2));        // green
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
