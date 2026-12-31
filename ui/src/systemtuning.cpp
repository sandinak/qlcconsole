/*
  Q Light Controller Plus - qlcconsole
  systemtuning.cpp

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

#include <QGuiApplication>
#include <QCoreApplication>
#include <QSysInfo>
#include <QSettings>
#include <QThread>
#include <QThreadPool>
#include <QPromise>
#include <QFile>
#include <QHostAddress>
#include <QDir>
#include <memory>
#include <atomic>

#include "systemtuning.h"
#include "systemprobe.h"
#include "showstatus.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "outputpatch.h"
#include "qlcioplugin.h"
#include "universe.h"
#include "mastertimer.h"
#include "doc.h"
#include "structurestudioview.h"

#define KEY_FULL_SPEED   QStringLiteral("tuning/fullSpeedInOperate")
/* A new key since the default became on: pressing OK in Settings used to save
   the old default, which says nothing about what anyone wanted */
#define KEY_DISPLAY      QStringLiteral("tuning/displayAwakeInOperate")
#define KEY_WARN         QStringLiteral("tuning/warnInOperate")
/* standard | responsive | realtime; absent: this platform's default */
#define KEY_UNIVERSE_THREADS QStringLiteral("tuning/universeThreads")

namespace
{
SystemTuning *s_instance = nullptr;

#if defined(Q_OS_LINUX)
QString readLine(const QString &path)
{
    QFile f(path);
    if (f.open(QIODevice::ReadOnly) == false)
        return QString();
    /* device-tree strings end in a NUL */
    return QString::fromUtf8(f.readAll()).remove(QChar(0)).trimmed();
}
#endif
}

/****************************************************************************
 * Probe
 ****************************************************************************/

SystemTuning::Probe SystemTuning::probe(const Doc *doc)
{
    Probe p = probeDoc(doc);
    probeHost(&p, true);
    return p;
}

