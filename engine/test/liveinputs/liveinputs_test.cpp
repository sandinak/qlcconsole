/*
  Q Light Controller Plus - Unit test
  liveinputs_test.cpp

  Live inputs (docs/design/LIVE_INPUTS.md): reading what a stranger sent
  (OscValues), and the list the show keeps (LiveInputs).

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QBuffer>
#include <QtEndian>
#include <QRandomGenerator>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cstring>
#include <limits>

#include "liveinputs_test.h"
#include "../common/oscsay.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "stagetarget.h"
#include "qlcchannel.h"
#include "liveinputs.h"
#include "oscvalues.h"
#include "showclock.h"
#include "fixture.h"
#include "doc.h"

using namespace OscSay;

namespace
{
LiveInputs::Input row(const QString &name, const QString &address)
{
    LiveInputs::Input in;
    in.name = name;
    in.address = address;
    return in;
}

QByteArray saved(const Doc *doc)
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    if (!doc->liveInputs()->saveXML(&w))
        return "failed";
    return out;
}

bool load(Doc *doc, const QByteArray &xml)
{
    QXmlStreamReader r(xml);
    return r.readNextStartElement() && doc->liveInputs()->loadXML(r) && !r.hasError();
}
}

void LiveInputs_Test::init()
{
    ShowClock::setTestMs(100000);
    m_doc = new Doc(this);
}

void LiveInputs_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
    ShowClock::setTestMs(-1);
}

/****************************************************************************
 * Reading a datagram
 ****************************************************************************/

void LiveInputs_Test::whatAMessageSays()
{
    QList<OscValues::Value> got = OscValues::read(message("/studiolive/line/5", 0.42f, "Elphaba"));
    QCOMPARE(got.size(), 1);
    QCOMPARE(got.first().address, QString("/studiolive/line/5"));
    QVERIFY(qAbs(got.first().value - 0.42) < 1e-6);
    QCOMPARE(got.first().label, QString("Elphaba"));

    // No name: it has none. Other numbers, and yes and no.
    got = OscValues::read(message("/a", 1.0f));
    QCOMPARE(got.size(), 1);
    QVERIFY(got.first().label.isEmpty());
    got = OscValues::read(text("/a") + text(",i") + number(qint32(-7)));
    QCOMPARE(got.value(0).value, -7.0);
    double d = 0.125;
    quint64 raw;
    std::memcpy(&raw, &d, sizeof raw);
    got = OscValues::read(text("/a") + text(",d") + number(raw));
    QCOMPARE(got.value(0).value, 0.125);
    QCOMPARE(OscValues::read(text("/a") + text(",T")).value(0).value, 1.0);
    QCOMPARE(OscValues::read(text("/a") + text(",F")).value(0).value, 0.0);
    QCOMPARE(OscValues::read(text("/a") + text(",Ts") + text("Door")).value(0).label, QString("Door"));
}

void LiveInputs_Test::aBundleIsReadWhole()
{
    const QList<OscValues::Value> got = OscValues::read(
        bundle({ message("/a", 0.1f), bundle({ message("/b", 0.2f), message("/c", 0.3f, "C") }), message("/d", 0.4f) }));
    QCOMPARE(got.size(), 4);
    QCOMPARE(got.at(2).address, QString("/c"));
    QCOMPARE(got.at(2).label, QString("C"));
    QCOMPARE(got.at(3).address, QString("/d"));
}

/* A packet as StudioLive MIDI Controller makes it (its level-sender, whose
   own test holds the same bytes): two inputs, one of them muted, a name with
   an accent. */
void LiveInputs_Test::whatTheMixersAppSends()
{
    const QByteArray packet = QByteArray::fromHex(
        "2362756e646c65000000000000000001000000242f73747564696f6c6976652f6c696e652f3100002c6673003f4c9ff2"
        "456c706861626100000000302f73747564696f6c6976652f6c696e652f3132002c6673000000000044722e2044696c6c"
        "616d6f6e6420c3a900000000");
    const QList<OscValues::Value> got = OscValues::read(packet);
    QCOMPARE(got.size(), 2);
    QCOMPARE(got.at(0).address, QString("/studiolive/line/1"));
    QCOMPARE(got.at(0).label, QString("Elphaba"));
    QVERIFY(qAbs(got.at(0).value - 0.7993155) < 1e-6);
    QCOMPARE(got.at(1).address, QString("/studiolive/line/12"));
    QCOMPARE(got.at(1).label, QString::fromUtf8("Dr. Dillamond \xc3\xa9"));
    QCOMPARE(got.at(1).value, 0.0);
}

