/*
  Q Light Controller Plus - qlcconsole fork
  smalldisk.h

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

#ifndef SMALLDISK_H
#define SMALLDISK_H

#include <QtGlobal>

#ifdef Q_OS_UNIX
#   include <csignal>
#   include <sys/resource.h>
#endif

/* A disk with room for @p bytes of a file and no more, while this lives: the
   write that goes past it comes up short, as on a full one, for root too.
   Only on Unix: isSmall() is false elsewhere, and the test skips. */
class SmallDisk
{
public:
    explicit SmallDisk(unsigned long bytes)
    {
#ifdef Q_OS_UNIX
        m_signal = std::signal(SIGXFSZ, SIG_IGN);
        if (getrlimit(RLIMIT_FSIZE, &m_was) != 0)
            return;
        rlimit now = m_was;
        now.rlim_cur = rlim_t(bytes);
        m_small = setrlimit(RLIMIT_FSIZE, &now) == 0;
#else
        Q_UNUSED(bytes)
#endif
    }
    ~SmallDisk()
    {
#ifdef Q_OS_UNIX
        if (m_small)
            setrlimit(RLIMIT_FSIZE, &m_was);
        std::signal(SIGXFSZ, m_signal);
#endif
    }
    bool isSmall() const { return m_small; }

    SmallDisk(const SmallDisk &) = delete;
    SmallDisk &operator=(const SmallDisk &) = delete;

private:
    bool m_small = false;
#ifdef Q_OS_UNIX
    rlimit m_was = {};
    void (*m_signal)(int) = SIG_DFL;
#endif
};

#endif
