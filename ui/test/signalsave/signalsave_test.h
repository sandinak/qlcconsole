/*
  Q Light Controller Plus
  signalsave_test.h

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

#ifndef SIGNALSAVE_TEST_H
#define SIGNALSAVE_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

/** Saving and quitting from another computer (kill -USR1, -USR2...): real
 *  signals, sent to this process. */
class SignalSave_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    /** nohup's ignored SIGHUP stays ignored, and the handlers go back */
    void theWatcherLeavesWhatWasIgnored();
    /** SIGUSR1: the show's file has the change, the app runs on */
    void usr1SavesAndRunsOn();
    void nothingChangedWritesNothing();
    /** SIGUSR2, SIGTERM, SIGHUP, SIGINT: saved, then the app ends */
    void theOthersSaveAndQuit_data();
    void theOthersSaveAndQuit();
    /** Operate and Rehearsal: a recovery copy, the show's file untouched,
     *  still running, still in its mode */
    void aRunningShowIsNeverQuit_data();
    void aRunningShowIsNeverQuit();
    /** A save that fails keeps the app open, and says so */
    void aFailedSaveStaysOpen();
    /** Another computer's version came in since: kept, and said as that */
    void aShowChangedElsewhereIsNotSavedOver();
    /** No file name: the recovery copy the next start offers, then it quits */
    void aShowNeverSavedLeavesARecoveryCopy();
    /** Opened damaged: the original is not saved over */
    void aDamagedShowIsNotSavedOver();
    /** An autosave not offered yet is not written over either */
    void anAutosaveNotOfferedYetIsKept();
    /** A question on the screen: cancelled, never answered Yes; then saved */
    void anOpenQuestionIsCancelledNotAnswered();
    void usr1LeavesAnOpenDialogAlone();
    /** While a show is being read nothing is written */
    void aShowBeingOpenedIsWaitedFor();

private:
    void send(int signo);
    bool changeShow();
    QString result() const;

    App *m_app = nullptr;
    int m_exits = 0;
    QString m_show;
    QTemporaryDir *m_dir = nullptr;
    QTemporaryDir m_home;
    QByteArray m_realHome;
};

#endif
