/*
  Q Light Controller Plus - qlcconsole
  outputcauses.cpp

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

#include <QHostAddress>
#include <QDebug>
#include <QTimer>
#include <algorithm>
#include <functional>

#include "outputcauses.h"
#include "surfaceautopatch.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "showwebaccess.h"
#include "patchplanner.h"
#include "outputpatch.h"
#include "qlcioplugin.h"
#include "rignetwork.h"
#include "universe.h"
#include "fixture.h"
#include "apputil.h"
#include "doc.h"

namespace
{
const char kOffNetwork[] = "output.offnetwork";
const char kProblems[] = "outputs.problems";
const char kNoOutput[] = "universes.nooutput";
const char kWledTargets[] = "wled.targets";
const char kWledRoute[] = "wled.route";
const char kNetworkRoute[] = "network.route";
const char kWebPort[] = "webaccess.port";

QList<int> numbers(const QSet<quint32> &universes)
{
    QList<int> list;
    for (quint32 u : universes)
        list << int(u) + 1;
    return list;
}

QString count(const QSet<quint32> &universes)
{
    return universes.size() == 1 ? OutputCauses::tr("universe %1").arg(numbers(universes).first())
                                 : OutputCauses::tr("%1 universes").arg(universes.size());
}

/** The addresses a patch is aimed at: Art-Net's, OSC's and WLED's
 *  "outputIP" (a WLED's backups too), sACN's "ucastIP" when it isn't
 *  multicast. A name instead of an address is one too. */
QStringList targetsOf(const QString &plugin, const QMap<QString, QVariant> &params)
{
    QStringList out;
    const bool sacn = plugin == QLatin1String("E1.31");
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
    {
        if (sacn ? it.key() != QLatin1String("ucastIP") || params.value(QStringLiteral("multicast"), 1).toInt() != 0
                 : !it.key().startsWith(QLatin1String("outputIP")))
            continue;
        const QString ip = it.value().toString().trimmed();
        if (!ip.isEmpty() && !out.contains(ip))
            out << ip;
    }
    return out;
}

/** "Art-Net to 172.18.2.10", "sACN, multicast", "DMX USB, Enttec Pro" */
QString goesOut(const QString &plugin, const QString &line, const QStringList &targets)
{
    const QString name = plugin == QLatin1String("ArtNet") ? QStringLiteral("Art-Net")
                         : plugin == QLatin1String("E1.31") ? QStringLiteral("sACN") : plugin;
    if (!targets.isEmpty())
        return OutputCauses::tr("%1 to %2").arg(name, targets.join(QStringLiteral(", ")));
    if (plugin == QLatin1String("E1.31"))
        return OutputCauses::tr("%1, multicast").arg(name);
    if (NetworkRoute::isAddressIdentity(line))
        return OutputCauses::tr("%1, broadcast").arg(name);
    return line.isEmpty() ? name : QStringLiteral("%1, %2").arg(name, line);
}

/** What a cause does to its universes: they wait for it (it ends by
 *  itself), something holds them, they have nowhere to go, or their DMX
 *  goes and only an input or a feedback is missing */
enum Does { Waits, Holds, Loses, Lacks };

/** One cause while it is put together */
struct Cause
{
    QString key;
    QString stem;       //!< "Off the show's network (172.18.2.0/24)"
    QString detail;
    Does does = Holds;
    QSet<quint32> universes;
    QStringList items;
    QVariantList data;
    QList<ShowStatus::Part> parts;

    void add(quint32 universe, const QString &line)
    {
        universes << universe;
        if (items.contains(line))
            return;
        items << line;
        data << universe;
    }

    ShowStatus::Part universesPart() const
    {
        ShowStatus::Part p;
        p.key = key;
        p.title = universes.size() == 1
            ? OutputCauses::tr("Universe %1").arg(numbers(universes).first())
            : OutputCauses::tr("%1 universes: %2").arg(universes.size())
                  .arg(AppUtil::rangesText(numbers(universes)));
        p.items = items;
        p.itemData = data;
        return p;
    }

