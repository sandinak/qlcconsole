/*
  Q Light Controller Plus - Unit test
  scene_test.cpp

  Copyright (c) Heikki Junnila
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

#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <QBuffer>
#include "../common/stdprelude.h"
#include "fadeshape.h"
#define protected public
#define private public
#include "mastertimer_stub.h"
#include "qlcpalette.h"
#include "scenetransition.h"
#include "monitorproperties.h"
#include "fadechannel.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "scene_test.h"
#include "qlcchannel.h"
#include "universe.h"
#include "function.h"
#include "fixture.h"
#include "qlcfile.h"
#include "scene.h"
#include "chaser.h"
#include "doc.h"
#include "bus.h"
#undef private
#undef protected

#include "../common/resource_paths.h"

void Scene_Test::initTestCase()
{
    m_doc = new Doc(this);

    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir) == true);
}

void Scene_Test::cleanupTestCase()
{
    delete m_doc;
}

void Scene_Test::init()
{
}

void Scene_Test::cleanup()
{
    m_doc->clearContents();
}

void Scene_Test::initial()
{
    Scene s(m_doc);
    QVERIFY(s.type() == Function::SceneType);
    QVERIFY(s.name() == "New Scene");
    QVERIFY(s.values().size() == 0);
    QVERIFY(s.id() == Function::invalidId());
    QCOMPARE(s.m_legacyFadeBus, Bus::invalid());
}

void Scene_Test::values()
{
    Scene s(m_doc);
    QVERIFY(s.values().size() == 0);

    /* Value 3 to fixture 1's channel number 2 */
    s.setValue(1, 2, 3);
    QVERIFY(s.values().size() == 1);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 3);

    /* Value 6 to fixture 4's channel number 5 */
    SceneValue scv(4, 5, 6);
    s.setValue(scv);
    QVERIFY(s.values().size() == 2);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 3);
    QVERIFY(s.values().at(1).fxi == 4);
    QVERIFY(s.values().at(1).channel == 5);
    QVERIFY(s.values().at(1).value == 6);

    /* Replace previous value 3 with 15 for fixture 1's channel number 2 */
    s.setValue(1, 2, 15);
    QVERIFY(s.values().size() == 2);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 15);
    QVERIFY(s.values().at(1).fxi == 4);
    QVERIFY(s.values().at(1).channel == 5);
    QVERIFY(s.values().at(1).value == 6);

    QVERIFY(s.value(1, 2) == 15);
    QVERIFY(s.value(3, 2) == 0); // No such channel
    QVERIFY(s.value(4, 5) == 6);

    /* No channel 5 for fixture 1 in the scene, unset shouldn't happen */
    s.unsetValue(1, 5);
    QVERIFY(s.values().size() == 2);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 15);
    QVERIFY(s.values().at(1).fxi == 4);
    QVERIFY(s.values().at(1).channel == 5);
    QVERIFY(s.values().at(1).value == 6);

    /* Remove fixture 1's channel 2 from the scene */
    s.unsetValue(1, 2);
    QVERIFY(s.values().size() == 1);
    QVERIFY(s.values().at(0).fxi == 4);
    QVERIFY(s.values().at(0).channel == 5);
    QVERIFY(s.values().at(0).value == 6);

    /* No fixture 1 anymore */
    s.unsetValue(1, 2);
    QVERIFY(s.values().size() == 1);
    QVERIFY(s.values().at(0).fxi == 4);
    QVERIFY(s.values().at(0).channel == 5);
    QVERIFY(s.values().at(0).value == 6);

    /* Remove fixture 4's channel 5 from the scene */
    s.unsetValue(4, 5);
    QVERIFY(s.values().size() == 0);

    /* Unset unknown fixture value */
    s.unsetValue(42, 123);
    QVERIFY(s.values().size() == 0);

    /* set 3 fixtures, 4 values */
    s.setValue(1, 1, 255);
    s.setValue(2, 2, 255);
    s.setValue(4, 3, 255);
    s.setValue(1, 4, 255);
    QVERIFY(s.values().size() == 4);

    /* check 3 fixture IDs are set */
    QVERIFY(s.components().size() == 3);

    QVERIFY(s.checkValue(SceneValue(1, 1)) == true);
    QVERIFY(s.checkValue(SceneValue(7, 8)) == false);

    s.clear();
    QVERIFY(s.values().size() == 0);
}

void Scene_Test::colorValue()
{
    Doc* doc = new Doc(this);
    QList<Universe*> ua;
    ua.append(new Universe(0, new GrandMaster()));

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Generic", "Generic RGB");
    QVERIFY(def != NULL);

    QLCFixtureMode* mode = def->mode("Dimmer RGB");
    QVERIFY(mode != NULL);

    Fixture* fxi1 = new Fixture(doc);
    fxi1->setFixtureDefinition(def, mode);
    QCOMPARE(fxi1->channels(), quint32(4));
    fxi1->setAddress(0);
    fxi1->setUniverse(0);
    doc->addFixture(fxi1);

    QLCFixtureDef *def2 = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "PCC-250CMY");
    QVERIFY(def2 != NULL);

    QLCFixtureMode *mode2 = def2->mode("Mode 1");
    QVERIFY(mode2 != NULL);

    Fixture *fxi2 = new Fixture(doc);
    fxi2->setFixtureDefinition(def2, mode2);
    QCOMPARE(fxi2->channels(), quint32(12));
    fxi2->setAddress(50);
    fxi2->setUniverse(0);
    doc->addFixture(fxi2);

    QLCFixtureDef *def3 = m_doc->fixtureDefCache()->fixtureDef("Showtec", "Phantom 95 LED Spot");
    QVERIFY(def3 != NULL);

    QLCFixtureMode *mode3 = def3->mode("15 Channels");
    QVERIFY(mode3 != NULL);

    Fixture *fxi3 = new Fixture(doc);
    fxi3->setFixtureDefinition(def3, mode3);
    QCOMPARE(fxi3->channels(), quint32(15));
    fxi3->setAddress(80);
    fxi3->setUniverse(0);
    doc->addFixture(fxi3);

    Scene* s1 = new Scene(doc);
    QVERIFY(s1->values().size() == 0);
    doc->addFunction(s1);

    /* set color of RGB fixture */
    s1->setValue(fxi1->id(), 0, 255);
    s1->setValue(fxi1->id(), 1, 50);
    s1->setValue(fxi1->id(), 2, 100);
    s1->setValue(fxi1->id(), 3, 200);

    /* set color of CMY fixture */
    s1->setValue(fxi2->id(), 1, 200);
    s1->setValue(fxi2->id(), 2, 100);
    s1->setValue(fxi2->id(), 3, 50);

    /* set color of a color wheel (light green) */
    s1->setValue(fxi3->id(), 5, 45);

    QVERIFY(s1->values().size() == 8);

    QColor cmyCol;
    cmyCol.setCmyk(200, 100, 50, 0);
    QVERIFY(s1->colorValue(fxi1->id()) == QColor(50, 100, 200));
    QVERIFY(s1->colorValue(fxi2->id()) == QColor(cmyCol.red(), cmyCol.green(), cmyCol.blue()));
    QVERIFY(s1->colorValue(fxi3->id()) == QColor(85, 255, 0));
}

void Scene_Test::channelGroup()
{
    Scene s(m_doc);
    QVERIFY(s.channelGroups().count() == 0);
    QVERIFY(s.channelGroupsLevels().count() == 0);

    ChannelsGroup *cg = new ChannelsGroup(m_doc);
    cg->addChannel(0, 1);
    cg->addChannel(0, 2);
    cg->addChannel(0, 3);
    m_doc->addChannelsGroup(cg);

    /* add a channel group */
    s.addChannelGroup(cg->id());
    QVERIFY(s.channelGroups().count() == 1);
    QVERIFY(s.channelGroupsLevels().count() == 1);

    /* do not allow adding same group twice */
    s.addChannelGroup(cg->id());
    QVERIFY(s.channelGroups().count() == 1);
    QVERIFY(s.channelGroupsLevels().count() == 1);

    s.setChannelGroupLevel(cg->id(), 142);
    QVERIFY(s.channelGroups().count() == 1);
    QVERIFY(s.channelGroupsLevels().count() == 1);
    QVERIFY(s.channelGroupsLevels().at(0) == 142);

    /* remove an invalid group */
    s.removeChannelGroup(42);
    QVERIFY(s.channelGroups().count() == 1);

    /* remove a valid group */
    s.removeChannelGroup(cg->id());
    QVERIFY(s.channelGroups().count() == 0);
    QVERIFY(s.channelGroupsLevels().count() == 0);
}

