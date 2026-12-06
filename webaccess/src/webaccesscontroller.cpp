/*
  Q Light Controller Plus
  webaccesscontroller.cpp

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

#include <QTimer>
#include <QDebug>
#include <QElapsedTimer>

#include "webaccesscontroller.h"
#include "showwebaccess.h"
#include "webaccess.h"
#include "networkroute.h"
#include "doc.h"

WebAccessController::WebAccessController(Doc *doc, VirtualConsole *vc, SimpleDesk *sd, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_vc(vc)
    , m_sd(sd)
{
    Q_ASSERT(m_doc != nullptr);
    connect(m_doc->webAccess(), &ShowWebAccess::settingsChanged, this, &WebAccessController::scheduleApply);
    connect(m_doc, &Doc::loaded, this, &WebAccessController::scheduleApply);
    connect(m_doc, &Doc::cleared, this, &WebAccessController::scheduleApply);
    // The show network coming and going (no signal for it on every OS: a look).
    m_networkCheck = new QTimer(this);
    m_networkCheck->setInterval(2000);
    connect(m_networkCheck, &QTimer::timeout, this, &WebAccessController::checkNetworks);
    m_networkCheck->start();
    // The show that is open already (app.startup() loads it before us).
    scheduleApply();
}

void WebAccessController::setNetworkCheckInterval(int ms)
{
    m_networkCheck->start(qMax(10, ms));
}

/* Milliseconds on a clock that only goes forward. */
static qint64 monoMs()
{
    static QElapsedTimer clock;
    if (!clock.isValid())
        clock.start();
    return clock.elapsed();
}

bool WebAccessController::phoneHeldLately()
{
    if (m_server != nullptr && m_server->phoneHoldsOrArms())
        m_phoneHeldAt = monoMs();
    return m_phoneHeldAt >= 0 && monoMs() - m_phoneHeldAt < m_holdQuietMs;
}

QList<QPair<QHostAddress, int>> WebAccessController::peerNetworksFor(const QHostAddress &bind) const
{
    QList<QPair<QHostAddress, int>> nets;
    if (bind.isNull() || bind.isLoopback() || bind == QHostAddress(QHostAddress::AnyIPv4))
        return nets;
    const ShowWebAccess *show = m_doc->webAccess();
    QStringList served = show->showNetworks();
    // The crew network too while it listens there (its pages: phone pages only, WebAccess).
    if (!show->usableCrewHost().isEmpty() && !served.contains(show->crewNetwork()))
        served << show->crewNetwork();
    for (const QString &net : std::as_const(served))
    {
        const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(net);
        if (subnet.second >= 0)
            nets << subnet;
    }
    return nets;
}

QList<QHostAddress> WebAccessController::listenAddresses(const QHostAddress &bind, const QHostAddress &crew)
{
    QList<QHostAddress> on { bind };
    // On one network's address only: this computer keeps 127.0.0.1 too, and the crew network's address.
    if (!bind.isLoopback() && bind != QHostAddress(QHostAddress::AnyIPv4) && !bind.isNull())
    {
        on << QHostAddress(QHostAddress::LocalHost);
        if (!crew.isNull())
            on << crew;
    }
    return on;
}

void WebAccessController::refreshPhoneOnly()
{
    if (m_server == nullptr || m_commandLine)
        return;
    setFilters(m_server, m_server->peerNetworks());
}

void WebAccessController::setFilters(WebAccess *server, const QList<QPair<QHostAddress, int>> &peers)
{
    const ShowWebAccess *show = m_doc->webAccess();
    QList<QPair<QHostAddress, int>> phoneOnly;
    QList<QPair<QHostAddress, int>> exempt;
    const QString crew = show->phoneOnlyNetwork();
    if (!crew.isEmpty())
    {
        phoneOnly << QHostAddress::parseSubnet(crew);
        // Never the show networks' pages nor this computer's own addresses: they keep every page.
        for (const QString &net : show->showNetworks())
        {
            const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet(net);
            if (subnet.second >= 0)
                exempt << subnet;
        }
        // Read at each look (every 2 s): after a DHCP change, this computer's new
        // address is a phone for up to one look. Left so: it only narrows.
        for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
            if (a.ip.protocol() == QAbstractSocket::IPv4Protocol)
                exempt << qMakePair(a.ip, 32);
    }
    // One call, phone-only first: never a moment where a crew page is served the console's.
    server->setPeerNetworks(peers, phoneOnly, exempt);
}

