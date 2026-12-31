/*
  Q Light Controller Plus
  runtabstable_test.cpp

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
#include <QTreeWidget>
#include <QToolButton>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <algorithm>
#include <QTabWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QSlider>
#include <QLayout>
#include <QTimer>
#include <QLabel>
#include <QHash>
#include <QSet>
#include <QDir>
#include <QSignalSpy>
#include <QPointer>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "cuerunner.h"
#include "inputdevicenotices.h"
#include "messagelog.h"
#undef protected
#undef private
#include "padpairinghelp.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "groupmasterstrip.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "hazardviz.h"
#include "chaser.h"
#include "doc.h"

#include "cutlabel.h"
#include "runtabstable_test.h"
#include "../common/shotdark.h"

namespace
{
void settle(QWidget *window, int ms = 0)
{
    for (int i = 0; i < 4; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
        if (window != nullptr && window->layout() != nullptr)
            window->layout()->activate();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

QRect onScreen(const QWidget *w)
{
    return w != nullptr && w->isVisible() ? QRect(w->mapToGlobal(QPoint(0, 0)), w->size()) : QRect();
}
}

void RunTabStable_Test::initTestCase()
{
    shotUseDarkTheme();
    // No real plugin (and so no real controller of this machine).
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
    makeShow();
    CueRunner *runTab = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(runTab != nullptr);
    m_app->m_tab->setCurrentWidget(runTab);
    settle(m_app, 50);
}

void RunTabStable_Test::cleanupTestCase()
{
    settle(m_app);
    if (m_app != nullptr)
    {
        m_app->doc()->showControl()->setGuardClock(ShowControl::GuardClock());   // NEW-API
        m_app->doc()->masterTimer()->stopAllFunctions();
        settle(m_app, 50);
        m_app->doc()->resetModified();
    }
    delete m_app;
    m_app = nullptr;
    delete m_pluginDir;
    m_pluginDir = nullptr;
}

void RunTabStable_Test::makeShow()
{
    Doc *doc = m_app->doc();
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Stable Dimmer");
    def->setType(QLCFixtureDef::Dimmer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("1ch");
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    ch->setControlByte(QLCChannel::MSB);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    QLCFixtureHead head;
    head.addChannel(0);
    mode->insertHead(-1, head);
    def->addMode(mode);
    QList<quint32> dimmers;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *fxi = new Fixture(doc);
        fxi->setName(QStringLiteral("Dimmer %1").arg(i + 1));
        fxi->setFixtureDefinition(def, mode);
        fxi->setUniverse(0);
        fxi->setAddress(i);
        QVERIFY(doc->addFixture(fxi));
        dimmers << fxi->id();
        // A group master each (the strip beside the list).
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(i == 0 ? QStringLiteral("Front") : QStringLiteral("Back"));
        doc->addFixtureGroup(g);
        g->assignFixture(fxi->id());
        g->setMaster(true);
    }
    // A Burst hazard: the Hazards box is there, its call comes and goes.
    Fixture *jet = new Fixture(doc);
    jet->setName(QStringLiteral("CO2 Jet"));
    jet->setChannels(1);
    jet->setUniverse(0);
    jet->setAddress(10);
    QVERIFY(doc->addFixture(jet));
    jet->setBehaviourSetting(Fixture::HazardBurstBehaviour);

    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName("Full");
    full->setValue(255);
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    m_production = st->addProduction("Macbeth");
    m_list = st->addCueList(m_production, "Act One", ShowTree::ListMode::NonTracking);
    QList<quint32> cues;
    for (const char *name : { "Thunder", "Witches", "Heath", "Castle" })
        cues << st->addCue(m_list, int(cues.size()) - 1, QString::fromUtf8(name));
    ShowTree::Target t;
    t.fixtures = dimmers;
    for (quint32 cue : cues)
        QVERIFY(st->setLayerLook(cue, st->addLayer(cue, t, "Front"), st->lookForPalette(full->id())));
    // A hit under the last cue: the show has hits, none armed on the first.
    QVERIFY(st->addHit(ShowTree::HitScope::Cue, cues.last(), QStringLiteral("Thunder Crack")) != ShowTree::invalidId());
    QVERIFY(st->setCurrentProduction(m_production) || st->currentProduction() == m_production);
    doc->showControl()->setMainCueList(st->cueList(m_list)->chaser);
    settle(m_app, 50);
}

QList<RunTabStable_Test::Message> RunTabStable_Test::messages()
{
    App *app = m_app;
    Doc *doc = app->doc();
    CueRunner *rt = app->findChild<CueRunner *>(QStringLiteral("runTab"));
    Chaser *list = qobject_cast<Chaser *>(doc->function(doc->showTree()->cueList(m_list)->chaser));
    QList<Message> out;

    // The notice line over the tabs, as GO in Design offers Operate (Q92).
    out << Message{ QStringLiteral("operate-offer"),
                    [app]() {
                        app->m_operateOffered = false;
                        QVERIFY(app->offerOperateAfterGo(false));
                    },
                    [app]() { app->hideViewNotice(); },
                    [app]() { return app->m_viewNotice; } };
    // ... and amber, a controller unplugged mid-show (InputDeviceNotices).
    out << Message{ QStringLiteral("controller-unplugged"),
                    [app]() {
                        app->showInputDeviceNotice(QStringLiteral("Wireless Controller unplugged: it no longer runs "
                                                                  "the show. Plug it back in, or GO from the laptop."),
                                                   true);
                        QVERIFY(app->m_viewNotice->styleSheet().contains(QStringLiteral("#f5a623")));
                    },
                    [app]() { app->hideViewNotice(); },
                    [app]() { return app->m_viewNotice; } };
    // A second GO a moment after the first: held, said in amber (the real path).
    out << Message{ QStringLiteral("go-held"),
                    [this, rt, list]() {
                        m_now = m_firstGo + 200;
                        rt->go();
                        QCOMPARE(list->currentStepIndex(), 0);
                        QVERIFY(!rt->goHeldText().isEmpty());
                        QVERIFY(rt->m_goHeld->styleSheet().contains(QStringLiteral("#d08a1c")));
                    },
                    [this, rt]() {
                        m_now = m_firstGo + 200 + ShowControl::heldNoticeMs();
                        rt->refresh();
                    },
                    [rt]() { return rt->m_goHeld; } };
    // After a crash: the cue each list was on, offered back.
    out << Message{ QStringLiteral("crash-offer"),
                    [rt]() {
                        rt->m_resumeText->setText(QStringLiteral("The show stopped unexpectedly at 21:14: Act One "
                                                                 "was on cue 3 Heath."));
                        rt->m_resumeLoad->show();
                        rt->m_resumeBar->show();
                    },
                    [rt]() { rt->refreshResume(); },
                    [rt]() { return rt->m_resumeBar; } };
    // Venue focus armed, waiting for the controller's Start.
    out << Message{ QStringLiteral("venue-focus"),
                    [rt]() {
                        rt->m_focusArmedLabel->setText(QStringLiteral("Venue focus: waiting for the controller "
                                                                      "— press Start"));
                        rt->m_focusStart->show();
                        rt->m_focusArmed->show();
                    },
                    [rt]() { rt->refreshFocusArmed(); },
                    [rt]() { return rt->m_focusArmed; } };
    // The pad's hit buttons, armed.
    out << Message{ QStringLiteral("pad-hit"),
                    [rt]() {
                        rt->m_padHit->setText(QStringLiteral("Hits ▸ hold RT: A H1 Thunder Crack"));
                        rt->m_padHit->show();
                    },
                    [rt]() { rt->refreshPadHit(); },
                    [rt]() { return rt->m_padHit; } };
    // A Burst hazard's standby call, after a GO into the cue before it.
    out << Message{ QStringLiteral("hazard-call"),
                    [rt]() {
                        // The side column's own call line (HazardPanel).
                        QLabel *call = rt->findChild<QLabel *>(QStringLiteral("crHazardCall"));
                        QLabel *badge = rt->findChild<QLabel *>(QStringLiteral("crHazardCallState"));
                        QVERIFY(call != nullptr && badge != nullptr);
                        call->setText(QStringLiteral("Standby CO2 Jet: cue 4 fires it"));
                        call->show();
                        badge->setText(HazardViz::lookWord(HazardViz::LookStandby));
                        badge->setStyleSheet(QStringLiteral("QLabel { %1 }").arg(HazardViz::lookStyle(HazardViz::LookStandby)));
                        badge->show();
                    },
                    [rt]() { rt->refreshHazards(); },
                    [rt]() { return rt->findChild<QLabel *>(QStringLiteral("crHazardCall")); } };
    // The hits armed now, under GO.
    out << Message{ QStringLiteral("hit-strip"),
                    [rt]() {
                        QToolButton *b = new QToolButton(rt->m_hitStrip);
                        b->setObjectName(QStringLiteral("crHit"));
                        b->setText(QStringLiteral("Thunder Crack"));
                        b->setMinimumHeight(40);
                        rt->m_hitStrip->layout()->addWidget(b);
                        rt->m_hitScroll->show();
                        rt->fitHitStrip();
                    },
                    [rt]() {
                        rt->m_hitStripKey.clear();
                        rt->refreshHitStrip();
                    },
                    [rt]() { return rt->m_hitScroll; } };
    // The header's chips: the timecode as its source comes back ...
    out << Message{ QStringLiteral("timecode"),
                    [rt]() {
                        rt->m_timecode->setText(QStringLiteral("01:02:03:04"));
                        rt->m_timecode->show();
                    },
                    [rt]() { rt->m_timecode->hide(); },
                    [rt]() { return rt->m_timecode; } };
    // ... the Pad button saying the pad's state ...
    out << Message{ QStringLiteral("pad-state"),
                    [rt]() {
                        rt->m_padRunBtn->setText(QStringLiteral("Pad: ARMED · LT + A is GO"));
                        rt->m_padRunBtn->show();
                    },
                    [rt]() { rt->refreshPadRun(); },
                    [rt]() { return rt->m_padRunBtn; } };
    // ... and Edit Live, there in Operate with a paged board.
    out << Message{ QStringLiteral("edit-live"),
                    [rt]() { rt->m_editLiveBtn->show(); },
                    [rt]() { rt->refreshEditLive(); },
                    [rt]() { return rt->m_editLiveBtn; } };
    return out;
}

QHash<QString, QWidget *> RunTabStable_Test::runControls()
{
    CueRunner *rt = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    GroupMasterStrip *masters = rt->findChild<GroupMasterStrip *>(QStringLiteral("groupMasterStrip"));
    QHash<QString, QWidget *> c {
        { QStringLiteral("GO"), rt->m_go },
        { QStringLiteral("Back"), rt->m_back },
        { QStringLiteral("Pause"), rt->m_pause },
        { QStringLiteral("Stop"), rt->m_stop },
        { QStringLiteral("STOP ALL"), rt->m_stopAllBtn },
        { QStringLiteral("Blackout"), rt->m_blackoutBtn },
        { QStringLiteral("Load"), rt->m_loadBtn },
        { QStringLiteral("Load cue box"), rt->m_loadCue },
        { QStringLiteral("cue list"), rt->m_tree },
        { QStringLiteral("follow box"), rt->m_followBox },
        { QStringLiteral("Phone GO"), rt->m_phoneGoBtn },
        { QStringLiteral("LIVE/DESIGN"), rt->m_mode },
        { QStringLiteral("Lock Out Hazards"), rt->findChild<QWidget *>(QStringLiteral("crHazardLockout")) },
        { QStringLiteral("Dry or Live"), rt->findChild<QWidget *>(QStringLiteral("crHazardFiring")) },
        { QStringLiteral("Set Up"), rt->findChild<QWidget *>(QStringLiteral("crHazardSetUp")) },
        { QStringLiteral("hazard rows"), rt->findChild<QWidget *>(QStringLiteral("crHazards")) },
    };
    // R1 (0.7): the sub pair is there only while the list has sub-cues.
    if (rt->listHasSubCues())
    {
        c.insert(QStringLiteral("Sub GO"), rt->m_subGo);
        c.insert(QStringLiteral("Sub Back"), rt->m_subBack);
    }
    for (QSlider *f : masters->findChildren<QSlider *>(QStringLiteral("groupMasterFader")))
        c.insert(QStringLiteral("group master %1").arg(f->accessibleName()), f);
    for (QWidget *col : masters->findChildren<QWidget *>())
        if (col->objectName().startsWith(QStringLiteral("groupMaster")) && col->objectName() != QLatin1String("groupMasterFader"))
            c.insert(QStringLiteral("group master strip %1").arg(col->objectName()), col);
    return c;
}

void RunTabStable_Test::noMessageMovesAControl()
{
    Doc *doc = m_app->doc();
    CueRunner *rt = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(rt != nullptr);
    QVERIFY(m_app->m_tab->currentWidget() == rt);
    Chaser *list = qobject_cast<Chaser *>(doc->function(doc->showTree()->cueList(m_list)->chaser));
    QVERIFY(list != nullptr);
    GroupMasterStrip *masters = rt->findChild<GroupMasterStrip *>(QStringLiteral("groupMasterStrip"));
    QVERIFY(masters != nullptr);
    QTRY_COMPARE(masters->faderCount(), 2);
    rt->refreshHazards();
    QWidget *hazardBox = rt->findChild<QWidget *>(QStringLiteral("crHazardBox"));
    QVERIFY(hazardBox != nullptr && hazardBox->isVisibleTo(rt));
    // Found by name: a name that went would compare nothing with nothing.
    for (const char *name : { "Lock Out Hazards", "Dry or Live", "Set Up", "hazard rows" })
        QVERIFY2(runControls().value(QString::fromUtf8(name)) != nullptr, name);

    // The list playing its first cue (the guard's clock is the test's), the
    // Operate offer that GO made put away: quiet.
    doc->showControl()->setGuardClock([this]() { return m_now; });
    m_firstGo = m_now;
    rt->go();
    QTRY_VERIFY_WITH_TIMEOUT(list->isRunning() && list->currentStepIndex() == 0, 3000);
    settle(m_app, 100);
    m_app->hideViewNotice();
    // Its own clock would redo the header's chips between a message and the look.
    rt->m_timer->stop();

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        QDir().mkpath(dir);

    // The controls, by name: where each is on the screen.
    auto controls = [this]() { return runControls(); };
    auto snapshot = [&controls]() {
        QHash<QString, QRect> s;
        const QHash<QString, QWidget *> c = controls();
        for (auto it = c.constBegin(); it != c.constEnd(); ++it)
            s.insert(it.key(), onScreen(it.value()));
        return s;
    };
    auto moved = [](const QHash<QString, QRect> &before, const QHash<QString, QRect> &now) {
        QStringList out;
        for (auto it = before.constBegin(); it != before.constEnd(); ++it)
            if (now.value(it.key()) != it.value())
            {
                const QRect a = it.value(), b = now.value(it.key());
                out << QStringLiteral("%1 (%2,%3 %4x%5) -> (%6,%7 %8x%9)").arg(it.key())
                           .arg(a.x()).arg(a.y()).arg(a.width()).arg(a.height())
                           .arg(b.x()).arg(b.y()).arg(b.width()).arg(b.height());
            }
        return out.join(QStringLiteral("; "));
    };
    const QList<Message> all = messages();
    QStringList failures;
    QWidget *row = rt->findChild<QWidget *>(QStringLiteral("crMessages"));
    QToolButton *more = rt->findChild<QToolButton *>(QStringLiteral("crMessagesMore"));
    /* A message on the screen, whole (never cut short), readable and over
       no control -- or, in a row too full, listed under "+N More". */
    auto check = [&](const Message &m, const QString &where) {
        QWidget *w = m.seen();
        const bool inRow = w != nullptr && row != nullptr && w->parentWidget() == row;
        if (inRow && !w->isVisible() && more != nullptr && more->isVisible()
            && more->property("folded").toStringList().contains(w->objectName()))
            return;
        if (w == nullptr || !w->isVisible() || w->height() < w->fontMetrics().height())
        {
            failures << QStringLiteral("%1: %2 is not on the screen").arg(where, m.name);
            return;
        }
        if (inRow)
        {
            // Whole: as wide as it asks, each of its words too.
            QList<QWidget *> parts { w };
            for (QLabel *l : w->findChildren<QLabel *>())
                if (l->isVisible() && !l->text().isEmpty())
                    parts << l;
            /* Whole: only the most urgent one, alone too long for the row,
               ends in "…", with More beside it for the rest. */
            const bool cut = w->property("cut").toBool() && more != nullptr && more->isVisible();
            for (QWidget *p : parts)
                if (p->width() < p->sizeHint().width() && !cut)
                    failures << QStringLiteral("%1: %2 is cut short (%3 of %4 px)")
                                    .arg(where, m.name).arg(p->width()).arg(p->sizeHint().width());
        }
        const QRect r = onScreen(w);
        const QHash<QString, QWidget *> c = controls();
        for (auto it = c.constBegin(); it != c.constEnd(); ++it)
            if (onScreen(it.value()).intersects(r) && !it.value()->isAncestorOf(w) && !w->isAncestorOf(it.value()))
                failures << QStringLiteral("%1: %2 covers %3").arg(where, m.name, it.key());
    };

    const QList<QSize> sizes { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &size : sizes)
    {
        m_app->resize(size);
        settle(m_app, 100);
        const QString at = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        if (m_app->size() != size)
            qWarning("%s: the window is %dx%d", qPrintable(at), m_app->width(), m_app->height());
        auto shot = [&](const QString &name) {
            if (!dir.isEmpty())
                m_app->grab().save(QStringLiteral("%1/runtab-%2-%3.png").arg(dir, at, name));
        };
        const QHash<QString, QRect> quiet = snapshot();
        // Sub GO only with sub-cues (R1, 0.7); the tab's own STOP ALL always.
        for (const char *name : { "GO", "Back", "Stop", "STOP ALL", "cue list" })
            if (quiet.value(QString::fromLatin1(name)).isEmpty())
                failures << QStringLiteral("%1: %2 is not on the screen with no message").arg(at, QString::fromLatin1(name));
        if (masters->findChildren<QSlider *>(QStringLiteral("groupMasterFader")).size() != 2
                || !masters->isVisible())
            failures << QStringLiteral("%1: the group masters are not on the screen").arg(at);
        shot(QStringLiteral("00-quiet"));
        // The empty row says so, dimly: a place, not a gap.
        if (row != nullptr)
        {
            QWidget *quietLabel = row->findChild<QWidget *>(QStringLiteral("crMessagesQuiet"));
            if (quietLabel == nullptr || !quietLabel->isVisible())
                failures << QStringLiteral("%1: the empty message row does not say so").arg(at);
        }

        int n = 1;
        for (const Message &m : all)
        {
            m.show();
            settle(m_app);
            const QString step = QStringLiteral("%1, %2").arg(at, m.name);
            check(m, step);
            const QString what = moved(quiet, snapshot());
            if (!what.isEmpty())
                failures << QStringLiteral("%1 moved: %2").arg(step, what);
            shot(QStringLiteral("%1-%2").arg(n++, 2, 10, QLatin1Char('0')).arg(m.name));
            m.hide();
            settle(m_app);
            const QString back = moved(quiet, snapshot());
            if (!back.isEmpty())
                failures << QStringLiteral("%1, gone again, moved: %2").arg(step, back);
        }

        // All of them at once.
        for (const Message &m : all)
            m.show();
        settle(m_app);
        for (const Message &m : all)
            check(m, at + QStringLiteral(", together"));
        // By priority: nothing folds while a less important message shows.
        if (more != nullptr && more->isVisible())
        {
            const QStringList folded = more->property("folded").toStringList();
            const QStringList rank { QStringLiteral("crGoHeld"), QStringLiteral("viewNotice"),
                                     QStringLiteral("crResume"), QStringLiteral("crFocusArmed"),
                                     QStringLiteral("crPadHit") };
            int firstFolded = int(rank.size());
            for (int i = 0; i < rank.size(); ++i)
                if (folded.contains(rank.at(i)))
                {
                    firstFolded = i;
                    break;
                }
            for (int i = firstFolded + 1; i < rank.size(); ++i)
                if (QWidget *w = row->findChild<QWidget *>(rank.at(i)))
                    if (w->isVisible())
                        failures << QStringLiteral("%1, together: %2 shows while %3 is folded")
                                        .arg(at, rank.at(i), rank.at(firstFolded));
        }
        // The crash offer's buttons never show without its sentence.
        if (rt->m_resumeLoad->isVisible() && !(rt->m_resumeText->isVisible()
                && rt->m_resumeText->width() >= rt->m_resumeText->sizeHint().width()))
            failures << QStringLiteral("%1, together: Load as Standby without the crash offer's words").arg(at);
        if (row != nullptr && more != nullptr && !more->isVisible())
        {
            int need = 0;
            for (QWidget *w : row->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                if (w->isVisible())
                    need += w->sizeHint().width();
            if (need > row->width())
                failures << QStringLiteral("%1, together: the row is over full with no +N More").arg(at);
        }
        const QString what = moved(quiet, snapshot());
        if (!what.isEmpty())
            failures << QStringLiteral("%1, all together, moved: %2").arg(at, what);
        shot(QStringLiteral("99-together"));
        for (const Message &m : all)
            m.hide();
        settle(m_app);
    }

    rt->m_timer->start();
    doc->masterTimer()->stopAllFunctions();
    settle(m_app, 50);
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
}