void Scene_Test::fixtureRemoval()
{
    Scene s(m_doc);
    QVERIFY(s.values().size() == 0);

    s.setValue(1, 2, 3);
    s.setValue(4, 5, 6);
    QVERIFY(s.values().size() == 2);

    /* Simulate fixture removal signal with an uninteresting fixture id */
    s.slotFixtureRemoved(6);
    QVERIFY(s.values().size() == 2);

    /* Simulate fixture removal signal with a fixture in the scene */
    s.slotFixtureRemoved(4);
    QVERIFY(s.values().size() == 1);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 3);

    /* Simulate fixture removal signal with an invalid fixture id */
    s.slotFixtureRemoved(Fixture::invalidId());
    QVERIFY(s.values().size() == 1);
    QVERIFY(s.values().at(0).fxi == 1);
    QVERIFY(s.values().at(0).channel == 2);
    QVERIFY(s.values().at(0).value == 3);

    /* Simulate fixture removal signal with a fixture in the scene */
    s.slotFixtureRemoved(1);
    QVERIFY(s.values().size() == 0);
}

void Scene_Test::loadSuccess()
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("Function");
    xmlWriter.writeAttribute("Type", "Scene");

    xmlWriter.writeStartElement("Bus");
    xmlWriter.writeAttribute("Role", "Fade");
    xmlWriter.writeCharacters("5");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Speed");
    xmlWriter.writeAttribute("FadeIn", "500");
    xmlWriter.writeAttribute("FadeOut", "5000");
    xmlWriter.writeAttribute("Duration", "50000");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "5");
    xmlWriter.writeAttribute("Channel", "60");
    xmlWriter.writeCharacters("100");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "133");
    xmlWriter.writeAttribute("Channel", "4");
    xmlWriter.writeCharacters("59");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Foo");
    xmlWriter.writeAttribute("Fixture", "133");
    xmlWriter.writeAttribute("Channel", "4");
    xmlWriter.writeCharacters("59");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    Scene s(m_doc);
    QVERIFY(s.loadXML(xmlReader) == true);
    QVERIFY(s.fadeInSpeed() == 500);
    QVERIFY(s.fadeOutSpeed() == 5000);
    QVERIFY(s.duration() == 50000);
    QVERIFY(s.values().size() == 2);
    QVERIFY(s.value(5, 60) == 100);
    QVERIFY(s.value(133, 4) == 59);
}

void Scene_Test::loadWrongType()
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("Function");
    xmlWriter.writeAttribute("Type", "Chaser");

    xmlWriter.writeStartElement("Bus");
    xmlWriter.writeAttribute("Role", "Fade");
    xmlWriter.writeCharacters("5");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "5");
    xmlWriter.writeAttribute("Channel", "60");
    xmlWriter.writeCharacters("100");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "133");
    xmlWriter.writeAttribute("Channel", "4");
    xmlWriter.writeCharacters("59");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    Scene s(m_doc);
    QVERIFY(s.loadXML(xmlReader) == false);
}

void Scene_Test::loadWrongRoot()
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("Scene");
    xmlWriter.writeAttribute("Type", "Scene");

    xmlWriter.writeStartElement("Bus");
    xmlWriter.writeAttribute("Role", "Fade");
    xmlWriter.writeCharacters("5");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "5");
    xmlWriter.writeAttribute("Channel", "60");
    xmlWriter.writeCharacters("100");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Value");
    xmlWriter.writeAttribute("Fixture", "133");
    xmlWriter.writeAttribute("Channel", "4");
    xmlWriter.writeCharacters("59");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    Scene s(m_doc);
    QVERIFY(s.loadXML(xmlReader) == false);
}

void Scene_Test::save()
{
    Scene s(m_doc);
    s.setFadeInSpeed(100);
    s.setFadeOutSpeed(1000);
    s.setDuration(10000);

    QVERIFY(s.fixtures().count() == 0);
    s.setValue(0, 0, 100);
    s.setValue(3, 0, 150);
    s.setValue(3, 3, 10);
    s.setValue(3, 5, 100);
    /* verify that 2 fixture IDs have been added */
    QVERIFY(s.fixtures().count() == 2);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    QVERIFY(s.saveXML(&xmlWriter) == true);

    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    QVERIFY(xmlReader.name().toString() == "Function");
    QVERIFY(xmlReader.attributes().value("Type").toString() == "Scene");

    xmlReader.readNextStartElement();

    QVERIFY(xmlReader.name().toString() == "Speed");
    QVERIFY(xmlReader.attributes().value("FadeIn").toString() == "100");
    QVERIFY(xmlReader.attributes().value("FadeOut").toString() == "1000");
    QVERIFY(xmlReader.attributes().value("Duration").toString() == "10000");

    xmlReader.skipCurrentElement();
    xmlReader.readNextStartElement();

    QVERIFY(xmlReader.name().toString() == "FixtureVal");
    QVERIFY(xmlReader.attributes().value("ID").toString() == "0");
    QVERIFY(xmlReader.readElementText() == "0,100");

    xmlReader.readNextStartElement();

    QVERIFY(xmlReader.name().toString() == "FixtureVal");
    QVERIFY(xmlReader.attributes().value("ID").toString() == "3");
    QVERIFY(xmlReader.readElementText() == "0,150,3,10,5,100");
}

void Scene_Test::paletteFadeTime()
{
    Scene s(m_doc);

    // No override by default (both directions).
    s.addPalette(7);
    QCOMPARE(s.paletteFadeIn(7), -1);
    QCOMPARE(s.paletteFadeOut(7), -1);

    // Independent in/out overrides (incl. 0 = snap) are remembered.
    s.setPaletteFade(7, 2000, 3000);
    QCOMPARE(s.paletteFadeIn(7), 2000);
    QCOMPARE(s.paletteFadeOut(7), 3000);
    s.setPaletteFade(7, 0, 1500);   // pulse: snap in, slow out
    QCOMPARE(s.paletteFadeIn(7), 0);
    QCOMPARE(s.paletteFadeOut(7), 1500);

    // Clearing only one direction keeps the other.
    s.setPaletteFade(7, -1, 1500);
    QCOMPARE(s.paletteFadeIn(7), -1);
    QCOMPARE(s.paletteFadeOut(7), 1500);

    // Clearing both drops the entry.
    s.setPaletteFade(7, -1, -1);
    QCOMPARE(s.paletteFadeIn(7), -1);
    QCOMPARE(s.paletteFadeOut(7), -1);

    // Removing the palette drops any override with it.
    s.setPaletteFade(7, 500, 500);
    s.addPalette(9);
    s.setPaletteFade(9, 1500, 2500);
    s.removePalette(7);
    QCOMPARE(s.paletteFadeIn(7), -1);
    QCOMPARE(s.paletteFadeIn(9), 1500);
    QCOMPARE(s.paletteFadeOut(9), 2500);

    // XML round-trip: only the palette with an override carries FadeIn/FadeOut.
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);
    QVERIFY(s.saveXML(&xmlWriter) == true);
    xmlWriter.setDevice(NULL);
    buffer.close();

    Scene s2(m_doc);
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();
    QVERIFY(s2.loadXML(xmlReader) == true);
    QVERIFY(s2.palettes().contains(9));
    QCOMPARE(s2.paletteFadeIn(9), 1500);
    QCOMPARE(s2.paletteFadeOut(9), 2500);

    // Legacy single-value FadeTime attribute loads as fade-in only.
    const char *legacy =
        "<Function Type=\"Scene\" Name=\"L\">"
        "<Palette ID=\"4\" FadeTime=\"800\"/>"
        "</Function>";
    Scene s4(m_doc);
    QXmlStreamReader legacyReader(legacy);
    legacyReader.readNextStartElement();
    QVERIFY(s4.loadXML(legacyReader) == true);
    QCOMPARE(s4.paletteFadeIn(4), 800);
    QCOMPARE(s4.paletteFadeOut(4), -1);

    // copyFrom carries the override map.
    Scene s3(m_doc);
    QVERIFY(s3.copyFrom(&s2) == true);
    QCOMPARE(s3.paletteFadeIn(9), 1500);
    QCOMPARE(s3.paletteFadeOut(9), 2500);
}

