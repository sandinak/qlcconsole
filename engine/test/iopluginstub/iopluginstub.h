/*
  Q Light Controller
  iopluginstub.h

  Copyright (c) Heikki Junnila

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

#ifndef IOPLUGINSTUB_H
#define IOPLUGINSTUB_H

#include <QStringList>
#include <QString>
#include <QList>
#include <QPair>
#include <QMap>
#include <QSet>
#include <QByteArray>
#include <QAtomicInt>
#include <QRecursiveMutex>
#include <QThread>

#include <functional>
#include <climits>

#include "qlcioplugin.h"

class IOPluginStub : public QLCIOPlugin
{
    Q_OBJECT
    Q_INTERFACES(QLCIOPlugin)
    Q_PLUGIN_METADATA(IID QLCIOPlugin_iid)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    /** @reimp */
    virtual ~IOPluginStub() override;

    /** @reimp */
    void init() override;

    /** @reimp */
    QString name() const override;

    /** @reimp */
    int capabilities() const override;

    /** @reimp */
    QString pluginInfo() const override;

    /*********************************************************************
     * Discovery / description hooks
     *
     * All driven by public members so a test can build a scenario -- a node
     * heard on line 2, a plugin whose lines are hardware, a protocol that
     * supports targets -- without needing real hardware or a network.
     *********************************************************************/
