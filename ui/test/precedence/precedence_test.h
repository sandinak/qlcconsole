/*
  Q Light Controller Plus
  precedence_test.h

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

#ifndef PRECEDENCE_TEST_H
#define PRECEDENCE_TEST_H

#include <QObject>
#include <QTemporaryDir>
#include <QHash>
#include <QStringList>
#include <functional>

class SimpleDeskEngine;
class IOPluginStub;
class FixtureGroup;
class VCSlider;
class Fixture;
class Chaser;
class QWidget;
class Doc;

/** What wins, run for real: the chart and the tables of
 *  docs/features/what-wins.md. Every source is started on one light, two at
 *  a time, in both orders, and the level that goes out says who won. */
class Precedence_Test final : public QObject
{
    Q_OBJECT

public:
    /** One way to put a level on the light */
    struct Source
    {
        QString name;
        std::function<void(int dim, int pan)> on;
        std::function<void()> off;
        /** Its place in the order: the enum of Universe::FaderPriority */
        double level = 0;
        /** It takes the light: brightness is its own, lower or not */
        bool outright = false;
        bool pan = true;            ///< it sets the pan too, and keeps it
        bool full = false;          ///< always at full (Highlight)
        /** Pairs with these are not a matter of level: left out */
        QStringList settledBy = QStringList();
    };

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void everyPair();
    void theMastersAndTheStops();
    void kindsOfThing();

private:
    void tick(int n = 4);
    int dim();
    int pan();
    /** What left for the rig (the dimmer when no address is given) */
    int sent(int address = -1);
    QList<Source> sources();
    void checkEveryPair(const QList<Source> &all);
    void takeDeskOut(QList<Source> *all);
    static int expected(const Source &first, int firstValue,
                        const Source &second, int secondValue, bool brightness);
    void allOff(const QList<Source> &all);

    QTemporaryDir m_settings;
    QTemporaryDir m_scripts;
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    QWidget *m_parent = nullptr;
    SimpleDeskEngine *m_desk = nullptr;
    VCSlider *m_plain = nullptr;
    VCSlider *m_monitored = nullptr;
    Fixture *m_spot = nullptr;
    FixtureGroup *m_group = nullptr;
    int m_dimAt = 0, m_panAt = 0;
    quint32 m_dimCh = 0, m_panCh = 0;
};

#endif