void Scene_Test::aTriedOnPalettePlaysButIsNotKept()
{
    Doc *doc = new Doc(this);
    MasterTimer timer(doc);

    Fixture *fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);                          // one dimmer
    QVERIFY(doc->addFixture(fxi));

    QLCPalette *low = new QLCPalette(QLCPalette::Dimmer, doc);
    low->setValue(40);
    QVERIFY(doc->addPalette(low));
    QLCPalette *trial = new QLCPalette(QLCPalette::Dimmer, doc);
    trial->setValue(200);
    QVERIFY(doc->addPalette(trial));
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, doc);
    QVERIFY(doc->addPalette(fx));

    Scene *look = new Scene(doc);
    look->setFadeInSpeed(0);
    look->setFadeOutSpeed(0);
    look->addFixture(fxi->id());                  // a target, no looks yet
    QVERIFY(doc->addFunction(look));
    QCOMPARE(look->trialPalette(), QLCPalette::invalidId());
    QVERIFY(look->runtimePalettes().isEmpty());

    // Tried on an empty look: it plays (and the look doesn't self-stop).
    look->setTrialPalette(trial->id());
    QCOMPARE(look->trialPalette(), trial->id());
    QVERIFY(look->palettes().isEmpty());
    QCOMPARE(look->runtimePalettes(), QList<quint32>() << trial->id());
    look->start(&timer, FunctionParent::master());
    timer.timerTick();
    QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QCOMPARE(int(uchar(ua[0]->preGMValues()[0])), 200);
    QVERIFY(look->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);
    look->stop(FunctionParent::master());
    timer.timerTick();

    // With the look's own palette: the trial plays AFTER it, so it wins.
    look->addPalette(low->id());
    QCOMPARE(look->runtimePalettes(), QList<quint32>() << low->id() << trial->id());
    look->start(&timer, FunctionParent::master());
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QCOMPARE(int(uchar(ua[0]->preGMValues()[0])), 200);
    doc->inputOutputMap()->releaseUniverses(false);
    look->stop(FunctionParent::master());
    timer.timerTick();

    // Never saved, never copied.
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xml(&buffer);
    QVERIFY(look->saveXML(&xml));
    xml.writeEndDocument();
    const QString saved = QString(buffer.data());
    QVERIFY2(saved.contains(QString("ID=\"%1\"").arg(low->id())), qPrintable(saved));
    QVERIFY2(!saved.contains(QString("<Palette ID=\"%1\"").arg(trial->id())), qPrintable(saved));
    Scene *copy = qobject_cast<Scene*>(look->createCopy(doc));
    QVERIFY(copy != NULL);
    QCOMPARE(copy->trialPalette(), QLCPalette::invalidId());
    QCOMPARE(copy->runtimePalettes(), QList<quint32>() << low->id());

    // Already one of the look's: listed once. An Effect is never tried on.
    look->setTrialPalette(low->id());
    QCOMPARE(look->runtimePalettes(), QList<quint32>() << low->id());
    look->setTrialPalette(fx->id());
    QCOMPARE(look->runtimePalettes(), QList<quint32>() << low->id());
    look->setTrialPalette(QLCPalette::invalidId());
    QCOMPARE(look->runtimePalettes(), QList<quint32>() << low->id());
}

void Scene_Test::lookScope()
{
    Scene s(m_doc);

    // Unset by default — distinct from an explicit WholeStage declaration.
    QCOMPARE(s.lookScope(), Scene::ScopeUnset);
    QCOMPARE(s.lookScopeGroupId(), FixtureGroup::invalidId());

    s.setLookScope(Scene::ScopeWholeStage);
    QCOMPARE(s.lookScope(), Scene::ScopeWholeStage);
    QCOMPARE(s.lookScopeGroupId(), FixtureGroup::invalidId());

    s.setLookScope(Scene::ScopeGroup, 7);
    QCOMPARE(s.lookScope(), Scene::ScopeGroup);
    QCOMPARE(s.lookScopeGroupId(), quint32(7));

    // Switching away from ScopeGroup drops the stale group id.
    s.setLookScope(Scene::ScopeWholeStage);
    QCOMPARE(s.lookScopeGroupId(), FixtureGroup::invalidId());

    // XML round-trip: WholeStage.
    QBuffer wsBuffer;
    wsBuffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter wsWriter(&wsBuffer);
    QVERIFY(s.saveXML(&wsWriter) == true);
    wsWriter.setDevice(NULL);
    wsBuffer.close();

    Scene wsLoaded(m_doc);
    wsBuffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader wsReader(&wsBuffer);
    wsReader.readNextStartElement();
    QVERIFY(wsLoaded.loadXML(wsReader) == true);
    QCOMPARE(wsLoaded.lookScope(), Scene::ScopeWholeStage);

    // XML round-trip: a specific group.
    s.setLookScope(Scene::ScopeGroup, 12);
    QBuffer grpBuffer;
    grpBuffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter grpWriter(&grpBuffer);
    QVERIFY(s.saveXML(&grpWriter) == true);
    grpWriter.setDevice(NULL);
    grpBuffer.close();

    Scene grpLoaded(m_doc);
    grpBuffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader grpReader(&grpBuffer);
    grpReader.readNextStartElement();
    QVERIFY(grpLoaded.loadXML(grpReader) == true);
    QCOMPARE(grpLoaded.lookScope(), Scene::ScopeGroup);
    QCOMPARE(grpLoaded.lookScopeGroupId(), quint32(12));

    // An old workspace with no LookScope attribute at all loads as Unset —
    // the whole point of not writing the attribute when it's unset.
    const char *legacy = "<Function Type=\"Scene\" Name=\"Old\"/>";
    Scene legacyLoaded(m_doc);
    QXmlStreamReader legacyReader(legacy);
    legacyReader.readNextStartElement();
    QVERIFY(legacyLoaded.loadXML(legacyReader) == true);
    QCOMPARE(legacyLoaded.lookScope(), Scene::ScopeUnset);

    // copyFrom carries the scope.
    Scene copy(m_doc);
    QVERIFY(copy.copyFrom(&grpLoaded) == true);
    QCOMPARE(copy.lookScope(), Scene::ScopeGroup);
    QCOMPARE(copy.lookScopeGroupId(), quint32(12));
}

void Scene_Test::copyFrom()
{
    Scene s1(m_doc);
    s1.setName("First");
    s1.setFadeInSpeed(100);
    s1.setFadeOutSpeed(1000);
    s1.setDuration(10000);
    s1.setValue(1, 2, 3);
    s1.setValue(4, 5, 6);
    s1.setValue(7, 8, 9);

    /* Verify that scene contents are copied */
    Scene s2(m_doc);
    QSignalSpy spy(&s2, SIGNAL(changed(quint32)));
    QVERIFY(s2.copyFrom(&s1) == true);
    QCOMPARE(spy.size(), 1);
    QVERIFY(s2.name() == s1.name());
    QVERIFY(s2.fadeInSpeed() == 100);
    QVERIFY(s2.fadeOutSpeed() == 1000);
    QVERIFY(s2.duration() == 10000);
    QVERIFY(s2.value(1, 2) == 3);
    QVERIFY(s2.value(4, 5) == 6);
    QVERIFY(s2.value(7, 8) == 9);

    /* Verify that a Scene gets a copy only from another Scene */
    Chaser c(m_doc);
    QVERIFY(s2.copyFrom(&c) == false);

    /* Make a third Scene */
    Scene s3(m_doc);
    s3.setName("Third");
    s3.setFadeInSpeed(200);
    s3.setFadeOutSpeed(2000);
    s3.setDuration(20000);
    s3.setValue(3, 1, 2);
    s3.setValue(6, 4, 5);
    s3.setValue(9, 7, 8);

    /* Verify that copying TO the same Scene a second time succeeds */
    QVERIFY(s2.copyFrom(&s3) == true);
    QVERIFY(s2.name() == s3.name());
    QVERIFY(s2.fadeInSpeed() == 200);
    QVERIFY(s2.fadeOutSpeed() == 2000);
    QVERIFY(s2.duration() == 20000);
    QVERIFY(s2.value(3, 1) == 2);
    QVERIFY(s2.value(6, 4) == 5);
    QVERIFY(s2.value(9, 7) == 8);
}