void LiveInputs_Test::whatIsNoValueIsLeftOut()
{
    // The rest of the bundle is still read.
    const float nan = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
    const QList<QByteArray> bad = {
        message("/nan", nan), message("/inf", endless), message("/minus", -endless),
        text("/word") + text(",s") + text("hello"),         // a word first: no value
        text("/none") + text(","),                          // nothing
        text("/untagged"),                                  // nor any tags
        text("no-slash") + text(",f") + number(qint32(0)),
        message("/a b", 1.0f), message("/line/*", 1.0f), message("/line/[1-3]", 1.0f), message("/", 1.0f),
        message(QByteArray("/caf\xc3\xa9"), 1.0f), message(QByteArray("/bell\x07"), 1.0f),
        message("/" + QByteArray(OscValues::kLongestAddress, 'x'), 1.0f),
    };
    for (const QByteArray &b : bad)
        QVERIFY2(OscValues::read(b).isEmpty(), b.left(20).constData());
    QCOMPARE(OscValues::read(bundle(QList<QByteArray>(bad) << message("/good", 0.5f))).size(), 1);
    const QByteArray longest = "/" + QByteArray(OscValues::kLongestAddress - 1, 'x');
    QCOMPARE(OscValues::read(message(longest, 1.0f)).size(), 1);
}

void LiveInputs_Test::everyLengthIsChecked()
{
    // Cut anywhere: nothing made up, nothing read past its end.
    const QByteArray whole = bundle({ message("/studiolive/line/1", 0.5f, "Elphaba"),
                                      message("/studiolive/line/2", 0.6f, "Glinda") });
    QCOMPARE(OscValues::read(whole).size(), 2);
    for (int n = 0; n < whole.size(); ++n)
    {
        // Its own memory, no longer than it is: a read past it is caught by a sanitizer.
        const QByteArray cut(whole.constData(), n);
        QVERIFY(OscValues::read(cut).size() < 2);
    }
    // A part that says it is longer than what is left, none, or less than none.
    for (qint32 size : { qint32(0), qint32(-1), qint32(9999), std::numeric_limits<qint32>::max(),
                         std::numeric_limits<qint32>::min() })
    {
        const QByteArray lies = bundle({}) + number(size) + message("/a", 1.0f);
        QVERIFY(OscValues::read(lies).isEmpty());
    }
    // A text without its end.
    QVERIFY(OscValues::read("/abc").isEmpty());
    QVERIFY(OscValues::read(text("/a") + ",f").isEmpty());
    const QList<OscValues::Value> noName = OscValues::read(text("/a") + text(",fs") + number(qint32(0)) + "Elph");
    QCOMPARE(noName.size(), 1);
    QVERIFY(noName.first().label.isEmpty());
}

void LiveInputs_Test::bundlesInBundlesHaveAnEnd()
{
    QByteArray in = message("/a", 1.0f);
    for (int depth = 1; depth <= OscValues::kDeepest; ++depth)
        in = bundle({ in });
    QCOMPARE(OscValues::read(in).size(), 1);
    QVERIFY(OscValues::read(bundle({ in })).isEmpty());
    // As many as a datagram holds: it comes back at once.
    for (int k = 0; k < 3000; ++k)
        in = bundle({ in });
    QVERIFY(OscValues::read(in).isEmpty());
}

void LiveInputs_Test::aPacketHasAMostToSay()
{
    QList<QByteArray> many;
    for (int i = 0; i < 2000; ++i)
        many << message("/n/" + QByteArray::number(i), 1.0f);
    QCOMPARE(OscValues::read(bundle(many)).size(), OscValues::kMostValues);
    // Shared out over bundles in it: no more.
    QCOMPARE(OscValues::read(bundle({ bundle(many), bundle(many) })).size(), OscValues::kMostValues);
}

void LiveInputs_Test::aNameIsOnePlainLine()
{
    auto name = [](const QByteArray &sent) { return OscValues::read(message("/a", 1.0f, sent)).value(0).label; };
    QCOMPARE(name("  Two\nlines\tand  a tab "), QString("Two lines and a tab"));
    // Marks that turn the text round, and letters that are no letters.
    QCOMPARE(name("Glin\xe2\x80\xae" "da\x01\x02\x7f"), QString("Glinda"));
    QCOMPARE(name("\xff\xfe" "Fiyero"), QString("Fiyero"));
    QCOMPARE(name("Jos\xc3\xa9"), QString::fromUtf8("Jos\xc3\xa9"));
    QCOMPARE(name(QByteArray(5000, 'x')).size(), OscValues::kLongestLabel);
    // Not cut through the middle of a letter made of two.
    const QString notes = name(QByteArray(OscValues::kLongestLabel - 1, 'x') + "\xf0\x9f\x8e\xa4");
    QCOMPARE(notes.size(), OscValues::kLongestLabel - 1);
    QCOMPARE(name("<b>bold</b>"), QString("<b>bold</b>"));     // as it is: shown as plain text
}

