/*
  Q Light Controller Plus
  showwebaccess.h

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

#ifndef SHOWWEBACCESS_H
#define SHOWWEBACCESS_H

#include <QObject>
#include <QString>
#include <QStringList>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCWebAccess QStringLiteral("WebAccess")

/**
 * The show's web access: whether opening it starts the web server (the
 * Virtual Console, Simple Desk and Configuration pages in a browser), on
 * which port, for whom (this computer only, or the network) and whether
 * users log in. Saved with the show as <WebAccess>, only when it differs
 * from a new show's (off, port 9999, this computer, no logins), so a show
 * that never had it saves as before. QLC+ 4 skips the element.
 *
 * The server itself is in the webaccess library (WebAccessController),
 * which follows settingsChanged() and reports back through setStatus():
 * the engine neither links Qt Network nor knows the server.
 */
class QLC_ENGINE_EXPORT ShowWebAccess final : public QObject
{
    Q_OBJECT

public:
    explicit ShowWebAccess(Doc *doc);

    static const int DefaultPort = 9999;

    bool isEnabled() const { return m_enabled; }
    int port() const { return m_port; }
    /** True: listen on every network (tablets); false: this computer only. */
    bool network() const { return m_network; }
    /** True: users log in (accounts in web_passwd, as with -wa). */
    bool login() const { return m_login; }

    /** Each marks the show modified and emits settingsChanged() when it
     *  changes something. A port outside 1-65535 is ignored. */
    void setEnabled(bool on);
    void setPort(int port);
    void setNetwork(bool on);
    void setLogin(bool on);

    /** Reachable from the network: from every network this computer is on,
     *  or only from the show network (the rig networks of Connections ▸
     *  Devices; the server listens on this computer's address there, and
     *  on 127.0.0.1). Saved with the show.
     *
     *  ShowNetworkWhenThere ("Auto", board Q437): the show network only
     *  whenever this computer has an address on it, every network only
     *  while it has none (testing at home). The server follows the
     *  computer's networks as they come and go (WebAccessController). What
     *  Phones (Hazards) and crew stations turn on. Saved as Reach="Auto",
     *  which a build without it reads as AllNetworks. */
    enum Reach { AllNetworks = 0, ShowNetworkOnly, ShowNetworkWhenThere };
    Reach reach() const { return m_reach; }
    void setReach(Reach reach);

    /** Phones (Hazards) and crew stations: web access on, reachable from
     *  the network, ShowNetworkWhenThere -- except that a show set to
     *  ShowNetworkOnly keeps it (never made wider). */
    void turnOnForPhones();
    /** A show whose phones are on (phonesOn()) and that is reachable from
     *  All networks moves to ShowNetworkWhenThere, and says so once
     *  (notice()): run when a show loads (it is not marked modified then)
     *  and on the Hazards or Crew tab's Apply. ShowNetworkOnly is never
     *  touched. True when it moved. */
    bool followPhones(bool loading = false);

    /** Listening on the show network only, now: ShowNetworkOnly, or
     *  ShowNetworkWhenThere with an address on the show network. */
    bool showNetworkOnlyNow() const;
    /** ShowNetworkWhenThere without an address on the show network: every
     *  network, for testing. */
    bool testingOnAllNetworks() const;
    /** The reach in one plain sentence, for the Hazards and Crew tabs and
     *  the Connections status: "Reachable from the show network only
     *  (172.18.2.0/24)." or "No show network: reachable from every network,
     *  for testing." */
    QString reachSentence() const;
    /** Phones are on: Hazards ▸ Spotters use their phones, or a crew
     *  station in the show. */
    bool phonesOn() const;

    /** The address a phone is sent to (the QR code), picked by hand and
     *  saved with the show; empty: the first of usableAddresses(). */
    QString phoneAddress() const { return m_phoneAddress; }
    void setPhoneAddress(const QString &address);

