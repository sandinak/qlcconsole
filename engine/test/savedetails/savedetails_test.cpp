/*
  Q Light Controller Plus - Unit test
  savedetails_test.cpp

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
#include <QtTest>

#include "channelmodifier.h"
#include "fadeshape.h"
#include "fixturegroup.h"
#include "markeffect.h"
#include "qlcmodifierscache.h"
#include "qlcpalette.h"
#include "savedetails_test.h"
#include "showfunction.h"
#include "showtreemodel.h"
#include "fixture.h"
#include "scene.h"
#include "track.h"
#include "pipe.h"
#include "show.h"
#include "doc.h"

namespace
{
template <typename Save>
QString xmlOf(Save save)
{
    QString xml;
    QXmlStreamWriter writer(&xml);
    save(&writer);
    return xml;
}

/** Reader on the element itself */
struct Element : QXmlStreamReader
{
    explicit Element(const QString &xml) : QXmlStreamReader(xml) { readNextStartElement(); }
};
}

void SaveDetails_Test::aScenesGroupsPlotAndSpans()
{
    Doc doc(nullptr);
    Scene scene(&doc);
    scene.setName("Look");
    scene.addChannelGroup(3);
    scene.setChannelGroupLevel(3, 120);
    scene.setPlotView(FixtureGroup::PlotFront);
    Scene::LayoutSpan span;
    span.groups = { 4, 5 };
    span.fixtures = { 6 };
    QLCPalette *palette = new QLCPalette(QLCPalette::Dimmer);
    QVERIFY(doc.addPalette(palette));
    scene.addPalette(palette->id());
    scene.setLayoutSpan(palette->id(), span);

    const QString xml = xmlOf([&](QXmlStreamWriter *w) { scene.saveXML(w); });
    Scene back(&doc);
    Element in(xml);
    QVERIFY(back.loadXML(in));
    QCOMPARE(back.channelGroups(), QList<quint32> { 3 });
    QCOMPARE(back.channelGroupsLevels(), QList<uchar> { 120 });
    QCOMPARE(int(back.plotView()), int(FixtureGroup::PlotFront));
    QVERIFY(back.layoutSpan(palette->id()) == span);
    back.setName(scene.name());
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);
}

void SaveDetails_Test::aTrackAndItsClip()
{
    Track track(7);
    track.setName("Haze & fans");
    track.setLocked(true);
    track.setColor(QColor("#123456"));
    ShowFunction *clip = new ShowFunction(1);
    clip->setFunctionID(9);
    clip->setStartTime(1500);
    clip->setDuration(2500);
    clip->setLocked(true);
    clip->setCueTimes(true);                    // a cue list's GO times
    track.addShowFunction(clip);

    const QString xml = xmlOf([&](QXmlStreamWriter *w) { track.saveXML(w); });
    Track back;
    Element in(xml);
    QVERIFY(back.loadXML(in));
    QVERIFY(back.isLocked());
    QCOMPARE(back.color(), QColor("#123456"));
    QCOMPARE(back.showFunctions().size(), 1);
    QVERIFY(back.showFunctions().first()->cueTimes());
    QVERIFY(back.showFunctions().first()->isLocked());
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);

    // The clip with its track named, as a copy keeps it
    const QString alone = xmlOf([&](QXmlStreamWriter *w) { clip->saveXML(w, 7); });
    ShowFunction again(2);
    Element inAlone(alone);
    QVERIFY(again.loadXML(inAlone));
    QCOMPARE(again.functionID(), quint32(9));
    QVERIFY(again.cueTimes());
}

void SaveDetails_Test::aPalettesFanAndEffectBindings()
{
    QLCPalette fan(QLCPalette::Dimmer);
    fan.setName("Fan");
    fan.setValue(200);
    fan.setFanningType(QLCPalette::Sine);
    fan.setFanningLayout(QLCPalette::YDescending);
    fan.setFanningAmount(70);
    fan.setFanningValue(40);
    QString xml = xmlOf([&](QXmlStreamWriter *w) { fan.saveXML(w); });
    QLCPalette back(QLCPalette::Dimmer);
    Element in(xml);
    QVERIFY(back.loadXML(in));
    QCOMPARE(int(back.fanningType()), int(QLCPalette::Sine));
    QCOMPARE(int(back.fanningLayout()), int(QLCPalette::YDescending));
    QCOMPARE(back.fanningAmount(), 70);
    QCOMPARE(back.fanningValue().toInt(), 40);
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);

    QLCPalette effect(QLCPalette::Effect);
    effect.setName("Chase");
    effect.setEffectPreset("Slow chase");
    effect.setEffectInputBinding("speed", 2, 17);
    xml = xmlOf([&](QXmlStreamWriter *w) { effect.saveXML(w); });
    QLCPalette backFx(QLCPalette::Effect);
    Element inFx(xml);
    QVERIFY(backFx.loadXML(inFx));
    QCOMPARE(backFx.effectPreset(), QString("Slow chase"));
    QCOMPARE(backFx.effectInputBindings().value("speed"), qMakePair(quint32(2), quint32(17)));
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { backFx.saveXML(w); }), xml);
}

