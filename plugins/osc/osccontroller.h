/*
  Q Light Controller Plus
  osccontroller.h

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

#ifndef OSCCONTROLLER_H
#define OSCCONTROLLER_H

#if defined(ANDROID)
#include <QNetworkInterface>
#include <QScopedPointer>
#include <QSharedPointer>
#include <QHostAddress>
#include <QUdpSocket>
#else
#include <QtNetwork>
#endif
#include <QMutex>
#include <QTimer>
#include <QHash>
#include <QMap>
#include <atomic>

#include "oscpacketizer.h"
#include "qlcioplugin.h"

/** The most distinct OSC paths kept per cache (far more than any real
 *  control surface sends). */
static const int kMaxOSCPaths = 4096;
/** A message with more values than a universe has channels, or a longer path
 *  than this, comes from nothing that plays a show. One datagram can hold
 *  thousands of values, and each is a change of its own for the app. */
static const int kMaxOSCValues = 512;
static const int kMaxOSCPathLength = 255;

typedef QList<QPair<QString, QByteArray> > OSCMessages;

/** An input's socket, with the messages of the last datagram not handed on
 *  yet: one bundle can hold thousands, more than one turn's work. */
class OSCInputSocket : public QUdpSocket
{
public:
    explicit OSCInputSocket(QObject *parent) : QUdpSocket(parent) {}
    OSCMessages unheard;
    /** The rest is asked for already (OSCController::readFrom()) */
    bool again = false;
};

typedef struct _uinfo
{
    QSharedPointer<QUdpSocket> inputSocket;

    quint16 inputPort;

    QHostAddress feedbackAddress;
    quint16 feedbackPort;

    QHostAddress outputAddress;
    quint16 outputPort;

    // cache of the OSC paths with multiple values, used to correctly
    // handle the flow of input and feedback values. At most kMaxOSCPaths
    // entries: a sender inventing paths must not grow it without end.
    QHash<QString, QByteArray> multipartCache;
    int type;
} UniverseInfo;

class OSCController final : public QObject
{
    Q_OBJECT

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    enum Type { Unknown = 0x0, Input = 0x01, Output = 0x02 };

    OSCController(QString ipaddr,
                   Type type, quint32 line, QObject *parent = 0);

    ~OSCController();

    /** Return the controller IP address */
    QHostAddress getNetworkIP() const;

    /** Add a universe to the map of this controller */
    void addUniverse(quint32 universe, Type type);

    /** Remove a universe from the map of this controller */
    void removeUniverse(quint32 universe, Type type);

    /** Set a specific port to be bound to receive data from the
     *  given universe.
     *  Return true if this restores default input port */
    bool setInputPort(quint32 universe, quint16 port);

    /** Set a specific feedback IP address for the given QLC+ universe.
     *  Return true if this restores default feedback IP address */
    bool setFeedbackIPAddress(quint32 universe, QString address);

    /** Set a specific port where to send feedback packets
     *  for the given universe.
     *  Return true if this restores default feedback port */
    bool setFeedbackPort(quint32 universe, quint16 port);

    /** Set a specific output IP address for the given QLC+ universe.
     *  Return true if this restores default output IP address */
    bool setOutputIPAddress(quint32 universe, QString address);

    /** Set a specific port where to send outgoing packets
     *  for the given universe.
     *  Return true if this restores default output port */
    bool setOutputPort(quint32 universe, quint16 port);

    /** Return the list of the universes handled by
     *  this controller */
    QList<quint32> universesList() const;

    /** Return the specific information for the given universe */
    UniverseInfo* getUniverseInfo(quint32 universe);

    /** Whether @p universe is open for output here with nowhere to send
     *  (no target IP on a real interface): every packet would fail. */
    bool outputHasNoTarget(quint32 universe);

    /** Return the global type of this controller */
    Type type() const;

    /** Return the plugin line associated to this controller */
    quint32 line() const;

    /** Get the number of packets sent by this controller */
    quint64 getPacketSentNumber() const;

