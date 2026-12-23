/*
  Q Light Controller Plus - qlcconsole
  xbwalk_test.cpp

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

/* bench-1218.md, "evoms: 0.7, build 6812", walked on the virtual X-Touch:
   the steps were written from reading the code and kept failing on the real
   board. Here every press goes in as the board's MIDI through CoreMIDI and
   the real MIDI plugin, and what the board is sent back is read where the
   board would read it. */

// DIAG2 (the X-Touch thread's diagnostics) reads RefineSession's private
// lookFor() and layerName(): this test program only.
#include <QtCore>
#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "refinesession.h"
#undef private
#include <QAbstractButton>
#include <algorithm>
#include <pwd.h>
#include <unistd.h>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QLineEdit>
#include <QFileDialog>
#include <QFileInfo>
#include <QProcess>
#include <QFile>
#include <QFileInfo>
#include <QListWidget>
#include <QPointer>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QRegularExpression>
#include <QtTest>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "mainbar.h"
#include "showtreeview.h"
#include "workbench.h"
#include "boardtransport.h"
#undef protected
#undef private
#include "workbenchstack.h"
#include "treecuestack.h"
#include "effectrowsboard.h"
#include "surfaceautopatch.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "showtreecontroller.h"
#include "walktiming.h"
#include "qlcfile.h"
#include "showcontrol.h"
#include "controlmap.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "mastertimer.h"
#include "universe.h"
#include "fixturegroup.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedefcache.h"
#include "qlccapability.h"
#include "qlcphysical.h"
#include "showtreemodel.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "boardcueedit.h"
#include "refinesession.h"
#include "righeads.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "programmercontroller.h"
#include "fixture.h"
#include "doc.h"

#include "../virtualbench/virtualmidi.h"
#include "xbwalk_test.h"

using namespace ShowTree;

namespace
{
const QString kXtInt = QStringLiteral("X-Touch INT");

// The X-Touch's notes in MC mode (the layout's channels less 128).
enum Note
{
    kRec1 = 0, kSolo1 = 8, kMute1 = 16, kSel1 = 24,
    kGlobal = 51, kF1 = 54, kMidi = 62, kInputs = 63, kAudioTrack = 64, kAudioInst = 65, kUser = 69,
    kShift = 70, kSave = 80, kUndo = 81, kCancel = 82, kEnter = 83, kStop = 93, kPlay = 94,
    kUp = 96, kDown = 97, kLeft = 98, kRight = 99, kZoom = 100, kTouch1 = 104
};

QString noteName(int n)
{
    static const QHash<int, QString> names = {
        { 40, "TRACK" }, { 41, "SEND" }, { 42, "PAN" }, { 43, "PLUG-IN" }, { 44, "EQ" }, { 45, "INST" },
        { 46, "BANK<" }, { 47, "BANK>" }, { 48, "CH<" }, { 49, "CH>" }, { 50, "FLIP" }, { 51, "GLOBAL" },
        { 52, "NAME" }, { 53, "SMPTE" }, { 62, "MIDI" }, { 63, "INPUTS" }, { 64, "AUDIO TRACK" },
        { 65, "AUDIO INST" }, { 66, "AUX" }, { 67, "BUSES" }, { 68, "OUTPUTS" }, { 69, "USER" },
        { 70, "SHIFT" }, { 71, "OPTION" }, { 72, "CONTROL" }, { 73, "ALT" }, { 74, "READ" }, { 75, "WRITE" },
        { 76, "TRIM" }, { 77, "TOUCH" }, { 78, "LATCH" }, { 79, "GROUP" }, { 80, "SAVE" }, { 81, "UNDO" },
        { 82, "CANCEL" }, { 83, "ENTER" }, { 84, "MARKER" }, { 85, "NUDGE" }, { 86, "CYCLE" }, { 87, "DROP" },
        { 88, "REPLACE" }, { 89, "CLICK" }, { 90, "SOLO(t)" }, { 91, "REW" }, { 92, "FF" }, { 93, "STOP" },
        { 94, "PLAY" }, { 95, "REC(t)" }, { 96, "UP" }, { 97, "DOWN" }, { 98, "LEFT" }, { 99, "RIGHT" },
        { 100, "ZOOM" }, { 101, "SCRUB" }, { 113, "SMPTE lamp" }, { 114, "BEATS lamp" } };
    if (n >= 0 && n < 8)
        return QStringLiteral("REC %1").arg(n + 1);
    if (n >= 8 && n < 16)
        return QStringLiteral("SOLO %1").arg(n - 7);
    if (n >= 16 && n < 24)
        return QStringLiteral("MUTE %1").arg(n - 15);
    if (n >= 24 && n < 32)
        return QStringLiteral("SEL %1").arg(n - 23);
    if (n >= 32 && n < 40)
        return QStringLiteral("V-Pot %1 push").arg(n - 31);
    if (n >= 54 && n < 62)
        return QStringLiteral("F%1").arg(n - 53);
    if (n >= 104 && n < 113)
        return QStringLiteral("touch %1").arg(n - 103);
    return names.value(n, QStringLiteral("note %1").arg(n));
}

QString colourName(int c)
{
    static const char *names[] = { "off", "red", "green", "yellow", "blue", "magenta", "cyan", "white" };
    QString s = QString::fromLatin1(names[c & 7]);
    if (c & 0x30)
        s += QStringLiteral(" (+0x%1)").arg(c & 0x30, 0, 16);
    return s;
}

QByteArray pitch(int strip, int v)
{
    QByteArray m(3, 0);
    m[0] = char(0xE0 | (strip & 0x0F));
    m[1] = char((v & 0x01) << 6);
    m[2] = char((v >> 1) & 0x7F);
    return m;
}

QByteArray noteOn(int note, int vel)
{
    QByteArray m(3, 0);
    m[0] = char(0x90);
    m[1] = char(note);
    m[2] = char(vel);
    return m;
}

int byteAt(const QByteArray &a, int i)
{
    return i >= 0 && i < a.size() ? int(uchar(a.at(i))) : -1;
}

/* The Passes where the app does something else (the 2026-12-20 walk on next
   a42408ab4): pinned, so the walk fails when either side changes. */
const QSet<QString> kKnownDiffs = {
    // INPUTS (Timeline mode) is dark with no Timeline open: nowhere to go.
    QStringLiteral("setup|the other mode keys stay lit (MIDI, INPUTS, AUDIO INST, USER)"),
    /* XB14 (▶ onto a layer tracked in) and XB18 (SEL on one) were pinned here
       until the X-Touch bench fixes (claude/project-thread-68t0cz) opened a
       tracked layer from the board; with them the app does what the steps say. */
    // The words are the board's chip in the footer; the message says "inside Washes...".
    QStringLiteral("xb15|the footer says \"Show Tree · Washes · lights 1-8\""),
    // The page's "0.2 · one cycle every 5 s" cut to 6 characters, the · sent as "?".
    QStringLiteral("xb20|their values below"),
    QStringLiteral("xb20|the strip's text is the page's, cut to 6"),
};

int g_lockFd = -1;
}

/****************************************************************************
 * Set up
 ****************************************************************************/

void XBWalk_Test::initTestCase()
{
    QVERIFY2(g_lockFd >= 0, "the virtual bench's lock was not taken");
    const QStringList already = VirtualMidiBench::systemSources() + VirtualMidiBench::systemDestinations();
    if (already.contains(kXtInt))
        QSKIP("a real X-Touch is connected to this computer");
    // Every port already here is a real device: never set up by the app under test.
    for (const QString &n : already)
        SurfaceAutoPatch::setDeclined(n, true);

    m_shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!m_shotDir.isEmpty())
        QDir().mkpath(m_shotDir);
    m_lcd = QByteArray(112, ' ');
    m_colours = QByteArray(8, 0);

    m_bench = new VirtualMidiBench();
    QVERIFY2(m_bench->isValid(), "CoreMIDI refused a client");
    // The real MIDI plugin, alone.
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    const QFileInfo plugin(QStringLiteral(QLC_MIDI_PLUGIN_FILE));
    QVERIFY2(plugin.exists(), QLC_MIDI_PLUGIN_FILE);
    QVERIFY(QFile::copy(plugin.absoluteFilePath(), m_pluginDir->filePath(plugin.fileName())));
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());

    // CoreMIDI's notifications come on the main run loop: pumped as Cocoa does.
    m_pump = new QTimer(this);
    connect(m_pump, &QTimer::timeout, this, []() { VirtualMidiBench::pumpRunLoop(); });
    m_pump->start(5);
    m_dialogs = new QTimer(this);
    connect(m_dialogs, &QTimer::timeout, this, &XBWalk_Test::answerDialogs);
    m_dialogs->start(40);

    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
    m_app->doc()->inputOutputMap()->loadProfiles(
        QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/")));
    connect(m_app->statusBar(), &QStatusBar::messageChanged, this, [this](const QString &text) {
        if (!text.isEmpty())
            m_footerSeen << text;
    });
    settle(100);

    // The X-Touch plugged in (MC mode): set up by itself, as on evoms.
    const QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("X-Touch"));
    QVERIFY(!ports.contains(nullptr));
    m_xt = ports.first();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    auto universeOfXt = [iom]() {
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip != nullptr && ip->plugin() != nullptr && ip->inputName() == kXtInt)
                return u;
        }
        return quint32(0xFFFFFFFF);
    };
    QTRY_VERIFY_WITH_TIMEOUT(universeOfXt() != 0xFFFFFFFF, 8000);
    m_u = universeOfXt();
    // Its connection query answered: the board says hello, as the real one does at power-on.
    settle(1500);
    QVERIFY(m_app->doc()->controlMap()->transport()->isBoard(m_u));

    makeShow();
    settle(500);
}

void XBWalk_Test::cleanupTestCase()
{
    if (m_shotDir.isEmpty() == false)
    {
        QFile f(QDir(m_shotDir).filePath(QStringLiteral("walk-summary.txt")));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.write(m_summary.join(QLatin1Char('\n')).toUtf8() + "\n");
    }
    if (m_dialogs != nullptr)
        m_dialogs->stop();
    if (m_app != nullptr)
    {
        m_app->doc()->setMode(Doc::Design);
        settle(100);
        m_app->doc()->resetModified();
    }
    if (m_bench != nullptr)
        m_bench->unplugAll();
    settle(200);
    if (m_pump != nullptr)
        m_pump->stop();
    delete m_app;
    m_app = nullptr;
    delete m_bench;
    m_bench = nullptr;
    delete m_pluginDir;
    m_pluginDir = nullptr;
}

void XBWalk_Test::init()
{
    m_unexpected.clear();
}

void XBWalk_Test::cleanup()
{
    // A step's Passes that went the other way, not pinned: the walk changed.
    QVERIFY2(m_unexpected.isEmpty(), qPrintable(m_unexpected.join(QStringLiteral("\n"))));
}

/* A small CoupDeGras-0.2: the names the steps use. RGB washes with a dimmer
   (Washes, 8 of them; AT-W-ALL, 4) and dimmers (Podium, Fronts, Ahhh). Two
   lists with the same cue numbers, 00-Preshow and Production Show (tracking):
     0.0.1 Setup:     Washes (Full, Violet), Fronts (Full)
     0.0.2 Preshow:   nothing of its own (both tracked in from 0.0.1)
     0.0.3 Announcer: AT-W-ALL (Full, the Breathe effect), Podium (Full)
     3.0.3 Music Start: two hits at the cue, Ahhh (the Ahhh lights) and Stab. */
void XBWalk_Test::makeShow()
{
    Doc *doc = m_app->doc();
    auto makeDef = [](const QString &model, bool rgb) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer(QStringLiteral("Walk"));
        def->setModel(model);
        def->setType(rgb ? QLCFixtureDef::ColorChanger : QLCFixtureDef::Dimmer);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName(rgb ? QStringLiteral("4ch") : QStringLiteral("1ch"));
        QLCFixtureHead head;
        const QList<QPair<QString, QLCChannel::PrimaryColour>> chans = rgb
            ? QList<QPair<QString, QLCChannel::PrimaryColour>>{ { "Dimmer", QLCChannel::NoColour },
                                                                { "Red", QLCChannel::Red },
                                                                { "Green", QLCChannel::Green },
                                                                { "Blue", QLCChannel::Blue } }
            : QList<QPair<QString, QLCChannel::PrimaryColour>>{ { "Dimmer", QLCChannel::NoColour } };
        for (int i = 0; i < chans.size(); ++i)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(chans.at(i).first);
            ch->setGroup(QLCChannel::Intensity);
            ch->setColour(chans.at(i).second);
            ch->setControlByte(QLCChannel::MSB);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(i));
            head.addChannel(quint32(i));
        }
        mode->insertHead(-1, head);
        def->addMode(mode);
        return def;
    };
    QLCFixtureDef *wash = makeDef(QStringLiteral("RGBD Wash"), true);
    QLCFixtureDef *dim = makeDef(QStringLiteral("Dimmer"), false);
    quint32 address = 0;
    auto add = [&](const QString &name, QLCFixtureDef *def) {
        Fixture *f = new Fixture(doc);
        f->setName(name);
        f->setFixtureDefinition(def, def->modes().first());
        f->setUniverse(0);
        f->setAddress(address);
        address += quint32(def->modes().first()->channels().size());
        doc->addFixture(f);
        return f->id();
    };
    for (int i = 0; i < 8; ++i)
        m_washes << add(QStringLiteral("Wash %1").arg(i + 1), wash);
    for (int i = 0; i < 4; ++i)
        m_atw << add(QStringLiteral("AT-W %1").arg(i + 1), wash);
    m_podium = add(QStringLiteral("Podium"), dim);
    for (int i = 0; i < 2; ++i)
        m_fronts << add(QStringLiteral("Front %1").arg(i + 1), dim);
    for (int i = 0; i < 2; ++i)
        m_ahhh << add(QStringLiteral("Ahhh %1").arg(i + 1), dim);
    auto group = [doc](const QString &name, const QList<quint32> &ids) {
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(name);
        doc->addFixtureGroup(g);
        for (quint32 id : ids)
            g->assignFixture(id);
        return g->id();
    };
    const quint32 gWashes = group(QStringLiteral("Washes"), m_washes);
    const quint32 gAtw = group(QStringLiteral("AT-W-ALL"), m_atw);
    const quint32 gPodium = group(QStringLiteral("Podium"), { m_podium });
    const quint32 gFronts = group(QStringLiteral("Fronts"), m_fronts);
    const quint32 gAhhh = group(QStringLiteral("Ahhh"), m_ahhh);

    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    doc->addPalette(full);
    m_full = full->id();
    QLCPalette *violet = new QLCPalette(QLCPalette::Color);
    violet->setName(QStringLiteral("Violet"));
    violet->setValue(QLCPalette::colorToString(QColor(120, 60, 200), QColor(Qt::black)));
    doc->addPalette(violet);
    m_violet = violet->id();
    // Breathe (resources/effectpresets/Breathe.json): the dimmer phaser, a slow sine.
    doc->effectScriptRunner()->cache()->addDirectory(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    QLCPalette *breathe = new QLCPalette(QLCPalette::Effect, doc);
    breathe->setName(QStringLiteral("Breathe"));
    breathe->setScriptPath(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + "effectscripts/dimmer-phaser.js");
    breathe->setEffectParamValues({ { "waveform", 0 }, { "rate", 0.2 }, { "minDim", 0.05 }, { "maxDim", 1.0 },
                                    { "spread", 0 } });
    doc->addPalette(breathe);
    m_breathe = breathe->id();

    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("CoupDeGras"), Numbering::ShowPartIteration);
    m_preList = st->addCueList(prod, QStringLiteral("00-Preshow"));
    st->addCueNumbered(m_preList, QStringLiteral("0.0.1"), QStringLiteral("House"));
    st->addCueNumbered(m_preList, QStringLiteral("0.0.2"), QStringLiteral("Walk-in"));
    st->addCueNumbered(m_preList, QStringLiteral("0.0.3"), QStringLiteral("Clear"));
    m_prodList = st->addCueList(prod, QStringLiteral("Production Show"));
    m_setup = st->addCueNumbered(m_prodList, QStringLiteral("0.0.1"), QStringLiteral("Setup"));
    m_preshow = st->addCueNumbered(m_prodList, QStringLiteral("0.0.2"), QStringLiteral("Preshow"));
    m_announcer = st->addCueNumbered(m_prodList, QStringLiteral("0.0.3"), QStringLiteral("Announcer"));
    st->addCueNumbered(m_prodList, QStringLiteral("1.0.1"), QStringLiteral("Overture"));
    m_musicStart = st->addCueNumbered(m_prodList, QStringLiteral("3.0.3"), QStringLiteral("Music Start"));
    QVERIFY(m_setup != invalidId() && m_preshow != invalidId() && m_announcer != invalidId()
            && m_musicStart != invalidId());
    st->setMainList(m_prodList);
    st->setCurrentProduction(prod);

    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    auto layer = [st, view](quint32 cue, quint32 g, const QString &name, const QList<quint32> &palettes) {
        Target t;
        t.groups << g;
        const quint32 id = st->addLayer(cue, t, name);
        if (id != invalidId())
            view->dropPalettes(cue, id, palettes);
        return id;
    };
    QVERIFY(layer(m_setup, gWashes, QStringLiteral("Washes"), { m_full, m_violet }) != invalidId());
    QVERIFY(layer(m_setup, gFronts, QStringLiteral("Fronts"), { m_full }) != invalidId());
    QVERIFY(layer(m_announcer, gAtw, QStringLiteral("AT-W-ALL"), { m_full, m_breathe }) != invalidId());
    QVERIFY(layer(m_announcer, gPodium, QStringLiteral("Podium"), { m_full }) != invalidId());
    QVERIFY(layer(m_musicStart, gFronts, QStringLiteral("Fronts"), { m_full }) != invalidId());
    // The two hits of 3.0.3.
    m_hitAhhh = st->addHit(HitScope::Cue, m_musicStart, QStringLiteral("Ahhh"));
    m_hitStab = st->addHit(HitScope::Cue, m_musicStart, QStringLiteral("Stab"));
    QVERIFY(m_hitAhhh != invalidId() && m_hitStab != invalidId());
    QVERIFY(layer(m_hitAhhh, gAhhh, QStringLiteral("Ahhh"), { m_full }) != invalidId());
    QVERIFY(layer(m_hitStab, gPodium, QStringLiteral("Stab"), { m_full }) != invalidId());
    settle(300);
}

/****************************************************************************
 * The board
 ****************************************************************************/

void XBWalk_Test::hold(int note, bool down)
{
    QVERIFY(m_xt->send(noteOn(note, down ? 127 : 0)));
    settle(down ? 80 : 250);
}

void XBWalk_Test::press(const QString &label, int note)
{
    QVERIFY(m_xt->send(noteOn(note, 127)));
    settle(60);
    QVERIFY(m_xt->send(noteOn(note, 0)));
    settle(300);
    shot(label, QStringLiteral("pressed %1 (note %2)").arg(noteName(note)).arg(note));
}

void XBWalk_Test::touch(int strip, bool on)
{
    QVERIFY(m_xt->send(noteOn(kTouch1 + strip, on ? 127 : 0)));
    settle(40);
}

void XBWalk_Test::fader(int strip, int value)
{
    static QString lastStep;
    static int timed = 0;
    if (lastStep != m_step)
    {
        lastStep = m_step;
        timed = 0;
    }
    const bool time = qlcWalkTimingOn() && timed < 4;
    if (time)
    {
        qlcWalkTimes(true);
        m_longestMs = 0;
    }
    const qint64 inputBefore = qlcWalkLastInputAt();
    QElapsedTimer t;
    t.start();
    QVERIFY(m_xt->send(pitch(strip, qBound(0, value, 255))));
    settle(30);
    if (time)
    {
        ++timed;
        timingLine(QStringLiteral("fader %1 to %2").arg(strip + 1).arg(value), t.elapsed(), inputBefore);
    }
}

void XBWalk_Test::slowFader(const QString &label, int strip, int by, int step, const std::function<void(int)> &each)
{
    readBoard();
    const int from = qMax(0, motor(strip));
    const int to = qBound(0, from + by, 255);
    touch(strip, true);
    const int dir = to >= from ? 1 : -1;
    int at = from;
    fader(strip, at);
    settle(100);
    shot(label + QStringLiteral("-first"),
         QStringLiteral("touched fader %1, at its motor's place %2").arg(strip + 1).arg(from));
    while (at != to)
    {
        at = dir > 0 ? qMin(to, at + step) : qMax(to, at - step);
        fader(strip, at);
        if (each)
            each(at);
    }
    settle(200);
    shot(label + QStringLiteral("-moved"),
         QStringLiteral("fader %1 moved slowly %2 -> %3, still touched").arg(strip + 1).arg(from).arg(to));
    touch(strip, false);
    settle(300);
    shot(label + QStringLiteral("-letgo"), QStringLiteral("fader %1 let go of at %2").arg(strip + 1).arg(to));
}

void XBWalk_Test::jog(int clicks)
{
    // Mackie's jog: 1 a click clockwise, 65 counter-clockwise.
    for (int i = 0; i < qAbs(clicks); ++i)
    {
        QByteArray m(3, 0);
        m[0] = char(0xB0);
        m[1] = char(60);
        m[2] = char(clicks > 0 ? 0x01 : 0x41);
        QVERIFY(m_xt->send(m));
        settle(60);
    }
    settle(300);
    shot(QStringLiteral("jog"), QStringLiteral("jog wheel %1 click(s) %2").arg(qAbs(clicks))
                                     .arg(clicks > 0 ? QStringLiteral("clockwise") : QStringLiteral("counter-clockwise")));
}

void XBWalk_Test::readBoard()
{
    const QList<QByteArray> all = m_xt->received();
    for (int i = m_consumed; i < all.size(); ++i)
    {
        const QByteArray &m = all.at(i);
        if (m.isEmpty())
            continue;
        const uchar s = uchar(m.at(0));
        if (s == 0xF0)
        {
            if (m.size() > 8 && m.startsWith(QByteArray::fromHex("F000006614")) && uchar(m.at(5)) == 0x12)
            {
                const int off = uchar(m.at(6));
                for (int k = 7; k < m.size() - 1 && off + k - 7 < m_lcd.size(); ++k)
                    m_lcd[off + k - 7] = m.at(k);
            }
            else if (m.startsWith(QByteArray::fromHex("F000006614")) && m.size() >= 15 && uchar(m.at(5)) == 0x72)
                m_colours = m.mid(6, 8);
            continue;
        }
        if (m.size() < 3)
            continue;
        const int d1 = uchar(m.at(1)), d2 = uchar(m.at(2));
        switch (s & 0xF0)
        {
            case 0x90: m_notes.insert(d1, d2); break;
            case 0x80: m_notes.insert(d1, 0); break;
            case 0xB0: m_cc.insert(d1, d2); break;
            case 0xE0: m_faders.insert(s & 0x0F, (d2 << 1) | ((d1 >> 6) & 0x01)); break;
            default: break;
        }
    }
    m_consumed = int(all.size());
}

