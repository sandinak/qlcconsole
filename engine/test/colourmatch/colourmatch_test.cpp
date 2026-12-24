/*
  Q Light Controller Plus - Unit test
  colourmatch_test.cpp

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

#include <QBuffer>
#include <QMap>
#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "colourmatch_test.h"
#include "colourmatch.h"
#include "gellibrary.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "scenevalue.h"
#include "fixture.h"
#include "doc.h"

namespace
{
/* The chromaticity a mix of emitter levels makes (the same emitter model
   the match uses): what an observer would measure. */
ColourMatch::XY mixXy(const QVector<double> &levels)
{
    double X = 0, Y = 0, Z = 0;
    for (int e = 0; e < ColourMatch::EmitterCount; ++e)
    {
        const double l = levels.value(e);
        if (l <= 0)
            continue;
        const ColourMatch::XY p = ColourMatch::emitterXy(ColourMatch::Emitter(e));
        const double y = ColourMatch::emitterLumens(ColourMatch::Emitter(e)) * l;
        X += p.x / p.y * y;
        Y += y;
        Z += (1 - p.x - p.y) / p.y * y;
    }
    ColourMatch::XY out;
    const double s = X + Y + Z;
    if (s > 0)
    {
        out.x = X / s;
        out.y = Y / s;
    }
    return out;
}

unsigned maskOf(std::initializer_list<ColourMatch::Emitter> es)
{
    unsigned m = 0;
    for (ColourMatch::Emitter e : es)
        m |= 1u << e;
    return m;
}

/* A one-head LED par with the given emitters, in that channel order. */
struct Par
{
    QLCFixtureDef def;
    QLCFixtureMode *mode = nullptr;
    Fixture *fixture = nullptr;

    Par(Doc &doc, const QList<QLCChannel::Preset> &presets)
    {
        def.setManufacturer("Test");
        def.setModel("Par");
        mode = new QLCFixtureMode(&def);
        mode->setName("mode");
        for (int i = 0; i < presets.size(); ++i)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("ch%1").arg(i));
            ch->setPreset(presets.at(i));
            def.addChannel(ch);
            mode->insertChannel(ch, i);
        }
        QLCFixtureHead head;
        for (int i = 0; i < presets.size(); ++i)
            head.addChannel(i);
        mode->insertHead(-1, head);
        def.addMode(mode);
        fixture = new Fixture(&doc);
        fixture->setFixtureDefinition(&def, mode);
        doc.addFixture(fixture);
    }
    ~Par()
    {
        if (fixture != nullptr)
            fixture->setFixtureDefinition(nullptr, nullptr);    // def is ours
    }
};

QMap<quint32, int> byChannel(const QList<SceneValue> &vals)
{
    QMap<quint32, int> m;
    for (const SceneValue &v : vals)
        m[v.channel] = v.value;
    return m;
}
} // namespace

void ColourMatch_Test::kelvinIsOnTheBlackBodyLine()
{
    // Published Planckian points (CIE 1931).
    const ColourMatch::XY k6500 = ColourMatch::kelvinToXy(6500);
    QVERIFY(qAbs(k6500.x - 0.3135) < 0.002 && qAbs(k6500.y - 0.3237) < 0.002);
    const ColourMatch::XY k3200 = ColourMatch::kelvinToXy(3200);
    QVERIFY(qAbs(k3200.x - 0.4234) < 0.002 && qAbs(k3200.y - 0.3990) < 0.002);
    const ColourMatch::XY k2700 = ColourMatch::kelvinToXy(2700);
    QVERIFY(qAbs(k2700.x - 0.4599) < 0.002 && qAbs(k2700.y - 0.4106) < 0.002);
    // And back, near enough to say "about 3200 K".
    for (int k : { 2700, 3200, 4300, 5600, 6500 })
        QVERIFY2(qAbs(ColourMatch::xyToKelvin(ColourMatch::kelvinToXy(k)) - k) < k / 50,
                 qPrintable(QString::number(k)));
    // Warmer is redder on screen.
    const QColor warm = ColourMatch::xyToRgb(ColourMatch::kelvinToXy(2700));
    const QColor cool = ColourMatch::xyToRgb(ColourMatch::kelvinToXy(9000));
    QVERIFY(warm.red() > warm.blue());
    QVERIFY(cool.blue() > cool.red());
}