    ShowStatus::Entry entry() const
    {
        const bool one = universes.size() == 1;
        ShowStatus::Entry e;
        e.key = key;
        e.severity = ShowStatus::Warning;
        const QString those = does == Waits ? (one ? OutputCauses::tr("%1 is waiting for it") : OutputCauses::tr("%1 are waiting for it"))
                              : does == Holds ? (one ? OutputCauses::tr("%1 is held") : OutputCauses::tr("%1 are held"))
                              : does == Loses ? (one ? OutputCauses::tr("%1 goes nowhere") : OutputCauses::tr("%1 go nowhere"))
                                              : (one ? OutputCauses::tr("%1 is without it") : OutputCauses::tr("%1 are without it"));
        e.summary = OutputCauses::tr("%1: %2").arg(stem, those.arg(count(universes)));
        e.detail = detail;
        // One is a line; more are a count that opens.
        if (items.size() == 1 && parts.isEmpty())
        {
            e.items = items;
            e.itemData = data;
        }
        else
        {
            e.parts << universesPart() << parts;
        }
        return e;
    }
};

/** A device that went, with what it was to receive */
struct Gone
{
    QString address;
    QString text;
    QSet<quint32> universes;
    QList<QPair<quint32, int>> patches;
    bool wled = false;
};

class Scan
{
public:
    explicit Scan(Doc *doc)
        : m_doc(doc), m_io(doc->inputOutputMap()), m_rig(m_io->rigNetworks())
    {
        for (const NetworkRoute::LocalAddress &la : NetworkRoute::localAddresses())
            if (!la.ip.isLoopback())
                m_local << la;
        for (const QString &net : m_rig)
            m_onRig = m_onRig || here(net);
    }

    OutputCauses::Reading run();

private:
    typedef QPair<quint32, int> Patch;      //!< universe index, patch index
    struct Waiting { Patch patch; QString network; QString line; };

    bool here(const QString &network) const
    {
        for (const NetworkRoute::LocalAddress &la : m_local)
            if (RigNetwork::contains({ network }, la.ip))
                return true;
        return false;
    }
    bool isLocal(const QHostAddress &ip) const
    {
        for (const NetworkRoute::LocalAddress &la : m_local)
            if (la.ip == ip)
                return true;
        return false;
    }
    QString rigFor(const QHostAddress &ip) const
    {
        for (const QString &net : m_rig)
            if (RigNetwork::contains({ net }, ip))
                return net;
        return QString();
    }
    /** The network of this computer's @p ip is on; empty: none */
    QString localNetworkOf(const QHostAddress &ip) const
    {
        for (const NetworkRoute::LocalAddress &la : m_local)
        {
            const QString net = NetworkRoute::networkOf(la.ip, la.prefix > 0 ? la.prefix : 24);
            if (!la.tunnel && RigNetwork::contains({ net }, ip))
                return net;
        }
        return QString();
    }

    /** One that everything on a network of this computer's gets: nobody
     *  answers for it */
    bool isBroadcast(const QHostAddress &ip) const
    {
        for (const NetworkRoute::LocalAddress &la : m_local)
        {
            const int prefix = la.prefix > 0 ? la.prefix : 24;
            if (prefix < 31 && ip.toIPv4Address() == (la.ip.toIPv4Address() | (0xFFFFFFFFu >> prefix)))
                return true;
        }
        return ip == QHostAddress(QHostAddress::Broadcast);
    }

    /** The network a patch wants that this computer isn't on: the show's
     *  that has its target, or its line's address; else the one it was
     *  saved on (or that address's /24, as NetworkRoute::resolve()).
     *  Empty: what it needs is here, or it needs none. */
    QString missingNetwork(const QStringList &targets, const QString &line, const QString &saved) const
    {
        for (const QString &text : targets + QStringList(line))
        {
            const QHostAddress ip(text);
            const QString net = ip.isNull() || ip.isLoopback() ? QString() : rigFor(ip);
            if (!net.isEmpty() && !here(net))
                return net;
        }
        if (!saved.isEmpty())
        {
            const QString net = rigFor(QHostAddress(saved.section(QLatin1Char('/'), 0, 0)));
            return !net.isEmpty() && !here(net) ? net : here(saved) ? QString() : saved;
        }
        if (!NetworkRoute::isAddressIdentity(line) || QHostAddress(line).isLoopback() || isLocal(QHostAddress(line)))
            return QString();
        const QString net = NetworkRoute::networkOf(QHostAddress(line), 24);
        return here(net) ? QString() : net;
    }

    Cause &cause(const QString &key, const QString &stem, Does does, const QString &detail = QString())
    {
        if (!m_causes.contains(key))
        {
            m_order << key;
            Cause c;
            c.key = key;
            c.stem = stem;
            c.does = does;
            c.detail = detail;
            m_causes.insert(key, c);
        }
        return m_causes[key];
    }
    void put(Cause &c, const Patch &patch, const QString &line)
    {
        c.add(patch.first, line);
        m_whose.insert(patch, c.key);
    }

