/*
  Q Light Controller Plus - Test Unit
  vcxypad_test.cpp

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#include <QFrame>
#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcinputsource.h"
#include "virtualconsole.h"
#include "qlcfixturedef.h"
#include "vcxypad_test.h"
#include "mastertimer.h"
#include "vcxypadarea.h"
#include "vcwidget.h"
#include "vcxypad.h"
#include "ctkrangeslider.h"
#include "vcframe.h"
#include "qlcfile.h"
#include "scene.h"
#include "efx.h"
#include "doc.h"
#undef private
#undef protected

#include "../../../engine/test/common/resource_paths.h"

void VCXYPad_Test::initTestCase()
{
    m_doc = new Doc(this);

    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir) == true);
}

void VCXYPad_Test::init()
{
    new VirtualConsole(NULL, m_doc);
}

void VCXYPad_Test::cleanup()
{
    delete VirtualConsole::instance();
    m_doc->clearContents();
}

void VCXYPad_Test::initial()
{
    QWidget w;

    VCXYPad pad(&w, m_doc);
    QCOMPARE(pad.objectName(), QString("VCXYPad"));
    QCOMPARE(pad.caption(), QString("XY Pad"));
    QCOMPARE(pad.frameStyle(), QFrame::Panel | QFrame::Sunken);
    QCOMPARE(pad.size(), QSize(230, 230));
    QVERIFY(pad.m_area != NULL);
    QVERIFY(pad.m_area->m_activePixmap.isNull() == false);
    QCOMPARE(pad.m_area->position(), QPointF(0, 0));
    QCOMPARE(pad.m_fixtures.size(), 0);
    QVERIFY(pad.m_vSlider != NULL);
    QVERIFY(pad.m_hSlider != NULL);
}

void VCXYPad_Test::fixtures()
{
    QWidget w;

    VCXYPad pad(&w, m_doc);

    VCXYPadFixture xyf1(m_doc);
    xyf1.setHead(GroupHead(1,0));

    pad.appendFixture(xyf1);
    QCOMPARE(pad.m_fixtures.size(), 1);
    pad.appendFixture(xyf1);
    QCOMPARE(pad.m_fixtures.size(), 1);

    VCXYPadFixture xyf2(m_doc);
    xyf2.setHead(GroupHead(2,5));

    pad.appendFixture(xyf2);
    QCOMPARE(pad.m_fixtures.size(), 2);
    pad.appendFixture(xyf2);
    QCOMPARE(pad.m_fixtures.size(), 2);
    pad.appendFixture(xyf1);
    QCOMPARE(pad.m_fixtures.size(), 2);

    pad.removeFixture(GroupHead(3,0));
    QCOMPARE(pad.m_fixtures.size(), 2);

    pad.removeFixture(GroupHead(1,0));
    QCOMPARE(pad.m_fixtures.size(), 1);
    QCOMPARE(pad.m_fixtures[0].head().fxi, quint32(2));
    QCOMPARE(pad.m_fixtures[0].head().head, 5);

    pad.appendFixture(xyf1);
    QCOMPARE(pad.m_fixtures.size(), 2);

    pad.clearFixtures();
    QCOMPARE(pad.m_fixtures.size(), 0);

    // Invalid fixture
    VCXYPadFixture xyf3(m_doc);
    pad.appendFixture(xyf3);
    QCOMPARE(pad.m_fixtures.size(), 0);
}

void VCXYPad_Test::copy()
{
    QWidget w;

    VCFrame parent(&w, m_doc);
    VCXYPad pad(&parent, m_doc);
    pad.setCaption("Dingdong");
    QPointF pt(50, 30);
    pad.m_area->setPosition(pt);

    VCXYPadFixture xyf1(m_doc);
    xyf1.setHead(GroupHead(1,5));
    pad.appendFixture(xyf1);

    VCXYPadFixture xyf2(m_doc);
    xyf2.setHead(GroupHead(2,7));
    pad.appendFixture(xyf2);

    VCXYPadFixture xyf3(m_doc);
    xyf3.setHead(GroupHead(3,9));
    pad.appendFixture(xyf3);

    VCXYPad* copy = qobject_cast<VCXYPad*> (pad.createCopy(&parent));
    QVERIFY(copy != NULL);
    QCOMPARE(copy->m_fixtures.size(), 3);
    QVERIFY(copy->m_fixtures[0] == xyf1);
    QVERIFY(copy->m_fixtures[1] == xyf2);
    QVERIFY(copy->m_fixtures[2] == xyf3);

    QVERIFY(&copy->m_fixtures[0] != &xyf1);
    QVERIFY(&copy->m_fixtures[1] != &xyf2);
    QVERIFY(&copy->m_fixtures[2] != &xyf3);

    QCOMPARE(copy->m_area->position(), pt);
    QCOMPARE(copy->size(), pad.size());
    QCOMPARE(copy->caption(), QString("Dingdong"));
}

void VCXYPad_Test::loadXML()
{
    QWidget w;

    QBuffer buffer;
    buffer.open(QIODevice::ReadWrite | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("XYPad");

    xmlWriter.writeStartElement("Position");
    xmlWriter.writeAttribute("X", "10");
    xmlWriter.writeAttribute("Y", "20");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Fixture");
    xmlWriter.writeAttribute("ID", "69");
    xmlWriter.writeAttribute("Head", "96");

    xmlWriter.writeStartElement("Axis");
    xmlWriter.writeAttribute("ID", "X");
    xmlWriter.writeAttribute("LowLimit", "0.1");
    xmlWriter.writeAttribute("HighLimit", "0.5");
    xmlWriter.writeAttribute("Reverse", "True");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Axis");
    xmlWriter.writeAttribute("ID", "Y");
    xmlWriter.writeAttribute("LowLimit", "0.2");
    xmlWriter.writeAttribute("HighLimit", "0.6");
    xmlWriter.writeAttribute("Reverse", "True");
    xmlWriter.writeEndElement();
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Fixture");
    xmlWriter.writeAttribute("ID", "50");
    xmlWriter.writeAttribute("Head", "55");

    xmlWriter.writeStartElement("Axis");
    xmlWriter.writeAttribute("ID", "X");
    xmlWriter.writeAttribute("LowLimit", "0.0");
    xmlWriter.writeAttribute("HighLimit", "1.0");
    xmlWriter.writeAttribute("Reverse", "False");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Axis");
    xmlWriter.writeAttribute("ID", "Y");
    xmlWriter.writeAttribute("LowLimit", "0.0");
    xmlWriter.writeAttribute("HighLimit", "1.0");
    xmlWriter.writeAttribute("Reverse", "False");
    xmlWriter.writeEndElement();
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("WindowState");
    xmlWriter.writeAttribute("Width", "42");
    xmlWriter.writeAttribute("Height", "69");
    xmlWriter.writeAttribute("X", "3");
    xmlWriter.writeAttribute("Y", "4");
    xmlWriter.writeAttribute("Visible", "True");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Appearance");
    QFont f(w.font());
    f.setPointSize(f.pointSize() + 3);
    xmlWriter.writeTextElement("Font", f.toString());
    xmlWriter.writeEndElement();
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Foobar");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);

    buffer.seek(0);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    VCXYPad pad(&w, m_doc);
    QVERIFY(pad.loadXML(xmlReader) == true);
    QCOMPARE(pad.m_fixtures.size(), 2);
    QCOMPARE(pad.pos(), QPoint(3, 4));
    QCOMPARE(pad.size(), QSize(42, 69));
    QCOMPARE(pad.m_area->position(), QPointF(10, 20));

    VCXYPadFixture fixture(m_doc);
    fixture.setHead(GroupHead(69, 96));
    QVERIFY(pad.m_fixtures.contains(fixture) == true);
    fixture.setHead(GroupHead(50, 55));
    QVERIFY(pad.m_fixtures.contains(fixture) == true);

    // now add Pan and Tilt tags and check that:
    // - an empty input is OK
    // - positions affect the pad area
    buffer.close();
    QByteArray bData = buffer.data();
    bData.replace("</XYPad>", "<Pan Position=\"23\" /><Tilt Position=\"35\" /></XYPad>");
    buffer.setData(bData);
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    buffer.seek(0);
    xmlReader.setDevice(&buffer);
    xmlReader.readNextStartElement();

    VCXYPad pad2(&w, m_doc);
    QVERIFY(pad2.loadXML(xmlReader) == true);
    QCOMPARE(pad.m_fixtures.size(), 2);
    QCOMPARE(pad.pos(), QPoint(3, 4));
    QCOMPARE(pad.size(), QSize(42, 69));
    QCOMPARE(pad2.m_area->position(), QPointF(23, 35));

    buffer.close();
    bData = buffer.data();
    bData.replace("<XYPad", "<YXPad");
    buffer.setData(bData);
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    buffer.seek(0);
    xmlReader.setDevice(&buffer);
    xmlReader.readNextStartElement();

    QVERIFY(pad.loadXML(xmlReader) == false);
}

void VCXYPad_Test::saveXML()
{
    QWidget w;

    VCXYPad pad(&w, m_doc);
    pad.show();
    w.show();
    pad.setCaption("MyPad");
    pad.resize(QSize(150, 200));
    pad.move(QPoint(10, 20));
    pad.m_area->setPosition(QPointF(23, 45));
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, 1)), VCXYPad::panInputSourceId);
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(2, 3)), VCXYPad::tiltInputSourceId);
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(4, 5)), VCXYPad::panFineInputSourceId);
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(6, 7)), VCXYPad::tiltFineInputSourceId);
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(1, 10)), VCXYPad::widthInputSourceId);
    pad.setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(3, 8)), VCXYPad::heightInputSourceId);
    QCOMPARE(pad.m_area->position(), QPointF(23, 45));
    QCOMPARE(pad.m_area->position(), QPointF(23, 45));

    VCXYPadFixture fixture1(m_doc);
    fixture1.setHead(GroupHead(11, 0));
    pad.appendFixture(fixture1);

    VCXYPadFixture fixture2(m_doc);
    fixture2.setHead(GroupHead(22, 0));
    pad.appendFixture(fixture2);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    int fixture = 0, position = 0, wstate = 0, appearance = 0;
    int pan = 0, tilt = 0, width = 0, height = 0;
    int panFine = 0, tiltFine = 0;

    QVERIFY(pad.saveXML(&xmlWriter) == true);

    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    QCOMPARE(xmlReader.name().toString(), QString("XYPad"));
    QCOMPARE(xmlReader.attributes().value("Caption").toString(), QString("MyPad"));

    while (xmlReader.readNextStartElement())
    {
        if (xmlReader.name().toString() == "Fixture")
        {
            fixture++;
            QVERIFY(xmlReader.attributes().value("ID") == QString("11") ||
                    xmlReader.attributes().value("ID") == QString("22"));
            QVERIFY(xmlReader.attributes().value("Head") == QString("0"));
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Position")
        {
            position++;
            QFAIL("Legacy tag found in saved XML!");
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Pan")
        {
            pan++;
            QCOMPARE(xmlReader.attributes().value("Position").toString(), QString("23"));
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("0"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("1"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Tilt")
        {
            tilt++;
            QCOMPARE(xmlReader.attributes().value("Position").toString(), QString("45"));
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("2"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("3"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "PanFine")
        {
            panFine++;
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("4"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("5"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "TiltFine")
        {
            tiltFine++;
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("6"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("7"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Width")
        {
            width++;
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("1"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("10"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Height")
        {
            height++;
            xmlReader.readNextStartElement();
            QCOMPARE(xmlReader.name().toString(), QString("Input"));
            QCOMPARE(xmlReader.attributes().value("Universe").toString(), QString("3"));
            QCOMPARE(xmlReader.attributes().value("Channel").toString(), QString("8"));
            xmlReader.skipCurrentElement();
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "WindowState")
        {
            wstate++;
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Appearance")
        {
            appearance++;
            xmlReader.skipCurrentElement();
        }
        else
        {
            QFAIL(QString("Unexpected tag: %1").arg(xmlReader.name().toString()).toUtf8().constData());
        }
    }

    QCOMPARE(fixture, 2);
    QCOMPARE(position, 0);
    QCOMPARE(pan, 1);
    QCOMPARE(tilt, 1);
    QCOMPARE(panFine, 1);
    QCOMPARE(tiltFine, 1);
    QCOMPARE(width, 1);
    QCOMPARE(height, 1);
    QCOMPARE(wstate, 1);
    QCOMPARE(appearance, 1);
}

void VCXYPad_Test::modeChange()
{
    //UniverseArray ua(512);
    QWidget w;

    Fixture* fxi = new Fixture(m_doc);
    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "DJScan250");
    QVERIFY(def != NULL);
    QLCFixtureMode* mode = def->modes().first();
    QVERIFY(mode != NULL);
    fxi->setFixtureDefinition(def, mode);
    m_doc->addFixture(fxi);

    VCXYPad* pad = new VCXYPad(&w, m_doc);
    pad->show();
    w.show();
    pad->resize(QSize(200, 200));

    VCXYPadFixture xy(m_doc);
    xy.setHead(GroupHead(fxi->id(), 0));
    pad->appendFixture(xy);
    QCOMPARE(pad->fixtures().size(), 1);
    QCOMPARE(pad->fixtures()[0].m_xMSB, QLCChannel::invalid());
    QCOMPARE(pad->fixtures()[0].m_xLSB, QLCChannel::invalid());

    m_doc->setMode(Doc::Operate);
    QVERIFY(pad->fixtures()[0].m_xMSB != QLCChannel::invalid());
    QVERIFY(pad->fixtures()[0].m_yMSB != QLCChannel::invalid());
    QCOMPARE(m_doc->masterTimer()->m_dmxSourceList.size(), 1);
    QCOMPARE(m_doc->masterTimer()->m_dmxSourceList[0], pad);
    /* The pad's position reaches the fixture's pan/tilt MSB. Read as uchar:
       a plain char is unsigned on ARM Linux (the Pi) and signed on x86 and
       Apple, and 255 or 128 must compare the same on both. */
    auto msbs = [&]() {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        pad->writeDMX(m_doc->masterTimer(), ua);
        ua.first()->processFaders();
        const QByteArray v = ua.first()->preGMValues();
        const int x = int(fxi->address()) + int(pad->fixtures()[0].m_xMSB);
        const int y = int(fxi->address()) + int(pad->fixtures()[0].m_yMSB);
        const QPair<uchar, uchar> out(uchar(v.at(x)), uchar(v.at(y)));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return out;
    };

    pad->m_area->setPosition(QPointF(256, 256));
    QCOMPARE(msbs(), qMakePair(uchar(255), uchar(255)));

    pad->m_area->setPosition(QPointF(128, 64));
    QCOMPARE(msbs(), qMakePair(uchar(128), uchar(64)));
    m_doc->setMode(Doc::Design);
    QCOMPARE(pad->fixtures()[0].m_xMSB, QLCChannel::invalid());
    QCOMPARE(pad->fixtures()[0].m_yMSB, QLCChannel::invalid());
    delete pad;
    QCOMPARE(m_doc->masterTimer()->m_dmxSourceList.size(), 0);
}

