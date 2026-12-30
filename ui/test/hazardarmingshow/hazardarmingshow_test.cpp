/*
  Q Light Controller Plus
  hazardarmingshow_test.cpp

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
#include <QXmlStreamReader>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QBuffer>
#include <QHeaderView>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QXmlStreamWriter>
#include <QMenu>
#include <QTimer>
#include <QMessageBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QDir>
#include <QScopeGuard>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "hazardsenttoday.h"
#include "deskrecord.h"
#define protected public
#include "app.h"
#undef protected
#undef private
#include "showtreecontroller.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "outputrulekeeper.h"
#include "hazardpanel.h"
#include "stagepane.h"
#include "virtualconsole/vchazards.h"
#include "virtualconsole/vcframe.h"
#include "showwebaccess.h"
#include "showoperate.h"
#include "crewcalls.h"
#include "showcontrol.h"
#include "cuerunner.h"
#include "chaser.h"
#include "functionparent.h"
#include "mastertimer.h"
#include "controlmap.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

#include "hazardarmingshow_test.h"
#include "../rainbowmovers/plotplacement.h"

using namespace ShowTree;

namespace
{

const QString kProduction = QStringLiteral("Hazard Arming");
const QString kList = QStringLiteral("Main");
const QString kJet = QStringLiteral("CO2 jet");
const QString kHazer = QStringLiteral("Hazer");
const QString kWash = QStringLiteral("Wash");
const QString kUniverse = QStringLiteral("U01-Hazard-Probe");
const QString kPipe = QStringLiteral("FOH Pipe");
const QStringList kCues = { QStringLiteral("Preset"), QStringLiteral("CO2 hit"), QStringLiteral("Haze on"),
                            QStringLiteral("Haze off"), QStringLiteral("Blackout") };

/* The OLA probe (the Pi on the show VLAN): Art-Net 0:0:15, unicast. Never
   0:0:0, which is the office rig's. */
const QString kProbeIp = QStringLiteral("172.18.2.218");
const int kProbeUniverse = 15;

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

QLCPalette *paletteNamed(Doc *doc, const QString &name)
{
    for (QLCPalette *p : doc->palettes())
        if (p->name() == name)
            return p;
    return nullptr;
}

FixtureGroup *groupNamed(Doc *doc, const QString &name)
{
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == name)
            return g;
    return nullptr;
}

const CueList *listOf(ShowTreeController *st)
{
    for (const Production &p : st->productions())
        if (p.name == kProduction)
            for (const CueList &l : p.lists)
                if (l.name == kList)
                    return &l;
    return nullptr;
}

/* What cue @p cue sets on group @p group: the palette's name, or empty. */
QString setOn(Doc *doc, const Cue &cue, quint32 group)
{
    for (const Layer &l : cue.layers)
        if (l.target.groups.contains(group))
            for (const Look &lk : l.looks)
                if (!lk.palettes.isEmpty())
                    if (QLCPalette *p = doc->palette(lk.palettes.first()))
                        return p->name();
    return QString();
}
}

void HazardArmingShow_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1280, 800);
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
}

void HazardArmingShow_Test::cleanupTestCase()
{
    settle();
    m_app->doc()->masterTimer()->stopAllFunctions();
    m_app->doc()->setMode(Doc::Design);
    settle(100);
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
}

bool HazardArmingShow_Test::open(const QString &path)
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

void HazardArmingShow_Test::build(const QString &path)
{
    m_app->doc()->masterTimer()->stopAllFunctions();
    m_app->doc()->setMode(Doc::Design);
    m_app->doc()->resetModified();
    m_app->clearDocument();
    settle(50);
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();

    /* ---- the rig on universe 1: the CO2 jet on channel 1 and the hazer on
       channel 2 (one channel each, so the probe reads them at a glance),
       then the wash -- a stock RGB par -- from channel 3. Each says what it
       behaves as, set by the LD, not guessed. */
    quint32 address = 0;
    auto add = [&](const QString &name, int behaviour, QLCFixtureDef *def, QLCFixtureMode *mode) {
        Fixture *f = new Fixture(doc);
        f->setName(name);
        if (def != nullptr && mode != nullptr)
            f->setFixtureDefinition(def, mode);
        else
            f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address);
        address += f->channels();
        if (!doc->addFixture(f))
            return quint32(Fixture::invalidId());
        f->setBehaviourSetting(behaviour);
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(name);
        doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        return g->id();
    };
    QLCFixtureDef *par = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Chauvet"), QStringLiteral("SlimPAR 56"));
    QVERIFY(par != nullptr);
    QLCFixtureMode *parMode = nullptr;
    for (QLCFixtureMode *m : par->modes())
        if (m->name() == QLatin1String("7-Ch"))
            parMode = m;
    QVERIFY(parMode != nullptr);
    const quint32 jet = add(kJet, Fixture::HazardBurstBehaviour, nullptr, nullptr);
    const quint32 hazer = add(kHazer, Fixture::HazardRunningBehaviour, nullptr, nullptr);
    const quint32 wash = add(kWash, Fixture::LightBehaviour, par, parMode);
    QVERIFY(jet != Fixture::invalidId() && hazer != Fixture::invalidId() && wash != Fixture::invalidId());

    doc->inputOutputMap()->setUniverseName(0, kUniverse);

    /* ---- the plot: the CO2 jet and the hazer standing on the deck (the
       jet downstage right, the hazer upstage left), the wash hung on a pipe
       across the front at 16', pointed at a target downstage centre. */
    {
        using namespace PlotPlacement;
        MonitorProperties *mp = doc->monitorProperties();
        standOnDeck(mp, fixtureNamed(doc, kJet), -6.0f * kFoot, 2.0f * kFoot);
        standOnDeck(mp, fixtureNamed(doc, kHazer), 8.0f * kFoot, 8.0f * kFoot);
        Pipe *pipe = addFrontPipe(mp, kPipe, 10.0f * kFoot, 16.0f * kFoot, 3.0f * kFoot);
        hang(mp, fixtureNamed(doc, kWash), pipe, 5.0f * kFoot);
        StageTarget *dsc = addTarget(mp, QStringLiteral("DSC"), 0.0f, 5.0f * kFoot);
        dsc->setLayerId(mp->placementLayerId());
        pointFixedAt(mp, fixtureNamed(doc, kWash), dsc);
    }

    // ---- levels
    auto level = [&](const QString &name, int v) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, doc);
        p->setName(name);
        p->setValue(v);
        doc->addPalette(p);
        return p->id();
    };
    const quint32 full = level(QStringLiteral("Full"), 255), half = level(QStringLiteral("Half"), 128),
                  out = level(QStringLiteral("Out"), 0);

    // ---- the cues
    auto set = [st](quint32 cue, quint32 group, quint32 palette) {
        Target t;
        t.groups << group;
        return st->setTargetLook(cue, t, st->lookForPalette(palette));
    };
    const quint32 prod = st->addProduction(kProduction);
    const quint32 list = st->addCueList(prod, kList, ListMode::Tracking);
    QVERIFY(st->setMainList(list));
    QList<quint32> cues;
    for (int i = 0; i < kCues.size(); ++i)
        cues << st->addCue(list, i - 1, kCues.at(i));
    // Preset: the wash up, both hazards safe.
    QVERIFY(set(cues[0], wash, full));
    QVERIFY(set(cues[0], jet, out));
    QVERIFY(set(cues[0], hazer, out));
    // CO2 hit: the jet out (only while the Hold is held), the wash at half.
    QVERIFY(set(cues[1], jet, full));
    QVERIFY(set(cues[1], wash, half));
    // Haze on: the jet back to safe, the hazer running (once Armed).
    QVERIFY(set(cues[2], jet, out));
    QVERIFY(set(cues[2], hazer, full));
    QVERIFY(set(cues[2], wash, full));
    // Haze off.
    QVERIFY(set(cues[3], hazer, out));
    // Blackout: everything out.
    QVERIFY(set(cues[4], wash, out));
    QVERIFY(set(cues[4], jet, out));
    QVERIFY(set(cues[4], hazer, out));
    doc->controlMap()->setRunTabList(list);
    if (QTest::currentTestFailed())
        return;

    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    doc->resetModified();

    // ---- the universe's Art-Net output, as the shows of the rig write it
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    const QString from = QStringLiteral("<Universe Name=\"%1\" ID=\"0\"/>").arg(kUniverse);
    QVERIFY2(xml.contains(from), "the universe element is not as expected");
    xml.replace(from, QStringLiteral(
        "<Universe Name=\"%1\" ID=\"0\">\n"
        "    <Output Plugin=\"ArtNet\" UID=\"172.18.2.219\" Line=\"2\" Network=\"172.18.2.0/24\">\n"
        "     <PluginParameters outputIP=\"%2\" outputUni=\"%3\"/>\n"
        "    </Output>\n"
        "   </Universe>").arg(kUniverse, kProbeIp).arg(kProbeUniverse));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(xml.toUtf8());
    f.close();
}