public:
    /** @reimp */
    QList<Device> discoveredDevices() const override { return m_devices; }

    /** @reimp */
    QString lineDescription(quint32 line, bool output) const override
    { Q_UNUSED(output) return m_lineDescriptions.value(int(line)); }

    /** @reimp */
    bool linesAreHardware() const override { return m_linesAreHardware; }
    /** @reimp a network DMX output unless dressed as hardware or told not
     *  to be one (m_networkDmx false: Loopback, OSC, an unknown plugin) */
    bool isNetworkDmxOutput() const override { return m_networkDmx && !m_linesAreHardware; }
    bool m_networkDmx = true;

    /** @reimp */
    bool supportsOutputTargets() const override { return m_supportsTargets; }

    /** @reimp */
    void rescan() override { m_rescanCalled++; if (m_onRescan) m_onRescan(); }
    /** What a rescan finds (a device that came on): run by rescan(). */
    std::function<void()> m_onRescan;

    /** @reimp Records what was probed, so a test can assert on WHICH addresses
        were asked -- the interesting part is that already-heard ones are not. */
    bool probeTarget(const QString &address) override
    { m_probed << address; return true; }

    /** @reimp m_outputProblems for @p universe, whatever the line */
    QStringList outputProblems(quint32 output, quint32 universe) const override
    { Q_UNUSED(output) return m_outputProblems.value(universe); }

    /** @reimp m_outputProblems, about m_goneAddress for @p universe when it has one */
    QList<OutputTrouble> outputTroubles(quint32 output, quint32 universe) const override
    {
        QList<OutputTrouble> list = QLCIOPlugin::outputTroubles(output, universe);
        for (OutputTrouble &t : list)
        {
            t.address = m_goneAddress.value(universe);
            t.gone = !t.address.isEmpty();
        }
        return list;
    }
    QMap<quint32, QString> m_goneAddress;

    /** @reimp m_targetAnswer, from "10.0.0.7" */
    TargetAnswer targetAnswer(quint32 output, quint32 universe, QString *target = nullptr) const override
    {
        Q_UNUSED(output) Q_UNUSED(universe)
        if (target != nullptr)
            *target = QStringLiteral("10.0.0.7");
        return m_targetAnswer;
    }
    TargetAnswer m_targetAnswer = AnswerUnknown;

    /** Say the problems changed, as a real plugin would */
    void emitTargetProblemsChanged() { emit targetProblemsChanged(); }

    /** @reimp what a tool sent back to the input (a gamepad's light bar and
     *  buzzes, board Q126), kept in m_feedbackParams */
    void sendFeedBack(quint32 universe, quint32 inputLine, quint32 channel, uchar value,
                      const QVariant &params) override
    { Q_UNUSED(universe) m_feedbackParams << params; m_feedbackLines << inputLine; m_feedback << qMakePair(channel, value); }

    /** @reimp what was sent out of a line as one message (SysEx: a
     *  controller's init, an OpenDeck request), kept in m_showControlSent;
     *  m_onShowControl (a simulated board) answers it. Refused (false, as
     *  the plugin's default) unless a board listens or m_acceptShowControl. */
    bool sendShowControl(quint32 output, const QByteArray &message,
                         const QString &address, quint16 port) override
    {
        Q_UNUSED(address) Q_UNUSED(port)
        m_showControlSent << qMakePair(output, message);
        if (m_onShowControl)
            return m_onShowControl(output, message);
        return m_acceptShowControl;
    }
    QList<QPair<quint32, QByteArray>> m_showControlSent;
    std::function<bool(quint32, const QByteArray &)> m_onShowControl;
    bool m_acceptShowControl = false;
    /** Opt-in RDM, a simulated wired line (a USB Pro's): with m_onRdm set,
     *  capabilities() says RDM and sendRDMCommand() hands it each command;
     *  it answers with emitRdm(), as the plugin's rdmValueChanged would.
     *  Unset for every other test. */
    std::function<bool(quint32 universe, quint32 line, uchar command, const QVariantList &params)> m_onRdm;
    /** @reimp */
    bool sendRDMCommand(quint32 universe, quint32 line, uchar command, QVariantList params) override
    { return m_onRdm ? m_onRdm(universe, line, command, params) : false; }
    void emitRdm(quint32 universe, quint32 line, const QVariantMap &data)
    { emit rdmValueChanged(universe, line, data); }

    /** A SysEx in from input line @p input, as the MIDI plugin hands it over. */
    void emitSysEx(quint32 input, const QByteArray &sysEx)
    { emit sysExReceived(UINT_MAX, input, sysEx); }

    /** @reimp m_channelRoles for @p channel, whatever the line */
    QString inputChannelRole(quint32 input, quint32 channel) const override
    {
        if (m_lineChannelRoles.contains(input))
            return m_lineChannelRoles.value(input).value(channel);
        return m_channelRoles.value(channel);
    }

    /** @reimp m_channelNames for @p channel, whatever the line */
    QString inputChannelName(quint32 input, quint32 channel) const override
    { Q_UNUSED(input) return m_channelNames.value(channel); }

    /** @reimp m_buttonActions for @p channel, whatever the line (a HID
     *  profile's action=) */
    QString inputButtonAction(quint32 input, quint32 channel) const override
    { Q_UNUSED(input) return m_buttonActions.value(channel); }

    /** @reimp m_connectionInfo for @p input */
    QString inputConnectionInfo(quint32 input) const override
    { return m_connectionInfo.value(input); }

    /** @reimp m_inputProblems for @p input */
    QString inputProblem(quint32 input) const override
    { return m_inputProblems.value(input); }

    /** @reimp m_deviceKind, whatever the line */
    QString inputDeviceKind(quint32 input) const override
    { return m_lineDeviceKind.contains(input) ? m_lineDeviceKind.value(input) : m_deviceKind; }

    /** @reimp m_lineLocations for @p input (the port: controller jobs) */
    QString inputDeviceLocation(quint32 input) const override
    { ++m_locationAsks; return m_lineLocations.value(input); }

    /** @reimp Counted, like a real plugin's. */
    bool setInputDiagnostics(bool enable) override
    { m_diagnostics += enable ? 1 : -1; return true; }

    /** Report a raw input, as a plugin with diagnostics on would. */
    void emitDiagnostic(quint32 input, const QString &device, const QString &connection,
                        const QString &element, int raw, int channel, int value)
    { emit inputDiagnostic(input, device, connection, element, raw, channel, value); }

