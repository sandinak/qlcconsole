/*
  Q Light Controller Plus
  focusmode_test.cpp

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

#include <QtTest>
#include "../common/fixtureeditor.h"
#include <QSignalSpy>
#include <QPushButton>
#include <QListWidget>
#include <QToolButton>
#include <QComboBox>
#include <QStandardItemModel>
#include <QLabel>
#include <QPointer>
#include <QSettings>
#include <QClipboard>
#include <QTreeWidget>
#include <QMessageBox>
#include <QXmlStreamReader>
#include <QScopeGuard>

#include "focusmode_test.h"
#include "../common/layoutstability.h"
#include "iopluginstub.h"
#include "qlcfile.h"
#include "programmercontroller.h"
#include "followspotmover.h"
#include "followspotoperator.h"
#include "padrun.h"
#include "monitorproperties.h"
#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "controllertestpanel.h"
#include "controlsurfaceswindow.h"
#include "controllerkeepalive.h"
#include "focuscontrolmap.h"
#include "focusmodepanel.h"
#include "focussession.h"
#include "outputrulekeeper.h"
#include "showcontrol.h"
#include "universe.h"
#include "gamepadrole.h"
#include "qlcphysical.h"
#include "stagetarget.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "app.h"
#include "programmingmanager.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "chaserstep.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

using R = GamepadRole::Role;

namespace
{
/* A 540/270 spot: pan, tilt, dimmer, free at (x, y) metres, hung at 5 m. */
Fixture *makeSpot(Doc *doc, const QString &name, float x, float y)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Focus Map Spot " + name);
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    const char *names[] = { "Pan", "Tilt", "Dimmer" };
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);
    mode->insertHead(-1, head);
    def->addMode(mode);

    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(doc->fixtures().size() * 3));
    if (doc->addFixture(fxi) == false)
        return nullptr;
    doc->monitorProperties()->setFixturePosition(fxi->id(), 0, 0,
                                                 QVector3D(x * 1000.0f, y * 1000.0f, 5.0f));
    return fxi;
}

/* A wash with a 10-40 degree zoom channel and a focus channel, at 200. */
Fixture *makeZoomWash(Doc *doc)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Focus Map Zoom Wash");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("5ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity,
                                         QLCChannel::Beam, QLCChannel::Beam };
    const QLCChannel::Preset presets[] = { QLCChannel::Custom, QLCChannel::Custom, QLCChannel::Custom,
                                           QLCChannel::BeamZoomSmallBig, QLCChannel::BeamFocusNearFar };
    const char *names[] = { "Pan", "Tilt", "Dimmer", "Zoom", "Focus" };
    QLCFixtureHead head;
    for (int k = 0; k < 5; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        if (presets[k] != QLCChannel::Custom)
            ch->setPreset(presets[k]);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10.0);
    ph.setLensDegreesMax(40.0);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *wash = new Fixture(doc);
    wash->setName("Wash 1");
    wash->setFixtureDefinition(def, mode);
    wash->setUniverse(0);
    wash->setAddress(200);
    if (!doc->addFixture(wash))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(wash->id(), 0, 0, QVector3D(3000.0f, 2000.0f, 5.0f));
    return wash;
}

/* The gamepad's channels: the four stick axes, then the buttons. */
enum Ch : quint32
{
    LX = 0, LY = 1, RX = 2, RY = 3, LT = 4, RT = 5,
    BtnA = 10, BtnB = 11, BtnX = 12, BtnY = 13, BtnLB = 14, BtnRB = 15,
    BtnView = 16, BtnMenu = 17, Up = 18, Down = 19, Left = 20, Right = 21,
    // A PlayStation pad's touchpad (Q170).
    TouchX = 22, TouchY = 23, TouchDown = 24, Touch2X = 25, Touch2Y = 26, Touch2Down = 27,
    TouchClick = 28, BtnLS = 29, BtnRS = 30
};
}

void FocusMode_Test::initTestCase()
{
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    m_stub = static_cast<IOPluginStub *>(
        m_doc->ioPluginCache()->plugin(QStringLiteral("I/O Plugin Stub")));
    QVERIFY2(m_stub != nullptr, "the I/O plugin stub did not load");
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 0));

    Fixture *a = makeSpot(m_doc, "A", 2.0f, 2.0f);
    Fixture *b = makeSpot(m_doc, "B", 4.0f, 2.0f);
    QVERIFY(a != nullptr && b != nullptr);
    m_heads = { a->id(), b->id() };
    StageTarget *t = m_doc->monitorProperties()->addStageTarget();
    t->setName(QStringLiteral("Centre"));
    t->setPosition(QVector3D(3.0f, 5.0f, 0.0f));
    m_target = t->id();
}

void FocusMode_Test::init()
{
    QSettings().remove(QStringLiteral("focusmode/input"));
    QSettings().remove(QStringLiteral("focusmode/inputDevice"));
    m_doc->programmer()->focusSession()->setStepDegrees(0.1f);   // + in a test before
    unplugPad();
}

void FocusMode_Test::cleanup()
{
    if (FocusModePanel *panel = FocusModePanel::instance())
    {
        QPointer<FocusModePanel> guard(panel);
        m_doc->programmer()->focusSession()->discardAll();
        panel->requestExit();
        QTRY_VERIFY(guard.isNull());
    }
    QVERIFY(!m_doc->programmer()->focusSession()->isActive());
}

void FocusMode_Test::cleanupTestCase()
{
    unplugPad();
    delete m_doc;
    m_doc = nullptr;
}

void FocusMode_Test::aPadPressMovesNoRunningList()
{
    plugInPad();
    auto unbind = qScopeGuard([this]() { m_stub->m_buttonActions.clear(); });
    // The shipped Xbox profile's button actions, as the HID plugin reports
    // them, by the role each button has.
    {
        QFile f(QString(QLC_TEST_RESOURCE_ROOT) + "hidprofiles/xbox.qxhid");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&f);
        while (!xml.atEnd())
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("Button"))
            {
                const QString role = xml.attributes().value("role").toString();
                const QString action = xml.attributes().value("action").toString();
                for (auto it = m_stub->m_channelRoles.cbegin(); it != m_stub->m_channelRoles.cend(); ++it)
                    if (it.value() == role && !action.isEmpty())
                        m_stub->m_buttonActions.insert(it.key(), action);
            }
    }
    InputOutputMap *iom = m_doc->inputOutputMap();
    ProgrammerController *pc = m_doc->programmer();
    QVERIFY(!pc->focusSession()->isActive());
    ProgrammingManager mgr(nullptr, m_doc);

    // A Show Tree list, running its first cue, and a plain chaser (a VC
    // cue list), running its first step.
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Pad");
    const quint32 listId = st->addCueList(prod, "Full Show", ShowTree::ListMode::NonTracking);
    st->addCue(listId, -1, "One");
    st->addCue(listId, -1, "Two");
    st->addCue(listId, -1, "Three");
    Chaser *list = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(list != nullptr);
    Chaser *vcList = new Chaser(m_doc);
    vcList->setDuration(Function::infiniteSpeed());
    m_doc->addFunction(vcList);
    QList<quint32> made { vcList->id() };
    for (int i = 0; i < 3; ++i)
    {
        Scene *s = new Scene(m_doc);
        m_doc->addFunction(s);
        made << s->id();
        vcList->addStep(ChaserStep(s->id()));
    }
    m_doc->masterTimer()->start();
    auto tidy = qScopeGuard([&]() {
        m_doc->masterTimer()->stopAllFunctions();
        m_doc->masterTimer()->stop();
        st->removeProduction(prod);
        for (quint32 id : made)
            m_doc->deleteFunction(id);
    });
    auto ticks = [](int n) { QTest::qWait(n * 40); };
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = list->id();
    QVERIFY(m_doc->showControl()->execute(go));
    vcList->start(m_doc->masterTimer(), FunctionParent::master());
    QTRY_VERIFY(list->isRunning() && vcList->isRunning());
    ticks(3);
    QCOMPARE(list->currentStepIndex(), 0);
    QCOMPARE(vcList->currentStepIndex(), 0);

    QSignalSpy actions(pc, &ProgrammerController::buttonActionTriggered);
    QSignalSpy commands(m_doc->showControl(), &ShowControl::commandHandled);
    auto press = [iom](quint32 ch) {
        emit iom->inputValueChanged(0, ch, 255, QString());
        emit iom->inputValueChanged(0, ch, 0, QString());
    };
    // Picked up mid-show: A, B, A again. Nothing moves.
    press(BtnA);
    press(BtnB);
    press(BtnA);
    ticks(3);
    QCOMPARE(actions.count(), 0);
    QCOMPARE(commands.count(), 0);
    QCOMPARE(list->currentStepIndex(), 0);
    QCOMPARE(vcList->currentStepIndex(), 0);

    // Bound on purpose (the profile editor): the VC chaser steps as in
    // QLC+; the Show Tree list moves only as a GO through show control.
    m_stub->m_buttonActions.insert(BtnA, QStringLiteral("chaser_step_forward"));
    press(BtnA);
    QCOMPARE(actions.count(), 1);
    QCOMPARE(commands.count(), 1);
    QVERIFY(commands.first().first().toString().startsWith("GO"));
    QTRY_COMPARE(list->currentStepIndex(), 1);
    QTRY_COMPARE(vcList->currentStepIndex(), 1);
}

void FocusMode_Test::plugInPad()
{
    m_stub->m_deviceKind.clear();      // an Xbox-style pad, as the profile says
    m_stub->m_channelRoles = { { LX, "lx" }, { LY, "ly" }, { RX, "rx" }, { RY, "ry" },
                               { BtnA, "a" }, { BtnB, "b" }, { BtnX, "x" }, { BtnY, "y" },
                               { BtnLB, "lb" }, { BtnRB, "rb" }, { BtnView, "back" },
                               { BtnMenu, "start" }, { Up, "dpad_up" }, { Down, "dpad_down" },
                               { Left, "dpad_left" }, { Right, "dpad_right" } };
    m_stub->m_channelNames = { { LX, "Left Stick X" }, { LY, "Left Stick Y" },
                               { RX, "Right Stick X" }, { RY, "Right Stick Y" },
                               { BtnA, "A" }, { BtnB, "B" }, { BtnX, "X" }, { BtnY, "Y" },
                               { BtnLB, "LB" }, { BtnRB, "RB" }, { BtnView, "View" },
                               { BtnMenu, "Menu" }, { Up, "D-pad Up" }, { Down, "D-pad Down" },
                               { Left, "D-pad Left" }, { Right, "D-pad Right" } };
    m_doc->programmer()->autoBindFromProfile();
    emit m_doc->inputOutputMap()->pluginConfigurationChanged(m_stub->name(), true);
}

void FocusMode_Test::plugInPlayStationPad(const QString &kind)
{
    plugInPad();
    // The shipped profile's names and the touchpad's channels.
    m_stub->m_channelNames = { { LX, "Left Stick X" }, { LY, "Left Stick Y" },
                               { RX, "Right Stick X" }, { RY, "Right Stick Y" },
                               { BtnA, "Cross" }, { BtnB, "Circle" }, { BtnX, "Square" },
                               { BtnY, "Triangle" }, { BtnLB, "L1" }, { BtnRB, "R1" },
                               { BtnView, "Create / Share" }, { BtnMenu, "Options" },
                               { Up, "D-pad Up" }, { Down, "D-pad Down" }, { Left, "D-pad Left" },
                               { Right, "D-pad Right" }, { TouchX, "Touch X" }, { TouchY, "Touch Y" },
                               { TouchDown, "Touch" }, { Touch2X, "Second Touch X" },
                               { Touch2Y, "Second Touch Y" }, { Touch2Down, "Second Touch" },
                               { TouchClick, "Touchpad" } };
    m_stub->m_channelRoles.insert(TouchX, "touch_x");
    m_stub->m_channelRoles.insert(TouchY, "touch_y");
    m_stub->m_channelRoles.insert(TouchDown, "touch_down");
    m_stub->m_channelRoles.insert(Touch2X, "touch2_x");
    m_stub->m_channelRoles.insert(Touch2Y, "touch2_y");
    m_stub->m_channelRoles.insert(Touch2Down, "touch2_down");
    m_stub->m_channelRoles.insert(TouchClick, "touchpad");
    m_stub->m_deviceKind = kind;
    emit m_doc->inputOutputMap()->pluginConfigurationChanged(m_stub->name(), true);
}

void FocusMode_Test::unplugPad()
{
    if (m_stub == nullptr)
        return;
    m_stub->m_channelRoles.clear();
    m_stub->m_channelNames.clear();
    m_stub->m_deviceKind.clear();
    emit m_doc->inputOutputMap()->pluginConfigurationChanged(m_stub->name(), true);
}

static FocusSession::Options optionsFor(const QList<quint32> &heads, quint32 target)
{
    FocusSession::Options o;
    o.fixtures = heads;
    o.first.kind = FocusSession::Reference::Target;
    o.first.id = target;
    return o;
}

