/*
  Q Light Controller Plus
  olanodecheck.cpp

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

#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QJsonDocument>
#include <QDateTime>
#include <QJsonArray>
#include <QTimer>
#include <QDebug>
#include <QSet>
#include <QUrl>
#include <algorithm>

#include "olanodecheck.h"
#include "steadyclock.h"
#include "devicehttp.h"
#include "universepatcher.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "showstatus.h"
#include "universe.h"
#include "doc.h"

OlaNodeCheck *OlaNodeCheck::s_instance = nullptr;

namespace
{
/* An address found not to run olad is asked again this often by the
   periodic check (a patch change or the connection settings ask at once):
   most Art-Net nodes are not OLA, and need not be knocked on every 30 s. */
const qint64 NotOlaRecheckMs = 5 * 60 * 1000;
/* The connection settings ask as an address is typed: not again sooner. */
const qint64 ProbeAgainMs = 3000;
/** Questions a node has waiting at a time (what the network layer keeps open
    to one host): more would only spend their 3 s in line. */
const int AskedAtOnce = 6;

/* The name each protocol's plugin has in olad (its universe_plugin_list). */
QString olaPluginName(OlaNodeCheck::Protocol p)
{
    return p == OlaNodeCheck::ArtNet ? QStringLiteral("ArtNet") : QStringLiteral("E1.31 (sACN)");
}

QString portName(const OlaNodeCheck::Port &port)
{
    return port.description.isEmpty() ? port.device : port.description;
}

/* Only what the evaluation reads, as text: a node that says the same as
   before changes nothing on screen. */
QString signature(const OlaNodeCheck::Finding &f)
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7")
        .arg(f.target.universe).arg(int(f.target.protocol)).arg(f.target.ip).arg(f.target.address)
        .arg(f.ok, f.problems.join(QLatin1Char('\n')), f.notes.join(QLatin1Char('\n')));
}
}