    QString itemLine(quint32 universe, const QString &what) const
    {
        const QString name = m_io->getUniverseNameByIndex(int(universe)).trimmed();
        const QString plain = QStringLiteral("Universe %1").arg(universe + 1);
        return OutputCauses::tr("Universe %1%2 — %3").arg(universe + 1)
            .arg(name.isEmpty() || name == plain ? QString() : QStringLiteral(" (%1)").arg(name), what);
    }

    void look();
    void lookPending(const Patch &patch, OutputPatch *op);
    void lookOffline(quint32 universe, const Universe &uni);
    void lookOpen(const Patch &patch, OutputPatch *op);
    void offTheNetwork();
    void silentNetworks();

    Doc *m_doc;
    InputOutputMap *m_io;
    const QStringList m_rig;
    bool m_onRig = false;                       //!< on one of the show's networks at least
    QList<NetworkRoute::LocalAddress> m_local;

    QStringList m_order;
    QMap<QString, Cause> m_causes;
    QMap<Patch, QString> m_whose;               //!< the cause of each patch
    QMap<quint32, QString> m_lost;              //!< universes whose output's plugin isn't here, and that cause
    QList<Waiting> m_away;                      //!< patches whose network isn't here
    QStringList m_missing;                      //!< those networks,
    QStringList m_shows;                        //!< ...and which of them "off the show's network" covers
    bool m_netAnswers = false;                  //!< some network output's line is here
    QList<Gone> m_gone;
    QStringList m_faults;                       //!< what a device or line says of itself
    QMap<QString, QSet<quint32>> m_faultAt;
    QSet<QString> m_alive;                      //!< addresses with nothing wrong
    QSet<quint32> m_wrong;
};

void Scan::lookPending(const Patch &patch, OutputPatch *op)
{
    const quint32 u = patch.first;
    const QString line = op->pendingUid();
    const QStringList targets = targetsOf(op->pluginName(), op->getPluginParameters());
    const QString what = itemLine(u, goesOut(op->pluginName(), op->deviceText(), targets));

    /* Its network first, whatever else would hold it: there is nowhere to
       send it (as Settings ▸ Network draws it). */
    QString net = missingNetwork(targets, line, op->pendingNetwork());
    if (net.isEmpty() && op->isHeld() && !op->heldByConnection() && !m_io->teachingHold()
        && !m_rig.isEmpty() && !m_onRig && !targets.isEmpty()
        && NetworkRoute::checkRoute(targets.first()).kind != NetworkRoute::Reached)
        net = m_rig.first();        // a device behind the show's network, by its router
    if (!net.isEmpty())
    {
        m_away << Waiting{ patch, net, what };
        return;
    }

    if (op->isHeld())
    {
        const QString reason = op->heldReason();
        if (m_io->teachingHold() || op->heldByConnection())
        {
            const QString key = m_io->teachingHold() ? QStringLiteral("output.teaching")
                                                     : QStringLiteral("output.connection:") + reason;
            put(cause(key, reason, Holds), patch, what);
            return;
        }
        for (const QString &t : targets)
        {
            if (!QHostAddress(t).isNull())
                continue;
            put(cause(QStringLiteral("output.byname"),
                      OutputCauses::tr("Sent to a name, not an address"), Holds,
                      OutputCauses::tr("A name can't be checked against the show's networks, so nothing is sent "
                                       "to it. Give the output the device's address in Connections.")),
                patch, what);
            return;
        }
        const QHostAddress from = NetworkRoute::isAddressIdentity(line) ? QHostAddress(line)
                                  : targets.isEmpty() ? QHostAddress()
                                                      : NetworkRoute::sourceFor(QHostAddress(targets.first()));
        const QString by = from.isNull() ? reason
            : OutputCauses::tr("%1 is not on the show's network").arg(NetworkRoute::describeLine(from.toString()));
        put(cause(QStringLiteral("output.othernetwork:") + by, by, Holds,
                  OutputCauses::tr("These would go out on another network than the show's, so they are not sent. "
                                   "Give each a connection on the show's network in Connections, or add this one "
                                   "in Settings ▸ Show Network.")),
            patch, what);
        return;
    }

    const QString device = op->deviceText();
    if (op->holdKind() != OutputPatch::NotHeld && !op->reconnectHeld().isEmpty())
    {
        const bool reserved = op->holdKind() == OutputPatch::HeldReserved;
        put(cause(QStringLiteral("output.reserved:%1:%2").arg(int(reserved)).arg(device),
                  reserved ? OutputCauses::tr("%1 is kept free for another universe's lasers").arg(device)
                           : OutputCauses::tr("%1 can't send to lasers, foggers or flame").arg(device),
                  Holds, op->reconnectHeld()),
            patch, what);
        return;
    }
    put(cause(QStringLiteral("output.device:%1/%2").arg(op->pluginName(), device),
              OutputCauses::tr("%1 isn't connected").arg(device), Waits,
              op->reconnectHeld().isEmpty()
                  ? OutputCauses::tr("Plug it in or switch it on: it sends again by itself, with nothing to patch again.")
                  : op->reconnectHeld()),
        patch, what);
}

