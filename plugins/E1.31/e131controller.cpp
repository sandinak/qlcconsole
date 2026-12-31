/*
  Q Light Controller Plus
  e131controller.cpp

  Copyright (c) Massimo Callegari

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

#include "e131controller.h"
#include "udpreadpass.h"

#include <QNetworkDatagram>
#include <QMutexLocker>
#include <QVariant>
#include <QDebug>
#include <QDateTime>

#define TRANSMIT_FULL    "Full"
#define TRANSMIT_PARTIAL "Partial"

/** E1.31's multicast group for an sACN universe: 239.255.<high byte>.<low
 *  byte> (ANSI E1.31 9.3.1). "239.255.0.<n>" was right only up to 255: from
 *  QLC+ universe 256 on it was no address at all, so the default output went
 *  nowhere and the configuration dialog read past the end of its octets. */
static QHostAddress multicastFor(quint32 e131Universe)
{
    return QHostAddress(quint32(0xEFFF0000) | (e131Universe & 0xFFFF));
}

E131Controller::E131Controller(QNetworkInterface const& iface, QNetworkAddressEntry const& address,
                               quint32 line, QObject *parent)
    : QObject(parent)
    , m_testNowMs(-1)
    , m_interface(iface)
    , m_ipAddr(address.ip())
    , m_prefix(address.prefixLength())
    , m_boundAddr(address.ip())
    , m_packetSent(0)
    , m_packetReceived(0)
    , m_line(line)
    , m_packetizer(new E131Packetizer(iface.hardwareAddress()))
{
    qDebug() << Q_FUNC_INFO;
    m_gate = qobject_cast<QLCIOPlugin *>(parent);
    refreshTransmitGate();
    m_clock.start();
    m_UdpSocket = makeOutputSocket();
    followInterface();          // the line may be older than the interface is
}

QSharedPointer<QUdpSocket> E131Controller::makeOutputSocket()
{
    QSharedPointer<QUdpSocket> socket(new QUdpSocket(this));
    socket->bind(m_boundAddr, 0);
    // Output multicast on the correct interface
    socket->setMulticastInterface(m_interface);
    // Don't send multicast to self
    socket->setSocketOption(QAbstractSocket::MulticastLoopbackOption, false);
    return socket;
}

void E131Controller::followInterface()
{
    if (m_interface.name().isEmpty())
        return;
    const QNetworkInterface now = QNetworkInterface::interfaceFromName(m_interface.name());
    if (now.isValid() == false)
        return;                         // unplugged
    QHostAddress address;
    foreach (const QNetworkAddressEntry &entry, now.addressEntries())
    {
        if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
            continue;
        if (entry.ip() == m_ipAddr)
        {
            address = m_ipAddr;
            break;
        }
        if (address.isNull() && m_prefix > 0 && entry.ip().isInSubnet(m_ipAddr, m_prefix))
            address = entry.ip();
    }
    // No address yet, or only one of another network: not this line's
    if (address.isNull())
        return;
    if (now.index() == m_interface.index() && address == m_boundAddr)
        return;

    qWarning() << "[E1.31] line" << m_ipAddr.toString() << "is on" << now.humanReadableName()
               << "as" << address.toString() << "again: its sockets are made again";
    {
        QMutexLocker locker(&m_dataMutex);
        m_interface = now;
        m_boundAddr = address;
        m_UdpSocket = makeOutputSocket();
        // All of them let go first: getInputSocket() shares one that is there
        for (auto it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
            it.value().inputSocket.clear();
        for (auto it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
        {
            UniverseInfo &info = it.value();
            if ((info.type & Input) == 0)
                continue;
            info.inputSocket = info.inputMulticast
                ? getInputSocket(true, info.inputMcastAddress, E131_DEFAULT_PORT)
                : getInputSocket(false, m_boundAddr, info.inputUcastPort);
        }
    }
    refreshTransmitGate();
}

E131Controller::~E131Controller()
{
    qDebug() << Q_FUNC_INFO;
    qDeleteAll(m_dmxValuesMap);
}

QString E131Controller::getNetworkIP()
{
    return m_ipAddr.toString();
}

void E131Controller::addUniverse(quint32 universe, E131Controller::Type type)
{
    qDebug() << "[E1.31] addUniverse - universe" << universe << ", type" << type;
    // The other universes' threads read the map as they send (sendDmx())
    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe))
    {
        m_universeMap[universe].type |= (int)type;
    }
    else
    {
        UniverseInfo info;
        info.inputMulticast = true;
        info.inputMcastAddress = multicastFor(universe + 1);
        info.inputUcastPort = E131_DEFAULT_PORT;
        info.inputUniverse = universe + 1;
        info.inputSocket.clear();
        info.outputMulticast = true;
        info.outputMcastAddress = multicastFor(universe + 1);
        info.outputUcastAddress = defaultOutputUCastAddress(universe);
        info.outputUcastPort = E131_DEFAULT_PORT;
        info.outputUniverse = universe + 1;
        info.outputTransmissionMode = Full;
        info.outputPriority = E131_PRIORITY_DEFAULT;
        info.type = type;
        m_universeMap[universe] = info;
    }

    if (type == Input)
    {
        UniverseInfo& info = m_universeMap[universe];
        info.inputSocket.clear();
        info.inputSocket = getInputSocket(true, info.inputMcastAddress, E131_DEFAULT_PORT);
    }
}

