/*
  Q Light Controller Plus
  patchplanner.h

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

#ifndef PATCHPLANNER_H
#define PATCHPLANNER_H

#include <QStringList>
#include <QList>
#include <QHash>
#include <QMap>
#include <QVariant>
#include <functional>

class Fixture;
class Doc;
class QLCFixtureMode;
class OutputPatch;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Works out where inventory (unpatched) fixtures should go, and applies it.
 *
 * DMX fixtures are packed first-fit into the existing universes, spilling into
 * new ones. Network fixtures are unicast: each distinct IP gets a universe of
 * its own (fixtures behind one IP share it), and a DMX fixture is never put in
 * a universe that carries network fixtures, since a universe has one output
 * and so one destination.
 *
 * Proximity (N6, see docs/design/NETWORK_CABLING_DESIGN.md): a DMX fixture that is on the
 * plot goes to the nearest node port with room -- nearest by where the port's
 * universe physically lands (the receiver for a wireless port, else the node),
 * least-loaded first among equally near ports. A universe already on the port
 * is filled first-fit; failing that, a free port on that node claims a new
 * universe, which apply() writes onto the port. A fixture that is not on the
 * plot, or has no node with room anywhere, falls back to first-fit. Placed
 * fixtures are planned before the rest, so first-fit never takes the room the
 * fixtures standing next to a node were going to use.
 *
 * plan() is pure -- it reads the Doc and changes nothing -- so the UI can show
 * the proposal and let the LD adjust it before apply() commits it.
 */
class PatchPlanner
{
public:
    struct Assignment
    {
        quint32 fixtureId;
        quint32 universe;       //!< zero-based; may be past the last existing universe
        quint32 address;        //!< zero-based within the universe
        bool    newUniverse;    //!< the universe doesn't exist yet
        QString note;           //!< a caveat for the LD, empty when there is none

        /** Set the fixture to this mode when applying (NULL = keep its mode).
         *  A mode is picked at patch time because it decides the DMX footprint. */
        QLCFixtureMode *mode;
        /** For a generic dimmer: set this many channels when applying (0 = keep). */
        quint32 dimmerChannels;

        /** The node port that carries this universe to the fixture, as
         *  proposed by proximity (-1 when first-fit placed it). */
        int     nodeIndex;
        int     portIndex;
        double  distanceMetres;  //!< fixture to the port's anchor, on the plan
        /** The port had no universe: apply() gives it this one. */
        bool    claimsPort;
        /** fit() found no room for it (and wasn't to carry on into the next
         *  universe): it stays where it was -- universe/address say where. */
        bool    unfitted;

        Assignment() : fixtureId(0), universe(0), address(0), newUniverse(false),
                       mode(NULL), dimmerChannels(0), nodeIndex(-1), portIndex(-1),
                       distanceMetres(0), claimsPort(false), unfitted(false) {}
    };

    explicit PatchPlanner(Doc *doc);

    /** Place plotted DMX fixtures by their nearest node port (default on).
     *  Off, every DMX fixture is packed first-fit as before N6. */
    void setUseProximity(bool on) { m_useProximity = on; }
    bool useProximity() const { return m_useProximity; }

    /** Propose a universe and address for each unpatched fixture in
     *  @p fixtureIds (patched and unknown ids are skipped). */
    QList<Assignment> plan(const QList<quint32> &fixtureIds) const;

    /** As above, but fixtures in @p channelOverride are planned at that many
     *  channels instead of their current count -- the footprint they will have
     *  once the mode chosen for them at patch time is applied. */
    QList<Assignment> plan(const QList<quint32> &fixtureIds,
                           const QHash<quint32, quint32> &channelOverride) const;

