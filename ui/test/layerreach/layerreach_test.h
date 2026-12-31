/*
  Q Light Controller Plus
  layerreach_test.h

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

#ifndef LAYERREACH_TEST_H
#define LAYERREACH_TEST_H

#include <QObject>

class Doc;
class Fixture;

/* LayerReach (docs/design/LAYER_PAGE_ROWS.md): what a layer's lights can and
   can't do, in words. The page made of them is in ui/test/showtreeview. */
class LayerReach_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void whatTheyLackIsOneSentence();
    void onlySomeAreNamedOrCounted();
    void aLightsOwnDefinitionSaysWhatItHas();
    void fixedLightsPointSomewhere();
    void severalPlacesAreCounted();
    void aBeamThatNeverComesDownSaysWhereItGoes();
    void whatHasNoBeamToPointSaysNothing();

private:
    /** A light of one head with @p groups' channels; @p presets for them. */
    Fixture *light(const QString &name, const QList<int> &groups, int type, const QStringList &names = QStringList());
    /** @p fixture hung 5 m up at @p x, @p y, pointing @p down degrees below
     *  level toward @p bearing (0 the audience, 90 stage right). */
    void hang(const Fixture *fixture, double x, double y, double bearing, double down);
    Doc *m_doc = nullptr;
};

#endif