void E131Controller::removeUniverse(quint32 universe, E131Controller::Type type)
{
    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe))
    {
        UniverseInfo& info = m_universeMap[universe];
        if (type == Input)
            info.inputSocket.clear();

        if (info.type == type)
            m_universeMap.take(universe);
        else
            info.type &= ~type;
    }
}

void E131Controller::setInputMulticast(quint32 universe, bool multicast)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    UniverseInfo& info = m_universeMap[universe];

    if (info.inputMulticast == multicast)
        return;
    info.inputMulticast = multicast;

    info.inputSocket.clear();
    if (multicast)
        info.inputSocket = getInputSocket(true, info.inputMcastAddress, E131_DEFAULT_PORT);
    else
        info.inputSocket = getInputSocket(false, m_boundAddr, info.inputUcastPort);
}

QSharedPointer<QUdpSocket> E131Controller::getInputSocket(bool multicast, QHostAddress const& address, quint16 port)
{
    foreach (UniverseInfo const& info, m_universeMap)
    {
        if (info.inputSocket && info.inputMulticast == multicast)
        {
            if (info.inputMulticast && info.inputMcastAddress == address)
                return info.inputSocket;
            if (!info.inputMulticast && info.inputUcastPort == port)
                return info.inputSocket;
        }
    }

    QSharedPointer<QUdpSocket> inputSocket(new QUdpSocket(this));

    if (multicast)
    {
        inputSocket->bind(QHostAddress::AnyIPv4, E131_DEFAULT_PORT, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
        inputSocket->joinMulticastGroup(address, m_interface);
    }
    else
    {
        inputSocket->bind(m_boundAddr, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    }

    connect(inputSocket.data(), SIGNAL(readyRead()),
            this, SLOT(processPendingPackets()));

    return inputSocket;
}

void E131Controller::setInputMCastAddress(quint32 universe, QString address, bool legacy)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    UniverseInfo& info = m_universeMap[universe];

    QHostAddress newAddress = legacy ?
        QHostAddress(QString("239.255.0.%1").arg(address)) : QHostAddress(address);

    if (info.inputMcastAddress == newAddress)
        return;

    info.inputMcastAddress = newAddress;

    // Listening on multicast: join the new group. Listening on a unicast
    // port: nothing to change until it goes back to multicast.
    if (info.inputMulticast)
    {
        info.inputSocket.clear();
        info.inputSocket = getInputSocket(true, info.inputMcastAddress, E131_DEFAULT_PORT);
    }
}

void E131Controller::setInputUCastPort(quint32 universe, quint16 port)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    UniverseInfo& info = m_universeMap[universe];

    if (info.inputUcastPort == port)
        return;
    info.inputUcastPort = port;

    if (!info.inputMulticast)
    {
        info.inputSocket.clear();
        info.inputSocket = getInputSocket(false, m_boundAddr, info.inputUcastPort);
    }
}

void E131Controller::setInputUniverse(quint32 universe, quint32 e131Uni)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    UniverseInfo& info = m_universeMap[universe];

    if (info.inputUniverse == e131Uni)
        return;
    info.inputUniverse = e131Uni;
}