    /** Put @p fixtureIds -- patched or not -- at @p universe / @p address,
     *  ignoring where the ones already patched are now (they are the ones
     *  moving), and around everything else.
     *
     *  @p keepSpacing: the patched ones keep their address gaps relative to
     *  the lowest of them, as one block (it may run past the universe or
     *  onto another fixture: the plan says so in its note, and the dialog
     *  flags the conflict, rather than quietly breaking the block up); any
     *  unpatched ones follow it, packed. Otherwise every fixture, in list
     *  order, takes the first free run at or after the previous one's end,
     *  spilling into the next universe when one fills.
     *
     *  @p elsewhere: other fixtures that are going somewhere too (a plan
     *  being edited) -- fixture -> (absolute start, channels). Their present
     *  channels are free and those are not. */
    QList<Assignment> place(const QList<quint32> &fixtureIds, quint32 universe, quint32 address,
                            bool keepSpacing,
                            const QHash<quint32, quint32> &channelOverride = QHash<quint32, quint32>(),
                            const QHash<quint32, QPair<quint32, quint32> > &elsewhere
                                = QHash<quint32, QPair<quint32, quint32> >()) const;

    /** The order a group is addressed in -- one scheme, every time. */
    enum AddressOrder
    {
        ByName,         //!< by name, numbers counted as numbers (B2 before B10)
        ByKind,         //!< movers, then scanners, pixel bars, beam bars, washes,
                        //!< strobes, dimmers, effects, atmospherics; each by name
        AsTheyHang      //!< structure by structure (by name), in their order on it
    };
    /** @p fixtureIds in @p order (stable: ties keep their given order). */
    static QList<quint32> ordered(Doc *doc, const QList<quint32> &fixtureIds, AddressOrder order);

    /** Lay @p fixtureIds out in @p universe from @p address, in the order
     *  given (see ordered()), around what is
     *  there: each takes the first free run at or after the end of the one
     *  before it, so the addresses read in that order and the same group
     *  always lands the same way. What has no room is flagged unfitted and
     *  left where it was -- or, with @p carryOn, goes on into the next
     *  universe(s).
     *  @p channelOverride and @p elsewhere as for place(). */
    QList<Assignment> fit(const QList<quint32> &fixtureIds, quint32 universe, quint32 address,
                          bool carryOn,
                          const QHash<quint32, quint32> &channelOverride = QHash<quint32, quint32>(),
                          const QHash<quint32, QPair<quint32, quint32> > &elsewhere
                              = QHash<quint32, QPair<quint32, quint32> >()) const;

    /** Smaller modes that would let fit() place them all in @p universe:
     *  the biggest fixtures step down first, one mode at a time, only to
     *  modes they may take (Doc::canChangeFixtureMode()). @p current: each
     *  fixture's mode as chosen so far (else its own). Returns only the
     *  changes; @p allFit says whether they are enough. */
    QHash<quint32, QLCFixtureMode *> modesToFit(const QList<quint32> &fixtureIds, quint32 universe,
                                                quint32 address,
                                                const QHash<quint32, QLCFixtureMode *> &current,
                                                const QHash<quint32, quint32> &channelOverride,
                                                const QHash<quint32, QPair<quint32, quint32> > &elsewhere,
                                                bool *allFit) const;

    /** Commit assignments through Doc::patchFixtures() -- all of them or
     *  none, so a block of patched fixtures can shift onto its own old
     *  channels. An assignment that leaves a patched fixture where it is
     *  is skipped. A claimsPort assignment also writes its universe
     *  onto that node port. Outputs as outputPlans() says, worked out
     *  before anything changes (so what the Patch dialog showed is what is
     *  done): a moved network fixture's universe is unicast to the
     *  fixture's IP, a universe on a plot node with no output yet to the
     *  node's (nodeOutputsSet(), one undo in nodeOutputsUndo()).
     *  Returns how many were patched; anything that could
     *  not be done is described in @p problems (a network fixture's output
     *  among them; a plot node's is the dialog's to say). */
    int apply(const QList<Assignment> &assignments, QStringList *problems = NULL);

    /*********************************************************************
     * WLED by its own API
     *********************************************************************/

