/*
  Q Light Controller Plus
  enttecdmxusbpro.cpp

  Copyright (C) Heikki Junnila, Massimo Callegari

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

#include <QDebug>
#include <QElapsedTimer>

#include "enttecdmxusbpro.h"
#include "midiprotocol.h"
#include "rdmprotocol.h"

#define ENTTEC_PRO_DMX_ZERO      char(0x00)
#define ENTTEC_PRO_RECV_DMX_PKT  char(0x05)
#define ENTTEC_PRO_SEND_DMX_RQ   char(0x06)
#define ENTTEC_PRO_READ_SERIAL   char(0x0A)
#define ENTTEC_PRO_GET_PARAMS    char(0x03)
#define ENTTEC_PRO_ENABLE_API2   char(0x0D)
#define ENTTEC_PRO_SEND_DMX_RQ2  char(0xA9)
#define ENTTEC_PRO_PORT_ASS_REQ  char(0xCB)
#define ENTTEC_PRO_START_OF_MSG  char(0x7E)
#define ENTTEC_PRO_END_OF_MSG    char(0xE7)
#define ENTTEC_PRO_MIDI_OUT_MSG  char(0xBE)
#define ENTTEC_PRO_MIDI_IN_MSG   char(0xE8)

// RDM defines
#define ENTTEC_PRO_RDM_SEND             char(0x07)
#define ENTTEC_PRO_RDM_DISCOVERY_REQ    char(0x0B)
#define ENTTEC_PRO_RDM_RECV_TIMEOUT     char(0x0C)
#define ENTTEC_PRO_RDM_RECV_TIMEOUT2    char(0x8E)
#define ENTTEC_PRO_RDM_SEND2            char(0x9D)
#define ENTTEC_PRO_RDM_DISCOVERY_REQ2   char(0xB6)

// DMXking defines
#define DMXKING_ESTA_ID          0x6A6B
#define ULTRADMX_DMX512A_DEV_ID  0x00
#define ULTRADMX_MICRO_DEV_ID    0x03

#define DMXKING_USB_DEVICE_MANUFACTURER 0x4D
#define DMXKING_USB_DEVICE_NAME         0x4E
#define DMXKING_DMX_PORT_COUNT          0x63
#define DMXKING_DMX_PORT_DIRECTION      0x71
#define DMXKING_SEND_DMX_PORT1          char(0x64)
#define DMXKING_SEND_DMX_PORT2          char(0x65)

#define MAX_READ_ATTEMPTS   5
#define MAX_INPUT_PACKETS   32

//#define DEBUG_RDM

/****************************************************************************
 * Initialization
 ****************************************************************************/

EnttecDMXUSBPro::EnttecDMXUSBPro(DMXInterface *iface, quint32 outputLine, quint32 inputLine)
    : QThread(NULL)
    , DMXUSBWidget(iface, outputLine, DEFAULT_OUTPUT_FREQUENCY)
    , m_dmxKingMode(false)
    , m_isThreadRunning(false)
    , m_rdm(NULL)
    , m_universe(UINT_MAX)
{
    m_inputBaseLine = inputLine;

    // configure one input/output port
    QList<int> ports;
    ports << (DMXUSBWidget::DMX | DMXUSBWidget::Output | DMXUSBWidget::Input);
    setPortsMapping(ports);

    // by default, set the serial number
    // provided by FTDI
    m_proSerial = serial();

    // then attempt to extract
    // the vendor serial number
    extractSerial();

    // and the firmware: Enttec's DMX-only build never answers RDM
    extractFirmware();
}

EnttecDMXUSBPro::~EnttecDMXUSBPro()
{
    qDebug() << Q_FUNC_INFO;
    close(m_inputBaseLine, true);
    close(m_outputBaseLine, false);
    // A line of another port may still be open
    stopThread();

    delete m_rdm;
}

bool EnttecDMXUSBPro::writeLabelRequest(DMXInterface *iface, int label)
{
    QByteArray request;
    request.append(ENTTEC_PRO_START_OF_MSG);
    request.append(label);
    request.append(char(0)); // data length LSB
    request.append(char(0)); // data length MSB
    request.append(ENTTEC_PRO_END_OF_MSG);

    return iface->write(request);
}

bool EnttecDMXUSBPro::readResponse(DMXInterface *iface, char label, QByteArray &payload)
{
    if (iface == NULL)
        return false;

    int attemptCount = 0;
    QByteArray data;

    while (attemptCount < 10)
    {
        data.append(iface->read(1024));

        if (data.size() == 0)
        {
            qDebug() << "No data read";
            return false;
        }

        if (data[0] != ENTTEC_PRO_START_OF_MSG)
        {
            qDebug() << Q_FUNC_INFO << "Reply message wrong start code: " << QString::number(uchar(data.at(0)), 16);
            return false;
        }

        // start | label | data length
        if (data.size() < 4)
            return false;

        char labelRead = data[1];
        const int dataLen = (uchar(data.at(3)) << 8) | uchar(data.at(2));

        // data is not enough. Request more
        if (data.length() < dataLen + 5)
        {
            qDebug() << "Not enough data. Read more";
            attemptCount++;
            continue;
        }

        // check if we got the expected label
        // otherwise, read more data until
        // reaching maximum attempts
        if (labelRead != label)
        {
            qDebug() << "Mismatching label. Expected" << uchar(label) << "got" << uchar(labelRead);
            data.remove(0, dataLen + 5);
            attemptCount++;
            continue;
        }

        payload = data.mid(4, dataLen);
        return true;
    }

    return false;
}