void WebAccessController::refreshPeerNetworks()
{
    if (m_server == nullptr || m_commandLine)
        return;
    const QList<QPair<QHostAddress, int>> nets = peerNetworksFor(m_bind);
    /* None left (the rig network cleared) while it still listens on one
       address: the filter it has is kept -- never "anyone" -- until apply()
       stops or moves it. */
    if (nets.isEmpty() || nets == m_server->peerNetworks())
        return;
    setFilters(m_server, nets);
    const int dropped = m_server->dropConnectionsNotOn(listenAddresses(m_bind, m_crewBind));
    if (dropped > 0)
        qInfo().noquote() << "Web access: the show networks changed;"
                          << QStringLiteral("%1 page(s) from another network closed").arg(dropped);
}

/* Listening on @p to reaches more than on @p from: every network instead of
   one address, or any network instead of this computer only. */
static bool wider(const QHostAddress &from, const QHostAddress &to)
{
    const QHostAddress any(QHostAddress::AnyIPv4);
    if (from == any)
        return false;
    if (to == any)
        return true;
    return from.isLoopback() && !to.isLoopback();
}

void WebAccessController::checkNetworks()
{
    // A phone's hold or arm seen on every look, whatever else this look does.
    (void)phoneHeldLately();
    // The crew network coming or going: said on the Crew and Hazards tabs.
    m_doc->webAccess()->checkCrewNetwork();
    if (m_commandLine || m_pending || m_doc->loadStatus() == Doc::Loading)
        return;
    const ShowWebAccess *show = m_doc->webAccess();
    if (!show->isEnabled())
    {
        m_widenSeen = 0;
        return;
    }
    const QString host = show->bindHost();
    if (m_server == nullptr)
    {
        /* Not running though asked for: the show network only and no address
           there (started once there is one), or a start that failed (the
           port held, a re-bind's restart refused): tried again, every other
           look so a held port is not hammered. */
        if (!m_retry || host.isEmpty())
            return;
        if (m_waitingForShowNetwork || ++m_retryTicks >= 2)
        {
            m_retryTicks = 0;
            scheduleApply();
        }
        return;
    }
    /* Show network only and the address gone (a cable out, a DHCP renew):
       left listening where it was, never wider; it comes back on its own. */
    if (host.isEmpty() || QHostAddress(host) == m_bind)
    {
        m_widenSeen = 0;
        // The crew network's address came or went: listened on too, or no longer (phone pages only).
        const QHostAddress crew(show->crewListenHost());
        /* A crew address it could not have (held, not yet up) is tried again every few looks, not every
           look: the network's own coming and going at once. */
        if (!host.isEmpty() && crew != m_crewBind && (crew.isNull() || !m_crewBind.isNull() || ++m_crewRetryTicks >= 3))
        {
            m_crewRetryTicks = 0;
            scheduleApply();
            return;
        }
        refreshPeerNetworks();
        refreshPhoneOnly();
        return;
    }
    /* Narrower (the show network came): at once. Wider (it went, Auto, or a
       setting asked): only when two checks running say so, so a blip of the
       show network's link does not open it to every network. */
    if (wider(m_bind, QHostAddress(host)))
    {
        /* Never while a spotter's phone holds or arms, or did a moment ago:
           their Wi-Fi went with the show network (apply() says so). */
        if (phoneHeldLately())
        {
            m_widenSeen = 0;
            scheduleApply();
            return;
        }
        if (++m_widenSeen < 2)
            return;
        m_widenConfirmed = true;
    }
    m_widenSeen = 0;
    scheduleApply();
}

WebAccessController::~WebAccessController()
{
    delete m_server;
    m_server = nullptr;
}

void WebAccessController::setCommandLine(int port, bool auth, const QString &passwdFile,
                                         const QHostAddress &bindAddress)
{
    m_commandLine = true;
    stop();
    start(port, auth, passwdFile, bindAddress);
}

void WebAccessController::scheduleApply()
{
    if (m_pending)
        return;
    m_pending = true;
    QTimer::singleShot(0, this, [this]() {
        m_pending = false;
        apply();
    });
}

