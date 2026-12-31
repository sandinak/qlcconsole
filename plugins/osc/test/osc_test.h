/*
  Q Light Controller Plus - qlcconsole
  osc_test.h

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

#ifndef OSC_TEST_H
#define OSC_TEST_H

#include <QObject>
#include <QStringList>

/* Hostile network input to the OSC plugin: what one UDP datagram from
   anyone on the show network can do. Loopback only. */
class OSC_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Review 16 F5: not one of the outputs a universe with Show-only
     *  fixtures may use (QLCIOPlugin::isNetworkDmxOutput()). */
    void showOnlyMayNotUseIt();
    void validMessagesStillParse();
    void validBundlesStillParse();

    void aBundleWithANegativeSizeEnds();
    void aBundleWithAHugeSizeEnds();
    void aBundleCutInsideASizeIsDropped();
    void tagsWithNoEndAreDropped();
    void aStringWithNoEndIsDropped();
    void outOfRangeNumbersAreClamped();
    void randomDatagramsNeverCrash();

    void theInputListensOnlyOnItsInterface();
    void manyPathsDoNotGrowMemoryWithoutBound();
    /** At most a universe of values a message, and no path over 255 letters */
    void aHugeMessageIsCutShort();
    void aLoopbackSenderDrivesTheInput();
    void aStormLeavesTheConsoleAlive();
    void aBigBundleIsHeardInTurns();

    /* What it sends and where (coverage campaign): to sockets of the test's
       own on 127.0.0.1, nothing else. */
    void dmxAndGenericMessageLayout();
    void universeDefaultsAndTheirReturns();
    void onlyChangedChannelsAreSent();
    void aChangeThatDidNotGoIsStillOwed();
    void feedbackKeepsMultiValuePaths();
    void multiValueInputIsSplitPerValue();
    /** Show control out: a ready packet leaves the line's socket for the
     *  address and port given, byte for byte; nothing for a bad target. */
    void aShowControlPacketLeavesTheLineToTheTarget();
    /** An output on a real interface with no target IP sends nowhere, and
     *  says so (outputProblems(), the footer) until a target is set. */
    void anOutputWithNoTargetSaysSo();
    /** What the plugin keeps for the show file: only what differs from
     *  the default; its writes and feedback reach the controller */
    void pluginKeepsOnlyWhatDiffersFromTheDefault();

    /** Patching while the other universes send. */
    void patchingWhileSendingIsSafe();

    /** A network that appears mid-show never renumbers the patched lines. */
    void aNewNetworkLeavesTheLinesInPlace();
    void aLineFollowsItsAddress();

public slots:
    /** valueChanged() of aBigBundleIsHeardInTurns()'s controller */
    void slotHeard(quint32 universe, quint32 input, quint32 channel, uchar value, const QString &key);

private:
    QStringList m_heard;
};

#endif
