/*
  Q Light Controller Plus - Test Unit
  rdmsession_test.cpp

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

#include <QtTest>
#include <QPointer>

#include <QTreeWidget>
#include <QPushButton>

#include <QLabel>

#include "rdmsession_test.h"
#include "qlcioplugin.h"
#include "rdmdevicesdialog.h"
#include "rdmsession.h"
#include "rdmprotocol.h"
#include "fixture.h"
#include "doc.h"

namespace
{

struct SimDevice
{
    QString uid;
    QString manufacturer = "Sim";
    QString model = "Spot";
    QString label;
    QString firmware = "1.0";
    int address = 1;
    int personality = 1;
    QList<QPair<int, QString> > personalities { { 8, "Basic" }, { 16, "Extended" } };
    bool silent = false;        //!< in the table, never answers a GET
    int ackTimers = 0;          //!< answer DEVICE_INFO with ACK_TIMER this many times
    bool identify = false;
    bool muted = false;

    int footprint() const { return personalities.value(personality - 1).first; }
};

/* A line with devices on it. Answers as the plugins do: Art-Net's node
   with its table (and NODE_IP / PORT_ADDRESS), the USB Pro with branch
   answers, both with parsePacket()'s keys. Answers arrive on the next
   turn of the event loop, as a plugin's queued signal would. */
class SimLine
{
public:
    SimLine(bool wired) : wired(wired) {}

    bool wired;
    QString nodeIp = "10.0.0.5";
    quint32 portAddress = 1;
    QList<SimDevice> devices;
    QPointer<RdmSession> session;
    QList<QVariantList> sent;
    QList<bool> flushes;
    int branches = 0;
    bool answersTables = true;

    RdmSession::Sender sender()
    {
        return [this](uchar command, const QVariantList &params, bool flush) -> bool
        {
            sent << (QVariantList() << command << params);
            flushes << flush;
            QVariantMap reply;
            if (answer(command, params, reply) && reply.isEmpty() == false)
            {
                QPointer<RdmSession> s = session;
                const quint32 line = 0, universe = wired ? 3 : portAddress;
                QTimer::singleShot(0, [s, universe, line, reply]() {
                    if (s)
                        s->slotReply(universe, line, reply);
                });
            }
            return true;
        };
    }

    SimDevice *find(const QString &uid)
    {
        for (SimDevice &d : devices)
            if (d.uid.compare(uid, Qt::CaseInsensitive) == 0)
                return &d;
        return nullptr;
    }

    bool answer(uchar command, const QVariantList &params, QVariantMap &reply)
    {
        if (wired == false)
        {
            reply.insert("NODE_IP", nodeIp);
            reply.insert("PORT_ADDRESS", portAddress);
        }

        if (command == DISCOVERY_COMMAND && wired == false)
        {
            if (answersTables == false)
            {
                reply.clear();
                return true;
            }
            int i = 0;
            for (const SimDevice &d : devices)
                reply.insert(QString("UID-%1").arg(i++), d.uid);
            reply.insert("DISCOVERY_COUNT", i);
            return true;
        }

        const QString uid = params.value(0).toString();
        const quint16 pid = quint16(params.value(1).toUInt());

        if (command == DISCOVERY_COMMAND)
        {
            if (pid == PID_DISC_UN_MUTE)
            {
                for (SimDevice &d : devices)
                    d.muted = false;
                reply.clear();      // broadcast: nobody answers
                return true;
            }
            if (pid == PID_DISC_MUTE)
            {
                SimDevice *d = find(uid);
                if (d == nullptr)
                {
                    reply.clear();
                    return true;
                }
                d->muted = true;
                reply.insert("UID_INFO", d->uid);
                reply.insert("PID", PID_DISC_MUTE);
                reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK);
                reply.insert("COMMAND_CLASS", DISCOVERY_COMMAND_RESPONSE);
                return true;
            }
            /* DISC_UNIQUE_BRANCH */
            branches++;
            const quint64 lower = params.value(2).toULongLong();
            const quint64 upper = params.value(3).toULongLong();
            QStringList in;
            for (const SimDevice &d : devices)
            {
                const quint64 u = d.uid.toULongLong(nullptr, 16);
                if (d.muted == false && u >= lower && u <= upper)
                    in << d.uid;
            }
            if (in.isEmpty())
                reply.insert("DISCOVERY_NO_REPLY", 1);
            else if (in.count() > 1)
                reply.insert("DISCOVERY_ERRORS", 1);
            else
            {
                reply.insert("DISCOVERY_COUNT", 1);
                reply.insert("UID-0", in.first());
            }
            return true;
        }

