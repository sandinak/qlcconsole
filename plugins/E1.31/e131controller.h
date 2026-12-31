/*
  Q Light Controller Plus
  e131controller.h

  Copyright (c) Massimo Callegari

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

#ifndef E131CONTROLLER_H
#define E131CONTROLLER_H

#include <QScopedPointer>
#include <QByteArray>
#include <QMap>
#include <atomic>
#include <QHash>
#include <QPair>
#include <QElapsedTimer>
#include <climits>

#include "sendhealth.h"
#include <QSharedPointer>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QUdpSocket>
#include <QMutex>
#include <QTimer>
#include <QMap>

#include "e131packetizer.h"
#include "qlcioplugin.h"

#define E131_DEFAULT_PORT     5568

typedef struct _uinfo
{
    bool inputMulticast;
    QHostAddress inputMcastAddress;
    quint16 inputUcastPort;
    quint16 inputUniverse;
    QSharedPointer<QUdpSocket> inputSocket;

    bool outputMulticast;
    QHostAddress outputMcastAddress;
    QHostAddress outputUcastAddress;
    quint16 outputUcastPort;
    quint16 outputUniverse;
    int outputTransmissionMode;
    int outputPriority;

    int type;

    /** Whether sends for this universe are failing, with hysteresis (see
     *  SendHealth), and the address that verdict is about: a new target
     *  starts clean. */
    SendHealth sendHealth;
    QHostAddress healthTarget;

    /** Review 19: the last DMX packet whose send failed, for one more try
     *  when the line is flushed (a closing frame); empty otherwise */
    QByteArray unsentPacket;
    QHostAddress unsentAddress;
    quint16 unsentPort = 0;
} UniverseInfo;

class E131Controller final : public QObject
{
    Q_OBJECT

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    enum Type { Unknown = 0x0, Input = 0x01, Output = 0x02 };

    enum TransmissionMode { Full, Partial };

    explicit E131Controller(QNetworkInterface const& iface,
                            QNetworkAddressEntry const& address,
                            quint32 line, QObject *parent = 0);

    ~E131Controller();

    /** Send DMX data to a specific port/universe */
    void sendDmx(const quint32 universe, const QByteArray& data);

    /** Review 19: a closing frame whose send failed is tried once more, now
     *  (QLCIOPlugin::flushOutput()); false, and said, when it fails again */
    bool retryUnsent(quint32 universe);

    /** Where @p universe unicasts when it is given no address: as
     *  addUniverse() sets it ((line & 255.255.255.0) + universe + 1) */
    QHostAddress defaultOutputUCastAddress(quint32 universe) const;

    /** The multicast group @p universe sends to when it is given none:
     *  239.255.x.y of its own E1.31 universe (universe + 1), as addUniverse() */
    static QHostAddress defaultOutputMCastAddress(quint32 universe);

    /** Work out again whether this line is held by the rig network gate
     *  (QLCIOPlugin::setTransmitNetworks()). Called when the line is made,
     *  and by the plugin's refreshTransmitGate(); sendDmx() only reads the
     *  cached answer. */
    void refreshTransmitGate();

    /** Make the sockets again when what they were made for has changed: a
     *  USB network adapter unplugged and plugged back in is another
     *  interface to the system (multicast has nowhere to go and an input
     *  hears nothing), and an address renewed as another one of the same
     *  network leaves them bound to one that is gone. Nothing happens
     *  while the interface is away, or on another network. Main thread:
     *  the plugin's refreshTransmitGate(), every few seconds. */
    void followInterface();

    /** Return the controller IP address */
    QString getNetworkIP();

    /** Add a universe to the map of this controller */
    void addUniverse(quint32 universe, Type type);

    /** Remove a universe from the map of this controller */
    void removeUniverse(quint32 universe, Type type);

    /** Set input as multicast for the givin QLC+ universe */
    void setInputMulticast(quint32 universe, bool multicast);

    /** Set input as multicast for the givin QLC+ universe */
    void setInputMCastAddress(quint32 universe, QString address, bool legacy);

    /** Set a specific port for the given QLC+ universe */
    void setInputUCastPort(quint32 universe, quint16 port);

    /** Set a specific E1.31 input universe for the given QLC+ universe */
    void setInputUniverse(quint32 universe, quint32 e131Uni);

    /** Set output as multicast for the given QLC+ universe */
    void setOutputMulticast(quint32 universe, bool multicast);

    /** Set a specific multicast IP address for the given QLC+ universe */
    void setOutputMCastAddress(quint32 universe, QString address, bool legacy);

    /** Set a specific unicast IP address for the given QLC+ universe */
    void setOutputUCastAddress(quint32 universe, QString address);

    /** Set a specific port for the given QLC+ universe */
    void setOutputUCastPort(quint32 universe, quint16 port);