SystemTuning::Probe SystemTuning::probeDoc(const Doc *doc)
{
    Probe p;
#if defined(Q_OS_LINUX)
    p.os = OsLinux;
#elif defined(Q_OS_MACOS)
    p.os = OsMac;
#elif defined(Q_OS_WIN)
    p.os = OsWindows;
#endif
    if (doc != nullptr && doc->masterTimer() != nullptr)
    {
        p.scheduling = doc->masterTimer()->timerScheduling();
        p.schedulingText = doc->masterTimer()->timerSchedulingText();
        p.frames = doc->masterTimer()->frameTiming();
    }
    p.binary = QCoreApplication::applicationFilePath();
    p.fullSpeedSupported = SystemProbe::canHoldFullSpeed();
    p.fullSpeedInOperate = fullSpeedInOperate();
    p.keepDisplayAwake = keepDisplayAwakeInOperate();

    p.universeScheduling = Universe::threadScheduling();
    p.universePriority = Universe::threadPriority();
    p.universePriorityOverridden = Universe::threadPriorityOverridden();
    p.universeThreads = Universe::runningThreads();
    p.universeRealtimeLimit = Universe::realtimeThreadLimit();
    if (doc != nullptr && doc->inputOutputMap() != nullptr)
    {
        InputOutputMap *ioMap = doc->inputOutputMap();
        QVector<quint64> sends(Universe::kSendLatencyBuckets, 0);
        quint64 total = 0;
        const QList<Universe *> universes = ioMap->universes();
        for (Universe *u : universes)
        {
            const QVector<quint32> h = u->sendLatencyHistogram();
            for (int i = 0; i < h.size() && i < sends.size(); i++)
            {
                sends[i] += h.at(i);
                total += h.at(i);
            }
            if (u->outputPatchesCount() > 0)
                p.patchedUniverses++;
            for (int i = 0; i < u->outputPatchesCount(); i++)
            {
                OutputPatch *op = ioMap->outputPatch(u->id(), i);
                if (op == nullptr || op->plugin() == nullptr)
                    continue;
                const QString plugin = op->pluginName();
                if (plugin != QLatin1String("ArtNet") && plugin != QLatin1String("E1.31"))
                    continue;
                p.networkOutputs++;
                /* Kept for a network that isn't here, or held: it opens
                   nothing, so it neither sends nor fails. One whose own
                   address just went (the cable out) isn't refused either. */
                const QHostAddress from(op->outputName());
                if (op->isPending() || (!from.isNull() && !from.isLoopback()
                                        && NetworkRoute::networkForLine(op->outputName()).isEmpty()))
                {
                    p.waitingOutputs++;
                    continue;
                }
                p.dmxAddresses << op->outputName();
                const QStringList problems = op->plugin()->outputProblems(op->output(), u->id());
                if (problems.isEmpty() == false)
                {
                    p.failingOutputs++;
                    p.outputProblems << problems;
                }
            }
        }
        if (total > 0)
        {
            quint64 seen = 0;
            for (int i = 0; i < sends.size(); i++)
            {
                seen += sends.at(i);
                if (seen * 100 >= total * 99)
                {
                    p.sendP99Ms = double(i + 1) * Universe::kSendLatencyBucketUs / 1000.0;
                    break;
                }
            }
        }
    }
    {
        QSettings s;
        p.rigOperateFps = s.value(QStringLiteral("monitor/rig/operatefps"), 15).toInt();
        p.rigSupersample = s.value(QStringLiteral("monitor/rig/supersample"), 2).toInt();
        p.rigGpu = s.value(QStringLiteral("monitor/rig/gpu"), true).toBool();
    }

#if defined(Q_OS_LINUX)
    p.rtprioLimit = SystemProbe::rtprioLimit();
    const QDir cpus(QStringLiteral("/sys/devices/system/cpu"));
    for (const QString &cpu : cpus.entryList(QStringList(QStringLiteral("cpu[0-9]*")), QDir::Dirs))
    {
        const QString g = readLine(cpus.filePath(cpu + QStringLiteral("/cpufreq/scaling_governor")));
        if (g.isEmpty() == false && p.governors.contains(g) == false)
            p.governors << g;
    }
    p.preemptRt = readLine(QStringLiteral("/sys/kernel/realtime")) == QLatin1String("1");
    p.model = readLine(QStringLiteral("/proc/device-tree/model"));
    const QDir net(QStringLiteral("/sys/class/net"));
    for (const QString &dev : net.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (QFile::exists(net.filePath(dev + QStringLiteral("/wireless")))
            && readLine(net.filePath(dev + QStringLiteral("/operstate"))) == QLatin1String("up"))
            p.wirelessUp << dev;
    }
#elif defined(Q_OS_MACOS)
    p.lowPowerMode = SystemProbe::lowPowerMode();
#elif defined(Q_OS_WIN)
    p.powerPlan = SystemProbe::powerPlan();
#endif
    return p;
}

/****************************************************************************
 * Check
 ****************************************************************************/

QString SystemTuning::statusText(Status status)
{
    switch (status)
    {
        case Good:         return tr("OK");
        case CanImprove:   return tr("Can improve");
        case NotAvailable: return tr("Not available");
        case Advice:       return tr("Worth knowing");
    }
    return QString();
}