void Scan::lookOffline(quint32 universe, const Universe &uni)
{
    const QList<Universe::OfflinePatch> kept = uni.offlinePatches();
    bool input = false;
    for (const Universe::OfflinePatch &rec : kept)
        input = input || rec.tag == Universe::InputPatchTag;
    for (int i = 0; i < kept.size(); ++i)
    {
        const Universe::OfflinePatch &rec = kept.at(i);
        const Patch patch(universe, -1 - i);
        const QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(rec.plugin);
        const bool isOutput = rec.tag != Universe::InputPatchTag && rec.tag != Universe::FeedbackPatchTag;
        /* A controller or MIDI device away is InputDeviceNotices' entry, its
           feedback with it. One not expected here (another desk's, another
           venue's own board) is missing nowhere. */
        if (!isOutput && plugin != nullptr && plugin->linesAreHardware()
            && (rec.tag == Universe::InputPatchTag || input))
            continue;
        if (!isOutput && SurfaceAutoPatch::belongsElsewhere(m_doc, universe))
            continue;

        const QString line = rec.uid.isEmpty() ? rec.plugin : rec.uid;
        const QStringList targets = isOutput ? targetsOf(rec.plugin, rec.params) : QStringList();
        const QString what = itemLine(universe, isOutput ? goesOut(rec.plugin, line, targets)
                                      : rec.tag == Universe::InputPatchTag
                                          ? OutputCauses::tr("%1 input, %2").arg(rec.plugin, line)
                                          : OutputCauses::tr("%1 feedback, %2").arg(rec.plugin, line));
        if (plugin == nullptr)
        {
            if (isOutput)
                m_lost.insert(universe, QStringLiteral("output.plugin:") + rec.plugin);
            Cause &c = cause(QStringLiteral("output.plugin:") + rec.plugin,
                             OutputCauses::tr("The %1 plugin is not installed here").arg(rec.plugin), Lacks,
                             OutputCauses::tr("The patches are kept in the show and work again on a computer that "
                                              "has it."));
            if (isOutput)
                c.does = Loses;
            put(c, patch, what);
            continue;
        }
        const QString net = missingNetwork(targets, rec.uid, rec.network);
        if (!net.isEmpty())
            m_away << Waiting{ patch, net, what };
        else
            put(cause(QStringLiteral("output.device:%1/%2").arg(rec.plugin, line),
                      OutputCauses::tr("%1 isn't connected").arg(line), Waits,
                      OutputCauses::tr("Plug it in or switch it on: it works again by itself, with nothing to "
                                       "patch again.")),
                patch, what);
    }
}

