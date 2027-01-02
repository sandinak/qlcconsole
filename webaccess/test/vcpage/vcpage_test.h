/*
  Q Light Controller Plus - qlcconsole
  vcpage_test.h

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

#ifndef VCPAGE_TEST_H
#define VCPAGE_TEST_H

#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

class Doc;
class VirtualConsole;
class SimpleDesk;
class WebAccess;
class QWebSocket;

/** The Virtual Console and the Simple Desk in a browser: the page as served,
 *  what its controls send, and what the console tells it back. */
class VCPage_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Every kind of control is on the page, a second page of a frame's too,
     *  with the show's names made safe */
    void thePageHasEveryControl();
    /** A widget's background shows, whatever its folder and file are called,
     *  and no other picture on this computer does */
    void aBackgroundShowsWhateverItsName();
    void aCueListShowsItsTimes();
    /** Looking doesn't touch: a disabled frame's controls stay off */
    void lookingLeavesADisabledFrameOff();
    /** Opened again and again, each change is still sent once */
    void aReloadedPageHearsEachChangeOnce();

    void buttonsSlidersAndFrames();
    void aCueListFromThePage();
    void aCueListWithNoChaserIsNoCrash();
    void aClockAndAMatrixFromThePage();
    void askingAboutWidgetsAndFunctions();

    /** A channel past the last universe is 0, and the show's output goes on:
     *  the universes stayed locked, and every light froze */
    void aChannelThatIsNotThereNeverStopsTheOutput();
    void theDeskPageShowsItsOwnChannels();
    void aChannelResetRedrawsItsOwnPage();

private:
    /** Sends @p commands from the page: what it has heard since the last time,
     *  their answers included */
    QStringList send(const QStringList &commands);
    /** Whether the universes can be claimed: the timer's next tick would */
    bool outputGoesOn();

    QTemporaryDir m_home;
    Doc *m_doc = nullptr;
    VirtualConsole *m_vc = nullptr;
    SimpleDesk *m_sd = nullptr;
    WebAccess *m_web = nullptr;
    QWebSocket *m_page = nullptr;
    QStringList m_heard;
};

#endif