QString XBWalk_Test::display() const
{
    auto ch = [this](int cc) {
        if (!m_cc.contains(cc))
            return QChar(QLatin1Char('?'));
        const int code = m_cc.value(cc) & 0x3F;
        return code < 0x20 ? QChar(0x40 + code) : QChar(code);
    };
    return QString(ch(75)) + ch(74);
}

QString XBWalk_Test::stripName(int strip) const
{
    return QString::fromLatin1(m_lcd.mid(strip * 7, 7)).trimmed();
}

/* For the X-Touch thread (SK2/SK3, 12-23): what the board thinks at the
   moment the walk reads a strip's lower line after a V-Pot turn. */
void XBWalk_Test::sk2Diag(const QString &tag, int vpotIndex, int stripRead, int sentBefore, qint64 msSinceFirstClick)
{
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    static const char *levels[] = { "Cue", "Layer", "Colour", "Effect" };
    const qint64 now = bt->m_clock ? bt->m_clock() : QDateTime::currentMSecsSinceEpoch();
    QStringList t;
    t << QStringLiteral("level %1 (%2), vpotFamily %3, clock %4, kVPotShowMs %5")
             .arg(QString::fromLatin1(levels[qBound(0, int(bt->level(m_u)), 3)])).arg(int(bt->level(m_u)))
             .arg(int(bt->vpotFamily(m_u))).arg(bt->m_clock ? QStringLiteral("the test's") : QStringLiteral("real"))
             .arg(BoardTransport::kVPotShowMs);
    t << QStringLiteral("the walk turned V-Pot %1 (CC %2, index %3); it reads strip %4 (index %5, LCD offset %6)")
             .arg(vpotIndex + 1).arg(16 + vpotIndex).arg(vpotIndex).arg(stripRead + 1).arg(stripRead).arg(56 + stripRead * 7);
    t << QStringLiteral("stripFixture: strip read %1 -> %2; V-Pot's strip %3 -> %4")
             .arg(stripRead).arg(bt->stripFixture(m_u, stripRead)).arg(vpotIndex).arg(bt->stripFixture(m_u, vpotIndex));
    t << QStringLiteral("m_layerOffset.value(u) %1 (contains %2); u %3")
             .arg(bt->m_layerOffset.value(m_u, 0)).arg(bt->m_layerOffset.contains(m_u)).arg(m_u);
    QStringList keys;
    for (auto it = bt->m_vpotShownAt.constBegin(); it != bt->m_vpotShownAt.constEnd(); ++it)
        keys << QStringLiteral("key %1 (u %2, at %3): age %4 ms").arg(it.key()).arg(quint32(it.key() >> 32))
                    .arg(quint32(it.key() & 0xFFFFFFFF)).arg(now - it.value());
    t << QStringLiteral("m_vpotShownAt (%1): %2").arg(keys.size()).arg(keys.isEmpty() ? QStringLiteral("empty") : keys.join(QStringLiteral("; ")));
    for (int s : { stripRead, vpotIndex })
        t << QStringLiteral("strip index %1: vpotPartShown %2, vpotPartText \"%3\", vpotPart %4")
                 .arg(s).arg(bt->vpotPartShown(m_u, s)).arg(bt->vpotPartText(m_u, s)).arg(bt->vpotPart(m_u, s));
    QStringList levelsNow;
    bt->fixtureNames(m_u, &levelsNow);
    t << QStringLiteral("fixtureNames' lower lines now: [%1]").arg(levelsNow.join(QLatin1Char('|')));
    // The LCD SysEx the board was sent that covers that strip's lower line.
    const QList<QByteArray> all = m_xt->received();
    const int lo = 56 + stripRead * 7, hi = lo + 7;
    int last = -1, sinceTurn = 0;
    for (int i = 0; i < all.size(); ++i)
    {
        const QByteArray &m = all.at(i);
        if (m.size() > 8 && m.startsWith(QByteArray::fromHex("F000006614")) && uchar(m.at(5)) == 0x12)
        {
            const int off = uchar(m.at(6)), end = off + int(m.size()) - 8;
            if (off < hi && end > lo)
            {
                last = i;
                if (sentBefore >= 0 && i >= sentBefore)
                    ++sinceTurn;
            }
        }
    }
    if (last >= 0)
    {
        const QByteArray &m = all.at(last);
        const int off = uchar(m.at(6));
        const QByteArray txt = m.mid(7, m.size() - 8);
        t << QStringLiteral("last LCD SysEx over offsets %1-%2: message %3 of %4 the board got (%5 since the first click; %6 such over this strip since it), offset %7, %8 chars, this strip's part \"%9\"")
                 .arg(lo).arg(hi - 1).arg(last + 1).arg(all.size())
                 .arg(sentBefore >= 0 ? QString::number(int(all.size()) - sentBefore) : QStringLiteral("?"))
                 .arg(sentBefore >= 0 ? QString::number(sinceTurn) : QStringLiteral("?"))
                 .arg(off).arg(txt.size())
                 .arg(QString::fromLatin1(txt.mid(qMax(0, lo - off), 7)));
    }
    else
        t << QStringLiteral("no LCD SysEx over offsets %1-%2 yet").arg(lo).arg(hi - 1);
    t << QStringLiteral("the read was %1 ms after the first click (no timestamps on the board's messages)")
             .arg(msSinceFirstClick >= 0 ? QString::number(msSinceFirstClick) : QStringLiteral("?"));
    for (const QString &line : t)
        m_summary << QStringLiteral("%1 DIAGSK %2").arg(tag, line);
}

QString XBWalk_Test::stripLower(int strip) const
{
    return QString::fromLatin1(m_lcd.mid(56 + strip * 7, 7)).trimmed();
}

int XBWalk_Test::stripColour(int strip) const
{
    return strip < m_colours.size() ? uchar(m_colours.at(strip)) : 0;
}

QString XBWalk_Test::boardText() const
{
    QStringList out;
    out << QStringLiteral("display: %1").arg(display());
    QStringList lit, blink;
    QList<int> notes = m_notes.keys();
    std::sort(notes.begin(), notes.end());
    for (int n : notes)
    {
        const int v = m_notes.value(n);
        if (v == 0 || (n >= 104 && n < 113))
            continue;
        (v == 1 ? blink : lit) << (v == 1 || v == 127 ? noteName(n) : QStringLiteral("%1(%2)").arg(noteName(n)).arg(v));
    }
    out << QStringLiteral("lamps blinking: %1").arg(blink.isEmpty() ? QStringLiteral("-") : blink.join(QStringLiteral(", ")));
    out << QStringLiteral("lamps lit: %1").arg(lit.isEmpty() ? QStringLiteral("-") : lit.join(QStringLiteral(", ")));
    QStringList arrows;
    for (int n : { kUp, kDown, kLeft, kRight })
        arrows << QStringLiteral("%1 %2").arg(noteName(n), lamp(n) == 127 ? QStringLiteral("lit")
                                                              : lamp(n) == 1 ? QStringLiteral("blinking")
                                                                              : QStringLiteral("dark"));
    out << QStringLiteral("arrows: %1").arg(arrows.join(QStringLiteral(", ")));
    out << QStringLiteral("strips (upper | lower | colour | motor):");
    for (int i = 0; i < 8; ++i)
        out << QStringLiteral("  %1  [%2] [%3] %4  motor %5")
                   .arg(i + 1).arg(stripName(i), -6).arg(stripLower(i), -6).arg(colourName(stripColour(i)), -8)
                   .arg(motor(i));
    out << QStringLiteral("  master motor %1").arg(motor(8));
    return out.join(QLatin1Char('\n'));
}

QByteArray XBWalk_Test::dmx() const
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    const QByteArray v = ua.isEmpty() ? QByteArray() : ua.first()->preGMValues();
    iom->releaseUniverses(false);
    return v;
}

QString XBWalk_Test::dmxText() const
{
    const QByteArray v = dmx();
    auto at = [&v](int a) { return a < v.size() ? int(uchar(v.at(a))) : -1; };
    QStringList out;
    QStringList w;
    for (int i = 0; i < 8; ++i)
        w << QStringLiteral("W%1 %2/%3/%4/%5").arg(i + 1).arg(at(i * 4)).arg(at(i * 4 + 1)).arg(at(i * 4 + 2)).arg(at(i * 4 + 3));
    out << QStringLiteral("dmx Washes (dim/R/G/B): %1").arg(w.join(QStringLiteral("  ")));
    w.clear();
    for (int i = 0; i < 4; ++i)
        w << QStringLiteral("A%1 %2/%3/%4/%5").arg(i + 1).arg(at(32 + i * 4)).arg(at(33 + i * 4)).arg(at(34 + i * 4)).arg(at(35 + i * 4));
    out << QStringLiteral("dmx AT-W (dim/R/G/B): %1").arg(w.join(QStringLiteral("  ")));
    out << QStringLiteral("dmx Podium %1  Fronts %2 %3  Ahhh %4 %5").arg(at(48)).arg(at(49)).arg(at(50)).arg(at(51)).arg(at(52));
    return out.join(QLatin1Char('\n'));
}

/****************************************************************************
 * The screen
 ****************************************************************************/

QString XBWalk_Test::cueText(quint32 cueId) const
{
    ShowTreeController *st = m_app->doc()->showTree();
    const CueList *list = st->listOfCue(cueId);
    const Cue *c = st->cue(cueId);
    if (list == nullptr || c == nullptr)
        return QStringLiteral("(none)");
    return QStringLiteral("%1 %2 [%3]").arg(st->cueNumber(*list, list->indexOf(cueId)), c->name, list->name);
}

QString XBWalk_Test::editedCueText() const
{
    return cueText(m_app->doc()->showTree()->editedCue());
}

QString XBWalk_Test::treeSelection() const
{
    ShowTreeView *v = ShowTreeView::instance();
    if (v == nullptr || v->tree() == nullptr)
        return QStringLiteral("(no Show Tree)");
    QStringList sel;
    for (QTreeWidgetItem *it : v->tree()->selectedItems())
        sel << (it->parent() != nullptr ? it->parent()->text(0) + QStringLiteral(" > ") : QString()) + it->text(0);
    quint32 cue = invalidId();
    const QList<quint32> layers = v->selectedLayers(&cue);
    QStringList ln;
    for (quint32 l : layers)
        ln << m_app->doc()->controlMap()->transport()->layerName(l, cue);
    QTreeWidgetItem *cur = v->tree()->currentItem();
    return QStringLiteral("current \"%1\"; selected [%2]; selected layers [%3]")
        .arg(cur != nullptr ? cur->text(0) : QString(), sel.join(QStringLiteral(" | ")), ln.join(QStringLiteral(", ")));
}

QString XBWalk_Test::workbenchText() const
{
    ShowTreeView *v = ShowTreeView::instance();
    Workbench *b = v != nullptr ? v->dockedWorkbench() : nullptr;
    if (b == nullptr)
        return QStringLiteral("not docked");
    QStringList rows;
    if (b->stack() != nullptr)
        for (const WorkbenchStack::Layer &l : b->stack()->layers())
            rows << l.label;
    return QStringLiteral("docked, \"%1\", rows [%2], row selected %3%4")
        .arg(b->stack() != nullptr ? b->stack()->title() : QStringLiteral("(empty)"), rows.join(QStringLiteral(", ")))
        .arg(b->boardSelectedLayer() + 1)
        .arg(b->boardSelectedLayer() >= 0 && b->boardSelectedLayer() < rows.size()
                 ? QStringLiteral(" (%1)").arg(rows.at(b->boardSelectedLayer())) : QString());
}

bool XBWalk_Test::clickCue(quint32 cueId)
{
    ShowTreeView *v = ShowTreeView::instance();
    m_app->m_tab->setCurrentWidget(v);
    settle(100);
    QTreeWidgetItem *item = v->findItem(cueId, invalidId());
    if (item == nullptr)
        return false;
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    v->tree()->scrollToItem(item);
    settle(50);
    const QRect r = v->tree()->visualItemRect(item);
    if (!r.isValid())
        return false;
    QTest::mouseClick(v->tree()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    settle(400);
    return true;
}

bool XBWalk_Test::openInWorkbenchFromMenu(quint32 cueId)
{
    ShowTreeView *v = ShowTreeView::instance();
    QTreeWidgetItem *item = v->findItem(cueId, invalidId());
    if (item == nullptr)
        return false;
    QMenu menu;
    v->fillTreeMenu(&menu, item);
    QAction *open = nullptr;
    for (QAction *a : menu.findChildren<QAction *>())
        if (a->text() == QLatin1String("Open in Workbench") && a->isEnabled())
            open = a;
    if (open == nullptr)
        return false;
    open->trigger();
    settle(400);
    return true;
}

void XBWalk_Test::answerDialogs()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr)
        return;
    QString text = w->windowTitle();
    if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
        text += QStringLiteral(": ") + mb->text();
    m_dialogSeen << QStringLiteral("%1 \"%2\"").arg(QString::fromLatin1(w->metaObject()->className()), text);
    m_allDialogs << text;
    if (!m_shotDir.isEmpty())
        w->grab().save(QDir(m_shotDir).filePath(QStringLiteral("%1-%2-dialog.png")
                                                    .arg(m_step).arg(m_shotNo + 1, 2, 10, QLatin1Char('0'))));
    qInfo().noquote() << "[XBWalk] a box came up:" << text;
    if (w->objectName() == QLatin1String("leaveOperateBox"))
    {
        QPushButton *b = w->findChild<QPushButton *>(m_leaveOperateGo ? QStringLiteral("goToDesign")
                                                                       : QStringLiteral("stayInOperate"));
        if (b != nullptr)
        {
            b->click();
            return;
        }
    }
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}

/****************************************************************************
 * The record
 ****************************************************************************/

void XBWalk_Test::beginStep(const QString &step)
{
    m_step = step;
    m_shotNo = 0;
    m_footerSeen.clear();
    m_dialogSeen.clear();
    m_checks.clear();
    m_summary << QString() << QStringLiteral("== %1").arg(step);
    qInfo().noquote() << "[XBWalk] ==" << step;
}

void XBWalk_Test::check(const QString &pass, bool ok, const QString &detail, bool knownDiff)
{
    knownDiff = knownDiff || kKnownDiffs.contains(m_step + QLatin1Char('|') + pass);
    QString line;
    if (ok)
        line = QStringLiteral("MATCH  %1").arg(pass);
    else
        line = QStringLiteral("DIFF   %1 -- the app: %2").arg(pass, detail);
    if (knownDiff && ok)
        m_unexpected << QStringLiteral("%1: pinned as a difference, but now the app does it: %2").arg(m_step, pass);
    else if (!knownDiff && !ok)
        m_unexpected << QStringLiteral("%1: %2 -- %3").arg(m_step, pass, detail);
    m_checks << line;
    m_summary << QStringLiteral("%1 %2").arg(m_step, line);
    qInfo().noquote() << "[XBWalk]" << m_step << line;
}

void XBWalk_Test::shot(const QString &label, const QString &what)
{
    settle(50);
    readBoard();
    ++m_shotNo;
    const QString name = QStringLiteral("%1-%2-%3").arg(m_step).arg(m_shotNo, 2, 10, QLatin1Char('0')).arg(label);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    static const char *modes[] = { "Cues", "Timeline", "ShowTree", "Build", "Speed" };
    static const char *levels[] = { "Cue", "Layer", "Colour", "Effect" };
    QStringList t;
    t << name << QStringLiteral("did: %1").arg(what.isEmpty() ? label : what);
    t << QStringLiteral("app mode: %1; board mode %2, level %3")
             .arg(m_app->doc()->mode() == Doc::Design ? QStringLiteral("Design") : QStringLiteral("Operate"))
             .arg(QString::fromLatin1(modes[qBound(0, int(bt->mode(m_u)), 4)]))
             .arg(QString::fromLatin1(levels[qBound(0, int(bt->level(m_u)), 3)]));
    t << boardText();
    t << QStringLiteral("footer now: \"%1\"").arg(m_app->statusBar()->currentMessage());
    t << QStringLiteral("footer since the last press: %1")
             .arg(m_footerSeen.isEmpty() ? QStringLiteral("-") : QStringLiteral("\"") + m_footerSeen.join(QStringLiteral("\" / \"")) + QStringLiteral("\""));
    t << QStringLiteral("board chip: \"%1\"").arg(bt->chipText(m_u));
    for (QToolButton *b : m_app->statusBar()->findChildren<QToolButton *>())
        if (b->isVisible() && b->text().contains(QStringLiteral("X-Touch")))
            t << QStringLiteral("footer chip on screen: \"%1\", its tooltip \"%2\"").arg(b->text(), b->toolTip());
    t << QStringLiteral("edited cue: %1").arg(editedCueText());
    t << QStringLiteral("show tree: %1").arg(treeSelection());
    t << QStringLiteral("workbench: %1").arg(workbenchText());
    t << dmxText();
    if (!m_dialogSeen.isEmpty())
        t << QStringLiteral("boxes: %1").arg(m_dialogSeen.join(QStringLiteral(" / ")));
    t << QStringLiteral("board log (last lines):");
    const QStringList log = m_app->doc()->surfaceSetup()->boardLog()->text(m_u).split(QLatin1Char('\n'));
    for (const QString &l : log.mid(qMax(0, int(log.size()) - 4)))
        t << QStringLiteral("  ") + l;
    // The checks made since the last shot belong to the shot before: written there.
    m_summary << QStringLiteral("%1   shot %2").arg(m_step, name);
    if (!m_shotDir.isEmpty())
    {
        const QDir d(m_shotDir);
        m_app->grab().save(d.filePath(name + QStringLiteral(".png")));
        QFile f(d.filePath(name + QStringLiteral(".txt")));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.write(t.join(QLatin1Char('\n')).toUtf8() + "\n");
    }
    qInfo().noquote() << "[XBWalk] shot" << name << "| display" << display() << "| strips"
                      << QStringList({ stripName(0), stripName(1), stripName(2), stripName(3) }).join(QLatin1Char('|'))
                      << "| footer" << m_app->statusBar()->currentMessage();
    m_footerSeen.clear();
    m_dialogSeen.clear();
}

void XBWalk_Test::settle(int ms)
{
    // WALK-ONLY timing: each part of the settle, timed (the longest is said per press).
    auto timed = [this](const char *what, const std::function<void()> &f) {
        QElapsedTimer t;
        t.start();
        f();
        const qint64 e = t.elapsed();
        if (e > m_longestMs)
        {
            m_longestMs = e;
            m_longestWhat = QString::fromLatin1(what);
        }
    };
    for (int i = 0; i < 3; ++i)
    {
        timed("pumpRunLoop (CoreMIDI in)", []() { VirtualMidiBench::pumpRunLoop(); });
        timed("sendPostedEvents", []() { QCoreApplication::sendPostedEvents(); });
        timed("processEvents", []() { QCoreApplication::processEvents(); });
    }
    if (ms > 0)
        timed("qWait", [ms]() { QTest::qWait(ms); });
}

quint32 XBWalk_Test::layerNamed(quint32 cueId, const QString &name) const
{
    ShowTreeController *st = m_app->doc()->showTree();
    ResolvedCue rc;
    if (!st->resolvedCue(cueId, &rc))
        return invalidId();
    for (const ResolvedLayer &rl : rc.layers)
        if (rl.name == name || (rl.name.isEmpty() && st->targetLabel(rl.target) == name))
            return rl.layerId;
    return invalidId();
}

/****************************************************************************
 * The steps
 ****************************************************************************/

/* "Set up once": the show and the Show Tree tab, in Design; AUDIO TRACKS is
   Show Tree mode, AUDIO INST Build mode, the one you are in blinks and the
   others stay lit; the arrows work and light only in those two modes. */
void XBWalk_Test::setUpOnce()
{
    beginStep(QStringLiteral("setup"));
    ShowTreeView *v = ShowTreeView::instance();
    m_app->m_tab->setCurrentWidget(v);
    settle(300);
    shot(QStringLiteral("opened"), QStringLiteral("the show open, the Show Tree tab, Design; the X-Touch plugged in"));
    check(QStringLiteral("Design"), m_app->doc()->mode() == Doc::Design);
    check(QStringLiteral("in Cues mode the arrows are dark"),
          lamp(kUp) == 0 && lamp(kDown) == 0 && lamp(kLeft) == 0 && lamp(kRight) == 0,
          QStringLiteral("up %1 down %2 left %3 right %4").arg(lamp(kUp)).arg(lamp(kDown)).arg(lamp(kLeft)).arg(lamp(kRight)));

    press(QStringLiteral("audiotracks"), kAudioTrack);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    check(QStringLiteral("AUDIO TRACKS is Show Tree mode"), bt->mode(m_u) == BoardTransport::ShowTree,
          QStringLiteral("mode %1").arg(int(bt->mode(m_u))));
    check(QStringLiteral("AUDIO TRACK blinks"), lamp(kAudioTrack) == 1, QStringLiteral("velocity %1").arg(lamp(kAudioTrack)));
    check(QStringLiteral("the other mode keys stay lit (MIDI, INPUTS, AUDIO INST, USER)"),
          lamp(kMidi) == 127 && lamp(kInputs) == 127 && lamp(kAudioInst) == 127 && lamp(kUser) == 127,
          QStringLiteral("MIDI %1 INPUTS %2 AUDIO INST %3 USER %4").arg(lamp(kMidi)).arg(lamp(kInputs))
              .arg(lamp(kAudioInst)).arg(lamp(kUser)));
    check(QStringLiteral("the display says ST"), display() == QLatin1String("ST"), display());

    press(QStringLiteral("audioinst"), kAudioInst);
    check(QStringLiteral("AUDIO INST is Build mode"), bt->mode(m_u) == BoardTransport::Build);
    check(QStringLiteral("AUDIO INST blinks, AUDIO TRACK lit"), lamp(kAudioInst) == 1 && lamp(kAudioTrack) == 127,
          QStringLiteral("AUDIO INST %1 AUDIO TRACK %2").arg(lamp(kAudioInst)).arg(lamp(kAudioTrack)));
    check(QStringLiteral("the display says BU"), display() == QLatin1String("BU"), display());

    press(QStringLiteral("midi"), kMidi);
    check(QStringLiteral("MIDI: back to Cues, arrows dark"),
          bt->mode(m_u) == BoardTransport::Cues && lamp(kUp) == 0 && lamp(kDown) == 0 && lamp(kLeft) == 0 && lamp(kRight) == 0,
          QStringLiteral("mode %1, up %2 down %3 left %4 right %5").arg(int(bt->mode(m_u))).arg(lamp(kUp))
              .arg(lamp(kDown)).arg(lamp(kLeft)).arg(lamp(kRight)));
    press(QStringLiteral("right-in-cues"), kRight);
    check(QStringLiteral("an arrow in Cues does nothing"), bt->mode(m_u) == BoardTransport::Cues);
}