void EnttecDMXUSBPro::parsePortFlags(const QByteArray &inArray, QByteArray &outArray)
{
    if (inArray.size() < 4)
    {
        qWarning() << "Malformed port configuration detected" << inArray;
        return;
    }

    quint8 direction        = static_cast<quint8>(inArray[0]);
    quint8 usbDMX           = static_cast<quint8>(inArray[1]);
    quint8 artnetSACN       = static_cast<quint8>(inArray[2]);
    quint8 artnetSACNSelect = static_cast<quint8>(inArray[3]);

    for (int i = 0; i < outArray.size(); ++i)
    {
        quint8 flags = 0;

        flags |= (direction & (1 << i))        ? Input               : Output;
        if (usbDMX & (1 << i))                 flags |= USB_DMX_Forward;
        if (artnetSACN & (1 << i))             flags |= ArtNet_sACN_Forward;
        if (artnetSACNSelect & (1 << i))       flags |= ArtNet_sACN_Select;

        outArray[i] = static_cast<char>(flags);
    }
}

bool EnttecDMXUSBPro::detectDMXKingDevice(DMXInterface *iface,
                                          QString &manufName, QString &deviceName,
                                          int &ESTA_ID, int &DEV_ID,
                                          QByteArray &portDirection)
{
    bool ret = false;

    if (iface->open() == false)
        return false;

    iface->setLineProperties();
    iface->setFlowControl();
    iface->setBaudRate();
    iface->purgeBuffers();

    // retrieve ESTA ID and Manufacturer name
    if (writeLabelRequest(iface, DMXKING_USB_DEVICE_MANUFACTURER) == false)
    {
        qDebug() << Q_FUNC_INFO << "Cannot write data to device";
        return false;
    }

    QByteArray payload;

    if (readResponse(iface, DMXKING_USB_DEVICE_MANUFACTURER, payload))
    {
        if (payload.length() > 2)
        {
            ESTA_ID = (uchar(payload.at(1)) << 8) | uchar(payload.at(0));
            manufName = QString(payload.mid(2, payload.length() - 2));
            qDebug() << "--------> Device Manufacturer: " << manufName;
        }
    }

    // retrieve Device ID and Device name
    if (writeLabelRequest(iface, DMXKING_USB_DEVICE_NAME) == false)
    {
        qDebug() << Q_FUNC_INFO << "Cannot write data to device";
        return false;
    }

    if (readResponse(iface, DMXKING_USB_DEVICE_NAME, payload))
    {
        if (payload.length() > 2)
        {
            DEV_ID = (uchar(payload.at(1)) << 8) | uchar(payload.at(0));
            deviceName = QString(payload.mid(2, payload.length() - 2));
            qDebug() << "--------> Device Name: " << deviceName;
        }
    }

    qDebug() << "--------> ESTA Code: " << QString::number(ESTA_ID, 16) << ", Device ID: " << QString::number(DEV_ID, 16);

    // if this is a DMXKing device, gather ports configuration
    if (ESTA_ID == DMXKING_ESTA_ID)
    {
        // retrieve the number of ports
        if (writeLabelRequest(iface, DMXKING_DMX_PORT_COUNT) == false)
        {
            qDebug() << Q_FUNC_INFO << "Cannot write data to device";
            return false;
        }

        uchar portsNumber = 0;

        if (readResponse(iface, DMXKING_DMX_PORT_COUNT, payload))
        {
            if (payload.length())
            {
                portsNumber = uchar(payload[0]);
                qDebug() << "Number of ports detected:" << portsNumber;

                portDirection.fill(0x00, portsNumber);

                // retrieve the ports configuration
                if (writeLabelRequest(iface, DMXKING_DMX_PORT_DIRECTION) == false)
                {
                    qDebug() << Q_FUNC_INFO << "Cannot write data to device";
                    return false;
                }

                if (readResponse(iface, DMXKING_DMX_PORT_DIRECTION, payload))
                {
                    parsePortFlags(payload, portDirection);
                    qDebug() << "Port direction" << portDirection;
                }
            }
        }

        ret = true;
    }

    iface->close();

    return ret;
}

DMXUSBWidget::Type EnttecDMXUSBPro::type() const
{
    if (name().toUpper().contains("PRO MK2") == true)
        return ProMk2;
    else if (m_dmxKingMode)
        return UltraPro;
    else
        return ProRXTX;
}

void EnttecDMXUSBPro::setDMXKingMode()
{
    m_dmxKingMode = true;
}

QString EnttecDMXUSBPro::additionalInfo() const
{
    QString info;

    info += QString("<P>");

    if (m_dmxKingMode == true)
        info += QString("<B>%1:</B> %2").arg(tr("Protocol")).arg("ultraDMX USB Pro");
    else
        info += QString("<B>%1:</B> %2").arg(tr("Protocol")).arg("ENTTEC");

    info += QString("<BR>");
    info += QString("<B>%1:</B> %2").arg(tr("Manufacturer")).arg(vendor());
    info += QString("<BR>");
    info += QString("<B>%1:</B> %2").arg(tr("Serial number")).arg(m_proSerial);
    info += QString("</P>");

    return info;
}

/****************************************************************************
 * Open & Close
 ****************************************************************************/