void LiveInputs_Test::anyBytesAtAll()
{
    QRandomGenerator dice(20261231);
    const QByteArray good = bundle({ message("/studiolive/line/1", 0.5f, "Elphaba"), message("/b", 0.1f) });
    for (int k = 0; k < 40000; ++k)
    {
        QByteArray d;
        if (k % 2 == 0)
        {
            // A good one with some of it changed: gets past the first checks.
            d = QByteArray(good.constData(), good.size());
            for (int n = dice.bounded(1, 6); n > 0; --n)
                d[dice.bounded(int(d.size()))] = char(dice.bounded(256));
        }
        else
        {
            d.resize(dice.bounded(96));
            for (char &c : d)
                c = char(dice.bounded(256));
        }
        for (const OscValues::Value &v : OscValues::read(d))
        {
            QVERIFY(std::isfinite(v.value));
            QVERIFY(OscValues::isAddress(v.address));
            QVERIFY(v.label.size() <= OscValues::kLongestLabel);
            QCOMPARE(v.label, OscValues::plainLabel(v.label));
        }
    }
}

/****************************************************************************
 * The list
 ****************************************************************************/

void LiveInputs_Test::aRowIsHeardByItsAddress()
{
    LiveInputs *live = m_doc->liveInputs();
    m_doc->resetModified();
    QCOMPARE(live->add(row("Elphaba", "/studiolive/line/1")), 0);
    QVERIFY(m_doc->isModified());
    QVERIFY(!live->heard("Elphaba"));
    QCOMPARE(live->state(0).agoMs, qint64(-1));
    m_doc->resetModified();
    const quint64 before = live->stamp();
    live->hear("/studiolive/line/1", 0.5, "ELPHABA HH", "192.168.1.9");
    QVERIFY(live->stamp() != before);
    QVERIFY(live->heard("elphaba"));        // any case
    QCOMPARE(live->level("Elphaba"), 0.5);
    QCOMPARE(live->state(0).label, QString("ELPHABA HH"));
    QCOMPARE(live->state(0).from, QString("192.168.1.9"));
    QVERIFY(live->anyHeard());
    // What is heard is no edit.
    QVERIFY(!m_doc->isModified());
    // Nobody by that name.
    QCOMPARE(live->level("Nessa"), 0.0);
    QVERIFY(!live->heard("Nessa"));
}

void LiveInputs_Test::theSendersOwnNumbers()
{
    LiveInputs *live = m_doc->liveInputs();
    LiveInputs::Input db = row("dB", "/db");
    db.low = -60;
    db.high = 0;
    QVERIFY(live->add(db) >= 0);
    for (const auto &[sent, is] : { qMakePair(-60.0, 0.0), qMakePair(-30.0, 0.5), qMakePair(0.0, 1.0),
                                    qMakePair(12.0, 1.0), qMakePair(-1e300, 0.0) })
    {
        live->hear("/db", sent, QString(), "a");
        QCOMPARE(live->level("dB"), is);
    }
    // Turned round: less is more.
    LiveInputs::Input door = row("Door", "/door");
    door.low = 10;
    door.high = 0;
    QVERIFY(live->add(door) >= 0);
    live->hear("/door", 2.5, QString(), "a");
    QCOMPARE(live->level("Door"), 0.75);
    // No number: not heard.
    live->hear("/door", std::numeric_limits<double>::quiet_NaN(), QString(), "a");
    QCOMPARE(live->level("Door"), 0.75);
}

