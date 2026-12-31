/*
  Q Light Controller Plus - qlcconsole
  crashes_test.cpp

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

/* Crashes found by driving the app with random hands (2026-12-31), each as
   the few steps a person takes to get there. On the old code the test
   program itself crashes. */

#include <QApplication>
#include <QSettings>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "functionmanager.h"
#include "functionstreewidget.h"
#undef protected
#undef private

#include "crashes_test.h"
#include "chaser.h"
#include "collection.h"
#include "doc.h"
#include "scene.h"

void Crashes_Test::initTestCase()
{
    // Never the user's settings and files, nor a controller of this machine.
    QVERIFY(m_home.isValid() && m_plugins.isValid());
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());
    qputenv("QLC_IOPLUGIN_DIR", m_plugins.path().toLocal8Bit());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));
}

void Crashes_Test::init()
{
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
}

void Crashes_Test::cleanup()
{
    delete m_app;
    m_app = nullptr;
}

void Crashes_Test::aNewFunctionWithAnotherKindsHeadingSelected_data()
{
    QTest::addColumn<QString>("selected");
    QTest::addColumn<QString>("folder");
    QTest::newRow("the chasers' heading") << "Chaser/" << "";
    QTest::newRow("a folder of chasers") << "Chaser/Songs" << "Songs";
    QTest::newRow("a scene in a folder") << "" << "Acts";
}

void Crashes_Test::aNewFunctionWithAnotherKindsHeadingSelected()
{
    QFETCH(QString, selected);
    QFETCH(QString, folder);
    Doc *doc = m_app->doc();
    Chaser *chaser = new Chaser(doc);
    chaser->setName("Chase");
    chaser->setPath("Songs");
    QVERIFY(doc->addFunction(chaser));
    Scene *scene = new Scene(doc);
    scene->setName("Look");
    scene->setPath("Acts");
    QVERIFY(doc->addFunction(scene));

    FunctionManager *manager = FunctionManager::instance();
    QVERIFY(manager != nullptr);
    FunctionsTreeWidget *tree = manager->m_tree;
    QTreeWidgetItem *row = selected.isEmpty() ? tree->functionItem(scene) : tree->m_foldersMap.value(selected);
    QVERIFY(row != nullptr);
    const struct { void (FunctionManager::*add)(); Function::Type type; } adds[] = {
        { &FunctionManager::slotAddCollection, Function::CollectionType },
        { &FunctionManager::slotAddEFX, Function::EFXType },
        { &FunctionManager::slotAddRGBMatrix, Function::RGBMatrixType },
    };
    for (const auto &a : adds)
    {
        tree->clearSelection();
        row->setSelected(true);
        const QList<Function *> before = doc->functions();
        (manager->*a.add)();
        Function *made = nullptr;
        for (Function *f : doc->functions())
            if (!before.contains(f))
                made = f;
        QVERIFY(made != nullptr);
        QCOMPARE(made->type(), a.type);
        QCOMPARE(made->path(true), folder);
        QVERIFY(tree->functionItem(made) != nullptr);
    }

    // A show saved by a build that kept such a path opens too.
    Collection *stray = new Collection(doc);
    stray->setPath("Chaser/");
    QVERIFY(doc->addFunction(stray));
    QVERIFY(tree->functionItem(stray) != nullptr);
}

QTEST_MAIN(Crashes_Test)
