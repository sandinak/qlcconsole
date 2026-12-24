/*
  Q Light Controller Plus
  signalwatcher.h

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

#ifndef SIGNALWATCHER_H
#define SIGNALWATCHER_H

#include <QObject>
#include <QString>

#include "qlcui_export.h"

class QSocketNotifier;

/** @addtogroup ui UI
 * @{
 */

/**
 * The Unix signals someone sends from outside (kill, pkill, a logout), handed
 * to the main thread: SIGUSR1, SIGUSR2, SIGTERM, SIGHUP and SIGINT. The
 * handler itself only writes the signal's number to a pipe; caught() comes
 * from the event loop, where a show can be saved. What each one does is App's
 * business (App::answerSignal()).
 *
 * One at a time in a process; its handlers go back to what they were when it
 * is deleted. SIGHUP or SIGINT already ignored (nohup, a background job)
 * stays ignored. On Windows it does nothing.
 */
class QLC_UI_EXPORT SignalWatcher final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(SignalWatcher)

public:
    explicit SignalWatcher(QObject *parent = nullptr);
    ~SignalWatcher() override;

    /** Whether the handlers are in place */
    bool isActive() const { return m_notifier != nullptr; }

    /** "SIGUSR1" and so on; "signal N" for one it doesn't watch */
    static QString name(int signo);
    /** SIGUSR1 only saves; every other one asks to quit as well */
    static bool asksToQuit(int signo);

signals:
    void caught(int signo);

private:
    void readPipe();

    QSocketNotifier *m_notifier = nullptr;
};

/** @} */

#endif