    /** The show network(s): the rig networks set in Connections, else the
     *  networks the show's patches use ("172.18.2.0/24"). */
    QStringList showNetworks() const;
    /** This computer's IPv4 addresses a phone can reach, best first: those
     *  on the show network, then the one the default route leaves by, then
     *  the rest. Never loopback, link-local (169.254), a VPN or other
     *  tunnel, or a /32 (point-to-point) address. */
    QStringList usableAddresses() const;
    /** The address the phones' address and QR use: the pick when it is
     *  still usable, else the first usable one; empty: none. */
    QString phoneHost() const;
    /** Whether @p ip is inside a show network */
    bool onShowNetwork(const QString &ip) const;
    /** This computer's address on the show network (the pick when it is
     *  one); empty when it has none or no show network is known */
    QString showNetworkHost() const;
    /** The phones' address is NOT on the show network although one is
     *  known: the QRs would send a phone to another network (the house
     *  Wi-Fi). False when no show network is known (nothing to judge by). */
    bool phoneHostOffShowNetwork() const;
    /** Tests only: pin this computer's addresses (and the show networks)
     *  so a test does not depend on the host it runs on. Empty list: the
     *  real ones. */
    static void setTestNetworks(const QStringList &addresses, const QStringList &showNetworks);
    /** The address a spotter's or crew phone opens, "http://172.18.2.10:9999":
     *  the qrHost() (the crew network's when one is set, else phoneHost():
     *  on the show network first) and the port the server runs on (-w's
     *  when it ran from the command line), else the setting's. Empty: this
     *  computer has no address a phone can reach (or is not on the crew
     *  network set). */
    QString phoneBaseUrl() const;
    /** Where the server listens (the decision, before it runs): 127.0.0.1
     *  for this computer only, 0.0.0.0 for every network, the show
     *  network's address for ShowNetworkOnly (empty: this computer has
     *  none, so it cannot start that way); for ShowNetworkWhenThere the
     *  show network's address when there is one, else 0.0.0.0. With no
     *  address on the show network but one on the crew network (either
     *  reach but All networks): the crew network's address, never every
     *  network. */
    QString bindHost() const;

    /*********************************************************************
     * The crew network (File ▸ Show Settings ▸ Crew ▸ Phones' network)
     *********************************************************************/
    /** The network the crew's and spotters' phones are on, as a subnet
     *  ("10.20.0.0/24"), saved with the show (CrewNetwork=): interface
     *  names differ between computers, a subnet does not. Empty:
     *  Automatic -- the show network when there, else every network, as
     *  before. When set and this computer is on it, the phone pages (/crew,
     *  /spotter) are reachable there and their QRs use that address: the
     *  server listens there too (beside where reach() says), and a page
     *  from the crew network gets the crew and spotter pages only. */
    QString crewNetwork() const { return m_crewNetwork; }
    /** @p cidr made canonical ("10.20.0.7/24" -> "10.20.0.0/24"); an empty
     *  one is Automatic. False (nothing changes): an invalid one, or one
     *  that overlaps a show network (showNetworkOverlapping()). */
    bool setCrewNetwork(const QString &cidr);
    /** The show network that overlaps @p cidr, either way round or equal
     *  (10.1.2.0/24 inside 10.0.0.0/8, or 10.10.10.0/24 inside a show
     *  network 10.0.0.0/8); empty when none. A crew network like that is
     *  refused, and one a show network overlaps since is not used
     *  (crewNetworkConflict()): show peers would be phones, or phones
     *  show peers with every page. */
    QString showNetworkOverlapping(const QString &cidr) const;
    /** showNetworkOverlapping() of the crew network set */
    QString crewNetworkConflict() const;
    /** crewNetworkHost(), unless the crew network overlaps a show network */
    QString usableCrewHost() const;
    /** A crew network is set and cannot be used now: not on this computer,
     *  or it overlaps a show network. No QR is drawn. */
    bool crewNetworkUnusable() const { return !m_crewNetwork.isEmpty() && usableCrewHost().isEmpty(); }
    /** The web server's alert that someone on the crew network is guessing
     *  PINs (its lockout tripped); empty when none. Not saved. Setting it
     *  emits statusChanged(), and notice() when it is new, for the footer
     *  and Show Status. */
    QString crewPinAlert() const { return m_crewPinAlert; }
    /** Said on the Crew tab while web access falls back to every network
     *  (testingOnAllNetworks(): no show network nor usable crew network
     *  here): then every
     *  phone, on any network, gets every page, the console's too. Empty
     *  otherwise. */
    QString everyPhoneSentence() const;
    void setCrewPinAlert(const QString &text);
    /** Why no QR, in a few words for a QR's caption; empty when there is one
     *  to draw (or Automatic): "No QR: the crew network 10.20.0.0/24 is not
     *  on this computer." */
    QString crewNoQrReason() const;
    /** "10.20.0.0/24" for "10.20.0.7/24"; empty when not an IPv4 subnet
     *  with a prefix of 1-31. */
    static QString canonicalNetwork(const QString &cidr);

