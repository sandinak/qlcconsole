/*
  Q Light Controller Plus - Unit test
  controlsearch_test.h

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

#ifndef CONTROLSEARCH_TEST_H
#define CONTROLSEARCH_TEST_H

#include <QObject>
#include <QTemporaryDir>

class IOPluginStub;
class Fixture;
class VCButton;
class VCFrame;
class Scene;
class App;
class Doc;

class ControlSearch_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void anAddressIsReadAsTheAppWritesIt();
    void aWidgetIsFoundByWhatItIsAndDoes();
    void aWidgetIsFoundByTheFixtureOrAddressItMoves();
    void pickingOneOpensItsFrameAndPage();
    void typingPressesAndChangesNothing();
    void theSearchStaysInOperate();
    void aBoardJobIsFoundWithWhatItNeeds();
    void aBoardJobIsFoundByWhatItMoves();
    void pickingAJobRingsItsKey();
    void aJobWithNoDrawingShowsItsRow();
    void aBoardNotPluggedInIsFoundToo();
    void shots();

private:
    void showConsole();
    Scene *scene(const QString &name, quint32 channel);
    VCButton *button(VCFrame *parent, const QString &caption, quint32 function, int page = 0);
    bool plugXTouch();

    QTemporaryDir m_settings;
    App *m_app = nullptr;
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    Fixture *m_curtain = nullptr;
    VCFrame *m_pages = nullptr;         //!< two pages; "Curtain Out" in a folded frame on the second
    VCFrame *m_folded = nullptr;
    VCButton *m_warm = nullptr, *m_out = nullptr;
};

#endif
