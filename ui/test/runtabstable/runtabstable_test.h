/*
  Q Light Controller Plus
  runtabstable_test.h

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

#ifndef RUNTABSTABLE_TEST_H
#define RUNTABSTABLE_TEST_H

#include <QObject>
#include <QString>
#include <QList>
#include <QHash>

#include <functional>

class QTemporaryDir;
class QWidget;
class App;

/* The Run tab never moves under the operator's click (fix/060-run-tab-
   stable-layout): a message that comes or goes -- the notice line over the
   tabs (the Operate offer, a controller unplugged), a GO held, the crash
   offer, venue focus waiting, the pad's hit, a hazard's standby call, the
   hit strip, the header's chips -- leaves GO, Back, Sub GO, Stop, the cue
   list and each group master exactly where they were, in the real main
   window at 1024x640, 1440x900 and 1920x1080. */
class RunTabStable_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    /** Each message one by one, then all of them together, at each size:
     *  every control's place on the screen is the same as with none; each
     *  message is on the screen, amber stays amber, and none covers a
     *  control. Pictures of each into QLC_SHOT_DIR when it is set. */
    void noMessageMovesAControl();
    /** All messages at 1024x640 and 1440x900: clicking +N More (QTest)
     *  opens a panel that moves no control and lies over neither the
     *  transport nor the group masters; GO clicked while it is open plays
     *  the next cue; Esc, its × and +N More close it. At 1024x640 (the
     *  crash offer folded) it has the offer's whole sentence and its Load as
     *  Standby and Dismiss, each clicking the row's own button (same slot,
     *  same effect). Its buttons share one font size. */
    void foldedMessageKeepsItsButtons();
    /** STOP ALL in the show with a long message already in the row: its line
     *  and its way back are on the screen at every size, cut to fit where
     *  the row is short of them, whole on hover and under More; a line about
     *  fixture files isn't there in Operate and is back in Design. */
    void whatWasStoppedIsAlwaysSaid();
    /** A DualSense gone: the amber line has How to Connect…; the click
     *  opens the pairing steps and leaves the line up. Any other amber line
     *  has no button. */
    void aLostPadsLineHasHowToConnect();
    /** The keyboard fuzz test (12-30): a group master clicked never has the
     *  keyboard, so Down and Home stay the cue list's. */
    void aGroupMasterTakesNoKeys();

private:
    struct Message
    {
        QString name;
        std::function<void()> show;
        std::function<void()> hide;
        /** What must be on the screen while it shows */
        std::function<QWidget *()> seen;
    };
    /** A production with a list of four cues, two group masters, a Burst
     *  hazard and a hit. */
    void makeShow();
    QList<Message> messages();
    /** The Run tab's controls by name (GO, the list, each group master ...). */
    QHash<QString, QWidget *> runControls();

    App *m_app = nullptr;
    QTemporaryDir *m_pluginDir = nullptr;
    quint32 m_production = 0;
    quint32 m_list = 0;
    qint64 m_now = 100000;
    qint64 m_firstGo = 0;
};

#endif