OlaNodeCheck::OlaNodeCheck(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_nam(new DeviceHttp(this))
    , m_timer(new QTimer(this))
{
    if (s_instance == nullptr)
        s_instance = this;
    m_nam->setProxy(QNetworkProxy::NoProxy);    // OLA nodes are on the show LAN
    m_timer->setInterval(30000);
    connect(m_timer, &QTimer::timeout, this, &OlaNodeCheck::checkNow);
    m_timer->start();
}

OlaNodeCheck::~OlaNodeCheck()
{
    if (s_instance == this)
    {
        s_instance = nullptr;
        if (ShowStatus *status = ShowStatus::instance())
            status->clearStatus("ola.config");
    }
}

void OlaNodeCheck::setInterval(int ms)
{
    m_timer->setInterval(qMax(50, ms));
}

void OlaNodeCheck::setWebPort(int port)
{
    m_webPort = port;
}

QString OlaNodeCheck::baseUrl(const QString &ip) const
{
    return QStringLiteral("http://%1:%2").arg(ip).arg(m_webPort);
}

/*********************************************************************
 * The rules (pure)
 *********************************************************************/

QList<OlaNodeCheck::Target> OlaNodeCheck::targets(Doc *doc)
{
    QList<Target> out;
    if (doc == nullptr || doc->inputOutputMap() == nullptr)
        return out;
    InputOutputMap *io = doc->inputOutputMap();
    for (quint32 u = 0; u < io->universesCount(); u++)
    {
        ::Universe *universe = io->universe(u);
        if (universe == nullptr)
            continue;
        for (int i = 0; i < universe->outputPatchesCount(); i++)
        {
            OutputPatch *op = universe->outputPatch(i);
            if (op == nullptr)
                continue;
            const QMap<QString, QVariant> pp = op->getPluginParameters();
            const QString plugin = op->pluginName();
            Target t;
            t.universe = universe->id();
            QString ip;
            if (plugin == QLatin1String("ArtNet"))
            {
                t.protocol = ArtNet;
                ip = pp.value(QStringLiteral("outputIP")).toString();
                // As the plugin sends it: the universe's own number until one is set.
                t.address = pp.value(QStringLiteral("outputUni"), universe->id()).toUInt();
            }
            else if (plugin == QLatin1String("E1.31"))
            {
                if (pp.value(QStringLiteral("multicast"), 1).toInt() != 0)
                    continue;
                t.protocol = Sacn;
                ip = pp.value(QStringLiteral("ucastIP")).toString();
                t.address = pp.value(QStringLiteral("universe"), universe->id() + 1).toUInt();
            }
            else
                continue;
            const UniversePatcher::Destination d = UniversePatcher::readDestination(ip);
            if (d.kind != UniversePatcher::Destination::Unicast)
                continue;
            t.ip = d.address;
            out << t;
        }
    }
    return out;
}

bool OlaNodeCheck::parseListen(const QString &description, Protocol *protocol, quint32 *address)
{
    /* As olad 0.10 names its input ports: ArtNetInputPort::Description()
       "ArtNet Universe net:subnet:universe", E131InputPort "E1.31 Universe N". */
    static const QRegularExpression artnet(
        QStringLiteral("^\\s*Art-?Net Universe (\\d+):(\\d+):(\\d+)\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression sacn(
        QStringLiteral("^\\s*E1\\.31 Universe (\\d+)\\s*$"), QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = artnet.match(description);
    if (m.hasMatch())
    {
        const quint32 net = m.captured(1).toUInt(), sub = m.captured(2).toUInt(), uni = m.captured(3).toUInt();
        if (net > 127 || sub > 15 || uni > 15)
            return false;
        if (protocol != nullptr)
            *protocol = ArtNet;
        if (address != nullptr)
            *address = (net << 8) | (sub << 4) | uni;
        return true;
    }
    m = sacn.match(description);
    if (m.hasMatch())
    {
        if (protocol != nullptr)
            *protocol = Sacn;
        if (address != nullptr)
            *address = m.captured(1).toUInt();
        return true;
    }
    return false;
}

OlaNodeCheck::Node OlaNodeCheck::parseNode(const QString &ip, const QJsonObject &stats,
                                           const QJsonObject &list, const QList<QJsonObject> &universes)
{
    Node n;
    n.ip = ip;
    n.hostname = stats.value(QStringLiteral("hostname")).toString();
    n.instanceName = stats.value(QStringLiteral("instance_name")).toString();
    n.version = stats.value(QStringLiteral("version")).toString();
    const QJsonArray plugins = list.value(QStringLiteral("plugins")).toArray();
    for (const QJsonValue &v : plugins)
    {
        const QJsonObject p = v.toObject();
        n.plugins.insert(p.value(QStringLiteral("name")).toString(),
                         p.value(QStringLiteral("enabled")).toBool(true));
    }
    auto ports = [](const QJsonArray &a) {
        QList<Port> out;
        for (const QJsonValue &v : a)
        {
            const QJsonObject o = v.toObject();
            Port p;
            p.id = o.value(QStringLiteral("id")).toString();
            p.description = o.value(QStringLiteral("description")).toString();
            p.device = o.value(QStringLiteral("device")).toString();
            out << p;
        }
        return out;
    };
    foreach (const QJsonObject &o, universes)
    {
        OlaUniverse u;
        u.id = o.value(QStringLiteral("id")).toInt();
        u.name = o.value(QStringLiteral("name")).toString();
        u.mergeMode = o.value(QStringLiteral("merge_mode")).toString();
        u.inputs = ports(o.value(QStringLiteral("input_ports")).toArray());
        u.outputs = ports(o.value(QStringLiteral("output_ports")).toArray());
        n.universes << u;
    }
    std::sort(n.universes.begin(), n.universes.end(),
              [](const OlaUniverse &a, const OlaUniverse &b) { return a.id < b.id; });
    return n;
}

QString OlaNodeCheck::targetText(Protocol protocol, quint32 address)
{
    return protocol == ArtNet ? tr("Art-Net %1").arg(UniversePatcher::portAddressText(address))
                              : tr("sACN universe %1").arg(address);
}

OlaNodeCheck::Finding OlaNodeCheck::evaluate(const Target &target, const Node &node)
{
    Finding f;
    f.target = target;
    const QString what = targetText(target.protocol, target.address);

    QList<const OlaUniverse *> taking;
    QStringList sameProtocol;       // what it does listen for, in that protocol
    foreach (const OlaUniverse &u, node.universes)
    {
        bool takes = false;
        foreach (const Port &p, u.inputs)
        {
            Protocol proto;
            quint32 addr = 0;
            if (parseListen(p.description, &proto, &addr) == false || proto != target.protocol)
                continue;
            if (addr == target.address)
                takes = true;
            else
                sameProtocol << (proto == ArtNet ? UniversePatcher::portAddressText(addr)
                                                 : QString::number(addr));
        }
        if (takes)
            taking << &u;
    }

    if (taking.isEmpty())
    {
        QString why;
        const QString plugin = olaPluginName(target.protocol);
        if (node.plugins.contains(plugin) && node.plugins.value(plugin) == false)
            why = tr("its %1 plugin is off").arg(plugin);
        else if (sameProtocol.isEmpty() == false)
            why = target.protocol == ArtNet
                  ? tr("it listens for Art-Net %1").arg(sameProtocol.join(QStringLiteral(", ")))
                  : tr("it listens for sACN %n universe(s) %1", "", sameProtocol.size())
                        .arg(sameProtocol.join(QStringLiteral(", ")));
        else
            why = target.protocol == ArtNet ? tr("it has no Art-Net input patched")
                                            : tr("it has no sACN input patched");
        f.problems << tr("nothing on OLA at %1 listens for %2 (%3)").arg(target.ip, what, why);
        return f;
    }

    foreach (const OlaUniverse *u, taking)
    {
        // OLA names a universe "Universe 2" until it is named: said once.
        const bool named = u->name.isEmpty() == false
                           && u->name != QStringLiteral("Universe %1").arg(u->id);
        const QString uni = named ? tr("OLA universe %1 \"%2\"").arg(u->id).arg(u->name)
                                  : tr("OLA universe %1").arg(u->id);
        if (u->outputs.isEmpty())
        {
            f.problems << tr("%1 on %2 takes %3, but has no output patched: nothing goes out to "
                             "the fixtures").arg(uni, target.ip, what);
            continue;
        }
        QStringList outs;
        foreach (const Port &p, u->outputs)
            outs << portName(p);
        f.ok = tr("%1 on %2 takes %3 and sends it out on %4")
                   .arg(uni, target.ip, what, outs.join(QStringLiteral(", ")));

        /* Another source into the same OLA universe: OLA merges them, so
           whatever else sends there mixes in (LTP: the latest wins). */
        QStringList others;
        foreach (const Port &p, u->inputs)
        {
            Protocol proto;
            quint32 addr = 0;
            if (parseListen(p.description, &proto, &addr) && proto == target.protocol
                && addr == target.address)
                continue;
            others << portName(p);
        }
        if (others.isEmpty() == false)
            f.notes << tr("%1 also takes %2 (%3 merge): anything sent there mixes in")
                           .arg(uni, others.join(QStringLiteral(", ")),
                                u->mergeMode.isEmpty() ? QStringLiteral("LTP") : u->mergeMode);
    }
    if (f.problems.isEmpty() == false)
        f.ok.clear();
    return f;
}

/*********************************************************************
 * What is known
 *********************************************************************/

QList<OlaNodeCheck::Finding> OlaNodeCheck::findings() const
{
    QList<Finding> out;
    foreach (const Finding &f, m_findings)
        if (f.problems.isEmpty() == false)
            out << f;
    return out;
}

QList<OlaNodeCheck::Finding> OlaNodeCheck::findingsFor(quint32 universe) const
{
    QList<Finding> out;
    foreach (const Finding &f, m_findings)
        if (f.target.universe == universe)
            out << f;
    return out;
}

bool OlaNodeCheck::node(const QString &ip, Node *out) const
{
    if (m_nodes.contains(ip) == false)
        return false;
    if (out != nullptr)
        *out = m_nodes.value(ip);
    return true;
}

bool OlaNodeCheck::isNotOla(const QString &ip) const
{
    return m_notOla.contains(ip);
}

/*********************************************************************
 * Asking the nodes
 *********************************************************************/

void OlaNodeCheck::checkNow()
{
    const qint64 now = SteadyClock::ms();
    QSet<QString> ips;
    foreach (const Target &t, targets(m_doc))
        ips.insert(t.ip);
    foreach (const QString &ip, ips)
    {
        if (m_notOla.contains(ip) && now - m_notOla.value(ip) < NotOlaRecheckMs)
            continue;
        fetch(ip);
    }
    // A target gone from the show (or a node that went quiet) is said at once.
    reevaluate();
}

void OlaNodeCheck::probe(const QString &ip)
{
    if (ip.isEmpty())
        return;
    const qint64 now = SteadyClock::ms();
    if (m_asked.contains(ip) && now - m_asked.value(ip) < ProbeAgainMs)
        return;
    fetch(ip);
}

void OlaNodeCheck::get(const QString &ip, const QString &path,
                       const std::function<void(bool, const QJsonObject &)> &then)
{
    QNetworkRequest req(QUrl(baseUrl(ip) + path));
    req.setTransferTimeout(3000);
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [r, then]() {
        r->deleteLater();
        /* A failed reply is not read: it may already be closed. */
        if (r->error() != QNetworkReply::NoError)
        {
            then(false, QJsonObject());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        then(o.isEmpty() == false, o);
    });
}

void OlaNodeCheck::fetch(const QString &ip)
{
    if (m_reads.contains(ip))
        return;                 // already being read
    m_asked[ip] = SteadyClock::ms();
    m_reads.insert(ip, Read());
    get(ip, QStringLiteral("/json/server_stats"), [this, ip](bool ok, const QJsonObject &stats) {
        /* olad says who it is; anything else on that port is not OLA. */
        if (ok == false || (stats.contains(QStringLiteral("instance_name")) == false
                            && stats.contains(QStringLiteral("version")) == false))
        {
            finish(ip, false);
            return;
        }
        m_reads[ip].stats = stats;
        get(ip, QStringLiteral("/json/universe_plugin_list"), [this, ip](bool ok, const QJsonObject &list) {
            if (ok == false || list.contains(QStringLiteral("plugins")) == false)
            {
                finish(ip, false);
                return;
            }
            m_reads[ip].list = list;
            QList<int> ids;
            const QJsonArray unis = list.value(QStringLiteral("universes")).toArray();
            // Each is a question of its own: no node here has more.
            for (const QJsonValue &v : unis)
                if (ids.size() < m_mostUniverses)
                    ids << v.toObject().value(QStringLiteral("id")).toInt();
            if (ids.isEmpty())
            {
                finish(ip, true);
                return;
            }
            m_reads[ip].toAsk = ids;
            for (int i = 0; i < AskedAtOnce; ++i)
                askNext(ip);
        });
    });
}

void OlaNodeCheck::askNext(const QString &ip)
{
    Read &r = m_reads[ip];
    if (r.toAsk.isEmpty())
        return;
    ++r.pending;
    get(ip, QStringLiteral("/json/universe_info?id=%1").arg(r.toAsk.takeFirst()),
        [this, ip](bool ok, const QJsonObject &info) {
        if (m_reads.contains(ip) == false)
            return;
        Read &r = m_reads[ip];
        --r.pending;
        if (ok)
            r.universes << info;
        else
        {
            r.failed = true;
            r.toAsk.clear();
        }
        askNext(ip);
        if (r.pending == 0)
            finish(ip, r.failed == false);
    });
}

void OlaNodeCheck::finish(const QString &ip, bool isOla)
{
    const Read r = m_reads.take(ip);
    const bool wasOla = m_nodes.contains(ip);
    bool differs = isOla != wasOla;
    if (isOla)
    {
        if (wasOla == false)
            qDebug() << "[OLA node]" << ip << "runs olad" << r.stats.value(QStringLiteral("version")).toString();
        m_notOla.remove(ip);
        /* What it said, in order: the same patch read again changes nothing
           on screen (the universes come back in any order). */
        QList<QJsonObject> unis = r.universes;
        std::sort(unis.begin(), unis.end(), [](const QJsonObject &a, const QJsonObject &b) {
            return a.value(QStringLiteral("id")).toInt() < b.value(QStringLiteral("id")).toInt();
        });
        QJsonArray all{ r.list };
        for (const QJsonObject &o : std::as_const(unis))
            all << o;
        const QByteArray sig = QJsonDocument(all).toJson(QJsonDocument::Compact);
        differs = differs || m_said.value(ip) != sig;
        m_said.insert(ip, sig);
        m_nodes.insert(ip, parseNode(ip, r.stats, r.list, r.universes));
    }
    else
    {
        /* Not OLA, or it stopped answering: a silent node is its output's
           to report (the Art-Net node list, "not answering"), not a patch
           to put right. Said once. */
        if (wasOla)
            qDebug() << "[OLA node]" << ip << "no longer answers on port" << m_webPort;
        m_nodes.remove(ip);
        m_said.remove(ip);
        m_notOla.insert(ip, SteadyClock::ms());
    }
    reevaluate();
    // The connection settings follow an address being typed, in the show or not.
    if (differs)
        emit changed();
}

void OlaNodeCheck::reevaluate()
{
    QList<Finding> now;
    foreach (const Target &t, targets(m_doc))
    {
        if (m_nodes.contains(t.ip))
            now << evaluate(t, m_nodes.value(t.ip));
    }
    std::sort(now.begin(), now.end(), [](const Finding &a, const Finding &b) {
        return a.target.universe != b.target.universe ? a.target.universe < b.target.universe
                                                      : a.target.ip < b.target.ip;
    });
    QStringList before, after;
    foreach (const Finding &f, m_findings)
        before << signature(f);
    foreach (const Finding &f, now)
        after << signature(f);
    m_findings = now;
    if (before != after)
    {
        publish();
        emit changed();
    }
}

void OlaNodeCheck::publish()
{
    ShowStatus *status = ShowStatus::instance();
    if (status == nullptr)
        return;
    QStringList items;
    QVariantList ips;
    foreach (const Finding &f, findings())
    {
        ::Universe *u = m_doc->inputOutputMap() != nullptr
                        ? m_doc->inputOutputMap()->universe(f.target.universe) : nullptr;
        const QString name = u != nullptr ? u->name() : tr("Universe %1").arg(f.target.universe + 1);
        items << QStringLiteral("%1 — %2").arg(name, f.problems.join(QStringLiteral("; ")));
        ips << f.target.ip;
    }
    if (items.isEmpty())
        status->clearStatus("ola.config");
    else
        status->setStatus("ola.config", ShowStatus::Warning,
            tr("%n universe(s) not taken by their OLA node", "", items.count()),
            tr("Read from each OLA node's own patch. Patch it on the node (its OLA page, port %1): an "
               "input for what this show sends, and an output for it to go out on. Nothing is "
               "changed on the node from here.").arg(m_webPort),
            items, ips);
}
