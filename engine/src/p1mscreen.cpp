/*
  Q Light Controller Plus
  p1mscreen.cpp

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

#include <climits>

#include <QElapsedTimer>
#include <QRegularExpression>
#include <QTimer>

#include "p1mscreen.h"
#include "controlmap.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "outputrulekeeper.h"
#include "qlcioplugin.h"
#include "spotterstatus.h"
#include "surfaceboardlog.h"
#include "surfacesetup.h"

namespace
{
/* iMap 1.23 writing its factory Logic mode to the P1-M (captured
   2026-12-02 with MIDI Monitor's spy driver), one message a string: begin,
   9 assignment packets, 8 label packets, two pitch bends, end. From
   studiolive-midi-controller src/main/surfaces/icon-p1m-labels.ts
   (LOGIC_MODE_WRITE), byte for byte. */
const char *const kLogicModeWrite[] = {
    "f01d031007216c667e55293f0e4a22f7",
    "f01d0310072544011c290900287f000000290900297f0000002909002a7f0000002909002b7f0000002909002c7f00000029"
    "09002d7f000000290900347f000000290900357f000000290900577f000000290900587f000000290900597f000000290900"
    "5a7f000000290900507f000000290900517f000000290900547f000000290900557f0000002909003e7f0000002909003f7f"
    "000000290900407f000000290900417f000000290900427f000000290900437f000000290900447f000000290900457f0000"
    "00290900337f0000002909004f7f000000290900527f000000290900537f000000f7",
    "f01d0310072544021c290900467f000000290900477f000000290900487f000000290900497f000000290900367f00000029"
    "0900377f000000290900387f000000290900397f0000002909003a7f0000002909003b7f0000002909003c7f000000290900"
    "3d7f000000200000000000000020000000000000002000000000000000200000000000000020000000000000002000000000"
    "000000200000000000000020000000000000004a010140004000004801014000400000480102400040000048010a40004000"
    "0048010640004000004a0106400040000048010d40004000004a010d4000400000f7",
    "f01d0310072544031c48010b40004000004800064000400000480109400040000040040c4000400000480004400040000042"
    "0007400040000042020840004000004000044000400000480509400040000048050a400040000048050b400040000048050c"
    "400040000048050d400040000048050f40004000004806004000400000400008400040000040000740004000004c01034000"
    "4000004001024000400000400009400040000040010c400040000040000c400040000040010b400040000040000540004000"
    "00290900307f000000290900317f0000002909002e7f0000002909002f7f000000f7",
    "f01d0310072544041c290900327f000000200000000000000020000000000000002909004a7f0000002909004c7f00000029"
    "09004b7f0000002909004e7f0000002909004d7f0000002909005b7f0000042909005c7f000004290900567f000004290900"
    "5d7f0000042909005e7f0000042909005f7f000004290900007f000000290900017f000000290900027f000000290900037f"
    "000000290900047f000000290900057f000000290900067f000000290900077f000000290900207f000000290900217f0000"
    "00290900227f000000290900237f000000290900247f000000290900257f000000f7",
    "f01d0310072544051c290900267f000000290900277f000000290900657f0000002b0b0010400000002b0b0011400000002b"
    "0b0012400000002b0b0013400000002b0b0014400000002b0b0015400000002b0b0016400000002b0b0017400000002b0b00"
    "3c40000000290900667f000000290900677f000000290900687f000000290900697f0000002909006a7f0000002909006b7f"
    "0000002909006c7f0000002909006d7f0000002909006e7f0000002909006f7f000000290900707f0000002e0e00007f0000"
    "002e0e01007f0000002e0e02007f0000002e0e03007f0000002e0e04007f000000f7",
    "f01d0310072544061c2e0e05007f0000002e0e06007f0000002e0e07007f0000002e0e08007f000000290900607f00000029"
    "0900617f000000290900627f000000290900637f000000400500000000000040040f00000000005000000002000000500000"
    "0001000000290900627f000000290900637f000000290900607f000000290900617f00000020000000000000002000000000"
    "0000002000000000000000200000000000000020000000000000002000000000000000290900647f000000290900647f0000"
    "00290900087f000000290900097f0000002909000a7f0000002909000b7f000000f7",
    "f01d0310072544071c2909000c7f0000002909000d7f0000002909000e7f0000002909000f7f000000290900107f00000029"
    "0900117f000000290900127f000000290900137f000000290900147f000000290900157f000000290900167f000000290900"
    "177f000000290900187f000000290900197f0000002909001a7f0000002909001b7f0000002909001c7f0000002909001d7f"
    "0000002909001e7f0000002909001f7f000000290900207f000000290900217f000000290900227f000000290900237f0000"
    "00290900247f000000290900257f000000290900267f000000290900277f000000f7",
    "f01d0310072544081c2b0b0010400000002b0b0011400000002b0b0012400000002b0b0013400000002b0b0014400000002b"
    "0b0015400000002b0b0016400000002b0b001740000000290900207f000000290900217f000000290900227f000000290900"
    "237f000000290900247f000000290900257f000000290900267f000000290900277f0000002b0b0010400000002b0b001140"
    "0000002b0b0012400000002b0b0013400000002b0b0014400000002b0b0015400000002b0b0016400000002b0b0017400000"
    "00290900207f000000290900217f000000290900227f000000290900237f000000f7",
    "f01d0310072544091c290900247f000000290900257f000000290900267f000000290900277f0000002b0b0010400000002b"
    "0b0011400000002b0b0012400000002b0b0013400000002b0b0014400000002b0b0015400000002b0b0016400000002b0b00"
    "1740000000290900207f000000290900217f000000290900227f000000290900237f000000290900247f000000290900257f"
    "000000290900267f000000290900277f0000002b0b0010400000002b0b0011400000002b0b0012400000002b0b0013400000"
    "002b0b0014400000002b0b0015400000002b0b0016400000002b0b001740000000f7",
    "f01d0310072644010a0120547261636b2020202020202020202003202053656e642020202020202020202007202050616e2f"
    "2020537572726f756e6401506c75672d696e20202020202020202003202020455120202020202020202020200120496e7374"
    "2e2020202020202020202004204e616d652f20202056616c756520200620534d5054452f2020426561747320200320204472"
    "6f7020202020202020202020015265706c616365202020202020202020f7",
    "f01d0310072644020a0120436c69636b202020202020202020200120536f6c6f732020202020202020202003202053617665"
    "20202020202020202020032020556e646f2020202020202020202003204d61726b657220202020202020202001204e756467"
    "65202020202020202020200720204d494449202020547261636b73200320496e707574732020202020202020200520417564"
    "696f202020547261636b73200420417564696f202020496e73742e2020f7",
    "f01d0310072644030a01202041757820202020202020202020200320427573736573202020202020202020014f7574707574"
    "7320202020202020202003202055736572202020202020202020200720476c6f62616c202020566965772020012047726f75"
    "7020202020202020202020032043616e63656c2020202020202020200120456e746572202020202020202020200120536869"
    "66742020202020202020202003204f7074696f6e202020202020202020f7",
    "f01d0310072644040a0320204374726c2020202020202020202001434d442f416c7420202020202020202003202020463120"
    "2020202020202020202003202020463220202020202020202020200320202046332020202020202020202020032020204634"
    "2020202020202020202020032020204635202020202020202020202003202020463620202020202020202020200320202046"
    "3720202020202020202020200320202046382020202020202020202020f7",
    "f01d0310072644050a0720202020202020202020202020202020072020202020202020202020202020202007202020202020"
    "2020202020202020202007202020202020202020202020202020200720202020202020202020202020202020072020202020"
    "2020202020202020202020072020202020202020202020202020202007202020202020202020202020202020200120204e65"
    "772020202020202020202020074e65772046726f6d54656d706c617465f7",
    "f01d0310072644060a0320204f70656e202020202020202020200120436c6f73652020202020202020202003202053617665"
    "202020202020202020200153617665204173202020202020202020032020556e646f20202020202020202020032020526564"
    "6f202020202020202020200120204375742020202020202020202020032020436f7079202020202020202020200120506173"
    "746520202020202020202020032044656c657465202020202020202020f7",
    "f01d0310072644070a062053656c656374202020416c6c20202006446573656c6563742020416c6c202020062052656e616d"
    "652020547261636b202005204175746f2d2020206d6174696f6e200720204d61696e20202057696e646f77200620204f7065"
    "6e2020204d6978657220200420536d6172742020436f6e74726f6c2005205069616e6f20202020526f6c6c2020052053636f"
    "7265202020456469746f722005204576656e74202020204c6973742020f7",
    "f01d0310072644080a0450726f6a6563742020417564696f20200320456469746f722020202020202020200720204c697374"
    "202020456469746f72200720204e6f7465202020205061647320200620204c6f6f70202042726f77736572200242726f7773"
    "6572732020202020202020014c69627261727920202020202020202004496e737065632d202020746f722020200620204869"
    "64652020204d6978657220200420536d6172742020436f6e74726f6c20f7",
    "ef7f7f",
    "ec2244",
    "f01d031007246c667e55293f0e4a22f7",
};