void E131Controller::setOutputMulticast(quint32 universe, bool multicast)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputMulticast = multicast;
}

void E131Controller::setOutputMCastAddress(quint32 universe, QString address, bool legacy)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputMcastAddress = legacy ?
        QHostAddress(QString("239.255.0.%1").arg(address)) : QHostAddress(address);
}

QHostAddress E131Controller::defaultOutputUCastAddress(quint32 universe) const
{
    if (m_ipAddr != QHostAddress::LocalHost)
        return QHostAddress(quint32((m_ipAddr.toIPv4Address() & 0xFFFFFF00) + (universe + 1)));
    return m_ipAddr;
}

QHostAddress E131Controller::defaultOutputMCastAddress(quint32 universe)
{
    return multicastFor(universe + 1);
}

bool E131Controller::retryUnsent(quint32 universe)
{
    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe) == false || m_universeMap[universe].unsentPacket.isEmpty())
        return true;
    UniverseInfo &info = m_universeMap[universe];
    const QByteArray packet = info.unsentPacket;
    info.unsentPacket.clear();
    // Not on the show's rig network: held, as sendDmx() -- nothing sent, not a failure.
    if (m_held.load(std::memory_order_relaxed))
        return true;
    if (m_UdpSocket->writeDatagram(packet.data(), packet.size(), info.unsentAddress, info.unsentPort) >= 0)
        return true;
    qWarning() << "[E1.31] the closing frame of universe" << universe + 1 << "to"
               << info.unsentAddress.toString() << "could not be sent:" << m_UdpSocket->errorString();
    return false;
}

void E131Controller::setOutputUCastAddress(quint32 universe, QString address)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputUcastAddress = QHostAddress(address);
}

void E131Controller::setOutputUCastPort(quint32 universe, quint16 port)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputUcastPort = port;
}

void E131Controller::setOutputUniverse(quint32 universe, quint32 e131Uni)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputUniverse = e131Uni;
}

void E131Controller::setOutputPriority(quint32 universe, quint32 e131Priority)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputPriority = e131Priority;
}

void E131Controller::setOutputTransmissionMode(quint32 universe, E131Controller::TransmissionMode mode)
{
    if (m_universeMap.contains(universe) == false)
        return;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputTransmissionMode = int(mode);
}

QString E131Controller::transmissionModeToString(E131Controller::TransmissionMode mode)
{
    switch (mode)
    {
        default:
        case Full:
            return QString(TRANSMIT_FULL);
        break;
        case Partial:
            return QString(TRANSMIT_PARTIAL);
        break;
    }
}

E131Controller::TransmissionMode E131Controller::stringToTransmissionMode(const QString &mode)
{
    if (mode == QString(TRANSMIT_PARTIAL))
        return Partial;
    else
        return Full;
}

QList<quint32> E131Controller::universesList()
{
    return m_universeMap.keys();
}

UniverseInfo *E131Controller::getUniverseInfo(quint32 universe)
{
    if (m_universeMap.contains(universe))
        return &m_universeMap[universe];

    return NULL;
}

E131Controller::Type E131Controller::type()
{
    int type = Unknown;
    foreach (UniverseInfo info, m_universeMap)
    {
        type |= info.type;
    }

    return Type(type);
}

quint32 E131Controller::line()
{
    return m_line;
}

quint64 E131Controller::getPacketSentNumber()
{
    return m_packetSent;
}

quint64 E131Controller::getPacketReceivedNumber()
{
    return m_packetReceived;
}

void E131Controller::refreshTransmitGate()
{
    m_held.store(m_gate != NULL && m_gate->transmitAllowedFrom(m_boundAddr.toIPv4Address()) == false,
                 std::memory_order_relaxed);
}

