/*
  Q Light Controller Plus - qlcconsole
  boardbenchwalk_test.cpp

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

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QRegularExpression>
#include <QAbstractItemView>
#include <QSettings>
#include <QTabBar>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "mainbar.h"
#include "showtreeview.h"
#include "boardtransport.h"
#undef protected
#undef private

#include "boardbenchwalk_test.h"
#include "showtreecontroller.h"
#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "simmididevice.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "surfacesetup.h"
#include "iopluginstub.h"
#include "qlcfile.h"
#include "effectscriptcache.h"
#include "qlcfixturedefcache.h"
#include "rgbscriptscache.h"
#include "outputrulekeeper.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "controllerjobs.h"
#include "inputpatch.h"
#include "footerbar.h"
#include "function.h"
#include "fixture.h"
#include "universe.h"
#include "doc.h"

#ifdef Q_OS_MACOS
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include "../virtualbench/virtualmidi.h"
#endif

using namespace ShowTree;

namespace
{
const QString kPort = QStringLiteral("X-Touch INT");

/* The printed key names and the notes they send in MC mode. */
const QHash<QString, int> &keys()
{
    static const QHash<QString, int> k = [] {
        QHash<QString, int> h = {
            { "TRACK", 40 }, { "SEND", 41 }, { "PAN", 42 }, { "PLUGIN", 43 }, { "EQ", 44 }, { "INST", 45 },
            { "BANK<", 46 }, { "BANK>", 47 }, { "CH<", 48 }, { "CH>", 49 }, { "FLIP", 50 }, { "GLOBAL", 51 },
            { "NAME", 52 }, { "SMPTE", 53 }, { "MIDI", 62 }, { "INPUTS", 63 }, { "AUDIOTRACK", 64 },
            { "AUDIOINST", 65 }, { "AUX", 66 }, { "BUSES", 67 }, { "OUTPUTS", 68 }, { "USER", 69 },
            { "SHIFT", 70 }, { "OPTION", 71 }, { "CONTROL", 72 }, { "ALT", 73 }, { "READ", 74 }, { "WRITE", 75 },
            { "TRIM", 76 }, { "TOUCH", 77 }, { "LATCH", 78 }, { "GROUP", 79 }, { "SAVE", 80 }, { "UNDO", 81 },
            { "CANCEL", 82 }, { "ENTER", 83 }, { "MARKER", 84 }, { "NUDGE", 85 }, { "CYCLE", 86 }, { "DROP", 87 },
            { "REPLACE", 88 }, { "CLICK", 89 }, { "SOLO", 90 }, { "REW", 91 }, { "FF", 92 }, { "STOP", 93 },
            { "PLAY", 94 }, { "REC", 95 }, { "UP", 96 }, { "DOWN", 97 }, { "LEFT", 98 }, { "RIGHT", 99 },
            { "ZOOM", 100 }, { "SCRUB", 101 } };
        for (int i = 1; i <= 8; ++i)
        {
            h.insert(QStringLiteral("REC%1").arg(i), i - 1);
            h.insert(QStringLiteral("SOLO%1").arg(i), 7 + i);
            h.insert(QStringLiteral("MUTE%1").arg(i), 15 + i);
            h.insert(QStringLiteral("SEL%1").arg(i), 23 + i);
            h.insert(QStringLiteral("VPOT%1").arg(i), 31 + i);
            h.insert(QStringLiteral("F%1").arg(i), 53 + i);
        }
        return h;
    }();
    return k;
}

QString colourName(int c)
{
    static const char *names[] = { "off", "red", "green", "yellow", "blue", "magenta", "cyan", "white" };
    return QString::fromLatin1(names[c & 7]) + ((c & 0x30) != 0 ? QStringLiteral("+inverted") : QString());
}

QByteArray midi(int status, int d1, int d2)
{
    QByteArray m(3, 0);
    m[0] = char(status);
    m[1] = char(d1);
    m[2] = char(d2);
    return m;
}
}

/* The X-Touch as the app sees it, and what it was last told to show. */
class WalkBoard
{
public:
    virtual ~WalkBoard() = default;
    virtual bool send(const QByteArray &bytes) = 0;
    virtual void unplug() = 0;
    virtual void plug() = 0;
    virtual void pump() = 0;
    /** Takes in everything sent since the last call. */
    virtual void read() = 0;

    void took(const QByteArray &m)
    {
        if (m.isEmpty())
            return;
        const uchar s = uchar(m.at(0));
        if (s == 0xF0)
        {
            if (!m.startsWith(QByteArray::fromHex("F000006614")) || m.size() < 8)
                return;
            if (uchar(m.at(5)) == 0x12)
            {
                const int off = uchar(m.at(6));
                for (int k = 7; k < m.size() - 1 && off + k - 7 < lcd.size(); ++k)
                    lcd[off + k - 7] = m.at(k);
            }
            else if (uchar(m.at(5)) == 0x72 && m.size() >= 15)
                colours = m.mid(6, 8);
            return;
        }
        if (m.size() < 2)
            return;
        const int d1 = uchar(m.at(1)), d2 = m.size() > 2 ? uchar(m.at(2)) : 0;
        switch (s & 0xF0)
        {
            case 0x90: notes.insert(d1, d2); break;
            case 0x80: notes.insert(d1, 0); break;
            case 0xB0: cc.insert(d1, d2); break;
            case 0xD0: meters.insert(d1 >> 4, d1 & 0x0F); meterTop[d1 >> 4] = qMax(meterTop.value(d1 >> 4), d1 & 0x0F); break;
            case 0xE0: faders.insert(s & 0x0F, (d2 << 1) | ((d1 >> 6) & 0x01)); ++moves[s & 0x0F]; break;
            default: break;
        }
    }

    void forget()
    {
        lcd = QByteArray(112, ' ');
        colours = QByteArray(8, 0);
        for (QHash<int, int> *h : { &notes, &cc, &faders, &meters, &meterTop, &moves })
            h->clear();
    }