const int kLabelsPerPacket = 10;
const int kLabelBytes = 17;         // a style byte + 2 x 8 characters
const int kLabelStart = 9;          // F0 1D 03 10 07 26 44 <seq> 0A
const int kAssignsPerPacket = 28;
const int kAssignBytes = 8;
const int kAssignStart = 9;         // F0 1D 03 10 07 25 44 <seq> 1C
const uchar kCmdAssign = 0x25, kCmdLabels = 0x26;

const QList<QByteArray> &factory()
{
    static const QList<QByteArray> write = []() {
        QList<QByteArray> out;
        for (const char *hex : kLogicModeWrite)
            out << QByteArray::fromHex(QByteArray(hex));
        return out;
    }();
    return write;
}

bool isPacket(const QByteArray &m, uchar cmd, int seq)
{
    return m.size() > kLabelStart && uchar(m.at(0)) == 0xF0 && uchar(m.at(5)) == cmd && int(uchar(m.at(7))) == seq;
}

/* Keep iMap's style where it already shows the right number of lines. */
uchar styleFor(uchar current, bool twoLines)
{
    const bool showsTwo = current >= 4;
    if (showsTwo == twoLines)
        return current;
    return twoLines ? 7 : 3;
}

const QByteArray *packetFor(const QList<QByteArray> &write, uchar cmd, int seq)
{
    for (const QByteArray &m : write)
        if (isPacket(m, cmd, seq))
            return &m;
    return nullptr;
}