public:
    /** What outputProblems() reports, by universe */
    QMap<quint32, QStringList> m_outputProblems;
    /** What inputChannelRole() reports, by channel ("a", "lb", "rx"...) */
    QMap<quint32, QString> m_channelRoles;
    /** Per line, overriding m_channelRoles / m_deviceKind for that line */
    QMap<quint32, QMap<quint32, QString>> m_lineChannelRoles;
    QMap<quint32, QString> m_lineDeviceKind;
    /** What sendFeedBack() was given, in order, and to which input line */
    QList<QVariant> m_feedbackParams;
    QList<quint32> m_feedbackLines;
    /** The channel and value of each sendFeedBack(), in order */
    QList<QPair<quint32, uchar>> m_feedback;
    /** What inputChannelName() reports, by channel ("Cross", "L1"...) */
    QMap<quint32, QString> m_channelNames;
    /** What inputButtonAction() reports, by channel ("followspot_toggle"...) */
    QMap<quint32, QString> m_buttonActions;
    /** What inputConnectionInfo() / inputProblem() report, by input line */
    QMap<quint32, QString> m_connectionInfo;
    QMap<quint32, QString> m_inputProblems;
    /** What inputDeviceKind() reports ("dualshock4"...) */
    QString m_deviceKind;
    /** What inputDeviceLocation() reports, by input line ("USB 14200000") */
    QMap<quint32, QString> m_lineLocations;
    /** QLCIOPlugin::inputDeviceId() per line (0, unknown, when unset):
     *  a test changes one to put another device behind a patch. */
    QMap<quint32, quint64> m_deviceIds;
    quint64 inputDeviceId(quint32 input) const override { return m_deviceIds.value(input); }
    /** QLCIOPlugin::inputUsbId() per line ("09e8:0028"; empty when unset). */
    QMap<quint32, QString> m_usbIds;
    QString inputUsbId(quint32 input) const override { return m_usbIds.value(input); }
    /** inputDeviceLocation() calls (a real plugin may read /sys for each) */
    mutable int m_locationAsks = 0;
    /** setInputDiagnostics() calls: +1 on, -1 off */
    int m_diagnostics = 0;
    QList<Device> m_devices;
    QMap<int, QString> m_lineDescriptions;
    bool m_linesAreHardware;
    bool m_supportsTargets;
    /** capabilities() adds Feedback (a MIDI-like line that can light a board) */
    bool m_hasFeedback = false;
    int m_rescanCalled;
    QStringList m_probed;
    /** Number of lines outputs()/inputs() advertise; 4 unless a test says otherwise. */
    int m_lineCount;
    /** When set, outputs()/inputs() advertise exactly these line names
     *  (e.g. interface addresses, like Art-Net) instead of m_lineCount stubs. */
    QStringList m_lineNames;
    /** When set, name() returns this (e.g. "ArtNet", to load real show XML). */
    QString m_nameOverride;
    /** Per output line, its interface's "address/prefix" ("10.0.0.2/24"),
     *  as a network plugin's: lineForUnicast() finds the narrowest one
     *  holding an address, lineNetwork() gives it back. Empty: no subnets
     *  (the default plugin's -1 / empty). */
    QStringList m_lineSubnets;
    /** Output lines that are a VPN or other tunnel: lineForUnicast() never
     *  takes one, as the real plugins' (UnicastLine::narrowestLine()). */
    QSet<int> m_tunnelLines;

    /** @reimp from m_lineSubnets */
    int lineForUnicast(const QString &identity, int preferred = -1) const override;
    /** @reimp from m_lineSubnets */
    QString lineNetwork(quint32 line) const override
    { return m_lineSubnets.value(int(line)); }
    /** Per input line, the (channel, value) pairs openInput() sends at once,
     *  as a MIDI box dumps where its faders sit when its port opens. */
    QMap<quint32, QList<QPair<quint32, uchar>>> m_dumpOnOpen;

    /** @reimp Like a network plugin: each line's rig network gate decision,
     *  cached by line name (the line's address) and counted. */
    void refreshTransmitGate() override
    {
        m_gateRefreshes++;
        m_gateAllowed.clear();
        for (const QString &line : std::as_const(m_lineNames))
            m_gateAllowed.insert(line, transmitAllowedFrom(line));
    }
    int m_gateRefreshes = 0;
    QMap<QString, bool> m_gateAllowed;

    /*********************************************************************
     * Outputs
     *********************************************************************/
