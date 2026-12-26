/*
  Q Light Controller Plus - Unit test
  deskjobs_test.cpp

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

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSignalSpy>
#include <QXmlStreamWriter>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QBuffer>
#include <QSettings>
#include <QFile>
#include <QtTest>

#include "deskjobs_test.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include <climits>
#include <QUrl>
#include "surfacepages.h"
#include "resource_paths.h"
#include "outputrulekeeper.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "surfacelayout.h"
#include "fixturegroup.h"
#include "showoperate.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "hitbuttons.h"
#include "inputpatch.h"
#include "qlcfile.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "boardcueedit.h"
#include "encoderbank.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

using D = DeskRecord;
using CM = ControlMap;

namespace
{
// The iCON P1-M and the X-Touch (Mackie Control numbers, their profiles).
const quint32 kSubGo = 182;     // F1
const quint32 kBlind = 185;     // F4
const quint32 kBlackout = 187;  // F6
const quint32 kFadeStop = 188;  // F7 (Shift+)
const quint32 kFreeKey = 136;   // SOLO 1: a key the type gives no job (LOOP is Record into Cue)
const quint32 kStop = 221;
const quint32 kGo = 222;
const quint32 kRecord = 223;    // the P1-M's stop chord: STOP + RECORD
const quint32 kLatch = 206;     // the P1-M's Shift
const quint32 kFader1 = 513;
const quint32 kLoopKey = 214;   // LOOP: Record into Cue
const quint32 kFastForward = 220;   // FF: Update Cue (LATCH+)

quint64 controlKey(quint32 u, quint32 ch)
{
    return (quint64(u) << 32) | ch;
}
}

void DeskJobs_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void DeskJobs_Test::init()
{
    // This test's own settings (m_settings): every test starts from none (the desk, the page keys, the sets).
    QSettings().clear();
    m_doc = new Doc(this);
    QDir dir("../iopluginstub");
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_nameOverride = "MIDI";
    m_stub->m_lineNames = QStringList() << "iCON P1-M Port 1" << "X-Touch" << "APC MINI";
    m_stub->m_lineLocations.clear();
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (const char *f : { "iCON-P1-M.qxi", "Behringer-X-Touch.qxi", "Akai-APCMini.qxi" })
    {
        QLCInputProfile *p = QLCInputProfile::loader(QString(INTERNAL_PROFILEDIR) + QString(f));
        QVERIFY2(p != nullptr, f);
        if (!iom->addProfile(p))
            delete p;
    }
}

void DeskJobs_Test::cleanup()
{
    if (m_stub != nullptr)
    {
        m_stub->m_nameOverride.clear();
        m_stub->m_lineNames.clear();
        m_stub->m_lineLocations.clear();
    }
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

void DeskJobs_Test::patchBoards(bool both)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0));
    QVERIFY(iom->setInputProfile(0, QStringLiteral("iCON P1-M")));
    if (both)
    {
        QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
        QVERIFY(iom->setInputProfile(1, QStringLiteral("Behringer X-Touch")));
    }
    m_doc->deskRecord()->rebind();
    QCoreApplication::processEvents();
}

void DeskJobs_Test::patchMk2()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_stub->m_lineNames << "APC mini mk2";
    QLCInputProfile *p = QLCInputProfile::loader(QString(INTERNAL_PROFILEDIR) + "Akai-APCMini-mk2.qxi");
    QVERIFY(p != nullptr);
    if (!iom->addProfile(p))
        delete p;
    QVERIFY(iom->setInputPatch(3, m_stub->name(), QString(), 3));
    QVERIFY(iom->setInputProfile(3, QStringLiteral("Akai APC Mini mk2")));
    QCoreApplication::processEvents();
}

void DeskJobs_Test::send(quint32 universe, quint32 channel, uchar value)
{
    emit m_doc->inputOutputMap()->inputValueChanged(universe, channel, value);
    QCoreApplication::processEvents();
}

void DeskJobs_Test::press(quint32 universe, quint32 channel)
{
    send(universe, channel, 127);
    send(universe, channel, 0);
}

/*****************************************************************************
 * S3a: one source for a type's fixed controls (Q435 A)
 *****************************************************************************/

/* No shipped drawing names a role or a console job: the type's profile
   does (<Role>); the layout only draws, and seeds the show's group strips. */
void DeskJobs_Test::noLayoutNamesARoleOrConsoleJob()
{
    int files = 0;
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        ++files;
        QVERIFY2(!root.contains(QStringLiteral("roles")), qPrintable(file + ": names roles"));
        for (const QJsonValue &v : root.value(QStringLiteral("jobs")).toArray())
        {
            const QString job = v.toObject().value(QStringLiteral("job")).toString();
            QVERIFY2(job == QLatin1String("groupLevel") || job == QLatin1String("flashGroup"),
                     qPrintable(file + ": names console job " + job));
        }
    }
    QVERIFY(files >= 10);
}

/* The roles a drawing gives are its type profile's, and the console keys
   come from there too; each layout holds to its profile. */
void DeskJobs_Test::theLayoutsRolesAreTheProfiles()
{
    const SurfaceLayout p1m = SurfaceLayout::forProfile(QStringLiteral("iCON P1-M"));
    QVERIFY(p1m.isValid());
    QCOMPARE(p1m.roleChannel(QStringLiteral("go")), kGo);
    QCOMPARE(p1m.roleChannel(QStringLiteral("stop")), kStop);
    QCOMPARE(p1m.roleChannel(QStringLiteral("gm")), (8u << 12) | 513u);
    QCOMPARE(p1m.consoleRoles().size(), 10);
    bool blackout = false;
    for (const SurfaceLayout::Role &r : p1m.consoleRoles())
        blackout = blackout || (r.channel == kBlackout && r.role == QLatin1String("Blackout") && r.seed);
    QVERIFY(blackout);
    // The APC40 mkII's roles were its drawing's only: now its profile's.
    const SurfaceLayout apc40 = SurfaceLayout::forProfile(QStringLiteral("Akai APC40 mkII"));
    QVERIFY(apc40.isValid());
    QCOMPARE(apc40.roleChannel(QStringLiteral("go")), 219u);
    QCOMPARE(apc40.roleChannel(QStringLiteral("gm")), 14u);
    // The PMJ's are its overlay's: drawn, never seeded.
    const SurfaceLayout pmj = SurfaceLayout::forProfile(QStringLiteral("PMJ Black 1"));
    QVERIFY(pmj.isValid());
    QVERIFY(!pmj.seedsRoles());
    for (const SurfaceLayout::Role &r : pmj.roles())
        QVERIFY(!r.seed);
    for (const SurfaceLayout::Role &r : pmj.consoleRoles())
        QVERIFY(!r.seed);
    // Every drawing against its type: a console key is a key, never a role's, the Shift or the stop chord.
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        const SurfaceLayout l = SurfaceLayout::fromFile(file);
        if (!l.isValid())
            continue;
        QString name = QFileInfo(file).fileName();
        name.chop(int(qstrlen(".layout.json")));
        QScopedPointer<QLCInputProfile> prof(QLCInputProfile::loader(SurfaceLayout::builtInTypePath(name + ".qxi")));
        QVERIFY2(!prof.isNull(), qPrintable(name));
        const QStringList problems = l.selfTest(prof.data());
        QVERIFY2(problems.isEmpty(), qPrintable(name + ": " + problems.join("; ")));
        QVERIFY2(prof->roleProblems().isEmpty(), qPrintable(name + ": " + prof->roleProblems().join("; ")));
    }
}