qint64 now()
{
    static QElapsedTimer clock;
    if (!clock.isValid())
        clock.start();
    return clock.elapsed();
}
}

/*****************************************************************************
 * The protocol
 *****************************************************************************/

bool P1mScreen::isP1m(const QString &profileName)
{
    return profileName == QLatin1String("iCON P1-M");
}

QString P1mScreen::line(const QString &text)
{
    // Accents off ("José" -> "Jose"), then printable ASCII only: the screen has no more.
    const QString plain = text.normalized(QString::NormalizationForm_KD).simplified();
    QString t;
    for (const QChar c : plain)
        if (c >= QLatin1Char(' ') && c <= QLatin1Char('~'))
            t += c;
    t = t.left(8);
    return (QString((8 - t.size()) / 2, QLatin1Char(' ')) + t).leftJustified(8, QLatin1Char(' '));
}

QList<QByteArray> P1mScreen::layoutWrite(const QHash<int, Label> &labels)
{
    QList<QByteArray> out = factory();
    for (QByteArray &m : out)
    {
        if (m.size() <= kLabelStart || uchar(m.at(0)) != 0xF0 || uchar(m.at(5)) != kCmdLabels)
            continue;
        const int seq = uchar(m.at(7));
        for (int i = 0; i < kLabelsPerPacket; ++i)
        {
            const int position = (seq - 1) * kLabelsPerPacket + i;
            if (!labels.contains(position))
                continue;
            const Label &l = labels.value(position);
            const int style = kLabelStart + i * kLabelBytes;
            if (style + kLabelBytes >= m.size())
                break;
            const QString one = line(l.first), two = line(l.second);
            m[style] = char(styleFor(uchar(m.at(style)), !two.trimmed().isEmpty()));
            const QByteArray text = (one + two).toLatin1();
            for (int k = 0; k < 16; ++k)
                m[style + 1 + k] = text.at(k);
        }
    }
    return out;
}

