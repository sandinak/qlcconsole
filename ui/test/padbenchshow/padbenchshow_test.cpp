/*
  Q Light Controller Plus
  padbenchshow_test.cpp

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

#include <QApplication>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QLabel>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QToolButton>
#include <QFile>
#include <QDir>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#include "programmercontroller.h"
#include "markplanner.h"
#include "mastertimer.h"
#include "programmingmanager.h"
#include "workbenchstack.h"
#include "workbench.h"
#undef protected
#undef private
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "cuelookahead.h"
#include "cueoutput.h"
#include "chaser.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "shutterautoopen.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "inputpatch.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "fixturegroup.h"
#include "stagetarget.h"
#include "focuscalls.h"
#include "focussession.h"
#include "refinesession.h"
#include "showcontrol.h"
#include "controllerscheme.h"
#include "padrun.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "universe.h"
#include "fixture.h"
#include "truss.h"
#include "doc.h"

#include "padbenchshow_test.h"
#include "../common/padframe.h"

/* The frame as drawn: the armed/stopped/focus colour on its edges, or none of them. */
static bool frameIs(QWidget *tab, const QColor &want)
{
    const QColor got = padFrameDrawn(tab);
    if (want.isValid())
        return got == want && padFrameShown(tab);
    return got != PadRun::armedColour() && got != PadRun::stoppedColour()
        && got != PadRun::focusColour() && !padFrameShown(tab);
}

using namespace ShowTree;

namespace
{

/* Every name the checklist uses: one place, so the build and the check
   cannot drift apart. */
const QString kProduction = QStringLiteral("Pad Bench");
const QString kMain = QStringLiteral("Main");
const QString kSecond = QStringLiteral("Second");
const QString kPreshow = QStringLiteral("Pre-show");
const QString kSongProduction = QStringLiteral("Song Bench");
const QString kSongList = QStringLiteral("Songs");
const QString kSong = QStringLiteral("Bench Song");
const QString kVenue = QStringLiteral("Bench Room");
const QString kPerson = QStringLiteral("Bench Person");
const QString kHit = QStringLiteral("Breathe");
const QString kSpot1 = QStringLiteral("Spot 1");
const QString kSpot2 = QStringLiteral("Spot 2");
const QString kShutter = QStringLiteral("Shutter Spot");
const QString kWash1 = QStringLiteral("Wash 1");
const QString kWash2 = QStringLiteral("Wash 2");
const QString kSpots = QStringLiteral("Spots");
const QString kWash = QStringLiteral("Wash");
const float kPersonHeight = 1.626f;     // 5' 4"

struct CueSpec { QString number; QString name; };
const QList<CueSpec> kMainCues = {
    { "1", "Follow Spot" }, { "2", "Two Layers" }, { "3", "Shutter Closed" },
    { "4", "Shutter Opens" }, { "5", "Free Fly" },
};
const QList<CueSpec> kSecondCues = { { "1", "Second A" }, { "2", "Second B" } };
const QList<CueSpec> kPreshowCues = { { "1", "Venue Focus" }, { "2", "Walk-in" } };
/* The song, numbered as a show gets after a few cues were put in between:
   Renumber Song makes it 1.1.1, 1.1.2, 1.1.3, 1.2.1, 1.2.2 (and moves the
   sub-cue of 1.2.3 with it). */
const QList<CueSpec> kSongCues = {
    { "1.1.2", "Verse In" }, { "1.1.5", "Verse Lift" }, { "1.1.5.5", "Verse Point" },
    { "1.2.3", "Chorus In" }, { "1.2.8", "Chorus Out" },
};
/* Chorus In's sub-cues: Sub GO plays them in turn after GO plays Chorus In
   (0.7; the committed file is older: there the first played with GO, and
   opening folds it into Chorus In), each a look of its own on the Wash. */
struct SubSpec { QString name; bool full; QString colour; };
const QList<SubSpec> kSubCues = {
    { "Chorus Sting", true, "Red" }, { "Chorus Lift", true, "Amber" }, { "Chorus Drop", false, "Blue" },
};

/* Where cue 4 puts Shutter Spot (raw degrees on its 630 x 270 yoke). */
const int kPosBPan = 405, kPosBTilt = 170;
/* Cue 3's hold before cue 4 follows on its own. */
const uint kShutterWaitMs = 8000;

/* Pads that are not there, read as real ones by the HID plugin. */
const char *kDS4 = " DUALSHOCK 4 Wireless Controller (AA:BB:CC:00:00:01)";
const char *kDualSense = " DualSense Wireless Controller (AA:BB:CC:00:00:02)";
const char *kXbox = "Xbox Wireless Controller";

void settle(int ms = 0)
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

Fixture *fixtureNamed(Doc *doc, const QString &name)
{
    for (Fixture *f : doc->fixtures())
        if (f->name() == name)
            return f;
    return nullptr;
}

FixtureGroup *groupNamed(Doc *doc, const QString &name)
{
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == name)
            return g;
    return nullptr;
}

QLCPalette *paletteNamed(Doc *doc, const QString &name)
{
    for (QLCPalette *p : doc->palettes())
        if (p->name() == name)
            return p;
    return nullptr;
}

StageTarget *targetNamed(Doc *doc, const QString &name)
{
    for (StageTarget *t : doc->monitorProperties()->stageTargets())
        if (t->name() == name)
            return t;
    return nullptr;
}

/* What the rig sends now, after the universe's own steps (auto-open among
   them), as the last finished frame has it (one being built has its dimmers
   at 0): fixture @a name's channel named @a channel; -1/-2 when missing. */
int out(Doc *doc, const QString &name, const QString &channel)
{
    Fixture *fx = fixtureNamed(doc, name);
    if (fx == nullptr)
        return -1;
    for (quint32 c = 0; c < fx->channels(); ++c)
        if (fx->channel(c)->name() == channel)
        {
            QList<Universe *> us = doc->inputOutputMap()->claimUniverses();
            const int v = us.at(int(fx->universe()))->settledPostGMValue(int(fx->address() + c));
            doc->inputOutputMap()->releaseUniverses(false);
            return v;
        }
    return -2;
}

/* The DMX value Shutter Spot's pan MSB has at @a degrees. */
int panValue(Fixture *fx, int degrees)
{
    const quint32 pan = fx->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
    for (const SceneValue &sv : fx->positionToValues(QLCChannel::Pan, degrees))
        if (sv.channel == pan)
            return sv.value;
    return -1;
}

QLCFixtureMode *modeNamed(QLCFixtureDef *def, const QString &name)
{
    if (def == nullptr)
        return nullptr;
    for (QLCFixtureMode *m : def->modes())
        if (m->name() == name)
            return m;
    return nullptr;
}

const CueList *listNamed(ShowTreeController *st, const QString &production, const QString &name)
{
    for (const Production &p : st->productions())
        if (p.name == production)
            for (const CueList &l : p.lists)
                if (l.name == name && !l.looks && !l.isSubCues())
                    return &l;
    return nullptr;
}

const Production *productionNamed(ShowTreeController *st, const QString &name)
{
    for (const Production &p : st->productions())
        if (p.name == name)
            return &p;
    return nullptr;
}

/* A virtual pad's value on line @a line: the HID plugin's own input. */
bool padInput(Doc *doc, quint32 line, quint32 channel, uchar value)
{
    QLCIOPlugin *hid = doc->ioPluginCache()->plugin(QStringLiteral("HID"));
    if (hid == nullptr)
        return false;
    bool ok = false;
    QMetaObject::invokeMethod(hid, "injectVirtualInput", Qt::DirectConnection,
                              Q_RETURN_ARG(bool, ok), Q_ARG(quint32, line),
                              Q_ARG(quint32, channel), Q_ARG(uint, uint(value)));
    return ok;
}

}

