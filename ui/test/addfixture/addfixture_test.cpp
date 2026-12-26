/*
  Q Light Controller
  addfixture_test.cpp

  Copyright (c) Heikki Junnila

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
#include <QPushButton>
#include <QDialogButtonBox>
#include <QList>
#include <QCheckBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QStandardPaths>

#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "outputpatch.h"
#include "qlcfile.h"
#include "fixture.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "fixtureindex.h"
#include "onlinefixturelibrary.h"

#include "addfixture_test.h"
#define protected public
#include "addfixture.h"
#undef protected

#include "../../../engine/test/common/resource_paths.h"

void AddFixture_Test::initTestCase()
{
    m_doc = new Doc(this);

    QSettings settings;
    m_expanded = settings.value(SETTINGS_EXPANDED);

    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir) == true);
}

void AddFixture_Test::cleanupTestCase()
{
    QSettings settings;
    if (m_expanded.isValid())
    {
        settings.setValue(SETTINGS_EXPANDED, m_expanded);
    }
    else
    {
        settings.remove(SETTINGS_EXPANDED);
    }

    delete m_doc;
}

void AddFixture_Test::findAddress()
{
    QList <Fixture*> fixtures;

    /* All addresses are available (except for fixtures taking more than
       one complete universe). */
    QVERIFY(AddFixture::findAddress(15, fixtures, 4) == 0);
    QVERIFY(AddFixture::findAddress(0, fixtures, 4) == QLCChannel::invalid());
    QVERIFY(AddFixture::findAddress(512, fixtures, 4) == 0);
    QVERIFY(AddFixture::findAddress(513, fixtures, 4) == QLCChannel::invalid());

    Fixture* f1 = new Fixture(m_doc);
    f1->setChannels(15);
    f1->setAddress(10);
    f1->setID(1);
    fixtures << f1;

    /* There's a fixture taking 15 channels (10-24) */
    QVERIFY(AddFixture::findAddress(10, fixtures, 4) == 0);
    QVERIFY(AddFixture::findAddress(11, fixtures, 4) == 25);

    Fixture* f2 = new Fixture(m_doc);
    f2->setChannels(15);
    f2->setAddress(10);
    f2->setID(2);
    fixtures << f2;

    /* Now there are two fixtures at the same address, with all channels
       overlapping. */
    QVERIFY(AddFixture::findAddress(10, fixtures, 4) == 0);
    QVERIFY(AddFixture::findAddress(11, fixtures, 4) == 25);

    /* Now only some channels overlap (f2: 0-14, f1: 10-24) */
    f2->setAddress(0);
    QVERIFY(AddFixture::findAddress(1, fixtures, 4) == 25);
    QVERIFY(AddFixture::findAddress(10, fixtures, 4) == 25);
    QVERIFY(AddFixture::findAddress(11, fixtures, 4) == 25);

    Fixture* f3 = new Fixture(m_doc);
    f3->setChannels(5);
    f3->setAddress(30);
    f3->setID(3);
    fixtures << f3;

    /* Next free slot for max 5 channels is between 25 and 30 */
    QVERIFY(AddFixture::findAddress(1, fixtures, 4) == 25);
    QVERIFY(AddFixture::findAddress(5, fixtures, 4) == 25);
    QVERIFY(AddFixture::findAddress(6, fixtures, 4) == 35);
    QVERIFY(AddFixture::findAddress(11, fixtures, 4) == 35);

    /* Next free slot is found only from the next universe */
    QVERIFY(AddFixture::findAddress(500, fixtures, 4) == 512);

    /* ignore fixture f2 (@0) */
    QVERIFY(AddFixture::findAddress(0, 10, fixtures) > 0);
    QVERIFY(AddFixture::findAddress(0, 10, fixtures, f2->id()) == 0);

    while (fixtures.isEmpty() == false)
        delete fixtures.takeFirst();
}

