/*
  Q Light Controller Plus
  rdmsession.cpp

  Licensed under the Apache License Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing software
  distributed under the License is distributed on an "AS IS" BASIS
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QHostAddress>
#include <QDebug>
#include <algorithm>

#include "rdmsession.h"
#include "rdmprotocol.h"
#include "qlcioplugin.h"

/* Art-Net nodes relay to the wire and back, OLA through its own queue: two
   seconds is what a slow node needs. A wired interface answers in tens of
   milliseconds, but the plugin's own thread queues the request behind DMX
   frames. */
static const int kDefaultTimeoutMs = 2000;
static const int kRetries = 2;
static const int kMaxAckTimerMs = 5000;
/* A node searches its line after an AtcFlush and sends its table when done;
   asking again after this long picks up what it found. */
static const int kDefaultSettleMs = 3000;
/* A wired search on a healthy line takes a few dozen branches per device;
   a line that never stops colliding (a broken device) must still end. */
static const int kMaxBranches = 4000;
/* Personalities read per device: RDM allows 255, real devices a dozen. */
static const int kMaxPersonalities = 64;
static const quint64 kTopUid = 0xFFFFFFFFFFFEULL;

/****************************************************************************
 * RdmDevice
 ****************************************************************************/

QString RdmDevice::personalityName(int index) const
{
    for (const RdmPersonality &p : personalities)
        if (p.index == index && p.name.isEmpty() == false)
            return p.name;
    return QString::number(index);
}

int RdmDevice::lastSlot() const
{
    if (address <= 0 || address > 512 || footprint <= 0)
        return 0;
    return address + footprint - 1;
}

/****************************************************************************
 * RdmSession
 ****************************************************************************/

RdmSession::RdmSession(const RdmPortRef &port, QObject *parent)
    : QObject(parent)
    , m_port(port)
    , m_timeoutMs(kDefaultTimeoutMs)
    , m_settleMs(kDefaultSettleMs)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &RdmSession::slotTimer);
    m_settleTimer.setSingleShot(true);
    connect(&m_settleTimer, &QTimer::timeout, this, &RdmSession::slotSecondLook);

    if (m_port.plugin != nullptr)
    {
        /* By name: ArtNetPlugin and DMXUSB re-declare rdmValueChanged,
           shadowing QLCIOPlugin's, and a pointer-to-member connect to the
           base's never fires (TODO.md, 2026-10-26). */
        connect(m_port.plugin, SIGNAL(rdmValueChanged(quint32,quint32,QVariantMap)),
                this, SLOT(slotReply(quint32,quint32,QVariantMap)));

        const RdmPortRef p = m_port;
        m_sender = [p](uchar command, const QVariantList &params, bool flush) -> bool
        {
            if (p.plugin == nullptr)
                return false;
            if (p.byUniverse)
                return p.plugin->sendRDMCommand(p.universe, p.line, command, params);
            return p.plugin->sendRDMToPort(p.line, p.target, p.port, command, params, flush);
        };
    }
}

RdmSession::~RdmSession()
{
}

void RdmSession::setSender(const Sender &sender)
{
    m_sender = sender;
}

void RdmSession::setTimeoutMs(int ms)
{
    m_timeoutMs = qMax(1, ms);
}

bool RdmSession::busy() const
{
    return m_hasInFlight || m_queue.isEmpty() == false || m_discovering || m_settleTimer.isActive();
}

void RdmSession::setBusy()
{
    const bool b = busy();
    if (b != m_busy)
    {
        m_busy = b;
        emit busyChanged(b);
    }
}

QList<RdmDevice> RdmSession::devices() const
{
    QList<RdmDevice> out;
    for (const QString &uid : m_order)
        out << m_devices.value(uid);
    return out;
}

QStringList RdmSession::identifying() const
{
    QStringList out = m_identifying.values();
    std::sort(out.begin(), out.end());
    return out;
}