P1mScreen::Label P1mScreen::labelAt(const QList<QByteArray> &write, int position, bool *ok)
{
    if (ok != nullptr)
        *ok = false;
    if (position < 0 || position >= Positions)
        return Label();
    const QByteArray *p = packetFor(write, kCmdLabels, position / kLabelsPerPacket + 1);
    const int at = kLabelStart + (position % kLabelsPerPacket) * kLabelBytes + 1;
    if (p == nullptr || at + 16 >= p->size())
        return Label();
    if (ok != nullptr)
        *ok = true;
    const QString text = QString::fromLatin1(p->mid(at, 16));
    return Label(text.left(8), text.mid(8));
}

int P1mScreen::styleAt(const QList<QByteArray> &write, int position)
{
    if (position < 0 || position >= Positions)
        return -1;
    const QByteArray *p = packetFor(write, kCmdLabels, position / kLabelsPerPacket + 1);
    const int at = kLabelStart + (position % kLabelsPerPacket) * kLabelBytes;
    return p == nullptr || at >= p->size() ? -1 : int(uchar(p->at(at)));
}

int P1mScreen::noteAt(int position)
{
    if (position < 0 || position >= Positions)
        return -1;
    const QByteArray *p = packetFor(factory(), kCmdAssign, position / kAssignsPerPacket + 1);
    const int at = kAssignStart + (position % kAssignsPerPacket) * kAssignBytes;
    if (p == nullptr || at + kAssignBytes >= p->size())
        return -1;
    // 29 09 00 <note> 7F: a note on MIDI channel 1 (iMap's "Mackie button").
    if (uchar(p->at(at)) != 0x29 || uchar(p->at(at + 1)) != 0x09 || p->at(at + 2) != 0)
        return -1;
    return int(uchar(p->at(at + 3)));
}

QList<int> P1mScreen::spotterPositions()
{
    QList<int> out;
    for (int p = SpottersPage * PageSize; p < (SpottersPage + 1) * PageSize; ++p)
        if (p != SummaryPosition)
            out << p;
    return out;
}

QList<quint32> P1mScreen::spotterChannels()
{
    QList<quint32> out;
    for (int p : spotterPositions())
        out << quint32(128 + noteAt(p));
    return out;
}

int P1mScreen::spotterPosition(quint32 channel)
{
    const QList<quint32> chs = spotterChannels();
    const int i = int(chs.indexOf(channel));
    return i < 0 ? -1 : spotterPositions().at(i);
}

QString P1mScreen::panelName(int position)
{
    static const char *const kPages[] = { "Blue", "Green", "Orange", "U1", "U2" };
    if (position < 0 || position >= Positions)
        return QString();
    return QStringLiteral("%1 %2").arg(QString::fromLatin1(kPages[position / PageSize])).arg(position % PageSize + 1);
}

