/*
  Q Light Controller Plus
  stagerig.h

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

#ifndef STAGERIG_H
#define STAGERIG_H

#include <QtTest>
#include <QHash>

#include "aimsolver.h"
#include "doc.h"
#include "effectinstance.h"
#include "effectruns.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "lightcatch.h"
#include "monitorproperties.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"
#include "scene.h"
#include "scenery.h"
#include "stagebeams.h"
#include "truss.h"
#include "universe.h"

/** A small rig on the plot, made by hand: pars and moving spots on pipes,
 *  bars on the deck, layers with looks on them. For the tests of what goes by
 *  where the lights are (Catch, Throw). */
namespace StageRig
{
inline const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";

struct Ch
{
    const char *name;
    QLCChannel::Group group;
    QLCChannel::PrimaryColour colour = QLCChannel::NoColour;
};

inline const Ch kPan{ "Pan", QLCChannel::Pan }, kTilt{ "Tilt", QLCChannel::Tilt };
inline const Ch kDim{ "Dimmer", QLCChannel::Intensity };
inline const Ch kRed{ "Red", QLCChannel::Intensity, QLCChannel::Red };
inline const Ch kGreen{ "Green", QLCChannel::Intensity, QLCChannel::Green };
inline const Ch kBlue{ "Blue", QLCChannel::Intensity, QLCChannel::Blue };

/* A fixture of @p chans on universe 1: one head, or @p cells of them after
   the dimmer, red green blue each (a step bar, @p wideMm across). */
inline Fixture *add(Doc *doc, const QString &model, const QList<Ch> &chans, quint32 address, int cells = 1,
             int wideMm = 200, QLCFixtureDef::FixtureType type = QLCFixtureDef::ColorChanger)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    QList<Ch> all = chans;
    for (int c = 1; c < cells; ++c)
        all << kRed << kGreen << kBlue;
    for (int k = 0; k < all.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("%1 %2").arg(all[k].name).arg(k));
        ch->setGroup(all[k].group);
        ch->setColour(all[k].colour);
        ch->setControlByte(QLCChannel::MSB);
        if (all[k].group == QLCChannel::Shutter)
        {
            ch->addCapability(new QLCCapability(0, 9, "Closed"));
            ch->addCapability(new QLCCapability(10, 255, "Open"));
        }
        if (all[k].group == QLCChannel::Colour && all[k].colour == QLCChannel::NoColour)
        {
            ch->addCapability(new QLCCapability(0, 9, "White"));
            QLCCapability *red = new QLCCapability(10, 19, "Red");
            red->setResource(0, QColor(255, 0, 0));
            ch->addCapability(red);
        }
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
    }
    QLCPhysical ph;
    ph.setWidth(wideMm);
    ph.setHeight(100);
    ph.setDepth(100);
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    if (cells > 1)
    {
        // The first channel is the bar's dimmer, then three a cell.
        for (int c = 0; c < cells; ++c)
        {
            QLCFixtureHead head;
            for (int k = 0; k < 3; ++k)
                head.addChannel(quint32(1 + c * 3 + k));
            mode->insertHead(-1, head);
        }
    }
    // (One head: none given, as in a definition's file.)
    mode->cacheHeads();
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *f = new Fixture(doc);
    f->setName(model);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

/* A pipe 5 m up, across the stage at @p y (metres, downstage positive). */
inline Truss *pipeAt(Doc *doc, float y)
{
    Truss *pipe = doc->monitorProperties()->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-4.0f, y, 5.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(8.0f);
    return pipe;
}

inline void hang(Doc *doc, Fixture *f, Truss *pipe, float x)
{
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = x + 4.0f;
    rp.mountingType = Truss::TopHung;
    doc->monitorProperties()->setFixtureRigProps(f->id(), rp);
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D());
}

/* A moving spot with a dimmer and red, green, blue, hung at @p x. */
inline Fixture *spot(Doc *doc, Truss *pipe, float x, quint32 address)
{
    Fixture *f = add(doc, QString("Spot %1").arg(address), { kPan, kTilt, kDim, kRed, kGreen, kBlue }, address, 1,
                     200, QLCFixtureDef::MovingHead);
    hang(doc, f, pipe, x);
    return f;
}

