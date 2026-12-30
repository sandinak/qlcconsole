/*
  Q Light Controller Plus
  qlcioplugin.h

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#ifndef QLCIOPLUGIN_H
#define QLCIOPLUGIN_H

#include <QStringList>
#include <QVector>
#include <QPair>
#include <QtPlugin>
#include <QVariant>
#include <QObject>
#include <QMutex>
#include <climits>
#include <QMap>
#include <functional>

#define PLUGIN_UNIVERSECHANNELS "UniverseChannels"

/* Define a cross platform sleep method */
#if defined(WIN32) || defined(Q_OS_WIN)
#include <windows.h>
#else
#include <unistd.h>
#define Sleep(x) usleep((x)*1000)
#endif

/**
 * QLCIOPlugin is an interface for all input/output plugins.
 *
 * Each plugin must provide at least one output and/or input line in order
 * to work at all. Then again, if there are no such devices currently
 * connected to the computer that would be supported by the plugin, the plugin
 * can choose to provide no lines at all (until the user plugs in a supported
 * device).
 *
 * When QLC has successfully loaded a plugin, it will call init() exactly
 * once for that plugin. After that, it is assumed that either the
 * plugin auto-senses the devices it supports or the user must manually try
 * to search for new devices through a custom configuration dialog that can be
 * opened with configure().
 *
 * Plugins should not leave any resources open unless open() is called. And
 * even then, the plugin should open only such resources that are needed for
 * the specific I/O line given in the call to openOutput() or openInput().
 * Respectively, when closeOutput() or closeInput() is called, the plugin
 * should relinquish all resources associated to the closed line (unless
 * shared with other lines).
 */

#define QLCIOPLUGINS_UNIVERSES   4

typedef struct
{
    /** The plugin input line patched to a QLC+ universe.
     *  Set to UINT_MAX if not patched */
    quint32 inputLine;

    /** The map of custom parameters (if any available) set by
     *  the user for an input line, if patched.
     *  This is empty if no custom parameters are set or
     *  if the plugin works on default parameters. */
    QMap<QString, QVariant>inputParameters;

    /** The plugin output line patched to a QLC+ universe.
     *  Set to UINT_MAX if not patched */
    quint32 outputLine;

    /** The map of custom parameters (if any available) set by
     *  the user for an output line, if patched.
     *  This is empty if no custom parameters are set or
     *  if the plugin works on default parameters. */
    QMap<QString, QVariant>outputParameters;

} PluginUniverseDescriptor;

class QLCIOPlugin : public QObject
{
    Q_OBJECT

    /*************************************************************************
     * Initialization
     *************************************************************************/
public:
    /**
     * De-initialize the plugin. This is the last thing that is called
     * for the plugin so make sure nothing is lingering in the twilight
     * after this call. The default implementation does nothing but needs
     * to be in-place for C++ sake.
     *
     * All plugins must implement their own destructors.
     */
    virtual ~QLCIOPlugin() { /* NOP */ }

    /**
     * Initialize the plugin. Since plugins cannot have a user-defined
     * constructor, any initialization prior to opening any HW must be
     * done through this second-stage initialization method. This method is
     * called exactly once after each plugin has been successfully loaded
     * and before calling other plugin interface methods.
     *
     * This is a pure virtual method that must be implemented by all plugins.
     */
    virtual void init() = 0;

    /**
     * Get the plugin's name. Plugin's name must not change over time.
     *
     * This is a pure virtual method that must be implemented by all plugins.
     */
    virtual QString name() const = 0;

    /** Plugin's I/O capabilities */
    enum Capability {
        Output      = 1 << 0,
        Input       = 1 << 1,
        Feedback    = 1 << 2,
        Infinite    = 1 << 3,
        RDM         = 1 << 4,
        Beats       = 1 << 5
    };

    /**
     * Get plugin capabilities as an OR'ed bitmask
     *
     * This is a pure virtual method that must be implemented by all plugins.
     */
    virtual int capabilities() const = 0;

    /**
     * Get the plugin's description info.
     *
     * This is a pure virtual method that must be implemented by all plugins.
     */
    virtual QString pluginInfo() const = 0;

    /** Invalid input/output number */
    static quint32 invalidLine() { return UINT_MAX; }

    /*************************************************************************
     * Outputs
     *************************************************************************/
public:
    /**
     * Open the specified output line so that the plugin can start sending
     * DMX data through that line.
     *
     * This is a virtual method that must be implemented by a plugin exposing output lines.
     *
     * @param output The output line to open
     * @param universe the QLC+ universe index this line is going to be patched to
     */
    virtual bool openOutput(quint32 output, quint32 universe);

    /**
     * Close the specified output line so that the plugin can stop
     * sending output data through that line.
     *
     * This is a virtual method that must be implemented by a plugin exposing output lines.
     *
     * @param output The output line to close
     */
    virtual void closeOutput(quint32 output, quint32 universe);