        SimDevice *d = find(uid);
        if (d == nullptr || d->silent)
        {
            reply.clear();
            return true;
        }

        reply.insert("UID_INFO", d->uid);
        reply.insert("PID", pid);
        reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK);

        if (command == SET_COMMAND)
        {
            reply.insert("COMMAND_CLASS", SET_COMMAND_RESPONSE);
            const QVariant value = params.value(3);
            switch (pid)
            {
                case PID_DMX_START_ADDRESS:
                {
                    const int a = value.toInt();
                    if (a < 1 || a + d->footprint() - 1 > 512)
                    {
                        reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                        reply.insert("NACK_REASON", NR_DATA_OUT_OF_RANGE);
                    }
                    else
                        d->address = a;
                }
                break;
                case PID_DMX_PERSONALITY:
                    d->personality = value.toInt();
                break;
                case PID_DEVICE_LABEL:
                    d->label = QString::fromLatin1(value.toByteArray());
                break;
                case PID_IDENTIFY_DEVICE:
                    d->identify = value.toInt() != 0;
                break;
                default:
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                    reply.insert("NACK_REASON", NR_UNKNOWN_PID);
                break;
            }
            return true;
        }

        reply.insert("COMMAND_CLASS", GET_COMMAND_RESPONSE);
        switch (pid)
        {
            case PID_DEVICE_INFO:
                if (d->ackTimers > 0)
                {
                    d->ackTimers--;
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK_TIMER);
                    reply.insert("ACK_TIMER_MS", 100);
                    break;
                }
                reply.insert("Device model ID", 0x0102);
                reply.insert("TYPE", "Moving head");
                reply.insert("DMX_CHANNELS", d->footprint());
                reply.insert("PERSONALITY_INDEX", d->personality);
                reply.insert("PERSONALITY_COUNT", int(d->personalities.count()));
                reply.insert("DMX_START_ADDRESS", d->address);
            break;
            case PID_MANUFACTURER_LABEL: reply.insert("MANUFACTURER", d->manufacturer); break;
            case PID_DEVICE_MODEL_DESCRIPTION: reply.insert("MODEL_NAME", d->model); break;
            case PID_DEVICE_LABEL: reply.insert("DEVICE_LABEL", d->label); break;
            case PID_SOFTWARE_VERSION_LABEL: reply.insert("SOFTWARE_VERSION_LABEL", d->firmware); break;
            case PID_DMX_START_ADDRESS: reply.insert("DMX_START_ADDRESS", d->address); break;
            case PID_DMX_PERSONALITY_DESCRIPTION:
            {
                const int idx = params.value(3).toInt();
                if (idx < 1 || idx > d->personalities.count())
                {
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                    reply.insert("NACK_REASON", NR_DATA_OUT_OF_RANGE);
                    break;
                }
                reply.insert("PERS_INDEX", idx);
                reply.insert("PERS_CHANNELS", d->personalities.at(idx - 1).first);
                reply.insert("PERS_DESC", d->personalities.at(idx - 1).second);
            }
            break;
            case PID_IDENTIFY_DEVICE: reply.insert("IDENTIFY", d->identify); break;
            default:
                reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                reply.insert("NACK_REASON", NR_UNKNOWN_PID);
            break;
        }
        return true;
    }

    int countSent(uchar command, quint16 pid) const
    {
        int n = 0;
        for (const QVariantList &s : sent)
            if (s.value(0).toUInt() == command && s.value(2).toUInt() == pid)
                n++;
        return n;
    }
};

/* A wired interface that knows, before sending anything, whether RDM can
   work on it (QLCIOPlugin::rdmProblem(): e.g. an Enttec USB Pro with the
   DMX-only firmware). Counts what would have gone out. */