    /** Where a WLED driven by its own API (Network, WLED transport) stands:
     *  it is only heard when its universe goes out through the WLED output,
     *  aimed at its IP. */
    enum WledRoute
    {
        WledRouted,         //!< as it should be (or not a WLED by its API, or no IP)
        WledNotPatched,     //!< in the inventory: Patch gives it a universe
        WledNoOutput,       //!< its universe has no output
        WledOtherOutput,    //!< its universe goes out another way (Art-Net, sACN...)
        WledOtherIp,        //!< through the WLED output, but to another IP
        WledStale,          //!< aimed right, but reading other channels than its own
        WledOutOfOrder      //!< a WLED patched as its LEDs: its universes go out
                            //!< as Art-Net/sACN universes that are not one run
    };
    /** @p fx's route. @p detail: the other output's plugin (WledOtherOutput)
     *  or the IP it goes to instead (WledOtherIp).
     *
     *  A WLED patched as its LEDs (a pixel mode, Network (Art-Net/sACN):
     *  WledFixture::isPixelMode()) is the other way round: it hears Art-Net
     *  or sACN, so each universe it reaches has to go out that way, to its IP
     *  (or broadcast), as consecutive universe numbers -- WLED takes the ones
     *  after its start universe for the LEDs past the first. Through the WLED
     *  output it is WledOtherOutput ("WLED"). @p detail for WledOutOfOrder:
     *  the numbers they go out as.
     *
     *  Patched as its LEDs over DDP (Network (WLED pixels, DDP):
     *  WledFixture::sendsDdp()), each universe it reaches goes out through
     *  the DDP output to its IP, at the place in its run that universe holds
     *  (ddpPart()); anything else there is WledOtherOutput ("ArtNet"...), a
     *  place that is not its own WledStale. */
    static WledRoute wledRoute(Doc *doc, const Fixture *fx, QString *detail = NULL);

    /** Where universe @p k (0: its first) of a DDP pixel WLED goes in its
     *  run of LEDs: the DDP output's "ddpAddress" (1-based channel its part
     *  starts at there), "ddpChannels", "ddpOffset" (the byte on the device)
     *  and "ddpPixel" (3, or 4 for RGBW). */
    struct DdpPart
    {
        int address = 1;
        int channels = 0;
        int offset = 0;
        int pixel = 3;
    };
    static DdpPart ddpPart(const Fixture *fx, int k);

    /** How many universes a WLED patched as its LEDs by DDP takes (as it
     *  would lie from channel 1 when not patched yet), 0 for any other
     *  fixture. plan() gives such a WLED that run of universes of its own,
     *  from channel 1; apply() then aims them through the DDP output
     *  (routeWledPixels()). */
    static int ddpUniverses(const Fixture *fx);

    /** Put each of @p fixtureIds that is a WLED by its own API and not
     *  routed (wledRoute()) where it is heard: a universe of its own for its
     *  IP -- or the one already sent to that IP -- patched to the WLED output
     *  with its address and channels. Unpatched ones (just added) are
     *  patched; patched ones move, except one alone on a WLED universe that
     *  only needs its output re-aimed, which stays. A universe carrying other
     *  fixtures or going out another way is never repatched: the fixture
     *  leaves it. Returns how many were put right; @p problems as apply().
     *  @p undo, when given, is set to what puts it all back (the universes
     *  it touched and made, and where each fixture was) -- one step. */
    int routeWled(const QList<quint32> &fixtureIds, QStringList *problems = NULL,
                  std::function<void()> *undo = NULL);

    /** The WLEDs among @p fixtureIds patched as their LEDs (Art-Net or
     *  sACN): each on a run of universes of its own -- the ones it is on when
     *  nothing else is on them, else the first free run (no fixture, no
     *  output, no node port), else new ones -- from channel 1, each out as
     *  Art-Net (or the sACN its first already has) to its IP, numbered on
     *  from its first. routeWled() does this for them. */
    int routeWledPixels(const QList<quint32> &fixtureIds, QStringList *problems = NULL,
                        std::function<void()> *undo = NULL);

    /** The Art-Net (or sACN) universe number universe @p universe goes out
     *  as, -1 when it has no such output. */
    static int networkUniverseNumber(Doc *doc, quint32 universe, QString *plugin = NULL);

    /*********************************************************************
     * Art-Net / sACN network fixtures
     *********************************************************************/