public:
    /** @reimp */
    bool openOutput(quint32 output, quint32 universe) override;

    /** @reimp */
    void closeOutput(quint32 output, quint32 universe) override;

    /** @reimp */
    QStringList outputs() override;

    /** @reimp */
    QString outputInfo(quint32 output) override;

    /** @reimp */
    void writeUniverse(quint32 universe, quint32 output, const QByteArray& data, bool dataChanged) override;

    /** @reimp m_async: the frames kept for @p output go out now */
    void flushOutput(quint32 output, quint32 universe) override;

    /** m_async: the send thread's pass -- every kept frame goes out.
     *  Inline: the stub is a plugin DLL, and a test calls this straight
     *  (an out-of-line non-virtual member is not exported: MinGW link). */
    void pumpAsync()
    {
        const OutputCall call(this);
        const QMap<quint32, QPair<quint32, QByteArray> > pending = m_asyncPending;
        m_asyncPending.clear();
        for (auto it = pending.constBegin(); it != pending.constEnd(); ++it)
            sendNow(it.value().first, it.key(), it.value().second);
    }

    /** @reimp recorded in m_forgotten (line, universe), then forgotten */
    void forgetOutput(quint32 output, quint32 universe) override
    {
        const OutputCall call(this);
        m_forgotten << qMakePair(output, universe);
        QLCIOPlugin::forgetOutput(output, universe);
    }
    /** @reimp under the output lock (OutputCall): a universe's thread sets
     *  one (PLUGIN_UNIVERSECHANNELS) while the GUI's opens a line */
    void setParameter(quint32 universe, quint32 line, Capability type,
                      QString name, QVariant value) override
    {
        const OutputCall call(this);
        QLCIOPlugin::setParameter(universe, line, type, name, value);
    }
    /** @reimp under the output lock, as setParameter() */
    void unSetParameter(quint32 universe, quint32 line, Capability type, QString name) override
    {
        const OutputCall call(this);
        QLCIOPlugin::unSetParameter(universe, line, type, name);
    }
    QList<QPair<quint32, quint32> > m_forgotten;
    /** Whether @p universe is still mapped on @p output (a plugin entry) */
    bool mapped(quint32 universe, quint32 output) const
    { return m_universesMap.contains(universe) && m_universesMap.value(universe).outputLine == output; }