QList<SystemTuning::Item> SystemTuning::check(const Probe &p)
{
    QList<Item> items;

    /* The DMX timer thread: every system has one */
    {
        Item it;
        it.key = QStringLiteral("timer");
        it.title = tr("Real-time DMX timer");
        it.what = tr("The timer that sends every DMX frame runs ahead of everything else, "
                     "so frames leave on time even when the computer is busy.");
        it.state = p.schedulingText;
        switch (p.scheduling)
        {
            case MasterTimer::SchedulingRealtime:
                it.status = Good;
            break;
            case MasterTimer::SchedulingUnknown:
                it.status = Advice;
                it.state = tr("not running yet");
            break;
            case MasterTimer::SchedulingNormal:
                it.status = NotAvailable;
            break;
            case MasterTimer::SchedulingOff:
                it.status = CanImprove;
                it.important = true;
                it.state = tr("turned off on this computer");
                it.howTo = tr("Settings ▸ Performance ▸ Engine ▸ Output thread priority: Real-time "
                              "(Advanced level), then start the app again.");
            break;
            case MasterTimer::SchedulingRefused:
                it.status = CanImprove;
                it.important = true;
                if (p.os == OsLinux)
                {
                    it.what += QLatin1Char(' ')
                            + tr("Linux allows it only to a user with a real-time limit; "
                                 "on a Raspberry Pi 5 it gave 3 to 15 times fewer late frames.");
                    it.command = QStringLiteral(
                        "echo '@audio - rtprio 95' | sudo tee /etc/security/limits.d/95-qlcconsole.conf\n"
                        "sudo usermod -aG audio \"$USER\"");
                    it.howTo = tr("Run these once, then log out and back in. Or give the program "
                                  "itself the right (repeat after each update):\n"
                                  "sudo setcap cap_sys_nice=eip '%1'").arg(p.binary);
                }
                else if (p.os == OsWindows)
                {
                    it.howTo = tr("The Multimedia Class Scheduler service gives the timer its "
                                  "priority. Check it is running: Services (services.msc) ▸ "
                                  "Multimedia Class Scheduler ▸ Startup type Automatic.");
                }
                else
                {
                    it.howTo = tr("macOS refused the timer's real-time policy. Quit and open "
                                  "the app again; if it stays refused, report it (Help ▸ "
                                  "Report a Bug) with this line.");
                }
            break;
        }
        if (p.os == OsLinux && p.rtprioLimit != -1)
        {
            const QString limit = p.rtprioLimit == -2 ? tr("unlimited")
                                                      : QString::number(p.rtprioLimit);
            it.state += (it.state.isEmpty() ? QString() : QStringLiteral("; "))
                     + tr("real-time limit %1").arg(limit);
        }
        items << it;
    }

    /* Full speed during Operate: the one thing done in the app */
    if (p.os == OsMac || p.os == OsWindows)
    {
        Item it;
        it.key = QStringLiteral("fullspeed");
        it.title = p.os == OsMac ? tr("No App Nap during Operate")
                                 : tr("No power throttling during Operate");
        it.what = p.os == OsMac
                ? tr("Behind other windows or with the screen asleep, macOS slows an app's timers "
                     "and input to save power. While the show is in Operate the app asks it not "
                     "to, and the Mac doesn't idle to sleep.")
                : tr("Windows 11 slows an app it thinks is in the background (EcoQoS). While the "
                     "show is in Operate the app opts out, and the PC doesn't idle to sleep.");
        if (p.fullSpeedSupported == false)
        {
            it.status = NotAvailable;
        }
        else if (p.fullSpeedInOperate)
        {
            it.status = Good;
            it.state = tr("on (setting above)");
        }
        else
        {
            it.status = CanImprove;
            it.state = tr("off (setting above)");
            it.howTo = tr("Tick \"Run at full speed\" above.");
        }
        items << it;
    }

    if (p.os == OsLinux)
    {
        /* CPU governor */
        {
            Item it;
            it.key = QStringLiteral("governor");
            it.title = tr("CPU speed (governor)");
            it.what = tr("\"performance\" keeps the processor at full clock. Others slow it down "
                         "when idle and need a moment to speed up again when a busy frame comes.");
            it.state = p.governors.join(QStringLiteral(", "));
            if (p.governors.isEmpty())
            {
                it.status = NotAvailable;
                it.state = tr("set by the host (virtual machine or container)");
            }
            else if (p.governors == QStringList(QStringLiteral("performance")))
            {
                it.status = Good;
            }
            else
            {
                it.status = CanImprove;
                it.command = QStringLiteral(
                    "echo performance | sudo tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor");
                it.howTo = tr("This lasts until the next restart. To keep it, install cpufrequtils "
                              "and set GOVERNOR=\"performance\" in /etc/default/cpufrequtils. "
                              "It uses more power and runs warmer.");
            }
            items << it;
        }

        /* The kernel */
        {
            Item it;
            it.key = QStringLiteral("kernel");
            it.title = tr("Real-time kernel (PREEMPT_RT)");
            it.what = tr("A real-time kernel bounds how long anything can hold the timer up. "
                         "Not needed for 50 Hz DMX with the real-time timer above; consider it "
                         "only when late frames remain.");
            it.status = p.preemptRt ? Good : Advice;
            it.state = p.preemptRt ? tr("real-time kernel") : tr("standard kernel");
            items << it;
        }

        /* The Raspberry Pi */
        if (p.model.contains(QLatin1String("Raspberry Pi")))
        {
            Item it;
            it.key = QStringLiteral("pi");
            it.title = tr("Raspberry Pi power and heat");
            it.what = tr("A Pi with a weak power supply or no cooling slows itself down without "
                         "warning. Overclocking is not needed.");
            it.state = p.model;
            const QString fix = tr("Use the official power supply and a fan or heatsink case.");
            if (p.piThrottled < 0)
            {
                it.status = Advice;
                it.command = QStringLiteral("vcgencmd get_throttled");
                it.howTo = tr("It should print throttled=0x0. Anything else: use the official power "
                              "supply and a fan or heatsink case.");
            }
            else if (p.piThrottled == 0)
            {
                it.status = Good;
                it.state = tr("never slowed since it started");
            }
            else if (p.piThrottled & 0xF)
            {
                it.status = CanImprove;
                it.important = true;
                it.state = (p.piThrottled & 0x1) ? tr("slowing down now: power supply too weak")
                                                 : tr("slowing down now: too hot");
                it.howTo = fix;
            }
            else
            {
                it.status = CanImprove;
                it.state = (p.piThrottled & 0x10000) ? tr("power supply dipped since it started")
                                                     : tr("slowed down since it started");
                it.howTo = fix;
            }
            items << it;
        }
    }
    else if (p.os == OsMac)
    {
        Item it;
        it.key = QStringLiteral("lowpower");
        it.title = tr("Low Power Mode");
        it.what = tr("Low Power Mode lowers the processor's speed for battery life.");
        if (p.lowPowerMode == 1)
        {
            it.status = CanImprove;
            it.important = true;
            it.state = tr("on");
            it.howTo = tr("System Settings ▸ Battery ▸ Low Power Mode: Never "
                          "(or Only on Battery, and keep the Mac plugged in).");
        }
        else if (p.lowPowerMode == 0)
        {
            it.status = Good;
            it.state = tr("off");
        }
        else
        {
            it.status = NotAvailable;
        }
        items << it;
    }
    else if (p.os == OsWindows)
    {
        Item it;
        it.key = QStringLiteral("powerplan");
        it.title = tr("Power plan");
        it.what = tr("A power-saving plan lowers the processor's speed and parks cores; "
                     "High performance keeps them ready.");
        it.command = QStringLiteral("powercfg /setactive SCHEME_MIN");
        it.howTo = tr("Or: Control Panel ▸ Power Options ▸ High performance. On a laptop "
                      "also set Settings ▸ System ▸ Power & battery ▸ Power mode: Best performance, "
                      "and keep it plugged in.");
        if (p.powerPlan == QLatin1String("high"))
        {
            it.status = Good;
            it.state = tr("High performance");
            it.command.clear();
            it.howTo.clear();
        }
        else if (p.powerPlan == QLatin1String("saver"))
        {
            it.status = CanImprove;
            it.important = true;
            it.state = tr("Power saver");
        }
        else if (p.powerPlan == QLatin1String("balanced"))
        {
            it.status = CanImprove;
            it.state = tr("Balanced");
        }
        else if (p.powerPlan == QLatin1String("other"))
        {
            it.status = Advice;
            it.state = tr("a custom plan (Ultimate Performance is one)");
        }
        else
        {
            it.status = NotAvailable;
            it.command.clear();
            it.howTo.clear();
        }
        items << it;
    }

    appendHostItems(p, &items);
    return items;
}