void Scan::lookOpen(const Patch &patch, OutputPatch *op)
{
    const quint32 u = patch.first;
    QLCIOPlugin *plugin = op->plugin();
    const QStringList lines = plugin->outputs();
    const QStringList targets = targetsOf(op->pluginName(), op->getPluginParameters());
    if (int(op->output()) >= lines.size())
    {
        put(cause(QStringLiteral("output.noline:") + op->pluginName(),
                  lines.size() == 1 ? OutputCauses::tr("%1 has one line here, and the show uses another").arg(op->pluginName())
                                    : OutputCauses::tr("%1 has %2 lines here, and the show uses another")
                                          .arg(op->pluginName()).arg(lines.size()),
                  Loses,
                  OutputCauses::tr("Re-patch these universes in Connections, or open the show on the computer it "
                                   "was built for.")),
            patch, itemLine(u, OutputCauses::tr("%1, line %2").arg(op->pluginName()).arg(op->output() + 1)));
        return;
    }

    const QString line = lines.at(int(op->output()));
    // Opened on an address this computer hasn't any more: a cable just pulled.
    if (NetworkRoute::isAddressIdentity(line) && !QHostAddress(line).isLoopback() && !isLocal(QHostAddress(line)))
    {
        const QString net = missingNetwork(targets, line, QString());
        if (!net.isEmpty())
        {
            m_away << Waiting{ patch, net, itemLine(u, goesOut(op->pluginName(), line, targets)) };
            return;
        }
    }

    const bool wled = op->pluginName() == QLatin1String("WLED");
    QSet<QString> troubled;
    const QList<QLCIOPlugin::OutputTrouble> troubles = plugin->outputTroubles(op->output(), u);
    for (const QLCIOPlugin::OutputTrouble &t : troubles)
    {
        m_wrong << u;
        if (t.address.isEmpty() || !t.gone)
        {
            if (!m_faultAt.contains(t.text))
                m_faults << t.text;
            m_faultAt[t.text] << u;
            if (!t.address.isEmpty())
                m_alive << t.address;       // it says so itself
            troubled << t.address;
            continue;
        }
        troubled << t.address;
        const QString net = missingNetwork({ t.address }, QString(), QString());
        const bool noWay = net.isEmpty()
            && NetworkRoute::checkRoute(t.address).kind == NetworkRoute::NoRoute;
        if (!net.isEmpty() || noWay)
        {
            m_away << Waiting{ patch, net.isEmpty() ? NetworkRoute::networkOf(QHostAddress(t.address), 24) : net,
                               itemLine(u, goesOut(op->pluginName(), line, targets)) };
            continue;
        }
        auto at = std::find_if(m_gone.begin(), m_gone.end(),
                               [&t](const Gone &g) { return g.address == t.address; });
        if (at == m_gone.end())
        {
            Gone g;
            g.address = t.address;
            g.wled = wled;
            m_gone << g;
            at = m_gone.end() - 1;
        }
        /* The same node seen twice, its sends failing and its answers
           stopped: the line that has its name is the longer one. */
        if (t.text.size() > at->text.size())
            at->text = t.text;
        at->universes << u;
        at->patches << patch;
    }
    if (NetworkRoute::isAddressIdentity(line) && !QHostAddress(line).isLoopback() && troubles.isEmpty())
        m_netAnswers = true;
    /* One that was never heard says nothing of its network; one that can't
       be heard back from, with nothing wrong, is taken to be there. */
    if (wled || plugin->targetAnswer(op->output(), u) != QLCIOPlugin::AnswerNone)
        for (const QString &t : targets)
            if (!troubled.contains(t) && !isBroadcast(QHostAddress(t)))
                m_alive << t;
}

void Scan::look()
{
    const QList<Universe *> universes = m_io->universes();
    for (quint32 u = 0; u < quint32(universes.size()); ++u)
    {
        Universe *uni = universes.at(int(u));
        if (uni == nullptr)
            continue;
        for (int i = 0; i < uni->outputPatchesCount(); ++i)
        {
            OutputPatch *op = uni->outputPatch(i);
            if (op == nullptr)
                continue;
            if (op->isPending())
                lookPending(Patch(u, i), op);
            else if (op->isPatched() && op->plugin() != nullptr)
                lookOpen(Patch(u, i), op);
        }
        lookOffline(u, *uni);
    }
}

/** The networks that aren't here, and everything that waits for them. On
 *  none of the show's: one cause, whichever of them a patch goes out on. */
void Scan::offTheNetwork()
{
    // A device whose network another patch already knows is away is on it too.
    for (const Waiting &w : std::as_const(m_away))
        if (!m_missing.contains(w.network))
            m_missing << w.network;
    for (auto g = m_gone.begin(); g != m_gone.end();)
    {
        QString net;
        for (const QString &n : std::as_const(m_missing))
            if (net.isEmpty() && RigNetwork::contains({ n }, QHostAddress(g->address)))
                net = n;
        if (net.isEmpty())
        {
            ++g;
            continue;
        }
        for (const Patch &p : std::as_const(g->patches))
        {
            OutputPatch *op = m_io->outputPatch(p.first, p.second);
            m_away << Waiting{ p, net, itemLine(p.first, op == nullptr ? g->address
                : goesOut(op->pluginName(), QString(), targetsOf(op->pluginName(), op->getPluginParameters()))) };
        }
        g = m_gone.erase(g);
    }
    if (m_away.isEmpty())
        return;

    QStringList connected;
    for (const NetworkRoute::LocalAddress &la : std::as_const(m_local))
        if (!la.tunnel)
            connected << NetworkRoute::describeLine(la.ip.toString());
    const QString now = connected.isEmpty() ? OutputCauses::tr("This computer has no network connection now.")
                                            : OutputCauses::tr("Connected now: %1.").arg(connected.join(QStringLiteral(", ")));
    const QString detail = OutputCauses::tr("Join it, or plug its cable in. %1 They send again by themselves, "
                                            "with nothing to patch again.").arg(now);

    const bool offAll = m_rig.isEmpty() ? !m_netAnswers : !m_onRig;
    for (const QString &n : std::as_const(m_missing))
        if (offAll && (m_rig.isEmpty() || m_rig.contains(n)))
            m_shows << n;
    for (const Waiting &w : std::as_const(m_away))
    {
        Cause &c = m_shows.contains(w.network)
            ? cause(QLatin1String(kOffNetwork),
                    m_shows.size() == 1 ? OutputCauses::tr("Off the show's network (%1)").arg(m_shows.first())
                                      : OutputCauses::tr("Off the show's networks (%1)").arg(m_shows.join(QStringLiteral(", "))),
                    Waits, detail)
            : cause(QStringLiteral("%1:%2").arg(QLatin1String(kOffNetwork), w.network),
                    OutputCauses::tr("Not connected to %1").arg(w.network), Waits, detail);
        put(c, w.patch, w.line);
    }
}