bool RdmSession::ours(quint32 universe, quint32 line, const QVariantMap &data) const
{
    if (line != m_port.line)
        return false;
    if (m_port.byUniverse)
        return universe == m_port.universe;

    /* A node's answer names the node and the Port-Address (ArtNetController):
       another node on the same Port-Address is another port. */
    if (data.contains("PORT_ADDRESS") == false
            || data.value("PORT_ADDRESS").toUInt() != m_port.port)
        return false;
    if (m_port.target.isEmpty())
        return true;
    return QHostAddress(data.value("NODE_IP").toString()) == QHostAddress(m_port.target);
}

/*********************************************************************
 * Queue
 *********************************************************************/

void RdmSession::enqueue(const Request &r, bool front)
{
    if (front)
        m_queue.prepend(r);
    else
        m_queue.append(r);
    pump();
    setBusy();
}

void RdmSession::pump()
{
    if (m_holdPump || m_hasInFlight || m_timer.isActive() || m_queue.isEmpty())
        return;

    const Request &next = m_queue.first();
    if (next.delayMs > 0)
    {
        m_timer.start(next.delayMs);
        m_queue.first().delayMs = 0;
        return;
    }
    sendNow();
}

void RdmSession::sendNow()
{
    m_inFlight = m_queue.takeFirst();
    m_inFlight.tries++;

    const bool sent = m_sender ? m_sender(m_inFlight.command, m_inFlight.params, m_inFlight.flush)
                               : false;
    if (sent == false)
    {
        /* The line will not take it (closed, held by the rig network gate,
           unplugged): saying so once beats retrying into nothing. */
        m_queue.clear();
        m_hasInFlight = false;
        m_settleTimer.stop();
        if (m_discovering)
            endDiscovery();
        emit problem(tr("Couldn't send on this port. Is the interface connected, and on a rig network?"));
        setBusy();
        return;
    }

    if (m_inFlight.expectReply == false)
    {
        m_hasInFlight = false;
        pump();
        setBusy();
        return;
    }

    m_hasInFlight = true;
    m_timer.start(m_timeoutMs);
}

void RdmSession::finishInFlight()
{
    m_timer.stop();
    m_hasInFlight = false;
    pump();
    setBusy();
}

void RdmSession::slotTimer()
{
    if (m_hasInFlight == false)
    {
        /* A delay before the next request ran out */
        if (m_queue.isEmpty() == false)
            sendNow();
        setBusy();
        return;
    }

    /* No answer */
    m_hasInFlight = false;
    Request r = m_inFlight;
    if (r.tries <= kRetries)
    {
        m_queue.prepend(r);
        pump();
        return;
    }

    if (r.command == DISCOVERY_COMMAND && r.uid.isEmpty())
    {
        if (m_port.wired() && r.pid == PID_DISC_UNIQUE_BRANCH)
        {
            /* Nothing in this branch */
            m_branchesLeft = qMax(0, m_branchesLeft - 1);
            if (m_branchesLeft == 0 && m_discovering)
                endDiscovery();
        }
        else if (m_discovering)
        {
            emit problem(tr("The node didn't answer. It may not support RDM on this port."));
            endDiscovery();
        }
    }
    else if (m_devices.contains(r.uid))
    {
        RdmDevice &dev = m_devices[r.uid];
        if (r.pid == PID_DEVICE_INFO || dev.state == RdmDevice::Waiting)
            dev.state = RdmDevice::NoReply;
        emit deviceChanged(r.uid);
    }
    pump();
    setBusy();
}

void RdmSession::cancel()
{
    m_queue.clear();
    m_timer.stop();
    m_settleTimer.stop();
    m_hasInFlight = false;
    m_discovering = false;
    setBusy();
}

RdmSession::Request RdmSession::get(const QString &uid, quint16 pid) const
{
    Request r;
    r.command = GET_COMMAND;
    r.uid = uid;
    r.pid = pid;
    r.params << uid << pid;
    return r;
}

RdmSession::Request RdmSession::getIndexed(const QString &uid, quint16 pid, quint8 index) const
{
    Request r = get(uid, pid);
    r.params << 1 << index;
    return r;
}

/*********************************************************************
 * Discovery
 *********************************************************************/