void RunTabStable_Test::foldedMessageKeepsItsButtons()
{
    Doc *doc = m_app->doc();
    CueRunner *rt = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(rt != nullptr);
    Chaser *list = qobject_cast<Chaser *>(doc->function(doc->showTree()->cueList(m_list)->chaser));
    QVERIFY(list != nullptr);
    QToolButton *more = rt->findChild<QToolButton *>(QStringLiteral("crMessagesMore"));
    QVERIFY(more != nullptr);
    GroupMasterStrip *masters = rt->findChild<GroupMasterStrip *>(QStringLiteral("groupMasterStrip"));
    QVERIFY(masters != nullptr);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        QDir().mkpath(dir);
    doc->showControl()->setGuardClock([this]() { return m_now; });

    const QList<Message> all = messages();
    const Message *crash = nullptr;
    for (const Message &m : all)
        if (m.name == QLatin1String("crash-offer"))
            crash = &m;
    QVERIFY(crash != nullptr);

    QSignalSpy loads(rt->m_resumeLoad, &QPushButton::clicked);
    QSignalSpy dismisses(rt->m_resumeDismiss, &QPushButton::clicked);
    QSignalSpy gos(rt->m_go, &QAbstractButton::clicked);

    // What the panel must never lie over: the transport and the group masters.
    auto keepClear = [rt, masters]() {
        QHash<QString, QWidget *> c {
            { QStringLiteral("GO"), rt->m_go }, { QStringLiteral("Back"), rt->m_back },
            { QStringLiteral("Sub GO"), rt->m_subGo }, { QStringLiteral("Sub Back"), rt->m_subBack },
            { QStringLiteral("Pause"), rt->m_pause }, { QStringLiteral("Stop"), rt->m_stop },
            { QStringLiteral("Load"), rt->m_loadBtn }, { QStringLiteral("Load cue box"), rt->m_loadCue },
            { QStringLiteral("group masters"), masters },
        };
        return c;
    };

    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900) })
    {
        const QString at = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        m_app->resize(size);
        settle(m_app, 100);
        // The list playing its first cue (a fresh first GO, so the second is held), quiet.
        doc->masterTimer()->stopAllFunctions();
        settle(m_app, 50);
        m_now += 100000;
        m_firstGo = m_now;
        rt->go();
        QTRY_VERIFY_WITH_TIMEOUT(list->isRunning() && list->currentStepIndex() == 0, 3000);
        settle(m_app, 100);
        m_app->hideViewNotice();
        rt->m_timer->stop();

        for (const Message &m : all)
            m.show();
        settle(m_app);
        QVERIFY2(more->isVisible(), qPrintable(at + QStringLiteral(": no +N More")));
        const bool crashFolded = more->property("folded").toStringList().contains(QStringLiteral("crResume"));
        if (size.width() == 1024)
            QVERIFY2(crashFolded, qPrintable(QStringLiteral("the crash offer is not folded at 1024x640: %1")
                                                 .arg(more->property("folded").toStringList().join(QStringLiteral(", ")))));
        const QString sentence = rt->m_resumeText->text();

        // Opens the panel the way a click does: nothing on the Run tab moves, and it lies over none of keepClear().
        auto open = [&]() -> QFrame * {
            QHash<QString, QRect> before;
            QHash<QString, QWidget *> c = runControls();
            c.insert(QStringLiteral("+N More"), more);
            for (auto it = c.constBegin(); it != c.constEnd(); ++it)
                before.insert(it.key(), onScreen(it.value()));
            QTest::mouseClick(more, Qt::LeftButton);
            settle(m_app);
            QFrame *panel = rt->m_morePanel.data();
            if (panel == nullptr || !panel->isVisible())
            {
                qWarning("%s: +N More opened nothing", qPrintable(at));
                return nullptr;
            }
            QStringList moved;
            for (auto it = c.constBegin(); it != c.constEnd(); ++it)
                if (onScreen(it.value()) != before.value(it.key()))
                    moved << it.key();
            if (!moved.isEmpty())
            {
                qWarning("%s: opening +N More moved: %s", qPrintable(at), qPrintable(moved.join(QStringLiteral(", "))));
                return nullptr;
            }
            const QHash<QString, QWidget *> clear = keepClear();
            for (auto it = clear.constBegin(); it != clear.constEnd(); ++it)
                if (onScreen(it.value()).intersects(onScreen(panel)))
                {
                    qWarning("%s: the +N More panel lies over %s", qPrintable(at), qPrintable(it.key()));
                    return nullptr;
                }
            if (!onScreen(rt).contains(onScreen(panel)))
            {
                qWarning("%s: the +N More panel leaves the Run tab", qPrintable(at));
                return nullptr;
            }
            // It scrolls only when the cue list has no more room for it.
            QScrollArea *scroll = panel->findChild<QScrollArea *>(QStringLiteral("crMoreScroll"));
            QWidget *cueList = rt->m_tree;
            if (scroll != nullptr && cueList != nullptr && scroll->verticalScrollBar()->isVisible()
                    && panel->height() + 4 < cueList->height())
            {
                qWarning("%s: the +N More panel scrolls (%d px tall) with the cue list's %d px to grow into",
                         qPrintable(at), panel->height(), cueList->height());
                return nullptr;
            }
            // Opaque, so the list never shows through it.
            if (!panel->styleSheet().contains(QStringLiteral("background")))
            {
                qWarning("%s: the +N More panel has no background", qPrintable(at));
                return nullptr;
            }
            // One size for every button in it.
            QSet<int> sizes;
            for (QPushButton *b : panel->findChildren<QPushButton *>())
                if (b->property("moreButton").toBool())
                    sizes << QFontInfo(b->font()).pixelSize();
            if (sizes.size() > 1)
            {
                qWarning("%s: the panel's buttons are in %d sizes", qPrintable(at), int(sizes.size()));
                return nullptr;
            }
            return panel;
        };
        auto crashItem = [&](QFrame *panel, QPushButton *&load, QPushButton *&dismiss) -> bool {
            QFrame *item = nullptr;
            for (QFrame *f : panel->findChildren<QFrame *>(QStringLiteral("crMoreItem")))
                if (f->property("message").toString() == QLatin1String("crResume"))
                    item = f;
            if (item == nullptr)
            {
                QStringList held;
                for (QFrame *f : panel->findChildren<QFrame *>(QStringLiteral("crMoreItem")))
                    held << f->property("message").toString();
                qWarning("%s: the crash offer is not in the panel (it holds: %s; folded: %s)", qPrintable(at),
                         qPrintable(held.join(QStringLiteral(", "))),
                         qPrintable(more->property("folded").toStringList().join(QStringLiteral(", "))));
                return false;
            }
            QScrollArea *scroll = panel->findChild<QScrollArea *>(QStringLiteral("crMoreScroll"));
            if (scroll != nullptr)
                scroll->ensureWidgetVisible(item);
            settle(m_app);
            QLabel *say = item->findChild<QLabel *>(QStringLiteral("crMoreText"));
            if (say == nullptr || !say->isVisible() || say->text() != sentence
                    || say->height() < say->heightForWidth(say->width()))
            {
                qWarning("%s: the crash offer's sentence is not shown whole in the panel", qPrintable(at));
                return false;
            }
            load = item->findChild<QPushButton *>(QStringLiteral("crResumeLoadMore"));
            dismiss = item->findChild<QPushButton *>(QStringLiteral("crResumeDismissMore"));
            if (load == nullptr || dismiss == nullptr || !load->isVisible() || !dismiss->isVisible()
                    || load->text() != rt->m_resumeLoad->text() || dismiss->text() != rt->m_resumeDismiss->text())
            {
                qWarning("%s: the crash offer's buttons are not in the panel", qPrintable(at));
                return false;
            }
            return true;
        };

        // Open: GO stays GO. A click on it plays the next cue, and is not eaten closing the panel.
        QPointer<QFrame> panel = open();
        QVERIFY(!panel.isNull());
        if (!dir.isEmpty())
            m_app->grab().save(QStringLiteral("%1/runtab-%2-more-panel.png").arg(dir, at));
        /* Opaque, by its pixels on the window (a grab of the panel alone
           paints no siblings): beside its title and in the gap between
           two messages it is the panel's own colour, never the cue list. */
        {
            const QImage win = m_app->grab().toImage();
            const qreal dpr = win.devicePixelRatio();
            const QColor bg = panel->palette().color(QPalette::Window);
            auto px = [&](QWidget *w, const QPoint &p) {
                const QPoint g = w->mapTo(m_app, p);
                return win.pixelColor(qRound(g.x() * dpr), qRound(g.y() * dpr));
            };
            auto alike = [](const QColor &a, const QColor &b) {
                return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue()) <= 24;
            };
            QStringList where;
            QLabel *title = panel->findChild<QLabel *>(QStringLiteral("crMoreTitle"));
            QVERIFY(title != nullptr);
            // Past the title's words, inside its own row.
            const int tx = title->fontMetrics().horizontalAdvance(title->text()) + 12;
            for (int dy : { 3, title->height() / 2, title->height() - 3 })
                if (tx < title->width() && !alike(px(title, QPoint(tx, dy)), bg))
                    where << QStringLiteral("beside the title (y %1): %2").arg(dy).arg(px(title, QPoint(tx, dy)).name());
            // Between the first two messages.
            QList<QFrame *> items = panel->findChildren<QFrame *>(QStringLiteral("crMoreItem"));
            std::sort(items.begin(), items.end(), [](QFrame *a, QFrame *b) { return a->y() < b->y(); });
            if (items.size() >= 2 && items.at(1)->y() - (items.at(0)->y() + items.at(0)->height()) >= 3)
            {
                QWidget *c = items.at(0)->parentWidget();
                const QPoint gap(items.at(0)->x() + items.at(0)->width() / 2,
                                 (items.at(0)->y() + items.at(0)->height() + items.at(1)->y()) / 2);
                // Only where the scroll area shows it (at 1024x640 the second message may be scrolled off).
                QScrollArea *sa = panel->findChild<QScrollArea *>(QStringLiteral("crMoreScroll"));
                QWidget *vp = sa != nullptr ? sa->viewport() : nullptr;
                const bool seen = vp != nullptr && vp->rect().adjusted(2, 2, -2, -2).contains(c->mapTo(vp, gap));
                if (seen && !alike(px(c, gap), bg))
                    where << QStringLiteral("between two messages: %1").arg(px(c, gap).name());
            }
            QVERIFY2(where.isEmpty(), qPrintable(at + QStringLiteral(": the +N More panel is not opaque (panel ")
                                                 + bg.name() + QStringLiteral("): ") + where.join(QStringLiteral("; "))));
        }
        const int goes = gos.count();
        m_now += 100000;   // well past the double-GO guard
        QTest::mouseClick(rt->m_go, Qt::LeftButton);
        settle(m_app);
        QCOMPARE(gos.count(), goes + 1);
        QTRY_COMPARE_WITH_TIMEOUT(list->currentStepIndex(), 1, 3000);
        // Esc closes it; a second click on +N More does too.
        QVERIFY(!panel.isNull() && panel->isVisible());
        m_app->activateWindow();
        QTest::keyClick(m_app, Qt::Key_Escape);
        settle(m_app);
        if (!panel.isNull() && panel->isVisible())
            QTest::mouseClick(more, Qt::LeftButton);   // offscreen may not hand the window the key
        settle(m_app);
        QVERIFY(panel.isNull() || !panel->isVisible());
        // Its ×.
        panel = open();
        QVERIFY(!panel.isNull());
        QToolButton *x = panel->findChild<QToolButton *>(QStringLiteral("crMoreClose"));
        QVERIFY(x != nullptr && x->isVisible());
        QTest::mouseClick(x, Qt::LeftButton);
        settle(m_app);
        QVERIFY(!panel->isVisible());

        /* GO played the next cue, which changes what the row holds (a
           message can go, and the crash offer then fits): back to the
           first cue as at the start (a fresh first GO, which the held
           second GO needs), every message on, and the offer's fold read
           again. */
        for (const Message &m : all)
            m.hide();
        doc->masterTimer()->stopAllFunctions();
        settle(m_app, 50);
        m_now += 100000;
        m_firstGo = m_now;
        rt->go();
        QTRY_VERIFY_WITH_TIMEOUT(list->isRunning() && list->currentStepIndex() == 0, 3000);
        settle(m_app, 100);
        m_app->hideViewNotice();
        for (const Message &m : all)
            m.show();
        settle(m_app);
        const bool crashFoldedNow = more->property("folded").toStringList().contains(QStringLiteral("crResume"));
        if (size.width() == 1024)
            QVERIFY2(crashFoldedNow, qPrintable(QStringLiteral("after GO, the crash offer is not folded at 1024x640: %1")
                                                    .arg(more->property("folded").toStringList().join(QStringLiteral(", ")))));
        if (crashFoldedNow)
        {
            // Load as Standby there: the row's own button, so the same slot runs (CueResume::accept(), refresh()).
            panel = open();
            QVERIFY(!panel.isNull());
            QPushButton *load = nullptr, *dismiss = nullptr;
            QVERIFY(crashItem(panel, load, dismiss));
            const int l0 = loads.count(), d0 = dismisses.count();
            QTest::mouseClick(load, Qt::LeftButton);
            settle(m_app);
            QCOMPARE(loads.count(), l0 + 1);
            QCOMPARE(dismisses.count(), d0);
            QTRY_VERIFY(panel.isNull() || !panel->isVisible());
            // No crash pending in this show: as the row's button, the refresh takes the offer away.
            QTRY_VERIFY(!rt->isResumeOfferShown());

            // Offered again, folded again: Dismiss there.
            crash->show();
            settle(m_app);
            QVERIFY(more->property("folded").toStringList().contains(QStringLiteral("crResume")));
            panel = open();
            QVERIFY(!panel.isNull());
            load = dismiss = nullptr;
            QVERIFY(crashItem(panel, load, dismiss));
            QTest::mouseClick(dismiss, Qt::LeftButton);
            settle(m_app);
            QCOMPARE(dismisses.count(), d0 + 1);
            QCOMPARE(loads.count(), l0 + 1);
            QTRY_VERIFY(panel.isNull() || !panel->isVisible());
            QTRY_VERIFY(!rt->isResumeOfferShown());
            QVERIFY(!more->property("folded").toStringList().contains(QStringLiteral("crResume")));
        }

        for (const Message &m : all)
            m.hide();
        settle(m_app);
        rt->m_timer->start();
    }
    doc->masterTimer()->stopAllFunctions();
    settle(m_app, 50);
}