void AddFixture_Test::initialNoFixture()
{
    AddFixture af(NULL, m_doc);
    QVERIFY(m_doc == af.m_doc);
    QVERIFY(af.fixtureDef() == NULL);
    QVERIFY(af.mode() == NULL);
    QCOMPARE(af.name(), tr("Dimmers"));
    QVERIFY(af.address() == 0);
    QVERIFY(af.universe() == 0);
    QVERIFY(af.amount() == 1);
    QVERIFY(af.gap() == 0);
    QVERIFY(af.channels() == 1);
    QVERIFY(af.m_tree->columnCount() == 2);      // Fixture Model, Source

    // Check that all makes & models are put to the tree
    QStringList makers(m_doc->fixtureDefCache()->manufacturers());
    QVERIFY(makers.isEmpty() == false);
    for (int i = 0; i < af.m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* top = af.m_tree->topLevelItem(i);

        if (top->text(0) != KXMLFixtureGeneric)
        {
            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
        else
        {
            QCOMPARE(i, af.m_tree->topLevelItemCount() - 1); // Generic should be last
            QCOMPARE(top->childCount(), 7);   // Generic, IR Candle Remote, RGB, RGBW, Smoke, Silk Flame, Stage Curtain
            QCOMPARE(top->child(0)->text(0), QString(KXMLFixtureGeneric));

            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), child->text(0) == KXMLFixtureGeneric ? 0 : 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
    }
    QVERIFY(makers.isEmpty() == true);

    // Generic / Generic should be selected by default
    QVERIFY(af.m_tree->currentItem() != NULL);
    QCOMPARE(af.m_tree->currentItem()->text(0), QString(KXMLFixtureGeneric));
    QVERIFY(af.m_tree->currentItem()->parent() != NULL);
    QCOMPARE(af.m_tree->currentItem()->parent()->text(0), QString(KXMLFixtureGeneric));

    QVERIFY(af.m_modeCombo->isEnabled() == false);
    QCOMPARE(af.m_modeCombo->count(), 1);
    QCOMPARE(af.m_modeCombo->itemText(0), QString(/*KXMLFixtureGeneric*/));

    QVERIFY(af.m_universeCombo->isEnabled() == true);
    QCOMPARE(af.m_universeCombo->currentIndex(), 0);
    QCOMPARE(af.m_universeCombo->count(), 4);

    QVERIFY(af.m_addressSpin->isEnabled() == true);
    QCOMPARE(af.m_addressSpin->value(), 1);
    QCOMPARE(af.m_addressSpin->minimum(), 1);
    QCOMPARE(af.m_addressSpin->maximum(), 512);

    QVERIFY(af.m_channelsSpin->isEnabled() == true);
    QCOMPARE(af.m_channelsSpin->value(), 1);

    QVERIFY(af.m_nameEdit->isEnabled() == true);
    QCOMPARE(af.m_nameEdit->text(), QString(KXMLFixtureDimmer + QString("s")));
    QVERIFY(af.m_nameEdit->isModified() == false);

    QVERIFY(af.m_multipleGroup->isEnabled() == true);
    QVERIFY(af.m_gapSpin->isEnabled() == true);
    QCOMPARE(af.m_gapSpin->value(), 0);
    QVERIFY(af.m_amountSpin->isEnabled() == true);
    QCOMPARE(af.m_amountSpin->value(), 1);
}

void AddFixture_Test::modelColumnShowsWholeNames()
{
    // The Source column takes only what it needs; every model name is shown
    // whole, not cut to "Generic RG…" (screen walk, 0.4.1 RC).
    AddFixture af(NULL, m_doc);
    af.resize(af.minimumSizeHint().expandedTo(QSize(640, 480)));
    af.show();
    af.m_tree->expandAll();
    QVERIFY(QTest::qWaitForWindowExposed(&af));
    QApplication::processEvents();
    const QFontMetrics fm(af.m_tree->font());
    const int avail = af.m_tree->columnWidth(0) - 2 * af.m_tree->indentation();
    QVERIFY(af.m_tree->topLevelItemCount() > 0);
    for (int i = 0; i < af.m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *top = af.m_tree->topLevelItem(i);
        for (int c = 0; c < top->childCount(); ++c)
        {
            const QString name = top->child(c)->text(0);
            if (name.size() > 18)
                continue;           // a long one is the user's to widen the column for
            QVERIFY2(fm.horizontalAdvance(name) <= avail,
                     qPrintable(QString("%1 is cut: %2 > %3").arg(name)
                                .arg(fm.horizontalAdvance(name)).arg(avail)));
        }
    }
}

void AddFixture_Test::initialDimmer()
{
    Fixture* fxi = new Fixture(m_doc);
    fxi->setChannels(6);
    fxi->setName("My dimmer");
    fxi->setUniverse(2);
    fxi->setAddress(484);
    m_doc->addFixture(fxi);

    AddFixture af(NULL, m_doc, fxi);
    QVERIFY(m_doc == af.m_doc);
    QVERIFY(af.fixtureDef() != NULL);
    QVERIFY(af.mode() != NULL);
    QVERIFY(af.name() == QString("My dimmer"));
    QVERIFY(af.address() == 484);
    QVERIFY(af.universe() == 2);
    QVERIFY(af.amount() == 1);
    QVERIFY(af.gap() == 0);
    QVERIFY(af.channels() == 6);

    // Check that all makes & models are put to the tree
    QStringList makers(m_doc->fixtureDefCache()->manufacturers());
    QVERIFY(makers.isEmpty() == false);
    for (int i = 0; i < af.m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* top = af.m_tree->topLevelItem(i);

        if (top->text(0) != KXMLFixtureGeneric)
        {
            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
        else
        {
            QCOMPARE(i, af.m_tree->topLevelItemCount() - 1); // Generic should be last
            QCOMPARE(top->childCount(), 7);   // Generic, IR Candle Remote, RGB, RGBW, Smoke, Silk Flame, Stage Curtain
            QCOMPARE(top->child(0)->text(0), QString(KXMLFixtureGeneric));

            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), child->text(0) == KXMLFixtureGeneric ? 0 : 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
    }
    QVERIFY(makers.isEmpty() == true);

    // Generic / Generic should be selected for dimmers
    QVERIFY(af.m_tree->currentItem() != NULL);
    QCOMPARE(af.m_tree->currentItem()->text(0), QString(KXMLFixtureGeneric));
    QVERIFY(af.m_tree->currentItem()->parent() != NULL);
    QCOMPARE(af.m_tree->currentItem()->parent()->text(0), QString(KXMLFixtureGeneric));

    QVERIFY(af.m_modeCombo->isEnabled() == false);
    QCOMPARE(af.m_modeCombo->count(), 1);
    QCOMPARE(af.m_modeCombo->itemText(0), QString("6 Channel"));

    QVERIFY(af.m_universeCombo->isEnabled() == true);
    QCOMPARE(af.m_universeCombo->currentIndex(), 2);
    QCOMPARE(af.m_universeCombo->count(), 4);

    QVERIFY(af.m_addressSpin->isEnabled() == true);
    QCOMPARE(af.m_addressSpin->value(), 485);
    QCOMPARE(af.m_addressSpin->minimum(), 1);
    QCOMPARE(af.m_addressSpin->maximum(), int(513 - fxi->channels()));

    QVERIFY(af.m_channelsSpin->isEnabled() == true);
    QCOMPARE(af.m_channelsSpin->value(), 6);

    QVERIFY(af.m_nameEdit->isEnabled() == true);
    QCOMPARE(af.m_nameEdit->text(), QString("My dimmer"));
    QVERIFY(af.m_nameEdit->isModified() == true);

    QVERIFY(af.m_multipleGroup->isEnabled() == false);
    QVERIFY(af.m_gapSpin->isEnabled() == false);
    QCOMPARE(af.m_gapSpin->value(), 0);

    QVERIFY(af.m_amountSpin->isEnabled() == false);
    QCOMPARE(af.m_amountSpin->value(), 1);
}

void AddFixture_Test::initialScanner()
{
    Fixture* fxi = new Fixture(m_doc);
    fxi->setName("My scanner");

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Martin", "MAC300");
    Q_ASSERT(def != NULL);
    Q_ASSERT(def != NULL);
    Q_ASSERT(def->channels().size() > 0);
    QLCFixtureMode* mode = def->modes().first();
    Q_ASSERT(def->modes().size() > 1);

    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(3);
    fxi->setAddress(484);
    m_doc->addFixture(fxi);

    AddFixture af(NULL, m_doc, fxi);
    QVERIFY(m_doc == af.m_doc);
    QVERIFY(af.fixtureDef() == def);
    QVERIFY(af.mode() == mode);
    QVERIFY(af.name() == QString("My scanner"));
    QVERIFY(af.address() == 484);
    QVERIFY(af.universe() == 3);
    QVERIFY(af.amount() == 1);
    QVERIFY(af.gap() == 0);
    QVERIFY(af.channels() == fxi->channels());

    // Check that all makes & models are put to the tree
    QStringList makers(m_doc->fixtureDefCache()->manufacturers());
    QVERIFY(makers.isEmpty() == false);
    for (int i = 0; i < af.m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* top = af.m_tree->topLevelItem(i);

        if (top->text(0) != KXMLFixtureGeneric)
        {
            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
        else
        {
            QCOMPARE(i, af.m_tree->topLevelItemCount() - 1); // Generic should be last
            QCOMPARE(top->childCount(), 7);   // Generic, IR Candle Remote, RGB, RGBW, Smoke, Silk Flame, Stage Curtain
            QCOMPARE(top->child(0)->text(0), QString(KXMLFixtureGeneric));

            QStringList models(m_doc->fixtureDefCache()->models(top->text(0)));
            for (int j = 0; j < top->childCount(); j++)
            {
                QTreeWidgetItem* child = top->child(j);
                QCOMPARE(child->childCount(), 0);
                QCOMPARE(models.removeAll(child->text(0)), child->text(0) == KXMLFixtureGeneric ? 0 : 1);
            }

            QCOMPARE(makers.removeAll(top->text(0)), 1);
        }
    }
    QVERIFY(makers.isEmpty() == true);

    // Generic / Generic should be selected for dimmers
    QVERIFY(af.m_tree->currentItem() != NULL);
    QCOMPARE(af.m_tree->currentItem()->text(0), def->model());
    QVERIFY(af.m_tree->currentItem()->parent() != NULL);
    QCOMPARE(af.m_tree->currentItem()->parent()->text(0), def->manufacturer());

    QVERIFY(af.m_modeCombo->isEnabled() == true);
    QCOMPARE(af.m_modeCombo->count(), def->modes().size());
    QCOMPARE(af.m_modeCombo->itemText(0), mode->name());

    QVERIFY(af.m_universeCombo->isEnabled() == true);
    QCOMPARE(af.m_universeCombo->currentIndex(), 3);
    QCOMPARE(af.m_universeCombo->count(), 4);

    QVERIFY(af.m_addressSpin->isEnabled() == true);
    QCOMPARE(af.m_addressSpin->value(), 485);

    QVERIFY(af.m_channelsSpin->isEnabled() == false);
    QCOMPARE(af.m_channelsSpin->value(), (int) fxi->channels());

    QVERIFY(af.m_nameEdit->isEnabled() == true);
    QCOMPARE(af.m_nameEdit->text(), QString("My scanner"));
    QVERIFY(af.m_nameEdit->isModified() == true);

    QVERIFY(af.m_multipleGroup->isEnabled() == false);
    QVERIFY(af.m_gapSpin->isEnabled() == false);
    QCOMPARE(af.m_gapSpin->value(), 0);

    QVERIFY(af.m_amountSpin->isEnabled() == false);
    QCOMPARE(af.m_amountSpin->value(), 1);
}

void AddFixture_Test::selectionNothing()
{
    AddFixture af(NULL, m_doc);

    af.m_tree->setCurrentItem(NULL);
    QVERIFY(af.m_tree->currentItem() == NULL);

    QVERIFY(af.fixtureDef() == NULL);
    QVERIFY(af.mode() == NULL);
    QVERIFY(af.name() == "");
    QVERIFY(af.address() == 0);
    QVERIFY(af.universe() == 0);
    QVERIFY(af.amount() == 1);
    QVERIFY(af.gap() == 0);
    QVERIFY(af.channels() == 1);

    QVERIFY(af.m_modeCombo->isEnabled() == false);
    QCOMPARE(af.m_modeCombo->count(), 1);
    QCOMPARE(af.m_modeCombo->itemText(0), QString());

    QVERIFY(af.m_universeCombo->isEnabled() == false);
    QCOMPARE(af.m_universeCombo->currentIndex(), 0);
    QCOMPARE(af.m_universeCombo->count(), 4);

    QVERIFY(af.m_addressSpin->isEnabled() == false);
    QCOMPARE(af.m_addressSpin->value(), 1);
    QCOMPARE(af.m_addressSpin->minimum(), 1);
    QCOMPARE(af.m_addressSpin->maximum(), 512);

    QVERIFY(af.m_channelsSpin->isEnabled() == false);
    QCOMPARE(af.m_channelsSpin->value(), 1);

    QVERIFY(af.m_nameEdit->isEnabled() == false);

    QVERIFY(af.m_multipleGroup->isEnabled() == false);
    QVERIFY(af.m_gapSpin->isEnabled() == false);
    QCOMPARE(af.m_gapSpin->value(), 0);
    QVERIFY(af.m_amountSpin->isEnabled() == false);
}

void AddFixture_Test::selectionGeneric()
{
    AddFixture af(NULL, m_doc);

    // Select the last item which should be Generic - Generic
    QTreeWidgetItem* item = af.m_tree->topLevelItem(af.m_tree->topLevelItemCount() - 1);
    QVERIFY(item != NULL);
    // First, select the parent node so that selectionChanged() fires
    QCOMPARE(item->childCount(), 7);   // the Generic types, the IR Candle Remote among them
    af.m_tree->setCurrentItem(item);
    // Then, select the child to fire again
    item = item->child(0);
    QVERIFY(item != NULL);
    af.m_tree->setCurrentItem(item);
    QVERIFY(af.m_tree->currentItem() == item);

    QVERIFY(af.m_modeCombo->isEnabled() == false);
    QCOMPARE(af.m_modeCombo->count(), 1);
    QCOMPARE(af.m_modeCombo->itemText(0), QString(/*KXMLFixtureGeneric*/));
    QVERIFY(af.fixtureDef() == NULL);
    QVERIFY(af.mode() == NULL);

    QVERIFY(af.m_universeCombo->isEnabled() == true);
    QCOMPARE(af.m_universeCombo->currentIndex(), 0);
    QCOMPARE(af.m_universeCombo->count(), 4);
    QVERIFY(af.universe() == 0);

    QVERIFY(af.m_addressSpin->isEnabled() == true);
    QCOMPARE(af.m_addressSpin->value(), 1);
    QCOMPARE(af.m_addressSpin->minimum(), 1);
    QCOMPARE(af.m_addressSpin->maximum(), 512);
    QVERIFY(af.address() == 0);

    QVERIFY(af.m_channelsSpin->isEnabled() == true);
    QCOMPARE(af.m_channelsSpin->value(), 1);
    QVERIFY(af.channels() == 1);

    QVERIFY(af.m_nameEdit->isEnabled() == true);
    QCOMPARE(af.name(), QString(KXMLFixtureDimmer) + QString("s"));

    QVERIFY(af.m_multipleGroup->isEnabled() == true);
    QVERIFY(af.m_gapSpin->isEnabled() == true);
    QCOMPARE(af.m_gapSpin->value(), 0);
    QVERIFY(af.gap() == 0);

    QVERIFY(af.m_amountSpin->isEnabled() == true);
    QVERIFY(af.m_amountSpin->value() == 1);
    QVERIFY(af.amount() == 1);
}


void AddFixture_Test::rememberExpanded()
{
    {
        AddFixture af(NULL, m_doc);
        af.m_tree->invisibleRootItem()->child(5)->setExpanded(true);
    }

    {
        AddFixture af(NULL, m_doc);
        QVERIFY(af.m_tree->invisibleRootItem()->child(5)->isExpanded());
    }
}

void AddFixture_Test::aTakenNameIsRefusedWhenEditingAndNumberedWhenAdding()
{
    Fixture *a = new Fixture(m_doc);
    a->setName("AT1-3z");
    a->setChannels(1);
    QVERIFY(m_doc->addFixture(a));
    Fixture *b = new Fixture(m_doc);
    b->setName("AT1-36-1");
    b->setChannels(1);
    b->setAddress(10);
    QVERIFY(m_doc->addFixture(b));
    {
        // Changing b's properties: renaming it to a's name is refused.
        AddFixture af(NULL, m_doc, b);
        QPushButton *ok = af.m_buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(ok != NULL && ok->isEnabled());
        af.m_nameEdit->setText("AT1-3z");
        af.slotNameEdited("AT1-3z");
        QVERIFY(!af.m_nameErrorLabel->isHidden());
        QVERIFY(af.m_nameErrorLabel->text().contains("Another fixture is already called this"));
        QVERIFY(!af.m_buttonBox->button(QDialogButtonBox::Ok)->isEnabled());
        // Its own name is fine.
        af.m_nameEdit->setText("AT1-36-1");
        af.slotNameEdited("AT1-36-1");
        QVERIFY(af.m_nameErrorLabel->isHidden());
        QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok)->isEnabled());
    }
    {
        // Adding one: allowed, and the label says the name it will get.
        AddFixture af(NULL, m_doc);
        af.m_nameEdit->setText("AT1-3z");
        af.slotNameEdited("AT1-3z");
        QVERIFY(!af.m_nameErrorLabel->isHidden());
        QVERIFY2(af.m_nameErrorLabel->text().contains("AT1-3z #2"), qPrintable(af.m_nameErrorLabel->text()));
    }
    m_doc->deleteFixture(a->id());
    m_doc->deleteFixture(b->id());
}

/* Search online: an index and its files in a folder, read through file:
   URLs (no network in a test). */
namespace
{
    QByteArray onlineQxf(const QString &man, const QString &model)
    {
        return QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE FixtureDefinition>\n"
            "<FixtureDefinition xmlns=\"http://www.qlcplus.org/FixtureDefinition\">\n"
            " <Creator><Name>Q Light Controller Plus</Name><Version>4.14.4</Version><Author>T</Author></Creator>\n"
            " <Manufacturer>%1</Manufacturer>\n <Model>%2</Model>\n <Type>Dimmer</Type>\n"
            " <Channel Name=\"Intensity\" Preset=\"IntensityDimmer\"/>\n"
            " <Mode Name=\"1 Channel\">\n  <Channel Number=\"0\">Intensity</Channel>\n </Mode>\n"
            "</FixtureDefinition>\n").arg(man, model).toUtf8();
    }

    /* Writes fixture-index.json listing @p model, whose file holds
       @p served, and points the online library at it. */
    void serveIndex(const QTemporaryDir &dir, const QString &model, const QByteArray &listed,
                    const QByteArray &served)
    {
        QDir(dir.path()).mkpath(QStringLiteral("ofl/zz"));
        QFile f(dir.filePath(QStringLiteral("ofl/zz/beam.qxf")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(served);
        f.close();
        QJsonObject e;
        e[QStringLiteral("source")] = QStringLiteral("ofl");
        e[QStringLiteral("manufacturer")] = QStringLiteral("Zzyzx Lights");
        e[QStringLiteral("model")] = model;
        e[QStringLiteral("type")] = QStringLiteral("Dimmer");
        e[QStringLiteral("url")] = QStringLiteral("ofl/zz/beam.qxf");
        e[QStringLiteral("sha256")] = FixtureIndex::sha256(listed);
        e[QStringLiteral("modes")] = QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("1 Channel")},
                                                            {QStringLiteral("channels"), 1}}};
        QJsonObject root;
        root[QStringLiteral("format")] = FixtureIndex::Format;
        root[QStringLiteral("generated")] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        root[QStringLiteral("fixtures")] = QJsonArray{e};
        QFile idx(dir.filePath(QStringLiteral("fixture-index.json")));
        QVERIFY(idx.open(QIODevice::WriteOnly));
        idx.write(QJsonDocument(root).toJson());
        idx.close();
        OnlineFixtureLibrary *lib = OnlineFixtureLibrary::instance();
        lib->setIndexUrl(QUrl::fromLocalFile(idx.fileName()));
        lib->load(true);
        QTRY_VERIFY(!lib->isLoading());
        QCOMPARE(lib->index().entries().size(), 1);
    }

    QTreeWidgetItem *onlineItem(QTreeWidget *tree, const QString &text)
    {
        const QList<QTreeWidgetItem *> found = tree->findItems(text, Qt::MatchExactly | Qt::MatchRecursive);
        for (QTreeWidgetItem *it : found)
            if (it->parent() != nullptr && it->parent()->text(0) == QStringLiteral("Online"))
                return it;
        return nullptr;
    }

    struct ScratchHome
    {
        QTemporaryDir dir;
        QByteArray home = qgetenv("HOME");
        QByteArray profile = qgetenv("USERPROFILE");
        ScratchHome()
        {
            QStandardPaths::setTestModeEnabled(true);
            qputenv("HOME", dir.filePath(QStringLiteral("home")).toUtf8());
            qputenv("USERPROFILE", dir.filePath(QStringLiteral("home")).toUtf8());
            QDir().mkpath(QLCFixtureDefCache::userDefinitionDirectory().absolutePath());
            QFile::remove(OnlineFixtureLibrary::cacheFile());
        }
        ~ScratchHome()
        {
            OnlineFixtureLibrary::setEnabled(false);
            QFile::remove(OnlineFixtureLibrary::cacheFile());
            qputenv("HOME", home);
            if (profile.isEmpty())
                qunsetenv("USERPROFILE");
            else
                qputenv("USERPROFILE", profile);
        }
    };
}