    /** One of this computer's IPv4 interfaces a phone could reach (not
     *  loopback, link-local, a tunnel or a /32). */
    struct Interface
    {
        QString name;       //!< "en7"
        QString ip;         //!< "10.20.0.1"
        int prefix = -1;    //!< 24
        QString network;    //!< "10.20.0.0/24"
    };
    /** This computer's interfaces for the Phones' network picker, in the
     *  OS's order. */
    static QList<Interface> networkInterfaces();
    /** This computer's address on the crew network; empty when none is set
     *  or this computer has no address on it. */
    QString crewNetworkHost() const;
    /** A crew network is set and this computer has no address on it
     *  (another computer, a cable out): no QR is drawn. */
    bool crewNetworkMissing() const;
    /** In one plain sentence for the Crew and Hazards tabs; empty for
     *  Automatic. "The crew network 10.20.0.0/24 is not on this computer:
     *  phones cannot reach their pages, and no QR is shown." */
    QString crewNetworkSentence() const;
    /** Where the server listens as well, for the crew's phones: the crew
     *  network's address when the server listens on one address
     *  (bindHost()) and that is not it; empty otherwise (every network
     *  covers it, or it is the crew network's). */
    QString crewListenHost() const;
    /** The network a page from which gets the phone pages only: the crew
     *  network, unless it overlaps a show network (crewNetworkConflict():
     *  then not used at all); empty: none. */
    QString phoneOnlyNetwork() const;
    /** The address the phone pages' QRs use: the crew network's when one
     *  is set (empty while this computer is not on it), else phoneHost(). */
    QString qrHost() const;
    /** Run on every look at this computer's networks (the server's): the
     *  crew network coming or going emits statusChanged(). */
    void checkCrewNetwork();

    /** Back to a new show's settings (off). */
    void reset();

    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &root);

    /*********************************************************************
     * What the server is doing (runtime, never saved)
     *********************************************************************/
public:
    enum State
    {
        Off,            //!< not running
        Running,        //!< listening, at url()
        Failed,         //!< asked for, but could not listen (message())
        CommandLine     //!< started from the command line (-w): the show's setting waits
    };

    State state() const { return m_state; }
    /** Where it listens ("http://127.0.0.1:9999/"); empty when not running. */
    QString url() const { return m_url; }
    /** Why it isn't running, or a note about how it runs; may be empty. */
    QString message() const { return m_message; }

    /** Set by whoever runs the server; emits statusChanged() on a change. */
    void setStatus(State state, const QString &url, const QString &message = QString());

    /** How many Run clients (the phone or tablet Run page, Companion) are
     *  connected now: Assign to Control… says a Stream Deck key is set in
     *  Companion while there are some. Set by the server; emits
     *  statusChanged() on a change. */
    int runClients() const { return m_runClients; }
    void setRunClients(int count);
    /** The same for the phone focus remote's page. */
    int focusClients() const { return m_focusClients; }
    void setFocusClients(int count);

signals:
    void settingsChanged();
    void statusChanged();
    /** Something the footer should say once: it runs on every network for
     *  testing (no show network) while phones are on, each time it falls
     *  back; a show with phones on was moved off All networks. */
    void notice(const QString &text);

private:
    void changed();
    /** Usable addresses of this computer inside a show network, in the
     *  OS's order (no default-route probe: cheap enough to poll). */
    QStringList showNetworkAddresses() const;
    /** The show network ("172.18.2.0/24") @p ip is in; @p ip if none. */
    QString showNetworkOf(const QString &ip) const;
    void checkFallbackNotice();

private:
    Doc *m_doc;
    bool m_enabled = false;
    int m_port = DefaultPort;
    bool m_network = false;
    bool m_login = false;
    Reach m_reach = AllNetworks;
    QString m_phoneAddress;
    QString m_crewNetwork;
    /** crewState() at the last look: 0 not here, 1 here, 2 in conflict */
    int m_crewSeen = 0;
    int crewState() const;
    QString m_crewPinAlert;

    State m_state = Off;
    QString m_url;
    QString m_message;
    int m_runClients = 0;
    int m_focusClients = 0;
    bool m_fallbackSaid = false;
};

/** @} */

#endif