void ColourMatch_Test::theBooksHaveTheCommonGels()
{
    QVERIFY(GelLibrary::all().size() > 900);
    struct { const char *code, *name; } known[] = {
        { "L201", "Full C.T. Blue" }, { "L106", "Primary Red" }, { "R80", "Primary Blue" },
        { "R02", "Bastard Amber" }, { "R33", "No Color Pink" }, { "E201", "Full CT Blue" },
        { "G480", "Medium Yellow" } };
    for (const auto &k : known)
    {
        const GelLibrary::Gel g = GelLibrary::find(k.code);
        QVERIFY2(g.isValid(), k.code);
        QCOMPARE(g.name, QString(k.name));
        QVERIFY(g.swatch().isValid());
    }
    // Full CTB over tungsten is a daylight white: about 5500 K.
    const GelLibrary::Gel ctb = GelLibrary::find("L201");
    ColourMatch::XY p;
    p.x = ctb.x;
    p.y = ctb.y;
    QVERIFY(qAbs(ColourMatch::xyToKelvin(p) - 5600) < 500);
    // Book order: Lee first.
    QCOMPARE(GelLibrary::all().first().brand, QString("Lee"));
}

void ColourMatch_Test::aGelIsFoundHoweverItIsTyped()
{
    for (const char *typed : { "L201", "l201", "L 201", "Lee 201", "lee201", "LEE-201" })
        QVERIFY2(GelLibrary::find(typed).code == "L201", typed);
    for (const char *typed : { "R80", "r 80", "Rosco 80", "Roscolux 80" })
        QVERIFY2(GelLibrary::find(typed).code == "R80", typed);
    // A leading zero is optional either way.
    QCOMPARE(GelLibrary::find("R2").code, QString("R02"));
    QCOMPARE(GelLibrary::find("Lee 79").code, QString("L079"));
    QCOMPARE(GelLibrary::find("GAM 480").code, QString("G480"));
    QCOMPARE(GelLibrary::find("E-Colour 201").code, QString("E201"));
    // Not a gel.
    for (const char *typed : { "", "Red", "dimmer 45", "X201", "L", "201", "R80 blue" })
        QVERIFY2(!GelLibrary::find(typed).isValid(), typed);
    // Search by name and by number.
    QVERIFY(!GelLibrary::search("lavender").isEmpty());
    QCOMPARE(GelLibrary::search("L201").first().code, QString("L201"));
}

void ColourMatch_Test::sourcesParse()
{
    QString canonical, label;
    QVERIFY(ColourMatch::parseSource("3200K", &canonical, &label).isValid());
    QCOMPARE(canonical, QString("3200K"));
    QCOMPARE(label, QString("3200 K"));
    QVERIFY(ColourMatch::parseSource("5600 k", &canonical).isValid());
    QCOMPARE(canonical, QString("5600K"));
    QVERIFY(ColourMatch::parseSource("Lee 201", &canonical, &label).isValid());
    QCOMPARE(canonical, QString("L201"));
    QCOMPARE(label, QString("L201 Full C.T. Blue"));
    QVERIFY(!ColourMatch::parseSource("900K").isValid());       // off the line
    QVERIFY(!ColourMatch::parseSource("3200").isValid());       // no K: not a temperature
    QVERIFY(!ColourMatch::parseSource("Blue").isValid());
}

void ColourMatch_Test::rgbAloneIsTheScreensColour()
{
    // RGB emitters are the sRGB primaries: D65 white is all three at full,
    // and any sRGB colour's own chromaticity comes back as that colour.
    const unsigned rgb = maskOf({ ColourMatch::Red, ColourMatch::Green, ColourMatch::Blue });
    const QVector<double> white = ColourMatch::solve(rgb, ColourMatch::rgbToXy(QColor(255, 255, 255)));
    QVERIFY(qAbs(white[ColourMatch::Red] - 1) < 0.01 && qAbs(white[ColourMatch::Green] - 1) < 0.01
            && qAbs(white[ColourMatch::Blue] - 1) < 0.01);
    for (const QColor &c : { QColor(255, 128, 0), QColor(40, 90, 255), QColor(255, 0, 128) })
    {
        const QColor back = ColourMatch::xyToRgb(ColourMatch::rgbToXy(c));
        QVERIFY2(qAbs(back.red() - c.red()) <= 2 && qAbs(back.green() - c.green()) <= 2
                 && qAbs(back.blue() - c.blue()) <= 2, qPrintable(c.name() + " " + back.name()));
    }
}