    /**
     * Get a list of output line names. The names must be always in the
     * same order i.e. the first name is the name of output line number 0,
     * the next one is output line number 1, etc..
     *
     * This is a virtual method that must be implemented by a plugin exposing output lines.
     *
     * @return A list of available output names
     */
    /**
     * One device a plugin has discovered on a line -- an Art-Net node, an
     * sACN source, a USB widget. Deliberately protocol-neutral strings rather
     * than a union of every protocol's fields: the UI needs to render a tree,
     * not interpret the contents.
     *
     * This exists because the plugin interface previously exposed discovered
     * hardware only through pluginInfo()/outputInfo() HTML. The console was
     * receiving a full description of every Art-Net node roughly once a second
     * and the only way for the UI to reach it was to parse a rendered string.
     */
    struct Device
    {
        Device() : line(QLCIOPlugin::invalidLine()), rdmCapable(false) {}
        quint32 line;           //!< the plugin line it was discovered on
        QString name;           //!< human name, e.g. "CR041R"
        QString address;        //!< transport address, e.g. "172.18.2.10"
        QString hardwareId;     //!< MAC, serial, or empty
        QString detail;         //!< one line of extra description
        QString status;         //!< last reported status, or empty
        /** Something the operator has to act on before this device is usable,
         *  e.g. "not on this network: set its IP". Empty when all is well. */
        QString attention;
        QStringList portLabels; //!< one label per physical port
        QList<quint32> portUniverses; //!< protocol universe per port, parallel to portLabels
        /** The node's own number for each of those ports (1-based), parallel
            to portLabels: only some of a node's ports may be listed (Art-Net
            lists output ports), so position + 1 is not always the number
            printed on the box. Empty means position + 1. */
        QList<int> portNumbers;
        bool rdmCapable;
        /**
         * Everything else the plugin happens to know, as ordered name/value
         * pairs for display. Ordered rather than a map because the order is
         * editorial -- identity first, then capability, then status -- and a
         * map would sort it alphabetically into nonsense.
         *
         * Deliberately open-ended: a protocol's discovery packet carries far
         * more than the fixed fields above (Art-Net's reply alone has OEM and
         * ESTA codes, DHCP capability, per-port status flags), and the UI has
         * no business knowing what any of it means. It renders what it is
         * handed.
         */
        QList<QPair<QString, QString> > properties;
    };


    /**
     * Devices this plugin has discovered. Default is none, so a plugin that
     * has no concept of discovery (USB widgets, MIDI ports -- the line IS the
     * device) needs to do nothing.
     */
    virtual QList<Device> discoveredDevices() const { return QList<Device>(); }

    virtual QStringList outputs();

    /**
     * Provide an informational text regarding the specified output line.
     * This text is shown to the user.
     *
     ** This is a virtual method that must be implemented by a plugin exposing output lines.
     *
     * @param output The output to get info from
     */
    virtual QString outputInfo(quint32 output);

    /**
     * Write the contents of a DMX universe to the plugin. The size of the
     * universe can be anything between 0 and 512.
     *
     * @param output The output universe to write to
     * @param universe The universe data to write
     */
    virtual void writeUniverse(quint32 universe, quint32 output, const QByteArray& data, bool dataChanged);

    /**
     * Show only (R9-1): everything given to writeUniverse() for @p output
     * and @p universe so far is on the wire before this returns. The engine
     * calls it after a line's closing frame, before the line is closed or
     * retargeted. A plugin that sends inside writeUniverse() (Art-Net,
     * E1.31) needs nothing; one that sends from its own thread or timer
     * (a USB widget's send thread, WLED) sends the latest frame now.
     */
    virtual void flushOutput(quint32 output, quint32 universe);

    /**
     * Review 12 F6: forget @p universe on @p output without closing the
     * line -- another universe still sends there (a patch held off a
     * device that another universe now has). Nothing of @p universe is
     * written there again; the device stays open for the other one.
     */
    virtual void forgetOutput(quint32 output, quint32 universe);

    /**
     * Show only (R9-1, review 10 M2): the engine's builder of the frame a
     * line that stops receiving @p universe is sent last (the Show-only
     * channels at safe). Set by the engine for every loaded plugin; a
     * plugin whose lines go away under it (a USB device unplugged, a
     * rescan) asks it for each open output before it lets go of it.
     */
    typedef std::function<bool(quint32 universe, QByteArray &frame)> ClosingFrameSource;
    /** @p owner: who set it (the engine's InputOutputMap), so it alone
     *  clears it (clearClosingFrameSource()) when it goes */
    void setClosingFrameSource(const ClosingFrameSource &source, const void *owner);
    void clearClosingFrameSource(const void *owner);

protected:
    /** The closing frame for @p universe (see setClosingFrameSource()):
     *  false when there is none to send. Takes the universe's frame lock:
     *  never call it holding a lock writeUniverse() takes. */
    bool closingFrameFor(quint32 universe, QByteArray &frame) const;
    /** The open output lines and the universe each sends (m_universesMap) */
    QList<QPair<quint32, quint32> > openOutputLines() const;

private:
    ClosingFrameSource m_closingFrameSource;
    const void *m_closingFrameOwner = nullptr;

public:

    /*************************************************************************
     * Inputs
     *************************************************************************/
public:
    /**
     * Open the specified input line so that the plugin can start receiving
     * data from that line.
     *
     * This is a virtual method that must be implemented by a plugin exposing input lines.
     *
     * @param input The input line to open
     * @param universe the QLC+ universe index this line is going to be patched to
     */
    virtual bool openInput(quint32 input, quint32 universe);

