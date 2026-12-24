/*
  Q Light Controller Plus - Test Unit
  rdmsession_test.h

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

#ifndef RDMSESSION_TEST_H
#define RDMSESSION_TEST_H

#include <QObject>

/* RdmSession (docs/design/RDM_DISCOVERY.md §4) against a simulated line:
   an Art-Net node that searches its own line, or a wired line answering
   the E1.20 binary search. */
class RdmSession_Test final : public QObject
{
    Q_OBJECT

private slots:
    void artNetFindsAndReadsEveryDevice();
    void wiredBinarySearchFindsEveryDevice();
    void silentDeviceReadsNoReplyAndTheRestCarryOn();
    void setAddressReadsBackAndSaysWhyNot();
    void personalityChangesTheFootprint();
    void ackTimerAsksAgainLater();
    void identifyOnAndAllOff();
    void labelIsSentAndCutTo32();
    void overlapsAndAddressPlan();
    void aDeviceThatLeftReadsGone();
    void aPortThatWillNotSendSaysSo();
    void otherPortsRepliesAreIgnored();
    void aNodeThatNeverAnswersEndsTheSearch();
    void aLineThatCannotDoRdmSaysWhyAndSendsNothing();
    void aLineWithNothingAgainstItSearches();

    /* The RDM Devices window (Connections ▸ Find RDM Devices…) */
    void windowFillsTheTableAndSaysWhatIsInTheShow();
    void windowRemembersAUnitAndSendsTheShowsAddress();
    void windowIsReadOnlyInOperate();
    void closingTheWindowTurnsIdentifyOff();
    void windowSaysTheProsFirmwareIsDmxOnly();
};

#endif