void FocusMode_Test::theMapShowsTheProfilesBindings()
{
    /* Another maker's pad: its own names, roles saying what they are, and
       no Y (triangle) in this profile. */
    m_stub->m_channelRoles = { { LX, "lx" }, { LY, "ly" }, { RX, "rx" }, { RY, "ry" },
                               { BtnA, "a" }, { BtnB, "b" }, { BtnX, "x" },
                               { BtnLB, "lb" }, { BtnRB, "rb" }, { BtnView, "back" },
                               { BtnMenu, "start" }, { Up, "dpad_up" }, { Down, "dpad_down" },
                               { Left, "dpad_left" }, { Right, "dpad_right" } };
    m_stub->m_channelNames = { { BtnA, "Cross" }, { BtnB, "Circle" }, { BtnX, "Square" },
                               { BtnLB, "L1" }, { BtnRB, "R1" }, { BtnView, "Share" },
                               { BtnMenu, "Options" } };
    m_doc->programmer()->autoBindFromProfile();

    const ProgrammerController::FocusController pad = m_doc->programmer()->focusController();
    QVERIFY(pad.present);
    QCOMPARE(pad.universe, 0u);
    QCOMPARE(pad.controls.value(R::A), QString("Cross"));
    QVERIFY(!pad.controls.contains(R::Y));

    QString why;
    QPointer<FocusModePanel> panel =
        FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusControlMap *map = panel->controlMap();
    QVERIFY(map != nullptr);
    QCOMPARE(map->mode(), FocusControlMap::ControllerMap);

    // Each control: what it does here, by its role, under its own name.
    QCOMPARE(map->actionText(R::A), QString("Save"));
    QCOMPARE(map->controlName(R::A), QString("Cross"));
    QCOMPARE(map->actionText(R::RB), QString("Next fixture"));
    QCOMPARE(map->controlName(R::RB), QString("R1"));
    QCOMPARE(map->actionText(R::LB), QString("Previous fixture"));
    QCOMPARE(map->actionText(R::B), QString("Revert"));
    QCOMPARE(map->actionText(R::X), QString("Zero"));
    QCOMPARE(map->actionText(R::Back), QString("Undo save"));
    QCOMPARE(map->controlName(R::Back), QString("Share"));
    QCOMPARE(map->actionText(R::Start), QString("Exit"));
    QCOMPARE(map->actionText(R::LeftX), QString("Nudge"));
    QCOMPARE(map->actionText(R::RightX), QString("Fine nudge"));
    QVERIFY2(map->actionText(R::DpadUp).contains("Spot down"), qPrintable(map->actionText(R::DpadUp)));   // Q103
    // Named by role only: the usual name.
    QCOMPARE(map->controlName(R::DpadLeft), QString("D-pad left"));

    // What the profile does not have is greyed; what Focus mode does not
    // use says nothing.
    QVERIFY(map->isMapped(R::A));
    QVERIFY(!map->isMapped(R::Y));
    QCOMPARE(map->actionText(R::Y), QString("Scope: group \342\206\224 fixture"));
    QCOMPARE(map->actionText(R::LS), QString("Second reference"));
    QVERIFY(!map->isMapped(R::LeftTrigger));
    QVERIFY(map->actionText(R::LeftTrigger).isEmpty());

    // The step the arrow keys take follows + and -.
    QTest::keyClick(panel, Qt::Key_Plus);
    QVERIFY2(map->keyAction(Qt::Key_Up).contains("1\302\260"), qPrintable(map->keyAction(Qt::Key_Up)));
    QVERIFY(map->grab().width() > 0);   // and it paints
}

void FocusMode_Test::aPlayStationPadIsCalledByItsOwnNames()
{
    ProgrammerController *pc = m_doc->programmer();
    // The plugin says what it is; without that, the profile does.
    plugInPlayStationPad(QStringLiteral("dualshock4"));
    QCOMPARE(pc->focusController().family, PadNames::DualShock4);
    QCOMPARE(pc->padText(QStringLiteral("{A} saves")), QString("Cross saves"));
    plugInPlayStationPad(QStringLiteral("dualsense"));
    QCOMPARE(pc->focusController().family, PadNames::DualSense);
    plugInPlayStationPad(QString());
    QCOMPARE(pc->focusController().family, PadNames::DualShock4);
    plugInPad();
    QCOMPARE(pc->focusController().family, PadNames::Xbox);
    QCOMPARE(pc->padText(QStringLiteral("{A} saves")), QString("A saves"));

    plugInPlayStationPad(QStringLiteral("dualshock4"));
    QString why;
    QPointer<FocusModePanel> panel =
        FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = pc->focusSession();
    QCOMPARE(s->padFamily(), PadNames::DualShock4);
    FocusControlMap *map = panel->controlMap();
    QCOMPARE(map->family(), PadNames::DualShock4);
    QCOMPARE(map->controlName(R::A), QString("Cross"));
    QCOMPARE(map->controlName(R::Y), QString("Triangle"));
    QCOMPARE(map->controlName(R::Back), QString("Share"));     // not "Create / Share"
    QCOMPARE(map->controlName(R::Start), QString("Options"));
    QCOMPARE(map->controlName(R::LB), QString("L1"));
    QCOMPARE(map->controlName(R::Guide), QString("PS button"));
    // Its touchpad is on the map: a trackpad's fine aim; click says the light.
    QVERIFY(map->isMapped(R::TouchX));
    QVERIFY(map->isMapped(R::TouchClick));
    QVERIFY(map->actionText(R::TouchClick).contains("Fine nudge"));
    QCOMPARE(ControllerScheme::verbFor(R::TouchClick), ControllerScheme::WhereAmI);
    QVERIFY(map->grab().width() > 0);

    // The panel's words: Cross to save, Circle to revert.
    const quint32 first = s->currentFixture();
    s->nudge(1.0f, 0.0f);
    QVERIFY(s->isDirty(first));
    QLabel *saved = panel->findChild<QLabel *>("focusSaved");
    QVERIFY(saved != nullptr);
    QVERIFY2(saved->text().contains("(Cross to save, Circle to revert)"), qPrintable(saved->text()));
    QLabel *scope = panel->findChild<QLabel *>("focusScope");
    QVERIFY2(scope->text().contains("Triangle switches"), qPrintable(scope->text()));

    // A DualSense calls Share "Create".
    plugInPlayStationPad(QStringLiteral("dualsense"));
    QCOMPARE(map->family(), PadNames::DualSense);
    QCOMPARE(map->controlName(R::Back), QString("Create"));

    // An Xbox pad: its own letters, no touchpad, and the words as before.
    plugInPad();
    QCOMPARE(map->family(), PadNames::Xbox);
    QCOMPARE(map->controlName(R::A), QString("A"));
    QCOMPARE(map->controlName(R::Back), QString("View"));
    QVERIFY(!map->isMapped(R::TouchX));
    s->nudge(0.5f, 0.0f);      // the panel says it again
    QVERIFY2(saved->text().contains("(A to save, B to revert)"), qPrintable(saved->text()));
    QVERIFY(map->grab().width() > 0);
    s->discardAll();
}

void FocusMode_Test::theTouchpadAimsZoomsAndFocuses()
{
    Fixture *wash = makeZoomWash(m_doc);
    QVERIFY(wash != nullptr);
    const quint32 washId = wash->id();
    auto drop = qScopeGuard([this, washId]() { m_doc->deleteFixture(washId); });
    plugInPlayStationPad(QStringLiteral("dualshock4"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    ProgrammerController *pc = m_doc->programmer();
    FocusSession *s = pc->focusSession();
    QString why;
    QPointer<FocusModePanel> panel =
        FocusModePanel::startWith(m_doc, nullptr, optionsFor({ washId }, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QCOMPARE(s->currentFixture(), washId);
    auto send = [iom](quint32 ch, int v) { emit iom->inputValueChanged(0, ch, uchar(v), QString()); };
    auto touch = [&](int finger, int x, int y, bool down) {
        send(finger == 0 ? TouchX : Touch2X, x);
        send(finger == 0 ? TouchY : Touch2Y, y);
        send(finger == 0 ? TouchDown : Touch2Down, down ? 255 : 0);
    };
    QSignalSpy said(pc, &ProgrammerController::operatorAnnounce);

    // One finger: lands (nothing), then 51 steps right and 51 up -- a fifth
    // of the pad -- nudges pan and tilt by a fifth of touchDegrees().
    touch(0, 100, 150, true);
    pc->applyDesignJoystick();
    QCOMPARE(s->liveOffset(washId), FocusSession::Offset());
    QVERIFY(panel->controlMap()->isLit(R::TouchClick));     // a finger on it
    touch(0, 151, 99, true);
    pc->applyDesignJoystick();
    const float fifth = ProgrammerController::touchDegrees() * pc->joystickSensitivity() / 5.0f;
    QVERIFY2(qAbs(s->liveOffset(washId).pan - fifth) < 0.011f, qPrintable(QString::number(s->liveOffset(washId).pan)));
    QVERIFY2(qAbs(s->liveOffset(washId).tilt - fifth) < 0.011f, qPrintable(QString::number(s->liveOffset(washId).tilt)));
    // Lifted, and landing somewhere else: no jump.
    const FocusSession::Offset aimed = s->liveOffset(washId);
    touch(0, 151, 99, false);
    pc->applyDesignJoystick();
    QVERIFY(!panel->controlMap()->isLit(R::TouchClick));
    touch(0, 10, 240, true);
    pc->applyDesignJoystick();
    pc->applyDesignJoystick();
    QCOMPARE(s->liveOffset(washId), aimed);
    touch(0, 10, 240, false);
    pc->applyDesignJoystick();

    // Two fingers up: spot down (narrower), said once in the crew's word.
    double deg = 0.0, lo = 0.0, hi = 0.0;
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    const double startDeg = deg;
    said.clear();
    touch(0, 100, 200, true);
    touch(1, 150, 200, true);
    pc->applyDesignJoystick();
    touch(0, 100, 175, true);
    touch(1, 150, 175, true);
    pc->applyDesignJoystick();
    touch(0, 100, 150, true);
    touch(1, 150, 150, true);
    pc->applyDesignJoystick();
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    const double expect = startDeg - 50.0 / 255.0 * ProgrammerController::touchBeamDegrees();
    QVERIFY2(qAbs(deg - qMax(lo, expect)) < 0.15, qPrintable(QString("%1 vs %2").arg(deg).arg(expect)));
    int spotDown = 0;
    for (const QList<QVariant> &line : said)
        if (line.at(0).toString() == ControllerScheme::crewWord(ControllerScheme::ZoomNarrower))
            ++spotDown;
    QCOMPARE(spotDown, 1);
    // Sideways in the same gesture does not focus: one thing a gesture.
    double focus = 0.0;
    QVERIFY(s->focusLevel(washId, focus));
    const double startFocus = focus;
    touch(0, 140, 150, true);
    touch(1, 190, 150, true);
    pc->applyDesignJoystick();
    QVERIFY(s->focusLevel(washId, focus));
    QCOMPARE(focus, startFocus);
    touch(0, 140, 150, false);
    touch(1, 190, 150, false);
    pc->applyDesignJoystick();

    // A new two-finger gesture to the right: sharper.
    touch(0, 50, 100, true);
    touch(1, 50, 160, true);
    pc->applyDesignJoystick();
    touch(0, 101, 100, true);
    touch(1, 101, 160, true);
    pc->applyDesignJoystick();
    QVERIFY(s->focusLevel(washId, focus));
    QVERIFY2(qAbs(focus - (startFocus + ProgrammerController::touchFocusSpan() / 5.0)) < 0.011,
             qPrintable(QString::number(focus)));
    touch(0, 101, 100, false);
    touch(1, 101, 160, false);
    pc->applyDesignJoystick();

    // The click says the light (RS's verb), and moves nothing.
    QSignalSpy light(s, &FocusSession::sayLight);
    const FocusSession::Offset before = s->liveOffset(washId);
    send(TouchClick, 255);
    send(TouchClick, 0);
    QCOMPARE(light.count(), 1);
    QCOMPARE(s->liveOffset(washId), before);

    // Holding (both stick clicks): the touchpad moves nothing either.
    pc->setHolding(true);
    touch(0, 100, 100, true);
    pc->applyDesignJoystick();
    touch(0, 200, 100, true);
    pc->applyDesignJoystick();
    QCOMPARE(s->liveOffset(washId), before);
    pc->setHolding(false);
    touch(0, 200, 100, false);
    pc->applyDesignJoystick();

    s->discardAll();
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());
}

void FocusMode_Test::theDefaultFollowsTheDevice()
{
    // Nothing connected: the keyboard, and the controller not choosable.
    QCOMPARE(FocusModePanel::defaultInput(m_doc), FocusSession::KeyboardInput);
    {
        FocusModeSetupDialog setup(m_doc, Function::invalidId(), m_heads);
        QComboBox *use = setup.findChild<QComboBox *>("focusInput");
        QVERIFY(use != nullptr);
        QCOMPARE(setup.inputDevice(), FocusSession::KeyboardInput);
        QStandardItemModel *m = qobject_cast<QStandardItemModel *>(use->model());
        QVERIFY(m != nullptr);
        QVERIFY(!m->item(use->findData(int(FocusSession::ControllerInput)))->isEnabled());
    }
    QString why;
    QPointer<FocusModePanel> panel =
        FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = m_doc->programmer()->focusSession();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::KeyboardMap);
    QToolButton *useController = panel->findChild<QToolButton *>("focusUseController");
    QVERIFY(useController != nullptr);
    QVERIFY(!useController->isEnabled());
    // Asked for the controller with none there: still the keyboard.
    panel->setInputDevice(FocusSession::ControllerInput);
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());

    // A controller connected: the controller.
    plugInPad();
    QCOMPARE(FocusModePanel::defaultInput(m_doc), FocusSession::ControllerInput);
    {
        FocusModeSetupDialog setup(m_doc, Function::invalidId(), m_heads);
        QCOMPARE(setup.inputDevice(), FocusSession::ControllerInput);
    }
    panel = FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::ControllerMap);
    QVERIFY(panel->findChild<QToolButton *>("focusUseController")->isChecked());

    // Choosing the keyboard is remembered: next time it is the keyboard,
    // controller or not.
    panel->findChild<QToolButton *>("focusUseKeyboard")->click();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::KeyboardMap);
    QCOMPARE(QSettings().value("focusmode/inputDevice").toString(), QString("keyboard"));
    QCOMPARE(FocusModePanel::defaultInput(m_doc), FocusSession::KeyboardInput);
    panel->findChild<QToolButton *>("focusUseController")->click();
    QCOMPARE(FocusModePanel::defaultInput(m_doc), FocusSession::ControllerInput);
}