/* A board with no drawing (the APC mini mk1): its profile's roles are never
   learned by themselves on a connect (nothing says how it guards its stop,
   and its keys may be the show's). Its Set Up offers GO, Back and the Grand
   Master -- never STOP -- and skips, naming it, a control the show uses.
   Before this fix the connect learned all four, STOP on a bare Scene 8. */
void DeskJobs_Test::aBoardWithNoDrawingIsOfferedItsRolesNeverSeeded()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(!SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini")).isValid());
    QVERIFY(iom->setInputPatch(2, m_stub->name(), QString(), 2));
    QVERIFY(iom->setInputProfile(2, QStringLiteral("Akai APC Mini")));
    QCoreApplication::processEvents();
    D *desk = m_doc->deskRecord();
    QVERIFY2(!desk->anySet(), "a board with no drawing took this computer's roles by itself");
    const QList<SurfaceLayout::Role> offered = desk->offeredTypeRoles(2);
    QStringList keys;
    for (const SurfaceLayout::Role &r : offered)
        keys << r.role;
    QCOMPARE(keys.size(), 3);
    QVERIFY(keys.contains(QStringLiteral("go")) && keys.contains(QStringLiteral("back")) && keys.contains(QStringLiteral("gm")));
    QVERIFY(!keys.contains(QStringLiteral("stop")));
    // A drawn board offers nothing here: its set-up gives its roles.
    QVERIFY(desk->offeredTypeRoles(0).isEmpty());
    // Never while the show runs.
    m_doc->setMode(Doc::Operate);
    QStringList notes;
    QVERIFY(desk->useTypeRoles(2, QSet<quint32>(), &notes).isEmpty());
    QVERIFY(!desk->anySet());
    m_doc->setMode(Doc::Design);
    QCoreApplication::processEvents();
    // The show's trigger on Back's key, a widget on the fader (what the UI found): both left, named.
    m_doc->controlMap()->setBinding(CM::Binding(2, 211, CM::job(CM::BlindTarget)));
    notes.clear();
    const QList<D::Role> got = desk->useTypeRoles(2, QSet<quint32>() << 56u, &notes);
    QCOMPARE(got, QList<D::Role>() << D::Go);
    QCOMPARE(desk->binding(D::Go).channel, 210u);
    QVERIFY(desk->isLive(D::Go));
    QVERIFY(!desk->isSet(D::Back));
    QVERIFY(!desk->isSet(D::GrandMaster));
    QVERIFY(!desk->isSet(D::Stop));
    const QString said = notes.join('\n');
    QVERIFY2(said.contains(QStringLiteral("Back not given")) && said.contains(QStringLiteral("Blind")), qPrintable(said));
    QVERIFY2(said.contains(QStringLiteral("Grand Master not given")), qPrintable(said));
    QVERIFY2(said.contains(QStringLiteral("STOP: learn it in All Surfaces")), qPrintable(said));
}

/*****************************************************************************
 * S3b: console jobs per computer (Q431 A, Q432 A, Q434 A)
 *****************************************************************************/

void DeskJobs_Test::consoleJobsAreSeededForTheBoard()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    const QString id = desk->identityOfUniverse(0);
    QVERIFY(!id.isEmpty());
    QCOMPARE(desk->jobsOf(id).size(), 10);
    QString job;
    QVERIFY(desk->isDeskJobControl(0, kBlackout, &job));
    QCOMPARE(job, QStringLiteral("blackout"));
    QVERIFY(desk->isDeskJobControl(0, kFadeStop, &job));
    QCOMPARE(job, QStringLiteral("fadeStop:5"));
    QVERIFY(desk->isDeskJobControl(0, kSubGo, &job));
    QCOMPARE(job, QStringLiteral("subGo"));
    // The map holds each as a binding it never saves: the show binds nothing.
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->deskJobOn(0, kBlackout) != nullptr);
    QCOMPARE(cm->deskJobOn(0, kBlackout)->target, CM::job(CM::BlackoutTarget));
    QVERIFY(cm->isEmpty());
    // Seeded once: cleared, it stays cleared on the next patch.
    QVERIFY(desk->clearJob(0, kSubGo));
    desk->seedDefaults();
    QVERIFY(!desk->isDeskJobControl(0, kSubGo));
}

void DeskJobs_Test::recordAndUpdateAreSeededOnTheirBoards()
{
    patchBoards(true);
    patchMk2();
    D *desk = m_doc->deskRecord();
    desk->rebind();
    QCoreApplication::processEvents();
    QString job;
    QVERIFY(desk->isDeskJobControl(0, kLoopKey, &job));
    QCOMPARE(job, QStringLiteral("recordCue"));
    QVERIFY(desk->isDeskJobControl(0, kFastForward, &job));
    QCOMPARE(job, QStringLiteral("updateCue"));
    // The P1-M's RECORD is half of its stop chord: never a console key.
    QVERIFY(!desk->isDeskJobControl(0, kRecord));
    QVERIFY(!desk->jobRefusal(0, kRecord, QStringLiteral("recordCue")).isEmpty());
    // The X-Touch: RECORD and REPLACE.
    QVERIFY(desk->isDeskJobControl(1, kRecord, &job));
    QCOMPARE(job, QStringLiteral("recordCue"));
    QVERIFY(desk->isDeskJobControl(1, 216, &job));
    QCOMPARE(job, QStringLiteral("updateCue"));
    // The APC mini mk2: Scene 4 and Scene 5 (Shift + Scene 5 updates).
    QTRY_VERIFY(desk->isDeskJobControl(3, 243, &job));
    QCOMPARE(job, QStringLiteral("recordCue"));
    QVERIFY(desk->isDeskJobControl(3, 244, &job));
    QCOMPARE(job, QStringLiteral("updateCue"));
    // Update takes two controls: refused on a board with no Shift.
    QVERIFY(CM::isGuardedJob(CM::UpdateCueTarget));
    QVERIFY(!CM::isGuardedJob(CM::RecordCueTarget));
    QVERIFY(CM::isConsoleJob(CM::RecordCueTarget) && CM::isConsoleJob(CM::UpdateCueTarget));
}

void DeskJobs_Test::aBoardSeededBeforeGetsRecordAndUpdateOnce()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    const QString id = desk->identityOfUniverse(0);
    QVERIFY(desk->isDeskJobControl(0, kLoopKey));
    // An older build's computer: the board seeded, without the two, F1 cleared by hand.
    QVERIFY(desk->clearJob(0, kLoopKey));
    QVERIFY(desk->clearJob(0, kFastForward));
    QVERIFY(desk->clearJob(0, kSubGo));
    QSettings().remove(D::settingsGroup() + QStringLiteral("/seededCueJobs"));
    desk->seedDefaults();
    QCoreApplication::processEvents();
    QVERIFY2(desk->isDeskJobControl(0, kLoopKey), "a board seeded before Record into Cue never got it");
    QVERIFY(desk->isDeskJobControl(0, kFastForward));
    QVERIFY2(!desk->isDeskJobControl(0, kSubGo), "a key cleared by hand came back");
    QCOMPARE(desk->jobsOf(id).size(), 9);
    // Once: cleared again, it stays cleared.
    QVERIFY(desk->clearJob(0, kLoopKey));
    desk->seedDefaults();
    QCoreApplication::processEvents();
    QVERIFY(!desk->isDeskJobControl(0, kLoopKey));
}