/* The models listed under makers that are open, "Maker/Model". */
static QStringList openModels(const QTreeWidget *tree)
{
    QStringList out;
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem *maker = tree->topLevelItem(i);
        if (!maker->isExpanded() || maker->text(0) == KXMLFixtureGeneric)
            continue;
        for (int j = 0; j < maker->childCount(); ++j)
            out << maker->text(0) + QLatin1Char('/') + maker->child(j)->text(0);
    }
    return out;
}

void AddFixture_Test::searchMatchesEveryWordAndCountsThem()
{
    AddFixture af(NULL, m_doc);
    const QString all = af.m_fixturesCount->text();

    // Words of the maker and of the model, in any order.
    af.m_searchEdit->setText(QStringLiteral("dj mega american"));
    const QStringList found = openModels(af.m_tree);
    QVERIFY2(found.contains(QStringLiteral("American DJ/Mega TriPar Profile Plus")),
             qPrintable(found.join(QStringLiteral(", "))));
    for (const QString &name : found)
        QVERIFY2(name.contains(QStringLiteral("mega"), Qt::CaseInsensitive), qPrintable(name));
    QCOMPARE(af.m_fixturesCount->text(), QStringLiteral("Fixtures found: %1").arg(found.size()));

    af.m_searchEdit->setText(QStringLiteral("zzzz"));
    QVERIFY(openModels(af.m_tree).isEmpty());
    QCOMPARE(af.m_fixturesCount->text(), QStringLiteral("Fixtures found: 0"));

    af.m_searchEdit->clear();
    QCOMPARE(af.m_fixturesCount->text(), all);
}

