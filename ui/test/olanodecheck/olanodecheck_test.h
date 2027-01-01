/*
  Q Light Controller Plus
  olanodecheck_test.h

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

#ifndef OLANODECHECK_TEST_H
#define OLANODECHECK_TEST_H

#include <QObject>

class Doc;

class OlaNodeCheck_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** olad's own port names read as what each port listens for. */
    void inputPortsReadAsWhatTheyListenFor();
    void inputPortsReadAsWhatTheyListenFor_data();
    /** A real olad's answers: taken and sent out, taken and sent nowhere,
     *  not taken (with what it does listen for), its plugin off, a merge. */
    void aTargetIsCheckedAgainstARealOladsPatch();
    /** Only outputs sent to an address name a node: broadcast and
     *  multicast are left out. */
    void onlyUnicastOutputsAreChecked();
    /** Read over HTTP, in the footer, cleared once the node is patched;
     *  something else on that port is not an OLA node and says nothing. */
    void aNodeIsReadAndWhatIsWrongIsInTheFooter();
    /** A node listing thousands of universes is asked about 512 at most,
     *  and an answer far too long for one is given up. */
    void aNodeIsAskedOnlySoMuch();
    void aSlowNodeWithManyUniversesIsRead();
    /** The connection settings say it as the address and universe are
     *  typed, and nothing is ever sent to the node but GETs. */
    void theConnectionSettingsSayItAsItIsTyped();

private:
    Doc *m_doc = nullptr;
};

#endif