public:
    /** One output call at a time, as a real plugin's own lock does
     *  (ArtNetController::m_dataMutex, E131Controller's). The engine calls
     *  a plugin from more than one thread at once: each universe's thread
     *  sends its frames (writeUniverse(), setParameter()) while the GUI's
     *  opens and closes lines and sends their closing frames -- after the
     *  frame lock (IODeferral), so concurrently with the same universe's
     *  frames on its other lines. Unlocked, two of them changed m_universe,
     *  m_lastByTarget and the parameter map at once: a heap corrupted
     *  (outputrules, Linux CI, 2026-11-27). m_outputOverlaps counts a call
     *  that found another one inside -- always 0 with the lock. */
    class OutputCall
    {
    public:
        explicit OutputCall(IOPluginStub *stub) : m_stub(stub)
        {
            m_stub->m_outputMutex.lock();
            const Qt::HANDLE me = QThread::currentThreadId();
            if (m_stub->m_outputCallers.fetchAndAddOrdered(1) != 0
                && m_stub->m_outputOwner.loadAcquire() != me)
                m_stub->m_outputOverlaps.fetchAndAddRelaxed(1);
            m_stub->m_outputOwner.storeRelease(me);
        }
        ~OutputCall()
        {
            if (m_stub->m_outputCallers.fetchAndSubOrdered(1) == 1)
                m_stub->m_outputOwner.storeRelease(nullptr);
            m_stub->m_outputMutex.unlock();
        }
        OutputCall(const OutputCall &) = delete;
        OutputCall &operator=(const OutputCall &) = delete;
    private:
        IOPluginStub *m_stub;
    };
    QRecursiveMutex m_outputMutex;
    /** Output calls inside now (a nested one of the same thread too: the
     *  lock is recursive), and the thread they are on */
    QAtomicInt m_outputCallers { 0 };
    QAtomicPointer<void> m_outputOwner { nullptr };
    /** Calls that came in while another thread's was inside */
    QAtomicInt m_outputOverlaps { 0 };

    /** Review 10: a plugin that sends from its own thread (a USB widget,
     *  WLED). writeUniverse() only keeps the frame (m_asyncPending); it is
     *  "sent" -- reaches m_universe -- by the send thread's pass
     *  (pumpAsync()) or flushOutput(); closeOutput() drops what is kept,
     *  as a send thread stopped before its next pass does. */
    bool m_async = false;
    /** output -> (universe, frame) kept for the send thread */
    QMap<quint32, QPair<quint32, QByteArray> > m_asyncPending;
    int m_flushes = 0;
    /** The last frame each target got, keyed "outputIP/line" (the line's
     *  "outputIP" when it went out, "default" when none) -- a retarget's
     *  old node keeps its last */
    QMap<QString, QByteArray> m_lastByTarget;

private:
    /** A frame on the wire: m_universe and m_lastByTarget (inline: see
     *  pumpAsync()) */
    void sendNow(quint32 universe, quint32 output, const QByteArray &data)
    {
        m_universe = m_universe.replace(output * 512, data.size(), data);
        const QString ip = m_universesMap.contains(universe)
                           ? m_universesMap.value(universe).outputParameters.value("outputIP").toString()
                           : QString();
        m_lastByTarget.insert(QString("%1/%2").arg(ip.isEmpty() ? QString("default") : ip).arg(output), data);
    }

public:

    /** List of outputs that have been opened */
    QList <quint32> m_openOutputs;

    /** Fake universe buffer */
    QByteArray m_universe;
    /** The last frame's dataChanged; and, when m_dropUnchanged, a frame
     *  with it false is not taken (what a plugin that sends only changes
     *  -- Art-Net's Standard mode -- does) */
    bool m_lastDataChanged = false;
    bool m_dropUnchanged = false;
    /** Review 10: drop a frame on a line its cached gate decision holds
     *  (m_gateAllowed), as Art-Net's controller does (transmitHeld()) */
    bool m_holdLikeNetwork = false;

    /*********************************************************************
     * Inputs
     *********************************************************************/
public:
    /** @reimp */
    bool openInput(quint32 input, quint32 universe) override;

    /** @reimp */
    void closeInput(quint32 input, quint32 universe) override;

    /** @reimp */
    QStringList inputs() override;

    /** @reimp */
    QString inputInfo(quint32 input) override;

    /** Tell the plugin to emit valueChanged signal */
    void emitValueChanged(quint32 universe, quint32 input, quint32 channel, uchar value)
    {
        emit valueChanged(universe, input, channel, value);
    }

public:
    /** List of inputs that have been opened */
    QList <quint32> m_openInputs;

    /*********************************************************************
     * Configuration
     *********************************************************************/
public:
    /** @reimp */
    void configure() override;

    /** @reimp */
    bool canConfigure() const override;

public:
    int m_configureCalled;
    bool m_canConfigure;
};

#endif