    /** Where a network fixture that speaks Art-Net or sACN itself (Network,
     *  not WLED by its API) stands: it hears its universe only when an
     *  Art-Net or sACN output of that universe reaches its IP -- unicast to
     *  it, or broadcast / multicast on its network. */
    enum NetRoute
    {
        NetRouted,          //!< as it should be (or not such a fixture, or no IP)
        NetNotPatched,      //!< in the inventory
        NetNoOutput,        //!< its universe has no output
        NetOtherOutput,     //!< its universe goes out another way (DMX USB, OSC, WLED...)
        NetOtherIp,         //!< unicast to another IP
        NetOtherNetwork     //!< broadcast / multicast on a network its IP isn't on
    };
    /** @p fx's route. @p detail: the other output's plugin (NetOtherOutput),
     *  the IP it goes to instead (NetOtherIp), or the network it goes out on
     *  (NetOtherNetwork). */
    static NetRoute networkRoute(Doc *doc, const Fixture *fx, QString *detail = NULL);
    /** The same for whatever is on @p universe, sent to @p ip. */
    static NetRoute universeReaches(Doc *doc, quint32 universe, const QString &ip,
                                    QString *detail = NULL);

    /** Does an output of @p plugin on the line called @p lineName, with
     *  plugin parameters @p params, reach @p ip? NetRouted when it does;
     *  else why not, with @p detail as for networkRoute(). */
    static NetRoute outputReaches(const QString &plugin, const QString &lineName,
                                  const QMap<QString, QVariant> &params, const QString &ip,
                                  QString *detail = NULL);

    /** Aim @p universe's output at @p ip, as each protocol does it: Art-Net
     *  "outputIP"; sACN unicast ("multicast" off, "ucastIP") -- E1.31 has no
     *  "outputIP". An Art-Net node already heard at @p ip (ArtPollReply) also
     *  sets the Port-Address to one its ports listen on. By the rules of
     *  fixtureOutputPlan(): a universe with no output gets one on the
     *  interface whose network holds @p ip (the protocol of another network
     *  universe first, else Art-Net, else sACN); nothing is opened for an
     *  empty, malformed or broadcast address or one no interface is on.
     *  Returns false (and says why in @p problem) when nothing was aimed;
     *  true too for an empty @p ip on a universe that already has a network
     *  output (left as it is). */
    bool aimUniverseAt(quint32 universe, const QString &ip, QString *problem = NULL);

    /** What happens to @p universe's output when the patch puts it on a node
     *  port drawn on the plot (Patch's Apply, routeNodeOutputs()). */
    enum NodeOutput
    {
        NodeOutputNone,         //!< no node carries it, or the universe already has an output
        NodeOutputSets,         //!< Apply will send it to the node's IP
        NodeOutputNoIp,         //!< its node is Art-Net/sACN but has no IP to send to
        NodeOutputBadIp,        //!< the node's IP is not a plain IPv4 host address
        NodeOutputBroadcast,    //!< the node's IP is a broadcast address: never aimed at
        NodeOutputNoInterface,  //!< no interface of that protocol on the node's network
        NodeOutputByHand,       //!< the node is a USB interface or a wireless link
        NodeOutputShared        //!< more than one node on the plot carries it: neither is aimed at
    };
    /** What routeNodeOutputs() does for one universe, and what the Patch
     *  dialog says about it before Apply. */
    struct NodeOutputPlan
    {
        NodeOutput what = NodeOutputNone;
        QString node;           //!< the node's name ("A and B" when shared)
        QString ip;             //!< NodeOutputSets: where it is sent
        QString plugin;         //!< NodeOutputSets: "ArtNet" or "E1.31"
        QString line;           //!< NodeOutputSets: the interface (its address)
        quint32 lineIndex = 0;  //!< NodeOutputSets: that interface's line
        QString numbering;      //!< NodeOutputSets: "Art-Net 0:0:1", "sACN universe 2"
        QString note;           //!< NodeOutputSets: something to check on the node
        QString problem;        //!< otherwise: why it is left, and where to set it
        quint32 universe = 0;   //!< the universe this is about
        /** NodeOutputSets: the universe's own Art-Net/sACN output is
         *  re-aimed (a network fixture's), rather than one opened. */
        bool reaim = false;
        /** A network fixture's IP decided it (its name), not a plot node:
         *  then node is that name too. */
        QString fixture;
    };
    /** What routeNodeOutputs() would do for @p universe. @p nodeHint /
     *  @p portHint: the node port the plan gives the universe
     *  (Assignment::nodeIndex / portIndex) when no port carries it yet.
     *  The node's IP must be a plain IPv4 unicast address written in full,
     *  and is sent only on the interface whose network holds it
     *  (QLCIOPlugin::lineForUnicast(): the narrowest, never a VPN); never
     *  that network's broadcast or network address, and never on a line
     *  whose network cannot be told. */
    NodeOutputPlan nodeOutputPlan(quint32 universe, int nodeHint = -1, int portHint = -1) const;