    /**
     * Close the specified input line so that the plugin can stop sending input
     * data from that line.
     *
     * This is a virtual method that must be implemented by a plugin exposing input lines.
     *
     * @param input The input line to close
     */
    virtual void closeInput(quint32 input, quint32 universe);

    /**
     * Get a list of input line names. The names must be always in the
     * same order i.e. the first name is the name of input line number 0,
     * the next one is input line number 1, etc.. These indices are used
     * with openInput() and closeInput().
     *
     * This is a virtual method that must be implemented by a plugin exposing input lines.
     *
     * @return A list of available input names
     */
    virtual QStringList inputs();

    /**
     * Provide an informational text regarding the specified input line.
     * This text is shown to the user.
     *
     * This is a virtual method that must be implemented by a plugin exposing input lines.
     *
     * @param input If specified, information for the given input line is
     *              expected. Otherwise provides information for the plugin
     */
    virtual QString inputInfo(quint32 input);

    /**
     * If the device support this feature, this is the method to send data back for
     * visual feedback
     *
     * @param universe the universe where to send the feedback
     * @param inputLine the input line where to send the feedback
     * @param channel the channel number where to send the feedback
     * @param value the actual value of the channel
     * @param key a string to identify a channel by name (ATM used only by OSC)
     */
    virtual void sendFeedBack(quint32 universe, quint32 inputLine,
                              quint32 channel, uchar value, const QVariant &params);

signals:
    /**
     * Tells that the value of a channel in an input line has changed and needs
     * to be reacted to (if applicable). This is practically THE WAY for
     * input plugins to provide input data to QLC.
     *
     * @param universe The universe ID detected from the data received.
     *                 This is irrelevant for most of the plugins, but
     *                 for network plugins like ArtNet and E1.31 this is
     *                 fundamental if the same line is connected to several
     *                 universes
     * @param input The input line whose channel has changed value
     * @param channel The channel that has changed its value
     * @param value The newly-changed channel value
     * @param key a string to identify a channel by name (ATM used only by OSC)
     */
    void valueChanged(quint32 universe, quint32 input, quint32 channel, uchar value, const QString& key = 0);

    /**
     * The same value, said on the device's own thread as it is read, before
     * valueChanged() for it is queued to the plugin's (main) thread. Only for
     * what must never wait for a busy main thread: the spotter's Hold let go
     * and their Kill (InputPatch, HazardFastPath). A plugin whose devices are
     * read on their own thread emits it, ahead of each value it will also
     * send as valueChanged(); connect to it directly, and do next to nothing.
     *
     * Never for a value the plugin may still change or hold back (a stick's
     * rest and dead zone): that one goes out as valueChanged() alone.
     */
    void inputReadAtOnce(quint32 input, quint32 channel, uchar value);

    /**
     * Tells that an absolute timeline position has been received on an input
     * line (e.g. MIDI Time Code). Unlike valueChanged() this carries a full
     * 32-bit position rather than a single channel value, so it is delivered
     * on a dedicated signal that the engine's timecode source consumes.
     *
     * @param universe The universe ID detected from the data received
     * @param input The input line the timecode arrived on
     * @param msPosition Absolute timeline position in milliseconds
     * @param fps Nominal frame rate reported by the timecode source
     */
    void timeCodeChanged(quint32 universe, quint32 input, quint32 msPosition, uchar fps);

    /**
     * A whole System Exclusive message arrived (F0 ... F7) -- MIDI Show
     * Control, for one. Only the MIDI plugin sends it.
     *
     * @param universe The universe ID detected from the data received
     * @param input The input line it arrived on
     * @param sysEx The message, F0 to F7
     */
    void sysExReceived(quint32 universe, quint32 input, const QByteArray &sysEx);

    /*************************************************************************
     * Configure
     *************************************************************************/
public:
    /**
     * Invoke a configuration dialog for the plugin.
     *
     * This is a virtual method that must be implemented by a plugin that
     * allow a specific configuration.
     * However, if there's nothing to configure (canConfigure() returns false),
     * the implementation can be left completely empty.
     */
    virtual void configure();

    /**
     * Check, whether calling configure() on a plugin has any effect. If this
     * method returns false, the plugin cannot be configured by the user.
     *
     * This is a virtual method that must be implemented by a plugin that
     * allow a specific configuration.
     *
     * @return true if the plugin can be configured, otherwise false.
     */
    virtual bool canConfigure() const;

    /**
     * A human-readable description of a line, beyond the identifier returned
     * by outputs()/inputs().
     *
     * Deliberately separate from those lists rather than folded into them:
     * a patch stores the line's STRING and matches it back on load
     * (InputOutputMap::setOutputPatch), so decorating the identifier would
     * break every workspace already saved against the bare one. This is for
     * display only -- an Art-Net line, for instance, can say which NIC it is,
     * which is the part an operator recognises and the part an IP does not
     * tell them.
     *
     * The default is empty: a plugin with nothing extra to say says nothing.
     */
    virtual QString lineDescription(quint32 line, bool output) const
    { Q_UNUSED(line) Q_UNUSED(output) return QString(); }