void LiveInputs_Test::quietIsNotZero()
{
    LiveInputs *live = m_doc->liveInputs();
    LiveInputs::Input held = row("Held", "/held");
    held.quiet = LiveInputs::Holds;
    QVERIFY(live->add(row("Falls", "/falls")) >= 0);
    QVERIFY(live->add(held) >= 0);
    live->hear("/falls", 0.7, QString(), "a");
    live->hear("/held", 0.7, QString(), "a");
    ShowClock::setTestMs(100000 + LiveInputs::quietMs() - 1);
    QVERIFY(live->heard("Falls") && live->heard("Held"));
    QCOMPARE(live->level("Falls"), 0.7);
    ShowClock::setTestMs(100000 + LiveInputs::quietMs());
    // Both say they are not heard; what is left is each one's own choice.
    QVERIFY(!live->heard("Falls") && !live->heard("Held") && !live->anyHeard());
    QCOMPARE(live->level("Falls"), 0.0);
    QCOMPARE(live->level("Held"), 0.7);
    // Silent and heard is another thing than not heard.
    live->hear("/falls", 0.0, QString(), "a");
    QVERIFY(live->heard("Falls"));
    QCOMPARE(live->level("Falls"), 0.0);
}

void LiveInputs_Test::whatNoRowWantsIsOffered()
{
    LiveInputs *live = m_doc->liveInputs();
    for (int n : { 10, 2, 1 })
        live->hear("/studiolive/line/" + QString::number(n), n / 20.0, "Ch " + QString::number(n), "10.0.0.2");
    QList<LiveInputs::Stray> strays = live->strays();
    QCOMPARE(strays.size(), 3);
    QCOMPARE(strays.at(0).address, QString("/studiolive/line/1"));
    QCOMPARE(strays.at(1).address, QString("/studiolive/line/2"));      // 2 before 10
    QCOMPARE(strays.at(2).label, QString("Ch 10"));
    // Made a row of: heard already, and offered no more.
    QVERIFY(live->add(row("Glinda", "/studiolive/line/2")) >= 0);
    QCOMPARE(live->strays().size(), 2);
    QVERIFY(live->heard("Glinda"));
    QCOMPARE(live->level("Glinda"), 0.1);
    // One that has stopped is let go.
    ShowClock::setTestMs(100000 + LiveInputs::strayMs());
    QVERIFY(live->strays().isEmpty());
    // An address that can't be one isn't kept.
    live->hear("no slash", 1.0, QString(), "a");
    live->hear("/" + QString(500, 'x'), 1.0, QString(), "a");
    QVERIFY(live->strays().isEmpty());
}

void LiveInputs_Test::whatIsKeptHasAnEnd()
{
    LiveInputs *live = m_doc->liveInputs();
    // The mixer first, then a storm of names nobody asked for.
    for (int i = 0; i < 5000; ++i)
    {
        ShowClock::setTestMs(100000 + i / 10);
        live->hear("/storm/" + QString::number(i), 1.0, QString(), "a");
        if (i % 50 == 0)
            live->hear("/studiolive/line/1", 0.5, "Elphaba", "a");
    }
    const QList<LiveInputs::Stray> strays = live->strays();
    QCOMPARE(strays.size(), LiveInputs::mostStrays());
    // The one that goes on is not pushed out by those that don't.
    QVERIFY(std::any_of(strays.begin(), strays.end(),
                        [](const LiveInputs::Stray &s) { return s.label == "Elphaba"; }));
    // Rows too.
    for (int i = 0; i < LiveInputs::mostInputs(); ++i)
        QVERIFY(live->add(row("R" + QString::number(i), "/r/" + QString::number(i))) >= 0);
    QCOMPARE(live->add(row("One more", "/more")), -1);
    QVERIFY(!live->problem(row("One more", "/more")).isEmpty());
}

void LiveInputs_Test::namesAndAddressesAreOneOfAKind()
{
    LiveInputs *live = m_doc->liveInputs();
    QCOMPARE(live->add(row("Elphaba", "/1")), 0);
    QCOMPARE(live->add(row("ELPHABA", "/2")), -1);
    QCOMPARE(live->add(row("Glinda", "/1")), -1);
    QCOMPARE(live->add(row("", "/2")), -1);
    QCOMPARE(live->add(row("two\nlines", "/2")), -1);
    QCOMPARE(live->add(row(QString(200, 'x'), "/2")), -1);
    QCOMPARE(live->add(row("Glinda", "line 2")), -1);
    LiveInputs::Input none = row("Glinda", "/2");
    none.high = none.low;
    QCOMPARE(live->add(none), -1);
    none.high = std::numeric_limits<double>::infinity();
    QCOMPARE(live->add(none), -1);
    QCOMPARE(live->count(), 1);
    QCOMPARE(live->freeName("Elphaba"), QString("Elphaba 2"));
    QCOMPARE(live->freeName("Fiyero"), QString("Fiyero"));
    QVERIFY(!live->freeName(QString()).isEmpty());
    const QString lng = live->freeName(QString(200, 'x'));
    QVERIFY(live->add(row(lng, "/3")) >= 0);
    QVERIFY(live->problem(row(live->freeName(QString(200, 'x')), "/4")).isEmpty());
    // Itself again is no clash; its own address in another case of its name is fine.
    QVERIFY(live->change(0, row("ELPHABA", "/1")));
    QVERIFY(!live->change(0, row(lng, "/1")));
    QVERIFY(!live->change(7, row("x", "/9")));
}

