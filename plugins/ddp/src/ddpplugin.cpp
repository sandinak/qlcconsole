/*
  Q Light Controller Plus
  ddpplugin.cpp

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
#include <QHostAddress>
#include <QUdpSocket>
#include <QDebug>
#include <cstring>

#include "ddpplugin.h"

namespace
{
    // DDP header (http://www.3waylabs.com/ddp/), as WLED reads it.
    const quint8 kFlagsVersion1 = 0x40;
    const quint8 kFlagsPush = 0x01;
    const quint8 kTypeRgb24 = 0x0B;     // 00 001 011: RGB, 8 bits a channel
    const quint8 kTypeRgbw32 = 0x1B;    // 00 011 011: RGBW, 8 bits a channel
    const quint8 kIdDisplay = 1;        // the device's default output
    const int kHeaderLength = 10;
}

DdpPlugin::~DdpPlugin()
{
}

void DdpPlugin::init()
{
    m_clock.start();
    /* Bound here, on the plugin's own thread, once: the universe threads
       only ever write datagrams to it (under m_mutex), as the Art-Net
       output does with its socket. */
    m_socket = new QUdpSocket(this);
    if (!m_socket->bind(QHostAddress(QHostAddress::AnyIPv4), 0))
        qWarning() << "[DDP] could not open a socket:" << m_socket->errorString();
}

QString DdpPlugin::name() const
{
    return QStringLiteral("DDP");
}

int DdpPlugin::capabilities() const
{
    return QLCIOPlugin::Output;
}

QString DdpPlugin::pluginInfo() const
{
    return QStringLiteral("<HTML><HEAD><TITLE>%1</TITLE></HEAD><BODY>"
                          "<H3>%1</H3>"
                          "<P>%2</P></BODY></HTML>")
        .arg(name(), tr("Sends LEDs as DDP (UDP port 4048), WLED's own pixel protocol: "
                        "one run of LEDs per device, with no universes to set on it. "
                        "A WLED patched as its LEDs on Network (WLED pixels, DDP) is "
                        "sent this way; each of its universes is aimed at its IP, at the "
                        "place in its run where that universe's channels go."));
}

void DdpPlugin::setPort(int port)
{
    QMutexLocker locker(&m_mutex);
    m_port = quint16(qBound(1, port, 65535));
}

void DdpPlugin::setKeepAlive(int ms)
{
    QMutexLocker locker(&m_mutex);
    m_keepAliveMs = qMax(1, ms);
}

int DdpPlugin::framesSent(const QString &ip) const
{
    QMutexLocker locker(&m_mutex);
    return m_devices.value(ip).frames;
}

int DdpPlugin::sendFailures(const QString &ip) const
{
    QMutexLocker locker(&m_mutex);
    return m_devices.value(ip).failures;
}

/*********************************************************************
 * Outputs
 *********************************************************************/

QStringList DdpPlugin::outputs()
{
    return QStringList() << tr("DDP (WLED pixels)");
}

bool DdpPlugin::openOutput(quint32 output, quint32 universe)
{
    if (output != 0)
        return false;
    addToMap(universe, output, Output);
    QMutexLocker locker(&m_mutex);
    if (!m_targets.contains(universe))
        m_targets.insert(universe, Target());
    return true;
}

void DdpPlugin::closeOutput(quint32 output, quint32 universe)
{
    if (output != 0)
        return;
    removeFromMap(universe, output, Output);
    QMutexLocker locker(&m_mutex);
    const QString ip = m_targets.value(universe).ip;
    m_targets.remove(universe);
    if (!ip.isEmpty())
        resetDeviceLocked(ip);
}

QString DdpPlugin::outputInfo(quint32 output)
{
    if (output != 0)
        return QString();
    QString str = QStringLiteral("<H3>%1</H3>").arg(outputs().value(0));
    QMutexLocker locker(&m_mutex);
    if (m_targets.isEmpty())
        str += tr("<P>No universe is patched here.</P>");
    QList<quint32> universes = m_targets.keys();
    std::sort(universes.begin(), universes.end());
    for (quint32 u : std::as_const(universes))
    {
        const Target &t = m_targets[u];
        if (t.ip.isEmpty())
        {
            str += tr("<P>Universe %1 &rarr; ?: no device IP set</P>").arg(u + 1);
            continue;
        }
        const int count = partLength(t);
        str += tr("<P>Universe %1 &rarr; %2, LEDs %3&ndash;%4 (%5 frames sent)</P>")
                   .arg(u + 1).arg(t.ip.toHtmlEscaped())
                   .arg(t.offset / t.pixel + 1).arg((t.offset + count) / t.pixel)
                   .arg(m_devices.value(t.ip).frames);
    }
    return str;
}

