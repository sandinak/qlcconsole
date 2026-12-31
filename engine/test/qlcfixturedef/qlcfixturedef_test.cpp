/*
  Q Light Controller - Unit tests
  qlcfixturedef_test.cpp

  Copyright (C) Heikki Junnila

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

#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "qlcfixturedef_test.h"
#include "../common/smalldisk.h"
#include "avolitesd4parser.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"

void QLCFixtureDef_Test::initial()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QVERIFY(fd->manufacturer().isEmpty());
    QVERIFY(fd->model().isEmpty());
    QVERIFY(fd->name() == " ");
    QVERIFY(fd->typeToString(fd->type()) == "Dimmer");
    delete fd;
}

void QLCFixtureDef_Test::manufacturer()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    fd->setManufacturer("Martin");
    QVERIFY(fd->manufacturer() == "Martin");
    QVERIFY(fd->name() == "Martin ");
    delete fd;
}

void QLCFixtureDef_Test::model()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    fd->setModel("MAC600");
    QVERIFY(fd->model() == "MAC600");
    QVERIFY(fd->name() == " MAC600");
    delete fd;
}

void QLCFixtureDef_Test::name()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    fd->setManufacturer("Martin");
    fd->setModel("MAC600");
    QVERIFY(fd->name() == "Martin MAC600");
    delete fd;
}

void QLCFixtureDef_Test::type()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    fd->setType(QLCFixtureDef::Scanner);
    QVERIFY(fd->typeToString(fd->type()) == "Scanner");
    delete fd;
}

void QLCFixtureDef_Test::addChannel()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QVERIFY(fd->channels().size() == 0);

    fd->addChannel(NULL);
    QVERIFY(fd->channels().size() == 0);

    QLCChannel* ch1 = new QLCChannel();
    fd->addChannel(ch1);
    QVERIFY(fd->channels().size() == 1);
    QVERIFY(fd->channels().at(0) == ch1);

    fd->addChannel(ch1);
    QVERIFY(fd->channels().size() == 1);

    QLCChannel* ch2 = new QLCChannel();
    fd->addChannel(ch2);
    QVERIFY(fd->channels().size() == 2);
    QVERIFY(fd->channels().at(0) == ch1);
    QVERIFY(fd->channels().at(1) == ch2);

    delete fd;
}

void QLCFixtureDef_Test::removeChannel()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCChannel* ch1 = new QLCChannel();
    QLCChannel* ch2 = new QLCChannel();

    QVERIFY(fd->channels().size() == 0);
    QVERIFY(fd->removeChannel(NULL) == false);
    QVERIFY(fd->removeChannel(ch1) == false);
    QVERIFY(fd->removeChannel(ch2) == false);

    fd->addChannel(ch1);
    fd->addChannel(ch2);
    QVERIFY(fd->channels().size() == 2);

    QVERIFY(fd->removeChannel(ch1) == true);
    QVERIFY(fd->channels().size() == 1);
    QVERIFY(fd->channels().at(0) == ch2);

    QVERIFY(fd->removeChannel(ch1) == false);
    QVERIFY(fd->channels().size() == 1);
    QVERIFY(fd->channels().at(0) == ch2);

    QVERIFY(fd->removeChannel(NULL) == false);
    QVERIFY(fd->channels().size() == 1);
    QVERIFY(fd->channels().at(0) == ch2);

    QVERIFY(fd->removeChannel(ch2) == true);
    QVERIFY(fd->channels().size() == 0);

    delete fd;
}

void QLCFixtureDef_Test::channel()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCChannel* ch1 = new QLCChannel();
    ch1->setName("foo");
    fd->addChannel(ch1);

    QLCChannel* ch2 = new QLCChannel();
    ch2->setName("bar");
    fd->addChannel(ch2);

    QLCChannel* ch3 = new QLCChannel();
    ch3->setName("xyzzy");
    fd->addChannel(ch3);

    QVERIFY(fd->channel("foo") == ch1);
    QVERIFY(fd->channel("bar") == ch2);
    QVERIFY(fd->channel("xyzzy") == ch3);
    QVERIFY(fd->channel("foobar") == NULL);

    delete fd;
}

void QLCFixtureDef_Test::channels()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCChannel* ch1 = new QLCChannel();
    QLCChannel* ch2 = new QLCChannel();
    QLCChannel* ch3 = new QLCChannel();

    QVERIFY(fd->channels().size() == 0);
    fd->addChannel(ch1);
    QVERIFY(fd->channels().size() == 1);
    QVERIFY(fd->channels().at(0) == ch1);
    fd->addChannel(ch2);
    QVERIFY(fd->channels().size() == 2);
    QVERIFY(fd->channels().at(0) == ch1);
    QVERIFY(fd->channels().at(1) == ch2);
    fd->addChannel(ch3);
    QVERIFY(fd->channels().size() == 3);
    QVERIFY(fd->channels().at(0) == ch1);
    QVERIFY(fd->channels().at(1) == ch2);
    QVERIFY(fd->channels().at(2) == ch3);

    delete fd;
}

void QLCFixtureDef_Test::addMode()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCFixtureMode* mode1 = new QLCFixtureMode(fd);
    QLCFixtureMode* mode2 = new QLCFixtureMode(fd);

    QVERIFY(fd->modes().size() == 0);

    fd->addMode(NULL);
    QVERIFY(fd->modes().size() == 0);

    fd->addMode(mode1);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode1);

    fd->addMode(mode1);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode1);

    fd->addMode(mode2);
    QVERIFY(fd->modes().size() == 2);
    QVERIFY(fd->modes().at(0) == mode1);
    QVERIFY(fd->modes().at(1) == mode2);

    delete fd;
}

void QLCFixtureDef_Test::removeMode()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCFixtureMode* mode1 = new QLCFixtureMode(fd);
    QLCFixtureMode* mode2 = new QLCFixtureMode(fd);

    QVERIFY(fd->modes().size() == 0);
    QVERIFY(fd->removeMode(NULL) == false);
    QVERIFY(fd->removeMode(mode1) == false);
    QVERIFY(fd->removeMode(mode2) == false);
    QVERIFY(fd->modes().size() == 0);

    fd->addMode(mode1);
    fd->addMode(mode2);
    QVERIFY(fd->modes().size() == 2);

    QVERIFY(fd->removeMode(mode1) == true);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode2);

    QVERIFY(fd->removeMode(mode1) == false);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode2);

    QVERIFY(fd->removeMode(NULL) == false);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode2);

    QVERIFY(fd->removeMode(mode2) == true);
    QVERIFY(fd->modes().size() == 0);

    delete fd;
}

void QLCFixtureDef_Test::mode()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCFixtureMode* mode1 = new QLCFixtureMode(fd);
    mode1->setName("foo");
    fd->addMode(mode1);

    QLCFixtureMode* mode2 = new QLCFixtureMode(fd);
    mode2->setName("bar");
    fd->addMode(mode2);

    QLCFixtureMode* mode3 = new QLCFixtureMode(fd);
    mode3->setName("xyzzy");
    fd->addMode(mode3);

    QVERIFY(fd->mode("foo") == mode1);
    QVERIFY(fd->mode("bar") == mode2);
    QVERIFY(fd->mode("xyzzy") == mode3);
    QVERIFY(fd->mode("foobar") == NULL);

    delete fd;
}

void QLCFixtureDef_Test::modes()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    QLCFixtureMode* mode1 = new QLCFixtureMode(fd);
    QLCFixtureMode* mode2 = new QLCFixtureMode(fd);
    QLCFixtureMode* mode3 = new QLCFixtureMode(fd);

    QVERIFY(fd->modes().size() == 0);
    fd->addMode(mode1);
    QVERIFY(fd->modes().size() == 1);
    QVERIFY(fd->modes().at(0) == mode1);
    fd->addMode(mode2);
    QVERIFY(fd->modes().size() == 2);
    QVERIFY(fd->modes().at(0) == mode1);
    QVERIFY(fd->modes().at(1) == mode2);
    fd->addMode(mode3);
    QVERIFY(fd->modes().size() == 3);
    QVERIFY(fd->modes().at(0) == mode1);
    QVERIFY(fd->modes().at(1) == mode2);
    QVERIFY(fd->modes().at(2) == mode3);

    delete fd;
}

void QLCFixtureDef_Test::copy()
{
    QLCFixtureDef* fd = new QLCFixtureDef();
    fd->setManufacturer("Martin");
    fd->setModel("MAC600");
    fd->setType(QLCFixtureDef::MovingHead);

    QLCChannel* ch = new QLCChannel();
    ch->setName("TestChannel");
    fd->addChannel(ch);

    QLCFixtureMode* mode = new QLCFixtureMode(fd);
    mode->setName("TestMode");
    fd->addMode(mode);
    mode->insertChannel(ch, 0);

    QLCFixtureDef* copy = new QLCFixtureDef(fd);
    QVERIFY(copy->manufacturer() == "Martin");
    QVERIFY(copy->model() == "MAC600");
    QVERIFY(copy->typeToString(copy->type()) == "Moving Head");

    /* Verify that modes and channels get copied and that the channels in
       the copied mode are from the copied fixtureDef and not the one that
       the copy is taken FROM. */
    QVERIFY(copy->channels().at(0)->name() == "TestChannel");
    QVERIFY(copy->modes().at(0)->name() == "TestMode");
    QVERIFY(copy->modes().at(0)->channels().size() == 1);
    QVERIFY(copy->modes().size() == 1);
    QVERIFY(copy->modes().at(0)->channel(0) != ch);
    QVERIFY(copy->modes().at(0)->channel(0) == copy->channels().at(0));
    QVERIFY(copy->channels().at(0)->name() == "TestChannel");
    QVERIFY(copy->modes().at(0)->channel(0)->name() == "TestChannel");

    delete fd;
    delete copy;
}