void Scene_Test::createCopy()
{
    Doc doc(this);

    Scene* s1 = new Scene(m_doc);
    s1->setName("First");
    s1->setFadeInSpeed(200);
    s1->setFadeOutSpeed(2000);
    s1->setDuration(20000);
    s1->setValue(1, 2, 3);
    s1->setValue(4, 5, 6);
    s1->setValue(7, 8, 9);

    doc.addFunction(s1);
    QVERIFY(s1->id() != Function::invalidId());

    Function* f = s1->createCopy(&doc);
    QVERIFY(f != NULL);
    QVERIFY(f != s1);
    QVERIFY(f->id() != s1->id());

    Scene* copy = qobject_cast<Scene*> (f);
    QVERIFY(copy != NULL);
    QVERIFY(copy->fadeInSpeed() == 200);
    QVERIFY(copy->fadeOutSpeed() == 2000);
    QVERIFY(copy->duration() == 20000);
    QVERIFY(copy->values().size() == 3);
    QVERIFY(copy->value(1, 2) == 3);
    QVERIFY(copy->value(4, 5) == 6);
    QVERIFY(copy->value(7, 8) == 9);
}

void Scene_Test::preRunPostRun()
{
    Doc* doc = new Doc(this);
    QList<Universe*> ua;
    ua.append(new Universe(0, new GrandMaster()));
    MasterTimerStub timer(m_doc, ua);

    Fixture* fxi = new Fixture(doc);
    fxi->setName("Test Fixture");
    fxi->setAddress(15);
    fxi->setUniverse(0);
    fxi->setChannels(10);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setName("First");
    s1->setValue(fxi->id(), 0, 123);
    s1->setValue(fxi->id(), 7, 45);
    s1->setValue(fxi->id(), 3, 67);
    doc->addFunction(s1);

    QVERIFY(s1->m_fadersMap.isEmpty());
    s1->preRun(&timer);
    QVERIFY(s1->m_fadersMap.isEmpty());

    s1->write(&timer, ua);
    QVERIFY(s1->m_fadersMap.count() == 1);

    s1->postRun(&timer, ua);
    QVERIFY(s1->m_fadersMap.isEmpty());

    delete doc;
}

void Scene_Test::flashUnflash()
{
    Doc *doc = new Doc(this);
    QList<Universe*> ua;
    MasterTimer timer(doc);

    Fixture *fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(10);
    doc->addFixture(fxi);

    Scene *s1 = new Scene(doc);
    s1->setName("First");
    s1->setValue(fxi->id(), 0, 123);
    s1->setValue(fxi->id(), 1, 45);
    s1->setValue(fxi->id(), 2, 67);
    doc->addFunction(s1);

    QVERIFY(timer.m_dmxSourceList.size() == 0);

    s1->flash(&timer, false, false);
    QVERIFY(timer.m_dmxSourceList.size() == 1);
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->flashing() == true);

    ua = doc->inputOutputMap()->claimUniverses();
    s1->writeDMX(&timer, ua);
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == char(123));
    QVERIFY(ua[0]->preGMValues()[1] == char(45));
    QVERIFY(ua[0]->preGMValues()[2] == char(67));
    doc->inputOutputMap()->releaseUniverses(false);

    s1->flash(&timer, false, false);
    QVERIFY(timer.m_dmxSourceList.size() == 1);
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->flashing() == true);

    ua = doc->inputOutputMap()->claimUniverses();
    s1->writeDMX(&timer, ua);
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == char(123));
    QVERIFY(ua[0]->preGMValues()[1] == char(45));
    QVERIFY(ua[0]->preGMValues()[2] == char(67));
    doc->inputOutputMap()->releaseUniverses(false);

    s1->unFlash(&timer);
    QVERIFY(timer.m_dmxSourceList.size() == 1);
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->flashing() == false);

    ua = doc->inputOutputMap()->claimUniverses();
    s1->writeDMX(&timer, ua);
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == char(0));
    QVERIFY(ua[0]->preGMValues()[1] == char(0));
    QVERIFY(ua[0]->preGMValues()[2] == char(0));
    doc->inputOutputMap()->releaseUniverses(false);

    QVERIFY(timer.m_dmxSourceList.size() == 0);
}

/* Upstream cfb5138d (ported): a scene that names a look the file doesn't
   have kept its id, and a palette made later with that id joined the scene
   unasked. postLoad() drops it (and its fade), keeps the looks that exist,
   and doesn't mark the show edited. */
void Scene_Test::aMissingLookIsDroppedOnLoad()
{
    Doc *doc = new Doc(this);
    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, doc);
    dim->setValue(120);
    QVERIFY(doc->addPalette(dim));

    Scene *look = new Scene(doc);
    QVERIFY(doc->addFunction(look));
    look->addPalette(dim->id());
    const quint32 missing = dim->id() + 40;
    look->addPalette(missing);
    look->setPaletteFade(missing, 300, 300);
    doc->resetModified();
    QSignalSpy changed(look, SIGNAL(changed(quint32)));

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("refers to looks that are not in the file"));
    look->postLoad();
    QCOMPARE(look->palettes(), QList<quint32>() << dim->id());
    QCOMPARE(look->paletteFadeIn(missing), -1);
    QCOMPARE(changed.count(), 0);
    QCOMPARE(doc->isModified(), false);

    // A palette made later under that id is not the scene's
    QLCPalette *later = new QLCPalette(QLCPalette::Dimmer, doc);
    QVERIFY(doc->addPalette(later, missing));
    QCOMPARE(look->palettes(), QList<quint32>() << dim->id());
}

/* Upstream 260f516c (ported): a flash wrote the scene's baked values only,
   so a look made of palettes -- most of ours -- flashed nothing. It writes
   what the look plays: baked values, then its looks on top (the later wins
   a channel, as in write()); an Effect look is the effect runner's. */
void Scene_Test::aLookFlashesItsPalettes()
{
    Doc *doc = new Doc(this);
    MasterTimer timer(doc);

    Fixture *fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(2);                          // two dimmers
    QVERIFY(doc->addFixture(fxi));

    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, doc);
    dim->setValue(200);
    QVERIFY(doc->addPalette(dim));
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, doc);
    QVERIFY(doc->addPalette(fx));

    Scene *look = new Scene(doc);
    look->addFixture(fxi->id());
    look->addPalette(dim->id());
    look->addPalette(fx->id());
    QVERIFY(doc->addFunction(look));

    look->flash(&timer, false, false);
    QVERIFY(look->flashing());
    QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
    look->writeDMX(&timer, ua);
    ua[0]->processFaders();
    QCOMPARE(int(uchar(ua[0]->preGMValues()[0])), 200);
    QCOMPARE(int(uchar(ua[0]->preGMValues()[1])), 200);
    doc->inputOutputMap()->releaseUniverses(false);
    look->unFlash(&timer);
    ua = doc->inputOutputMap()->claimUniverses();
    look->writeDMX(&timer, ua);
    ua[0]->processFaders();
    doc->inputOutputMap()->releaseUniverses(false);

    // A baked value under a look: the look wins its channel, as when it plays
    look->setValue(fxi->id(), 0, 30);
    look->flash(&timer, false, false);
    ua = doc->inputOutputMap()->claimUniverses();
    look->writeDMX(&timer, ua);
    ua[0]->processFaders();
    QCOMPARE(int(uchar(ua[0]->preGMValues()[0])), 200);
    QCOMPARE(int(uchar(ua[0]->preGMValues()[1])), 200);
    doc->inputOutputMap()->releaseUniverses(false);
    look->unFlash(&timer);
}