    QByteArray lcd = QByteArray(112, ' ');
    QByteArray colours = QByteArray(8, 0);
    QHash<int, int> notes, cc, faders, meters, meterTop, moves;
};

namespace
{
/* The simulated board, through the plugin stub. */
class SimBoard final : public WalkBoard
{
public:
    SimBoard(Doc *doc, IOPluginStub *stub) : m_doc(doc), m_stub(stub) {}
    bool send(const QByteArray &bytes) override { return sim()->arrive(bytes); }
    void unplug() override { if (m_sim) { read(); m_sim->unplug(); } }
    void plug() override
    {
        if (m_sim)
        {
            m_sim->replug({});
            return;
        }
        m_stub->m_lineNames = QStringList() << kPort;
        emit m_stub->configurationChanged();
    }
    void pump() override {}
    void read() override
    {
        for (const SimMidiDevice::Out &o : sim()->takeOutput())
            took(o.midi);
        for (const SimMidiDevice::Out &o : sim()->takeMeters())
            took(o.midi);
        for (; m_sysex < m_stub->m_showControlSent.size(); ++m_sysex)
            took(m_stub->m_showControlSent.at(m_sysex).second);
    }

private:
    SimMidiDevice *sim()
    {
        if (m_sim == nullptr)
            m_sim = new SimMidiDevice(m_doc, m_stub, kPort, 0, QStringLiteral("Behringer X-Touch"));
        return m_sim;
    }
    Doc *m_doc;
    IOPluginStub *m_stub;
    SimMidiDevice *m_sim = nullptr;
    int m_sysex = 0;
};

#ifdef Q_OS_MACOS
/* The same board as a CoreMIDI port, through the real MIDI plugin. */
class CoreMidiBoard final : public WalkBoard
{
public:
    bool valid() const { return m_bench.isValid(); }
    bool send(const QByteArray &bytes) override { return m_port != nullptr && m_port->send(bytes); }
    void unplug() override { read(); m_bench.unplugBoard(QStringLiteral("X-Touch")); m_port = nullptr; m_seen = 0; }
    void plug() override
    {
        const QList<VirtualMidiPort *> ports = m_bench.plugBoard(QStringLiteral("X-Touch"));
        m_port = ports.isEmpty() ? nullptr : ports.first();
        m_seen = 0;
    }
    void pump() override { VirtualMidiBench::pumpRunLoop(); }
    void read() override
    {
        if (m_port == nullptr)
            return;
        const QList<QByteArray> all = m_port->received();
        for (; m_seen < all.size(); ++m_seen)
            took(all.at(m_seen));
    }

private:
    VirtualMidiBench m_bench;
    VirtualMidiPort *m_port = nullptr;
    int m_seen = 0;
};
int g_lock = -1;
#endif
}

/****************************************************************************
 * Set up
 ****************************************************************************/

void BoardBenchWalk_Test::initTestCase()
{
    const QString show = qEnvironmentVariable("QLC_WALK_SHOW");
    if (show.isEmpty())
        QSKIP("no show to walk on: set QLC_WALK_SHOW to a copy of one");
    QVERIFY(m_dir.isValid());
    m_shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!m_shotDir.isEmpty())
        QVERIFY(QDir().mkpath(m_shotDir));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());

    const QString plugins = m_dir.filePath(QStringLiteral("plugins"));
    QVERIFY(QDir().mkpath(plugins));
#ifdef Q_OS_MACOS
    QVERIFY2(g_lock >= 0, "another bench is running on this Mac");
    const QStringList already = VirtualMidiBench::systemSources() + VirtualMidiBench::systemDestinations();
    if (already.contains(kPort))
        QSKIP("a real X-Touch is connected to this computer");
    for (const QString &n : already)
        SurfaceAutoPatch::setDeclined(n, true);
    const QFileInfo plugin(QStringLiteral(QLC_MIDI_PLUGIN_FILE));
    QVERIFY(QFile::copy(plugin.absoluteFilePath(), plugins + QLatin1Char('/') + plugin.fileName()));
#endif
    qputenv("QLC_IOPLUGIN_DIR", plugins.toLocal8Bit());     // no real outputs

    // QLC_WALK_DESKKEYS="arm=LATCH hold=TOUCH kill=GROUP": hazard keys this
    // computer learned earlier (a show's PIN locks learning them afterwards).
    for (const QString &one : qEnvironmentVariable("QLC_WALK_DESKKEYS").split(QLatin1Char(' '), Qt::SkipEmptyParts))
    {
        const QString role = one.section(QLatin1Char('='), 0, 0);
        const QString name = one.section(QLatin1Char('='), 1);
        const DeskRecord::Role r = role == QLatin1String("arm") ? DeskRecord::HazardArm
                                   : role == QLatin1String("hold") ? DeskRecord::HazardHold : DeskRecord::HazardKill;
        QVERIFY2(keys().contains(name), qPrintable(name));
        QSettings set;
        set.beginGroup(DeskRecord::settingsGroup() + QLatin1Char('/') + DeskRecord::roleKey(r));
        set.setValue(QStringLiteral("identity"), ControllerJobs::deskIdentityFor(QStringLiteral("MIDI"), kPort, QString())
                                                     .replace(QLatin1Char('/'), QStringLiteral("%2F")));
        set.setValue(QStringLiteral("device"), kPort);
        set.setValue(QStringLiteral("plugin"), QStringLiteral("MIDI"));
        set.setValue(QStringLiteral("channel"), 128u + quint32(keys().value(name)));
        set.setValue(QStringLiteral("control"), name);
        set.setValue(QStringLiteral("on"), true);
    }

    const QString root = QStringLiteral(QLC_TEST_RESOURCE_ROOT);
    EffectScriptCache::setSystemDirectoriesOverride(root + QStringLiteral("effectscripts"),
                                                    root + QStringLiteral("rgbscripts"));
    m_app = new App();
    m_app->init();
    Doc *doc = m_app->doc();
    QVERIFY(doc->fixtureDefCache()->loadMap(QDir(root + QStringLiteral("fixtures"))));
    doc->rgbScriptsCache()->load(QDir(root + QStringLiteral("rgbscripts")));
