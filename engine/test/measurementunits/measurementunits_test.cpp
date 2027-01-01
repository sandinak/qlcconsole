/*
  Q Light Controller Plus - Unit tests
  measurementunits_test.cpp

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

#include <cmath>
#include <QSettings>
#include <QtTest>

#include "measurementunits_test.h"
#include "measurementunits.h"
#include "qlcfile.h"

typedef MeasurementUnits MU;
Q_DECLARE_METATYPE(MeasurementUnits::LengthUnit)
Q_DECLARE_METATYPE(MeasurementUnits::WeightUnit)

void MeasurementUnits_Test::initTestCase()
{
    // Never the person's own settings.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void MeasurementUnits_Test::parseLength_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<MU::LengthUnit>("bare");
    QTest::addColumn<double>("mm");

    QTest::newRow("7.5\"")       << "7.5\""       << MU::Millimetres << 190.5;
    QTest::newRow("7.5 in")      << "7.5 in"      << MU::Millimetres << 190.5;
    QTest::newRow("7.5in")       << "7.5in"       << MU::Millimetres << 190.5;
    QTest::newRow("7.5 inches")  << "7.5 inches"  << MU::Millimetres << 190.5;
    QTest::newRow("7.5 IN.")     << " 7.5 IN. "   << MU::Millimetres << 190.5;
    QTest::newRow("7.5''")       << "7.5''"       << MU::Millimetres << 190.5;
    QTest::newRow("7.5 prime")   << QString("7.5") + QChar(0x2033) << MU::Millimetres << 190.5;
    QTest::newRow("0.625'")      << "0.625'"      << MU::Millimetres << 190.5;
    QTest::newRow("0.625 ft")    << "0.625 ft"    << MU::Millimetres << 190.5;
    QTest::newRow("6' 3\"")      << "6' 3\""      << MU::Millimetres << 1905.0;
    QTest::newRow("6'3\"")       << "6'3\""       << MU::Millimetres << 1905.0;
    QTest::newRow("6'3")         << "6'3"         << MU::Millimetres << 1905.0;
    QTest::newRow("6 ft 3 in")   << "6 ft 3 in"   << MU::Millimetres << 1905.0;
    QTest::newRow("6 feet 3")    << "6 feet 3"    << MU::Millimetres << 1905.0;
    QTest::newRow("190.5mm")     << "190.5mm"     << MU::Inches      << 190.5;
    QTest::newRow("19.05 cm")    << "19.05 cm"    << MU::Inches      << 190.5;
    QTest::newRow("0.19 m")      << "0.19 m"      << MU::Inches      << 190.0;
    QTest::newRow("1 m 20 cm")   << "1 m 20 cm"   << MU::Inches      << 1200.0;
    QTest::newRow("7,5 in")      << "7,5 in"      << MU::Millimetres << 190.5;
    QTest::newRow(".5 in")       << ".5 in"       << MU::Millimetres << 12.7;
    QTest::newRow("bare mm")     << "190"         << MU::Millimetres << 190.0;
    QTest::newRow("bare cm")     << "19"          << MU::Centimetres << 190.0;
    QTest::newRow("bare m")      << "0.19"        << MU::Metres      << 190.0;
    QTest::newRow("bare in")     << "7.5"         << MU::Inches      << 190.5;
    QTest::newRow("bare ft")     << "0.625"       << MU::Feet        << 190.5;
    QTest::newRow("empty")       << "  "          << MU::Inches      << 0.0;
    QTest::newRow("zero")        << "0"           << MU::Inches      << 0.0;
    // A tape measure's fractions, as well as decimals.
    QTest::newRow("3' 11 1/4\"") << "3' 11 1/4\"" << MU::Millimetres << 47.25 * 25.4;
    QTest::newRow("11 1/4\"")    << "11 1/4\""    << MU::Millimetres << 285.75;
    QTest::newRow("11-1/4\"")    << "11-1/4\""    << MU::Millimetres << 285.75;
    QTest::newRow("3/8\"")       << "3/8\""       << MU::Millimetres << 9.525;
    QTest::newRow("7' 10 1/2\"") << "7' 10 1/2\"" << MU::Millimetres << 94.5 * 25.4;
    QTest::newRow("6'3 1/2")     << "6'3 1/2"     << MU::Millimetres << 75.5 * 25.4;
    QTest::newRow("bare 7 1/2")  << "7 1/2"       << MU::Inches      << 190.5;
    QTest::newRow("half sign")   << QString("7") + QChar(0x00BD) + "\"" << MU::Millimetres << 190.5;
    QTest::newRow("1/2 ft")      << "1/2 ft"      << MU::Millimetres << 152.4;
}

void MeasurementUnits_Test::parseLength()
{
    QFETCH(QString, text);
    QFETCH(MU::LengthUnit, bare);
    QFETCH(double, mm);

    bool ok = false;
    const double v = MU::parseLength(text, bare, &ok);
    QVERIFY(ok);
    QVERIFY2(qAbs(v - mm) < 1e-9, qPrintable(QString::number(v, 'g', 12)));
}

void MeasurementUnits_Test::parseLengthInvalid_data()
{
    QTest::addColumn<QString>("text");
    QTest::newRow("word")         << "wide";
    QTest::newRow("unknown unit") << "7.5 yd";
    QTest::newRow("weight unit")  << "12 kg";
    QTest::newRow("negative")     << "-5 mm";
    QTest::newRow("thousands")    << "1,200 mm";
    QTest::newRow("two bare")     << "6 3";
    QTest::newRow("bare first")   << "3 6'";
    QTest::newRow("bare after in")<< "3\" 4";
    QTest::newRow("trailing junk")<< "7.5 in x";
    QTest::newRow("unit only")    << "in";
}

void MeasurementUnits_Test::parseLengthInvalid()
{
    QFETCH(QString, text);
    bool ok = true;
    MU::parseLength(text, MU::Millimetres, &ok);
    QVERIFY(!ok);
}

void MeasurementUnits_Test::parseWeight_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<MU::WeightUnit>("bare");
    QTest::addColumn<double>("kg");

    QTest::newRow("12 kg")     << "12 kg"     << MU::Pounds    << 12.0;
    QTest::newRow("12kg")      << "12kg"      << MU::Pounds    << 12.0;
    QTest::newRow("26.5 lb")   << "26.5 lb"   << MU::Kilograms << 26.5 * 0.45359237;
    QTest::newRow("26.5 lbs")  << "26.5 lbs"  << MU::Kilograms << 26.5 * 0.45359237;
    QTest::newRow("400 g")     << "400 g"     << MU::Pounds    << 0.4;
    QTest::newRow("5 lb 4 oz") << "5 lb 4 oz" << MU::Kilograms << 5.25 * 0.45359237;
    QTest::newRow("5 lb 4")    << "5 lb 4"    << MU::Kilograms << 5.25 * 0.45359237;
    QTest::newRow("bare kg")   << "12.5"      << MU::Kilograms << 12.5;
    QTest::newRow("bare lb")   << "10"        << MU::Pounds    << 4.5359237;
    QTest::newRow("empty")     << ""          << MU::Pounds    << 0.0;
}

void MeasurementUnits_Test::parseWeight()
{
    QFETCH(QString, text);
    QFETCH(MU::WeightUnit, bare);
    QFETCH(double, kg);

    bool ok = false;
    const double v = MU::parseWeight(text, bare, &ok);
    QVERIFY(ok);
    QVERIFY2(qAbs(v - kg) < 1e-9, qPrintable(QString::number(v, 'g', 12)));
}

void MeasurementUnits_Test::parseWeightInvalid_data()
{
    QTest::addColumn<QString>("text");
    QTest::newRow("length unit") << "7 in";
    QTest::newRow("unknown")     << "3 stone";
    QTest::newRow("negative")    << "-1 kg";
    QTest::newRow("junk")        << "heavy";
}

void MeasurementUnits_Test::parseWeightInvalid()
{
    QFETCH(QString, text);
    bool ok = true;
    MU::parseWeight(text, MU::Kilograms, &ok);
    QVERIFY(!ok);
}

/* A damaged show's length: not a number, or more millimetres than are kept.
   Shown somehow, and the app goes on. */