QList<SystemTuning::Item> SystemTuning::importantProblems(const QList<Item> &items)
{
    QList<Item> out;
    for (const Item &it : items)
        if (it.important && it.status == CanImprove)
            out << it;
    return out;
}

/****************************************************************************
 * Settings
 ****************************************************************************/

bool SystemTuning::fullSpeedInOperate()
{
    return QSettings().value(KEY_FULL_SPEED, true).toBool();
}

void SystemTuning::setFullSpeedInOperate(bool on)
{
    QSettings().setValue(KEY_FULL_SPEED, on);
}

bool SystemTuning::keepDisplayAwakeInOperate()
{
    return QSettings().value(KEY_DISPLAY, true).toBool();
}

void SystemTuning::setKeepDisplayAwakeInOperate(bool on)
{
    QSettings().setValue(KEY_DISPLAY, on);
}

bool SystemTuning::warnInOperate()
{
    return QSettings().value(KEY_WARN, true).toBool();
}

void SystemTuning::setWarnInOperate(bool on)
{
    QSettings().setValue(KEY_WARN, on);
}

Universe::ThreadPriority SystemTuning::universeThreads()
{
    const QString v = QSettings().value(KEY_UNIVERSE_THREADS).toString();
    Universe::ThreadPriority p = Universe::defaultThreadPriority();
    if (v == QLatin1String("standard"))
        p = Universe::PriorityStandard;
    else if (v == QLatin1String("responsive"))
        p = Universe::PriorityResponsive;
    else if (v == QLatin1String("realtime"))
        p = Universe::PriorityRealtime;
    return Universe::threadPrioritySupported(p) ? p : Universe::PriorityStandard;
}