/** This computer is on the network and nothing the show sends to there
 *  answers: its switch, or macOS keeping the app off it -- not each node. */
void Scan::silentNetworks()
{
    QMap<QString, QList<int>> on;           // network -> which of m_gone
    for (int i = 0; i < m_gone.size(); ++i)
    {
        const QString net = localNetworkOf(QHostAddress(m_gone.at(i).address));
        if (!net.isEmpty())
            on[net] << i;
    }
    QSet<int> told;
    for (auto it = on.constBegin(); it != on.constEnd(); ++it)
    {
        bool alive = it.value().size() < 2;     // one node is that node
        for (const QString &ip : std::as_const(m_alive))
            alive = alive || RigNetwork::contains({ it.key() }, QHostAddress(ip));
        if (alive)
            continue;
        Cause &c = cause(QStringLiteral("output.silent:") + it.key(),
                         OutputCauses::tr("Nothing answers on %1").arg(it.key()), Waits,
#if defined(Q_OS_MACOS)
                         OutputCauses::tr("This computer is on that network, but not one device the show sends to "
                                          "there answers. Look at the switch, its power and the cable to it. macOS "
                                          "can also refuse it: System Settings ▸ Privacy & Security ▸ Local Network "
                                          "must have qlcconsole on."));
#else
                         OutputCauses::tr("This computer is on that network, but not one device the show sends to "
                                          "there answers. Look at the switch, its power and the cable to it."));
#endif
        ShowStatus::Part nodes;
        nodes.key = QLatin1String(kProblems);
        for (int i : it.value())
        {
            const Gone &g = m_gone.at(i);
            told << i;
            for (const Patch &p : g.patches)
            {
                OutputPatch *op = m_io->outputPatch(p.first, p.second);
                put(c, p, itemLine(p.first, op == nullptr ? g.address
                    : goesOut(op->pluginName(), QString(), targetsOf(op->pluginName(), op->getPluginParameters()))));
            }
            if (g.wled)
                continue;                   // by name, among the WLEDs
            nodes.items << g.text;
            nodes.itemData << QVariant(*std::min_element(g.universes.constBegin(), g.universes.constEnd()));
        }
        nodes.title = OutputCauses::tr("%1 devices don't answer").arg(nodes.items.size());
        if (nodes.items.size() == 1)
            nodes.title = OutputCauses::tr("1 device doesn't answer");
        if (!nodes.items.isEmpty())
            c.parts << nodes;
    }
    QList<Gone> left;
    for (int i = 0; i < m_gone.size(); ++i)
        if (!told.contains(i))
            left << m_gone.at(i);
    m_gone = left;
}

/** The items of @p e that @p part says to, out of it into a part */
ShowStatus::Part take(ShowStatus::Entry *e, const std::function<bool(int item)> &part)
{
    ShowStatus::Part p;
    p.key = e->key;
    QStringList items;
    QVariantList data;
    for (int i = 0; i < e->items.size(); ++i)
    {
        const bool goes = part(i);
        (goes ? p.items : items) << e->items.at(i);
        (goes ? p.itemData : data) << e->itemData.value(i);
    }
    e->items = items;
    e->itemData = data;
    e->summary = AppUtil::outputSummary(e->key, items.count());
    p.title = AppUtil::outputSummary(e->key, p.items.count());
    return p;
}