void LiveInputs_Test::aNewNameGoesToWhoeverUsesIt()
{
    LiveInputs *live = m_doc->liveInputs();
    live->add(row("Elphaba", "/1"));
    live->add(row("Hand-held", "/2"));
    StageTarget *witch = m_doc->monitorProperties()->addStageTarget();
    StageTarget *glinda = m_doc->monitorProperties()->addStageTarget();
    QVERIFY(!live->isUsed());
    live->setTargetsOf("Elphaba", { witch->id() });
    live->setTargetsOf("Hand-held", { witch->id(), glinda->id() });
    QVERIFY(live->isUsed());
    QCOMPARE(witch->mics(), QStringList({ "Elphaba", "Hand-held" }));
    QCOMPARE(glinda->mics(), QStringList({ "Hand-held" }));
    QVERIFY(live->change(0, row("Idina", "/1")));
    QCOMPARE(witch->mics(), QStringList({ "Idina", "Hand-held" }));
    // Taken from one: the other keeps it.
    live->setTargetsOf("hand-HELD", { glinda->id() });
    QCOMPARE(witch->mics(), QStringList({ "Idina" }));
    QCOMPARE(live->targetsOf("Hand-held"), QList<quint32>({ glinda->id() }));
    // Out of the list and back: it is still theirs.
    QVERIFY(live->remove(0));
    QCOMPARE(witch->mics(), QStringList({ "Idina" }));
    live->add(row("Idina", "/7"));
    QCOMPARE(live->targetsOf("Idina"), QList<quint32>({ witch->id() }));
}

void LiveInputs_Test::tryingOneIsForDesign()
{
    LiveInputs *live = m_doc->liveInputs();
    live->add(row("Elphaba", "/1"));
    QVERIFY(live->setTried("Elphaba", true));
    QVERIFY(live->heard("Elphaba"));
    QCOMPARE(live->level("Elphaba"), LiveInputs::tryLevel());
    QVERIFY(live->state(0).tried);
    // Louder for real wins.
    live->hear("/1", 0.95, QString(), "a");
    QCOMPARE(live->level("Elphaba"), 0.95);
    // The show runs: let go, and not to be had.
    ShowClock::setTestMs(200000);
    QVERIFY(live->heard("Elphaba"));
    m_doc->setMode(Doc::Operate);
    QVERIFY(!live->heard("Elphaba"));
    QVERIFY(!live->setTried("Elphaba", true));
    QCOMPARE(live->level("Elphaba"), 0.0);
    m_doc->setMode(Doc::Design);
    QVERIFY(!live->heard("Elphaba"));
}

void LiveInputs_Test::savedWithTheShow()
{
    LiveInputs *live = m_doc->liveInputs();
    LiveInputs::Input db = row("Glinda <G>", "/db");
    db.low = -60;
    db.high = 0;
    db.quiet = LiveInputs::Holds;
    live->add(row("Elphaba", "/studiolive/line/1"));
    live->add(db);
    live->hear("/db", -3, "secret label", "192.168.1.9");
    const QByteArray xml = saved(m_doc);
    // What was heard, and from where, is nobody's business in the file.
    QVERIFY(!xml.contains("secret") && !xml.contains("192.168"));
    const QList<LiveInputs::Input> was = live->inputs();
    live->reset();
    QVERIFY(live->isEmpty());
    QVERIFY(load(m_doc, xml));
    QCOMPARE(live->inputs().size(), 2);
    QVERIFY(live->inputs() == was);
    QVERIFY(!live->heard("Glinda <G>"));

    // Whose mic, with the target.
    StageTarget t(3), back(9);
    t.setName("Witch");
    t.setMics({ "Elphaba", "elphaba", "", "Glinda <G>" });
    QCOMPARE(t.mics().size(), 2);
    QByteArray targetXml;
    QXmlStreamWriter w(&targetXml);
    QVERIFY(t.saveXML(&w));
    QXmlStreamReader r(targetXml);
    QVERIFY(r.readNextStartElement() && back.loadXML(r));
    QCOMPARE(back.mics(), t.mics());
}