bool EnttecDMXUSBPro::configureLine(ushort dmxLine, bool isMidi)
{
    qDebug() << "EnttecDMXUSBPro: Configuring line: " << dmxLine << "MIDI line:" << isMidi;

    if (dmxLine >= 1)
    {
        QByteArray request;
        request.append(ENTTEC_PRO_START_OF_MSG); // DMX start code (Which constitutes the + 1 below)
        request.append(ENTTEC_PRO_ENABLE_API2); // Enable API2
        request.append(char(0x04)); // data length LSB
        request.append(ENTTEC_PRO_DMX_ZERO); // data length MSB
        request.append(char(0xAD)); // Magic number. WTF ??
        request.append(char(0x88)); // Magic number. WFT ??
        request.append(char(0xD0)); // Magic number. WTF ??
        request.append(char(0xC8)); // Magic number. WTF ??
        request.append(ENTTEC_PRO_END_OF_MSG); // Stop byte

        /* Write "Set API Key Request" message */
        if (iface()->write(request) == false)
        {
            qWarning() << Q_FUNC_INFO << name() << "FTDI write filed (DMX2 port config)";
            return false;
        }

        request.clear();
        request.append(ENTTEC_PRO_START_OF_MSG);
        request.append(ENTTEC_PRO_PORT_ASS_REQ);
        request.append(char(0x02)); // data length LSB - 2 bytes
        request.append(ENTTEC_PRO_DMX_ZERO); // data length MSB
        request.append(char(0x01)); // Port 1 enabled for DMX and RDM
        if (isMidi)
            request.append(char(0x02)); // Port 2 enabled for MIDI IN and MIDI OUT
        else
            request.append(char(0x01)); // Port 2 enabled for DMX and RDM
        request.append(ENTTEC_PRO_END_OF_MSG); // Stop byte

        /* Write "Set Port Assignment Request" message */
        if (iface()->write(request) == false)
        {
            qWarning() << Q_FUNC_INFO << name() << "FTDI write filed (DMX1 port config)";
            return false;
        }
    }

    return true;
}

bool EnttecDMXUSBPro::open(quint32 line, bool input)
{
    InterfaceAction cmd;
    cmd.action = OpenLine;
    cmd.param1 = line;
    cmd.param2 = input;
    {
        QMutexLocker locker(&m_actionsMutex);
        if (m_wantedLines.contains(qMakePair(line, input)) == false)
            m_wantedLines.append(qMakePair(line, input));
        m_actionsQueue.append(cmd);
    }

    // if needed, start the input/output thread
    if (m_isThreadRunning == false)
    {
        // one that gave up (the device would not open) may still be on its
        // way out
        if (QThread::currentThread() != this)
            wait();
        m_isThreadRunning = true;
        start();
    }

    return true;
}

void EnttecDMXUSBPro::queueAction(const InterfaceAction &action)
{
    QMutexLocker locker(&m_actionsMutex);
    m_actionsQueue.append(action);
}

bool EnttecDMXUSBPro::isWanted(quint32 line, bool input) const
{
    QMutexLocker locker(&m_actionsMutex);
    return m_wantedLines.contains(qMakePair(line, input));
}

bool EnttecDMXUSBPro::close(quint32 line, bool input)
{
    /* Review 10 H1: the frame this output was given last (a closing line's:
       its Show-only channels at safe) reaches the Pro before the port is
       let go -- the Pro's firmware repeats the last frame it received, for
       as long as it has power. */
    /* With another port still open the thread keeps running, and skips a
       port once it is closed: the port is left to drain -- the thread
       sends it once more on its next pass, or, if the thread is stopped
       first (the other port closing too: a rescan), it is sent here after
       the join (review 12 F2). Nothing waits: an ordinary re-patch never
       stalls (review 11). */
    const quint32 portIndex = input ? UINT_MAX : lineToPortIndex(line, DMXUSBWidget::Output);
    const bool output = portIndex < quint32(m_portsInfo.count())
                        && m_portsInfo.at(int(portIndex)).m_openDirection == DMXUSBWidget::Output;
    if (output && openPortsCount() > 1 && portIndex < 32)
        m_drainPorts.fetch_or(1u << portIndex, std::memory_order_acq_rel);

    InterfaceAction cmd;
    cmd.action = CloseLine;
    cmd.param1 = line;
    cmd.param2 = input;
    bool last = false;
    {
        QMutexLocker locker(&m_actionsMutex);
        const bool wasWanted = m_wantedLines.removeAll(qMakePair(line, input)) > 0;
        last = wasWanted && m_wantedLines.isEmpty();
        m_actionsQueue.append(cmd);
    }

    // if this is the last line to close,
    // stop the input/output thread. Counted by the lines asked for, not the
    // ports open: the thread may not have opened this one yet.
    if (last)
    {
        stopThread();
        // The thread is gone: the last frames from here -- the ports left to
        // drain, then this one -- the device still open.
        const quint32 drain = m_drainPorts.exchange(0, std::memory_order_acq_rel);
        for (int i = 0; i < m_portsInfo.count() && i < 32; i++)
            if ((drain & (1u << i)) && isOpen())
                sendPort(i);
        if (output)
            flushPort(int(portIndex));
    }

    return DMXUSBWidget::close(line, input);
}

/************************************************************************
 * Input
 ************************************************************************/

// Whether the buffer holds a whole packet from its first start byte on
static bool completePacketBuffered(const QByteArray &buffer)
{
    int startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
    if (startIdx == -1 || buffer.size() < startIdx + 5)
        return false;

    int dataLen = (static_cast<uchar>(buffer[startIdx + 3]) << 8) | static_cast<uchar>(buffer[startIdx + 2]);
    return buffer.size() >= startIdx + 4 + dataLen + 1;
}