void DeskJobs_Test::theXTouchsHitKeysAreTheShowsNotJobs()
{
    patchBoards(true);
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    desk->rebind();
    QCoreApplication::processEvents();
    // MARKER, NUDGE, CYCLE and DROP are H1 to H4; this computer gives none of them a job.
    for (int i = 0; i < 4; ++i)
    {
        const quint32 key = quint32(212 + i);
        QVERIFY(!desk->isDeskJobControl(1, key));
        QTRY_VERIFY(cm->hitKeyOn(1, key) != nullptr);
        QCOMPARE(int(cm->hitKeyOn(1, key)->target.id), HitButtons::cueHit(i + 1));
        QVERIFY(cm->isBound(1, key));
    }
    // DROP given Fire Hit by an earlier 0.7 build: it is H4 all the same.
    QVERIFY(desk->setJob(1, 215, QStringLiteral("fireHit")));
    QCoreApplication::processEvents();
    QTRY_VERIFY(cm->hitKeyOn(1, 215) != nullptr);
    // Another job this computer has on one: that job's.
    QVERIFY(desk->setJob(1, 212, QStringLiteral("blackout")));
    QCoreApplication::processEvents();
    QTRY_VERIFY(cm->hitKeyOn(1, 212) == nullptr);
    QVERIFY(cm->hitKeyOn(1, 213) != nullptr);
}

void DeskJobs_Test::aBuskingBoardHasNoConsoleJobsOrHits()
{
    patchBoards(true);
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    desk->rebind();
    QCoreApplication::processEvents();
    QTRY_VERIFY(cm->hitKeyOn(1, 215) != nullptr);
    QVERIFY(!desk->isBusking(1));
    const QString board = m_doc->inputOutputMap()->inputPatch(1)->profileName();
    // This computer's desk on that board: a hazard key, the stop and GO.
    const quint32 hazardKey = 210;
    QVERIFY(desk->assignRole(D::HazardKill, 1, hazardKey));
    QVERIFY(desk->assignRole(D::Go, 1, kGo));
    QVERIFY(desk->assignRole(D::Stop, 1, kStop));
    QVERIFY(desk->isLive(D::HazardKill) && desk->isLive(D::Go) && desk->isLive(D::Stop));
    m_doc->hitButtons()->setBusking(board, true);
    QCoreApplication::processEvents();
    QVERIFY(desk->isBusking(1));
    QVERIFY(!desk->isBusking(0));
    // The hazard key and the stop never go; GO does.
    QVERIFY(desk->isLive(D::HazardKill));
    QVERIFY(desk->isLive(D::Stop));
    QVERIFY(!desk->isLive(D::Go));
    QTRY_VERIFY(cm->hitKeyOn(1, 215) == nullptr);
    QVERIFY(!cm->isBound(1, 215));
    // The show may use any key there, by hand.
    cm->setBinding(CM::Binding(1, 215, CM::hit(7), CM::Momentary));
    QCOMPARE(cm->bindingsOn(1, 215).count(), 1);
    // A console job is refused there while it is played live.
    QString why;
    QVERIFY(!desk->setJob(1, 214, QStringLiteral("blackout"), &why));
    // A Show console again: its hit keys are back, the hand-made trigger kept.
    m_doc->hitButtons()->setBusking(board, false);
    QVERIFY(desk->isLive(D::Go));
    QTRY_VERIFY(cm->hitKeyOn(1, 214) != nullptr);
    QCOMPARE(cm->bindingsOn(1, 215).count(), 1);
}

/* Bench XT25 (0.7): "should there be a board switch for this?" A key may be
   given the app's Design / Operate switch (this computer's console job, or
   the show's). In Design one press asks for Operate; in Operate it takes
   two controls (the board's Shift held), as the board's own mode keys do,
   and asks the app to go back (the screen then asks the person). Ready in
   Design, lit in Operate. */
void DeskJobs_Test::aDesignOperateKeyTakesShiftToLeaveOperate()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    const CM::Target t = CM::job(CM::DesignOperateTarget);
    QVERIFY(CM::isConsoleJob(CM::DesignOperateTarget));
    QVERIFY(!CM::isGuardedJob(CM::DesignOperateTarget));       // one press from Design
    QCOMPARE(CM::consoleJobKey(t), QStringLiteral("designOperate"));
    CM::Target back;
    QVERIFY(CM::consoleJobFromKey(QStringLiteral("designOperate"), &back));
    QCOMPARE(back, t);
    CM::TargetType type = CM::FunctionTarget;
    QVERIFY(CM::stringToType(CM::typeToString(CM::DesignOperateTarget), &type));
    QCOMPARE(type, CM::DesignOperateTarget);
    QString why;
    QVERIFY2(desk->setJob(0, kFreeKey, QStringLiteral("designOperate"), &why), qPrintable(why));
    QCoreApplication::processEvents();
    const CM::Binding *key = cm->deskJobOn(0, kFreeKey);
    QVERIFY(key != nullptr);
    QCOMPARE(key->target, t);
    QSignalSpy asked(cm, &ControlMap::modeSwitchAsked);
    QSignalSpy blocked(cm, &ControlMap::blocked);

    m_doc->setMode(Doc::Design);
    QCOMPARE(cm->lamp(*key), CM::LampStandby);
    press(0, kFreeKey);
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.last().at(0).toBool(), true);

    // Operate (the app's answer): lit; alone the key does nothing, said.
    m_doc->setMode(Doc::Operate);
    QCOMPARE(cm->lamp(*key), CM::LampRunning);
    press(0, kFreeKey);
    QCOMPARE(asked.count(), 1);
    QVERIFY(!blocked.isEmpty());
    QVERIFY2(blocked.last().at(0).toString().contains(QStringLiteral("two controls")),
             qPrintable(blocked.last().at(0).toString()));
    // Shift (the P1-M's LATCH) + the key: back to Design is asked for.
    send(0, kLatch, 127);
    press(0, kFreeKey);
    send(0, kLatch, 0);
    QCOMPARE(asked.count(), 2);
    QCOMPARE(asked.last().at(0).toBool(), false);
    m_doc->setMode(Doc::Design);
}

