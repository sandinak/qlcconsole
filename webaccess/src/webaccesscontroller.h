/*
  Q Light Controller Plus
  webaccesscontroller.h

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

#ifndef WEBACCESSCONTROLLER_H
#define WEBACCESSCONTROLLER_H

#include <QObject>
#include <QHostAddress>
#include <QString>

class VirtualConsole;
class SimpleDesk;
class WebAccess;
class Doc;

/**
 * Runs web access for the show that is open: started when a show that
 * asks for it opens (Doc::webAccess(), Connections ▸ Show control & sync ▸
 * Web access), restarted when it asks for another port or audience, and
 * stopped by a show that doesn't ask for it.
 *
 * - The command line wins: started with -w / -wa (setCommandLine()), the
 *   server runs as told there for the whole session and the show's setting
 *   waits (state CommandLine).
 * - A show loaded through the web page itself leaves web access as it is,
 *   so whoever loaded it isn't cut off mid-show.
 * - A port that can't be had (in use, or an address not this computer's)
 *   is a status (Failed), never a crash; the show opens anyway.
 * - Nothing is built while it's off: no server, no socket.
 * - It follows this computer's networks (a check every two seconds):
 *   ShowNetworkWhenThere listens on the show network's address as soon as
 *   there is one. Narrowing is at once; widening -- every network instead
 *   of the show network's address, the network instead of this computer
 *   only -- whatever asked for it (the network gone, a setting, a show
 *   loaded), happens only once two checks running still want it, so a
 *   blip of the show network's link never opens it to every network. A
 *   change of where it listens re-binds the running server in place:
 *   pages that arrived on an address it still listens on stay connected,
 *   the others are let go at once (holds and arms released) and closed,
 *   and join again on the show network.
 * - A server that could not start is tried again on the checks, and the
 *   status says so.
 */
class WebAccessController final : public QObject
{
    Q_OBJECT

public:
    WebAccessController(Doc *doc, VirtualConsole *vc, SimpleDesk *sd, QObject *parent = nullptr);
    ~WebAccessController();

    /** Started from the command line (-w, -wp, -wa, -a, -wb): runs now, as
     *  told, whatever the show says. Port 0: the default (9999). */
    void setCommandLine(int port, bool auth, const QString &passwdFile,
                        const QHostAddress &bindAddress);

    /** The server, or nullptr while web access is off. */
    WebAccess *server() const { return m_server; }

    /** Bring the server in line with the show's setting now (normally done
     *  for you, a moment after a show loads or the setting changes). */
    void apply();

    /** Tests only: the crew network's address it listens on as well (null: none) */
    QHostAddress crewListenAddress() const { return m_crewBind; }
    /** Tests only: how often this computer's networks are looked at (ms). */
    void setNetworkCheckInterval(int ms);
    /** One look at the networks (the timer's; public for tests): apply()
     *  when where it should listen changed -- a widening only on the
     *  second look running -- or a failed start is due another try. */
    void checkNetworks();
    /** Tests only: how long after a phone's last hold or arm it still never
     *  listens wider (ms; normally HoldQuietMs). */
    void setHoldQuietMs(int ms) { m_holdQuietMs = ms; }
    /** A phone held or armed a spotter within this long: no widening, show
     *  network gone or not (a spotter's Wi-Fi drops out with the show
     *  network; their hold lapsed a second later). */
    enum { HoldQuietMs = 30000 };

signals:
    /** A running server's requests, relayed for the App (as with -w). */
    void toggleDocMode();
    void loadProject(QString xmlData);
    void storeAutostartProject(QString filename);

private:
    void scheduleApply();
    void stop();
    void start(int port, bool auth, const QString &passwdFile, const QHostAddress &bind);
    /** The running server to @p bind, in place; false: it could not. */
    bool rebind(const QHostAddress &bind);
    /** A phone holds or arms a spotter now, or did within m_holdQuietMs. */
    bool phoneHeldLately();
    /** The networks a server on @p bind serves pages to: the show networks
     *  for one address of this computer; none (anyone) for every network
     *  or this computer only. */
    QList<QPair<QHostAddress, int>> peerNetworksFor(const QHostAddress &bind) const;
    /** Where it listens unchanged, the show networks changed (a rig network
     *  set in Connections): who is served follows, and an open page from a
     *  network no longer served goes. */
    void refreshPeerNetworks();
    /** Where a server on @p bind listens: it, and for one address of this
     *  computer 127.0.0.1 and @p crew (the crew network's, when not null). */
    static QList<QHostAddress> listenAddresses(const QHostAddress &bind, const QHostAddress &crew);
    /** A page from the crew network gets the phone pages only
     *  (ShowWebAccess::phoneOnlyNetwork()). */
    void refreshPhoneOnly();
    /** Whom @p server serves (@p peers) and who gets the phone pages only
     *  (the crew network, but never a show network or this computer's own
     *  addresses), set in one call */
    void setFilters(class WebAccess *server, const QList<QPair<QHostAddress, int>> &peers);

private:
    Doc *m_doc;
    VirtualConsole *m_vc;
    SimpleDesk *m_sd;
    WebAccess *m_server = nullptr;

    /** What the running server was started with. */
    int m_port = 0;
    bool m_auth = false;
    QString m_passwdFile;
    QHostAddress m_bind;
    /** The crew network's address it listens on as well; null: none */
    QHostAddress m_crewBind;
    /** Looks since a crew address it could not have was last tried */
    int m_crewRetryTicks = 0;

    bool m_commandLine = false;
    bool m_pending = false;
    /** The next apply follows a show loaded through the web page. */
    bool m_loadedFromWeb = false;

    class QTimer *m_networkCheck = nullptr;
    /** Show network only, and this computer had no address there. */
    bool m_waitingForShowNetwork = false;
    /** Checks running that wanted it to listen wider. */
    int m_widenSeen = 0;
    /** The next apply() may widen: two checks running asked for it. */
    bool m_widenConfirmed = false;
    /** Enabled, but no server: it failed to start; tried again. */
    bool m_retry = false;
    int m_retryTicks = 0;
    /** When a phone last held or armed a spotter (QElapsedTimer ms; -1 never). */
    qint64 m_phoneHeldAt = -1;
    int m_holdQuietMs = HoldQuietMs;
};

#endif