/* "just crashed": a scene with a fixture from the inventory (not patched,
   so its channels are inert, at the INVALID address) aborted the engine
   thread on its first tick -- the fader read the universe at that address,
   -1 as an int (Universe::preGMValue -> QByteArray::at asserts). It plays:
   the patched fixture's values go out, the unpatched one sends nothing. */
void Scene_Test::aSceneWithAnUnpatchedFixturePlaysWithoutCrashing()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);

    Fixture* patched = new Fixture(doc);
    patched->setAddress(0);
    patched->setUniverse(0);
    patched->setChannels(4);
    QVERIFY(doc->addFixture(patched));

    Fixture* staged = new Fixture(doc);
    staged->setChannels(4);
    staged->setPatched(false);          // in the inventory
    QVERIFY(doc->addFixture(staged));

    Scene* s1 = new Scene(doc);
    s1->setFadeInSpeed(0);
    s1->setFadeOutSpeed(0);
    s1->setName("Mixed");
    s1->setValue(patched->id(), 0, 200);
    s1->setValue(staged->id(), 0, 255);
    s1->setValue(staged->id(), 1, 255);
    doc->addFunction(s1);

    s1->start(&timer, FunctionParent::master());
    timer.timerTick();
    timer.timerTick();
    QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QCOMPARE(uchar(ua[0]->preGMValues()[0]), uchar(200));
    // Nothing landed on the staged fixture's placeholder 0/0 channels.
    QCOMPARE(uchar(ua[0]->preGMValues()[1]), uchar(0));
    doc->inputOutputMap()->releaseUniverses(false);

    // A negative address reads as nothing, not as a crash.
    QCOMPARE(ua[0]->preGMValue(-1), uchar(0));
    QCOMPARE(ua[0]->postGMValue(-1), uchar(0));

    /* "is it possible to visualize w/o patching": the unpatched fixture holds
       what it WOULD send, for the rig view -- and nothing reached a universe. */
    QCOMPARE(uchar(staged->channelValues().at(0)), uchar(255));
    QCOMPARE(uchar(staged->channelValues().at(1)), uchar(255));
    QCOMPARE(uchar(staged->channelValues().at(2)), uchar(0));

    s1->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
    {
        timer.timerTick();
        ua = doc->inputOutputMap()->claimUniverses();
        ua[0]->processFaders();             // as each engine frame does
        doc->inputOutputMap()->releaseUniverses(false);
    }
    // Stopped: what it showed goes too.
    QCOMPARE(uchar(staged->channelValues().at(0)), uchar(0));
    QCOMPARE(uchar(staged->channelValues().at(1)), uchar(0));
    // The doc is this test's child: the stack timer must go first.
}

void Scene_Test::writeHTPZeroTicks()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Universe*> ua;

    Fixture* fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(10);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setFadeInSpeed(0);
    s1->setFadeOutSpeed(0);
    s1->setName("First");
    s1->setValue(fxi->id(), 0, 255);
    s1->setValue(fxi->id(), 1, 127);
    s1->setValue(fxi->id(), 2, 0);
    doc->addFunction(s1);

    s1->start(&timer, FunctionParent::master());
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == (char) 255);
    QVERIFY(ua[0]->preGMValues()[1] == (char) 127);
    QVERIFY(ua[0]->preGMValues()[2] == (char) 0);
    QVERIFY(s1->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);

    s1->stop(FunctionParent::master());
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->isRunning() == true); // postRun has not been run yet, but..
    timer.timerTick();                // ..now it has.
    QVERIFY(s1->isRunning() == false);
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == (char) 0);
    QVERIFY(ua[0]->preGMValues()[1] == (char) 0);
    QVERIFY(ua[0]->preGMValues()[2] == (char) 0);
    doc->inputOutputMap()->releaseUniverses(false);
}

void Scene_Test::writeHTPTwoTicks()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Universe*> ua;

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "DJScan250");
    QVERIFY(def != NULL);

    QLCFixtureMode* mode = def->mode("Mode 1");
    QVERIFY(mode != NULL);

    Fixture* fxi = new Fixture(doc);
    fxi->setFixtureDefinition(def, mode);
    QCOMPARE(fxi->channels(), quint32(6));
    fxi->setAddress(0);
    fxi->setUniverse(0);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setName("First");
    s1->setFadeInSpeed(MasterTimer::tick() * 2);
    s1->setFadeOutSpeed(MasterTimer::tick() * 2);
    s1->setValue(fxi->id(), 5, 250); // HTP
    s1->setValue(fxi->id(), 0, 100); // LTP
    doc->addFunction(s1);

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 0);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 0);
    doc->inputOutputMap()->releaseUniverses(false);

    QVERIFY(s1->stopped() == true);
    s1->start(&timer, FunctionParent::master());
    timer.timerTick();

    QVERIFY(s1->stopped() == false);
    QVERIFY(s1->isRunning() == true);
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 125);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 50);
    doc->inputOutputMap()->releaseUniverses(false);

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);

    // Values stay up
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    ua[0]->write(5, 255); // Overridden in the next round
    ua[0]->write(0, 42);  // Not overridden in the next round
    doc->inputOutputMap()->releaseUniverses(false);

    // Values stay up, LTP is not written anymore
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);

    // Write a value when running (with HTP check)
    s1->setValue(SceneValue(fxi->id(), 5, 254), false, true);
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 254);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    doc->inputOutputMap()->releaseUniverses(false);

    // Write a value when running (no HTP check)
    s1->setValue(SceneValue(fxi->id(), 5, 180), false, false);
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 180);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    doc->inputOutputMap()->releaseUniverses(false);

    s1->stop(FunctionParent::master());
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->isRunning() == true);

    timer.timerTick();
    QVERIFY(s1->isRunning() == false);
    QVERIFY(s1->stopped() == true);
    // Now, the channels are inside MasterTimer's GenericFader to be zeroed out
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QCOMPARE(ua[0]->preGMValues()[5], (char) 90); // HTP fades out
    QCOMPARE(ua[0]->preGMValues()[0], (char) 100);  // LTP doesn't
    doc->inputOutputMap()->releaseUniverses(false);

    // Now, the channels are inside MasterTimer's GenericFader to be zeroed out
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 0);  // HTP fades out
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100); // LTP doesn't
    doc->inputOutputMap()->releaseUniverses(false);
}

void Scene_Test::writeHTPStopWhilePaused()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "DJScan250");
    QVERIFY(def != NULL);

    QLCFixtureMode* mode = def->mode("Mode 1");
    QVERIFY(mode != NULL);

    Fixture* fxi = new Fixture(doc);
    fxi->setFixtureDefinition(def, mode);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setName("First");
    s1->setFadeInSpeed(MasterTimer::tick() * 2);
    s1->setFadeOutSpeed(MasterTimer::tick() * 2);
    s1->setValue(fxi->id(), 5, 250); // HTP
    doc->addFunction(s1);

    // Run the faders for one tick and return the value of channel 5.
    // Universes are released before any check, so that a failure
    // doesn't leave them claimed
    int fadersCount = 0;
    auto tickAndRead = [&]()
    {
        timer.timerTick();
        QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
        ua[0]->processFaders();
        char value = ua[0]->preGMValues()[5];
        fadersCount = ua[0]->faders().count();
        doc->inputOutputMap()->releaseUniverses(false);
        return value;
    };

    s1->start(&timer, FunctionParent::master());
    tickAndRead();
    QCOMPARE(tickAndRead(), (char) 250);

    // Pause the Scene (e.g. its parent Show has been paused)
    s1->setPause(true);
    QCOMPARE(tickAndRead(), (char) 250);

    // Stop it while paused (e.g. a paused Show is stopped, or restarted
    // from a new cursor position)
    s1->stop(FunctionParent::master());

    // The fader must fade out and be removed, not be kept paused forever
    QCOMPARE(tickAndRead(), (char) 125);
    QVERIFY(s1->isRunning() == false);
    QCOMPARE(tickAndRead(), (char) 0);
    tickAndRead();
    QCOMPARE(fadersCount, 0);
}