void FocusMode_Test::theStopKeepsUnsavedFocusAsADraft()
{
    FocusSession *s = m_doc->programmer()->focusSession();
    MonitorProperties *props = m_doc->monitorProperties();
    auto tidy = qScopeGuard([this]() { m_doc->outputRuleKeeper()->noteGo(); });
    QList<Universe *> ua;
    auto dimmerOut = [&](quint32 fid) {
        ua = m_doc->inputOutputMap()->claimUniverses();
        ua[0]->processFaders();                     // one frame
        const int v = int(ua[0]->preGMValue(int(m_doc->fixture(fid)->address()) + 2));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    auto stopAll = [this]() {
        ShowControl::Request off;
        off.command = ShowControl::AllOff;
        QVERIFY(m_doc->showControl()->run(off, ShowControl::RoutePad));
    };
    auto pickUpButton = [](FocusModePanel *p) { return p->findChild<QPushButton *>("focusDraftPickUp"); };
    auto offerShown = [](FocusModePanel *p) {
        QWidget *w = p->findChild<QWidget *>("focusDraftOffer");
        return w != nullptr && w->isVisibleTo(p);
    };

    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QVERIFY(!offerShown(panel));                 // nothing kept yet: no offer
    // Two lights nudged, not saved.
    const quint32 first = s->currentFixture();
    s->nudge(2.0f, 1.0f);
    s->next();
    const quint32 second = s->currentFixture();
    s->nudge(-1.5f, 0.5f);
    QCOMPARE(s->unsavedFixtures().size(), 2);
    const FocusSession::Offset firstLive = s->liveOffset(first);
    const FocusSession::Offset secondLive = s->liveOffset(second);
    QVERIFY(dimmerOut(second) > 0);              // its light on

    // The stop: the light dark in the very next frame, the rig as saved.
    stopAll();
    QCOMPARE(dimmerOut(second), 0);
    QVERIFY(!s->isActive());
    QTRY_VERIFY(panel.isNull());
    QCOMPARE(props->fixtureRigProps(first).panOffsetDeg, 0.0f);
    QCOMPARE(props->fixtureRigProps(second).panOffsetDeg, 0.0f);

    // Started again: the offer, with the count; nothing picked up by itself.
    panel = FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why,
                                      int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QVERIFY2(offerShown(panel), "no offer to pick up the focus the emergency stop ended");
    QVERIFY(pickUpButton(panel) != nullptr);
    QCOMPARE(pickUpButton(panel)->text(), QString("Pick Up Where You Stopped (2 Unsaved Changes)"));
    QVERIFY(s->unsavedFixtures().isEmpty());
    // Pick up: the values back, still unsaved; the offer gone.
    pickUpButton(panel)->click();
    QCOMPARE(s->liveOffset(first), firstLive);
    QCOMPARE(s->liveOffset(second), secondLive);
    QCOMPARE(props->fixtureRigProps(first).panOffsetDeg, firstLive.pan);
    QCOMPARE(s->unsavedFixtures().size(), 2);
    QVERIFY(!offerShown(panel));

    // Stopped again with them unsaved; this time Discard.
    stopAll();
    QTRY_VERIFY(panel.isNull());
    panel = FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why,
                                      int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QVERIFY(offerShown(panel));
    // A draft light nudged since the start leaves the offer: the count follows.
    QCOMPARE(pickUpButton(panel)->text(), QString("Pick Up Where You Stopped (2 Unsaved Changes)"));
    s->nudge(0.2f, 0.0f);
    QCOMPARE(pickUpButton(panel)->text(), QString("Pick Up Where You Stopped (1 Unsaved Change)"));
    s->revert();
    QPushButton *discard = panel->findChild<QPushButton *>("focusDraftDiscard");
    QVERIFY(discard != nullptr);
    discard->click();
    QVERIFY(!offerShown(panel));
    QCOMPARE(s->liveOffset(first), FocusSession::Offset());
    QVERIFY(s->unsavedFixtures().isEmpty());
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());
    // Gone for good: the next start offers nothing.
    panel = FocusModePanel::startWith(m_doc, nullptr, optionsFor(m_heads, m_target), &why,
                                      int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QVERIFY(!offerShown(panel));
}

void FocusMode_Test::theKeyboardIgnoresTheController()
{
    plugInPad();
    InputOutputMap *iom = m_doc->inputOutputMap();
    ProgrammerController *pc = m_doc->programmer();
    FocusSession *s = pc->focusSession();

    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    const quint32 first = s->currentFixture();

    QSignalSpy exitAsked(s, &FocusSession::exitRequested);
    QSignalSpy actions(pc, &ProgrammerController::buttonActionTriggered);
    auto press = [iom](quint32 ch) {
        emit iom->inputValueChanged(0, ch, 255, QString());
        emit iom->inputValueChanged(0, ch, 0, QString());
    };
    // A resting controller, knocked: nothing moves, nothing steps or saves.
    press(Right);
    press(BtnA);
    press(BtnRB);
    press(BtnMenu);
    emit iom->inputValueChanged(0, LX, 255, QString());
    emit iom->inputValueChanged(0, RY, 0, QString());
    for (int i = 0; i < 10; ++i)
        pc->applyDesignJoystick();
    QCOMPARE(s->currentFixture(), first);
    QCOMPARE(s->liveOffset(first), FocusSession::Offset());
    QVERIFY(!s->isChecked(first));
    QCOMPARE(exitAsked.count(), 0);
    QCOMPARE(actions.count(), 0);      // and nothing else heard it either
    QVERIFY(!panel->controlMap()->isLit(R::A));

    // The keys still work.
    QTest::keyClick(panel, Qt::Key_Right);
    QCOMPARE(s->liveOffset(first).pan, 0.1f);

    // On the controller, the stick moves it (the D-pad is zoom and focus).
    emit iom->inputValueChanged(0, LX, 128, QString());
    emit iom->inputValueChanged(0, RY, 128, QString());
    panel->setInputDevice(FocusSession::ControllerInput);
    emit iom->inputValueChanged(0, LX, 255, QString());
    for (int i = 0; i < 5; ++i)
        pc->applyDesignJoystick();
    emit iom->inputValueChanged(0, LX, 128, QString());
    QVERIFY(s->liveOffset(first).pan > 0.1f);
}

/* The changelog (Q140, Q103): H holds every light (and again lets go),
   and on the keyboard , . spot down / flood out the zoom and ; ' make the
   focus softer / sharper -- keys on the Focus mode panel. */
void FocusMode_Test::theKeysHoldZoomAndFocus()
{
    Fixture *wash = makeZoomWash(m_doc);
    QVERIFY(wash != nullptr);
    const quint32 washId = wash->id();

    ProgrammerController *pc = m_doc->programmer();
    FocusSession *s = pc->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor({ washId }, m_target), &why, int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    QCOMPARE(s->beamKind(washId), FocusSession::ZoomChannel);
    QVERIFY(s->hasFocusControl(washId));

    // The beam: , narrower (spot down), . wider (flood out).
    double deg = 0.0, lo = 0.0, hi = 0.0;
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    const double startDeg = deg;
    QTest::keyClick(panel, Qt::Key_Comma);
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    QCOMPARE(deg, startDeg - 1.0);
    QTest::keyClick(panel, Qt::Key_Period);
    QTest::keyClick(panel, Qt::Key_Period);
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    QCOMPARE(deg, startDeg + 1.0 > hi ? hi : startDeg + 1.0);
    QTest::keyClick(panel, Qt::Key_Comma, Qt::ShiftModifier);      // 5 at a time
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    QVERIFY(deg < startDeg - 3.0);
    const uchar zoomSent = s->pendingWrites().value(qMakePair(0, 203));
    QCOMPARE(int(zoomSent), qRound((deg - lo) / (hi - lo) * 255.0));

    // The focus: ' sharper, ; softer, from where it is.
    double focus = 0.0;
    QTest::keyClick(panel, Qt::Key_Apostrophe);
    QVERIFY(s->focusLevel(washId, focus));
    const double sharper = focus;
    QTest::keyClick(panel, Qt::Key_Semicolon);
    QTest::keyClick(panel, Qt::Key_Semicolon);
    QVERIFY(s->focusLevel(washId, focus));
    QVERIFY(qAbs(focus - (sharper - 0.04)) < 1e-6);
    QCOMPARE(int(s->pendingWrites().value(qMakePair(0, 204))), qRound(focus * 255.0));

    // H: every light holds -- the keys move nothing -- and H again lets go.
    QSignalSpy holding(pc, &ProgrammerController::holdingChanged);
    QTest::keyClick(panel, Qt::Key_H);
    QVERIFY(pc->isHolding());
    QVERIFY(s->isHolding());
    QCOMPARE(holding.count(), 1);
    // Said in the title, with a real dash (it was written twice-encoded:
    // "HOLDING \u00e2\u0080\u0094 click...").
    QString banner;
    foreach (QLabel *l, panel->findChildren<QLabel *>())
        if (l->text().startsWith(QLatin1String("HOLDING")))
            banner = l->text();
    QVERIFY2(banner.startsWith(QString::fromUtf8("HOLDING \u2014 click both sticks")), qPrintable(banner));
    const FocusSession::Offset before = s->liveOffset(washId);
    double heldDeg = 0.0, heldFocus = 0.0;
    QVERIFY(s->beamAngle(washId, heldDeg, lo, hi));
    QVERIFY(s->focusLevel(washId, heldFocus));
    QTest::keyClick(panel, Qt::Key_Right);
    QTest::keyClick(panel, Qt::Key_Period);
    QTest::keyClick(panel, Qt::Key_Apostrophe);
    QCOMPARE(s->liveOffset(washId), before);
    QVERIFY(s->beamAngle(washId, deg, lo, hi));
    QCOMPARE(deg, heldDeg);
    QVERIFY(s->focusLevel(washId, focus));
    QCOMPARE(focus, heldFocus);
    QTest::keyClick(panel, Qt::Key_H);
    QVERIFY(!pc->isHolding());
    QVERIFY(!s->isHolding());
    QTest::keyClick(panel, Qt::Key_Right);
    QVERIFY(s->liveOffset(washId) != before);

    s->discardAll();
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());
    QVERIFY(m_doc->deleteFixture(washId));
}

void FocusMode_Test::pressingLightsTheControl()
{
    plugInPad();
    InputOutputMap *iom = m_doc->inputOutputMap();
    FocusSession *s = m_doc->programmer()->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::ControllerInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusControlMap *map = panel->controlMap();

    // A button lights while it is held.
    emit iom->inputValueChanged(0, BtnB, 255, QString());
    QVERIFY(map->isLit(R::B));
    QVERIFY(!map->isLit(R::A));
    emit iom->inputValueChanged(0, BtnB, 0, QString());
    QVERIFY(!map->isLit(R::B));
    emit iom->inputValueChanged(0, Up, 255, QString());
    QVERIFY(map->isLit(R::DpadUp));
    emit iom->inputValueChanged(0, Up, 0, QString());

    // The sticks show where they are: left pushed right, right pushed up.
    emit iom->inputValueChanged(0, LX, 255, QString());
    emit iom->inputValueChanged(0, RY, 0, QString());
    QVERIFY(map->stickDeflection(false).x() > 0.9);
    QVERIFY(map->stickDeflection(true).y() < -0.9);
    emit iom->inputValueChanged(0, LX, 128, QString());
    emit iom->inputValueChanged(0, RY, 128, QString());
    QVERIFY(qAbs(map->stickDeflection(false).x()) < 0.05);

    // The keys light their own map.
    panel->setInputDevice(FocusSession::KeyboardInput);
    QCOMPARE(map->mode(), FocusControlMap::KeyboardMap);
    QTest::keyPress(panel, Qt::Key_Return);
    QVERIFY(map->isKeyLit(Qt::Key_Return));
    QVERIFY(map->isKeyLit(Qt::Key_Enter));      // one key on the map
    QVERIFY(s->isChecked(s->currentFixture()));
    QTest::keyRelease(panel, Qt::Key_Return);
    QVERIFY(!map->isKeyLit(Qt::Key_Return));
    QTest::keyPress(panel, Qt::Key_Up, Qt::ShiftModifier);
    QVERIFY(map->isKeyLit(Qt::Key_Up));
    QVERIFY(map->isKeyLit(Qt::Key_Shift));
    QTest::keyRelease(panel, Qt::Key_Up, Qt::ShiftModifier);
    QVERIFY(!map->isKeyLit(Qt::Key_Up));
    QCOMPARE(map->keyAction(Qt::Key_Escape), QString("Exit"));
    // The keyboard says what the controller says: one table, the tool's words.
    using CS = ControllerScheme::Verb;
    const QList<QPair<int, CS> > verbKeys = {
        { Qt::Key_BracketLeft, CS::PreviousItem }, { Qt::Key_BracketRight, CS::NextItem },
        { Qt::Key_PageUp, CS::PreviousGroup }, { Qt::Key_PageDown, CS::NextGroup },
        { Qt::Key_G, CS::CycleScope }, { Qt::Key_Return, CS::Keep }, { Qt::Key_Backspace, CS::Revert },
        { Qt::Key_0, CS::Reset }, { Qt::Key_Z, CS::Undo }, { Qt::Key_Escape, CS::Exit },
        { Qt::Key_R, CS::Alternate }, { Qt::Key_T, CS::Alternate }, { Qt::Key_W, CS::WhereAmI },
        { Qt::Key_Comma, CS::ZoomNarrower }, { Qt::Key_Period, CS::ZoomWider },
        { Qt::Key_Semicolon, CS::FocusNearer }, { Qt::Key_Apostrophe, CS::FocusFarther } };
    for (ControllerScheme::Tool tool : { ControllerScheme::FocusTool, ControllerScheme::FocusCallsTool })
    {
        map->setTool(tool);
        for (const auto &kv : verbKeys)
            QCOMPARE(map->keyAction(kv.first), ControllerScheme::label(tool, kv.second));
        for (int k : { Qt::Key_U, Qt::Key_N, Qt::Key_D, Qt::Key_H, Qt::Key_Minus, Qt::Key_Plus })
            QVERIFY2(!map->keyAction(k).isEmpty(), qPrintable(QKeySequence(k).toString()));
        // Every key the panel takes is on the map, as a key to click.
        QImage img(map->sizeHint(), QImage::Format_ARGB32);
        map->resize(map->sizeHint());
        map->render(&img);
        const QList<int> drawn = map->clickable();
        for (int k : { int(Qt::Key_PageUp), int(Qt::Key_PageDown), int(Qt::Key_G), int(Qt::Key_R),
                       int(Qt::Key_W), int(Qt::Key_U), int(Qt::Key_N), int(Qt::Key_D), int(Qt::Key_H),
                       int(Qt::Key_Comma), int(Qt::Key_Period), int(Qt::Key_Semicolon),
                       int(Qt::Key_Apostrophe), int(Qt::Key_Return) })
            if (!map->keyAction(k).isEmpty())
                QVERIFY2(drawn.contains(k), qPrintable(QKeySequence(k).toString()));
    }
    map->setTool(ControllerScheme::FocusCallsTool);
    QCOMPARE(map->keyAction(Qt::Key_R), QString("Target page: move the call's target"));
    QCOMPARE(map->keyAction(Qt::Key_Return), QString("Save for this venue"));
    map->setTool(ControllerScheme::FocusTool);
    QCOMPARE(map->keyAction(Qt::Key_R), QString("Second reference"));
    QCOMPARE(map->keyAction(Qt::Key_BracketRight), QString("Next fixture"));
    QVERIFY(map->keyAction(Qt::Key_F).isEmpty());
    QVERIFY(map->grab().width() > 0);
}