/* A par with a dimmer and red, green, blue, hung at @p x: straight down. */
inline Fixture *par(Doc *doc, Truss *pipe, float x, quint32 address)
{
    Fixture *f = add(doc, QString("Par %1").arg(address), { kDim, kRed, kGreen, kBlue }, address);
    hang(doc, f, pipe, x);
    return f;
}

/* What the output has for channel @p ch of @p f: a universe's finished frame. */
inline void put(Doc *doc, const Fixture *f, quint32 ch, int value)
{
    doc->inputOutputMap()->universe(f->universe())->write(int(f->address() + ch), uchar(value), true);
}

/* Pan and tilt values that point @p f at @p at. */
inline QHash<quint32, int> aimed(Doc *doc, Fixture *f, const QVector3D &at)
{
    QHash<quint32, int> out;
    float pan = 0, tilt = 0;
    if (!AimSolver::aimDegrees(doc, f->id(), at, pan, tilt))
        return out;
    const QList<SceneValue> values = f->positionToValues(QLCChannel::Pan, pan)
                                     + f->positionToValues(QLCChannel::Tilt, tilt);
    for (const SceneValue &v : values)
        out.insert(v.channel, v.value);
    return out;
}

inline void point(Doc *doc, Fixture *f, const QVector3D &at)
{
    const QHash<quint32, int> to = aimed(doc, f, at);
    QVERIFY2(!to.isEmpty(), "the spot has nothing to point with");
    for (auto it = to.constBegin(); it != to.constEnd(); ++it)
        put(doc, f, it.key(), it.value());
}

inline void lit(Doc *doc, Fixture *f, int dimmer, const QColor &c)
{
    put(doc, f, 2, dimmer);
    put(doc, f, 3, c.red());
    put(doc, f, 4, c.green());
    put(doc, f, 5, c.blue());
}

/* The next tick of @p stage, later than any head takes to get anywhere. */
inline void settle(StageBeams &stage)
{
    static qint64 now = 0;
    now += 60000;
    stage.begin(now);
}

inline float levelOf(const QVector<LightCatch::Caught> &c, int i = 0) { return c.at(i).level; }

inline Scenery *closedDrape(Doc *doc, float y)
{
    Scenery *d = doc->monitorProperties()->addScenery();
    d->setKind(Scenery::MainDrape);
    d->setName("Main drape");
    d->setOriginX(0.0f);
    d->setOriginY(y);
    d->setWidth(12.0f);
    d->setHeight(8.0f);
    d->setOpeningWidth(12.0f);
    d->setState(Scenery::Closed);
    return d;
}

inline QLCPalette *effect(Doc *doc, const QString &script)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName(script);
    p->setScriptPath(kScripts + script);
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
    doc->addPalette(p);
    return p;
}

inline QLCPalette *look(Doc *doc, QLCPalette::PaletteType type, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(type, doc);
    p->setValue(value);
    doc->addPalette(p);
    return p;
}

inline Scene *layer(Doc *doc, const QList<Fixture *> &fixtures, const QList<QLCPalette *> &palettes)
{
    Scene *s = new Scene(doc);
    s->setName("Layer");
    doc->addFunction(s);
    for (Fixture *f : fixtures)
        s->addFixture(f->id());
    for (QLCPalette *p : palettes)
        s->addPalette(p->id());
    return s;
}

/* What a tick of @p inst at @p ms writes to each channel of @p f; -1: nothing. */
inline QVector<int> written(EffectInstance &inst, const Fixture *f)
{
    QVector<int> out(int(f->channels()), -1);
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == f->id())
            out[int(w.channel)] = w.value;
    return out;
}

inline const QColor kWhite(255, 255, 255);

inline int output(Doc *doc, const Fixture *f, int ch)
{
    return uchar(doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch));
}
/* A layer that puts @p f at @p at, lit blue. */
inline Scene *moverLayer(Doc *doc, Fixture *f, const QVector3D &at)
{
    Scene *s = new Scene(doc);
    s->setName("Spots");
    doc->addFunction(s);
    s->addFixture(f->id());
    const QHash<quint32, int> to = aimed(doc, f, at);
    for (auto it = to.constBegin(); it != to.constEnd(); ++it)
        s->setValue(f->id(), it.key(), uchar(it.value()));
    s->setValue(f->id(), 2, 255);
    s->setValue(f->id(), 5, 255);
    return s;
}
}

#endif
