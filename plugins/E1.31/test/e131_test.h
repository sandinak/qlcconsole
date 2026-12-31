/*
  Q Light Controller Plus
  e131_test.h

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

#ifndef E131_TEST_H
#define E131_TEST_H

#include <QObject>

class E131_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Review 21: a cleared ucastIP / multicast / universe / group is the
     *  controller's default at once, not at a reconnect */
    void r21_aClearedTargetIsTheDefaultAtOnce();
    /** A held line (rig network gate) never retries a closing frame */
    void aHeldLineNeverRetriesTheClosingFrame();
    /** Review 18: forgetOutput() takes the universe out of the controller */
    void r18_aForgottenUniverseLeavesTheController();
    /** Review 16 F5: one of the outputs a universe with Show-only
     *  fixtures may use (QLCIOPlugin::isNetworkDmxOutput()). */
    void showOnlyMayUseIt();
    /* Send failure reporting through SendHealth (whose rules artnet_test
       covers in full): results are injected, nothing is sent. */
    void transientFailuresAreNotReported();
    void sustainedFailureIsReportedOnceAndRecovers();
    void alternatingResultsDoNotToggle();
    void aNewTargetStartsClean();
    void pluginGroupsAProblemsUniverses();

    /* A malformed sACN datagram from the network is dropped or clamped,
       never read past (the Art-Net fuzz findings, matrix 2, checked here
       too); a valid one parses as before. */
    void dmxPacketsAreBoundedByTheDatagramAndAUniverse();
    /** A preview stream, and a stream's last packets, move nothing. */
    void previewAndEndedStreamsAreNotLevels();
    /** The multicast socket hears every network; the line has one. */
    void onlyTheLinesNetworkIsHeard();

    /* What goes on the wire (coverage campaign): the packet's layers, and
       where each universe sends by default and as configured. */
    void dmxPacketLayout();
    void universeDefaultsFollowTheSpec();
    void aUniverseSendsWhereItIsTold();
    /** A universe's saved parameters reach its controller, and are kept
     *  per universe and line until it is closed */
    void pluginAppliesAndKeepsTheParameters();
    /** The line whose network holds an address (the narrowest when they
     *  overlap, never a tunnel) and its address/prefix: Patch aims an sACN
     *  plot node by them, as an Art-Net one; the load path is unchanged */
    void lineForUnicastFindsTheNodesNetwork();

    /** What an sACN source sends reaches the input: the right universe,
     *  the channels that changed, a short packet's channels only. */
    void aUnicastSourceDrivesTheInput();
    void aStormLeavesTheConsoleAlive();
    /** An input moved to another multicast group listens there; one on a
     *  unicast port is left alone by it. */
    void anInputFollowsItsMulticastAddress();
    void aLineFollowsItsInterface();
    void aNewNetworkMovesNoLineUnderTheSenders();
    /** Patching while the other universes send. */
    void patchingWhileSendingIsSafe();

    /** A network that appears mid-show never renumbers the patched lines. */
    void aNewNetworkLeavesTheLinesInPlace();
};

#endif
