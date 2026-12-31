/*
  Q Light Controller Plus - qlcconsole
  udpstorm.h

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

/* A network storm on this computer's own loopback: one good datagram, as
 * fast as threads can send it, as a cable looped back into its own switch
 * does. Nothing leaves the computer. */

#ifndef UDPSTORM_H
#define UDPSTORM_H

#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QLoggingCategory>
#include <QTimer>
#include <QUdpSocket>
#include <atomic>
#include <thread>
#include <vector>

namespace UdpStorm
{
    /** Storm on @a port for @a forMs, and say how many of a 10 ms timer's
     *  ticks this thread had meanwhile: what GO, a key and the screen would
     *  have had. One that reads until nothing is left has none at all. */
    inline int turnsDuring(quint16 port, const QByteArray &datagram, int forMs = 1000)
    {
        // A debug line per datagram would be most of the work
        QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));
        std::atomic<bool> on { true };
        std::vector<std::thread> senders;
        for (int i = 0; i < 2; i++)
            senders.emplace_back([&]() {
                QUdpSocket tx;
                QElapsedTimer t;
                t.start();
                while (t.elapsed() < forMs)
                    for (int k = 0; k < 50; k++)
                        tx.writeDatagram(datagram, QHostAddress::LocalHost, port);
                on = false;
            });
        int turns = 0;
        QEventLoop loop;
        QTimer tick;
        QObject::connect(&tick, &QTimer::timeout, &loop, [&]() {
            if (on)
                turns++;
            else
                loop.quit();
        });
        tick.start(10);
        loop.exec();
        for (std::thread &s : senders)
            s.join();
        QLoggingCategory::setFilterRules(QString());
        return turns;
    }

    /** Fewest turns that still make a console: one every 0.1 s, a tenth of
     *  what a free thread has, so a busy build machine passes. */
    static const int kAlive = 10;
}

#endif // UDPSTORM_H
