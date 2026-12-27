/*
  Q Light Controller Plus - Unit test
  hazardmarks_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTemporaryDir>
#include <QBuffer>
#include <QtTest>

#include "hazardmarks_test.h"
#include "qlcfixturedefcache.h"
#include "monitorproperties.h"
#include "fixturedefcheck.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlccapability.h"
#include "hazardmarks.h"
#include "fixturerest.h"
#include "qlcphysical.h"
#include "showreview.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"

using H = HazardMarks;

namespace
{
H::Channel confirmed(const QList<H::Range> &output)
{
    H::Channel c;
    c.reviewed = true;
    c.output = output;
    return c;
}

QByteArray xmlOf(const Fixture *f)
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    f->saveXML(&w);
    return buf.data();
}

int settingLoaded(const QByteArray &xml, Doc *doc)
{
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    Fixture back(doc);
    back.loadXML(r, doc, doc->fixtureDefCache());
    return back.behaviourSetting();
}
}

void HazardMarks_Test::init()
{
    m_doc = new Doc(this);
}

void HazardMarks_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

QLCFixtureDef *HazardMarks_Test::makeDef(const QString &model, int type)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(model);
    def->setType(QLCFixtureDef::FixtureType(type));
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("All"));
    int n = 0;
    for (const char *name : { "Intensity", "Prism", "Mode" })
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QLatin1String(name));
        ch->setGroup(n == 0 ? QLCChannel::Intensity : n == 1 ? QLCChannel::Prism : QLCChannel::Effect);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(n++));
    }
    def->addMode(mode);
    if (!m_doc->fixtureDefCache()->addFixtureDef(def))
        qFatal("no definition");
    return def;
}

Fixture *HazardMarks_Test::patch(QLCFixtureDef *def, const QString &name, int address)
{
    Fixture *f = new Fixture(m_doc);
    f->setName(name);
    f->setFixtureDefinition(def, def->modes().first());
    f->setUniverse(0);
    f->setAddress(quint32(address));
    if (!m_doc->addFixture(f))
        qFatal("not patched");
    return f;
}

void HazardMarks_Test::savedAndLoaded()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("a.qxf"));
    QLCFixtureDef *def = makeDef(QStringLiteral("Jet"), QLCFixtureDef::Effect);
    QCOMPARE(def->saveXML(path), QFile::NoError);
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("Hazard"));
    }

    H marks;
    marks.kind = H::Burst;
    marks.source = QStringLiteral("Manual p. 12 <rev 3>");
    marks.channels.insert(QStringLiteral("Intensity"), confirmed({ { 1, 9 }, { 200, 255 } }));
    marks.channels.insert(QStringLiteral("Prism"), confirmed({}));
    H::Channel asked;
    asked.zeroUnknown = true;
    asked.output << H::Range { 1, 255 };
    marks.channels.insert(QStringLiteral("Mode"), asked);
    def->setHazardMarks(marks);
    QCOMPARE(def->saveXML(path), QFile::NoError);

    QLCFixtureDef back;
    QCOMPARE(back.loadXML(path), QFile::NoError);
    QVERIFY(back.hazardMarks() == marks);
    QCOMPARE(back.channels().size(), 3);        // the rest of the file still reads
    QCOMPARE(back.modes().size(), 1);
    // A copy keeps them.
    QLCFixtureDef copy;
    copy = back;
    QVERIFY(copy.hazardMarks() == marks);
}

void HazardMarks_Test::whatNobodySaidIsDangerous()
{
    auto read = [](const QByteArray &xml) {
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        H m;
        m.loadXML(r);
        return m;
    };
    const H m = read("<Hazard Kind='HazardRunning'>"
                     "<Channel Name='Good' Reviewed='true'><Output Min='10' Max='255'/></Channel>"
                     "<Channel Name='Not confirmed'><Output Min='10' Max='255'/></Channel>"
                     "<Channel Name='Asked' Reviewed='true' Zero='Unknown'><Output Min='1' Max='255'/></Channel>"
                     "<Channel Name='Broken' Reviewed='true'><Output Min='ten' Max='255'/></Channel>"
                     "<Channel Name='Backwards' Reviewed='true'><Output Min='200' Max='100'/></Channel>"
                     "<Channel Name='Newer' Reviewed='true'><Sometimes/></Channel>"
                     "<Channel Name='Twice' Reviewed='true'/><Channel Name='Twice' Reviewed='true'/>"
                     "</Hazard>");
    QCOMPARE(m.kind, H::Running);
    QVERIFY(!m.canCauseOutput(QStringLiteral("Good"), 0));
    QVERIFY(!m.canCauseOutput(QStringLiteral("Good"), 9));
    QVERIFY(m.canCauseOutput(QStringLiteral("Good"), 10));
    for (const char *name : { "Not confirmed", "Asked", "Broken", "Backwards", "Newer", "Twice", "Not there" })
        for (int v : { 0, 5, 255 })
            QVERIFY2(m.canCauseOutput(QLatin1String(name), v), name);
    QVERIFY(m.allReviewed({ QStringLiteral("Good") }));
    QVERIFY(!m.allReviewed({ QStringLiteral("Good"), QStringLiteral("Asked") }));
    // A kind from a newer version: the stricter.
    QCOMPARE(read("<Hazard Kind='Something'/>").kind, H::Burst);
    QCOMPARE(read("<Hazard/>").kind, H::Burst);

    bool known = false;
    QCOMPARE(m.offValue(QStringLiteral("Good"), &known), 0);
    QVERIFY(known);
    QCOMPARE(m.offValue(QStringLiteral("Asked"), &known), 0);
    QVERIFY(!known);
}

void HazardMarks_Test::rangesJoin()
{
    H::Channel c;
    c.output = { { 100, 300 }, { 20, 10 }, { 21, 30 }, { -5, 2 } };
    c.normalize();
    QCOMPARE(c.output.size(), 3);
    QVERIFY(c.output.at(0) == (H::Range { 0, 2 }));
    QVERIFY(c.output.at(1) == (H::Range { 10, 30 }));      // they touch: one
    QVERIFY(c.output.at(2) == (H::Range { 100, 255 }));
}

void HazardMarks_Test::theStricterOfTwo()
{
    H a, b;
    a.kind = H::Running;
    a.channels.insert(QStringLiteral("Both"), confirmed({ { 100, 255 } }));
    a.channels.insert(QStringLiteral("One"), confirmed({}));
    QVERIFY(H::stricter(a, b) == a);            // no hazard said there: as it is
    QVERIFY(H::stricter(b, a) == a);
    b.kind = H::Burst;
    b.channels.insert(QStringLiteral("Both"), confirmed({ { 10, 20 } }));
    b.channels.insert(QStringLiteral("One"), H::Channel());
    for (const H &m : { H::stricter(a, b), H::stricter(b, a) })
    {
        QCOMPARE(m.kind, H::Burst);
        QVERIFY(m.canCauseOutput(QStringLiteral("Both"), 15));
        QVERIFY(m.canCauseOutput(QStringLiteral("Both"), 150));
        QVERIFY(!m.canCauseOutput(QStringLiteral("Both"), 50));
        QVERIFY(m.canCauseOutput(QStringLiteral("One"), 0));    // confirmed by one only
    }
}

void HazardMarks_Test::proposalsForTheStarry()
{
    QLCFixtureDef def;
    QCOMPARE(def.loadXML(QStringLiteral(QLC_TEST_STARRY)), QFile::NoError);
    auto propose = [&def](const char *name) {
        const QLCChannel *ch = def.channel(QLatin1String(name));
        if (ch == nullptr)
            qFatal("no channel %s", name);
        const H::Channel c = H::suggestion(&def, ch);
        if (c.reviewed)
            qFatal("a proposal says it is confirmed");
        return c;
    };
    const H::Channel dim = propose("Intensity");
    QVERIFY(dim.output == (QList<H::Range> { { 1, 255 } }));
    QVERIFY(!dim.zeroUnknown);                      // a dimmer: 0 is off
    const H::Channel red = propose("Red dimming");
    QVERIFY(red.output == (QList<H::Range> { { 1, 255 } }));
    QVERIFY(red.zeroUnknown);                       // its definition doesn't say
    const H::Channel strobe = propose("Strobe");
    QVERIFY(strobe.output == (QList<H::Range> { { 10, 255 } }));
    QVERIFY(!strobe.zeroUnknown);                   // 0-9 is "No strobe"
    QVERIFY(propose("Prisim Rotation").output.isEmpty());
    const H::Channel colors = propose("Channel Validity/Colors");
    QVERIFY(colors.output == (QList<H::Range> { { 51, 255 } }));
    QVERIFY(colors.zeroUnknown);                    // 0-50 is "CH1-CH5 channel is valid"
}

void HazardMarks_Test::aLaserWithNoClassIsAHazard()
{
    QLCFixtureDef *def = makeDef(QStringLiteral("Beam"), QLCFixtureDef::Laser);
    Fixture *f = patch(def, QStringLiteral("Blue one"), 0);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    QCOMPARE(FixtureRest::laserClass(f), QLCPhysical::LaserClassUnknown);

    auto unitClass = [this, f](int c) {
        FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(f->id());
        rp.laserClass = c;
        m_doc->monitorProperties()->setFixtureRigProps(f->id(), rp);
    };
    unitClass(2);                                   // Class 2 on the unit: not enough
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    unitClass(0);
    QLCPhysical p = def->physical();
    p.setLaserClass(QLCPhysical::LaserClass2);      // in its definition: a light
    def->setPhysical(p);
    QCOMPARE(FixtureRest::guessBehaviour(f), Fixture::LightBehaviour);
    /* It was a hazard in this open show: it stays one until somebody says
       so, and then it is. */
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    f->setBehaviourSetting(Fixture::LightBehaviour);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::LightBehaviour);
    // One patched now is a light at once.
    QCOMPARE(FixtureRest::behaviour(patch(def, QStringLiteral("Blue two"), 10)), Fixture::LightBehaviour);
    unitClass(4);                                   // 3B on the unit: raised
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    unitClass(0);
    p.setLaserClass(QLCPhysical::LaserClass3R);
    def->setPhysical(p);
    unitClass(1);                                   // and never lowered
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    QCOMPARE(FixtureRest::laserClass(f), QLCPhysical::LaserClass3R);

    // The definition check says so.
    QLCFixtureDef *none = makeDef(QStringLiteral("Unlabelled"), QLCFixtureDef::Laser);
    bool said = false;
    for (const FixtureDefCheck::Issue &i : FixtureDefCheck::check(none))
        said = said || (i.section == FixtureDefCheck::Issue::Hazard && i.message.contains(QLatin1String("no laser class")));
    QVERIFY(said);
}