#ifdef Q_OS_MACOS
    CoreMidiBoard *mac = new CoreMidiBoard();
    m_board = mac;
    QVERIFY(mac->valid());
#else
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QStringLiteral("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = nullptr;
    for (QLCIOPlugin *p : doc->ioPluginCache()->plugins())
        if (IOPluginStub *s = dynamic_cast<IOPluginStub *>(p))
            stub = s;
    QVERIFY(stub != nullptr);
    stub->m_nameOverride = QStringLiteral("MIDI");          // the show's own patch finds it
    stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    stub->m_hasFeedback = true;
    stub->m_acceptShowControl = true;
    stub->m_linesAreHardware = true;
    stub->m_networkDmx = false;
    m_board = new SimBoard(doc, stub);
#endif
    m_app->resize(1728, 1050);
    m_app->showNormal();
    m_app->activateWindow();
    doc->inputOutputMap()->loadProfiles(QDir(root + QStringLiteral("inputprofiles"), QStringLiteral("*.qxi")));
    connect(m_app->statusBar(), &QStatusBar::messageChanged, this, [this](const QString &text) {
        if (!text.isEmpty())
            m_said << text;
    });
    m_dialogs = new QTimer(this);
    connect(m_dialogs, &QTimer::timeout, this, &BoardBenchWalk_Test::answerDialogs);
    m_dialogs->start(60);

    // A copy, with the web page off: the walk never opens a port.
    QFile in(show);
    QVERIFY2(in.open(QIODevice::ReadOnly), qPrintable(show));
    QByteArray xml = in.readAll();
    xml.replace("<WebAccess Enabled=\"1\"", "<WebAccess Enabled=\"0\"");
    const QString copy = m_dir.filePath(QStringLiteral("walk.qlcc"));
    QFile out(copy);
    QVERIFY(out.open(QIODevice::WriteOnly) && out.write(xml) == xml.size());
    out.close();
    // Its venue file, named beside it as the app does.
    const QString venues = show.chopped(QFileInfo(show).suffix().size() + 1) + QStringLiteral(".venues.xml");
    if (QFile::exists(venues))
        QVERIFY(QFile::copy(venues, m_dir.filePath(QStringLiteral("walk.venues.xml"))));
    m_board->plug();
    settle(300);
    QCOMPARE(m_app->replaceOpenShow(copy, QString()), QFile::NoError);
    settle(1500);

    auto universeOf = [doc]() {
        InputOutputMap *iom = doc->inputOutputMap();
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip != nullptr && ip->plugin() != nullptr && ip->inputName() == kPort)
                return u;
        }
        return quint32(0xFFFFFFFF);
    };
    QTRY_VERIFY_WITH_TIMEOUT(universeOf() != 0xFFFFFFFF, 8000);
    m_universe = universeOf();
    settle(1500);
    say(QStringLiteral("the X-Touch is on universe %1; %2 lights, %3 functions")
            .arg(m_universe + 1).arg(doc->fixtures().size()).arg(doc->functions().size()));
}

void BoardBenchWalk_Test::cleanupTestCase()
{
    if (m_dialogs != nullptr)
        m_dialogs->stop();
    if (m_app != nullptr)
    {
        m_app->doc()->setMode(Doc::Design);
        settle(200);
        m_app->doc()->resetModified();
    }
    if (!m_shotDir.isEmpty())
    {
        QFile f(m_shotDir + QStringLiteral("/walk.txt"));
        if (f.open(QIODevice::WriteOnly))
            f.write(m_log.join(QLatin1Char('\n')).toUtf8() + "\n");
    }
    delete m_app;
    m_app = nullptr;
    delete m_board;
    m_board = nullptr;
}

QStringList BoardBenchWalk_Test::readScript(bool *fromStdin) const
{
    const QString name = qEnvironmentVariable("QLC_WALK_SCRIPT", QStringLiteral("walks/xtouch.walk"));
    *fromStdin = name == QLatin1String("-");
    if (*fromStdin)
        return QStringList();
    for (const QString &path : { name, QFileInfo(QStringLiteral(__FILE__)).absolutePath() + QLatin1Char('/') + name })
    {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            return QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    }
    return QStringList();
}

void BoardBenchWalk_Test::theScriptedWalk()
{
    if (m_app == nullptr)
        QSKIP("nothing to walk");
    bool live = false;
    const QStringList script = readScript(&live);
    QVERIFY2(live || !script.isEmpty(), "no walk script");
    for (const QString &line : script)
        run(line);
    if (live)
    {
        static std::mutex lock;
        static QStringList waiting;
        static bool ended = false;
        std::thread reader([]() {
            std::string s;
            while (std::getline(std::cin, s))
            {
                const std::lock_guard<std::mutex> g(lock);
                waiting << QString::fromStdString(s);
            }
            const std::lock_guard<std::mutex> g(lock);
            ended = true;
        });
        for (bool over = false; !over;)
        {
            QString next;
            {
                const std::lock_guard<std::mutex> g(lock);
                if (!waiting.isEmpty())
                    next = waiting.takeFirst();
                else
                    over = ended;
            }
            if (next == QLatin1String("quit"))
                over = true;
            else if (!next.isEmpty())
                run(next);
            else
                settle(20);
        }
        reader.detach();
    }
    for (const QString &w : std::as_const(m_wrong))
        qWarning().noquote() << "[Walk] WRONG" << w;
    QVERIFY2(m_wrong.isEmpty(), qPrintable(QStringLiteral("%1 step(s) did something else").arg(m_wrong.size())));
}

/****************************************************************************
 * One command
 ****************************************************************************/