QString P1mScreen::portFour(const QString &firstPort, const QStringList &ports, int nth, int *index)
{
    if (index != nullptr)
        *index = -1;
    // The nth port of @p name in the list (the same device's, when two share names).
    auto nthOf = [&ports, nth, index](const QString &name) {
        int seen = 0;
        for (int i = 0; i < ports.size(); ++i)
            if (ports.at(i) == name && seen++ == nth)
            {
                if (index != nullptr)
                    *index = i;
                return true;
            }
        return false;
    };
    // "iCON P1-M Port 1" -> "iCON P1-M Port 4"
    static const QRegularExpression portOne(QStringLiteral("\\bPort\\s*1\\b"), QRegularExpression::CaseInsensitiveOption);
    QString byPort = firstPort;
    const QRegularExpressionMatch m = portOne.match(byPort);
    if (m.hasMatch())
    {
        byPort.replace(m.capturedStart(), m.capturedLength(), m.captured().replace(QLatin1Char('1'), QLatin1Char('4')));
        if (nthOf(byPort))
            return byPort;
        return QString();       // named by its port: its Port 4 is named the same way, or it has none
    }
    // Windows: "MIDIOUT4 (P1-M V1.02)" beside "P1-M V1.02" (or "MIDIIN... (...)").
    static const QRegularExpression wrapped(QStringLiteral("^MIDI(?:IN|OUT)\\d*\\s*\\((.*)\\)$"),
                                            QRegularExpression::CaseInsensitiveOption);
    QString device = firstPort;
    const QRegularExpressionMatch w = wrapped.match(device);
    if (w.hasMatch())
        device = w.captured(1);
    static const QRegularExpression portWord(QStringLiteral("\\bPort\\s*\\d+\\b"), QRegularExpression::CaseInsensitiveOption);
    device = device.remove(portWord).simplified();
    static const QRegularExpression outFour(QStringLiteral("^MIDIOUT4\\s*\\((.*)\\)$"), QRegularExpression::CaseInsensitiveOption);
    for (const QString &p : ports)
    {
        const QRegularExpressionMatch o = outFour.match(p);
        if (o.hasMatch() && o.captured(1).simplified().compare(device, Qt::CaseInsensitive) == 0)
            return nthOf(p) ? p : QString();
    }
    return QString();
}

/*****************************************************************************
 * The writer
 *****************************************************************************/

P1mScreen::P1mScreen(Doc *doc, ControlMap *map)
    : QObject(map)
    , m_doc(doc)
    , m_map(map)
{
    m_soon = new QTimer(this);
    m_soon->setSingleShot(true);
    m_soon->setInterval(0);
    connect(m_soon, &QTimer::timeout, this, &P1mScreen::refresh);

    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom != nullptr)
    {
        /* Patched, its profile set, found again after a replug: the P1-M
           remembers nothing it was written before it was powered off. */
        auto attach = [this](quint32 universe) {
            // Another device or profile mid-write: that write ends now, and a fresh one follows.
            if (isWriting(universe))
                abandon(universe, tr("Screen labels: the board's patch changed mid-write; written again"));
            m_boards[universe].force = true;
            refreshSoon();
        };
        connect(iom, &InputOutputMap::inputPatchChanged, this, attach);
        connect(iom, &InputOutputMap::profileChanged, this, [attach](quint32 universe, const QString &) { attach(universe); });
        connect(iom, &InputOutputMap::inputDeviceConnected, this,
                [attach](quint32 universe, const QString &, const QString &) { attach(universe); });
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 universe) {
            if (isWriting(universe))
                abandon(universe, tr("Screen labels stopped: the P1-M went away mid-write"));
            m_boards[universe].force = true;
            m_boards[universe].wrote = false;
        });
        connect(iom, &InputOutputMap::universeRemoved, this, [this](quint32 universe) {
            m_boards.remove(universe);
            delete m_timers.take(universe);
        });
    }
    // Every job change (a spotter put on or taken off the board) and a new show.
    connect(m_map, &ControlMap::bindingsChanged, this, &P1mScreen::refreshSoon);
    connect(m_doc, &Doc::loaded, this, [this]() {
        for (auto it = m_boards.begin(); it != m_boards.end(); ++it)
            it->force = true;
        refreshSoon();
    });
}

P1mScreen::~P1mScreen()
{
    // Quitting mid-write: the screen is told the write is over, never left open.
    for (auto it = m_boards.begin(); it != m_boards.end(); ++it)
        if (!it->queue.isEmpty())
            sendEnd(it.key());
    qDeleteAll(m_timers);
}

void P1mScreen::sendEnd(quint32 universe)
{
    Board &b = m_boards[universe];
    if (!b.begun || b.queue.isEmpty())
        return;
    b.begun = false;
    int line = -1;
    QString port;
    // Only to the port the write went to, and only while it is there.
    if (!attached(universe, &line, &port) || port != b.port || line != b.line || line < 0)
        return;
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    ip->plugin()->sendShowControl(quint32(line), factory().last(), QString(), 0);
}