/****************************************************************************
 * The check
 ****************************************************************************/

void HazardArmingShow_Test::checkOutputXml(const QString &path)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray all = f.readAll();
    // The kinds are in the file as the LD set them, not left to a guess.
    QVERIFY(all.contains("<BehavesAs>HazardBurst</BehavesAs>"));
    QVERIFY(all.contains("<BehavesAs>HazardRunning</BehavesAs>"));
    QXmlStreamReader xml(all);
    int outputs = 0;
    bool inFirstUniverse = false;
    while (!xml.atEnd())
    {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("Universe"))
            inFirstUniverse = xml.attributes().value("ID") == QLatin1String("0");
        else if (xml.isStartElement() && xml.name() == QLatin1String("PluginParameters"))
        {
            ++outputs;
            // Every patched universe in the file: the probe's, never 0:0:0.
            QCOMPARE(xml.attributes().value("outputIP").toString(), kProbeIp);
            QCOMPARE(xml.attributes().value("outputUni").toInt(), kProbeUniverse);
            QVERIFY(inFirstUniverse);
        }
        else if (xml.isStartElement() && xml.name() == QLatin1String("Output"))
            QCOMPARE(xml.attributes().value("Plugin").toString(), QStringLiteral("ArtNet"));
    }
    QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    QCOMPARE(outputs, 1);
}