    /** What apply() does to the output of @p universe for a network fixture
     *  (Art-Net, not WLED) at @p ip, called @p fixtureName: as for a node
     *  (nodeOutputPlan()) -- a plain IPv4 unicast address in full, on the
     *  interface whose network holds it, never that network's broadcast or
     *  own address. A universe with an Art-Net/sACN output already is
     *  re-aimed (reaim), unless that output's interface is not on the
     *  fixture's network, is not the line lineForUnicast() gives for
     *  @p ip (a VPN, or a narrower network elsewhere), or its network
     *  cannot be told (interface down, loopback): then NodeOutputNoInterface,
     *  with why. One with any other output is left; one with
     *  none gets one, on the protocol another network universe uses, else
     *  Art-Net, else sACN. An empty @p ip opens nothing (NodeOutputNoIp). */
    NodeOutputPlan fixtureOutputPlan(quint32 universe, const QString &ip, const QString &fixtureName) const;

    /** What apply(@p assignments) does to outputs, one entry per universe
     *  it sets or leaves with a reason, worked out the way apply() does:
     *  only the assignments it will carry out (a mode it may not change,
     *  or one already in place, is not moved), a node-port hint only where
     *  it claims the port. A universe with a moved network fixture goes
     *  to that fixture's IP (one IP per universe: two differing IPs aim at
     *  neither; nor is a universe's output re-aimed when it also feeds
     *  other fixtures or a plot node at another address: NodeOutputShared);
     *  one whose network fixtures have no IP, or that has none,
     *  goes to the plot node that carries it (nodeOutputPlan()); a WLED
     *  fixture's universe is WLED's. The Patch dialog shows this before
     *  Apply. */
    QList<NodeOutputPlan> outputPlans(const QList<Assignment> &assignments) const;

    /** The plot's network is not decoration: a universe on a node port that
     *  has no output yet is sent to that node, as the node's protocol says
     *  (Art-Net: "ArtNet", sACN: unicast "E1.31") on the interface that is on
     *  the node's network (nodeOutputPlan()). Unicast only: a node with no
     *  IP, a malformed or broadcast IP, no interface on its network, or a
     *  universe two nodes carry is left (and said in @p problems, with where
     *  to set it; Apply passes none, the Patch dialog says it first). An
     *  output somebody set is never changed. Never a default target: nothing
     *  goes to Art-Net 0:0:0 or to a broadcast address on the strength of a
     *  patch. @p undo, when given and something was set, puts the outputs
     *  back as they were. Returns how many universes got an output. */
    int routeNodeOutputs(const QList<quint32> &universes, QStringList *problems = NULL,
                         std::function<void()> *undo = NULL);

    /** After apply(): how many universes' outputs it set (to a plot node
     *  or a network fixture's IP, opened or re-aimed), and the one function
     *  that puts all of those outputs back (empty when none were set). */
    int nodeOutputsSet() const { return m_nodeOutputsSet; }
    std::function<void()> nodeOutputsUndo() const { return m_nodeOutputsUndo; }

    /** Put each of @p fixtureIds that is an Art-Net/sACN network fixture
     *  and not routed (networkRoute()) where it is heard, keeping its DMX
     *  address (the device listens there): on the universe already sent to
     *  its IP when that one has room, else re-aiming its own universe when
     *  everything on it is at that IP, else on a universe of its own sent
     *  to it. Whether an output can be sent there is checked first
     *  (fixtureOutputPlan()): when it cannot (no interface on its network,
     *  a routed subnet, an address no device has), the fixture is not
     *  moved and @p problems says why. Unpatched ones are left alone
     *  (Patch does that). Returns how
     *  many were put right; @p problems and @p undo as routeWled(). */
    int routeNetwork(const QList<quint32> &fixtureIds, QStringList *problems = NULL,
                     std::function<void()> *undo = NULL);