void HazardMarks_Test::aUnitCannotBeMadeLess()
{
    QLCFixtureDef *def = makeDef(QStringLiteral("Party box"), QLCFixtureDef::Effect);
    Fixture *f = patch(def, QStringLiteral("Party box"), 0);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::LightBehaviour);
    f->setBehaviourSetting(Fixture::HazardRunningBehaviour);       // more: yes
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    f->setBehaviourSetting(-1);

    H marks;
    marks.kind = H::Running;
    def->setHazardMarks(marks);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
    for (int less : { int(Fixture::LightBehaviour), int(Fixture::SwitchBehaviour), int(Fixture::MachineryBehaviour) })
    {
        f->setBehaviourSetting(less);
        QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardRunningBehaviour);
        QVERIFY(FixtureRest::behaviourRefused(f));
    }
    f->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardBurstBehaviour);
    QVERIFY(!FixtureRest::behaviourRefused(f));
    marks.kind = H::Burst;
    def->setHazardMarks(marks);
    f->setBehaviourSetting(Fixture::HazardRunningBehaviour);        // a Running is less
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardBurstBehaviour);
    QVERIFY(FixtureRest::behaviourRefused(f));

    // Taken off the definition: the unit's word counts again.
    def->setHazardMarks(H());
    f->setBehaviourSetting(Fixture::LightBehaviour);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::LightBehaviour);
    // This computer's copy still says it: the stricter.
    def->setOtherCopyHazard(marks);
    QCOMPARE(FixtureRest::behaviour(f), Fixture::HazardBurstBehaviour);
}