void FocusMode_Test::aDisconnectFallsBackToTheKeyboard()
{
    plugInPad();
    FocusSession *s = m_doc->programmer()->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QLabel *note = panel->findChild<QLabel *>("focusInputNote");
    QPushButton *back = panel->findChild<QPushButton *>("focusControllerBack");
    QVERIFY(note != nullptr && back != nullptr);
    QVERIFY(!note->isVisible());

    // Unplugged: the keyboard, said so -- and not remembered as a choice.
    unplugPad();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::KeyboardMap);
    QVERIFY(note->isVisible());
    QVERIFY2(note->text().contains("disconnected"), qPrintable(note->text()));
    QVERIFY(!back->isVisible());
    QVERIFY(!panel->findChild<QToolButton *>("focusUseController")->isEnabled());
    QVERIFY(QSettings().value("focusmode/inputDevice").toString().isEmpty());

    /* Back: it takes over by itself (RC2: "Use the Controller" was the only
       way back, and nobody saw it), and says so. */
    plugInPad();
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::ControllerMap);
    QVERIFY(note->isVisible());
    QVERIFY2(note->text().startsWith("Controller back"), qPrintable(note->text()));
    QVERIFY(!back->isVisible());
    QVERIFY(QSettings().value("focusmode/inputDevice").toString().isEmpty());
}

void FocusMode_Test::aPadThatSleepsIsPickedUpAgain()
{
    /* The real path: the plugin's device goes (a Bluetooth pad asleep) and
       comes back. The input patch is kept meanwhile and put back by name,
       and Focus mode reads the pad again without a restart. */
    plugInPad();
    m_stub->m_linesAreHardware = true;
    auto restore = qScopeGuard([this]() {
        m_stub->m_lineCount = 4;
        m_stub->m_linesAreHardware = false;
        if (m_doc->inputOutputMap()->inputPatch(0) == nullptr)
            m_stub->configure();
    });
    FocusSession *s = m_doc->programmer()->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QLabel *note = panel->findChild<QLabel *>("focusInputNote");
    QPushButton *back = panel->findChild<QPushButton *>("focusControllerBack");

    m_stub->m_lineCount = 0;            // asleep: no line for it
    m_stub->configure();                // the plugin's rescan
    QVERIFY(m_doc->inputOutputMap()->inputPatch(0) == nullptr);
    QVERIFY(m_doc->programmer()->focusController().present == false);
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QVERIFY2(note->text().contains("disconnected"), qPrintable(note->text()));

    QSignalSpy said(m_doc->programmer(), &ProgrammerController::operatorAnnounce);
    m_stub->m_lineCount = 4;            // awake
    m_stub->configure();
    QVERIFY(m_doc->inputOutputMap()->inputPatch(0) != nullptr);
    QVERIFY(m_doc->programmer()->focusController().present);
    // Taken up at once, and said -- no button to find.
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QVERIFY2(note->text().startsWith("Controller back"), qPrintable(note->text()));
    QVERIFY(!back->isVisible());
    QVERIFY(!said.isEmpty());
    QCOMPARE(said.last().at(0).toString(), QString("Controller back."));
    QCOMPARE(said.last().at(1).toInt(), int(ControllerScheme::ImportantPriority));

    // And the stick moves the light: the DMX the session sends changes.
    ProgrammerController *pc = m_doc->programmer();
    const quint32 cur = s->currentFixture();
    const QHash<QPair<int, int>, uchar> before = s->pendingWrites();
    emit m_doc->inputOutputMap()->inputValueChanged(0, LX, 255, QString());
    for (int i = 0; i < 10; ++i)
        pc->applyDesignJoystick();
    emit m_doc->inputOutputMap()->inputValueChanged(0, LX, 128, QString());
    QVERIFY(s->liveOffset(cur).pan > 0.0f);
    QVERIFY(s->pendingWrites() != before);
    s->discardAll();
    panel->close();
}

void FocusMode_Test::aPadAsleepAtTheStartIsSaidAndTakesOverWhenWoken()
{
    /* RC2: the pad asleep (Xbox auto-off), Focus mode started: it ran on the
       keyboard with only a grey "No controller connected", said nothing,
       and the pad, woken, was ignored. */
    ProgrammerController *pc = m_doc->programmer();
    FocusSession *s = pc->focusSession();
    // Said in every feedback setting (Q131): lights only too.
    const ControllerScheme::Feedback feedback = pc->operatorFeedback();
    pc->setOperatorFeedback(ControllerScheme::LightsFeedback);
    auto restore = qScopeGuard([pc, feedback]() { pc->setOperatorFeedback(feedback); });
    QSignalSpy said(pc, &ProgrammerController::operatorAnnounce);
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QLabel *note = panel->findChild<QLabel *>("focusInputNote");
    QPushButton *back = panel->findChild<QPushButton *>("focusControllerBack");
    QVERIFY(note->isVisible());
    QVERIFY2(note->text().startsWith("No controller connected: using the keyboard"),
             qPrintable(note->text()));
    QVERIFY(!back->isVisible());
    bool spoken = false;
    for (const QList<QVariant> &l : said)
        if (l.at(0).toString() == QLatin1String("No controller connected. Using the keyboard."))
            spoken = l.at(1).toInt() == int(ControllerScheme::ImportantPriority);
    QVERIFY2(spoken, "the start with no controller was not said, with Feedback on lights only");

    // Woken: it takes over, said, and moves the light.
    said.clear();
    plugInPad();
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::ControllerMap);
    QVERIFY2(note->text().startsWith("Controller back"), qPrintable(note->text()));
    QVERIFY(!said.isEmpty());
    QCOMPARE(said.last().at(0).toString(), QString("Controller back."));
    // Not remembered: it was nobody's choice.
    QVERIFY(QSettings().value("focusmode/inputDevice").toString().isEmpty());

    const quint32 cur = s->currentFixture();
    const QHash<QPair<int, int>, uchar> before = s->pendingWrites();
    emit m_doc->inputOutputMap()->inputValueChanged(0, LX, 255, QString());
    for (int i = 0; i < 10; ++i)
        pc->applyDesignJoystick();
    emit m_doc->inputOutputMap()->inputValueChanged(0, LX, 128, QString());
    QVERIFY(s->liveOffset(cur).pan > 0.0f);
    QVERIFY(s->pendingWrites() != before);
    s->discardAll();
}

void FocusMode_Test::theKeysNudgingHoldTheTakeoverABeat()
{
    // Woken while the keys are nudging: not snatched -- once they stop.
    FocusSession *s = m_doc->programmer()->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    QLabel *note = panel->findChild<QLabel *>("focusInputNote");
    QPushButton *back = panel->findChild<QPushButton *>("focusControllerBack");
    QTest::keyClick(panel, Qt::Key_Right);
    plugInPad();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QVERIFY2(note->text().contains("takes over when the keys stop"), qPrintable(note->text()));
    QVERIFY2(note->text().contains("Use the Controller"), qPrintable(note->text()));
    QVERIFY(back->isVisible());
    QTRY_COMPARE_WITH_TIMEOUT(s->inputDevice(), FocusSession::ControllerInput, 3000);
    QVERIFY2(note->text().startsWith("Controller back"), qPrintable(note->text()));
    QVERIFY(!back->isVisible());
    s->discardAll();
}

void FocusMode_Test::aChosenKeyboardIsKeptAndSaysWhatToPress()
{
    // The keyboard chosen: a pad that connects is not forced on anyone.
    FocusModePanel::rememberInput(FocusSession::KeyboardInput);
    ProgrammerController *pc = m_doc->programmer();
    FocusSession *s = pc->focusSession();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    QSignalSpy said(pc, &ProgrammerController::operatorAnnounce);
    plugInPad();
    QCOMPARE(s->inputDevice(), FocusSession::KeyboardInput);
    QLabel *note = panel->findChild<QLabel *>("focusInputNote");
    QPushButton *back = panel->findChild<QPushButton *>("focusControllerBack");
    QVERIFY(note->isVisible());
    QVERIFY2(note->text().contains("click Use the Controller"), qPrintable(note->text()));
    QVERIFY(back->isVisible());
    QStringList lines;
    for (const QList<QVariant> &l : said)
        lines << l.at(0).toString();
    QVERIFY2(lines.contains("Keyboard in use. Click Use the Controller to switch."),
             qPrintable(lines.join(" | ")));
    back->click();
    QCOMPARE(s->inputDevice(), FocusSession::ControllerInput);
}

void FocusMode_Test::theSetupWithNoPadIsNotAChoice()
{
    /* With no controller the setup offers only the keyboard: that is not
       remembered (it was: a pad asleep once made every later session start
       on the keyboard, the pad ignored), and says the pad takes over. */
    {
        FocusModeSetupDialog setup(m_doc, Function::invalidId(), m_heads);
        QCOMPARE(setup.inputDevice(), FocusSession::KeyboardInput);
        QVERIFY(!setup.inputChosen());
        QComboBox *use = setup.findChild<QComboBox *>("focusInput");
        QVERIFY2(use->currentText().contains("takes over when it connects"),
                 qPrintable(use->currentText()));
    }
    plugInPad();
    {
        FocusModeSetupDialog setup(m_doc, Function::invalidId(), m_heads);
        QVERIFY(setup.inputChosen());
    }
    // An old setting from before is not read: the controller, when there.
    QSettings().setValue("focusmode/input", "keyboard");
    QCOMPARE(FocusModePanel::defaultInput(m_doc), FocusSession::ControllerInput);
}

namespace
{
/** The keep-alive's platform side, inert: no real activity in a test. */
class QuietBackend final : public ControllerKeepAlive::Backend
{
public:
    void beginActivity(const QString &) override {}
    void endActivity() override {}
    ControllerKeepAlive::Permission inputMonitoring() const override
    { return ControllerKeepAlive::PermissionGranted; }
};
}

void FocusMode_Test::aPausedControllerSaysWhy()
{
    ControllerKeepAlive *keep = m_doc->programmer()->controllerKeepAlive();
    keep->setBackend(new QuietBackend);
    plugInPad();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::ControllerInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->show();
    // A tool window that a Mac would otherwise hide whenever the app is not in front.
    QVERIFY(panel->testAttribute(Qt::WA_MacAlwaysShowToolWindow));
    QVERIFY(keep->isHeld());

    QLabel *paused = panel->findChild<QLabel *>("focusPausedNote");
    QVERIFY(paused != nullptr);
    QVERIFY(!paused->isVisible());

    // The plugin knows the controller cannot be read: said, with its reason.
    m_stub->m_inputProblems = { { 0, "macOS is not letting qlcconsole read the controller." } };
    emit m_doc->programmer()->focusControllerChanged();
    QVERIFY(paused->isVisible());
    QCOMPARE(paused->text(), QString("Controller paused: macOS is not letting qlcconsole read "
                                     "the controller."));
    m_stub->m_inputProblems.clear();
    emit m_doc->programmer()->focusControllerChanged();
    QVERIFY(!paused->isVisible());

    // Asleep, then found again by a press.
    keep->setSystemState(ControllerKeepAlive::Asleep);
    QVERIFY(paused->isVisible());
    QVERIFY2(paused->text().contains("asleep"), qPrintable(paused->text()));
    keep->setSystemState(ControllerKeepAlive::Waking);
    QVERIFY2(paused->text().contains("after the Mac slept"), qPrintable(paused->text()));
    emit m_doc->inputOutputMap()->inputValueChanged(0, BtnLB, 0, QString());
    QVERIFY(!paused->isVisible());

    // On the keyboard the controller is not in use: nothing to say.
    keep->setSystemState(ControllerKeepAlive::Asleep);
    panel->setInputDevice(FocusSession::KeyboardInput, false);
    QVERIFY(!paused->isVisible());
    keep->setSystemState(ControllerKeepAlive::Awake);

    m_doc->programmer()->focusSession()->discardAll();
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());
    QVERIFY(!keep->isHeld());
}