void RdmSession::discover()
{
    cancel();
    m_discovering = true;
    m_seenThisSearch.clear();
    m_foundCount.clear();

    if (m_port.wired() && m_port.plugin != nullptr)
    {
        /* Known not to work (an Enttec USB Pro with its DMX-only firmware):
           say why, and don't pause the line's DMX for a search that can
           only find nothing. */
        const QString why = m_port.plugin->rdmProblem(m_port.universe, m_port.line);
        if (why.isEmpty() == false)
        {
            m_discovering = false;
            emit problem(why);
            setBusy();
            return;
        }
    }

    if (m_port.wired())
    {
        /* E1.20 7.5: everyone un-muted (a broadcast: nobody answers), then
           a binary search over the whole UID space. */
        Request unmute;
        unmute.command = DISCOVERY_COMMAND;
        unmute.pid = PID_DISC_UN_MUTE;
        unmute.params << RDMProtocol::broadcastAddress() << PID_DISC_UN_MUTE;
        unmute.expectReply = false;
        m_branchesLeft = 0;
        enqueue(unmute);
        searchBranch(0, kTopUid, false);
    }
    else
    {
        /* Art-Net: the node does the search. Flush makes it search again;
           its first table may be the old one, so ask again once it has had
           time to finish (slotSecondLook()); the devices in the first are
           read meanwhile. */
        Request tod;
        tod.command = DISCOVERY_COMMAND;
        tod.flush = true;
        enqueue(tod);
        if (m_discovering)      // not when the port would not even send
            m_settleTimer.start(m_settleMs);
    }
    setBusy();
}

void RdmSession::slotSecondLook()
{
    if (m_discovering == false)
        return;
    Request again;
    again.command = DISCOVERY_COMMAND;
    enqueue(again);
    setBusy();
}

void RdmSession::searchBranch(quint64 lower, quint64 upper, bool front)
{
    Request r;
    r.command = DISCOVERY_COMMAND;
    r.pid = PID_DISC_UNIQUE_BRANCH;
    r.lower = lower;
    r.upper = upper;
    r.params << RDMProtocol::broadcastAddress() << PID_DISC_UNIQUE_BRANCH
             << QVariant(qulonglong(lower)) << QVariant(qulonglong(upper));
    m_branchesLeft++;
    enqueue(r, front);
}

void RdmSession::endDiscovery()
{
    if (m_discovering == false)
        return;
    m_discovering = false;
    m_settleTimer.stop();

    /* What was there before and did not answer this time */
    for (const QString &uid : m_order)
    {
        if (m_seenThisSearch.contains(uid) == false && m_devices[uid].state != RdmDevice::Gone)
        {
            m_devices[uid].state = RdmDevice::Gone;
            emit deviceChanged(uid);
        }
    }
    emit discoveryFinished(m_seenThisSearch.count());
    setBusy();
}

void RdmSession::readAll(const QString &uid)
{
    enqueue(get(uid, PID_DEVICE_INFO));
    enqueue(get(uid, PID_MANUFACTURER_LABEL));
    enqueue(get(uid, PID_DEVICE_MODEL_DESCRIPTION));
    enqueue(get(uid, PID_DEVICE_LABEL));
    enqueue(get(uid, PID_SOFTWARE_VERSION_LABEL));
    /* Personalities follow DEVICE_INFO, which says how many there are */
}

void RdmSession::refresh(const QString &uid)
{
    if (m_devices.contains(uid) == false)
        return;
    m_devices[uid].state = RdmDevice::Reading;
    m_devices[uid].personalities.clear();
    emit deviceChanged(uid);
    readAll(uid);
}

/*********************************************************************
 * Replies
 *********************************************************************/