void SaveDetails_Test::aPipesParents()
{
    Pipe pipe(6);
    pipe.setName("Side arm");
    pipe.setOrientation(Pipe::Horizontal);
    pipe.setParentTrussId(2);
    pipe.setTrussOffset(1.25f);
    pipe.setStandId(3);
    pipe.setStandOffset(1.5f);
    pipe.setParentPipeId(4);
    pipe.setParentPipeOffset(0.75f);
    pipe.setCrossbarStandoff(0.125f);
    const QString xml = xmlOf([&](QXmlStreamWriter *w) { pipe.saveXML(w); });
    Pipe back(7);
    Element in(xml);
    QVERIFY(back.loadXML(in));
    QCOMPARE(back.parentTrussId(), quint32(2));
    QCOMPARE(back.trussOffset(), 1.25f);
    QCOMPARE(back.standId(), quint32(3));
    QCOMPARE(back.standOffset(), 1.5f);
    QCOMPARE(back.parentPipeId(), quint32(4));
    QCOMPARE(back.parentPipeOffset(), 0.75f);
    QCOMPARE(back.crossbarStandoff(), 0.125f);
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);
}

void SaveDetails_Test::markedFixtures()
{
    Doc doc(nullptr);
    MarkEffect mark(&doc);
    mark.markFixture(12, { { 3, 200 } });
    const QString xml = xmlOf([&](QXmlStreamWriter *w) { mark.saveXML(w); });
    MarkEffect back(&doc);
    Element in(xml);
    QVERIFY(back.loadXML(in));
    QVERIFY(back.isMarked(12));
    QVERIFY(!back.isMarked(3));
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);
}

void SaveDetails_Test::aReusableCueWithEverything()
{
    using namespace ShowTree;
    ReusableCue cue;
    cue.id = 5;
    cue.name = "Bows";
    cue.note = "House half on the second call";
    cue.fadeIn = 1200;
    cue.fadeOut = 800;
    cue.hold = 300;
    cue.fadeShape = FadeShape::SCurve;
    Layer layer;
    layer.id = 8;
    layer.name = "Front";
    layer.continues.groups = { 1 };
    layer.continues.fixtures = { 2, 3 };
    layer.continues.sets = { 4 };
    Target also;
    also.groups = { 5 };
    also.fixtures = { 6 };
    also.sets = { 7 };
    layer.continuesAlso << also;
    cue.layers << layer;

    const QString xml = xmlOf([&](QXmlStreamWriter *w) { ShowTree::saveXML(w, cue); });
    ReusableCue back;
    Element in(xml);
    QVERIFY(ShowTree::loadXML(in, back));
    QCOMPARE(back.note, cue.note);
    QCOMPARE(int(back.fadeShape), int(FadeShape::SCurve));
    QCOMPARE(back.layers.size(), 1);
    QCOMPARE(back.layers.first().continues.fixtures, layer.continues.fixtures);
    QCOMPARE(back.layers.first().continues.sets, layer.continues.sets);
    QCOMPARE(back.layers.first().continuesAlso.size(), 1);
    QCOMPARE(back.layers.first().continuesAlso.first().sets, also.sets);
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { ShowTree::saveXML(w, back); }), xml);
}

void SaveDetails_Test::aFixturesForcedChannelsAndModifier()
{
    Doc doc(nullptr);
    ChannelModifier *half = new ChannelModifier();
    half->setName("Half");
    half->setModifierMap({ { 0, 0 }, { 255, 127 } });
    QVERIFY(doc.modifiersCache()->addModifier(half));

    Fixture fxi(&doc);
    fxi.setID(3);
    fxi.setName("Dimmers");
    fxi.setChannels(6);
    fxi.setForcedHTPChannels({ 1 });
    fxi.setForcedLTPChannels({ 2, 4 });
    fxi.setChannelModifier(5, half);
    const QString xml = xmlOf([&](QXmlStreamWriter *w) { fxi.saveXML(w); });
    Fixture back(&doc);
    Element in(xml);
    QVERIFY(back.loadXML(in, &doc, doc.fixtureDefCache()));
    QCOMPARE(back.forcedHTPChannels(), QList<int> { 1 });
    QCOMPARE(back.forcedLTPChannels(), (QList<int> { 2, 4 }));
    QCOMPARE(back.channelModifier(5), half);
    QCOMPARE(back.channelModifier(4), static_cast<ChannelModifier *>(nullptr));
    QCOMPARE(xmlOf([&](QXmlStreamWriter *w) { back.saveXML(w); }), xml);
}

QTEST_MAIN(SaveDetails_Test)
