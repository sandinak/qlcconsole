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
#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "crewcalls.h"
#include "networkroute.h"
#include "doc.h"

#define KXMLWebAccessEnabled QStringLiteral("Enabled")
#define KXMLWebAccessPort    QStringLiteral("Port")
#define KXMLWebAccessNetwork QStringLiteral("Network")
#define KXMLWebAccessLogin   QStringLiteral("Login")
#define KXMLWebAccessReach   QStringLiteral("Reach")
#define KXMLWebAccessPhone   QStringLiteral("PhoneAddress")
#define KXMLWebAccessCrewNetwork QStringLiteral("CrewNetwork")

ShowWebAccess::ShowWebAccess(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    /* A show built at home with phones on and All networks: at the venue it
       answers on the show network only (security review of Q437). */
    if (m_doc != nullptr)
        connect(m_doc, &Doc::loaded, this, [this]() { followPhones(true); });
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

void ShowWebAccess::turnOnForPhones()
{
    setEnabled(true);
    setNetwork(true);
    // A show that chose the show network only keeps it: never made wider.
    if (m_reach != ShowNetworkOnly)
        setReach(ShowNetworkWhenThere);
}

bool ShowWebAccess::followPhones(bool loading)
{
    if (!m_network || m_reach != AllNetworks || !phonesOn())
        return false;
    if (loading)
    {
        // Opening a show changes nothing the user did: not marked modified.
        m_reach = ShowNetworkWhenThere;
        emit settingsChanged();
    }
    else
    {
        setReach(ShowNetworkWhenThere);
    }
    emit notice(tr("Phones are on: web access now answers only on the show network when there."));
    return true;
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

/* An address a phone can use: IPv4, not loopback, link-local (169.254), a
   VPN or other tunnel, or a /32 (point-to-point). */
static bool usableAddress(const NetworkRoute::LocalAddress &a)
{
    return a.ip.protocol() == QAbstractSocket::IPv4Protocol && !a.ip.isLoopback() && !a.ip.isLinkLocal()
           && !a.tunnel && a.prefix != 32;
}

QStringList ShowWebAccess::showNetworkAddresses() const
{
    QStringList out;
    if (showNetworks().isEmpty())
        return out;
    if (!s_testAddresses.isEmpty())
    {
        for (const QString &ip : std::as_const(s_testAddresses))
            if (onShowNetwork(ip) && !out.contains(ip))
                out << ip;
        return out;
    }
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        const QString ip = a.ip.toString();
        if (usableAddress(a) && onShowNetwork(ip) && !out.contains(ip))
            out << ip;
    }
    return out;
}

QString ShowWebAccess::showNetworkHost() const
{
    const QStringList onShow = showNetworkAddresses();
    if (!m_phoneAddress.isEmpty() && onShow.contains(m_phoneAddress))
        return m_phoneAddress;
    return onShow.value(0);
}

QString ShowWebAccess::showNetworkOf(const QString &ip) const
{
    const QHostAddress a(ip);
    for (const QString &net : showNetworks())
    {
        const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(net);
        if (subnet.second >= 0 && a.isInSubnet(subnet))
            return net;
    }
    return ip;
}

bool ShowWebAccess::showNetworkOnlyNow() const
{
    if (!m_network)
        return false;
    if (m_reach == ShowNetworkOnly)
        return true;
    // The show network's address, or the crew network's alone: never every network.
    return m_reach == ShowNetworkWhenThere && bindHost() != QLatin1String("0.0.0.0");
}

bool ShowWebAccess::testingOnAllNetworks() const
{
    return m_network && m_reach == ShowNetworkWhenThere && bindHost() == QLatin1String("0.0.0.0");
}

QString ShowWebAccess::reachSentence() const
{
    if (!m_network)
        return tr("Reachable from this computer only.");
    if (m_reach == AllNetworks)
        return tr("Reachable from every network this computer is on.");
    const QString host = showNetworkHost();
    if (!host.isEmpty())
    {
        const QString only = tr("Reachable from the show network only (%1).").arg(showNetworkOf(host));
        if (crewListenHost().isEmpty())
            return only;
        return only + QLatin1Char(' ')
               + tr("The crew and spotter pages also from the crew network (%1).").arg(m_crewNetwork);
    }
    if (!usableCrewHost().isEmpty())
        return tr("Reachable from the crew network only (%1), for the crew and spotter pages.").arg(m_crewNetwork);
    if (m_reach == ShowNetworkOnly)
    {
        const QStringList nets = showNetworks();
        return tr("Show network only, and this computer has no address on it (%1): not reachable from "
                  "the network.").arg(nets.isEmpty() ? tr("none set") : nets.join(QStringLiteral(", ")));
    }
    return tr("No show network: reachable from every network, for testing.");
}

bool ShowWebAccess::phonesOn() const
{
    if (m_doc == nullptr)
        return false;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const CrewCalls *crew = m_doc->crewCalls();
    return (k != nullptr && k->spotterPhones()) || (crew != nullptr && !crew->isEmpty());
}

bool ShowWebAccess::phoneHostOffShowNetwork() const
{
    // A crew network set: the phones' own network, picked on purpose.
    if (!m_crewNetwork.isEmpty() || showNetworks().isEmpty())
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
        if (!usableAddress(a))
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
    // The phones go where it listens: the show network's address when only there.
    if (m_network && m_reach != AllNetworks)
    {
        const QString show = showNetworkHost();
        if (m_reach == ShowNetworkOnly || !show.isEmpty())
            return show;
    }
    const QStringList usable = usableAddresses();
    if (!m_phoneAddress.isEmpty() && usable.contains(m_phoneAddress))
        return m_phoneAddress;
    return usable.value(0);
}

QString ShowWebAccess::phoneBaseUrl() const
{
    const QString host = qrHost();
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
    const QString show = showNetworkHost();
    if (!show.isEmpty())
        return show;
    // None, but the crew network is here: there (its phone pages), never every network.
    const QString crew = usableCrewHost();
    if (!crew.isEmpty())
        return crew;
    // Auto without either: every network, for testing (board Q437).
    if (m_reach == ShowNetworkWhenThere)
        return QStringLiteral("0.0.0.0");
    return show;
}

QString ShowWebAccess::canonicalNetwork(const QString &cidr)
{
    const QString text = cidr.trimmed();
    if (!text.contains(QLatin1Char('/')))
        return QString();
    const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(text);
    if (subnet.first.protocol() != QAbstractSocket::IPv4Protocol || subnet.second < 1 || subnet.second > 31)
        return QString();
    return NetworkRoute::networkOf(subnet.first, subnet.second);
}

bool ShowWebAccess::setCrewNetwork(const QString &cidr)
{
    const QString net = canonicalNetwork(cidr);
    if (net.isEmpty() && !cidr.trimmed().isEmpty())
        return false;
    // One that overlaps a show network would make the operator's own pages phone pages: refused.
    if (!showNetworkOverlapping(net).isEmpty())
        return false;
    if (net == m_crewNetwork)
        return true;
    m_crewNetwork = net;
    m_crewSeen = crewState();
    changed();
    return true;
}

QString ShowWebAccess::showNetworkOverlapping(const QString &cidr) const
{
    const QPair<QHostAddress, int> crew = QHostAddress::parseSubnet(cidr);
    if (cidr.isEmpty() || crew.second < 0)
        return QString();
    for (const QString &net : showNetworks())
    {
        const QPair<QHostAddress, int> show = QHostAddress::parseSubnet(net);
        // Any overlap, either way round or equal: a crew phone inside a show
        // network would be exempt (full access) while the UI said phones-only,
        // and a show network inside the crew network would lose its pages.
        if (show.second >= 0 && (show.first.isInSubnet(crew) || crew.first.isInSubnet(show)))
            return net;
    }
    return QString();
}

QString ShowWebAccess::crewNetworkConflict() const
{
    return showNetworkOverlapping(m_crewNetwork);
}

QString ShowWebAccess::usableCrewHost() const
{
    return crewNetworkConflict().isEmpty() ? crewNetworkHost() : QString();
}

int ShowWebAccess::crewState() const
{
    if (!crewNetworkConflict().isEmpty())
        return 2;
    return crewNetworkHost().isEmpty() ? 0 : 1;
}

QList<ShowWebAccess::Interface> ShowWebAccess::networkInterfaces()
{
    QList<Interface> out;
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        if (!usableAddress(a) || a.prefix < 1 || a.prefix > 31)
            continue;
        Interface i;
        i.name = a.iface;
        i.ip = a.ip.toString();
        i.prefix = a.prefix;
        i.network = NetworkRoute::networkOf(a.ip, a.prefix);
        out << i;
    }
    return out;
}

