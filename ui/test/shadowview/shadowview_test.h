/*
  Q Light Controller Plus
  shadowview_test.h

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

#ifndef SHADOWVIEW_TEST_H
#define SHADOWVIEW_TEST_H

#include <QObject>

class Doc;

/** The Shadow effect as the Rig Overview and the plot draw it
 *  (docs/design/SHADOW.md): the person cut out of the light, as tall as was
 *  asked for, in the colour of the other lights; the mark in Design. */
class ShadowView_Test : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** The pieces a shadow leaves of a lit triangle cover the rest of it,
     *  once, and none of the shadow. */
    void whatIsLeftIsTheLitRest();
    /** Dark from the deck to the height asked for, lit over it and beside. */
    void theShadowIsAsTallAsAsked();
    /** Three lights: each shadow is the colour of the other two. */
    void threeLightsThrowThreeColours();
    /** Without a Shadow a person in a light is drawn as before: the pool
     *  goes on behind them. */
    void noShadowWithoutTheEffect();
    /** The cross, the line and the height: while designing, not in Operate. */
    void theMarkIsThereInDesign();
    /** The plot has the same mark. */
    void thePlotHasTheMark();

private:
    Doc *m_doc = nullptr;
};

#endif