void DeskJobs_Test::theRecordKeyKeepsTheBoardsTurnsInDesignOnly()
{
    patchBoards();
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy blocked(cm, &ControlMap::blocked);
    // Nothing turned: LOOP says so.
    press(0, kLoopKey);
    QVERIFY(!blocked.isEmpty());
    QVERIFY2(blocked.last().at(0).toString().contains(QStringLiteral("nothing to keep")),
             qPrintable(blocked.last().at(0).toString()));

    // A dimmer in a group, a cue with a layer on it at half.
    Fixture *fx = new Fixture(m_doc);
    fx->setName(QStringLiteral("Par"));
    QLCFixtureDef *def = fx->genericDimmerDef(1);
    fx->setFixtureDefinition(def, fx->genericDimmerMode(def, 1));
    fx->setUniverse(0);
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Pars"));
    g->setSize(QSize(1, 1));
    g->assignFixture(fx->id(), QLCPoint(0, 0));
    m_doc->addFixtureGroup(g);
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer);
    half->setName(QStringLiteral("Half"));
    half->setValue(128);
    m_doc->addPalette(half);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    const quint32 cue = st->addCue(list, -1, QStringLiteral("Curtain"));
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 layer = st->addLayer(cue, t);
    ShowTree::Look look;
    look.key = ShowTree::KeyDimmer;
    look.palettes << half->id();
    QVERIFY(st->setLayerLook(cue, layer, look));
    auto level = [&]() {
        return m_doc->palette(st->cue(cue)->layers.first().look(ShowTree::KeyDimmer)->palettes.first())->value().toInt();
    };

    BoardCueEdit *e = m_doc->programmer()->boardCueEdit();
    e->setOpenLayer(cue, t);
    QVERIFY(e->turn(EncoderBank::IntensityBank, 0, 2, false));
    QCOMPARE(cm->lamp(*cm->deskJobOn(0, kLoopKey)), CM::LampStandby);     // lit: a press would keep
    e->drop();
    // Update's key alone is Replay: lit for a cue in edit that changes
    // something, by the cue being picked and nothing else.
    auto updateLamp = [&]() { return cm->lamp(*cm->deskJobOn(0, kFastForward)); };
    st->markEdited(ShowTree::invalidId());
    QCOMPARE(updateLamp(), CM::LampOff);
    QTest::qWait(20);
    QSignalSpy lamps(cm, &ControlMap::lampsChanged);
    st->markEdited(cue);
    QCOMPARE(updateLamp(), CM::LampStandby);
    QTRY_VERIFY(!lamps.isEmpty());
    st->markEdited(st->addCue(list, 0, QStringLiteral("All carried in")));
    QCOMPARE(updateLamp(), CM::LampOff);
    st->markEdited(cue);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(updateLamp(), CM::LampOff);
    m_doc->setMode(Doc::Design);
    QCOMPARE(updateLamp(), CM::LampStandby);
    send(0, kLatch, 127);       // Shift down: Update, with nothing to keep
    QCOMPARE(updateLamp(), CM::LampOff);
    send(0, kLatch, 0);
    QCOMPARE(updateLamp(), CM::LampStandby);
    e->setOpenLayer(cue, t);
    QVERIFY(e->turn(EncoderBank::IntensityBank, 0, 2, false));
    // FF alone keeps nothing. It is Replay: the cue in edit plays again.
    QVERIFY(!st->isReplaying());
    press(0, kFastForward);
    QVERIFY(st->isReplaying());
    QVERIFY(e->hasPending());
    QCOMPARE(level(), 128);
    st->stopPreview();
    // LOOP: recorded into the cue, its own.
    press(0, kLoopKey);
    QCOMPARE(level(), 128 + 2 * qRound(BoardCueEdit::levelStep(false)));
    QVERIFY(!e->hasPending());
    QCOMPARE(cm->lamp(*cm->deskJobOn(0, kLoopKey)), CM::LampOff);
    // LATCH + FF: updated.
    QVERIFY(e->turn(EncoderBank::IntensityBank, 0, 1, false));
    send(0, kLatch, 127);
    press(0, kFastForward);
    send(0, kLatch, 0);
    QCOMPARE(level(), 128 + 3 * qRound(BoardCueEdit::levelStep(false)));

    // Operate: nothing pending survives the switch, and both keys refuse, said.
    QVERIFY(e->turn(EncoderBank::IntensityBank, 0, 1, false));
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    QVERIFY(!e->hasPending());
    QTest::qWait(1100);         // the footer says a held control once a second
    press(0, kLoopKey);
    QVERIFY2(blocked.last().at(0).toString().contains(QStringLiteral("off in Operate")),
             qPrintable(blocked.last().at(0).toString()));
    QCOMPARE(level(), 128 + 3 * qRound(BoardCueEdit::levelStep(false)));
    // Update's key alone is no Replay there.
    press(0, kFastForward);
    QVERIFY2(blocked.last().at(0).toString().contains(QStringLiteral("two controls")),
             qPrintable(blocked.last().at(0).toString()));
    QVERIFY(!st->isReplaying());
    m_doc->setMode(Doc::Design);
}

/* F6 is Blackout on this computer: in this show, after File ▸ New and in
   any other show. Before S3 it was Blackout only in the show it was
   seeded into. */
void DeskJobs_Test::consoleJobsWorkInEveryShow()
{
    patchBoards();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(!iom->blackout());
    press(0, kBlackout);
    QVERIFY(iom->blackout());
    press(0, kBlackout);
    QVERIFY(!iom->blackout());

    m_doc->clearContents();     // File ▸ New
    QCoreApplication::processEvents();
    if (iom->inputPatch(0) == nullptr)
        patchBoards();
    QVERIFY(m_doc->controlMap()->isEmpty());
    press(0, kBlackout);
    QVERIFY(iom->blackout());
    press(0, kBlackout);
    QVERIFY(!iom->blackout());

    // Another Doc on this computer (another show opened): the same keys.
    Doc other(nullptr);
    QCOMPARE(other.deskRecord()->jobs().size(), m_doc->deskRecord()->jobs().size());
}

void DeskJobs_Test::consoleJobsAreNeverWrittenToTheShow()
{
    patchBoards();
    press(0, kBlind);
    QBuffer buffer;
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("Workspace"));
    QVERIFY(m_doc->controlMap()->saveXML(&w));
    w.writeEndElement();
    w.writeEndDocument();
    const QByteArray xml = buffer.data();
    QVERIFY2(!xml.contains("Blind") && !xml.contains("Blackout") && !xml.contains("BoardJob"), xml.constData());
}

/* Q434 A: a new show's board set-up gives it the group strips only; the
   console keys are this computer's. Before S3 the P1-M seeded its eight F
   keys into every show. */
void DeskJobs_Test::aNewShowHasNoConsoleJobs()
{
    patchBoards();
    for (int i = 0; i < 2; ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString("Group %1").arg(i + 1));
        m_doc->addFixtureGroup(g);
    }
    ControlMap *cm = m_doc->controlMap();
    const QList<CM::Target> given = cm->seedBoardJobs(0);
    QVERIFY(given.isEmpty());       // 2026-12-07: nor are its strips given the show's groups
    for (const CM::Target &t : given)
        QVERIFY2(!CM::isConsoleJob(t.type), qPrintable(cm->targetName(t)));
    QVERIFY(cm->showConsoleJobs().isEmpty());
    for (const CM::Binding &b : cm->bindings())
        QVERIFY(!CM::isConsoleJob(b.target.type));
}