void WebAccessController::apply()
{
    ShowWebAccess *show = m_doc->webAccess();
    /* Two looks running asked for a widening: good for this apply() only,
       whatever it does (a confirmation left over would widen a later one
       with no look at all). */
    const bool confirmed = m_widenConfirmed;
    m_widenConfirmed = false;

    if (m_commandLine)
    {
        if (m_server != nullptr)
            show->setStatus(ShowWebAccess::CommandLine, m_server->url(),
                            tr("Started from the command line (-w); this show's setting is used "
                               "when qlcconsole starts without it."));
        return;
    }

    // Mid-load: the show's own setting comes with Doc::loaded().
    if (m_doc->loadStatus() == Doc::Loading)
        return;

    if (m_loadedFromWeb)
    {
        /* A show loaded through the web page: whoever loaded it keeps the
           page they are on, whatever the new show says. */
        m_loadedFromWeb = false;
        if (m_server != nullptr)
        {
            show->setStatus(ShowWebAccess::Running, m_server->url(),
                            tr("Kept running: this show was loaded through the web page."));
            return;
        }
    }

    if (!show->isEnabled())
    {
        stop();
        m_retry = false;
        show->setStatus(ShowWebAccess::Off, QString());
        return;
    }

    /* Where it listens (ShowWebAccess::bindHost(): this computer only,
       every network, or the show network's address only). */
    const QString host = show->bindHost();
    const QHostAddress bind(host);
    /* Wider than it listens now -- whatever asked (the show network gone, a
       setting, a show loaded or cleared) -- only once two looks running
       still want it (checkNetworks()), and never while a spotter's phone
       holds or arms or did a moment ago: it keeps listening where it is. */
    if (m_server != nullptr && !host.isEmpty() && wider(m_bind, bind))
    {
        if (phoneHeldLately())
        {
            qInfo().noquote() << "Web access: wider (" << host << ") asked; not while a spotter's phone holds";
            show->setStatus(ShowWebAccess::Running, m_server->url(),
                            tr("Not reachable from every network yet: a spotter's phone held or armed in the "
                               "last %n second(s). It stays where it is until then.", "", m_holdQuietMs / 1000));
            return;
        }
        if (!confirmed)
        {
            qInfo().noquote() << "Web access: wider (" << host << ") asked; waiting for two network checks";
            show->setStatus(ShowWebAccess::Running, m_server->url());
            return;
        }
    }
    m_widenSeen = 0;
    m_waitingForShowNetwork = host.isEmpty();
    if (host.isEmpty())
    {
        stop();
        m_retry = true;
        show->setStatus(ShowWebAccess::Failed, QString(),
                        tr("Show network only: this computer has no address on the show network (%1). "
                           "Join it, or reach it from all networks.")
                            .arg(show->showNetworks().isEmpty() ? tr("none set") : show->showNetworks().join(QStringLiteral(", "))));
        return;
    }
    if (m_server != nullptr && m_port == show->port() && m_auth == show->login() && m_passwdFile.isEmpty())
    {
        if (m_bind == bind && m_crewBind == QHostAddress(show->crewListenHost()))
        {
            refreshPeerNetworks();
            refreshPhoneOnly();
            show->setStatus(ShowWebAccess::Running, m_server->url());
            return;
        }
        // Only where it listens changed: the same server, its pages kept where they still may be.
        if (rebind(bind))
            return;
    }

    stop();
    start(show->port(), show->login(), QString(), bind);
}