/* dink's library is links into a synced folder: saving one kept the edit on
   that computer, in a loose file where the link was (2026-12-27). */
void QLCFixtureDef_Test::saveKeepsALink()
{
#ifdef Q_OS_WIN
    QSKIP("a .lnk is not a symbolic link");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("synced")) && QDir(dir.path()).mkpath(QStringLiteral("app")));
    const QString real = dir.filePath(QStringLiteral("synced/a.qxf"));
    const QString link = dir.filePath(QStringLiteral("app/a.qxf"));

    QLCFixtureDef def;
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Dimmer"));
    QVERIFY(def.addChannel(ch));
    QLCFixtureMode *mode = new QLCFixtureMode(&def);
    mode->setName(QStringLiteral("1 Channel"));
    mode->insertChannel(ch, 0);
    QVERIFY(def.addMode(mode));
    def.setManufacturer(QStringLiteral("Make"));
    def.setModel(QStringLiteral("Before"));
    def.setType(QLCFixtureDef::Laser);
    QCOMPARE(def.saveXML(real), QFile::NoError);
    QVERIFY(QFile::link(real, link));

    def.setModel(QStringLiteral("After"));
    QCOMPARE(def.saveXML(link), QFile::NoError);
    QVERIFY(QFileInfo(link).isSymLink());
    QLCFixtureDef read;
    QCOMPARE(read.loadXML(real), QFile::NoError);
    QCOMPARE(read.model(), QStringLiteral("After"));
    // Nothing left beside either.
    QCOMPARE(QDir(dir.filePath(QStringLiteral("app"))).entryList(QDir::Files | QDir::Hidden).size(), 1);
    QCOMPARE(QDir(dir.filePath(QStringLiteral("synced"))).entryList(QDir::Files | QDir::Hidden).size(), 1);

    // One that points nowhere becomes a file, as before.
    const QString dead = dir.filePath(QStringLiteral("app/b.qxf"));
    QVERIFY(QFile::link(dir.filePath(QStringLiteral("gone.qxf")), dead));
    QCOMPARE(def.saveXML(dead), QFile::NoError);
    QVERIFY(!QFileInfo(dead).isSymLink());

    // The app's own definitions are never written: the link goes, not the file.
    const QDir shipped = QLCFixtureDefCache::systemDefinitionDirectory();
    const QFileInfoList own = shipped.entryInfoList({ QStringLiteral("*.qxf") }, QDir::Files);
    if (own.isEmpty())
        QSKIP("no definitions of the app's here");
    QFile first(own.first().absoluteFilePath());
    QVERIFY(first.open(QIODevice::ReadOnly));
    const QByteArray before = first.readAll();
    first.close();
    const QString toApp = dir.filePath(QStringLiteral("app/c.qxf"));
    QVERIFY(QFile::link(own.first().absoluteFilePath(), toApp));
    QCOMPARE(def.saveXML(toApp), QFile::NoError);
    QVERIFY(!QFileInfo(toApp).isSymLink());
    QVERIFY(first.open(QIODevice::ReadOnly));
    QCOMPARE(first.readAll(), before);
