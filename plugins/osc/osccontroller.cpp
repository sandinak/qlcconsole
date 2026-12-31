/*
  Q Light Controller Plus
  osccontroller.cpp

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

#include <QMutexLocker>
#include <QByteArray>
#include <QPointer>
#include <QDebug>

#include "osccontroller.h"
#include "udpreadpass.h"
#include "utils.h"

OSCController::OSCController(QString ipaddr, Type type, quint32 line, QObject *parent)
    : QObject(parent)
    , m_ipAddr(ipaddr)
    , m_boundAddr(ipaddr)
    , m_packetSent(0)
    , m_packetReceived(0)
    , m_line(line)
    , m_outputSocket(new QUdpSocket(this))
    , m_packetizer(new OSCPacketizer())
{
    qDebug() << "[OSCController] type: " << type;
    m_gate = qobject_cast<QLCIOPlugin *>(parent);
    refreshTransmitGate();
    // Ensure packets will be sent from the correct interface
    m_outputSocket->bind(m_boundAddr, 0);
    foreach (const QNetworkInterface &iface, QNetworkInterface::allInterfaces())
        foreach (const QNetworkAddressEntry &entry, iface.addressEntries())
            if (entry.ip() == m_ipAddr)
            {
                m_ifaceName = iface.name();
                m_prefix = entry.prefixLength();
            }
}

void OSCController::followInterface()
{
    if (m_ifaceName.isEmpty() || m_prefix <= 0)
        return;
    QHostAddress address;
    foreach (const QNetworkAddressEntry &entry, QNetworkInterface::interfaceFromName(m_ifaceName).addressEntries())
    {
        if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
            continue;
        if (entry.ip() == m_ipAddr)
        {
            address = m_ipAddr;
            break;
        }
        if (address.isNull() && entry.ip().isInSubnet(m_ipAddr, m_prefix))
            address = entry.ip();
    }
    // Away, or only on another network: not this line's
    if (address.isNull() || address == m_boundAddr)
        return;

    qWarning() << "[OSC] line" << m_ipAddr.toString() << "is" << address.toString()
               << "now: its sockets are made again";
    {
        QMutexLocker locker(&m_dataMutex);
        m_boundAddr = address;
        m_outputSocket.reset(new QUdpSocket(this));
        m_outputSocket->bind(m_boundAddr, 0);
        // All of them let go first: getInputSocket() shares one that is there
        QMap<quint32, bool> listening;
        for (auto it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
        {
            listening[it.key()] = !it.value().inputSocket.isNull();
            it.value().inputSocket.clear();
        }
        for (auto it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
            if (listening.value(it.key()))
                it.value().inputSocket = getInputSocket(it.value().inputPort);
    }
    refreshTransmitGate();
}

OSCController::~OSCController()
{
    qDebug() << Q_FUNC_INFO;
    qDeleteAll(m_dmxValuesMap);
}

QHostAddress OSCController::getNetworkIP() const
{
    return m_ipAddr;
}

void OSCController::addUniverse(quint32 universe, OSCController::Type type)
{
    qDebug() << "[OSC] addUniverse - universe" << universe << ", type" << type;
    // The other universes' threads read the map as they send (sendDmx())
    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe))
    {
        m_universeMap[universe].type |= (int)type;
    }
    else
    {
        UniverseInfo info;
        info.inputSocket.clear();
        info.inputPort = 7700 + universe;
        if (m_ipAddr == QHostAddress::LocalHost)
        {
            info.feedbackAddress = QHostAddress::LocalHost;
            info.outputAddress = QHostAddress::LocalHost;
        }
        else
        {
            info.feedbackAddress = QHostAddress::Null;
            info.outputAddress = QHostAddress::Null;
        }
        info.feedbackPort = 9000 + universe;
        info.outputPort = 9000 + universe;
        info.type = type;
        m_universeMap[universe] = info;
    }

    if (type == Input)
    {
        UniverseInfo& info = m_universeMap[universe];
        info.inputSocket.clear();
        info.inputSocket = getInputSocket(info.inputPort);
    }
}

void OSCController::removeUniverse(quint32 universe, OSCController::Type type)
{
    qDebug() << "[OSC] removeUniverse - universe" << universe << ", type" << type;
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

bool OSCController::setInputPort(quint32 universe, quint16 port)
{
    if (!m_universeMap.contains(universe))
        return false;

    QMutexLocker locker(&m_dataMutex);
    UniverseInfo& info = m_universeMap[universe];

    if (info.inputPort == port)
        return port == 7700 + universe;
    info.inputPort = port;

    info.inputSocket.clear();
    info.inputSocket = getInputSocket(port);

    return port == 7700 + universe;
}

QSharedPointer<QUdpSocket> OSCController::getInputSocket(quint16 port)
{
    foreach (UniverseInfo const& info, m_universeMap)
    {
        if (info.inputSocket && info.inputPort == port)
            return info.inputSocket;
    }

    QSharedPointer<QUdpSocket> inputSocket(new OSCInputSocket(this));
    /* Listen on this controller's own interface only: binding Any let a
       sender on any network the computer is on (the venue Wi-Fi) drive the
       input of a controller meant for one interface. */
    inputSocket->bind(m_boundAddr, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    connect(inputSocket.data(), SIGNAL(readyRead()),
            this, SLOT(processPendingPackets()));
    return inputSocket;
}