void PadBenchShow_Test::initTestCase()
{
    /* The app's I/O plugins: the real HID plugin alone, with its stock
       profiles and three virtual pads -- no device of this machine's. */
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    const QFileInfo hid(QStringLiteral(QLC_HID_PLUGIN_FILE));
    QVERIFY2(hid.exists(), QLC_HID_PLUGIN_FILE);
    QVERIFY(QFile::copy(hid.absoluteFilePath(), m_pluginDir->filePath(hid.fileName())));
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());
    qputenv("QLC_HID_PROFILE_DIR", QByteArray(QLC_TEST_RESOURCE_ROOT) + "hidprofiles");
    qputenv("QLC_HID_VIRTUAL_PAD", QByteArray("054c:09cc:") + kDS4 + ";054c:0ce6:" + kDualSense
                                   + ";045e:0b13:" + kXbox);
    qputenv("QLC_HID_VIRTUAL_ONLY", "1");

    m_app = new App();
    m_app->init();
    // GOs here come back to back on purpose: the double-GO guard (its own
    // tests, engine/test/goguard and ui/test/goguardui) is off for them.
    m_app->doc()->showControl()->setGoGuardMs(0);
    m_app->showNormal();
    m_app->resize(1280, 800);
    Doc *doc = m_app->doc();
    QVERIFY2(doc->ioPluginCache()->plugin(QStringLiteral("HID")) != nullptr, "the HID plugin did not load");
    doc->inputOutputMap()->loadProfiles(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "inputprofiles"));
    doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    QVERIFY(doc->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
}

void PadBenchShow_Test::cleanupTestCase()
{
    settle();
    m_app->doc()->masterTimer()->stopAllFunctions();
    m_app->doc()->setMode(Doc::Design);
    settle(100);
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
    delete m_pluginDir;
    m_pluginDir = nullptr;
    for (const QString &t : std::as_const(m_times))
        qInfo().noquote() << "[TIME]" << t;
}

void PadBenchShow_Test::init()
{
    m_clock.start();
}

void PadBenchShow_Test::cleanup()
{
    m_times << QStringLiteral("%1 %2 ms").arg(QLatin1String(QTest::currentTestFunction())).arg(m_clock.elapsed());
}

bool PadBenchShow_Test::open(const QString &path)
{
    m_app->doc()->masterTimer()->stopAllFunctions();
    m_app->doc()->setMode(Doc::Design);
    settle(50);
    m_app->doc()->resetModified();
    m_app->clearDocument();
    const bool ok = m_app->loadXML(path) == QFile::NoError;
    m_app->doc()->resetModified();
    settle(200);
    return ok;
}

/****************************************************************************
 * The build
 ****************************************************************************/