QString ShowWebAccess::crewNetworkHost() const
{
    if (m_crewNetwork.isEmpty())
        return QString();
    const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(m_crewNetwork);
    if (subnet.second < 0)
        return QString();
    // Whichever interface of this computer is on that subnet, whatever its name.
    if (!s_testAddresses.isEmpty())
    {
        for (const QString &ip : std::as_const(s_testAddresses))
            if (QHostAddress(ip).isInSubnet(subnet))
                return ip;
        return QString();
    }
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
        if (usableAddress(a) && a.ip.isInSubnet(subnet))
            return a.ip.toString();
    return QString();
}

bool ShowWebAccess::crewNetworkMissing() const
{
    return !m_crewNetwork.isEmpty() && crewNetworkHost().isEmpty();
}

QString ShowWebAccess::crewNetworkSentence() const
{
    if (m_crewNetwork.isEmpty())
        return QString();
    const QString inside = crewNetworkConflict();
    if (!inside.isEmpty())
        return tr("The crew network %1 overlaps the show network %2: the console's own pages would become "
                  "phone pages, so it is not used and no QR is shown. Pick another network, or Automatic to use the show network.")
            .arg(m_crewNetwork, inside);
    const QString host = crewNetworkHost();
    if (host.isEmpty())
        return tr("The crew network %1 is not on this computer: phones cannot reach their pages, and no QR is "
                  "shown.").arg(m_crewNetwork);
    return tr("Phones' network: %1, at this computer's %2. A phone there gets the crew and spotter pages only.")
        .arg(m_crewNetwork, host);
}