void DeskJobs_Test::twoBoardsEachKeepTheirBlackout()
{
    patchBoards(true);
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->identityOfUniverse(0) != desk->identityOfUniverse(1));
    QString a, b;
    QVERIFY(desk->isDeskJobControl(0, kBlackout, &a));
    QVERIFY(desk->isDeskJobControl(1, kBlackout, &b));
    QCOMPARE(a, QStringLiteral("blackout"));
    QCOMPARE(b, QStringLiteral("blackout"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    press(1, kBlackout);
    QVERIFY(iom->blackout());
    press(0, kBlackout);
    QVERIFY(!iom->blackout());
    // One cleared on one board: the other keeps its own.
    QVERIFY(desk->clearJob(1, kBlackout));
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    QVERIFY(!desk->isDeskJobControl(1, kBlackout));
}

/* An old show's Blackout on the same key as this computer's: one press,
   one Blackout (never on then off), and never listed as blocked. */
void DeskJobs_Test::anOldShowsSameJobFiresOnce()
{
    patchBoards();
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    QCoreApplication::processEvents();
    const CM::Binding show = cm->bindingsOn(0, kBlackout).first();
    QVERIFY(cm->isSameAsDeskJob(show));
    InputOutputMap *iom = m_doc->inputOutputMap();
    press(0, kBlackout);
    QVERIFY(iom->blackout());
    press(0, kBlackout);
    QVERIFY(!iom->blackout());
    for (const auto &p : cm->deskBlocked())
        QVERIFY(p.first.target != CM::job(CM::BlackoutTarget));
    // Its light is this computer's job's.
    QCOMPARE(cm->bindingOn(0, kBlackout), cm->deskJobOn(0, kBlackout));
}

/* An old show's Blind on this computer's Blackout key: kept, never armed,
   listed with the reason (Q309). */
void DeskJobs_Test::anOldShowsOtherJobIsBlocked()
{
    patchBoards();
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    InputOutputMap *iom = m_doc->inputOutputMap();
    press(0, kBlackout);
    QVERIFY(iom->blackout());
    QVERIFY(!iom->outputInhibited());       // Blind did not fire
    bool listed = false;
    for (const auto &p : cm->deskBlocked())
        if (p.first.target == CM::job(CM::BlindTarget))
        {
            listed = true;
            QVERIFY2(p.second.contains(QStringLiteral("this computer's")), qPrintable(p.second));
        }
    QVERIFY(listed);
    QCOMPARE(cm->bindingsOn(0, kBlackout).size(), 1);      // kept in the show
}

/* Where this computer gives a key no job, the show's own console job there
   works (a fallback, as Q314's). */
void DeskJobs_Test::anOldShowsJobWorksWhereTheComputerHasNone()
{
    patchBoards();
    QVERIFY(!m_doc->deskRecord()->isDeskJobControl(0, kFreeKey));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(CM::Binding(0, kFreeKey, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    InputOutputMap *iom = m_doc->inputOutputMap();
    press(0, kFreeKey);
    QVERIFY(iom->outputInhibited());
    press(0, kFreeKey);
    QVERIFY(!iom->outputInhibited());
}

/* The one dispatch point: a console job's control is static here, so no
   show listener (a VC widget, the GM input, a channel group, a speed
   master, the encoder bank: all on showInputValueChanged) hears it. */
void DeskJobs_Test::aConsoleJobSkipsShowListeners()
{
    patchBoards();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->staticControls().contains(controlKey(0, kBlackout)));
    QVERIFY(iom->isStaticControl(0, kFadeStop));
    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    send(0, kBlackout, 127);
    send(0, kBlackout, 0);
    QCOMPARE(heard.count(), 0);
    send(0, kFreeKey, 127);
    QCOMPARE(heard.count(), 1);
}

void DeskJobs_Test::aConsoleJobIsRefusedOnARoleShiftOrStopChord()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    QVERIFY(!desk->jobRefusal(0, kGo, QStringLiteral("blackout")).isEmpty());        // GO's
    QVERIFY(!desk->jobRefusal(0, kStop, QStringLiteral("blackout")).isEmpty());      // STOP's
    QVERIFY(!desk->jobRefusal(0, kLatch, QStringLiteral("blind")).isEmpty());        // the Shift
    QVERIFY(!desk->jobRefusal(0, kRecord, QStringLiteral("blind")).isEmpty());       // the stop chord
    QVERIFY(!desk->jobRefusal(0, kFader1, QStringLiteral("blackout")).isEmpty());    // a key's job on a fader
    QVERIFY(!desk->jobRefusal(0, kFreeKey, QStringLiteral("effectSize")).isEmpty());    // a fader's on a key
    QVERIFY(!desk->jobRefusal(CM::KeyboardUniverse, 5, QStringLiteral("blind")).isEmpty());
    QVERIFY(desk->jobRefusal(0, kFreeKey, QStringLiteral("blind")).isEmpty());
    QVERIFY(desk->jobRefusal(0, kFader1, QStringLiteral("effectSize")).isEmpty());
    // A hazard key: never taken.
    QVERIFY(desk->assignRole(D::HazardKill, 0, kFreeKey));
    QVERIFY(!desk->jobRefusal(0, kFreeKey, QStringLiteral("blind")).isEmpty());
    QString why;
    QVERIFY(!desk->setJob(0, kFreeKey, QStringLiteral("blind"), &why));
    QVERIFY(!why.isEmpty());
    QVERIFY(!desk->isDeskJobControl(0, kFreeKey));
}

/* An old show's emergency stop on a console job's key keeps the key: the
   stop is never taken, and the job is not live there. */
void DeskJobs_Test::theShowsEmergencyStopKeepsItsControl()
{
    patchBoards();
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(CM::Binding(0, kBlackout, CM::emergencyStop()));
    QTRY_VERIFY(!m_doc->deskRecord()->isDeskJobControl(0, kBlackout));
    QVERIFY(cm->deskJobOn(0, kBlackout) == nullptr);
    press(0, kBlackout);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(!m_doc->inputOutputMap()->blackout());
}

/* Q436: a change to this computer's console keys asks for the show's PIN,
   as every desk change (Q319): one PIN, one change. */
/* Page keys always win (review 1): a console job on a page key is refused on
   every path -- given, imported, or a page set bringing the key in -- and one
   that lands there anyway is kept, disarmed, never fired, and listed. */
void DeskJobs_Test::aPageKeyAlwaysWins()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    patchMk2();
    D *desk = m_doc->deskRecord();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const quint32 kNext = 235, kScene3 = 242;
    QVERIFY2(!pages->keyJob(3, kNext).isEmpty(), "the APC mini mk2's Build set has no Page key on 235");
    // Given: refused.
    QString why;
    QVERIFY(!desk->setJob(3, kNext, QStringLiteral("blind"), &why));
    QVERIFY2(why.contains(QStringLiteral("page key")), qPrintable(why));
    // Put there anyway (a file, an older build): disarmed, said where it stands.
    D::Job j;
    j.identity = desk->identityOfUniverse(3);
    j.device = QStringLiteral("APC mini mk2");
    j.plugin = QStringLiteral("MIDI");
    j.channel = kNext;
    j.control = QStringLiteral("Right");
    j.job = QStringLiteral("blind");
    QVERIFY(desk->setJobs(QList<D::Job>() << j));
    QVERIFY(!desk->isDeskJobControl(3, kNext));
    QVERIFY(!iom->isStaticControl(3, kNext));
    QVERIFY2(desk->jobStateText(j).contains(QStringLiteral("page key now")), qPrintable(desk->jobStateText(j)));
    send(3, kNext, 127);
    send(3, kNext, 0);
    QVERIFY(!iom->outputInhibited());           // Blind never fired
    // Imported (a .qlcdesk version 2): the same, and the import says so.
    QTemporaryDir dir;
    const QString file = dir.filePath("page.qlcdesk");
    QVERIFY(desk->exportTo(file));
    QVERIFY(desk->setJobs(QList<D::Job>()));
    QString error;
    QVERIFY2(desk->importFrom(file, &error), qPrintable(error));
    QCOMPARE(desk->jobs().size(), 1);
    QVERIFY(!desk->isDeskJobControl(3, kNext));
    QVERIFY2(desk->importNote().contains(QStringLiteral("off here")), qPrintable(desk->importNote()));
    // A page key given on a console key: refused (the person clears it first).
    QVERIFY(desk->setJobs(QList<D::Job>()));
    QVERIFY(desk->setJob(3, kScene3, QStringLiteral("blackout"), &why));
    QVERIFY(desk->isDeskJobControl(3, kScene3));
    QVERIFY(!pages->setStepKey(3, 1, kScene3));
    QVERIFY(desk->isDeskJobControl(3, kScene3));
    // A set brought in whose keys have a job (this computer's choice of keys for the set): the page key wins.
    {
        QSettings s;
        s.beginGroup(QStringLiteral("SurfacePageKeys/")
                     + QString::fromLatin1(QUrl::toPercentEncoding(desk->identityOfUniverse(3) + QLatin1Char('|')
                                                                   + QStringLiteral("Akai APC Mini mk2|Build"))));
        s.setValue(QStringLiteral("next"), uint(kScene3));
    }
    QVERIFY(pages->chooseSet(3, QStringLiteral("Build")));
    QCOMPARE(pages->keyJob(3, kScene3).isEmpty(), false);
    QTRY_VERIFY(!desk->isDeskJobControl(3, kScene3));
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    send(3, kScene3, 127);
    send(3, kScene3, 0);
    QVERIFY2(!iom->blackout(), "a page key fired this computer's Blackout");
    const QStringList review = desk->reviewLines();
    QVERIFY2(review.join('\n').contains(QStringLiteral("page key now")), qPrintable(review.join('\n')));
}