class KnownPlugin final : public QLCIOPlugin
{
public:
    QString m_problem;
    int m_sent = 0;
    void init() override {}
    QString name() const override { return QStringLiteral("Known RDM"); }
    int capabilities() const override { return QLCIOPlugin::Output | QLCIOPlugin::RDM; }
    QString pluginInfo() const override { return QString(); }
    QStringList outputs() override { return { QStringLiteral("USB Pro") }; }
    QString rdmProblem(quint32, quint32) const override { return m_problem; }
    bool sendRDMCommand(quint32, quint32, uchar, QVariantList) override { m_sent++; return true; }
};

const char *kDmxOnly = "This USB Pro has DMX-only firmware (1.44). RDM needs Enttec's DMX/RDM firmware: "
                       "install it with Enttec's EMU app.";

RdmPortRef nodePort()
{
    RdmPortRef p;
    p.line = 0;
    p.target = "10.0.0.5";
    p.port = 1;
    return p;
}

RdmPortRef wiredPort()
{
    RdmPortRef p;
    p.line = 0;
    p.byUniverse = true;
    p.universe = 3;
    return p;
}

SimDevice dev(const QString &uid, int address, const QString &label = QString())
{
    SimDevice d;
    d.uid = uid;
    d.address = address;
    d.label = label;
    return d;
}

void attach(RdmSession &s, SimLine &line)
{
    line.session = &s;
    s.setSender(line.sender());
    /* Long enough that a loaded gate host never retries an answer the
       simulated line has already queued (exact counts below) */
    s.setTimeoutMs(300);
    s.setSettleMs(30);
}

bool settle(RdmSession &s, int ms = 5000)
{
    QElapsedTimer t;
    t.start();
    /* busy() is false only once everything queued has answered */
    while (t.elapsed() < ms)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        if (s.busy() == false)
            return true;
        QTest::qWait(2);
    }
    return false;
}

} // namespace

void RdmSession_Test::artNetFindsAndReadsEveryDevice()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1, "SL 1") << dev("7A7000000002", 9, "SL 2")
                 << dev("4D4800000010", 101);
    line.devices[2].manufacturer = "Other";
    line.devices[2].model = "Wash";
    RdmSession s(nodePort());
    attach(s, line);
    QSignalSpy finished(&s, &RdmSession::discoveryFinished);

    s.discover();
    QVERIFY(s.busy());
    QVERIFY(settle(s));

    /* Flush first, then a second look after the node has searched */
    QVERIFY(line.flushes.first());
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(0).toInt(), 3);

    const QList<RdmDevice> found = s.devices();
    QCOMPARE(found.count(), 3);
    QCOMPARE(found.at(0).uid, QString("7A7000000001"));
    QCOMPARE(found.at(0).label, QString("SL 1"));
    QCOMPARE(found.at(0).manufacturer, QString("Sim"));
    QCOMPARE(found.at(0).model, QString("Spot"));
    QCOMPARE(found.at(0).firmware, QString("1.0"));
    QCOMPARE(found.at(0).address, 1);
    QCOMPARE(found.at(0).footprint, 8);
    QCOMPARE(found.at(0).personality, 1);
    QCOMPARE(found.at(0).personalityCount, 2);
    QCOMPARE(found.at(0).personalities.count(), 2);
    QCOMPARE(found.at(0).personalityName(2), QString("Extended"));
    QCOMPARE(found.at(0).personalities.at(1).footprint, 16);
    QCOMPARE(int(found.at(0).state), int(RdmDevice::Ready));
    QCOMPARE(found.at(2).model, QString("Wash"));
    QCOMPARE(found.at(2).lastSlot(), 108);

    /* Each device read once, not once per table */
    QCOMPARE(line.countSent(GET_COMMAND, PID_DEVICE_INFO), 3);
}

void RdmSession_Test::wiredBinarySearchFindsEveryDevice()
{
    SimLine line(true);
    /* Two that differ only in their last bit, and one at each end */
    line.devices << dev("7A7000000002", 1) << dev("7A7000000003", 9)
                 << dev("000000000001", 17) << dev("FFFFFFFFFFFD", 25)
                 << dev("4D4812345678", 33);
    RdmSession s(wiredPort());
    attach(s, line);
    QSignalSpy finished(&s, &RdmSession::discoveryFinished);

    s.discover();
    QVERIFY(settle(s, 20000));

    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(0).toInt(), 5);
    QCOMPARE(s.devices().count(), 5);
    for (const RdmDevice &d : s.devices())
        QCOMPARE(int(d.state), int(RdmDevice::Ready));

    /* Everyone un-muted first, by broadcast; each found one muted */
    QCOMPARE(line.sent.first().value(0).toUInt(), uint(DISCOVERY_COMMAND));
    QCOMPARE(line.sent.first().value(2).toUInt(), uint(PID_DISC_UN_MUTE));
    QCOMPARE(line.countSent(DISCOVERY_COMMAND, PID_DISC_MUTE), 5);
    /* A binary search, not a walk: a few hundred branches at most */
    QVERIFY2(line.branches < 600, qPrintable(QString::number(line.branches)));
}