void PadBenchShow_Test::build(const QString &path)
{
    m_app->doc()->masterTimer()->stopAllFunctions();
    m_app->doc()->setMode(Doc::Design);
    m_app->doc()->resetModified();
    m_app->clearDocument();
    settle(50);
    Doc *doc = m_app->doc();
    MonitorProperties *mp = doc->monitorProperties();
    QLCFixtureDefCache *cache = doc->fixtureDefCache();
    EffectScriptCache *scripts = doc->effectScriptRunner()->cache();
    ShowTreeController *st = doc->showTree();
    ProgrammerController *pc = doc->programmer();

    // ---- the stage: 24 ft wide, 20 ft deep, 14 ft to the grid; X stage
    // left, Y downstage, Z up, metres. A flown truss just inside the
    // downstage edge (front of house for the bench) carries the whole rig.
    mp->setGridUnits(MonitorProperties::Feet);
    mp->setGridSize(QVector3D(24, 14, 20));
    const QVector3D centre = mp->stageCentre();
    const float depth = 20 * 0.3048f;
    Truss *truss = mp->addTruss();
    truss->setName(QStringLiteral("FOH Truss"));
    truss->setType(Truss::Horizontal);
    truss->setProfile(Truss::SquareTruss);
    truss->setWidth(0.29f);
    truss->setOrigin(QVector3D(centre.x() - 3.0f, depth - 0.3f, 4.5f));
    truss->setDirection(QPointF(1, 0));
    truss->setLength(6.0f);
    mp->recomputeChildTrusses();

    // ---- fixtures, stock definitions only
    struct Rig { QString name, maker, model, mode; float along; };
    const QList<Rig> rig = {
        { kSpot1, "Martin", "MAC Encore Performance", "CLD", 1.5f },
        { kSpot2, "Martin", "MAC Encore Performance", "CLD", 4.5f },
        { kShutter, "American DJ", "Focus Spot Three Z", "21 Channel", 3.0f },
        { kWash1, "Chauvet", "SlimPAR 56", "7-Ch", 0.4f },
        { kWash2, "Chauvet", "SlimPAR 56", "7-Ch", 5.6f },
    };
    quint32 address = 0;
    for (const Rig &r : rig)
    {
        QLCFixtureDef *def = cache->fixtureDef(r.maker, r.model);
        QVERIFY2(def != nullptr, qPrintable(r.maker + " " + r.model));
        QLCFixtureMode *mode = modeNamed(def, r.mode);
        QVERIFY2(mode != nullptr, qPrintable(r.model + " " + r.mode));
        Fixture *f = new Fixture(doc);
        f->setName(r.name);
        f->setFixtureDefinition(def, mode);
        f->setUniverse(0);
        f->setAddress(address);
        QVERIFY2(doc->addFixture(f), qPrintable(r.name));
        address += quint32(mode->channels().count());

        // Hung under the truss, facing upstage at the stage.
        FixtureRigProps rp = mp->fixtureRigProps(f->id());
        rp.clearMounts();
        rp.trussId = truss->id();
        rp.trussOffset = r.along;
        rp.trussMountSide = FixtureRigProps::UnderHung;
        rp.mountingType = Truss::TopHung;
        rp.panZeroDir = 0.0f;
        mp->setFixtureRigProps(f->id(), rp);
        const QVector3D at = truss->positionAt(r.along);
        mp->setFixturePosition(f->id(), 0, 0, QVector3D(at.x() * 1000.0f, at.y() * 1000.0f, 0));
    }

    for (const QPair<QString, QStringList> &g : QList<QPair<QString, QStringList>>{
             { kSpots, { kSpot1, kSpot2 } }, { kWash, { kWash1, kWash2 } } })
    {
        FixtureGroup *grp = new FixtureGroup(doc);
        grp->setName(g.first);
        QVERIFY(doc->addFixtureGroup(grp));
        for (const QString &n : g.second)
            grp->assignFixture(fixtureNamed(doc, n)->id());
    }

    // ---- the person, centre stage
    StageTarget *person = mp->addStageTarget();
    person->setName(kPerson);
    person->setKind(StageTarget::Kind::Person);
    person->setPosition(QVector3D(centre.x(), centre.y(), 0));
    person->setPersonHeight(kPersonHeight);
    person->setColor(QColor("#ffb400"));
    mp->notifyStageTargetsChanged();

    // ---- universes: the rig's sends nowhere (preview only); the pad's is
    // a controller slot that takes whichever game controller is here.
    InputOutputMap *iom = doc->inputOutputMap();
    while (iom->universesCount() < 2)
        QVERIFY(iom->addUniverse());
    iom->setUniverseName(0, QStringLiteral("U01-Bench"));
    iom->setUniverseName(1, QStringLiteral("U02-Pad"));
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        QCOMPARE(iom->outputPatchesCount(u), 0);

    // ---- palettes
    auto palette = [&](QLCPalette::PaletteType type, const QString &name) {
        QLCPalette *p = new QLCPalette(type, doc);
        p->setName(name);
        doc->addPalette(p);
        return p;
    };
    QLCPalette *full = palette(QLCPalette::Dimmer, QStringLiteral("Full"));
    full->setValue(255);
    QLCPalette *wash70 = palette(QLCPalette::Dimmer, QStringLiteral("Wash 70"));
    wash70->setValue(178);
    QLCPalette *half = palette(QLCPalette::Dimmer, QStringLiteral("Half"));
    half->setValue(128);
    QLCPalette *closed = palette(QLCPalette::Shutter, QStringLiteral("Shutter Closed"));
    closed->setValue(3);            // the 3Z's "Off" (0-7, ShutterClose)
    QLCPalette *opened = palette(QLCPalette::Shutter, QStringLiteral("Shutter Open"));
    QLCPalette *posB = palette(QLCPalette::PanTilt, QStringLiteral("Pos B"));
    posB->setValue(kPosBPan, kPosBTilt);
    QLCPalette *follow = palette(QLCPalette::Effect, QStringLiteral("Followspot"));
    follow->setScriptPath(scripts->scriptPath(QStringLiteral("followspot")));
    QVERIFY(!follow->scriptPath().isEmpty());
    follow->setEffectParamValues({ { QStringLiteral("framing"), 2.0 } });   // Waist Up
    QLCPalette *freeFly = palette(QLCPalette::Effect, QStringLiteral("Followspot Free Fly"));
    freeFly->setScriptPath(scripts->scriptPath(QStringLiteral("followspot")));
    QLCPalette *breathe = palette(QLCPalette::Effect, kHit);
    breathe->setScriptPath(scripts->scriptPath(QStringLiteral("dimmer-phaser")));
    QVERIFY(!breathe->scriptPath().isEmpty());
    breathe->setEffectParamValues({ { QStringLiteral("rate"), 0.5 }, { QStringLiteral("minDim"), 0.1 } });
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    for (const QString cmd : { "palette colour \"Blue\" #0000ff", "palette colour \"Red\" #ff0000",
                               "palette colour \"Amber\" #ffb000" })
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + ": " + view->commandMessage()));
    QLCPalette *blue = paletteNamed(doc, QStringLiteral("Blue"));
    QLCPalette *red = paletteNamed(doc, QStringLiteral("Red"));
    QLCPalette *amber = paletteNamed(doc, QStringLiteral("Amber"));
    QVERIFY(blue != nullptr && red != nullptr && amber != nullptr);
    const quint32 aim = st->aimPaletteFor(person->id());
    QVERIFY(doc->palette(aim) != nullptr);

    // ---- the focus calls: one light at a time, on the person
    FocusCalls *calls = pc->focusCalls();
    calls->clear();
    for (const QString &n : { kSpot1, kSpot2 })
    {
        FocusCall c;
        c.name = QStringLiteral("%1 on %2").arg(n, kPerson);
        c.fixtures << fixtureNamed(doc, n)->id();
        c.target.kind = FocusSession::Reference::Target;
        c.target.id = person->id();
        calls->append(c);
    }

    // ---- the production
    Target spots, wash, shutter;
    spots.groups << groupNamed(doc, kSpots)->id();
    wash.groups << groupNamed(doc, kWash)->id();
    shutter.fixtures << fixtureNamed(doc, kShutter)->id();
    auto look = [&](quint32 cue, quint32 layer, QLCPalette *p, const QString &effectKind = QString()) {
        Look l = st->lookForPalette(p->id());
        if (!effectKind.isEmpty())
            l.key = effectKey(effectKind);
        QVERIFY2(st->setLayerLook(cue, layer, l), qPrintable(p->name()));
    };
    auto addCues = [&](quint32 list, const QList<CueSpec> &specs) {
        QList<quint32> ids;
        for (int i = 0; i < specs.count(); ++i)
        {
            const quint32 id = st->addCue(list, i - 1, specs.at(i).name);
            Cue c = *st->cue(id);
            c.number = specs.at(i).number;
            QString why;
            [&]() { QVERIFY2(st->setCue(c, &why), qPrintable(specs.at(i).number + ": " + why)); }();
            ids << id;
        }
        return ids;
    };

    const quint32 prod = st->addProduction(kProduction);
    QCOMPARE(st->currentProduction(), prod);
    const quint32 mainList = st->addCueList(prod, kMain, ListMode::NonTracking);
    const quint32 secondList = st->addCueList(prod, kSecond, ListMode::NonTracking);
    const quint32 preList = st->addCueList(prod, kPreshow, ListMode::NonTracking);
    QVERIFY(st->setMainList(mainList));

    const QList<quint32> m = addCues(mainList, kMainCues);
    {   // 1 Follow Spot: the Spots follow the person, waist up
        const quint32 l = st->addLayer(m[0], spots);
        look(m[0], l, full);
        look(m[0], l, doc->palette(aim));
        look(m[0], l, follow, QStringLiteral("Position"));
    }
    {   // 2 Two Layers: the Spots and the Wash
        const quint32 l1 = st->addLayer(m[1], spots);
        look(m[1], l1, full);
        look(m[1], l1, amber);
        look(m[1], l1, doc->palette(aim));
        const quint32 l2 = st->addLayer(m[1], wash);
        look(m[1], l2, wash70);
        look(m[1], l2, blue);
    }
    {   /* 3 Shutter Closed: dimmer full behind a closed shutter, at the
           head's rest (no position of its own: move in black only sets
           what nothing else sets, so a position here would hold it) */
        const quint32 l = st->addLayer(m[2], shutter);
        look(m[2], l, full);
        look(m[2], l, closed);
        /* The wait gap: cue 3 holds 8 s, then cue 4 goes by itself. Move in
           black looks ahead only to a cue that comes on a clock; to a cue
           that waits for GO it sends nothing (CueLookahead reads the
           infinite hold as "now", inside the lead time). */
        Cue c = *st->cue(m[2]);
        c.hold = kShutterWaitMs;
        QVERIFY(st->setCue(c));
    }
    {   // 4 Shutter Opens: at B, open; move in black takes it there in 3
        const quint32 l = st->addLayer(m[3], shutter);
        look(m[3], l, full);
        look(m[3], l, opened);
        look(m[3], l, posB);
        Cue c = *st->cue(m[3]);
        c.fadeIn = 2000;
        QVERIFY(st->setCue(c));
    }
    {   // 5 Free Fly: the Followspot effect with no Aim look
        const quint32 l = st->addLayer(m[4], spots);
        look(m[4], l, full);
        look(m[4], l, freeFly, QStringLiteral("Position"));
    }
    // The hit under cue 1: the Wash breathes.
    {
        const quint32 hit = st->addHit(HitScope::Cue, m[0], kHit);
        QVERIFY(hit != invalidId());
        const quint32 l = st->addLayer(hit, wash);
        look(hit, l, full);
        look(hit, l, red);
        look(hit, l, breathe, QStringLiteral("Dimmer"));
        Cue h = *st->cue(hit);
        h.fadeIn = 500;
        h.fadeOut = 500;
        QVERIFY(st->setCue(h));
    }

    const QList<quint32> s = addCues(secondList, kSecondCues);
    for (int i = 0; i < s.count(); ++i)
    {
        const quint32 l = st->addLayer(s[i], wash);
        look(s[i], l, full);
        look(s[i], l, i == 0 ? red : blue);
    }

    const QList<quint32> p = addCues(preList, kPreshowCues);
    {   // Venue Focus: the Spots at half on the person, the calls armed
        const quint32 l = st->addLayer(p[0], spots);
        look(p[0], l, half);
        look(p[0], l, doc->palette(aim));
        QVERIFY(st->setCuesFocusCall({ p[0] }, true));
        const quint32 l2 = st->addLayer(p[1], wash);
        look(p[1], l2, half);
        look(p[1], l2, amber);
    }

    // Move in black: on for the show.
    pc->setAutoMoveInBlack(true);

    // ---- the song, in a production of its own numbered Show.Part.Iteration
    // (Pad Bench keeps the app's default numbering, which has no songs).
    const quint32 songProd = st->addProduction(kSongProduction);
    QVERIFY(st->setNumbering(songProd, Numbering::ShowPartIteration));
    const quint32 songList = st->addCueList(songProd, kSongList, ListMode::Tracking);
    QVERIFY(st->setMainList(songList));
    const QList<quint32> songCues = addCues(songList, kSongCues);
    for (int i = 0; i < songCues.count(); ++i)
    {
        const quint32 l = st->addLayer(songCues[i], wash);
        look(songCues[i], l, i % 2 == 0 ? full : half);
        look(songCues[i], l, i < 4 ? amber : red);   // Chorus In: Half Amber, not the Sting's Full Red
    }
    QString why;
    for (const SubSpec &sp : kSubCues)
    {
        const quint32 sub = st->addSubCue(songCues[3], sp.name, invalidId(), &why);
        QVERIFY2(sub != invalidId(), qPrintable(why));
        const quint32 l = st->addLayer(sub, wash);
        look(sub, l, sp.full ? full : half);
        look(sub, l, sp.colour == "Red" ? red : sp.colour == "Amber" ? amber : blue);
    }
    QList<Section> secs = st->sections(songList);
    QCOMPARE(secs.count(), 1);
    QVERIFY(st->setSectionName(songList, secs.first(), kSong));
    QCOMPARE(st->currentProduction(), prod);

    // ---- the pad's universe: whichever game controller is connected.
    // Set as Connections sets it: a virtual pad may be live in it, and one
    // may have been set up by itself while the show was built (the app's
    // auto-setup, 1.5 s after start: under load that lands in build()).
    // Either way these virtual pads must not be written into the show as
    // its input: the show keeps "any game controller".
    Universe::InputSlotDevice any;
    any.plugin = QStringLiteral("HID");
    any.anyGamepad = true;
    QVERIFY(iom->universe(1) != nullptr);
    iom->setInputSlot(1, { any }, InputOutputMap::standardChannelRoles());

    QCOMPARE(m_app->saveXML(path), QFile::NoError);

    // The venue, applied, in the file beside the show.
    VenueCorrections *venues = pc->venueCorrections();
    QCOMPARE(venues->addVenue(kVenue), kVenue);
    QVERIFY(venues->setActiveVenue(kVenue));
    QVERIFY2(venues->save(&why), qPrintable(why));
    QVERIFY(QFileInfo::exists(VenueCorrections::sidecarPath(path)));
    doc->resetModified();

    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString xml = QString::fromUtf8(f.readAll());
    QVERIFY2(!xml.contains(QStringLiteral("Wireless Controller")), "a virtual pad was saved into the show");
    QVERIFY(xml.contains(QStringLiteral("<InputSlot")));
}