    /**
     * True when this plugin's lines exist only because hardware is attached.
     *
     * The distinction matters to anything that filters lines by whether they
     * are worth showing. Art-Net, E1.31, OSC and Loopback synthesise a line
     * per network interface (or out of nothing at all), so they always have
     * lines and almost none of them are interesting -- they earn their place
     * by carrying a patch or by a node answering on them. A DMX USB, HID or
     * MIDI line is the opposite: it exists because something is plugged in.
     * For those, existing IS the discovery, and hiding an unpatched one hides
     * the widget the operator just connected.
     */
    virtual bool linesAreHardware() const { return false; }

    /**
     * True for the outputs a universe with Show-only fixtures (lasers,
     * foggers, flame) may use -- N1 in engine/src/outputpatch.h. Only
     * Art-Net, E1.31/sACN and WLED say so; every other plugin (USB DMX,
     * DMX4Linux, SPI, OLA, UART, GPIO, MIDI, HID, Loopback, OSC, anything
     * unknown) is refused for them.
     */
    virtual bool isNetworkDmxOutput() const { return false; }

    /**
     * True when a patch on this plugin can be aimed at a specific target on
     * the far end -- a node address plus a port on it -- rather than simply
     * leaving by the line.
     *
     * Art-Net is currently the only one: a patch carries an "outputIP" and an
     * "outputUni" naming the node and port to unicast to. Nothing equivalent
     * exists for a DMX USB widget, where the line IS the device and the cable
     * IS the destination, nor for the other network protocols, which have no
     * such parameter to set. Asking an operator for a target address on those
     * is asking a question with no answer.
     */
    virtual bool supportsOutputTargets() const { return false; }

    /**
     * Ask one specific address whether it is there.
     *
     * Discovery is passive and broadcast-shaped, which answers "what is on my
     * segment" and cannot answer "is THAT node alive" -- the node on another
     * subnet, reached by unicast through a router, never sees a broadcast poll
     * and so is indistinguishable from one that is switched off. That is
     * precisely the node somebody had to declare by hand.
     *
     * Deliberately not an ICMP ping: this asks in the protocol's own terms, so
     * a reply means "an Art-Net node answered", not "something at that address
     * has a TCP/IP stack". It also needs no elevated privileges, and any reply
     * arrives through the normal discovery path -- so a node that answers stops
     * being a hand-declared guess and becomes a discovered device, with its
     * real port list.
     *
     * Returns true if a probe was actually sent. The ANSWER, if any, arrives
     * asynchronously; there is nothing to wait for here.
     */
    virtual bool probeTarget(const QString &address)
    { Q_UNUSED(address) return false; }

    /**
     * Find a line whose network shares a subnet with @p identity -- an
     * address string previously returned by outputs()/inputs() and saved
     * against a patch, that no longer exactly matches any line this plugin
     * offers right now.
     *
     * The exact address changing does not mean the network is gone: DHCP
     * re-leases, and the same workspace opened on different hardware
     * plugged into the same physical segment gets a different address on
     * that segment too. Both cases are still "this machine can reach that
     * network", just not through the specific address a patch happened to
     * be saved with -- worth resolving automatically rather than treating
     * as absent (see OutputPatch::isPending()) whenever a plugin has enough
     * of a notion of "subnet" to tell.
     *
     * Returns the matching line index, or -1 if this plugin has no concept
     * of subnets (the default) or nothing here matches.
     */
    virtual int lineOnSameSubnet(const QString &identity) const
    { Q_UNUSED(identity) return -1; }

    /**
     * The output line to unicast to device @p address on (the Patch
     * planner's): the line whose interface's network holds it -- the
     * narrowest when networks overlap -- and never a VPN or other tunnel.
     * Not lineOnSameSubnet(), which decides where a saved show's lines go
     * when it loads and keeps its own rule.
     *
     * When two lines' networks are equally narrow (Wi-Fi and Ethernet both
     * on the show's /24), @p preferred wins the tie if it is one of them
     * and not a tunnel; else the first listed does.
     *
     * Returns -1 if this plugin has no concept of subnets (the default) or
     * nothing here matches.
     */
    virtual int lineForUnicast(const QString &address, int preferred = -1) const
    { Q_UNUSED(address) Q_UNUSED(preferred) return -1; }

    /**
     * The address and prefix length of output @p line's interface, as
     * "a.b.c.d/p" ("10.0.0.2/24"), so a caller can tell that network's own
     * and broadcast addresses from a device's. Empty when this plugin has
     * no concept of subnets (the default) or there is no such line.
     */
    virtual QString lineNetwork(quint32 line) const
    { Q_UNUSED(line) return QString(); }

    /**
     * Sends one show-control message out of @p output, outside any universe
     * (a GO to QLab): the OSC plugin sends the ready OSC packet in @p message
     * to @p address:@p port from that line's socket; the MIDI plugin sends
     * @p message (F0 ... F7) as System Exclusive on that output. The
     * default sends nothing.
     *
     * @return true when the message was handed to the line.
     */
    virtual bool sendShowControl(quint32 output, const QByteArray &message,
                                 const QString &address = QString(), quint16 port = 0)
    { Q_UNUSED(output) Q_UNUSED(message) Q_UNUSED(address) Q_UNUSED(port) return false; }