void RunTabStable_Test::whatWasStoppedIsAlwaysSaid()
{
    Doc *doc = m_app->doc();
    CueRunner *rt = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(rt != nullptr);
    m_app->m_tab->setCurrentWidget(rt);
    Chaser *list = qobject_cast<Chaser *>(doc->function(doc->showTree()->cueList(m_list)->chaser));
    QVERIFY(list != nullptr);
    QToolButton *more = rt->findChild<QToolButton *>(QStringLiteral("crMessagesMore"));
    QWidget *bar = rt->findChild<QWidget *>(QStringLiteral("crRecover"));
    QPushButton *back = rt->findChild<QPushButton *>(QStringLiteral("crRecoverAct"));
    CutLabel *said = static_cast<CutLabel *>(rt->findChild<QLabel *>(QStringLiteral("crRecoverText")));
    QVERIFY(more != nullptr && bar != nullptr && back != nullptr && said != nullptr);
    doc->showControl()->setGuardClock([this]() { return m_now; });
    // A cue with a long name, so that the line is too long for a small window by itself.
    ShowTree::Cue first = doc->showTree()->cueList(m_list)->cues.first();
    const QString name = first.name;
    first.name = QStringLiteral("Thunder over the heath, the witches come up out of the ground at the back of the stage");
    QVERIFY(doc->showTree()->setCue(first));

    const QString longLine = QStringLiteral("8 fixtures use this show's own copy of Chauvet SlimPAR Pro H USB, Elation "
                                            "Platinum Beam 5R, and this computer has a different one. Nothing switches "
                                            "by itself: Review… ▸ Use This Computer's to switch.");
    for (const bool aboutFiles : { true, false })
    {
        doc->masterTimer()->stopAllFunctions();
        doc->setMode(Doc::Design);
        settle(m_app, 50);
        m_app->showViewNotice(longLine, QStringLiteral("Review…"), []() {});
        m_app->m_viewNotice->setProperty("aboutFiles", aboutFiles);
        settle(m_app);
        QVERIFY(rt->isMessageShown(m_app->m_viewNotice));
        doc->setMode(Doc::Operate);
        settle(m_app, 50);
        // About files: Design's. Anything else stays, after what is more urgent.
        QCOMPARE(rt->isMessageShown(m_app->m_viewNotice), !aboutFiles);
        m_now += 100000;
        rt->go();
        QTRY_VERIFY_WITH_TIMEOUT(list->isRunning() && list->currentStepIndex() == 0, 3000);
        rt->stopAllButton()->click();
        QTRY_VERIFY_WITH_TIMEOUT(rt->isRecoveryShown(), 3000);
        QVERIFY2(rt->recoveryText().contains(QStringLiteral("Thunder over the heath")), qPrintable(rt->recoveryText()));
        for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            const QString at = QStringLiteral("%1x%2%3").arg(size.width()).arg(size.height())
                                   .arg(aboutFiles ? QString() : QStringLiteral(", with a long line"));
            m_app->resize(size);
            settle(m_app, 100);
            QVERIFY2(bar->isVisible(), qPrintable(at + QStringLiteral(": what was stopped is not on the row; it says ")
                                                  + more->text()));
            QVERIFY2(said->width() > 100, qPrintable(QStringLiteral("%1: %2 px of its words").arg(at).arg(said->width())));
            // The way back whole, and pressable.
            QVERIFY2(back->isVisible() && back->width() >= back->sizeHint().width(), qPrintable(at));
            QCOMPARE(more->isVisible(), said->isCut() || !aboutFiles);
            if (said->isCut())
                QVERIFY2(more->toolTip().startsWith(rt->recoveryText()), qPrintable(at + more->toolTip()));
            QVERIFY(!rt->findChild<QWidget *>(QStringLiteral("crMessagesQuiet"))->isVisible());
            const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
            if (!dir.isEmpty())
                m_app->grab().save(QStringLiteral("%1/runtab-%2x%3-stopped%4.png").arg(dir).arg(size.width())
                                       .arg(size.height()).arg(aboutFiles ? QString() : QStringLiteral("-long")));
        }
        // Cut at 1024: More has it whole, with its way back.
        m_app->resize(1024, 640);
        settle(m_app, 100);
        if (said->isCut())
        {
            more->click();
            settle(m_app);
            QVERIFY(!rt->m_morePanel.isNull() && rt->m_morePanel->isVisible());
            QLabel *whole = rt->m_morePanel->findChild<QLabel *>(QStringLiteral("crMoreText"));
            QVERIFY(whole != nullptr);
            QCOMPARE(whole->text(), rt->recoveryText());
            QPushButton *load = rt->m_morePanel->findChild<QPushButton *>(QStringLiteral("crRecoverActMore"));
            QVERIFY(load != nullptr);
            load->click();
            settle(m_app, 50);
            QVERIFY(!rt->isRecoveryShown());
            QCOMPARE(doc->showControl()->loadedStep(list->id()), 0);
        }
        else
            QVERIFY(false);     // the name above is long enough to be cut there
    }
    m_app->hideViewNotice();
    doc->masterTimer()->stopAllFunctions();
    doc->setMode(Doc::Design);
    first.name = name;
    QVERIFY(doc->showTree()->setCue(first));
    m_app->resize(1440, 900);
    settle(m_app, 50);
}