void BoardBenchWalk_Test::run(const QString &raw)
{
    // $S: the strip the last seek found.
    const QString line = raw.trimmed().replace(QStringLiteral("$S"), QString::number(m_seek));
    if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
        return;
    const QString verb = line.section(QLatin1Char(' '), 0, 0);
    const QString rest = line.section(QLatin1Char(' '), 1).trimmed();
    const QStringList a = rest.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    Doc *doc = m_app->doc();
    static const QStringList looks = { "expect", "say", "state", "shot", "rows", "buttons", "value", "wait", "levels" };
    if (!looks.contains(verb))
    {
        m_said.clear();
        m_logFrom = int(doc->surfaceSetup()->boardLog()->text(m_universe).size());
        m_board->read();
        m_board->moves.clear();
        m_board->meterTop.clear();
        say(QStringLiteral("> ") + line);
    }
    auto key = [this](const QString &name) {
        const int n = keys().value(name.toUpper(), -1);
        if (n < 0)
            wrong(QStringLiteral("no key %1").arg(name));
        return n;
    };
    if (verb == QLatin1String("section"))
    {
        m_section = rest;
        say(QStringLiteral("==== ") + rest);
    }
    else if (verb == QLatin1String("tap"))
    {
        for (const QString &k : a)
            if (const int n = key(k); n >= 0)
            {
                m_board->send(midi(0x90, n, 127));
                settle(60);
                m_board->send(midi(0x90, n, 0));
                settle(200);
            }
        settle(200);
    }
    else if (verb == QLatin1String("down") || verb == QLatin1String("up"))
    {
        for (const QString &k : a)
            if (const int n = key(k); n >= 0)
                m_board->send(midi(0x90, n, verb == QLatin1String("down") ? 127 : 0));
        settle(200);
    }
    else if (verb == QLatin1String("push") || verb == QLatin1String("quick"))
    {
        // push STRIP PERCENT: a hand on the fader, slowly. quick: one shove, its first report already off.
        const int s = a.value(0).toInt() - 1;
        const int to = qRound(a.value(1).toDouble() * 2.55);
        const int from = m_board->faders.value(s, 0);
        const int step = verb == QLatin1String("quick") ? qMax(8, qAbs(to - from) / 6) : 3;
        m_board->send(midi(0x90, 104 + s, 127));
        settle(verb == QLatin1String("quick") ? 5 : 80);
        for (int at = from; at != to;)
        {
            at = at < to ? qMin(to, at + step) : qMax(to, at - step);
            m_board->send(midi(0xE0 | s, (at & 1) << 6, at >> 1));
            settle(12);
        }
        settle(150);
        if (a.value(2) != QLatin1String("hold"))
        {
            m_board->send(midi(0x90, 104 + s, 0));
            settle(300);
        }
    }
    else if (verb == QLatin1String("vpot") || verb == QLatin1String("jog"))
    {
        const int strip = verb == QLatin1String("jog") ? 44 : a.value(0).toInt() - 1;
        const int clicks = a.value(verb == QLatin1String("jog") ? 0 : 1).toInt();
        for (int i = 0; i < qAbs(clicks); ++i)
        {
            m_board->send(midi(0xB0, 16 + strip, clicks > 0 ? 0x01 : 0x41));
            settle(40);
        }
        settle(300);
    }
    else if (verb == QLatin1String("click") || verb == QLatin1String("rightclick"))
    {
        QTreeWidgetItem *it = cueItem(rest);
        if (it == nullptr)
        {
            it = rowLike(rest);
            say(QStringLiteral("  (by its name: %1)").arg(it != nullptr ? it->text(0) : QString()));
        }
        if (!click(it, verb == QLatin1String("rightclick")))
            wrong(QStringLiteral("no row %1").arg(rest));
    }
    else if (verb == QLatin1String("menu"))
        contextMenu(rest.section(QStringLiteral(" : "), 0, 0), rest.section(QStringLiteral(" : "), 1));
    else if (verb == QLatin1String("choose"))
    {
        if (!choose(rest))
            wrong(QStringLiteral("no menu entry %1").arg(rest));
    }
    else if (verb == QLatin1String("button"))
    {
        if (!clickButton(rest))
            wrong(QStringLiteral("no button %1").arg(rest));
    }
    else if (verb == QLatin1String("seek"))
    {
        // bank by bank from the first: the strip reading REGEX (NAME|TEXT|COLOUR)
        const QRegularExpression re(rest);
        const auto here = [&]() {
            m_board->read();
            for (int i = 1; i <= 8; ++i)
                if (re.match(value(QStringLiteral("strip %1").arg(i))).hasMatch())
                    return i;
            return 0;
        };
        for (int i = 0; i < 12 && m_board->notes.value(keys().value(QStringLiteral("BANK<")), 0) != 0; ++i)
            run(QStringLiteral("tap BANK<"));
        m_seek = here();
        for (int i = 0; i < 12 && m_seek == 0 && m_board->notes.value(keys().value(QStringLiteral("BANK>")), 0) != 0; ++i)
        {
            run(QStringLiteral("tap BANK>"));
            settle(300);
            m_seek = here();
        }
        if (m_seek == 0)
            wrong(QStringLiteral("no strip reads %1").arg(rest));
        else
            say(QStringLiteral("  strip %1 reads %2").arg(m_seek).arg(value(QStringLiteral("strip %1").arg(m_seek))));
    }
    else if (verb == QLatin1String("pick"))
    {
        // a tab, or a row of any list on screen (not the Show Tree's: click)
        const QRegularExpression re(rest, QRegularExpression::CaseInsensitiveOption);
        bool found = false;
        for (QWidget *top : QApplication::topLevelWidgets())
        {
            for (QTabBar *bar : top->findChildren<QTabBar *>())
                for (int i = 0; i < bar->count() && !found && bar->isVisible(); ++i)
                    if (re.match(bar->tabText(i)).hasMatch())
                    {
                        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(i).center());
                        found = true;
                    }
            for (QAbstractItemView *view : top->findChildren<QAbstractItemView *>())
                if (!found && view->isVisible() && view->model() != nullptr && view != ShowTreeView::instance()->tree())
                {
                    const QModelIndexList at = view->model()->match(view->model()->index(0, 0), Qt::DisplayRole, re, 1,
                                                                    Qt::MatchRegularExpression | Qt::MatchRecursive);
                    if (at.isEmpty())
                        continue;
                    view->scrollTo(at.first());
                    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->visualRect(at.first()).center());
                    found = true;
                }
        }
        settle(300);
        if (!found)
            wrong(QStringLiteral("nothing to pick called %1").arg(rest));
    }
    else if (verb == QLatin1String("list"))
    {
        // every row of the lists on screen with REGEX in it
        const QRegularExpression re(rest, QRegularExpression::CaseInsensitiveOption);
        for (QWidget *top : QApplication::topLevelWidgets())
            for (QAbstractItemView *view : top->findChildren<QAbstractItemView *>())
                if (view->isVisible() && view->model() != nullptr && view != ShowTreeView::instance()->tree())
                    for (int r = 0; r < view->model()->rowCount(); ++r)
                    {
                        QStringList cells;
                        for (int c = 0; c < view->model()->columnCount(); ++c)
                            cells << view->model()->index(r, c).data().toString();
                        if (re.match(cells.join(QLatin1String(" | "))).hasMatch())
                            say(QStringLiteral("  %1: %2").arg(view->objectName(), cells.join(QLatin1String(" | "))));
                    }
    }
    else if (verb == QLatin1String("answer"))
        m_answer = rest;
    else if (verb == QLatin1String("tab"))
    {
        bool found = false;
        for (int i = 0; i < m_app->m_tab->count() && !found; ++i)
            if (m_app->m_tab->tabText(i).contains(rest, Qt::CaseInsensitive))
            {
                m_app->m_tab->setCurrentIndex(i);
                found = true;
            }
        if (!found)
            wrong(QStringLiteral("no tab %1").arg(rest));
        settle(300);
    }
    else if (verb == QLatin1String("mode"))
    {
        const bool operate = rest.startsWith(QLatin1Char('o'), Qt::CaseInsensitive);
        if ((doc->mode() == Doc::Operate) != operate)
        {
            QToolButton *b = m_app->findChild<QToolButton *>(QStringLiteral("modeToggle"));
            if (b != nullptr)
                QTest::mouseClick(b, Qt::LeftButton);
        }
        settle(500);
        // "Before the House Opens" first, where the show has it on.
        if (QAbstractButton *go = m_app->findChild<QAbstractButton *>(QStringLiteral("preshowGoOperate"));
            operate && doc->mode() != Doc::Operate && go != nullptr && go->isVisible())
        {
            shot(QStringLiteral("before-the-house-opens"));
            QTest::mouseClick(go, Qt::LeftButton);
            settle(500);
        }
        if ((doc->mode() == Doc::Operate) != operate)
            wrong(QStringLiteral("still not in %1").arg(rest));
    }
    else if (verb == QLatin1String("type"))
    {
        QWidget *bar = m_app->findChild<QWidget *>(QStringLiteral("stCommandBar"));
        QLineEdit *edit = nullptr;
        for (QLineEdit *e : bar != nullptr ? bar->findChildren<QLineEdit *>() : QList<QLineEdit *>())
            if (e->isVisible())
                edit = e;
        if (edit == nullptr)
            wrong(QStringLiteral("no command line on screen"));
        else
        {
            m_app->activateWindow();
            settle(100);
            edit->setFocus(Qt::MouseFocusReason);
            QTest::mouseClick(edit, Qt::LeftButton);
            edit->end(false);
            if (QApplication::focusWidget() != edit)
                say(QStringLiteral("  (the keyboard isn't in the command line: %1, window %2)")
                        .arg(QApplication::focusWidget() != nullptr ? QApplication::focusWidget()->objectName() : QStringLiteral("nowhere"),
                             QApplication::activeWindow() != nullptr ? QApplication::activeWindow()->windowTitle() : QStringLiteral("none")));
            QTest::keyClicks(edit, raw.section(QLatin1Char(' '), 1), Qt::NoModifier, 10);
            settle(200);
        }
    }
    else if (verb == QLatin1String("key"))
    {
        QWidget *w = QApplication::focusWidget() != nullptr ? QApplication::focusWidget() : m_app;
        QTest::keySequence(w, QKeySequence(rest));
        settle(300);
    }
    else if (verb == QLatin1String("unplug"))
    {
        m_board->unplug();
        m_board->forget();      // its power is off: what comes back is what the app sends again
        settle(500);
    }
    else if (verb == QLatin1String("plug"))
    {
        m_board->plug();
        settle(500);
    }
    else if (verb == QLatin1String("wait"))
        settle(rest.toInt());
    else if (verb == QLatin1String("say"))
        say(rest);
    else if (verb == QLatin1String("state"))
        say(state());
    else if (verb == QLatin1String("value"))
        say(rest + QStringLiteral(" = ") + value(rest));
    else if (verb == QLatin1String("rows"))
        printRows();
    else if (verb == QLatin1String("buttons"))
        printButtons(rest);
    else if (verb == QLatin1String("shot"))
        shot(rest);
    else if (verb == QLatin1String("levels"))
    {
        // every light's output now, to a file: two of them can be compared
        QFile f(QDir(m_shotDir.isEmpty() ? m_dir.path() : m_shotDir).filePath(QStringLiteral("levels-%1.txt").arg(rest)));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            wrong(QStringLiteral("cannot write %1").arg(f.fileName()));
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        for (const Fixture *fx : doc->fixtures())
        {
            const QByteArray v = ua.value(int(fx->universe())) != nullptr ? ua.at(int(fx->universe()))->preGMValues() : QByteArray();
            QStringList n;
            for (quint32 c = 0; c < fx->channels(); ++c)
                n << QString::number(uchar(v.at(int(fx->address() + c))));
            f.write(QStringLiteral("%1 %2: %3\n").arg(fx->id()).arg(fx->name(), n.join(QLatin1Char(' '))).toUtf8());
        }
        doc->inputOutputMap()->releaseUniverses(false);
    }
    else if (verb == QLatin1String("expect"))
    {
        const QString what = rest.section(QStringLiteral(" ~ "), 0, 0).trimmed();
        const QRegularExpression re(rest.section(QStringLiteral(" ~ "), 1).trimmed());
        QString seen;
        bool ok = false;
        for (int i = 0; i < 30 && !ok; ++i)
        {
            seen = value(what);
            ok = re.match(seen).hasMatch();
            if (!ok)
                settle(100);
        }
        if (ok)
            say(QStringLiteral("  ok  %1: %2").arg(what, seen));
        else
            wrong(QStringLiteral("%1 should be /%2/, is: %3").arg(what, re.pattern(), seen));
    }
    else
        wrong(QStringLiteral("no command %1").arg(verb));
}

