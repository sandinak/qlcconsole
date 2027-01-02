/*
  Q Light Controller Plus - qlcconsole
  loopbacksend.h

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

/* UDP promises nothing, not even to this computer itself: a busy build
 * machine can drop a datagram the system took. A test about what a datagram
 * does sends it again when it was lost, as the other end of a show would. */

#ifndef LOOPBACKSEND_H
#define LOOPBACKSEND_H

#include <QByteArray>
#include <QDebug>
#include <QElapsedTimer>
#include <QList>
#include <QTest>
#include <QUdpSocket>
#include <functional>

namespace LoopbackSend
{
    /** Calls @a send (with 0, then 1, 2 ... for each time again) until
     *  @a heard, for at most @a forMs. It goes again only after half a
     *  second with nothing heard, and says so in the log. Something that
     *  never listens is never heard: that still fails.
     *  @return true once heard; @a rounds gets how many times it went again */
    inline bool until(const std::function<void(int)> &send, const std::function<bool()> &heard,
                      int forMs = 5000, int *rounds = nullptr)
    {
        QElapsedTimer t;
        t.start();
        for (int round = 0; ; round++)
        {
            if (rounds != nullptr)
                *rounds = round;
            if (round > 0)
                qInfo() << "loopback: nothing came, sent again, round" << round;
            send(round);
            // Looks at least once more after any wait, however late
            if (QTest::qWaitFor(heard, 500))
                return true;
            if (t.elapsed() >= forMs)
                return false;
        }
    }

    /** The @a n datagrams that @a send makes arrive at @a rx, in order: all
     *  from one round. Fewer when they never came. */
    inline QList<QByteArray> datagrams(QUdpSocket &rx, int n, const std::function<void(int)> &send,
                                       int *rounds = nullptr)
    {
        QList<QByteArray> got;
        until([&](int round) { got.clear(); send(round); },
              [&]() {
                  while (got.size() < n && rx.hasPendingDatagrams())
                  {
                      QByteArray d(int(rx.pendingDatagramSize()), '\0');
                      rx.readDatagram(d.data(), d.size());
                      got << d;
                  }
                  return got.size() >= n;
              }, 5000, rounds);
        return got;
    }

    /** The one datagram that @a send makes arrive at @a rx; empty if none */
    inline QByteArray datagram(QUdpSocket &rx, const std::function<void(int)> &send, int *rounds = nullptr)
    {
        const QList<QByteArray> got = datagrams(rx, 1, send, rounds);
        return got.isEmpty() ? QByteArray() : got.first();
    }
}

#endif // LOOPBACKSEND_H