namespace
{
D::Job mk2Job(Doc *doc, quint32 channel, const QString &job)
{
    D::Job j;
    j.identity = doc->deskRecord()->identityOfUniverse(3);
    j.device = QStringLiteral("APC mini mk2");
    j.plugin = QStringLiteral("MIDI");
    j.channel = channel;
    j.control = QStringLiteral("#%1").arg(channel);
    j.job = job;
    return j;
}

int boardLogLines(Doc *doc, quint32 universe, const QString &words)
{
    int n = 0;
    for (const SurfaceBoardLog::Entry &e : doc->surfaceSetup()->boardLog()->entries(universe))
        n += e.text.contains(words) ? 1 : 0;
    return n;
}
}

/* Re-review 1: page keys win only where the pages act (Design, Edit Live).
   In Operate this computer's key on a page key keeps working, and a page
   set that would put a page key on a live console key is refused, saying
   why; back in Design the key goes off and the operator is told. */
void DeskJobs_Test::inOperateAConsoleKeyOnAPageKeyKeepsWorking()
{
    patchMk2();
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const quint32 kNext = 235, kScene3 = 242;
    QVERIFY(!pages->keyJob(3, kNext).isEmpty());
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    QVERIFY(desk->setJobs(QList<D::Job>() << mk2Job(m_doc, kNext, QStringLiteral("blind"))));
    QTRY_VERIFY(desk->isDeskJobControl(3, kNext));
    send(3, kNext, 127);
    send(3, kNext, 0);
    QVERIFY2(iom->outputInhibited(), "in Operate the console key on a page key did nothing");
    send(3, kNext, 127);
    send(3, kNext, 0);
    QVERIFY(!iom->outputInhibited());
    // A page set that would put a page key on a live console key: refused in Operate, said.
    QVERIFY(desk->setJobs(QList<D::Job>() << mk2Job(m_doc, kScene3, QStringLiteral("blackout"))));
    QTRY_VERIFY(desk->isDeskJobControl(3, kScene3));
    {
        QSettings st;
        st.beginGroup(QStringLiteral("SurfacePageKeys/")
                      + QString::fromLatin1(QUrl::toPercentEncoding(desk->identityOfUniverse(3) + QLatin1Char('|')
                                                                    + QStringLiteral("Akai APC Mini mk2|Build"))));
        st.setValue(QStringLiteral("next"), uint(kScene3));
    }
    QSignalSpy refused(pages, &SurfacePages::refused);
    QVERIFY(!pages->chooseSet(3, QStringLiteral("Build")));
    QCOMPARE(refused.count(), 1);
    QVERIFY2(pages->lastRefusal().contains(QStringLiteral("change page sets in Design")), qPrintable(pages->lastRefusal()));
    QVERIFY(pages->keyJob(3, kScene3).isEmpty());
    QVERIFY(desk->isDeskJobControl(3, kScene3));
    QSettings().remove(QStringLiteral("SurfacePageKeys"));
    // Back in Design: the job on the page key goes off, and the operator is told.
    QVERIFY(desk->setJobs(QList<D::Job>() << mk2Job(m_doc, kNext, QStringLiteral("blind"))));
    QTRY_VERIFY(desk->isDeskJobControl(3, kNext));
    QSignalSpy said(desk, &DeskRecord::said);
    m_doc->setMode(Doc::Design);
    QTRY_VERIFY(!desk->isDeskJobControl(3, kNext));
    QTRY_VERIFY(said.count() >= 1);
    QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("page key")), qPrintable(said.last().at(0).toString()));
}

/* Re-review 2: a job turned off, on again, then off again for the same
   reason is said in the Board Log each time it goes off. */
void DeskJobs_Test::aSecondTurnOffIsSaidAgain()
{
    patchMk2();
    D *desk = m_doc->deskRecord();
    const quint32 kNext = 235;
    QVERIFY(desk->setJobs(QList<D::Job>() << mk2Job(m_doc, kNext, QStringLiteral("blind"))));
    QVERIFY(!desk->isDeskJobControl(3, kNext));
    QCOMPARE(boardLogLines(m_doc, 3, QStringLiteral("page key now")), 1);
    m_doc->setMode(Doc::Operate);
    QTRY_VERIFY(desk->isDeskJobControl(3, kNext));
    m_doc->setMode(Doc::Design);
    QTRY_VERIFY(!desk->isDeskJobControl(3, kNext));
    QCOMPARE(boardLogLines(m_doc, 3, QStringLiteral("page key now")), 2);
}

/* Third review 1: Edit Live on in Operate never turns this computer's key
   off mid-show. F6-like: Blind on the APC mini mk2's Page key; in Operate
   with Edit Live on, it still fires (the page keys elsewhere still page). */
void DeskJobs_Test::editLiveInOperateNeverTurnsAConsoleKeyOff()
{
    patchMk2();
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(3, m_stub->name(), QString(), 3, true));
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const quint32 kNext = 235;
    QVERIFY(!pages->keyJob(3, kNext).isEmpty());
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    QVERIFY(desk->setJobs(QList<D::Job>() << mk2Job(m_doc, kNext, QStringLiteral("blind"))));
    QTRY_VERIFY(desk->isDeskJobControl(3, kNext));
    pages->setLive(true);               // Edit Live on (EditLive::setOn())
    QVERIFY(pages->isActive(3));
    QTest::qWait(50);
    QVERIFY2(desk->isDeskJobControl(3, kNext), "Edit Live turned this computer's key off mid-show");
    QVERIFY(iom->isStaticControl(3, kNext));
    const int pageBefore = pages->page(3);
    send(3, kNext, 127);
    send(3, kNext, 0);
    QVERIFY(iom->outputInhibited());
    QCOMPARE(pages->page(3), pageBefore);       // the key was Blind's, not a page step
    QCOMPARE(boardLogLines(m_doc, 3, QStringLiteral("page key now")), 0);
    // Another page key still pages (Page ◀, 234), and paging never relights Blind's key (fourth review 2).
    uchar lampBefore = 0;
    const bool hadLamp = iom->lastFeedback(3, kNext, &lampBefore);
    QVERIFY2(hadLamp, "Blind's key was never lit (no feedback line?)");
    send(3, 234, 127);
    send(3, 234, 0);
    QVERIFY2(pages->page(3) != pageBefore, "Page ◀ no longer pages with Edit Live on");
    uchar lampAfter = 0;
    QCOMPARE(iom->lastFeedback(3, kNext, &lampAfter), hadLamp);
    QCOMPARE(int(lampAfter), int(lampBefore));
    pages->setLive(false);
    QTest::qWait(50);
    QVERIFY(desk->isDeskJobControl(3, kNext));
}

/* Fourth review 4: a page's control that also speaks on another channel
   (the APC40 mkII's knobs, "also") leaves that channel to a console job
   there, as its own. */
