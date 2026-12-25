/*
  Q Light Controller - Unit test
  inputpatch_test.h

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

#ifndef INPUTPATCH_TEST_H
#define INPUTPATCH_TEST_H

#include <QObject>

class Doc;
class InputPatch_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void patch();
    void parameters();
    /** What one plugin was told isn't replayed onto the next when its device
     *  comes back (reconnect()); the same plugin on another line keeps it. */
    void anotherPluginForgetsTheOldOnesParameters();
    /** Only the patch's own line and universe reach the show, on the
     *  channels its map gives them; a board's values stop with its patch. */
    void onlyItsOwnLineReachesTheShow();
    /** A frame of input flushed on a universe thread reaches the GUI
     *  thread as ONE queued call, not one event per value per receiver,
     *  every value in it, in the patch's universe (pb5). */
    void flushFromAUniverseThreadIsOneEvent();
    /** Values go out in the order they came, whatever the frame: a press
     *  that passes straight through takes what was read before it along
     *  (the FaderPort's Shift+Stop in one frame stopped nothing). */
    void valuesGoOutInTheOrderTheyCame();
    /** A receiver of inputValueChanged() may call back into the patch
     *  (deviceChannel(), showChannel(), channelMap(), setChannelMap()) from
     *  the emit: the patch never emits with its lock held. 0.4.0 froze
     *  when the pad's role lookup did (watchdog: fails, never hangs). */
    void receiversCanCallBackIn();

private:
    Doc* m_doc;
};

#endif