void VCXYPad_Test::aPresetFunctionDeleted()
{
    QWidget w;
    VCXYPad pad(&w, m_doc);

    Scene *s = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(s));
    EFX *e = new EFX(m_doc);
    QVERIFY(m_doc->addFunction(e));

    // As a scene preset and an EFX preset clicked in Operate leave them:
    // held past the switch back to Design.
    pad.m_scene = s;
    pad.m_efx = e;

    m_doc->deleteFunction(s->id());
    QVERIFY(pad.m_scene == NULL);
    QVERIFY(pad.m_fadersMap.isEmpty());
    QVERIFY(pad.m_efx == e);            // not the one deleted
    m_doc->deleteFunction(e->id());
    QVERIFY(pad.m_efx == NULL);

    // A tick reads no freed scene.
    pad.writeDMX(m_doc->masterTimer(), QList<Universe *>());
}

void VCXYPad_Test::workedFromABoard()
{
    QWidget w;
    VCXYPad pad(&w, m_doc);
    Fixture *light = new Fixture(m_doc);
    light->setChannels(1);
    QVERIFY(m_doc->addFixture(light));
    EFX *circle = new EFX(m_doc);       // one with no lights ends by itself
    EFXFixture *ef = new EFXFixture(circle);
    ef->setHead(GroupHead(light->id(), 0));
    ef->setMode(EFXFixture::Dimmer);
    QVERIFY(circle->addFixture(ef));
    QVERIFY(m_doc->addFunction(circle));

    auto from = [](quint32 channel) {
        return QSharedPointer<QLCInputSource>(new QLCInputSource(0, channel));
    };
    pad.setInputSource(from(1), VCXYPad::panInputSourceId);
    pad.setInputSource(from(2), VCXYPad::tiltInputSourceId);

    VCXYPadPreset efx(16);
    efx.m_type = VCXYPadPreset::EFX;
    efx.m_name = "Circle";
    efx.m_funcID = circle->id();
    efx.m_inputSource = from(3);
    pad.addPreset(efx);
    VCXYPadPreset centre(17);
    centre.m_type = VCXYPadPreset::Position;
    centre.m_name = "Centre";
    centre.m_dmxPos = QPointF(127, 64);
    centre.m_inputSource = from(4);
    pad.addPreset(centre);

    m_doc->setMode(Doc::Operate);

    pad.slotInputValueChanged(0, 1, 255);
    pad.slotInputValueChanged(0, 2, 128);
    QPointF at = pad.m_area->position();
    QVERIFY2(at.x() > 254 && qAbs(at.y() - 128) < 1, qPrintable(QString("%1 %2").arg(at.x()).arg(at.y())));

    pad.slotInputValueChanged(0, 4, 127);
    QCOMPARE(pad.m_area->position(), QPointF(127, 64));

    pad.slotInputValueChanged(0, 3, 127);
    m_doc->masterTimer()->timerTick();
    QVERIFY(circle->isRunning() && !circle->stopped());

    // Its faders work the shape's window meanwhile, not the position
    const QPointF still = pad.m_area->position();
    pad.slotInputValueChanged(0, 1, 40);
    QCOMPARE(pad.m_area->position(), still);

    // Stop All: the faders place the heads again
    circle->stop(pad.functionParent());
    m_doc->masterTimer()->timerTick();
    QVERIFY(circle->stopped());
    pad.m_hRangeSlider->setPositions(0, 256);
    pad.slotRangeValueChanged();
    pad.slotInputValueChanged(0, 1, 255);
    QVERIFY(pad.m_area->position().x() > 254);

    m_doc->setMode(Doc::Design);
}

QTEST_MAIN(VCXYPad_Test)