void HazardArmingShow_Test::check(const QString &path)
{
    checkOutputXml(path);
    if (QTest::currentTestFailed())
        return;
    QVERIFY(open(path));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();

    // The rig and what each behaves as.
    QCOMPARE(doc->fixtures().count(), 3);
    Fixture *jet = fixtureNamed(doc, kJet);
    Fixture *hazer = fixtureNamed(doc, kHazer);
    Fixture *wash = fixtureNamed(doc, kWash);
    QVERIFY(jet != nullptr && hazer != nullptr && wash != nullptr);
    QCOMPARE(jet->behaviourSetting(), int(Fixture::HazardBurstBehaviour));
    QCOMPARE(hazer->behaviourSetting(), int(Fixture::HazardRunningBehaviour));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardRunningBehaviour);
    QCOMPARE(FixtureRest::behaviour(wash), Fixture::LightBehaviour);
    QCOMPARE(jet->address(), quint32(0));
    QCOMPARE(hazer->address(), quint32(1));
    QCOMPARE(wash->address(), quint32(2));
    QCOMPARE(QStringList({ wash->fixtureDef()->manufacturer(), wash->fixtureDef()->model(), wash->fixtureMode()->name() })
                 .join('|'), QStringLiteral("Chauvet|SlimPAR 56|7-Ch"));
    for (Fixture *fx : doc->fixtures())
        QCOMPARE(fx->universe(), quint32(0));
    QCOMPARE(doc->inputOutputMap()->universeNames().value(0), kUniverse);

    // The cues, in order, and what each sets.
    const CueList *list = listOf(st);
    QVERIFY(list != nullptr);
    QCOMPARE(list->cues.count(), kCues.count());
    for (int i = 0; i < kCues.count(); ++i)
        QCOMPARE(list->cues.at(i).name, kCues.at(i));
    FixtureGroup *gJet = groupNamed(doc, kJet), *gHazer = groupNamed(doc, kHazer), *gWash = groupNamed(doc, kWash);
    QVERIFY(gJet != nullptr && gHazer != nullptr && gWash != nullptr);
    QVERIFY(paletteNamed(doc, QStringLiteral("Full")) != nullptr);
    QCOMPARE(setOn(doc, list->cues.at(0), gJet->id()), QStringLiteral("Out"));
    QCOMPARE(setOn(doc, list->cues.at(0), gHazer->id()), QStringLiteral("Out"));
    QCOMPARE(setOn(doc, list->cues.at(0), gWash->id()), QStringLiteral("Full"));
    QCOMPARE(setOn(doc, list->cues.at(1), gJet->id()), QStringLiteral("Full"));
    QCOMPARE(setOn(doc, list->cues.at(2), gHazer->id()), QStringLiteral("Full"));
    QCOMPARE(setOn(doc, list->cues.at(2), gJet->id()), QStringLiteral("Out"));
    QCOMPARE(setOn(doc, list->cues.at(3), gHazer->id()), QStringLiteral("Out"));
    QCOMPARE(setOn(doc, list->cues.at(4), gWash->id()), QStringLiteral("Out"));

    // Every fixture on the plot: the two hazards on the deck, the wash on the pipe.
    MonitorProperties *mp = doc->monitorProperties();
    const QList<quint32> placed = mp->fixtureItemsID();
    for (Fixture *fx : doc->fixtures())
    {
        QVERIFY2(placed.contains(fx->id()), qPrintable(fx->name() + " is not on the plot"));
        QVERIFY2(mp->layer(mp->fixtureLayer(fx->id())).visible, qPrintable(fx->name()));
    }
    for (Fixture *fx : { jet, hazer })
    {
        const FixtureRigProps rp = mp->fixtureRigProps(fx->id());
        QVERIFY2(!rp.onPipe() && rp.trussId == Truss::invalidId(), qPrintable(fx->name()));
        QVERIFY2(qAbs(mp->fixtureRigPosition(fx->id()).z()) < 0.01f, qPrintable(fx->name() + " is not on the deck"));
    }
    QCOMPARE(mp->pipes().count(), 1);
    const FixtureRigProps washRp = mp->fixtureRigProps(wash->id());
    QCOMPARE(washRp.pipeId, mp->pipes().first()->id());
    QVERIFY(qAbs(mp->pipes().first()->baseZ() - 16.0f * PlotPlacement::kFoot) < 0.01f);
    QVERIFY(washRp.fixedAim);
    QCOMPARE(mp->stageTargets().count(), 1);

    /* The desk's Hazard hold / arm / kill: unlearned, so they are learned
       on the bench's own board (this computer's desk, not the show's). */
    DeskRecord *desk = doc->deskRecord();
    QVERIFY(desk != nullptr);
    for (DeskRecord::Role r : { DeskRecord::HazardHold, DeskRecord::HazardArm, DeskRecord::HazardKill })
        QVERIFY2(!desk->isSet(r), qPrintable(DeskRecord::roleName(r)));
}

void HazardArmingShow_Test::buildSaveAndCheck()
{
    QTemporaryDir dir;
    QString path = qEnvironmentVariable("HAZARD_OUT");
    if (path.isEmpty())
        path = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    build(path);
    if (QTest::currentTestFailed())
        return;
    check(path);
    // The pool's --shots brings this back: that is how the committed file is made.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty() && !QTest::currentTestFailed())
    {
        const QString dest = QDir(shots).filePath(QStringLiteral("hazard-arming.qlcc"));
        QFile::remove(dest);        // a second leg's run writes over the first's
        QVERIFY(QFile::copy(path, dest));
    }
}

void HazardArmingShow_Test::theCommittedShowChecksOut()
{
    const QString show = QStringLiteral(HAZARD_COMMITTED);
    // Committed, so missing is a failure (a rename or a bad archive must not pass as a skip).
    QVERIFY2(QFileInfo::exists(show), qPrintable("committed show is missing: " + show));
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    check(copy);
}