    /** A universe sent to an Art-Net node that answers, on a Port-Address
     *  none of its output ports listens to: the node takes nothing. */
    struct PortMismatch
    {
        quint32 universe = 0;
        QString nodeIp;
        QString nodeName;
        quint32 sends = 0;          //!< the Port-Address the universe goes out on
        QList<quint32> listens;     //!< the node's output ports' Port-Addresses
        /** A port none of the other universes sent to that node uses, or -1 */
        int suggest = -1;
    };
    /** Every such universe, from what the Art-Net plugin has heard. */
    static QList<PortMismatch> artNetPortMismatches(Doc *doc);
    /** "0:0:15" for Port-Address 15. */
    static QString portAddressText(quint32 portAddress);

    /** The name the show's own universe naming gives @p universe for what is
     *  on it now. The scheme is learned from the names it has -- "U17-US1-1",
     *  "U65-US1-Tops": a prefix, the universe's number padded as they pad
     *  it, then what is on it -- and what is on it is its fixtures' names
     *  ("Lantern #1" reads "Lantern-1"; several, what their names share).
     *  A show with no such scheme gets just that. Empty when nothing is on
     *  it. apply() names a universe this way when it patches onto one still
     *  called "Universe N"; a name somebody gave is never changed. */
    static QString universeNameFor(Doc *doc, quint32 universe);

    /*********************************************************************
     * Like structures, patched alike
     *********************************************************************/

    /** What @p fixtureId is mounted on, as "truss:2", "tower:0", "pipe:4" or
     *  "platform:1"; empty when it stands free. */
    static QString mountKey(Doc *doc, quint32 fixtureId);
    /** A structure's name, from its key ("T-2"). */
    static QString structureName(Doc *doc, const QString &key);
    /** Every fixture on the structure @p key, in their order on it: along
     *  a truss or up a pipe, shelf by shelf up a tower, across a deck. */
    static QList<quint32> fixturesOn(Doc *doc, const QString &key);
    /** The other structures of the same kind carrying the same fixtures --
     *  the same models in the same modes, in the same order -- as @p key:
     *  the other three towers when one is picked. */
    static QStringList likeStructures(Doc *doc, const QString &key);

    /** Patch @p targets the way @p pattern is patched ("the lights on T1, 2,
     *  3, 4 should all be addressed the same"): each fixture takes the
     *  address of the one in the same place on the pattern -- paired in
     *  their order on it -- in its own structure's universe. That universe is
     *  where the target's first fixture is, and the rest follow the
     *  pattern's universes from there. A target with a different number or
     *  kind of fixtures is paired as far as it goes and said so in
     *  @p problems; one with nothing patched is left alone (it has no
     *  universe to keep). Pure, like plan(): the Patch view shows it. */
    QList<Assignment> matchLike(const QString &pattern, const QStringList &targets,
                                QStringList *problems = NULL) const;

private:
    Doc *m_doc;
    bool m_useProximity;
    /** One undo for all of @p plans' NodeOutputSets: open each fresh output
     *  (if the universe still has none) or re-aim it. */
    int setOutputs(const QList<NodeOutputPlan> &plans, std::function<void()> *undo);
    /** The shared half of nodeOutputPlan() / fixtureOutputPlan(): @p ip
     *  checked and given a line of the first of @p plugins that has one on
     *  its network (or @p existing's line, re-aimed). @p who names it in
     *  problems, @p fixHere says where its IP is corrected. */
    NodeOutputPlan unicastPlan(quint32 universe, const QString &ip, const QStringList &plugins,
                               const QString &who, const QString &fixHere, int port,
                               OutputPatch *existing) const;

    int m_nodeOutputsSet = 0;
    std::function<void()> m_nodeOutputsUndo;
};

/** @} */

#endif