void RunTabStable_Test::aLostPadsLineHasHowToConnect()
{
    m_app->hideViewNotice();
    const QString text = QStringLiteral("Controller 'DualSense Wireless Controller' disconnected — universe 2. "
                                        "Not working until it is back: GO of Main.");
    m_app->m_inputNotices->m_noticePad = InputDeviceNotices::Device();
    m_app->showInputDeviceNotice(text, true);
    settle(m_app, 50);
    QVERIFY(m_app->m_viewNoticeButton->isHidden());

    InputDeviceNotices::Device pad;
    pad.universe = 1;
    pad.name = QStringLiteral("DualSense Wireless Controller");
    pad.padKind = QStringLiteral("dualsense");
    m_app->m_inputNotices->m_noticePad = pad;
    m_app->showInputDeviceNotice(text, true);
    settle(m_app, 50);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900) })
    {
        m_app->resize(size);
        settle(m_app, 100);
        QVERIFY(!m_app->m_viewNoticeButton->isHidden());
        QCOMPARE(m_app->m_viewNoticeButton->text(), InputDeviceNotices::howToLabel());
        if (!dir.isEmpty())
        {
            QDir().mkpath(dir);
            QVERIFY(m_app->grab().save(QDir(dir).filePath(QStringLiteral("lost-dualsense-%1.png").arg(size.width()))));
        }
    }
    QVERIFY(m_app->m_viewNoticeButton->isVisible());

    const int problems = MessageLog::instance()->unseenProblems();
    const int said = MessageLog::instance()->entries().last().count;
    QTest::mouseClick(m_app->m_viewNoticeButton, Qt::LeftButton);
    settle(m_app, 50);
    // The button says nothing new and hides nothing.
    QCOMPARE(MessageLog::instance()->unseenProblems(), problems);
    QCOMPARE(MessageLog::instance()->entries().last().count, said);
    PadPairingHelp *help = m_app->findChild<PadPairingHelp *>(QStringLiteral("padPairingHelp"));
    QVERIFY(help != nullptr && help->isVisible());
    QVERIFY(!help->isModal());
    QCOMPARE(help->universe(), quint32(1));
    // What stopped working is still said, in amber.
    QVERIFY(m_app->m_viewNotice->property("wanted").toBool());
    QCOMPARE(m_app->m_viewNoticeText->text(), text);
    QVERIFY(m_app->m_viewNotice->styleSheet().contains(QStringLiteral("#f5a623")));
    delete help;
    m_app->m_inputNotices->m_noticePad = InputDeviceNotices::Device();
    m_app->hideViewNotice();
}