#endif
}

/* A Fixture Editor import from Avolites (.d4). Cut off, it was taken for a
   whole one with what it had so far; a mode without a name, or a channel at
   three offsets, ended the reading there and the rest was left out. */
void QLCFixtureDef_Test::anAvolitesFileIsReadWholeOrNotAtAll()
{
    const QByteArray whole =
        "<?xml version=\"1.0\"?><Fixture Name=\"Spot\" Company=\"Made up\"><Control>"
        "<Attribute ID=\"Dimmer\" Name=\"Dimmer\" Group=\"I\"><Function Name=\"Dimmer\" Dmx=\"0~65535\"/></Attribute>"
        "<Attribute ID=\"Red\" Name=\"Red\" Group=\"C\"><Function Name=\"Red\" Dmx=\"0~255\"/></Attribute>"
        "</Control>"
        "<Mode><Include><Attribute ID=\"Red\" ChannelOffset=\"0\"/></Include></Mode>"
        "<Mode Name=\"Odd\"><Include><Attribute ID=\"Dimmer\" ChannelOffset=\"0,1,2\"/>"
        "<Attribute ID=\"Red\" ChannelOffset=\"3\"/></Include></Mode>"
        "<Mode Name=\"Full\"><Include><Attribute ID=\"Dimmer\" ChannelOffset=\"0,1\"/>"
        "<Attribute ID=\"Red\" ChannelOffset=\"2\"/></Include></Mode></Fixture>";
    QTemporaryDir dir;
    const QString path = dir.filePath("spot.d4");
    const auto read = [&path](const QByteArray &bytes, QLCFixtureDef &def, QString *why) {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size())
            return false;
        f.close();
        AvolitesD4Parser parser;
        const bool ok = parser.loadXML(path, &def);
        *why = parser.lastError();
        return ok;
    };
    QString why;
    QLCFixtureDef def;
    QVERIFY2(read(whole, def, &why), qPrintable(why));
    QCOMPARE(def.channels().count(), 3);
    QCOMPARE(def.modes().count(), 2);
    QVERIFY(def.mode("Odd") != nullptr && def.mode("Full") != nullptr);
    QCOMPARE(def.mode("Odd")->channels().count(), 1);
    QCOMPARE(def.mode("Full")->channels().count(), 3);

    for (int cut : { int(whole.indexOf("</Control>")), int(whole.indexOf("<Mode Name=\"Full\"")), int(whole.size()) - 5 })
    {
        QLCFixtureDef half;
        QVERIFY2(!read(whole.left(cut), half, &why), qPrintable(QString::number(cut)));
        QVERIFY2(why.contains("damaged or incomplete"), qPrintable(why));
    }
}