void SystemTuning::setUniverseThreads(Universe::ThreadPriority priority)
{
    QSettings s;
    if (priority == Universe::defaultThreadPriority())
        s.remove(KEY_UNIVERSE_THREADS);     // follows the default, should it move
    else
        s.setValue(KEY_UNIVERSE_THREADS, priority == Universe::PriorityRealtime ? QStringLiteral("realtime")
                                         : priority == Universe::PriorityResponsive ? QStringLiteral("responsive")
                                         : QStringLiteral("standard"));
    Universe::setThreadPriority(priority);
}

QString SystemTuning::universeThreadsText(Universe::ThreadPriority priority)
{
    switch (priority)
    {
        case Universe::PriorityResponsive: return tr("Responsive");
        case Universe::PriorityRealtime: return tr("Real-time");
        default: return tr("Standard");
    }
}

/****************************************************************************
 * Runtime
 ****************************************************************************/

SystemTuning::SystemTuning(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    m_probe = [this]() { return probeDoc(m_doc); };
    m_hold = [](bool on, bool keepDisplayAwake) {
        SystemProbe::setFullSpeed(on, keepDisplayAwake,
                                  QStringLiteral("qlcconsole: show in Operate, sending DMX"));
    };
    /* Offscreen there is no operator, and a test must not depend on what
       else its host happens to be doing */
    if (QGuiApplication::platformName() != QLatin1String("offscreen"))
    {
        m_gather = [](Probe *p, bool deep) { probeHost(p, deep); };
        m_gatherHoldsNothing = true;
    }
    connect(&m_watcher, &QFutureWatcher<Probe>::finished, this, [this]() {
        if (m_watcher.isCanceled() == false && m_watcher.future().resultCount() > 0)
            publish(m_watcher.result());
        if (m_gatherAgain)
        {
            m_gatherAgain = false;
            updateStatus();
        }
    });
    connect(&m_recheck, &QTimer::timeout, this, &SystemTuning::updateStatus);
    /* The rig view's load: a look every 2 s in any mode, two atomic reads
       and the views' own flags, nothing on the host */
    m_rigProbe = [](double *frameMs) { return StructureStudioView::anyLiveOnScreen(frameMs); };
    m_rigFrames = [this]() {
        return m_doc->masterTimer() != nullptr ? m_doc->masterTimer()->frameTiming()
                                               : MasterTimer::FrameTiming();
    };
    connect(&m_rigWatch, &QTimer::timeout, this, &SystemTuning::checkRigLoad);
    m_rigWatch.start(2000);
    connect(m_doc, &Doc::modeChanged, this, &SystemTuning::slotModeChanged);
    if (s_instance == nullptr)
        s_instance = this;
    /* Before any universe thread starts (App makes this before a show opens) */
    Universe::setThreadPriority(universeThreads());
    apply();
}