void P1mScreen::setPacing(int gapMs, int minIntervalMs)
{
    m_gapMs = qMax(0, gapMs);
    m_minIntervalMs = qMax(0, minIntervalMs);
}

bool P1mScreen::isWriting(quint32 universe) const
{
    return !m_boards.value(universe).queue.isEmpty();
}

bool P1mScreen::isCurrent(quint32 universe) const
{
    if (isWriting(universe) || m_soon->isActive())
        return false;
    const auto it = m_boards.constFind(universe);
    if (it == m_boards.constEnd())
        return false;
    const QHash<int, Label> labels = labelsFor(universe);
    return !it->force && labels == it->last && it->wrote == !labels.isEmpty();
}

void P1mScreen::refreshSoon()
{
    if (!m_soon->isActive())
        m_soon->start();
}

void P1mScreen::refresh()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || !isP1m(ip->profileName()))
        {
            if (m_boards.contains(u) && isWriting(u))
                abandon(u, tr("Screen labels stopped: the P1-M is not on this universe any more"));
            continue;
        }
        consider(u);
    }
}

QHash<int, P1mScreen::Label> P1mScreen::labelsFor(quint32 universe) const
{
    QHash<int, Label> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || !isP1m(ip->profileName()))
        return out;
    const QList<int> positions = spotterPositions();
    const QList<quint32> channels = spotterChannels();
    int onBoard = 0, ready = 0;
    bool anyStatus = false;
    for (int i = 0; i < positions.size(); ++i)
    {
        const QList<ControlMap::Binding> on = m_map->bindingsOn(universe, channels.at(i));
        const ControlMap::Binding *status = nullptr;
        for (const ControlMap::Binding &b : on)
            if (b.target.type == ControlMap::SpotterStatusTarget)
            {
                status = &b;
                break;
            }
        if (status != nullptr && !m_map->targetExists(status->target))
        {
            // Removed from the show: the panel says so, never another person's state.
            anyStatus = true;
            out.insert(positions.at(i), Label(tr("Spotter"), tr("GONE")));
            continue;
        }
        if (status == nullptr)
        {
            // Another job there says its name; a bare panel is blank.
            QString name = on.isEmpty() ? QString() : m_map->targetName(on.first().target);
            out.insert(positions.at(i), Label(name.left(8), name.mid(8, 8)));
            continue;
        }
        ++onBoard;
        anyStatus = true;
        const SpotterStatus::State st = m_map->spotterStatusOf(*status);
        if (st == SpotterStatus::Ready || st == SpotterStatus::Firing || st == SpotterStatus::Armed)
            ++ready;
        out.insert(positions.at(i), Label(m_map->statusSpotterName(*status), SpotterStatus::word(st)));
    }
    if (!anyStatus)
        return QHash<int, Label>();
    out.insert(SummaryPosition, Label(SpotterStatus::word(SpotterStatus::Ready), tr("%1 of %2").arg(ready).arg(onBoard)));
    return out;
}

bool P1mScreen::attached(quint32 universe, int *line, QString *portName) const
{
    if (line != nullptr)
        *line = -1;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->plugin() == nullptr || !isP1m(ip->profileName()))
        return false;
    // Its own port listed by the system now, on its own line: plugged in.
    const QStringList inputs = ip->plugin()->inputs();
    const int own = int(ip->input());
    if (own < 0 || own >= inputs.size() || inputs.at(own) != ip->inputName())
        return false;
    /* Which of the same-named devices it is (two P1-Ms): its Port 4 is the
       same one of that name, so each board's screen gets its own labels. */
    int nth = 0;
    for (int i = 0; i < own; ++i)
        nth += inputs.at(i) == ip->inputName() ? 1 : 0;
    const QStringList outputs = ip->plugin()->outputs();
    int at = -1;
    const QString port = portFour(ip->inputName(), outputs, nth, &at);
    if (portName != nullptr)
        *portName = port;
    if (port.isEmpty() || at < 0)
        return false;
    if (line != nullptr)
        *line = at;
    return true;
}

void P1mScreen::note(quint32 universe, const QString &text) const
{
    if (SurfaceSetup *s = m_doc->surfaceSetup())
        if (s->boardLog() != nullptr)
            s->boardLog()->note(universe, text);
}