void FocusMode_Test::theControllerTestListsEachInput()
{
    plugInPad();
    m_stub->m_connectionInfo = { { 0, "Bluetooth LE \302\267 Xbox Series X|S Controller (045E:0B13)" } };
    const int before = m_stub->m_diagnostics;
    FocusModeSetupDialog setup(m_doc, 0, m_heads);
    QPushButton *test = setup.findChild<QPushButton *>("focusControllerTest");
    QVERIFY(test != nullptr);
    test->click();
    // It opens Control ▸ Control Surfaces… on the controller, its test started.
    QPointer<ControllerTestPanel> dlg = ControllerTestPanel::instance();
    QVERIFY(dlg != nullptr);
    QVERIFY(qobject_cast<ControlSurfacesWindow *>(dlg->window()) != nullptr);
    QVERIFY(dlg->isVisible());
    QCOMPARE(m_stub->m_diagnostics, before + 1);
    QVERIFY(dlg->pluginCount() >= 1);
    QLabel *devices = dlg->findChild<QLabel *>("controllerTestDevices");
    QVERIFY(devices != nullptr);
    QVERIFY2(devices->text().contains("045E:0B13"), qPrintable(devices->text()));

    const QString dev = "Xbox Wireless Controller";
    const QString conn = "Bluetooth LE";
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 1, BtnA, 255);
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 0, BtnA, 0);
    m_stub->emitDiagnostic(0, dev, conn, "X", 65535, LX, 255);
    m_stub->emitDiagnostic(0, dev, conn, "Consumer 0xb2 (Record)", 1, -1, -1);
    QCOMPARE(dlg->rowCount(), 3);   // one row per element, however often

    QTreeWidget *tree = dlg->findChild<QTreeWidget *>("controllerTestInputs");
    QVERIFY(tree != nullptr);
    const QTreeWidgetItem *a = tree->topLevelItem(0);
    QCOMPARE(a->text(2), QString("Button 1"));
    QCOMPARE(a->text(8), QString("2"));           // seen twice
    QCOMPARE(a->text(4), QString("0 \342\200\246 1"));     // the raw values seen
    QVERIFY2(a->text(7).contains("role a"), qPrintable(a->text(7)));
    QVERIFY2(a->text(7).contains("Focus: Save"), qPrintable(a->text(7)));
    QVERIFY2(tree->topLevelItem(1)->text(7).contains("Focus: Nudge"),
             qPrintable(tree->topLevelItem(1)->text(7)));
    QVERIFY2(tree->topLevelItem(2)->text(7).startsWith("nothing"),
             qPrintable(tree->topLevelItem(2)->text(7)));
    // Q170: a PlayStation pad's element also by its own name.
    m_stub->m_deviceKind = QStringLiteral("dualshock4");
    m_stub->emitDiagnostic(0, "DUALSHOCK 4 Wireless Controller", "Bluetooth", "buttonA", 1, BtnA, 255);
    m_stub->emitDiagnostic(0, "DUALSHOCK 4 Wireless Controller", "Bluetooth", "buttonOptions", 1, BtnView, 255);
    QCOMPARE(tree->topLevelItem(3)->text(2), QString("buttonA \u00B7 Cross"));
    QCOMPARE(tree->topLevelItem(4)->text(2), QString("buttonOptions \u00B7 Share"));
    m_stub->m_deviceKind.clear();
    QCOMPARE(dlg->rowCount(), 5);
    // The pad's Run role on (0.4): a new row also says what it does there.
    m_doc->programmer()->padRun()->setEnabled(true, false);
    m_stub->emitDiagnostic(0, dev, conn, "Button 2", 1, BtnB, 255);
    QVERIFY2(tree->topLevelItem(5)->text(7).contains("Run: Back (armed, LT held)"),
             qPrintable(tree->topLevelItem(5)->text(7)));
    m_doc->programmer()->padRun()->setEnabled(false, false);
    QCOMPARE(dlg->rowCount(), 6);

    // The log: the devices, a row per element, every event in order.
    const QString log = dlg->logText();
    QVERIFY(log.contains("045E:0B13"));
    QVERIFY(log.contains("Button 1\t"));
    QVERIFY(log.contains("Consumer 0xb2 (Record)"));
    QCOMPARE(log.count("Xbox Wireless Controller  Button 1 = "), 2);
    QVERIFY(log.contains("buttonA \u00B7 Cross"));
    QPushButton *copy = dlg->findChild<QPushButton *>("controllerTestCopy");
    QVERIFY(copy != nullptr);
    copy->click();
    QCOMPARE(QGuiApplication::clipboard()->text(), log);

    // Closed: the plugins stop reporting.
    dlg->window()->close();
    QTRY_VERIFY(dlg.isNull());
    QCOMPARE(m_stub->m_diagnostics, before);
    m_stub->m_connectionInfo.clear();
}

void FocusMode_Test::checkMappingWalksTheControllerAndLogsIt()
{
    plugInPad();
    m_stub->m_connectionInfo = { { 0, "Bluetooth LE \302\267 Xbox Series X|S Controller (045E:0B13)" } };
    ControllerTestPanel *dlg = ControlSurfacesWindow::openController(m_doc, nullptr)->controllerTest();
    QVERIFY(dlg != nullptr);
    QPushButton *check = dlg->findChild<QPushButton *>("controllerTestCheck");
    QVERIFY(check != nullptr && check->isEnabled());
    QWidget *panel = dlg->findChild<QWidget *>("controllerCheckPanel");
    QVERIFY(panel != nullptr && !panel->isVisibleTo(dlg));
    QLabel *prompt = dlg->findChild<QLabel *>("controllerCheckPrompt");
    QListWidget *list = dlg->findChild<QListWidget *>("controllerCheckList");
    QLabel *summary = dlg->findChild<QLabel *>("controllerCheckSummary");
    QVERIFY(prompt != nullptr && list != nullptr && summary != nullptr);

    // With QLC_SHOT_DIR: the window at 1280x800, before / mid-walk / done.
    const QByteArray shotDir = qgetenv("QLC_SHOT_DIR");
    auto shot = [&](const char *name) {
        if (shotDir.isEmpty())
            return;
        dlg->window()->resize(1280, 800);
        QTest::qWait(50);
        dlg->window()->grab().save(QDir(QString::fromLocal8Bit(shotDir)).filePath(QString::fromLatin1(name)));
    };
    shot("controllertest-idle.png");

    check->click();
    QVERIFY(panel->isVisibleTo(dlg));
    QVERIFY(dlg->mappingCheck() != nullptr);
    QVERIFY2(prompt->text().contains("Press A"), qPrintable(prompt->text()));
    QCOMPARE(list->count(), 20);

    const QString dev = "Xbox Wireless Controller";
    const QString conn = "Bluetooth LE";
    // Another controller's input is not the one asked about.
    m_stub->emitDiagnostic(1, dev, conn, "Button 1", 1, BtnA, 255);
    QCOMPARE(dlg->mappingCheck()->current(), 0);
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 1, BtnA, 255);   // A: matches
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 0, BtnA, 0);
    QCOMPARE(dlg->mappingCheck()->current(), 1);
    QVERIFY(list->item(0)->text().startsWith(QString::fromUtf8("\342\234\223")));
    m_stub->emitDiagnostic(0, dev, conn, "Button 3", 1, BtnX, 255);   // B asked, X read
    m_stub->emitDiagnostic(0, dev, conn, "Button 3", 0, BtnX, 0);
    QVERIFY2(prompt->text().startsWith("Expected B, read X"), qPrintable(prompt->text()));
    QVERIFY(list->item(1)->text().contains(QString::fromUtf8("\342\234\227")));
    QPushButton *retry = dlg->findChild<QPushButton *>("controllerCheckRetry");
    QPushButton *skip = dlg->findChild<QPushButton *>("controllerCheckSkip");
    QPushButton *stop = dlg->findChild<QPushButton *>("controllerCheckStop");
    QVERIFY(retry->isEnabled());
    shot("controllertest-checking.png");
    skip->click();                                  // leave B wrong, ask for X
    QVERIFY2(prompt->text().contains("Press X"), qPrintable(prompt->text()));
    QVERIFY(!retry->isEnabled());
    stop->click();                                  // the rest is skipped
    QVERIFY2(prompt->text().startsWith("Done: 1 of 2 match; 1 wrong: B read as X"),
             qPrintable(prompt->text()));
    shot("controllertest-done.png");

    const QString log = dlg->logText();
    QVERIFY(log.contains("Mapping check:"));
    QVERIFY(log.contains("045E:0B13"));
    QVERIFY(log.contains("Layout: xbox"));
    QVERIFY(log.contains("Expected B, read X"));
    QVERIFY(log.contains("1 of 2 match; 1 wrong: B read as X"));

    // A PlayStation pad is asked in its own words.
    m_stub->m_deviceKind = QStringLiteral("dualsense");
    check->click();
    QVERIFY2(prompt->text().contains("Cross"), qPrintable(prompt->text()));
    QCOMPARE(list->count(), 21);
    m_stub->m_deviceKind.clear();

    dlg->window()->close();
    m_stub->m_connectionInfo.clear();
}

void FocusMode_Test::controllerTestPictureShowsWhatIsPressed()
{
    plugInPad();
    m_stub->m_channelRoles.insert(LT, "lt");
    m_stub->m_channelRoles.insert(RT, "rt");
    m_stub->m_channelRoles.insert(BtnLS, "ls");
    m_stub->m_channelRoles.insert(BtnRS, "rs");
    m_stub->m_connectionInfo = { { 0, "USB \302\267 Xbox Series X|S Controller (045E:0B12)" } };
    auto restore = qScopeGuard([this]() { m_stub->m_connectionInfo.clear(); unplugPad(); });
    if (QPointer<ControllerTestPanel> before = ControllerTestPanel::instance())
    {
        before->window()->close();
        QTRY_VERIFY(before.isNull());
    }
    ControllerTestPanel *dlg = ControlSurfacesWindow::openController(m_doc, nullptr)->controllerTest();
    QVERIFY(dlg != nullptr);
    FocusControlMap *pic = dlg->findChild<FocusControlMap *>("controllerTestPicture");
    QLabel *last = dlg->findChild<QLabel *>("controllerTestLastRead");
    QPushButton *reset = dlg->findChild<QPushButton *>("controllerTestReset");
    QWidget *picker = dlg->findChild<QComboBox *>("controllerTestDevice");
    QVERIFY(pic != nullptr && last != nullptr && reset != nullptr && picker != nullptr);
    QVERIFY(pic->isVisibleTo(dlg));
    QCOMPARE(pic->labels(), FocusControlMap::NameLabels);
    QCOMPARE(dlg->shownController(), QString("1: Stub 1"));
    QVERIFY(!picker->isVisibleTo(dlg));            // the Boards tab's row picks it
    QVERIFY2(last->text().startsWith("Press any control"), qPrintable(last->text()));
    QVERIFY(pic->isMapped(R::A) && pic->isMapped(R::LeftTrigger) && pic->isMapped(R::DpadLeft));
    QVERIFY(!pic->isMapped(R::Guide));
    QCOMPARE(pic->stateText(R::Guide), QString("not on this controller"));
    QCOMPARE(pic->stateText(R::A), QString("not pressed yet"));
    const QString tick = QString::fromUtf8("\342\234\223 ");
    const QString arrow = QString::fromUtf8(" \342\206\222 ");

    const QString dev = "Xbox Wireless Controller";
    const QString conn = "USB";
    // A button lights while held, and is ticked once let go.
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 1, BtnA, 255);
    QVERIFY(pic->isLit(R::A));
    QCOMPARE(pic->stateText(R::A), QString("pressed"));
    QCOMPARE(last->text(), "Last read: Button 1" + arrow + "A");
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 0, BtnA, 0);
    QVERIFY(!pic->isLit(R::A));
    QVERIFY(pic->wasSeen(R::A));
    QCOMPARE(pic->stateText(R::A), tick + "seen");
    QCOMPARE(last->text(), "Last read: Button 1" + arrow + "A");    // a release names nothing
    // The raw element and the role it is read as: a wrong mapping shows.
    m_stub->emitDiagnostic(0, dev, conn, "Button 3", 1, BtnX, 255);
    QCOMPARE(last->text(), "Last read: Button 3" + arrow + "X");
    m_stub->emitDiagnostic(0, dev, conn, "Button 3", 0, BtnX, 0);

    // A trigger: its pull as a level, seen from half way.
    m_stub->emitDiagnostic(0, dev, conn, "Z", 153, LT, 153);
    QVERIFY(qAbs(pic->triggerLevel(false) - 0.6f) < 0.01f);
    QVERIFY(pic->wasSeen(R::LeftTrigger));
    QCOMPARE(pic->stateText(R::LeftTrigger), tick + "60 %");
    QCOMPARE(last->text(), "Last read: Z" + arrow + "LT (60 %)");
    m_stub->emitDiagnostic(0, dev, conn, "Rz", 40, RT, 40);
    QVERIFY(qAbs(pic->triggerLevel(true) - 40 / 255.0f) < 0.01f);
    QVERIFY(!pic->wasSeen(R::RightTrigger));       // barely touched
    QCOMPARE(pic->stateText(R::RightTrigger), QString("16 %"));
    m_stub->emitDiagnostic(0, dev, conn, "Rz", 0, RT, 0);
    QCOMPARE(pic->triggerLevel(true), 0.0f);

    // A stick: its deflection, as a dot; its click lights it.
    m_stub->emitDiagnostic(0, dev, conn, "X", 255, LX, 255);
    m_stub->emitDiagnostic(0, dev, conn, "Y", 0, LY, 0);
    QVERIFY(qAbs(pic->stickDeflection(false).x() - 1.0) < 0.01);
    QVERIFY(qAbs(pic->stickDeflection(false).y() + 1.0) < 0.01);
    QVERIFY(pic->wasSeen(R::LeftX));
    QCOMPARE(pic->stateText(R::LeftX), tick + "x +1.00  y +1.00");
    QCOMPARE(last->text(), "Last read: Y" + arrow + "Left stick up");
    m_stub->emitDiagnostic(0, dev, conn, "Ry", 140, RY, 140);       // jitter: not named
    QCOMPARE(last->text(), "Last read: Y" + arrow + "Left stick up");
    QVERIFY(!pic->wasSeen(R::RightX));
    m_stub->emitDiagnostic(0, dev, conn, "Button 9", 1, BtnLS, 255);
    QVERIFY(pic->isLit(R::LS));
    QCOMPARE(last->text(), "Last read: Button 9" + arrow + "LS");
    m_stub->emitDiagnostic(0, dev, conn, "Button 9", 0, BtnLS, 0);
    m_stub->emitDiagnostic(0, dev, conn, "X", 128, LX, 128);
    m_stub->emitDiagnostic(0, dev, conn, "Y", 128, LY, 128);
    QVERIFY(qAbs(pic->stickDeflection(false).x()) < 0.01);

    // The D-pad's directions, each on its own.
    m_stub->emitDiagnostic(0, dev, conn, "Hat switch", 1, Left, 255);
    QVERIFY(pic->isLit(R::DpadLeft) && !pic->isLit(R::DpadUp));
    QCOMPARE(pic->stateText(R::DpadUp), QString::fromUtf8("pressed \342\227\200"));
    QCOMPARE(last->text(), "Last read: Hat switch" + arrow + "D-pad left");
    m_stub->emitDiagnostic(0, dev, conn, "Hat switch", 0, Left, 0);
    QCOMPARE(pic->stateText(R::DpadUp), tick + "1 of 4 seen");

    // Another controller's input is not this picture's.
    m_stub->emitDiagnostic(1, dev, conn, "Button 2", 1, BtnB, 255);
    QVERIFY(!pic->isLit(R::B) && !pic->wasSeen(R::B));
    m_stub->emitDiagnostic(1, dev, conn, "Button 2", 0, BtnB, 0);

    // It only shows: nothing on it can be clicked into the show.
    QVERIFY(pic->clickable().isEmpty());

    // Reset Marks: nothing has answered.
    QVERIFY(pic->seenControls().size() >= 5);
    reset->click();
    QVERIFY(pic->seenControls().isEmpty());
    QCOMPARE(pic->stateText(R::A), QString("not pressed yet"));
    QVERIFY2(last->text().startsWith("Press any control"), qPrintable(last->text()));

    // Check Mapping: the control asked for is ringed on the picture.
    QPushButton *check = dlg->findChild<QPushButton *>("controllerTestCheck");
    check->click();
    QCOMPARE(pic->prompted(), int(R::A));
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 1, BtnA, 255);
    m_stub->emitDiagnostic(0, dev, conn, "Button 1", 0, BtnA, 0);
    QCOMPARE(pic->prompted(), int(R::B));
    QVERIFY(pic->wasSeen(R::A));                   // the walk's presses count too
    dlg->findChild<QPushButton *>("controllerCheckStop")->click();
    QCOMPARE(pic->prompted(), int(R::None));

    // Two controllers: one shown, for the picture and the walk (the Boards tab lists both).
    m_stub->m_connectionInfo.insert(1, "Bluetooth \302\267 DualSense Wireless Controller (054C:0CE6)");
    m_stub->m_lineDeviceKind.insert(1, "dualsense");
    auto noKind = qScopeGuard([this]() { m_stub->m_lineDeviceKind.clear(); });
    m_stub->configure();
    QVERIFY(!picker->isVisibleTo(dlg));
    QCOMPARE(dlg->shownController(), QString("1: Stub 1"));    // the one shown stays
    QVERIFY(dlg->showController(m_stub->name(), "2: Stub 2"));
    QCOMPARE(dlg->shownController(), QString("2: Stub 2"));
    QCOMPARE(pic->family(), PadNames::DualSense);
    m_stub->emitDiagnostic(1, dev, conn, "Button 2", 1, BtnA, 255);
    QVERIFY(pic->isLit(R::A));
    QCOMPARE(last->text(), QString::fromUtf8("Last read: Button 2 \342\206\222 Cross \342\234\225"));
    m_stub->emitDiagnostic(1, dev, conn, "Button 2", 0, BtnA, 0);
    check->click();                                // walks the one shown
    QVERIFY2(dlg->findChild<QLabel *>("controllerCheckPrompt")->text().contains("Cross"),
             qPrintable(dlg->findChild<QLabel *>("controllerCheckPrompt")->text()));
    QVERIFY(!dlg->showController(m_stub->name(), "9: Not Here"));
    QCOMPARE(dlg->shownController(), QString("2: Stub 2"));

    // While the test is open the pad runs nothing; closed, it is the pad's again.
    QVERIFY(m_doc->programmer()->padRun()->isTesting());
    QPointer<ControllerTestPanel> gone(dlg);
    dlg->window()->close();
    QTRY_VERIFY(gone.isNull());
    QVERIFY(!m_doc->programmer()->padRun()->isTesting());
}