SystemTuning::~SystemTuning()
{
    /* A look not yet started never calls m_gather's copy now. One already
       running: probeHost() (a deep look runs tools for seconds) holds
       nothing of ours -- its answer goes to a promise nobody reads -- so
       it is not waited for and the window never freezes; a gather that
       captured what its caller holds (a test's) is, so nothing it holds
       is used after it goes. At quit Qt waits for the global pool. */
    m_recheck.stop();
    m_gatherAgain = false;
    m_gone->storeRelease(1);
    m_watcher.disconnect(this);
    if (m_gatherHoldsNothing == false)
        m_watcher.waitForFinished();

    if (m_held && m_hold)
        m_hold(false, false);
    if (s_instance == this)
    {
        s_instance = nullptr;
        SystemProbe::setToolsAllowed(true);
    }
}

SystemTuning *SystemTuning::instance()
{
    return s_instance;
}

QString SystemTuning::statusKey()
{
    return QStringLiteral("system.tuning");
}

void SystemTuning::setProbe(const std::function<Probe()> &probeFn)
{
    m_probe = probeFn;
    m_gather = nullptr;
    m_gatherHoldsNothing = false;
}

void SystemTuning::setHostGather(const std::function<void(Probe *, bool)> &gatherFn,
                                 bool holdsNothing)
{
    m_gather = gatherFn;
    m_gatherHoldsNothing = holdsNothing;
}

void SystemTuning::recheckNow()
{
    updateStatus();
}

void SystemTuning::setHold(const std::function<void(bool, bool)> &holdFn)
{
    m_hold = holdFn;
}

void SystemTuning::slotModeChanged(Doc::Mode mode)
{
    Q_UNUSED(mode)
    apply();
}

void SystemTuning::apply()
{
    const bool operate = m_doc->mode() == Doc::Operate;
    /* The show wins: nothing starts a process while it runs */
    SystemProbe::setToolsAllowed(operate == false);
    const bool want = operate && fullSpeedInOperate();
    if (want || m_held)
    {
        /* Again when held, too: the display setting may have changed */
        m_held = want;
        if (m_hold)
            m_hold(want, want && keepDisplayAwakeInOperate());
    }
    updateStatus();
}

namespace
{
std::atomic<qint64> s_lastFullCheck{0};
}

void SystemTuning::noteFullCheck()
{
    s_lastFullCheck.store(QDateTime::currentMSecsSinceEpoch());     // wall clock: shown as a time
}

QDateTime SystemTuning::lastFullCheck()
{
    const qint64 ms = s_lastFullCheck.load();
    return ms > 0 ? QDateTime::fromMSecsSinceEpoch(ms) : QDateTime();
}

void SystemTuning::rememberLook(Probe *p)
{
    if (p->deepLooked)
    {
        m_deep = *p;
    }
    else if (m_deep.deepLooked)
    {
        /* Unknown is not the same as fixed: a light look mustn't clear the
           warning a deep one raised */
        p->screenLock = m_deep.screenLock;
        p->idleMinutes = m_deep.idleMinutes;
        p->backupRunning = m_deep.backupRunning;
        p->processes = m_deep.processes;
        p->processesKnown = m_deep.processesKnown;
        p->piThrottled = m_deep.piThrottled;
    }
}