void MeasurementUnits_Test::aDamagedLengthIsStillShown()
{
    for (MU::LengthUnit u : { MU::Millimetres, MU::Centimetres, MU::Metres, MU::Inches, MU::Feet })
    {
        for (double none : { qQNaN(), qInf(), 1.0e300, 1.0e18 })
        {
            QCOMPARE(MU::formatLength(none, u), QStringLiteral("\u2014"));
            QCOMPARE(MU::formatLength(-none, u), QStringLiteral("\u2014"));
        }
        // Past what is kept, but a number: the most that is.
        QCOMPARE(MU::formatLength(5.0e9, u), MU::formatLength(2.0e9, u));
        QCOMPARE(MU::formatLength(-5.0e9, u), QLatin1Char('-') + MU::formatLength(2.0e9, u));
    }
    QCOMPARE(MU::toStoredMm(qQNaN()), 0);
    QCOMPARE(MU::toStoredMm(1.0e300), 2000000000);
    QCOMPARE(MU::toStoredMm(-qInf()), -2000000000);
}

void MeasurementUnits_Test::formatLength_data()
{
    QTest::addColumn<double>("mm");
    QTest::addColumn<MU::LengthUnit>("unit");
    QTest::addColumn<QString>("text");

    // Exactly what was typed, before it's stored. Feet and inches read
    // like a tape measure: the nearest 1/8", the fraction reduced.
    QTest::newRow("190.5 in")   << 190.5  << MU::Inches      << "7 1/2\"";
    QTest::newRow("190.5 mm")   << 190.5  << MU::Millimetres << "190.5 mm";
    QTest::newRow("190.5 cm")   << 190.5  << MU::Centimetres << "19.05 cm";
    QTest::newRow("190.5 m")    << 190.5  << MU::Metres      << "0.1905 m";
    QTest::newRow("190.5 ft")   << 190.5  << MU::Feet        << "7 1/2\"";
    QTest::newRow("1905 ft")    << 1905.0 << MU::Feet        << "6' 3\"";
    QTest::newRow("1828.8 ft")  << 1828.8 << MU::Feet        << "6'";
    // Whole millimetres, as a file holds them: the fewest decimals that
    // still mean that millimetre.
    QTest::newRow("191 in")     << 191.0  << MU::Inches      << "7 1/2\"";
    QTest::newRow("190 in")     << 190.0  << MU::Inches      << "7 1/2\"";
    QTest::newRow("254 in")     << 254.0  << MU::Inches      << "10\"";
    QTest::newRow("15 3/4 in")  << 400.05 << MU::Inches      << "15 3/4\"";
    QTest::newRow("191 mm")     << 191.0  << MU::Millimetres << "191 mm";
    QTest::newRow("191 cm")     << 191.0  << MU::Centimetres << "19.1 cm";
    QTest::newRow("191 m")      << 191.0  << MU::Metres      << "0.191 m";
    QTest::newRow("1905 whole ft") << 1905.0 << MU::Feet     << "6' 3\"";
    QTest::newRow("400 ft")     << 400.0  << MU::Feet        << "1' 3 3/4\"";
    QTest::newRow("8191 ft")    << 8191.0 << MU::Feet        << "26' 10 1/2\"";
    QTest::newRow("8192 ft")    << 8192.0 << MU::Feet        << "26' 10 1/2\"";
    QTest::newRow("8190 ft")    << 8190.0 << MU::Feet        << "26' 10 1/2\"";
    QTest::newRow("1' 4\"")     << 406.4  << MU::Feet        << "1' 4\"";
    QTest::newRow("3' 11 1/4\"") << 1200.15 << MU::Feet      << "3' 11 1/4\"";
    QTest::newRow("7' 10 1/2\"") << 2400.3 << MU::Feet       << "7' 10 1/2\"";
    QTest::newRow("26' 3\"")    << 8001.0 << MU::Feet        << "26' 3\"";
    QTest::newRow("6' 0 1/8")   << 1832.0 << MU::Feet        << "6' 1/8\"";
    QTest::newRow("3/8\"")      << 9.525  << MU::Feet        << "3/8\"";
    QTest::newRow("2/8 is 1/4") << 6.35   << MU::Feet        << "1/4\"";
    QTest::newRow("6/8 is 3/4") << 19.05  << MU::Feet        << "3/4\"";
    // Halfway and beyond rounds up to the next eighth, under it down.
    QTest::newRow("over 1/16")  << 27.0   << MU::Feet        << "1 1/8\"";
    QTest::newRow("under 1/16") << 26.9   << MU::Feet        << "1\"";
    QTest::newRow("to 1'")      << 304.0  << MU::Feet        << "1'";
    QTest::newRow("0 in")       << 0.0    << MU::Inches      << "0\"";
    QTest::newRow("0 mm")       << 0.0    << MU::Millimetres << "0 mm";
    QTest::newRow("0 ft")       << 0.0    << MU::Feet        << "0\"";
    QTest::newRow("190.33 mm")  << 190.33 << MU::Millimetres << "190.3 mm";
    for (const MU::LengthUnit unit : { MU::Feet, MU::Inches, MU::Metres, MU::Millimetres })
        for (const double none : { double(NAN), double(INFINITY), double(-INFINITY), 1e300 })
            QTest::addRow("no length %g in %d", none, int(unit)) << none << unit << QStringLiteral("\u2014");
}