void RdmSession::slotReply(quint32 universe, quint32 line, QVariantMap data)
{
    if (ours(universe, line, data) == false)
        return;

    if (data.contains("DISCOVERY_COUNT") && m_port.wired() == false)
        handleTable(data);
    else if (m_port.wired() && m_hasInFlight && m_inFlight.pid == PID_DISC_UNIQUE_BRANCH
             && (data.contains("DISCOVERY_COUNT") || data.contains("DISCOVERY_ERRORS")
                 || data.contains("DISCOVERY_NO_REPLY")))
        handleBranch(data);
    else if (data.contains("UID_INFO"))
        handleResponse(data);
    else if (data.contains("DISCOVERY_ERRORS") && m_hasInFlight && m_inFlight.command != DISCOVERY_COMMAND)
    {
        /* The USB Pro reports a garbled GET answer this way: ask again */
        m_timer.stop();
        slotTimer();
    }
}

void RdmSession::handleTable(const QVariantMap &data)
{
    const bool wasTableRequest = m_hasInFlight && m_inFlight.command == DISCOVERY_COMMAND;

    if (data.value("TOD_NAK").toBool())
    {
        if (wasTableRequest)
            finishInFlight();
        emit problem(tr("The node refused: RDM may be turned off on this port."));
        if (m_queue.isEmpty() && m_hasInFlight == false)
            endDiscovery();
        return;
    }

    const int count = data.value("DISCOVERY_COUNT").toInt();
    QStringList fresh;
    for (int i = 0; i < count; i++)
    {
        const QString uid = data.value(QString("UID-%1").arg(i)).toString().toUpper();
        if (uid.length() != 12)
            continue;
        /* Read once per search: a unit changed at its own menu since the
           last search shows what it says now */
        const bool firstThisSearch = m_seenThisSearch.contains(uid) == false;
        m_seenThisSearch.insert(uid);
        if (m_devices.contains(uid) == false)
        {
            RdmDevice dev;
            dev.uid = uid;
            dev.state = RdmDevice::Reading;
            m_devices.insert(uid, dev);
            m_order.append(uid);
            emit deviceAdded(uid);
            fresh << uid;
        }
        else if (firstThisSearch)
        {
            RdmDevice &dev = m_devices[uid];
            if (dev.state != RdmDevice::Ready)
            {
                dev.state = RdmDevice::Reading;
                emit deviceChanged(uid);
            }
            fresh << uid;
        }
    }

    if (wasTableRequest)
        finishInFlight();

    for (const QString &uid : fresh)
        readAll(uid);

    /* The second look answered (nothing more to wait for): the search is
       over. A table the node sends on its own meanwhile only adds. */
    const bool tableStillQueued = std::any_of(m_queue.cbegin(), m_queue.cend(),
        [](const Request &r) { return r.command == DISCOVERY_COMMAND && r.uid.isEmpty(); });
    if (m_discovering && m_settleTimer.isActive() == false && tableStillQueued == false
            && (m_hasInFlight == false || m_inFlight.command != DISCOVERY_COMMAND))
        endDiscovery();
}

void RdmSession::handleBranch(const QVariantMap &data)
{
    const Request branch = m_inFlight;
    m_timer.stop();
    m_hasInFlight = false;
    m_branchesLeft = qMax(0, m_branchesLeft - 1);
    /* Requests go to the front in the order built below: none may leave
       before the rest are in place */
    m_holdPump = true;

    if (data.contains("DISCOVERY_COUNT") && data.value("DISCOVERY_COUNT").toInt() >= 1)
    {
        /* One device answered alone: mute it so it stays quiet, then ask
           the same branch again (there may be more in it) */
        const QString uid = data.value("UID-0").toString().toUpper();
        if (uid.length() == 12 && m_foundCount[uid]++ < 3)
        {
            m_seenThisSearch.insert(uid);
            if (m_devices.contains(uid) == false)
            {
                RdmDevice dev;
                dev.uid = uid;
                dev.state = RdmDevice::Reading;
                m_devices.insert(uid, dev);
                m_order.append(uid);
                emit deviceAdded(uid);
            }
            else
            {
                m_devices[uid].state = RdmDevice::Reading;
                emit deviceChanged(uid);
            }

            Request mute;
            mute.command = DISCOVERY_COMMAND;
            mute.uid = uid;
            mute.pid = PID_DISC_MUTE;
            mute.params << uid << PID_DISC_MUTE;
            /* front: mute, then the same branch again, then the rest */
            searchBranch(branch.lower, branch.upper, true);
            m_queue.prepend(mute);
        }
        /* else: a device that will not stay muted; leave its branch */
    }
    else if (data.contains("DISCOVERY_ERRORS"))
    {
        /* Several answered at once: split the branch */
        if (branch.upper > branch.lower && m_branchesLeft + 2 < kMaxBranches)
        {
            const quint64 mid = branch.lower + (branch.upper - branch.lower) / 2;
            searchBranch(mid + 1, branch.upper, true);
            searchBranch(branch.lower, mid, true);
        }
    }
    /* DISCOVERY_NO_REPLY: nobody there */

    if (m_branchesLeft == 0)
    {
        /* Found: read each one, now that the line is quiet */
        for (const QString &uid : m_order)
            if (m_seenThisSearch.contains(uid))
                readAll(uid);
        endDiscovery();
    }
    m_holdPump = false;
    pump();
    setBusy();
}