void RunTabStable_Test::aGroupMasterTakesNoKeys()
{
    CueRunner *rt = m_app->findChild<CueRunner *>(QStringLiteral("runTab"));
    QVERIFY(rt != nullptr && rt->isVisible());
    const QList<QSlider *> faders = rt->findChildren<QSlider *>(QStringLiteral("groupMasterFader"));
    QCOMPARE(faders.size(), 2);
    m_app->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_app));
    for (QSlider *fader : faders)
    {
        rt->m_tree->setFocus();
        QTest::mouseClick(fader, Qt::LeftButton);
        QVERIFY2(QApplication::focusWidget() != fader, "a group master clicked has the keyboard");
        const int level = fader->value();
        for (int key : { Qt::Key_Down, Qt::Key_Home, Qt::Key_PageDown })
            QTest::keyClick(QApplication::focusWidget(), Qt::Key(key));
        QCOMPARE(fader->value(), level);
        // A Mac gives a fader the keyboard by Tab only.
        QCOMPARE(fader->focusPolicy(), Qt::NoFocus);
        FixtureGroup *g = m_app->doc()->fixtureGroup(fader->property("groupMasterId").toUInt());
        if (g != nullptr)
            g->setMasterLevel(UCHAR_MAX);
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    RunTabStable_Test test;
    return QTest::qExec(&test, argc, argv);
}