    /**
     * Can configureDevice() change the device at @p address (one of
     * discoveredDevices()) -- its network address, for an Art-Net node?
     */
    virtual bool canConfigureDevice(const QString &address) const
    { Q_UNUSED(address) return false; }

    /**
     * Open this plugin's own dialog for the device at @p address. Called
     * only from an explicit operator action; the dialog asks for
     * confirmation before anything is written to the device.
     */
    virtual void configureDevice(const QString &address)
    { Q_UNUSED(address) }

    /**
     * Re-enumerate hardware devices and update internal state.
     * Plugins that support hot-plug or need an explicit rescan can override
     * this; the default implementation does nothing.
     */
    virtual void rescan() {}

    /**
     * Targets this plugin is sending to that are in trouble, one line each
     * ("192.168.1.40 — not answering"), for the footer's "Not ready" list.
     * A plugin that can tell emits targetProblemsChanged() when this changes
     * -- never configurationChanged(), which reconnects every output.
     * Default: none.
     */
    virtual QStringList targetProblems() const { return QStringList(); }

    /**
     * The same kind of trouble, for one patched output: what is wrong with
     * where @p universe goes from @p output ("Art-Net to 172.18.2.50: not
     * reachable since 20:14"), one line each, for the Connections row that
     * patch is drawn on. Empty when it is fine or the plugin can't tell.
     * Changes are announced with targetProblemsChanged(), as above.
     */
    virtual QStringList outputProblems(quint32 output, quint32 universe) const
    { Q_UNUSED(output) Q_UNUSED(universe) return QStringList(); }

    /** One thing wrong with where a patched output goes */
    struct OutputTrouble
    {
        QString text;       //!< as outputProblems() says it
        QString address;    //!< the device or address it is about; empty when it isn't one
        bool gone = false;  //!< nothing gets there, or it stopped answering (not a fault it reports of itself)
    };
    /**
     * outputProblems() with what each is about, so that what one cause does
     * to many outputs can be said once (ui's OutputCauses): a node that
     * went, a network this computer has left. Default: the lines alone.
     */
    virtual QList<OutputTrouble> outputTroubles(quint32 output, quint32 universe) const
    {
        QList<OutputTrouble> list;
        const QStringList problems = outputProblems(output, universe);
        for (const QString &text : problems)
        {
            OutputTrouble t;
            t.text = text;
            list << t;
        }
        return list;
    }

    /** Whether where a patched output goes has answered since the app opened */
    enum TargetAnswer
    {
        AnswerUnknown,  ///< it can't: a broadcast nobody has claimed, sACN, a USB widget
        AnswerNone,     ///< it would, and hasn't yet
        AnswerHeard     ///< it has (outputProblems() says when it stopped)
    };
    /**
     * For what must be there before the show, a hazard above all. A device
     * that never answered is not one of outputProblems(): nodes are off
     * between calls, and an app that warns of each is ignored. @p target, when
     * given, is where it goes ("172.18.2.50"), for AnswerNone.
     */
    virtual TargetAnswer targetAnswer(quint32 output, quint32 universe, QString *target = nullptr) const
    { Q_UNUSED(output) Q_UNUSED(universe) Q_UNUSED(target) return AnswerUnknown; }

    /**
     * A device that runs its own looks (a WLED: the console sends "Chase, speed
     * 128", the device works out every LED) can say what it is SHOWING, LED by
     * LED -- for the rig view to draw the real thing.
     *
     * watchTargetPixels() starts (or stops) asking the device on @p universe;
     * asking costs network traffic, so only while something is watching. Calls
     * are counted: each true needs a false. targetPixels() is the latest
     * answer (0xRRGGBB, the first LED first), empty when there is none or it
     * is stale; targetPixelCount() how many LEDs the device says it drives
     * (0 = not known). targetPixelsChanged() fires when a new answer arrives.
     * Defaults: nothing to say.
     */
    virtual void watchTargetPixels(quint32 universe, bool watch)
    { Q_UNUSED(universe) Q_UNUSED(watch) }
    virtual QVector<quint32> targetPixels(quint32 universe) const
    { Q_UNUSED(universe) return QVector<quint32>(); }
    virtual int targetPixelCount(quint32 universe) const
    { Q_UNUSED(universe) return 0; }

    /**
     * Return a human-readable name for a specific input channel (axis/button)
     * on a given input line.  Plugins that load device profiles can override
     * this to return names like "Left Stick X".  The default returns an empty
     * string, which callers treat as "no profile name available".
     *
     * @param input   Input line index (device slot within the plugin)
     * @param channel Channel index (axis or button number within the device)
     */
    virtual QString inputChannelName(quint32 input, quint32 channel) const
    { Q_UNUSED(input); Q_UNUSED(channel); return QString(); }

    /**
     * Return the names of available device profiles for a given input line.
     * The default returns an empty list (no profiles).  HID plugin overrides
     * this to return loaded .qxhid profile names.
     *
     * @param input  Input line index; ignored by default (profiles aren't
     *               per-line in HID — all are globally available).
     */
    virtual QStringList inputDeviceProfileNames(quint32 input) const
    { Q_UNUSED(input); return QStringList(); }

    /**
     * Return the channel index (axis number) assigned to a semantic slot
     * ("pan", "tilt") on a given input line, or -1 if not found.
     * Used by ProgrammerController to auto-bind axes without manual capture.
     */
    virtual int inputAxisForSlot(quint32 input, const QString &slot) const
    { Q_UNUSED(input); Q_UNUSED(slot); return -1; }