void RdmSession_Test::silentDeviceReadsNoReplyAndTheRestCarryOn()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1);
    SimDevice quiet = dev("7A7000000002", 9);
    quiet.silent = true;
    line.devices << quiet;
    RdmSession s(nodePort());
    attach(s, line);

    s.discover();
    QVERIFY(settle(s));

    QCOMPARE(int(s.device("7A7000000001").state), int(RdmDevice::Ready));
    QCOMPARE(int(s.device("7A7000000002").state), int(RdmDevice::NoReply));
    /* Asked, then asked twice more, then left */
    QCOMPARE(line.countSent(GET_COMMAND, PID_DEVICE_INFO), 1 + 3);
}

void RdmSession_Test::setAddressReadsBackAndSaysWhyNot()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1);
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));

    s.setAddress("7A7000000001", 41);
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").address, 41);
    QVERIFY(s.device("7A7000000001").problem.isEmpty());
    /* The value shown is the one read back */
    QCOMPARE(line.sent.last().value(0).toUInt(), uint(GET_COMMAND));
    QCOMPARE(line.sent.last().value(2).toUInt(), uint(PID_DMX_START_ADDRESS));

    /* 510 + 8 slots passes 512: the device refuses, and says why */
    s.setAddress("7A7000000001", 510);
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").address, 41);
    QCOMPARE(s.device("7A7000000001").problem, RdmSession::nackReasonText(NR_DATA_OUT_OF_RANGE));

    /* Out of 1-512: never sent */
    const int before = line.sent.count();
    s.setAddress("7A7000000001", 0);
    s.setAddress("7A7000000001", 513);
    s.setAddress("NOTADEVICE00", 5);
    QCOMPARE(line.sent.count(), before);
}

void RdmSession_Test::personalityChangesTheFootprint()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1);
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").footprint, 8);

    s.setPersonality("7A7000000001", 2);
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").personality, 2);
    QCOMPARE(s.device("7A7000000001").footprint, 16);
    QCOMPARE(s.device("7A7000000001").lastSlot(), 16);
}

void RdmSession_Test::ackTimerAsksAgainLater()
{
    SimLine line(false);
    SimDevice busy = dev("7A7000000001", 5);
    busy.ackTimers = 2;
    line.devices << busy;
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));

    QCOMPARE(int(s.device("7A7000000001").state), int(RdmDevice::Ready));
    QCOMPARE(s.device("7A7000000001").address, 5);
    QCOMPARE(line.countSent(GET_COMMAND, PID_DEVICE_INFO), 3);
}

void RdmSession_Test::identifyOnAndAllOff()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1) << dev("7A7000000002", 9);
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));

    s.setIdentify("7A7000000001", true);
    s.setIdentify("7A7000000002", true);
    QVERIFY(settle(s));
    QVERIFY(line.devices.at(0).identify);
    QVERIFY(s.device("7A7000000001").identify);
    QCOMPARE(s.identifying(), QStringList({ "7A7000000001", "7A7000000002" }));

    s.identifyAllOff();
    QVERIFY(settle(s));
    QVERIFY(!line.devices.at(0).identify);
    QVERIFY(!line.devices.at(1).identify);
    QVERIFY(s.identifying().isEmpty());
}

void RdmSession_Test::labelIsSentAndCutTo32()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1, "old");
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));

    s.setLabel("7A7000000001", "SR Boom 2");
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").label, QString("SR Boom 2"));

    s.setLabel("7A7000000001", QString(40, QChar('x')));
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000001").label, QString(32, QChar('x')));
}