int EnttecDMXUSBPro::readData(QByteArray &payload, bool &isMIDI, int RDM)
{
    // (Not a static: every Pro reads in its own thread.)
    QByteArray &buffer = m_readBuffer;
    int attempt = 0;

    isMIDI = false;
    payload.clear();

    while (attempt < MAX_READ_ATTEMPTS)
    {
        // a whole packet is already buffered: hand it out without
        // waiting for new data, which might not come
        bool buffered = completePacketBuffered(buffer);
        QByteArray chunk;
        if (buffered == false)
            chunk = iface()->read(READ_CHUNK_SIZE);

        if (chunk.isEmpty() && buffered == false)
        {
            // among DMX data, the RDM request might be in a queue
            // so give some time to the adapter to output the request
            if (RDM == GetSetCommand)
            {
                msleep(100);
                attempt++;
                continue;
            }

            if (attempt == 0)
                return 0; // No data at all
        }

        buffer.append(chunk);

        //qDebug() << "Data in buffer:" << buffer.toHex(',');

        // What comes before a start byte is part of no packet: not kept.
        int startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
        if (startIdx != 0)
        {
            buffer.remove(0, startIdx < 0 ? buffer.size() : startIdx);
            startIdx = buffer.isEmpty() ? -1 : 0;
        }

        while (startIdx != -1 && buffer.size() >= startIdx + 5)
        {
            char label = buffer[startIdx + 1];
            int lenLSB = static_cast<uchar>(buffer[startIdx + 2]);
            int lenMSB = static_cast<uchar>(buffer[startIdx + 3]);
            int dataLen = (lenMSB << 8) | lenLSB;
            int packetLen = 4 + dataLen + 1;

            if (buffer.size() < startIdx + packetLen)
                break; // Incomplete packet

            if (buffer[startIdx + packetLen - 1] != ENTTEC_PRO_END_OF_MSG)
            {
                qWarning() << Q_FUNC_INFO << "Malformed packet (missing END byte)";
                buffer.remove(0, startIdx + 1);
                startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
                continue;
            }

            QByteArray packet = buffer.mid(startIdx, packetLen);
            buffer.remove(0, startIdx + packetLen); // Consume the packet

            // Skip RDM timeout packets
            if (label == ENTTEC_PRO_RDM_RECV_TIMEOUT || label == ENTTEC_PRO_RDM_RECV_TIMEOUT2)
            {
                //qDebug() << "RDM timeout received, skipping packet";
                startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
                continue;
            }

            // MIDI packet
            if (label == ENTTEC_PRO_MIDI_IN_MSG)
            {
                isMIDI = true;
                payload.append(packet.mid(4, dataLen));

                // Keep scanning next packets while they are MIDI
                while (true)
                {
                    int nextStart = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
                    if (nextStart == -1 || buffer.size() < nextStart + 5)
                        break;

                    char nextLabel = buffer[nextStart + 1];
                    int lenLSB = static_cast<uchar>(buffer[nextStart + 2]);
                    int lenMSB = static_cast<uchar>(buffer[nextStart + 3]);
                    int nextLen = (lenMSB << 8) | lenLSB;
                    int nextPacketLen = 4 + nextLen + 1;

                    if (buffer.size() < nextStart + nextPacketLen)
                        break; // Wait for more data

                    if (buffer[nextStart + nextPacketLen - 1] != ENTTEC_PRO_END_OF_MSG)
                    {
                        qWarning() << Q_FUNC_INFO << "Malformed MIDI packet (missing END)";
                        buffer.remove(0, nextStart + 1);
                        continue;
                    }

                    if (nextLabel != ENTTEC_PRO_MIDI_IN_MSG)
                        break; // Stop if label changes

                    QByteArray midiPkt = buffer.mid(nextStart, nextPacketLen);
                    payload.append(midiPkt.mid(4, nextLen));
                    buffer.remove(0, nextStart + nextPacketLen);
                }

                return payload.size();
            }

            // Serial number packet — return raw payload as-is
            if (label == ENTTEC_PRO_READ_SERIAL)
            {
                payload = packet.mid(4, dataLen);
                return payload.size();
            }

            // DMX data packet
            if (label == ENTTEC_PRO_RECV_DMX_PKT)
            {
                isMIDI = false;
                int offset = 4;

                // The status byte, and a start code: less than that is no DMX.
                if (dataLen < 2)
                {
                    startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
                    continue;
                }

                uchar status = static_cast<uchar>(packet[offset++]);
                if (status & 0x01)
                    qWarning() << Q_FUNC_INFO << "Widget receive queue overflowed";
                if (status & 0x02)
                    qWarning() << Q_FUNC_INFO << "Widget receive overrun occurred";

                if (RDM == None)
                {
                    uchar startCode = static_cast<uchar>(packet[offset++]);
                    if (startCode != 0)
                    {
                        // RDM, text, SIP...: not channel levels, whoever sent them.
                        qDebug() << Q_FUNC_INFO << "Non-standard DMX startcode received:" << startCode;
                        startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
                        continue;
                    }
                    dataLen -= 2;
                }
                else
                {
                    dataLen -= 1;
                }

                payload = packet.mid(packet.size() - 1 - dataLen, dataLen);
                return payload.size();
            }

            // Unknown label, skip
            qWarning() << Q_FUNC_INFO << "Unknown label:" << static_cast<int>(label);
            startIdx = buffer.indexOf(ENTTEC_PRO_START_OF_MSG);
        }

        attempt++;
    }

    // No valid packet found after retries
    return 0;
}

/****************************************************************************
 * Name & Serial
 ****************************************************************************/