bool WebAccessController::rebind(const QHostAddress &bind)
{
    const bool any = bind == QHostAddress(QHostAddress::AnyIPv4);
    QHostAddress crew(m_doc->webAccess()->crewListenHost());
    QList<QHostAddress> on = listenAddresses(bind, crew);
    qInfo().noquote() << "Web access: re-binding in place from" << m_bind.toString() << "to" << bind.toString();
    // Who may be served, before it listens there (a page from elsewhere is closed as it comes).
    setFilters(m_server, peerNetworksFor(bind));
    if (!m_server->relisten(on))
    {
        /* The crew network's address alone not had: the rest as it was, its pages kept, and the crew
           address tried again on a later look (never a restart for it). */
        bool without = false;
        if (!crew.isNull())
        {
            qWarning().noquote() << "Web access could not listen on the crew network's" << crew.toString();
            crew = QHostAddress();
            on = listenAddresses(bind, crew);
            without = m_server->relisten(on);
        }
        if (!without)
        {
            qWarning().noquote() << "Web access could not move to" << bind.toString() << "in place: restarting it";
            return false;
        }
    }
    m_bind = bind;
    m_crewBind = crew;
    // Narrower: a page that came in on an address it no longer listens on goes (let go of at once).
    const int dropped = any ? 0 : m_server->dropConnectionsNotOn(on);
    qInfo().noquote() << "Web access now listens on" << bind.toString()
                      << (dropped > 0 ? QStringLiteral("(%1 page(s) from another network closed)").arg(dropped)
                                      : QString());
    m_doc->webAccess()->setStatus(ShowWebAccess::Running, m_server->url(),
                                  dropped > 0 ? tr("%n page(s) from another network were closed: they join again "
                                                   "on the show network.", "", dropped)
                                              : QString());
    return true;
}

void WebAccessController::stop()
{
    m_widenConfirmed = false;
    m_widenSeen = 0;
    if (m_server == nullptr)
        return;
    // Never from inside the server's own slot: apply() runs from a timer.
    delete m_server;
    m_server = nullptr;
    m_port = 0;
}

void WebAccessController::start(int port, bool auth, const QString &passwdFile, const QHostAddress &bind)
{
    ShowWebAccess *show = m_doc->webAccess();
    WebAccess *web = new WebAccess(m_doc, m_vc, m_sd, port, auth, passwdFile, bind);
    if (web->listenPort() == 0)
    {
        delete web;
        const int p = port ? port : ShowWebAccess::DefaultPort;
        // Tried again on the network checks (not from the command line: -w is told once).
        m_retry = !m_commandLine;
        m_retryTicks = 0;
        const QString again = m_commandLine ? QString() : QLatin1Char(' ') + tr("Trying again every few seconds.");
        show->setStatus(ShowWebAccess::Failed, QString(),
                        (bind.isNull() || bind.isLoopback() || bind == QHostAddress(QHostAddress::AnyIPv4)
                         ? tr("Port %1 is in use by another program (another qlcconsole or QLC+?). "
                              "Pick another port.").arg(p)
                         : tr("Could not listen on %1 port %2: the address isn't this computer's, "
                              "or the port is in use.").arg(bind.toString()).arg(p))
                            + again);
        return;
    }
    m_retry = false;
    // Pages only from the show networks when it listens on one address there.
    if (!m_commandLine)
        setFilters(web, peerNetworksFor(bind));

    // On one network's address only: this computer keeps 127.0.0.1 too, and the crew network's address.
    const QHostAddress crew = m_commandLine ? QHostAddress() : QHostAddress(show->crewListenHost());
    // Kept only when it listens there: a crew address it could not have is tried again on the next look.
    QHostAddress crewBound;
    if (!bind.isLoopback() && bind != QHostAddress(QHostAddress::AnyIPv4) && !bind.isNull())
    {
        web->listenAlso(QHostAddress(QHostAddress::LocalHost));
        if (!crew.isNull())
        {
            if (web->listenAlso(crew))
                crewBound = crew;
            else
                qWarning().noquote() << "Web access could not listen on the crew network's" << crew.toString();
        }
    }
    m_server = web;
    m_crewBind = crewBound;
    m_port = port;
    m_auth = auth;
    m_passwdFile = passwdFile;
    m_bind = bind;

    connect(web, &WebAccess::toggleDocMode, this, &WebAccessController::toggleDocMode);
    connect(web, &WebAccess::loadProject, this, [this](const QString &xml) {
        m_loadedFromWeb = true;
        emit loadProject(xml);
    });
    connect(web, &WebAccess::storeAutostartProject, this, &WebAccessController::storeAutostartProject);

    show->setStatus(m_commandLine ? ShowWebAccess::CommandLine : ShowWebAccess::Running, web->url(),
                    m_commandLine ? tr("Started from the command line (-w); this show's setting is "
                                       "used when qlcconsole starts without it.")
                                  : QString());
}