    /** Set a specific E1.31 output universe for the given QLC+ universe */
    void setOutputUniverse(quint32 universe, quint32 e131Uni);

    /** Set a specific E1.31 output priority for the given QLC+ universe */
    void setOutputPriority(quint32 universe, quint32 e131Priority);

    /** Set the transmission mode of the ArtNet DMX packets over the network.
     *  It can be 'Full', which transmits always 512 channels, or
     *  'Partial', which transmits only the channels actually used in a
     *  universe */
    void setOutputTransmissionMode(quint32 universe, TransmissionMode mode);

    /** Converts a TransmissionMode value into a human readable string */
    static QString transmissionModeToString(TransmissionMode mode);

    /** Converts a human readable string into a TransmissionMode value */
    static TransmissionMode stringToTransmissionMode(const QString& mode);

    /** Return the list of the universes handled by
     *  this controller */
    QList<quint32> universesList();

    /** Return the specific information for the given universe */
    UniverseInfo *getUniverseInfo(quint32 universe);

    /** Return the global type of this controller */
    Type type();

    /** Return the plugin line associated to this controller */
    quint32 line();

    /** Get the number of packets sent by this controller */
    quint64 getPacketSentNumber();

    /** Get the number of packets received by this controller */
    quint64 getPacketReceivedNumber();

    /** Output universes whose sends are failing, as (QLC+ universe, text)
     *  pairs: "E1.31 to 239.255.0.3: not reachable since 20:14". @a universe
     *  limits it to one (UINT_MAX: all). Changes: problemsChanged(). */
    QList<QPair<quint32, QString> > outputProblems(quint32 universe = UINT_MAX);
    /** The same for one universe, each with the address it can't send to */
    QList<QLCIOPlugin::OutputTrouble> outputTroubles(quint32 universe);

private:
    /** Feed one send result to the universe's SendHealth; log only when the
     *  reported state changes. Returns true when it did. */
    bool reportSendResult(UniverseInfo &info, quint32 universe,
                          const QHostAddress &dest, bool ok);

    /** The monotonic time SendHealth is fed */
    qint64 nowMs() const { return m_testNowMs >= 0 ? m_testNowMs : m_clock.elapsed(); }

    QElapsedTimer m_clock;

    /** When >= 0, the time nowMs() returns instead of the clock. Tests only. */
    qint64 m_testNowMs;

private:
    QSharedPointer<QUdpSocket> getInputSocket(bool multicast, QHostAddress const& address, quint16 port);

    /** The output's socket, bound to m_boundAddr, multicast by m_interface */
    QSharedPointer<QUdpSocket> makeOutputSocket();

private:
    /** The network interface associated to this controller, as it is now */
    QNetworkInterface m_interface;
    /** The controller IP address as QHostAddress: the line's name */
    QHostAddress m_ipAddr;
    /** Its network's prefix length (-1: not known) */
    int m_prefix;
    /** The address the sockets are bound to: m_ipAddr, or the one the
     *  interface has now on the same network (followInterface()) */
    QHostAddress m_boundAddr;

    /** The plugin whose rig network gate applies (the parent), or NULL.
     *  A line not on the show's rig networks sends nothing: see
     *  QLCIOPlugin::setTransmitNetworks(). */
    const QLCIOPlugin *m_gate = nullptr;

    /** The gate's decision for this line, cached: written on the main thread
     *  by refreshTransmitGate(), read on every send (any thread) */
    std::atomic<bool> m_held{false};

    quint64 m_packetSent;
    quint64 m_packetReceived;

    /** QLC+ line to be used when emitting a signal */
    quint32 m_line;

    /** The UDP socket used to send E131 packets */
    QSharedPointer<QUdpSocket> m_UdpSocket;

    /** Helper class used to create or parse E131 packets */
    QScopedPointer<E131Packetizer> m_packetizer;

    /** Keeps the current dmx values to send only the ones that changed */
    /** It holds values for all the handled universes */
    QMap<quint32, QByteArray*> m_dmxValuesMap;

    /** Map of the QLC+ universes transmitted/received by this
     *  controller, with the related, specific parameters */
    QMap<quint32, UniverseInfo> m_universeMap;

    /** Mutex to handle the change of output IP address or in general
     *  variables that could be used to transmit/receive data */
    QMutex m_dataMutex;

    /** Whether a packet that came in on interface @a interfaceIndex can be
     *  from this line's network, not another one this computer is on */
    bool arrivedHere(uint interfaceIndex);
    /** The answers for the other interfaces, and when each was worked out */
    QHash<uint, QPair<bool, qint64> > m_arrivals;

private slots:
    /** Async event raised when new packets have been received */
    void processPendingPackets();

signals:
    void valueChanged(quint32 universe, quint32 input, quint32 channel, uchar value);

    /** outputProblems() has changed. May be emitted from the thread that
     *  sends DMX; never with the data mutex held. */
    void problemsChanged();
};

#endif