void LiveInputs_Test::aShowWithoutAnyIsSavedAsBefore()
{
    QCOMPARE(saved(m_doc), QByteArray());
    StageTarget t(3);
    t.setName("Mark");
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    QVERIFY(t.saveXML(&w));
    QVERIFY(!xml.contains("Mic"));
    QVERIFY(!m_doc->liveInputs()->isUsed());
}

void LiveInputs_Test::aDamagedFileIsHeldToTheRules()
{
    QByteArray xml = "<LiveInputs>"
        "<Input Name=\"Good\" Address=\"/1\" Kind=\"level\"/>"
        "<Input Name=\"good\" Address=\"/2\"/>"                         // twice the name
        "<Input Name=\"Same\" Address=\"/1\"/>"                         // twice the address
        "<Input Name=\"\" Address=\"/3\"/>"
        "<Input Name=\"NoAddress\"/>"
        "<Input Name=\"Place\" Address=\"/4\" Kind=\"place\"/>"         // a later version's
        "<Input Name=\"Flat\" Address=\"/5\" Low=\"3\" High=\"3\"/>"
        "<Input Name=\"Nan\" Address=\"/6\" Low=\"nan\" High=\"inf\"/>" // read as 0 and 1
        "<Something><Else/></Something>";
    for (int i = 0; i < 1000; ++i)
        xml += "<Input Name=\"N" + QByteArray::number(i) + "\" Address=\"/n/" + QByteArray::number(i) + "\"/>";
    xml += "</LiveInputs>";
    m_doc->clearErrorLog();
    QVERIFY(load(m_doc, xml));
    const QStringList names = m_doc->liveInputs()->names();
    QCOMPARE(names.size(), LiveInputs::mostInputs());
    QCOMPARE(names.mid(0, 3), QStringList({ "Good", "Nan", "N0" }));
    QCOMPARE(m_doc->liveInputs()->inputs().at(1).high, 1.0);
    QVERIFY(!m_doc->errorLog().isEmpty());

    QByteArray t = "<StageTarget ID=\"1\">";
    for (int i = 0; i < 1000; ++i)
        t += "<Mic Name=\"" + QByteArray::number(i) + QByteArray(500, 'x') + "\"/>";
    t += "</StageTarget>";
    StageTarget target(0);
    QXmlStreamReader r(t);
    QVERIFY(r.readNextStartElement() && target.loadXML(r));
    QCOMPARE(target.mics().size(), StageTarget::mostMics());
    QVERIFY(target.mics().first().size() <= LiveInputs::longestName());
}

void LiveInputs_Test::onlyLightsMayFollow()
{
    auto add = [this](QLCFixtureDef::FixtureType type, const QString &model, quint32 address) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel(model);
        def->setType(type);
        QLCChannel *ch = new QLCChannel();
        ch->setName("Level");
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("std");
        mode->insertChannel(ch, 0);
        mode->cacheHeads();
        def->addMode(mode);
        m_doc->fixtureDefCache()->addFixtureDef(def);
        Fixture *f = new Fixture(m_doc);
        f->setName(model);
        f->setFixtureDefinition(def, mode);
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *par = add(QLCFixtureDef::Dimmer, "Par", 0);
    QVERIFY(LiveInputs::mayDrive(par));
    QVERIFY(!LiveInputs::mayDrive(nullptr));
    QVERIFY(!LiveInputs::mayDrive(add(QLCFixtureDef::Hazer, "Haze", 10)));
    QVERIFY(!LiveInputs::mayDrive(add(QLCFixtureDef::Smoke, "Smoke", 20)));
    QVERIFY(!LiveInputs::mayDrive(add(QLCFixtureDef::Laser, "Laser", 30)));
    // Said to be something else than a light, whatever its definition says.
    for (int is : { int(Fixture::MachineryBehaviour), int(Fixture::OneShotBehaviour), int(Fixture::SwitchBehaviour),
                    int(Fixture::HazardBurstBehaviour), int(Fixture::HazardRunningBehaviour) })
    {
        par->setBehaviourSetting(is);
        QVERIFY(!LiveInputs::mayDrive(par));
    }
    // A hazard stays one until a person says it is a light again.
    par->setBehaviourSetting(Fixture::LightBehaviour);
    QVERIFY(LiveInputs::mayDrive(par));
}

QTEST_GUILESS_MAIN(LiveInputs_Test)