void AddFixture_Test::searchNeverAddsAModelNobodyPicked()
{
    AddFixture af(NULL, m_doc);
    af.show();
    QSignalSpy done(&af, &QDialog::finished);
    QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok) != NULL);     // the generic dimmer

    // No match: the dimmer isn't picked any more, and Return closes nothing.
    af.m_searchEdit->setFocus();
    QTest::keyClicks(af.m_searchEdit, QStringLiteral("zzzz"));
    QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok) == NULL);
    QTest::keyClick(af.m_searchEdit, Qt::Key_Return);
    QCOMPARE(done.count(), 0);

    // A match: Return picks it, and adds nothing yet.
    af.m_searchEdit->clear();
    QTest::keyClicks(af.m_searchEdit, QStringLiteral("mega tripar profile"));
    QVERIFY(af.fixtureDef() == NULL);
    QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok) == NULL);
    QTest::keyClick(af.m_searchEdit, Qt::Key_Return);
    QCOMPARE(done.count(), 0);
    QVERIFY(af.fixtureDef() != NULL);
    QVERIFY2(af.fixtureDef()->model().startsWith(QStringLiteral("Mega TriPar Profile")),
             qPrintable(af.fixtureDef()->model()));
    QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok) != NULL);
}

void AddFixture_Test::searchKeepsThePickedModelAndTheOpenFolders()
{
    QSettings settings;
    const QVariant was = settings.value(SETTINGS_EXPANDED);
    settings.setValue(SETTINGS_EXPANDED, QVariantList() << QStringLiteral("Martin"));
    {
        AddFixture af(NULL, m_doc);
        af.show();
        QTreeWidgetItem *pick = NULL;
        const QList<QTreeWidgetItem *> named =
            af.m_tree->findItems(QStringLiteral("MAC250+"), Qt::MatchExactly | Qt::MatchRecursive);
        QVERIFY(!named.isEmpty());
        pick = named.first();
        af.m_tree->setCurrentItem(pick);
        QLCFixtureDef *def = af.fixtureDef();
        QVERIFY(def != NULL);
        QVERIFY(af.m_modeCombo->count() > 1);
        af.m_modeCombo->setCurrentIndex(1);
        af.slotModeActivated(1);
        const QString mode = af.mode()->name();

        // Still listed: still picked, mode and all.
        af.m_searchEdit->setText(QStringLiteral("martin mac"));
        QCOMPARE(af.fixtureDef(), def);
        QCOMPARE(af.mode()->name(), mode);
        // Hidden by the search, then back.
        af.m_searchEdit->setText(QStringLiteral("zzzz"));
        QVERIFY(af.fixtureDef() == NULL);
        af.m_searchEdit->clear();
        QCOMPARE(af.fixtureDef(), def);
        QCOMPARE(af.mode()->name(), mode);
        QVERIFY(af.m_buttonBox->button(QDialogButtonBox::Ok) != NULL);

        af.m_searchEdit->setText(QStringLiteral("american"));
    }
    // The makers a search opened aren't the ones open next time.
    QCOMPARE(settings.value(SETTINGS_EXPANDED).toList(), QVariantList() << QStringLiteral("Martin"));
    settings.setValue(SETTINGS_EXPANDED, was);
}