void DeskJobs_Test::aPagesAlsoChannelLeavesAConsoleJob()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_stub->m_lineNames << "unused" << "APC40 mkII";
    QLCInputProfile *p = QLCInputProfile::loader(QString(INTERNAL_PROFILEDIR) + "Akai-APC40-mkII.qxi");
    QVERIFY(p != nullptr);
    if (!iom->addProfile(p))
        delete p;
    QVERIFY(iom->setInputPatch(3, m_stub->name(), QString(), 4));
    QVERIFY(iom->setInputProfile(3, QStringLiteral("Akai APC40 mkII")));
    QCoreApplication::processEvents();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const PageSet set = pages->pageSet(3);
    QVERIFY(set.isValid());
    const SurfaceLayout lay = SurfaceLayout::forProfile(QStringLiteral("Akai APC40 mkII"));
    D *desk = m_doc->deskRecord();
    quint32 also = 0xFFFFFFFF;
    for (quint32 ch : set.controlsOn(pages->page(3)))
    {
        const int i = lay.indexOf(ch);
        if (i < 0)
            continue;
        for (quint32 a : lay.controls().at(i).also)
            if (also == 0xFFFFFFFF && desk->jobRefusal(3, a, QStringLiteral("effectSize")).isEmpty())
                also = a;
    }
    if (also == 0xFFFFFFFF)
        QSKIP("no page control with an \"also\" channel a fader job may take");
    QVERIFY(iom->isPageControl(3, also));
    QString why;
    QVERIFY2(desk->setJob(3, also, QStringLiteral("effectSize"), &why), qPrintable(why));
    QVERIFY(desk->isDeskJobControl(3, also));
    QVERIFY2(!iom->isPageControl(3, also), "the page still has the \"also\" channel of a console job");
}

/* Fourth review 3: at the app's start no console key is live until the
   first show is ready (or the app says there is none to load). */
void DeskJobs_Test::noConsoleKeyIsLiveUntilTheFirstShowIsReady()
{
    cleanup();
    DeskRecord::setHoldAtStart(true);
    init();
    DeskRecord::setHoldAtStart(false);
    patchBoards();
    D *desk = m_doc->deskRecord();
    QCOMPARE(desk->jobs().size(), 10);           // seeded ...
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));     // ... but held
    press(0, kBlackout);
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    desk->showReady();                          // the app: no show to load
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    press(0, kBlackout);
    QVERIFY(m_doc->inputOutputMap()->blackout());
    press(0, kBlackout);
}

/* Re-review 6: Use Its GO, Back and Grand Master… says which board a role left. */
void DeskJobs_Test::useTypeRolesNamesTheBoardARoleLeft()
{
    patchBoards();                      // the P1-M: GO on PLAY, learned
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->isSet(D::Go));
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(2, m_stub->name(), QString(), 2));
    QVERIFY(iom->setInputProfile(2, QStringLiteral("Akai APC Mini")));
    QCoreApplication::processEvents();
    QStringList notes;
    QVERIFY(desk->useTypeRoles(2, QSet<quint32>(), &notes).contains(D::Go));
    QCOMPARE(desk->binding(D::Go).channel, 210u);
    QVERIFY2(notes.join('\n').contains(QStringLiteral("it was on iCON P1-M")), qPrintable(notes.join('\n')));
}

/* The show's own Grand Master input (the Virtual Console's): a console job
   is never live on it, so the show's GM never goes deaf (review 4). */
void DeskJobs_Test::aConsoleJobNeverTakesTheShowsGrandMasterInput()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QString why;
    QVERIFY2(desk->setJob(0, kFader1, QStringLiteral("effectSize"), &why), qPrintable(why));
    QVERIFY(desk->isDeskJobControl(0, kFader1));
    iom->setShowGrandMasterInput(0, kFader1);
    QTRY_VERIFY(!desk->isDeskJobControl(0, kFader1));
    QVERIFY(!iom->isStaticControl(0, kFader1));
    QVERIFY(!desk->jobRefusal(0, kFader1, QStringLiteral("effectSize")).isEmpty());
    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    send(0, kFader1, 90);
    QCOMPARE(heard.count(), 1);                 // the show's GM input hears it
    iom->setShowGrandMasterInput(UINT_MAX, UINT_MAX);
    QTRY_VERIFY(desk->isDeskJobControl(0, kFader1));
}

/* A board first plugged in while the show runs gets no console keys until
   the show is back in Design: a key never takes on a job mid-show. */
void DeskJobs_Test::aBoardPluggedInDuringTheShowGetsItsKeysInDesign()
{
    m_doc->setMode(Doc::Operate);
    patchBoards();
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->jobs().isEmpty());
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    m_doc->setMode(Doc::Design);
    QTRY_COMPARE(desk->jobs().size(), 10);
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
}

void DeskJobs_Test::changingConsoleJobsNeedsThePin()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    QVERIFY(desk->isLocked());
    QString why;
    QVERIFY(!desk->setJob(0, kFreeKey, QStringLiteral("blind"), &why));
    QVERIFY(!desk->clearJob(0, kBlackout));
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    QVERIFY(desk->unlock(QStringLiteral("1234")));
    QVERIFY(desk->setJob(0, kFreeKey, QStringLiteral("blind"), &why));
    QVERIFY(!desk->clearJob(0, kFreeKey));        // the next change asks again
}

/*****************************************************************************
 * S3c: carried and moved (Q433 B)
 *****************************************************************************/

void DeskJobs_Test::exportImportCarriesJobs()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    const QList<D::Job> was = desk->jobs();
    QCOMPARE(was.size(), 10);
    QTemporaryDir dir;
    const QString file = dir.filePath("desk.qlcdesk");
    QString error;
    QVERIFY2(desk->exportTo(file, &error), qPrintable(error));
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    f.close();
    QVERIFY(bytes.contains("Version=\"2\""));
    QVERIFY(bytes.contains("<Job"));
    QVERIFY(desk->setJobs(QList<D::Job>()));
    QVERIFY(desk->jobs().isEmpty());
    QVERIFY2(desk->importFrom(file, &error), qPrintable(error));
    QCOMPARE(desk->jobs(), was);
    QVERIFY(desk->isDeskJobControl(0, kBlackout));

    // A version 1 file (an older build's): the roles only; the jobs stay.
    const QString v1 = dir.filePath("v1.qlcdesk");
    QFile o(v1);
    QVERIFY(o.open(QIODevice::WriteOnly));
    o.write("<?xml version=\"1.0\"?><ThisComputersDesk Version=\"1\">"
            "<Role Key=\"go\" Identity=\"midi:Somewhere\" Device=\"Somewhere\" Plugin=\"MIDI\" Channel=\"5\" "
            "Control=\"Note 5\" On=\"1\"/></ThisComputersDesk>");
    o.close();
    QVERIFY2(desk->importFrom(v1, &error), qPrintable(error));
    QCOMPARE(desk->binding(D::Go).channel, 5u);
    QCOMPARE(desk->jobs(), was);

    // A newer file: what this version knows, and what it skipped said.
    const QString v3 = dir.filePath("v3.qlcdesk");
    QFile n(v3);
    QVERIFY(n.open(QIODevice::WriteOnly));
    n.write("<?xml version=\"1.0\"?><ThisComputersDesk Version=\"3\">"
            "<Job Key=\"blind\" Identity=\"midi:Box\" Device=\"Box\" Plugin=\"MIDI\" Channel=\"9\" Control=\"Note 9\"/>"
            "<Job Key=\"somethingNew\" Identity=\"midi:Box\" Device=\"Box\" Plugin=\"MIDI\" Channel=\"10\" Control=\"Note 10\"/>"
            "<Macro/></ThisComputersDesk>");
    n.close();
    QVERIFY2(desk->importFrom(v3, &error), qPrintable(error));
    QCOMPARE(desk->jobs().size(), 1);
    QVERIFY(!desk->importNote().isEmpty());
}

/* Q433 B: Move takes the open show's console jobs to this computer, on the
   same controls; a computer key's stays the show's; the show is modified
   (saved only when the person saves); Undo is one step. */