void BoardBenchWalk_Test::say(const QString &text)
{
    m_log << text;
    qInfo().noquote() << "[Walk]" << text;
}

void BoardBenchWalk_Test::wrong(const QString &text)
{
    m_wrong << m_section + QStringLiteral(": ") + text;
    say(QStringLiteral("  WRONG  ") + text);
}

void BoardBenchWalk_Test::settle(int ms)
{
    QElapsedTimer t;
    t.start();
    do
    {
        m_board->pump();
        QTest::qWait(qBound(1, ms - int(t.elapsed()), 10));
    } while (t.elapsed() < ms);
}

/****************************************************************************
 * The screen
 ****************************************************************************/

QTreeWidgetItem *BoardBenchWalk_Test::cueItem(const QString &number) const
{
    ShowTreeController *st = m_app->doc()->showTree();
    ShowTreeView *v = ShowTreeView::instance();
    const CueList *list = st->cueList(m_app->doc()->controlMap()->runList());
    if (v == nullptr || list == nullptr)
        return nullptr;
    for (const Cue &c : list->cues)
        if (st->cueNumber(*list, list->indexOf(c.id)) == number)
            return v->findItem(c.id, invalidId());
    return nullptr;
}

QTreeWidgetItem *BoardBenchWalk_Test::rowLike(const QString &pattern) const
{
    ShowTreeView *v = ShowTreeView::instance();
    const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
    // Under the picked cue first, as a person reads down from it.
    QList<QTreeWidgetItem *> order;
    QTreeWidgetItem *cur = v->tree()->currentItem();
    for (QTreeWidgetItem *p = cur; p != nullptr; p = p->parent())
        for (int i = 0; i < p->childCount(); ++i)
            order << p->child(i);
    for (QTreeWidgetItemIterator it(v->tree()); *it != nullptr; ++it)
        order << *it;
    for (QTreeWidgetItem *i : std::as_const(order))
        if (!i->isHidden() && re.match(i->text(0)).hasMatch())
            return i;
    return nullptr;
}

