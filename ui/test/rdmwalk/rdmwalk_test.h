/*
  Q Light Controller Plus - Test Unit
  rdmwalk_test.h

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

#ifndef RDMWALK_TEST_H
#define RDMWALK_TEST_H

#include <QObject>

class App;

/* The bench's RDM steps walked in the whole app: Connections, Universe 1
   right-clicked, Find RDM Devices…, the RDM Devices window's Find Devices,
   Identify, Send to Device, This Is the Fixture at This Address, and a line
   with nothing on it. The interface is the I/O plugin stub dressed as a
   wired line that can do RDM, answering as rdmsession_test's simulated
   USB Pro line does; a picture after each step and a notes file
   ($QLC_SHOT_DIR). The real USB Pro and real fixtures are the bench's. */
class RdmWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void findAndSetUpOnAWiredLine();
    void realProFindAndIdentify();
    void realArtNetNodeFindAndIdentify();

private:
    App *m_app = nullptr;
};

#endif