void MeasurementUnits_Test::formatLength()
{
    QFETCH(double, mm);
    QFETCH(MU::LengthUnit, unit);
    QFETCH(QString, text);
    QCOMPARE(MU::formatLength(mm, unit), text);
}

void MeasurementUnits_Test::formatWeight_data()
{
    QTest::addColumn<double>("kg");
    QTest::addColumn<MU::WeightUnit>("unit");
    QTest::addColumn<QString>("text");

    QTest::newRow("12 kg")      << 12.0                 << MU::Kilograms << "12 kg";
    QTest::newRow("0.4 kg")     << 0.4                  << MU::Kilograms << "0.4 kg";
    QTest::newRow("26.5 lb")    << 26.5 * 0.45359237    << MU::Pounds    << "26.5 lb";
    QTest::newRow("as saved")   << 12.0202              << MU::Pounds    << "26.5 lb";
    QTest::newRow("12 kg in lb")<< 12.0                 << MU::Pounds    << "26.46 lb";
    QTest::newRow("26.5lb kg")  << 26.5 * 0.45359237    << MU::Kilograms << "12.02 kg";
    QTest::newRow("0")          << 0.0                  << MU::Pounds    << "0 lb";
}

void MeasurementUnits_Test::formatWeight()
{
    QFETCH(double, kg);
    QFETCH(MU::WeightUnit, unit);
    QFETCH(QString, text);
    QCOMPARE(MU::formatWeight(kg, unit), text);
}