/****************************************************************************
 * The check
 ****************************************************************************/

void PadBenchShow_Test::check(const QString &path, bool play)
{
    QVERIFY(open(path));
    Doc *doc = m_app->doc();
    MonitorProperties *mp = doc->monitorProperties();
    ShowTreeController *st = doc->showTree();
    ProgrammerController *pc = doc->programmer();
    InputOutputMap *iom = doc->inputOutputMap();

    // The rig.
    const QHash<QString, QString> models = {
        { kSpot1, "Martin|MAC Encore Performance|CLD" }, { kSpot2, "Martin|MAC Encore Performance|CLD" },
        { kShutter, "American DJ|Focus Spot Three Z|21 Channel" },
        { kWash1, "Chauvet|SlimPAR 56|7-Ch" }, { kWash2, "Chauvet|SlimPAR 56|7-Ch" },
    };
    QCOMPARE(doc->fixtures().count(), models.count());
    for (Fixture *fx : doc->fixtures())
    {
        QVERIFY2(models.contains(fx->name()), qPrintable(fx->name()));
        QVERIFY2(fx->fixtureDef() != nullptr && fx->fixtureMode() != nullptr, qPrintable(fx->name()));
        QCOMPARE(QStringList({ fx->fixtureDef()->manufacturer(), fx->fixtureDef()->model(),
                               fx->fixtureMode()->name() }).join('|'), models.value(fx->name()));
        QCOMPARE(fx->universe(), quint32(0));
        qInfo().noquote() << "[FIXTURE]" << fx->name() << "DMX" << fx->address() + 1 << models.value(fx->name())
                          << "at" << mp->fixtureRigPosition(fx->id());
    }
    // The Spots zoom and have an iris; the 3Z's shutter closes.
    for (const QString &n : { kSpot1, kSpot2 })
    {
        QVERIFY(fixtureNamed(doc, n) != nullptr);
        QVERIFY(out(doc, n, "Iris") >= 0);
        QVERIFY(out(doc, n, "Zoom") >= 0);
    }
    {
        Fixture *z3 = fixtureNamed(doc, kShutter);
        const QVector<quint32> closing = ShutterAutoOpen::closingShutters(z3);
        QCOMPARE(closing.count(), 1);
        bool close = false;
        for (const QLCCapability *cap : z3->channel(closing.first())->capabilities())
            close = close || ShutterAutoOpen::isCloseCapability(cap);
        QVERIFY(close);
    }
    QCOMPARE(groupNamed(doc, kSpots)->fixtureList().count(), 2);
    QCOMPARE(groupNamed(doc, kWash)->fixtureList().count(), 2);

    // The person, centre stage.
    StageTarget *person = targetNamed(doc, kPerson);
    QVERIFY(person != nullptr);
    QCOMPARE(person->kind(), StageTarget::Kind::Person);
    QVERIFY(qAbs(person->personHeight() - kPersonHeight) < 1e-3f);
    const QVector3D home = person->position();
    QVERIFY((QVector3D(home.x(), home.y(), 0) - mp->stageCentre()).length() < 0.01f);
    QVERIFY(paletteNamed(doc, QStringLiteral("Aim ") + kPerson) != nullptr);

    // Nothing goes out; the pad's universe takes any game controller.
    QVERIFY(iom->universesCount() >= 2);
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        QCOMPARE(iom->outputPatchesCount(u), 0);
    QCOMPARE(iom->getUniverseNameByID(0), QStringLiteral("U01-Bench"));
    QCOMPARE(iom->getUniverseNameByID(1), QStringLiteral("U02-Pad"));
    const QList<Universe::InputSlotDevice> slot = iom->inputSlot(1);
    QCOMPARE(slot.count(), 1);
    QVERIFY(slot.first().anyGamepad);
    QCOMPARE(slot.first().plugin, QStringLiteral("HID"));

    // The venue, applied.
    QCOMPARE(pc->venueCorrections()->activeVenue(), kVenue);
    QCOMPARE(pc->focusCalls()->count(), 2);
    QCOMPARE(pc->focusCalls()->call(0).name, kSpot1 + " on " + kPerson);
    QCOMPARE(pc->focusCalls()->call(1).name, kSpot2 + " on " + kPerson);
    QVERIFY(pc->isAutoMoveInBlack());

    // The productions and their lists.
    const Production *prod = productionNamed(st, kProduction);
    QVERIFY(prod != nullptr);
    QCOMPARE(st->currentProduction(), prod->id);
    QCOMPARE(prod->numbering, Numbering::None);
    QStringList lists;
    for (const CueList &l : prod->lists)
        if (!l.looks && !l.isSubCues())
            lists << l.name;
    QCOMPARE(lists, QStringList({ kMain, kSecond, kPreshow }));
    const CueList *mainList = listNamed(st, kProduction, kMain);
    const CueList *preList = listNamed(st, kProduction, kPreshow);
    QVERIFY(mainList != nullptr && preList != nullptr && listNamed(st, kProduction, kSecond) != nullptr);
    QCOMPARE(st->mainList(prod->id), mainList->id);
    auto sameCues = [&](const CueList *l, const QList<CueSpec> &specs) {
        QCOMPARE(l->cues.count(), specs.count());
        for (int i = 0; i < specs.count(); ++i)
        {
            QCOMPARE(l->cues.at(i).number, specs.at(i).number);
            QCOMPARE(l->cues.at(i).name, specs.at(i).name);
            QStringList layers;
            for (const Layer &ly : l->cues.at(i).layers)
                layers << (ly.name.isEmpty() ? QStringLiteral("(%1)").arg(ly.target.signature()) : ly.name);
            qInfo().noquote() << QStringLiteral("[CUE] %1 / %2 %3").arg(l->name, l->cues.at(i).number,
                                                                       l->cues.at(i).name)
                              << "layers" << l->cues.at(i).layers.count();
        }
    };
    sameCues(mainList, kMainCues);
    sameCues(listNamed(st, kProduction, kSecond), kSecondCues);
    sameCues(preList, kPreshowCues);
    QVERIFY(st->isCueFocusCall(preList->cues.first().id));

    const Cue &c1 = mainList->cues.at(0);
    QCOMPARE(c1.layers.count(), 1);
    QCOMPARE(c1.layers.first().target.groups, QList<quint32>({ groupNamed(doc, kSpots)->id() }));
    bool hasAim = false, hasFollow = false;
    for (const Look &lk : c1.layers.first().looks)
    {
        const QLCPalette *pl = lk.palettes.isEmpty() ? nullptr : doc->palette(lk.palettes.first());
        if (pl == nullptr)
            continue;
        hasAim = hasAim || (pl->type() == QLCPalette::Aim && pl->stageTargetId() == person->id());
        if (pl->type() == QLCPalette::Effect && pl->name() == QStringLiteral("Followspot"))
        {
            hasFollow = true;
            QCOMPARE(pl->effectParamValues().value(QStringLiteral("framing")), 2.0);   // Waist Up
            QVERIFY(ProgrammerController::isFollowSpotPalette(pl));
        }
    }
    QVERIFY(hasAim && hasFollow);
    QCOMPARE(mainList->cues.at(1).layers.count(), 2);
    for (const Look &lk : mainList->cues.at(4).layers.first().looks)
        for (quint32 pid : lk.palettes)
            QVERIFY(doc->palette(pid) == nullptr || doc->palette(pid)->type() != QLCPalette::Aim);
    QVERIFY(st->moveInBlackInto(mainList->cues.at(3).id));

    // The hit, under cue 1.
    const QList<quint32> hits = st->hitsAt(HitScope::Cue, c1.id);
    QCOMPARE(hits.count(), 1);
    QCOMPARE(st->cue(hits.first())->name, kHit);
    QCOMPARE(st->hitPlace(hits.first()).isEmpty(), false);
    qInfo().noquote() << "[HIT]" << kHit << "place:" << st->hitPlace(hits.first());

    // The song: a Renumber Song away from tidy.
    const Production *songProd = productionNamed(st, kSongProduction);
    QVERIFY(songProd != nullptr);
    QCOMPARE(songProd->numbering, Numbering::ShowPartIteration);
    const CueList *songList = listNamed(st, kSongProduction, kSongList);
    QVERIFY(songList != nullptr);
    const QList<Section> secs = st->sections(songList->id);
    QCOMPARE(secs.count(), 1);
    QCOMPARE(secs.first().name, kSong);
    QString why;
    const QList<ShowTreeController::Renumbered> plan = st->renumberSongPlan(songList->id, secs.first(), 1, 1,
                                                                           true, &why);
    QVERIFY2(!plan.isEmpty(), qPrintable(why));
    for (const ShowTreeController::Renumbered &r : plan)
        qInfo().noquote() << "[RENUMBER SONG]" << r.from << "->" << r.to;

    // Chorus In's three sub-cues: Sub GO has two more to play after the first.
    {
        const Cue *chorus = nullptr;
        for (const Cue &c : songList->cues)
            if (c.name == QStringLiteral("Chorus In"))
                chorus = &c;
        QVERIFY(chorus != nullptr);
        const quint32 subs = st->subCueList(chorus->id);
        QVERIFY(subs != invalidId());
        const CueList *sl = st->cueList(subs);
        QVERIFY(sl != nullptr);
        QVERIFY(!sl->firstWithGo);
        // The committed file is from before 0.7, when GO played Chorus In
        // with Chorus Sting: opened, the Sting is folded into Chorus In
        // (GO lights what it did) and Sub GO starts at Chorus Lift.
        const int folded = sl->cues.count() == kSubCues.count() - 1 ? 1 : 0;
        QCOMPARE(sl->cues.count(), kSubCues.count() - folded);
        for (int i = folded; i < kSubCues.count(); ++i)
        {
            QCOMPARE(sl->cues.at(i - folded).name, kSubCues.at(i).name);
            QVERIFY(!sl->cues.at(i - folded).follow);
            QCOMPARE(sl->cues.at(i - folded).layers.count(), 1);
        }
        QCOMPARE(st->cueNumber(*sl, 0), folded ? QStringLiteral("1.2.3.2") : QStringLiteral("1.2.3.1"));
        QCOMPARE(st->cueNumber(*sl, sl->cues.count() - 1), QStringLiteral("1.2.3.3"));
        if (folded)
            QVERIFY(!st->notesOfCue(chorus->id).isEmpty());
    }

    /* The run-through takes ~9 s of real time (cue 3 holds 8 s): played
       once, on the committed file -- the one the bench opens. The built
       show is checked to here; written out (PADBENCH_OUT) and committed,
       it is played by theCommittedShowChecksOut. */
    if (!play)
    {
        doc->resetModified();
        return;
    }

    // ---- it plays. The pad: whichever virtual pad is free takes the slot.
    QTRY_VERIFY_WITH_TIMEOUT(iom->inputSlotLive(1) == 0, 5000);
    InputPatch *ip = iom->inputPatch(1);
    QVERIFY(ip != nullptr && ip->isPatched());
    qInfo().noquote() << "[PAD]" << ip->inputName();
    QTRY_VERIFY_WITH_TIMEOUT(pc->isPanBound() && pc->isTiltBound(), 5000);
    const quint32 padLine = ip->input();

    doc->setMode(Doc::Operate);
    settle(200);
    auto go = [&](const CueList *l, int index) {
        ShowControl::Request r;
        r.command = ShowControl::Go;
        r.chaser = l->chaser;
        r.cue = l->cues.at(index).number;
        QVERIFY(m_app->runCommand(r, ShowControl::RouteRunTab));
    };

    // Cue 1: the Spots follow the person, and the stick walks her.
    go(mainList, 0);
    QTRY_VERIFY_WITH_TIMEOUT(pc->followSpotStatus().state != ProgrammerController::FollowSpotStatus::Off, 5000);
    QCOMPARE(pc->followSpotStatus().targetId, person->id());
    QTRY_VERIFY_WITH_TIMEOUT(m_app->followChip()->text().contains(QString::fromUtf8("Spots ← ") + kPerson), 3000);
    qInfo().noquote() << "[FOLLOW]" << m_app->followChip()->text();
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kSpot1, "Dimmer") > 0 && out(doc, kSpot2, "Dimmer") > 0, 5000);
    QVERIFY(st->isHitArmed(hits.first()));
    const QVector3D from = person->positionIn(mp->liveBlocking());
    QVERIFY(padInput(doc, padLine, 0, 255));       // the left stick, hard right
    QTRY_VERIFY_WITH_TIMEOUT(person->positionIn(mp->liveBlocking()).x() > from.x() + 0.2f, 8000);
    QVERIFY(padInput(doc, padLine, 0, 128));

    // Cue 2: two layers, both lit; the hit is no longer armed.
    go(mainList, 1);
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kWash1, "Dimmer") > 0 && out(doc, kWash2, "Dimmer") > 0, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kSpot1, "Dimmer") > 0, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!st->isHitArmed(hits.first()), 3000);

    // Cue 3: dimmer up, shutter closed at A; move in black takes it to B,
    // still closed.
    Fixture *z3 = fixtureNamed(doc, kShutter);
    const int panB = panValue(z3, kPosBPan);
    QVERIFY(panB > 30);
    go(mainList, 2);
    QCOMPARE(mainList->cues.at(2).hold, kShutterWaitMs);
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kShutter, "Master Dimmer") > 200, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kShutter, "Strobe/Shutter") <= 7, 3000);
    auto diag = [&]() {
        QStringList d;
        d << QStringLiteral("main chaser %1").arg(mainList->chaser);
        for (Function *f : doc->functions())
            if (f->type() == Function::ChaserType && f->isRunning())
            {
                Chaser *ch = qobject_cast<Chaser *>(f);
                d << QStringLiteral("running chaser %1 '%2' dur %3 elapsed %4")
                         .arg(f->id()).arg(f->name()).arg(ch->currentStepDuration())
                         .arg(ch->currentRunningStep().m_elapsed);
            }
        for (const CueLookahead::UpcomingCue &u : CueLookahead::upcoming(doc, 60000))
        {
            const CueOutput::FixtureCue fc = CueOutput::computeCues(doc, u.functionId).value(z3->id());
            d << QStringLiteral("upcoming fid %1 in %2 chaser %3 step %4 wants %5 lit %6 int %7 non %8")
                     .arg(u.functionId).arg(u.fireInMs).arg(u.chaserId).arg(u.step)
                     .arg(st->moveInBlackForNext(u.chaserId, u.step, u.functionId, pc->isAutoMoveInBlack()))
                     .arg(fc.lit).arg(fc.intensity).arg(fc.nonIntensity.count());
        }
        d << QStringLiteral("planned %1 gap %2 enabled %3").arg(pc->m_markPlanner->plannedCount())
                 .arg(pc->m_markPlanner->darkGapMs()).arg(pc->m_markPlanner->isEnabled());
        return d.join(QStringLiteral(" | "));
    };
    QTRY_VERIFY2_WITH_TIMEOUT(qAbs(out(doc, kShutter, "Pan Movement") - panB) <= 2
                              && out(doc, kShutter, "Strobe/Shutter") <= 7,
                              qPrintable(QStringLiteral("pan %1, B %2, shutter %3 -- %4")
                                         .arg(out(doc, kShutter, "Pan Movement")).arg(panB)
                                         .arg(out(doc, kShutter, "Strobe/Shutter")).arg(diag())), 6000);
    qInfo().noquote() << "[MIB] in cue 3 the Shutter Spot is at B, shutter"
                      << out(doc, kShutter, "Strobe/Shutter");

    // Cue 4 follows on its own after the wait: open at B.
    QTRY_VERIFY_WITH_TIMEOUT(out(doc, kShutter, "Strobe/Shutter") > 7, 12000);
    QVERIFY(qAbs(out(doc, kShutter, "Pan Movement") - panB) <= 2);
    QCOMPARE(st->runningCue(mainList->id), mainList->cues.at(3).id);

    doc->masterTimer()->stopAllFunctions();
    doc->setMode(Doc::Design);
    settle(300);
    doc->resetModified();
}