void Scene_Test::writeHTPTwoTicksIntensity()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Universe*> ua;

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "DJScan250");
    QVERIFY(def != NULL);

    QLCFixtureMode* mode = def->mode("Mode 1");
    QVERIFY(mode != NULL);

    Fixture* fxi = new Fixture(doc);
    fxi->setFixtureDefinition(def, mode);
    QCOMPARE(fxi->channels(), quint32(6));
    fxi->setAddress(0);
    fxi->setUniverse(0);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setName("First");
    s1->setFadeInSpeed(MasterTimer::tick() * 2);
    s1->setFadeOutSpeed(MasterTimer::tick() * 2);
    s1->setValue(fxi->id(), 5, 250); // HTP
    s1->setValue(fxi->id(), 0, 100); // LTP
    doc->addFunction(s1);

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 0);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 0);
    doc->inputOutputMap()->releaseUniverses(false);

    s1->adjustAttribute(0.5, Function::Intensity);

    QVERIFY(s1->stopped() == true);
    s1->start(&timer, FunctionParent::master());
    timer.timerTick();

    QVERIFY(s1->stopped() == false);
    QVERIFY(s1->isRunning() == true);
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) floor((qreal(125) * qreal(0.5)) + 0.5));
    QVERIFY(ua[0]->preGMValues()[0] == (char) 50); // Intensity affects only HTP channels
    doc->inputOutputMap()->releaseUniverses(false);

    s1->adjustAttribute(1.0, Function::Intensity);

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);

    s1->adjustAttribute(0.2, Function::Intensity);

    // Values stay up
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) floor((qreal(250) * qreal(0.2)) + 0.5));
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    ua[0]->write(5, 255); // Overridden in the next round
    ua[0]->write(0, 42);  // Not overridden in the next round
    doc->inputOutputMap()->releaseUniverses(false);

    // Values stay up, LTP is not written anymore
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) floor((qreal(250) * qreal(0.2)) + 0.5));
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);
    QVERIFY(s1->stopped() == false);
    doc->inputOutputMap()->releaseUniverses(false);

    s1->stop(FunctionParent::master());
    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->isRunning() == true);

    timer.timerTick();
    QVERIFY(s1->isRunning() == false);
    QVERIFY(s1->stopped() == true);
    // Now, the channels are inside MasterTimer's GenericFader to be zeroed out
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) floor((qreal(125) * qreal(0.2)) + 0.5)); // HTP fades out
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100);  // LTP doesn't
    doc->inputOutputMap()->releaseUniverses(false);

    // Now, the channels are inside MasterTimer's GenericFader to be zeroed out
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[5] == (char) 0);  // HTP fades out
    QVERIFY(ua[0]->preGMValues()[0] == (char) 100); // LTP doesn't
    doc->inputOutputMap()->releaseUniverses(false);
}

void Scene_Test::writeLTPReady()
{
    Doc* doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Universe*> ua;

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Futurelight", "DJScan250");
    QVERIFY(def != NULL);

    QLCFixtureMode* mode = def->mode("Mode 1");
    QVERIFY(mode != NULL);

    Fixture* fxi = new Fixture(doc);
    fxi->setFixtureDefinition(def, mode);
    QCOMPARE(fxi->channels(), quint32(6));
    fxi->setAddress(0);
    fxi->setUniverse(0);
    doc->addFixture(fxi);

    Scene* s1 = new Scene(doc);
    s1->setName("First");
    s1->setFadeInSpeed(MasterTimer::tick() * 2);
    s1->setFadeOutSpeed(MasterTimer::tick() * 2);
    s1->setValue(fxi->id(), 0, 250); // LTP
    s1->setValue(fxi->id(), 1, 200); // LTP
    s1->setValue(fxi->id(), 2, 100); // LTP
    doc->addFunction(s1);

    QVERIFY(s1->stopped() == true);
    QVERIFY(s1->isRunning() == false);
    s1->start(&timer, FunctionParent::master());

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == (char) 125);
    QVERIFY(ua[0]->preGMValues()[1] == (char) 100);
    QVERIFY(ua[0]->preGMValues()[2] == (char) 50);
    doc->inputOutputMap()->releaseUniverses(false);

    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[1] == (char) 200);
    QVERIFY(ua[0]->preGMValues()[2] == (char) 100);
    doc->inputOutputMap()->releaseUniverses(false);

    QVERIFY(s1->stopped() == false);
    QVERIFY(s1->isRunning() == true);

    // LTP values stay on
    timer.timerTick();
    ua = doc->inputOutputMap()->claimUniverses();
    ua[0]->processFaders();
    QVERIFY(ua[0]->preGMValues()[0] == (char) 250);
    QVERIFY(ua[0]->preGMValues()[1] == (char) 200);
    QVERIFY(ua[0]->preGMValues()[2] == (char) 100);
    doc->inputOutputMap()->releaseUniverses(false);

    QVERIFY(s1->stopped() == false);
    QVERIFY(s1->isRunning() == true);
}

void Scene_Test::transitionTimingAndPlaces()
{
    // A held start: nothing until the delay, then the fade from there.
    FadeChannel fc;
    fc.setStart(0);
    fc.setTarget(200);
    fc.setFadeTime(1000);
    fc.setDelay(500);
    QCOMPARE(int(fc.nextStep(250)), 0);
    QCOMPARE(int(fc.nextStep(250)), 0);                    // 500: just reached
    QCOMPARE(int(fc.nextStep(500)), 100);                  // half way through its fade
    QCOMPARE(int(fc.nextStep(600)), 200);
    QVERIFY(fc.isReady());
    // One that cannot fade snaps -- but when it is reached, not at once.
    FadeChannel snap;
    snap.setStart(0);
    snap.setTarget(255);
    snap.setFadeTime(0);
    snap.setDelay(300);
    QCOMPARE(int(snap.nextStep(200)), 0);
    QCOMPARE(int(snap.nextStep(200)), 255);
    // setFadeTime() starts clean.
    fc.setDelay(400);
    fc.setFadeTime(100);
    QCOMPARE(fc.delay(), 0u);

    // Timing: a fade is everything together; a wipe spreads the starts.
    SceneTransition t;
    t.shape = SceneTransition::Fade;
    t.time = 2000;
    uint delay = 0, fade = 0;
    t.timing(0.9, delay, fade);
    QCOMPARE(delay, 0u);
    QCOMPARE(fade, 2000u);
    t.shape = SceneTransition::WipeUp;
    t.softness = 0.25;
    t.timing(0.0, delay, fade);
    QCOMPARE(delay, 0u);
    QCOMPARE(fade, 500u);
    t.timing(1.0, delay, fade);
    QCOMPARE(delay, 1500u);                                  // the last ends with the time
    QCOMPARE(t.progress(1.0, 1500), 0.0);
    QCOMPARE(t.progress(1.0, 1750), 0.5);
    QCOMPARE(t.progress(0.0, 2000), 1.0);

    // Places from where the fixtures are.
    Doc *doc = new Doc(this);
    QList<quint32> ids;
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fx = new Fixture(doc);
        fx->setChannels(1);
        fx->setAddress(quint32(i));
        QVERIFY(doc->addFixture(fx));
        // Stage right to stage left, and the middle one highest.
        doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0,
            QVector3D(1000.0f * i * 2, 0.0f, i == 1 ? 4.0f : 1.0f));   // x, y in mm; z in metres
        ids << fx->id();
    }
    const TransitionMap toLeft(doc, ids, SceneTransition::WipeToStageLeft);
    QVERIFY(toLeft.place(ids[0], 0) < toLeft.place(ids[1], 0));
    QVERIFY(toLeft.place(ids[1], 0) < toLeft.place(ids[2], 0));
    QCOMPARE(toLeft.place(ids[0], 0), 0.0);
    QCOMPARE(toLeft.place(ids[2], 0), 1.0);
    const TransitionMap toRight(doc, ids, SceneTransition::WipeToStageRight);
    QCOMPARE(toRight.place(ids[2], 0), 0.0);
    const TransitionMap up(doc, ids, SceneTransition::WipeUp);
    QVERIFY(up.place(ids[1], 0) > up.place(ids[0], 0));      // the high one last
    const TransitionMap out(doc, ids, SceneTransition::FromCentre);
    QVERIFY(out.place(ids[1], 0) < out.place(ids[0], 0));     // nearest the middle first
    const TransitionMap dissolve(doc, ids, SceneTransition::Dissolve);
    const TransitionMap again(doc, ids, SceneTransition::Dissolve);
    for (quint32 id : ids)
    {
        QVERIFY(dissolve.place(id, 0) >= 0.0 && dissolve.place(id, 0) < 1.0);
        QCOMPARE(dissolve.place(id, 0), again.place(id, 0));   // the same order every time
    }

    // Saved with the scene, and copied with it.
    Scene *sc = new Scene(doc);
    SceneTransition in;
    in.shape = SceneTransition::FromCentre;
    in.time = 3000;
    in.softness = 0.5;
    sc->setTransitionIn(in);
    SceneTransition outT;
    outT.shape = SceneTransition::Dissolve;
    outT.time = 1200;
    sc->setTransitionOut(outT);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    QVERIFY(sc->saveXML(&w));
    w.writeEndDocument();
    buf.close();
    QVERIFY(buf.data().contains("Shape=\"FromCentre\""));
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&buf);
    r.readNextStartElement();
    // Heap, not stack: the Doc owns them and deletes them with it.
    Scene *back = new Scene(doc);
    QVERIFY(back->loadXML(r));
    QVERIFY(back->transitionIn() == in);
    QVERIFY(back->transitionOut() == outT);
    Scene *copy = new Scene(doc);
    QVERIFY(copy->copyFrom(sc));
    QVERIFY(copy->transitionIn() == in);
    delete doc;
}