QString EnttecDMXUSBPro::uniqueName(ushort line, bool input) const
{
    QString devName;

    devName = realName();

    if (devName.isEmpty())
        devName = name();

    if (input)
    {
        if (m_portsInfo[line].m_portFlags & DMXUSBWidget::MIDI)
            return QString("%1 - %2 - (S/N: %3)").arg(devName, QObject::tr("MIDI Input"), m_proSerial);
        else
            return QString("%1 - %2 - (S/N: %3)").arg(devName, QObject::tr("DMX Input"), m_proSerial);
    }
    else
    {
        if (m_portsInfo[line].m_portFlags & DMXUSBWidget::MIDI)
            return QString("%1 - %2 - (S/N: %3)").arg(devName, QObject::tr("MIDI Output"), m_proSerial);
        else
            return QString("%1 - %2 %3 - (S/N: %4)").arg(devName, QObject::tr("DMX Output"), QString::number(line + 1), m_proSerial);
    }
}

bool EnttecDMXUSBPro::extractSerial()
{
    bool result = false;
    QByteArray request;
    request.append(ENTTEC_PRO_START_OF_MSG);
    request.append(ENTTEC_PRO_READ_SERIAL);
    request.append(ENTTEC_PRO_DMX_ZERO); // data length LSB
    request.append(ENTTEC_PRO_DMX_ZERO); // data length MSB
    request.append(ENTTEC_PRO_END_OF_MSG);

    iface()->open();
    iface()->clearRts();

    if (iface()->write(request) == true)
    {
        msleep(50);
        QByteArray reply;
        bool notUsed;
        int bytesRead = readData(reply, notUsed);

        if (bytesRead != 4)
        {
            qWarning() << Q_FUNC_INFO << name() << "gave malformed serial reply - length:" << bytesRead;
            return result;
        }

        /* Reply message is:
           { 0x7E 0x0A 0x04 0x00 0xNN, 0xNN, 0xNN, 0xNN 0xE7 }
           Where 0xNN represent widget's unique serial number in BCD */
        if (bytesRead == 4)
        {
            m_proSerial = m_proSerial.asprintf("%x%.2x%.2x%.2x", uchar(reply[3]),
                                                                 uchar(reply[2]),
                                                                 uchar(reply[1]),
                                                                 uchar(reply[0]));
            qDebug() << Q_FUNC_INFO << "Serial number OK: " << m_proSerial;
            result = true;
        }
        else
        {
            qWarning() << Q_FUNC_INFO << name() << "gave malformed serial reply:" << reply.toHex(',');
        }
    }
    else
    {
        qWarning() << Q_FUNC_INFO << name() << "will not accept serial request";
    }

    iface()->close();
    return result;
}

bool EnttecDMXUSBPro::extractFirmware()
{
    /* Get Widget Parameters: two bytes of user configuration wanted (none).
       Reply: firmware LSB, firmware MSB, break time, MAB time, rate. */
    QByteArray request;
    request.append(ENTTEC_PRO_START_OF_MSG);
    request.append(ENTTEC_PRO_GET_PARAMS);
    request.append(char(2));
    request.append(ENTTEC_PRO_DMX_ZERO);
    request.append(ENTTEC_PRO_DMX_ZERO);
    request.append(ENTTEC_PRO_DMX_ZERO);
    request.append(ENTTEC_PRO_END_OF_MSG);

    bool result = false;
    iface()->open();
    if (iface()->write(request) == true)
    {
        msleep(50);
        QByteArray payload;
        if (readResponse(iface(), ENTTEC_PRO_GET_PARAMS, payload) && payload.size() >= 2)
        {
            m_firmware = quint16((uchar(payload[1]) << 8) | uchar(payload[0]));
            qDebug() << Q_FUNC_INFO << name() << "firmware" << firmwareText(m_firmware);
            result = true;
        }
    }
    iface()->close();
    return result;
}

QString EnttecDMXUSBPro::firmwareText(quint16 version)
{
    return QString("%1.%2").arg(version >> 8).arg(version & 0xFF, 2, 10, QChar('0'));
}

bool EnttecDMXUSBPro::dmxOnlyFirmware() const
{
    if (m_firmware == 0 || m_dmxKingMode || type() != ProRXTX)
        return false;
    if (vendor().contains("ENTTEC", Qt::CaseInsensitive) == false)
        return false;
    return (m_firmware >> 8) < 2;
}

QString EnttecDMXUSBPro::rdmProblem() const
{
    if (dmxOnlyFirmware() == false)
        return QString();
    return QObject::tr("This USB Pro has DMX-only firmware (%1). RDM needs Enttec's DMX/RDM firmware: "
                       "install it with Enttec's EMU app.").arg(firmwareText(m_firmware));
}

/************************************************************************
 * Output
 ************************************************************************/

bool EnttecDMXUSBPro::writeUniverse(quint32 universe, quint32 output, const QByteArray& data, bool dataChanged)
{
    Q_UNUSED(universe)

    if (isOpen() == false)
    {
        qDebug() << "[DMXUSB] writeUniverse: device is not open!";
        return false;
    }

    quint32 portIndex = lineToPortIndex(output, DMXUSBWidget::Output);
    if (portIndex >= quint32(m_portsInfo.count()))
        return false;

    if (m_portsInfo[portIndex].m_universeData.size() == 0)
    {
        m_portsInfo[portIndex].m_universeData.append(data);
        m_portsInfo[portIndex].m_universeData.append(DMX_CHANNELS - data.size(), 0);
    }

    if (dataChanged)
        m_portsInfo[portIndex].m_universeData.replace(0, data.size(), data);

    return true;
}