void QLCFixtureDef_Test::aFullDiskKeepsTheDefinition()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("Mine-Spot.qxf");
    const auto contents = [&path]() {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    QLCFixtureDef def;
    def.setManufacturer("Mine");
    def.setModel("Spot");
    def.setType(QLCFixtureDef::MovingHead);
    QCOMPARE(def.saveXML(path), QFile::NoError);
    const QByteArray good = contents();
    QVERIFY(good.contains("</FixtureDefinition>"));

    for (int i = 0; i < 400; ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QStringLiteral("Channel %1").arg(i));
        QVERIFY(def.addChannel(ch));
    }
    {
        SmallDisk disk(8192);
        if (!disk.isSmall())
            QSKIP("no way to fill the disk here");
        QVERIFY(def.saveXML(path) != QFile::NoError);
    }
    QCOMPARE(contents(), good);
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden), QStringList{ "Mine-Spot.qxf" });

    // Room again: saved.
    QCOMPARE(def.saveXML(path), QFile::NoError);
    QVERIFY(contents().contains("Channel 399") && contents().contains("</FixtureDefinition>"));
}

void QLCFixtureDef_Test::saveLoadXML()
{
    const QString path("qlcfixturedef_test_saveXML.qxf");

    QLCFixtureDef* def = new QLCFixtureDef;
    def->setManufacturer("Foobar");
    def->setModel("Xyzzy");
    def->setType(QLCFixtureDef::Other);

    QLCChannel* ch = new QLCChannel();
    ch->setName("Whatever");
    def->addChannel(ch);

    QLCFixtureMode* mode = new QLCFixtureMode(def);
    mode->setName("Barfoo");
    def->addMode(mode);
    mode->insertChannel(ch, 0);

    QVERIFY(def->saveXML(QString("zxcvb:/path/to/nowhere") + path) != QFile::NoError);
    QCOMPARE(def->saveXML(path), QFile::NoError);

    // Test only QLCFixtureDef's doings and don't go into channel/mode details
    // since they are tested in their individual unit tests.
    QLCFixtureDef* def2 = new QLCFixtureDef;
    QCOMPARE(def2->loadXML(QString()), QFile::OpenError);
    QCOMPARE(def2->loadXML("/path/beyond/this/universe/foo.qxf"), QFile::ReadError);
    QCOMPARE(def2->loadXML("readonly.xml"), QFile::ReadError);

    QCOMPARE(def2->loadXML(path), QFile::NoError);
    QCOMPARE(def2->manufacturer(), def->manufacturer());
    QCOMPARE(def2->model(), def->model());
    QCOMPARE(def2->channels().size(), 1);
    QCOMPARE(def2->channels().at(0)->name(), ch->name());
    QCOMPARE(def2->modes().size(), 1);
    QCOMPARE(def2->modes().at(0)->name(), mode->name());

    delete def;
    delete def2;
    QFile::remove(path);
    QVERIFY(QFile::exists(path) == false);
}

