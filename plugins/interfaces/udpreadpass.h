/*
  Q Light Controller Plus
  udpreadpass.h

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

#ifndef UDPREADPASS_H
#define UDPREADPASS_H

#include <QElapsedTimer>

/**
 * How long one pass over a socket's waiting datagrams may take.
 *
 * "Read until none is left" never ends when they arrive faster than they are
 * read: a network cable looped back into its own switch, a node gone mad.
 * The thread that reads them is the one that takes GO, Stop and the
 * keyboard, so the console was dead until the storm was over. A pass that
 * ran out of time just returns: Qt says readyRead() again at the next turn
 * of the event loop, after everything else that waits has had its own, and
 * what the system had no room to keep is lost, as in any storm.
 *
 *     UdpReadPass pass;
 *     while (pass.goesOn() && socket->hasPendingDatagrams())
 *         ... read one ...
 *
 * goesOn() comes first and is always true the first time: Qt only says
 * readyRead() again once a datagram was read.
 */
class UdpReadPass
{
public:
    /** Longer than any honest burst takes to read, shorter than anyone feels. */
    static const int kMaxMs = 5;

    UdpReadPass() { m_clock.start(); }

    bool goesOn()
    {
        if (m_read++ == 0)
            return true;
        return m_clock.elapsed() < kMaxMs;
    }

private:
    QElapsedTimer m_clock;
    int m_read = 0;
};

#endif // UDPREADPASS_H