OutputCauses::Reading Scan::run()
{
    OutputCauses::Reading out;
    look();
    offTheNetwork();
    silentNetworks();

    QMap<QString, ShowStatus::Entry> raw;
    for (const ShowStatus::Entry &e : AppUtil::outputEntries(m_doc))
        raw.insert(e.key, e);

    /* A universe with no output reaches nothing on it: a network fixture
       there needs an output, not a universe of its own. And when it has one
       whose plugin isn't here, that is why. */
    auto noOutput = [this, &raw](const char *key, int i) {
        const quint32 id = raw.value(QLatin1String(key)).itemData.value(i).toUInt();
        if (key == kNoOutput)
            return int(id);
        const Fixture *fx = m_doc->fixture(id);
        const bool none = fx != nullptr
            && (key == kWledRoute ? PatchPlanner::wledRoute(m_doc, fx) == PatchPlanner::WledNoOutput
                                  : PatchPlanner::networkRoute(m_doc, fx) == PatchPlanner::NetNoOutput);
        return none ? int(fx->universe()) : -1;
    };
    for (const QString &lost : std::as_const(m_order))
        for (const char *key : { kNoOutput, kWledRoute, kNetworkRoute })
        {
            if (!lost.startsWith(QLatin1String("output.plugin:")) || !raw.contains(QLatin1String(key)))
                continue;
            const ShowStatus::Part part = take(&raw[QLatin1String(key)], [this, &noOutput, &lost, key](int i) {
                const int u = noOutput(key, i);
                return u >= 0 && m_lost.value(quint32(u)) == lost;
            });
            if (!part.items.isEmpty())
                m_causes[lost].parts << part;
        }

    /* What the network's going takes with it that isn't a patch of its own:
       the WLEDs on it, and web pages served on the show's network only. */
    if (raw.contains(QLatin1String(kWledTargets)))
    {
        ShowStatus::Entry &wled = raw[QLatin1String(kWledTargets)];
        for (const QString &key : std::as_const(m_order))
        {
            const bool off = key.startsWith(QLatin1String(kOffNetwork));
            if (!off && !key.startsWith(QLatin1String("output.silent:")))
                continue;
            const QStringList nets = key == QLatin1String(kOffNetwork) ? m_shows
                                     : QStringList(key.section(QLatin1Char(':'), 1));
            const ShowStatus::Part part = take(&wled, [&wled, &nets](int i) {
                return RigNetwork::contains(nets, QHostAddress(wled.itemData.value(i).toString()));
            });
            if (!part.items.isEmpty())
                m_causes[key].parts << part;
        }
    }
    const ShowWebAccess *web = m_doc->webAccess();
    if (web != nullptr && web->state() == ShowWebAccess::Failed)
    {
        ShowStatus::Entry e;
        e.key = QLatin1String(kWebPort);
        e.severity = ShowStatus::Warning;
        e.summary = OutputCauses::tr("Web access could not start");
        e.detail = OutputCauses::tr("Settings ▸ Web Pages ▸ Port: pick another, or close what holds it.");
        e.items = QStringList(web->message());
        // No address to serve them at, for the same reason nothing is sent.
        if (web->bindHost().isEmpty() && m_causes.contains(QLatin1String(kOffNetwork)))
            m_causes[QLatin1String(kOffNetwork)].parts << ShowStatus::Part{ e.key, e.summary, e.items, {} };
        else
            out.entries << e;
    }

    for (const QString &key : std::as_const(m_order))
    {
        const Cause &c = m_causes[key];
        out.entries << c.entry();
        if (c.does == Waits)
            out.waiting.insert(key, c.universes);
        m_wrong |= c.universes;
    }
    for (auto it = m_whose.constBegin(); it != m_whose.constEnd(); ++it)
        out.why.insert(it.key(), m_causes[it.value()].stem);

    // Each node that went by itself, and what a port or a line says of itself.
    {
        ShowStatus::Entry e;
        e.key = QLatin1String(kProblems);
        e.severity = ShowStatus::Warning;
        auto line = [&e](const QString &text, const QSet<quint32> &universes) {
            const QString numbersText = AppUtil::rangesText(numbers(universes));
            e.items << (universes.size() == 1 ? OutputCauses::tr("%1 (universe %2)")
                                              : OutputCauses::tr("%1 (universes %2)")).arg(text, numbersText);
            e.itemData << QVariant(*std::min_element(universes.constBegin(), universes.constEnd()));
        };
        for (const Gone &g : std::as_const(m_gone))
            if (!g.wled)                    // a WLED is said by its fixture's name
                line(g.text, g.universes);
        for (const QString &text : std::as_const(m_faults))
            line(text, m_faultAt.value(text));
        e.summary = e.items.size() == 1 ? e.items.first() : AppUtil::outputSummary(e.key, e.items.count());
        e.detail = OutputCauses::tr("Outputs that can't send, Art-Net nodes that stopped answering, and node ports "
                                    "reporting a fault. Each shows once it has lasted, and clears once it has "
                                    "stayed fixed.");
        if (!e.items.isEmpty())
            out.entries << e;
    }

    if (!raw.value(QLatin1String(kNoOutput)).items.isEmpty())
        for (const char *key : { kWledRoute, kNetworkRoute })
        {
            if (!raw.contains(QLatin1String(key)))
                continue;
            const QVariantList dark = raw.value(QLatin1String(kNoOutput)).itemData;
            const ShowStatus::Part part = take(&raw[QLatin1String(key)], [&noOutput, &dark, key](int i) {
                const int u = noOutput(key, i);
                return u >= 0 && dark.contains(QVariant(quint32(u)));
            });
            if (!part.items.isEmpty())
                raw[QLatin1String(kNoOutput)].parts << part;
        }
    for (const ShowStatus::Entry &e : std::as_const(raw))
        if (!e.items.isEmpty())
            out.entries << e;
    out.wrong = m_wrong;
    return out;
}
}