void RdmSession_Test::overlapsAndAddressPlan()
{
    RdmDevice a, b, c, none;
    a.uid = "A"; a.address = 1; a.footprint = 16;
    b.uid = "B"; b.address = 9; b.footprint = 8;      // inside A
    c.uid = "C"; c.address = 17; c.footprint = 8;     // just after A
    none.uid = "N"; none.address = 0xFFFF; none.footprint = 0;
    QHash<QString, QStringList> o = RdmSession::overlaps({ a, b, c, none });
    QCOMPARE(o.value("A"), QStringList({ "B" }));
    QCOMPARE(o.value("B"), QStringList({ "A" }));
    QVERIFY(!o.contains("C"));
    QVERIFY(!o.contains("N"));

    /* A device that left does not collide */
    b.state = RdmDevice::Gone;
    QVERIFY(RdmSession::overlaps({ a, b }).isEmpty());

    /* Lay three out from 101: 101, 109, 117; then apply */
    SimLine line(false);
    line.devices << dev("7A7000000001", 1) << dev("7A7000000002", 1) << dev("7A7000000003", 1);
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));
    QCOMPARE(RdmSession::overlaps(s.devices()).count(), 3);

    const QHash<QString, int> plan = s.planAddresses(
        { "7A7000000001", "7A7000000002", "7A7000000003" }, 101);
    QCOMPARE(plan.value("7A7000000001"), 101);
    QCOMPARE(plan.value("7A7000000002"), 109);
    QCOMPARE(plan.value("7A7000000003"), 117);
    s.applyAddresses(plan);
    QVERIFY(settle(s));
    QCOMPARE(s.device("7A7000000003").address, 117);
    QVERIFY(RdmSession::overlaps(s.devices()).isEmpty());

    /* Past 512: that one is left out of the plan */
    QVERIFY(!s.planAddresses({ "7A7000000001", "7A7000000002" }, 500).contains("7A7000000002"));
}

void RdmSession_Test::aDeviceThatLeftReadsGone()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1) << dev("7A7000000002", 9);
    RdmSession s(nodePort());
    attach(s, line);
    s.discover();
    QVERIFY(settle(s));

    line.devices.removeLast();
    s.discover();
    QVERIFY(settle(s));
    QCOMPARE(s.devices().count(), 2);
    QCOMPARE(int(s.device("7A7000000002").state), int(RdmDevice::Gone));
    QCOMPARE(int(s.device("7A7000000001").state), int(RdmDevice::Ready));

    /* And back */
    line.devices << dev("7A7000000002", 9);
    s.discover();
    QVERIFY(settle(s));
    QCOMPARE(int(s.device("7A7000000002").state), int(RdmDevice::Ready));
}

void RdmSession_Test::aPortThatWillNotSendSaysSo()
{
    RdmSession s(nodePort());
    s.setSender([](uchar, const QVariantList &, bool) { return false; });
    QSignalSpy problem(&s, &RdmSession::problem);
    QSignalSpy finished(&s, &RdmSession::discoveryFinished);
    s.discover();
    QCOMPARE(problem.count(), 1);
    QVERIFY(!s.busy());
    QCOMPARE(finished.count(), 1);
}

/* An Enttec USB Pro on its DMX-only firmware (1.44) never answers RDM: a
   search would pause the line's DMX and end in "No devices answered.". The
   session says why instead, and sends nothing. */
void RdmSession_Test::aLineThatCannotDoRdmSaysWhyAndSendsNothing()
{
    KnownPlugin plugin;
    plugin.m_problem = kDmxOnly;
    RdmPortRef port = wiredPort();
    port.plugin = &plugin;
    RdmSession s(port);
    s.setTimeoutMs(20);
    QSignalSpy problem(&s, &RdmSession::problem);
    s.discover();
    settle(s);
    QCOMPARE(plugin.m_sent, 0);
    QCOMPARE(problem.count(), 1);
    QCOMPARE(problem.at(0).at(0).toString(), QString(kDmxOnly));
    QVERIFY(!s.busy());
}

/* The same interface with nothing against it (the DMX/RDM firmware, 2.4):
   the search goes out as before. */
void RdmSession_Test::aLineWithNothingAgainstItSearches()
{
    KnownPlugin plugin;
    RdmPortRef port = wiredPort();
    port.plugin = &plugin;
    RdmSession s(port);
    s.setTimeoutMs(20);
    QSignalSpy problem(&s, &RdmSession::problem);
    s.discover();
    settle(s);
    QVERIFY2(plugin.m_sent >= 2, qPrintable(QString("sent %1").arg(plugin.m_sent)));   // un-mute, a branch
    QCOMPARE(problem.count(), 0);
}