void SystemTuning::updateStatus()
{
    ShowStatus *status = ShowStatus::instance();
    if (warnInOperate() == false || !m_probe)
    {
        m_recheck.stop();
        m_gatherAgain = false;
        status->clearStatus(statusKey());
        return;
    }

    /* In Operate a light look every 15 s, for the footer. Outside it the
       full look once a minute, so Operate starts from fresh answers. */
    const bool operate = m_doc->mode() == Doc::Operate;
    if (operate == false)
        status->clearStatus(statusKey());
    if (m_recheck.isActive() == false || m_operateLooks != operate)
    {
        m_operateLooks = operate;
        m_baseline = m_doc->masterTimer() != nullptr ? m_doc->masterTimer()->frameTiming()
                                                     : MasterTimer::FrameTiming();
        m_recheck.start(operate ? 15000 : 60000);
    }

    Probe p = m_probe();
    if (operate)
    {
        /* Late frames since the last look, not since the app started */
        const MasterTimer::FrameTiming now = p.frames;
        if (now.frames >= m_baseline.frames)
        {
            p.frames.frames -= m_baseline.frames;
            p.frames.late -= m_baseline.late;
            p.frames.dropped -= m_baseline.dropped;
        }
        m_baseline = now;
    }

    if (!m_gather)
    {
        publish(p);
        return;
    }
    if (m_watcher.isRunning())
    {
        m_gatherAgain = true;
        return;
    }
    auto promise = std::make_shared<QPromise<Probe>>();
    m_watcher.setFuture(promise->future());
    promise->start();
    const std::function<void(Probe *, bool)> gather = m_gather;
    const bool deep = operate == false;
    const std::shared_ptr<QAtomicInt> gone = m_gone;
    QThreadPool::globalInstance()->start([promise, p, deep, gather, gone]() mutable {
        if (gone->loadAcquire() != 0)
        {
            promise->finish();
            return;
        }
        /* The show comes first. A pool thread goes back to work for others
           afterwards, and may not be handed back as "inherit". */
        QThread *thread = QThread::currentThread();
        const QThread::Priority before = thread->priority();
        thread->setPriority(QThread::LowestPriority);
        gather(&p, deep);
        thread->setPriority(before == QThread::InheritPriority ? QThread::NormalPriority : before);
        promise->addResult(p);
        promise->finish();
    });
}

void SystemTuning::publish(Probe p)
{
    rememberLook(&p);

    ShowStatus *status = ShowStatus::instance();
    /* The answer can arrive after the show has left Operate */
    if (m_doc->mode() != Doc::Operate || warnInOperate() == false)
    {
        status->clearStatus(statusKey());
        return;
    }
    const QList<Item> problems = importantProblems(check(p));
    if (problems.isEmpty())
    {
        status->clearStatus(statusKey());
        return;
    }
    QStringList lines;
    for (const Item &it : problems)
        lines << QStringLiteral("%1: %2").arg(it.title, it.state);
    status->setStatus(statusKey(), ShowStatus::Warning,
                      tr("This computer isn't set up for the show"),
                      tr("DMX frames may leave late, or the screen may lock. See Settings ▸ Performance."),
                      lines);
}

/****************************************************************************
 * Rig view load
 ****************************************************************************/

QString SystemTuning::rigLoadStatusKey()
{
    return QStringLiteral("tuning.rigload");
}

bool SystemTuning::rigLoadWarns(const MasterTimer::FrameTiming &window, bool rigLive,
                                bool wasWarning)
{
    if (rigLive == false)
        return false;
    /* Under 4 s of frames at 50 Hz: too few to say either way */
    if (window.frames < 200)
        return wasWarning;
    const double percent = double(window.late) * 100.0 / double(window.frames);
    if (wasWarning)
        return percent >= 0.5 || window.dropped > 0;
    return percent >= 2.0 || window.dropped >= 3;
}

void SystemTuning::checkRigLoad()
{
    ShowStatus *status = ShowStatus::instance();
    double frameMs = 0.0;
    const bool live = m_rigProbe ? m_rigProbe(&frameMs) : false;
    if (live == false)
    {
        /* Closed, covered or not live: its warning goes with it, and the
           window starts again when it is back */
        m_rigSamples.clear();
        if (m_rigWarning)
        {
            m_rigWarning = false;
            status->clearStatus(rigLoadStatusKey());
        }
        return;
    }

    const MasterTimer::FrameTiming now = m_rigFrames ? m_rigFrames() : MasterTimer::FrameTiming();
    if (m_rigSamples.isEmpty() == false && now.frames < m_rigSamples.last().frames)
        m_rigSamples.clear();                   // the count started again
    m_rigSamples.append(now);
    while (m_rigSamples.size() > kRigLoadSamples + 1)
        m_rigSamples.removeFirst();
    if (m_rigSamples.size() < 2)
        return;

    const MasterTimer::FrameTiming &from = m_rigSamples.first();
    MasterTimer::FrameTiming window;
    window.frames = now.frames - from.frames;
    window.late = now.late >= from.late ? now.late - from.late : 0;
    window.dropped = now.dropped >= from.dropped ? now.dropped - from.dropped : 0;

    const bool warn = rigLoadWarns(window, true, m_rigWarning);
    if (warn == false)
    {
        if (m_rigWarning)
            status->clearStatus(rigLoadStatusKey());
        m_rigWarning = false;
        return;
    }
    if (window.frames == 0)
        return;                                 // holding a warning on too few frames

    m_rigWarning = true;
    const double percent = double(window.late) * 100.0 / double(window.frames);
    QStringList lines;
    lines << tr("Late DMX frames: %1 of the last %2 (%3%), %4 dropped")
                 .arg(window.late).arg(window.frames)
                 .arg(percent, 0, 'f', 1).arg(window.dropped);
    if (frameMs > 0.0)
        lines << tr("Rig view: %1 ms a picture").arg(qRound(frameMs));
    status->setStatus(rigLoadStatusKey(), ShowStatus::Warning,
                      tr("The rig view is slowing the DMX output"),
                      tr("This computer can't draw the rig live and keep the DMX on time, so the "
                         "lights can lag and stutter. Lower the rig view's frame rate and "
                         "supersample in its settings, turn off Live, or close it while the show "
                         "runs. If the frames stay late with it closed, the show is more than this "
                         "computer can compute in time: see Settings ▸ Performance."),
                      lines);
}