void HazardArmingShow_Test::theRunTabSwitchesDryAndLive()
{
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    QVERIFY(QFile::copy(QStringLiteral(HAZARD_COMMITTED), copy));
    QVERIFY(open(copy));
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    const quint32 jet = fixtureNamed(doc, kJet)->id();
    CueRunner *run = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(run != nullptr);
    m_app->m_tab->setCurrentIndex(m_app->m_tab->indexOf(run));
    QLabel *alert = run->findChild<QLabel *>(QStringLiteral("crHazardAlert"));
    StateRows *rows = run->findChild<StateRows *>(QStringLiteral("crHazards"));
    QPushButton *button = run->findChild<QPushButton *>(QStringLiteral("crHazardFiring"));
    QLabel *chip = m_app->findChild<QLabel *>(QStringLiteral("footerHazard"));
    QVERIFY(alert != nullptr && rows != nullptr && button != nullptr && chip != nullptr);
    settle(50);
    QVERIFY(!button->isEnabled());                                 // Design: every one is dry
    QMenu *menu = button->menu();
    auto pick = [&](quint32 id = Fixture::invalidId()) {
        emit menu->aboutToShow();
        QAction *a = menu->findChild<QAction *>(QStringLiteral("firing%1").arg(id == Fixture::invalidId() ? jet : id));
        const QString text = a != nullptr ? a->text() : QString();
        if (a != nullptr)
            a->trigger();
        settle(50);
        return text;
    };
    // The ticked line over the switch: what it does now, never what a click would do.
    auto now = [&]() {
        emit menu->aboutToShow();
        const QAction *a = menu->findChild<QAction *>(QStringLiteral("firingNow%1").arg(jet));
        return a != nullptr && a->isCheckable() && a->isChecked() && !a->isEnabled() ? a->text() : QString();
    };
    int asked = 0;
    QString question;
    auto answer = [&](const QString &with) {
        QTimer::singleShot(0, m_app, [&asked, &question, with]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box == nullptr)
                return;
            ++asked;
            question = box->informativeText();
            for (QAbstractButton *b : box->buttons())
                if (QString(b->text()).remove(QLatin1Char('&')) == with)
                    return b->click();
            box->reject();
        });
    };
    auto shot = [&](const QString &name) {
        const QString d = qEnvironmentVariable("QLC_SHOT_DIR");
        if (d.isEmpty())
            return;
        QDir().mkpath(d);
        m_app->statusBar()->clearMessage();
        m_app->resize(1440, 900);
        settle(80);
        QVERIFY(m_app->grab().save(QStringLiteral("%1/%2.png").arg(d, name)));
    };

    doc->setRehearsalMode(true);
    settle(50);
    QVERIFY(button->isEnabled());
    QVERIFY(alert->isHidden());                                    // dry, as it starts
    QVERIFY(rows->text().contains(QStringLiteral("%1 · SAFE · DRY · Dry run: nothing comes out").arg(kJet)));
    shot(QStringLiteral("rehearsal-dry"));
    QCOMPARE(now(), QStringLiteral("%1: Dry Run, Nothing Comes Out").arg(kJet));
    // Asked, and no is no.
    answer(QStringLiteral("Cancel"));
    QCOMPARE(pick(), QStringLiteral("Switch %1 to Fire for Real…").arg(kJet));
    QCOMPARE(asked, 1);
    QVERIFY(k->hazardDryNow(jet) && alert->isHidden());
    answer(QStringLiteral("Fire for Real"));
    pick();
    QCOMPARE(asked, 2);
    QVERIFY(!k->hazardDryNow(jet));
    QVERIFY(!alert->isHidden());
    QVERIFY2(alert->text().startsWith(QStringLiteral("FIRES FOR REAL: ")), qPrintable(alert->text()));
    QVERIFY(rows->text().contains(QStringLiteral("Fires for real")));
    m_app->statusBar()->clearMessage();
    m_app->resize(1024, 640);                                      // the narrowest: still said
    settle(150);
    QVERIFY2(chip->isVisible() && chip->text().contains(QStringLiteral("FIRES FOR REAL")), qPrintable(chip->text()));
    QCOMPARE(chip->property("hazardFiring").toString(), QStringLiteral("real"));
    shot(QStringLiteral("rehearsal-fires-for-real"));
    QCOMPARE(now(), QStringLiteral("%1: Live, Fires for Real").arg(kJet));
    // Dry again at once: nothing asked.
    QCOMPARE(pick(), QStringLiteral("Switch %1 to Dry Run").arg(kJet));
    QCOMPARE(asked, 2);
    QVERIFY(k->hazardDryNow(jet) && alert->isHidden());

    // A Running one already armed, by whom: said before it is made real.
    quint32 running = Fixture::invalidId();
    for (quint32 id : k->hazards())
        if (!k->isBurstHazard(id) && !k->spottersOf(id).isEmpty())
            running = id;
    QVERIFY(running != Fixture::invalidId());
    const quint32 sp1 = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 sp2 = k->addSpotter(QStringLiteral("Spotter 2"));
    QVERIFY(k->setSpottersOf(running, { sp1, sp2 }));
    QVERIFY(k->setFiringNow(running, OutputRuleKeeper::Firing::Dry));
    QVERIFY(k->setSpotterArmed(sp1, true));
    answer(QStringLiteral("Cancel"));
    pick(running);
    QVERIFY2(question.startsWith(QStringLiteral("Now: Spotter 1 armed, waiting for Spotter 2.")), qPrintable(question));
    QVERIFY(k->setSpotterArmed(sp2, true));
    answer(QStringLiteral("Cancel"));
    pick(running);
    QVERIFY2(question.startsWith(QStringLiteral("Already armed by Spotter 1 and Spotter 2")), qPrintable(question));
    QCOMPARE(asked, 4);
    QVERIFY(k->hazardDryNow(running));

    // In the show it starts Live, and dry is what is said.
    doc->setMode(Doc::Operate);
    settle(50);
    QVERIFY(!k->hazardDryNow(jet) && alert->isHidden());
    pick();
    QCOMPARE(asked, 4);
    QVERIFY(k->hazardDryNow(jet) && !alert->isHidden());
    QVERIFY2(alert->text().startsWith(QStringLiteral("DRY RUN: ")), qPrintable(alert->text()));
    QCOMPARE(chip->property("hazardFiring").toString(), QStringLiteral("dry"));
    shot(QStringLiteral("operate-dry-run"));
    doc->setMode(Doc::Design);
    settle(50);
    QVERIFY(alert->isHidden() && !button->isEnabled());
}