void RdmSession_Test::otherPortsRepliesAreIgnored()
{
    RdmSession s(nodePort());
    s.setSender([](uchar, const QVariantList &, bool) { return true; });
    s.setTimeoutMs(10000);
    s.discover();

    QVariantMap table;
    table.insert("DISCOVERY_COUNT", 1);
    table.insert("UID-0", "7A7000000001");
    table.insert("PORT_ADDRESS", 1);

    /* Another node on the same Port-Address */
    table.insert("NODE_IP", "10.0.0.6");
    s.slotReply(1, 0, table);
    QVERIFY(s.devices().isEmpty());
    /* This node, another port */
    table.insert("NODE_IP", "10.0.0.5");
    table.insert("PORT_ADDRESS", 2);
    s.slotReply(2, 0, table);
    QVERIFY(s.devices().isEmpty());
    /* Another line */
    table.insert("PORT_ADDRESS", 1);
    s.slotReply(1, 1, table);
    QVERIFY(s.devices().isEmpty());
    /* Ours */
    s.slotReply(1, 0, table);
    QCOMPARE(s.devices().count(), 1);
    s.cancel();
}

void RdmSession_Test::aNodeThatNeverAnswersEndsTheSearch()
{
    SimLine line(false);
    line.answersTables = false;
    RdmSession s(nodePort());
    attach(s, line);
    QSignalSpy problem(&s, &RdmSession::problem);
    QSignalSpy finished(&s, &RdmSession::discoveryFinished);
    s.discover();
    QVERIFY(settle(s));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(0).toInt(), 0);
    QVERIFY(problem.count() >= 1);
}

/*********************************************************************
 * The window
 *********************************************************************/

namespace
{

Fixture *patchDimmer(Doc *doc, const QString &name, quint32 universe, quint32 address, int channels)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setUniverse(universe);
    f->setAddress(address);
    f->setChannels(channels);
    doc->addFixture(f);
    return f;
}

QTreeWidgetItem *row(QTreeWidget *t, const QString &uid)
{
    for (int i = 0; i < t->topLevelItemCount(); i++)
        if (t->topLevelItem(i)->data(0, Qt::UserRole + 1).toString() == uid)
            return t->topLevelItem(i);
    return nullptr;
}

/* The window on one simulated node port, the show's U1 patched there */
struct Window
{
    Doc doc { nullptr };
    SimLine line { false };
    RdmDevicesDialog dlg { &doc };
    RdmSession *s = nullptr;
    QTreeWidget *table = nullptr;

    Window()
    {
        dlg.addNodePort(nullptr, 0, "10.0.0.5", "OLA", 1, 1, 0);
        s = dlg.session(0);
        attach(*s, line);
        table = dlg.findChild<QTreeWidget *>("rdmTable");
    }

    bool find()
    {
        dlg.findDevices();
        if (settle(*s) == false)
            return false;
        QTest::qWait(20);       // the table follows on the next turn
        return true;
    }
};

const int kColShow = 8;
const int kColStatus = 9;

} // namespace

void RdmSession_Test::windowFillsTheTableAndSaysWhatIsInTheShow()
{
    Window w;
    patchDimmer(&w.doc, "SL Spot", 0, 0, 8);           // at 1
    w.line.devices << dev("7A7000000001", 1, "SL") << dev("7A7000000002", 5)
                   << dev("7A7000000003", 101);
    QVERIFY(w.find());

    QCOMPARE(w.table->topLevelItemCount(), 3);
    QTreeWidgetItem *a = row(w.table, "7A7000000001");
    QVERIFY(a != nullptr);
    QCOMPARE(a->text(3), QString("1-8"));
    QCOMPARE(a->text(kColShow), QString("SL Spot?"));
    /* 1-8 and 5-12 overlap; both say so */
    QVERIFY(a->text(kColStatus).contains("overlaps"));
    QVERIFY(row(w.table, "7A7000000002")->text(kColStatus).contains("overlaps"));
    QVERIFY(!row(w.table, "7A7000000003")->text(kColStatus).contains("overlaps"));
    QCOMPARE(row(w.table, "7A7000000003")->text(kColShow), QString("not patched"));
}

