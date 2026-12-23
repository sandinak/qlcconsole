/*
  Q Light Controller Plus - qlcconsole
  walktiming.h

  WALK-ONLY (test/xbwalk-sparekeys): never for a train. With
  QLC_TRACE_TIMING set, a scope's time is added to its name's total; the
  walk reads and clears the totals with qlcWalkTimes().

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

#ifndef WALKTIMING_H
#define WALKTIMING_H

#include <QElapsedTimer>
#include <QString>

bool qlcWalkTimingOn();
void qlcWalkTimeAdd(const char *name, qint64 ns);
/* "name n× total ms (max ms); …" since the last call, then cleared.
   Also the ms (QElapsedTimer epoch) of the last handleInput entry. */
QString qlcWalkTimes(bool clear = true);
qint64 qlcWalkLastInputAt();
void qlcWalkMarkInput();

class QlcWalkScope
{
public:
    explicit QlcWalkScope(const char *name) : m_name(name), m_on(qlcWalkTimingOn())
    {
        if (m_on)
            m_t.start();
    }
    ~QlcWalkScope()
    {
        if (m_on)
            qlcWalkTimeAdd(m_name, m_t.nsecsElapsed());
    }

private:
    const char *m_name;
    bool m_on;
    QElapsedTimer m_t;
};

#define QLC_WALK_TIME(name) QlcWalkScope qlcWalkScope_##__LINE__(name)

#endif