void MeasurementUnits_Test::roundTripStoredMm()
{
    for (MU::LengthUnit u : { MU::Millimetres, MU::Centimetres, MU::Metres,
                              MU::Inches, MU::Feet })
    {
        for (int mm = 0; mm <= 9999; mm++)
        {
            const QString shown = MU::formatLength(mm, u);
            bool ok = false;
            const double back = MU::parseLength(shown, u, &ok);
            QVERIFY2(ok, qPrintable(shown));
            if (MU::isImperial(u))
            {
                /* To the nearest 1/8": within half an eighth, and what comes
                   back reads the same again. */
                QVERIFY2(qAbs(back - mm) <= 25.4 / 16.0 + 1e-9,
                         qPrintable(QString("%1 mm -> %2 -> %3").arg(mm).arg(shown).arg(back)));
                QCOMPARE(MU::formatLength(back, u), shown);
                continue;
            }
            QVERIFY2(MU::toStoredMm(back) == mm,
                     qPrintable(QString("%1 mm -> %2 -> %3").arg(mm).arg(shown).arg(back)));
        }
    }
}

void MeasurementUnits_Test::roundTripWeight()
{
    // Shown, then parsed again, is within the display's own precision.
    for (MU::WeightUnit u : { MU::Kilograms, MU::Pounds })
    {
        for (int g = 0; g <= 100000; g += 37)
        {
            const double kg = g / 1000.0;
            const QString shown = MU::formatWeight(kg, u);
            bool ok = false;
            const double back = MU::parseWeight(shown, u, &ok);
            QVERIFY2(ok, qPrintable(shown));
            QVERIFY2(qAbs(back - kg) <= 0.005 * MU::kgPer(u) + 1e-9, qPrintable(shown));
        }
    }
}