void Scene_Test::aLookWipesInAndOutAcrossTheStage()
{
    Doc *doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Fixture *> fx;
    for (int i = 0; i < 3; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setChannels(1);                      // a dimmer
        f->setAddress(quint32(i));
        f->setUniverse(0);
        QVERIFY(doc->addFixture(f));
        doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(3000.0f * i, 0.0f, 1.0f));
        fx << f;
    }
    Scene *s1 = new Scene(doc);
    for (Fixture *f : fx)
        s1->setValue(f->id(), 0, 200);
    SceneTransition wipe;
    wipe.shape = SceneTransition::WipeToStageLeft;
    wipe.time = MasterTimer::tick() * 20;
    wipe.softness = 0.2;
    s1->setTransitionIn(wipe);
    s1->setTransitionOut(wipe);
    doc->addFunction(s1);

    auto level = [&](int i) {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua[0]->processFaders();
        const int v = uchar(ua[0]->preGMValues()[i]);
        doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    auto tick = [&]() {
        timer.timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua[0]->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    };

    s1->start(&timer, FunctionParent::master());
    for (int k = 0; k < 6; ++k)
        tick();
    // Stage right first: the first up, the last not yet reached.
    QVERIFY2(level(0) > level(1) && level(1) >= level(2) && level(2) == 0,
             qPrintable(QString("%1 %2 %3").arg(level(0)).arg(level(1)).arg(level(2))));
    for (int k = 0; k < 20; ++k)
        tick();
    QCOMPARE(level(0), 200);
    QCOMPARE(level(1), 200);
    QCOMPARE(level(2), 200);

    // And away the same way: stage right goes first.
    s1->stop(FunctionParent::master());
    for (int k = 0; k < 7; ++k)
        tick();
    QVERIFY2(level(0) < level(1) && level(2) == 200,
             qPrintable(QString("%1 %2 %3").arg(level(0)).arg(level(1)).arg(level(2))));
    for (int k = 0; k < 25; ++k)
        tick();
    QCOMPARE(level(0), 0);
    QCOMPARE(level(2), 0);
    // The Doc goes with the test object (as in the other tests here): the
    // MasterTimer on the stack still holds it until this returns.
}

/* docs/features/build.md, Transitions: "It doesn't apply when the scene's
   tempo is Beats." The same wipe as above, on a Beats scene with no fades. */
void Scene_Test::aTransitionIsIgnoredWhenTheTempoIsBeats()
{
    Doc *doc = new Doc(this);
    MasterTimer timer(doc);
    QList<Fixture *> fx;
    for (int i = 0; i < 3; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setChannels(1);                      // a dimmer
        f->setAddress(quint32(i));
        f->setUniverse(0);
        QVERIFY(doc->addFixture(f));
        doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(3000.0f * i, 0.0f, 1.0f));
        fx << f;
    }
    SceneTransition wipe;
    wipe.shape = SceneTransition::WipeToStageLeft;
    wipe.time = MasterTimer::tick() * 20;
    wipe.softness = 0.2;
    auto makeScene = [&](Function::TempoType tempo) {
        Scene *s = new Scene(doc);
        doc->addFunction(s);
        for (Fixture *f : fx)
            s->setValue(f->id(), 0, 200);
        s->setTempoType(tempo);
        s->setFadeInSpeed(0);
        s->setFadeOutSpeed(0);
        s->setTransitionIn(wipe);
        s->setTransitionOut(wipe);
        return s;
    };
    // What the three read now (tick() has already laid the faders on).
    auto levels = [&]() {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        QList<int> v;
        for (int i = 0; i < 3; ++i)
            v << int(uchar(ua[0]->preGMValues()[i]));
        doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    auto tick = [&](int n) {
        for (int k = 0; k < n; ++k)
        {
            timer.timerTick();
            QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
            ua[0]->processFaders();
            doc->inputOutputMap()->releaseUniverses(false);
        }
    };
    auto str = [](const QList<int> &v) { return QString("%1 %2 %3").arg(v[0]).arg(v[1]).arg(v[2]); };

    // In Time the wipe is there: stage right comes up first, and goes first.
    Scene *timed = makeScene(Function::Time);
    timed->start(&timer, FunctionParent::master());
    tick(3);
    QList<int> v = levels();
    QVERIFY2(v[0] > 0 && v[2] == 0, qPrintable(str(v)));
    tick(30);
    QCOMPARE(levels(), QList<int>({ 200, 200, 200 }));
    timed->stop(FunctionParent::master());
    tick(3);
    v = levels();
    QVERIFY2(v[0] < 200 && v[2] == 200, qPrintable(str(v)));
    tick(30);
    QCOMPARE(levels(), QList<int>({ 0, 0, 0 }));

    // In Beats it isn't: all three arrive together, frame by frame. (With no
    // fade a Beats scene still lands on the next beat -- MasterTimer::
    // nextBeatTimeOffset() -- so how long it takes follows the clock; that
    // it is all three at once does not.)
    Scene *beats = makeScene(Function::Beats);
    QCOMPARE(beats->tempoType(), Function::Beats);
    QVERIFY(beats->transitionIn().isActive());      // set, just not applied
    QVERIFY(beats->transitionOut().isActive());
    beats->start(&timer, FunctionParent::master());
    for (int k = 0; k < 40; ++k)                    // 800 ms: past any beat at 120 BPM
    {
        tick(1);
        v = levels();
        QVERIFY2(v[0] == v[1] && v[1] == v[2], qPrintable(QString("tick %1: %2").arg(k).arg(str(v))));
    }
    QCOMPARE(levels(), QList<int>({ 200, 200, 200 }));

    // And away the same: no fade out, all three gone together at once.
    beats->stop(FunctionParent::master());
    tick(2);
    QCOMPARE(levels(), QList<int>({ 0, 0, 0 }));
}

