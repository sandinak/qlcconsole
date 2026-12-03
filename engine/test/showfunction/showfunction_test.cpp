/*
  Q Light Controller Plus - Unit test
  ShowFunction_Test.cpp

  Copyright (c) Massimo Callegari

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
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "showfunction_test.h"
#include "showfunction.h"
#include "show.h"

void ShowFunction_Test::defaults()
{
    ShowFunction sf(123);

    // check defaults
    QVERIFY(sf.id() == 123);
    QVERIFY(sf.functionID() == Function::invalidId());
    QVERIFY(sf.startTime() == UINT_MAX);
    QVERIFY(sf.duration() == 0);
    QCOMPARE(sf.color(), QColor::Invalid);
    QCOMPARE(sf.isLocked(), false);
    QVERIFY(sf.intensityOverrideId() == -1);

    QCOMPARE(sf.defaultColor(Function::SceneType), QColor(70, 110, 150));
    QCOMPARE(sf.defaultColor(Function::ChaserType), QColor(85, 107, 128));
    QCOMPARE(sf.defaultColor(Function::AudioType), QColor(96, 128, 83));
    QCOMPARE(sf.defaultColor(Function::RGBMatrixType), QColor(101, 155, 155));
    QCOMPARE(sf.defaultColor(Function::EFXType), QColor(128, 60, 60));
    QCOMPARE(sf.defaultColor(Function::VideoType), QColor(147, 140, 20));

    // set & check base params
    sf.setFunctionID(123);
    sf.setStartTime(445566);
    sf.setDuration(778899);
    sf.setColor(QColor(Qt::red));
    sf.setLocked(true);
    sf.setIntensityOverrideId(468);

    QVERIFY(sf.functionID() == 123);
    QVERIFY(sf.startTime() == 445566);
    QVERIFY(sf.duration() == 778899);
    QCOMPARE(sf.color(), QColor(Qt::red));
    QCOMPARE(sf.isLocked(), true);
    QCOMPARE(sf.intensityOverrideId(), 468);
}

void ShowFunction_Test::load()
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("ShowFunction");
    xmlWriter.writeAttribute("ID", "321");
    xmlWriter.writeAttribute("StartTime", "665544");
    xmlWriter.writeAttribute("Duration", "998877");
    xmlWriter.writeAttribute("Color", "#AABBCC");
    xmlWriter.writeAttribute("Locked", "1");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    ShowFunction sf(456);
    QVERIFY(sf.loadXML(xmlReader) == true);

    QVERIFY(sf.functionID() == 321);
    QVERIFY(sf.startTime() == 665544);
    QVERIFY(sf.duration() == 998877);
    QCOMPARE(sf.color(), QColor(0xAA, 0xBB, 0xCC));
    QCOMPARE(sf.isLocked(), true);
}

void ShowFunction_Test::save()
{
    ShowFunction sf(789);
    sf.setFunctionID(123);
    sf.setStartTime(445566);
    sf.setDuration(778899);
    sf.setColor(QColor(Qt::red));
    sf.setLocked(true);
    sf.setIntensityOverrideId(468);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    QVERIFY(sf.saveXML(&xmlWriter) == true);

    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);

    xmlReader.readNextStartElement();
    QVERIFY(xmlReader.name().toString() == "ShowFunction");

    QVERIFY(xmlReader.attributes().value("ID").toString() == "123");
    QVERIFY(xmlReader.attributes().value("StartTime").toString() == "445566");
    QVERIFY(xmlReader.attributes().value("Duration").toString() == "778899");
    QVERIFY(xmlReader.attributes().value("Color").toString() == "#ff0000");
    QVERIFY(xmlReader.attributes().value("Locked").toString() == "1");
}

void ShowFunction_Test::aLeftTrimIsSavedWithTheItem()
{
    ShowFunction sf(1);
    sf.setFunctionID(5);
    sf.setStartTime(25000);
    sf.setDuration(50000);
    sf.setSourceOffset(10000);
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter w(&buffer);
    sf.saveXML(&w);
    w.setDevice(NULL);
    buffer.close();
    const QString xml = QString::fromUtf8(buffer.data());
    QVERIFY2(xml.contains("SourceOffset=\"10000\""), qPrintable(xml));
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader r(&buffer);
    r.readNextStartElement();
    ShowFunction back(2);
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.sourceOffset(), quint32(10000));
    // An old show (no attribute) plays from the file's start; none is written for 0.
    ShowFunction plain(3);
    QCOMPARE(plain.sourceOffset(), quint32(0));
    plain.setFunctionID(5);
    QBuffer b2;
    b2.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter w2(&b2);
    plain.saveXML(&w2);
    w2.setDevice(NULL);
    QVERIFY(!QString::fromUtf8(b2.data()).contains("SourceOffset"));
    // A copy keeps the trim, and the song's bar 1 follows the file, not the clip.
    sf.setTempo(120, 500, ShowFunction::TempoManual);
    ShowFunction copy(4);
    copy.copyTempoFrom(&sf);
    QCOMPARE(copy.sourceOffset(), quint32(10000));
    copy.setStartTime(25000);
    copy.setDuration(50000);
    const QList<ShowSongTempo> songs = Show::songTemposOf(QList<ShowFunction *>() << &copy);
    QCOMPARE(songs.count(), 1);
    QCOMPARE(songs[0].originMs, 25000.0 - 10000.0 + 500.0);
}

void ShowFunction_Test::aSongsTempoIsSavedWithTheItem()
{
    auto roundTrip = [](const ShowFunction &sf, ShowFunction &out, QString *xml)
    {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly | QIODevice::Text);
        QXmlStreamWriter w(&buffer);
        sf.saveXML(&w);
        w.setDevice(NULL);
        buffer.close();
        *xml = QString::fromUtf8(buffer.data());
        buffer.open(QIODevice::ReadOnly | QIODevice::Text);
        QXmlStreamReader r(&buffer);
        r.readNextStartElement();
        return out.loadXML(r);
    };

    ShowFunction plain(1);
    plain.setFunctionID(5);
    plain.setStartTime(0);
    QCOMPARE(plain.tempoSource(), ShowFunction::TempoUnknown);
    QVERIFY(!plain.hasTempo());
    QString xml;
    ShowFunction back0(2);
    QVERIFY(roundTrip(plain, back0, &xml));
    QVERIFY(!xml.contains("Tempo"));                     // never looked at: nothing saved

    ShowFunction song(3);
    song.setFunctionID(5);
    song.setStartTime(10000);
    song.setDuration(60000);
    song.setTempo(127.996, 370, ShowFunction::TempoDetected);
    QCOMPARE(song.tempoBpm(), 128.0);                      // two decimals
    QVERIFY(song.hasTempo());
    ShowFunction back(4);
    QVERIFY(roundTrip(song, back, &xml));
    QVERIFY2(xml.contains("Tempo=\"128.00\"") && xml.contains("Downbeat=\"370\"")
             && xml.contains("TempoSource=\"Detected\""), qPrintable(xml));
    QCOMPARE(back.tempoBpm(), 128.0);
    QCOMPARE(back.downbeatMs(), 370);
    QCOMPARE(back.tempoSource(), ShowFunction::TempoDetected);

    song.setTempo(92.5, -120, ShowFunction::TempoManual);
    QVERIFY(roundTrip(song, back, &xml));
    QCOMPARE(back.tempoBpm(), 92.5);
    QCOMPARE(back.downbeatMs(), -120);
    QCOMPARE(back.tempoSource(), ShowFunction::TempoManual);

    ShowFunction none(5);
    none.setTempo(0, 0, ShowFunction::TempoNone);           // looked at, no steady tempo
    QVERIFY(roundTrip(none, back, &xml));
    QCOMPARE(back.tempoSource(), ShowFunction::TempoNone);
    QVERIFY(!back.hasTempo());

    ShowFunction copy(6);
    copy.copyTempoFrom(&song);
    QCOMPARE(copy.tempoBpm(), 92.5);
    QCOMPARE(copy.tempoSource(), ShowFunction::TempoManual);

    // The songs with a tempo, by start; an overlap ends the earlier one.
    ShowFunction later(7);
    later.setStartTime(40000);
    later.setDuration(30000);
    later.setTempo(140, 0, ShowFunction::TempoDetected);
    const QList<ShowSongTempo> songs = Show::songTemposOf({ &later, &none, &song, &plain });
    QCOMPARE(songs.count(), 2);
    QCOMPARE(songs[0].start, 10000u);
    QCOMPARE(songs[0].end, 40000u);
    QCOMPARE(songs[0].originMs, 9880.0);
    QCOMPARE(songs[1].bpm, 140.0);
    QVERIFY(Show::songTempoAt(songs, 9999) == NULL);
    QCOMPARE(Show::songTempoAt(songs, 39999)->bpm, 92.5);
    QCOMPARE(Show::songTempoAt(songs, 40000)->bpm, 140.0);
    QVERIFY(Show::songTempoAt(songs, 70000) == NULL);
}

QTEST_APPLESS_MAIN(ShowFunction_Test)
