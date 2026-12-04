/*
  Q Light Controller Plus
  showwebaccess.cpp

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

#include <QUrl>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <QHostAddress>
#include <algorithm>

#include "showwebaccess.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "doc.h"

#define KXMLWebAccessEnabled QStringLiteral("Enabled")
#define KXMLWebAccessPort    QStringLiteral("Port")
#define KXMLWebAccessNetwork QStringLiteral("Network")
#define KXMLWebAccessLogin   QStringLiteral("Login")
#define KXMLWebAccessReach   QStringLiteral("Reach")
#define KXMLWebAccessPhone   QStringLiteral("PhoneAddress")

ShowWebAccess::ShowWebAccess(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
}

void ShowWebAccess::changed()
{
    if (m_doc != nullptr)
        m_doc->setModified();
    emit settingsChanged();
}

void ShowWebAccess::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    changed();
}

void ShowWebAccess::setPort(int port)
{
    if (port < 1 || port > 65535 || port == m_port)
        return;
    m_port = port;
    changed();
}

void ShowWebAccess::setNetwork(bool on)
{
    if (on == m_network)
        return;
    m_network = on;
    changed();
}

void ShowWebAccess::setLogin(bool on)
{
    if (on == m_login)
        return;
    m_login = on;
    changed();
}

void ShowWebAccess::setReach(Reach reach)
{
    if (reach == m_reach)
        return;
    m_reach = reach;
    changed();
}

void ShowWebAccess::setPhoneAddress(const QString &address)
{
    if (address == m_phoneAddress)
        return;
    m_phoneAddress = address;
    changed();
}

static QStringList s_testAddresses;
static QStringList s_testShowNetworks;

void ShowWebAccess::setTestNetworks(const QStringList &addresses, const QStringList &showNetworks)
{
    s_testAddresses = addresses;
    s_testShowNetworks = showNetworks;
}

bool ShowWebAccess::onShowNetwork(const QString &ip) const
{
    const QHostAddress a(ip);
    for (const QString &net : showNetworks())
    {
        const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(net);
        if (subnet.second >= 0 && a.isInSubnet(subnet))
            return true;
    }
    return false;
}

QString ShowWebAccess::showNetworkHost() const
{
    const QStringList usable = usableAddresses();
    if (!m_phoneAddress.isEmpty() && usable.contains(m_phoneAddress) && onShowNetwork(m_phoneAddress))
        return m_phoneAddress;
    for (const QString &ip : usable)
        if (onShowNetwork(ip))
            return ip;
    return QString();
}

bool ShowWebAccess::phoneHostOffShowNetwork() const
{
    if (showNetworks().isEmpty())
        return false;
    const QString host = phoneHost();
    return !host.isEmpty() && !onShowNetwork(host);
}

QStringList ShowWebAccess::showNetworks() const
{
    if (!s_testShowNetworks.isEmpty())
        return s_testShowNetworks;
    InputOutputMap *io = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (io == nullptr)
        return QStringList();
    const QStringList set = io->rigNetworks();
    return set.isEmpty() ? io->suggestedRigNetworks() : set;
}

QStringList ShowWebAccess::usableAddresses() const
{
    if (!s_testAddresses.isEmpty())
        return s_testAddresses;
    const QStringList shows = showNetworks();
    // The address the default route leaves by (a public target: no packet sent).
    const QHostAddress viaDefault = NetworkRoute::sourceFor(QHostAddress(QStringLiteral("1.1.1.1")));
    struct Ranked { QString ip; int rank; int order; };
    QList<Ranked> ranked;
    int order = 0;
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        const QHostAddress &ip = a.ip;
        if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLoopback() || ip.isLinkLocal()
            || a.tunnel || a.prefix == 32)
            continue;
        int rank = 2;
        for (const QString &net : shows)
        {
            const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(net);
            if (subnet.second >= 0 && ip.isInSubnet(subnet))
                rank = 0;
        }
        if (rank == 2 && !viaDefault.isNull() && ip.isEqual(viaDefault))
            rank = 1;
        ranked << Ranked { ip.toString(), rank, order++ };
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked &a, const Ranked &b) {
        return a.rank < b.rank;
    });
    QStringList out;
    for (const Ranked &r : std::as_const(ranked))
        if (!out.contains(r.ip))
            out << r.ip;
    return out;
}

QString ShowWebAccess::phoneHost() const
{
    const QStringList usable = usableAddresses();
    if (m_network && m_reach == ShowNetworkOnly)
        return bindHost();
    if (!m_phoneAddress.isEmpty() && usable.contains(m_phoneAddress))
        return m_phoneAddress;
    return usable.value(0);
}

QString ShowWebAccess::phoneBaseUrl() const
{
    const QString host = phoneHost();
    if (host.isEmpty() || host == QLatin1String("0.0.0.0"))
        return QString();
    int port = m_port;
    if ((m_state == Running || m_state == CommandLine) && !m_url.isEmpty())
    {
        const QUrl url(m_url);
        if (url.port() > 0)
            port = url.port();
    }
    return QStringLiteral("http://%1:%2").arg(host).arg(port);
}

QString ShowWebAccess::bindHost() const
{
    if (!m_network)
        return QStringLiteral("127.0.0.1");
    if (m_reach == AllNetworks)
        return QStringLiteral("0.0.0.0");
    // The show network's address on this computer (the pick, when it is one).
    return showNetworkHost();
}

void ShowWebAccess::reset()
{
    if (!m_enabled && m_port == DefaultPort && !m_network && !m_login && m_reach == AllNetworks
        && m_phoneAddress.isEmpty())
        return;
    m_enabled = false;
    m_port = DefaultPort;
    m_network = false;
    m_login = false;
    m_reach = AllNetworks;
    m_phoneAddress.clear();
    emit settingsChanged();
}

void ShowWebAccess::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != nullptr);
    // A new show's settings: nothing, so the file is what it was before.
    if (!m_enabled && m_port == DefaultPort && !m_network && !m_login && m_reach == AllNetworks
        && m_phoneAddress.isEmpty())
        return;

    doc->writeStartElement(KXMLQLCWebAccess);
    doc->writeAttribute(KXMLWebAccessEnabled, m_enabled ? QStringLiteral("1") : QStringLiteral("0"));
    doc->writeAttribute(KXMLWebAccessPort, QString::number(m_port));
    if (m_network)
        doc->writeAttribute(KXMLWebAccessNetwork, QStringLiteral("1"));
    if (m_login)
        doc->writeAttribute(KXMLWebAccessLogin, QStringLiteral("1"));
    if (m_reach == ShowNetworkOnly)
        doc->writeAttribute(KXMLWebAccessReach, QStringLiteral("Show"));
    if (!m_phoneAddress.isEmpty())
        doc->writeAttribute(KXMLWebAccessPhone, m_phoneAddress);
    doc->writeEndElement();
}

void ShowWebAccess::loadXML(QXmlStreamReader &root)
{
    const QXmlStreamAttributes attrs = root.attributes();
    bool ok = false;
    const int port = attrs.value(KXMLWebAccessPort).toInt(&ok);

    m_enabled = attrs.value(KXMLWebAccessEnabled) == QLatin1String("1");
    m_port = (ok && port >= 1 && port <= 65535) ? port : DefaultPort;
    m_network = attrs.value(KXMLWebAccessNetwork) == QLatin1String("1");
    m_login = attrs.value(KXMLWebAccessLogin) == QLatin1String("1");
    m_reach = attrs.value(KXMLWebAccessReach) == QLatin1String("Show") ? ShowNetworkOnly : AllNetworks;
    m_phoneAddress = attrs.value(KXMLWebAccessPhone).toString();
    root.skipCurrentElement();

    // Loading doesn't modify the show.
    emit settingsChanged();
}

void ShowWebAccess::setStatus(State state, const QString &url, const QString &message)
{
    if (state == m_state && url == m_url && message == m_message)
        return;
    m_state = state;
    m_url = url;
    m_message = message;
    emit statusChanged();
}

void ShowWebAccess::setRunClients(int count)
{
    count = qMax(0, count);
    if (count == m_runClients)
        return;
    m_runClients = count;
    emit statusChanged();
}