/* Per-look delay and curve (0.7), as DMX: the look holds for its delay, then
   comes in over its fade on its curve; one with no curve of its own takes the
   cue's (inheritedFadeShape()), and with neither it is straight, as before. */
void Scene_Test::aLookWaitsThenFadesOnItsCurve()
{
    Doc *doc = new Doc(this);
    MasterTimer timer(doc);
    Fixture *fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    QVERIFY(doc->addFixture(fxi));
    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, doc);
    dim->setValue(200);
    QVERIFY(doc->addPalette(dim));

    // The level at each 20 ms tick from GO.
    auto play = [&](const Scene::PaletteFade &fade, int inherited) {
        Scene *look = new Scene(doc);
        look->addFixture(fxi->id());
        look->addPalette(dim->id());
        look->setPaletteFade(dim->id(), fade);
        doc->addFunction(look);
        look->setInheritedFadeShape(inherited);
        look->start(&timer, FunctionParent::master());
        QList<int> levels;
        for (int i = 0; i < 20; ++i)
        {
            timer.timerTick();
            QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
            ua[0]->processFaders();
            levels << int(uchar(ua[0]->preGMValues()[0]));
            doc->inputOutputMap()->releaseUniverses(false);
        }
        look->stop(FunctionParent::master());
        for (int i = 0; i < 3; ++i)
        {
            timer.timerTick();
            QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
            ua[0]->processFaders();
            doc->inputOutputMap()->releaseUniverses(false);
        }
        return levels;
    };
    auto check = [](const QList<int> &levels, int delayMs, int fadeMs, int shape, const char *what) {
        for (int i = 0; i < levels.count(); ++i)
        {
            const qreal p = qBound(0.0, ((i + 1) * 20.0 - delayMs) / fadeMs, 1.0);
            const int want = int(200 * FadeShape::at(shape, p));
            if (qAbs(levels.at(i) - want) > 1)
                return QString("%1: tick %2 is %3, wanted %4").arg(what).arg(i).arg(levels.at(i)).arg(want);
        }
        return QString();
    };
    Scene::PaletteFade fade;
    fade.fadeInMs = 200;
    fade.fadeOutMs = 0;
    QCOMPARE(check(play(fade, FadeShape::Linear), 0, 200, FadeShape::Linear, "plain"), QString());
    QCOMPARE(check(play(fade, FadeShape::EaseIn), 0, 200, FadeShape::EaseIn, "the cue's"), QString());
    fade.shape = FadeShape::SCurve;
    QCOMPARE(check(play(fade, FadeShape::EaseIn), 0, 200, FadeShape::SCurve, "its own"), QString());
    fade.delayMs = 100;
    QCOMPARE(check(play(fade, FadeShape::Linear), 100, 200, FadeShape::SCurve, "waits"), QString());

    // Saved with the scene; an untouched look writes nothing new.
    Scene s(doc);
    s.addPalette(dim->id());
    auto xml = [](Scene &from) {
        QByteArray out;
        QBuffer buffer(&out);
        buffer.open(QIODevice::WriteOnly | QIODevice::Text);
        QXmlStreamWriter w(&buffer);
        from.saveXML(&w);
        return out;
    };
    QVERIFY(!xml(s).contains("Delay") && !xml(s).contains("Curve"));
    s.setPaletteFade(dim->id(), fade);
    const QByteArray saved = xml(s);
    QVERIFY2(saved.contains("Delay=\"100\"") && saved.contains("Curve=\"Smooth\""), saved.constData());
    Scene back(doc);
    QXmlStreamReader r(saved);
    r.readNextStartElement();
    QVERIFY(back.loadXML(r));
    QVERIFY(back.paletteFade(dim->id()) == fade);
    // The times alone leave the delay and the curve.
    back.setPaletteFade(dim->id(), 500, 600);
    QCOMPARE(back.paletteFade(dim->id()).delayMs, 100u);
    QCOMPARE(back.paletteFade(dim->id()).shape, int(FadeShape::SCurve));
}

/* The review of 0.7 (2026-12-29), on the owner's show: "DS3f colour #a4b727
   dimmer 50 fade 2" stayed lit after its cue, after STOP, for good. The bars
   have no dimmer channel, so the Dimmer look's own fade drives nothing there,
   and with no fade out for the rest the fader was told to fade out in no time
   -- which it took for "carry on". */
void Scene_Test::aSceneAlwaysLetsGo_data()
{
    QTest::addColumn<int>("colourOutMs");           // the colour look's own fade out; -1: the scene's
    QTest::addColumn<int>("dimmerOutMs");
    QTest::addColumn<int>("sceneOutMs");
    QTest::addColumn<int>("delayMs");               // the dimmer look's
    QTest::addColumn<bool>("paused");               // paused, then stopped
    QTest::addColumn<int>("outMs");                 // out by then

    QTest::newRow("no fade of its own") << -1 << -1 << 0 << 0 << false << 0;
    QTest::newRow("a dimmer with its own fade") << -1 << 400 << 0 << 0 << false << 0;
    QTest::newRow("a dimmer with its own delay") << -1 << -1 << 0 << 200 << false << 0;
    QTest::newRow("the cue fades") << -1 << 400 << 200 << 0 << false << 200;
    QTest::newRow("a colour with its own fade") << 200 << -1 << 0 << 0 << false << 200;
    QTest::newRow("a colour with its own fade, paused") << 200 << -1 << 0 << 0 << true << 200;
}

void Scene_Test::aSceneAlwaysLetsGo()
{
    QFETCH(int, colourOutMs);
    QFETCH(int, dimmerOutMs);
    QFETCH(int, sceneOutMs);
    QFETCH(int, delayMs);
    QFETCH(bool, paused);
    QFETCH(int, outMs);

    Doc *doc = new Doc(this);
    MasterTimer timer(doc);
    Fixture *bar = new Fixture(doc);                // red, green, blue: no dimmer
    QLCFixtureDef *def = bar->genericRGBPanelDef(1, Fixture::RGB, false);
    bar->setFixtureDefinition(def, bar->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
    bar->setUniverse(0);
    bar->setAddress(0);
    QVERIFY(doc->addFixture(bar));
    QLCPalette *colour = new QLCPalette(QLCPalette::Color, doc);
    colour->setValue(QStringLiteral("#c8c8c8"));
    QVERIFY(doc->addPalette(colour));
    QLCPalette *dimmer = new QLCPalette(QLCPalette::Dimmer, doc);
    dimmer->setValue(255);
    QVERIFY(doc->addPalette(dimmer));

    Scene *look = new Scene(doc);
    look->addFixture(bar->id());
    look->addPalette(colour->id());
    look->addPalette(dimmer->id());
    look->setPaletteFade(colour->id(), colourOutMs < 0 ? -1 : 0, colourOutMs);
    Scene::PaletteFade own;
    own.fadeOutMs = dimmerOutMs;
    own.fadeInMs = dimmerOutMs;
    own.delayMs = uint(delayMs);
    look->setPaletteFade(dimmer->id(), own);
    look->setFadeOutSpeed(uint(sceneOutMs));
    doc->addFunction(look);

    auto run = [&](int ms) {
        int level = -1;
        for (int i = 0; i < ms / int(MasterTimer::tick()); ++i)
        {
            timer.timerTick();
            QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
            ua[0]->processFaders();
            level = uchar(ua[0]->preGMValues()[0]);
            doc->inputOutputMap()->releaseUniverses(false);
        }
        return level;
    };
    look->start(&timer, FunctionParent::master());
    QCOMPARE(run(600), 200);
    if (paused)
    {
        look->setPause(true);
        QCOMPARE(run(60), 200);
    }
    look->stop(FunctionParent::master());
    if (outMs > 100)
    {
        const int half = run(outMs / 2);
        QVERIFY2(half > 20 && half < 180, qPrintable(QString("halfway: %1").arg(half)));
    }
    QCOMPARE(run(outMs / 2 + 60), 0);
}

QTEST_APPLESS_MAIN(Scene_Test)