bool OSCController::setFeedbackIPAddress(quint32 universe, QString address)
{
    if (m_universeMap.contains(universe) == false)
        return false;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].feedbackAddress = QHostAddress(address);

    if (m_ipAddr == QHostAddress::LocalHost)
        return QHostAddress(address) == QHostAddress::LocalHost;
    return QHostAddress(address) == QHostAddress::Null;
}

bool OSCController::setFeedbackPort(quint32 universe, quint16 port)
{
    if (m_universeMap.contains(universe) == false)
        return false;

    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe))
        m_universeMap[universe].feedbackPort = port;

    return port == 9000 + universe;
}

bool OSCController::setOutputIPAddress(quint32 universe, QString address)
{
    if (m_universeMap.contains(universe) == false)
        return false;

    QMutexLocker locker(&m_dataMutex);
    m_universeMap[universe].outputAddress = QHostAddress(address);

    if (m_ipAddr == QHostAddress::LocalHost)
        return QHostAddress(address) == QHostAddress::LocalHost;
    return QHostAddress(address) == QHostAddress::Null;
}

bool OSCController::setOutputPort(quint32 universe, quint16 port)
{
    if (m_universeMap.contains(universe) == false)
        return false;

    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe))
        m_universeMap[universe].outputPort = port;

    return port == 9000 + universe;
}

QList<quint32> OSCController::universesList() const
{
    return m_universeMap.keys();
}

UniverseInfo* OSCController::getUniverseInfo(quint32 universe)
{
    if (m_universeMap.contains(universe))
        return &m_universeMap[universe];

    return NULL;
}

bool OSCController::outputHasNoTarget(quint32 universe)
{
    QMutexLocker locker(&m_dataMutex);
    if (m_universeMap.contains(universe) == false)
        return false;
    const UniverseInfo &info = m_universeMap[universe];
    return (info.type & Output) && info.outputAddress.isNull();
}

OSCController::Type OSCController::type() const
{
    int type = Unknown;
    foreach (UniverseInfo info, m_universeMap)
    {
        type |= info.type;
    }

    return Type(type);
}

quint32 OSCController::line() const
{
    return m_line;
}

quint64 OSCController::getPacketSentNumber() const
{
    return m_packetSent;
}

quint64 OSCController::getPacketReceivedNumber() const
{
    return m_packetReceived;
}

quint16 OSCController::getHash(QString path)
{
    quint16 hash;
    if (m_hashMap.contains(path))
        hash = m_hashMap[path];
    else
    {
        /** No existing hash found. Add a new key to the table, unless a
         *  sender has already invented more paths than any real surface has */
        hash = Utils::getChecksum(path.toUtf8());
        if (m_hashMap.size() < kMaxOSCPaths)
            m_hashMap[path] = hash;
    }

    return hash;
}