void MeasurementUnits_Test::speed()
{
    QCOMPARE(MU::formatSpeed(1.8288, MU::Feet), QString("6 ft/s"));
    QCOMPARE(MU::formatSpeed(1.8288, MU::Inches), QString("6 ft/s"));
    QCOMPARE(MU::formatSpeed(1.8288, MU::Metres), QString("1.83 m/s"));
    QCOMPARE(MU::formatSpeed(1.8288, MU::Millimetres), QString("1.83 m/s"));
    QCOMPARE(MU::formatSpeed(2.0, MU::Feet), QString("6.6 ft/s"));
    QCOMPARE(MU::speedSymbol(MU::Centimetres), QString("m/s"));
    bool ok = false;
    // A bare number is in the unit's speed; any length a second is taken.
    QVERIFY(qAbs(MU::parseSpeed("6", MU::Feet, &ok) - 1.8288) < 1e-6 && ok);
    QVERIFY(qAbs(MU::parseSpeed("6 ft/s", MU::Metres, &ok) - 1.8288) < 1e-6 && ok);
    QVERIFY(qAbs(MU::parseSpeed("1.8 m/s", MU::Feet, &ok) - 1.8) < 1e-6 && ok);
    QVERIFY(qAbs(MU::parseSpeed("180 cm", MU::Feet, &ok) - 1.8) < 1e-6 && ok);
    QVERIFY(qAbs(MU::parseSpeed("2", MU::Centimetres, &ok) - 2.0) < 1e-6 && ok);
    QVERIFY(qAbs(MU::parseSpeed("6' per second", MU::Metres, &ok) - 1.8288) < 1e-6 && ok);
    MU::parseSpeed("fast", MU::Feet, &ok);
    QVERIFY(!ok);
    // What it shows, it reads back.
    for (double v : { 0.15, 1.8288, 3.0, 6.0 })
        for (MU::LengthUnit u : { MU::Feet, MU::Metres })
        {
            const double back = MU::parseSpeed(MU::formatSpeed(v, u), u, &ok);
            QVERIFY(ok);
            QVERIFY2(qAbs(back - v) < (u == MU::Feet ? 0.016 : 0.006), qPrintable(MU::formatSpeed(v, u)));
        }
}

void MeasurementUnits_Test::storedMm()
{
    QCOMPARE(MU::toStoredMm(190.5), 191);      // 7.5": halves go up
    QCOMPARE(MU::toStoredMm(190.4999999), 191); // float noise of a sum
    QCOMPARE(MU::toStoredMm(190.49), 190);
    QCOMPARE(MU::toStoredMm(0.0), 0);
    bool ok = false;
    QCOMPARE(MU::toStoredMm(MU::parseLength("7.5\"", MU::Inches, &ok)), 191);
    QCOMPARE(MU::formatLength(191, MU::Inches), QString("7 1/2\""));
    // An eighth typed is stored to the whole millimetre as before.
    QCOMPARE(MU::toStoredMm(MU::parseLength("3' 11 1/4\"", MU::Feet, &ok)), 1200);
}

void MeasurementUnits_Test::preference()
{
    QCOMPARE(MU::preferredLength(), MU::Feet);   // never set: feet and inches, the product's default
    QCOMPARE(MU::formatLength(1905.0, MU::preferredLength()), QString("6' 3\""));
    MU::setPreferredLength(MU::Inches);
    QCOMPARE(MU::preferredLength(), MU::Inches);
    QCOMPARE(MU::weightUnitFor(MU::Inches), MU::Pounds);
    QCOMPARE(MU::weightUnitFor(MU::Feet), MU::Pounds);
    QCOMPARE(MU::weightUnitFor(MU::Centimetres), MU::Kilograms);
    MU::setPreferredLength(MU::Feet);
    QCOMPARE(MU::preferredLength(), MU::Feet);

    // Stored by key in qlcconsole's own settings, which the fixture editor
    // reads too.
    QSettings s(QSettings::defaultFormat(), QSettings::UserScope,
                QLCFile::settingsOrganisation(), QStringLiteral("qlcconsole"));
    QCOMPARE(s.value(MU::settingsKey()).toString(), QString("ft"));
    s.setValue(MU::settingsKey(), QStringLiteral("nonsense"));
    QCOMPARE(MU::preferredLength(), MU::Feet);
}