void ColourMatch_Test::eachHeadMatchesTheTargetWithItsOwnEmitters_data()
{
    QTest::addColumn<uint>("mask");
    QTest::addColumn<QString>("source");
    const uint rgb = maskOf({ ColourMatch::Red, ColourMatch::Green, ColourMatch::Blue });
    const uint rgbw = rgb | maskOf({ ColourMatch::White });
    const uint rgba = rgb | maskOf({ ColourMatch::Amber });
    const uint rgbaw = rgbw | maskOf({ ColourMatch::Amber });
    const uint rgbal = rgba | maskOf({ ColourMatch::Lime });
    const uint six = rgbaw | maskOf({ ColourMatch::Cyan, ColourMatch::Indigo });
    for (const char *src : { "3200K", "5600K", "L201", "R02", "R33", "L136" })
    {
        QTest::newRow(qPrintable(QString("RGB %1").arg(src))) << rgb << src;
        QTest::newRow(qPrintable(QString("RGBW %1").arg(src))) << rgbw << src;
        QTest::newRow(qPrintable(QString("RGBA %1").arg(src))) << rgba << src;
        QTest::newRow(qPrintable(QString("RGBAW %1").arg(src))) << rgbaw << src;
        QTest::newRow(qPrintable(QString("RGBAL %1").arg(src))) << rgbal << src;
        QTest::newRow(qPrintable(QString("RGBAW+CI %1").arg(src))) << six << src;
    }
}

void ColourMatch_Test::eachHeadMatchesTheTargetWithItsOwnEmitters()
{
    QFETCH(uint, mask);
    QFETCH(QString, source);
    const ColourMatch::XY target = ColourMatch::parseSource(source);
    QVERIFY(target.isValid());
    const QVector<double> l = ColourMatch::solve(mask, target);
    QCOMPARE(l.size(), int(ColourMatch::EmitterCount));
    double top = 0;
    for (int e = 0; e < ColourMatch::EmitterCount; ++e)
    {
        QVERIFY(l[e] >= 0 && l[e] <= 1);
        if (!(mask & (1u << e)))
            QCOMPARE(l[e], 0.0);        // never an emitter it hasn't
        top = qMax(top, l[e]);
    }
    QVERIFY2(top > 0.99, "as bright as the head can make it");
    const ColourMatch::XY got = mixXy(l);
    // These targets are all inside an RGB par's colours: matched exactly.
    QVERIFY2(qAbs(got.x - target.x) < 0.003 && qAbs(got.y - target.y) < 0.003,
             qPrintable(QString("want %1,%2 got %3,%4").arg(target.x).arg(target.y).arg(got.x).arg(got.y)));
}

void ColourMatch_Test::anRgbaParUsesItsAmberForAWarmWhite()
{
    const unsigned rgba = maskOf({ ColourMatch::Red, ColourMatch::Green, ColourMatch::Blue, ColourMatch::Amber });
    const QVector<double> warm = ColourMatch::solve(rgba, ColourMatch::kelvinToXy(3200));
    QVERIFY(warm[ColourMatch::Amber] > 0.5);
    const unsigned rgbw = maskOf({ ColourMatch::Red, ColourMatch::Green, ColourMatch::Blue, ColourMatch::White });
    const QVector<double> day = ColourMatch::solve(rgbw, ColourMatch::kelvinToXy(5600));
    QVERIFY(day[ColourMatch::White] > 0.99);     // a white near its own: the white LED carries it
}

void ColourMatch_Test::aColourTheLedsCantMakeKeepsItsHue()
{
    // Rosco 80 is a deeper blue than an RGB par's blue-green edge: it
    // comes out blue, as bright as can be, never black.
    const unsigned rgb = maskOf({ ColourMatch::Red, ColourMatch::Green, ColourMatch::Blue });
    const QVector<double> l = ColourMatch::solve(rgb, ColourMatch::parseSource("R80"));
    QVERIFY(l[ColourMatch::Blue] > 0.99);
    QVERIFY(l[ColourMatch::Red] < 0.1);
    QVERIFY(l[ColourMatch::Green] < l[ColourMatch::Blue]);

    // Lee 106 is a redder red than the LEDs': the reddest they make on the
    // way to it, red at full, not a washed-out pink.
    const ColourMatch::XY want = ColourMatch::parseSource("L106");
    const QVector<double> red = ColourMatch::solve(rgb, want);
    QVERIFY(red[ColourMatch::Red] > 0.99);
    QVERIFY(red[ColourMatch::Green] < 0.1 && red[ColourMatch::Blue] < 0.1);
    const ColourMatch::XY got = mixXy(red);
    QVERIFY2(got.x > 0.59, qPrintable(QString::number(got.x)));
}

