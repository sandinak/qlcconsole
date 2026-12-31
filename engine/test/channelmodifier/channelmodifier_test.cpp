/*
  Q Light Controller Plus - Unit test
  channelmodifier_test.cpp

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
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QFile>

#include "../common/smalldisk.h"

#define protected public
#define private public
#include "channelmodifier_test.h"
#include "channelmodifier.h"
#include "qlcfile.h"
#undef private
#undef protected

void ChannelModifier_Test::initial()
{
    ChannelModifier mod;
    QCOMPARE(mod.name(), QString());
    QCOMPARE(mod.type(), ChannelModifier::UserTemplate);
    QVERIFY(mod.modifierMap().isEmpty());
    for (int i = 0; i < 256; ++i)
        QCOMPARE(mod.getValue(i), uchar(0));
}

void ChannelModifier_Test::nameType()
{
    ChannelModifier mod;
    mod.setName("MyMod");
    mod.setType(ChannelModifier::SystemTemplate);
    QCOMPARE(mod.name(), QString("MyMod"));
    QCOMPARE(mod.type(), ChannelModifier::SystemTemplate);
}

void ChannelModifier_Test::modifierMap()
{
    ChannelModifier mod;
    QList<QPair<uchar, uchar> > map;
    map << QPair<uchar,uchar>(0,0)
        << QPair<uchar,uchar>(128,255)
        << QPair<uchar,uchar>(255,255);
    mod.setModifierMap(map);
    QCOMPARE(mod.modifierMap().size(), 3);
    QCOMPARE(mod.getValue(0), uchar(0));
    QCOMPARE(mod.getValue(64), uchar(127));
    QCOMPARE(mod.getValue(200), uchar(255));
}

void ChannelModifier_Test::upperHalfValues()
{
    ChannelModifier up;
    up.setModifierMap({ { 0, 0 }, { 255, 255 } });
    ChannelModifier down;
    down.setModifierMap({ { 0, 255 }, { 255, 0 } });
    for (int v = 0; v < 256; v++)
    {
        QCOMPARE(up.getValue(uchar(v)), uchar(v));
        QCOMPARE(down.getValue(uchar(v)), uchar(255 - v));
    }

    /* A ramp that lives entirely above 127, truncated as before. */
    ChannelModifier high;
    high.setModifierMap({ { 0, 128 }, { 100, 128 }, { 200, 250 }, { 255, 255 } });
    QCOMPARE(high.getValue(50), uchar(128));
    QCOMPARE(high.getValue(150), uchar(189));
    QCOMPARE(high.getValue(199), uchar(248));
    QCOMPARE(high.getValue(200), uchar(250));
    QCOMPARE(high.getValue(255), uchar(255));
}

void ChannelModifier_Test::aFullDiskKeepsTheCurve()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("Mine.qxmt");
    const auto contents = [&path]() {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    ChannelModifier mod;
    mod.setName("Mine");
    mod.setModifierMap({ { 0, 0 }, { 255, 128 } });
    QCOMPARE(mod.saveXML(path), QFile::NoError);
    const QByteArray good = contents();
    QVERIFY(!good.isEmpty());

    QList<QPair<uchar, uchar> > map;
    for (int i = 0; i < 256; ++i)
        map << QPair<uchar, uchar>(uchar(i), uchar(255 - i));
    mod.setModifierMap(map);
    {
        SmallDisk disk(4096);
        if (!disk.isSmall())
            QSKIP("no way to fill the disk here");
        QVERIFY(mod.saveXML(path) != QFile::NoError);
    }
    QCOMPARE(contents(), good);
}

void ChannelModifier_Test::saveLoad()
{
    ChannelModifier mod;
    QList<QPair<uchar, uchar> > map;
    map << QPair<uchar,uchar>(0,0) << QPair<uchar,uchar>(255,255);
    mod.setModifierMap(map);
    mod.setName("SaveMod");
    mod.setType(ChannelModifier::SystemTemplate);

    QString path("channelmodifier.xml");
    QCOMPARE(mod.saveXML(path), QFile::NoError);

    ChannelModifier mod2;
    QCOMPARE(mod2.loadXML(path, ChannelModifier::SystemTemplate), QFile::NoError);
    QCOMPARE(mod2.name(), QString("SaveMod"));
    QCOMPARE(mod2.type(), ChannelModifier::SystemTemplate);
    QCOMPARE(mod2.getValue(127), uchar(127));

    QFile::remove(path);
}

QTEST_APPLESS_MAIN(ChannelModifier_Test)