void AddFixture_Test::searchOnlineFindsInstallsAndSelectsAFixture()
{
    ScratchHome scratch;
    QTemporaryDir site;
    const QByteArray beam = onlineQxf(QStringLiteral("Zzyzx Lights"), QStringLiteral("Beam 7"));
    serveIndex(site, QStringLiteral("Beam 7"), beam, beam);

    AddFixture af(NULL, m_doc);
    QVERIFY(af.onlineCheck() != NULL);
    af.m_searchEdit->setText(QStringLiteral("zzyzx"));
    QVERIFY2(onlineItem(af.m_tree, QStringLiteral("Zzyzx Lights Beam 7")) == NULL,
             "off by default: nothing online");

    af.onlineCheck()->setChecked(true);
    QVERIFY(OnlineFixtureLibrary::enabled());
    QTreeWidgetItem *item = onlineItem(af.m_tree, QStringLiteral("Zzyzx Lights Beam 7"));
    QVERIFY(item != NULL);
    QCOMPARE(item->text(1), QStringLiteral("Open Fixture Library"));
    QVERIFY2(item->parent()->text(1).isEmpty(), "a list built today isn't marked out of date");

    af.m_tree->setCurrentItem(item);
    QTRY_VERIFY(af.fixtureDef() != NULL);
    QCOMPARE(af.fixtureDef()->manufacturer(), QStringLiteral("Zzyzx Lights"));
    QCOMPARE(af.fixtureDef()->model(), QStringLiteral("Beam 7"));
    QVERIFY(af.mode() != NULL);
    QVERIFY(af.m_fixturesCount->text().contains(QStringLiteral("Fixtures folder")));
    QVERIFY(QFile::exists(QLCFixtureDefCache::userDefinitionDirectory()
                              .absoluteFilePath(QStringLiteral("Zzyzx-Lights-Beam-7.qxf"))));
    // Now it's here, it is listed as a local definition, not online.
    QVERIFY(onlineItem(af.m_tree, QStringLiteral("Zzyzx Lights Beam 7")) == NULL);
}