/* XB14: AUDIO TRACKS, click 0.0.3 Announcer; RIGHT three times, LEFT once:
   each press opens the next (previous) layer, its SEL blinks, the Show Tree
   highlights the same layer. */
void XBWalk_Test::xb14StepThroughLayers()
{
    beginStep(QStringLiteral("xb14"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    press(QStringLiteral("audiotracks"), kAudioTrack);
    QVERIFY(clickCue(m_announcer));
    shot(QStringLiteral("click-announcer"), QStringLiteral("clicked 0.0.3 Announcer in the Show Tree"));
    check(QStringLiteral("the edited cue is 0.0.3 Announcer"), bt->editCue() == m_announcer, editedCueText());
    QStringList layerOrder;
    for (quint32 l : bt->editLayers())
        layerOrder << bt->layerName(l);
    qInfo().noquote() << "[XBWalk] 0.0.3's layers on the strips:" << layerOrder.join(QStringLiteral(", "));
    check(QStringLiteral("the strips name the cue's layers"),
          stripName(0) == layerOrder.value(0).left(6) && stripName(1) == layerOrder.value(1).left(6),
          QStringLiteral("strips [%1|%2|%3|%4], layers [%5]").arg(stripName(0), stripName(1), stripName(2), stripName(3),
                                                                  layerOrder.join(QStringLiteral(", "))));
    const QList<int> expect = { 0, 1, 2, 1 };
    for (int i = 0; i < 4; ++i)
    {
        const bool right = i < 3;
        press(right ? QStringLiteral("right") : QStringLiteral("left"), right ? kRight : kLeft);
        const int at = expect.at(i);
        const quint32 want = bt->editLayers().value(at, invalidId());
        quint32 cue = invalidId();
        const QList<quint32> sel = ShowTreeView::instance()->selectedLayers(&cue);
        const quint32 open = bt->m_edit.openLayerId ? bt->m_edit.openLayerId() : invalidId();
        const QString wantName = bt->layerName(want);
        check(QStringLiteral("%1 %2: layer %3 (%4) opened").arg(right ? QStringLiteral("RIGHT") : QStringLiteral("LEFT")).arg(i + 1).arg(at + 1).arg(wantName),
              open == want, QStringLiteral("open layer %1").arg(bt->layerName(open)));
        check(QStringLiteral("%1 %2: SEL %3 blinks, the other SELs do not").arg(right ? QStringLiteral("RIGHT") : QStringLiteral("LEFT")).arg(i + 1).arg(at + 1),
              lamp(kSel1 + at) == 1 && [this, at]() { for (int s = 0; s < 8; ++s) if (s != at && lamp(kSel1 + s) == 1) return false; return true; }(),
              QStringLiteral("SEL lamps %1 %2 %3 %4").arg(lamp(kSel1)).arg(lamp(kSel1 + 1)).arg(lamp(kSel1 + 2)).arg(lamp(kSel1 + 3)));
        check(QStringLiteral("%1 %2: the Show Tree highlights %3").arg(right ? QStringLiteral("RIGHT") : QStringLiteral("LEFT")).arg(i + 1).arg(wantName),
              (sel.size() == 1 && sel.first() == want) || [&]() {
                  /* A layer tracked in from an earlier cue is its own row,
                     "⤳ Washes", not one of this cue's layers: the tree shows
                     it selected though selectedLayers() is empty. */
                  const QList<QTreeWidgetItem *> items = ShowTreeView::instance()->tree()->selectedItems();
                  return items.size() == 1 && items.first()->text(0).endsWith(wantName)
                         && items.first()->text(0).startsWith(QStringLiteral("⤳"));
              }(),
              treeSelection());
    }
}

/* XB15: AUDIO TRACKS; click 0.0.1 Setup, SEL under Washes (strip 1): DOWN
   lights. DOWN: LY, the 8 Washes lights' names, footer "Show Tree · Washes
   · lights 1-8". */
void XBWalk_Test::xb15GoIntoALayer()
{
    beginStep(QStringLiteral("xb15"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(clickCue(m_setup));
    shot(QStringLiteral("click-setup"), QStringLiteral("clicked 0.0.1 Setup in the Show Tree"));
    check(QStringLiteral("the edited cue is 0.0.1 Setup"), bt->editCue() == m_setup, editedCueText());
    check(QStringLiteral("strip 1 is Washes"), stripName(0) == QLatin1String("Washes"), stripName(0));
    press(QStringLiteral("sel1"), kSel1);
    check(QStringLiteral("SEL 1 opened Washes"), (bt->m_edit.openLayerId ? bt->m_edit.openLayerId() : invalidId())
                                                   == layerNamed(m_setup, QStringLiteral("Washes")), treeSelection());
    check(QStringLiteral("the DOWN arrow lights"), lamp(kDown) == 127, QStringLiteral("DOWN velocity %1").arg(lamp(kDown)));
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("the display shows LY"), display() == QLatin1String("LY"), display());
    QStringList names, want;
    for (int i = 0; i < 8; ++i)
    {
        names << stripName(i);
        want << QStringLiteral("Wash %1").arg(i + 1).left(6);
    }
    check(QStringLiteral("the strips name the 8 Washes lights, one a fader"), names == want,
          names.join(QStringLiteral("|")));
    const QString footer = m_app->statusBar()->currentMessage();
    const QString chip = bt->chipText(m_u);
    QString onScreen;
    for (QToolButton *b : m_app->statusBar()->findChildren<QToolButton *>())
        if (b->isVisible() && b->text().contains(QStringLiteral("X-Touch")))
            onScreen += QStringLiteral("[%1 / tip: %2]").arg(b->text(), b->toolTip());
    check(QStringLiteral("the footer says \"Show Tree · Washes · lights 1-8\""),
          footer.contains(QStringLiteral("Show Tree · Washes · lights 1-8")),
          QStringLiteral("footer \"%1\"; the board's chip \"%2\"").arg(footer, chip));
    check(QStringLiteral("the board's chip text is \"X-Touch: Show Tree · Washes · lights 1-8\""),
          chip == QStringLiteral("X-Touch: Show Tree · Washes · lights 1-8"), chip);
    qInfo().noquote() << "[XBWalk] xb15 the X-Touch chip on screen:" << onScreen;
    m_summary << QStringLiteral("xb15   the X-Touch chip on screen: %1").arg(onScreen);
}

/* XB16: fader 1 moved slowly: once at the light's level the strip turns
   green with a star, only that light changes; ENTER: white, kept; moved
   again and CANCEL: back to the kept level. */
void XBWalk_Test::xb16RideOneLightAndKeepIt()
{
    beginStep(QStringLiteral("xb16"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    check(QStringLiteral("still inside Washes (LY)"), display() == QLatin1String("LY"), display());
    const QByteArray before = dmx();
    slowFader(QStringLiteral("fader1"), 0, -90);
    const QByteArray after = dmx();
    check(QStringLiteral("strip 1 turns green"), stripColour(0) == 2, colourName(stripColour(0)));
    check(QStringLiteral("strip 1 has a star"), stripLower(0).endsWith(QLatin1Char('*')), stripLower(0));
    bool othersSame = true, w1Changed = false;
    for (int i = 0; i < 8 && before.size() >= 32 && after.size() >= 32; ++i)
    {
        const bool same = before.mid(i * 4, 4) == after.mid(i * 4, 4);
        if (i == 0)
            w1Changed = !same;
        else
            othersSame = othersSame && same;
    }
    check(QStringLiteral("Wash 1 changes on stage"), w1Changed, dmxText());
    check(QStringLiteral("only that light changes"), othersSame, dmxText());
    const int kept = byteAt(after, 0);
    press(QStringLiteral("enter"), kEnter);
    check(QStringLiteral("ENTER: strip 1 goes white"), stripColour(0) == 7, colourName(stripColour(0)));
    check(QStringLiteral("ENTER: no star"), !stripLower(0).endsWith(QLatin1Char('*')), stripLower(0));
    const QByteArray w1 = m_app->doc()->showTree()->cueLevels(m_setup).value(m_washes.first());
    check(QStringLiteral("ENTER: Wash 1 keeps its new level in this cue"), !w1.isEmpty() && int(uchar(w1.at(0))) == kept,
          QStringLiteral("cue level %1, stage %2").arg(w1.isEmpty() ? -1 : int(uchar(w1.at(0)))).arg(kept));
    slowFader(QStringLiteral("fader1-again"), 0, 60);
    press(QStringLiteral("cancel"), kCancel);
    const QByteArray w1b = m_app->doc()->showTree()->cueLevels(m_setup).value(m_washes.first());
    check(QStringLiteral("CANCEL: back to the level just kept"),
          byteAt(dmx(), 0) == kept && !w1b.isEmpty() && int(uchar(w1b.at(0))) == kept,
          QStringLiteral("stage %1, cue %2, kept %3").arg(byteAt(dmx(), 0))
              .arg(w1b.isEmpty() ? -1 : int(uchar(w1b.at(0)))).arg(kept));
    check(QStringLiteral("CANCEL: strip 1 white again"), stripColour(0) == 7, colourName(stripColour(0)));
    Q_UNUSED(bt)
}

/* XB17: inside Washes: RIGHT twice, LEFT once: SEL 1, 2, 1 blinks, the
   Show Tree on the same light; UP: the cue's layers (ST); DOWN back in, one
   jog click to 0.0.2 Preshow: its layers (ST). */
void XBWalk_Test::xb17MoveAroundInsideAndComeOut()
{
    beginStep(QStringLiteral("xb17"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    check(QStringLiteral("still inside Washes (LY)"), display() == QLatin1String("LY"), display());
    auto name = [this](quint32 id) {
        const Fixture *f = m_app->doc()->fixture(id);
        return f != nullptr ? f->name() : QStringLiteral("(none)");
    };
    auto selBlinking = [this]() {
        QStringList s;
        for (int i = 0; i < 8; ++i)
            if (lamp(kSel1 + i) == 1)
                s << QString::number(i + 1);
        return s.join(QLatin1Char(','));
    };
    // The page: RIGHT twice, then LEFT once: SEL 1, SEL 2, SEL 1 blinks,
    // and the Show Tree (the selection) highlights the same light.
    const struct { const char *label; int note; const char *sel; } presses[] = {
        { "right", kRight, "1" }, { "right2", kRight, "2" }, { "left", kLeft, "1" } };
    for (const auto &p : presses)
    {
        const QString label = QString::fromLatin1(p.label);
        press(label, p.note);
        const quint32 picked = bt->pickedLight(m_u);
        const QString blinking = selBlinking();
        check(QStringLiteral("%1: SEL %2 blinks, the others do not").arg(label.toUpper(), QString::fromLatin1(p.sel)),
              blinking == QLatin1String(p.sel),
              QStringLiteral("SEL blinking [%1]; picked %2; footer \"%3\"").arg(blinking, name(picked), m_app->statusBar()->currentMessage()));
        const QList<quint32> progSel = m_app->doc()->programmer() != nullptr ? m_app->doc()->programmer()->programmerSelection()
                                                                              : QList<quint32>();
        QStringList selNames;
        for (quint32 id : progSel)
            selNames << name(id);
        check(QStringLiteral("%1: the Show Tree highlights the same light").arg(label.toUpper()),
              picked != invalidId() && progSel.size() == 1 && progSel.first() == picked,
              QStringLiteral("picked %1; selected [%2]").arg(name(picked), selNames.join(QStringLiteral(", "))));
    }
    press(QStringLiteral("up"), kUp);
    check(QStringLiteral("UP: display ST"), display() == QLatin1String("ST"), display());
    check(QStringLiteral("UP: the strips are the cue's layers again"), stripName(0) == QLatin1String("Washes"), stripName(0));
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("DOWN: back in (LY)"), display() == QLatin1String("LY"), display());
    jog(1);
    check(QStringLiteral("the jog: one click to 0.0.2 Preshow"), bt->editCue() == m_preshow,
          QStringLiteral("edited cue %1").arg(editedCueText()));
    check(QStringLiteral("the jog: display ST"), display() == QLatin1String("ST"), display());
    QStringList layers;
    for (quint32 l : bt->editLayers())
        layers << bt->layerName(l).left(6);
    check(QStringLiteral("the jog: the strips show that cue's layers"),
          !layers.isEmpty() && stripName(0) == layers.first(),
          QStringLiteral("strips [%1|%2], layers [%3]").arg(stripName(0), stripName(1), layers.join(QLatin1Char(','))));
}

/* XB18: AUDIO TRACKS, click 0.0.2 Preshow: every strip blue (tracked); SEL 1,
   DOWN: DOWN dark, nothing opens, the footer says ride it and ENTER first. */
void XBWalk_Test::xb18ATrackedLayerCantBeEntered()
{
    beginStep(QStringLiteral("xb18"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    press(QStringLiteral("audiotracks"), kAudioTrack);
    QVERIFY(clickCue(m_preshow));
    shot(QStringLiteral("click-preshow"), QStringLiteral("clicked 0.0.2 Preshow in the Show Tree"));
    check(QStringLiteral("the edited cue is 0.0.2 Preshow"), bt->editCue() == m_preshow, editedCueText());
    const int n = int(bt->editLayers().size());
    bool allBlue = n > 0;
    QStringList cols;
    for (int i = 0; i < n && i < 8; ++i)
    {
        cols << colourName(stripColour(i));
        allBlue = allBlue && stripColour(i) == 4;
    }
    check(QStringLiteral("all its strips are blue"), allBlue, cols.join(QLatin1Char(',')));
    press(QStringLiteral("sel1"), kSel1);
    check(QStringLiteral("SEL 1: DOWN is dark"), lamp(kDown) == 0, QStringLiteral("DOWN velocity %1").arg(lamp(kDown)));
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("DOWN: nothing opens (ST)"), display() == QLatin1String("ST") && bt->level(m_u) == BoardTransport::Level::Cue,
          display());
    const QString footer = m_app->statusBar()->currentMessage();
    check(QStringLiteral("the footer says to ride it and press ENTER first"),
          footer.contains(QStringLiteral("ride it")) && footer.contains(QStringLiteral("ENTER")), footer);
}

/* XB19: click 0.0.1 Setup, SEL under Washes, DOWN (LY), no light picked;
   DOWN: CO, faders 1-3 Red Green Blue (lit red, green, blue); Red moved
   slowly: only it with a star, the Washes redder; ENTER: the cue keeps it; UP twice. */
void XBWalk_Test::xb19ColourOnTheFaders()
{
    beginStep(QStringLiteral("xb19"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(clickCue(m_setup));
    shot(QStringLiteral("click-setup"), QStringLiteral("clicked 0.0.1 Setup in the Show Tree"));
    check(QStringLiteral("the edited cue is 0.0.1 Setup"), bt->editCue() == m_setup, editedCueText());
    press(QStringLiteral("sel1"), kSel1);
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("DOWN: LY"), display() == QLatin1String("LY"), display());
    check(QStringLiteral("no light picked"), bt->pickedLight(m_u) == invalidId(),
          QStringLiteral("picked light %1").arg(bt->pickedLight(m_u)));
    press(QStringLiteral("down2"), kDown);
    check(QStringLiteral("DOWN again: CO"), display() == QLatin1String("CO"), display());
    check(QStringLiteral("faders 1-3 are Red, Green, Blue"),
          stripName(0) == QLatin1String("Red") && stripName(1) == QLatin1String("Green") && stripName(2) == QLatin1String("Blue"),
          QStringLiteral("[%1|%2|%3|%4]").arg(stripName(0), stripName(1), stripName(2), stripName(3)));
    const QByteArray before = dmx();
    slowFader(QStringLiteral("red"), 0, 60);
    /* Each part's strip is lit its own colour (owner, XB19 12-21: "the colors
       for the strip should be the colors of the LEDs"), so the change is its star. */
    check(QStringLiteral("only the Red strip has a star; the strips red, green, blue"),
          stripColour(0) == 1 && stripColour(1) == 2 && stripColour(2) == 4 && stripLower(0).endsWith(QLatin1Char('*'))
              && !stripLower(1).endsWith(QLatin1Char('*')) && !stripLower(2).endsWith(QLatin1Char('*')),
          QStringLiteral("colours %1,%2,%3 lower [%4|%5|%6]").arg(colourName(stripColour(0)), colourName(stripColour(1)),
                                                                   colourName(stripColour(2)), stripLower(0), stripLower(1), stripLower(2)));
    const QByteArray after = dmx();
    bool redder = before.size() >= 32 && after.size() >= 32;
    for (int i = 0; i < 8 && redder; ++i)
        redder = uchar(after.at(i * 4 + 1)) > uchar(before.at(i * 4 + 1));
    check(QStringLiteral("the Washes get redder"), redder, dmxText());
    press(QStringLiteral("enter"), kEnter);
    const QByteArray w2 = m_app->doc()->showTree()->cueLevels(m_setup).value(m_washes.at(1));
    check(QStringLiteral("ENTER: the cue keeps that colour"),
          w2.size() >= 2 && after.size() >= 8 && uchar(w2.at(1)) == uchar(after.at(4 + 1)),
          QStringLiteral("Wash 2's red in the cue %1, on stage before ENTER %2")
              .arg(w2.size() >= 2 ? int(uchar(w2.at(1))) : -1).arg(after.size() >= 8 ? int(uchar(after.at(5))) : -1));
    press(QStringLiteral("up"), kUp);
    press(QStringLiteral("up2"), kUp);
    check(QStringLiteral("UP twice: ST"), display() == QLatin1String("ST"), display());
}

/* XB20: click 0.0.3 Announcer, SEL under AT-W-ALL (Breathe); DOWN until FX:
   the strips name the effect's settings in the page's order, values below;
   a fader moved slowly picks up and changes the setting at once, the page
   shows it; UP until ST. */
void XBWalk_Test::xb20EffectSettingsOnTheFaders()
{
    beginStep(QStringLiteral("xb20"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(clickCue(m_announcer));
    shot(QStringLiteral("click-announcer"), QStringLiteral("clicked 0.0.3 Announcer in the Show Tree"));
    int strip = -1;
    for (int i = 0; i < 8; ++i)
        if (stripName(i) == QLatin1String("AT-W-A"))
            strip = i;
    check(QStringLiteral("AT-W-ALL is on a strip"), strip >= 0,
          QStringLiteral("[%1|%2|%3|%4]").arg(stripName(0), stripName(1), stripName(2), stripName(3)));
    if (strip < 0)
        strip = 0;
    press(QStringLiteral("sel"), kSel1 + strip);
    int downs = 0;
    while (display() != QLatin1String("FX") && downs < 4)
    {
        press(QStringLiteral("down%1").arg(downs + 1), kDown);
        ++downs;
    }
    check(QStringLiteral("DOWN until FX"), display() == QLatin1String("FX"),
          QStringLiteral("%1 after %2 DOWN; footer \"%3\"").arg(display()).arg(downs).arg(m_app->statusBar()->currentMessage()));
    qInfo().noquote() << "[XBWalk] DOWN presses to FX:" << downs;
    const quint32 layer = layerNamed(m_announcer, QStringLiteral("AT-W-ALL"));
    const QList<BoardTransport::EffectSetting> page = EffectRowsBoard::settings(m_app->doc(), m_announcer, layer);
    QStringList want, got, lower, vals;
    for (int i = 0; i < page.size() && i < 8; ++i)
    {
        want << page.at(i).label;
        vals << page.at(i).text;
        got << stripName(i);
        lower << stripLower(i);
    }
    bool sameOrder = !page.isEmpty();
    for (int i = 0; i < want.size(); ++i)
        sameOrder = sameOrder && got.at(i) == want.at(i).left(6);
    check(QStringLiteral("the strips name the effect's settings in the page's order"), sameOrder,
          QStringLiteral("strips [%1], the page's settings [%2]").arg(got.join(QLatin1Char('|')), want.join(QLatin1Char('|'))));
    bool valuesBelow = !page.isEmpty();
    for (int i = 0; i < vals.size(); ++i)
        valuesBelow = valuesBelow && lower.at(i) == vals.at(i).left(6);
    check(QStringLiteral("their values below"), valuesBelow,
          QStringLiteral("lower [%1], values [%2]").arg(lower.join(QLatin1Char('|')), vals.join(QLatin1Char('|'))));
    // The page: move fader 2 slowly, one fader step at a time from where
    // its motor sits (the pickup point); note the value at every step.
    const int f = 1;
    if (f < page.size())
    {
        const double was = page.at(f).value;
        QStringList trail;
        trail << QStringLiteral("before: %1 (motor %2)").arg(page.at(f).text).arg(motor(f));
        slowFader(QStringLiteral("fader2"), f, 12, 1, [&](int at) {
            settle(60);
            const QList<BoardTransport::EffectSetting> s = EffectRowsBoard::settings(m_app->doc(), m_announcer, layer);
            trail << QStringLiteral("%1: %2").arg(at).arg(f < s.size() ? s.at(f).text : QString());
        });
        qInfo().noquote() << "[XBWalk] xb20 fader 2 step by step:" << trail.join(QStringLiteral("; "));
        m_summary << QStringLiteral("xb20   fader 2 (%1) one step at a time: %2").arg(page.at(f).label, trail.join(QStringLiteral("; ")));
        const QList<BoardTransport::EffectSetting> now = EffectRowsBoard::settings(m_app->doc(), m_announcer, layer);
        const double is = f < now.size() ? now.at(f).value : was;
        check(QStringLiteral("fader 2: %1 changes").arg(page.at(f).label), !qFuzzyCompare(was + 1, is + 1),
              QStringLiteral("%1 -> %2").arg(was).arg(is));
        const QString pageText = f < now.size() ? now.at(f).text : QString();
        const QString number = pageText.section(QStringLiteral(" "), 0, 0);
        check(QStringLiteral("the strip's number is the page's"), !number.isEmpty() && stripLower(f).startsWith(number.left(6)),
              QStringLiteral("strip [%1], page %2").arg(stripLower(f), pageText));
        check(QStringLiteral("the strip's text is the page's, cut to 6"), f < now.size() && stripLower(f) == pageText.left(6),
              QStringLiteral("strip [%1], page %2").arg(stripLower(f), pageText));
    }
    for (int i = 0; i < 4 && display() != QLatin1String("ST"); ++i)
        press(QStringLiteral("up%1").arg(i + 1), kUp);
    check(QStringLiteral("UP until ST"), display() == QLatin1String("ST"), display());
    Q_UNUSED(bt)
}

/* XB21: right-click 0.0.1 Setup ▸ Open in Workbench, AUDIO INST (BU);
   RIGHT: the first row, its SEL blinks; SEL under Washes: its lights
   (LY); UP: the rows (BU). */
void XBWalk_Test::xb21GoIntoLayersFromBuild()
{
    beginStep(QStringLiteral("xb21"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    ShowTreeView *v = ShowTreeView::instance();
    QVERIFY(openInWorkbenchFromMenu(m_setup));
    shot(QStringLiteral("open-in-workbench"), QStringLiteral("right-click 0.0.1 Setup > Open in Workbench"));
    Workbench *bench = v->dockedWorkbench();
    TreeCueStack *cs = bench != nullptr ? qobject_cast<TreeCueStack *>(bench->stack()) : nullptr;
    check(QStringLiteral("0.0.1 Setup is in the Workbench"), cs != nullptr && cs->cueId() == m_setup, workbenchText());
    press(QStringLiteral("audioinst"), kAudioInst);
    check(QStringLiteral("AUDIO INST: BU"), display() == QLatin1String("BU"), display());
    // The page: RIGHT (the first row selected, its SEL blinks), SEL under
    // Washes (LY, its lights), UP (the rows, BU). No LEFT, no DOWN.
    press(QStringLiteral("right"), kRight);
    const int row1 = bench != nullptr ? bench->boardSelectedLayer() : -2;
    check(QStringLiteral("RIGHT: the first row is selected"), row1 == 0,
          QStringLiteral("row %1; %2").arg(row1 + 1).arg(workbenchText()));
    check(QStringLiteral("RIGHT: its SEL blinks"), row1 >= 0 && row1 < 8 && lamp(kSel1 + row1) == 1,
          QStringLiteral("SEL lamps %1 %2 %3 %4").arg(lamp(kSel1)).arg(lamp(kSel1 + 1)).arg(lamp(kSel1 + 2)).arg(lamp(kSel1 + 3)));
    int washes = -1;
    for (int i = 0; i < 8; ++i)
        if (stripName(i) == QLatin1String("Washes"))
            washes = i;
    check(QStringLiteral("Washes is on a strip"), washes >= 0, QStringLiteral("[%1|%2|%3]").arg(stripName(0), stripName(1), stripName(2)));
    if (washes < 0)
        washes = 0;
    press(QStringLiteral("sel"), kSel1 + washes);
    check(QStringLiteral("SEL under Washes: straight in, LY"), display() == QLatin1String("LY"),
          QStringLiteral("%1; footer \"%2\"").arg(display(), m_app->statusBar()->currentMessage()));
    check(QStringLiteral("SEL under Washes: the strips show its lights"), stripName(0) == QLatin1String("Wash 1"),
          QStringLiteral("[%1|%2|%3]").arg(stripName(0), stripName(1), stripName(2)));
    press(QStringLiteral("up1"), kUp);
    check(QStringLiteral("UP: the rows are back (BU)"), display() == QLatin1String("BU") && stripName(0) == QLatin1String("Washes"),
          QStringLiteral("%1 [%2]").arg(display(), stripName(0)));
    Q_UNUSED(bt)
    QVERIFY(v->closeWorkbench());
    settle(200);
}

/* XB25: in Design click 3.0.3 Music Start, tick only the hit Ahhh at Sub GO;
   Operate, GO that cue; F1 held: the Ahhh lights on, F1 lit while held; let
   go: off, the footer "Sub GO: let go". */
void XBWalk_Test::xb25F1IsMomentary()
{
    beginStep(QStringLiteral("xb25"));
    ShowTreeView *v = ShowTreeView::instance();
    QVERIFY(clickCue(m_musicStart));
    shot(QStringLiteral("click-musicstart"), QStringLiteral("clicked 3.0.3 Music Start in the Show Tree"));
    QListWidget *hits = v->findChild<QListWidget *>(QStringLiteral("stCueSubGoHits"));
    /* Sub GO's hits are a Tune it row: since the depth plan (D1) the cue page
       keeps them behind More Cue Settings, so open it as on the bench. */
    if (hits != nullptr && !hits->isVisible())
    {
        QToolButton *more = v->findChild<QToolButton *>(QStringLiteral("stCueMore"));
        if (more != nullptr && more->isVisible() && !more->isChecked())
        {
            QTest::mouseClick(more, Qt::LeftButton);
            settle(100);
            shot(QStringLiteral("cue-more"), QStringLiteral("opened More Cue Settings"));
        }
    }
    QStringList listed;
    if (hits != nullptr)
        for (int i = 0; i < hits->count(); ++i)
            listed << QStringLiteral("%1%2").arg(hits->item(i)->checkState() == Qt::Checked ? QStringLiteral("[x] ") : QStringLiteral("[ ] "), hits->item(i)->text());
    check(QStringLiteral("the page has Sub GO's hits, Ahhh among them"), hits != nullptr && hits->isVisible()
                                                                           && listed.join(QLatin1Char(',')).contains(QStringLiteral("Ahhh")),
          QStringLiteral("%1, visible %2: %3").arg(hits != nullptr ? QStringLiteral("found") : QStringLiteral("none")).arg(hits != nullptr && hits->isVisible())
              .arg(listed.join(QStringLiteral(", "))));
    if (hits != nullptr)
        for (int i = 0; i < hits->count(); ++i)
        {
            QListWidgetItem *it = hits->item(i);
            const Qt::CheckState want = it->text() == QLatin1String("Ahhh") ? Qt::Checked : Qt::Unchecked;
            if (it->checkState() != want)
            {
                it->setCheckState(want);
                settle(200);
            }
        }
    settle(200);
    shot(QStringLiteral("ticked-ahhh"), QStringLiteral("at Sub GO, only Ahhh ticked"));
    ShowTreeController *st = m_app->doc()->showTree();
    check(QStringLiteral("only Ahhh is on Sub GO"), st->isHitOnSubGo(m_hitAhhh) && !st->isHitOnSubGo(m_hitStab),
          QStringLiteral("Ahhh %1, Stab %2").arg(st->isHitOnSubGo(m_hitAhhh)).arg(st->isHitOnSubGo(m_hitStab)));

    // Operate: the screen's mode button.
    m_app->m_showControls->modeButton()->click();
    settle(600);
    if (m_app->doc()->mode() != Doc::Operate)
    {
        // Before the House Opens came first: its Go to Operate. Find the
        // button first, then click it: the click closes (deletes) its box.
        QPointer<QAbstractButton> goBtn;
        QString where;
        for (QWidget *w : QApplication::topLevelWidgets())
        {
            for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
                if (b->isVisible() && b->text().contains(QStringLiteral("Operate")) && b != m_app->m_showControls->modeButton())
                {
                    goBtn = b;
                    where = w->windowTitle();
                    break;
                }
            if (!goBtn.isNull())
                break;
        }
        if (!goBtn.isNull())
        {
            qInfo().noquote() << "[XBWalk] Operate: pressed" << goBtn->text() << "on" << where;
            goBtn->click();
            settle(600);
        }
    }
    shot(QStringLiteral("operate"), QStringLiteral("clicked the mode button: Operate"));
    QCOMPARE(m_app->doc()->mode(), Doc::Operate);
    // GO that cue (the Run tab's GO on 3.0.3 of Production Show).
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.cue = QStringLiteral("3.0.3");     // the main list: Production Show
    const bool went = m_app->doc()->showControl()->run(r, ShowControl::RouteRunTab);
    qInfo().noquote() << "[XBWalk] GO 3.0.3:" << went << m_app->statusBar()->currentMessage();
    settle(1500);
    shot(QStringLiteral("go-303"), QStringLiteral("GO 3.0.3 Music Start (Production Show)"));
    const QByteArray d0 = dmx();
    check(QStringLiteral("3.0.3 is live (its Fronts on), the Ahhh lights off"),
          d0.size() > 52 && uchar(d0.at(49)) > 0 && uchar(d0.at(51)) == 0 && uchar(d0.at(52)) == 0, dmxText());
    hold(kF1, true);
    settle(800);
    shot(QStringLiteral("f1-held"), QStringLiteral("F1 held down"));
    const QByteArray d1 = dmx();
    check(QStringLiteral("F1 held: the Ahhh lights come on"), d1.size() > 52 && uchar(d1.at(51)) > 0 && uchar(d1.at(52)) > 0, dmxText());
    check(QStringLiteral("F1 stays on while held"), lamp(kF1) == 127, QStringLiteral("F1 velocity %1").arg(lamp(kF1)));
    hold(kF1, false);
    settle(800);
    m_footerSeen.prepend(QStringLiteral("(at the release)"));
    const QString footer = m_app->statusBar()->currentMessage();
    shot(QStringLiteral("f1-letgo"), QStringLiteral("F1 let go"));
    const QByteArray d2 = dmx();
    check(QStringLiteral("let go: the Ahhh lights go off"), d2.size() > 52 && uchar(d2.at(51)) == 0 && uchar(d2.at(52)) == 0, dmxText());
    check(QStringLiteral("let go: the footer says \"Sub GO: let go\""), footer.contains(QStringLiteral("Sub GO: let go")), footer);
}

/* XB26: in Operate with nothing running, SHIFT + the Design/Operate key:
   straight to Design, no question; back to Operate, the screen's mode
   button: "Go back to Design?". */
void XBWalk_Test::xb26ShiftDesignOperate()
{
    beginStep(QStringLiteral("xb26"));
    Doc *doc = m_app->doc();
    ControlMap *cm = doc->controlMap();
    // The Design/Operate job put on a key, as the page says to first: GLOBAL.
    cm->setBinding(ControlMap::Binding(m_u, quint32(128 + kGlobal), ControlMap::job(ControlMap::DesignOperateTarget)));
    settle(200);
    // Nothing running: SHIFT + STOP on the board.
    hold(kShift, true);
    press(QStringLiteral("shift-stop"), kStop);
    hold(kShift, false);
    settle(1500);
    shot(QStringLiteral("stopped"), QStringLiteral("SHIFT + STOP: the show stopped"));
    check(QStringLiteral("Operate, nothing running"), doc->mode() == Doc::Operate && doc->masterTimer()->runningFunctions() == 0,
          QStringLiteral("mode %1, %2 running").arg(int(doc->mode())).arg(doc->masterTimer()->runningFunctions()));
    m_dialogSeen.clear();
    m_leaveOperateGo = false;
    hold(kShift, true);
    press(QStringLiteral("shift-global"), kGlobal);
    hold(kShift, false);
    settle(800);
    shot(QStringLiteral("after-shift-global"), QStringLiteral("SHIFT + GLOBAL (Design/Operate)"));
    check(QStringLiteral("SHIFT + the key: straight to Design"), doc->mode() == Doc::Design,
          QStringLiteral("still %1; footer \"%2\"").arg(doc->mode() == Doc::Operate ? QStringLiteral("Operate") : QStringLiteral("Design"),
                                                        m_app->statusBar()->currentMessage()));
    m_app->m_showControls->modeButton()->click();
    settle(800);
    shot(QStringLiteral("operate-again"), QStringLiteral("the mode button: Operate again"));
    check(QStringLiteral("back in Operate"), doc->mode() == Doc::Operate);
    m_allDialogs.clear();
    m_leaveOperateGo = true;
    QTimer::singleShot(0, m_app->m_showControls->modeButton(), &QAbstractButton::click);
    settle(1200);
    shot(QStringLiteral("mode-button"), QStringLiteral("clicked the mode button on the screen"));
    check(QStringLiteral("the mode button asks \"Go back to Design?\""),
          m_allDialogs.join(QLatin1Char('|')).contains(QStringLiteral("Go back to Design?")), m_allDialogs.join(QLatin1Char('|')));
    check(QStringLiteral("answered Go to Design: Design"), doc->mode() == Doc::Design);
    cm->removeBinding(ControlMap::job(ControlMap::DesignOperateTarget));
}

/****************************************************************************
 * Spare keys, steps 3 and 4 (the X-Touch thread's draft bench steps)
 ****************************************************************************/

namespace
{
const int kAux = 66, kBuses = 67, kOutputs = 68;
const int kVPotPush1 = 32;

/* A spot like the show's movers: pan, tilt, [dimmer,] red, green, blue,
   zoom, focus, a gobo wheel; a 10-40 degree lens. With no dimmer it is an
   RGB-only light (its level is its colour). */
QLCFixtureDef *moverDef(bool dimmer)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Walk"));
    def->setModel(dimmer ? QStringLiteral("RGB Zoom Spot") : QStringLiteral("RGB-only Zoom Spot"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(dimmer ? QStringLiteral("9ch") : QStringLiteral("8ch"));
    QList<QPair<QString, QLCChannel::Preset>> chans = {
        { "Pan", QLCChannel::PositionPan }, { "Tilt", QLCChannel::PositionTilt } };
    if (dimmer)
        chans << qMakePair(QStringLiteral("Dimmer"), QLCChannel::IntensityDimmer);
    chans << qMakePair(QStringLiteral("Red"), QLCChannel::IntensityRed)
          << qMakePair(QStringLiteral("Green"), QLCChannel::IntensityGreen)
          << qMakePair(QStringLiteral("Blue"), QLCChannel::IntensityBlue)
          << qMakePair(QStringLiteral("Zoom"), QLCChannel::BeamZoomSmallBig)
          << qMakePair(QStringLiteral("Focus"), QLCChannel::BeamFocusNearFar)
          << qMakePair(QStringLiteral("Gobo"), QLCChannel::Custom);
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans.at(k).first);
        if (chans.at(k).second != QLCChannel::Custom)
            ch->setPreset(chans.at(k).second);
        else
        {
            ch->setGroup(QLCChannel::Gobo);
            ch->setControlByte(QLCChannel::MSB);
            ch->addCapability(new QLCCapability(0, 31, QStringLiteral("Open")));
            ch->addCapability(new QLCCapability(32, 63, QStringLiteral("Gobo 1")));
            ch->addCapability(new QLCCapability(64, 95, QStringLiteral("Gobo 2")));
            ch->addCapability(new QLCCapability(96, 127, QStringLiteral("Gobo 3")));
        }
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        head.addChannel(quint32(k));
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10);
    ph.setLensDegreesMax(40);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    return def;
}
}

/* The movers: Spot 1 and Spot 3 with a dimmer, Spot 2 and Spot 4 RGB-only,
   at 100, 110, 120, 130 of universe 1; group Spots; cue 4.0.1 Movers with a
   layer Spots (Full, Violet). And a second cue on the shared Breathe:
   1.0.1 Overture gets AT-W-ALL (Full, Breathe) as 0.0.3 has it. */
quint32 XBWalk_Test::cueIdOf(const QString &number) const
{
    ShowTreeController *st = m_app->doc()->showTree();
    const CueList *list = st->cueList(m_prodList);
    if (list == nullptr)
        return invalidId();
    for (int i = 0; i < list->cues.size(); ++i)
        if (st->cueNumber(*list, i) == number)
            return list->cues.at(i).id;
    return invalidId();
}

void XBWalk_Test::makeMovers()
{
    Doc *doc = m_app->doc();
    QLCFixtureDef *withDim = moverDef(true);
    QLCFixtureDef *rgbOnly = moverDef(false);
    doc->fixtureDefCache()->addFixtureDef(withDim);
    doc->fixtureDefCache()->addFixtureDef(rgbOnly);
    m_spots.clear();
    for (int i = 0; i < 4; ++i)
    {
        QLCFixtureDef *def = (i % 2 == 0) ? withDim : rgbOnly;
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Spot %1").arg(i + 1));
        f->setFixtureDefinition(def, def->modes().first());
        f->setUniverse(0);
        f->setAddress(quint32(100 + 10 * i));
        QVERIFY(doc->addFixture(f));
        m_spots << f->id();
    }
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(QStringLiteral("Spots"));
    doc->addFixtureGroup(g);
    for (quint32 id : m_spots)
        g->assignFixture(id);
    ShowTreeController *st = doc->showTree();
    m_movers = st->addCueNumbered(m_prodList, QStringLiteral("4.0.1"), QStringLiteral("Movers"));
    QVERIFY(m_movers != invalidId());
    ShowTreeView *view = ShowTreeView::instance();
    Target t;
    t.groups << g->id();
    m_spotsLayer = st->addLayer(m_movers, t, QStringLiteral("Spots"));
    QVERIFY(m_spotsLayer != invalidId());
    view->dropPalettes(m_movers, m_spotsLayer, { m_full, m_violet });
    m_overture = cueIdOf(QStringLiteral("1.0.1"));
    QVERIFY(m_overture != invalidId());
    FixtureGroup *atw = nullptr;
    for (FixtureGroup *x : doc->fixtureGroups())
        if (x->name() == QLatin1String("AT-W-ALL"))
            atw = x;
    QVERIFY(atw != nullptr);
    Target ta;
    ta.groups << atw->id();
    const quint32 l = st->addLayer(m_overture, ta, QStringLiteral("AT-W-ALL"));
    QVERIFY(l != invalidId());
    view->dropPalettes(m_overture, l, { m_full, m_breathe });
    settle(300);
}

QString XBWalk_Test::spotsText() const
{
    const QByteArray v = dmx();
    auto at = [&v](int a) { return a < v.size() ? int(uchar(v.at(a))) : -1; };
    QStringList out;
    for (int i = 0; i < m_spots.size(); ++i)
    {
        const Fixture *f = m_app->doc()->fixture(m_spots.at(i));
        QStringList vals;
        for (quint32 c = 0; c < f->channels(); ++c)
            vals << QStringLiteral("%1 %2").arg(f->channel(c)->name().left(3)).arg(at(int(f->address() + c)));
        out << QStringLiteral("Spot %1: %2").arg(i + 1).arg(vals.join(QLatin1Char(' ')));
    }
    return out.join(QStringLiteral("  ||  "));
}

int XBWalk_Test::spotValue(int spot, const QString &channel) const
{
    const Fixture *f = m_app->doc()->fixture(m_spots.value(spot));
    if (f == nullptr)
        return -1;
    const QByteArray v = dmx();
    for (quint32 c = 0; c < f->channels(); ++c)
        if (f->channel(c)->name() == channel)
        {
            const int a = int(f->address() + c);
            return a < v.size() ? int(uchar(v.at(a))) : -1;
        }
    return -2;              // no such channel
}

void XBWalk_Test::vpot(int strip, int clicks)
{
    for (int i = 0; i < qAbs(clicks); ++i)
    {
        QByteArray m(3, 0);
        m[0] = char(0xB0);
        m[1] = char(16 + strip);
        m[2] = char(clicks > 0 ? 0x01 : 0x41);
        if (qlcWalkTimingOn())
        {
            qlcWalkTimes(true);
            m_longestMs = 0;
        }
        const qint64 inputBefore = qlcWalkLastInputAt();
        QElapsedTimer t;
        t.start();
        QVERIFY(m_xt->send(m));
        settle(60);
        if (qlcWalkTimingOn())
            timingLine(QStringLiteral("V-Pot %1 click %2 (%3)").arg(strip + 1).arg(i + 1).arg(clicks > 0 ? "cw" : "ccw"),
                       t.elapsed(), inputBefore);
    }
    settle(150);
}

/* WALK-ONLY timing (QLC_TRACE_TIMING): one press's wall time and the
   engine's timed scopes inside it (walktiming.h). */
void XBWalk_Test::timingLine(const QString &what, qint64 wallMs, qint64 inputBefore)
{
    const qint64 at = qlcWalkLastInputAt();
    m_summary << QStringLiteral("%1 TIMING %2: %3 ms wall for send + settle(60 or 30); longest single part %4 ms (%5); handleInput %6; %7")
                     .arg(m_step, what).arg(wallMs).arg(m_longestMs).arg(m_longestWhat)
                     .arg(at != inputBefore ? QStringLiteral("reached") : QStringLiteral("NOT reached"))
                     .arg(qlcWalkTimes(true));
    m_longestMs = 0;
    m_longestWhat.clear();
}

QString XBWalk_Test::layerEffect(quint32 cueId, quint32 layerId) const
{
    ShowTreeController *st = m_app->doc()->showTree();
    const Cue *c = st->cue(cueId);
    const Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
    if (l == nullptr)
        return QStringLiteral("(no layer)");
    QStringList out;
    for (const Look &k : l->looks)
        if (isEffectKey(k.key))
            for (quint32 p : k.palettes)
                if (const QLCPalette *pal = m_app->doc()->palette(p))
                    out << QStringLiteral("%1 #%2").arg(pal->name()).arg(p);
    return out.join(QStringLiteral(", "));
}

QString XBWalk_Test::layerRowText(quint32 cueId, const QString &layer) const
{
    /* The cue's row in the Show Tree, its layer row under it (every column)
       and that row's children, as the screen shows them. */
    QTreeWidget *tree = ShowTreeView::instance()->tree();
    QTreeWidgetItem *cueRow = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->text(0).startsWith(cueText(cueId).section(QLatin1Char(' '), 0, 0) + QLatin1Char(' ')))
            cueRow = *it;
    if (cueRow == nullptr)
        return QStringLiteral("(no row for %1)").arg(cueText(cueId));
    auto cols = [tree](QTreeWidgetItem *r) {
        QStringList c;
        for (int k = 0; k < tree->columnCount(); ++k)
            if (!r->text(k).isEmpty())
                c << r->text(k);
        return c.join(QStringLiteral(" | "));
    };
    for (int i = 0; i < cueRow->childCount(); ++i)
    {
        QTreeWidgetItem *r = cueRow->child(i);
        if (r->text(0) != layer)
            continue;
        QStringList out = { cols(r) };
        for (int j = 0; j < r->childCount(); ++j)
            out << QStringLiteral("  ") + cols(r->child(j));
        return out.join(QStringLiteral(" / "));
    }
    return QStringLiteral("(no %1 row under %2)").arg(layer, cueRow->text(0));
}

QString XBWalk_Test::lowers() const
{
    QStringList l;
    for (int i = 0; i < 8; ++i)
        l << stripLower(i);
    return l.join(QLatin1Char('|'));
}

void XBWalk_Test::sparekeysOnTheMovers()
{
    beginStep(QStringLiteral("sk"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    ShowTreeController *st = m_app->doc()->showTree();
    if (m_app->doc()->mode() != Doc::Design)
    {
        m_app->doc()->setMode(Doc::Design);
        settle(300);
    }
    makeMovers();
    if (QTest::currentTestFailed())
        return;
    m_summary << QStringLiteral("sk   the movers: Spot 1, Spot 3 (pan, tilt, dimmer, R, G, B, zoom, focus, gobo; 10-40 deg "
                                "lens) and Spot 2, Spot 4 RGB-only (no dimmer), at 101, 111, 121, 131; group Spots; "
                                "4.0.1 Movers, layer Spots (Full, Violet); 1.0.1 Overture: AT-W-ALL (Full, Breathe) "
                                "as 0.0.3 Announcer has it");

    // Start: Design, the Show Tree tab, 4.0.1 Movers, AUDIO TRACK.
    beginStep(QStringLiteral("sk01"));
    press(QStringLiteral("audiotrack"), kAudioTrack);
    QVERIFY(clickCue(m_movers));
    shot(QStringLiteral("click-movers"), QStringLiteral("AUDIO TRACK; clicked 4.0.1 Movers in the Show Tree"));
    int rights = 0;
    auto openLayer = [bt]() { return bt->m_edit.openLayerId ? bt->m_edit.openLayerId() : invalidId(); };
    while (openLayer() != m_spotsLayer && rights < 8)
    {
        press(QStringLiteral("right%1").arg(rights + 1), kRight);
        ++rights;
    }
    int sel = -1;
    for (int i = 0; i < 8; ++i)
        if (lamp(kSel1 + i) != 0 && stripName(i) == QLatin1String("Spots"))
            sel = i;
    check(QStringLiteral("▶ until the Spots layer's SEL is lit"), openLayer() == m_spotsLayer && sel >= 0,
          QStringLiteral("%1 ▶; open layer %2; SEL lamps %3 %4 %5 %6; strips [%7]").arg(rights).arg(bt->layerName(openLayer()))
              .arg(lamp(kSel1)).arg(lamp(kSel1 + 1)).arg(lamp(kSel1 + 2)).arg(lamp(kSel1 + 3))
              .arg(QStringList({ stripName(0), stripName(1), stripName(2), stripName(3) }).join(QLatin1Char('|'))));
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("display LY"), display() == QLatin1String("LY"), display());
    QStringList names, want;
    for (int i = 0; i < 4; ++i)
    {
        names << stripName(i);
        want << QStringLiteral("Spot %1").arg(i + 1);
    }
    check(QStringLiteral("a fader per light"), names == want, names.join(QLatin1Char('|')));
    const QByteArray before = dmx();
    m_summary << QStringLiteral("sk01   dmx before: %1").arg(spotsText());

    // 2: V-Pot 2, 3 clicks clockwise: only light 2 pans.
    beginStep(QStringLiteral("sk02"));
    const int pan[4] = { spotValue(0, "Pan"), spotValue(1, "Pan"), spotValue(2, "Pan"), spotValue(3, "Pan") };
    vpot(1, 3);
    diag(QStringLiteral("sk02 movers after 3 pan clicks"), {bt->stripFixture(m_u, 1)});
    readBoard();
    const QString lowerNow = stripLower(1);
    const int colourNow = stripColour(1);
    shot(QStringLiteral("vpot2-cw3"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    const int pan2 = spotValue(1, "Pan");
    check(QStringLiteral("only light 2 pans"),
          pan2 != pan[1] && spotValue(0, "Pan") == pan[0] && spotValue(2, "Pan") == pan[2] && spotValue(3, "Pan") == pan[3],
          QStringLiteral("pans %1->%2, %3->%4, %5->%6, %7->%8").arg(pan[0]).arg(spotValue(0, "Pan")).arg(pan[1]).arg(pan2)
              .arg(pan[2]).arg(spotValue(2, "Pan")).arg(pan[3]).arg(spotValue(3, "Pan")));
    check(QStringLiteral("strip 2 green"), (colourNow & 7) == 2, colourName(colourNow));
    check(QStringLiteral("lower line \"P nn%\""), QRegularExpression(QStringLiteral("^P \\d+%$")).match(lowerNow).hasMatch(),
          QStringLiteral("[%1]").arg(lowerNow));
    settle(1800);
    readBoard();
    shot(QStringLiteral("after-1-8s"), QStringLiteral("1.8 s later"));
    check(QStringLiteral("after ~1.5 s the lower line is the level again"),
          !stripLower(1).startsWith(QStringLiteral("P ")), QStringLiteral("[%1]; all lower [%2]").arg(stripLower(1), lowers()));
    m_summary << QStringLiteral("sk02   dmx: %1").arg(spotsText());

    // 3: push V-Pot 2, turn: tilt.
    beginStep(QStringLiteral("sk03"));
    const int tilt[4] = { spotValue(0, "Tilt"), spotValue(1, "Tilt"), spotValue(2, "Tilt"), spotValue(3, "Tilt") };
    press(QStringLiteral("vpot2-push"), kVPotPush1 + 1);
    const QStringList saidOnPush = { m_app->statusBar()->currentMessage() };
    vpot(1, 3);
    shot(QStringLiteral("vpot2-turn"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("light 2 tilts"),
          spotValue(1, "Tilt") != tilt[1] && spotValue(0, "Tilt") == tilt[0] && spotValue(2, "Tilt") == tilt[2]
              && spotValue(3, "Tilt") == tilt[3],
          QStringLiteral("tilts %1->%2, %3->%4, %5->%6, %7->%8").arg(tilt[0]).arg(spotValue(0, "Tilt")).arg(tilt[1])
              .arg(spotValue(1, "Tilt")).arg(tilt[2]).arg(spotValue(2, "Tilt")).arg(tilt[3]).arg(spotValue(3, "Tilt")));
    const QString wantSay = QStringLiteral("V-Pot 2 turns Spot 2's tilt (push: pan)");
    check(QStringLiteral("footer \"V-Pot 2 turns Spot 2's tilt (push: pan)\""),
          saidOnPush.join(QLatin1Char('|')).contains(wantSay) || m_app->statusBar()->currentMessage().contains(wantSay),
          QStringLiteral("on the push: \"%1\"; now \"%2\"").arg(saidOnPush.join(QStringLiteral("\" / \"")),
                                                              m_app->statusBar()->currentMessage()));

    // 4: AUX: colour.
    beginStep(QStringLiteral("sk04"));
    press(QStringLiteral("aux"), kAux);
    // The app blinks the key whose job the V-Pots have (as OUTPUTS at FX), the others lit.
    check(QStringLiteral("AUX blinks (it has the V-Pots); BUSES stays lit"), lamp(kAux) == 1 && lamp(kBuses) == 127,
          QStringLiteral("AUX %1, BUSES %2 (127 lit, 1 blinking)").arg(lamp(kAux)).arg(lamp(kBuses)));
    check(QStringLiteral("lower lines R%"), stripLower(1).startsWith(QStringLiteral("R")),
          QStringLiteral("[%1]").arg(lowers()));
    const int red[4] = { spotValue(0, "Red"), spotValue(1, "Red"), spotValue(2, "Red"), spotValue(3, "Red") };
    vpot(1, 3);
    shot(QStringLiteral("vpot2-red"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("V-Pot 2 raises red on light 2 only"),
          spotValue(1, "Red") > red[1] && spotValue(0, "Red") == red[0] && spotValue(2, "Red") == red[2]
              && spotValue(3, "Red") == red[3],
          QStringLiteral("reds %1->%2, %3->%4, %5->%6, %7->%8; lower [%9]").arg(red[0]).arg(spotValue(0, "Red")).arg(red[1])
              .arg(spotValue(1, "Red")).arg(red[2]).arg(spotValue(2, "Red")).arg(red[3]).arg(spotValue(3, "Red"))
              .arg(lowers()));
    press(QStringLiteral("vpot2-push"), kVPotPush1 + 1);
    check(QStringLiteral("a push makes it G"), stripLower(1).startsWith(QStringLiteral("G")),
          QStringLiteral("[%1]").arg(stripLower(1)));

    // 5: BUSES: beam.
    beginStep(QStringLiteral("sk05"));
    press(QStringLiteral("buses"), kBuses);
    check(QStringLiteral("BUSES blinks, AUX lit"), lamp(kAux) == 127 && lamp(kBuses) == 1,
          QStringLiteral("AUX %1, BUSES %2 (127 lit, 1 blinking)").arg(lamp(kAux)).arg(lamp(kBuses)));
    check(QStringLiteral("lower lines Z"), stripLower(1).startsWith(QStringLiteral("Z")), QStringLiteral("[%1]").arg(lowers()));
    const int zoom[4] = { spotValue(0, "Zoom"), spotValue(1, "Zoom"), spotValue(2, "Zoom"), spotValue(3, "Zoom") };
    vpot(1, 3);
    shot(QStringLiteral("vpot2-zoom"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("V-Pot 2 zooms light 2 only"),
          spotValue(1, "Zoom") != zoom[1] && spotValue(0, "Zoom") == zoom[0] && spotValue(2, "Zoom") == zoom[2]
              && spotValue(3, "Zoom") == zoom[3],
          QStringLiteral("zooms %1->%2, %3->%4, %5->%6, %7->%8").arg(zoom[0]).arg(spotValue(0, "Zoom")).arg(zoom[1])
              .arg(spotValue(1, "Zoom")).arg(zoom[2]).arg(spotValue(2, "Zoom")).arg(zoom[3]).arg(spotValue(3, "Zoom")));
    press(QStringLiteral("vpot2-push1"), kVPotPush1 + 1);
    const QString afterPush1 = stripLower(1);
    check(QStringLiteral("a push steps to F"), afterPush1.startsWith(QStringLiteral("F")), QStringLiteral("[%1]").arg(afterPush1));
    const int focus2 = spotValue(1, "Focus");
    vpot(1, 3);
    shot(QStringLiteral("vpot2-focus"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    m_summary << QStringLiteral("sk05   focus of Spot 2 %1 -> %2").arg(focus2).arg(spotValue(1, "Focus"));
    press(QStringLiteral("vpot2-push2"), kVPotPush1 + 1);
    const QString afterPush2 = stripLower(1);
    // No gobo palettes in the show: no Go in the cycle, F goes back to Z.
    check(QStringLiteral("no gobo palettes: after F a push goes back to Z (no Go)"), afterPush2.startsWith(QStringLiteral("Z")),
          QStringLiteral("[%1]").arg(afterPush2));
    const int gobo2 = spotValue(1, "Gobo");
    // Two gobo palettes named as the wheel's slots.
    for (const char *n : { "Gobo 1", "Gobo 2" })
    {
        QLCPalette *g = new QLCPalette(QLCPalette::Gobo);
        g->setName(QString::fromLatin1(n));
        g->setGoboName(QString::fromLatin1(n));
        QVERIFY(m_app->doc()->addPalette(g));
    }
    settle(200);
    m_summary << QStringLiteral("sk05   gobo palettes Gobo 1 and Gobo 2 added to the show");
    press(QStringLiteral("vpot2-push3"), kVPotPush1 + 1);
    check(QStringLiteral("with gobo palettes: a push to F"), stripLower(1).startsWith(QStringLiteral("F")),
          QStringLiteral("[%1]").arg(stripLower(1)));
    press(QStringLiteral("vpot2-push4"), kVPotPush1 + 1);
    const QString goNow = stripLower(1);
    const Fixture *spot2 = m_app->doc()->fixture(m_spots.at(1));
    auto slotName = [this, spot2]() {
        for (quint32 c = 0; c < spot2->channels(); ++c)
            if (spot2->channel(c)->name() == QLatin1String("Gobo"))
                if (const QLCCapability *cap = spot2->channel(c)->searchCapability(uchar(spotValue(1, "Gobo"))))
                    return cap->name();
        return QString();
    };
    check(QStringLiteral("then Go: the lower line is the slot's own name alone"),
          bt->vpotPart(m_u, 1) == int(BoardCueEdit::Gobo) && goNow == slotName().left(7),
          QStringLiteral("part %1, lower [%2], the slot \"%3\"").arg(bt->vpotPart(m_u, 1)).arg(goNow, slotName()));
    settle(200);
    const int gobos[4] = { spotValue(0, "Gobo"), spotValue(1, "Gobo"), spotValue(2, "Gobo"), spotValue(3, "Gobo") };
    QStringList goboTrail;
    bool namesRight = true;
    for (int i = 0; i < 3; ++i)
    {
        vpot(1, 1);
        readBoard();
        goboTrail << QStringLiteral("%1 [%2] \"%3\"").arg(spotValue(1, "Gobo")).arg(stripLower(1))
                         .arg(m_app->statusBar()->currentMessage());
        namesRight = namesRight && stripLower(1) == slotName().left(7);
    }
    shot(QStringLiteral("vpot2-gobo-palettes"), QStringLiteral("gobo palettes Gobo 1, Gobo 2 added; V-Pot 2 turned 3 clicks"));
    m_summary << QStringLiteral("sk05   with gobo palettes, click by click: %1").arg(goboTrail.join(QStringLiteral(", ")));
    check(QStringLiteral("with gobo palettes: V-Pot 2 turns light 2's gobo only"),
          spotValue(1, "Gobo") != gobos[1] && spotValue(0, "Gobo") == gobos[0] && spotValue(2, "Gobo") == gobos[2]
              && spotValue(3, "Gobo") == gobos[3],
          QStringLiteral("gobos %1->%2, %3->%4, %5->%6, %7->%8").arg(gobos[0]).arg(spotValue(0, "Gobo")).arg(gobos[1])
              .arg(spotValue(1, "Gobo")).arg(gobos[2]).arg(spotValue(2, "Gobo")).arg(gobos[3]).arg(spotValue(3, "Gobo")));
    check(QStringLiteral("each click: the lower line names the slot, not cut off"), namesRight,
          goboTrail.join(QStringLiteral(", ")));
    m_summary << QStringLiteral("sk05   gobo of Spot 2 %1 -> %2; lower [%3]").arg(gobo2).arg(spotValue(1, "Gobo")).arg(lowers());
    m_summary << QStringLiteral("sk05   dmx: %1").arg(spotsText());

    // 6: BUSES again: position.
    beginStep(QStringLiteral("sk06"));
    press(QStringLiteral("buses-again"), kBuses);
    check(QStringLiteral("pan/tilt again"), bt->vpotFamily(m_u) == BoardTransport::VPots::Position,
          QStringLiteral("family %1").arg(BoardTransport::vpotFamilyName(bt->vpotFamily(m_u))));
    check(QStringLiteral("levels on the lower lines"),
          !stripLower(1).startsWith(QStringLiteral("Z")) && !stripLower(1).startsWith(QStringLiteral("F"))
              && !stripLower(1).startsWith(QStringLiteral("G")) && !stripLower(1).startsWith(QStringLiteral("P")),
          QStringLiteral("[%1]").arg(lowers()));

    // 7: ENTER: all kept.
    beginStep(QStringLiteral("sk07"));
    const QHash<quint32, QByteArray> levelsBefore = st->cueLevels(m_movers);
    const QByteArray pending = dmx();
    press(QStringLiteral("enter"), kEnter);
    settle(400);
    readBoard();
    bool white = true;
    for (int i = 0; i < 4; ++i)
        white = white && (stripColour(i) & 7) == 7;
    QStringList cols;
    for (int i = 0; i < 4; ++i)
        cols << colourName(stripColour(i));
    check(QStringLiteral("strips white"), white, cols.join(QLatin1Char('|')));
    const QByteArray kept = dmx();
    check(QStringLiteral("all kept (the output stays where the turns left it)"), kept.mid(100, 40) == pending.mid(100, 40),
          QStringLiteral("before ENTER %1; after %2").arg(QString::fromLatin1(pending.mid(100, 40).toHex(' ')),
                                                          QString::fromLatin1(kept.mid(100, 40).toHex(' '))));
    const QHash<quint32, QByteArray> levelsAfter = st->cueLevels(m_movers);
    const QString rows = layerRowText(m_movers, QStringLiteral("Spots"));
    check(QStringLiteral("the tree shows the lights' own values"),
          levelsAfter.value(m_spots.at(1)) != levelsBefore.value(m_spots.at(1)) && rows.contains(QStringLiteral("Spot 2")),
          QStringLiteral("Spot 2's stored levels changed: %1; the Show Tree's Spots: %2; %3")
              .arg(levelsAfter.value(m_spots.at(1)) != levelsBefore.value(m_spots.at(1)) ? QStringLiteral("yes") : QStringLiteral("no"),
                   rows, workbenchText()));
    shot(QStringLiteral("tree"), QStringLiteral("the Show Tree after ENTER"));
    m_summary << QStringLiteral("sk07   dmx: %1").arg(spotsText());
    Q_UNUSED(before)

    // 8: ▲ (ST), then AUX: back inside on colour.
    beginStep(QStringLiteral("sk08"));
    press(QStringLiteral("up"), kUp);
    check(QStringLiteral("▲: ST"), display() == QLatin1String("ST"), display());
    press(QStringLiteral("aux"), kAux);
    check(QStringLiteral("back inside the layer (LY) on colour"),
          display() == QLatin1String("LY") && bt->vpotFamily(m_u) == BoardTransport::VPots::Colour,
          QStringLiteral("display %1, family %2, lower [%3]").arg(display(),
                         BoardTransport::vpotFamilyName(bt->vpotFamily(m_u)), lowers()));
    press(QStringLiteral("up-out"), kUp);

    // 9: a cue whose layer has an effect: 0.0.3 Announcer, AT-W-ALL open, OUTPUTS.
    beginStep(QStringLiteral("sk09"));
    QVERIFY(clickCue(m_announcer));
    shot(QStringLiteral("click-announcer"), QStringLiteral("clicked 0.0.3 Announcer in the Show Tree"));
    const quint32 atwLayer = layerNamed(m_announcer, QStringLiteral("AT-W-ALL"));
    rights = 0;
    while (openLayer() != atwLayer && rights < 8)
    {
        press(QStringLiteral("right%1").arg(rights + 1), kRight);
        ++rights;
    }
    check(QStringLiteral("at ST, AT-W-ALL open"), display() == QLatin1String("ST") && openLayer() == atwLayer,
          QStringLiteral("display %1, open %2").arg(display(), bt->layerName(openLayer())));
    const QString firstEffect = layerEffect(m_announcer, atwLayer);
    const QString overtureBefore = layerEffect(m_overture, layerNamed(m_overture, QStringLiteral("AT-W-ALL")));
    press(QStringLiteral("outputs"), kOutputs);
    check(QStringLiteral("FX"), display() == QLatin1String("FX"), display());
    check(QStringLiteral("OUTPUTS lit"), lamp(kOutputs) != 0, QStringLiteral("OUTPUTS velocity %1").arg(lamp(kOutputs)));
    const QList<BoardTransport::EffectSetting> page = EffectRowsBoard::settings(m_app->doc(), m_announcer, atwLayer);
    QStringList got, wantS;
    for (int i = 0; i < page.size() && i < 8; ++i)
    {
        wantS << page.at(i).label.left(6);
        got << stripName(i);
    }
    check(QStringLiteral("strips name the settings"), !wantS.isEmpty() && got == wantS,
          QStringLiteral("strips [%1], settings [%2]").arg(got.join(QLatin1Char('|')), wantS.join(QLatin1Char('|'))));
    m_summary << QStringLiteral("sk09   the layer's effect: %1; Overture's: %2").arg(firstEffect, overtureBefore);

    // 10: jog 1 click: another of the same kind plays.
    beginStep(QStringLiteral("sk10"));
    const QByteArray d0 = dmx();
    jog(1);
    const QStringList saidJog = { m_app->statusBar()->currentMessage() };
    const QString second = layerEffect(m_announcer, atwLayer);
    check(QStringLiteral("another effect of the same kind plays"), second != firstEffect && !second.isEmpty(),
          QStringLiteral("%1 -> %2; AT-W dims %3 -> %4").arg(firstEffect, second)
              .arg(QString::fromLatin1(d0.mid(32, 16).toHex(' ')), QString::fromLatin1(dmx().mid(32, 16).toHex(' '))));
    const QString breatheName = firstEffect.section(QStringLiteral(" · "), 0, 0).section(QStringLiteral(" #"), 0, 0);
    const QRegularExpression said(QStringLiteral("\\((\\d+) of (\\d+)\\) on stage: ENTER keeps it, UNDO puts %1 back")
                                      .arg(QRegularExpression::escape(breatheName)));
    const QRegularExpressionMatch sm = said.match(saidJog.join(QLatin1Char('|')));
    check(QStringLiteral("footer \"<name> (n of N) on stage: ENTER keeps it, UNDO puts Breathe back\""),
          sm.hasMatch() && sm.captured(1).toInt() >= 1 && sm.captured(1).toInt() <= sm.captured(2).toInt(),
          QStringLiteral("\"%1\"").arg(saidJog.join(QStringLiteral("\" / \""))));
    check(QStringLiteral("ENTER lit"), lamp(kEnter) != 0, QStringLiteral("ENTER velocity %1").arg(lamp(kEnter)));

    // 11: 3 more clicks, then UNDO: the first back after one UNDO.
    beginStep(QStringLiteral("sk11"));
    QStringList trail;
    for (int i = 0; i < 3; ++i)
    {
        jog(1);
        trail << layerEffect(m_announcer, atwLayer);
    }
    m_summary << QStringLiteral("sk11   3 more clicks: %1").arg(trail.join(QStringLiteral(" -> ")));
    const QString jogged = (QStringList{ second } + trail).join(QLatin1Char('|'));
    check(QStringLiteral("the jog offers no test pattern (Grid Probe, Step Test Pattern)"),
          !jogged.contains(QStringLiteral("Grid Probe")) && !jogged.contains(QStringLiteral("Step Test Pattern")),
          jogged);
    press(QStringLiteral("undo"), kUndo);
    check(QStringLiteral("the first effect is back after one UNDO"), layerEffect(m_announcer, atwLayer) == firstEffect,
          QStringLiteral("now %1 (first %2)").arg(layerEffect(m_announcer, atwLayer), firstEffect));

    // 12: jog to another, ENTER: kept; the tree shows it; Overture unchanged.
    beginStep(QStringLiteral("sk12"));
    jog(2);
    const QString picked = layerEffect(m_announcer, atwLayer);
    press(QStringLiteral("enter"), kEnter);
    settle(300);
    check(QStringLiteral("kept"), layerEffect(m_announcer, atwLayer) == picked && picked != firstEffect
                                      && !bt->effectPickPending(m_u),
          QStringLiteral("%1 (picked %2), pending %3").arg(layerEffect(m_announcer, atwLayer), picked)
              .arg(bt->effectPickPending(m_u)));
    const QString aRows = layerRowText(m_announcer, QStringLiteral("AT-W-ALL"));
    const QString pickedName = picked.section(QStringLiteral(" · "), 0, 0).section(QStringLiteral(" #"), 0, 0);
    /* The Show Tree's layer row names the layer only; its looks are the
       Workbench's rows under it ("Dimmer effect  Grid Probe · …"). */
    QStringList wbRows;
    if (ShowTreeView::instance()->dockedWorkbench() != nullptr)
        for (QTreeWidget *t : ShowTreeView::instance()->dockedWorkbench()->findChildren<QTreeWidget *>())
            for (QTreeWidgetItemIterator it(t); *it; ++it)
            {
                QStringList c;
                for (int k = 0; k < t->columnCount(); ++k)
                    if (!(*it)->text(k).isEmpty())
                        c << (*it)->text(k);
                wbRows << c.join(QLatin1Char(' '));
            }
    const QString wb = wbRows.join(QStringLiteral(" / "));
    check(QStringLiteral("the tree's layer shows it"), wb.contains(pickedName),
          QStringLiteral("looking for \"%1\"; the Workbench: %2; the Show Tree's AT-W-ALL row: %3").arg(pickedName, wb, aRows));
    const QString overtureAfter = layerEffect(m_overture, layerNamed(m_overture, QStringLiteral("AT-W-ALL")));
    const QLCPalette *b = m_app->doc()->palette(m_breathe);
    check(QStringLiteral("other cues using the old shared effect unchanged"),
          overtureAfter == overtureBefore && b != nullptr && b->scriptPath().endsWith(QStringLiteral("dimmer-phaser.js")),
          QStringLiteral("Overture's AT-W-ALL: %1 -> %2; Breathe's script %3").arg(overtureBefore, overtureAfter,
                                                                                b != nullptr ? b->scriptPath() : QString("gone")));
    shot(QStringLiteral("tree"), QStringLiteral("the Show Tree after ENTER"));

    // 13: OUTPUTS again: back to LY.
    beginStep(QStringLiteral("sk13"));
    press(QStringLiteral("outputs-again"), kOutputs);
    check(QStringLiteral("back to LY"), display() == QLatin1String("LY"), display());
    check(QStringLiteral("OUTPUTS dim"), lamp(kOutputs) != 1, QStringLiteral("OUTPUTS velocity %1").arg(lamp(kOutputs)));
}


/****************************************************************************
 * SK1-SK12 exactly as bench-1218.md has them: on a copy of the owner's
 * CoupDeGras-0.4 (outputs taken out, every rig address moved to TEST-NET),
 * saved as CoupDeGras-0.4-XTbench.qlcc and opened. The copy is on the
 * walk's Macs only (~/qlc-walk-shows); elsewhere the step is skipped.
 ****************************************************************************/

QString g_realHome;

int XBWalk_Test::lightValue(quint32 fid, int type) const
{
    const Fixture *f = m_app->doc()->fixture(fid);
    if (f == nullptr)
        return -1;
    const quint32 ch = f->channelNumber(type, QLCChannel::MSB, 0);
    if (ch == QLCChannel::invalid())
        return -2;
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    const QByteArray v = int(f->universe()) < ua.size() ? ua.at(int(f->universe()))->preGMValues() : QByteArray();
    iom->releaseUniverses(false);
    const int a = int(f->address() + ch);
    return a < v.size() ? int(uchar(v.at(a))) : -1;
}

int XBWalk_Test::lightChannel(quint32 fid, const std::function<bool(const QLCChannel *)> &is) const
{
    const Fixture *f = m_app->doc()->fixture(fid);
    if (f == nullptr)
        return -1;
    for (quint32 c = 0; c < f->channels(); ++c)
        if (is(f->channel(c)))
        {
            InputOutputMap *iom = m_app->doc()->inputOutputMap();
            QList<Universe *> ua = iom->claimUniverses();
            const QByteArray v = int(f->universe()) < ua.size() ? ua.at(int(f->universe()))->preGMValues() : QByteArray();
            iom->releaseUniverses(false);
            const int a = int(f->address() + c);
            return a < v.size() ? int(uchar(v.at(a))) : -1;
        }
    return -2;
}

void XBWalk_Test::diag(const QString &tag, const QList<quint32> &fids)
{
    Doc *doc = m_app->doc();
    BoardCueEdit *bce = doc->programmer() != nullptr ? doc->programmer()->boardCueEdit() : nullptr;
    RefineSession *rs = bce != nullptr ? bce->session() : nullptr;
    const QHash<QPair<int, int>, uchar> w = rs != nullptr ? rs->pendingWrites() : QHash<QPair<int, int>, uchar>();
    m_summary << QStringLiteral("%1 DIAG mode %2; session %3, cue %4, blind %5; %6 pending writes")
        .arg(tag, doc->mode() == Doc::Design ? QStringLiteral("Design") : QStringLiteral("Operate"))
        .arg(rs != nullptr && rs->isActive() ? QStringLiteral("active") : QStringLiteral("inactive"))
        .arg(rs != nullptr ? rs->cueId() : 0).arg(rs != nullptr && rs->isBlind() ? QStringLiteral("yes") : QStringLiteral("no"))
        .arg(w.size());
    InputOutputMap *iom = doc->inputOutputMap();
    for (quint32 fid : fids)
    {
        const Fixture *f = doc->fixture(fid);
        if (f == nullptr)
            continue;
        QList<Universe *> ua = iom->claimUniverses();
        Universe *u = int(f->universe()) < ua.size() ? ua.at(int(f->universe())) : nullptr;
        const QByteArray pre = u != nullptr ? u->preGMValues() : QByteArray();
        const QByteArray post = (u != nullptr && u->postGMValues() != nullptr) ? *u->postGMValues() : QByteArray();
        const int patches = u != nullptr ? u->outputPatchesCount() : -1;
        const bool pass = u != nullptr && u->passthrough();
        iom->releaseUniverses(false);
        m_summary << QStringLiteral("%1 DIAG %2 (id %3): universe %4 (%5 output patches%6), address %7 (0-based), mode %8")
            .arg(tag, f->name()).arg(fid).arg(f->universe() + 1).arg(patches)
            .arg(pass ? QStringLiteral(", passthrough") : QString()).arg(f->address())
            .arg(f->fixtureMode() != nullptr ? f->fixtureMode()->name() : QStringLiteral("-"));
        for (quint32 c = 0; c < f->channels(); ++c)
        {
            const QLCChannel *ch = f->channel(c);
            const int a = int(f->address() + c);
            const QPair<int, int> k(int(f->universe()), a);
            m_summary << QStringLiteral("%1 DIAG   ch %2 %3: pending %4, preGM %5, postGM %6")
                .arg(tag).arg(c).arg(ch != nullptr ? ch->name() : QStringLiteral("?"))
                .arg(w.contains(k) ? QString::number(w.value(k)) : QStringLiteral("-"))
                .arg(a < pre.size() ? int(uchar(pre.at(a))) : -1).arg(a < post.size() ? int(uchar(post.at(a))) : -1);
        }
    }
    QStringList other;
    for (auto it = w.constBegin(); it != w.constEnd(); ++it)
        other << QStringLiteral("u%1/%2=%3").arg(it.key().first + 1).arg(it.key().second).arg(it.value());
    std::sort(other.begin(), other.end());
    m_summary << QStringLiteral("%1 DIAG all pending: %2").arg(tag, other.join(QLatin1Char(' ')));
}

void XBWalk_Test::diag2(const QString &tag, quint32 fid, int addr)
{
    Doc *doc = m_app->doc();
    const QString t = tag + QStringLiteral(" DIAG2 ");
    BoardCueEdit *bce = doc->programmer() != nullptr ? doc->programmer()->boardCueEdit() : nullptr;
    RefineSession *rs = bce != nullptr ? bce->session() : nullptr;
    if (rs == nullptr)
    {
        m_summary << t + QStringLiteral("no session");
        return;
    }
    const quint32 cur = rs->currentLayer();
    QStringList ls;
    for (quint32 id : rs->layers())
        ls << QStringLiteral("%1:%2").arg(id).arg(rs->layerName(id));
    m_summary << t + QStringLiteral("session active %1, cue %2; currentLayer %3 \"%4\"; layers [%5]")
        .arg(rs->isActive()).arg(rs->cueId()).arg(cur).arg(rs->layerName(cur), ls.join(QStringLiteral(", ")));
    const ShowTree::Target ot = bce->openTarget();
    QString l13sig = QStringLiteral("(no layer 13 in the cue)");
    QString curSig = QStringLiteral("-");
    if (const ShowTree::Cue *c = doc->showTree()->cue(rs->cueId()))
    {
        if (const ShowTree::Layer *l = c->layer(13))
            l13sig = l->target.signature();
        if (const ShowTree::Layer *l = c->layer(cur))
            curSig = l->target.signature();
    }
    m_summary << t + QStringLiteral("openTarget signature \"%1\"; layer 13's \"%2\"; currentLayer's \"%3\"")
        .arg(ot.signature(), l13sig, curSig);
    QList<quint32> lit;
    const ShowTree::Look *pos = rs->lookFor(fid, QStringLiteral("Position"), &lit);
    QStringList pal;
    if (pos != nullptr)
        for (quint32 p : pos->palettes)
            pal << QString::number(p);
    QStringList litS;
    for (quint32 x : lit)
        litS << QString::number(x);
    m_summary << t + QStringLiteral("lookFor(%1, \"Position\"): %2; palettes [%3]; lit [%4]")
        .arg(fid).arg(pos != nullptr ? QStringLiteral("found, key \"%1\"").arg(pos->key) : QStringLiteral("null"))
        .arg(pal.join(QLatin1Char(','))).arg(litS.join(QLatin1Char(',')));
    float pan = -1, tilt = -1;
    const bool cp = rs->cuePosition(fid, pan, tilt);
    m_summary << t + QStringLiteral("cuePosition(%1): %2, pan %3, tilt %4").arg(fid).arg(cp).arg(pan).arg(tilt);
    const Fixture *f = doc->fixture(fid);
    if (f == nullptr)
        return;
    m_summary << t + QStringLiteral("%1: outputRules \"%2\" (ShowOnly %3); universe index %4")
        .arg(f->name(), Fixture::outputRulesToString(f->outputRules()))
        .arg(f->outputRules().testFlag(Fixture::ShowOnly)).arg(f->universe());
    InputOutputMap *iom = doc->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    Universe *u = int(f->universe()) < ua.size() ? ua.at(int(f->universe())) : nullptr;
    QStringList fl;
    if (u != nullptr)
    {
        const QList<QSharedPointer<GenericFader>> fs = u->faders();
        int i = 0;
        for (const QSharedPointer<GenericFader> &g : fs)
        {
            if (g.isNull())
                continue;
            QString at = QStringLiteral("-");
            const QHash<quint32, FadeChannel> chs = g->channels();
            for (auto it = chs.constBegin(); it != chs.constEnd(); ++it)
                if (int(it.value().addressInUniverse()) == addr)
                    at = QStringLiteral("target %1, current %2").arg(it.value().target()).arg(it.value().current(0));
            fl << QStringLiteral("#%1 \"%2\" prio %3 enabled %4 showOnly %5 ch%6: %7")
                .arg(i++).arg(g->name()).arg(g->priority()).arg(g->isEnabled()).arg(g->holdsShowOnly())
                .arg(addr).arg(at);
        }
    }
    iom->releaseUniverses(false);
    m_summary << t + QStringLiteral("%1 faders on universe index %2 (lowest first):").arg(fl.size()).arg(f->universe());
    for (const QString &x : fl)
        m_summary << t + QStringLiteral("  ") + x;
    double lo = 0, hi = 0;
    const bool lr = RigHeads::lensRange(f, lo, hi);
    QStringList zoom;
    for (quint32 c = 0; c < f->channels(); ++c)
        if (const QLCChannel *ch = f->channel(c))
            if (ch->preset() == QLCChannel::BeamZoomBigSmall || ch->preset() == QLCChannel::BeamZoomSmallBig)
                zoom << QStringLiteral("ch %1 %2 preset %3").arg(c).arg(ch->name(),
                    ch->preset() == QLCChannel::BeamZoomBigSmall ? QStringLiteral("BeamZoomBigSmall") : QStringLiteral("BeamZoomSmallBig"));
    m_summary << t + QStringLiteral("lensRange: %1 (%2..%3 deg); zoom: %4").arg(lr).arg(lo).arg(hi)
        .arg(zoom.isEmpty() ? QStringLiteral("none") : zoom.join(QStringLiteral("; ")));
}

void XBWalk_Test::paletteDump(const QString &tag)
{
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    const QString t = tag + QStringLiteral(" DIAG3 ");
    for (quint32 id : {quint32(11), quint32(4), quint32(5)})
    {
        const QLCPalette *p = doc->palette(id);
        QStringList v;
        if (p != nullptr)
            for (const QVariant &x : p->values())
                v << x.toString();
        m_summary << t + QStringLiteral("palette %1: %2; inline %3")
            .arg(id).arg(p == nullptr ? QStringLiteral("null")
                : QStringLiteral("%1 \"%2\" values [%3]").arg(QLCPalette::typeToString(p->type()), p->name(), v.join(QLatin1Char(','))))
            .arg(st->isInlinePalette(id));
    }
    QHash<quint32, int> ids;
    QHash<QString, QList<quint32>> names;
    quint32 maxId = 0;
    for (const QLCPalette *p : doc->palettes())
    {
        ids[p->id()]++;
        names[p->name()] << p->id();
        maxId = qMax(maxId, p->id());
    }
    QStringList dupIds, dupNames;
    for (auto it = ids.constBegin(); it != ids.constEnd(); ++it)
        if (it.value() > 1)
            dupIds << QString::number(it.key());
    for (auto it = names.constBegin(); it != names.constEnd(); ++it)
        if (it.value().size() > 1)
        {
            QStringList l;
            for (quint32 x : it.value())
                l << QString::number(x);
            dupNames << QStringLiteral("\"%1\" [%2]").arg(it.key(), l.join(QLatin1Char(',')));
        }
    std::sort(dupNames.begin(), dupNames.end());
    m_summary << t + QStringLiteral("%1 palettes; highest id %2; shared ids: %3; shared names: %4")
        .arg(doc->palettes().size()).arg(maxId)
        .arg(dupIds.isEmpty() ? QStringLiteral("none") : dupIds.join(QLatin1Char(',')))
        .arg(dupNames.isEmpty() ? QStringLiteral("none") : dupNames.join(QStringLiteral("; ")));
    InputOutputMap *iom = doc->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    const QByteArray v = ua.size() > 2 ? ua.at(2)->preGMValues() : QByteArray();
    iom->releaseUniverses(false);
    auto at = [&v](int a) { return a < v.size() ? int(uchar(v.at(a))) : -1; };
    m_summary << t + QStringLiteral("AT1-36-2 on stage (U3 324..331): pan %1 tilt %2 speed %3 dim %4 R %5 G %6 B %7 W %8 (defaults 128/32; palette 11 -> ~127/123, Blue -> R 1 G 3 B 255)")
        .arg(at(324)).arg(at(325)).arg(at(326)).arg(at(327)).arg(at(328)).arg(at(329)).arg(at(330)).arg(at(331));
}

void XBWalk_Test::faderDump(const QString &tag, quint32 uni, quint32 lo, quint32 hi)
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QList<Universe *> ua = iom->claimUniverses();
    Universe *u = int(uni) < ua.size() ? ua.at(int(uni)) : nullptr;
    QStringList out;
    if (u != nullptr)
    {
        out << QStringLiteral("universe index %1: passthrough %2, %3 output patches").arg(uni).arg(u->passthrough()).arg(u->outputPatchesCount());
        int i = 0;
        for (const QSharedPointer<GenericFader> &g : u->faders())
        {
            if (g.isNull())
                continue;
            const FaderGate *gate = g->gate();
            QStringList keys;
            const QHash<quint32, FadeChannel> chs = g->channels();
            QList<quint32> ks = chs.keys();
            std::sort(ks.begin(), ks.end());
            for (quint32 k : ks)
            {
                const FadeChannel &fc = chs[k];
                if (hi == 0xFFFFFFFF && !g->name().endsWith(QLatin1String("AT-W-ALL")))
                    break;
                if (hi == 0xFFFFFFFF || (fc.addressInUniverse() >= lo && fc.addressInUniverse() <= hi))
                    keys << QStringLiteral("key %1 fx %6 ch %7 addr %2 inU %3 tgt %4 cur %5").arg(k).arg(fc.address())
                                .arg(fc.addressInUniverse()).arg(fc.target()).arg(fc.current(0)).arg(int(fc.fixture())).arg(int(fc.channel()));
            }
            out << QStringLiteral("#%1 \"%2\" prio %3 enabled %4 holdsShowOnly %5 gate %6; %7 channels; in %8-%9: %10")
                .arg(i++).arg(g->name()).arg(g->priority()).arg(g->isEnabled()).arg(g->holdsShowOnly())
                .arg(gate == nullptr ? QStringLiteral("none") : (gate->open() ? QStringLiteral("open") : QStringLiteral("CLOSED")))
                .arg(chs.size()).arg(lo).arg(hi).arg(keys.isEmpty() ? QStringLiteral("none") : keys.join(QStringLiteral("; ")));
        }
    }
    iom->releaseUniverses(false);
    for (const QString &x : out)
        m_summary << tag + QStringLiteral(" DIAG3 ") + x;
}

QString XBWalk_Test::layerLooks(quint32 cueId, quint32 layerId) const
{
    const Cue *c = m_app->doc()->showTree()->cue(cueId);
    const Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
    if (l == nullptr)
        return QStringLiteral("(no layer)");
    QStringList out;
    for (const Look &k : l->looks)
    {
        QStringList p;
        for (quint32 id : k.palettes)
            if (const QLCPalette *pal = m_app->doc()->palette(id))
                p << pal->name();
        out << QStringLiteral("%1 %2").arg(k.key, p.join(QLatin1Char('+')));
    }
    return out.join(QStringLiteral(", "));
}

void XBWalk_Test::sparekeysOnTheBenchShow()
{
    beginStep(QStringLiteral("bs"));
    // QLC_WALK_SHOW: another copy in ~/qlc-walk-shows (the less-edited one: only its targets on TEST-NET).
    const QString copy = QDir(g_realHome).filePath(QStringLiteral("qlc-walk-shows/")
        + qEnvironmentVariable("QLC_WALK_SHOW", QStringLiteral("CoupDeGras-0.4-walkcopy.qlcc")));
    if (!QFileInfo::exists(copy))
    {
        // QLC_WALK_NEEDS_SHOW=1 (the bench walk's run): not there is a failure.
        if (qEnvironmentVariableIsSet("QLC_WALK_NEEDS_SHOW"))
            QFAIL(qPrintable(QStringLiteral("no show copy at %1").arg(copy)));
        QSKIP("no copy of CoupDeGras-0.4 on this computer (~/qlc-walk-shows)");
    }
    Doc *doc = m_app->doc();
    if (doc->mode() != Doc::Design)
    {
        doc->setMode(Doc::Design);
        settle(300);
    }
    // ~/Bench/CoupDeGras-0.4-XTbench.qlcc, as the page says, here in a folder of the walk's own.
    // QLC_WALK_BENCH_APP=1 (the bench app's walk): the real ~/Bench copy, in a bench build.
    const bool benchApp = qEnvironmentVariableIsSet("QLC_WALK_BENCH_APP");
    QTemporaryDir bench;
    const QString show = benchApp ? QDir(g_realHome).filePath(QStringLiteral("Bench/CoupDeGras-0.4-XTbench.qlcc"))
                                  : bench.filePath(QStringLiteral("CoupDeGras-0.4-XTbench.qlcc"));
    if (benchApp)
    {
        if (!QFileInfo::exists(show))
            QFAIL(qPrintable(QStringLiteral("no bench show at %1").arg(show)));
        beginStep(QStringLiteral("setup"));
        check(QStringLiteral("a bench build (QLC_BENCH_SUFFIX)"), QLCFile::isBenchBuild(),
              QStringLiteral("isBenchBuild %1, benchName \"%2\"").arg(QLCFile::isBenchBuild()).arg(QLCFile::benchName()));
        check(QStringLiteral("its own settings: application name qlcconsole-xtbench"),
              QCoreApplication::applicationName() == QLatin1String("qlcconsole-xtbench"),
              QStringLiteral("organization \"%1\", application \"%2\", settings file %3")
                  .arg(QCoreApplication::organizationName(), QCoreApplication::applicationName(), QSettings().fileName()));
        check(QStringLiteral("before a show: the title bar says \"qlcconsole (X-Touch bench) - New Workspace\""),
              m_app->windowTitle().startsWith(QLatin1String("qlcconsole (X-Touch bench) - ")), m_app->windowTitle());
    }
    else
        QVERIFY(QFile::copy(copy, show));
    m_allDialogs.clear();
    // The palettes the walk's own show leaves before File ▸ Open (bug 1: one of them outlived the open).
    {
        QStringList before;
        for (const QLCPalette *p : doc->palettes())
            if (p->id() == 4 || p->id() == 5 || p->id() == 11 || p->name().startsWith(QLatin1String("Refined")))
                before << QStringLiteral("%1 %2 \"%3\"%4").arg(p->id()).arg(QLCPalette::typeToString(p->type()), p->name(),
                    doc->showTree()->isInlinePalette(p->id()) ? QStringLiteral(" inline") : QString());
        m_summary << QStringLiteral("bs   DIAG before File > Open: %1 palettes; 4/5/11 and Refined: %2")
            .arg(doc->palettes().size()).arg(before.isEmpty() ? QStringLiteral("none") : before.join(QStringLiteral("; ")));
    }
    if (benchApp)
    {
        // As a person does: File > Open, the dialog, the path typed in, Open.
        m_app->doc()->resetModified();
        QString seen;
        QStringList steps;
        QTimer pick;
        pick.setInterval(150);
        int ticks = 0;
        QPointer<QFileDialog> clicked;
        connect(&pick, &QTimer::timeout, this, [&]() {
            ++ticks;
            QWidget *m = QApplication::activeModalWidget();
            if (ticks == 1 || ticks % 20 == 0)
                qInfo().noquote() << "[XBWalk] File > Open tick" << ticks << "modal"
                                  << (m != nullptr ? QString::fromLatin1(m->metaObject()->className()) : QStringLiteral("none"))
                                  << "|" << steps.join(QStringLiteral(" / "));
            QFileDialog *d = qobject_cast<QFileDialog *>(m);
            if (d == nullptr)
                for (QWidget *w : QApplication::topLevelWidgets())
                    if (QFileDialog *f = qobject_cast<QFileDialog *>(w); f != nullptr && f->isVisible())
                        d = f;
            if (ticks > 200)        // 30 s: give up, say so
            {
                steps << QStringLiteral("not done in 30 s: the modal (%1) rejected")
                             .arg(m != nullptr ? QString::fromLatin1(m->metaObject()->className()) : QStringLiteral("none"));
                if (QDialog *md = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    md->reject();
                pick.stop();
                return;
            }
            if (d != nullptr)
            {
                if (clicked == d)
                {
                    if (ticks % 7 == 0)     // still up a second later: Open by its own slot
                    {
                        QLineEdit *nm = d->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
                        steps << QStringLiteral("still up after Open (File name box \"%1\", folder %2, selected %3): Return in the box")
                                     .arg(nm != nullptr ? nm->text() : QString(), d->directory().absolutePath(),
                                          d->selectedFiles().join(QLatin1Char(',')));
                        if (nm != nullptr)
                            QTest::keyClick(nm, Qt::Key_Return);
                        QMetaObject::invokeMethod(d, "accept", Qt::QueuedConnection);
                    }
                    return;
                }
                seen = d->windowTitle();
                // Typed into its File name box, as a person does.
                QLineEdit *name = d->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
                if (name != nullptr)
                {
                    name->setFocus();
                    name->selectAll();
                    QTest::keyClicks(name, show);
                }
                else
                    d->selectFile(show);
                steps << QStringLiteral("typed into %1: \"%2\"; its folder %3; selected %4")
                             .arg(name != nullptr ? QStringLiteral("the File name box") : QStringLiteral("(no File name box) selectFile"),
                                  name != nullptr ? name->text() : show, d->directory().absolutePath(),
                                  d->selectedFiles().join(QLatin1Char(',')));
                QDialogButtonBox *box = d->findChild<QDialogButtonBox *>();
                QPushButton *open = box != nullptr ? box->button(QDialogButtonBox::Open) : nullptr;
                steps << QStringLiteral("the dialog \"%1\" (%2), its Open button %3")
                             .arg(seen, d->testOption(QFileDialog::DontUseNativeDialog) ? QStringLiteral("Qt's") : QStringLiteral("native allowed"),
                                  open == nullptr ? QStringLiteral("not found") : open->isEnabled() ? QStringLiteral("clicked") : QStringLiteral("disabled"));
                clicked = d;
                if (open != nullptr && open->isEnabled())
                    open->click();
                else
                    QMetaObject::invokeMethod(d, "accept", Qt::QueuedConnection);
                return;
            }
            if (m != nullptr)
            {
                QString t = m->windowTitle();
                if (QMessageBox *mb = qobject_cast<QMessageBox *>(m))
                    t += QStringLiteral(": ") + mb->text();
                steps << QStringLiteral("a box first: %1 \"%2\" (closed)").arg(QString::fromLatin1(m->metaObject()->className()), t);
                answerDialogs();
            }
        });
        const bool answering = m_dialogs->isActive();
        m_dialogs->stop();      // the open dialog is this step's, not a box to close
        // Qt's own dialog, not the Mac's panel (which runs a loop of its own the walk can't reach).
        const bool nativeWas = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
        qInfo().noquote() << "[XBWalk] File > Open: platform" << QGuiApplication::platformName();
        pick.start();
        m_app->slotFileOpen();
        pick.stop();
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nativeWas);
        if (answering)
            m_dialogs->start();
        m_summary << QStringLiteral("setup   File > Open: %1; %2 chosen").arg(steps.join(QStringLiteral("; ")), show);
        qInfo().noquote() << "[XBWalk] File > Open:" << steps.join(QStringLiteral("; "));
        check(QStringLiteral("File ▸ Open of ~/Bench/CoupDeGras-0.4-XTbench.qlcc opens it"),
              QDir::cleanPath(m_app->fileName()) == QDir::cleanPath(show), m_app->fileName());
        settle(500);
        check(QStringLiteral("the title bar says \"qlcconsole (X-Touch bench) - …CoupDeGras-0.4-XTbench.qlcc\""),
              m_app->windowTitle().startsWith(QLatin1String("qlcconsole (X-Touch bench) - "))
                  && m_app->windowTitle().contains(QLatin1String("Bench/CoupDeGras-0.4-XTbench.qlcc")),
              m_app->windowTitle());
        shot(QStringLiteral("file-open"), QStringLiteral("File ▸ Open of ~/Bench/CoupDeGras-0.4-XTbench.qlcc"));
        beginStep(QStringLiteral("bs"));
    }
    else
    {
        // As a person opens it: File > Open Recent (the save question, clearDocument(), the load).
        m_app->doc()->resetModified();
        QAction recent(show);
        m_app->slotRecentFileClicked(&recent);
    }
    QCOMPARE(QDir::cleanPath(m_app->fileName()), QDir::cleanPath(show));
    {
        QStringList after;
        for (const QLCPalette *p : doc->palettes())
            if (p->name().startsWith(QLatin1String("Refined")))
                after << QStringLiteral("%1 \"%2\"").arg(p->id()).arg(p->name());
        m_summary << QStringLiteral("bs   DIAG right after File > Open: %1 palettes; Refined: %2")
            .arg(doc->palettes().size()).arg(after.isEmpty() ? QStringLiteral("none") : after.join(QStringLiteral("; ")));
    }
    settle(2500);
    shot(QStringLiteral("opened"), QStringLiteral("opened CoupDeGras-0.4-XTbench.qlcc (File ▸ Open)"));
    m_summary << QStringLiteral("bs   opened a copy of CoupDeGras-0.4 (outputs out, addresses on TEST-NET) as %1; boxes: %2")
                     .arg(QFileInfo(show).fileName(), m_allDialogs.join(QStringLiteral(" | ")));
    InputOutputMap *iom = doc->inputOutputMap();
    quint32 u = 0xFFFFFFFF;
    for (quint32 i = 0; i < iom->universesCount(); ++i)
    {
        InputPatch *ip = iom->inputPatch(i);
        if (ip != nullptr && ip->plugin() != nullptr && ip->inputName() == kXtInt)
            u = i;
    }
    check(QStringLiteral("the show's own X-Touch patch (U04-Control) picks up the board"), u != 0xFFFFFFFF,
          QStringLiteral("universe %1").arg(int(u)));
    QVERIFY(u != 0xFFFFFFFF);
    m_u = u;
    settle(1500);
    BoardTransport *bt = doc->controlMap()->transport();
    QVERIFY(bt->isBoard(m_u));
    ShowTreeController *st = doc->showTree();
    m_prodList = 0;
    for (const auto &p : st->productions())
        for (const CueList &l : p.lists)
            if (l.name == QLatin1String("Production Show") && m_prodList == 0)
                m_prodList = l.id;
    QVERIFY(m_prodList != 0);
    const quint32 setup = cueIdOf(QStringLiteral("0.0.1")), announcer = cueIdOf(QStringLiteral("0.0.3")),
                  preshow = cueIdOf(QStringLiteral("0.0.2"));
    QVERIFY(setup != invalidId() && announcer != invalidId() && preshow != invalidId());
    auto openLayer = [bt]() { return bt->m_edit.openLayerId ? bt->m_edit.openLayerId() : invalidId(); };
    auto footer = [this]() { return m_app->statusBar()->currentMessage(); };
    auto toLayer = [&](const QString &name, const QString &label) {
        for (int i = 0; i < 16 && bt->layerName(openLayer()) != name; ++i)
            press(QStringLiteral("%1-right%2").arg(label).arg(i + 1), kRight);
        if (bt->layerName(openLayer()) != name)
            for (int i = 0; i < 16 && bt->layerName(openLayer()) != name; ++i)
                press(QStringLiteral("%1-left%2").arg(label).arg(i + 1), kLeft);
        return bt->layerName(openLayer()) == name;
    };
    auto strips = [this](int n) {
        QStringList s;
        for (int i = 0; i < n; ++i)
            s << stripName(i);
        return s.join(QLatin1Char('|'));
    };

    // SK1
    beginStep(QStringLiteral("SK1"));
    press(QStringLiteral("audiotracks"), kAudioTrack);
    QVERIFY(clickCue(setup));
    shot(QStringLiteral("click-setup"), QStringLiteral("clicked 0.0.1 Setup in the Show Tree"));
    check(QStringLiteral("RIGHT until the SEL under AT-W-ALL blinks"), toLayer(QStringLiteral("AT-W-ALL"), QStringLiteral("r")),
          QStringLiteral("open %1; strips [%2]").arg(bt->layerName(openLayer()), strips(8)));
    press(QStringLiteral("down"), kDown);
    check(QStringLiteral("display LY"), display() == QLatin1String("LY"), display());
    int lights = 0;
    for (int i = 0; i < 8; ++i)
        if (bt->stripFixture(m_u, i) != invalidId())
            ++lights;
    check(QStringLiteral("the strips name the 6 AT-W-ALL lights"), lights == 6, QStringLiteral("[%1]").arg(strips(8)));
    check(QStringLiteral("footer \"X-Touch: inside AT-W-ALL: a fader a light (6). ▲ goes back to the cue's layers.\""),
          footer() == QStringLiteral("X-Touch: inside AT-W-ALL: a fader a light (6). ▲ goes back to the cue's layers."), footer());
    const quint32 l2 = bt->stripFixture(m_u, 1);
    QList<quint32> others;
    for (int i = 0; i < 8; ++i)
        if (i != 1 && bt->stripFixture(m_u, i) != invalidId())
            others << bt->stripFixture(m_u, i);
    const QString l2Name = doc->fixture(l2) != nullptr ? doc->fixture(l2)->name() : QString();
    m_summary << QStringLiteral("SK1   strip 2's light: %1").arg(l2Name);
    auto othersSame = [&](int type, const QList<int> &was) {
        for (int i = 0; i < others.size(); ++i)
            if (lightValue(others.at(i), type) != was.value(i))
                return false;
        return true;
    };
    auto othersNow = [&](int type) {
        QList<int> v;
        for (quint32 f : others)
            v << lightValue(f, type);
        return v;
    };

    // SK2
    beginStep(QStringLiteral("SK2"));
    QList<int> was = othersNow(QLCChannel::Pan);
    int p0 = lightValue(l2, QLCChannel::Pan);
    paletteDump(QStringLiteral("SK1 (before any V-Pot)"));
    diag(QStringLiteral("SK2 before"), {l2});
    if (const Fixture *df = m_app->doc()->fixture(l2))
        diag2(QStringLiteral("SK2 before any V-Pot"), l2, int(df->address()));
    faderDump(QStringLiteral("SK1 AT-W-ALL keys"), 2, 0, 0xFFFFFFFF);
    faderDump(QStringLiteral("SK1 U3 320-340"), 2, 320, 340);
    QElapsedTimer sinceTurn;
    const int sentBefore = int(m_xt->received().size());
    QElapsedTimer sinceFirstClick;
    QProcess clickSampler;
    if (qlcWalkTimingOn())
    {
        clickSampler.start(QStringLiteral("/usr/bin/sample"),
                           { QString::number(QCoreApplication::applicationPid()), QStringLiteral("3"), QStringLiteral("-file"),
                             QDir(QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"))).filePath(QStringLiteral("sample-sk2-3clicks.txt")) });
        clickSampler.waitForStarted(3000);
        QTest::qWait(300);      // sample attaches
    }
    sinceFirstClick.start();
    vpot(1, 3);
    sinceTurn.start();
    readBoard();
    const QString low2 = stripLower(1);
    const qint64 low2Ms = sinceTurn.elapsed();
    sk2Diag(QStringLiteral("SK2 at the read"), 1, 1, sentBefore, sinceFirstClick.elapsed());
    if (qlcWalkTimingOn())
        m_summary << QStringLiteral("SK2 TIMING sample during the 3 clicks: finished %1")
                         .arg(clickSampler.waitForFinished(20000));
    const int col2 = stripColour(1);
    const QString f2 = footer();
    diag(QStringLiteral("SK2 after 3 pan clicks"), {l2});
    paletteDump(QStringLiteral("SK2 after 3 pan clicks"));
    faderDump(QStringLiteral("SK2 after 3 pan clicks, U3 324-325"), 2, 324, 325);
    if (const Fixture *df = m_app->doc()->fixture(l2))
        diag2(QStringLiteral("SK2 after 3 pan clicks"), l2, int(df->address()));
    shot(QStringLiteral("vpot2-cw3"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("only the light on strip 2 pans"), lightValue(l2, QLCChannel::Pan) != p0 && othersSame(QLCChannel::Pan, was),
          QStringLiteral("%1 pan %2 -> %3").arg(l2Name).arg(p0).arg(lightValue(l2, QLCChannel::Pan)));
    check(QStringLiteral("strip 2 green"), (col2 & 7) == 2, colourName(col2));
    check(QStringLiteral("for a moment the lower line shows P and a percentage"),
          QRegularExpression(QStringLiteral("^P \\d+%$")).match(low2).hasMatch() && low2Ms < BoardTransport::kVPotShowMs,
          QStringLiteral("[%1] read %2 ms after the turn").arg(low2).arg(low2Ms));
    check(QStringLiteral("footer \"X-Touch: (that light) pan n%.\""),
          QRegularExpression(QStringLiteral("^X-Touch: %1 pan \\d+%\\.$").arg(QRegularExpression::escape(l2Name))).match(f2).hasMatch(), f2);
    settle(1800);
    readBoard();
    shot(QStringLiteral("after-1-8s"), QStringLiteral("1.8 s later"));
    check(QStringLiteral("then the level with a star"), QRegularExpression(QStringLiteral("^\\d+%\\*$")).match(stripLower(1)).hasMatch(),
          QStringLiteral("[%1]").arg(stripLower(1)));
    if (qlcWalkTimingOn())
    {
        // WALK-ONLY: a fader inside AT-W-ALL for comparison, back where it was.
        readBoard();
        const int m2 = qMax(0, motor(1));
        fader(1, qMin(255, m2 + 8));
        fader(1, m2);
        settle(300);
        // A sampled profile while V-Pot 2 turns back and forth (net nothing).
        const QString out = QDir(QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"))).filePath(QStringLiteral("sample-vpot.txt"));
        QProcess sampler;
        sampler.start(QStringLiteral("/usr/bin/sample"),
                      { QString::number(QCoreApplication::applicationPid()), QStringLiteral("5"), QStringLiteral("-file"), out });
        const bool started = sampler.waitForStarted(3000);
        QElapsedTimer burst;
        burst.start();
        int clicks = 0;
        while (burst.elapsed() < 5500)
        {
            vpot(1, (clicks % 2) == 0 ? 1 : -1);
            ++clicks;
        }
        const bool done = sampler.waitForFinished(20000);
        m_summary << QStringLiteral("SK2 TIMING sample: started %1, finished %2 (exit %3), %4 clicks in %5 ms, file %6 (%7 bytes)")
                         .arg(started).arg(done).arg(sampler.exitCode()).arg(clicks).arg(burst.elapsed())
                         .arg(out).arg(QFileInfo(out).size());
        settle(1800);
        readBoard();
    }

    // SK3
    beginStep(QStringLiteral("SK3"));
    press(QStringLiteral("vpot2-push"), kVPotPush1 + 1);
    const QString f3 = footer();
    check(QStringLiteral("footer \"X-Touch: V-Pot 2 turns (that light)'s tilt (push: pan).\""),
          f3 == QStringLiteral("X-Touch: V-Pot 2 turns %1's tilt (push: pan).").arg(l2Name), f3);
    was = othersNow(QLCChannel::Tilt);
    p0 = lightValue(l2, QLCChannel::Tilt);
    vpot(1, 3);
    sinceTurn.restart();
    readBoard();
    const QString low3 = stripLower(1);
    const qint64 low3Ms = sinceTurn.elapsed();
    sk2Diag(QStringLiteral("SK3 at the read"), 1, 1, -1, -1);
    shot(QStringLiteral("vpot2-turn"), QStringLiteral("V-Pot 2 turned 3 clicks"));
    check(QStringLiteral("for a moment the lower line shows Ti and a percentage"),
          QRegularExpression(QStringLiteral("^Ti \\d+%$")).match(low3).hasMatch() && low3Ms < BoardTransport::kVPotShowMs,
          QStringLiteral("[%1] read %2 ms after the turn").arg(low3).arg(low3Ms));
    check(QStringLiteral("only that light tilts"), lightValue(l2, QLCChannel::Tilt) != p0 && othersSame(QLCChannel::Tilt, was),
          QStringLiteral("tilt %1 -> %2").arg(p0).arg(lightValue(l2, QLCChannel::Tilt)));

    // SK4
    beginStep(QStringLiteral("SK4"));
    press(QStringLiteral("aux"), kAux);
    check(QStringLiteral("AUX blinks; BUSES stays lit"), lamp(kAux) == 1 && lamp(kBuses) == 127,
          QStringLiteral("AUX %1, BUSES %2 (127 lit, 1 blinking)").arg(lamp(kAux)).arg(lamp(kBuses)));
    check(QStringLiteral("the lower lines read R and a percentage"), stripLower(1).startsWith(QStringLiteral("R ")), lowers());
    check(QStringLiteral("footer \"X-Touch: the V-Pots turn each light's colour (push: the next part). AUX again: position.\""),
          footer() == QStringLiteral("X-Touch: the V-Pots turn each light's colour (push: the next part). AUX again: position."), footer());
    was = othersNow(QLCChannel::Red);
    p0 = lightValue(l2, QLCChannel::Red);
    vpot(1, 3);
    diag(QStringLiteral("SK4 after 3 red clicks"), {l2});
    shot(QStringLiteral("vpot2-red"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("only that light gets redder"), lightValue(l2, QLCChannel::Red) > p0 && othersSame(QLCChannel::Red, was),
          QStringLiteral("red %1 -> %2").arg(p0).arg(lightValue(l2, QLCChannel::Red)));
    press(QStringLiteral("vpot2-push"), kVPotPush1 + 1);
    check(QStringLiteral("lower line G and a percentage"), stripLower(1).startsWith(QStringLiteral("G ")), QStringLiteral("[%1]").arg(stripLower(1)));
    check(QStringLiteral("footer \"X-Touch: V-Pot 2 turns (that light)'s green (push: blue).\""),
          footer() == QStringLiteral("X-Touch: V-Pot 2 turns %1's green (push: blue).").arg(l2Name), footer());

    // SK5
    beginStep(QStringLiteral("SK5"));
    press(QStringLiteral("aux-again"), kAux);
    check(QStringLiteral("AUX again: position"), bt->vpotFamily(m_u) == BoardTransport::VPots::Position,
          BoardTransport::vpotFamilyName(bt->vpotFamily(m_u)));
    const quint32 atwLayer = openLayer();
    const int panKept = lightValue(l2, QLCChannel::Pan), redKept = lightValue(l2, QLCChannel::Red);
    press(QStringLiteral("enter"), kEnter);
    settle(400);
    readBoard();
    QStringList cols;
    bool white = true;
    for (int i = 0; i < 6; ++i)
    {
        cols << colourName(stripColour(i));
        white = white && (stripColour(i) & 7) == 7;
    }
    check(QStringLiteral("the strips go white"), white, cols.join(QLatin1Char('|')));
    check(QStringLiteral("the light stays where you turned it, with its new colour"),
          lightValue(l2, QLCChannel::Pan) == panKept && lightValue(l2, QLCChannel::Red) == redKept,
          QStringLiteral("pan %1 (was %2), red %3 (was %4)").arg(lightValue(l2, QLCChannel::Pan)).arg(panKept)
              .arg(lightValue(l2, QLCChannel::Red)).arg(redKept));
    check(QStringLiteral("footer \"X-Touch: Recorded into the cue.\""), footer() == QStringLiteral("X-Touch: Recorded into the cue."), footer());
    QStringList wbRows;
    if (ShowTreeView::instance()->dockedWorkbench() != nullptr)
        for (QTreeWidget *t : ShowTreeView::instance()->dockedWorkbench()->findChildren<QTreeWidget *>())
            for (QTreeWidgetItemIterator it(t); *it; ++it)
                wbRows << (*it)->text(0);
    check(QStringLiteral("the Workbench: a row for that light's own values under AT-W-ALL"),
          wbRows.join(QLatin1Char('|')).contains(l2Name), wbRows.join(QStringLiteral(" / ")));
    shot(QStringLiteral("enter"), QStringLiteral("ENTER"));
    Q_UNUSED(atwLayer)

    // SK6
    beginStep(QStringLiteral("SK6"));
    press(QStringLiteral("up"), kUp);
    check(QStringLiteral("UP: ST"), display() == QLatin1String("ST"), display());
    press(QStringLiteral("aux"), kAux);
    check(QStringLiteral("AUX: back inside AT-W-ALL (LY) on colour"),
          display() == QLatin1String("LY") && bt->layerName(openLayer()) == QLatin1String("AT-W-ALL")
              && bt->vpotFamily(m_u) == BoardTransport::VPots::Colour && stripLower(1).startsWith(QStringLiteral("R")),
          QStringLiteral("%1, %2, %3, lower [%4]").arg(display(), bt->layerName(openLayer()),
                                                       BoardTransport::vpotFamilyName(bt->vpotFamily(m_u)), lowers()));
    press(QStringLiteral("up-out"), kUp);
    check(QStringLiteral("UP to come out: ST"), display() == QLatin1String("ST"), display());

    // SK7
    beginStep(QStringLiteral("SK7"));
    check(QStringLiteral("RIGHT or LEFT until the SEL under AT-Spots blinks"), toLayer(QStringLiteral("AT-Spots"), QStringLiteral("to")),
          QStringLiteral("open %1").arg(bt->layerName(openLayer())));
    press(QStringLiteral("down"), kDown);
    // The show's AT-Spots group, as it is (Wash 5 and AT2-3z in 0.4).
    QStringList spotsNames;
    for (const FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("AT-Spots"))
            for (quint32 fid : g->fixtureList())
                if (const Fixture *f = doc->fixture(fid))
                    spotsNames << f->name();
    QStringList spotsStrips;
    for (int i = 0; i < spotsNames.size(); ++i)
        spotsStrips << stripName(i);
    QStringList spotsWant;
    for (const QString &n : spotsNames)
        spotsWant << n.left(6);
    m_summary << QStringLiteral("SK7   the AT-Spots group: %1").arg(spotsNames.join(QStringLiteral(", ")));
    check(QStringLiteral("LY; a strip for each light of the AT-Spots group"),
          display() == QLatin1String("LY") && spotsNames.size() == 2 && spotsStrips == spotsWant
              && bt->stripFixture(m_u, 2) == invalidId(),
          QStringLiteral("%1 [%2], the group: %3").arg(display(), strips(4), spotsNames.join(QStringLiteral(", "))));
    const quint32 z1 = bt->stripFixture(m_u, 0), z2 = bt->stripFixture(m_u, 1);
    press(QStringLiteral("buses"), kBuses);
    check(QStringLiteral("BUSES blinks, AUX lit"), lamp(kBuses) == 1 && lamp(kAux) == 127,
          QStringLiteral("AUX %1, BUSES %2").arg(lamp(kAux)).arg(lamp(kBuses)));
    check(QStringLiteral("the lower lines read Z and a percentage"), stripLower(1).startsWith(QStringLiteral("Z")), lowers());
    check(QStringLiteral("footer \"X-Touch: the V-Pots turn each light's beam (push: the next part). BUSES again: position.\""),
          footer() == QStringLiteral("X-Touch: the V-Pots turn each light's beam (push: the next part). BUSES again: position."), footer());
    auto zoomOf = [this](quint32 f) { return lightChannel(f, [](const QLCChannel *c) {
        return c->preset() == QLCChannel::BeamZoomBigSmall || c->preset() == QLCChannel::BeamZoomSmallBig; }); };
    auto focusOf = [this](quint32 f) { return lightChannel(f, [](const QLCChannel *c) {
        return c->preset() == QLCChannel::BeamFocusFarNear || c->preset() == QLCChannel::BeamFocusNearFar; }); };
    auto goboOf = [this](quint32 f) { return lightChannel(f, [](const QLCChannel *c) {
        return c->group() == QLCChannel::Gobo && c->controlByte() == QLCChannel::MSB; }); };
    int a0 = zoomOf(z1), b0 = zoomOf(z2);
    vpot(1, -3);
    diag(QStringLiteral("SK7 after 3 zoom clicks"), {z1, z2});
    for (quint32 zf : {z1, z2})
        if (const Fixture *df = m_app->doc()->fixture(zf))
        {
            int za = -1;
            for (quint32 c = 0; c < df->channels(); ++c)
                if (const QLCChannel *ch = df->channel(c))
                    if (ch->preset() == QLCChannel::BeamZoomBigSmall || ch->preset() == QLCChannel::BeamZoomSmallBig)
                        za = int(df->address() + c);
            diag2(QStringLiteral("SK7 after 3 zoom clicks (%1)").arg(df->name()), zf, za);
        }
    shot(QStringLiteral("vpot2-zoom"), QStringLiteral("V-Pot 2 turned 3 clicks counter-clockwise"));
    const int b1 = zoomOf(z2);
    check(QStringLiteral("counter-clockwise: only AT2-3z's zoom narrows (Z % rises, the channel rises)"),
          b1 > b0 && zoomOf(z1) == a0,
          QStringLiteral("AT2-3z zoom channel %1 -> %2, [%5]; AT1-3z %3 -> %4").arg(b0).arg(b1).arg(a0).arg(zoomOf(z1)).arg(stripLower(1)));
    vpot(1, 3);
    shot(QStringLiteral("vpot2-zoom-back"), QStringLiteral("V-Pot 2 turned 3 clicks clockwise"));
    check(QStringLiteral("clockwise back: it widens"), zoomOf(z2) < b1,
          QStringLiteral("AT2-3z zoom channel %1 -> %2, [%3]").arg(b1).arg(zoomOf(z2)).arg(stripLower(1)));
    vpot(1, 3);
    check(QStringLiteral("at the end the footer says \"as far as it goes that way\""),
          footer().endsWith(QStringLiteral("as far as it goes that way.")), footer());
    press(QStringLiteral("vpot2-push1"), kVPotPush1 + 1);
    check(QStringLiteral("F (focus); footer \"X-Touch: V-Pot 2 turns AT2-3z's focus (push: …).\""),
          stripLower(1).startsWith(QStringLiteral("F")) && footer().startsWith(QStringLiteral("X-Touch: V-Pot 2 turns AT2-3z's focus (push: ")),
          QStringLiteral("[%1] \"%2\"").arg(stripLower(1), footer()));
    a0 = focusOf(z1); b0 = focusOf(z2);
    vpot(1, 3);
    shot(QStringLiteral("vpot2-focus"), QStringLiteral("V-Pot 2 turned 3 clicks"));
    check(QStringLiteral("turning it moves only AT2-3z's focus"), focusOf(z2) != b0 && focusOf(z1) == a0,
          QStringLiteral("AT2-3z focus %1 -> %2; AT1-3z %3 -> %4").arg(b0).arg(focusOf(z2)).arg(a0).arg(focusOf(z1)));
    press(QStringLiteral("vpot2-push2"), kVPotPush1 + 1);
    const Fixture *z2f = doc->fixture(z2);
    auto slotName = [&]() {
        for (quint32 c = 0; z2f != nullptr && c < z2f->channels(); ++c)
            if (z2f->channel(c)->group() == QLCChannel::Gobo && z2f->channel(c)->controlByte() == QLCChannel::MSB)
                if (const QLCCapability *cap = z2f->channel(c)->searchCapability(uchar(goboOf(z2))))
                    return cap->name();
        return QString();
    };
    check(QStringLiteral("the lower line shows the gobo slot's own name alone, not cut off"),
          bt->vpotPart(m_u, 1) == int(BoardCueEdit::Gobo) && stripLower(1) == slotName().left(7),
          QStringLiteral("part %1, [%2], the slot \"%3\"").arg(bt->vpotPart(m_u, 1)).arg(stripLower(1), slotName()));
    QStringList trail;
    bool named = true;
    a0 = goboOf(z1); b0 = goboOf(z2);
    for (int i = 0; i < 3; ++i)
    {
        vpot(1, 1);
        readBoard();
        trail << QStringLiteral("%1 [%2] \"%3\"").arg(goboOf(z2)).arg(stripLower(1), footer());
        named = named && stripLower(1) == slotName().left(7);
    }
    shot(QStringLiteral("vpot2-gobo"), QStringLiteral("V-Pot 2 turned 3 clicks, one at a time"));
    m_summary << QStringLiteral("SK7   gobo click by click: %1").arg(trail.join(QStringLiteral(", ")));
    check(QStringLiteral("each click steps AT2-3z to the next gobo palette, the lower line names that slot; AT1-3z doesn't change"),
          named && goboOf(z1) == a0 && trail.join(QLatin1Char('|')).contains(QStringLiteral(" gobo ")),
          trail.join(QStringLiteral(", ")));
    press(QStringLiteral("buses-again"), kBuses);
    check(QStringLiteral("BUSES again: position, levels on the lower lines"),
          bt->vpotFamily(m_u) == BoardTransport::VPots::Position && !stripLower(1).startsWith(QStringLiteral("Z")),
          QStringLiteral("%1 [%2]").arg(BoardTransport::vpotFamilyName(bt->vpotFamily(m_u)), lowers()));
    press(QStringLiteral("undo"), kUndo);
    press(QStringLiteral("up"), kUp);
    check(QStringLiteral("UNDO, then UP: ST"), display() == QLatin1String("ST"), QStringLiteral("%1; \"%2\"").arg(display(), footer()));

    // SK8
    beginStep(QStringLiteral("SK8"));
    QVERIFY(clickCue(announcer));
    shot(QStringLiteral("click-announcer"), QStringLiteral("clicked 0.0.3 Announcer"));
    check(QStringLiteral("RIGHT until the SEL under AT-W-ALL blinks"), toLayer(QStringLiteral("AT-W-ALL"), QStringLiteral("r")),
          bt->layerName(openLayer()));
    const quint32 aLayer = openLayer();
    const QString aBefore = layerLooks(announcer, aLayer);
    // The other cues that play Breathe (0.0.2 Preshow, through its old-style
    // collection) play the palette itself: the jog must not change it.
    auto breatheText = [doc]() {
        for (const QLCPalette *p : doc->palettes())
            if (p->name() == QLatin1String("Breathe"))
            {
                QStringList v;
                for (const QVariant &x : p->values())
                    v << x.toString();
                return QStringLiteral("%1: %2").arg(p->id()).arg(v.join(QLatin1Char(',')));
            }
        return QString();
    };
    const QString preBefore = breatheText();
    m_summary << QStringLiteral("SK8   0.0.3's AT-W-ALL: %1; the Breathe palette: %2").arg(aBefore, preBefore);
    check(QStringLiteral("AT-W-ALL has the Breathe effect"), aBefore.contains(QStringLiteral("Breathe")), aBefore);
    press(QStringLiteral("outputs"), kOutputs);
    check(QStringLiteral("FX, OUTPUTS lit"), display() == QLatin1String("FX") && lamp(kOutputs) != 0,
          QStringLiteral("%1, OUTPUTS %2").arg(display()).arg(lamp(kOutputs)));
    const QList<BoardTransport::EffectSetting> page = EffectRowsBoard::settings(doc, announcer, aLayer);
    QStringList want, got;
    for (int i = 0; i < page.size() && i < 8; ++i)
    {
        want << page.at(i).label.left(6);
        got << stripName(i);
    }
    check(QStringLiteral("the strips name Breathe's settings"), !want.isEmpty() && got == want,
          QStringLiteral("[%1] / [%2]").arg(got.join(QLatin1Char('|')), want.join(QLatin1Char('|'))));
    check(QStringLiteral("footer \"X-Touch: AT-W-ALL's effect on the faders; the jog swaps it for another (ENTER keeps it). OUTPUTS again: back.\""),
          footer() == QStringLiteral("X-Touch: AT-W-ALL's effect on the faders; the jog swaps it for another (ENTER keeps it). OUTPUTS again: back."),
          footer());

    // SK9
    beginStep(QStringLiteral("SK9"));
    jog(1);
    const QString f9 = footer();
    const QString a9 = layerLooks(announcer, aLayer);
    check(QStringLiteral("another effect of the same kind plays on AT-W-ALL"), a9 != aBefore, a9);
    const QRegularExpressionMatch m9 = QRegularExpression(
        QStringLiteral("^X-Touch: (.+) \\((\\d+) of (\\d+)\\) on stage: ENTER keeps it, UNDO puts Breathe back\\.$")).match(f9);
    check(QStringLiteral("footer \"X-Touch: (its name) (n of N) on stage: ENTER keeps it, UNDO puts Breathe back.\""),
          m9.hasMatch(), f9);
    check(QStringLiteral("ENTER lights"), lamp(kEnter) != 0, QString::number(lamp(kEnter)));
    QStringList seen = { a9 };

    // SK10
    beginStep(QStringLiteral("SK10"));
    for (int i = 0; i < 3; ++i)
    {
        jog(1);
        seen << layerLooks(announcer, aLayer);
    }
    m_summary << QStringLiteral("SK9-10   the jog's effects: %1").arg(seen.join(QStringLiteral(" -> ")));
    check(QStringLiteral("no test pattern offered"), !seen.join(QLatin1Char('|')).contains(QStringLiteral("Grid Probe"))
                                                         && !seen.join(QLatin1Char('|')).contains(QStringLiteral("Step Test Pattern")),
          seen.join(QStringLiteral(" -> ")));
    press(QStringLiteral("undo"), kUndo);
    check(QStringLiteral("Breathe is back"), layerLooks(announcer, aLayer) == aBefore, layerLooks(announcer, aLayer));
    check(QStringLiteral("footer \"X-Touch: Breathe back, as the cue had it.\""),
          footer() == QStringLiteral("X-Touch: Breathe back, as the cue had it."), footer());

    // SK11
    beginStep(QStringLiteral("SK11"));
    jog(2);
    const QString picked = layerLooks(announcer, aLayer);
    press(QStringLiteral("enter"), kEnter);
    settle(300);
    const QRegularExpressionMatch m11 = QRegularExpression(QStringLiteral("^X-Touch: (.+) kept in the cue \\(UNDO takes it back\\)\\.$")).match(footer());
    check(QStringLiteral("footer \"X-Touch: (its name) kept in the cue (UNDO takes it back).\""), m11.hasMatch(), footer());
    QStringList wb;
    if (ShowTreeView::instance()->dockedWorkbench() != nullptr)
        for (QTreeWidget *t : ShowTreeView::instance()->dockedWorkbench()->findChildren<QTreeWidget *>())
            for (QTreeWidgetItemIterator it(t); *it; ++it)
                wb << QStringLiteral("%1 %2").arg((*it)->text(0), (*it)->text(1));
    check(QStringLiteral("the Workbench shows it as AT-W-ALL's Dimmer effect"),
          m11.hasMatch() && wb.join(QLatin1Char('|')).contains(m11.captured(1)), wb.join(QStringLiteral(" / ")));
    check(QStringLiteral("kept"), layerLooks(announcer, aLayer) == picked && picked != aBefore, picked);
    check(QStringLiteral("0.0.2 Preshow still plays Breathe (the palette is unchanged)"),
          !preBefore.isEmpty() && breatheText() == preBefore,
          QStringLiteral("%1 -> %2").arg(preBefore, breatheText()));
    shot(QStringLiteral("workbench"), QStringLiteral("the Workbench after ENTER"));

    // SK12
    beginStep(QStringLiteral("SK12"));
    press(QStringLiteral("outputs-again"), kOutputs);
    check(QStringLiteral("LY, OUTPUTS no longer lit"), display() == QLatin1String("LY") && lamp(kOutputs) != 1,
          QStringLiteral("%1, OUTPUTS %2").arg(display()).arg(lamp(kOutputs)));
    check(QStringLiteral("footer \"X-Touch: back to AT-W-ALL's lights.\""), footer() == QStringLiteral("X-Touch: back to AT-W-ALL's lights."),
          footer());
}

void XBWalk_Test::diag3Run(const QString &file, const QString &T)
{
    beginStep(T);
    const QString copy = QDir(g_realHome).filePath(QStringLiteral("qlc-walk-shows/") + file);
    if (!QFileInfo::exists(copy))
        QFAIL(qPrintable(QStringLiteral("no show copy at %1").arg(copy)));
    Doc *doc = m_app->doc();
    if (doc->mode() != Doc::Design)
    {
        doc->setMode(Doc::Design);
        settle(300);
    }
    QTemporaryDir bench;
    const QString show = bench.filePath(QStringLiteral("CoupDeGras-0.4-XTbench.qlcc"));
    QVERIFY(QFile::copy(copy, show));
    // As a person opens it: File > Open Recent (the save question, clearDocument(), the load).
    {
        m_app->doc()->resetModified();
        QAction recent(show);
        m_app->slotRecentFileClicked(&recent);
    }
    QCOMPARE(QDir::cleanPath(m_app->fileName()), QDir::cleanPath(show));
    settle(2500);
    InputOutputMap *iom = doc->inputOutputMap();
    m_u = 0xFFFFFFFF;
    for (quint32 i = 0; i < iom->universesCount(); ++i)
    {
        InputPatch *ip = iom->inputPatch(i);
        if (ip != nullptr && ip->plugin() != nullptr && ip->inputName() == kXtInt)
            m_u = i;
    }
    QVERIFY(m_u != 0xFFFFFFFF);
    settle(1500);
    BoardTransport *bt = doc->controlMap()->transport();
    ShowTreeController *st = doc->showTree();
    m_prodList = 0;
    for (const auto &p : st->productions())
        for (const CueList &l : p.lists)
            if (l.name == QLatin1String("Production Show") && m_prodList == 0)
                m_prodList = l.id;
    const quint32 setup = cueIdOf(QStringLiteral("0.0.1"));
    QVERIFY(setup != invalidId());
    auto pre = [this](quint32 uni, quint32 a) {
        InputOutputMap *m = m_app->doc()->inputOutputMap();
        QList<Universe *> ua = m->claimUniverses();
        const QByteArray v = int(uni) < ua.size() ? ua.at(int(uni))->preGMValues() : QByteArray();
        m->releaseUniverses(false);
        return int(a) < v.size() ? int(uchar(v.at(int(a)))) : -1;
    };
    m_summary << QString(T + QStringLiteral(" DIAG3 Preview in Design (showtree/previewWhere): \"%1\" (default stage); mode %2"))
        .arg(QSettings().value(QStringLiteral("showtree/previewWhere"), QStringLiteral("(unset)")).toString(),
             doc->mode() == Doc::Design ? QStringLiteral("Design") : QStringLiteral("Operate"));
    quint32 first = 0;
    m_summary << QString(T + QStringLiteral(" DIAG3 isOnNotOurs(U3, 324, 15): %1; (U3, 78, 21): %2; fixtureForAddress(1348) %3, (1117) %4"))
        .arg(doc->isOnNotOurs(2, 324, 15, &first)).arg(doc->isOnNotOurs(2, 78, 21))
        .arg(int(doc->fixtureForAddress(2 * 512 + 324))).arg(int(doc->fixtureForAddress(2 * 512 + 93)));
    for (quint32 fid : {quint32(180), quint32(142)})
        if (const Fixture *f = doc->fixture(fid))
            m_summary << QString(T + QStringLiteral(" DIAG3 fixture %1 %2: universe index %3, address %4"))
                .arg(fid).arg(f->name()).arg(f->universe()).arg(f->address());

    // No board input: click 0.0.1 Setup in Design, as a mouse would.
    m_summary << QString(T + QStringLiteral(" DIAG3 after loading, before any click: U3 324 %1, 325 %2 (defaults 128/32)")).arg(pre(2, 324)).arg(pre(2, 325));
    paletteDump(T + QStringLiteral(" loaded"));
    QVERIFY(clickCue(setup));
    settle(1500);
    shot(QStringLiteral("click-setup-no-board"), QStringLiteral("clicked 0.0.1 Setup, no board input"));
    m_summary << QString(T + QStringLiteral(" DIAG3 after clicking 0.0.1 Setup (no board input): U3 324 %1, 325 %2; palette 11 270,135 would be ~128/123"))
        .arg(pre(2, 324)).arg(pre(2, 325));
    paletteDump(T + QStringLiteral(" clicked 0.0.1, no board"));
    faderDump(T + QStringLiteral(" no-board"), 2, 320, 340);
    faderDump(T + QStringLiteral(" AT-W-ALL keys"), 2, 0, 0xFFFFFFFF);
    {
        const quint32 next = doc->createPaletteId();
        bool fnRef = false;
        for (const auto &p : st->productions())
            for (const CueList &l : p.lists)
                for (const auto &c : l.cues)
                {
                    for (const auto &lk : c.looks)
                        fnRef = fnRef || lk.palettes.contains(next);
                    for (const auto &ly : c.layers)
                        for (const auto &lk : ly.looks)
                            fnRef = fnRef || lk.palettes.contains(next);
                }
        m_summary << QString(T + QStringLiteral(" DIAG3 createPaletteId(): %1; a palette with it: %2; inline: %3; a look uses it: %4"))
            .arg(next).arg(doc->palette(next) != nullptr).arg(st->isInlinePalette(next)).arg(fnRef);
    }

    // The bisect: one synthetic mover on U1 and one on U3, in a layer of 0.0.1.
    QLCFixtureDef *def = moverDef(true);
    def->setModel(QStringLiteral("Bisect Mover ") + T);
    doc->fixtureDefCache()->addFixtureDef(def);
    auto freeAt = [doc](quint32 uni, quint32 n) {
        for (quint32 a = 0; a + n <= 512; ++a)
        {
            bool ok = true;
            for (quint32 c = 0; c < n && ok; ++c)
                ok = doc->fixtureForAddress(uni * 512 + a + c) == Fixture::invalidId();
            if (ok)
                return int(a);
        }
        return -1;
    };
    QList<quint32> bis;
    for (quint32 uni : {quint32(0), quint32(2)})
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Bisect U%1").arg(uni + 1));
        f->setFixtureDefinition(def, def->modes().first());
        const int a = freeAt(uni, f->channels());
        QVERIFY(a >= 0);
        f->setUniverse(uni);
        f->setAddress(quint32(a));
        QVERIFY(doc->addFixture(f));
        bis << f->id();
        m_summary << QString(T + QStringLiteral(" DIAG3 added %1: universe index %2, address %3, %4 channels")).arg(f->name()).arg(uni).arg(a).arg(f->channels());
    }
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(QStringLiteral("Bisect"));
    doc->addFixtureGroup(g);
    for (quint32 id : bis)
        g->assignFixture(id);
    Target t;
    t.groups << g->id();
    const quint32 bl = st->addLayer(setup, t, QStringLiteral("Bisect"));
    QVERIFY(bl != invalidId());
    ShowTreeView::instance()->dropPalettes(setup, bl, { 11, 4, 5 });
    settle(800);
    auto openLayer = [bt]() { return bt->m_edit.openLayerId ? bt->m_edit.openLayerId() : invalidId(); };
    press(QStringLiteral("audiotracks"), kAudioTrack);
    QVERIFY(clickCue(setup));
    for (int i = 0; i < 20 && bt->layerName(openLayer()) != QLatin1String("Bisect"); ++i)
        press(QStringLiteral("r%1").arg(i + 1), kRight);
    m_summary << QString(T + QStringLiteral(" DIAG3 open layer: %1")).arg(bt->layerName(openLayer()));
    press(QStringLiteral("down"), kDown);
    m_summary << QString(T + QStringLiteral(" DIAG3 strips: %1 | %2")).arg(stripName(0), stripName(1));
    for (int s = 0; s < 2; ++s)
    {
        const quint32 fid = bt->stripFixture(m_u, s);
        const Fixture *f = doc->fixture(fid);
        if (f == nullptr)
            continue;
        const int before = lightValue(fid, QLCChannel::Pan);
        vpot(s, 3);
        settle(400);
        const int after = lightValue(fid, QLCChannel::Pan);
        m_summary << QString(T + QStringLiteral(" DIAG3 %1 (universe index %2): pan %3 -> %4 after 3 clicks of V-Pot %5: %6; footer \"%7\""))
            .arg(f->name()).arg(f->universe()).arg(before).arg(after).arg(s + 1)
            .arg(after != before ? QStringLiteral("LIVE") : QStringLiteral("NOT LIVE"), m_app->statusBar()->currentMessage());
        diag(T + QStringLiteral(" %1").arg(f->name()), {fid});
        faderDump(T + QStringLiteral(" after V-Pot, %1").arg(f->name()), f->universe(), f->address(), f->address() + 1);
        {
            BoardCueEdit *bce = doc->programmer() != nullptr ? doc->programmer()->boardCueEdit() : nullptr;
            RefineSession *rs = bce != nullptr ? bce->session() : nullptr;
            float cp = -1, ct = -1;
            const bool ok = rs != nullptr && rs->cuePosition(fid, cp, ct);
            m_summary << T + QStringLiteral(" DIAG3 %1 cuePosition: %2 pan %3 tilt %4 (palette 11 is 270,135)")
                .arg(f->name()).arg(ok).arg(double(cp)).arg(double(ct));
        }
    }
    press(QStringLiteral("undo"), kUndo);
}

void XBWalk_Test::diag3OnTheBenchShow()
{
    diag3Run(QStringLiteral("CoupDeGras-0.4-walkcopy.qlcc"), QStringLiteral("D3"));
}

void XBWalk_Test::diag3OnTheIpCopy()
{
    diag3Run(QStringLiteral("CoupDeGras-0.4-ipcopy.qlcc"), QStringLiteral("D3ip"));
}

void XBWalk_Test::diag3OnTheNoInputCopy()
{
    diag3Run(QStringLiteral("CoupDeGras-0.4-noinput.qlcc"), QStringLiteral("D3noin"));
}

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "300000");
    // A home of its own: nothing touches yours.
    // The account's own home, not HOME: the gate's runner gives every test
    // a HOME of its own too (unittest.sh), where the show copy is not.
    if (const struct passwd *pw = getpwuid(getuid()))
        g_realHome = QString::fromLocal8Bit(pw->pw_dir);
    else
        g_realHome = QDir::homePath();
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    /* One virtual bench a computer (ui/test/virtualbench): the system's MIDI
       list is shared, another leg's "X-Touch INT" would be this one's too. */
    g_lockFd = ::open("/tmp/qlcconsole-virtualbench.lock", O_CREAT | O_RDWR, 0666);
    if (g_lockFd < 0)
        return 1;
    for (int waited = 0; ::flock(g_lockFd, LOCK_EX | LOCK_NB) != 0; waited += 200)
    {
        if (waited > 25 * 60 * 1000)
        {
            fprintf(stderr, "xbwalk: another virtual bench held the MIDI list for 25 minutes\n");
            return 1;
        }
        QTest::qWait(200);
    }
    XBWalk_Test test;
    const int rc = QTest::qExec(&test, argc, argv);
    ::flock(g_lockFd, LOCK_UN);
    ::close(g_lockFd);
    return rc;
}