    /** Get the number of packets received by this controller */
    quint64 getPacketReceivedNumber() const;

    /** Send DMX data to a specific universe */
    void sendDmx(const quint32 universe, const QByteArray& dmxData);

    /** Work out again whether this line is held by the rig network gate
     *  (QLCIOPlugin::setTransmitNetworks()). Called when the line is made,
     *  and by the plugin's refreshTransmitGate(); sendDmx() only reads the
     *  cached answer. */
    void refreshTransmitGate();

    /** Make the sockets again when the computer's address on this line's
     *  network is another one now (DHCP): they are bound to one that is
     *  gone, so nothing goes out or comes in. Nothing happens while the
     *  interface is away, or on another network. Main thread: the plugin's
     *  refreshTransmitGate(), every few seconds. */
    void followInterface();

    /** Send one ready OSC packet to @a address:@a port from this line's
     *  output socket (show control out). False when it didn't go. */
    bool sendPacket(const QByteArray &packet, const QHostAddress &address, quint16 port);

    /** Send a feedback using the specified path and value */
    void sendFeedback(const quint32 universe, quint32 channel, uchar value, const QString &key);

private:
    QSharedPointer<QUdpSocket> getInputSocket(quint16 port);

protected:
    /** Calculate a 16bit unsigned hash as a unique representation
     *  of a OSC path. If new, the hash is added to the hash map (m_hashMap) */
    quint16 getHash(QString path);

private:
    void handlePacket(QUdpSocket* socket, QByteArray const& datagram, QHostAddress const& senderAddress);
    void handleMessage(QUdpSocket *socket, const QString &path, const QByteArray &values);
    /** What waits on @a socket, for as long as UdpReadPass allows; the rest
     *  at the next turn of the event loop */
    void readFrom(OSCInputSocket *socket);

private slots:
    /** Async event raised when new packets have been received */
    void processPendingPackets();

signals:
    void valueChanged(quint32 universe, quint32 input, quint32 channel, uchar value, QString key);

private:
    /** The controller IP address as QHostAddress: the line's name */
    QHostAddress m_ipAddr;
    /** The address the sockets are bound to: m_ipAddr, or the one its
     *  interface has now on the same network (followInterface()) */
    QHostAddress m_boundAddr;
    /** The interface that had m_ipAddr, and that network's prefix length */
    QString m_ifaceName;
    int m_prefix = -1;

    /** The plugin whose rig network gate applies (the parent), or NULL.
     *  DMX output from a line not on the show's rig networks is held: see
     *  QLCIOPlugin::setTransmitNetworks(). Feedback to a control surface
     *  is not show output and is not held. */
    const QLCIOPlugin *m_gate = nullptr;

    /** The gate's decision for this line, cached: written on the main thread
     *  by refreshTransmitGate(), read on every send (any thread) */
    std::atomic<bool> m_held{false};

    quint64 m_packetSent;
    quint64 m_packetReceived;

    /** QLC+ line to be used when emitting a signal */
    quint32 m_line;

    /** The UDP socket used to output OSC packets */
    QSharedPointer<QUdpSocket> m_outputSocket;

    /** Helper class used to create or parse OSC packets */
    QScopedPointer<OSCPacketizer> m_packetizer;

    /** Keeps the current dmx values to send only the ones that changed */
    /** It holds values for all the handled universes */
    QMap<quint32, QByteArray *> m_dmxValuesMap;

    /** Map of the QLC+ universes transmitted/received by this
     *  controller, with the related, specific parameters */
    QMap<quint32, UniverseInfo> m_universeMap;

    /** Mutex to handle the change of output IP address or in general
     *  variables that could be used to transmit/receive data */
    QMutex m_dataMutex;

    /** This is fundamental for the OSC controller. Every time a OSC signal is received,
      * the controller will calculate a 16 bit checksum of the OSC path and add it to
      * this hash table if new, otherwise the controller will use the hash table
      * to quickly retrieve a unique channel number
      */
    QHash<QString, quint16> m_hashMap;
};

#endif