void RdmSession::handleResponse(const QVariantMap &data)
{
    const QString uid = data.value("UID_INFO").toString().toUpper();
    const quint16 pid = quint16(data.value("PID").toUInt());
    const int responseType = data.value("RESPONSE_TYPE", RESPONSE_TYPE_ACK).toInt();
    const bool answersInFlight = m_hasInFlight && m_inFlight.uid.compare(uid, Qt::CaseInsensitive) == 0
                                 && m_inFlight.pid == pid;

    if (answersInFlight && responseType == RESPONSE_TYPE_ACK_TIMER)
    {
        /* Busy: ask the same again when it says. (E1.20 has the answer
           come by QUEUED_MESSAGE; asking again is what devices answer
           most reliably.) */
        Request again = m_inFlight;
        again.tries = 0;
        again.delayMs = qBound(100, data.value("ACK_TIMER_MS").toInt(), kMaxAckTimerMs);
        m_timer.stop();
        m_hasInFlight = false;
        m_queue.prepend(again);
        pump();
        return;
    }

    const Request request = answersInFlight ? m_inFlight : Request();
    if (answersInFlight)
    {
        m_timer.stop();
        m_hasInFlight = false;
    }

    if (m_devices.contains(uid))
    {
        RdmDevice &dev = m_devices[uid];
        if (responseType == RESPONSE_TYPE_NACK_REASON)
        {
            const QString reason = nackReasonText(quint16(data.value("NACK_REASON").toUInt()));
            /* A GET of something optional (a label) that the device does
               not have is not a problem worth showing */
            const bool optionalGet = request.command == GET_COMMAND
                    && (pid == PID_DEVICE_LABEL || pid == PID_SOFTWARE_VERSION_LABEL
                        || pid == PID_DEVICE_MODEL_DESCRIPTION || pid == PID_MANUFACTURER_LABEL
                        || pid == PID_DMX_PERSONALITY_DESCRIPTION);
            if (optionalGet == false)
                dev.problem = reason;
            if (request.command == SET_COMMAND)
            {
                /* Show what it really is */
                const quint16 readBack = pid == PID_DMX_PERSONALITY ? quint16(PID_DEVICE_INFO) : pid;
                if (pid != PID_IDENTIFY_DEVICE)
                    m_queue.prepend(get(uid, readBack));
                else
                    m_identifying.remove(uid);
            }
        }
        else if (int(data.value("COMMAND_CLASS").toUInt()) == SET_COMMAND_RESPONSE
                 || request.command == SET_COMMAND)
        {
            dev.problem.clear();
            if (pid == PID_IDENTIFY_DEVICE)
            {
                if (answersInFlight == false)
                {
                    emit deviceChanged(uid);
                    return;     // a late answer: which way it went is unknown
                }
                dev.identify = request.params.value(3).toUInt() != 0;
                if (dev.identify)
                    m_identifying.insert(uid);
                else
                    m_identifying.remove(uid);
            }
            else
            {
                /* Read back: personality changes the footprint and may
                   move the address, so DEVICE_INFO */
                const quint16 readBack = pid == PID_DMX_PERSONALITY ? quint16(PID_DEVICE_INFO) : pid;
                m_queue.prepend(get(uid, readBack));
            }
        }
        else
        {
            applyValues(dev, pid, data);
        }
        emit deviceChanged(uid);
    }

    if (answersInFlight)
    {
        pump();
        setBusy();
    }
}

