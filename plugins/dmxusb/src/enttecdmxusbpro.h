/*
  Q Light Controller
  enttecdmxusbpro.h

  Copyright (C) Heikki Junnila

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

#ifndef ENTTECDMXUSBPRO_H
#define ENTTECDMXUSBPRO_H

#include <QByteArray>
#include <QVariant>
#include <QMutex>
#include <QThread>
#include <atomic>

#include "dmxusbwidget.h"

#define ULTRADMX_PRO_DEV_ID      0x02

class RDMProtocol;

/**
 * This is the base interface class for ENTTEC USB DMX Pro widgets.
 */
class EnttecDMXUSBPro final : public QThread, public DMXUSBWidget
{
    Q_OBJECT

    /************************************************************************
     * Initialization
     ************************************************************************/
public:
    EnttecDMXUSBPro(DMXInterface *iface,
                    quint32 outputLine, quint32 inputLine = 0);

    virtual ~EnttecDMXUSBPro();

    /** @reimp */
    DMXUSBWidget::Type type() const override;

    // DMXking port flags
    enum PortType
    {
        Output              = 1 << 0,
        Input               = 1 << 1,
        USB_DMX_Forward     = 1 << 2,
        ArtNet_sACN_Forward = 1 << 3,
        ArtNet_sACN_Select  = 1 << 4
    };

    enum ActionType
    {
        OpenLine,
        CloseLine,
        RDMCommand
    };

    enum RDMOperation
    {
        None = 0,
        Discovery,
        GetSetCommand
    };

    typedef struct
    {
        ActionType action;
        QVariant param1;
        QVariant param2;
        QVariantList param3;
    } InterfaceAction;

    static bool writeLabelRequest(DMXInterface *iface, int label);

    static bool readResponse(DMXInterface *iface, char label, QByteArray &payload);

    static void parsePortFlags(const QByteArray &inArray, QByteArray &outArray);

    static bool detectDMXKingDevice(DMXInterface *iface,
                                    QString &manufName, QString &deviceName,
                                    int &ESTA_ID, int &DEV_ID,
                                    QByteArray &portDirection);

    /** Set a special flag to use DMXKing specific commands */
    void setDMXKingMode();

    /** @reimp */
    QString additionalInfo() const override;

private:
    bool m_dmxKingMode;

    /****************************************************************************
     * Open & Close
     ****************************************************************************/
private:
     bool configureLine(ushort dmxLine, bool isMidi);

public:
    /** @reimp */
    virtual bool open(quint32 line, bool input = false) override;

    /** @reimp */
    virtual bool close(quint32 line = 0, bool input = false) override;

    /************************************************************************
     * Name & Serial
     ************************************************************************/
public:
    /** @reimp */
    QString uniqueName(ushort line = 0, bool input = false) const override;

private:
    /** Extract the widget's unique serial number (printed on the bottom) */
    bool extractSerial();

    /** Read the firmware version (Get Widget Parameters, label 3) */
    bool extractFirmware();

public:
    /** The firmware version as the widget gave it (MSB.LSB, e.g. 0x012C
     *  for 1.44); 0 when it didn't say */
    quint16 firmwareVersion() const { return m_firmware; }

    /** "1.44" for 0x012C */
    static QString firmwareText(quint16 version);

    /** An Enttec USB Pro (not a Mk2, not a DMXKing) with Enttec's DMX-only
     *  firmware: 1.x. Enttec's API: the DMX-only firmware takes every
     *  message but Send RDM (label 7), Send RDM Discovery Request (label
     *  11) and receive RDM; the DMX/RDM firmware is 2.x (2.4). */
    bool dmxOnlyFirmware() const;

private:
    QString m_proSerial;
    quint16 m_firmware = 0;

    /************************************************************************
     * Input
     ************************************************************************/
signals:
    /** Tells that the value of a received DMX channel has changed */
    void valueChanged(quint32 universe, quint32 input, quint32 channel, uchar value);

    /************************************************************************
     * Output
     ************************************************************************/
public:
    /** @reimp */
    bool writeUniverse(quint32 universe, quint32 output, const QByteArray& data, bool dataChanged) override;

    /** @reimp waits for the thread to have sent @p line's last frame
     *  (flushPort()) -- only ever asked after a closing frame */
    void flush(quint32 line) override;

    /************************************************************************
     * Input/Output Thread
     ************************************************************************/
private:
    /** @reimp - Input/Output thread worker method */
    void run() override;

    /** Stop input/output thread */
    void stopThread();

    /** Port @p i's DMX (or MIDI) from its latest buffer: the thread's
     *  output pass for one port */
    void sendPort(int i);
    /** The frame of every port open for output (what changed of it) */
    void sendOpenPorts();

    /** Review 10 H1: what an output port was given last is on the wire.
     *  Thread running: two of its output passes after now (one in flight
     *  may have read the buffer before); stopped: sent here. */
    void flushPort(int i);

    /** Output passes the thread has made (flushPort()) */
    std::atomic<quint32> m_outputPasses { 0 };
    /** Output ports closed while another stays open, still to be sent once
     *  more (bit per port; review 12 F2) */
    std::atomic<quint32> m_drainPorts { 0 };

    int readData(QByteArray &payload, bool &isMIDI, int RDM = None);

    friend class DMXUSB_Test;
    /** Bytes received and not yet handed out: this widget's only (an
     *  incomplete packet waits here for the rest) */
    QByteArray m_readBuffer;

    /** Levels received: valueChanged() for those that differ from the last */
    void receiveDmx(const QByteArray &levels);
    /** MIDI received, whole messages or not: valueChanged() for each */
    void receiveMidi(const QByteArray &bytes);
    /** The levels received last: never an output port's data */
    QByteArray m_receivedDmx;
    /** The MIDI message being received: its status (0: none), its first
     *  data byte (-1: not yet) */
    uchar m_midiStatus = 0;
    int m_midiData1 = -1;

private:
    /** Whether the input/output thread is to run: set by open(), not by the
     *  thread as it starts, so a stopThread() in between holds */
    std::atomic<bool> m_isThreadRunning;

    /** Exchange queue between the main thread and
     *  the input/output thread to perform synchronous
     *  operations and guarantee thread safety */
    QList<InterfaceAction> m_actionsQueue;

    /** The lines (and whether as input) opened and not closed since,
     *  whether or not the thread has got to opening them */
    QList<QPair<quint32, bool> > m_wantedLines;

    /** Guards m_actionsQueue and m_wantedLines. Never held while the device
     *  is used or the thread waited for. */
    mutable QMutex m_actionsMutex;

    void queueAction(const InterfaceAction &action);
    bool isWanted(quint32 line, bool input) const;

    /********************************************************************
     * RDM
     ********************************************************************/
public:
    /** @reimp */
    bool supportRDM() override;

    /** @reimp */
    bool sendRDMCommand(quint32 universe, quint32 line, uchar command, QVariantList params) override;

    /** @reimp */
    QString rdmProblem() const override;

signals:
    void rdmValueChanged(quint32 universe, quint32 line, QVariantMap data);

private:
    RDMProtocol *m_rdm;
    quint32 m_universe;
};

#endif