/* The Fixture Editor's Save: 1, 2, 3, each with when it was saved; and a
   file that never had one says so. */
void QLCFixtureDef_Test::everySaveIsTheNextVersion()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("laser.qxf");
    auto text = [&path]() {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    };

    QLCFixtureDef def;
    def.setManufacturer("Foobar");
    def.setModel("Laser");
    QLCChannel *ch = new QLCChannel();
    ch->setName("Whatever");
    def.addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(&def);
    mode->setName("Barfoo");
    def.addMode(mode);
    mode->insertChannel(ch, 0);

    // Written as it is: no version, and no tag for one.
    QCOMPARE(def.saveXML(path), QFile::NoError);
    QVERIFY(!text().contains("DefinitionVersion"));
    QLCFixtureDef none;
    QCOMPARE(none.loadXML(path), QFile::NoError);
    QVERIFY(!none.version().isValid());
    QVERIFY(none.version().text().isEmpty());

    // Its first save by the editor, and the next from the file.
    const QDateTime before = QDateTime::currentDateTimeUtc().addSecs(-1);
    QCOMPARE(none.saveNextVersion(path), QFile::NoError);
    QCOMPARE(none.version().number, 1);
    QVERIFY(none.version().saved >= before && none.version().saved <= before.addSecs(60));
    QLCFixtureDef again;
    QCOMPARE(again.loadXML(path), QFile::NoError);
    QCOMPARE(again.version().number, 1);
    QCOMPARE(again.version().saved, none.version().saved);
    QCOMPARE(again.manufacturer(), QString("Foobar"));
    QCOMPARE(again.modes().size(), 1);
    QCOMPARE(again.saveNextVersion(path), QFile::NoError);
    QCOMPARE(again.version().number, 2);
    QVERIFY(again.version().saved > none.version().saved);      // the same second, all the same
    QVERIFY2(again.version().text().startsWith("version 2, "), qPrintable(again.version().text()));

    // A copy has the same version; a plain save (a show's, a backup's) too.
    QLCFixtureDef copy(&again);
    QCOMPARE(copy.version().number, 2);
    QCOMPARE(copy.saveXML(path), QFile::NoError);
    QLCFixtureDef same;
    QCOMPARE(same.loadXML(path), QFile::NoError);
    QCOMPARE(same.version().number, 2);
    QCOMPARE(same.version().saved, again.version().saved);

    // This computer's clock is behind the one that saved the last: later still.
    QLCFixtureDef::Version ahead;
    ahead.number = 5;
    ahead.saved = QDateTime::currentDateTimeUtc().addDays(1);
    same.setVersion(ahead);
    QCOMPARE(same.saveNextVersion(path), QFile::NoError);
    QCOMPARE(same.version().number, 6);
    QVERIFY(same.version().saved > ahead.saved);

    // A save that fails is not a version.
    QVERIFY(same.saveNextVersion(dir.filePath("nowhere/laser.qxf")) != QFile::NoError);
    QCOMPARE(same.version().number, 6);

    // Under another name it is another fixture: 1.
    same.setModel("Laser II");
    QCOMPARE(same.saveNextVersion(path), QFile::NoError);
    QCOMPARE(same.version().number, 1);
    QCOMPARE(same.saveNextVersion(path), QFile::NoError);
    QCOMPARE(same.version().number, 2);

    // A tag nobody can read is no version, and the rest still loads.
    QString broken = text();
    broken.replace(QRegularExpression("<DefinitionVersion[^>]*>2<"), "<DefinitionVersion Saved=\"soon\">two<");
    QVERIFY(broken.contains(">two<"));
    QLCFixtureDef odd;
    QVERIFY(odd.loadXMLData(broken.toUtf8()));
    QVERIFY(!odd.version().isValid());
    QCOMPARE(odd.model(), QString("Laser II"));
}

QTEST_APPLESS_MAIN(QLCFixtureDef_Test)