void AddFixture_Test::searchOnlineRefusesAFileThatIsNotTheListedOne()
{
    ScratchHome scratch;
    QTemporaryDir site;
    serveIndex(site, QStringLiteral("Beam 8"),
               onlineQxf(QStringLiteral("Zzyzx Lights"), QStringLiteral("Beam 8")),
               onlineQxf(QStringLiteral("Zzyzx Lights"), QStringLiteral("Beam 8 changed")));

    AddFixture af(NULL, m_doc);
    af.onlineCheck()->setChecked(true);
    af.m_searchEdit->setText(QStringLiteral("zzyzx beam 8"));
    QTreeWidgetItem *item = onlineItem(af.m_tree, QStringLiteral("Zzyzx Lights Beam 8"));
    QVERIFY(item != NULL);
    af.m_tree->setCurrentItem(item);
    QTRY_VERIFY(af.m_fixturesCount->text().contains(QStringLiteral("checksum")));
    QVERIFY(af.fixtureDef() == NULL);
    QVERIFY(m_doc->fixtureDefCache()->fixtureDef(QStringLiteral("Zzyzx Lights"), QStringLiteral("Beam 8")) == NULL);
    QVERIFY(QDir(QLCFixtureDefCache::userDefinitionDirectory()).entryList(QStringList() << QStringLiteral("*.qxf")).isEmpty());
}

/* Typed the way a person names a light ("Zzyzx Lights Beam 9"), the one
   fetched online is selected once it is here, and a local fixture is found
   by maker and model together too (found live 12-25: it was fetched and
   installed, then hidden by the search box). */
void AddFixture_Test::searchByMakerAndModelSelectsWhatItFetched()
{
    ScratchHome scratch;
    QTemporaryDir site;
    const QByteArray beam = onlineQxf(QStringLiteral("Zzyzx Lights"), QStringLiteral("Beam 9"));
    serveIndex(site, QStringLiteral("Beam 9"), beam, beam);

    AddFixture af(NULL, m_doc);
    af.onlineCheck()->setChecked(true);
    af.m_searchEdit->setText(QStringLiteral("Zzyzx Lights Beam 9"));
    QTreeWidgetItem *item = onlineItem(af.m_tree, QStringLiteral("Zzyzx Lights Beam 9"));
    QVERIFY(item != NULL);
    af.m_tree->setCurrentItem(item);
    QTRY_VERIFY2(af.fixtureDef() != NULL, qPrintable(af.m_fixturesCount->text()));
    QCOMPARE(af.fixtureDef()->model(), QStringLiteral("Beam 9"));

    // A fixture already here, typed as maker and model, is listed and kept.
    AddFixture again(NULL, m_doc);
    again.m_searchEdit->setText(QStringLiteral("zzyzx lights beam 9"));
    QList<QTreeWidgetItem *> found = again.m_tree->findItems(QStringLiteral("Beam 9"),
                                                             Qt::MatchExactly | Qt::MatchRecursive);
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first()->parent()->text(0), QStringLiteral("Zzyzx Lights"));
}

/* The real thing, by hand only (needs the network): with QLC_FIXTURE_LIVE=1,
   the published index (QLC_FIXTURE_INDEX_URL or the default) is read, an
   Open Fixture Library fixture this build doesn't ship is searched for,
   picked, downloaded, checked and installed, and patched into the show. */
void AddFixture_Test::searchOnlineLive()
{
    if (qEnvironmentVariable("QLC_FIXTURE_LIVE") != QLatin1String("1"))
        QSKIP("QLC_FIXTURE_LIVE=1 runs it against the published list");
    ScratchHome scratch;
    OnlineFixtureLibrary *lib = OnlineFixtureLibrary::instance();
    lib->setIndexUrl(OnlineFixtureLibrary::defaultIndexUrl());
    lib->load(true);
    QTRY_VERIFY_WITH_TIMEOUT(!lib->isLoading(), 60000);
    QVERIFY2(!lib->index().isEmpty(), qPrintable(lib->lastError()));
    qInfo("list: %d fixtures, generated %s", int(lib->index().entries().size()),
          qPrintable(lib->index().generated()));
    QVERIFY(!lib->index().isStale(QDateTime::currentDateTimeUtc()));

    const QString want = qEnvironmentVariable("QLC_FIXTURE_LIVE_MODEL");
    FixtureIndex::Entry pick;
    for (const FixtureIndex::Entry &e : lib->index().entries())
        if (e.source == QLatin1String("ofl")
            && m_doc->fixtureDefCache()->fixtureDef(e.manufacturer, e.model) == NULL
            && (want.isEmpty() || (e.manufacturer + QLatin1Char(' ') + e.model) == want))
        {
            pick = e;
            break;
        }
    QVERIFY2(!pick.model.isEmpty(), "no OFL fixture this build lacks");
    qInfo("picking %s %s", qPrintable(pick.manufacturer), qPrintable(pick.model));

    AddFixture af(NULL, m_doc);
    af.onlineCheck()->setChecked(true);
    af.m_searchEdit->setText(pick.manufacturer + QLatin1Char(' ') + pick.model);
    QTreeWidgetItem *item = onlineItem(af.m_tree, pick.manufacturer + QLatin1Char(' ') + pick.model);
    QVERIFY(item != NULL);
    QCOMPARE(item->text(1), QStringLiteral("Open Fixture Library"));
    af.m_tree->setCurrentItem(item);
    QTRY_VERIFY2_WITH_TIMEOUT(af.fixtureDef() != NULL || af.m_onlineError,
                              qPrintable(af.m_fixturesCount->text()), 60000);
    QVERIFY2(af.fixtureDef() != NULL, qPrintable(af.m_fixturesCount->text()));
    QVERIFY(af.mode() != NULL);

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName(af.name().isEmpty() ? pick.model : af.name());
    fxi->setUniverse(af.universe());
    fxi->setAddress(af.address());
    fxi->setFixtureDefinition(af.fixtureDef(), af.mode());
    QVERIFY(m_doc->addFixture(fxi));
    qInfo("patched %s at %u.%u, %u channels, mode %s", qPrintable(fxi->name()), fxi->universe() + 1,
          fxi->address() + 1, fxi->channels(), qPrintable(af.mode()->name()));
    QCOMPARE(fxi->channels(), quint32(af.mode()->channels().size()));
    m_doc->deleteFixture(fxi->id());
}

QTEST_MAIN(AddFixture_Test)

