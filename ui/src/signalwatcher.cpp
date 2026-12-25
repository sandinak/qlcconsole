/*
  Q Light Controller Plus
  signalwatcher.cpp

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

#include <QSocketNotifier>
#include <QDebug>
#include <QtGlobal>

#include "signalwatcher.h"

#if defined(Q_OS_UNIX)
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace
{

struct Watched
{
    int signo;
    const char *name;
    bool keepIgnored;       // left alone when it was ignored at start (nohup)
    bool installed;
    struct sigaction before;
};

Watched s_watched[] = {
    { SIGUSR1, "SIGUSR1", false, false, {} },
    { SIGUSR2, "SIGUSR2", false, false, {} },
    { SIGTERM, "SIGTERM", false, false, {} },
    { SIGHUP,  "SIGHUP",  true,  false, {} },
    { SIGINT,  "SIGINT",  true,  false, {} },
};

int s_pipe[2] = { -1, -1 };

/* On whatever thread the system picks, at any moment: write(2) only. */
void onSignal(int signo)
{
    const int kept = errno;
    const unsigned char byte = static_cast<unsigned char>(signo);
    const ssize_t n = ::write(s_pipe[1], &byte, 1);
    (void)n;        // a full pipe already holds what is asked
    errno = kept;
}

bool openPipe()
{
    if (::pipe(s_pipe) != 0)
        return false;
    for (int fd : s_pipe)
    {
        ::fcntl(fd, F_SETFD, FD_CLOEXEC);
        ::fcntl(fd, F_SETFL, O_NONBLOCK);
    }
    return true;
}

} // namespace
#endif

SignalWatcher::SignalWatcher(QObject *parent)
    : QObject(parent)
{
#if defined(Q_OS_UNIX)
    if (s_pipe[0] != -1)
    {
        qWarning() << Q_FUNC_INFO << "already watching";
        return;
    }
    if (!openPipe())
    {
        qWarning() << Q_FUNC_INFO << "no pipe:" << std::strerror(errno);
        return;
    }
    m_notifier = new QSocketNotifier(s_pipe[0], QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this]() { readPipe(); });

    for (Watched &w : s_watched)
    {
        w.installed = false;
        if (::sigaction(w.signo, nullptr, &w.before) != 0
            || (w.keepIgnored && w.before.sa_handler == SIG_IGN))
            continue;
        struct sigaction sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sa_handler = onSignal;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = SA_RESTART;
        w.installed = ::sigaction(w.signo, &sa, nullptr) == 0;
    }
#endif
}

SignalWatcher::~SignalWatcher()
{
#if defined(Q_OS_UNIX)
    if (m_notifier == nullptr)
        return;
    for (Watched &w : s_watched)
    {
        if (w.installed)
            ::sigaction(w.signo, &w.before, nullptr);
        w.installed = false;
    }
    delete m_notifier;
    m_notifier = nullptr;
    for (int &fd : s_pipe)
    {
        ::close(fd);
        fd = -1;
    }
#endif
}

void SignalWatcher::readPipe()
{
#if defined(Q_OS_UNIX)
    unsigned char bytes[64];
    const ssize_t n = ::read(s_pipe[0], bytes, sizeof(bytes));
    for (ssize_t i = 0; i < n; ++i)
        emit caught(int(bytes[i]));
#endif
}

QString SignalWatcher::name(int signo)
{
#if defined(Q_OS_UNIX)
    for (const Watched &w : s_watched)
        if (w.signo == signo)
            return QString::fromLatin1(w.name);
#endif
    return QStringLiteral("signal %1").arg(signo);
}

bool SignalWatcher::asksToQuit(int signo)
{
#if defined(Q_OS_UNIX)
    return signo != SIGUSR1;
#else
    Q_UNUSED(signo)
    return false;
#endif
}