void DdpPlugin::setParameter(quint32 universe, quint32 line, Capability type,
                             QString name, QVariant value)
{
    if (type != Output || line != 0)
        return;
    const QString key = name;
    if (key != QLatin1String(DDP_OUTPUTIP) && key != QLatin1String(DDP_ADDRESS)
        && key != QLatin1String(DDP_CHANNELS) && key != QLatin1String(DDP_OFFSET)
        && key != QLatin1String(DDP_PIXEL))
        return;                             // not one of ours
    // The gate's decision for a new address, before the lock (the route
    // probe must not hold up writeUniverse()).
    const bool open = key == QLatin1String(DDP_OUTPUTIP)
                      ? routeAllowed(value.toString().trimmed()) : true;
    {
        QMutexLocker locker(&m_mutex);
        Target &t = m_targets[universe];
        const QString wasIp = t.ip;
        if (key == QLatin1String(DDP_OUTPUTIP))
        {
            t.ip = value.toString().trimmed();
            t.gateOpen = open;
        }
        else if (key == QLatin1String(DDP_ADDRESS))
            t.address = qBound(1, value.toInt(), 512);
        else if (key == QLatin1String(DDP_CHANNELS))
            t.channels = qBound(0, value.toInt(), 512);
        else if (key == QLatin1String(DDP_OFFSET))
            t.offset = qMax(0, value.toInt());
        else
            t.pixel = value.toInt() == 4 ? 4 : 3;
        // Its place on the device moved: the frame is put together again.
        if (!wasIp.isEmpty())
            resetDeviceLocked(wasIp);
        if (!t.ip.isEmpty())
            resetDeviceLocked(t.ip);
    }
    QLCIOPlugin::setParameter(universe, line, type, name, value);
}

void DdpPlugin::unSetParameter(quint32 universe, quint32 line, Capability type,
                               QString name)
{
    if (type == Output && line == 0)
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_targets.find(universe);
        if (it != m_targets.end())
        {
            Target &t = it.value();
            const QString wasIp = t.ip;
            if (name == QLatin1String(DDP_OUTPUTIP))
                t.ip.clear();
            else if (name == QLatin1String(DDP_ADDRESS))
                t.address = 1;
            else if (name == QLatin1String(DDP_CHANNELS))
                t.channels = 0;
            else if (name == QLatin1String(DDP_OFFSET))
                t.offset = 0;
            else if (name == QLatin1String(DDP_PIXEL))
                t.pixel = 3;
            if (!wasIp.isEmpty())
                resetDeviceLocked(wasIp);
        }
    }
    QLCIOPlugin::unSetParameter(universe, line, type, name);
}

QStringList DdpPlugin::outputProblems(quint32 output, quint32 universe) const
{
    QStringList problems;
    if (output != 0)
        return problems;
    QMutexLocker locker(&m_mutex);
    auto it = m_targets.constFind(universe);
    if (it == m_targets.constEnd())
        return problems;
    if (it.value().ip.isEmpty())
        problems << tr("No device IP set: nothing is sent");
    else if (QHostAddress(it.value().ip).isNull())
        problems << tr("%1 is not an IP address").arg(it.value().ip);
    return problems;
}

int DdpPlugin::partLength(const Target &t)
{
    const int from = t.address - 1;
    return t.channels > 0 ? qMin(t.channels, 512 - from) : 512 - from;
}

QSet<quint32> DdpPlugin::universesOf(const QString &ip) const
{
    QSet<quint32> set;
    for (auto it = m_targets.constBegin(); it != m_targets.constEnd(); ++it)
        if (it.value().ip == ip)
            set.insert(it.key());
    return set;
}

void DdpPlugin::resetDeviceLocked(const QString &ip)
{
    Device &d = m_devices[ip];
    d.frame.clear();
    d.written.clear();
    d.changed = true;
}

void DdpPlugin::writeUniverse(quint32 universe, quint32 output, const QByteArray &data,
                              bool dataChanged)
{
    /* Whether it changed is worked out here, by the device's own bytes:
       a universe that did not change can still be part of a frame that did. */
    Q_UNUSED(dataChanged)
    if (output != 0)
        return;

    QMutexLocker locker(&m_mutex);
    auto it = m_targets.constFind(universe);
    if (it == m_targets.constEnd() || it.value().ip.isEmpty())
        return;
    const Target t = it.value();
    Device &d = m_devices[t.ip];

    /* This universe gave this frame already: one of the others did not come
       round (its thread is late, or it closed). The frame goes as it is,
       rather than wait for it. */
    if (d.written.contains(universe))
        sendLocked(t.ip, d, t.pixel, t.gateOpen);

    /* Started again (its universes' places changed): as long as all of
       them reach, dark until each has given its part. */
    if (d.frame.isEmpty())
    {
        int extent = 0;
        for (const Target &o : std::as_const(m_targets))
            if (o.ip == t.ip)
                extent = qMax(extent, o.offset + partLength(o));
        d.frame = QByteArray(extent, char(0));
        d.changed = true;
    }

    const int from = t.address - 1;
    const int count = partLength(t);
    const int end = t.offset + count;
    if (d.frame.size() < end)
    {
        d.frame.append(QByteArray(end - d.frame.size(), char(0)));
        d.changed = true;
    }
    char *dst = d.frame.data() + t.offset;
    const int have = qBound(0, int(data.size()) - from, count);
    if (have > 0 && std::memcmp(dst, data.constData() + from, size_t(have)) != 0)
    {
        std::memcpy(dst, data.constData() + from, size_t(have));
        d.changed = true;
    }
    // Past the end of what the universe holds: dark.
    for (int i = qMax(0, have); i < count; ++i)
    {
        if (dst[i] != 0)
        {
            dst[i] = 0;
            d.changed = true;
        }
    }
    d.written.insert(universe);

    if (d.written.contains(universesOf(t.ip)))
        sendLocked(t.ip, d, t.pixel, t.gateOpen);
}