void DeskJobs_Test::movingAnOldShowsJobsIsOneUndoStep()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(desk->setJobs(QList<D::Job>()));       // a computer that has none yet
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    cm->setBinding(CM::Binding(0, kBlind, CM::job(CM::BlindTarget)));
    const quint32 f5 = CM::keyChannel(Qt::Key_F5, Qt::NoModifier);
    cm->setBinding(CM::Binding(CM::KeyboardUniverse, f5, CM::job(CM::SubGoTarget)));
    // A clash it can't take: Blind on the P1-M's Shift (Latch) stays in the show.
    cm->setBinding(CM::Binding(0, kLatch, CM::job(CM::EditLiveStoreTarget)));
    QCoreApplication::processEvents();
    QCOMPARE(cm->showConsoleJobs().size(), 3);
    m_doc->resetModified();

    QString summary;
    QStringList kept;
    QCOMPARE(desk->moveShowJobs(&summary, &kept), 2);
    QVERIFY2(summary.contains(QStringLiteral("Moved")), qPrintable(summary));
    QCOMPARE(kept.size(), 1);
    QCOMPARE(desk->jobs().size(), 2);
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    QVERIFY(desk->isDeskJobControl(0, kBlind));
    QCOMPARE(cm->showConsoleJobs().size(), 1);      // the one on the Shift
    QVERIFY(cm->binding(CM::job(CM::SubGoTarget)) != nullptr);     // the computer key's
    QVERIFY(m_doc->isModified());
    press(0, kBlackout);
    QVERIFY(m_doc->inputOutputMap()->blackout());
    press(0, kBlackout);

    // One undo step: the show's back, this computer's as it was.
    QVERIFY(desk->canUndoMove());
    QVERIFY(desk->undoMove());
    QVERIFY(!desk->canUndoMove());
    QCOMPARE(cm->showConsoleJobs().size(), 3);
    QVERIFY(desk->jobs().isEmpty());
    press(0, kBlackout);
    QVERIFY(m_doc->inputOutputMap()->blackout());   // the show's own works again

    // A load forgets the Undo (it is of the show it moved from).
    QCOMPARE(desk->moveShowJobs(), 2);
    QVERIFY(desk->canUndoMove());
    m_doc->clearContents();
    QVERIFY(!desk->canUndoMove());
}

/* While the show's copy is taken off, this computer's is live already: no
   moment when a press of the key does nothing (an armed Pad Run, a board in
   Operate). */
void DeskJobs_Test::aMovedJobNeverLeavesAGap()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(desk->setJobs(QList<D::Job>()));
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    QCoreApplication::processEvents();
    int gaps = 0, checks = 0;
    QMetaObject::Connection c = connect(cm, &ControlMap::bindingsChanged, this, [&]() {
        ++checks;
        const CM::Binding *now = cm->bindingOn(0, kBlackout);
        if (now == nullptr || now->target != CM::job(CM::BlackoutTarget))
            ++gaps;
    });
    QCOMPARE(desk->moveShowJobs(), 1);
    disconnect(c);
    QVERIFY(checks > 0);
    QCOMPARE(gaps, 0);
}

/* Review 2: F6 is the show's Blackout everywhere and its cue GO only in Song
   2. Moved, this computer's Blackout would have F6 alone and black out in
   Song 2. Move leaves such a key as the show's and says so (Q296). */
void DeskJobs_Test::moveLeavesAKeyWithAnotherShowTrigger()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(desk->setJobs(QList<D::Job>()));
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    cm->setBinding(CM::Binding(0, kBlackout, CM::cue(4242), CM::Toggle, CM::Place(CM::CuePlace, 4242)));
    cm->setBinding(CM::Binding(0, kBlind, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    QCOMPARE(cm->bindingsOn(0, kBlackout).size(), 2);
    QString summary;
    QStringList kept;
    QCOMPARE(desk->moveShowJobs(&summary, &kept), 1);       // Blind only
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    QCOMPARE(cm->bindingsOn(0, kBlackout).size(), 2);
    QCOMPARE(kept.size(), 1);
    QVERIFY2(kept.first().contains(QStringLiteral("also has")), qPrintable(kept.first()));
    QVERIFY(desk->isDeskJobControl(0, kBlind));
}

/* Review 5: Undo of a Move takes off only what the Move added; a console
   key given after it stays. */
void DeskJobs_Test::undoingAMoveKeepsLaterConsoleKeys()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(desk->setJobs(QList<D::Job>()));
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    QCoreApplication::processEvents();
    QCOMPARE(desk->moveShowJobs(), 1);
    QString why;
    QVERIFY2(desk->setJob(0, kFreeKey, QStringLiteral("blind"), &why), qPrintable(why));
    QVERIFY(desk->undoMove());
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    QVERIFY(cm->binding(CM::job(CM::BlackoutTarget)) != nullptr);
    QVERIFY2(desk->isDeskJobControl(0, kFreeKey), "Undo of the Move took a console key given after it");
    QCOMPARE(desk->jobs().size(), 1);
}

void DeskJobs_Test::neverForThisShowIsKeptByThisComputer()
{
    QTemporaryDir dir;
    const QString show = dir.filePath("old show.qxw");
    QVERIFY(!D::neverOfferFor(show));
    D::setNeverOfferFor(show);
    QVERIFY(D::neverOfferFor(show));
    QVERIFY(!D::neverOfferFor(dir.filePath("another.qxw")));
    // In this computer's settings, beside the desk; the roles and jobs untouched by it.
    patchBoards();
    QVERIFY(D::neverOfferFor(show));
    QCOMPARE(m_doc->deskRecord()->jobs().size(), 10);
    D::setNeverOfferFor(show, false);
    QVERIFY(!D::neverOfferFor(show));
}

/* Show Review's This computer: one line per board with console keys. */
void DeskJobs_Test::reviewSaysEachBoardsJobs()
{
    patchBoards();
    QStringList lines = m_doc->deskRecord()->reviewLines();
    bool live = false;
    for (const QString &l : lines)
        live = live || l.contains(QStringLiteral("10 console jobs, all live"));
    QVERIFY2(live, qPrintable(lines.join('\n')));
    // Its board unpatched from this show: said, not silent.
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCoreApplication::processEvents();
    lines = m_doc->deskRecord()->reviewLines();
    bool off = false;
    for (const QString &l : lines)
        off = off || (l.contains(QStringLiteral("10 console jobs")) && l.contains(QStringLiteral("not")));
    QVERIFY2(off, qPrintable(lines.join('\n')));
}

/* The Review panel's rows: a board whose keys all work has none; one that is
   not in the show has one, and it leads to the board's own page. Keys kept on
   the X-Touch's MIDI sockets are nobody's (his EXT, 2026-12-23). */
void DeskJobs_Test::reviewIssuesLeadToTheBoard()
{
    patchBoards();
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->reviewIssues().isEmpty());
    const QString icon = desk->identityOfUniverse(0);

    QList<D::Job> jobs = desk->jobs();
    D::Job spare = jobs.first();
    spare.identity = QStringLiteral("midi:X-Touch EXT");
    spare.device = QStringLiteral("X-Touch EXT");
    jobs << spare;
    QVERIFY(desk->setJobs(jobs));
    QVERIFY(desk->isSparePort(spare.identity));
    QVERIFY(!desk->isSparePort(icon));
    QVERIFY2(desk->reviewIssues().isEmpty(), "the X-Touch's MIDI sockets are listed as a board");
    QVERIFY(!desk->reviewLines().join('\n').contains(QStringLiteral("EXT")));

    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCoreApplication::processEvents();
    QList<D::ReviewIssue> keys;
    for (const D::ReviewIssue &i : desk->reviewIssues())
        if (i.jump == QLatin1String("board"))
            keys << i;
    QCOMPARE(keys.count(), 1);
    QCOMPARE(keys.first().data, QVariantList() << icon);
    QVERIFY2(keys.first().text.contains(QStringLiteral("10 console keys")), qPrintable(keys.first().text));
    QVERIFY(!keys.first().howToFix.isEmpty());
}

QTEST_MAIN(DeskJobs_Test)
