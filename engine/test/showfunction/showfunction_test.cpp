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

#include <cmath>
#include <QtTest>
#include <QSignalSpy>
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
    QCOMPARE(back.beatsPerBar(), 0);                       // the show's
    QVERIFY(!xml.contains("Meter"));

    // its own meter (a waltz): saved, and kept by a copy
    song.setBeatsPerBar(3);
    QVERIFY(roundTrip(song, back, &xml));
    QVERIFY2(xml.contains("Meter=\"3\""), qPrintable(xml));
    QCOMPARE(back.beatsPerBar(), 3);
    ShowFunction meterCopy(9);
    meterCopy.copyTempoFrom(&song);
    QCOMPARE(meterCopy.beatsPerBar(), 3);
    song.setBeatsPerBar(1);                               // no such meter: the show's
    QCOMPARE(song.beatsPerBar(), 0);
    QList<ShowFunction *> one;
    song.setBeatsPerBar(3);
    one << &song;
    QCOMPARE(Show::songTemposOf(one).first().beatsPerBar, 3);
    song.setBeatsPerBar(0);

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

void ShowFunction_Test::aSongsTempoMapCountsAcrossItsChanges()
{
    // 120 BPM from 2 s (bar 1 there), 100 BPM from 6 s (beat 8), 150 from 12 s
    QVector<TempoPoint> pts;
    TempoPoint a, b, c;
    a.ms = 2000; a.bpm = 120;
    b.ms = 6000; b.bpm = 100;
    c.ms = 12000; c.bpm = 150; c.manual = true;
    pts << c << a << b;                                     // any order
    const TempoMap map(pts, 2000);
    QCOMPARE(map.points().first().ms, 2000);
    QCOMPARE(map.beatAt(2000), 0.0);
    QCOMPARE(map.beatAt(6000), 8.0);                        // 4 s at 500 ms
    QCOMPARE(map.beatAt(12000), 18.0);                      // + 6 s at 600 ms
    QCOMPARE(map.beatAt(14000), 23.0);                      // + 2 s at 400 ms
    QCOMPARE(map.beatAt(1000), -2.0);                       // the intro: the first tempo, back
    QCOMPARE(map.msAtBeat(8.0), 6000.0);
    QCOMPARE(map.msAtBeat(8.5), 6300.0);                    // in the 100 BPM part
    QCOMPARE(map.msAtBeat(-2.0), 1000.0);
    QCOMPARE(map.bpmAt(5999), 120.0);
    QCOMPARE(map.bpmAt(6000), 100.0);
    QCOMPARE(map.bpmAt(0), 120.0);
    QCOMPARE(map.minBpm(), 100.0);
    QCOMPARE(map.maxBpm(), 150.0);
    QVERIFY(map.varies());
    // No jump at a change: the beat count is continuous either side of it
    for (double at : { 6000.0, 12000.0 })
        QVERIFY(qAbs(map.beatAt(at - 0.5) - map.beatAt(at + 0.5)) < 0.01);
    // A change part way through a beat: that beat is part long, part short
    TempoPoint mid;
    mid.ms = 2250; mid.bpm = 60;
    const TempoMap odd(QVector<TempoPoint>() << a << mid, 2000);
    QCOMPARE(odd.beatAt(2250), 0.5);
    QCOMPARE(odd.msAtBeat(1.0), 2750.0);
    // The bar 1 may be anywhere: counted from there
    const TempoMap later(pts, 6000);
    QCOMPARE(later.beatAt(6000), 0.0);
    QCOMPARE(later.beatAt(2000), -8.0);
    // On the timeline: the item's start later
    const TempoMap onShow = map.shifted(10000);
    QCOMPARE(onShow.beatAt(16000), 8.0);
    QCOMPARE(onShow.originMs(), 12000.0);

    // Saved as text, set by hand marked, and back
    const QString text = TempoMap::pointsToString(map.points());
    QCOMPARE(text, QStringLiteral("2000:120.00;6000:100.00;12000:150.00m"));
    QCOMPARE(TempoMap::pointsFromString(text), map.points());
    QVERIFY(TempoMap::pointsFromString(QStringLiteral("junk;5:;:7;10:-3")).isEmpty());
    // Review S2: a broken file's far-off points are none (no overflow when
    // the map is put on the timeline or counted)
    QVERIFY(TempoMap::pointsFromString(QStringLiteral("2147483000:120;-2147483000:121;-2147483648:90")).isEmpty());
    QCOMPARE(TempoMap::pointsFromString(QStringLiteral("100000000:120;100000001:121")).count(), 1);
    {
        TempoPoint distant;
        distant.ms = 2147483000; distant.bpm = 120;
        TempoPoint ok;
        ok.ms = 1000; ok.bpm = 100;
        const TempoMap m(QVector<TempoPoint>() << distant << ok, 1000);
        QCOMPARE(m.points().count(), 1);
        const TempoMap moved = m.shifted(10000);
        QCOMPARE(moved.beatAt(11600), 1.0);
        TempoPoint edge;
        edge.ms = TempoPoint::MaxMs; edge.bpm = 120;
        // shifted past what a qint32 holds: dropped, nothing wraps
        QVERIFY(!TempoMap(QVector<TempoPoint>() << edge, 0).shifted(4.0e9).isValid());
        ShowFunction sf(9);
        sf.setTempo(120, 0, ShowFunction::TempoDetected);
        TempoPoint nan;
        nan.ms = 0; nan.bpm = std::nan("");
        sf.setTempoMap(QVector<TempoPoint>() << distant << nan << ok);
        QCOMPARE(sf.tempoPoints().count(), 1);
        QCOMPARE(sf.tempoPoints().first().ms, 1000);
    }

    // A detection keeps the points set by hand: a found one a beat before
    // to a bar after a set one gives way
    QVector<TempoPoint> found;
    TempoPoint f1, f2, f3;
    f1.ms = 2000; f1.bpm = 121;
    f2.ms = 11800; f2.bpm = 101;                            // a beat before the set 12 s
    f3.ms = 20000; f3.bpm = 140;
    found << f1 << f2 << f3;
    const QVector<TempoPoint> m = TempoMap::merged(found, map.points(), 4);
    QCOMPARE(m.count(), 3);
    QCOMPARE(m[0].bpm, 121.0);
    QCOMPARE(m[1].ms, 12000);
    QVERIFY(m[1].manual);
    QCOMPARE(m[2].bpm, 140.0);

    // On the item: saved and loaded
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
    ShowFunction song(1);
    song.setFunctionID(5);
    song.setStartTime(10000);
    song.setDuration(60000);
    song.setTempo(120, 2000, ShowFunction::TempoDetected);
    QSignalSpy changed(&song, &ShowFunction::tempoChanged);
    song.setTempoMap(pts, 2000);
    QCOMPARE(changed.count(), 1);
    song.setTempoMap(pts, 2000);                            // the same: no change
    QCOMPARE(changed.count(), 1);
    QCOMPARE(song.tempoPoints().count(), 3);
    QCOMPARE(song.tempoPoints().first().ms, 2000);          // by time
    QCOMPARE(song.tempoMap().beatAt(12000), 18.0);
    QString xml;
    ShowFunction back(2);
    QVERIFY(roundTrip(song, back, &xml));
    QVERIFY2(xml.contains("TempoMap=\"2000:120.00;6000:100.00;12000:150.00m\"")
             && xml.contains("TempoFrom=\"2000\""), qPrintable(xml));
    QCOMPARE(back.tempoPoints(), song.tempoPoints());
    QCOMPARE(back.tempoSteadyFromMs(), 2000);
    QCOMPARE(back.tempoMap(), song.tempoMap());

    // An older show: the one tempo, as before
    {
        QBuffer buffer;
        buffer.setData("<ShowFunction ID=\"5\" StartTime=\"0\" Duration=\"60000\" Tempo=\"92.00\" "
                       "Downbeat=\"370\" TempoSource=\"Detected\"/>");
        buffer.open(QIODevice::ReadOnly | QIODevice::Text);
        QXmlStreamReader r(&buffer);
        r.readNextStartElement();
        ShowFunction old(3);
        QVERIFY(old.loadXML(r));
        QVERIFY(old.tempoPoints().isEmpty());
        QCOMPARE(old.tempoMap().bpmAt(50000), 92.0);
        QVERIFY(qAbs(old.tempoMap().beatAt(370 + 60000.0 / 92.0) - 1.0) < 1e-9);
    }

    // A copy keeps it; on the timeline it starts with the item
    ShowFunction copy(4);
    copy.copyTempoFrom(&song);
    QCOMPARE(copy.tempoPoints(), song.tempoPoints());
    QCOMPARE(copy.tempoSteadyFromMs(), 2000);
    const QList<ShowSongTempo> songs = Show::songTemposOf({ &song });
    QCOMPARE(songs.count(), 1);
    QCOMPARE(songs[0].beatAt(16000), 8.0);                  // the item's 6 s
    QCOMPARE(songs[0].bpmAt(22000), 150.0);
    QCOMPARE(songs[0].msAtBeat(18.0), 22000.0);
    QCOMPARE(songs[0].beatMsAt(17000), 600.0);

    // No tempo: no map
    song.setTempo(0, 0, ShowFunction::TempoNone);
    QVERIFY(song.tempoPoints().isEmpty());
    QCOMPARE(song.tempoSteadyFromMs(), 0);
    QVERIFY(!song.tempoMap().isValid());
}

QTEST_APPLESS_MAIN(ShowFunction_Test)