void HazardArmingShow_Test::theRunTabShowsTheStandbyCall()
{
    const QString show = QStringLiteral(HAZARD_COMMITTED);
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    QVERIFY(open(copy));
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    const CueList *list = listOf(doc->showTree());
    QVERIFY(k != nullptr && list != nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(doc->function(list->chaser));
    QVERIFY(chaser != nullptr);
    const quint32 jet = fixtureNamed(doc, kJet)->id();
    CueRunner *run = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(run != nullptr);
    m_app->m_tab->setCurrentIndex(m_app->m_tab->indexOf(run));
    QLabel *call = run->findChild<QLabel *>(QStringLiteral("crHazardCall"));
    StateRows *rows = run->findChild<StateRows *>(QStringLiteral("crHazards"));
    QLabel *chip = m_app->findChild<QLabel *>(QStringLiteral("footerHazard"));
    QVERIFY(call != nullptr && rows != nullptr && chip != nullptr);
    doc->setMode(Doc::Operate);
    settle(100);
    auto go = [&]() {
        ShowControl::Request r;
        r.command = ShowControl::Go;
        r.chaser = chaser->id();
        doc->showControl()->execute(r);
        settle(150);
    };
    QLabel *badge = run->findChild<QLabel *>(QStringLiteral("crHazardCallState"));
    QVERIFY(badge != nullptr);
    // Every state at the three sizes, in the light theme and the dark.
    auto shots = [&](const QString &name) {
        const QString d = qEnvironmentVariable("QLC_SHOT_DIR");
        if (d.isEmpty())
            return;
        QDir().mkpath(d);
        // The load notice (a status message) covers the footer's chips.
        m_app->statusBar()->clearMessage();
        const QSize was = m_app->size();
        const struct { int theme; const char *suffix; } themes[] = { { App::ThemeDefault, "" },
                                                                     { App::ThemeVSCodeDark, "-dark" } };
        for (const auto &t : themes)
        {
            m_app->setTheme(t.theme);
            for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
            {
                m_app->resize(size);
                settle(60);
                QVERIFY(m_app->grab().save(QStringLiteral("%1/%2%3-%4x%5.png").arg(d, name, QLatin1String(t.suffix))
                                               .arg(size.width()).arg(size.height())));
            }
        }
        m_app->setTheme(App::ThemeDefault);
        m_app->resize(was);
        settle(30);
    };
    /* At the narrowest window the footer still carries the hazards chip
       with the state's word (it shortens, never goes), and the Run tab's
       badge says the same word. */
    auto stateShown = [&](const QString &word) {
        m_app->statusBar()->clearMessage();
        const QSize was = m_app->size();
        m_app->resize(1024, 640);
        settle(150);
        QVERIFY2(chip->isVisible() && chip->width() > 0 && !chip->property("statusSqueezed").toBool(),
                 qPrintable(word + ": " + chip->text()));
        QVERIFY2(chip->text().contains(word), qPrintable(word + ": " + chip->text()));
        QVERIFY2(chip->width() >= chip->sizeHint().width(), qPrintable(chip->text()));
        QVERIFY(badge->isVisible());
        QCOMPARE(badge->text(), word);
        m_app->resize(was);
        settle(50);
    };
    const QString standby = QStringLiteral("Call: CO2 jet spotter, standby — press and hold Hazard hold");
    // The same with the key this computer has it on.
    const QString keyed = standby + QStringLiteral(" (TOUCH, Test Board)");

    // The preset on stage, the CO2 hit next: the call, in the box and the footer.
    QCOMPARE(call->text(), QStringLiteral("No standby call"));
    go();
    /* No button here is the Hazard hold: the call never asks for one to be
       pressed, it says so, on the row and under NEXT too. */
    DeskRecord *desk = doc->deskRecord();
    desk->clear(DeskRecord::HazardHold);
    QLabel *next = run->findChild<QLabel *>(QStringLiteral("crNextHazards"));
    QVERIFY(next != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(call->text(), QStringLiteral("CO2 jet can't fire: this computer has no Hazard hold button"),
                              2000);
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · STANDBY · No Hazard hold button: "
                                                  "choose one in Set Up")), qPrintable(rows->text()));
    run->refresh();
    QVERIFY2(next->toolTip().contains(QStringLiteral("CO2 jet stays off: no Hazard hold button on this computer")),
             qPrintable(next->toolTip()));
    QAction *keys = run->findChild<QAction *>(QStringLiteral("crHazardKeys"));
    QVERIFY(keys != nullptr);
    QCOMPARE(keys->text(), QStringLiteral("Set Up Hazard Buttons…"));
    shots(QStringLiteral("hazard-call-no-button"));
    // Set, and it is named by the key it is on.
    DeskRecord::Binding held;
    held.identity = QStringLiteral("Test Board");
    held.device = QStringLiteral("Test Board");
    held.plugin = QStringLiteral("MIDI");
    held.channel = 4;
    held.control = QStringLiteral("TOUCH");
    QVERIFY(desk->setBinding(DeskRecord::HazardHold, held));
    desk->m_universes[DeskRecord::HazardHold] = 0;      // plugged in and patched: it can be pressed
    emit desk->changed();
    auto unset = qScopeGuard([desk]() { desk->clear(DeskRecord::HazardHold); });
    QTRY_COMPARE_WITH_TIMEOUT(call->text(), keyed, 2000);
    QVERIFY(call->isVisible());
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · STANDBY · Press and hold Hazard hold (TOUCH, Test Board)")),
             qPrintable(rows->text()));
    /* The footer in a few words; the full call is its tooltip. At a desktop
       width: at 1280 px next's footer (tips, Ready light) leaves the chip
       its short form on Linux's wider font (train/next-n, 2026-12-20). */
    m_app->resize(1440, 900);
    settle(60);
    QVERIFY2(chip->text().contains(QStringLiteral("Call CO2 jet: STANDBY")), qPrintable(chip->text()));
    m_app->resize(1280, 800);
    settle(60);
    QVERIFY2(chip->toolTip().contains(standby), qPrintable(chip->toolTip()));
    stateShown(QStringLiteral("STANDBY"));
    shots(QStringLiteral("hazard-call-standby"));
    // Pressed after the call: READY.
    k->setHazardHold(true);
    settle(50);
    QCOMPARE(call->text(), QStringLiteral("CO2 jet spotter READY — fires with the GO"));
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · READY")), qPrintable(rows->text()));
    stateShown(QStringLiteral("READY"));
    shots(QStringLiteral("hazard-call-ready"));
    go();                                   // the CO2 hit, held
    QTRY_VERIFY_WITH_TIMEOUT(k->hazardLive(jet), 2000);
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · ACTIVE")), qPrintable(rows->text()));
    // Its call is over. What the cue after it still waits for is all that's said.
    QVERIFY2(!call->text().contains(QStringLiteral("CO2 jet")), qPrintable(call->text()));
    // Let go mid-cue: cut for the rest of it.
    k->setHazardHold(false);
    settle(50);
    QVERIFY(!k->hazardLive(jet));
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · CUT · By its spotter")), qPrintable(rows->text()));
    QVERIFY2(chip->text().contains(QStringLiteral("CO2 jet CUT")), qPrintable(chip->text()));
    QVERIFY2(chip->toolTip().contains(QStringLiteral("CO2 jet cut by its spotter — stays off until the next standby call")),
             qPrintable(chip->toolTip()));
    // A call line of its own, with its look.
    QVERIFY2(call->isVisible() && call->text().contains(QStringLiteral("CO2 jet CUT by its spotter — off until the "
                                                                       "next standby call")), qPrintable(call->text()));
    stateShown(QStringLiteral("CUT"));
    shots(QStringLiteral("hazard-cut"));

    // From the top, the Hold down before the call: REFUSED.
    chaser->stop(FunctionParent::master());
    settle(100);
    k->setHazardHold(true);
    go();                                   // the preset again
    QTRY_VERIFY2_WITH_TIMEOUT(call->text().contains(QStringLiteral("Hazard hold (TOUCH, Test Board) was down before "
                                                                   "the call — let go and press again")),
                              qPrintable(call->text()), 2000);
    QVERIFY2(rows->text().contains(QStringLiteral("CO2 jet · REFUSED")), qPrintable(rows->text()));
    stateShown(QStringLiteral("REFUSED"));
    shots(QStringLiteral("hazard-call-refused"));
    k->setHazardHold(false);
    settle(50);
    QCOMPARE(call->text(), keyed);

    /* The GO with nobody holding: the row says SKIPPED and who, not a green
       SAFE, until the next GO -- held late or not. */
    go();
    QTRY_VERIFY_WITH_TIMEOUT(k->hazardsSkipped().contains(jet), 2000);
    const QString missed = QStringLiteral("CO2 jet · SKIPPED · Didn't fire in cue %1: Board operator wasn't holding")
                               .arg(chaser->stepCue(chaser->currentStepIndex()));
    QTRY_VERIFY2_WITH_TIMEOUT(rows->text().contains(missed), qPrintable(rows->text() + "\nnot: " + missed), 2000);
    QCOMPARE(chip->property("hazardState").toInt(), int(OutputRuleKeeper::HazardsDisarmed));
    shots(QStringLiteral("hazard-skipped"));
    k->setHazardHold(true);
    settle(50);
    QVERIFY2(rows->text().contains(missed + QStringLiteral(". Held too late: let go")), qPrintable(rows->text()));
    k->setHazardHold(false);
    settle(50);
    QVERIFY2(rows->text().contains(missed), qPrintable(rows->text()));
    // A stop is a fresh start: safe again.
    doc->showControl()->allOff(ShowControl::RouteRunTab);
    settle(150);
    QVERIFY2(!rows->text().contains(QStringLiteral("SKIPPED")), qPrintable(rows->text()));
    /* Two spotters on phones for the hazer: who has armed and whom it waits
       for, and each spotter's own state in one row. */
    chaser->stop(FunctionParent::master());
    settle(100);
    doc->setMode(Doc::Design);
    quint32 hazer = Fixture::invalidId();
    for (const Fixture *fx : doc->fixtures())
        if (k->hazards().contains(fx->id()) && !k->isBurstHazard(fx->id()))
            hazer = fx->id();
    QVERIFY(hazer != Fixture::invalidId());
    const quint32 one = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 two = k->addSpotter(QStringLiteral("Spotter 2"));
    QVERIFY(k->setSpottersOf(hazer, { one, two }));
    doc->setMode(Doc::Operate);
    StateRows *spotters = m_app->findChild<StateRows *>(QStringLiteral("crSpotters"));
    QVERIFY(spotters != nullptr);
    k->setSpotterPhones({ one, two });
    settle(50);
    QVERIFY(spotters->isVisible());
    QVERIFY2(spotters->text().contains(QStringLiteral("Spotter 1")) && spotters->text().contains(QStringLiteral("Spotter 2"))
                 && !spotters->text().contains(QStringLiteral("DROPPED")), qPrintable(spotters->text()));
    QVERIFY(k->setSpotterArmed(one, true));
    settle(50);
    QVERIFY2(rows->text().contains(QStringLiteral("WAITING · Spotter 1 armed, waiting for Spotter 2")),
             qPrintable(rows->text()));
    // A phone that was here and is gone: said, not just absent.
    k->setSpotterPhones({ one });
    settle(50);
    QVERIFY2(spotters->text().contains(QStringLiteral("DROPPED")), qPrintable(spotters->text()));
    shots(QStringLiteral("run-spotter-dropped"));
    QVERIFY(k->setSpotterArmed(one, false));

    /* The crew's stations a row each, every other remote on one line, as
       they come and go. */
    StateRows *crew = m_app->findChild<StateRows *>(QStringLiteral("crCrew"));
    StateRows *remotes = m_app->findChild<StateRows *>(QStringLiteral("crRemotes"));
    QVERIFY(crew != nullptr && remotes != nullptr);
    QVERIFY2(!crew->isVisible() && !remotes->isVisible(), qPrintable(crew->text() + remotes->text()));
    const quint32 fly = doc->crewCalls()->addStation(QStringLiteral("Fly rail"));
    QVERIFY(crew->isVisible());
    QCOMPARE(crew->text(), QStringLiteral("Fly rail · NOT HERE"));
    doc->crewCalls()->setPhones({ fly });
    QCOMPARE(crew->text(), QStringLiteral("Fly rail · HERE"));
    doc->webAccess()->setRunClients(2);
    doc->webAccess()->setFocusClients(1);
    QCOMPARE(remotes->text(), QStringLiteral("Remotes · 2 HERE"));
    QVERIFY2(remotes->rows().first().tip.contains(QStringLiteral("Run page ×2")), qPrintable(remotes->rows().first().tip));
    doc->crewCalls()->setPhones({});
    QCOMPARE(crew->text(), QStringLiteral("Fly rail · DROPPED"));
    shots(QStringLiteral("run-remotes"));
    // The last Run page gone: said while a phone may GO, else it just leaves.
    doc->webAccess()->setFocusClients(0);
    doc->webAccess()->setRunClients(0);
    QVERIFY2(!remotes->isVisible(), qPrintable(remotes->text()));
    doc->operateSettings()->setRemoteGo(true);
    QCOMPARE(remotes->text(), QStringLiteral("Run page · DROPPED"));
    doc->operateSettings()->setRemoteGo(false);
    QVERIFY(doc->crewCalls()->removeStation(fly));
    QVERIFY(!crew->isVisible());
    doc->masterTimer()->stopAllFunctions();
    doc->setMode(Doc::Design);
    settle(100);
}