/************************************************************************
 * Input/Output Thread
 ************************************************************************/

void EnttecDMXUSBPro::run()
{
    qDebug() << "ENTTEC PRO: INPUT/OUTPUT thread started";
    QElapsedTimer timer;

    /** Flag that indicates if the IO thread
     *  should read input data as well */
    bool readInput = false;

    while (m_isThreadRunning == true)
    {
        timer.restart();

        /* **************************************************************
         *                       CHECK PENDING ACTIONS
         * ************************************************************ */
        InterfaceAction cmd;
        bool haveAction = false;
        {
            QMutexLocker locker(&m_actionsMutex);
            if (m_actionsQueue.isEmpty() == false)
            {
                cmd = m_actionsQueue.takeFirst();
                haveAction = true;
            }
        }
        if (haveAction)
        {
            switch (cmd.action)
            {
                case OpenLine:
                {
                    quint32 line = cmd.param1.toUInt();
                    bool input = cmd.param2.toBool();

                    // closed again before the thread got here
                    if (isWanted(line, input) == false)
                        break;

                    if (DMXUSBWidget::open(line, input) == false)
                    {
                        close(line, input);
                        m_isThreadRunning = false;
                        break;
                    }

                    // closed while the device was opening
                    if (isWanted(line, input) == false)
                    {
                        DMXUSBWidget::close(line, input);
                        break;
                    }

                    if (iface()->clearRts() == false)
                    {
                        close(line, input);
                        m_isThreadRunning = false;
                        break;
                    }

                    // specific port configuration are needed only by ENTTEC
                    if (m_dmxKingMode == false)
                    {
                        quint32 portIndex = lineToPortIndex(line, input ? DMXUSBWidget::Input : DMXUSBWidget::Output);
                        if (input == false)
                        {
                            if (m_portsInfo[portIndex].m_portFlags & DMXUSBWidget::MIDI)
                                configureLine(portIndex, true);
                            else
                                configureLine(portIndex, false);
                        }
                        else
                        {
                            if (m_portsInfo[portIndex].m_portFlags & DMXUSBWidget::MIDI)
                                configureLine(portIndex, true);
                        }
                    }

                    if (input)
                        readInput = true;
                }
                break;
                case CloseLine:
                {
                    //quint32 line = cmd.param1.toUInt();
                    bool input = cmd.param2.toBool();

                    // disable input if no longer needed
                    int count = 0;
                    for (int i = 0; i < m_portsInfo.count(); i++)
                    {
                        if (m_portsInfo.at(i).m_openDirection == DMXUSBWidget::Input)
                            count++;
                    }
                    if (input == true && count == 0)
                        readInput = false;
                }
                break;
                case RDMCommand:
                {
                    quint32 line = cmd.param1.toUInt();
                    uchar command = cmd.param2.toUInt();
                    quint32 portIndex = lineToPortIndex(line, DMXUSBWidget::Output);

                    if (m_rdm == NULL)
                        m_rdm = new RDMProtocol();

                    QByteArray ba;
                    int len;
                    bool ok;

                    QString sn = m_proSerial.isEmpty() ? serial() : m_proSerial;
                    quint32 devID = sn.toUInt(&ok, 16);

                    m_rdm->setEstaID(0x454E);
                    m_rdm->setDeviceId(portIndex == 1 ? devID + 1 : devID);

                    m_rdm->packetizeCommand(command, cmd.param3, true, ba);
                    len = ba.length();

                    ba.prepend(len >> 8);
                    ba.prepend(len & 0xFF);

                    /* Only a DISC_UNIQUE_BRANCH is a discovery request on the
                       wire (no checksummed reply, colliding answers); a mute
                       or un-mute is sent and answered like a GET. Sent as a
                       discovery request, a mute's ordinary reply was parsed
                       as a branch answer and read as a collision. */
                    const bool branch = command == DISCOVERY_COMMAND
                            && (cmd.param3.length() < 2
                                || cmd.param3.at(1).toUInt() == PID_DISC_UNIQUE_BRANCH);
                    if (branch)
                    {
                        ba.prepend(portIndex == 1 ? ENTTEC_PRO_RDM_DISCOVERY_REQ2 : ENTTEC_PRO_RDM_DISCOVERY_REQ);
                    }
                    else if (cmd.param3.length() >= 2)
                    {
                        ba.prepend(portIndex == 1 ? ENTTEC_PRO_RDM_SEND2 : ENTTEC_PRO_RDM_SEND);
                    }
                    ba.prepend(ENTTEC_PRO_START_OF_MSG);

                    ba.append(ENTTEC_PRO_END_OF_MSG);
#ifdef DEBUG_RDM
                    qDebug().nospace().noquote() << "[RDM] Sending RDM command 0x" << QString::number(command, 16) << " with params: " << cmd.param3;
                    qDebug() << "[RDM] Sending RDM command" << m_universe << portIndex << ba.toHex(',');
#endif
                    int bytesRead = 0;
                    QByteArray reply;

                    for (int r = 0; r < MAX_READ_ATTEMPTS; r++)
                    {
                        if (iface()->write(ba) == false)
                        {
                            qWarning() << Q_FUNC_INFO << name() << "will not accept RDM data";
                            break;
                        }

                        // give some time to reply
                        msleep(10);
                        bool isMIDI = false;
                        bytesRead = readData(reply, isMIDI, branch ? Discovery : GetSetCommand);
#ifdef DEBUG_RDM
                        qDebug() << "[RDM] Data received" << bytesRead << reply.toHex(',');
#endif
                        if (bytesRead || branch)
                            break;
                        // Asked again; the lights don't wait for all the tries.
                        sendOpenPorts();
                        msleep(100);
                    }
                    if (bytesRead)
                    {
                        QVariantMap values;
                        bool result = false;

                        if (branch)
                            result = m_rdm->parseDiscoveryReply(reply, values);
                        else
                            result = m_rdm->parsePacket(reply, values);

                        if (result == true)
                            emit rdmValueChanged(m_universe, line, values);
                        else
                        {
                            values.insert("DISCOVERY_ERRORS", 1);
                            emit rdmValueChanged(m_universe, line, values);
                        }
                    }
                    else
                    {
                        if (branch)
                        {
                            QVariantMap values;
                            values.insert("DISCOVERY_NO_REPLY", 1);
                            emit rdmValueChanged(m_universe, line, values);
                        }
                        else
                            qDebug() << "No RDM reply received";
                    }
                }
                break;
            }
        }

        // no open output lines: do nothing
        if (openPortsCount() == 0)
            goto framesleep;

        /* **************************************************************
         *               SEND DMX OR MIDI DATA TO OUTPUT PORTS
         * ************************************************************ */
        sendOpenPorts();
        // Ports closed since the last pass, while others stay open: once more.
        {
            const quint32 drain = m_drainPorts.exchange(0, std::memory_order_acq_rel);
            for (int i = 0; i < m_portsInfo.count() && i < 32; i++)
                if (drain & (1u << i))
                    sendPort(i);
        }
        m_outputPasses.fetch_add(1, std::memory_order_release);

        /* **************************************************************
         *                  READ DMX OR MIDI INPUT DATA
         * ************************************************************ */
        if (readInput)
        {
            QByteArray payload, dmxPayload;
            bool isMIDI = false;

            // Take every packet waiting (up to a limit, so the output keeps its rate):
            // MIDI in order, DMX only the newest, as it carries every channel.
            // Taking one packet per frame let them pile up whenever the widget sent
            // more than one during a frame, and the input lagged further and further.
            for (int packets = 0; packets < MAX_INPUT_PACKETS; packets++)
            {
                if (readData(payload, isMIDI) == 0)
                    break;

                if (isMIDI)
                    receiveMidi(payload);
                else
                    dmxPayload = payload;
            }

            if (!dmxPayload.isEmpty())
                receiveDmx(dmxPayload);
        }

framesleep:
        int timetoSleep = m_frameTimeUs - (timer.nsecsElapsed() / 1000);
        if (timetoSleep < 0)
            qWarning() << "DMX output is running late!";
        else
            usleep(timetoSleep);
    }

    qDebug() << "INPUT/OUTPUT thread terminated";
}