bool BoardBenchWalk_Test::click(QTreeWidgetItem *item, bool right)
{
    ShowTreeView *v = ShowTreeView::instance();
    if (item == nullptr)
        return false;
    if (m_app->m_tab->currentWidget() != v)
        m_app->m_tab->setCurrentWidget(v);
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    v->tree()->scrollToItem(item);
    settle(60);
    const QPoint at = v->tree()->visualItemRect(item).center();
    if (v->tree()->itemAt(at) != item)
        say(QStringLiteral("  (that row isn't on the screen)"));
    const QString want = item->text(0);
    QTest::mouseClick(v->tree()->viewport(), right ? Qt::RightButton : Qt::LeftButton, Qt::NoModifier, at);
    settle(500);
    if (!right && value(QStringLiteral("row")) != want)
        say(QStringLiteral("  (clicked %1, selected: %2)").arg(want, value(QStringLiteral("row"))));
    return true;
}

void BoardBenchWalk_Test::printRows() const
{
    for (QTreeWidgetItemIterator it(ShowTreeView::instance()->tree()); *it != nullptr; ++it)
    {
        QTreeWidgetItem *i = *it;
        bool shown = !i->isHidden();
        int depth = 0;
        for (QTreeWidgetItem *p = i->parent(); p != nullptr; p = p->parent(), ++depth)
            shown = shown && p->isExpanded();
        if (shown)
            qInfo().noquote() << "[Row]" << QString(depth * 2, QLatin1Char(' ')) + i->text(0) + QStringLiteral(" | ") + i->text(1)
                              << (i->isSelected() ? "<<<" : "");
    }
}

void BoardBenchWalk_Test::printButtons(const QString &pattern)
{
    const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
    for (QWidget *top : QApplication::topLevelWidgets())
        for (QAbstractButton *b : top->findChildren<QAbstractButton *>())
            if (b->isVisible() && !b->text().isEmpty() && re.match(b->text()).hasMatch())
                say(QStringLiteral("button \"%1\" (%2) %3 in %4").arg(b->text(), b->objectName(),
                        b->isEnabled() ? QString() : QStringLiteral("grey"), top->windowTitle()));
}

bool BoardBenchWalk_Test::clickButton(const QString &pattern)
{
    const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
    QList<QWidget *> tops = QApplication::topLevelWidgets();
    for (QWidget *top : std::as_const(tops))
        for (QAbstractButton *b : top->findChildren<QAbstractButton *>())
            if (b->isVisible() && b->isEnabled() && re.match(b->text()).hasMatch())
            {
                QTest::mouseClick(b, Qt::LeftButton);
                settle(300);
                return true;
            }
    return false;
}