void OSCController::refreshTransmitGate()
{
    m_held.store(m_gate != NULL && m_gate->transmitAllowedFrom(m_boundAddr.toIPv4Address()) == false,
                 std::memory_order_relaxed);
}

void OSCController::sendDmx(const quint32 universe, const QByteArray &dmxData)
{
    // Not on the show's rig network: hold, send nothing (not a failure)
    if (m_held.load(std::memory_order_relaxed))
        return;

    QMutexLocker locker(&m_dataMutex);
    QByteArray dmxPacket;
    QHostAddress outAddress = QHostAddress::Null;
    quint32 outPort = 7700 + universe;

    if (m_universeMap.contains(universe))
    {
        outAddress = m_universeMap[universe].outputAddress;
        outPort = m_universeMap[universe].outputPort;
    }
    // No target yet: nothing is sent, so nothing counts as sent
    if (outAddress.isNull())
        return;

    for (int i = 0; i < dmxData.length(); i++)
    {
        if (m_dmxValuesMap.contains(universe) == false)
            m_dmxValuesMap[universe] = new QByteArray(512, 0);

        QByteArray *dmxValues = m_dmxValuesMap[universe];

        if (dmxData[i] != dmxValues->at(i))
        {
            m_packetizer->setupOSCDmx(dmxPacket, universe, i, dmxData[i]);
            qint64 sent = m_outputSocket->writeDatagram(dmxPacket.data(), dmxPacket.size(),
                                                     outAddress, outPort);
            if (sent < 0)
            {
                /* The network is away. Only a change is ever sent, so one
                   that didn't go is still owed: the next frame starts from
                   here (it used to count as sent, and the light at the other
                   end stayed where it was for good). */
                qDebug() << "[OSC] sendDmx failed. Errno: " << m_outputSocket->error();
                qDebug() << "Errmgs: " << m_outputSocket->errorString();
                break;
            }
            dmxValues->replace(i, 1, (const char *)(dmxData.data() + i), 1);
            m_packetSent++;
        }
    }
}

bool OSCController::sendPacket(const QByteArray &packet, const QHostAddress &address, quint16 port)
{
    if (packet.isEmpty() || address.isNull() || port == 0)
        return false;
    QMutexLocker locker(&m_dataMutex);
    const qint64 sent = m_outputSocket->writeDatagram(packet.constData(), packet.size(), address, port);
    if (sent < 0)
        return false;
    m_packetSent++;
    return true;
}

void OSCController::sendFeedback(const quint32 universe, quint32 channel, uchar value, const QString &key)
{
    QMutexLocker locker(&m_dataMutex);
    QHostAddress outAddress = QHostAddress::Null;
    quint32 outPort = 9000 + universe;

    if (m_universeMap.contains(universe))
    {
        outAddress = m_universeMap[universe].feedbackAddress;
        outPort = m_universeMap[universe].feedbackPort;
    }

    QString path = key;
    // on invalid key try to retrieve the OSC path from the hash table.
    // This works only if the OSC widget has been previously moved by the user
    if (key.isEmpty())
        path = m_hashMap.key(channel);

    qDebug() << "[OSC] sendFeedBack - Key:" << path << "value:" << value;

    QByteArray values;
    QByteArray oscPacket;

    // multiple value path
    if (path.length() > 2 && path.at(path.length() - 2) == '_')
    {
        int valIdx = QString(path.at(path.length() - 1)).toInt();
        path.chop(2);
        if (m_universeMap[universe].multipartCache.contains(path) == false)
        {
            qDebug() << "[OSC] Multi-value path NOT in cache. Allocating default.";
            m_universeMap[universe].multipartCache[path] = QByteArray((int)2, (char)0);
        }

        values = m_universeMap[universe].multipartCache[path];
        if (values.length() <= valIdx)
            values.resize(valIdx + 1);
        values[valIdx] = (char)value;
        m_universeMap[universe].multipartCache[path] = values;

        //qDebug() << "Values to send:" << QString::number((uchar)values.at(0)) <<
        //            QString::number((uchar)values.at(1)) << values.length();
    }
    else
        values.append((char)value); // single value path

    QString pTypes;
    pTypes.fill('f', values.length());

    m_packetizer->setupOSCGeneric(oscPacket, path, pTypes, values);
    /* No path (an empty key whose channel no input has hashed yet): no
       message. This used to send an empty datagram to the feedback target
       and count it as a packet. */
    if (oscPacket.isEmpty())
        return;
    qint64 sent = m_outputSocket->writeDatagram(oscPacket.data(), oscPacket.size(),
                                             outAddress, outPort);
    if (sent < 0)
    {
        qDebug() << "[OSC] sendDmx failed. Errno: " << m_outputSocket->error();
        qDebug() << "Errmgs: " << m_outputSocket->errorString();
    }
    else
        m_packetSent++;
}

