/*
  Q Light Controller Plus
  pixelbar.h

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

#ifndef PIXELBAR_H
#define PIXELBAR_H

#include "qlcfixturedefcache.h"
#include "monitorproperties.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"

/* A bar of @p cells pixels, red green and blue each, after one dimmer for all
   of them: @p wideMm across, its left end at x 0. */
inline Fixture *barWithOneDimmer(Doc *doc, int cells, int wideMm, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("One Dimmer Bar");
    def->setType(QLCFixtureDef::LEDBarPixels);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    const QLCChannel::Preset kinds[] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
    for (int k = 0; k < 1 + 3 * cells; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("Channel %1").arg(k));
        ch->setPreset(k == 0 ? QLCChannel::IntensityMasterDimmer : kinds[(k - 1) % 3]);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
    }
    for (int c = 0; c < cells; ++c)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
            head.addChannel(quint32(1 + 3 * c + k));
        mode->insertHead(-1, head);
    }
    QLCPhysical size;
    size.setWidth(wideMm);
    size.setHeight(100);
    size.setDepth(100);
    size.setLayoutSize(QSize(cells, 1));
    mode->setPhysical(size);
    mode->cacheHeads();
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *bar = new Fixture(doc);
    bar->setName("Bar");
    bar->setFixtureDefinition(def, mode);
    bar->setUniverse(0);
    bar->setAddress(address);
    if (!doc->addFixture(bar))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(bar->id(), 0, 0, QVector3D(0, 1000, 0));    // (0, 0, 0) is not placed
    return bar;
}

#endif