/* @p shape, @p by larger all round (smaller when negative): room to spare. */
static QPainterPath grown(const QPainterPath &shape, qreal by)
{
    const QRectF b = shape.boundingRect();
    QTransform t;
    t.translate(b.center().x(), b.center().y());
    t.scale((b.width() + 2 * by) / b.width(), (b.height() + 2 * by) / b.height());
    t.translate(-b.center().x(), -b.center().y());
    return t.map(shape);
}

/* Every part of the pad picture sits inside its outline, with room to spare
   (a D-pad arm and the stick wells crossed it, 0.5.3 bench); the triggers
   and bumpers sit above it, clear of it; no two parts overlap. For each
   layout, with and without the back paddles, at sizes from the smallest
   the Controller Test allows to a large window, in every label style. */
void FocusMode_Test::controllerPictureKeepsEveryPartInsideTheBody()
{
    using F = FocusControlMap;
    QMap<int, QString> controls;
    for (int r = R::A; r <= R::TouchClick; ++r)
        controls.insert(r, QString());
    for (PadNames::Family family : { PadNames::Xbox, PadNames::DualShock4, PadNames::DualSense })
    {
        for (bool paddles : { false, true })
        {
            for (F::Labels labels : { F::NameLabels, F::ActionLabels, F::JobLabels })
            {
                F sizer;
                sizer.setLabels(labels);
                for (const QSize &size : { sizer.minimumSizeHint(), QSize(640, 340), QSize(900, 480),
                                           QSize(1400, 800) })
                {
                    F map;
                    map.setLabels(labels);
                    map.setControls(controls);
                    map.setFamily(family);
                    map.setPaddles(paddles);
                    map.resize(size);
                    map.grab();                       // paints: the parts as drawn
                    const QString where = QStringLiteral("%1 paddles=%2 labels=%3 %4x%5")
                        .arg(PadNames::kindKey(family)).arg(paddles).arg(int(labels))
                        .arg(size.width()).arg(size.height());
                    const QPainterPath body = map.bodyOutline();
                    const QMap<int, QPainterPath> parts = map.partShapes();
                    QVERIFY2(!body.isEmpty() && !parts.isEmpty(), qPrintable(where));
                    // The drawing's scale, from a stick's well (56 pad units across).
                    const qreal s = parts.value(R::LeftX).boundingRect().width() / 56.0;
                    const qreal margin = 4.0 * s;
                    QCOMPARE(parts.contains(R::TouchClick), PadNames::isPlayStation(family));
                    QCOMPARE(parts.contains(F::LeftPaddle) && parts.contains(F::RightPaddle), paddles);
                    for (auto it = parts.constBegin(); it != parts.constEnd(); ++it)
                    {
                        const int id = it.key();
                        const QRectF r = it.value().boundingRect();
                        const QString part = QStringLiteral("%1: part %2 at %3,%4 %5x%6").arg(where).arg(id)
                            .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
                        // The Controller Test's short labels leave the pad its room.
                        if (labels == F::NameLabels)
                            QVERIFY2(QRectF(map.rect()).contains(r), qPrintable(part + " is off the widget"));
                        const bool shoulder = id == R::LeftTrigger || id == R::RightTrigger
                                              || id == R::LB || id == R::RB;
                        if (shoulder)
                            QVERIFY2(!body.intersects(r.adjusted(-1, -1, 1, 1)),
                                     qPrintable(part + " touches the outline"));
                        else
                            QVERIFY2(body.contains(grown(it.value(), margin)),
                                     qPrintable(part + " crosses the outline"));
                        for (auto other = std::next(it); other != parts.constEnd(); ++other)
                            // Sharing an edge (the D-pad's arms and hub) is not an overlap.
                            QVERIFY2(!grown(it.value(), -0.01).intersects(other.value()),
                                     qPrintable(part + QStringLiteral(" overlaps part %1").arg(other.key())));
                    }
                }
            }
        }
    }
}

/* A PlayStation pad is drawn as one: the D-pad high on the left, both
   sticks low and level either side of the middle, the face buttons high
   on the right, the touchpad at the top with Create left and Options
   right of it, the PS button below it. An Xbox pad keeps its own: the
   left stick high, the D-pad and right stick low. */
void FocusMode_Test::controllerPictureHasAPlayStationLayout()
{
    using F = FocusControlMap;
    auto centre = [](const QMap<int, QRectF> &p, int id) { return p.value(id).center(); };
    for (PadNames::Family family : { PadNames::DualShock4, PadNames::DualSense })
    {
        F map;
        map.setLabels(F::NameLabels);
        map.setFamily(family);
        map.resize(900, 480);
        map.grab();
        const QMap<int, QRectF> p = map.partRects();
        const QPointF ls = centre(p, R::LeftX), rs = centre(p, R::RightX), dpad = centre(p, F::DpadHub);
        const qreal mid = map.bodyOutline().boundingRect().center().x();
        QVERIFY(dpad.y() < ls.y() - p.value(R::LeftX).height() / 2);     // above both sticks
        QVERIFY(dpad.x() < ls.x());
        QVERIFY(qAbs(ls.y() - rs.y()) < 0.5);                           // level
        QVERIFY(qAbs((mid - ls.x()) - (rs.x() - mid)) < 1.0);           // either side of the middle
        QVERIFY(ls.x() < mid && rs.x() > mid);
        QVERIFY(centre(p, R::Y).y() < rs.y() && centre(p, R::B).x() > rs.x());
        const QRectF touch = p.value(R::TouchClick);
        QVERIFY(qAbs(touch.center().x() - mid) < 1.0);
        QVERIFY(touch.bottom() < ls.y());
        QVERIFY(p.value(R::Back).right() < touch.left() && p.value(R::Start).left() > touch.right());
        QVERIFY(centre(p, R::Guide).y() > touch.bottom());
        QVERIFY(qAbs(centre(p, R::Guide).x() - mid) < 1.0);
    }
    F xbox;
    xbox.setLabels(F::NameLabels);
    xbox.resize(900, 480);
    xbox.grab();
    const QMap<int, QRectF> p = xbox.partRects();
    QVERIFY(centre(p, R::LeftX).y() < centre(p, F::DpadHub).y());
    QVERIFY(qAbs(centre(p, F::DpadHub).y() - centre(p, R::RightX).y())
            < p.value(R::RightX).height() / 8);
    QVERIFY(!p.contains(R::TouchClick));
}

/* An Xbox pad, a DualShock 4 and a DualSense are three different pads, and
   each is drawn in its own shape (owner, 2026-12-25: "the xbox and ps4
   controllers have different layouts"): the width against the height, and
   the places that tell them apart, measured on photographs of the real
   ones (as parts of the pad's width, from its middle and its top). */
void FocusMode_Test::controllerPictureIsTheShapeOfTheRealPad()
{
    using F = FocusControlMap;
    struct Real
    {
        PadNames::Family family;
        qreal aspect;               // width / height, without the shoulder buttons
        QPointF ls, rs, dpad, face, menu;
        qreal between;              // the bottom edge between the grips
    };
    const QList<Real> real = {
        { PadNames::Xbox, 1.56, { -0.258, 0.171 }, { 0.129, 0.327 }, { -0.128, 0.336 },
          { 0.256, 0.174 }, { 0.076, 0.174 }, 0.467 },
        { PadNames::DualShock4, 1.63, { -0.160, 0.301 }, { 0.164, 0.301 }, { -0.312, 0.153 },
          { 0.312, 0.153 }, { 0.205, 0.060 }, 0.376 },
        { PadNames::DualSense, 1.43, { -0.160, 0.260 }, { 0.160, 0.260 }, { -0.308, 0.148 },
          { 0.308, 0.148 }, { 0.236, 0.050 }, 0.421 } };
    QList<QPainterPath> outlines;
    for (const Real &pad : real)
    {
        F map;
        map.setLabels(F::NameLabels);
        map.setFamily(pad.family);
        map.resize(900, 480);
        map.grab();
        const QString kind = PadNames::kindKey(pad.family);
        const QPainterPath body = map.bodyOutline();
        const QRectF b = body.boundingRect();
        const QMap<int, QRectF> p = map.partRects();
        const qreal w = b.width();
        QVERIFY2(qAbs(w / b.height() - pad.aspect) < 0.04,
                 qPrintable(QStringLiteral("%1 is %2 wide for its height").arg(kind).arg(w / b.height())));
        auto placed = [&](int part, const QPointF &want) {
            const QPointF at((p.value(part).center().x() - b.center().x()) / w,
                             (p.value(part).center().y() - b.top()) / w);
            const QPointF d = at - want;
            if (qSqrt(d.x() * d.x() + d.y() * d.y()) < 0.03)
                return true;
            qWarning() << kind << "part" << part << "at" << at << "on the real one" << want;
            return false;
        };
        QVERIFY(placed(R::LeftX, pad.ls));
        QVERIFY(placed(R::RightX, pad.rs));
        QVERIFY(placed(F::DpadHub, pad.dpad));
        QVERIFY(placed(R::Start, pad.menu));
        const QPointF face = (p.value(R::A).center() + p.value(R::Y).center()) / 2;
        QVERIFY(qAbs((face.x() - b.center().x()) / w - pad.face.x()) < 0.03);
        QVERIFY(qAbs((face.y() - b.top()) / w - pad.face.y()) < 0.03);
        // Down the middle to the body's lower edge, between the grips.
        qreal y = b.top() + 0.1 * w;
        while (y < b.bottom() && body.contains(QPointF(b.center().x(), y)))
            y += 0.5;
        QVERIFY2(qAbs((y - b.top()) / w - pad.between) < 0.03,
                 qPrintable(QStringLiteral("%1 between the grips: %2").arg(kind).arg((y - b.top()) / w)));
        // Both halves alike.
        QTransform flip;
        flip.translate(2 * b.center().x(), 0);
        flip.scale(-1, 1);
        QVERIFY((body.subtracted(flip.map(body))).boundingRect().width() < 1.5);
        for (const QPainterPath &other : outlines)
        {
            const QRectF o = other.boundingRect();
            QTransform onto;
            onto.translate(b.left(), b.top());
            onto.scale(b.width() / o.width(), b.height() / o.height());
            onto.translate(-o.left(), -o.top());
            const QRectF rest = body.subtracted(onto.map(other)).boundingRect();
            QVERIFY2(rest.width() > 0.05 * w, qPrintable(kind + " is drawn in another pad's shape"));
        }
        outlines << body;
        // The light: over a DualShock 4's touchpad, down a DualSense's sides.
        if (pad.family == PadNames::DualShock4)
            QVERIFY(p.value(F::LightBar).bottom() < p.value(R::TouchClick).top());
        if (pad.family == PadNames::DualSense)
        {
            QVERIFY(p.value(F::LightBar).left() < p.value(R::TouchClick).left());
            QVERIFY(p.value(F::LightBar).right() > p.value(R::TouchClick).right());
        }
    }
}

/* Every label's line starts on the control it names and crosses no other
   control, and no other line, on its way out: with the pads in different
   layouts, a line laid out for one must not run over (or end on) something
   else on another. In a narrow panel too (Quick focus's, whose long labels
   leave the pad small), where labels move apart to stay readable. */