/* The owner, 2026-12-23: "we want all spotters and hazards visual on run
   page". Every row of them is in view on a small laptop's window, STOP ALL
   and GO stay where they are, and the next cue's line and the Calls column
   say what the cue does with them. */
void HazardArmingShow_Test::everyHazardAndSpotterIsInView()
{
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    QVERIFY(QFile::copy(QStringLiteral(HAZARD_COMMITTED), copy));
    QVERIFY(open(copy));
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    CueRunner *run = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(k != nullptr && run != nullptr);
    m_app->m_tab->setCurrentIndex(m_app->m_tab->indexOf(run));
    const quint32 one = k->addSpotter(QStringLiteral("SL-SP1"));
    const quint32 two = k->addSpotter(QStringLiteral("SL-SP2"));
    quint32 hazer = Fixture::invalidId();
    for (quint32 id : k->hazards())
        if (!k->isBurstHazard(id))
            hazer = id;
    QVERIFY(hazer != Fixture::invalidId());
    QVERIFY(k->setSpottersOf(hazer, { one, two }));
    for (const char *name : { "House", "Fly rail", "Deck left", "Deck right" })
        doc->crewCalls()->addStation(QString::fromUtf8(name));
    doc->setMode(Doc::Operate);
    k->setSpotterPhones({ one, two });
    QVERIFY(k->setSpotterArmed(one, true));
    settle(150);

    QScrollArea *side = run->findChild<QScrollArea *>(QStringLiteral("crSide"));
    StateRows *hazards = run->findChild<StateRows *>(QStringLiteral("crHazards"));
    StateRows *spotters = run->findChild<StateRows *>(QStringLiteral("crSpotters"));
    QLabel *next = run->findChild<QLabel *>(QStringLiteral("crNextHazards"));
    QWidget *safety = run->findChild<QWidget *>(QStringLiteral("crSafety"));
    QVERIFY(side != nullptr && hazards != nullptr && spotters != nullptr && next != nullptr && safety != nullptr);
    QCOMPARE(hazards->rows().size(), k->hazards().size());
    QVERIFY2(spotters->text().contains(QStringLiteral("SL-SP1 · ARMED")), qPrintable(spotters->text()));
    QVERIFY2(spotters->text().contains(QStringLiteral("SL-SP2 · SAFE")), qPrintable(spotters->text()));
    QVERIFY(next->isVisible() && !next->text().isEmpty());

    // Sent today, or not yet: on its row, whole on hover.
    QVERIFY2(hazards->text().contains(QStringLiteral("Not sent today")), qPrintable(hazards->text()));
    HazardSentToday *sent = k->sentToday();
    HazardSentToday::Entry e;
    e.at = QDateTime::currentDateTime();
    e.cue = QStringLiteral("0.0.1 Setup");
    e.mode = QStringLiteral("Operate");
    e.patch = sent->patchOf(hazer);
    sent->m_entries.insert(hazer, e);
    emit sent->changed();
    QVERIFY2(hazards->text().contains(QStringLiteral("Sent %1").arg(QLocale().toString(e.at.time(), QLocale::ShortFormat))),
             qPrintable(hazards->text()));
    // Must Hold: armed is half of it, and the row says so.
    QVERIFY(k->setMustHold(hazer, true));
    k->setSpotterPhones({ one, two });
    QVERIFY(k->setSpotterArmed(one, true) && k->setSpotterArmed(two, true));
    settle(50);
    QVERIFY2(hazards->text().contains(QStringLiteral("Must hold too as the GO goes")), qPrintable(hazards->text()));
    QVERIFY(k->setMustHold(hazer, false));
    k->setSpotterPhones({ one, two });
    QVERIFY(k->setSpotterArmed(one, true));
    settle(50);

    // Where a list of rows is in the column, both ways, and what crowds it.
    auto where = [side](const StateRows *rows) {
        const QRect at(rows->mapTo(side->viewport(), QPoint(0, 0)), rows->size());
        return QStringLiteral("visible %1, x %2..%3 of %4, y %5..%6 of %7, scroll bar %8, content %9 needs %10")
            .arg(rows->isVisible()).arg(at.left()).arg(at.right()).arg(side->viewport()->width())
            .arg(at.top()).arg(at.bottom()).arg(side->viewport()->height())
            .arg(side->verticalScrollBar()->isVisible() ? side->verticalScrollBar()->width() : 0)
            .arg(side->widget()->width()).arg(side->widget()->minimumSizeHint().width());
    };
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    const struct { int theme; const char *suffix; } themes[] = { { App::ThemeDefault, "" },
                                                                 { App::ThemeVSCodeDark, "-dark" } };
    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_app->resize(size);
        settle(200);
        QVERIFY(side->isVisible());
        for (const StateRows *rows : { hazards, spotters })
        {
            const QRect at(rows->mapTo(side->viewport(), QPoint(0, 0)), rows->size());
            QVERIFY2(rows->isVisible() && side->viewport()->rect().contains(at),
                     qPrintable(QStringLiteral("%1 at %2x%3: ").arg(rows->objectName()).arg(size.width()).arg(size.height())
                                + where(rows)));
            QVERIFY(rows->height() >= rows->heightAt(rows->level()));
        }
        QCOMPARE(side->width(), safety->width());
        // The stage picture: on a big window only.
        const bool stage = run->stagePane() != nullptr && run->stagePane()->isVisible();
        QCOMPARE(stage, size.width() >= 1900);
        if (!shots.isEmpty())
            for (const auto &t : themes)
            {
                QDir().mkpath(shots);
                m_app->setTheme(t.theme);
                m_app->statusBar()->clearMessage();
                settle(300);
                k->setSpotterPhones({ one, two });      // no phone here keeps talking: again for the picture
                k->setSpotterArmed(one, true);
                settle(50);
                QVERIFY(m_app->grab().save(QStringLiteral("%1/run-layout%2-%3x%4.png")
                                               .arg(shots, QLatin1String(t.suffix)).arg(size.width()).arg(size.height())));
                m_app->setTheme(App::ThemeDefault);
            }
    }
    /* A desktop whose buttons are wider (macOS's are): the column takes the
       room its content needs, and no row is cut off at the right. */
    m_app->resize(1024, 640);
    settle(150);
    {
        QWidget *lock = run->findChild<QWidget *>(QStringLiteral("crHazardLockout"));
        QVERIFY(lock != nullptr);
        // Locked, it says more: STOP ALL over the column doesn't move for it.
        const QRect stopAll(safety->mapToGlobal(QPoint(0, 0)), safety->size());
        k->setHazardLockout(true);
        settle(100);
        QCOMPARE(QRect(safety->mapToGlobal(QPoint(0, 0)), safety->size()), stopAll);
        k->setHazardLockout(false);
        k->setSpotterPhones({ one, two });
        settle(100);

        QWidget *setUp = run->findChild<QWidget *>(QStringLiteral("crHazardSetUp"));
        QVERIFY(setUp != nullptr);
        const int before = setUp->minimumWidth();
        setUp->setMinimumWidth(setUp->width() + 60);
        settle(100);
        QVERIFY(QMetaObject::invokeMethod(run->findChild<QWidget *>(QStringLiteral("crHazardBox")), "refresh"));
        settle(100);
        for (const StateRows *rows : { hazards, spotters })
        {
            const QRect at(rows->mapTo(side->viewport(), QPoint(0, 0)), rows->size());
            QVERIFY2(rows->isVisible() && side->viewport()->rect().contains(at),
                     qPrintable(QStringLiteral("%1, wide buttons: ").arg(rows->objectName()) + where(rows)));
        }
        QCOMPARE(side->width(), safety->width());
        /* ... and a column too tall for the window: it scrolls, its bar over
           nothing, the hazards and spotters still whole at the top. */
        QWidget *check = run->findChild<QWidget *>(QStringLiteral("readyCheckAsk"));
        QVERIFY(check != nullptr);
        const int low = check->minimumHeight();
        const QRect stopAllNow(safety->mapToGlobal(QPoint(0, 0)), safety->size());
        check->setMinimumHeight(200);
        settle(100);
        QVERIFY(side->verticalScrollBar()->isVisible());
        for (const StateRows *rows : { hazards, spotters })
        {
            const QRect at(rows->mapTo(side->viewport(), QPoint(0, 0)), rows->size());
            QVERIFY2(rows->isVisible() && side->viewport()->rect().contains(at),
                     qPrintable(QStringLiteral("%1, scrolling: ").arg(rows->objectName()) + where(rows)));
        }
        QCOMPARE(QRect(safety->mapToGlobal(QPoint(0, 0)), safety->size()), stopAllNow);
        const QTreeWidget *list = run->findChild<QTreeWidget *>(QStringLiteral("crCues"));
        QVERIFY(list != nullptr);
        const int name = static_cast<const QAbstractItemView *>(list)->sizeHintForColumn(2);
        QVERIFY2(list->header()->sectionSize(2) >= name,
                 qPrintable(QStringLiteral("wide buttons: Name %1 of %2").arg(list->header()->sectionSize(2)).arg(name)));
        check->setMinimumHeight(low);
        setUp->setMinimumWidth(before);
        QVERIFY(QMetaObject::invokeMethod(run->findChild<QWidget *>(QStringLiteral("crHazardBox")), "refresh"));
        settle(100);
        k->setSpotterPhones({ one, two });
        k->setSpotterArmed(one, true);
    }
    /* A cue's name is what the list is for: whole beside the Calls column,
       on the smallest window too. */
    m_app->resize(1024, 640);
    settle(150);
    QTreeWidget *cues = run->findChild<QTreeWidget *>(QStringLiteral("crCues"));
    QVERIFY(cues != nullptr);
    const int nameHint = static_cast<QAbstractItemView *>(cues)->sizeHintForColumn(2);
    QVERIFY2(cues->header()->sectionSize(2) >= nameHint,
             qPrintable(QStringLiteral("Name %1 of %2").arg(cues->header()->sectionSize(2)).arg(nameHint)));
    m_app->resize(1920, 1080);
    settle(200);
    // Put away, and remembered.
    QToolButton *stageBtn = run->findChild<QToolButton *>(QStringLiteral("crStagePicture"));
    QVERIFY(stageBtn != nullptr && stageBtn->isVisible() && stageBtn->isChecked());
    stageBtn->click();
    QVERIFY(!run->stagePane()->isVisible());
    stageBtn->click();
    QVERIFY(run->stagePane()->isVisible());

    /* GO and STOP ALL stay put while a spotter arms, drops and comes back. */
    m_app->resize(1024, 640);
    settle(150);
    QWidget *go = run->findChild<QWidget *>(QStringLiteral("crGo"));
    QVERIFY(go != nullptr);
    const QRect goAt(go->mapTo(run, QPoint(0, 0)), go->size());
    const QRect safetyAt(safety->mapTo(run, QPoint(0, 0)), safety->size());
    k->setSpotterPhones({ two });
    settle(100);
    QCOMPARE(QRect(go->mapTo(run, QPoint(0, 0)), go->size()), goAt);
    QCOMPARE(QRect(safety->mapTo(run, QPoint(0, 0)), safety->size()), safetyAt);
    QVERIFY2(spotters->text().contains(QStringLiteral("SL-SP1 · DROPPED")), qPrintable(spotters->text()));

    // The Calls column names the hazards' spotters.
    QTreeWidget *list = run->findChild<QTreeWidget *>(QStringLiteral("crCues"));
    QVERIFY(list != nullptr);
    QStringList calls;
    for (QTreeWidgetItemIterator it(list); *it; ++it)
        for (int c = 0; c < list->columnCount(); ++c)
            if ((*it)->text(c).startsWith(QStringLiteral("H ")))
                calls << (*it)->text(c);
    QVERIFY2(!calls.isEmpty(), "no cue names its hazards in the Calls column");
    m_app->resize(1280, 800);
    doc->setMode(Doc::Design);
    settle(100);
}