bool BoardBenchWalk_Test::choose(const QString &path)
{
    const QStringList parts = path.split(QStringLiteral(" > "));
    QList<QAction *> in = m_app->menuBar() != nullptr ? m_app->menuBar()->actions() : QList<QAction *>();
    QAction *found = nullptr;
    for (const QString &part : parts)
    {
        found = nullptr;
        for (QAction *a : std::as_const(in))
            if (found == nullptr && QString(a->text()).remove(QLatin1Char('&')).contains(part, Qt::CaseInsensitive))
                found = a;
        if (found == nullptr)
            return false;
        if (found->menu() != nullptr)
        {
            emit found->menu()->aboutToShow();
            in = found->menu()->actions();
        }
    }
    if (found == nullptr || !found->isEnabled())
        return false;
    QMetaObject::invokeMethod(found, "trigger", Qt::QueuedConnection);
    settle(600);
    return true;
}

void BoardBenchWalk_Test::contextMenu(const QString &pattern, const QString &entry)
{
    ShowTreeView *v = ShowTreeView::instance();
    QTreeWidgetItem *it = cueItem(pattern);
    if (it == nullptr)
        it = rowLike(pattern);
    if (it == nullptr)
    {
        wrong(QStringLiteral("no row %1").arg(pattern));
        return;
    }
    QMenu menu;
    v->fillTreeMenu(&menu, it);
    QAction *found = nullptr;
    QStringList names;
    for (QAction *a : menu.findChildren<QAction *>())
    {
        names << QString(a->text()).remove(QLatin1Char('&')) + (a->isEnabled() ? QString() : QStringLiteral(" (grey)"));
        if (found == nullptr && !entry.isEmpty() && names.last().startsWith(entry))
            found = a;
    }
    if (found == nullptr)
    {
        say(QStringLiteral("its menu: ") + names.join(QStringLiteral(" | ")));
        if (!entry.isEmpty())
            wrong(QStringLiteral("no %1 in that menu").arg(entry));
        return;
    }
    found->trigger();
    settle(500);
}

void BoardBenchWalk_Test::answerDialogs()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr)
        return;
    QStringList words;
    for (QLabel *l : w->findChildren<QLabel *>())
        if (l->isVisible() && !l->text().isEmpty())
            words << l->text();
    QStringList buttons;
    QAbstractButton *press = nullptr;
    for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
    {
        if (!b->isVisible() || b->text().isEmpty())
            continue;
        buttons << QString(b->text()).remove(QLatin1Char('&'));
        if (!m_answer.isEmpty() && buttons.last().contains(m_answer, Qt::CaseInsensitive))
            press = b;
    }
    say(QStringLiteral("a box: \"%1\" %2 [%3]%4").arg(w->windowTitle(), words.join(QStringLiteral(" / ")),
            buttons.join(QStringLiteral(" | ")), press != nullptr ? QStringLiteral(" -> ") + press->text() : QString()));
    if (!m_shotDir.isEmpty())
        w->grab().save(m_shotDir + QStringLiteral("/box-%1.png").arg(m_log.size()));
    if (press != nullptr)
        press->click();
    else if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}

void BoardBenchWalk_Test::shot(const QString &name)
{
    settle(100);
    if (!m_shotDir.isEmpty())
    {
        m_app->grab().save(m_shotDir + QLatin1Char('/') + name + QStringLiteral(".png"));
        int n = 0;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (top != m_app && top->isVisible() && top->width() > 200)
                top->grab().save(m_shotDir + QStringLiteral("/%1-window%2.png").arg(name).arg(++n));
    }
    say(QStringLiteral("shot %1\n%2").arg(name, state()));
}

/****************************************************************************
 * What a person sees
 ****************************************************************************/

QString BoardBenchWalk_Test::footerNow() const
{
    const FooterBar *bar = qobject_cast<const FooterBar *>(m_app->statusBar());
    QStringList words;
    for (const QLabel *l : { bar != nullptr ? bar->problemLabel() : nullptr, bar != nullptr ? bar->messageLabel() : nullptr })
        if (l != nullptr && l->isVisible() && !l->text().isEmpty())
            words << l->text();
    for (const QString &s : m_said)
        if (!words.contains(s))
            words << s;
    return words.join(QStringLiteral(" || "));
}