void AddFixture_Test::inventoryModeHidesAddressAndIgnoresOverlap()
{
    // Occupy universe 1's first channels so a normal add there would overlap.
    Fixture *taken = new Fixture(m_doc);
    taken->setChannels(512);
    QVERIFY(m_doc->addFixture(taken));

    AddFixture af(NULL, m_doc);
    af.setInventoryMode(true);
    QVERIFY(af.inventoryMode());
    QVERIFY(af.m_universeCombo->isHidden());
    QVERIFY(af.m_addressSpin->isHidden());
    QVERIFY(af.m_gapSpin->isHidden());
    QVERIFY(af.windowTitle().contains("Inventory"));
    // The channel count is a footprint decision: made when patching, not here.
    QVERIFY(af.m_channelsSpin->isHidden());
    QVERIFY(af.m_channelsLabel->isHidden());

    // A staged fixture claims no address, so a full universe is no obstacle.
    af.m_addressSpin->setValue(1);
    QVERIFY(!af.invalidAddress());

    m_doc->deleteFixture(taken->id());
}

void AddFixture_Test::connectionAndIpAreReported()
{
    AddFixture af(NULL, m_doc);
    QCOMPARE(af.connection(), Fixture::Dmx);
    QVERIFY(af.ipAddress().isEmpty());
    QVERIFY(!af.m_ipEdit->isEnabled());              // only a network fixture has an IP

    af.m_ipEdit->setText("172.18.2.41");
    QVERIFY2(af.ipAddress().isEmpty(), "a DMX fixture must not carry an IP");

    af.m_connectionCombo->setCurrentIndex(af.m_connectionCombo->findData(
        AddFixture::connectionKey(Fixture::Network, Fixture::ArtNetTransport)));
    QCOMPARE(af.connection(), Fixture::Network);
    QVERIFY(af.m_ipEdit->isEnabled());
    QCOMPARE(af.ipAddress(), QString("172.18.2.41"));
}

void AddFixture_Test::findAddressIgnoresUnpatchedFixtures()
{
    // An inventory fixture sits on the placeholder 0/0 and claims nothing: a
    // new fixture still goes to address 1, not after the placeholder.
    QList <Fixture*> fixtures;
    Fixture *staged = new Fixture(m_doc);
    staged->setChannels(24);
    staged->setPatched(false);
    fixtures << staged;
    QCOMPARE(AddFixture::findAddress(8, fixtures, 4), quint32(0));
    staged->setPatched(true);
    QCOMPARE(AddFixture::findAddress(8, fixtures, 4), quint32(24));
    delete staged;
}

/* "When adding a fixture and the existing gap isn't big enough for the
   fixtures, it should check for the next available gap in addresses on a
   universe and auto change to that gap." */
void AddFixture_Test::theAddressMovesToTheNextGapThatFits()
{
    // Universe 4: 1-16 and 41-56 taken, so the gaps are 17-40 (24) and 57-512.
    const quint32 uni = 3;
    QList<quint32> made;
    for (quint32 at : { quint32(0), quint32(40) })
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setChannels(16);
        fxi->setUniverse(uni);
        fxi->setAddress(at);
        QVERIFY(m_doc->addFixture(fxi));
        made << fxi->id();
    }

    AddFixture af(NULL, m_doc);
    af.m_universeCombo->setCurrentIndex(int(uni));
    af.slotUniverseActivated(int(uni));
    af.m_channelsSpin->setValue(8);
    af.m_addressSpin->setValue(17);
    QVERIFY(!af.invalidAddress());
    QVERIFY(af.m_addrErrorLabel->isHidden());
    // As many as a universe holds, not only what is left after the address.
    QCOMPARE(af.m_amountSpin->maximum(), 64);

    // Three of 8 fill the 24: still there. A fourth does not fit: the next gap.
    af.m_amountSpin->setValue(3);
    QCOMPARE(af.m_addressSpin->value(), 17);
    QVERIFY(af.m_addrErrorLabel->isHidden());
    af.m_amountSpin->setValue(4);
    QCOMPARE(af.m_addressSpin->value(), 57);
    QCOMPARE(af.address(), quint32(56));
    QVERIFY(!af.invalidAddress());
    QVERIFY(!af.m_addrErrorLabel->isHidden());
    QCOMPARE(af.m_addrErrorLabel->text(), QString("Moved to address 57: no room at 17 for 32 channels."));
    // Fewer again: it stays where it is, and the note goes.
    af.m_amountSpin->setValue(3);
    QCOMPARE(af.m_addressSpin->value(), 57);
    QVERIFY(af.m_addrErrorLabel->isHidden());

    // A gap between them that no longer fits: on to the next.
    af.m_addressSpin->setValue(17);
    QVERIFY(!af.invalidAddress());
    af.m_gapSpin->setValue(1);                  // 3 x 8 + 2 = 26 in a gap of 24
    QCOMPARE(af.m_addressSpin->value(), 57);
    QVERIFY(af.m_addrErrorLabel->text().contains("for 26 channels"));
    af.m_gapSpin->setValue(0);

    // A bigger footprint (another mode): the same.
    af.m_amountSpin->setValue(1);
    af.m_addressSpin->setValue(17);
    af.m_channelsSpin->setValue(30);
    QCOMPARE(af.m_addressSpin->value(), 57);
    QVERIFY(!af.invalidAddress());
    af.m_channelsSpin->setValue(8);

    // Past the end of the universe: back to the first gap from the start that takes it.
    af.m_addressSpin->setValue(400);
    af.m_amountSpin->setValue(20);              // 160 from 400 runs past 512
    QCOMPARE(af.m_addressSpin->value(), 57);
    QVERIFY(!af.invalidAddress());

    // An address typed onto a fixture is not moved from under the typing: it is marked.
    af.m_amountSpin->setValue(1);
    af.m_addressSpin->setValue(5);
    QCOMPARE(af.m_addressSpin->value(), 5);
    QVERIFY(af.invalidAddress());
    QVERIFY(af.m_addrErrorLabel->text().contains("Address already used"));
    af.m_addressSpin->setValue(17);
    QVERIFY(!af.invalidAddress());

    // No gap on the universe takes them: said, marked, the address left alone.
    af.m_channelsSpin->setValue(100);
    af.m_addressSpin->setValue(57);
    af.m_amountSpin->setValue(5);               // 500 in the 456 after 56
    QCOMPARE(af.m_addressSpin->value(), 57);
    QVERIFY(af.invalidAddress());
    QVERIFY(af.m_addrErrorLabel->text().contains("No free gap of 500 channels"));
    af.m_amountSpin->setValue(4);               // 400: fits again
    QVERIFY(!af.invalidAddress());

    for (quint32 id : made)
        m_doc->deleteFixture(id);
}

