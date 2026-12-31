/*
  Q Light Controller Plus - Unit test
  commandlights_test.h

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

#ifndef COMMANDLIGHTS_TEST_H
#define COMMANDLIGHTS_TEST_H

#include <QObject>

#include "showtreecommand.h"

class ShowTreeController;
class FixtureGroup;
class Doc;

/** The Show Tree's command line with lights picked on the plot or in a rig
 *  view, or named one by one: showtreecommandlights.cpp. */
class CommandLights_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aLookGoesOnTheLightsPicked();
    void otherLinesAreTheCues();
    void severalCuesEach();
    void lightsThatAreAGroupsGoAsThatGroup();
    void justThoseLights();
    void aLayerThereGetsTheChange();
    void aGroupAndMore();
    void twoGroupsOfTheSameLights();
    void aGroupOfSomeOfTheirCellsIsNotThem();
    void twoGroupsAreNotAsked();
    void anotherShowIsAskedAgain();
    void namedOneByOne();
    void namedOneByOneAsTheyAre();
    void release();
    void deleteAsksWhich();
    void deleteWithNoLayer();
    void deselect();

private:
    using Cmd = ShowTreeCommand;
    Cmd::Result go(const QString &line) { return m_cmd->run(line, m_ctx); }
    quint32 group(const QString &name, const QList<quint32> &lights);
    /** Cue 1.0.@a n's layers, as the prompt names lights: "USTs", "6 lights". */
    QStringList layers(int n) const;
    /** What cue 1.0.@a n's layer @a at sets, "colour: Blue". */
    QStringList looks(int n, int at) const;
    QString tree() const;

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    /** Six LM70s, which are the USTs, and two more. */
    QList<quint32> m_usts, m_booms;
    quint32 m_group = 0, m_list = 0;
    QList<quint32> m_cues;
};

#endif