void FocusMode_Test::controllerPictureLinesReachTheirOwnControl()
{
    using F = FocusControlMap;
    QMap<int, QString> controls;
    for (int r = R::A; r <= R::TouchClick; ++r)
        controls.insert(r, QString());
    for (PadNames::Family family : { PadNames::Xbox, PadNames::DualShock4, PadNames::DualSense })
    {
        for (bool paddles : { false, true })
        {
            for (int at = 0; at < 10; ++at)
            {
                const F::Labels labels = at < 5 ? F::NameLabels : F::ActionLabels;
                F map;
                map.setLabels(labels);
                const QSize size = QList<QSize>{ map.minimumSizeHint(), QSize(640, 340), QSize(684, 280),
                                                 QSize(900, 480), QSize(1400, 800) }.at(at % 5);
                map.setControls(controls);
                map.setFamily(family);
                map.setPaddles(paddles);
                map.resize(size);
                map.grab();
                const QMap<int, QPainterPath> parts = map.partShapes();
                const QMap<int, QPolygonF> lines = map.calloutLines();
                const QString where = QStringLiteral("%1 paddles=%2 labels=%3 %4x%5")
                    .arg(PadNames::kindKey(family)).arg(paddles).arg(int(labels))
                    .arg(size.width()).arg(size.height());
                if (labels == F::NameLabels)         // every control labelled
                    QCOMPARE(lines.size(), 15 + (PadNames::isPlayStation(family) ? 1 : 0) + (paddles ? 2 : 0));
                else
                    QVERIFY2(lines.size() >= 10, qPrintable(where));
                const qreal s = parts.value(R::LeftX).boundingRect().width() / 56.0;
                for (auto line = lines.constBegin(); line != lines.constEnd(); ++line)
                {
                    // What it names: a click is on its stick, the D-pad any arm.
                    int own = line.key();
                    if (own == R::LS || own == R::RS)
                        own = own == R::LS ? int(R::LeftX) : int(R::RightX);
                    const QPainterPath mine = own == R::DpadUp ? parts.value(R::DpadLeft) : parts.value(own);
                    QVERIFY2(grown(mine, 1.5 * s).contains(line.value().first()),
                             qPrintable(QStringLiteral("%1: the line for %2 starts off it").arg(where).arg(own)));
                    QPainterPath route(line.value().first());
                    for (int i = 1; i < line.value().size(); ++i)
                        route.lineTo(line.value().at(i));
                    QPainterPathStroker pen;
                    pen.setWidth(1.5 * s);
                    const QPainterPath drawn = pen.createStroke(route);
                    for (auto part = parts.constBegin(); part != parts.constEnd(); ++part)
                    {
                        if (part.key() == own || (own == R::DpadUp && part.key() == R::DpadLeft))
                            continue;
                        QVERIFY2(!drawn.intersects(part.value()),
                                 qPrintable(QStringLiteral("%1: the line for %2 crosses part %3")
                                                .arg(where).arg(line.key()).arg(part.key())));
                    }
                    for (auto other = std::next(line); other != lines.constEnd(); ++other)
                        for (int i = 1; i < line.value().size(); ++i)
                            for (int k = 1; k < other.value().size(); ++k)
                                QVERIFY2(QLineF(line.value().at(i - 1), line.value().at(i))
                                             .intersects(QLineF(other.value().at(k - 1), other.value().at(k)))
                                             != QLineF::BoundedIntersection,
                                         qPrintable(QStringLiteral("%1: the lines for %2 and %3 cross")
                                                        .arg(where).arg(line.key()).arg(other.key())));
                }
            }
        }
    }
}

/* The panel picks the layout by what the pad is: Sony's IDs (the plugin's
   kind), else the name or the GameController framework's product category
   in how it is read; any other pad is drawn as an Xbox pad. Every button
   the pad sends is listed, one with no place in the layout too ("Button
   17"); the back paddles are named M1 and M2 and drawn only once the pad
   sends one -- a pad that never does never shows them. */
void FocusMode_Test::controllerTestPicksTheLayoutAndListsExtraButtons()
{
    plugInPad();
    auto restore = qScopeGuard([this]() {
        m_stub->m_connectionInfo.clear();
        m_stub->m_lineDeviceKind.clear();
        unplugPad();
    });
    if (QPointer<ControllerTestPanel> before = ControllerTestPanel::instance())
    {
        before->window()->close();
        QTRY_VERIFY(before.isNull());
    }
    m_stub->m_connectionInfo = { { 0, "USB \302\267 Xbox Series X|S Controller (045E:0B12)" } };
    ControllerTestPanel *dlg = ControlSurfacesWindow::openController(m_doc, nullptr)->controllerTest();
    QVERIFY(dlg != nullptr);
    FocusControlMap *pic = dlg->findChild<FocusControlMap *>("controllerTestPicture");
    QVERIFY(pic != nullptr);
    QCOMPARE(pic->family(), PadNames::Xbox);
    // What a button does with the trigger held, by the pad's own name for it.
    QVERIFY2(pic->roleNote(R::A).startsWith("RT held: "), qPrintable(pic->roleNote(R::A)));

    // Read through the framework, a pad whose IDs say nothing: its category.
    m_stub->m_connectionInfo.insert(1, "Bluetooth \302\267 GameController framework "
                                       "(Wireless Controller (DualSense))");
    m_stub->configure();
    QVERIFY(dlg->showController(m_stub->name(), "2: Stub 2"));
    QCOMPARE(pic->family(), PadNames::DualSense);
    QVERIFY2(pic->roleNote(R::A).startsWith("R2 held: "), qPrintable(pic->roleNote(R::A)));
    // Sony's IDs.
    m_stub->m_lineDeviceKind.insert(1, "dualshock4");
    QVERIFY(dlg->showController(m_stub->name(), "1: Stub 1"));
    QVERIFY(dlg->showController(m_stub->name(), "2: Stub 2"));
    QCOMPARE(pic->family(), PadNames::DualShock4);

    // No paddles until the pad sends one.
    QVERIFY(!pic->paddles());
    QVERIFY(!pic->partRects().contains(FocusControlMap::LeftPaddle));
    const int rows = dlg->rowCount();
    const QString dev = "Wireless Controller", conn = "Bluetooth";
    // A button with no place in the layout: listed, not dropped.
    m_stub->emitDiagnostic(1, dev, conn, "GameController Button 17 (Fn Button)", 1000, -1, -1);
    m_stub->emitDiagnostic(1, dev, conn, "GameController Button 17 (Fn Button)", 0, -1, -1);
    QCOMPARE(dlg->rowCount(), rows + 1);
    QVERIFY(!pic->paddles());
    // A back paddle: listed, and the picture draws M1 and M2, M1 held.
    m_stub->emitDiagnostic(1, dev, conn, "GameController M1 (left paddle)", 1000, -1, -1);
    QCOMPARE(dlg->rowCount(), rows + 2);
    QVERIFY(dlg->logText().contains("M1 (left paddle)"));
    QVERIFY(pic->paddles());
    QVERIFY(pic->isLit(FocusControlMap::LeftPaddle) && !pic->isLit(FocusControlMap::RightPaddle));
    QCOMPARE(pic->stateText(FocusControlMap::LeftPaddle), QString("pressed"));
    QCOMPARE(pic->stateText(FocusControlMap::RightPaddle), QString("not pressed yet"));
    QVERIFY(dlg->findChild<QLabel *>("controllerTestLastRead")->text().contains("M1 (left paddle)"));
    pic->grab();
    QVERIFY(pic->partRects().contains(FocusControlMap::LeftPaddle));
    m_stub->emitDiagnostic(1, dev, conn, "GameController M1 (left paddle)", 0, -1, -1);
    QVERIFY(!pic->isLit(FocusControlMap::LeftPaddle));
    QVERIFY(pic->wasSeen(FocusControlMap::LeftPaddle));
    // Another pad shown: not its paddles.
    QVERIFY(dlg->showController(m_stub->name(), "1: Stub 1"));
    QVERIFY(!pic->paddles());

    QPointer<ControllerTestPanel> gone(dlg);
    dlg->window()->close();
    QTRY_VERIFY(gone.isNull());
}

void FocusMode_Test::controllerTestShots()
{
    /* With QLC_SHOT_DIR (the gate's --shots): the Controller Test at three
       sizes, light and dark, with an Xbox pad, a DualShock 4 and a
       DualSense, some controls held and some pressed before. QLC_SHOT_STATE names them
       ("after", or "before" on the base). */
    const QString out = qEnvironmentVariable("QLC_SHOT_DIR");
    if (out.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(out);
    const QString state = qEnvironmentVariable("QLC_SHOT_STATE", QStringLiteral("after"));
    const QPalette native = qApp->palette();
    const QString conn = QStringLiteral("USB");

    for (const char *pad : { "xbox", "dualshock4", "dualsense" })
    {
        const bool ps = QLatin1String(pad) != QLatin1String("xbox");
        const bool ds5 = QLatin1String(pad) == QLatin1String("dualsense");
        if (ps)
            plugInPlayStationPad(QLatin1String(pad));
        else
            plugInPad();
        m_stub->m_channelRoles.insert(LT, "lt");
        m_stub->m_channelRoles.insert(RT, "rt");
        m_stub->m_channelRoles.insert(BtnLS, "ls");
        m_stub->m_channelRoles.insert(BtnRS, "rs");
        m_stub->m_connectionInfo = { { 0, ds5 ? "USB \302\267 DualSense Wireless Controller (054C:0CE6)"
                                             : ps ? "USB \302\267 Wireless Controller (054C:09CC)"
                                             : "USB \302\267 Xbox Series X|S Controller (045E:0B12)" } };
        if (QPointer<ControllerTestPanel> before = ControllerTestPanel::instance())
        {
            before->window()->close();
            QTRY_VERIFY(before.isNull());
        }
        ControllerTestPanel *dlg = ControlSurfacesWindow::openController(m_doc, nullptr)->controllerTest();
        QWidget *win = dlg != nullptr ? dlg->window() : nullptr;
        QVERIFY(dlg != nullptr);
        const QString dev = ds5 ? QStringLiteral("DualSense Wireless Controller")
                               : ps ? QStringLiteral("Wireless Controller")
                               : QStringLiteral("Xbox Wireless Controller");
        auto send = [&](const char *element, quint32 ch, int value) {
            m_stub->emitDiagnostic(0, dev, conn, QString::fromLatin1(element), value, int(ch), value);
        };
        // Pressed before: B, X, Menu, D-pad up; held: A, LB, a trigger part
        // way, the left stick up and right; the right stick clicked (on the
        // PlayStation pad, the touchpad clicked too).
        for (quint32 ch : { BtnB, BtnX, BtnMenu, Up })
        {
            send("Button", ch, 255);
            send("Button", ch, 0);
        }
        send("Button 1", BtnA, 255);
        send("Button 5", BtnLB, 255);
        send("Z", RT, 166);
        send("X", LX, 220);
        send("Y", LY, 50);
        send("Button 10", BtnRS, 255);
        if (ps)
            send("Button 14", TouchClick, 255);
        if (ds5)
        {
            // A DualSense Edge's back paddle: M1 held, so both are drawn.
            m_stub->emitDiagnostic(0, dev, conn, QStringLiteral("GameController M1 (left paddle)"),
                                   1000, -1, -1);
        }
        QCoreApplication::processEvents();

        // The window it is a page of, at the gate's three sizes.
        const QSize small(1024, 640);
        for (const char *theme : { "light", "dark" })
        {
            qApp->setPalette(QLatin1String(theme) == QLatin1String("dark")
                             ? App::themePalette(App::ThemeVSCodeDark, native) : native);
            for (const QSize &size : { small, QSize(1440, 900), QSize(1920, 1080) })
            {
                win->resize(size);
                QTest::qWait(30);
                const QString file = QStringLiteral("%1/controllertest-%2-%3-%4-%5x%6.png")
                    .arg(out, QLatin1String(pad), QLatin1String(theme), state)
                    .arg(size.width()).arg(size.height());
                QVERIFY2(win->grab().save(file), qPrintable(file));
            }
        }
        qApp->setPalette(native);
        QPointer<ControllerTestPanel> gone(dlg);
        win->close();
        QTRY_VERIFY(gone.isNull());       // the next pad gets a test of its own
        m_stub->m_connectionInfo.clear();
        unplugPad();
    }
}

void FocusMode_Test::theLampSaysWhatIsUnsaved()
{
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = m_doc->programmer()->focusSession();
    FocusStatusLamp *lamp = panel->findChild<FocusStatusLamp *>(QStringLiteral("focusStatusLamp"));
    QLabel *words = panel->findChild<QLabel *>(QStringLiteral("focusSaveStatus"));
    QVERIFY(lamp != nullptr && lamp == panel->statusLamp() && words != nullptr);
    const QString first = m_doc->fixture(s->currentFixture())->name();

    // Blue, with a tick: all saved (gap 10: colour-blind safe, a shape, a count).
    QCOMPARE(lamp->state(), FocusStatusLamp::AllSaved);
    QCOMPARE(lamp->symbol(), QString::fromUtf8("\u2713"));
    QCOMPARE(lamp->count(), 0);
    QCOMPARE(FocusStatusLamp::savedColor(), QColor(0x00, 0x72, 0xb2));
    QCOMPARE(lamp->centreColor(), FocusStatusLamp::savedColor());
    QCOMPARE(lamp->ringColor(), FocusStatusLamp::savedColor());
    QCOMPARE(words->text(), QStringLiteral("All saved"));

    // Yellow: the light being focused.
    QTest::keyClick(panel, Qt::Key_Right);
    QCOMPARE(lamp->state(), FocusStatusLamp::ThisUnsaved);
    QCOMPARE(lamp->centreColor(), FocusStatusLamp::thisColor());
    QCOMPARE(lamp->ringColor(), FocusStatusLamp::thisColor());
    QCOMPARE(words->text(), QStringLiteral("Unsaved: this light"));

    // Red: another light, by name.
    QTest::keyClick(panel, Qt::Key_BracketRight);
    QCOMPARE(lamp->state(), FocusStatusLamp::OthersUnsaved);
    QCOMPARE(lamp->centreColor(), FocusStatusLamp::othersColor());
    QCOMPARE(lamp->ringColor(), FocusStatusLamp::othersColor());
    QCOMPARE(words->text(), QStringLiteral("Unsaved: 1 other light (%1)").arg(first));

    // Both: red outside, yellow in the middle.
    QTest::keyClick(panel, Qt::Key_Up);
    QCOMPARE(lamp->state(), FocusStatusLamp::BothUnsaved);
    QCOMPARE(lamp->ringColor(), FocusStatusLamp::othersColor());
    QCOMPARE(lamp->centreColor(), FocusStatusLamp::thisColor());
    QCOMPARE(words->text(), QStringLiteral("Unsaved: this light and 1 other (%1)").arg(first));
    QCOMPARE(lamp->symbol(), QStringLiteral("!"));
    QCOMPARE(lamp->count(), 2);

    // Save this one: a green flash, then red for the other.
    QTest::keyClick(panel, Qt::Key_Return);
    QVERIFY(lamp->isFlashing());
    QCOMPARE(lamp->centreColor(), FocusStatusLamp::savedColor());
    QCOMPARE(lamp->state(), FocusStatusLamp::OthersUnsaved);
    QTRY_VERIFY(!lamp->isFlashing());
    QCOMPARE(lamp->ringColor(), FocusStatusLamp::othersColor());

    // Back to it, revert: all saved, and a revert does not flash.
    QTest::keyClick(panel, Qt::Key_BracketLeft);
    QCOMPARE(lamp->state(), FocusStatusLamp::ThisUnsaved);
    QTest::keyClick(panel, Qt::Key_Backspace);
    QVERIFY(!lamp->isFlashing());
    QCOMPARE(lamp->state(), FocusStatusLamp::AllSaved);
    QCOMPARE(words->text(), QStringLiteral("All saved"));
}

void FocusMode_Test::exitNamesTheUnsavedLights()
{
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::KeyboardInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = m_doc->programmer()->focusSession();
    s->nudge(1.0f, 0.0f);
    s->next();
    s->nudge(1.0f, 0.0f);

    QString asked;
    QTimer::singleShot(0, this, [&asked]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
        if (box == nullptr)
            return;
        asked = box->text();
        box->button(QMessageBox::Cancel)->click();
    });
    QVERIFY(!panel->requestExit());
    QCOMPARE(asked, QStringLiteral("2 lights have changes you have not saved: A, B."));
    QVERIFY(s->isActive());
}