void AddFixture_Test::inventoryQuantityIsNotLimitedByAUniverse()
{
    // "why can't I add more than 1 fixture here?": a 165-channel fixture with
    // the (hidden) address where the auto-search put it left room for one.
    AddFixture af(NULL, m_doc);
    af.m_channelsSpin->setValue(165);
    af.m_addressSpin->setValue(300);
    QCOMPARE(af.m_amountSpin->maximum(), 3);          // patching: what a universe holds

    af.setInventoryMode(true);
    QVERIFY(af.m_amountSpin->maximum() >= 100);
    af.m_amountSpin->setValue(16);
    QCOMPARE(af.amount(), 16);

    // And it stays lifted when the hidden address or footprint moves.
    af.m_addressSpin->setValue(400);
    af.m_channelsSpin->setValue(200);
    QCOMPARE(af.amount(), 16);
}

void AddFixture_Test::addingMoreStartsOnTheSameModelAndMode()
{
    // "when I right click on a model .. it should auto select that model from
    // the list for adding": the dialog starts on the model AND the mode.
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Martin", "MAC300");
    QVERIFY(def != NULL);
    QVERIFY(def->modes().size() > 1);
    QLCFixtureMode *second = def->modes().at(1);
    Fixture *like = new Fixture(m_doc);
    like->setFixtureDefinition(def, second);

    AddFixture af(NULL, m_doc);
    QVERIFY(af.fixtureDef() != def);                  // Generic by default
    af.preselectLike(like);
    af.setInventoryMode(true);
    QCOMPARE(af.fixtureDef(), def);
    QCOMPARE(af.mode(), second);

    // A manufacturer's folder: that manufacturer, opened.
    AddFixture bf(NULL, m_doc);
    bf.preselectManufacturer("Martin");
    QTreeWidgetItem *martin = NULL;
    for (int i = 0; i < bf.m_tree->topLevelItemCount(); ++i)
        if (bf.m_tree->topLevelItem(i)->text(0) == "Martin")
            martin = bf.m_tree->topLevelItem(i);
    QVERIFY(martin != NULL);
    QVERIFY(martin->isExpanded());

    delete like;
}

/* Included, Local, or (one day) Downloadable: each model in the list says
   where its definition comes from. */
void AddFixture_Test::eachModelSaysWhereItsDefinitionComesFrom()
{
    QLCFixtureDef *local = new QLCFixtureDef();
    local->setManufacturer("Zz Test");
    local->setModel("My Own Bar");
    local->setSource(QLCFixtureDef::Local);
    local->setOverridesIncluded(true);
    QLCFixtureMode *mode = new QLCFixtureMode(local);
    mode->setName("1ch");
    local->addMode(mode);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(local));

    AddFixture af(NULL, m_doc);
    QCOMPARE(af.m_tree->columnCount(), 2);
    QList<QTreeWidgetItem *> found = af.m_tree->findItems("My Own Bar", Qt::MatchExactly | Qt::MatchRecursive);
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first()->text(1), QString("Local — replaces the included one"));
    found = af.m_tree->findItems("MAC 250", Qt::MatchStartsWith | Qt::MatchRecursive);
    QVERIFY(!found.isEmpty());
    QCOMPARE(found.first()->text(1), QString("Included"));
}

/* Network fixtures go as Art-Net -- or, for WLED on Wi-Fi, through WLED's own
   API. The choice is offered, read back, and shown again when edited. */
void AddFixture_Test::aNetworkFixtureCanBeSentToByWled()
{
    {
        AddFixture af(NULL, m_doc);
        const int wled = af.m_connectionCombo->findText("Network (WLED, JSON over Wi-Fi)");
        QVERIFY(wled >= 0);
        af.m_connectionCombo->setCurrentIndex(wled);
        QCOMPARE(af.connection(), Fixture::Network);
        QCOMPARE(af.transport(), Fixture::WledTransport);
        QVERIFY(af.m_ipEdit->isEnabled());
        af.m_connectionCombo->setCurrentIndex(af.m_connectionCombo->findText("DMX"));
        QCOMPARE(af.connection(), Fixture::Dmx);
        QVERIFY(!af.m_ipEdit->isEnabled());
    }
    Fixture *lantern = new Fixture(m_doc);
    lantern->setName("Lantern SL");
    lantern->setChannels(4);
    lantern->setAddress(100);
    lantern->setConnection(Fixture::Network);
    lantern->setIPAddress("192.168.20.185");
    lantern->setTransport(Fixture::WledTransport);
    QVERIFY(m_doc->addFixture(lantern));
    AddFixture edit(NULL, m_doc, lantern);
    QCOMPARE(edit.transport(), Fixture::WledTransport);
    QCOMPARE(edit.ipAddress(), QString("192.168.20.185"));
}

// Fixed: a fixture past the 1024-universe maximum is refused. The Add Fixture
// search finds no address once every universe up to the maximum is full (and
// offers none past it); the engine refuses one handed in anyway, adding no
// universe under it. (The dialog itself cannot be driven to universe 1025: its
// combo lists existing universes and the address clamps inside one; building
// 1024 universes costs ~18 s, so the maximum is exercised without them.)
void AddFixture_Test::aFixturePastTheUniverseLimitIsRefused()
{
    const quint32 maxU = InputOutputMap::maxUniverses();
    Doc doc(this);
    const quint32 before = doc.inputOutputMap()->universesCount();

    // Every universe up to the maximum has a fixture in its middle (channel 256),
    // leaving no 300 contiguous: no address is found anywhere, none past the end
    QList<Fixture*> blocked;
    for (quint32 u = 0; u < maxU; u++)
    {
        Fixture *fxi = new Fixture(&doc);
        fxi->setChannels(1);
        fxi->setUniverse(u);
        fxi->setAddress(255);
        fxi->setID(u);
        blocked << fxi;
    }
    QCOMPARE(AddFixture::findAddress(300, blocked, maxU), QLCChannel::invalid());
    QCOMPARE(AddFixture::findAddress(255, blocked, maxU), quint32(0));
    QCOMPARE(AddFixture::findAddress(300, blocked.mid(0, int(maxU) - 1), maxU),
             quint32((maxU - 1) << 9));
    qDeleteAll(blocked);

    // The engine's own refusal, were one handed in anyway
    Fixture *past = new Fixture(&doc);
    past->setChannels(20);
    past->setUniverse(maxU);
    past->setAddress(0);
    QVERIFY(!doc.addFixture(past));
    delete past;
    Fixture *over = new Fixture(&doc);
    over->setChannels(20);
    over->setUniverse(maxU - 1);
    over->setAddress(500);                    // ends in universe maxU + 1
    QVERIFY(!doc.addFixture(over));
    delete over;
    QCOMPARE(doc.fixtures().size(), 0);
    QCOMPARE(doc.inputOutputMap()->universesCount(), before);   // none added under it
}