void RdmSession::applyValues(RdmDevice &dev, quint16 pid, const QVariantMap &data)
{
    switch (pid)
    {
        case PID_DEVICE_INFO:
        {
            if (data.contains("DMX_START_ADDRESS") == false)
                break;
            dev.address = int(data.value("DMX_START_ADDRESS").toUInt());
            dev.footprint = int(data.value("DMX_CHANNELS").toUInt());
            dev.personality = int(data.value("PERSONALITY_INDEX").toUInt());
            const int count = int(data.value("PERSONALITY_COUNT").toUInt());
            dev.modelId = quint16(data.value("Device model ID").toUInt());
            dev.category = data.value("TYPE").toString();
            if (dev.state != RdmDevice::Ready)
                dev.state = RdmDevice::Ready;
            /* Describe the modes once (or again when the count changed) */
            if (count != dev.personalityCount || dev.personalities.isEmpty())
            {
                dev.personalityCount = count;
                dev.personalities.clear();
                for (int i = 1; i <= qMin(count, kMaxPersonalities); i++)
                    enqueue(getIndexed(dev.uid, PID_DMX_PERSONALITY_DESCRIPTION, quint8(i)));
            }
        }
        break;
        case PID_MANUFACTURER_LABEL:
            dev.manufacturer = data.value("MANUFACTURER").toString().trimmed();
        break;
        case PID_DEVICE_MODEL_DESCRIPTION:
            dev.model = data.value("MODEL_NAME").toString().trimmed();
        break;
        case PID_DEVICE_LABEL:
            dev.label = data.value("DEVICE_LABEL").toString().trimmed();
        break;
        case PID_SOFTWARE_VERSION_LABEL:
            dev.firmware = data.value("SOFTWARE_VERSION_LABEL").toString().trimmed();
        break;
        case PID_DMX_START_ADDRESS:
            if (data.contains("DMX_START_ADDRESS"))
                dev.address = int(data.value("DMX_START_ADDRESS").toUInt());
        break;
        case PID_DMX_PERSONALITY:
            if (data.contains("PERS_CURRENT"))
            {
                dev.personality = int(data.value("PERS_CURRENT").toUInt());
                dev.personalityCount = int(data.value("PERS_COUNT").toUInt());
            }
        break;
        case PID_DMX_PERSONALITY_DESCRIPTION:
        {
            if (data.contains("PERS_INDEX") == false)
                break;
            RdmPersonality p;
            p.index = int(data.value("PERS_INDEX").toUInt());
            p.footprint = int(data.value("PERS_CHANNELS").toUInt());
            p.name = data.value("PERS_DESC").toString().trimmed();
            bool replaced = false;
            for (RdmPersonality &have : dev.personalities)
            {
                if (have.index == p.index)
                {
                    have = p;
                    replaced = true;
                }
            }
            if (replaced == false)
                dev.personalities.append(p);
            std::sort(dev.personalities.begin(), dev.personalities.end(),
                      [](const RdmPersonality &a, const RdmPersonality &b) { return a.index < b.index; });
        }
        break;
        case PID_IDENTIFY_DEVICE:
            if (data.contains("IDENTIFY"))
                dev.identify = data.value("IDENTIFY").toBool();
        break;
        default:
        break;
    }
}

/*********************************************************************
 * Setting
 *********************************************************************/

void RdmSession::setAddress(const QString &uid, int address)
{
    if (m_devices.contains(uid) == false || address < 1 || address > 512)
        return;
    Request r;
    r.command = SET_COMMAND;
    r.uid = uid;
    r.pid = PID_DMX_START_ADDRESS;
    r.params << uid << PID_DMX_START_ADDRESS << 2 << address;
    enqueue(r);
}