/* A spot with a zoom and focus channel over 10-40 degrees, or without. */
static Fixture *makeLayoutSpot(Doc *doc, const QString &name, float x, bool zoom)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Focus Layout " + name);
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("ch");
    QList<QPair<QString, QLCChannel::Group>> chans = {
        { "Pan", QLCChannel::Pan }, { "Tilt", QLCChannel::Tilt }, { "Dimmer", QLCChannel::Intensity } };
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans.at(k).first);
        ch->setGroup(chans.at(k).second);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    if (zoom)
    {
        QLCChannel *z = new QLCChannel();
        z->setName("Zoom"); z->setGroup(QLCChannel::Beam);
        z->setPreset(QLCChannel::BeamZoomSmallBig);
        def->addChannel(z); mode->insertChannel(z, 3);
        QLCChannel *f = new QLCChannel();
        f->setName("Focus"); f->setGroup(QLCChannel::Beam);
        f->setPreset(QLCChannel::BeamFocusNearFar);
        def->addChannel(f); mode->insertChannel(f, 4);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10.0);
    ph.setLensDegreesMax(40.0);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(100 + doc->fixtures().size() * 8));
    if (!doc->addFixture(fxi))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(fxi->id(), 0, 0, QVector3D(x * 1000.0f, 3000.0f, 5.0f));
    return fxi;
}

void FocusMode_Test::aPressNeverMovesTheLayout()
{
    plugInPad();
    Fixture *longName = makeLayoutSpot(m_doc, QString("Upstage centre profile spot on the second electric, %1")
                                       .arg("far end by the fly rail"), 1.0f, false);
    Fixture *zoom = makeLayoutSpot(m_doc, "Wash Z", 3.0f, true);
    Fixture *plain = makeLayoutSpot(m_doc, "Spot P", 5.0f, false);
    QVERIFY(longName != nullptr && zoom != nullptr && plain != nullptr);
    const QList<quint32> added = { longName->id(), zoom->id(), plain->id() };
    FocusSession::Options o = optionsFor(added, m_target);
    o.order = FocusSession::AsGiven;

    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, o, &why, int(FocusSession::ControllerInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = m_doc->programmer()->focusSession();
    panel->resize(720, 900);
    panel->show();
    QVERIFY(QTest::qWaitForWindowExposed(panel));

    const QStringList names = { "focusTitle", "focusFixture", "focusFixtureNote", "focusSaveStatus",
                                "focusReferenceName", "focusOffsets", "focusDelta", "focusConfirmed",
                                "focusBeam", "focusSaved", "focusScope", "focusStep",
                                "focusPausedNote", "focusInputNote", "focusExit" };
    const QHash<QString, QWidget *> extra = { { "map", panel->controlMap() } };
    const LayoutSnapshot base = LayoutSnapshot::take(panel, names, extra);
    QVERIFY(base.rects.value("focusFixtureNote").isValid());
    QStringList moved;
    auto check = [&](const QString &step, bool mapMayChange = false) {
        LayoutSnapshot now = LayoutSnapshot::take(panel, names, extra);
        LayoutSnapshot was = base;
        if (mapMayChange)
        {
            /* Controller <-> keyboard map: the map and the window are meant
               to change size (the keys take less room); nothing above it is. */
            for (const char *n : { "map", "focusExit" })
                was.rects.remove(n), now.rects.remove(n);
            now.size = was.size;
        }
        const QString what = now.movedSince(was, step);
        if (!what.isEmpty())
            moved << what;
        if (panel->minimumSizeHint().width() > 720)
            moved << QStringLiteral("after %1: wants %2 px wide").arg(step)
                     .arg(panel->minimumSizeHint().width());
    };
    auto key = [&](int k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(panel, Qt::Key(k), m);
    };

    check("opening");
    // Through every fixture and back: a long name, a zoom light, a plain one.
    for (int i = 0; i < added.size(); ++i)
    {
        s->next();
        check(QStringLiteral("next to %1").arg(m_doc->fixture(s->currentFixture())->name()));
    }
    s->previous();
    check("previous");
    s->setIndex(1);     // the zoom light
    check("the zoom light");
    // A nudge: unsaved, the change since the save shown.
    key(Qt::Key_Right, Qt::ShiftModifier);
    QVERIFY(!panel->deltaLine().isEmpty());
    check("a nudge");
    key(Qt::Key_Return);
    check("save");
    key(Qt::Key_Up, Qt::ShiftModifier);
    key(Qt::Key_Backspace);
    check("revert");
    key(Qt::Key_0);
    check("zero");
    key(Qt::Key_G);
    check("the whole list");
    key(Qt::Key_G);
    check("one fixture");
    key(Qt::Key_R);
    check("second reference");
    key(Qt::Key_R);
    check("first reference");
    key(Qt::Key_Period, Qt::ShiftModifier);
    check("zoom");
    key(Qt::Key_Apostrophe, Qt::ShiftModifier);
    check("focus");
    key(Qt::Key_H);
    QVERIFY(m_doc->programmer()->isHolding());
    check("holding");
    key(Qt::Key_H);
    check("hold off");
    key(Qt::Key_D);             // no venue: said why not
    check("dead, no venue");
    s->setIndex(0);      // the long name, unsaved elsewhere
    key(Qt::Key_Left, Qt::ShiftModifier);
    s->setIndex(2);
    key(Qt::Key_Left, Qt::ShiftModifier);
    check("unsaved here and elsewhere");
    // The pad goes and comes back.
    unplugPad();
    QCOMPARE(panel->controlMap()->mode(), FocusControlMap::KeyboardMap);
    check("controller gone", true);
    plugInPad();
    // It takes over once the keys have been still a moment.
    QTRY_COMPARE_WITH_TIMEOUT(panel->controlMap()->mode(), FocusControlMap::ControllerMap, 5000);
    check("controller back", true);

    QVERIFY2(moved.isEmpty(), qPrintable(moved.join(QStringLiteral("\n"))));

    s->discardAll();
    panel->requestExit();
    QTRY_VERIFY(panel.isNull());
    for (quint32 id : added)
        m_doc->deleteFixture(id);
}

void FocusMode_Test::shots()
{
    const QString out = qEnvironmentVariable("FOCUSUI_SHOTS");
    if (out.isEmpty())
        QSKIP("FOCUSUI_SHOTS is not set");
    QDir().mkpath(out);

    plugInPad();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(
        m_doc, nullptr, optionsFor(m_heads, m_target), &why, int(FocusSession::ControllerInput));
    QVERIFY2(panel != nullptr, qPrintable(why));
    panel->resize(660, 640);

    const QPalette native = qApp->palette();
    const struct { int theme; const char *name; } themes[] = {
        { App::ThemeDefault, "default" }, { App::ThemeTan, "tan" }, { App::ThemeBlue, "blue" },
        { App::ThemeQLCOriginal, "qlc-original" }, { App::ThemeRedShift, "redshift" },
        { App::ThemeVSCodeDark, "vscode-dark" },
    };
    auto save = [&](QWidget *w, const QString &file) {
        QImage img(w->size() * 2, QImage::Format_ARGB32_Premultiplied);
        img.setDevicePixelRatio(2.0);
        img.fill(Qt::transparent);
        w->render(&img);
        QVERIFY2(img.save(file), qPrintable(file));
    };
    // Both unsaved: the other head nudged, then this one.
    FocusSession *fs = m_doc->programmer()->focusSession();
    fs->nudge(0.5f, 0.0f);
    fs->next();
    fs->nudge(0.0f, 0.3f);
    auto saveStatus = [&](const QString &file) {
        // The lamp and its words, as a strip across the panel.
        const QRect lamp = panel->statusLamp()->geometry();
        const QLabel *words = panel->findChild<QLabel *>(QStringLiteral("focusSaveStatus"));
        const int right = lamp.right() + 12 + words->fontMetrics().horizontalAdvance(words->text()) + 16;
        const QRect strip(0, lamp.top() - 6, qMin(panel->width(), right), lamp.height() + 12);
        QImage img(strip.size() * 2, QImage::Format_ARGB32_Premultiplied);
        img.setDevicePixelRatio(2.0);
        img.fill(panel->palette().color(QPalette::Window));
        panel->render(&img, QPoint(), QRegion(strip));
        QVERIFY2(img.save(file), qPrintable(file));
    };
    for (const auto &t : themes)
    {
        qApp->setPalette(App::themePalette(t.theme, native));
        QCoreApplication::processEvents();
        saveStatus(QStringLiteral("%1/save-status-%2.png").arg(out, t.name));

        // The controller, the right bumper held and the left stick pushed.
        panel->setInputDevice(FocusSession::ControllerInput, false);
        emit iom->inputValueChanged(0, BtnRB, 255, QString());
        emit iom->inputValueChanged(0, LX, 220, QString());
        emit iom->inputValueChanged(0, LY, 70, QString());
        save(panel, QStringLiteral("%1/focus-controller-%2.png").arg(out, t.name));
        save(panel->controlMap(), QStringLiteral("%1/map-controller-%2.png").arg(out, t.name));
        emit iom->inputValueChanged(0, BtnRB, 0, QString());
        emit iom->inputValueChanged(0, LX, 128, QString());
        emit iom->inputValueChanged(0, LY, 128, QString());

        // The keyboard, ⇧ and ↑ held.
        panel->setInputDevice(FocusSession::KeyboardInput, false);
        panel->controlMap()->setKeyDown(Qt::Key_Shift, true);
        panel->controlMap()->setKeyDown(Qt::Key_Up, true);
        save(panel, QStringLiteral("%1/focus-keyboard-%2.png").arg(out, t.name));
        save(panel->controlMap(), QStringLiteral("%1/map-keyboard-%2.png").arg(out, t.name));
        panel->controlMap()->clearInput();
    }
    qApp->setPalette(native);

    // A profile with other names, unmapped Y: for a look.
    m_stub->m_channelNames = { { BtnA, "Cross" }, { BtnB, "Circle" }, { BtnX, "Square" },
                               { BtnLB, "L1" }, { BtnRB, "R1" }, { BtnView, "Share" },
                               { BtnMenu, "Options" } };
    m_stub->m_channelRoles.remove(BtnY);
    emit iom->pluginConfigurationChanged(m_stub->name(), true);
    qApp->setPalette(App::themePalette(App::ThemeBlue, native));
    panel->setInputDevice(FocusSession::ControllerInput, false);
    save(panel->controlMap(), QStringLiteral("%1/map-controller-other-profile-blue.png").arg(out));
    qApp->setPalette(native);
}

/* The target page names the follow-spot operator's viewpoint when a follow
   spot is following the target (the stick is turned by it), and nothing
   else. FOCUSUI_TARGET_SHOTS=dir + FOCUSUI_TARGET_PREFIX (before/after)
   writes the page at the three screen sizes. */
void FocusMode_Test::theTargetPageSaysTheOperatorsViewpoint()
{
    FocusSession::Call c;
    c.name = "Spots";
    c.fixtures = m_heads;
    c.target.kind = FocusSession::Reference::Target;
    c.target.id = m_target;
    FocusSession::Options o;
    o.calls = { c };
    QString why;
    QPointer<FocusModePanel> panel = FocusModePanel::startWith(m_doc, nullptr, o, &why);
    QVERIFY2(panel != nullptr, qPrintable(why));
    FocusSession *s = m_doc->programmer()->focusSession();
    QVERIFY(s->toggleTargetPage());
    QLabel *ref = panel->findChild<QLabel *>("focusReferenceName");
    QVERIFY(ref != nullptr);
    QVERIFY(ref->text().contains("target page"));
    QVERIFY(!ref->text().contains("from SL"));

    ProgrammerController *pc = m_doc->programmer();
    const bool after = qEnvironmentVariable("FOCUSUI_TARGET_PREFIX") == QStringLiteral("after");
    if (after)
    {
        pc->followSpotMover()->follow(0, m_target);
        pc->setFollowSpotOperator(FollowSpotOperator::fromPreset(FollowSpotOperator::StageLeftTower));
        s->nudge(0.0f, 1.0f);          // a repaint
        s->nudge(0.0f, -1.0f);
        QCoreApplication::processEvents();
        QVERIFY2(ref->text().contains("from SL tower"), qPrintable(ref->text()));
    }
    const QString out = qEnvironmentVariable("FOCUSUI_TARGET_SHOTS");
    if (!out.isEmpty())
    {
        QDir().mkpath(out);
        const QList<QSize> sizes = { { 1024, 640 }, { 1280, 800 }, { 1920, 1080 } };
        for (const QSize &sz : sizes)
        {
            panel->resize(sz);
            QCoreApplication::processEvents();
            QVERIFY(panel->grab().save(QStringLiteral("%1/%2-focus-target-page-%3x%4.png")
                                           .arg(out, qEnvironmentVariable("FOCUSUI_TARGET_PREFIX", "after"))
                                           .arg(sz.width()).arg(sz.height())));
        }
    }
    if (after)
    {
        // Front of house: nothing said.
        pc->setFollowSpotOperator(FollowSpotOperator());
        s->nudge(0.0f, 1.0f);
        s->nudge(0.0f, -1.0f);
        QVERIFY(!ref->text().contains("from "));
    }
    pc->followSpotMover()->follow(UINT_MAX, UINT_MAX);
    s->discardAll();
    panel->requestExit();
}

QTEST_MAIN(FocusMode_Test)