void EnttecDMXUSBPro::sendOpenPorts()
{
    for (int i = 0; i < m_portsInfo.count(); i++)
        if (m_portsInfo[i].m_openDirection == DMXUSBWidget::Output)
            sendPort(i);
}

void EnttecDMXUSBPro::receiveDmx(const QByteArray &levels)
{
    /* Kept apart from the ports' own data: port 0 may well be an output
       (an ultraDMX MAX with one port out and one in), and what is received
       must never be what is sent. */
    const int count = qMin(int(levels.size()), DMX_CHANNELS);
    if (m_receivedDmx.size() != DMX_CHANNELS)
        m_receivedDmx.fill(char(0), DMX_CHANNELS);

    for (int i = 0; i < count; ++i)
    {
        if (levels.at(i) == m_receivedDmx.at(i))
            continue;
        m_receivedDmx[i] = levels.at(i);
        emit valueChanged(UINT_MAX, m_inputBaseLine, i, uchar(levels.at(i)));
    }
}

void EnttecDMXUSBPro::receiveMidi(const QByteArray &bytes)
{
    const quint32 line = m_inputBaseLine + inputsNumber() - 1;

    auto tell = [this, line](uchar cmd, uchar data1, uchar data2) {
        quint32 channel = 0;
        uchar value = 0;
        if (QLCMIDIProtocol::midiToInput(cmd, data1, data2, MAX_MIDI_CHANNELS, &channel, &value) == false)
            return;
        emit valueChanged(UINT_MAX, line, channel, value);
        if (cmd >= MIDI_BEAT_CLOCK && cmd <= MIDI_BEAT_STOP)
            emit valueChanged(UINT_MAX, line, channel, 0);
    };

    /* One byte at a time, its place kept between packets: a message may be
       cut in two by them, share the status byte of the one before, or have a
       clock byte in its middle. */
    for (const char c : bytes)
    {
        const uchar byte = uchar(c);
        if (byte >= 0xF8)
        {
            tell(byte, 0, 0);
        }
        else if (byte & 0x80)
        {
            m_midiStatus = byte;
            m_midiData1 = -1;
            // One with no data after it; a SysEx (F0) is passed over to its end.
            if (byte > 0xF3)
            {
                tell(byte, 0, 0);
                m_midiStatus = 0;
            }
        }
        else if (m_midiStatus != 0 && m_midiStatus != 0xF0)
        {
            const uchar kind = m_midiStatus < 0xF0 ? (m_midiStatus & 0xF0) : m_midiStatus;
            const bool two = kind != MIDI_PROGRAM_CHANGE && kind != MIDI_CHANNEL_AFTERTOUCH
                    && kind != 0xF1 && kind != 0xF3;
            if (two && m_midiData1 < 0)
            {
                m_midiData1 = byte;
                continue;
            }
            // (127: a program change is a press, as on every MIDI input.)
            tell(m_midiStatus, two ? uchar(m_midiData1) : byte, two ? byte : uchar(127));
            m_midiData1 = -1;
            // Only channel messages share a status byte.
            if (m_midiStatus >= 0xF0)
                m_midiStatus = 0;
        }
    }
}

