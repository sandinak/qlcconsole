/*
  Q Light Controller Plus
  olanodecheck.h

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

#ifndef OLANODECHECK_H
#define OLANODECHECK_H

#include <QJsonObject>
#include <QStringList>
#include <QObject>
#include <QHash>
#include <QList>
#include <functional>

#include "qlcui_export.h"

class QNetworkAccessManager;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Whether each OLA node this show sends to takes what it is sent (the
 * owner's ask, 2026-12-15: "check config against needs", read only).
 *
 * An OLA node is a computer running olad (often a Pi with DMX widgets on
 * it) that this show reaches as an Art-Net or sACN node. Every universe
 * sent to an address (unicast Art-Net, or sACN unicast) is asked whether
 * that address runs olad: its web API on port 9090 answers
 * /json/server_stats. When it does, its patch is read (/json/universe_
 * plugin_list, then /json/universe_info of each OLA universe) and the
 * universe is checked against it: an input port on that node must listen
 * for exactly what this show sends (Art-Net net:subnet:universe, or the
 * sACN universe), and the OLA universe that port feeds must have an output
 * port, or nothing reaches the fixtures. What does not match is a Finding,
 * in the footer, on the universe in Connections, and in the connection
 * settings as an address is typed.
 *
 * Nothing is ever written to a node: OLA's own web page (port 9090) is
 * where it is patched. Broadcast Art-Net and sACN multicast name no node,
 * so they are not checked.
 */
class QLC_UI_EXPORT OlaNodeCheck final : public QObject
{
    Q_OBJECT

public:
    explicit OlaNodeCheck(Doc *doc, QObject *parent = nullptr);
    ~OlaNodeCheck();

    /** The one the app runs (nullptr before it has one). */
    static OlaNodeCheck *instance() { return s_instance; }

    enum Protocol { ArtNet, Sacn };

    /** What one output of this show sends to one address. */
    struct Target
    {
        quint32 universe = 0;       ///< this show's universe (0-based)
        Protocol protocol = ArtNet;
        QString ip;
        /** The Art-Net port address (0-32767) or the sACN universe. */
        quint32 address = 0;
    };

    /** One OLA port, as olad says it. */
    struct Port
    {
        QString id;                 ///< "7-I-0"
        QString description;        ///< "E1.31 Universe 1", "ArtNet Universe 0:0:2"
        QString device;             ///< "E1.31 (DMX over ACN) [172.18.2.218]"
    };

    /** One OLA universe and what is patched to it. */
    struct OlaUniverse
    {
        int id = 0;
        QString name;
        QString mergeMode;
        QList<Port> inputs;
        QList<Port> outputs;
    };

    /** What an OLA node said. */
    struct Node
    {
        QString ip;
        QString hostname;
        QString instanceName;
        QString version;
        /** Its plugins by name ("ArtNet", "E1.31 (sACN)") and whether each
         *  is enabled. */
        QHash<QString, bool> plugins;
        QList<OlaUniverse> universes;
    };

    /** One target against its node. */
    struct Finding
    {
        Target target;
        /** What it does with it when all is well ("OLA universe 2 "Stage L"
         *  takes it and sends it out on Dummy Port"); empty otherwise. */
        QString ok;
        /** What is wrong, one line each. Empty: it is taken and goes out. */
        QStringList problems;
        /** Worth knowing, never wrong ("also takes E1.31 Universe 1, merged
         *  LTP"). */
        QStringList notes;
    };

    /** The unicast Art-Net and sACN outputs of @p doc: what each sends and
     *  where. Broadcast and multicast name no node and are left out. */
    static QList<Target> targets(Doc *doc);

    /** What an OLA input port @p description listens for: "ArtNet Universe
     *  0:0:2" is Art-Net port address 2, "E1.31 Universe 5" sACN universe 5.
     *  False for any other port. */
    static bool parseListen(const QString &description, Protocol *protocol, quint32 *address);

    /** A node from its answers: /json/server_stats @p stats,
     *  /json/universe_plugin_list @p list and each /json/universe_info in
     *  @p universes. Pure. */
    static Node parseNode(const QString &ip, const QJsonObject &stats, const QJsonObject &list,
                          const QList<QJsonObject> &universes);

    /** The rules: @p target against what @p node said. Pure, no network. */
    static Finding evaluate(const Target &target, const Node &node);

    /** "Art-Net 0:0:2" or "sACN universe 5". */
    static QString targetText(Protocol protocol, quint32 address);

    /** Every target that runs into trouble at an OLA node, sorted by
     *  universe. */
    QList<Finding> findings() const;

    /** Every finding on @p universe, fine or not (only those at OLA nodes). */
    QList<Finding> findingsFor(quint32 universe) const;

    /** Is @p ip known to run olad, and what did it say? */
    bool node(const QString &ip, Node *out = nullptr) const;

    /** Has @p ip been asked and found not to be an OLA node (yet)? */
    bool isNotOla(const QString &ip) const;

    /** Read every node this show sends to, now (and again every so often). */
    void checkNow();

    /** Ask @p ip now whether it is an OLA node and read its patch (the
     *  connection settings, as an address is typed). Not asked again within
     *  a few seconds; changed() when it has answered. */
    void probe(const QString &ip);

    /** How often it reads them again, ms (tests make it quick). */
    void setInterval(int ms);

    /** The port olad's web API is asked on (9090; tests point it at a fake). */
    void setWebPort(int port);
    int webPort() const { return m_webPort; }

    /** "http://<ip>:<port>", where olad at @p ip is asked. */
    QString baseUrl(const QString &ip) const;

signals:
    /** The findings changed, or a node answered. */
    void changed();

private:
    friend class OlaNodeCheck_Test;

    /** One node read, in flight. */
    struct Read
    {
        QJsonObject stats;
        QJsonObject list;
        QList<QJsonObject> universes;
        QList<int> toAsk;       ///< universes it hasn't been asked about yet
        int pending = 0;
        bool failed = false;
    };

    void fetch(const QString &ip);
    void get(const QString &ip, const QString &path, const std::function<void(bool, const QJsonObject &)> &then);
    /** Ask @p ip about its next universe. Only AskedAtOnce wait at a time:
        an answer has 3 s from when it is asked for, so a slow node with many
        universes is not taken for one that stopped answering. */
    void askNext(const QString &ip);
    /** @p ip answered (@p ok) or did not: keep its node, evaluate again. */
    void finish(const QString &ip, bool isOla);
    /** Every target against what is known, the footer and changed(). */
    void reevaluate();
    /** The footer's "ola.config" entry, from the findings. */
    void publish();

    static OlaNodeCheck *s_instance;
    Doc *m_doc;
    QNetworkAccessManager *m_nam;
    QTimer *m_timer;
    int m_webPort = 9090;
    QHash<QString, Node> m_nodes;           ///< ip -> what its olad said last
    QHash<QString, QByteArray> m_said;      ///< ip -> its patch as read, to see a change
    QHash<QString, qint64> m_notOla;        ///< ip -> when it was found not to be one
    QHash<QString, qint64> m_asked;         ///< ip -> when it was last asked
    int m_mostUniverses = 512;          ///< one node is asked about at most
    QHash<QString, Read> m_reads;           ///< ip -> its read in flight
    QList<Finding> m_findings;              ///< every target at an OLA node
};

/** @} */

#endif
