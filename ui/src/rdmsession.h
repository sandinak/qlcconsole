/*
  Q Light Controller Plus
  rdmsession.h

  Licensed under the Apache License Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing software
  distributed under the License is distributed on an "AS IS" BASIS
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef RDMSESSION_H
#define RDMSESSION_H

#include <QObject>
#include <QPointer>
#include <QVariant>
#include <QTimer>
#include <QHash>
#include <QList>
#include <QSet>
#include <functional>

#include "qlcui_export.h"

class QLCIOPlugin;

/**
 * Where RDM goes: one port of one Art-Net node (patched or not), or a
 * wired interface through the QLC+ universe patched to it (a USB Pro line
 * is one universe). docs/design/RDM_DISCOVERY.md §4.
 */
struct QLC_UI_EXPORT RdmPortRef
{
    QPointer<QLCIOPlugin> plugin;
    quint32 line = 0;
    /** Art-Net: the node's address and its port's Port-Address */
    QString target;
    quint32 port = 0;
    /** Wired: through the patched universe (sendRDMCommand) */
    bool byUniverse = false;
    quint32 universe = 0;

    /** Wired discovery is a binary search on the line itself, which
     *  pauses its DMX; a node searches its own line when asked. */
    bool wired() const { return byUniverse; }
};

/** One personality (mode) as the device describes it */
struct QLC_UI_EXPORT RdmPersonality
{
    int index = 0;          //!< 1-based, as RDM numbers them
    int footprint = 0;
    QString name;
};

/** One discovered device: what has been read from it so far */
struct QLC_UI_EXPORT RdmDevice
{
    enum State { Waiting, Reading, Ready, NoReply, Gone };

    QString uid;            //!< 12 hex digits, ESTA id first
    QString manufacturer;
    QString model;
    QString label;
    QString firmware;
    QString category;
    quint16 modelId = 0;
    int address = 0;        //!< 1-512, 0 = unknown, 0xFFFF = uses no slots
    int footprint = 0;
    int personality = 0;    //!< 1-based, 0 = unknown
    int personalityCount = 0;
    QList<RdmPersonality> personalities;
    bool identify = false;
    State state = Waiting;
    /** The last thing the device refused, in words; empty when fine */
    QString problem;

    /** The modes' names, or the number when one has no description */
    QString personalityName(int index) const;
    /** The last slot used: address + footprint - 1, or 0 if unknown */
    int lastSlot() const;
};

class QLC_UI_EXPORT RdmSession final : public QObject
{
    Q_OBJECT

public:
    explicit RdmSession(const RdmPortRef &port, QObject *parent = nullptr);
    ~RdmSession();

    const RdmPortRef &port() const { return m_port; }

    /** How a request leaves: by default through the port's plugin. Tests
     *  give their own (a simulated line). Returns false when not sent. */
    typedef std::function<bool(uchar command, const QVariantList &params, bool flush)> Sender;
    void setSender(const Sender &sender);

    /** How long to wait for an answer before asking again (twice), in ms */
    void setTimeoutMs(int ms);
    int timeoutMs() const { return m_timeoutMs; }

    /** How long a node gets to finish searching its line after a flush,
     *  before its table is asked for again */
    void setSettleMs(int ms) { m_settleMs = ms; }

    /*********************************************************************
     * Finding and reading
     *********************************************************************/
public:
    /** Find the devices on the port, then read each one. A device found
     *  before and not this time reads Gone. */
    void discover();

    /** Read every value of @a uid again */
    void refresh(const QString &uid);

    /** Stop: everything queued is dropped (an identify we turned on is
     *  still turned off, see identifyAllOff()) */
    void cancel();

    bool busy() const;
    bool discovering() const { return m_discovering; }

    QList<RdmDevice> devices() const;
    RdmDevice device(const QString &uid) const { return m_devices.value(uid); }
    bool hasDevice(const QString &uid) const { return m_devices.contains(uid); }

    /*********************************************************************
     * Setting
     *********************************************************************/
public:
    /** Each sends a SET and reads the value back: the cell shows what the
     *  device now says, not what was asked (devices clamp and refuse). */
    void setAddress(const QString &uid, int address);
    void setPersonality(const QString &uid, int index);
    void setLabel(const QString &uid, const QString &label);
    void setIdentify(const QString &uid, bool on);

    /** Turn off every identify this session turned on */
    void identifyAllOff();
    QStringList identifying() const;

    /** Lay @a uids out one after another from @a start, in that order,
     *  each at the previous one's address + footprint. Returns the
     *  addresses planned (uid -> address); nothing is sent for a device
     *  whose footprint is unknown or that would pass 512. */
    QHash<QString, int> planAddresses(const QStringList &uids, int start) const;
    void applyAddresses(const QHash<QString, int> &plan);

    /*********************************************************************
     * Overlaps
     *********************************************************************/
public:
    /** Devices whose slots collide: uid -> the uids it overlaps. A device
     *  with no address or footprint (or 0xFFFF, uses no slots) overlaps
     *  nothing. */
    static QHash<QString, QStringList> overlaps(const QList<RdmDevice> &devices);

    /** A NACK reason (E1.20 table A-17) in words */
    static QString nackReasonText(quint16 reason);

signals:
    void deviceAdded(const QString &uid);
    void deviceChanged(const QString &uid);
    void discoveryFinished(int count);
    void busyChanged(bool busy);
    /** Something went wrong with the port itself (not one device) */
    void problem(const QString &message);

public slots:
    /** A plugin's rdmValueChanged(): taken when it is this port's */
    void slotReply(quint32 universe, quint32 line, QVariantMap data);

private slots:
    void slotTimer();
    void slotSecondLook();

private:
    struct Request
    {
        uchar command = 0;
        QString uid;            //!< empty for a table request / broadcast
        quint16 pid = 0;
        QVariantList params;
        bool flush = false;
        bool expectReply = true;
        int delayMs = 0;        //!< wait this long before sending
        int tries = 0;
        /* Wired discovery: the branch searched */
        quint64 lower = 0;
        quint64 upper = 0;
    };

    bool ours(quint32 universe, quint32 line, const QVariantMap &data) const;
    void enqueue(const Request &r, bool front = false);
    void pump();
    void finishInFlight();
    void sendNow();
    void setBusy();

    Request get(const QString &uid, quint16 pid) const;
    Request getIndexed(const QString &uid, quint16 pid, quint8 index) const;
    void readAll(const QString &uid);

    void handleTable(const QVariantMap &data);
    void handleBranch(const QVariantMap &data);
    void handleResponse(const QVariantMap &data);
    void applyValues(RdmDevice &dev, quint16 pid, const QVariantMap &data);
    void searchBranch(quint64 lower, quint64 upper, bool front);
    void endDiscovery();

private:
    RdmPortRef m_port;
    Sender m_sender;
    int m_timeoutMs;
    int m_settleMs;

    QList<Request> m_queue;
    bool m_hasInFlight = false;
    Request m_inFlight;
    QTimer m_timer;
    QTimer m_settleTimer;
    bool m_busy = false;
    bool m_holdPump = false;

    bool m_discovering = false;
    QSet<QString> m_seenThisSearch;
    int m_branchesLeft = 0;
    QHash<QString, int> m_foundCount;

    QHash<QString, RdmDevice> m_devices;
    QList<QString> m_order;
    QSet<QString> m_identifying;
};

#endif