void OSCController::handlePacket(QUdpSocket* socket, QByteArray const& datagram, QHostAddress const& senderAddress)
{
#if _DEBUG_RECEIVED_PACKETS
    qDebug() << "Received packet with size: " << datagram.size() << ", host: " << senderAddress.toString();
#else
    Q_UNUSED(senderAddress);
#endif

    const OSCMessages messages = m_packetizer->parsePacket(datagram);
    for (const QPair<QString, QByteArray> &msg : messages)
        handleMessage(socket, msg.first, msg.second);
    m_packetReceived++;
}

void OSCController::handleMessage(QUdpSocket *socket, const QString &path, const QByteArray &values)
{
    qDebug() << "[OSC] message has path:" << path << "values:" << values.length();
    if (values.isEmpty() || path.length() > kMaxOSCPathLength)
        return;
    const int count = qMin(int(values.length()), kMaxOSCValues);

    for (QMap<quint32, UniverseInfo>::iterator it = m_universeMap.begin(); it != m_universeMap.end(); ++it)
    {
        quint32 universe = it.key();
        UniverseInfo& info = it.value();
        if (info.inputSocket == socket)
        {
            if (values.length() > 1)
            {
                // a sender inventing paths must not grow this forever
                if (info.multipartCache.contains(path) || info.multipartCache.size() < kMaxOSCPaths)
                    info.multipartCache[path] = values;
                for (int i = 0; i < count; i++)
                {
                    QString modPath = QString("%1_%2").arg(path).arg(i);
                    emit valueChanged(universe, m_line, getHash(modPath), (uchar)values.at(i), modPath);
                }
            }
            else
                emit valueChanged(universe, m_line, getHash(path), (uchar)values.at(0), path);
        }
    }
}

void OSCController::processPendingPackets()
{
    // Every socket this is connected to is one of these (getInputSocket()).
    readFrom(static_cast<OSCInputSocket *>(sender()));
}

void OSCController::readFrom(OSCInputSocket *socket)
{
    const QPointer<OSCInputSocket> open(socket);
    UdpReadPass pass;
    while (!open.isNull() && pass.goesOn())
    {
        if (!socket->unheard.isEmpty())
        {
            const QPair<QString, QByteArray> msg = socket->unheard.takeFirst();
            handleMessage(socket, msg.first, msg.second);
        }
        else if (socket->hasPendingDatagrams())
        {
            QByteArray datagram;
            datagram.resize(socket->pendingDatagramSize());
            socket->readDatagram(datagram.data(), datagram.size());
            socket->unheard = m_packetizer->parsePacket(datagram);
            m_packetReceived++;
        }
        else
            return;
    }
    /* Out of time with messages of a bundle left: Qt says nothing more until
       a datagram is read, so the rest is asked for here, after everything
       else that waits has had its turn. */
    if (open.isNull() || socket->again)
        return;
    socket->again = true;
    QTimer::singleShot(0, socket, [this, socket]() {
        socket->again = false;
        readFrom(socket);
    });
}