void ColourMatch_Test::aGelLookLightsAnRgbwParsWhite()
{
    Doc doc(this);
    Par par(doc, { QLCChannel::IntensityRed, QLCChannel::IntensityGreen, QLCChannel::IntensityBlue,
                   QLCChannel::IntensityWhite, QLCChannel::IntensityAmber, QLCChannel::IntensityUV });
    QLCPalette look(QLCPalette::Color);
    look.setValue(QLCPalette::colorToString(ColourMatch::xyToRgb(ColourMatch::kelvinToXy(3200)), QColor(Qt::black)));
    look.setColourSource("3200K");
    const QMap<quint32, int> v = byChannel(look.valuesFromFixtures(&doc, { par.fixture->id() }));
    const QVector<double> want = ColourMatch::solve(ColourMatch::emitterMask(par.fixture, 0),
                                                    ColourMatch::kelvinToXy(3200));
    QCOMPARE(v.value(0), qRound(want[ColourMatch::Red] * 255));
    QCOMPARE(v.value(1), qRound(want[ColourMatch::Green] * 255));
    QCOMPARE(v.value(2), qRound(want[ColourMatch::Blue] * 255));
    QCOMPARE(v.value(3), qRound(want[ColourMatch::White] * 255));
    QCOMPARE(v.value(4), qRound(want[ColourMatch::Amber] * 255));
    QVERIFY(v.value(4) > 0);           // its amber, which a plain colour leaves dark
    QVERIFY(v.contains(5));
    QCOMPARE(v.value(5), 0);           // UV is no part of a white
}

void ColourMatch_Test::aGelLookLeavesAWhiteOnlyHeadAsBefore()
{
    // A single white emitter can't mix: it is lit as a plain colour lights it.
    Doc doc(this);
    Par par(doc, { QLCChannel::IntensityWhite });
    const QColor red = ColourMatch::xyToRgb(ColourMatch::parseSource("L106"));
    QLCPalette plain(QLCPalette::Color);
    plain.setValue(QLCPalette::colorToString(red, QColor(Qt::black)));
    QLCPalette gel(QLCPalette::Color);
    gel.setValue(QLCPalette::colorToString(red, QColor(Qt::black)));
    gel.setColourSource("L106");
    QCOMPARE(byChannel(gel.valuesFromFixtures(&doc, { par.fixture->id() })),
             byChannel(plain.valuesFromFixtures(&doc, { par.fixture->id() })));
}

void ColourMatch_Test::aLookWithoutAGelIsUnchanged()
{
    // No source: the RGBW par gets the colour as it always did (white
    // pulled out of RGB), so no show plays differently after an update.
    Doc doc(this);
    Par par(doc, { QLCChannel::IntensityRed, QLCChannel::IntensityGreen, QLCChannel::IntensityBlue,
                   QLCChannel::IntensityWhite });
    QLCPalette look(QLCPalette::Color);
    look.setValue("#ffc080");
    const QMap<quint32, int> v = byChannel(look.valuesFromFixtures(&doc, { par.fixture->id() }));
    QCOMPARE(v.value(3), 0x80);
    QCOMPARE(v.value(0), 0xff - 0x80);
    QCOMPARE(v.value(1), 0xc0 - 0x80);
    QCOMPARE(v.value(2), 0);
}

void ColourMatch_Test::theGelIsSavedAndCopied()
{
    Doc doc(this);
    QLCPalette look(QLCPalette::Color);
    look.setName("L201 Full C.T. Blue");
    look.setValue(QLCPalette::colorToString(ColourMatch::xyToRgb(ColourMatch::parseSource("L201")), QColor(Qt::black)));
    look.setColourSource("L201");

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    QVERIFY(look.saveXML(&w));
    buffer.close();
    QVERIFY(buffer.data().contains("ColourSource=\"L201\""));

    buffer.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&buffer);
    r.readNextStartElement();
    QLCPalette loaded(QLCPalette::Color);
    QVERIFY(loaded.loadXML(r));
    QCOMPARE(loaded.colourSource(), QString("L201"));
    QCOMPARE(loaded.rgbValue(), look.rgbValue());

    QLCPalette *copy = look.createCopy();
    QCOMPARE(copy->colourSource(), QString("L201"));
    delete copy;
}

QTEST_MAIN(ColourMatch_Test)