    /**
     * Return the action string associated with a button channel on a given
     * input line, or an empty string if none.  Channels that are buttons
     * start after the axis channels (channel >= axisCount).
     */
    virtual QString inputButtonAction(quint32 input, quint32 channel) const
    { Q_UNUSED(input); Q_UNUSED(channel); return QString(); }

    /**
     * Return the standard gamepad ROLE of an input channel (axis or button)
     * on a given input line: "a", "b", "x", "y", "lb", "rb", "back", "start",
     * "ls", "rs", "guide", "dpad_up", "dpad_down", "dpad_left", "dpad_right"
     * for buttons, "lx", "ly", "rx", "ry", "lt", "rt" for axes -- or an empty
     * string when the profile does not say. Tools that use a gamepad as a
     * gamepad (Focus mode) map by role, so any controller whose profile
     * declares them works the same way.
     */
    virtual QString inputChannelRole(quint32 input, quint32 channel) const
    { Q_UNUSED(input); Q_UNUSED(channel); return QString(); }

    /**
     * Open an editor dialog for the named device profile associated with a
     * given input line.  The plugin shows its own editor UI (modal dialog).
     * The default does nothing — only plugins with editable profiles
     * (e.g. HID) need to override this.
     */
    virtual void editDeviceProfile(quint32 input, const QString &profileName, QWidget *parent)
    { Q_UNUSED(input); Q_UNUSED(profileName); Q_UNUSED(parent); }

    /**
     * Return the sensitivity multiplier from the device profile for a given
     * input line, or 1.0 if there is no profile / the plugin doesn't support it.
     */
    virtual float inputProfileSensitivity(quint32 input) const
    { Q_UNUSED(input); return 1.0f; }

    /**
     * Return the deadzone fraction from the device profile for a given input
     * line, or 0.05 if there is no profile / the plugin doesn't support it.
     */
    virtual float inputProfileDeadzone(quint32 input) const
    { Q_UNUSED(input); return 0.05f; }

    /**
     * How input line @p input is connected and read, for a person: the
     * transport, the model and how its reports are read ("Bluetooth LE ·
     * Xbox Series X|S Controller (045E:0B13) · read via GameController
     * framework"). Empty when the plugin can't tell.
     */
    virtual QString inputConnectionInfo(quint32 input) const
    { Q_UNUSED(input); return QString(); }

    /**
     * Why input line @p input is not delivering input, for a person ("macOS
     * is not letting qlcconsole read the controller..."), when the plugin
     * knows it is not; empty when it is, or might be.
     */
    virtual QString inputProblem(quint32 input) const
    { Q_UNUSED(input); return QString(); }

    /**
     * What kind of game controller input line @p input is, so the tools
     * call its controls by their own names (board Q170): "xbox",
     * "dualshock4", "dualsense" -- from the vendor and product IDs the
     * plugin knows. Empty when it can't tell, or it is not a game
     * controller; the engine then guesses from the profile (PadNames).
     */
    virtual QString inputDeviceKind(quint32 input) const
    { Q_UNUSED(input); return QString(); }

    /**
     * Where input line @p input's device is plugged in, so two of one
     * model are told apart when their names are the same (controller
     * jobs, docs/design/CONTROLLER_JOBS.md): the HID plugin gives the
     * USB port ("USB 14200000": macOS's location ID; Linux the joystick's
     * sysfs phys; Windows the HID device path). Stable while the device
     * stays in that port. Empty when the plugin can't tell (the default).
     */
    virtual QString inputDeviceLocation(quint32 input) const
    { Q_UNUSED(input); return QString(); }

    /**
     * Which device input line @p input reads now, as an id the plugin never
     * gives another device: the same while the device stays (whatever its
     * line becomes after another one goes), another once a different
     * device is on the line -- a pad replaced where it was, or another
     * shifted onto the line. The engine treats a patch whose device id
     * changed as a pad lost and a new one plugged in (board Q253's fourth
     * review). 0 when the plugin can't tell (the default): nothing is
     * concluded from it.
     */
    virtual quint64 inputDeviceId(quint32 input) const
    { Q_UNUSED(input); return 0; }

    /**
     * The USB vendor and product ID of input line @p input's device, as
     * "vvvv:pppp" in lower-case hex ("09e8:0028": an Akai APC40 mkII), so a
     * board is known on another computer whose system names its port
     * differently (macOS "APC40 mkII", Linux "APC40 mkII MIDI 1", Windows
     * "2- APC40 mkII"; docs/design/PORTABLE_DESKS.md). Empty when the plugin
     * can't tell, or the device is not on USB (the default).
     */
    virtual QString inputUsbId(quint32 input) const
    { Q_UNUSED(input); return QString(); }

    /**
     * The device that replaced device @p id where it was -- the same
     * physical device re-enumerated at its own path or port (a power
     * cycle, a sleep) -- following any chain of such replacements: its
     * inputDeviceId(). 0 when @p id was not replaced in place (it was
     * unplugged, or the plugin can't tell: the default). A patch follows
     * this, never a name: another pad of the same name that moved onto
     * the line is not the device that went (round-6 review).
     */
    virtual quint64 inputDeviceReplacement(quint64 id) const
    { Q_UNUSED(id); return 0; }