/* The Virtual Console's Hazards widget: the same rows, it locks out and
   does not unlock, it is saved, copied and loaded again, and it grows
   rather than leave a hazard out. */
void HazardArmingShow_Test::theConsoleWidget()
{
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("hazard-arming.qlcc"));
    QVERIFY(QFile::copy(QStringLiteral(HAZARD_COMMITTED), copy));
    QVERIFY(open(copy));
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    QWidget page;
    page.resize(700, 500);
    VCHazards widget(&page, doc);
    widget.setGeometry(20, 20, 320, 300);
    page.show();
    settle(50);
    StateRows *rows = widget.panel()->hazardRows();
    QCOMPARE(rows->rows().size(), k->hazards().size());
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
        QVERIFY(QDir().mkpath(shots) && page.grab().save(shots + QStringLiteral("/vc-hazards.png")));
    widget.resize(QSize(200, 30));
    settle(50);
    QVERIFY(widget.height() >= widget.panel()->heightAt(StateRows::TwoColumns));

    // Nothing on it to press in Design: the mouse moves the widget.
    QVERIFY(widget.panel()->testAttribute(Qt::WA_TransparentForMouseEvents));
    doc->setMode(Doc::Operate);
    settle(50);
    QVERIFY(!widget.panel()->testAttribute(Qt::WA_TransparentForMouseEvents));
    QVERIFY(!k->hazardsLockedOut());
    widget.panel()->lockoutButton()->click();
    QVERIFY(k->hazardsLockedOut());
    widget.panel()->lockoutButton()->click();
    QVERIFY2(k->hazardsLockedOut(), "the Virtual Console unlocked the hazards");
    k->setHazardLockout(false);
    doc->setMode(Doc::Design);

    // Saved and loaded.
    widget.setGeometry(30, 40, 340, 280);
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(widget.saveXML(&w));
    }
    VCHazards again(&page, doc);
    QBuffer in(&xml);
    QVERIFY(in.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&in);
    QVERIFY(r.readNextStartElement());
    QVERIFY(again.loadXML(r));
    QCOMPARE(again.geometry(), QRect(30, 40, 340, 280));
    VCFrame frame(&page, doc);
    VCWidget *copied = widget.createCopy(&frame);
    QVERIFY(qobject_cast<VCHazards *>(copied) != nullptr);
    delete copied;
}

int main(int argc, char **argv)
{
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    HazardArmingShow_Test test;
    return QTest::qExec(&test, argc, argv);
}