void E131Controller::sendDmx(const quint32 universe, const QByteArray &data)
{
    // Not on the show's rig network: hold, send nothing (not a failure)
    if (m_held.load(std::memory_order_relaxed))
        return;

    QMutexLocker locker(&m_dataMutex);
    QByteArray dmxPacket;
    QHostAddress outAddress = multicastFor(universe + 1);
    quint16 outPort = E131_DEFAULT_PORT;
    quint32 outUniverse = universe;
    quint32 outPriority = E131_PRIORITY_DEFAULT;
    TransmissionMode transmitMode = Full;

    if (m_universeMap.contains(universe))
    {
        UniverseInfo const& info = m_universeMap[universe];
        if (info.outputMulticast)
        {
            outAddress = info.outputMcastAddress;
        }
        else
        {
            outAddress = info.outputUcastAddress;
            outPort = info.outputUcastPort;
        }
        outUniverse = info.outputUniverse;
        outPriority = info.outputPriority;
        transmitMode = TransmissionMode(info.outputTransmissionMode);
    }
    else
        qWarning() << Q_FUNC_INFO << "universe" << universe << "unknown";

    if (transmitMode == Full)
    {
        QByteArray wholeuniverse(512, 0);
        wholeuniverse.replace(0, data.length(), data);
        m_packetizer->setupE131Dmx(dmxPacket, outUniverse, outPriority, wholeuniverse);
    }
    else
        m_packetizer->setupE131Dmx(dmxPacket, outUniverse, outPriority, data);

    qint64 sent = m_UdpSocket->writeDatagram(dmxPacket.data(), dmxPacket.size(),
                                             outAddress, outPort);
    bool changed = false;
    if (m_universeMap.contains(universe))
    {
        // Kept for one more try if this was the closing frame (retryUnsent()).
        UniverseInfo &kept = m_universeMap[universe];
        if (sent < 0)
        {
            kept.unsentPacket = dmxPacket;
            kept.unsentAddress = outAddress;
            kept.unsentPort = outPort;
        }
        else
            kept.unsentPacket.clear();
        changed = reportSendResult(kept, universe, outAddress, sent >= 0);
    }
    else if (sent >= 0)
        m_packetSent++;

    locker.unlock();
    if (changed)
        emit problemsChanged();
}

/**
 * Report a send result for one universe without flooding the log: once when
 * it starts failing, once when it has recovered, as SendHealth decides. This
 * used to print three debug lines per failed packet -- at 44 Hz, per
 * universe -- and nothing anywhere an operator would look.
 */
bool E131Controller::reportSendResult(UniverseInfo &info, quint32 universe,
                                      const QHostAddress &dest, bool ok)
{
    if (ok)
        m_packetSent++;

    bool changed = false;
    if (info.healthTarget != dest)
    {
        // Retargeted: the old address's failures say nothing about this one
        changed = info.sendHealth.isFailing();
        info.sendHealth = SendHealth();
        info.healthTarget = dest;
    }

    const bool hard = ok == false && SendHealth::isHardError(m_UdpSocket->error());

    switch (info.sendHealth.record(ok, nowMs(), hard))
    {
        case SendHealth::StartedFailing:
            qWarning() << "[E1.31] universe" << (universe + 1)
                       << "output to" << dest.toString()
                       << "is failing:" << m_UdpSocket->errorString()
                       << "- nothing patched to it will transmit."
                       << "Further failures on this universe will be counted, not logged;"
                       << "recovery is reported once sends have succeeded for"
                       << (SendHealth::RecoverAfterMs / 1000) << "s.";
        return true;
        case SendHealth::Recovered:
            qWarning() << "[E1.31] universe" << (universe + 1)
                       << "output to" << dest.toString()
                       << "recovered: sends have succeeded for"
                       << (SendHealth::RecoverAfterMs / 1000) << "s, after"
                       << info.sendHealth.failedSends() << "failed sends over"
                       << (info.sendHealth.failedForMs() / 1000) << "s.";
        return true;
        case SendHealth::NoChange:
        break;
    }
    return changed;
}

QList<QPair<quint32, QString> > E131Controller::outputProblems(quint32 universe)
{
    QList<QPair<quint32, QString> > out;
    const qint64 now = nowMs();
    const QDateTime wallNow = QDateTime::currentDateTime();

    QMutexLocker locker(&m_dataMutex);
    for (auto it = m_universeMap.constBegin(); it != m_universeMap.constEnd(); ++it)
    {
        const UniverseInfo &info = it.value();
        if ((info.type & Output) == 0 || info.sendHealth.isFailing() == false)
            continue;
        if (universe != UINT_MAX && it.key() != universe)
            continue;
        const QDateTime then = wallNow.addMSecs(info.sendHealth.failingSinceMs() - now);
        const QString since = then.date() == wallNow.date()
            ? then.toString("HH:mm") : then.toString("MMM d HH:mm");
        out << qMakePair(it.key(), tr("E1.31 to %1: not reachable since %2")
                                       .arg(info.healthTarget.toString(), since));
    }
    return out;
}