QString BoardBenchWalk_Test::value(const QString &name)
{
    m_board->read();
    Doc *doc = m_app->doc();
    BoardTransport *bt = doc->controlMap()->transport();
    const QString what = name.section(QLatin1Char(' '), 0, 0);
    const QString arg = name.section(QLatin1Char(' '), 1).trimmed();
    const int i = arg.toInt() - 1;
    if (what == QLatin1String("footer"))
        return footerNow();
    if (what == QLatin1String("strip"))
        return QStringLiteral("%1|%2|%3").arg(QString::fromLatin1(m_board->lcd.mid(i * 7, 7)).trimmed(),
                                               QString::fromLatin1(m_board->lcd.mid(56 + i * 7, 7)).trimmed(),
                                               colourName(uchar(m_board->colours.at(qBound(0, i, 7)))));
    if (what == QLatin1String("lamp"))
    {
        const int v = m_board->notes.value(keys().value(arg.toUpper(), -1), 0);
        return v == 0 ? QStringLiteral("dark") : v == 1 ? QStringLiteral("blinking") : QStringLiteral("lit");
    }
    if (what == QLatin1String("live"))          // the footer's stage chip
    {
        const QToolButton *b = m_app->findChild<QToolButton *>(QStringLiteral("footerStage"));
        return b == nullptr ? QString() : b->text();
    }
    if (what == QLatin1String("hazards"))
        return doc->outputRuleKeeper()->hazardChipText();
    if (what == QLatin1String("motor"))
        return QString::number(qRound(m_board->faders.value(i, 0) / 2.55)) + QLatin1Char('%');
    if (what == QLatin1String("moved"))
        return QString::number(m_board->moves.value(i, 0));
    if (what == QLatin1String("meter"))
        return QString::number(m_board->meters.value(i, 0));
    if (what == QLatin1String("metertop"))
        return QString::number(m_board->meterTop.value(i, 0));
    if (what == QLatin1String("display"))
    {
        QString s;
        for (int c : { 75, 74 })
        {
            const int code = m_board->cc.value(c, 0x20) & 0x3F;
            s += code < 0x20 ? QChar(0x40 + code) : QChar(code);
        }
        return s;
    }
    if (what == QLatin1String("mode"))
        return doc->mode() == Doc::Operate ? QStringLiteral("Operate") : QStringLiteral("Design");
    if (what == QLatin1String("chip"))
        return bt->chipText(m_universe);
    if (what == QLatin1String("cue"))
    {
        ShowTreeController *st = doc->showTree();
        const CueList *list = st->listOfCue(st->editedCue());
        const Cue *c = st->cue(st->editedCue());
        return list == nullptr || c == nullptr ? QString() : st->cueNumber(*list, list->indexOf(c->id)) + QLatin1Char(' ') + c->name;
    }
    if (what == QLatin1String("row"))
    {
        QStringList sel;
        for (QTreeWidgetItem *it : ShowTreeView::instance()->tree()->selectedItems())
            sel << it->text(0);
        return sel.join(QStringLiteral(" + "));
    }
    if (what == QLatin1String("tip"))
    {
        const QRegularExpression re(arg, QRegularExpression::CaseInsensitiveOption);
        for (QWidget *top : QApplication::topLevelWidgets())
            for (QAbstractButton *b : top->findChildren<QAbstractButton *>())
                if (b->isVisible() && re.match(b->text()).hasMatch())
                    return b->toolTip();
        return QString();
    }
    if (what == QLatin1String("focus"))
    {
        const QWidget *f = QApplication::focusWidget(), *w = QApplication::activeWindow();
        return QStringLiteral("%1 in %2").arg(f != nullptr ? f->objectName() + QLatin1Char(' ') + QLatin1String(f->metaObject()->className())
                                                           : QStringLiteral("nothing"),
                                              w != nullptr ? QLatin1String(w->metaObject()->className()) : QStringLiteral("no window"));
    }
    if (what == QLatin1String("line"))
    {
        QWidget *bar = m_app->findChild<QWidget *>(QStringLiteral("stCommandBar"));
        for (QLineEdit *e : bar != nullptr ? bar->findChildren<QLineEdit *>() : QList<QLineEdit *>())
            if (e->isVisible())
                return e->text();
        return QString();
    }
    if (what == QLatin1String("running"))
    {
        QStringList on;
        for (Function *f : doc->functions())
            if (f->isRunning())
                on << f->name();
        on.sort();
        return on.join(QStringLiteral(", "));
    }
    if (what == QLatin1String("text"))          // any words on screen with this in them
    {
        for (QWidget *top : QApplication::topLevelWidgets())
            for (QLabel *l : top->findChildren<QLabel *>())
                if (l->isVisible() && l->text().contains(arg))
                    return l->text();
        return QString();
    }
    if (what == QLatin1String("log"))
    {
        const QString all = doc->surfaceSetup()->boardLog()->text(m_universe);
        if (arg.isEmpty())
            return all.mid(m_logFrom).trimmed();
        // log WORDS: its lines with them, whenever they were written
        QStringList with;
        for (const QString &row : all.split(QLatin1Char('\n')))
            if (row.contains(arg, Qt::CaseInsensitive))
                with << row.trimmed();
        return with.join(QStringLiteral(" // "));
    }
    if (what == QLatin1String("light"))         // the output of a light, by part of its name
    {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        QString out;
        for (const Fixture *f : doc->fixtures())
        {
            if (!out.isEmpty() || !f->name().contains(arg))
                continue;
            const QByteArray v = ua.value(int(f->universe())) != nullptr ? ua.at(int(f->universe()))->preGMValues() : QByteArray();
            QStringList n;
            for (quint32 c = 0; c < f->channels(); ++c)
                n << QString::number(uchar(v.at(int(f->address() + c))));
            out = f->name() + QStringLiteral(": ") + n.join(QLatin1Char(' '));
        }
        doc->inputOutputMap()->releaseUniverses(false);
        return out;
    }
    return QStringLiteral("(no value %1)").arg(name);
}

QString BoardBenchWalk_Test::state()
{
    QStringList t;
    t << QStringLiteral("  %1, cue %2, row %3, display %4, chip %5").arg(value(QStringLiteral("mode")), value(QStringLiteral("cue")),
             value(QStringLiteral("row")), value(QStringLiteral("display")), value(QStringLiteral("chip")));
    for (int i = 1; i <= 8; ++i)
        t << QStringLiteral("  %1  %2  motor %3  meter %4").arg(i).arg(value(QStringLiteral("strip %1").arg(i)), -24)
                 .arg(value(QStringLiteral("motor %1").arg(i)), value(QStringLiteral("meter %1").arg(i)));
    QStringList lit, blinking;
    for (auto it = keys().constBegin(); it != keys().constEnd(); ++it)
        if (const int v = m_board->notes.value(it.value(), 0); v != 0)
            (v == 1 ? blinking : lit) << it.key();
    lit.sort();
    blinking.sort();
    t << QStringLiteral("  lit: ") + lit.join(QLatin1Char(' ')) << QStringLiteral("  blinking: ") + blinking.join(QLatin1Char(' '));
    t << QStringLiteral("  footer: ") + footerNow();
    return t.join(QLatin1Char('\n'));
}

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "3600000");
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
#ifdef Q_OS_MACOS
    // One virtual bench a computer, as the others (ui/test/virtualbench).
    g_lock = ::open("/tmp/qlcconsole-virtualbench.lock", O_CREAT | O_RDWR, 0666);
    for (int waited = 0; g_lock >= 0 && ::flock(g_lock, LOCK_EX | LOCK_NB) != 0; waited += 200)
    {
        if (waited > 25 * 60 * 1000)
            return 1;
        QTest::qWait(200);
    }
#endif
    BoardBenchWalk_Test test;
    return QTest::qExec(&test, argc, argv);
}