QByteArray DdpPlugin::packet(const QByteArray &data, quint32 offset, int pixel,
                             quint8 seq, bool push)
{
    QByteArray p(kHeaderLength, char(0));
    p[0] = char(kFlagsVersion1 | (push ? kFlagsPush : 0));
    p[1] = char(seq & 0x0F);
    p[2] = char(pixel == 4 ? kTypeRgbw32 : kTypeRgb24);
    p[3] = char(kIdDisplay);
    p[4] = char((offset >> 24) & 0xFF);
    p[5] = char((offset >> 16) & 0xFF);
    p[6] = char((offset >> 8) & 0xFF);
    p[7] = char(offset & 0xFF);
    p[8] = char((data.size() >> 8) & 0xFF);
    p[9] = char(data.size() & 0xFF);
    p.append(data);
    return p;
}

void DdpPlugin::sendLocked(const QString &ip, Device &d, int pixel, bool gateOpen)
{
    d.written.clear();
    const qint64 now = m_clock.elapsed();     // never the wall clock: a time sync can set that back
    if (!d.changed && now - d.sentAt < m_keepAliveMs)
        return;
    if (!gateOpen || m_socket == nullptr || d.frame.isEmpty())
        return;
    const QHostAddress to(ip);
    if (to.isNull())
        return;

    // 1..15 round and round (0 is "no sequence"); one number for the frame.
    d.seq = quint8(d.seq % 15 + 1);
    const int size = int(d.frame.size());
    for (int at = 0; at < size; at += maxDataPerPacket)
    {
        const int len = qMin(maxDataPerPacket, size - at);
        const bool last = at + len >= size;
        const QByteArray pk = packet(d.frame.mid(at, len), quint32(at), pixel, d.seq, last);
        if (m_socket->writeDatagram(pk, to, m_port) != pk.size())
        {
            /* Refused (a full interface queue, no route): said, and not
               taken as sent -- the frame goes whole with the next write
               (a WLED shows nothing until the packet with PUSH). The first
               time, and then now and again, not at 44 frames a second. */
            if (d.failures++ % 200 == 0)
                qWarning().noquote() << QStringLiteral("[DDP] a frame to %1:%2 was not sent (%3 so far): %4")
                                            .arg(ip).arg(m_port).arg(d.failures).arg(m_socket->errorString());
            return;
        }
    }
    d.changed = false;
    d.sentAt = now;
    d.frames++;
}

/*********************************************************************
 * The rig network gate
 *********************************************************************/

bool DdpPlugin::routeAllowed(const QString &host) const
{
    if (transmitRestricted() == false)
        return true;

    const QHostAddress target(host.trimmed());
    if (target.isNull() || target.protocol() != QAbstractSocket::IPv4Protocol)
        return false;
    if (target.isLoopback())
        return true;

    /* Which local address would a packet to it leave from? Connecting a UDP
       socket sends nothing -- the kernel only picks the route. */
    quint32 local = 0;
    QUdpSocket probe;
    probe.connectToHost(target, defaultPort);
    if (probe.state() == QAbstractSocket::ConnectedState || probe.waitForConnected(100))
        local = probe.localAddress().toIPv4Address();
    probe.abort();
    return local != 0 && transmitAllowedFrom(local);
}

void DdpPlugin::refreshTransmitGate()
{
    QSet<QString> hosts;
    {
        QMutexLocker locker(&m_mutex);
        for (const Target &t : std::as_const(m_targets))
            if (!t.ip.isEmpty())
                hosts.insert(t.ip);
    }
    QHash<QString, bool> open;
    for (const QString &host : std::as_const(hosts))
        open.insert(host, routeAllowed(host));

    QMutexLocker locker(&m_mutex);
    for (Target &t : m_targets)
    {
        auto it = open.constFind(t.ip);
        if (it != open.constEnd())
            t.gateOpen = it.value();
    }
}