QString ShowWebAccess::crewNoQrReason() const
{
    if (!crewNetworkUnusable())
        return QString();
    if (!crewNetworkConflict().isEmpty())
        return tr("No QR: the crew network %1 overlaps the show network %2.").arg(m_crewNetwork, crewNetworkConflict());
    return tr("No QR: the crew network %1 is not on this computer.").arg(m_crewNetwork);
}

QString ShowWebAccess::crewListenHost() const
{
    if (!m_network)
        return QString();
    const QString crew = usableCrewHost();
    if (crew.isEmpty())
        return QString();
    const QString bind = bindHost();
    if (bind.isEmpty() || bind == QLatin1String("0.0.0.0") || bind == QLatin1String("127.0.0.1") || bind == crew)
        return QString();
    return crew;
}

QString ShowWebAccess::phoneOnlyNetwork() const
{
    if (m_crewNetwork.isEmpty() || !crewNetworkConflict().isEmpty())
        return QString();
    return m_crewNetwork;
}

QString ShowWebAccess::qrHost() const
{
    return m_crewNetwork.isEmpty() ? phoneHost() : usableCrewHost();
}

void ShowWebAccess::checkCrewNetwork()
{
    const int state = crewState();
    if (state == m_crewSeen)
        return;
    m_crewSeen = state;
    emit statusChanged();
}

QString ShowWebAccess::everyPhoneSentence() const
{
    // Falling back to every network means no crew network is in use here (bindHost() would be on it).
    if (!testingOnAllNetworks())
        return QString();
    return tr("Until this computer is on the show network, every phone on any network gets every page, the "
              "console's too. Pick a phones' network in Settings ▸ Web Pages to keep the crew's phones to their pages.");
}

void ShowWebAccess::setCrewPinAlert(const QString &text)
{
    if (text == m_crewPinAlert)
        return;
    m_crewPinAlert = text;
    emit statusChanged();
    if (!text.isEmpty())
        emit notice(text);
}

void ShowWebAccess::reset()
{
    if (!m_enabled && m_port == DefaultPort && !m_network && !m_login && m_reach == AllNetworks
        && m_phoneAddress.isEmpty() && m_crewNetwork.isEmpty())
        return;
    m_enabled = false;
    m_port = DefaultPort;
    m_network = false;
    m_login = false;
    m_reach = AllNetworks;
    m_phoneAddress.clear();
    m_crewNetwork.clear();
    m_crewSeen = 0;
    emit settingsChanged();
}

void ShowWebAccess::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != nullptr);
    // A new show's settings: nothing, so the file is what it was before.
    if (!m_enabled && m_port == DefaultPort && !m_network && !m_login && m_reach == AllNetworks
        && m_phoneAddress.isEmpty() && m_crewNetwork.isEmpty())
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
    else if (m_reach == ShowNetworkWhenThere)
        doc->writeAttribute(KXMLWebAccessReach, QStringLiteral("Auto"));
    if (!m_phoneAddress.isEmpty())
        doc->writeAttribute(KXMLWebAccessPhone, m_phoneAddress);
    if (!m_crewNetwork.isEmpty())
        doc->writeAttribute(KXMLWebAccessCrewNetwork, m_crewNetwork);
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
    // Unknown (a later build's): all networks, as a build before Reach read it.
    const QStringView reach = attrs.value(KXMLWebAccessReach);
    m_reach = reach == QLatin1String("Show") ? ShowNetworkOnly
              : reach == QLatin1String("Auto") ? ShowNetworkWhenThere : AllNetworks;
    m_phoneAddress = attrs.value(KXMLWebAccessPhone).toString();
    // A subnet, matched to whichever interface of this computer is on it.
    m_crewNetwork = canonicalNetwork(attrs.value(KXMLWebAccessCrewNetwork).toString());
    m_crewSeen = crewState();
    root.skipCurrentElement();

    // Loading doesn't modify the show.
    emit settingsChanged();
}

void ShowWebAccess::setStatus(State state, const QString &url, const QString &message)
{
    if (state == m_state && url == m_url && message == m_message)
    {
        checkFallbackNotice();
        return;
    }
    m_state = state;
    m_url = url;
    m_message = message;
    emit statusChanged();
    checkFallbackNotice();
}

void ShowWebAccess::checkFallbackNotice()
{
    const bool fallback = m_state == Running && m_enabled && testingOnAllNetworks() && phonesOn();
    if (!fallback)
    {
        m_fallbackSaid = false;
        return;
    }
    if (m_fallbackSaid)
        return;
    m_fallbackSaid = true;
    emit notice(tr("No show network: phones and crew pages are reachable from every network, for "
                           "testing. Once this computer joins the show network they answer only there."));
}

void ShowWebAccess::setRunClients(int count)
{
    count = qMax(0, count);
    if (count == m_runClients)
        return;
    m_runClients = count;
    emit statusChanged();
}

void ShowWebAccess::setFocusClients(int count)
{
    count = qMax(0, count);
    if (count == m_focusClients)
        return;
    m_focusClients = count;
    emit statusChanged();
}
