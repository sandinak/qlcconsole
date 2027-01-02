/*
  Q Light Controller Plus
  ddpplugin.h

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

#ifndef DDPPLUGIN_H
#define DDPPLUGIN_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QMutex>
#include <QSet>

#include "qlcioplugin.h"

class QUdpSocket;

/* A universe's parameters. Only "outputIP" is needed: the rest say where
   its channels go in the device's run of LEDs when it is one of several. */
#define DDP_OUTPUTIP    "outputIP"      ///< the device
#define DDP_ADDRESS     "ddpAddress"    ///< 1-based channel its run starts at (default 1)
#define DDP_CHANNELS    "ddpChannels"   ///< how many from there (default: to the universe's end)
#define DDP_OFFSET      "ddpOffset"     ///< the byte on the device the first goes to (default 0)
#define DDP_PIXEL       "ddpPixel"      ///< channels per LED: 3 (RGB, default) or 4 (RGBW)

/**
 * DDP (Distributed Display Protocol, UDP port 4048): WLED's own pixel
 * protocol, also spoken by xLights, ESPixelStick and Falcon controllers.
 *
 * Art-Net and sACN carry 512-channel universes, and WLED takes 170 RGB LEDs
 * from each, numbered on from a start universe set on the device. DDP has no
 * universes: a packet says the byte its data starts at in the device's run
 * of LEDs, so the device needs nothing set but to listen, and a long string
 * is one stream with no gaps.
 *
 * In the show a WLED of 2,048 LEDs still sits in 512-channel universes (a
 * fixture's channels are a universe's), one after another from channel 1
 * with no gaps (WledFixture::sendsDdp()). Each of those universes is patched
 * here, aimed at the device's IP ("outputIP") with the byte its first
 * channel goes to ("ddpOffset": 0, 512, 1024...). Its universes are written
 * on their own threads, each frame: the bytes are put together in the
 * device's own frame, which goes out once every universe aimed at the device
 * has given this frame's -- whole LEDs per packet (1,440 bytes: 480 RGB or
 * 360 RGBW), the last one with PUSH, so the device shows the frame at once
 * and whole. A universe that does not arrive holds nothing up: when one
 * comes round again first, the frame goes as it is.
 *
 * A frame that did not change goes once a second, no more, so a held look on
 * Wi-Fi costs next to nothing and the device does not time out back to its
 * own effects (WLED's realtime timeout is 2.5 s by default).
 *
 * The rig network gate (setTransmitNetworks()) applies per device, decided
 * off the send path (refreshTransmitGate()).
 */
class DdpPlugin final : public QLCIOPlugin
{
    Q_OBJECT
    Q_INTERFACES(QLCIOPlugin)
    Q_PLUGIN_METADATA(IID QLCIOPlugin_iid)

public:
    ~DdpPlugin() override;

    void init() override;
    QString name() const override;
    int capabilities() const override;
    QString pluginInfo() const override;

    /*********************************************************************
     * Outputs
     *********************************************************************/
public:
    bool openOutput(quint32 output, quint32 universe) override;
    void closeOutput(quint32 output, quint32 universe) override;
    QStringList outputs() override;
    QString outputInfo(quint32 output) override;
    bool supportsOutputTargets() const override { return true; }
    /** @reimp Show-only fixtures may use it (N1) */
    bool isNetworkDmxOutput() const override { return true; }
    void writeUniverse(quint32 universe, quint32 output, const QByteArray &data,
                       bool dataChanged) override;
    void setParameter(quint32 universe, quint32 line, Capability type,
                      QString name, QVariant value) override;
    void unSetParameter(quint32 universe, quint32 line, Capability type,
                        QString name) override;
    QStringList outputProblems(quint32 output, quint32 universe) const override;
    /** @reimp every device's gate decision, again (off the send path) */
    void refreshTransmitGate() override;

    /** DDP's port, on every device. */
    static constexpr quint16 defaultPort = 4048;
    /** The most data bytes in one packet: WLED's DDP_CHANNELS_PER_PACKET,
     *  whole LEDs either way (480 RGB, 360 RGBW). */
    static constexpr int maxDataPerPacket = 1440;
    /** A frame that did not change is sent again after this (ms). */
    static constexpr int keepAliveMs = 1000;

    /** The 10-byte header and @p data: version 1, PUSH when @p push,
     *  sequence @p seq (1-15), RGB or RGBW 8-bit (@p pixel 3 or 4), to the
     *  device's display (id 1), at byte @p offset. */
    static QByteArray packet(const QByteArray &data, quint32 offset, int pixel,
                             quint8 seq, bool push);

    /** Where the tests listen (they are not the device's port). */
    Q_INVOKABLE void setPort(int port);
    /** How long an unchanged frame waits (ms); tests run it faster. */
    Q_INVOKABLE void setKeepAlive(int ms);
    /** Frames sent to @p ip so far (each one or more packets). */
    Q_INVOKABLE int framesSent(const QString &ip) const;
    /** Frames to @p ip the OS refused to send (each logged; the frame goes
     *  again with the next write). */
    Q_INVOKABLE int sendFailures(const QString &ip) const;

private:
    /** One universe patched here: where its channels go. */
    struct Target
    {
        QString ip;
        int address = 1;            ///< 1-based
        int channels = 0;           ///< 0: to the end of the universe
        int offset = 0;             ///< on the device, bytes
        int pixel = 3;              ///< 3 RGB, 4 RGBW
        bool gateOpen = true;       ///< the rig network gate's decision for ip
    };

    /** One device: its frame, put together from its universes. */
    struct Device
    {
        QByteArray frame;
        QSet<quint32> written;      ///< universes that gave this frame
        bool changed = true;        ///< not sent since it changed
        qint64 sentAt = 0;          ///< ms on m_clock
        quint8 seq = 0;
        int frames = 0;
        int failures = 0;           ///< frames the OS would not send
    };

    /** How many of a universe's channels @p t sends. */
    static int partLength(const Target &t);
    /** The universes aimed at @p ip (m_mutex held). */
    QSet<quint32> universesOf(const QString &ip) const;
    /** @p d's frame out to @p ip, if it changed or the keep-alive is due
     *  (m_mutex held). */
    void sendLocked(const QString &ip, Device &d, int pixel, bool gateOpen);
    /** A device's frame starts again (a universe's place on it changed). */
    void resetDeviceLocked(const QString &ip);
    bool routeAllowed(const QString &host) const;

    mutable QMutex m_mutex;     ///< writeUniverse() runs on universe threads
    QHash<quint32, Target> m_targets;
    QHash<QString, Device> m_devices;
    QUdpSocket *m_socket = nullptr;
    quint16 m_port = defaultPort;
    int m_keepAliveMs = keepAliveMs;
    int m_packetData = maxDataPerPacket;    ///< data bytes a packet (a test makes one too big to send)
    QElapsedTimer m_clock;          ///< started once; only ever goes forward
};

#endif