void MeasurementUnits_Test::keptWithEveryOtherSetting()
{
    /* The app's own names (App::App()): a plain QSettings() there is where
       every other setting lives, and the units are kept there too (SA3). */
    const QString org = QCoreApplication::organizationName();
    const QString domain = QCoreApplication::organizationDomain();
    const QString app = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("qlcplus"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("qlcplus.org"));
    QCoreApplication::setApplicationName(QStringLiteral("qlcconsole"));

    MU::setPreferredLength(MU::Centimetres);
    {
        QSettings plain;
        QCOMPARE(plain.value(MU::settingsKey()).toString(), QString("cm"));
        plain.setValue(MU::settingsKey(), QStringLiteral("in"));
    }
    QCOMPARE(MU::preferredLength(), MU::Inches);

#if defined(Q_OS_DARWIN)
    /* Where an older build kept them on macOS (com.qlcplus.qlcconsole):
       moved over once, a value already in the app's settings winning. */
    QSettings old(QSettings::defaultFormat(), QSettings::UserScope,
                  QStringLiteral("qlcplus"), QStringLiteral("qlcconsole"));
    QVERIFY(old.fileName() != QSettings().fileName());
    old.setValue(MU::settingsKey(), QStringLiteral("ft"));
    old.setValue(QStringLiteral("units/seededFromShow"), true);
    QSettings().remove(QStringLiteral("units/seededFromShow"));
    old.sync();
    MU::moveOldSettings();
    old.sync();
    QCOMPARE(MU::preferredLength(), MU::Inches);    // already here: kept
    QCOMPARE(QSettings().value(QStringLiteral("units/seededFromShow")).toBool(), true);
    QVERIFY(!old.contains(MU::settingsKey()));
    QVERIFY(!old.contains(QStringLiteral("units/seededFromShow")));

    // Nothing here yet: the old value is the one.
    QSettings().remove(MU::settingsKey());
    old.setValue(MU::settingsKey(), QStringLiteral("ft"));
    old.sync();
    MU::moveOldSettings();
    QCOMPARE(MU::preferredLength(), MU::Feet);
#endif

    QSettings().remove(QStringLiteral("units"));
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setOrganizationDomain(domain);
    QCoreApplication::setApplicationName(app);
}

void MeasurementUnits_Test::seedFromFirstShow()
{
    QSettings s(QSettings::defaultFormat(), QSettings::UserScope,
                QLCFile::settingsOrganisation(), QStringLiteral("qlcconsole"));
    s.clear();
    s.sync();

    // Never set, first show in feet: feet, once.
    QVERIFY(!MU::isPreferenceSet());
    QVERIFY(MU::seedFromFirstShow(true));
    QCOMPARE(MU::preferredLength(), MU::Feet);
    QVERIFY(MU::isPreferenceSet());

    // Changed afterwards, later shows in feet leave it alone.
    MU::setPreferredLength(MU::Millimetres);
    QVERIFY(!MU::seedFromFirstShow(true));
    QCOMPARE(MU::preferredLength(), MU::Millimetres);

    // Even with the unit unset again, the seed was spent.
    s.remove(MU::settingsKey());
    QVERIFY(!MU::seedFromFirstShow(true));
    QVERIFY(!MU::isPreferenceSet());

    // A first show in metres seeds nothing -- and spends the seed.
    s.clear();
    QVERIFY(!MU::seedFromFirstShow(false));
    QVERIFY(!MU::isPreferenceSet());
    QVERIFY(!MU::seedFromFirstShow(true));
    QCOMPARE(MU::preferredLength(), MU::Feet);      // unset: the default, feet and inches

    // A unit already chosen is never overridden.
    s.clear();
    MU::setPreferredLength(MU::Centimetres);
    QVERIFY(!MU::seedFromFirstShow(true));
    QCOMPARE(MU::preferredLength(), MU::Centimetres);
    s.clear();
}

QTEST_MAIN(MeasurementUnits_Test)