void HazardMarks_Test::byChannelAndValue()
{
    QLCFixtureDef *def = makeDef(QStringLiteral("Cube"), QLCFixtureDef::Effect);
    Fixture *f = patch(def, QStringLiteral("Cube"), 0);
    QVERIFY(!FixtureRest::canCauseOutput(f, 0, 255));       // a light
    f->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    QVERIFY(FixtureRest::canCauseOutput(f, 1, 0));          // by hand: nobody said where
    f->setBehaviourSetting(-1);

    H marks;
    marks.kind = H::Running;
    marks.channels.insert(QStringLiteral("Intensity"), confirmed({ { 1, 255 } }));
    marks.channels.insert(QStringLiteral("Prism"), confirmed({}));
    marks.channels.insert(QStringLiteral("Mode"), confirmed({ { 0, 99 }, { 110, 255 } }));    // off at 100 only
    def->setHazardMarks(marks);
    QVERIFY(!FixtureRest::canCauseOutput(f, 0, 0));
    QVERIFY(FixtureRest::canCauseOutput(f, 0, 1));
    QVERIFY(!FixtureRest::canCauseOutput(f, 1, 200));
    QVERIFY(FixtureRest::canCauseOutput(f, 2, 0));
    QVERIFY(!FixtureRest::canCauseOutput(f, 2, 105));
    QVERIFY(FixtureRest::canCauseOutput(f, 99, 0));         // no such channel
    bool known = false;
    QCOMPARE(int(FixtureRest::hazardOffValue(f, 2, &known)), 100);
    QVERIFY(known);
    // A stop leaves it off, which is not 0.
    QCOMPARE(int(FixtureRest::restValue(f, 0)), 0);
    QCOMPARE(int(FixtureRest::restValue(f, 2)), 100);
}