void RdmSession_Test::windowRemembersAUnitAndSendsTheShowsAddress()
{
    Window w;
    Fixture *f = patchDimmer(&w.doc, "SL Spot", 0, 0, 8);
    w.line.devices << dev("7A7000000001", 1);
    QVERIFY(w.find());

    row(w.table, "7A7000000001")->setSelected(true);
    QPushButton *remember = w.dlg.findChild<QPushButton *>("rdmRemember");
    QVERIFY(remember->isEnabled());
    remember->click();
    QCOMPARE(f->rdmUid(), QString("7A7000000001"));
    QVERIFY(w.doc.isModified());
    QTest::qWait(20);
    QCOMPARE(row(w.table, "7A7000000001")->text(kColShow), QString("SL Spot"));

    /* The unit was moved on the rig (its menu): the show still knows it,
       and sends it back to the show's address */
    w.line.devices[0].address = 41;
    QVERIFY(w.find());
    QVERIFY(row(w.table, "7A7000000001")->text(kColShow).startsWith("SL Spot, patched at U1 1"));
    row(w.table, "7A7000000001")->setSelected(true);
    QPushButton *toPatch = w.dlg.findChild<QPushButton *>("rdmToPatch");
    QVERIFY(toPatch->isEnabled());
    toPatch->click();
    QVERIFY(settle(*w.s));
    QCOMPARE(w.line.devices.at(0).address, 1);
    QCOMPARE(w.s->device("7A7000000001").address, 1);
}

void RdmSession_Test::windowIsReadOnlyInOperate()
{
    Window w;
    w.line.devices << dev("7A7000000001", 1);
    QVERIFY(w.find());

    w.doc.setMode(Doc::Operate);
    QTest::qWait(10);
    QVERIFY(!w.dlg.editable());
    QVERIFY(!w.dlg.findChild<QPushButton *>("rdmFind")->isEnabled());
    const int sent = w.line.sent.count();
    w.dlg.findDevices();
    row(w.table, "7A7000000001")->setSelected(true);
    QVERIFY(!w.dlg.findChild<QPushButton *>("rdmApply")->isEnabled());
    QVERIFY(!w.dlg.findChild<QPushButton *>("rdmIdentify")->isEnabled());
    QCOMPARE(w.line.sent.count(), sent);
    w.doc.setMode(Doc::Design);
}

void RdmSession_Test::closingTheWindowTurnsIdentifyOff()
{
    SimLine line(false);
    line.devices << dev("7A7000000001", 1) << dev("7A7000000002", 9);
    Doc doc { nullptr };
    QPointer<RdmSession> s;
    {
        RdmDevicesDialog dlg(&doc);
        dlg.addNodePort(nullptr, 0, "10.0.0.5", "OLA", 1, 1, 0);
        s = dlg.session(0);
        attach(*s, line);
        dlg.findDevices();
        QVERIFY(settle(*s));
        s->setIdentify("7A7000000001", true);
        s->setIdentify("7A7000000002", true);
        QVERIFY(settle(*s));
        QVERIFY(line.devices.at(0).identify && line.devices.at(1).identify);
        dlg.reject();
    }
    /* The session outlives the window until the offs have gone */
    QTRY_VERIFY(!line.devices.at(0).identify && !line.devices.at(1).identify);
    QTRY_VERIFY(s.isNull());
}

/* The window, on a Pro with the DMX-only firmware: Find Devices says so at
   once, the list stays empty, and nothing is sent. */
void RdmSession_Test::windowSaysTheProsFirmwareIsDmxOnly()
{
    Doc doc(nullptr);
    KnownPlugin plugin;
    plugin.m_problem = kDmxOnly;
    RdmDevicesDialog dlg(&doc);
    dlg.addUniversePort(&plugin, 0, 0, "USB Pro");
    dlg.selectPort(0);
    QTreeWidget *table = dlg.findChild<QTreeWidget *>("rdmTable");
    QLabel *status = dlg.findChild<QLabel *>("rdmStatus");
    QVERIFY(table && status);
    dlg.findDevices();
    settle(*dlg.session(0));
    QTest::qWait(20);
    QCOMPARE(plugin.m_sent, 0);
    QCOMPARE(table->topLevelItemCount(), 0);
    QCOMPARE(status->text(), QString(kDmxOnly));
}

QTEST_MAIN(RdmSession_Test)