void EnttecDMXUSBPro::sendPort(int i)
{
    int dataLen = m_portsInfo[i].m_universeData.length();
    if (dataLen == 0)
        return;

    if (m_portsInfo[i].m_portFlags & DMXUSBWidget::MIDI)
    {
        QByteArray request;

        if (m_portsInfo[i].m_compareData.size() == 0)
            m_portsInfo[i].m_compareData.fill(0, 512);

        // send only values that changed
        for (int j = 0; j < m_portsInfo[i].m_universeData.length(); j++)
        {
            char val = m_portsInfo[i].m_universeData[j];

            if (val == m_portsInfo[i].m_compareData[j])
                continue;

            m_portsInfo[i].m_compareData[j] = val;

            request.clear();
            request.prepend(ENTTEC_PRO_START_OF_MSG); // Start byte
            request.append(ENTTEC_PRO_MIDI_OUT_MSG);
            request.append(char(0x03)); // size LSB: 3 bytes
            request.append(char(0x00)); // size MSB

            uchar cmd = 0;
            uchar data1 = 0, data2 = 0;

            if (QLCMIDIProtocol::feedbackToMidi(i + 1, val,
                                                MAX_MIDI_CHANNELS, // MIDI output channel is always OMNI
                                                true, // send Note OFF
                                                &cmd, &data1, &data2) == true)
            {
                qDebug() << Q_FUNC_INFO << "cmd:" << cmd << "data1:" << data1 << "data2:" << data2;
                request.append(cmd);
                request.append(data1);
                request.append(data2);
                request.append(ENTTEC_PRO_END_OF_MSG); // Stop byte

                if (iface()->write(request) == false)
                {
                    qWarning() << Q_FUNC_INFO << name() << "will not accept MIDI data";
                    continue;
                }
            }
        }
    }
    else
    {
        QByteArray request;
        request.append(ENTTEC_PRO_START_OF_MSG); // Start byte

        // Command - port selection
        if (m_dmxKingMode)
            request.append(DMXKING_SEND_DMX_PORT1 + i);
        else
            request.append(i == 0 ? ENTTEC_PRO_SEND_DMX_RQ : ENTTEC_PRO_SEND_DMX_RQ2);

        request.append((dataLen + 1) & 0xff); // Data length LSB
        request.append(((dataLen + 1) >> 8) & 0xff); // Data length MSB
        request.append(char(ENTTEC_PRO_DMX_ZERO)); // DMX start code (Which constitutes the + 1 below)
        request.append(m_portsInfo[i].m_universeData);
        request.append(ENTTEC_PRO_END_OF_MSG); // Stop byte

        //qDebug() << "OUTPUT" << request.length() << "bytes on line" << i;
        //qDebug() << "DATA" << QString::number(request.at(5)) << QString::number(request.at(6)) << QString::number(request.at(7));

        /* Write "Output Only Send DMX Packet Request" message */
        const bool sent = iface()->write(request);
        recordWrite(sent);
        if (sent == false)
            qWarning() << Q_FUNC_INFO << name() << "will not accept DMX data";
    }
}

void EnttecDMXUSBPro::flush(quint32 line)
{
    // The last open port: close() stops the thread and sends it, no wait.
    if (openPortsCount() <= 1)
        return;
    const quint32 portIndex = lineToPortIndex(line, DMXUSBWidget::Output);
    if (portIndex < quint32(m_portsInfo.count())
        && m_portsInfo.at(int(portIndex)).m_openDirection == DMXUSBWidget::Output)
        flushPort(int(portIndex));
}

void EnttecDMXUSBPro::flushPort(int i)
{
    if (i < 0 || i >= m_portsInfo.count() || QThread::currentThread() == this)
        return;
    if (m_isThreadRunning && isRunning())
    {
        const quint32 from = m_outputPasses.load(std::memory_order_acquire);
        QElapsedTimer waited;
        waited.start();
        while (m_isThreadRunning && quint32(m_outputPasses.load(std::memory_order_acquire) - from) < 2
               && waited.elapsed() < 250)
            QThread::usleep(500);
        return;
    }
    if (isOpen())
        sendPort(i);
}

void EnttecDMXUSBPro::stopThread()
{
    qDebug() << Q_FUNC_INFO;

    if (m_isThreadRunning == true)
    {
        m_isThreadRunning = false;
        if (QThread::currentThread() == this)
            return;     // a failed open closes from inside run()
    }
    if (QThread::currentThread() != this)
        wait();

    // Nothing left over for the next open() to act on
    QMutexLocker locker(&m_actionsMutex);
    m_actionsQueue.clear();
}

/********************************************************************
 * RDM
 ********************************************************************/

bool EnttecDMXUSBPro::supportRDM()
{
    return true;
}

bool EnttecDMXUSBPro::sendRDMCommand(quint32 universe, quint32 line, uchar command, QVariantList params)
{
    m_universe = universe;

    InterfaceAction cmd;
    cmd.action = RDMCommand;
    cmd.param1 = line;
    cmd.param2 = command;
    cmd.param3 = params;
    queueAction(cmd);

    return true;
}