void PadBenchShow_Test::buildSaveAndCheck()
{
    QTemporaryDir dir;
    QString path = qEnvironmentVariable("PADBENCH_OUT");
    if (path.isEmpty())
        path = dir.filePath(QStringLiteral("PadBench.qlcc"));
    build(path);
    if (QTest::currentTestFailed())
        return;
    qInfo().noquote() << "[SAVED]" << path << "+" << VenueCorrections::sidecarPath(path);
    check(path, false);
}

void PadBenchShow_Test::theCommittedShowChecksOut()
{
    const QString show = QStringLiteral(PADBENCH_COMMITTED);
    // Committed, so missing is a failure (a rename or a bad archive must not
    // pass as a skip).
    QVERIFY2(QFileInfo::exists(show), qPrintable("committed show is missing: " + show));
    // A copy, venues beside it: opening it never writes into the repo.
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("PadBench.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    QVERIFY(QFile::copy(VenueCorrections::sidecarPath(show), VenueCorrections::sidecarPath(copy)));
    check(copy);
}

/****************************************************************************
 * Opening a show over one that plays
 ****************************************************************************/

namespace
{

/* What the MasterTimer still holds that is not a function of the Doc: a
   pointer it would tick after the Doc deleted it. Pointers only, never
   followed. */
int strayFunctions(Doc *doc)
{
    MasterTimer *timer = doc->masterTimer();
    QSet<Function *> live;
    for (Function *f : doc->functions())
        live.insert(f);
    QMutexLocker locker(&timer->m_functionListMutex);
    int stray = 0;
    for (Function *f : std::as_const(timer->m_startQueue))
        if (!live.contains(f))
            ++stray;
    for (Function *f : std::as_const(timer->m_functionList))
        if (!live.contains(f))
            ++stray;
    return stray;
}

} // namespace

/* File > Open over a show that plays (Design: the Workbench previewing what
   it has loaded, the Show Tree previewing a cue, cue lists running): the
   old show's functions are deleted with the timer stopped, and it starts
   again on the new show at once. Whatever the old show's teardown started
   again must not be left in the timer for it to tick freed (crash
   2026-11-13: DanceHysteria-0.6, then PadBench.qlcc). */
void PadBenchShow_Test::openingAShowOverOneThatPlays()
{
    const QString pad = QStringLiteral(PADBENCH_COMMITTED);
    const QString dance = QStringLiteral(DANCE_SHOW);
    // Both are committed: a missing one is a failure, not a skip.
    QVERIFY2(QFileInfo::exists(pad), qPrintable("committed show is missing: " + pad));
    QVERIFY2(QFileInfo::exists(dance), qPrintable("committed show is missing: " + dance));
    QTemporaryDir dir;
    const QString padCopy = dir.filePath(QStringLiteral("PadBench.qlcc"));
    const QString danceCopy = dir.filePath(QStringLiteral("Dance.qlcc"));
    QVERIFY(QFile::copy(pad, padCopy));
    QVERIFY(QFile::copy(VenueCorrections::sidecarPath(pad), VenueCorrections::sidecarPath(padCopy)));
    QVERIFY(QFile::copy(dance, danceCopy));

    Doc *doc = m_app->doc();
    m_app->setWorkspaceView(App::EverythingView, false);
    ProgrammingManager *pm = ProgrammingManager::instance();
    QVERIFY(pm != nullptr);

    int strayAtCleared = -1;
    QMetaObject::Connection cleared = connect(doc, &Doc::cleared, this, [&]() {
        strayAtCleared = qMax(strayAtCleared, strayFunctions(doc));
    });
    auto restore = qScopeGuard([&]() { disconnect(cleared); });

    /* Open the way File > Open does: no Stop all first, the timer running. */
    auto openOver = [&](const QString &path) {
        doc->resetModified();
        m_app->clearDocument();
        QCOMPARE(m_app->loadShowFile(path, App::NoRecovery), QFile::NoError);
        doc->resetModified();
        QCOMPARE(doc->mode(), Doc::Design);
        // The new show plays a while on the timer's thread.
        settle(60);
        QCOMPARE(strayFunctions(doc), 0);
    };

    QVERIFY(m_app->loadShowFile(danceCopy, App::NoRecovery) == QFile::NoError);
    doc->setMode(Doc::Design);
    settle(50);

    /* Two rounds, each two opens (the dance show is the slow one to load):
       round 0 the cue open in context, round 1 Solo with a list GO'd and
       the dance show's lists running. The cue open in the Workbench
       previews it (TreeCueStack), so a bare previewCue() adds nothing. */
    const int rounds = 2;
    for (int round = 0; round < rounds; ++round)
    {
        /* The dance show: Build's Workbench previews one function of each
           kind in turn; on odd rounds its cue lists run too. */
        m_app->switchToTabContaining(pm);
        QList<quint32> picks;
        for (Function::Type type : { Function::CollectionType, Function::ChaserType, Function::SceneType,
                                     Function::RGBMatrixType, Function::EFXType })
        {
            const QList<Function *> of = doc->functionsByType(type);
            if (!of.isEmpty())
                picks << of.at(round % of.size())->id();
        }
        QVERIFY(!picks.isEmpty());
        pm->showFunction(picks.at(round % picks.size()));
        if (round % 2 == 1)
            for (Function *f : doc->functionsByType(Function::ChaserType))
                f->start(doc->masterTimer(), FunctionParent::master());
        settle(80);

        /* Over it, PadBench. */
        openOver(padCopy);
        QCOMPARE(strayAtCleared, 0);

        /* PadBench: the Show Tree previews a cue; on odd rounds a list
           runs (GO) under it, and the Workbench walks a chaser. */
        QList<quint32> cues;
        QList<quint32> lists;
        for (const ShowTree::Production &p : doc->showTree()->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                lists << l.chaser;
                for (const ShowTree::Cue &c : l.cues)
                    cues << c.id;
            }
        QVERIFY(!cues.isEmpty());
        const quint32 cue = cues.at(round % cues.size());
        {
            /* The cue open in the Show Tree's Workbench, playing in context
               -- or Solo, one layer of it. */
            ShowTreeView *tree = ShowTreeView::instance();
            QVERIFY(tree != nullptr);
            m_app->switchToTabContaining(tree);
            settle();
            QVERIFY(tree->openInWorkbench(cue));
            settle(30);
            Workbench *bench = tree->dockedWorkbench();
            QVERIFY(bench != nullptr && bench->stack() != nullptr);
            if (round == 1)
            {
                bench->stack()->setFocusLayer(0);
                bench->stack()->setSolo(true);
            }
        }
        if (round % 2 == 1)
        {
            if (Chaser *ch = qobject_cast<Chaser *>(doc->function(lists.first())))
                doc->showControl()->go(ch, 0);
            const QList<Function *> chasers = doc->functionsByType(Function::ChaserType);
            if (!chasers.isEmpty())
                pm->showFunction(chasers.at(round % chasers.size())->id());
        }
        settle(80);

        /* And the dance show over that. */
        openOver(danceCopy);
        QCOMPARE(strayAtCleared, 0);
    }
    doc->masterTimer()->stopAllFunctions();
    settle(50);
}

void PadBenchShow_Test::padRunWithTheFollowSpotPlaying()
{
    const QString show = QStringLiteral(PADBENCH_COMMITTED);
    // Committed, so missing is a failure (a rename or a bad archive must not
    // pass as a skip).
    QVERIFY2(QFileInfo::exists(show), qPrintable("committed show is missing: " + show));
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("PadBench.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    QVERIFY(QFile::copy(VenueCorrections::sidecarPath(show), VenueCorrections::sidecarPath(copy)));
    QVERIFY(open(copy));

    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ProgrammerController *pc = doc->programmer();
    InputOutputMap *iom = doc->inputOutputMap();
    PadRun *run = pc->padRun();

    // The pad: whichever virtual pad is free takes the "any game controller" slot.
    QTRY_VERIFY_WITH_TIMEOUT(iom->inputSlotLive(1) == 0, 5000);
    InputPatch *ip = iom->inputPatch(1);
    QVERIFY(ip != nullptr && ip->isPatched());
    const quint32 padLine = ip->input();
    QTRY_VERIFY_WITH_TIMEOUT(pc->isPanBound() && pc->isTiltBound(), 5000);
    qInfo().noquote() << "[PAD RUN] pad" << ip->inputName();
    /* The bench Mac's feedback: lights only -- nothing is said aloud, so
       what a press could not do must be on the screen. */
    pc->setOperatorFeedback(ControllerScheme::LightsFeedback);

    // The profile's channels (playstation.qxhid / xbox.qxhid): the six axes, then the buttons.
    const quint32 kA = 6, kLB = 10, kView = 12, kLS = 14, kDpadUp = 17, kDpadDown = 18;
    auto press = [&](quint32 ch, uchar v) {
        QVERIFY(padInput(doc, padLine, ch, v));
        settle(60);
    };
    auto tap = [&](quint32 ch) { press(ch, 255); press(ch, 0); };

    // Top bar > Operate; Main cue 1: the follow spot plays.
    doc->setMode(Doc::Operate);
    settle(100);
    const CueList *mainList = listNamed(st, kProduction, kMain);
    QVERIFY(mainList != nullptr);
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = mainList->chaser;
    r.cue = mainList->cues.at(0).number;
    QVERIFY(m_app->runCommand(r, ShowControl::RouteRunTab));
    QTRY_VERIFY_WITH_TIMEOUT(pc->followSpotStatus().state != ProgrammerController::FollowSpotStatus::Off, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(mainList->id), mainList->cues.at(0).id, 3000);

    // The follow-spot checks first, in Tools, as on the bench: speed, facing, Centre Sticks.
    QToolButton *padBtn = m_app->findChild<QToolButton *>(QStringLiteral("crPadRun"));
    QVERIFY(padBtn != nullptr);
    if (run->isEnabled())
        padBtn->click();
    QCOMPARE(padBtn->text(), QStringLiteral("Pad: Tools"));
    QLabel *chip = m_app->padRoleChip();
    QVERIFY(chip != nullptr);
    QVERIFY(chip->isHidden());              // Tools: nothing to report (UX-23)
    tap(kDpadUp);
    tap(kDpadDown);
    tap(kLS);                               // L3 held and let go: the facing, unchanged
    press(kView, 255);                      // View + LS: Centre Sticks
    tap(kLS);
    press(kView, 0);
    settle(100);

    // The Run tab's button from Pad: Tools to Pad: Run; the footer says it too.
    padBtn->click();
    QVERIFY(run->isEnabled());
    QCOMPARE(padBtn->text(), QStringLiteral("Pad: Run"));
    QTRY_VERIFY_WITH_TIMEOUT(chip->isVisible(), 2000);
    QCOMPARE(chip->text(), QStringLiteral("Pad: Run"));
    QVERIFY(m_app->followChip()->isVisible());  // beside the follow spot's
    // Hover: the button map in this pad's names, the same text as the Run tab's button.
    QCOMPARE(chip->toolTip(), padBtn->toolTip());
    QVERIFY2(chip->toolTip().contains(QStringLiteral("Pad: Run")), qPrintable(chip->toolTip()));
    QVERIFY2(chip->toolTip().contains(QStringLiteral("<b>L1</b>"))
                 && chip->toolTip().contains(QStringLiteral("<b>Cross</b>"))
                 && !chip->toolTip().contains(QStringLiteral("<b>LB</b>")),
             qPrintable(chip->toolTip()));
    qInfo().noquote() << "[PAD RUN] tooltip:" << chip->toolTip();

    QSignalSpy said(pc, &ProgrammerController::operatorAnnounce);
    auto heard = [&said](const QString &part) {
        for (const QList<QVariant> &a : said)
            if (a.first().toString().contains(part))
                return true;
        return false;
    };

    /* The pad's controls by their role, whatever channels this pad's
       profile gives them. */
    auto chOf = [&](GamepadRole::Role role) {
        for (quint32 ch = 0; ch < 40; ++ch)
            if (GamepadRole::Role(pc->controllerRole(1, ch)) == role)
                return ch;
        return quint32(UINT_MAX);
    };
    const quint32 kB = chOf(GamepadRole::B), kX = chOf(GamepadRole::X), kRB = chOf(GamepadRole::RB),
                  kLT = chOf(GamepadRole::LeftTrigger), kRT = chOf(GamepadRole::RightTrigger),
                  kMenu = chOf(GamepadRole::Start);
    for (quint32 ch : { kB, kX, kRB, kLT, kRT, kMenu })
        QVERIFY(ch != UINT_MAX);
    QCOMPARE(chOf(GamepadRole::A), kA);
    QCOMPARE(chOf(GamepadRole::LB), kLB);

    /* Rule 2, one state on every surface: the Run tab's button, the frame
       round the Run tab, the footer's chip and the pad's light, in the
       state's colour or in none -- checked together, every time. */
    QWidget *runTab = padBtn;
    while (runTab != nullptr && QLatin1String(runTab->metaObject()->className()) != QLatin1String("CueRunner"))
        runTab = runTab->parentWidget();
    QVERIFY(runTab != nullptr);
    auto surfaces = [&](const QString &words, const QColor &colour, const char *when) {
        QTRY_VERIFY2_WITH_TIMEOUT(padBtn->text() == words, qPrintable(QStringLiteral("%1: button %2")
                                  .arg(QLatin1String(when), padBtn->text())), 2000);
        QVERIFY2(chip->text().startsWith(words), qPrintable(QStringLiteral("%1: chip %2").arg(QLatin1String(when), chip->text())));
        QVERIFY2(run->roleText() == words, when);
        const QString name = colour.isValid() ? colour.name() : QString();
        QVERIFY2(colour.isValid() ? padBtn->styleSheet().contains(name) : padBtn->styleSheet().isEmpty(), when);
        QVERIFY2(frameIs(runTab, colour), when);
        QVERIFY2(colour.isValid() ? chip->styleSheet().contains(name)
                                  : !chip->styleSheet().contains(QStringLiteral("background")), when);
        QVERIFY2(run->stateColour() == colour, when);
        if (run->state() != PadRun::ToolHasPad && !run->isPlaying())
            QVERIFY2(pc->padLight() == colour, when);
    };
    auto chord = [&](bool on) {
        press(kLB, 255);
        press(kRB, 255);
        QTRY_VERIFY_WITH_TIMEOUT(run->isArmed() == on, 3000);
        press(kRB, 0);
        press(kLB, 0);
        QVERIFY(run->isArmed() == on);
    };
    auto with = [&](quint32 trigger, quint32 button) {
        press(trigger, 255);
        tap(button);
        press(trigger, 0);
    };
    surfaces(QStringLiteral("Pad: Run"), QColor(), "the Run role, not armed");
    const quint32 cue1 = mainList->cues.at(0).id, cue2 = mainList->cues.at(1).id;

    // 1. A (Cross) alone, and L2 + A, not armed: nothing plays; the footer
    //    says how to arm -- lights only, so not aloud.
    tap(kA);
    QTRY_VERIFY2_WITH_TIMEOUT(chip->text().contains(QStringLiteral("Not armed")),
                              qPrintable(QStringLiteral("chip: %1, role %2").arg(chip->text())
                                         .arg(pc->controllerRole(1, kA))), 2000);
    qInfo().noquote() << "[PAD RUN] unarmed, footer:" << chip->text();
    QVERIFY(!heard(QStringLiteral("Not armed")));
    with(kLT, kA);
    QCOMPARE(st->runningCue(mainList->id), cue1);
    // With the voice on, it is said as well.
    pc->setOperatorFeedback(ControllerScheme::BothFeedback);
    tap(kA);
    QTRY_VERIFY_WITH_TIMEOUT(heard(QStringLiteral("Not armed")), 2000);
    QCOMPARE(st->runningCue(mainList->id), cue1);

    // 2. One bumper held: nothing. Both held: ARMED, everywhere, and it
    //    stays armed with both let go.
    press(kLB, 255);
    settle(PadRun::armChordMs() + 200);
    press(kLB, 0);
    QVERIFY(!run->isArmed());
    chord(true);
    surfaces(QStringLiteral("Pad: ARMED"), PadRun::armedColour(), "armed");

    // 3. Armed, A alone: nothing, and the footer says what GO is. L2 (the
    //    safety) held + A: GO, to cue 2.
    tap(kA);
    QTRY_VERIFY2_WITH_TIMEOUT(chip->text().contains(QStringLiteral("GO is")), qPrintable(chip->text()), 2000);
    with(kLT, kA);
    QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(mainList->id), cue2, 3000);
    QVERIFY(run->isArmed());
    // L2 + B: back to cue 1; and forward again.
    with(kLT, kB);
    QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(mainList->id), cue1, 3000);
    with(kLT, kA);
    QTRY_COMPARE_WITH_TIMEOUT(st->runningCue(mainList->id), cue2, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!run->isPlaying(), 8000);
    surfaces(QStringLiteral("Pad: ARMED"), PadRun::armedColour(), "armed, after the GOs");

    /* The press sweep, armed and not: every control of this pad, alone,
       with the follow spot playing. Rule 3: none arms or disarms. Rule 4:
       none moves the show. And the role never leaves Run. */
    /* (The chord's time shortened for the sweep, so each control is held
       past it without the sweep taking a minute; put back after.) */
    const int sweepChordMs = 100;
    run->setArmChordMs(sweepChordMs);
    for (bool armed : { true, false })
    {
        if (run->isArmed() != armed)
            chord(armed);
        const QString words = armed ? QStringLiteral("Pad: ARMED") : QStringLiteral("Pad: Run");
        QStringList table;
        for (quint32 ch = 0; ch < 40; ++ch)
        {
            const GamepadRole::Role role = GamepadRole::Role(pc->controllerRole(1, ch));
            // View and Menu make the role chord; Menu alone is checked below.
            if (role == GamepadRole::None || role == GamepadRole::Back || role == GamepadRole::Start)
                continue;
            const bool trigger = role == GamepadRole::LeftTrigger || role == GamepadRole::RightTrigger;
            const bool axis = !trigger && (GamepadRole::isAxis(role) || GamepadRole::isTouch(role));
            const uchar rest = axis ? 128 : 0;
            QVERIFY(padInput(doc, padLine, ch, axis ? 220 : 255));
            settle(sweepChordMs + 60);              // held past the chord's time
            const QString during = chip->isVisible() ? chip->text() : QStringLiteral("(hidden)");
            const bool ok = run->isEnabled() && run->holder().isEmpty() && !run->isWalking()
                            && run->isArmed() == armed;
            QVERIFY(padInput(doc, padLine, ch, rest));
            settle(30);
            table << QStringLiteral("ch %1 role %2: %3 enabled=%4 armed=%5 holder='%6' walking=%7")
                         .arg(ch).arg(int(role)).arg(during).arg(run->isEnabled()).arg(run->isArmed())
                         .arg(run->holder()).arg(run->isWalking());
            QVERIFY2(ok, qPrintable(table.last()));
            QVERIFY2(run->isArmed() == armed, qPrintable(table.last()));
            QVERIFY2(during.startsWith(words), qPrintable(table.last()));
            QVERIFY2(st->runningCue(mainList->id) == cue2, qPrintable(table.last()));
            // The pad picks no list: nothing to say about one.
            QVERIFY2(!during.contains(QStringLiteral("List: ")), qPrintable(table.last()));
            // A press that lacks the arm, or its trigger, says so beside the role.
            if (role == GamepadRole::A || role == GamepadRole::B || role == GamepadRole::X || role == GamepadRole::Y)
                QVERIFY2(during.contains(armed ? QStringLiteral(" held and ") : QStringLiteral("Not armed")),
                         qPrintable(table.last()));
        }
        qInfo().noquote() << QStringLiteral("[PAD RUN] sweep, %1:\n").arg(words) + table.join('\n');
        surfaces(words, armed ? PadRun::armedColour() : QColor(), "after the sweep");
    }

    run->setArmChordMs(PadRun::armChordMs());

    // Menu alone, not armed: Walk, plainly; Menu again: back to Run.
    tap(kMenu);
    qInfo().noquote() << "[PAD RUN] after Menu:" << chip->text() << run->isWalking() << run->holder();
    if (run->isWalking())
    {
        QVERIFY2(chip->text().contains(QStringLiteral("to go back")), qPrintable(chip->text()));
        tap(kMenu);
    }
    surfaces(QStringLiteral("Pad: Run"), QColor(), "after the walk");
    QVERIFY(run->isEnabled());
    // Armed, Menu walks nothing and the arm stays.
    chord(true);
    tap(kMenu);
    QVERIFY(!run->isWalking());
    surfaces(QStringLiteral("Pad: ARMED"), PadRun::armedColour(), "Menu while armed");

    /* A tool started on the laptop has the pad until it ends ("The tools
       win"): the button and the footer name it, rather than a pad that
       seems dead -- and the arm drops with it, on every surface at once.
       Focus this cue, quietly, on the cue running. */
    QString why;
    QVERIFY2(pc->refineSession()->start(cue2, 0xFFFFFFFF, &why), qPrintable(why));
    surfaces(QStringLiteral("Pad: Focus This Cue"), QColor(), "a tool has the pad");
    QVERIFY(!run->isArmed());
    QVERIFY(chip->toolTip().contains(QStringLiteral("has the controller</b> until it ends")));
    press(kLB, 255);
    press(kRB, 255);
    settle(PadRun::armChordMs() + 200);
    QVERIFY(!run->isArmed());
    press(kRB, 0);
    press(kLB, 0);
    pc->refineSession()->stop();
    surfaces(QStringLiteral("Pad: Run"), QColor(), "the tool ended");

    /* The emergency stop: both bumpers and both triggers. Everything
       stops, the arm drops, and every surface is red until armed again. */
    chord(true);
    press(kLB, 255);
    press(kRB, 255);
    press(kLT, 255);
    QVERIFY(run->isArmed());                // three of the four: nothing yet
    press(kRT, 255);
    surfaces(QStringLiteral("Pad: STOPPED"), PadRun::stoppedColour(), "the emergency stop");
    QVERIFY(!run->isArmed());
    QTRY_VERIFY_WITH_TIMEOUT(st->runningCue(mainList->id) != cue2, 3000);
    press(kRB, 0);
    press(kLB, 0);
    press(kRT, 0);
    press(kLT, 0);
    surfaces(QStringLiteral("Pad: STOPPED"), PadRun::stoppedColour(), "the four let go");
    /* Armed again: the red is gone from the pad, but the footer still
       holds the show -- every surface says so, in the arm's colour. A GO
       brings the show back, and with it plain ARMED. */
    chord(true);
    surfaces(QString::fromUtf8("Pad: ARMED \u00B7 held: LT + A brings the show back"), PadRun::armedColour(),
             "armed after the stop");
    with(kLT, kA);
    QTRY_VERIFY_WITH_TIMEOUT(st->runningCue(mainList->id) != ShowTree::invalidId(), 3000);
    surfaces(QStringLiteral("Pad: ARMED"), PadRun::armedColour(), "the GO after the stop");
    chord(false);
    surfaces(QStringLiteral("Pad: Run"), QColor(), "disarmed");

    // At the smallest window the Pad chip is whole, beside the Follow chip.
    m_app->resize(1024, 640);
    settle(400);
    QTRY_VERIFY2_WITH_TIMEOUT(chip->isVisible() && !chip->property("statusSqueezed").toBool()
                              && chip->width() > 0,
                              qPrintable(QStringLiteral("chip %1 wide, squeezed %2")
                                         .arg(chip->width()).arg(chip->property("statusSqueezed").toBool())),
                              2000);
    qInfo().noquote() << "[PAD RUN] at 1024: pad chip" << chip->width() << "px, follow chip"
                      << m_app->followChip()->text().remove(QRegularExpression(QStringLiteral("<[^>]*>")));

    padBtn->click();        // back to Tools: the chip goes
    QTRY_VERIFY_WITH_TIMEOUT(chip->isHidden(), 2000);
    m_app->resize(1280, 800);
    doc->masterTimer()->stopAllFunctions();
    doc->setMode(Doc::Design);
    settle(300);
    doc->resetModified();
}

int main(int argc, char **argv)
{
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    PadBenchShow_Test test;
    return QTest::qExec(&test, argc, argv);
}
