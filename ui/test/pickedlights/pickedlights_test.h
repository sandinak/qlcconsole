/*
  Q Light Controller Plus - qlcconsole
  pickedlights_test.h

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

#ifndef PICKEDLIGHTS_TEST_H
#define PICKEDLIGHTS_TEST_H

#include <functional>
#include <QObject>

class ShowTreeController;
class CommandPrompt;
class ShowTreeView;
class QTreeWidgetItem;
class Doc;

/** Lights picked on the plot or in the Rig Overview, in the Show Tree's
 *  command line (showtreelights.cpp). What a line does with them:
 *  commandlights_test. */
class PickedLights_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void thePromptNamesThem();
    void onlyThosePickedThere();
    void aLayersRowGivesWayToItsCue();
    void anotherCueKeepsThem();
    void aLayerPickedInTheTreeIsWhatItIsAbout();
    void aLineIsAboutThem();
    void aGroupIsSaidOnce();
    void justTheLightsIsOneStep();
    void justTheLightsNotAfterSomethingElse();
    void whichOfTwoGroups();
    void useInCueSaysIt();
    void saidOnceBetweenThem();
    void whichGroupIsAskedOnceBetweenThem();
    void useInTheOpenCue();
    void aGroupsOwnRowNeedsNoWord();
    void looseLightsNeedNoWord();
    void escLetsGoLast();
    void escInTheTreeToo();
    void deselectLetsGo();
    void aLetterFromThePlot();
    void notAHitsKeyThere();
    void onAGreyRow();
    void fromTheViewsThemselves();
    void aLayerGoneToMarksNothing();
    void aPickTheWorkbenchWidensStaysMarked();
    void inTheTerminal();
    void withTheWorkbenchHere();
    void notInOperate();
    void aLongNameLeavesRoom();
    void picture();

private:
    void pick(const QList<quint32> &lights, int place);
    QString prompt() const;
    QString run(const QString &line);
    void click(QTreeWidgetItem *item);
    QTreeWidgetItem *row(int kind, const QString &name) const;
    /** The link in the message whose address begins so, clicked. */
    void follow(const QString &link);
    /** The layers of the first cue (or cue @a n), by how many groups and
     *  lights: "1+0". */
    QStringList layers(int n = 0) const;
    /** Use in Cue ▸ @a item on @a lights: Recent Cues' cue of that name, or
     *  the item with that object name. */
    void use(const QString &item, const QList<quint32> &lights, quint32 group = 0xFFFFFFFF);

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeView *m_view = nullptr;
    QList<quint32> m_usts, m_booms;
    quint32 m_list = 0;
    QList<quint32> m_cues;
    /** The notice line: what it said last, its Undo and its other button. */
    QString m_said, m_other;
    std::function<void()> m_undo, m_doOther;
};

#endif
