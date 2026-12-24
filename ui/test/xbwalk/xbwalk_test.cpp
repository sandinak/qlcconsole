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

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QDir>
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
#include <QtTest>

#include <algorithm>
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
#include "qlcchannel.h"
#include "qlcpalette.h"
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

/* A small CoupDeGras-0.2: the names the steps use. The Washes are RGB with
   no dimmer, as the owner's are (T1-SW...; the bench of 2026-12-21 on dink):
   8 of them, a look of Blue at 47 %. AT-W-ALL (4) are RGB with a dimmer;
   Podium, Fronts and Ahhh are dimmers. Two lists with the same cue numbers,
   00-Preshow and Production Show (tracking):
     0.0.1 Setup:     Washes (Blue, at 47 %), Fronts (Full)
     0.0.2 Preshow:   nothing of its own (both tracked in from 0.0.1)
     0.0.3 Announcer: AT-W-ALL (Full, the Breathe effect), Podium (Full)
     3.0.3 Music Start: two hits at the cue, Ahhh (the Ahhh lights) and Stab. */
void XBWalk_Test::makeShow()
{
    Doc *doc = m_app->doc();
    auto makeDef = [](const QString &model, bool rgb, bool dimmer = true) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer(QStringLiteral("Walk"));
        def->setModel(model);
        def->setType(rgb ? QLCFixtureDef::ColorChanger : QLCFixtureDef::Dimmer);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        QLCFixtureHead head;
        QList<QPair<QString, QLCChannel::PrimaryColour>> chans;
        if (dimmer)
            chans << qMakePair(QStringLiteral("Dimmer"), QLCChannel::NoColour);
        if (rgb)
            chans << qMakePair(QStringLiteral("Red"), QLCChannel::Red)
                  << qMakePair(QStringLiteral("Green"), QLCChannel::Green)
                  << qMakePair(QStringLiteral("Blue"), QLCChannel::Blue);
        mode->setName(QStringLiteral("%1ch").arg(chans.size()));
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
    // The Washes: a generic RGB panel, no dimmer channel (the owner's T1-SW).
    QLCFixtureDef *panel = makeDef(QStringLiteral("RGB Panel"), true, false);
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
        m_washes << add(QStringLiteral("Wash %1").arg(i + 1), panel);
    address = 32;   // AT-W, Podium, Fronts and Ahhh where they always were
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
    // The owner's Washes look: Blue, its level 47 % (a light with no dimmer
    // dims its colour: 120 of 255 blue on stage).
    QLCPalette *at47 = new QLCPalette(QLCPalette::Dimmer);
    at47->setName(QStringLiteral("47%"));
    at47->setValue(120);
    doc->addPalette(at47);
    m_at47 = at47->id();
    QLCPalette *blue = new QLCPalette(QLCPalette::Color);
    blue->setName(QStringLiteral("Blue"));
    blue->setValue(QLCPalette::colorToString(QColor(0, 0, 255), QColor(Qt::black)));
    doc->addPalette(blue);
    m_blue = blue->id();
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
    QVERIFY(layer(m_setup, gWashes, QStringLiteral("Washes"), { m_at47, m_blue }) != invalidId());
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
    QVERIFY(m_xt->send(pitch(strip, qBound(0, value, 255))));
    settle(30);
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
        w << QStringLiteral("W%1 %2/%3/%4").arg(i + 1).arg(at(i * 3)).arg(at(i * 3 + 1)).arg(at(i * 3 + 2));
    out << QStringLiteral("dmx Washes (R/G/B, no dimmer): %1").arg(w.join(QStringLiteral("  ")));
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
    for (int i = 0; i < 3; ++i)
    {
        VirtualMidiBench::pumpRunLoop();
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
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
   again and CANCEL: back to the kept level. Wash 1 has no dimmer (the
   owner's T1-SW, bench 2026-12-21): the fader dims its blue, and the motor
   must stay where the hand left it, not go back to 47 %. */
void XBWalk_Test::xb16RideOneLightAndKeepIt()
{
    beginStep(QStringLiteral("xb16"));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    check(QStringLiteral("still inside Washes (LY)"), display() == QLatin1String("LY"), display());
    const QByteArray before = dmx();
    readBoard();
    const int from = motor(0);
    slowFader(QStringLiteral("fader1"), 0, -90);
    const QByteArray after = dmx();
    readBoard();
    check(QStringLiteral("let go: the motor stays where the hand left it"),
          from >= 0 && qAbs(motor(0) - qMax(0, from - 90)) <= 2,
          QStringLiteral("motor %1, was %2, hand left it at %3").arg(motor(0)).arg(from).arg(qMax(0, from - 90)));
    check(QStringLiteral("strip 1 turns green"), stripColour(0) == 2, colourName(stripColour(0)));
    check(QStringLiteral("strip 1 has a star"), stripLower(0).endsWith(QLatin1Char('*')), stripLower(0));
    bool othersSame = true, w1Changed = false;
    for (int i = 0; i < 8 && before.size() >= 32 && after.size() >= 32; ++i)
    {
        const bool same = before.mid(i * 3, 3) == after.mid(i * 3, 3);
        if (i == 0)
            w1Changed = !same;
        else
            othersSame = othersSame && same;
    }
    check(QStringLiteral("Wash 1 changes on stage"), w1Changed, dmxText());
    check(QStringLiteral("only that light changes"), othersSame, dmxText());
    // Wash 1's blue on stage (R, G, B at 0, 1, 2): its colour dimmed by the ride.
    const int kept = byteAt(after, 2);
    check(QStringLiteral("Wash 1's blue dims below 47 % on stage"), kept >= 0 && kept < 118,
          QStringLiteral("blue %1 (47 % is 120)").arg(kept));
    // The cue's level of a light with no dimmer: its virtual dimmer there,
    // blue at full (255) times it is the stage's blue.
    auto keptLevel = [this]() {
        const QHash<quint32, ShowTreeController::VirtualDimmer> vd = m_app->doc()->showTree()->cueVirtualDimmers(m_setup);
        return vd.contains(m_washes.first()) ? vd.value(m_washes.first()).level : -1;
    };
    press(QStringLiteral("enter"), kEnter);
    check(QStringLiteral("ENTER: strip 1 goes white"), stripColour(0) == 7, colourName(stripColour(0)));
    check(QStringLiteral("ENTER: no star"), !stripLower(0).endsWith(QLatin1Char('*')), stripLower(0));
    check(QStringLiteral("ENTER: Wash 1 keeps its new level in this cue"), qAbs(keptLevel() - kept) <= 2,
          QStringLiteral("cue level %1, stage blue %2").arg(keptLevel()).arg(kept));
    slowFader(QStringLiteral("fader1-again"), 0, 60);
    press(QStringLiteral("cancel"), kCancel);
    check(QStringLiteral("CANCEL: back to the level just kept"),
          qAbs(byteAt(dmx(), 2) - kept) <= 2 && qAbs(keptLevel() - kept) <= 2,
          QStringLiteral("stage blue %1, cue %2, kept %3").arg(byteAt(dmx(), 2)).arg(keptLevel()).arg(kept));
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
    /* XB16's ENTER kept Wash 1's level inside Washes: it stays in that
       layer, so 0.0.1's strips are its two layers only (bench 2026-12-21:
       a walk read Washes | Wash 1 | Fronts). */
    check(QStringLiteral("UP: 0.0.1 reads Washes | Fronts, Wash 1 stays inside Washes"),
          stripName(0) == QLatin1String("Washes") && stripName(1) == QLatin1String("Fronts")
              && stripName(2).trimmed().isEmpty(),
          QStringLiteral("strips [%1|%2|%3]").arg(stripName(0), stripName(1), stripName(2)));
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
    /* The owner's 09:00:53 (bench 2026-12-21): ENTER here, nothing ridden.
       The board log said "Store: " and the ENTER lamp never lit, so the
       owner saw nothing: "enter doesn't hilight or work". */
    const int sentBefore = int(m_xt->received().size());
    press(QStringLiteral("enter-nothing"), kEnter);
    const QString said = m_app->statusBar()->currentMessage();
    check(QStringLiteral("ENTER with nothing moved: the footer says nothing to store"),
          said.contains(QStringLiteral("nothing to store"), Qt::CaseInsensitive), said);
    QStringList enterLamp;
    const QList<QByteArray> sent = m_xt->received();
    for (int i = sentBefore; i < sent.size(); ++i)
        if (sent.at(i).size() >= 3 && (uchar(sent.at(i).at(0)) & 0xF0) == 0x90 && uchar(sent.at(i).at(1)) == kEnter)
            enterLamp << QString::number(uchar(sent.at(i).at(2)));
    check(QStringLiteral("ENTER with nothing moved: its lamp lights"),
          std::any_of(enterLamp.cbegin(), enterLamp.cend(), [](const QString &v) { return v.toInt() > 0; }),
          QStringLiteral("ENTER lamp velocities sent after the press [%1]").arg(enterLamp.join(QLatin1Char(','))));
}

/* XB19: click 0.0.1 Setup, SEL under Washes, DOWN (LY), no light picked;
   DOWN: CO, faders 1-3 Red Green Blue, each strip lit in its own colour
   (red, green, blue: the owner's ask, bench 2026-12-21); Red moved slowly:
   only it gets a star and stays red, the Washes redder; ENTER: the cue
   keeps it; UP twice. */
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
    check(QStringLiteral("CO: the strips are lit red, green and blue"),
          stripColour(0) == 1 && stripColour(1) == 2 && stripColour(2) == 4,
          QStringLiteral("colours %1,%2,%3").arg(colourName(stripColour(0)), colourName(stripColour(1)), colourName(stripColour(2))));
    // The look is Blue at 47 %: the faders show the colour itself.
    check(QStringLiteral("CO: Blue reads 100 % (the colour, not the dimmed output)"),
          stripLower(2).startsWith(QStringLiteral("100%")) && motor(2) >= 250,
          QStringLiteral("Blue strip [%1], motor %2").arg(stripLower(2)).arg(motor(2)));
    /* The owner's 09:02:23: a hand resting on Green (touched, sent where its
       motor is, let go) jumped Red and Blue. It must change nothing. */
    {
        const QByteArray rest = dmx();
        const int r = motor(0), g = motor(1), b = motor(2);
        touch(1, true);
        fader(1, qMax(0, g));
        settle(200);
        touch(1, false);
        settle(300);
        shot(QStringLiteral("rest-green"), QStringLiteral("touched fader 2 (Green) where its motor is, not moved, let go"));
        check(QStringLiteral("a hand resting on Green moves no other fader"), motor(0) == r && motor(2) == b,
              QStringLiteral("Red %1 -> %2, Blue %3 -> %4").arg(r).arg(motor(0)).arg(b).arg(motor(2)));
        check(QStringLiteral("a hand resting on Green changes no strip"),
              stripColour(0) == 1 && stripColour(1) == 2 && stripColour(2) == 4
                  && !stripLower(0).endsWith(QLatin1Char('*')) && !stripLower(1).endsWith(QLatin1Char('*'))
                  && !stripLower(2).endsWith(QLatin1Char('*')),
              QStringLiteral("colours %1,%2,%3 lower [%4|%5|%6]").arg(colourName(stripColour(0)), colourName(stripColour(1)),
                                                                     colourName(stripColour(2)), stripLower(0), stripLower(1), stripLower(2)));
        check(QStringLiteral("a hand resting on Green changes nothing on stage"), dmx() == rest, dmxText());
    }
    const QByteArray before = dmx();
    slowFader(QStringLiteral("red"), 0, 60);
    check(QStringLiteral("only the Red strip gets a star, and it stays red"),
          stripColour(0) == 1 && stripLower(0).endsWith(QLatin1Char('*')) && !stripLower(1).endsWith(QLatin1Char('*'))
              && !stripLower(2).endsWith(QLatin1Char('*')) && stripColour(1) == 2 && stripColour(2) == 4,
          QStringLiteral("colours %1,%2,%3 lower [%4|%5|%6]").arg(colourName(stripColour(0)), colourName(stripColour(1)),
                                                                   colourName(stripColour(2)), stripLower(0), stripLower(1), stripLower(2)));
    const QByteArray after = dmx();
    bool redder = before.size() >= 32 && after.size() >= 32;
    for (int i = 0; i < 8 && redder; ++i)
        redder = uchar(after.at(i * 3)) > uchar(before.at(i * 3));
    check(QStringLiteral("the Washes get redder"), redder, dmxText());
    press(QStringLiteral("enter"), kEnter);
    // Wash 2's red: none in the look (Blue); the cue keeps some after ENTER,
    // and the stage keeps what it showed before ENTER.
    const QByteArray w2 = m_app->doc()->showTree()->cueLevels(m_setup).value(m_washes.at(1));
    check(QStringLiteral("ENTER: the cue keeps that colour"),
          !w2.isEmpty() && uchar(w2.at(0)) > 0 && qAbs(byteAt(dmx(), 3) - byteAt(after, 3)) <= 2,
          QStringLiteral("Wash 2's red in the cue %1; on stage %2, before ENTER %3")
              .arg(w2.isEmpty() ? -1 : int(uchar(w2.at(0)))).arg(byteAt(dmx(), 3)).arg(byteAt(after, 3)));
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
            const Qt::CheckState want = it->data(Qt::UserRole).toUInt() == m_hitAhhh ? Qt::Checked : Qt::Unchecked;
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

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "300000");
    // A home of its own: nothing touches yours.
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
