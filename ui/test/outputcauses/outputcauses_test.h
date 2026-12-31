/*
  Q Light Controller Plus - qlcconsole
  outputcauses_test.h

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

#ifndef OUTPUTCAUSES_TEST_H
#define OUTPUTCAUSES_TEST_H

#include <QObject>

class IOPluginStub;
class Doc;

/** What keeps DMX off the rig is said by cause (OutputCauses): once, with
 *  what it explains under it, and never in place of a fault of its own. */
class OutputCauses_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** A laptop off the show's network, 37 universes: one problem that says
     *  so, the universes as one count that opens -- in the footer's count,
     *  Show readiness, Before the House Opens and the ready light */
    void offTheShowNetworkIsOneProblem();
    /** A show with no networks of its own set: the patches say which */
    void aShowWithoutNetworksIsToo();
    /** Every other cause there at the same time stays a problem of its own:
     *  an interface unplugged, a plugin not installed, a universe with no
     *  output, another network than the show's, a line this computer hasn't */
    void separateFaultsStay();
    /** Back on the network: the cause goes, a node that stopped is listed by
     *  itself, and the footer says what sends again and what is left */
    void backOnTheNetworkSaysWhatIsLeft();
    /** A cable pulled while it sends: nodes "not reachable" are the network,
     *  before the patches wait for it and after */
    void aCablePulledIsTheNetwork();
    /** On the network and no node answers: the network, once. One that
     *  answers, or a fault a port reports: each node for itself */
    void nothingAnsweringIsOneProblem();
    /** On one of the show's networks and not another: only that one is
     *  missing, by name */
    void oneOfTwoNetworks();
    /** A hazard off the network is still Not ready, and says why, once for
     *  all of them; not counted as one more thing to fix */
    void hazardsStayNotReady();
    /** Teaching and Send DMX off hold every universe: one line each */
    void whatHoldsOutputIsOneProblem();
    /** Network fixtures on a universe with no output are under it, their
     *  own fix with them */
    void fixturesOnADarkUniverseAreUnderIt();
    /** Show readiness: the parts are shut, open by hand and stay open as the
     *  list changes; each part's rows have their own fix */
    void theListOpensAndStaysOpen();
    /** Its advice is a sentence: whole in a narrow window, on one line in a
     *  wide one */
    void theAdviceWrapsToTheWindow();
    /** QLC_SHOT_DIR: pictures of both */
    void screenshots();

private:
    IOPluginStub *stub() const;

    Doc *m_doc = nullptr;
};

#endif