void RdmSession::setPersonality(const QString &uid, int index)
{
    if (m_devices.contains(uid) == false || index < 1 || index > 255)
        return;
    Request r;
    r.command = SET_COMMAND;
    r.uid = uid;
    r.pid = PID_DMX_PERSONALITY;
    r.params << uid << PID_DMX_PERSONALITY << 1 << index;
    enqueue(r);
}

void RdmSession::setLabel(const QString &uid, const QString &label)
{
    if (m_devices.contains(uid) == false)
        return;
    /* E1.20: up to 32 ASCII characters */
    const QByteArray text = label.toLatin1().left(32);
    Request r;
    r.command = SET_COMMAND;
    r.uid = uid;
    r.pid = PID_DEVICE_LABEL;
    r.params << uid << PID_DEVICE_LABEL << 99 << text;
    enqueue(r);
}

void RdmSession::setIdentify(const QString &uid, bool on)
{
    if (m_devices.contains(uid) == false)
        return;
    Request r;
    r.command = SET_COMMAND;
    r.uid = uid;
    r.pid = PID_IDENTIFY_DEVICE;
    r.params << uid << PID_IDENTIFY_DEVICE << 1 << (on ? 1 : 0);
    /* Turning one off goes first: it is what someone waits for */
    enqueue(r, on == false);
}

void RdmSession::identifyAllOff()
{
    for (const QString &uid : identifying())
        setIdentify(uid, false);
}

QHash<QString, int> RdmSession::planAddresses(const QStringList &uids, int start) const
{
    QHash<QString, int> plan;
    int next = qMax(1, start);
    for (const QString &uid : uids)
    {
        if (m_devices.contains(uid) == false)
            continue;
        const RdmDevice &dev = m_devices[uid];
        if (dev.footprint <= 0 || next + dev.footprint - 1 > 512)
            continue;
        plan.insert(uid, next);
        next += dev.footprint;
    }
    return plan;
}

void RdmSession::applyAddresses(const QHash<QString, int> &plan)
{
    for (const QString &uid : m_order)
        if (plan.contains(uid) && m_devices[uid].address != plan.value(uid))
            setAddress(uid, plan.value(uid));
}

/*********************************************************************
 * Overlaps
 *********************************************************************/

QHash<QString, QStringList> RdmSession::overlaps(const QList<RdmDevice> &devices)
{
    QHash<QString, QStringList> out;
    for (int i = 0; i < devices.count(); i++)
    {
        const RdmDevice &a = devices.at(i);
        if (a.lastSlot() == 0 || a.state == RdmDevice::Gone)
            continue;
        for (int j = i + 1; j < devices.count(); j++)
        {
            const RdmDevice &b = devices.at(j);
            if (b.lastSlot() == 0 || b.state == RdmDevice::Gone)
                continue;
            if (a.address <= b.lastSlot() && b.address <= a.lastSlot())
            {
                out[a.uid] << b.uid;
                out[b.uid] << a.uid;
            }
        }
    }
    return out;
}

QString RdmSession::nackReasonText(quint16 reason)
{
    switch (reason)
    {
        case NR_UNKNOWN_PID: return tr("not supported by this device");
        case NR_FORMAT_ERROR: return tr("the device didn't understand the request");
        case NR_HARDWARE_FAULT: return tr("the device reports a hardware fault");
        case NR_PROXY_REJECT: return tr("refused by a splitter or proxy");
        case NR_WRITE_PROTECT: return tr("the device is locked (write-protected)");
        case NR_UNSUPPORTED_COMMAND_CLASS: return tr("this value can't be changed on this device");
        case NR_DATA_OUT_OF_RANGE: return tr("value out of range for this device");
        case NR_BUFFER_FULL: return tr("the device is busy, try again");
        case NR_PACKET_SIZE_UNSUPPORTED: return tr("request too large for this device");
        case NR_SUB_DEVICE_OUT_OF_RANGE: return tr("no such sub-device");
        case NR_PROXY_BUFFER_FULL: return tr("the splitter or proxy is busy, try again");
        default: break;
    }
    return tr("refused (reason %1)").arg(reason);
}