QString SystemTuning::engineDiagnostics(Doc *doc)
{
    QStringList lines;
    lines << QStringLiteral("qlcconsole %1 engine diagnostics, %2")
             .arg(QCoreApplication::applicationVersion(), QSysInfo::prettyProductName());
    const uint saved = MasterTimer::savedFrameRate();
    lines << QStringLiteral("Frame rate: %1 Hz (a frame every %2 ms)%3")
             .arg(MasterTimer::frequency()).arg(MasterTimer::tick())
             .arg(saved != MasterTimer::frequency()
                  ? QStringLiteral("; %1 Hz from the next start").arg(saved) : QString());
    lines << QStringLiteral("Real-time timer thread: %1")
             .arg(MasterTimer::realtimeWanted() ? QStringLiteral("wanted") : QStringLiteral("turned off"));
    if (doc != nullptr && doc->masterTimer() != nullptr)
    {
        MasterTimer *mt = doc->masterTimer();
        const QString sched = mt->timerSchedulingText();
        lines << QStringLiteral("Timer scheduling: %1").arg(sched.isEmpty() ? QStringLiteral("not started") : sched);
        lines << QStringLiteral("Frame compute: %1 ms wall, %2 ms CPU (last frame)")
                 .arg(mt->tickComputeMs(), 0, 'f', 2).arg(mt->tickCpuMs(), 0, 'f', 2);
        const MasterTimer::FrameTiming ft = mt->frameTiming();
        lines << QStringLiteral("Frames: %1, late %2, dropped %3").arg(ft.frames).arg(ft.late).arg(ft.dropped);
        lines << QStringLiteral("Running functions: %1").arg(mt->runningFunctions());
    }
    QString threads = universeThreadsText(universeThreads());
    if (Universe::threadPriorityInUse() != Universe::threadPriority())
        threads += QStringLiteral(" (Standard for this show: %1 universes, real-time up to %2)")
                   .arg(Universe::runningThreads()).arg(Universe::realtimeThreadLimit());
    lines << QStringLiteral("Universe threads: %1").arg(threads);
    InputOutputMap *iom = doc != nullptr ? doc->inputOutputMap() : nullptr;
    if (iom != nullptr)
    {
        const QList<Universe *> unis = iom->universes();
        lines << QStringLiteral("Universes: %1").arg(unis.count());
        for (Universe *u : unis)
        {
            if (u == nullptr)
                continue;
            QStringList outs;
            for (int i = 0; i < u->outputPatchesCount(); ++i)
                if (OutputPatch *op = u->outputPatch(i))
                    outs << QStringLiteral("%1: %2").arg(op->pluginName(), op->outputName());
            lines << QStringLiteral("  U%1 %2: %3").arg(u->id() + 1).arg(u->name(),
                         outs.isEmpty() ? QStringLiteral("no output") : outs.join(QStringLiteral(", ")));
        }
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}