    /**
     * Diagnostics, for the Controller test window: while on, report every
     * raw input every device reads -- patched or not -- through
     * inputDiagnostic(). Returns false when the plugin has none to give
     * (the default). Calls are counted: each true needs a false.
     */
    virtual bool setInputDiagnostics(bool enable)
    { Q_UNUSED(enable); return false; }

    /**
     * Where input line @p input's sticks rest (a worn stick that does not
     * come back to the middle): one map per stick axis -- "channel",
     * "raw" (its reading, 0..255; -1 before the first), "rest" (where it
     * rests, -1..1), "learnt" (bool), "output" (the reading with the rest
     * taken out, 0..255, what every tool gets) and "deadzone". Empty when
     * the plugin does not correct for it (the default).
     */
    virtual QVariantList inputStickAxes(quint32 input) const
    { Q_UNUSED(input); return QVariantList(); }

    /**
     * Centre Sticks: learn where input line @p input's sticks rest again,
     * once they are let go -- inputSticksCentred() says when it is done.
     * False when the plugin can't (the default).
     */
    virtual bool centreInputSticks(quint32 input)
    { Q_UNUSED(input); return false; }

    /**
     * Set an arbitrary parameter useful for the plugin. This is similar
     * to Qt's setProperty
     *
     * @param universe the universe of the patched $line
     * @param line the input or output line where the parameter must be set
     * @param type the type of $line. Can be input or output
     * @param name A string containing the parameter name
     * @param value A QVariant value representing the parameter data
     */
    virtual void setParameter(quint32 universe, quint32 line, Capability type,
                              QString name, QVariant value);

    /**
     * When a custom parameter is set and the user revert back to defaults, this method
     * allow to remove a parameter from the map, so it won't get saved into the project XML
     *
     * @param universe the universe of the patched $line
     * @param line the input or output line where the parameter must be unset
     * @param type the type of $line. Can be input or output
     * @param name a string containing the parameter name
     */
    virtual void unSetParameter(quint32 universe, quint32 line, Capability type, QString name);

    /**
     * Return the map of custom parameters set on the specified $universe, $line and $type
     *
     * @param universe the universe of the patched $line
     * @param line the input or output line for the requested parameters
     * @param type the type of $line. Can be input or output
     * @return
     */
    virtual QMap<QString, QVariant> getParameters(quint32 universe, quint32 line, Capability type) const;

    /** True when the plugin's one output parameter entry for @p universe
     *  is @p line's. The plugin keeps ONE output line and one parameter
     *  map per universe (PluginUniverseDescriptor): a second leg of the
     *  universe on another line is not the owner and getParameters() reads
     *  {} for it, so its patch (OutputPatch) keeps and reads its own. */
    bool ownsOutputParameters(quint32 universe, quint32 line) const;

signals:
    /**
     * Tells that the plugin's configuration has changed. Usually this means
     * that an I/O line has dis/appeared. Used by the InputOutputManager to
     * re-read the plugin's current configuration.
     */
    void configurationChanged();

    /** targetProblems() has changed: the footer reads it again. Nothing is
     *  reconnected -- a device going quiet is not a new configuration. */
    void targetProblemsChanged();

    /** A device on @p universe has said what its LEDs are showing
     *  (targetPixels()). */
    void targetPixelsChanged(quint32 universe);

    /**
     * Diagnostics (setInputDiagnostics()): input line @p input, @p device
     * connected as @p connection (inputConnectionInfo()), reported its raw
     * input @p element ("Button 4", "Rz", "USB report byte 4 bit 4",
     * "GameController buttonA") as @p raw. It feeds @p channel (-1: none),
     * which now reads @p value (0..255; -1 for none).
     */
    void inputDiagnostic(quint32 input, const QString &device, const QString &connection,
                         const QString &element, int raw, int channel, int value);

    /**
     * A stick of input line @p input has sat still off the middle, past the
     * deadzone, with nothing else on the controller touched: channel
     * @p channel reads @p offset (-1..1). Once per controller until its
     * sticks are centred again (centreInputSticks()). Connect by name.
     */
    void inputStickDrift(quint32 input, int channel, double offset);

    /**
     * Centre Sticks on input line @p input is done; @p held sticks were
     * held off the middle and so left as they were. Connect by name.
     */
    void inputSticksCentred(quint32 input, int held);

protected:
    /**
     * This method is the ground for the creation of a map where
     * the universe/line associations are stored.
     * Once a line is added to the map, it is possible to add custom
     * parameters via the setParameter method
     *
     * @param universe The QLC+ universe index of the patched $line
     * @param line The plugin line (either physical device or network controller)
     * @param type The type of $line. Can be Input or Output
     */
    void addToMap(quint32 universe, quint32 line, Capability type);

    /**
     * Remove a line from the universe map. If a universe has no lines at all
     * it is removed completely from the map (thus losing the custom parameters
     * as well)
     *
     * @param universe The QLC+ universe index of the patched $line
     * @param line The plugin line (either physical device or network controller)
     * @param type The type of $line. Can be Input or Output
     */
    void removeFromMap(quint32 universe, quint32 line, Capability type);

protected:
    /**
     * Map which keeps track of how each QLC+ universe (quint32)
     * is patched against the plugin's physical devices or
     * network controllers (PluginUniverseDescriptor)
     */
    QMap<quint32, PluginUniverseDescriptor> m_universesMap;