/*****************************************************************************
 * OutputCauses
 *****************************************************************************/

OutputCauses::OutputCauses()
    : m_settle(new QTimer(this))
{
    m_settle->setSingleShot(true);
    m_settle->setInterval(kSettleMs);
    connect(m_settle, &QTimer::timeout, this, &OutputCauses::settleNow);
}

OutputCauses *OutputCauses::instance()
{
    static OutputCauses *inst = new OutputCauses();
    return inst;
}

QString OutputCauses::Reading::whyOf(quint32 u) const
{
    for (auto it = why.constBegin(); it != why.constEnd(); ++it)
        if (it.key().first == u)
            return it.value();
    return QString();
}

OutputCauses::Reading OutputCauses::read(Doc *doc)
{
    if (doc == nullptr || doc->inputOutputMap() == nullptr || doc->ioPluginCache() == nullptr)
        return Reading();
    return Scan(doc).run();
}

bool OutputCauses::isKey(const QString &key)
{
    return key.startsWith(QLatin1String("output.")) || key == QLatin1String(kProblems)
           || key == QLatin1String(kNoOutput) || key == QLatin1String(kWledTargets)
           || key == QLatin1String(kWledRoute) || key == QLatin1String(kNetworkRoute)
           || key == QLatin1String(kWebPort);
}

void OutputCauses::update(Doc *doc)
{
    if (doc == nullptr)
        return;
    const Reading now = read(doc);
    if (ShowStatus::instance()->replace(&OutputCauses::isKey, now.entries))
        for (const ShowStatus::Entry &e : now.entries)
            if (e.key.startsWith(QLatin1String("output.")))
                qWarning().noquote() << "[output]" << e.summary
                                     << (e.parts.isEmpty() ? e.items.value(0) : e.parts.first().title);
    instance()->note(doc, now);
}

void OutputCauses::note(Doc *doc, const Reading &now)
{
    if (m_doc != doc)
        forget();
    m_doc = doc;
    bool went = false;
    for (auto it = m_waiting.constBegin(); it != m_waiting.constEnd(); ++it)
        if (!now.waiting.contains(it.key()))
        {
            m_back |= it.value();
            went = true;
        }
    m_waiting = now.waiting;
    if (went)
        m_settle->start();
}

void OutputCauses::forget()
{
    m_settle->stop();
    m_waiting.clear();
    m_back.clear();
}

void OutputCauses::settleNow()
{
    m_settle->stop();
    const QSet<quint32> back = m_back;
    m_back.clear();
    if (m_doc.isNull() || back.isEmpty())
        return;
    const Reading now = read(m_doc);
    QSet<quint32> sending;
    for (quint32 u : back)
        if (!now.wrong.contains(u) && u < m_doc->inputOutputMap()->universesCount()
            && m_doc->inputOutputMap()->outputPatchesCount(u) > 0)
            sending << u;
    if (sending.isEmpty())
        return;                 // nothing came back: the list has what it is now
    QString text = sending.size() == 1
        ? tr("Universe %1 is sending again.").arg(numbers(sending).first())
        : tr("%1 universes are sending again (%2).").arg(sending.size())
              .arg(AppUtil::rangesText(numbers(sending)));
    if (!now.entries.isEmpty())
        text += QLatin1Char(' ')
                + (now.entries.size() == 1 ? tr("Still to fix: %1.").arg(now.entries.first().summary)
                                           : tr("Still to fix: %1, and %2 more.").arg(now.entries.first().summary)
                                                 .arg(now.entries.size() - 1));
    emit backAgain(text);
}