void HazardMarks_Test::theShowSaysItForOlderVersions()
{
    QLCFixtureDef *def = makeDef(QStringLiteral("Sky"), QLCFixtureDef::Effect);
    Fixture *f = patch(def, QStringLiteral("Sky"), 0);
    QVERIFY(!xmlOf(f).contains("BehavesAs"));
    H marks;
    marks.kind = H::Running;
    def->setHazardMarks(marks);
    const QByteArray xml = xmlOf(f);
    QVERIFY2(xml.contains("<BehavesAs From=\"Definition\">HazardRunning</BehavesAs>"), xml.constData());
    QCOMPARE(settingLoaded(xml, m_doc), -1);                // the definition says it
    // One set to less is saved as what it is.
    f->setBehaviourSetting(Fixture::LightBehaviour);
    QVERIFY(xmlOf(f).contains("<BehavesAs From=\"Definition\">HazardRunning</BehavesAs>"));
    // One set to more is its own word.
    f->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QVERIFY(xmlOf(f).contains("<BehavesAs>HazardBurst</BehavesAs>"));
    QCOMPARE(settingLoaded(xmlOf(f), m_doc), int(Fixture::HazardBurstBehaviour));
    /* Opened with a definition that doesn't say (another computer's): it
       stays a hazard. */
    def->setHazardMarks(H());
    QCOMPARE(settingLoaded(xml, m_doc), int(Fixture::HazardRunningBehaviour));
}

void HazardMarks_Test::showReviewSaysIt()
{
    auto found = [this](const char *check) {
        ShowReview::Options o;
        o.checks = QStringList() << QLatin1String(check);
        o.record = false;
        return m_doc->showReview()->run(o).findings;
    };
    QLCFixtureDef *def = makeDef(QStringLiteral("Beam"), QLCFixtureDef::Laser);
    Fixture *f = patch(def, QStringLiteral("SL laser"), 0);
    patch(def, QStringLiteral("SR laser"), 10);
    // No class, nothing marked: one note for the two.
    QList<ReviewFinding> r = found("FIX-27");
    QCOMPARE(r.size(), 1);
    QCOMPARE(r.first().severity, ReviewFinding::Note);
    QCOMPARE(r.first().targets.size(), 2);
    QVERIFY2(r.first().message.contains(QLatin1String("no laser class")), qPrintable(r.first().message));
    QVERIFY(found("FIX-28").isEmpty());         // nobody has looked: FIX-27's

    H marks;
    marks.kind = H::Running;
    marks.channels.insert(QStringLiteral("Intensity"), confirmed({ { 0, 255 } }));
    marks.channels.insert(QStringLiteral("Prism"), confirmed({}));
    def->setHazardMarks(marks);
    r = found("FIX-27");
    QCOMPARE(r.size(), 1);
    QVERIFY2(r.first().message.contains(QLatin1String("Mode")), qPrintable(r.first().message));
    QVERIFY2(!r.first().message.contains(QLatin1String("Prism")), qPrintable(r.first().message));
    r = found("FIX-28");
    QCOMPARE(r.size(), 1);
    QCOMPARE(r.first().severity, ReviewFinding::Warning);
    QVERIFY2(r.first().message.contains(QLatin1String("Intensity")), qPrintable(r.first().message));

    marks.channels.insert(QStringLiteral("Intensity"), confirmed({ { 1, 255 } }));
    marks.channels.insert(QStringLiteral("Mode"), confirmed({ { 0, 9 } }));
    def->setHazardMarks(marks);
    QVERIFY(found("FIX-27").isEmpty());
    QVERIFY(found("FIX-28").isEmpty());

    QVERIFY(found("FIX-21").isEmpty());
    f->setBehaviourSetting(Fixture::LightBehaviour);
    r = found("FIX-21");
    QCOMPARE(r.size(), 1);
    QVERIFY(ShowReview::isSafetyFix(QStringLiteral("FIX-21")));
    QVERIFY(ShowReview::isSafetyFix(QStringLiteral("FIX-27")));
    QVERIFY(ShowReview::isSafetyFix(QStringLiteral("FIX-28")));
}

QTEST_GUILESS_MAIN(HazardMarks_Test)