    /*************************************************************************
     * RDM
     *************************************************************************/
public:
    /**
     * Send a RDM command. If the plugin doesn't support the RDM
     * capability, this function will return an empty result and result == false.
     *
     * @param result a true/false outcome for this function
     * @param line the line to be used for RDM transmission
     * @param command The RDM command to send (discovery, get, set, etc)
     * @param params A list of parameters specific to the command
     * @return a map of <key,value> results depending on the command sent
     */
    virtual bool sendRDMCommand(quint32 universe, quint32 line, uchar command, QVariantList params);

    /**
     * Send a RDM command to one port of one discovered device (a node),
     * whether or not any universe is patched there: what a rig-setup tool
     * needs, since a new node or a spare port has no patch. @a target is the
     * device's address as discoveredDevices() gives it, @a port its
     * protocol universe for that port (Device::portUniverses). With
     * @a flush, discovery asks the device to search its line again first.
     * Replies come by rdmValueChanged() and carry NODE_IP and PORT_ADDRESS.
     * Default: not supported (false).
     */
    virtual bool sendRDMToPort(quint32 line, const QString &target, quint32 port,
                               uchar command, QVariantList params, bool flush = false);

    /**
     * Why RDM can't work on output @a line, in words for the person at the
     * desk, before anything is sent: e.g. an Enttec USB Pro whose firmware
     * is the DMX-only build, which never answers RDM (a search would only
     * pause the line's DMX and find nothing). Empty: nothing known against.
     */
    virtual QString rdmProblem(quint32 universe, quint32 line) const
    { Q_UNUSED(universe) Q_UNUSED(line) return QString(); }

signals:
    /**
     * Notify the listeners that some RDM information has been processed
     *
     * @param universe the universe associated to the RDM data read
     * @param line the plugin line associated to the RDM data read
     * @param data
     */
    void rdmValueChanged(quint32 universe, quint32 line, QVariantMap data);

    /*************************************************************************
     * Rig network transmit gate
     *************************************************************************/
public:
    /**
     * The networks this plugin may transmit from, as "a.b.c.d/p" (IPv4).
     *
     * Set by the engine from the show's rig networks while the gate is on
     * (see InputOutputMap::transmitGateActive()); an empty list means no
     * restriction, which is also how a plugin starts. A network plugin
     * (Art-Net, E1.31, OSC, WLED) holds everything a line or device would
     * send -- DMX, polls, replies, discovery -- while the local address it
     * would leave from is not allowed (transmitAllowedFrom()), so a laptop
     * on some other network (a school's, a venue's office Wi-Fi) never puts
     * show traffic on it, even through a path the engine's own patch hold
     * does not see (an input line answering polls, a rescan). Entries that
     * do not parse are ignored.
     *
     * The decision is not made per packet: each line (controller) or device
     * keeps it in a flag its send path only reads, worked out again by
     * refreshTransmitGate() -- called from here when the list changes, and
     * by the engine on its reconnect tick -- and when a line opens or a
     * device's address changes.
     *
     * Returns true when the list changed (and refreshTransmitGate() ran).
     */
    bool setTransmitNetworks(const QStringList &networks);

    /** The list last given to setTransmitNetworks(), normalised */
    QStringList transmitNetworks() const;

    /** Is any network set, i.e. is anything held at all? */
    bool transmitRestricted() const;

    /** May this plugin send from local IPv4 address @a ipv4 (host order)?
     *  Always for loopback (127.0.0.0/8) and when no networks are set.
     *  Takes a lock and walks the list: for working out a cached decision,
     *  never for a send path. */
    bool transmitAllowedFrom(quint32 ipv4) const;

    /** The same for a dotted address string; anything that is not an IPv4
     *  address (a hostname, IPv6) is allowed only when no networks are set. */
    bool transmitAllowedFrom(const QString &address) const;

    /** Work out every line's / device's cached transmit decision again:
     *  the networks changed, or (the engine's reconnect tick) an interface
     *  or route may have. Main thread; never blocks a send path. Default:
     *  nothing to do (a plugin that does not transmit over IP). */
    virtual void refreshTransmitGate() {}

private:
    mutable QMutex m_transmitMutex;
    QVector<QPair<quint32, int> > m_transmitNetworks;
};

/* The interface's identity, bumped whenever its virtual table changes
   (review 13 L6: 0.4.8 added flushOutput(), forgetOutput() and the
   closing-frame source; 0.4.9 inputDeviceLocation(); 0.4.13
   inputDeviceId(); 0.7.0 sendRDMToPort(); 0.7.0.2 inputUsbId()): a plugin built
   against an older one is refused
   by QPluginLoader -- it would call through the wrong slots -- rather than
   loaded. Every in-tree plugin names it with this macro. */
#define QLCIOPlugin_iid "org.qlcconsole.QLCIOPlugin/0.7.0.2"

Q_DECLARE_INTERFACE(QLCIOPlugin, QLCIOPlugin_iid)

#endif