QList<QLCIOPlugin::OutputTrouble> E131Controller::outputTroubles(quint32 universe)
{
    QList<QLCIOPlugin::OutputTrouble> out;
    typedef QPair<quint32, QString> Problem;
    foreach (const Problem &p, outputProblems(universe))
    {
        QLCIOPlugin::OutputTrouble t;
        t.text = p.second;
        t.gone = true;
        QMutexLocker locker(&m_dataMutex);
        t.address = m_universeMap.value(p.first).healthTarget.toString();
        out << t;
    }
    return out;
}

bool E131Controller::arrivedHere(uint interfaceIndex)
{
    if (interfaceIndex == 0 || interfaceIndex == uint(m_interface.index()))
        return true;
    /* The multicast socket hears every network this computer is on. Asking
       the system about one costs too much for each packet: once in a while. */
    const qint64 now = nowMs();
    const auto known = m_arrivals.constFind(interfaceIndex);
    if (known != m_arrivals.constEnd() && now - known->second < 5000)
        return known->first;
    if (m_arrivals.size() > 64)
        m_arrivals.clear();
    const QNetworkInterface from = QNetworkInterface::interfaceFromIndex(int(interfaceIndex));
    // This computer itself, or another way onto the same network.
    bool here = from.flags().testFlag(QNetworkInterface::IsLoopBack);
    for (const QNetworkAddressEntry &a : from.addressEntries())
        for (const QNetworkAddressEntry &b : m_interface.addressEntries())
            here = here || (a.ip().protocol() == QAbstractSocket::IPv4Protocol
                            && b.ip().protocol() == QAbstractSocket::IPv4Protocol
                            && a.ip().isInSubnet(b.ip(), b.prefixLength()));
    m_arrivals.insert(interfaceIndex, qMakePair(here, now));
    return here;
}

void E131Controller::processPendingPackets()
{
    QUdpSocket* socket = qobject_cast<QUdpSocket*>(sender());
    Q_ASSERT(socket != NULL);

    UdpReadPass pass;
    while (pass.goesOn() && socket->hasPendingDatagrams())
    {
        const QNetworkDatagram received = socket->receiveDatagram();
        if (!received.isValid() || !arrivedHere(received.interfaceIndex()))
            continue;
        QByteArray datagram = received.data();
        const QHostAddress senderAddress = received.senderAddress();

        QByteArray dmxData;
        quint32 e131universe;

        if (m_packetizer->checkPacket(datagram) &&
            m_packetizer->fillDMXdata(datagram, dmxData, e131universe))
        {
            qDebug() << "Received packet with size: " << datagram.size() << ", from: " << senderAddress.toString()
                << ", for E1.31 universe: " << e131universe;
            ++m_packetReceived;

            for (QMap<quint32, UniverseInfo>::iterator it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
            {
                quint32 universe = it.key();
                UniverseInfo const& info = it.value();
                if (info.inputSocket == socket && info.inputUniverse == e131universe)
                {
                    QByteArray *dmxValues;
                    if (m_dmxValuesMap.contains(universe) == false)
                        m_dmxValuesMap[universe] = new QByteArray(512, 0);

                    dmxValues = m_dmxValuesMap[universe];

                    for (int i = 0; i < dmxData.length(); i++)
                    {
                        if (dmxValues->at(i) != dmxData.at(i))
                        {
                            dmxValues->replace(i, 1, (const char *)(dmxData.data() + i), 1);
                            emit valueChanged(universe, m_line, i, (uchar)dmxData.at(i));
                        }
                    }
                }
            }
        }
        else
        {
            qDebug() << "Received packet with size: " << datagram.size() << ", from: " << senderAddress.toString()
                << ", that does not look like E1.31";
        }
    }
}