void P1mScreen::consider(quint32 universe)
{
    Board &b = m_boards[universe];
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    QString port;
    if (!attached(universe, nullptr, &port))
    {
        if (isWriting(universe))
            abandon(universe, tr("Screen labels stopped: the P1-M or its Port 4 went away"));
        // Powered off or unplugged: it forgets what it was written.
        b.force = true;
        b.wrote = false;
        return;
    }
    if (b.input != ip->inputName())
    {
        b.input = ip->inputName();
        b.force = true;
        b.wrote = false;
    }
    const QHash<int, Label> labels = labelsFor(universe);
    // Nothing of ours on it and nothing to say: iMap's own labels stay.
    if (labels.isEmpty() && !b.wrote)
    {
        b.force = false;
        return;
    }
    if (!b.force && labels == b.last && b.wrote == !labels.isEmpty())
        return;
    if (isWriting(universe))
    {
        b.pending = true;       // the rest goes out first; then this
        return;
    }
    const qint64 since = b.lastStart < 0 ? LLONG_MAX : now() - b.lastStart;
    if (since < m_minIntervalMs)
    {
        // At most two writes a second: the panels' lights carry the fast part.
        b.pending = true;
        QTimer *t = m_timers.value(universe);
        if (t == nullptr)
        {
            t = new QTimer();
            t->setSingleShot(true);
            connect(t, &QTimer::timeout, this, [this, universe]() { consider(universe); });
            m_timers.insert(universe, t);
        }
        if (!t->isActive())
            t->start(int(m_minIntervalMs - since));
        return;
    }
    startWrite(universe, labels);
}

void P1mScreen::startWrite(quint32 universe, const QHash<int, Label> &labels)
{
    Board &b = m_boards[universe];
    int line = -1;
    QString port;
    attached(universe, &line, &port);
    const bool first = b.force;
    b.queue = layoutWrite(labels);
    b.last = labels;
    b.wrote = !labels.isEmpty();
    b.force = false;
    b.pending = false;
    b.port = port;
    b.line = line;
    b.lastStart = now();
    ++b.generation;
    if (labels.isEmpty())
        note(universe, tr("Screen labels: iMap's own put back on %1 (no spotter on the board now)").arg(port));
    else if (first)
        note(universe, tr("Screen labels: the Spotters page (Green) written to %1").arg(port));
    step(universe);
}

void P1mScreen::step(quint32 universe)
{
    Board &b = m_boards[universe];
    if (b.queue.isEmpty())
        return;
    int line = -1;
    QString port;
    if (!attached(universe, &line, &port) || port != b.port || line != b.line || line < 0)
    {
        abandon(universe, tr("Screen labels stopped: the P1-M's Port 4 went away mid-write"));
        return;
    }
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    const QByteArray msg = b.queue.first();
    if (!ip->plugin()->sendShowControl(quint32(line), msg, QString(), 0))
    {
        abandon(universe, tr("Screen labels stopped: %1 refused a message").arg(port));
        return;
    }
    b.queue.removeFirst();
    b.begun = true;
    if (b.queue.isEmpty())
        b.begun = false;
    if (!b.queue.isEmpty())
    {
        // iMap's pace: the P1-M takes a message every 10 ms.
        const quint64 gen = b.generation;
        QTimer::singleShot(m_gapMs, this, [this, universe, gen]() {
            // A write abandoned or started again since: this step is not its.
            if (m_boards.contains(universe) && m_boards.value(universe).generation == gen)
                step(universe);
        });
        return;
    }
    emit written(universe);
    if (b.pending)
        consider(universe);
}

void P1mScreen::abandon(quint32 universe, const QString &why)
{
    Board &b = m_boards[universe];
    const bool was = !b.queue.isEmpty();
    // A write begun is always ended (iMap's 0x24), so the screen is never left mid-write.
    sendEnd(universe);
    b.queue.clear();
    b.begun = false;
    b.port.clear();
    ++b.generation;
    b.force = true;
    b.wrote = false;
    b.pending = false;
    if (was)
        note(universe, why);
}
