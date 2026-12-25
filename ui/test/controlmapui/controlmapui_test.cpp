/*
  Q Light Controller Plus - Unit test
  controlmapui_test.cpp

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

#include <QDialogButtonBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QScopeGuard>
#include <QApplication>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QKeyEvent>
#include <QLabel>
#include <QTimer>
#include <QToolButton>
#include <QPointer>
#include <QMenu>
#include <QXmlStreamReader>
#include <QtTest>

#include "controlmapui_test.h"
#include "outputrulekeeper.h"
#include "showcontrolsyncpage.h"
#include "controllearndialog.h"
#include "controlcollisionbox.h"
#include "controlowners.h"
#include "padrun.h"
#include "inputselectionwidget.h"
#include "virtualconsole/vcpropertieseditor.h"
#include "speedmasters.h"
#include "encoderbank.h"
#include "programmingoutline.h"
#include "showtreecontroller.h"
#include "virtualconsole/virtualconsole.h"
#include "virtualconsole/vcbutton.h"
#include "virtualconsole/vcframe.h"
#include "virtualconsole/vcframepageshortcut.h"
#include "virtualconsole/vcspeeddial.h"
#include "virtualconsole/vcspeeddialpreset.h"
#include "virtualconsole/vcmatrix.h"
#include "virtualconsole/vcmatrixcontrol.h"
#include "controlmappanel.h"
#include "controllertestpanel.h"
#include "focuscontrolmap.h"
#include "gamepadrole.h"
#include "controlsurfacespanel.h"
#include "controlsurfaceswindow.h"
#include "pmjlamplogdialog.h"
#include "inputdevicenotices.h"
#include <QMessageBox>
#include "connectionstree.h"
#include "inputoutputmanager.h"
#include "speedmasterspanel.h"
#include "showfeatures.h"
#include "showwebaccess.h"
#include <QTreeWidget>
#include <QListWidget>
#include <QFontMetrics>
#include <QHeaderView>
#include <QScrollArea>
#include <QGroupBox>
#include "showtreeview.h"
#include <QFormLayout>
#include "app.h"
#include "keytriggers.h"
#include "cuerunner.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "iopluginstub.h"
#include "qlcioplugin.h"
#include "qlcfile.h"
#include <QDir>
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "programmercontroller.h"
#include "controlmap.h"
#include "scene.h"
#include "doc.h"

namespace
{
/** The objectNames of the actions of the context menu @a open pops up
 *  (the menu is closed without choosing anything). */
QStringList menuActions(const std::function<void()> &open)
{
    QStringList names;
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        for (QAction *a : menu->actions())
            names << a->objectName();
        menu->close();
    });
    driver.start();
    open();
    return names;
}
}

void ControlMapUi_Test::init()
{
    m_doc = new Doc(this);
}

void ControlMapUi_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

Scene *ControlMapUi_Test::scene(const QString &name)
{
    Scene *s = new Scene(m_doc);
    s->setName(name);
    m_doc->addFunction(s);
    return s;
}

void ControlMapUi_Test::theLearnDialogBindsWhatItHears()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    QVERIFY(cm->isListening());
    QVERIFY(!d.hasControl());
    QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(!ok->isEnabled());
    QVERIFY(d.findChild<QLabel *>("learnTarget")->text().contains("Warm"));
    // No input patched: it says where to patch one.
    QVERIFY(d.findChild<QLabel *>("learnNote")->text().contains("patch"));

    cm->handleInput(0, 188, 127);
    QVERIFY(d.hasControl());
    QCOMPARE(d.channel(), 188u);
    QVERIFY(ok->isEnabled());
    QVERIFY(cm->isListening());                     // another press changes it
    QVERIFY(cm->isEmpty());                         // nothing bound before OK
    cm->handleInput(0, 188, 0);
    cm->handleInput(0, 190, 64);
    QCOMPARE(d.channel(), 190u);
    QVERIFY(d.findChild<QLabel *>("learnHeard")->text().contains("Channel 191"));

    QComboBox *mode = d.findChild<QComboBox *>("learnMode");
    QCOMPARE(mode->count(), 4);
    d.setMode(ControlMap::Momentary);
    ok->click();
    QVERIFY(!cm->isListening());
    const ControlMap::Binding *b = cm->binding(ControlMap::function(a->id()));
    QVERIFY(b != nullptr);
    QCOMPARE(b->channel, 190u);
    QCOMPARE(b->mode, ControlMap::Momentary);

    // Cancel binds nothing and stops listening.
    Scene *c = scene("Cool");
    {
        ControlLearnDialog d2(m_doc, ControlMap::function(c->id()));
        d2.show();
        cm->handleInput(0, 5, 127);
        // A control already in use: it says what it fires now.
        cm->handleInput(0, 5, 0);
        cm->handleInput(0, 190, 127);
        // ...refused, naming it (Q297): OK is off until Move It Here.
        ControlCollisionBox *box = d2.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY(box != nullptr && box->isRefusing());
        QVERIFY2(box->text().contains("Warm"), qPrintable(box->text()));
        QVERIFY(!d2.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        d2.reject();
    }
    QVERIFY(!cm->isListening());
    QCOMPARE(cm->count(), 1);

    // A cue list's modes: GO, GO while held, Back (its own target), Stop.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Act 1");
    ControlLearnDialog d3(m_doc, ControlMap::cueList(list));
    QCOMPARE(d3.findChild<QComboBox *>("learnMode")->count(), 4);
    QCOMPARE(d3.findChild<QComboBox *>("learnMode")->itemText(0), QString("GO"));
}

void ControlMapUi_Test::theLearnDialogShowsAndRemovesABinding()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 12, ControlMap::function(a->id()), ControlMap::StopOnly });
    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    QVERIFY(d.hasControl());
    QCOMPARE(d.mode(), ControlMap::StopOnly);
    QPushButton *remove = d.findChild<QPushButton *>("learnRemove");
    QVERIFY(remove != nullptr && !remove->isHidden());

    // OK without a new press: the mode changes, the control stays.
    d.setMode(ControlMap::Toggle);
    d.accept();
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->mode, ControlMap::Toggle);
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->channel, 12u);

    ControlLearnDialog d2(m_doc, ControlMap::function(a->id()));
    d2.findChild<QPushButton *>("learnRemove")->click();
    QVERIFY(cm->isEmpty());
    QVERIFY(!cm->isListening());
}

void ControlMapUi_Test::theEmergencyStopLearnsOneButtonWithASecondPress()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.resize(700, 400);
    panel.show();
    QPushButton *button = panel.findChild<QPushButton *>("controlMapEmergencyStop");
    QVERIFY(button != nullptr);
    QVERIFY(button->isVisibleTo(&panel));
    QCOMPARE(button->text(), QString("Emergency Stop…"));

    ControlLearnDialog d(m_doc, ControlMap::emergencyStop());
    d.show();
    QVERIFY(d.findChild<QLabel *>("learnTarget")->text().contains("Emergency stop (ALL OFF)"));
    QComboBox *mode = d.findChild<QComboBox *>("learnMode");
    QCOMPARE(mode->count(), 1);                     // one way to act
    QVERIFY(!mode->isEnabled());
    QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QLabel *note = d.findChild<QLabel *>("learnNote");

    // A computer key is refused, in words.
    QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));
    QVERIFY(!d.hasControl());
    QLabel *keyNote = d.findChild<QLabel *>("learnKeyNote");
    QVERIFY(keyNote->isVisibleTo(&d));
    QVERIFY2(keyNote->text().contains("cannot be the emergency stop"), qPrintable(keyNote->text()));

    // A fader: refused, the dialog says why and keeps listening.
    for (int v : { 3, 20, 80, 127 })
        cm->handleInput(0, 20, uchar(v));
    QVERIFY(!d.hasControl());
    QVERIFY(note->isVisibleTo(&d));
    QVERIFY2(note->text().contains("fader"), qPrintable(note->text()));
    QVERIFY(cm->isListening());

    // A button: the first press asks for a second, OK stays off.
    cm->handleInput(0, 188, 127);
    QVERIFY(!d.hasControl());
    QVERIFY(!ok->isEnabled());
    QVERIFY2(note->text().contains("press it again"), qPrintable(note->text()));
    cm->handleInput(0, 188, 0);
    cm->handleInput(0, 188, 127);
    QVERIFY(d.hasControl());
    QCOMPARE(d.channel(), 188u);
    QVERIFY(ok->isEnabled());
    ok->click();
    const ControlMap::Binding *b = cm->binding(ControlMap::emergencyStop());
    QVERIFY(b != nullptr);
    QCOMPARE(b->channel, 188u);

    // The panel lists it, with no choice of how it acts, and names the control.
    QVERIFY2(button->text().startsWith("Emergency Stop: ") && button->text().contains("Channel 189"),
             qPrintable(button->text()));
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 1)->text(), QString("Emergency stop (ALL OFF)"));
    QComboBox *how = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
    QVERIFY(how != nullptr && !how->isEnabled() && how->count() == 1);

    // Learning again from the dialog shows the control it has.
    ControlLearnDialog again(m_doc, ControlMap::emergencyStop());
    QVERIFY(again.hasControl());
    again.findChild<QPushButton *>("learnRemove")->click();
    QVERIFY(cm->binding(ControlMap::emergencyStop()) == nullptr);
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMapUi_Test::aStopThatCannotWorkIsFlaggedOnTheButtonAndTheRow()
{
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    QPushButton *button = panel.findChild<QPushButton *>("controlMapEmergencyStop");
    QVERIFY(button != nullptr);
    // The stop sits on a CC that turns out to move like a fader.
    cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QVERIFY2(!button->text().contains("fader"), qPrintable(button->text()));
    QVERIFY(!button->property("stopFlagged").toBool());
    QSignalSpy rebuilt(&panel, &ControlMapPanel::summaryChanged);   // a table rebuild says so
    QList<int> sweep;
    for (int i = 1; i <= 100; ++i)
        sweep << i % 120 + 1;
    for (int v : sweep)
        cm->handleInput(0, 7, uchar(v));
    // Said on the button and the row, without rebuilding the table for each message.
    QVERIFY2(button->text().contains("moves like a fader"), qPrintable(button->text()));
    QVERIFY(button->property("stopFlagged").toBool());
    QCOMPARE(rebuilt.count(), 0);
    // A visible mark: the red style, which the button wears.
    QVERIFY(button->styleSheet().contains("b00020"));
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 1);
    QVERIFY2(table->item(0, 0)->text().contains("moves like a fader"), qPrintable(table->item(0, 0)->text()));
    // ALL OFF in the Last line does not hide the flag the next instant.
    cm->handleInput(0, 7, 0);
    cm->handleInput(0, 7, 50);
    QLabel *last = panel.findChild<QLabel *>("controlMapLast");
    QVERIFY(last != nullptr);
    QVERIFY2(last->text().contains("ALL OFF") && last->text().contains("moves like a fader"), qPrintable(last->text()));
    QVERIFY2(last->text().contains("Emergency stop: moves like a fader"), qPrintable(last->text()));
    // An unrelated learn and removal keep it.
    Scene *a = scene("Warm");
    cm->setBinding({ 0, 9, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->removeBinding(ControlMap::function(a->id()));
    QVERIFY2(button->text().contains("moves like a fader"), qPrintable(button->text()));
    // Learned again on a button: the flags go.
    cm->setBinding({ 0, 188, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QVERIFY2(!button->text().contains("fader"), qPrintable(button->text()));
    QVERIFY(button->styleSheet().isEmpty());
}

void ControlMapUi_Test::aStopOnAProfileFaderIsWarnedOnceAndOnlyOnItsOwnLine()
{
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../../../engine/test/iopluginstub");
    QLCIOPlugin *stub = m_doc->ioPluginCache()->plugins().at(0);
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Fake");
    prof->setModel("Faders");
    QLCInputChannel *fader = new QLCInputChannel();
    fader->setType(QLCInputChannel::Slider);
    prof->insertChannel(5, fader);
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    Scene *a = scene("Warm");
    cm->setBinding({ 0, 9, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 5, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QPushButton *button = panel.findChild<QPushButton *>("controlMapEmergencyStop");
    QLabel *last = panel.findChild<QLabel *>("controlMapLast");
    QVERIFY(button != nullptr && last != nullptr);
    // Red, saying it is a fader, and not "dead".
    QVERIFY2(button->text().contains("fader"), qPrintable(button->text()));
    QVERIFY(button->property("stopFlagged").toBool());
    QVERIFY(button->styleSheet().contains("b00020"));
    // It fires; the Last line names the problem once, in the stop's words.
    cm->handleInput(0, 5, 100);
    QVERIFY2(last->text().contains("ALL OFF"), qPrintable(last->text()));
    QCOMPARE(last->text().count("fader or knob"), 1);
    QVERIFY2(last->text().contains("Emergency stop: is a fader or knob"), qPrintable(last->text()));
    // A line about another control does not carry the stop's warning.
    cm->handleInput(0, 9, 127);
    QVERIFY2(last->text().contains("Warm") && !last->text().contains("fader"), qPrintable(last->text()));
}

/* CS3. The panel's "Its light" column says what the desk's LED says, so
   the press rule can be read without the desk: Ready, Running, Stopped,
   Dark. The dim switch changes what is sent, not what the row says. */
void ControlMapUi_Test::thePanelSaysWhatEachLightShows()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(),
             "no I/O plugin stub in ../../../engine/test/iopluginstub");
    QLCIOPlugin *stub = m_doc->ioPluginCache()->plugins().at(0);
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 0, true));   // the feedback line

    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    cm->setBinding({ 0, 188, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 190, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->columnCount(), 5);
    QCOMPARE(table->horizontalHeaderItem(4)->text(), QString("Its light"));
    QCOMPARE(table->horizontalHeaderItem(2)->text(), QString("Works"));
    QCOMPARE(table->item(0, 4)->text(), QString("Ready"));
    // The stop is ready at every moment: it is never dark while the show runs.
    QCOMPARE(table->item(1, 4)->text(), QString("Ready"));

    /* The emergency stop struck: the stop's own row says Stopped and the
       scene's row is dark until the next GO -- and the table is not
       rebuilt for a light, only the one column written. (What a running
       control's row says is ControlMap_Test's: it needs the timer.) */
    QSignalSpy rebuilt(&panel, &ControlMapPanel::summaryChanged);
    m_doc->outputRuleKeeper()->emergencyStop();
    QTRY_COMPARE(table->item(1, 4)->text(), QString("Stopped"));
    QCOMPARE(table->item(0, 4)->text(), QString("Dark"));
    QCOMPARE(rebuilt.count(), 0);
    m_doc->outputRuleKeeper()->noteGo();
    QTRY_COMPARE(table->item(0, 4)->text(), QString("Ready"));
    QCOMPARE(table->item(1, 4)->text(), QString("Ready"));

    // The dim switch: on a pad that cannot dim, a ready control stays dark,
    // and the row says which.
    QCheckBox *dim = panel.findChild<QCheckBox *>("controlMapDimReady");
    QVERIFY(dim != nullptr);
    QVERIFY(dim->isChecked());
    dim->setChecked(false);
    QVERIFY(!cm->dimWhenReady());
    QTRY_COMPARE(table->item(0, 4)->text(), QString("Ready (dark)"));
}

/* A control that can never light says so, rather than leaving a column
   that never changes: a computer key, and a universe with no feedback line. */
void ControlMapUi_Test::thePanelSaysWhenAControlHasNoLight()
{
    Scene *a = scene("Warm");
    Scene *b = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    // Nothing patched at all: no light can reach a control.
    cm->setBinding({ 0, 188, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier),
                     ControlMap::function(b->id()), ControlMap::Toggle });
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(0, 4)->text(), QString("No feedback line"));
    QCOMPARE(table->item(1, 4)->text(), QString("A key has no light"));
}

void ControlMapUi_Test::anEncoderLearnStopsListeningWhenThePanelHides()
{
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.show();
    QComboBox *preset = panel.encoderBox()->findChildren<QComboBox *>().first();
    preset->setCurrentIndex(1);
    emit preset->activated(1);
    QPushButton *learn = panel.encoderBox()->findChild<QPushButton *>("encoderLearn");
    QVERIFY(learn != nullptr && learn->isEnabled());
    learn->click();
    QVERIFY(cm->isListening());
    panel.hide();
    QVERIFY2(!cm->isListening(), "a learn left waiting kept listening after the panel went");
    QCOMPARE(learn->text(), QString("Learn Encoder 1…"));
}

void ControlMapUi_Test::theMenuActionSaysWhatIsBound()
{
    // A raw scene is offered it in the Classic QLC+ view only (Q325).
    ControlLearnDialog::setClassicView(true);
    auto back = qScopeGuard([]() { ControlLearnDialog::setClassicView(false); });
    Scene *a = scene("Warm");
    QMenu menu;
    QAction *learn = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::function(a->id()), nullptr);
    QVERIFY(learn != nullptr);
    QCOMPARE(learn->text(), QString("Assign to Control…"));
    QCOMPARE(learn->objectName(), QString("assignToControl"));
    m_doc->controlMap()->setBinding({ 0, 7, ControlMap::function(a->id()), ControlMap::Toggle });
    QAction *bound = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::function(a->id()), nullptr);
    QVERIFY2(bound->text().startsWith("Trigger: ") && bound->text().contains("Channel 8"),
             qPrintable(bound->text()));
    // Nothing to fire: no action.
    QVERIFY(ControlLearnDialog::addTo(&menu, m_doc, ControlMap::Target(), nullptr) == nullptr);
}

/* Q325: a raw scene in Build is offered Assign to Control… only in the
   Classic QLC+ view; the qlcconsole and Everything views assign controls to
   hits, cues and cue lists. */
void ControlMapUi_Test::buildOffersAssignOnlyInClassic()
{
    Scene *a = scene("Warm");
    ProgrammingOutline outline(m_doc);
    outline.resize(400, 300);
    outline.show();
    outline.rebuild();
    QTreeWidgetItem *item = outline.sceneItem(a->id());
    QVERIFY(item != nullptr);
    outline.scrollToItem(item);
    auto names = [&]() {
        return menuActions([&]() {
            emit outline.customContextMenuRequested(outline.visualItemRect(item).center());
        });
    };
    QVERIFY(!ControlLearnDialog::classicView());
    const QStringList console = names();
    QVERIFY2(!console.contains("assignToControl"), qPrintable(console.join(", ")));
    ControlLearnDialog::setClassicView(true);
    auto back = qScopeGuard([]() { ControlLearnDialog::setClassicView(false); });
    const QStringList classic = names();
    QVERIFY2(classic.contains("assignToControl"), qPrintable(classic.join(", ")));
    // The one item more; nothing else changes.
    QCOMPARE(classic.count(), console.count() + 1);
}

void ControlMapUi_Test::theShowTreeOffersLearnTrigger()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 cue = st->addCue(list, -1, "Top");
    const quint32 hit = st->addLook(prod, "Stab");
    const quint32 sub = st->addSubCue(cue, "Sub");
    QVERIFY(sub != ShowTree::invalidId());

    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    auto namesOn = [&view](quint32 id) {
        if (!view.selectNode(id))
            return QStringList{ QStringLiteral("(no node)") };
        QTreeWidgetItem *item = view.tree()->currentItem();
        view.tree()->scrollToItem(item);
        const QPoint pos = view.tree()->visualItemRect(item).center();
        return menuActions([&]() {
            QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, pos));
        });
    };
    for (quint32 id : { list, cue, hit })
    {
        const QStringList names = namesOn(id);
        QVERIFY2(names.contains("assignToControl"), qPrintable(QString::number(id) + ": " + names.join(", ")));
    }
    // A sub-cue: its cue's GO plays it, so no trigger of its own.
    const QStringList subNames = namesOn(sub);
    QVERIFY2(!subNames.contains("assignToControl"), qPrintable(subNames.join(", ")));
}

void ControlMapUi_Test::thePanelListsChangesAndRemoves()
{
    Scene *a = scene("Warm");
    Scene *b = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    ControlMapPanel panel(m_doc);
    panel.setProperty("noConfirm", true);
    panel.show();
    QCOMPARE(panel.summary(), QString("None"));
    QVERIFY(!panel.findChild<QLabel *>("controlMapEmpty")->isHidden());

    QSignalSpy summary(&panel, &ControlMapPanel::summaryChanged);
    cm->setBinding({ 0, 1, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 2, ControlMap::function(b->id()), ControlMap::Toggle });
    QVERIFY(summary.count() >= 2);
    QCOMPARE(panel.summary(), QString("2 triggers"));
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 2);
    QVERIFY(table->item(0, 1)->text().contains("Warm"));
    QVERIFY(table->item(1, 0)->text().contains("Channel 3"));

    // The mode, from the table.
    QComboBox *mode = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
    QVERIFY(mode != nullptr);
    const int momentary = mode->findData(int(ControlMap::Momentary));
    mode->setCurrentIndex(momentary);
    emit mode->activated(momentary);
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->mode, ControlMap::Momentary);

    // Remove the selected one.
    table->selectRow(1);
    panel.findChild<QPushButton *>("controlMapRemove")->click();
    QCOMPARE(cm->count(), 1);
    QVERIFY(cm->binding(ControlMap::function(b->id())) == nullptr);
    QCOMPARE(table->rowCount(), 1);

    // Renamed: the table follows.
    a->setName("Amber");
    QTRY_VERIFY(table->item(0, 1)->text().contains("Amber"));

    panel.findChild<QPushButton *>("controlMapRemoveAll")->click();
    QVERIFY(cm->isEmpty());
    QCOMPARE(table->rowCount(), 0);

    // What fired last.
    emit cm->fired("Started Scene: Amber");
    QVERIFY(panel.findChild<QLabel *>("controlMapLast")->text().contains("Amber"));
}

void ControlMapUi_Test::theShowControlPageHasTheMap()
{
    // The one Control Map editor is Control ▸ Control Surfaces… ▸ Control Map; Connections keeps a pointer.
    ShowControlSyncPage page(m_doc);
    for (const QStringList &row : page.summary())
        QVERIFY(row.at(0) != QLatin1String("map"));
    QVERIFY(page.findChild<ControlMapPanel *>() == nullptr);
    QVERIFY(page.findChild<QWidget *>("scMapGroup") == nullptr);

    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::ControlMapTab);
    QVERIFY(w != nullptr);
    QCOMPARE(w->tabs()->tabText(ControlSurfacesWindow::ControlMapTab), QString("Control Map"));
    QVERIFY(w->tabs()->widget(ControlSurfacesWindow::ControlMapTab)->isAncestorOf(w->controlMap()));
    QCOMPARE(w->controlMap()->summary(), QString("None"));
    Scene *a = scene("Warm");
    m_doc->controlMap()->setBinding({ 0, 1, ControlMap::function(a->id()), ControlMap::Toggle });
    QCOMPARE(w->controlMap()->summary(), QString("1 trigger"));
    // The only Control Map there is: no second one anywhere.
    int editors = 0;
    for (QWidget *top : QApplication::topLevelWidgets())
        editors += top->findChildren<ControlMapPanel *>().size();
    QCOMPARE(editors, 1);
    w->close();
    QCoreApplication::processEvents();
}

/* A computer key pressed in the dialog is learned as a MIDI press is:
   "Key · F5", another changes it, OK binds it with the mode chosen. */
void ControlMapUi_Test::theLearnDialogLearnsAComputerKey()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    QComboBox *mode = d.findChild<QComboBox *>("learnMode");
    mode->setFocus();
    QTest::keyClick(mode, Qt::Key_F6);      // through the dialog's key filter
    QVERIFY(d.hasControl());
    QCOMPARE(d.universe(), ControlMap::KeyboardUniverse);
    QVERIFY2(d.findChild<QLabel *>("learnHeard")->text().contains("Key · F6"),
             qPrintable(d.findChild<QLabel *>("learnHeard")->text()));
    QVERIFY(!d.findChild<QLabel *>("learnKeyNote")->isHidden());
    QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));     // another: it changes
    QCOMPARE(d.channel(), quint32(Qt::Key_F5));
    QVERIFY(d.findChild<QLabel *>("learnHeard")->text().contains("Key · F5"));
    QVERIFY(!d.learnKey(Qt::Key_Shift, Qt::ShiftModifier));   // a modifier alone: waits
    QCOMPARE(d.channel(), quint32(Qt::Key_F5));
    QVERIFY(cm->isEmpty());
    d.setMode(ControlMap::Momentary);
    d.accept();
    const ControlMap::Binding *b = cm->binding(ControlMap::function(a->id()));
    QVERIFY(b != nullptr);
    QVERIFY(ControlMap::isKey(*b));
    QCOMPARE(b->channel, quint32(Qt::Key_F5));
    QCOMPARE(b->mode, ControlMap::Momentary);

    // A key already firing something else: the dialog says so.
    Scene *c = scene("Cool");
    ControlLearnDialog d2(m_doc, ControlMap::function(c->id()));
    QVERIFY(d2.learnKey(Qt::Key_F5, Qt::NoModifier));
    ControlCollisionBox *box = d2.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY2(box->isRefusing() && box->text().contains("Warm"), qPrintable(box->text()));
    // A MIDI press after a key: the MIDI control, the key's note goes.
    cm->handleInput(0, 12, 127);
    QCOMPARE(d2.universe(), 0u);
    QVERIFY(d2.findChild<QLabel *>("learnKeyNote")->isHidden());
    QVERIFY(!box->isRefusing());
}

/* Keys the dialog needs, the app's edit keys, a menu shortcut and a VC
   button's key are refused, saying why. */
void ControlMapUi_Test::theLearnDialogRefusesTakenKeys()
{
    Scene *a = scene("Warm");
    QWidget window;
    QAction *blackout = new QAction("&Blackout", &window);
    blackout->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    window.addAction(blackout);

    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setCaption("House lights");
    btn->setKeySequence(QKeySequence(Qt::Key_F9));

    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    QLabel *note = d.findChild<QLabel *>("learnKeyNote");
    auto refused = [&](int key, Qt::KeyboardModifiers mods, const QString &says, bool dialogKey) {
        const bool usedUp = d.learnKey(key, mods);
        return !d.hasControl() && usedUp == !dialogKey && !note->isHidden() && note->text().contains(says);
    };
    QVERIFY2(refused(Qt::Key_K, Qt::ControlModifier, "Blackout", false), qPrintable(note->text()));
    QVERIFY2(refused(Qt::Key_F9, Qt::NoModifier, "Virtual Console Button \"House lights\"", false),
             qPrintable(note->text()));
    QVERIFY2(refused(Qt::Key_F1, Qt::NoModifier, "edit keys", false), qPrintable(note->text()));
    QVERIFY2(refused(Qt::Key_Delete, Qt::NoModifier, "edit keys", false), qPrintable(note->text()));
    for (int k : { int(Qt::Key_Escape), int(Qt::Key_Tab), int(Qt::Key_Return), int(Qt::Key_Space),
                   int(Qt::Key_Up) })
        QVERIFY2(refused(k, Qt::NoModifier, "works this dialog", true), qPrintable(note->text()));
    QVERIFY(KeyTriggers::refusal(ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier)).isEmpty());
    QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));
    QVERIFY(d.hasControl());
}

namespace
{
/** A key event sent as the system sends one (through the app's filters). */
bool sendKey(QWidget *to, QEvent::Type type, int key, bool autoRepeat = false)
{
    QKeyEvent ev(type, key, Qt::NoModifier, QString(), autoRepeat);
    QApplication::sendEvent(to, &ev);
    return ev.isAccepted();
}
}

/* Bound keys reach their trigger in Operate, from the window in front;
   never in Design (not armed), never while a text field has the keyboard;
   auto-repeat isn't a press; the release lets go. */
void ControlMapUi_Test::aKeyFiresInOperateNotInATextField()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    KeyTriggers keys(m_doc);
    QVERIFY(!keys.isWatching());                    // no key bound: no filter
    const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::function(a->id()), ControlMap::Momentary });
    QVERIFY(keys.isWatching());

    QWidget window;
    QVBoxLayout *lay = new QVBoxLayout(&window);
    QPushButton *button = new QPushButton("Somewhere", &window);
    QLineEdit *field = new QLineEdit(&window);
    lay->addWidget(button);
    lay->addWidget(field);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    button->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), button);

    QSignalSpy fired(cm, &ControlMap::fired);
    // Design, not armed: the key goes on to the widget.
    sendKey(button, QEvent::KeyPress, Qt::Key_F5);
    sendKey(button, QEvent::KeyRelease, Qt::Key_F5);
    QCOMPARE(fired.count(), 0);

    m_doc->setMode(Doc::Operate);
    sendKey(button, QEvent::KeyPress, Qt::Key_F5);
    QCOMPARE(fired.count(), 1);
    QVERIFY(cm->isKeyDown(f5));
    sendKey(button, QEvent::KeyPress, Qt::Key_F5, true);    // auto-repeat: not a press
    sendKey(button, QEvent::KeyRelease, Qt::Key_F5, true);
    QVERIFY(cm->isKeyDown(f5));
    QCOMPARE(fired.count(), 1);
    sendKey(button, QEvent::KeyRelease, Qt::Key_F5);
    QVERIFY(!cm->isKeyDown(f5));

    // A text field has the keyboard: its key, typed.
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_H), ControlMap::function(a->id()),
                     ControlMap::Toggle });
    field->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), field);
    QVERIFY(!KeyTriggers::focusBlocks(field).isEmpty());
    const int before = fired.count();
    QTest::keyClick(field, Qt::Key_H);
    QCOMPARE(fired.count(), before);
    QCOMPARE(field->text(), QString("h"));
    QVERIFY(!cm->isKeyDown(quint32(Qt::Key_H)));
    // Back on the button: it fires.
    button->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), button);
    QVERIFY(KeyTriggers::focusBlocks(button).isEmpty());
    QTest::keyClick(button, Qt::Key_H);
    QCOMPARE(fired.count(), before + 1);
    // The last key binding gone: the filter goes.
    cm->removeAll();
    QVERIFY(!keys.isWatching());
}

/* In Design a key is armed by what the Show Tree has selected and by the
   Run tab's cue list, and the menu says "Armed". */
void ControlMapUi_Test::aKeyIsArmedFromTheShowTreeAndTheRunTab()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 list2 = st->addCueList(prod, "Act 2");
    const quint32 cue = st->addCue(list, -1, "Top");
    const quint32 prod2 = st->addProduction("Other");
    const quint32 hit = st->addLook(prod2, "Stab");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_F5), ControlMap::hit(hit), ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_F6), ControlMap::cue(cue), ControlMap::Toggle });

    // The Run tab follows Act 2: Act 1's cue isn't armed.
    {
        CueRunner run(m_doc, CueRunner::Full);
        run.setFollow(list2);
        QCOMPARE(cm->runList(), list2);
        QVERIFY(!cm->isArmed(ControlMap::cue(cue)));
        run.setFollow(list);
        QCOMPARE(cm->runList(), list);
        QVERIFY(cm->isArmed(ControlMap::cue(cue)));
        run.setFollow(list2);
    }
    QVERIFY(!cm->isArmed(ControlMap::hit(hit)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QVERIFY(view.selectNode(hit));
    QVERIFY(cm->isArmed(ControlMap::hit(hit)));
    QVERIFY(!cm->isArmed(ControlMap::cue(cue)));
    QMenu menu;
    QAction *a = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::hit(hit), nullptr);
    QVERIFY2(a->text() == QString("Trigger: Key · F5 · Armed…"), qPrintable(a->text()));
    QVERIFY(view.selectNode(list));
    QVERIFY(cm->isArmed(ControlMap::cue(cue)));
    QVERIFY(!cm->isArmed(ControlMap::hit(hit)));
    a = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::hit(hit), nullptr);
    QCOMPARE(a->text(), QString("Trigger: Key · F5…"));
    // Operate: no "Armed" (everything may fire).
    m_doc->setMode(Doc::Operate);
    a = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::cue(cue), nullptr);
    QCOMPARE(a->text(), QString("Trigger: Key · F6…"));
}

void ControlMapUi_Test::thePanelAndMenuListKeys()
{
    Scene *a = scene("Warm");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    ControlMap *cm = m_doc->controlMap();
    // The production's only list is the Run tab's: armed. On another: not.
    QVERIFY(cm->isArmed(ControlMap::cueList(list)));
    cm->setRunTabList(st->addCueList(prod, "Act 2"));
    ControlMapPanel panel(m_doc);
    panel.show();
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_F5), ControlMap::function(a->id()),
                     ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_F6), ControlMap::cueList(list),
                     ControlMap::Toggle });
    cm->setBinding({ 0, 3, ControlMap::function(scene("Cool")->id()), ControlMap::Toggle });
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 3);
    QCOMPARE(table->item(0, 0)->text(), QString("Key · F5"));
    QCOMPARE(table->item(1, 0)->text(), QString("Key · F6"));
    cm->setSelectedTargets({ ControlMap::cueList(list) });
    QCOMPARE(table->item(1, 0)->text(), QString("Key · F6 · Armed"));
    QCOMPARE(table->item(0, 0)->text(), QString("Key · F5"));     // a scene: Operate only
    QVERIFY(table->item(2, 0)->text().contains("Channel 4"));
    cm->setSelectedTargets({});
    QCOMPARE(table->item(1, 0)->text(), QString("Key · F6"));
    QCOMPARE(panel.summary(), QString("3 triggers"));
}

/* Offscreen pictures of the dialog listening and with "Key · F5" learned,
   at three sizes (KEYTRIG_SHOTS: the folder; unset, nothing is saved). */
void ControlMapUi_Test::learnKeyShots()
{
    const QString shots = qEnvironmentVariable("KEYTRIG_SHOTS");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 hit = st->addLook(prod, "Stab");
    const QList<QSize> sizes = { QSize(420, 300), QSize(560, 360), QSize(800, 480) };
    for (const QSize &size : sizes)
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(hit));
        d.resize(size);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QCoreApplication::processEvents();
        QVERIFY(d.findChild<QLabel *>("learnHeard")->text().contains("Listening"));
        const QString tag = QString("%1x%2").arg(size.width()).arg(size.height());
        if (!shots.isEmpty())
        {
            QDir().mkpath(shots);
            QVERIFY(d.grab().save(QDir(shots).absoluteFilePath("listening-" + tag + ".png")));
        }
        QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));
        QCoreApplication::processEvents();
        QVERIFY(d.findChild<QLabel *>("learnHeard")->text().contains("Key · F5"));
        // Every label fits the dialog's width.
        for (QLabel *l : d.findChildren<QLabel *>())
            if (l->isVisible())
                QVERIFY2(l->geometry().right() <= d.width(), qPrintable(l->objectName()));
        if (!shots.isEmpty())
            QVERIFY(d.grab().save(QDir(shots).absoluteFilePath("learned-F5-" + tag + ".png")));
        d.reject();
    }
}

/****************************************************************************
 * One job per control (CONTROL_SCOPES.md §8 phase 1, board Q297)
 ****************************************************************************/

namespace
{
/** A Virtual Console with one button on input (0, @a channel). */
VCButton *vcButtonOn(Doc *doc, quint32 channel, const QString &caption)
{
    if (VirtualConsole::instance() == nullptr)
        new VirtualConsole(nullptr, doc);
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), doc);
    btn->setCaption(caption);
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, channel)));
    return btn;
}
}

/* Learn Trigger… on a control a Virtual Console button has: refused, naming
   the button; Move It Here takes it from the button and binds it here. */
void ControlMapUi_Test::aTriggerLearnRefusesAWidgetsControlAndMovesIt()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    VCButton *btn = vcButtonOn(m_doc, 60, "House lights");
    QVERIFY(btn->checkInputSource(0, 60, 127, nullptr));

    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    cm->handleInput(0, 60, 127);
    cm->handleInput(0, 60, 0);
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY(box != nullptr && box->isVisibleTo(&d));
    QVERIFY2(box->text().contains("already does Button \"House lights\" (Virtual Console). One job per control."),
             qPrintable(box->text()));
    QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(!ok->isEnabled());
    d.accept();                                     // OK can't take it either
    QVERIFY(cm->isEmpty());
    QCOMPARE(box->moveButton()->text(), QString("Move It Here"));
    QVERIFY(box->moveButton()->isVisibleTo(&d));

    QSignalSpy fired(cm, &ControlMap::fired);
    box->moveButton()->click();
    // The button no longer hears it; the trigger does.
    QVERIFY(btn->inputSource(0).isNull());
    QVERIFY(!btn->checkInputSource(0, 60, 127, nullptr));
    const ControlMap::Binding *b = cm->binding(ControlMap::function(a->id()));
    QVERIFY(b != nullptr && b->channel == 60u);
    QVERIFY(!cm->isListening());
    cm->handleInput(0, 60, 0);
    cm->handleInput(0, 60, 127);
    QCOMPARE(fired.count(), 1);
}

/* The PMJ's controls come with its profile: refused with the reason, and no
   Move It Here. */
void ControlMapUi_Test::aPmjControlIsRefusedWithNoMoveItHere()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(!m_doc->ioPluginCache()->plugins().isEmpty());
    QVERIFY(iom->setInputPatch(0, m_doc->ioPluginCache()->plugins().at(0)->name(), QString(), 0));
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("PMJ");
    prof->setModel("Black 1");
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    const quint32 ch3 = 32771;
    QCOMPARE(ControlOwners::pmjControlName(ch3), QString("Ch 3"));

    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    cm->handleInput(0, ch3, 127);
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY2(box->isRefusing() && box->text().contains("the PMJ Blackout X1's Ch 3 (PMJ overlay)"),
             qPrintable(box->text()));
    QVERIFY2(box->text().contains("can't be moved"), qPrintable(box->text()));
    QVERIFY(!box->moveButton()->isVisibleTo(&d));
    QVERIFY(box->cancelButton()->isVisibleTo(&d));
    QVERIFY(!ControlOwners::releaseAll(m_doc, box->owners()));
    box->cancelButton()->click();
    QVERIFY(!box->isRefusing());
    QVERIFY(!d.hasControl());
}

/* The encoder bank's learn refuses a trigger's control (and Move It Here
   moves it); a trigger's learn refuses an encoder's. */
void ControlMapUi_Test::theEncoderLearnRefusesAndMoves()
{
    Scene *a = scene("Warm");
    Scene *c = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    EncoderBank *enc = cm->encoderBank();
    EncoderBank::Device dev;
    dev.universe = 0;
    dev.encoders = 16;
    dev.encoderCount = 8;
    enc->setDevice(dev, QStringLiteral("custom"));
    QVERIFY(enc->isEnabled());

    // A trigger on encoder 3's control: refused, naming the encoder.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(c->id()));
        d.show();
        cm->handleInput(0, 18, 127);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box->isRefusing() && box->text().contains("Encoder 3 (encoder bank)"), qPrintable(box->text()));
        // A run: no Move It Here (it would take encoders 3-8 with it), and why.
        QVERIFY(!box->moveButton()->isVisibleTo(&d));
        QVERIFY2(box->text().contains("can't be moved one by one"), qPrintable(box->text()));
        QVERIFY(!ControlOwners::releaseAll(m_doc, box->owners()));
        QCOMPARE(enc->device().encoders, 16);
        QCOMPARE(enc->device().encoderCount, 8);
        QVERIFY(enc->isEnabled());
        d.reject();
    }
    // Every encoder of the run is so, the first too (it would turn the bank off).
    {
        const QList<ControlOwners::Owner> first = ControlOwners::owners(m_doc, 0, 16);
        QCOMPARE(first.count(), 1);
        QVERIFY(!first.first().movable);
        QVERIFY(!ControlOwners::release(m_doc, first.first()));
        QVERIFY(enc->isEnabled());
    }

    cm->setBinding({ 0, 40, ControlMap::function(a->id()), ControlMap::Toggle });
    ControlMapPanel panel(m_doc);
    panel.show();
    QAction *next = panel.findChild<QAction *>("encoderLearnNext");
    QVERIFY(next != nullptr);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderLearnMore", Q_ARG(QAction *, next)));
    QVERIFY(cm->isListening());
    cm->handleInput(0, 40, 127);
    ControlCollisionBox *box = panel.encoderCollision();
    QVERIFY2(box->isRefusing() && box->text().contains("Scene: Warm (Control Map)"), qPrintable(box->text()));
    QCOMPARE(enc->device().bankNext, -1);            // not taken yet
    box->moveButton()->click();
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    QCOMPARE(enc->device().bankNext, 40);
    QVERIFY(!box->isRefusing());
    // The trigger no longer fires; the bank steps on it.
    QSignalSpy fired(cm, &ControlMap::fired);
    QSignalSpy bank(enc, &EncoderBank::bankChanged);
    cm->handleInput(0, 40, 0);
    cm->handleInput(0, 40, 127);
    enc->handleInput(0, 40, 127);
    QCOMPARE(fired.count(), 0);
    QCOMPARE(bank.count(), 1);
}

/* A Virtual Console widget's External Input (auto-detect), a speed master's
   Inputs… and the Grand Master's input refuse a control with another job,
   with Move It Here. */
void ControlMapUi_Test::theInputPickersRefuseAndMove()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    cm->setBinding({ 0, 60, ControlMap::function(a->id()), ControlMap::Toggle });

    // A widget's External Input, auto-detected.
    InputSelectionWidget isw(m_doc);
    QSignalSpy picked(&isw, &InputSelectionWidget::inputValueChanged);
    isw.m_autoDetectInputButton->setChecked(true);
    emit iom->inputValueChanged(0, 60, 127);
    QVERIFY(isw.collisionBox()->isRefusing());
    QVERIFY2(isw.collisionBox()->text().contains("already does Scene: Warm (Control Map). One job per control."),
             qPrintable(isw.collisionBox()->text()));
    QVERIFY(isw.inputSource().isNull());
    QCOMPARE(picked.count(), 0);
    isw.collisionBox()->moveButton()->click();
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    QVERIFY(!isw.inputSource().isNull());
    QCOMPARE(isw.inputSource()->channel(), 60u);
    QCOMPARE(picked.count(), 1);
    isw.m_autoDetectInputButton->setChecked(false);

    // A speed master's input on another master's control.
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setInput(1, SpeedMasters::RateControl, 0, 70);
    InputSelectionWidget tap(m_doc);
    ControlOwners::Owner self;
    self.kind = ControlOwners::SpeedMaster;
    self.index = 0;
    self.part = SpeedMasters::TapControl;
    tap.setListener(self);
    tap.m_autoDetectInputButton->setChecked(true);
    emit iom->inputValueChanged(0, 70, 127);
    QVERIFY2(tap.collisionBox()->isRefusing() && tap.collisionBox()->text().contains("Rate (Speed Masters)"),
             qPrintable(tap.collisionBox()->text()));
    tap.collisionBox()->moveButton()->click();
    QVERIFY(!sm->input(1, SpeedMasters::RateControl, nullptr, nullptr));
    tap.m_autoDetectInputButton->setChecked(false);

    // The Grand Master's input on a trigger's control.
    cm->setBinding({ 0, 61, ControlMap::function(a->id()), ControlMap::Toggle });
    VCPropertiesEditor vcpe(nullptr, VirtualConsole::instance()->properties(), iom);
    QVERIFY(QMetaObject::invokeMethod(&vcpe, "slotGrandMasterInputValueChanged",
                                      Q_ARG(quint32, 0), Q_ARG(quint32, 61)));
    ControlCollisionBox *gm = vcpe.grandMasterCollision();
    QVERIFY2(gm->isRefusing() && gm->text().contains("Scene: Warm"), qPrintable(gm->text()));
    QVERIFY(vcpe.properties().grandMasterInputUniverse() == InputOutputMap::invalidUniverse());
    gm->moveButton()->click();
    QCOMPARE(vcpe.properties().grandMasterInputChannel(), 61u);
    // Taken on OK, not before (the window applies only then).
    QVERIFY(gm->movesOnOk());
    QVERIFY(!cm->isEmpty());
    vcpe.accept();
    QVERIFY(cm->isEmpty());
}

namespace { IOPluginStub *loadStub(Doc *doc); }

/* Branson, build 4910: "worked, got error; however no recommended fix". The
   refusal says what to do in one plain line, and offers the first free
   button on the board as one click: a speed master's Tap auto-detected on
   a control the Rate has takes the free one instead, and the Rate keeps
   its own. The Learn dialog offers the same. */
void ControlMapUi_Test::aRefusalSaysTheFixAndOffersAFreeButton()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY(stub != nullptr);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Fake");
    prof->setModel("Buttons");
    for (quint32 ch : { 60u, 61u, 62u })
    {
        QLCInputChannel *b = new QLCInputChannel();
        b->setType(QLCInputChannel::Button);
        b->setName(QString("Pad %1").arg(ch));
        prof->insertChannel(ch, b);
    }
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(a->id()), ControlMap::Toggle });
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setInput(1, SpeedMasters::RateControl, 0, 61);
    QCOMPARE(ControlOwners::firstFreeButton(m_doc, 0, 61), 62u);

    // His path: a speed master's Tap, auto-detected on the Rate's control.
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    InputSelectionWidget tap(m_doc);
    ControlOwners::Owner self;
    self.kind = ControlOwners::SpeedMaster;
    self.index = 0;
    self.part = SpeedMasters::TapControl;
    tap.setListener(self);
    tap.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tap));
    QSignalSpy picked(&tap, &InputSelectionWidget::inputValueChanged);
    tap.m_autoDetectInputButton->setChecked(true);
    emit iom->inputValueChanged(0, 61, 127);
    tap.m_autoDetectInputButton->setChecked(false);
    ControlCollisionBox *box = tap.collisionBox();
    QVERIFY(box->isRefusing());
    const QString fix = box->recommendation();
    const QString freeName = ControlOwners::controlName(m_doc, 0, 62);
    QVERIFY2(fix.startsWith("Recommended: use another control, a free one on this board: " + freeName),
             qPrintable(fix));
    QVERIFY2(fix.contains("Or Move It Here to take it from"), qPrintable(fix));
    QLabel *fixLabel = box->findChild<QLabel *>("collisionFix");
    QVERIFY(fixLabel != nullptr && fixLabel->isVisible());
    QPushButton *use = box->useFreeButton();
    QVERIFY(use->isVisible());
    QCOMPARE(use->text(), QString("Use %1").arg(freeName));
    QTest::mouseClick(use, Qt::LeftButton);
    QVERIFY(!box->isRefusing());
    QVERIFY(!tap.inputSource().isNull());
    QCOMPARE(tap.inputSource()->channel(), 62u);
    QCOMPARE(picked.count(), 1);
    quint32 u = 0, ch = 0;
    QVERIFY(sm->input(1, SpeedMasters::RateControl, &u, &ch));     // the Rate kept its own
    QCOMPARE(ch, 61u);

    // The Learn dialog: a hit learnt on the trigger's control.
    Scene *b = scene("Cold");
    ControlLearnDialog d(m_doc, ControlMap::function(b->id()));
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    emit iom->inputValueChanged(0, 60, 127);
    QCoreApplication::processEvents();
    ControlCollisionBox *lbox = d.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY(lbox->isRefusing());
    QVERIFY2(lbox->recommendation().startsWith("Recommended:"), qPrintable(lbox->recommendation()));
    if (lbox->freeChannel() != UINT_MAX)
    {
        const quint32 offered = lbox->freeChannel();
        QVERIFY(lbox->useFreeButton()->isVisible());
        QTest::mouseClick(lbox->useFreeButton(), Qt::LeftButton);
        QVERIFY(!lbox->isRefusing());
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), offered);
    }
    d.reject();
}

/* Move It Here inside a window that applies on OK (a widget's Properties,
   the Virtual Console's Properties): the control is taken from the other
   listener on OK, never before -- Cancel leaves both as they were. */
void ControlMapUi_Test::aMoveInAPropertiesWindowWaitsForOk()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    const ControlMap::Target warm = ControlMap::function(a->id());
    cm->setBinding({ 0, 60, warm, ControlMap::Toggle });

    for (const bool ok : { false, true })
    {
        QDialog dlg;
        QVBoxLayout *lay = new QVBoxLayout(&dlg);
        InputSelectionWidget *isw = new InputSelectionWidget(m_doc, &dlg);
        lay->addWidget(isw);
        isw->m_autoDetectInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 60, 127);
        isw->m_autoDetectInputButton->setChecked(false);
        QVERIFY(isw->collisionBox()->isRefusing());
        QVERIFY(isw->collisionBox()->movesOnOk());
        QVERIFY2(isw->collisionBox()->findChild<QLabel *>("collisionNote")->text().contains("when you press OK"),
                 qPrintable(isw->collisionBox()->findChild<QLabel *>("collisionNote")->text()));
        isw->collisionBox()->moveButton()->click();
        QVERIFY(!isw->inputSource().isNull());
        QCOMPARE(isw->inputSource()->channel(), 60u);
        // Not yet: the trigger keeps it until OK.
        QVERIFY2(cm->binding(warm) != nullptr, "Move It Here took the control before OK");
        QCOMPARE(isw->pendingMove().count(), 1);
        if (ok)
            dlg.accept();
        else
            dlg.reject();
        QCOMPARE(cm->binding(warm) == nullptr, ok);
    }

    // The Grand Master's input, Cancel: the trigger keeps its control.
    cm->setBinding({ 0, 61, warm, ControlMap::Toggle });
    {
        VCPropertiesEditor vcpe(nullptr, VirtualConsole::instance()->properties(), iom);
        QVERIFY(QMetaObject::invokeMethod(&vcpe, "slotGrandMasterInputValueChanged",
                                          Q_ARG(quint32, 0), Q_ARG(quint32, 61)));
        QVERIFY(vcpe.grandMasterCollision()->isRefusing());
        vcpe.grandMasterCollision()->moveButton()->click();
        QCOMPARE(vcpe.grandMasterPendingMove().count(), 1);
        vcpe.reject();
    }
    QVERIFY(cm->binding(warm) != nullptr && cm->binding(warm)->channel == 61u);
}

/* The emergency stop: nothing takes its control (no Move It Here), and its
   own Learn takes a control from anything else, with Move It Here. */
void ControlMapUi_Test::theStopIsNeverTakenButCanTake()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    VCButton *btn = vcButtonOn(m_doc, 88, "Blackout");
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::StartOnly });

    // A widget's input on the stop's control: refused, no Move It Here.
    InputSelectionWidget isw(m_doc);
    isw.m_autoDetectInputButton->setChecked(true);
    emit iom->inputValueChanged(0, 9, 127);
    QVERIFY2(isw.collisionBox()->isRefusing()
             && isw.collisionBox()->text().contains("the emergency stop (Control Map)"),
             qPrintable(isw.collisionBox()->text()));
    QVERIFY(!isw.collisionBox()->moveButton()->isVisibleTo(&isw));
    QVERIFY(!ControlOwners::releaseAll(m_doc, isw.collisionBox()->owners()));
    QVERIFY(isw.inputSource().isNull());
    isw.m_autoDetectInputButton->setChecked(false);

    // A trigger's learn never hears it: the stop acts first, learning or not.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        cm->handleInput(0, 9, 0);
        cm->handleInput(0, 9, 127);
        QVERIFY(!d.hasControl());
        d.reject();
    }
    QVERIFY(cm->binding(ControlMap::emergencyStop())->channel == 9u);

    // The stop's own learn on the button's control: Move It Here takes it.
    cm->removeBinding(ControlMap::emergencyStop());
    ControlLearnDialog d(m_doc, ControlMap::emergencyStop());
    d.show();
    cm->handleInput(0, 88, 127);
    cm->handleInput(0, 88, 0);
    cm->handleInput(0, 88, 127);
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY2(box->isRefusing() && box->text().contains("Button \"Blackout\""), qPrintable(box->text()));
    QVERIFY(box->moveButton()->isVisibleTo(&d));
    box->moveButton()->click();
    QVERIFY(btn->inputSource(0).isNull());
    const ControlMap::Binding *stop = cm->binding(ControlMap::emergencyStop());
    QVERIFY(stop != nullptr && stop->channel == 88u);
}

/* A show that already has two jobs on a control (saved before the refusal)
   loads as it is, and the hub's Who has it now lists it, with the fix. */
void ControlMapUi_Test::theHubListsControlsWithTwoJobs()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    VCButton *btn = vcButtonOn(m_doc, 60, "House lights");
    // As a show loads it: no Learn, so nothing refused.
    QByteArray xml = QByteArrayLiteral("<ControlMap><Trigger Universe=\"0\" Channel=\"60\" Target=\"Function\" ID=\"")
            + QByteArray::number(a->id()) + QByteArrayLiteral("\" Mode=\"Toggle\"/></ControlMap>");
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 1);
    QVERIFY(btn->checkInputSource(0, 60, 127, nullptr));

    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    hub->refresh();
    const QString text = hub->status("collisions");
    QVERIFY2(text.contains("Scene: Warm (Control Map)") && text.contains("Button \"House lights\" (Virtual Console)"),
             qPrintable(text));
    QVERIFY2(text.contains("Move It Here") && text.contains("Control Map table ▸ Remove")
             && text.contains("External Input"), qPrintable(text));
    QVERIFY2(hub->summary().contains("1 control with two jobs"), qPrintable(hub->summary()));
    QVERIFY(!hub->findChild<QLabel *>("surfaceCollisionsStatus")->isHidden());
    QCOMPARE(ControlOwners::collisions(m_doc).count(), 1);
    QVERIFY(ControlOwners::collisions(m_doc).first().owners.first().place == ControlMap::everywhere());

    // Fixed (the trigger removed): one job again.
    cm->removeBinding(ControlMap::function(a->id()));
    QCOMPARE(hub->status("collisions"), QString("Every control has one job"));
    QVERIFY(hub->findChild<QLabel *>("surfaceCollisionsStatus")->isHidden());
}

/* With QLC_SHOT_DIR: the refusal in the Learn dialog (movable and fixed)
   and the hub's Who has it now row, at three sizes (UX review). */
void ControlMapUi_Test::collisionShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    Scene *a = scene("Warm wash");
    ControlMap *cm = m_doc->controlMap();
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 60, "House lights");
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        cm->handleInput(0, 60, 127);
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("collision-learn.png")));
        d.reject();
    }
    // A widget's External Input on the stop's control: refused, no Move It Here.
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::StartOnly });
    {
        QDialog d;
        QVBoxLayout *lay = new QVBoxLayout(&d);
        InputSelectionWidget *isw = new InputSelectionWidget(m_doc, &d);
        lay->addWidget(isw);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        isw->m_autoDetectInputButton->setChecked(true);
        emit m_doc->inputOutputMap()->inputValueChanged(0, 9, 127);
        isw->m_autoDetectInputButton->setChecked(false);
        QVERIFY(isw->collisionBox()->isRefusing());
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("collision-input-stop.png")));
    }
    // ... on a trigger's control, in a window with OK: taken on OK, said.
    cm->setBinding({ 0, 61, ControlMap::function(a->id()), ControlMap::Toggle });
    {
        QDialog d;
        QVBoxLayout *lay = new QVBoxLayout(&d);
        InputSelectionWidget *isw = new InputSelectionWidget(m_doc, &d);
        lay->addWidget(isw);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        isw->m_autoDetectInputButton->setChecked(true);
        emit m_doc->inputOutputMap()->inputValueChanged(0, 61, 127);
        isw->m_autoDetectInputButton->setChecked(false);
        QVERIFY(isw->collisionBox()->isRefusing());
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("collision-input-onok.png")));
    }
    cm->removeBinding(ControlMap::function(a->id()));
    // An encoder of the bank's run: refused with no Move It Here, and why.
    {
        EncoderBank::Device dev;
        dev.universe = 0;
        dev.encoders = 16;
        dev.encoderCount = 8;
        cm->encoderBank()->setDevice(dev, QStringLiteral("custom"));
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        cm->handleInput(0, 18, 127);
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("collision-learn-encoder.png")));
        d.reject();
        cm->encoderBank()->setEnabled(false);
    }
    // A show that has two jobs on one control: the hub lists it.
    cm->setBinding({ 0, 60, ControlMap::function(a->id()), ControlMap::Toggle });
    InputOutputManager mgr(nullptr, m_doc);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlPage();
        mgr.findChild<ConnectionsTree *>()->selectShowControlRow(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(dir.absoluteFilePath(QString("collision-hub-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
}

/****************************************************************************
 * Places for triggers (CONTROL_SCOPES.md §8 phase 3, board Q295, Q296, Q303)
 ****************************************************************************/

namespace
{
/** A production with a cue list of two cues; @a cues: their ids. */
quint32 placesShow(Doc *doc, QList<quint32> *cues, quint32 *prod = nullptr)
{
    ShowTreeController *st = doc->showTree();
    const quint32 p = st->addProduction("Show");
    const quint32 list = st->addCueList(p, "Act 1");
    *cues << st->addCue(list, -1, "Top") << st->addCue(list, 0, "Chorus");
    if (prod != nullptr)
        *prod = p;
    return list;
}

/** Opens a context menu (@a open), chooses Assign to Control… on it and returns
 *  the place its dialog offers first (Works), and its text. */
ControlMap::Place placeLearnOffers(const std::function<void()> &open, QString *text, bool *seen,
                                   QStringList *items = nullptr)
{
    ControlMap::Place place;
    *seen = false;
    QTimer dialogWatch;
    dialogWatch.setInterval(10);
    QObject::connect(&dialogWatch, &QTimer::timeout, [&]() {
        ControlLearnDialog *d = qobject_cast<ControlLearnDialog *>(QApplication::activeModalWidget());
        if (d == nullptr)
            return;
        dialogWatch.stop();
        place = d->place();
        QComboBox *works = d->findChild<QComboBox *>("learnPlace");
        *text = works->currentText();
        if (items != nullptr)
            for (int i = 0; i < works->count(); ++i)
                *items << works->itemText(i);
        *seen = true;
        d->reject();
    });
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        for (QAction *a : menu->actions())
            if (a->objectName() == QLatin1String("assignToControl"))
            {
                dialogWatch.start();
                a->trigger();
                break;
            }
        menu->close();
    });
    driver.start();
    open();
    return place;
}
}

/* Learn Trigger… offers the place (Works): where it was learned by default,
   the places around it, and everywhere -- the old behaviour, kept. */
void ControlMapUi_Test::theLearnDialogOffersThePlace()
{
    QList<quint32> cues;
    quint32 prod = 0;
    const quint32 list = placesShow(m_doc, &cues, &prod);
    ControlMap *cm = m_doc->controlMap();
    {
        ControlLearnDialog d(m_doc, ControlMap::cue(cues.at(0)), nullptr, ControlMap::inCue(cues.at(0)));
        QComboBox *works = d.findChild<QComboBox *>("learnPlace");
        QVERIFY(works != nullptr && works->isEnabled());
        // A jump to a cue: everywhere by default (it brings the cue live),
        // the cue offered.
        QVERIFY(d.place() == ControlMap::everywhere());
        d.setPlace(ControlMap::inCue(cues.at(0)));
        QVERIFY(d.place() == ControlMap::inCue(cues.at(0)));
        // The cue, its list, its production, everywhere.
        QCOMPARE(works->count(), 4);
        QVERIFY2(works->itemText(0).startsWith("In cue "), qPrintable(works->itemText(0)));
        QCOMPARE(works->itemText(1), QString("In cue list Act 1"));
        QCOMPARE(works->itemText(2), QString("In production Show"));
        QCOMPARE(works->itemText(3), QString("Everywhere"));
        QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));
        QVERIFY2(d.findChild<QLabel *>("learnPlaceNote")->text().contains("in cue"),
                 qPrintable(d.findChild<QLabel *>("learnPlaceNote")->text()));
        d.accept();
    }
    QVERIFY(cm->binding(ControlMap::cue(cues.at(0)))->place == ControlMap::inCue(cues.at(0)));
    // A list: the list, its production, everywhere; another place chosen is kept.
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(list), nullptr, ControlMap::inList(list));
        QCOMPARE(d.findChild<QComboBox *>("learnPlace")->count(), 3);
        d.setPlace(ControlMap::inProduction(prod));
        QVERIFY(d.learnKey(Qt::Key_F7, Qt::NoModifier));
        d.accept();
    }
    QVERIFY(cm->binding(ControlMap::cueList(list))->place == ControlMap::inProduction(prod));
    // Learned with no place (a scene from Build): everywhere, as before places.
    Scene *a = scene("Warm");
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        QVERIFY(d.place() == ControlMap::everywhere());
        QVERIFY(d.learnKey(Qt::Key_F8, Qt::NoModifier));
        d.accept();
    }
    QVERIFY(cm->binding(ControlMap::function(a->id()))->place == ControlMap::everywhere());
    // The emergency stop: everywhere, and nothing else to choose.
    {
        ControlLearnDialog d(m_doc, ControlMap::emergencyStop());
        QVERIFY(!d.findChild<QComboBox *>("learnPlace")->isEnabled());
        QVERIFY(d.place() == ControlMap::everywhere());
    }
    // The menu says where a learned one works.
    QWidget owner;
    QMenu m;
    QAction *act = ControlLearnDialog::addTo(&m, m_doc, ControlMap::cue(cues.at(0)), &owner);
    QVERIFY2(act->text().contains("· in cue"), qPrintable(act->text()));
}

/* Right-click ▸ Learn Trigger… in the Show Tree: the place is where you
   right-clicked -- the cue, the list, the hit's own place. */
void ControlMapUi_Test::theShowTreeLearnsWhereYouRightClicked()
{
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Stab");
    QVERIFY(hit != ShowTree::invalidId());

    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QStringList items;
    auto offered = [&view, &items](quint32 id, QString *text) {
        bool seen = false;
        items.clear();
        if (!view.selectNode(id))
            return ControlMap::Place{ ControlMap::Everywhere, 0, QString(), QString() };
        QTreeWidgetItem *item = view.tree()->currentItem();
        view.tree()->scrollToItem(item);
        const QPoint pos = view.tree()->visualItemRect(item).center();
        const ControlMap::Place p = placeLearnOffers([&]() {
            QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, pos));
        }, text, &seen, &items);
        return seen ? p : ControlMap::Place{ ControlMap::ListPlace, 0, QString(), QString() };
    };
    QString text;
    // A GO on a list or a jump to a cue brings that place live: everywhere
    // by default (its own place would arm it only once it is already live),
    // the place right-clicked offered.
    QVERIFY(offered(list, &text) == ControlMap::everywhere());
    QCOMPARE(text, QString("Everywhere"));
    QVERIFY2(items.contains("In cue list Act 1"), qPrintable(items.join(" | ")));
    QVERIFY(offered(cues.at(0), &text) == ControlMap::everywhere());
    QVERIFY2(items.contains("In cue list Act 1") && items.first().startsWith("In cue "),
             qPrintable(items.join(" | ")));
    // A hit works at its own place, and is offered nothing wider: there it
    // could not fire, and would hold the control dark.
    QVERIFY(offered(hit, &text) == ControlMap::inCue(cues.at(1)));
    QVERIFY2(!items.contains("Everywhere") && !items.contains("In cue list Act 1"), qPrintable(items.join(" | ")));
}

/* A GO learned from a cue list's or a cue's right-click, its Works left as
   it was, fires in Operate: it starts a list that isn't running and jumps to
   a cue that isn't live (learned at its own place it never could). */
void ControlMapUi_Test::aGoLearnedFromTheTreeFiresInOperate()
{
    QList<quint32> cues;
    quint32 prod = 0;
    placesShow(m_doc, &cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 last = st->addCue(encore, -1, "Bows");
    QVERIFY(last != ShowTree::invalidId());
    ControlMap *cm = m_doc->controlMap();
    const quint32 f9 = ControlMap::keyChannel(Qt::Key_F9, Qt::NoModifier);
    const quint32 f10 = ControlMap::keyChannel(Qt::Key_F10, Qt::NoModifier);
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(encore), nullptr, ControlMap::inList(encore));
        QVERIFY(d.learnKey(Qt::Key_F9, Qt::NoModifier));
        d.accept();
    }
    {
        ControlLearnDialog d(m_doc, ControlMap::cue(cues.at(1)), nullptr, ControlMap::inCue(cues.at(1)));
        QVERIFY(d.learnKey(Qt::Key_F10, Qt::NoModifier));
        d.accept();
    }
    QVERIFY(cm->binding(ControlMap::cueList(encore)) != nullptr);
    QVERIFY(cm->binding(ControlMap::cue(cues.at(1))) != nullptr);
    m_doc->setMode(Doc::Operate);
    // Nothing running, Encore not the main list, cue 2 not live: armed all the same.
    QCOMPARE(cm->armedOn(ControlMap::KeyboardUniverse, f9).count(), 1);
    QCOMPARE(cm->armedOn(ControlMap::KeyboardUniverse, f10).count(), 1);
    m_doc->setMode(Doc::Design);
}

/* Q296: a trigger at another place shares the control, and Learn says which
   one has it where. Only the same place is refused -- and a button may Step
   Through Them there (Q303). */
void ControlMapUi_Test::onlyTheSamePlaceIsRefused()
{
    QList<quint32> cues;
    placesShow(m_doc, &cues);
    Scene *warm = scene("Warm");
    Scene *strobe = scene("Strobe");
    Scene *cool = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle });
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()), nullptr, ControlMap::inCue(cues.at(1)));
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY2(!box->isRefusing(), qPrintable(box->text()));
        const QString note = d.findChild<QLabel *>("learnPlaceNote")->text();
        QVERIFY2(note.contains("Scene: Warm everywhere, except Scene: Strobe in cue"), qPrintable(note));
        // Everywhere instead: the same place as Warm, so refused.
        d.setPlace(ControlMap::everywhere());
        QVERIFY(box->isRefusing());
        QVERIFY2(box->text().contains("Warm"), qPrintable(box->text()));
        d.setPlace(ControlMap::inCue(cues.at(1)));
        QVERIFY(!box->isRefusing());
        d.accept();
    }
    QCOMPARE(cm->bindingsOn(ControlMap::KeyboardUniverse, f6).count(), 2);
    // A third, everywhere: refused (Warm is there), with Step Through Them.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(cool->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY(box->isRefusing());
        QVERIFY2(!box->text().contains("Strobe"), qPrintable(box->text()));    // another place: not in the way
        // The key by its name (not its low bits, "Key · 5").
        QVERIFY2(box->text().startsWith("Key · F6 already does Scene: Cool") == false
                 && box->text().startsWith("Key · F6 already does Scene: Warm"), qPrintable(box->text()));
        QVERIFY(box->offersStepThrough());
        QVERIFY(box->stepButton()->isVisible());
        QCOMPARE(box->stepButton()->text(), QString("Step Through Them"));
        QTest::mouseClick(box->stepButton(), Qt::LeftButton);
    }
    QCOMPARE(cm->bindingsOn(ControlMap::KeyboardUniverse, f6).count(), 3);
    QCOMPARE(cm->armedOn(ControlMap::KeyboardUniverse, f6).count(), 2);     // Warm and Cool step
    // Stepped through by choice: not "two jobs on one control" in the hub.
    QVERIFY(ControlOwners::collisions(m_doc).isEmpty());
    // Another listener is refused whatever the place: one job per control.
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 60, "House lights");
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()), nullptr, ControlMap::inCue(cues.at(0)));
        cm->handleInput(0, 60, 127);
        QCoreApplication::processEvents();
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY(box->isRefusing());
        QVERIFY(!box->offersStepThrough());
        cm->handleInput(0, 60, 0);
    }
}

/* Q423 A: a show list's GO is never shadowed. Learn refuses a narrower
   trigger on its control, naming the GO, with no Move It Here and no Step
   Through Them; learning the GO over a narrower trigger says why too. */
void ControlMapUi_Test::aNarrowerTriggerOnAGoIsRefused()
{
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::cueList(list), ControlMap::Toggle });
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()), nullptr, ControlMap::inCue(cues.at(1)));
        d.show();
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY2(box->isRefusing(), "a narrower trigger was let onto a list's GO");
        QVERIFY2(box->text().contains("GO of Act 1 everywhere") && box->text().contains("A control that GOes"),
                 qPrintable(box->text()));
        QVERIFY(!box->moveButton()->isVisibleTo(&d));
        QVERIFY(!box->offersStepThrough());
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        d.accept();                                         // refused: nothing bound
    }
    QVERIFY(cm->binding(ControlMap::function(strobe->id())) == nullptr);
    // A wider trigger on another key, then that list's GO learned on it everywhere: the same rule, said.
    const quint32 f7 = ControlMap::keyChannel(Qt::Key_F7, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f7, ControlMap::function(strobe->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    cm->removeBinding(ControlMap::cueList(list));
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(list), nullptr, ControlMap::inList(list));
        d.show();
        QVERIFY(d.learnKey(Qt::Key_F7, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY(box->isRefusing());
        QVERIFY2(box->text().contains("Strobe") && box->text().contains("A control that GOes"), qPrintable(box->text()));
        QVERIFY(!box->offersStepThrough());
        d.reject();
    }
    // The same place as the GO: refused too, and never Step Through Them (a GO shares its key with nothing).
    const quint32 f8 = ControlMap::keyChannel(Qt::Key_F8, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f8, ControlMap::cueListBack(list), ControlMap::Toggle });
    Scene *wash = scene("Wash");
    {
        ControlLearnDialog d(m_doc, ControlMap::function(wash->id()));
        d.show();
        QVERIFY(d.learnKey(Qt::Key_F8, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY(box->isRefusing());
        QVERIFY2(!box->offersStepThrough(), "Step Through Them offered with a list's Back");
        d.reject();
    }
    // Another list's cue on the GO's key: the two lists can run together, so it would take presses from the GO.
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(list, &prod);
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 bows = st->addCue(encore, -1, "Bows");
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::cueList(list), ControlMap::Toggle });
    {
        ControlLearnDialog d(m_doc, ControlMap::function(wash->id()), nullptr, ControlMap::inCue(bows));
        d.show();
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY2(box->isRefusing() && box->text().contains("GO of Act 1"), qPrintable(box->text()));
        QVERIFY(!box->moveButton()->isVisibleTo(&d));
        d.reject();
    }
    cm->removeBinding(ControlMap::cueList(list));
    cm->removeBinding(ControlMap::cueListBack(list));
    // A file that has both: kept, the hub's Who has it now says so.
    cm->setBinding({ ControlMap::KeyboardUniverse, f7, ControlMap::cueList(list), ControlMap::Toggle });
    QCOMPARE(cm->bindingsOn(ControlMap::KeyboardUniverse, f7).count(), 2);
    const QList<ControlOwners::Collision> all = ControlOwners::collisions(m_doc);
    QCOMPARE(all.count(), 1);
    const QString text = ControlOwners::collisionText(m_doc, all.first());
    QVERIFY2(text.contains("Strobe") && text.contains("kept but never fires") && text.contains("GO of Act 1"),
             qPrintable(text));
}

/* A4: a board's Shift key and the keys of its stop chord are owners that
   can't be moved: Assign to Control… refuses them, saying why (a hit on
   Shift fired each time the operator reached for Shift+STOP). */
void ControlMapUi_Test::shiftAndChordKeysAreRefused()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(!m_doc->ioPluginCache()->plugins().isEmpty());
    QVERIFY(iom->setInputPatch(0, m_doc->ioPluginCache()->plugins().at(0)->name(), QString(), 0));
    QLCInputProfile *apc = new QLCInputProfile();
    apc->setManufacturer("Akai");
    apc->setModel("APC40 mkII");
    QVERIFY(iom->addProfile(apc));
    QVERIFY(iom->setInputProfile(0, apc->name()));
    const quint32 shift = 226;      // the APC40 mkII's Shift (its layout's)
    QCOMPARE(cm->shiftChannelOf(0), shift);
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        cm->handleInput(0, shift, 127);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box->isRefusing() && box->text().contains("APC40 mkII's Shift"), qPrintable(box->text()));
        QVERIFY2(box->text().contains("Pick another key"), qPrintable(box->text()));
        QVERIFY(!box->moveButton()->isVisibleTo(&d));
        QVERIFY(!box->offersStepThrough());
        cm->handleInput(0, shift, 0);
        // Another key of the board is free.
        cm->handleInput(0, 200, 127);
        QVERIFY2(!box->isRefusing(), qPrintable(box->text()));
        cm->handleInput(0, 200, 0);
        d.reject();
    }
    // The emergency stop can't take it either.
    QList<ControlOwners::Owner> owners = ControlOwners::owners(m_doc, 0, shift);
    QCOMPARE(owners.count(), 1);
    QCOMPARE(owners.first().kind, ControlOwners::Shift);
    ControlOwners::Owner stop;
    stop.kind = ControlOwners::EmergencyStop;
    stop.target = ControlMap::emergencyStop();
    QVERIFY(ControlOwners::collides(stop, owners.first()));
    QVERIFY(!ControlOwners::canMove(owners));

    // The MaizeDMX's stop chord (X10 + X9): both keys are the stop's.
    QLCInputProfile *maize = new QLCInputProfile();
    maize->setManufacturer("MaizeDMX");
    maize->setModel("Playback Controller");
    QVERIFY(iom->addProfile(maize));
    QVERIFY(iom->setInputProfile(0, maize->name()));
    for (const quint32 key : { 172u, 157u })
    {
        owners = ControlOwners::owners(m_doc, 0, key);
        QCOMPARE(owners.count(), 1);
        QCOMPARE(owners.first().kind, ControlOwners::StopChord);
        QVERIFY2(owners.first().thing.contains("X10 + X9"), qPrintable(owners.first().thing));
        ControlOwners::Owner self;
        self.kind = ControlOwners::Trigger;
        self.target = ControlMap::function(a->id());
        QVERIFY(!ControlOwners::others(m_doc, 0, key, self).isEmpty());
    }
    // A key of the board that is in no chord: free.
    QVERIFY(ControlOwners::owners(m_doc, 0, 128).isEmpty());
}

/* Q422: a cue of a song offers the song in Works, between the cue and its
   list; chosen, the trigger works in that song. */
void ControlMapUi_Test::aSongIsOfferedFromACueOfASong()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 c1 = st->addCue(list, -1, "Top");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    for (const QPair<quint32, QString> &n : { qMakePair(c1, QString("1.0.1")), qMakePair(c2, QString("2.0.1")) })
    {
        ShowTree::Cue c = *st->cue(n.first);
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    Scene *stab = scene("Stab");
    ControlMap *cm = m_doc->controlMap();
    {
        ControlLearnDialog d(m_doc, ControlMap::function(stab->id()), nullptr, ControlMap::inCue(c2));
        QComboBox *works = d.findChild<QComboBox *>("learnPlace");
        QStringList items;
        for (int i = 0; i < works->count(); ++i)
            items << works->itemText(i);
        QCOMPARE(items.count(), 5);
        QVERIFY2(items.at(0).startsWith("In cue 2.0.1"), qPrintable(items.join(" | ")));
        QCOMPARE(items.at(1), QString("In song 2"));
        QCOMPARE(items.at(2), QString("In cue list Act 1"));
        d.setPlace(ControlMap::inSong(list, "2"));
        QCOMPARE(d.place(), ControlMap::inSong(list, "2"));
        QVERIFY(d.learnKey(Qt::Key_F5, Qt::NoModifier));
        QVERIFY2(d.findChild<QLabel *>("learnPlaceNote")->text().contains("in song 2"),
                 qPrintable(d.findChild<QLabel *>("learnPlaceNote")->text()));
        d.accept();
    }
    QCOMPARE(cm->binding(ControlMap::function(stab->id()))->place, ControlMap::inSong(list, "2"));
    // The table's Works offers it too, and moves it.
    ControlMapPanel panel(m_doc);
    QComboBox *place = qobject_cast<QComboBox *>(panel.table()->cellWidget(0, 2));
    QVERIFY(place != nullptr);
    QCOMPARE(place->currentText(), QString("In song 2"));
    const int listAt = place->findText("In cue list Act 1");
    QVERIFY(listAt >= 0);
    place->setCurrentIndex(listAt);
    emit place->activated(listAt);
    QCOMPARE(cm->binding(ControlMap::function(stab->id()))->place, ControlMap::inList(list));
}

/* Q422 B: a hit dropped on a song's section row lives in that song; its
   page says when it fires; + Hit with the row selected makes one there. */
void ControlMapUi_Test::aHitDroppedOnASongLivesInIt()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 c1 = st->addCue(list, -1, "Top");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    for (const QPair<quint32, QString> &n : { qMakePair(c1, QString("1.0.1")), qMakePair(c2, QString("2.0.1")) })
    {
        ShowTree::Cue c = *st->cue(n.first);
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    const quint32 hit = st->addHit(ShowTree::HitScope::Production, prod, "Stab");
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    auto songRow = [&view](const QString &key) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode
                && (*it)->data(0, ShowTreeView::SectionRole).toString() == key)
                return *it;
        return nullptr;
    };
    QVERIFY(songRow("2") != nullptr);
    QString hint;
    QVERIFY(view.dropHitsAt({ hit }, songRow("2"), false, false, &hint));
    QVERIFY2(hint.contains("song"), qPrintable(hint));
    QVERIFY(view.dropHitsAt({ hit }, songRow("2"), false, true, &hint));
    QString key;
    quint32 of = 0;
    QCOMPARE(st->hitScope(hit, &of, &key), ShowTree::HitScope::Section);
    QCOMPARE(of, list);
    QCOMPARE(key, QString("2"));
    // Its row is under the song's; its page says when it fires.
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QVERIFY(view.selectNode(hit));
    QTreeWidgetItem *at = view.tree()->currentItem();
    QVERIFY(at != nullptr && at->parent() != nullptr && at->parent()->parent() == songRow("2"));
    QLabel *when = view.findChild<QLabel *>("stHitWhen");
    QVERIFY2(when->text().contains("in song 2"), qPrintable(when->text()));
    // + Hit with the song's row selected: a hit in that song.
    view.tree()->setCurrentItem(songRow("1"));
    const quint32 made = view.newHit();
    QVERIFY(made != ShowTree::invalidId());
    QCOMPARE(st->hitScope(made, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("1"));
}

/* A hit's page has the right-click's Assign to Control… as a button (the
   same dialog, on ControlMap::hit(id)), and says that Sub GO fires it while
   its cue is live; the cue's page says Sub GO fires the hit. */
void ControlMapUi_Test::aHitsPageLearnsAndSaysSubGo()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 cue = st->addCue(list, -1, "Solo Start");
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cue, "Vocal");
    QVERIFY(hit != ShowTree::invalidId());
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();

    QVERIFY(view.selectNode(cue));
    QCoreApplication::processEvents();
    QLabel *subGo = view.findChild<QLabel *>("stCueSubGo");
    QVERIFY(subGo != nullptr);
    QCOMPARE(subGo->text(), QString("Sub GO: fires hit H1 Vocal"));
    QToolButton *learn = view.findChild<QToolButton *>("stHitLearn");
    QVERIFY(learn != nullptr);
    QVERIFY2(!learn->isVisibleTo(&view), "a cue's page shows the hit's Learn");

    QVERIFY(view.selectNode(hit));
    QCoreApplication::processEvents();
    QVERIFY2(subGo->text().startsWith("Sub GO fires this while cue "), qPrintable(subGo->text()));
    QVERIFY(learn->isVisibleTo(&view));
    QCOMPARE(learn->text(), QString("Assign to Control…"));
    bool opened = false;
    ControlMap::Target seen;
    QTimer::singleShot(0, this, [&]() {
        if (auto *d = qobject_cast<ControlLearnDialog *>(QApplication::activeModalWidget()))
        {
            opened = true;
            seen = d->target();
            d->reject();
        }
    });
    learn->click();
    QVERIFY2(opened, "the hit page's button opened no Learn dialog");
    QVERIFY(seen == ControlMap::hit(hit));

    // Assigned: it says so, as the right-click does.
    m_doc->controlMap()->setBinding({ 0, 60, ControlMap::hit(hit), ControlMap::Toggle });
    QVERIFY(view.selectNode(cue));
    QVERIFY(view.selectNode(hit));
    QCoreApplication::processEvents();
    QVERIFY2(learn->text().startsWith("Trigger: "), qPrintable(learn->text()));
}

/* The cue page's Sub GO row ticks the cue's hits: unticking one is a
   tree step (undo ticks it back), the line says what Sub GO fires, none
   ticked says so; the hit's page says Sub GO skips it. */
void ControlMapUi_Test::subGoHitTicksOnTheCuePage()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 cue = st->addCue(list, -1, "Chorus");
    const quint32 ooh = st->addHit(ShowTree::HitScope::Cue, cue, "Ooh");
    const quint32 aah = st->addHit(ShowTree::HitScope::Cue, cue, "Aah");
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();

    QVERIFY(view.selectNode(cue));
    // Sub GO's row is behind More Cue Settings at Standard (the depth plan, D1).
    view.setCueMoreOpen(true);
    auto closeMore = qScopeGuard([&view]() { view.setCueMoreOpen(false); });
    QCoreApplication::processEvents();
    QLabel *line = view.findChild<QLabel *>("stCueSubGo");
    QListWidget *ticks = view.findChild<QListWidget *>("stCueSubGoHits");
    QVERIFY(line != nullptr && ticks != nullptr);
    QVERIFY(ticks->isVisibleTo(&view));
    QCOMPARE(ticks->count(), 2);
    QCOMPARE(ticks->item(0)->text(), QString("H1 Ooh"));
    QCOMPARE(ticks->item(1)->text(), QString("H2 Aah"));
    QCOMPARE(ticks->item(0)->checkState(), Qt::Checked);
    QCOMPARE(ticks->item(1)->checkState(), Qt::Checked);
    QCOMPARE(line->text(), QString("Sub GO: fires H1 Ooh, H2 Aah in turn"));
    // The line sits on its label's line at every size, the ticks right
    // under it: the row never takes the form's spare height (UX-34).
    {
        QWidget *row = view.findChild<QWidget *>("stCueSubGoRow");
        QVERIFY(row != nullptr);
        QFormLayout *form = nullptr;
        for (QWidget *w = row->parentWidget(); w != nullptr && form == nullptr; w = w->parentWidget())
            form = qobject_cast<QFormLayout *>(w->layout());
        QVERIFY(form != nullptr);
        QWidget *label = form->labelForField(row);
        QVERIFY(label != nullptr);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            view.resize(sz);
            QCoreApplication::processEvents();
            const int labelTop = label->mapTo(&view, QPoint(0, 0)).y();
            const int lineTop = line->mapTo(&view, QPoint(0, 0)).y();
            const int lineBottom = lineTop + line->height();
            const int ticksTop = ticks->mapTo(&view, QPoint(0, 0)).y();
            QVERIFY2(qAbs(lineTop - labelTop) <= 6,
                     qPrintable(QString("at %1x%2 the line is at %3, its label at %4")
                                .arg(sz.width()).arg(sz.height()).arg(lineTop).arg(labelTop)));
            QVERIFY2(ticksTop - lineBottom <= 12,
                     qPrintable(QString("at %1x%2 the ticks start %3 px under the line")
                                .arg(sz.width()).arg(sz.height()).arg(ticksTop - lineBottom)));
        }
        view.resize(900, 700);
        QCoreApplication::processEvents();
    }

    // Untick Aah: saved on the hit, the line follows (the page is rebuilt).
    ticks->item(1)->setCheckState(Qt::Unchecked);
    QTRY_VERIFY(!st->isHitOnSubGo(aah));
    QVERIFY(st->isHitOnSubGo(ooh));
    QTRY_COMPARE(line->text(), QString("Sub GO: fires hit H1 Ooh"));
    QCOMPARE(ticks->item(1)->checkState(), Qt::Unchecked);

    // Undo: ticked again, on the page too.
    QVERIFY(st->undo());
    QCoreApplication::processEvents();
    QVERIFY(st->isHitOnSubGo(aah));
    QTRY_COMPARE(ticks->item(1)->checkState(), Qt::Checked);
    QCOMPARE(line->text(), QString("Sub GO: fires H1 Ooh, H2 Aah in turn"));

    // None ticked: said, not a blank row.
    ticks->item(0)->setCheckState(Qt::Unchecked);
    QTRY_VERIFY(!st->isHitOnSubGo(ooh));
    ticks->item(1)->setCheckState(Qt::Unchecked);
    QTRY_VERIFY(!st->isHitOnSubGo(aah));
    QTRY_COMPARE(line->text(), QString("Sub GO: no hits chosen, it does nothing here"));
    QVERIFY(line->isVisibleTo(&view));

    // The hit's page: Sub GO skips it; no ticks there.
    QVERIFY(view.selectNode(aah));
    QCoreApplication::processEvents();
    QVERIFY2(line->text().startsWith("Sub GO skips this on cue "), qPrintable(line->text()));
    QVERIFY(!ticks->isVisibleTo(&view));
}

/* With QLC_SHOT_DIR: the cue page's Sub GO row (its hits, Aah unticked),
   a hit's page, a cue with none chosen and one with seven hits (the ticks
   scroll), at three sizes, light and dark (UX review). */
void ControlMapUi_Test::subGoPageShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    st->addCue(list, -1, "Opening");
    const quint32 cue = st->addCue(list, -1, "Chorus");
    const quint32 none = st->addCue(list, -1, "Bridge");
    const quint32 many = st->addCue(list, -1, "Finale");
    st->addHit(ShowTree::HitScope::Cue, cue, "Ooh");
    const quint32 aah = st->addHit(ShowTree::HitScope::Cue, cue, "Aah");
    st->addHit(ShowTree::HitScope::Cue, cue, "Blinder");
    QVERIFY(st->setHitsOnSubGo({ aah }, false));
    // None chosen: both of the Bridge's hits unticked.
    QVERIFY(st->setHitsOnSubGo({ st->addHit(ShowTree::HitScope::Cue, none, "Stab"),
                                 st->addHit(ShowTree::HitScope::Cue, none, "Sting") }, false));
    // More than five: the ticks scroll.
    for (const char *n : { "Pop 1", "Pop 2", "Pop 3", "Pop 4", "Pop 5", "Pop 6", "Confetti" })
        st->addHit(ShowTree::HitScope::Cue, many, n);
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    const QPalette was = QApplication::palette();
    auto back = qScopeGuard([was]() { QApplication::setPalette(was); });
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    const QList<QPair<quint32, QString>> pages = { { cue, QStringLiteral("cue") }, { aah, QStringLiteral("hit") },
                                                   { none, QStringLiteral("none") }, { many, QStringLiteral("many") } };
    for (const QString &theme : { QStringLiteral("light"), QStringLiteral("dark") })
    {
        QApplication::setPalette(theme == QLatin1String("dark") ? App::themePalette(App::ThemeVSCodeDark, was) : was);
        for (const auto &page : pages)
        {
            QVERIFY(view.selectNode(page.first));
            for (const QSize &sz : sizes)
            {
                view.resize(sz);
                QCoreApplication::processEvents();
                // The Sub GO row in sight (the page scrolls at the smaller sizes).
                if (QWidget *row = view.findChild<QWidget *>("stCueSubGoRow"))
                    for (QScrollArea *sa : view.findChildren<QScrollArea *>())
                        if (sa->isAncestorOf(row) && sa->isVisible())
                            sa->ensureWidgetVisible(row, 0, 120);
                QCoreApplication::processEvents();
                QVERIFY(view.grab().save(dir.absoluteFilePath(QStringLiteral("subgo-%1-%2-%3x%4.png")
                    .arg(page.second, theme).arg(sz.width()).arg(sz.height()))));
            }
        }
    }
}

/* A5: the Show Tree's page of a cue, a song and a list says which
   controls work there; hidden when none; a name opens the Control Map at
   its row. */
void ControlMapUi_Test::controlsHereNamesEachTrigger()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 c1 = st->addCue(list, -1, "Top");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    for (const QPair<quint32, QString> &n : { qMakePair(c1, QString("1.0.1")), qMakePair(c2, QString("2.0.1")) })
    {
        ShowTree::Cue c = *st->cue(n.first);
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    Scene *stab = scene("Stab");
    Scene *wash = scene("Wash");
    Scene *house = scene("House");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier),
                     ControlMap::function(stab->id()), ControlMap::Toggle, ControlMap::inCue(c2) });
    // Song places off (ShowTree::songPlaces()): the place around the cue is its production.
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier),
                     ControlMap::function(wash->id()), ControlMap::Toggle,
                     ShowTree::songPlaces() ? ControlMap::inSong(list, "2") : ControlMap::inProduction(prod) });

    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QLabel *cueLine = view.findChild<QLabel *>("stCueControlsHere");
    QLabel *songLine = view.findChild<QLabel *>("stSectionControlsHere");
    QLabel *listLine = view.findChild<QLabel *>("stListControlsHere");
    QVERIFY(cueLine != nullptr && songLine != nullptr && listLine != nullptr);
    // The cue: its own and its song's, each a link.
    QVERIFY(view.selectNode(c2));
    QVERIFY2(cueLine->text().contains("Scene: Stab")
             && cueLine->text().contains(ShowTree::songPlaces() ? "Scene: Wash (song)" : "Scene: Wash (production)"),
             qPrintable(cueLine->text()));
    QVERIFY(cueLine->text().contains("<a href="));
    // A cue of another song: nothing here (songs off: the production's is around it too).
    QVERIFY(view.selectNode(c1));
    if (ShowTree::songPlaces())
        QVERIFY2(cueLine->text().isEmpty(), qPrintable(cueLine->text()));
    else
        QVERIFY2(!cueLine->text().contains("Stab"), qPrintable(cueLine->text()));
    // The song's row: its own (the cue's is inside it).
    QTreeWidgetItem *song = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it && song == nullptr; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode
            && (*it)->data(0, ShowTreeView::SectionRole).toString() == QLatin1String("2"))
            song = *it;
    QVERIFY(song != nullptr);
    view.tree()->setCurrentItem(song);
    QCoreApplication::processEvents();
    if (ShowTree::songPlaces())
    {
        QVERIFY2(songLine->text().contains("Scene: Wash") && !songLine->text().contains("Stab"),
                 qPrintable(songLine->text()));
        QVERIFY(songLine->isVisibleTo(&view));
    }
    else
    {
        QVERIFY2(songLine->text().isEmpty(), qPrintable(songLine->text()));     // no song places yet
        cm->removeBinding(ControlMap::function(wash->id()));
    }
    // The list: none -- hidden; a trigger learned there shows at once.
    QVERIFY(view.selectNode(list));
    QVERIFY(listLine->text().isEmpty());
    QVERIFY(!listLine->isVisibleTo(&view));
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F7, Qt::NoModifier),
                     ControlMap::function(house->id()), ControlMap::Toggle, ControlMap::inList(list) });
    QVERIFY2(listLine->text().contains("Scene: House"), qPrintable(listLine->text()));
    QVERIFY(listLine->isVisibleTo(&view));
    // A click opens Control ▸ Control Surfaces… ▸ Control Map at its row.
    emit listLine->linkActivated(QString("%1:%2").arg(int(ControlMap::FunctionTarget)).arg(house->id()));
    QCoreApplication::processEvents();
    ControlSurfacesWindow *w = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *c = qobject_cast<ControlSurfacesWindow *>(top))
            if (c->isVisible())
                w = c;
    QVERIFY(w != nullptr);
    QCOMPARE(w->tabs()->currentIndex(), int(ControlSurfacesWindow::ControlMapTab));
    QTableWidget *table = w->controlMap()->table();
    const QList<QTableWidgetItem *> picked = table->selectedItems();
    QVERIFY(!picked.isEmpty());
    QVERIFY2(table->item(picked.first()->row(), 1)->text().contains("House"),
             qPrintable(table->item(picked.first()->row(), 1)->text()));
    w->close();
    QCoreApplication::processEvents();
}

/* A6: a trigger a newer build wrote is listed in the Control Map's table
   (kept, not used here) and can be removed from there. */
void ControlMapUi_Test::theTableListsAKeptTrigger()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 12, ControlMap::function(a->id()), ControlMap::Toggle });
    const QByteArray xml = QString("<ControlMap><Trigger Universe=\"0\" Channel=\"12\" Target=\"Function\" ID=\"%1\"/>"
                                   "<Trigger Universe=\"0\" Channel=\"51\" Target=\"LayerLevel\" ID=\"907\" "
                                   "Scope=\"Layer\" ScopeOf=\"907\"/></ControlMap>").arg(a->id()).toUtf8();
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    ControlMapPanel panel(m_doc);
    QTableWidget *t = panel.table();
    QCOMPARE(t->rowCount(), 2);
    QVERIFY2(t->item(1, 1)->text().contains("from a newer version") && t->item(1, 1)->text().contains("LayerLevel"),
             qPrintable(t->item(1, 1)->text()));
    t->selectRow(1);
    panel.findChild<QPushButton *>("controlMapRemove")->click();
    QVERIFY(cm->keptTriggers().isEmpty());
    QCOMPARE(cm->count(), 1);
    QCOMPARE(t->rowCount(), 1);
}

/* Q423 (safety review 3): the Control Map table's Works may not move a
   trigger to where it would shadow a show list's GO on its control:
   refused, naming the GO, the trigger left where it was. */
void ControlMapUi_Test::theWorksColumnNeverShadowsAGo()
{
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = 0;
    st->cueList(list, &prod);
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 bows = st->addCue(encore, -1, "Bows");
    Scene *stab = scene("Stab");
    ControlMap *cm = m_doc->controlMap();
    cm->setRunTabList(list);
    // Act 1's GO while Act 1 is live; the stab everywhere else (wider: it shares the control).
    cm->setBinding({ 0, 60, ControlMap::cueList(list), ControlMap::Toggle, ControlMap::inList(list) });
    cm->setBinding({ 0, 60, ControlMap::function(stab->id()), ControlMap::Toggle });
    QVERIFY(cm->goShadowed().isEmpty());
    cm->setSelectedTargets({ ControlMap::cue(bows) });      // Works offers Encore's places too
    ControlMapPanel panel(m_doc);
    int row = -1;
    for (int r = 0; r < panel.table()->rowCount(); ++r)
        if (panel.table()->item(r, 1)->text().contains("Stab"))
            row = r;
    QVERIFY(row >= 0);
    QComboBox *place = qobject_cast<QComboBox *>(panel.table()->cellWidget(row, 2));
    QVERIFY(place != nullptr);
    // Encore can run beside Act 1: a stab in Encore would take Act 1's GO presses.
    const int intoEncore = place->findText("In cue list Encore");
    QVERIFY2(intoEncore >= 0, "Encore is not offered");
    place->setCurrentIndex(intoEncore);
    emit place->activated(intoEncore);
    QCOMPARE(cm->binding(ControlMap::function(stab->id()))->place, ControlMap::everywhere());
    const QString said = panel.findChild<QLabel *>("controlMapLast")->text();
    QVERIFY2(said.contains("GO of Act 1") && said.contains("A control that GOes"), qPrintable(said));
}

/* The PMJ's Seq and O (its stop chord): a file's trigger there never fires,
   and Who has it now says why, as on every board's chord key. */
void ControlMapUi_Test::aPmjChordKeyTriggerIsListed()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(!m_doc->ioPluginCache()->plugins().isEmpty());
    QVERIFY(iom->setInputPatch(0, m_doc->ioPluginCache()->plugins().at(0)->name(), QString(), 0));
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("PMJ");
    prof->setModel("Black 1");
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    const quint32 seq = 32945;
    QCOMPARE(cm->boardKeyOf(0, seq), ControlMap::ChordKey);
    cm->setBinding({ 0, seq, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(!cm->boardKeyReason(*cm->binding(ControlMap::function(a->id()))).isEmpty());
    bool listed = false;
    for (const ControlOwners::Collision &c : ControlOwners::collisions(m_doc))
        if (c.channel == seq && !c.why.isEmpty())
        {
            listed = true;
            const QString text = ControlOwners::collisionText(m_doc, c);
            QVERIFY2(text.contains("Warm") && text.contains("never fires"), qPrintable(text));
            QVERIFY(!c.owners.last().fixedWhy.isEmpty());
            QVERIFY(!c.owners.last().fix.isEmpty());
        }
    QVERIFY2(listed, "a trigger kept from the PMJ's Seq is not listed with why");
}

/* A6 (safety review 8): a trigger a newer build wrote keeps its control:
   Learn refuses it there (it can't be moved from here), and a refusal's
   free-button offer passes over it. */
void ControlMapUi_Test::aKeptTriggersControlIsTaken()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    const QByteArray xml = QByteArray("<ControlMap><Trigger Key=\"F9\" Target=\"LayerLevel\" ID=\"907\" "
                                      "Scope=\"Layer\" ScopeOf=\"907\"/></ControlMap>");
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->keptTriggers().count(), 1);
    const quint32 f9 = ControlMap::keyChannel(Qt::Key_F9, Qt::NoModifier);
    const QList<ControlOwners::Owner> owners = ControlOwners::owners(m_doc, ControlMap::KeyboardUniverse, f9);
    QCOMPARE(owners.count(), 1);
    QCOMPARE(owners.first().kind, ControlOwners::KeptTrigger);
    QVERIFY(!owners.first().movable);
    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    QVERIFY(d.learnKey(Qt::Key_F9, Qt::NoModifier));
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
    QVERIFY2(box->isRefusing() && box->text().contains("newer version"), qPrintable(box->text()));
    QVERIFY(!box->moveButton()->isVisibleTo(&d));
    QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
    d.reject();
}

/* Songs off (ShowTree::songPlaces()): a file's song trigger is kept with its
   control. A show trigger the file has on that control at another place
   shared it (Q296), so Collisions lists nothing; Learn there is refused and
   says song places come in a later build (not "a newer version"), and the
   Control Map table says the same. */
void ControlMapUi_Test::aKeptSongTriggerKeepsItsControlWithoutACollision()
{
    if (ShowTree::songPlaces())
        QSKIP("song places are on in this build");
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    Scene *wash = scene("Wash");
    Scene *stab = scene("Stab");
    Scene *cool = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    const QByteArray xml = QString("<ControlMap>"
                                   "<Trigger Key=\"F9\" Target=\"Function\" ID=\"%1\" Scope=\"List\" ScopeOf=\"%3\"/>"
                                   "<Trigger Key=\"F9\" Target=\"Function\" ID=\"%2\" Scope=\"Section\" "
                                   "ScopeOf=\"%3\" ScopeKey=\"1\"/></ControlMap>")
                               .arg(wash->id()).arg(stab->id()).arg(list).toUtf8();
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 1);
    QCOMPARE(cm->keptTriggers().count(), 1);
    QVERIFY(cm->keptTriggers().first().song);
    const quint32 f9 = ControlMap::keyChannel(Qt::Key_F9, Qt::NoModifier);
    const QList<ControlOwners::Owner> owners = ControlOwners::owners(m_doc, ControlMap::KeyboardUniverse, f9);
    QCOMPARE(owners.count(), 2);
    // Shared as it was learned: not a collision.
    for (const ControlOwners::Collision &c : ControlOwners::collisions(m_doc))
        QVERIFY2(!(c.universe == ControlMap::KeyboardUniverse && c.channel == f9),
                 qPrintable(ControlOwners::collisionText(m_doc, c)));
    // Learn on it: refused, said as a later build's song place.
    ControlLearnDialog d(m_doc, ControlMap::function(cool->id()));
    d.show();
    QVERIFY(d.learnKey(Qt::Key_F9, Qt::NoModifier));
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
    QVERIFY2(box->isRefusing() && box->text().contains("song places come in a later build")
             && !box->text().contains("newer version"), qPrintable(box->text()));
    QVERIFY(!box->moveButton()->isVisibleTo(&d));
    QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
    d.reject();
    QVERIFY(cm->binding(ControlMap::function(cool->id())) == nullptr);
    // The show trigger that shares F9, reopened with only its mode changed: not refused.
    {
        ControlLearnDialog e(m_doc, ControlMap::function(wash->id()));
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        e.setMode(ControlMap::Momentary);
        ControlCollisionBox *again = e.findChild<ControlCollisionBox *>();
        QVERIFY2(!again->isRefusing(), qPrintable(again->text()));
        QVERIFY(e.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        e.accept();
        QCOMPARE(e.result(), int(QDialog::Accepted));
        const ControlMap::Binding *b = cm->binding(ControlMap::function(wash->id()));
        QVERIFY(b != nullptr);
        QCOMPARE(b->mode, ControlMap::Momentary);
        QCOMPARE(b->universe, quint32(ControlMap::KeyboardUniverse));
        QCOMPARE(b->channel, f9);
        QCOMPARE(b->place, ControlMap::inList(list));
        QCOMPARE(cm->keptTriggers().count(), 1);
    }
    // The table: the same words, row, tooltip and lamp.
    ControlMapPanel panel(m_doc);
    QTableWidget *t = panel.table();
    QCOMPARE(t->rowCount(), 2);
    QTableWidgetItem *what = t->item(1, 1);
    QVERIFY2(what->text().contains("later build") && !what->text().contains("newer version"), qPrintable(what->text()));
    QVERIFY2(what->toolTip().contains("later build") && !what->toolTip().contains("newer version"),
             qPrintable(what->toolTip()));
}

/* Two triggers step through one control at one place (Step Through Them).
   Opening one's dialog again and changing only its mode is not "another job
   on the control": OK is accepted, the sibling stays, they still step. */
void ControlMapUi_Test::aSteppingTriggerReopensAndSavesOnItsOwnControl()
{
    Scene *warm = scene("Warm");
    Scene *cool = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle });
    {
        ControlLearnDialog d(m_doc, ControlMap::function(cool->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
        QVERIFY(box->offersStepThrough());
        QTest::mouseClick(box->stepButton(), Qt::LeftButton);
    }
    QCOMPARE(cm->armedOn(ControlMap::KeyboardUniverse, f6).count(), 2);

    ControlLearnDialog d(m_doc, ControlMap::function(warm->id()));
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    d.setMode(ControlMap::Momentary);
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>();
    QVERIFY2(!box->isRefusing(), qPrintable(box->text()));
    d.accept();
    QCOMPARE(d.result(), int(QDialog::Accepted));
    QVERIFY(cm->binding(ControlMap::function(cool->id())) != nullptr);
    QCOMPARE(cm->binding(ControlMap::function(warm->id()))->mode, ControlMap::Momentary);
    QCOMPARE(cm->bindingsOn(ControlMap::KeyboardUniverse, f6).count(), 2);
    QCOMPARE(cm->armedOn(ControlMap::KeyboardUniverse, f6).count(), 2);     // still stepping

    // Another control is checked as usual: F7 is free, so it moves there.
    ControlLearnDialog e(m_doc, ControlMap::function(warm->id()));
    QVERIFY(e.learnKey(Qt::Key_F7, Qt::NoModifier));
    e.accept();
    QCOMPARE(cm->bindingsOn(ControlMap::KeyboardUniverse, f6).count(), 1);
}

/* Move It Here from a widget's own sub-control (a Speed Dial preset, a
   Matrix custom control, a Frame page shortcut): the sub-control fires and
   saves through its own source, so it is released there, is one job in the
   hub, and stays released through save and reload. */
void ControlMapUi_Test::moveItHereLetsGoOfASubControlsOwnInput()
{
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    if (VirtualConsole::instance() == nullptr)
        new VirtualConsole(nullptr, m_doc);
    QWidget *parent = VirtualConsole::instance()->contents();
    ControlMap *cm = m_doc->controlMap();

    VCSpeedDial *dial = new VCSpeedDial(parent, m_doc);
    VCSpeedDialPreset preset(1);
    preset.m_name = "Half";
    preset.m_inputSource = QSharedPointer<QLCInputSource>(new QLCInputSource(0, 60));
    dial->addPreset(preset);

    VCMatrix *matrix = new VCMatrix(parent, m_doc);
    VCMatrixControl control(2);
    control.m_type = VCMatrixControl::Color1;
    control.m_inputSource = QSharedPointer<QLCInputSource>(new QLCInputSource(0, 61));
    matrix->addCustomControl(control);

    VCFrame *frame = new VCFrame(parent, m_doc);
    frame->setHeaderVisible(true);
    frame->setMultipageMode(true);
    frame->setTotalPagesNumber(2);
    {
        VCFramePageShortcut s0(0, VCFrame::shortcutsBaseInputSourceId);
        VCFramePageShortcut s1(1, VCFrame::shortcutsBaseInputSourceId + 1);
        s1.m_inputSource = QSharedPointer<QLCInputSource>(new QLCInputSource(0, 62));
        frame->setShortcuts({ &s0, &s1 });
    }

    struct Case { VCWidget *w; quint32 ch; QString scene; };
    const QList<Case> cases = { { dial, 60, "Warm" }, { matrix, 61, "Cool" }, { frame, 62, "Strobe" } };
    for (const Case &c : cases)
    {
        // Seen as one job, before.
        const QList<ControlOwners::Owner> before = ControlOwners::owners(m_doc, 0, c.ch);
        QCOMPARE(before.count(), 1);
        QCOMPARE(before.first().kind, ControlOwners::VCInput);

        Scene *s = scene(c.scene);
        ControlLearnDialog d(m_doc, ControlMap::function(s->id()));
        d.show();
        cm->handleInput(0, c.ch, 127);
        cm->handleInput(0, c.ch, 0);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box != nullptr && box->isRefusing(), qPrintable(c.scene));
        box->moveButton()->click();

        // The sub-control's own source is gone: it no longer answers.
        QVERIFY2(c.w->subInputSources().isEmpty(), qPrintable(c.scene));
        const ControlMap::Binding *b = cm->binding(ControlMap::function(s->id()));
        QVERIFY(b != nullptr && b->channel == c.ch);
        // One job, in the hub and in the owners.
        const QList<ControlOwners::Owner> after = ControlOwners::owners(m_doc, 0, c.ch);
        QCOMPARE(after.count(), 1);
        QCOMPARE(after.first().kind, ControlOwners::Trigger);

        // Saved without it, and reloaded without it.
        QString xml;
        {
            QXmlStreamWriter w(&xml);
            QVERIFY(c.w->saveXML(&w));
        }
        QVERIFY2(!xml.contains(QString("Channel=\"%1\"").arg(c.ch)), qPrintable(xml));
    }
    QVERIFY(ControlOwners::collisions(m_doc).isEmpty());

    // Reload each from its XML: nothing comes back.
    VCSpeedDial *dial2 = new VCSpeedDial(parent, m_doc);
    VCMatrix *matrix2 = new VCMatrix(parent, m_doc);
    VCFrame *frame2 = new VCFrame(parent, m_doc);
    for (VCWidget *w : QList<VCWidget *>{ dial, matrix, frame })
    {
        QString xml;
        {
            QXmlStreamWriter wr(&xml);
            QVERIFY(w->saveXML(&wr));
        }
        VCWidget *fresh = w == dial ? static_cast<VCWidget *>(dial2)
                          : w == matrix ? static_cast<VCWidget *>(matrix2) : static_cast<VCWidget *>(frame2);
        QXmlStreamReader r(xml);
        QVERIFY(r.readNextStartElement());
        QVERIFY(fresh->loadXML(r));
        QVERIFY(fresh->subInputSources().isEmpty());
    }
}

/* The Control Map's Works column and the hub's Triggers by place row: each
   trigger's place, and which one has the control now. */
void ControlMapUi_Test::theTableAndTheHubShowEachPlace()
{
    QList<quint32> cues;
    placesShow(m_doc, &cues);
    Scene *warm = scene("Warm");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 60, ControlMap::function(strobe->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });

    ControlMapPanel panel(m_doc);
    panel.show();
    QTableWidget *table = panel.table();
    QCOMPARE(table->rowCount(), 2);
    QComboBox *works0 = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
    QComboBox *works1 = qobject_cast<QComboBox *>(table->cellWidget(1, 2));
    QVERIFY(works0 != nullptr && works1 != nullptr);
    QCOMPARE(works0->currentText(), QString("Everywhere"));
    QVERIFY2(works1->currentText().startsWith("In cue "), qPrintable(works1->currentText()));
    // Warm has everywhere on this control: not offered to Strobe (moving
    // there would take Warm's trigger without a word), and refused.
    QCOMPARE(works1->findText("Everywhere"), -1);
    QVERIFY(!cm->setPlace(ControlMap::function(strobe->id()), ControlMap::everywhere()));
    QCOMPARE(cm->bindingsOn(0, 60).count(), 2);
    // Moved from the table: in the list.
    const int at = works1->findText("In cue list Act 1");
    QVERIFY(at >= 0);
    works1->setCurrentIndex(at);
    emit works1->activated(at);
    QVERIFY(cm->binding(ControlMap::function(strobe->id()))->place.scope == ControlMap::ListPlace);
    cm->setPlace(ControlMap::function(strobe->id()), ControlMap::inCue(cues.at(1)));

    ShowControlSyncPage page(m_doc);
    page.resize(1000, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    ControlSurfacesPanel *hub = page.surfaces();
    hub->refresh();
    QVERIFY(hub->isVisible());
    QVERIFY(!hub->findChild<QLabel *>("surfacePlacesStatus")->isHidden());
    QString text = hub->status("places");
    QVERIFY2(text.contains("Scene: Warm everywhere, except Scene: Strobe in cue"), qPrintable(text));
    QVERIFY2(text.contains("Now: Scene: Warm (everywhere)"), qPrintable(text));
    // Design, cue 2 selected in the Show Tree: its trigger has the control now.
    cm->setSelectedTargets({ ControlMap::cue(cues.at(1)) });
    QTRY_VERIFY2(hub->status("places").contains("Now: Scene: Strobe (in cue"), qPrintable(hub->status("places")));
    cm->setSelectedTargets({});
    QTRY_VERIFY(hub->status("places").contains("Now: Scene: Warm"));
    // All everywhere again (an old show): the row goes.
    cm->removeBinding(ControlMap::function(strobe->id()));
    hub->refresh();
    QVERIFY(hub->findChild<QLabel *>("surfacePlacesStatus")->isHidden());
}

/* The desk's light follows what is armed now: the control shows the
   narrowest armed trigger's light, and the table says why one is dark. */
void ControlMapUi_Test::theLightFollowsWhatIsArmedNow()
{
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(),
             "no I/O plugin stub in ../../../engine/test/iopluginstub");
    QLCIOPlugin *stub = m_doc->ioPluginCache()->plugins().at(0);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 0, true));

    QList<quint32> cues;
    placesShow(m_doc, &cues);
    Scene *warm = scene("Warm");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(strobe->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    ControlMapPanel panel(m_doc);
    panel.show();
    QTableWidget *table = panel.table();
    // Alone, at a cue that is not live: dark, and the table says why.
    QCOMPARE(cm->controlLamp(0, 60), ControlMap::LampOff);
    QCOMPARE(table->item(0, 4)->text(), QString("Dark (not live here)"));
    // Everywhere beside it: that one has the control, so it is ready.
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    QCOMPARE(cm->controlLamp(0, 60), ControlMap::LampStandby);
    // Cue 2 selected (Design): Strobe has it; Warm is dark under it.
    cm->setSelectedTargets({ ControlMap::cue(cues.at(1)) });
    QTRY_COMPARE(table->item(1, 4)->text(), QString("Dark (a narrower place has it)"));
    QCOMPARE(table->item(0, 4)->text(), QString("Ready"));
    QCOMPARE(cm->bindingOn(0, 60)->target, ControlMap::function(strobe->id()));
    cm->setSelectedTargets({});

    // A hit's trigger everywhere (as every old show has it), alone on its
    // control: dark because the hit's own cue is not live -- not "a narrower
    // place has it", which nothing does.
    const quint32 hit = m_doc->showTree()->addHit(ShowTree::HitScope::Cue, cues.at(1), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    cm->setBinding({ 0, 62, ControlMap::hit(hit), ControlMap::Toggle });
    QCOMPARE(cm->binding(ControlMap::hit(hit))->place, ControlMap::everywhere());
    m_doc->setMode(Doc::Operate);           // nothing running: cue 2 is not live
    auto design = qScopeGuard([this]() { m_doc->setMode(Doc::Design); });
    panel.refresh();
    int row = -1;
    const QList<ControlMap::Binding> all = cm->bindings();
    for (int r = 0; r < all.count(); ++r)
        if (all.at(r).target == ControlMap::hit(hit))
            row = r;
    QVERIFY(row >= 0);
    QVERIFY(!cm->surfaceMayFire(ControlMap::hit(hit)));
    QCOMPARE(cm->controlLamp(0, 62), ControlMap::LampOff);
    QTRY_COMPARE(table->item(row, 4)->text(), QString("Dark (its hit is not live here)"));
}

/* With QLC_SHOT_DIR: Learn with Works and the line that says who has the
   control where; the Control Map table's Works; the hub's Triggers by place
   (UX review, three sizes). */
void ControlMapUi_Test::placeShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    Scene *warm = scene("Warm wash");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 61, ControlMap::cueList(list), ControlMap::Toggle, ControlMap::inList(list) });
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()), nullptr, ControlMap::inCue(cues.at(1)));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QVERIFY(d.learnKey(Qt::Key_F6, Qt::NoModifier));
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("places-learn.png")));
        d.setPlace(ControlMap::everywhere());
        QCoreApplication::processEvents();
        d.adjustSize();
        QVERIFY(d.grab().save(dir.absoluteFilePath("places-learn-same-place.png")));
        d.setPlace(ControlMap::inCue(cues.at(1)));
        d.accept();
    }
    cm->setSelectedTargets({ ControlMap::cue(cues.at(1)) });
    QCoreApplication::processEvents();
    // The Triggers by place row is in Control ▸ Control Surfaces… ▸ Triggers and Jobs; the Control Map table is in Connections.
    InputOutputManager mgr(nullptr, m_doc);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::JobsTab);
        QVERIFY(w != nullptr);
        w->resize(qMin(sz.width() - 100, 980), qMin(sz.height() - 110, 700));
        QCoreApplication::processEvents();
        QLabel *places = w->findChild<QLabel *>("surfacePlacesStatus");
        QVERIFY(places != nullptr && places->isVisibleTo(w));
        for (QScrollArea *area : w->findChildren<QScrollArea *>())
            if (area->isAncestorOf(places))
                area->ensureWidgetVisible(places);
        QCoreApplication::processEvents();
        const QString tag = QString("%1x%2").arg(sz.width()).arg(sz.height());
        QVERIFY(w->grab().save(dir.absoluteFilePath(QString("places-hub-%1.png").arg(tag))));
        w->close();
        QCoreApplication::processEvents();
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlPage();
        ConnectionsTree *tree = mgr.findChild<ConnectionsTree *>();
        ControlSurfacesWindow *mw = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::ControlMapTab);
        mw->resize(qMin(sz.width() - 100, 980), qMin(sz.height() - 110, 700));
        QCoreApplication::processEvents();
        QVERIFY(mw->grab().save(dir.absoluteFilePath(QString("places-table-%1.png").arg(tag))));
        mw->close();
        QCoreApplication::processEvents();
        Q_UNUSED(tree);
    }
}

/* UX-36: at the smallest size the Control Map table's Fires column wraps
   what each control fires, never cuts it ("Scene: War…"), so two rows on
   one key can be told apart. */
void ControlMapUi_Test::theFiresColumnNeverCutsAName()
{
    QList<quint32> cues;
    const quint32 list = placesShow(m_doc, &cues);
    Scene *warm = scene("Warm wash");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 62, ControlMap::cueList(list), ControlMap::Toggle, ControlMap::inList(list) });
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(strobe->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    ControlSurfacesWindow *mw = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::ControlMapTab);
    mw->resize(900, 530);
    QCoreApplication::processEvents();
    QTableWidget *table = mw->controlMap()->table();
    QVERIFY(table != nullptr && table->isVisible());
    QCOMPARE(table->rowCount(), 3);
    QTRY_VERIFY(table->columnWidth(1) > 0);
    QCoreApplication::processEvents();
    const QFontMetrics fm(table->font());
    for (int r = 0; r < table->rowCount(); ++r)
    {
        const QString text = table->item(r, 1)->text();
        const int width = table->columnWidth(1) - 8;           // the cell's text margins
        const QRect need = fm.boundingRect(QRect(0, 0, width, 10000), Qt::TextWordWrap, text);
        QVERIFY2(need.width() <= width && need.height() <= table->rowHeight(r),
                 qPrintable(QString("row %1 \"%2\" needs %3x%4, has %5x%6").arg(r).arg(text)
                            .arg(need.width()).arg(need.height()).arg(width).arg(table->rowHeight(r))));
    }
    mw->close();
    QCoreApplication::processEvents();
}

QTEST_MAIN(ControlMapUi_Test)

/* The Control surfaces hub (Connections ▸ Devices ▸ Show control & sync):
   one row for every place a surface is set up. */
void ControlMapUi_Test::theSurfacesHubListsEveryPlace()
{
    InputOutputManager mgr(nullptr, m_doc);
    QTreeWidget *view = mgr.findChild<ConnectionsTree *>()->findChild<QTreeWidget *>();
    QVERIFY(view != nullptr);
    const QList<QTreeWidgetItem *> found = view->findItems("Show control & sync", Qt::MatchExactly, 0);
    QCOMPARE(found.count(), 1);
    QCOMPARE(found.first()->child(0)->text(0), QString("Control surfaces"));

    ShowControlSyncPage *page = mgr.findChild<ShowControlSyncPage *>();
    QVERIFY(page != nullptr);
    ControlSurfacesPanel *hub = page->surfaces();
    QVERIFY(hub != nullptr);
    QCOMPARE(ControlSurfacesPanel::keys(),
             QStringList({ "map", "estop", "encoder", "vc", "masters", "gm", "pmj", "feedback", "setup", "web", "pads", "devices",
                          "collisions", "places" }));
    QVERIFY(hub->setUpButton("places") == nullptr);         // read only
    QVERIFY(hub->findChild<QLabel *>("surfacePlacesStatus")->isHidden());       // no trigger at a place
    QCOMPARE(hub->status("collisions"), QString("Every control has one job"));
    QVERIFY(hub->setUpButton("collisions") == nullptr);     // read only
    QVERIFY(hub->findChild<QLabel *>("surfaceCollisionsStatus")->isHidden());   // nothing to say
    for (const QString &key : ControlSurfacesPanel::keys())
    {
        if (key == QLatin1String("collisions") || key == QLatin1String("places") || key == QLatin1String("feedback"))
            continue;
        QVERIFY2(hub->setUpButton(key) != nullptr, qPrintable(key));
        QCOMPARE(hub->setUpButton(key)->text(), QString("Set Up…"));
        QVERIFY2(!hub->status(key).isEmpty(), qPrintable(key));
    }
    QCOMPARE(hub->status("map"), QString("No triggers learned"));
    QCOMPARE(hub->status("estop"), QString("Emergency stop: not learned"));
    QCOMPARE(hub->status("web"), QString("Companion: web access off"));
    QCOMPARE(hub->status("pads"), QString("No pad connected"));
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));
    QCOMPARE(hub->status("gm"), QString("Grand Master: no input"));
    QCOMPARE(hub->status("masters"), QString("Speed masters: no input"));
}

void ControlMapUi_Test::eachSetUpLandsOnItsPlace()
{
    InputOutputManager mgr(nullptr, m_doc);
    mgr.resize(1100, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    ShowControlSyncPage *page = mgr.findChild<ShowControlSyncPage *>();
    QTreeWidget *view = mgr.findChild<ConnectionsTree *>()->findChild<QTreeWidget *>();
    ControlSurfacesPanel *hub = page->surfaces();
    auto picked = [&]() {
        return view->currentItem() != nullptr ? view->currentItem()->text(0) : QString();
    };

    // The Control Map, Emergency Stop… and the encoder bank are Control ▸ Control Surfaces…'s tab: Set Up… opens it.
    hub->setUpButton("map")->click();
    ControlSurfacesWindow *mw = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *c = qobject_cast<ControlSurfacesWindow *>(top))
            if (c->isVisible())
                mw = c;
    QVERIFY(mw != nullptr);
    QCOMPARE(mw->tabs()->currentIndex(), int(ControlSurfacesWindow::ControlMapTab));
    QVERIFY(mw->controlMap()->table()->isVisibleTo(mw) || mw->controlMap()->findChild<QWidget *>("controlMapEmpty")->isVisibleTo(mw));
    mw->showTab(ControlSurfacesWindow::BoardsTab);
    hub->setUpButton("estop")->click();
    QCOMPARE(mw->tabs()->currentIndex(), int(ControlSurfacesWindow::ControlMapTab));
    QVERIFY(mw->controlMap()->stopButton()->isVisibleTo(mw));
    mw->showTab(ControlSurfacesWindow::BoardsTab);
    hub->setUpButton("encoder")->click();
    QCOMPARE(mw->tabs()->currentIndex(), int(ControlSurfacesWindow::ControlMapTab));
    QVERIFY(mw->controlMap()->encoderBox()->isVisibleTo(mw));
    mw->close();
    QCoreApplication::processEvents();

    // Web access is a page of Connections: it stays there.
    hub->setUpButton("web")->click();
    QCOMPARE(picked(), QString("Web access"));
    QVERIFY(page->findChild<QWidget *>("scWebGroup")->isVisible());
    QVERIFY(page->findChild<QWidget *>("scOscGroup")->isHidden());

    // The Virtual Console is the App's tab: the hub asks for it.
    QSignalSpy vc(&mgr, &InputOutputManager::virtualConsoleRequested);
    hub->setUpButton("vc")->click();
    QCOMPARE(vc.count(), 1);

    // The masters: their own panel comes up.
    hub->setUpButton("masters")->click();
    SpeedMastersPanel *panel = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (SpeedMastersPanel *p = qobject_cast<SpeedMastersPanel *>(w))
            panel = p;
    QVERIFY(panel != nullptr && panel->isVisible());
    panel->close();

    // The PMJ and the pads are patched in the wiring: nothing picked there.
    hub->setUpButton("pads")->click();
    QVERIFY(view->selectedItems().isEmpty());
    hub->setUpButton("pmj")->click();
    QVERIFY(view->selectedItems().isEmpty());
    hub->setUpButton("devices")->click();
    QVERIFY(view->selectedItems().isEmpty());
}

/* Grand Master and Controller Setup asked from Control ▸ Control Surfaces…:
   the dialog opens over that window (on its screen; it opened over
   Connections, on the main window's), and that window's Grand Master row
   reads again (it was Connections' hidden copy that did). */
void ControlMapUi_Test::aSetUpFromTheWindowOpensOverItAndReadsItsRows()
{
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputOutputManager mgr(nullptr, m_doc);      // the window's Set Up… goes through it, as in the app
    QPointer<ControlSurfacesWindow> w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::JobsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([&w]() {
        if (w != nullptr)
            w->close();
        QCoreApplication::processEvents();
    });
    QVERIFY(QTest::qWaitForWindowExposed(w.data()));
    ControlSurfacesPanel *rows = w->panel();
    QCOMPARE(rows->status("gm"), QString("Grand Master: no input"));

    bool chose = false;
    QWidget *over = nullptr;
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        VCPropertiesEditor *e = qobject_cast<VCPropertiesEditor *>(QApplication::activeModalWidget());
        if (e == nullptr)
            return;
        driver.stop();
        over = e->parentWidget();
        // Auto Detect, a fader moved, OK.
        e->m_autoDetectGrandMasterInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 7, 200);
        chose = e->properties().grandMasterInputUniverse() == 0
                && e->properties().grandMasterInputChannel() == 7;
        e->accept();
    });
    driver.start();
    QTimer::singleShot(5000, &driver, [&]() {
        driver.stop();
        if (QWidget *m = QApplication::activeModalWidget())
            m->close();
    });
    rows->setUpButton("gm")->click();
    QVERIFY(chose);
    QVERIFY(over != nullptr);
    QCOMPARE(over->window(), static_cast<QWidget *>(w.data()));
    QCOMPARE(rows->status("gm"), QString("Grand Master: input set"));
    // Connections' own row follows too (its Devices line).
    QCOMPARE(mgr.findChild<ShowControlSyncPage *>()->surfaces()->status("gm"), QString("Grand Master: input set"));

    // Controller Setup: over the window as well.
    QWidget *setupOver = nullptr;
    QTimer setupDriver;
    setupDriver.setInterval(10);
    QObject::connect(&setupDriver, &QTimer::timeout, [&]() {
        QWidget *m = QApplication::activeModalWidget();
        if (m == nullptr || m->objectName() != QLatin1String("surfaceSetupDialog"))
            return;
        setupDriver.stop();
        setupOver = m->parentWidget();
        m->close();
    });
    setupDriver.start();
    QTimer::singleShot(5000, &setupDriver, [&]() {
        setupDriver.stop();
        if (QWidget *m = QApplication::activeModalWidget())
            m->close();
    });
    rows->setUpButton("setup")->click();
    QVERIFY(setupOver != nullptr);
    QCOMPARE(setupOver->window(), static_cast<QWidget *>(w.data()));
}

/* A window closed (its rows stop reading the show, which may go first)
   and shown again reads it again: no Triggers and Jobs line is left from
   before. */
void ControlMapUi_Test::theWindowShownAgainReadsTheShow()
{
    ControlSurfacesWindow w(m_doc);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    ControlSurfacesPanel *rows = w.panel();
    QVERIFY(!rows->isDetached());
    QCOMPARE(rows->status("map"), QString("No triggers learned"));
    w.hide();
    QVERIFY(rows->isDetached());
    // The show changes while it is hidden.
    m_doc->controlMap()->setBinding(ControlMap::Binding(0, 7, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    QCoreApplication::processEvents();
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(!rows->isDetached());
    QCOMPARE(rows->status("map"), QString("1 trigger learned"));
}

namespace
{
/** The I/O plugin stub, loaded into @p doc's cache (nullptr: not built). */
IOPluginStub *loadStub(Doc *doc)
{
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    if (doc->ioPluginCache()->plugins().isEmpty())
        return nullptr;
    return static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
}
}

/* The PMJ line is the board the overlay hears: an input with exactly the
   PMJ Black 1 profile (it used to take any profile with "PMJ" in its name),
   and it says whether the feedback line is patched (no lamps without it). */
void ControlMapUi_Test::pmjRowMatchesExactProfileOnly()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../../../engine/test/iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    const QString none = QStringLiteral("Not patched (no input has the PMJ Black 1 profile)");
    QCOMPARE(hub->status("pmj"), none);

    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QLCInputProfile *other = new QLCInputProfile();
    other->setManufacturer("PMJ");
    other->setModel("9 Faders");
    QVERIFY(iom->addProfile(other));
    QVERIFY(iom->setInputProfile(0, other->name()));
    QCOMPARE(hub->status("pmj"), none);     // another PMJ profile is not the board

    QLCInputProfile *pmj = new QLCInputProfile();
    pmj->setManufacturer("PMJ");
    pmj->setModel("Black 1");
    QVERIFY(iom->addProfile(pmj));
    QVERIFY(iom->setInputProfile(0, pmj->name()));
    QVERIFY2(hub->status("pmj").startsWith("Patched on universe 1, no feedback line"), qPrintable(hub->status("pmj")));

    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 0, true));   // the feedback line
    const QString status = hub->status("pmj");
    QVERIFY2(status.startsWith("Patched on universe 1, with its feedback line\n"), qPrintable(status));
    // What its lit lamps mean, where it is set up (his 4612 test: a lit
    // Effects and a lit 10-Load with nothing saying why).
    for (const char *word : { "Go lit", "Back lit", "Effects", "Fix Cont", "page in use", "Load", "scene open in Build",
                              "Blinking", "opendeck align", "Lamp Log" })
        QVERIFY2(status.contains(QLatin1String(word)), qPrintable(QStringLiteral("%1: %2").arg(word, status)));
    QVERIFY(hub->findChild<QLabel *>("surfacePmjWhat")->text().contains("Run tab's GO and Back"));
    // Its Lamp Log… opens the log of what was sent, with a lamp test.
    QVERIFY(hub->pmjLampLogButton() != nullptr);
    hub->pmjLampLogButton()->click();
    PmjLampLogDialog *log = nullptr;
    QTRY_VERIFY((log = hub->findChild<PmjLampLogDialog *>()) != nullptr);
    QVERIFY(log->testButton() != nullptr);
    QCOMPARE(log->buttonBox()->itemText(0), QString("Go"));
    log->close();
}

/* The Grand Master's input is set in the Virtual Console's Settings: its
   own line, and Set Up… opens them on the Grand Master page (it opened
   Speed Masters, which has no Grand Master). */
void ControlMapUi_Test::grandMasterSetUpOpensGrandMasterTab()
{
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    ShowControlSyncPage page(m_doc);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    ControlSurfacesPanel *hub = page.surfaces();
    QVERIFY(hub->setUpButton("gm") != nullptr);
    QCOMPARE(hub->status("gm"), QString("Grand Master: no input"));
    QVERIFY(!hub->status("masters").contains("Grand Master"));

    QString page_;
    QWidget *over = nullptr;
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        VCPropertiesEditor *e = qobject_cast<VCPropertiesEditor *>(QApplication::activeModalWidget());
        if (e == nullptr)
            return;
        driver.stop();
        page_ = e->m_tab->currentWidget()->objectName();
        over = e->parentWidget();
        e->reject();
    });
    driver.start();
    QTimer::singleShot(5000, &driver, [&]() {
        driver.stop();
        if (QWidget *w = QApplication::activeModalWidget())
            w->close();
    });
    hub->setUpButton("gm")->click();
    QCOMPARE(page_, QString("GrandMaster"));
    QVERIFY(over != nullptr && over->window() == page.window());   // over the hub, not the hidden console
}

/* The Grand Master row reads again once its own Set Up… is OK'd: the VC's
   properties carry no signal the hub hears, and the hub stays visible
   behind the dialog (it read "no input" with a fader just chosen). */
void ControlMapUi_Test::grandMasterRowFollowsItsSetUp()
{
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControlSyncPage page(m_doc);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    ControlSurfacesPanel *hub = page.surfaces();
    QCOMPARE(hub->status("gm"), QString("Grand Master: no input"));

    bool chose = false;
    QTimer driver;
    driver.setInterval(10);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        VCPropertiesEditor *e = qobject_cast<VCPropertiesEditor *>(QApplication::activeModalWidget());
        if (e == nullptr)
            return;
        driver.stop();
        // Auto Detect, a fader moved, OK.
        e->m_autoDetectGrandMasterInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 7, 200);
        chose = e->properties().grandMasterInputUniverse() == 0
                && e->properties().grandMasterInputChannel() == 7;
        e->accept();
    });
    driver.start();
    QTimer::singleShot(5000, &driver, [&]() {
        driver.stop();
        if (QWidget *w = QApplication::activeModalWidget())
            w->close();
    });
    hub->setUpButton("gm")->click();
    QVERIFY(chose);
    QCOMPARE(hub->status("gm"), QString("Grand Master: input set"));
}

/* An output dongle is not a controller waiting to be set up: the input
   side of a DMX interface (DMX USB, Peperoni, uDMX) and a device patched
   as an output or a feedback line are left off "Other connected devices"
   (an Enttec DMX USB Pro driving universe 1 read "not set up"). */
void ControlMapUi_Test::outputDevicesAreNotControllers()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../../../engine/test/iopluginstub");
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto restore = qScopeGuard([stub, iom]() {
        for (quint32 u = 0; u < 2; ++u)
        {
            iom->setOutputPatch(u, KOutputNone, QString(), QLCIOPlugin::invalidLine(), true);
            iom->setOutputPatch(u, KOutputNone, QString(), QLCIOPlugin::invalidLine(), false, 0);
        }
        stub->init();
    });
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();

    // A DMX USB Pro plugged in: its input line is no control surface.
    stub->m_linesAreHardware = true;
    stub->m_nameOverride = QStringLiteral("DMX USB");
    stub->m_lineNames = QStringList({ "DMX USB Pro" });
    emit stub->configurationChanged();
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));

    // A MIDI box, its input not patched: listed.
    stub->m_nameOverride.clear();
    stub->m_lineNames = QStringList({ "USB MIDI Device" });
    emit stub->configurationChanged();
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));

    // Patched as universe 1's feedback line: in use, not listed.
    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 0, true));
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));
    QVERIFY(iom->setOutputPatch(0, KOutputNone, QString(), QLCIOPlugin::invalidLine(), true));
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));

    // Patched as universe 2's output: in use, not listed.
    QVERIFY(iom->setOutputPatch(1, stub->name(), QString(), 0, false, 0));
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));
}

/* Software MIDI ports are not controllers waiting to be set up: Midi
   Through (ALSA), IAC Driver (macOS), PipeWire / JACK bridges, loopMIDI and
   RtMidi virtual ports (Windows). A real device beside them is still listed. */
void ControlMapUi_Test::virtualPortsAreNotControllers()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../../../engine/test/iopluginstub");
    auto restore = qScopeGuard([stub]() { stub->init(); });
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList({ "Midi Through Port-0", "IAC Driver Bus 1", "PipeWire-System",
                                      "PipeWire-RaopDiscover", "JACK-Bridge", "loopMIDI Port",
                                      "RtMidi Input" });
    emit stub->configurationChanged();
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));
    QVERIFY(hub->setUpButton("devices")->isHidden());
    stub->m_lineNames.append(QStringLiteral("USB MIDI Device"));
    emit stub->configurationChanged();
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));
}

/* With nothing waiting, Other connected devices and its Set Up… are put
   away like the other rows that have nothing to say; they return with one. */
void ControlMapUi_Test::otherDevicesRowHidesWhenNothingWaits()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../../../engine/test/iopluginstub");
    auto restore = qScopeGuard([stub]() { stub->init(); });
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    QLabel *status = hub->findChild<QLabel *>("surfaceDevicesStatus");
    QLabel *what = hub->findChild<QLabel *>("surfaceDevicesWhat");
    QVERIFY(status != nullptr && what != nullptr);
    QVERIFY(status->isHidden());
    QVERIFY(what->isHidden());
    QVERIFY(hub->setUpButton("devices")->isHidden());
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList({ "USB MIDI Device" });
    emit stub->configurationChanged();
    QVERIFY(!status->isHidden());
    QVERIFY(!what->isHidden());
    QVERIFY(!hub->setUpButton("devices")->isHidden());
}

/* A controller plugged in that no universe has is named, with Set Up… to
   the patch (the hub said "No pad connected" with a pad in the hand), and
   the hub follows a plug or unplug at once. */
void ControlMapUi_Test::unpatchedDeviceListedWithSetUp()
{
    IOPluginStub *stub = loadStub(m_doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub in ../../../engine/test/iopluginstub");
    auto restore = qScopeGuard([stub]() { stub->init(); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    QVERIFY(hub->setUpButton("devices") != nullptr);
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));   // the stub's lines: not hardware
    QCOMPARE(hub->status("pads"), QString("No pad connected"));

    // A MIDI box and a pad are plugged in.
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList({ "USB MIDI Device", "DualSense Wireless Controller" });
    stub->m_lineDeviceKind.insert(1, QStringLiteral("dualsense"));
    emit stub->configurationChanged();
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));
    QCOMPARE(hub->status("pads"), QString("DualSense Wireless Controller: connected, not set up"));

    // The pad pulled out: gone at once.
    stub->m_lineNames = QStringList({ "USB MIDI Device" });
    emit stub->configurationChanged();
    QCOMPARE(hub->status("pads"), QString("No pad connected"));
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));

    // Back, and patched: set up. The MIDI box still is not.
    stub->m_lineNames = QStringList({ "USB MIDI Device", "DualSense Wireless Controller" });
    emit stub->configurationChanged();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 1));
    QCOMPARE(hub->status("pads"), QString("1 pad connected and set up"));
    QCOMPARE(hub->status("devices"), QString("USB MIDI Device: not set up"));
    QVERIFY(iom->setInputPatch(1, stub->name(), QString(), 0));
    QCOMPARE(hub->status("devices"), QString("Every connected device is set up"));
}

void ControlMapUi_Test::theSurfacesStatusFollowsTheShow()
{
    Scene *a = scene("Warm");
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy changed(&page, &ShowControlSyncPage::summaryChanged);
    QCOMPARE(hub->status("map"), QString("No triggers learned"));

    cm->setBinding({ 0, 1, ControlMap::function(a->id()), ControlMap::Toggle });
    QCOMPARE(hub->status("map"), QString("1 trigger learned"));
    QVERIFY(changed.count() >= 1);
    QCOMPARE(page.summary().first().at(0), QString("surfaces"));
    QVERIFY(page.summary().first().at(2).startsWith("1 trigger learned"));

    // The stop is not a trigger: it has its own line.
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::Toggle });
    QCOMPARE(hub->status("map"), QString("1 trigger learned"));
    QVERIFY(!hub->status("estop").contains("not learned"));
    QVERIFY(hub->status("estop").startsWith("Emergency stop:"));

    cm->setBinding({ 0, 2, ControlMap::function(a->id()), ControlMap::Toggle });
    QCOMPARE(hub->status("map"), QString("1 trigger learned"));   // the same scene: moved, not added

    m_doc->webAccess()->setStatus(ShowWebAccess::Running, QStringLiteral("http://127.0.0.1:9999/"));
    QVERIFY(hub->status("web").startsWith("Web access on"));
}

void ControlMapUi_Test::surfacesOffKeepsTheStop()
{
    // The rows are Control ▸ Control Surfaces…'s (the whole page here); Connections keeps a pointer.
    ControlSurfacesPanel full(m_doc);
    full.show();
    ControlSurfacesPanel *hub = &full;
    const auto restore = qScopeGuard([]() { ShowFeatures::instance()->reset(); });
    ShowFeatures::instance()->setOn(ShowFeatures::ControlSurfaces, false);
    QVERIFY(hub->findChild<QLabel *>("surfacesFeatureOff")->isVisibleTo(hub));
    QVERIFY(hub->findChild<QLabel *>("surfacesFeatureOff")->text().contains("Tabs & Features"));
    QCOMPARE(hub->status("map"), QString("Off for this show"));
    QCOMPARE(hub->status("encoder"), QString("Off for this show"));
    QVERIFY(!hub->setUpButton("map")->isEnabled());
    QVERIFY(!hub->setUpButton("encoder")->isEnabled());
    // The stop row stays, with its button.
    QVERIFY(hub->setUpButton("estop")->isEnabled());
    QVERIFY(hub->status("estop").startsWith("Emergency stop"));
    hub->showTab(QStringLiteral("surfacesJobsPage"));    // the emergency stop is on Triggers & Jobs
    QVERIFY(hub->findChild<QWidget *>("surfaceEmergencyStopSetUp")->isVisibleTo(hub));

    ShowFeatures::instance()->setOn(ShowFeatures::ControlSurfaces, true);
    QVERIFY(hub->setUpButton("map")->isEnabled());
    QVERIFY(!hub->findChild<QLabel *>("surfacesFeatureOff")->isVisibleTo(hub));
}

/* With QLC_SHOT_DIR: the hub at three sizes (UX review). */
void ControlMapUi_Test::surfacesShots()
{
    const QByteArray dir = qgetenv("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(QString::fromLocal8Bit(dir));
    // A PMJ patched with its feedback line: its row says what its lamps mean.
    if (IOPluginStub *stub = loadStub(m_doc))
    {
        InputOutputMap *iom = m_doc->inputOutputMap();
        QLCInputProfile *pmj = iom->profile(QStringLiteral("PMJ Black 1"));
        if (pmj == nullptr)
        {
            pmj = new QLCInputProfile();
            pmj->setManufacturer("PMJ");
            pmj->setModel("Black 1");
            QVERIFY(iom->addProfile(pmj));
        }
        QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0, pmj->name()));
        QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 0, true));
    }
    InputOutputManager mgr(nullptr, m_doc);
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlPage();
        mgr.findChild<ConnectionsTree *>()->selectShowControlRow(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(QDir(QString::fromLocal8Bit(dir))
                                    .absoluteFilePath(QString("surfaces-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
}

/* Cancel in the collision box leaves both triggers exactly as they were.
   It used to put the dialog back on its own control but leave Works at
   the place that was refused: OK then bound it there and replaced the
   trigger that had it, without a word. */
void ControlMapUi_Test::cancelInTheCollisionBoxLeavesBothTriggers()
{
    QList<quint32> cues;
    placesShow(m_doc, &cues);
    Scene *warm = scene("Warm");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(strobe->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    const QList<ControlMap::Binding> before = cm->bindings();
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        // Works moved onto Warm's place: refused.
        d.setPlace(ControlMap::everywhere());
        QVERIFY(box->isRefusing());
        QVERIFY2(box->text().contains("Warm"), qPrintable(box->text()));
        QTest::mouseClick(box->cancelButton(), Qt::LeftButton);
        QVERIFY(!box->isRefusing());
        // Back where it was, and OK changes nothing.
        QCOMPARE(d.place(), ControlMap::inCue(cues.at(1)));
        QVERIFY(d.hasControl());
        d.accept();
    }
    QCOMPARE(cm->bindings(), before);
    // OK straight after a refused place (no Cancel) never takes it either.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(strobe->id()));
        d.setPlace(ControlMap::everywhere());
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        d.accept();
        QVERIFY(d.result() != QDialog::Accepted);
    }
    QCOMPARE(cm->bindings(), before);
}

/* A trigger whose place was deleted, or whose place is from a newer
   version: the hub's Triggers by place row and the table say so. */
void ControlMapUi_Test::theHubSaysAPlaceDeletedOrFromANewerVersion()
{
    QList<quint32> cues;
    placesShow(m_doc, &cues);
    Scene *warm = scene("Warm");
    Scene *strobe = scene("Strobe");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(strobe->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    QVERIFY(m_doc->showTree()->removeCue(cues.at(1)));
    QCOMPARE(cm->binding(ControlMap::function(strobe->id()))->place.scope, ControlMap::ProductionPlace);
    const QByteArray xml =
        QString("<ControlMap><Trigger Universe=\"0\" Channel=\"61\" Target=\"Function\" ID=\"%1\" "
                "Scope=\"Effect\" ScopeOf=\"3\"/></ControlMap>").arg(warm->id()).toUtf8();
    // Loaded beside the first (as a show would have them both).
    ControlMap::Binding strobeB = *cm->binding(ControlMap::function(strobe->id()));
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->binding(ControlMap::function(warm->id()))->place.scope, ControlMap::NewerPlace);
    cm->setBinding(strobeB);
    QVERIFY(m_doc->showTree()->removeCue(cues.at(0)));      // nothing of it to widen: still said

    ShowControlSyncPage page(m_doc);
    page.resize(1000, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    ControlSurfacesPanel *hub = page.surfaces();
    hub->refresh();
    QVERIFY(!hub->findChild<QLabel *>("surfacePlacesStatus")->isHidden());
    const QString text = hub->status("places");
    QVERIFY2(text.contains("place from a newer version"), qPrintable(text));
    QVERIFY2(text.contains("it never fires here"), qPrintable(text));

    // The widened one: said in the table's Works and the hub (set again by
    // loadXML above, so widened anew here).
    QVERIFY(m_doc->showTree()->undo());
    QVERIFY(m_doc->showTree()->undo());
    QVERIFY(m_doc->showTree()->cue(cues.at(1)) != nullptr);
    cm->setPlace(ControlMap::function(strobe->id()), ControlMap::inCue(cues.at(1)));
    QVERIFY(m_doc->showTree()->removeCue(cues.at(1)));
    hub->refresh();
    QVERIFY2(hub->status("places").contains("which was deleted"), qPrintable(hub->status("places")));
    ControlMapPanel panel(m_doc);
    panel.show();
    QTableWidget *table = panel.table();
    bool saidWidened = false, saidNewer = false;
    for (int row = 0; row < table->rowCount(); ++row)
    {
        QComboBox *works = qobject_cast<QComboBox *>(table->cellWidget(row, 2));
        QVERIFY(works != nullptr);
        saidWidened |= works->toolTip().contains("which was deleted");
        saidNewer |= works->toolTip().contains("newer version");
    }
    QVERIFY(saidWidened);
    QVERIFY(saidNewer);
}

/* Move It Here takes a control from all its owners or none: one that can't
   let go leaves every one with its control (it used to release the first
   ones, then fail, leaving the control with no owner at all). */
void ControlMapUi_Test::moveItHereIsAllOrNothing()
{
    Scene *warm = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    QList<ControlOwners::Owner> owners = ControlOwners::owners(m_doc, 0, 60);
    QCOMPARE(owners.count(), 1);
    // A widget input whose widget is gone: it can't let go.
    ControlOwners::Owner gone;
    gone.kind = ControlOwners::VCInput;
    gone.thing = QStringLiteral("Button");
    QVERIFY(!ControlOwners::canRelease(m_doc, gone));
    QVERIFY(!ControlOwners::releaseAll(m_doc, owners + QList<ControlOwners::Owner>{ gone }));
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);

    // One fails half-way (the same trigger twice: gone by the second): the
    // speed master released before it gets its control back, and the trigger.
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setInput(0, SpeedMasters::TapControl, 0, 60);
    owners = ControlOwners::owners(m_doc, 0, 60);
    QCOMPARE(owners.count(), 2);
    ControlOwners::Owner trigger;
    for (const ControlOwners::Owner &o : std::as_const(owners))
        if (o.kind == ControlOwners::Trigger)
            trigger = o;
    QVERIFY(!ControlOwners::releaseAll(m_doc, owners + QList<ControlOwners::Owner>{ trigger }));
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);
    QCOMPARE(cm->binding(ControlMap::function(warm->id()))->channel, 60u);
    quint32 u = 99, ch = 99;
    QVERIFY(sm->input(0, SpeedMasters::TapControl, &u, &ch));
    QCOMPARE(u, 0u);
    QCOMPARE(ch, 60u);
    // All can: all released.
    QVERIFY(ControlOwners::releaseAll(m_doc, owners));
    QVERIFY(cm->binding(ControlMap::function(warm->id())) == nullptr);
    QVERIFY(!sm->input(0, SpeedMasters::TapControl, &u, &ch));
}

/* The encoder bank's preset, Custom turned back on and another universe
   hand it a whole run of controls: asked as a Learn asks, refused with the
   same box (it used to take them without asking). */
void ControlMapUi_Test::anEncoderPresetAsksWhoHasItsControls()
{
    Scene *warm = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    EncoderBank *enc = cm->encoderBank();
    const QString key = EncoderBank::presetKeys().first();
    EncoderBank::Device d;
    d.universe = 0;
    QVERIFY(EncoderBank::preset(key, &d));
    QVERIFY(d.encoders >= 0 && d.encoderCount >= 3);
    const quint32 taken = quint32(d.encoders) + 2;
    cm->setBinding({ 0, taken, ControlMap::function(warm->id()), ControlMap::Toggle });

    ControlMapPanel panel(m_doc);
    panel.show();
    QComboBox *preset = panel.findChild<QComboBox *>("encoderPreset");
    const int at = preset->findData(key);
    QVERIFY(at >= 0);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderPreset", Q_ARG(int, at)));
    ControlCollisionBox *box = panel.encoderCollision();
    QVERIFY2(box->isRefusing() && box->text().contains("Scene: Warm (Control Map)"), qPrintable(box->text()));
    QVERIFY(!enc->isEnabled());
    QCOMPARE(enc->device().encoders, -1);
    // Cancel: nothing changes.
    box->cancelButton()->click();
    QVERIFY(!enc->isEnabled());
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);
    QCOMPARE(preset->currentData().toString(), QString());
    // Again, Move It Here: the trigger lets go, the preset is set.
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderPreset", Q_ARG(int, at)));
    QVERIFY(box->isRefusing());
    box->moveButton()->click();
    QVERIFY(cm->binding(ControlMap::function(warm->id())) == nullptr);
    QVERIFY(enc->isEnabled());
    QCOMPARE(enc->presetKey(), key);

    // Off, a trigger learned on one of its controls, then Custom on again: refused.
    enc->setEnabled(false);
    cm->setBinding({ 0, taken, ControlMap::function(warm->id()), ControlMap::Toggle });
    const int custom = preset->findData(QStringLiteral("custom"));
    QVERIFY(custom >= 0);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderPreset", Q_ARG(int, custom)));
    QVERIFY(box->isRefusing());
    QVERIFY(!enc->isEnabled());
    box->cancelButton()->click();
    QVERIFY(!enc->isEnabled());
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);

    // On, another universe where a trigger has one of its controls: refused.
    cm->removeBinding(ControlMap::function(warm->id()));
    enc->setEnabled(true);
    QVERIFY(enc->isEnabled());
    cm->setBinding({ 1, taken, ControlMap::function(warm->id()), ControlMap::Toggle });
    panel.refresh();
    QComboBox *universe = panel.findChild<QComboBox *>("encoderUniverse");
    QVERIFY(universe->count() > 1);
    universe->setCurrentIndex(1);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderEdited"));
    QVERIFY(box->isRefusing());
    QCOMPARE(enc->device().universe, 0u);
    box->cancelButton()->click();
    QCOMPARE(enc->device().universe, 0u);
    QCOMPARE(universe->currentIndex(), 0);
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);
}

/* A run refused for two owners on two of its controls names each with its
   own control (it used to put both under the first taken control). */
void ControlMapUi_Test::anEncoderRefusalNamesEachOwnersControl()
{
    Scene *warm = scene("Warm");
    Scene *cool = scene("Cool");
    ControlMap *cm = m_doc->controlMap();
    EncoderBank *enc = cm->encoderBank();
    EncoderBank::Device dev;
    dev.universe = 0;
    dev.encoders = 16;
    dev.encoderCount = 8;
    enc->setDevice(dev, QStringLiteral("custom"));
    cm->setBinding({ 0, 41, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 44, ControlMap::function(cool->id()), ControlMap::Toggle });

    ControlMapPanel panel(m_doc);
    panel.show();
    QAction *pushes = panel.findChild<QAction *>("encoderLearnPushes");
    QVERIFY(pushes != nullptr);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderLearnMore", Q_ARG(QAction *, pushes)));
    cm->handleInput(0, 40, 127);
    ControlCollisionBox *box = panel.encoderCollision();
    QVERIFY(box->isRefusing());
    const QString text = box->text();
    const QString c41 = ControlOwners::controlName(m_doc, 0, 41);
    const QString c44 = ControlOwners::controlName(m_doc, 0, 44);
    QVERIFY2(text.contains(QString("%1 already does Scene: Warm (Control Map)").arg(c41)), qPrintable(text));
    QVERIFY2(text.contains(QString("%1 already does Scene: Cool (Control Map)").arg(c44)), qPrintable(text));
    QVERIFY2(!text.contains(QString("%1 already does Scene: Warm (Control Map) and").arg(c41)), qPrintable(text));
    cm->handleInput(0, 40, 0);
}

/* One picker for many presets (Speed Dial, Matrix, XY Pad): Move It Here
   for preset A, then preset B selected (the picker shows B's source), then
   OK -- the control preset A keeps is still taken from its trigger. Two
   moves for two presets take both controls; a move whose preset then
   learned another control takes nothing. */
void ControlMapUi_Test::aMoveForEachPresetIsTakenOnOk()
{
    Scene *a = scene("Warm");
    Scene *b = scene("Cool");
    Scene *c = scene("Blue");
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    new VirtualConsole(nullptr, m_doc);
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    const ControlMap::Target warm = ControlMap::function(a->id());
    const ControlMap::Target cool = ControlMap::function(b->id());
    const ControlMap::Target blue = ControlMap::function(c->id());
    cm->setBinding({ 0, 60, warm, ControlMap::Toggle });
    cm->setBinding({ 0, 61, cool, ControlMap::Toggle });
    cm->setBinding({ 0, 62, blue, ControlMap::Toggle });

    QDialog dlg;
    QVBoxLayout *lay = new QVBoxLayout(&dlg);
    InputSelectionWidget *isw = new InputSelectionWidget(m_doc, &dlg);
    lay->addWidget(isw);
    // As the Properties windows keep a preset's source: the picker's own.
    QSharedPointer<QLCInputSource> presetA;
    QSharedPointer<QLCInputSource> presetB(new QLCInputSource(0, 80));
    QSharedPointer<QLCInputSource> presetC(new QLCInputSource(0, 81));
    QSharedPointer<QLCInputSource> *editing = &presetA;
    connect(isw, &InputSelectionWidget::inputValueChanged, &dlg, [&]() { *editing = isw->inputSource(); });
    auto hear = [&](quint32 ch) {
        isw->m_autoDetectInputButton->setChecked(true);
        emit iom->inputValueChanged(0, ch, 127);
        isw->m_autoDetectInputButton->setChecked(false);
    };

    hear(60);                                   // preset A: Warm's control
    QVERIFY(isw->collisionBox()->isRefusing());
    isw->collisionBox()->moveButton()->click();
    QCOMPARE(presetA->channel(), 60u);

    editing = &presetB;                         // preset B selected
    isw->setInputSource(presetB);
    hear(61);                                   // Cool's control
    QVERIFY(isw->collisionBox()->isRefusing());
    isw->collisionBox()->moveButton()->click();
    QCOMPARE(presetB->channel(), 61u);

    editing = &presetC;                         // preset C: moved, then changed its mind
    isw->setInputSource(presetC);
    hear(62);
    QVERIFY(isw->collisionBox()->isRefusing());
    isw->collisionBox()->moveButton()->click();
    hear(63);                                   // a free control
    QCOMPARE(presetC->channel(), 63u);

    isw->setInputSource(presetB);               // another preset showing at OK
    editing = &presetB;
    QVERIFY(cm->binding(warm) != nullptr && cm->binding(cool) != nullptr);
    dlg.accept();
    QVERIFY2(cm->binding(warm) == nullptr, "preset A's control still fires Warm too");
    QVERIFY2(cm->binding(cool) == nullptr, "preset B's control still fires Cool too");
    QVERIFY2(cm->binding(blue) != nullptr && cm->binding(blue)->channel == 62u,
             "Blue lost its control though preset C let it go");
}

/* An encoder-bank Learn heard on another universe moves the whole bank
   there: its other controls (pushes, Next bank...) are asked there too,
   as a universe chosen in the box is, not only the run just heard. */
void ControlMapUi_Test::anEncoderLearnOnAnotherUniverseAsksForTheWholeBank()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    EncoderBank *enc = cm->encoderBank();
    EncoderBank::Device dev;
    dev.universe = 0;
    dev.encoders = 0;
    dev.encoderCount = 8;
    dev.pushes = 32;
    dev.bankNext = 50;
    enc->setDevice(dev, QStringLiteral("custom"));
    QVERIFY(enc->isEnabled());
    const ControlMap::Target warm = ControlMap::function(a->id());
    cm->setBinding({ 1, 50, warm, ControlMap::Toggle });   // the second controller

    ControlMapPanel panel(m_doc);
    panel.show();
    ControlCollisionBox *box = panel.encoderCollision();

    // Encoders turned on universe 2: CC 0-7 are free there, its CC 50 is not.
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderLearn"));
    QVERIFY(cm->isListening());
    cm->handleInput(1, 0, 127);
    QVERIFY2(box->isRefusing() && box->text().contains("Scene: Warm (Control Map)"), qPrintable(box->text()));
    QCOMPARE(enc->device().universe, 0u);          // not moved
    QCOMPARE(enc->device().bankNext, 50);
    cm->handleInput(1, 0, 0);
    box->moveButton()->click();
    QVERIFY(cm->binding(warm) == nullptr);
    QCOMPARE(enc->device().universe, 1u);
    QCOMPARE(enc->device().encoders, 0);

    // Next bank learned back on universe 1: the encoders there are a trigger's.
    cm->setBinding({ 0, 3, warm, ControlMap::Toggle });
    QAction *next = panel.findChild<QAction *>("encoderLearnNext");
    QVERIFY(next != nullptr);
    QVERIFY(QMetaObject::invokeMethod(&panel, "slotEncoderLearnMore", Q_ARG(QAction *, next)));
    cm->handleInput(0, 90, 127);
    QVERIFY2(box->isRefusing() && box->text().contains("Scene: Warm (Control Map)"), qPrintable(box->text()));
    QCOMPARE(enc->device().universe, 1u);
    QCOMPARE(enc->device().bankNext, 50);
    cm->handleInput(0, 90, 0);
}

/****************************************************************************
 * Phase F (CONTROL_SURFACES_EVAL.md §6, board Q324)
 ****************************************************************************/

namespace
{
/** The stub plugin as universe 0's input, as a game pad: @a roles by
 *  channel, @a kind its family. Cleared by the guard it returns (the
 *  plugin is one object for the whole test program). */
IOPluginStub *padStub(Doc *doc, const QMap<quint32, QString> &roles, const QString &kind)
{
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    if (doc->ioPluginCache()->plugins().isEmpty())
        return nullptr;
    IOPluginStub *stub = static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
    stub->m_channelRoles = roles;
    stub->m_deviceKind = kind;
    if (!doc->inputOutputMap()->setInputPatch(0, stub->name(), QString(), 0))
        return nullptr;
    return stub;
}

/** Selects the item of @a box whose text is @a text; false: none. */
bool chooseText(QComboBox *box, const QString &text)
{
    const int i = box->findText(text);
    if (i < 0)
        return false;
    box->setCurrentIndex(i);
    return true;
}
}

/* A cue list's one Learn Trigger… learns its GO or its Back (When pressed),
   each a target of its own: both on one list, each on its own control. */
void ControlMapUi_Test::aListLearnsItsGoAndItsBack()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    ControlMap *cm = m_doc->controlMap();
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QComboBox *mode = d.findChild<QComboBox *>("learnMode");
        QStringList items;
        for (int i = 0; i < mode->count(); ++i)
            items << mode->itemText(i);
        QCOMPARE(items, (QStringList{ "GO", "GO while held", "Back", "Stop the list" }));
        QVERIFY(chooseText(mode, "Back"));
        QCOMPARE(d.target(), ControlMap::cueListBack(listId));
        QVERIFY(d.findChild<QLabel *>("learnTarget")->text().contains("Back: Act 1"));
        cm->handleInput(0, 12, 127);
        QVERIFY(d.hasControl());
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QVERIFY(cm->binding(ControlMap::cueListBack(listId)) != nullptr);
    QVERIFY(cm->binding(ControlMap::cueList(listId)) == nullptr);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 12u);
    cm->handleInput(0, 12, 0);

    // Only the Back bound: the list's item says so, and the window opens on it.
    QWidget owner;
    QMenu menu;
    QAction *a = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::cueList(listId), &owner);
    QVERIFY(a != nullptr);
    QVERIFY2(a->text().startsWith("Trigger: "), qPrintable(a->text()));
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QCOMPARE(d.target(), ControlMap::cueListBack(listId));
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), 12u);
        QComboBox *mode = d.findChild<QComboBox *>("learnMode");
        QCOMPARE(mode->currentText(), QString("Back"));
        // GO now: the Back's control is not offered for it (one job per control).
        QVERIFY(chooseText(mode, "GO"));
        QCOMPARE(d.target(), ControlMap::cueList(listId));
        QVERIFY(!d.hasControl());
        QVERIFY(!d.findChild<QPushButton *>("learnRemove")->isVisibleTo(&d));
        // Pressed there anyway: refused, naming the Back.
        cm->handleInput(0, 12, 127);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box->isRefusing() && box->text().contains("Back: Act 1"), qPrintable(box->text()));
        box->cancelButton()->click();
        cm->handleInput(0, 12, 0);
        cm->handleInput(0, 10, 127);
        QVERIFY(d.hasControl());
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    // Both, each on its own control.
    QCOMPARE(cm->count(), 2);
    QCOMPARE(cm->binding(ControlMap::cueList(listId))->channel, 10u);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 12u);

    // The table offers Back's own modes on its row.
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    bool backRow = false;
    for (int r = 0; r < panel.table()->rowCount(); ++r)
    {
        QTableWidgetItem *t = panel.table()->item(r, 1);
        if (t == nullptr || t->text() != "Back: Act 1")
            continue;
        backRow = true;
        QComboBox *how = qobject_cast<QComboBox *>(panel.table()->cellWidget(r, 3));
        QVERIFY(how != nullptr);
        QCOMPARE(how->count(), 2);
        QCOMPARE(how->itemText(0), QString("Back"));
        QCOMPARE(how->itemText(1), QString("Stop the list"));
    }
    QVERIFY(backRow);

    /* A Back set to Stop the list (as the table allows) opens on Stop the
       list and stays a Back that stops: OK with nothing changed keeps it,
       never a Back that steps back a cue. */
    QVERIFY(cm->removeBinding(ControlMap::cueList(listId)));
    QVERIFY(cm->setMode(ControlMap::cueListBack(listId), ControlMap::StopOnly));
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QCOMPARE(d.target(), ControlMap::cueListBack(listId));
        QCOMPARE(d.mode(), ControlMap::StopOnly);
        QCOMPARE(d.findChild<QComboBox *>("learnMode")->currentText(), QString("Stop the list"));
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), 12u);
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->mode, ControlMap::StopOnly);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 12u);
    QVERIFY(cm->binding(ControlMap::cueList(listId)) == nullptr);

    // A Back made a stop in the window: still the Back, on its own control.
    QVERIFY(cm->setMode(ControlMap::cueListBack(listId), ControlMap::Toggle));
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QComboBox *mode = d.findChild<QComboBox *>("learnMode");
        QCOMPARE(mode->currentText(), QString("Back"));
        QVERIFY(chooseText(mode, "Stop the list"));
        QCOMPARE(d.target(), ControlMap::cueListBack(listId));
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), 12u);
        QVERIFY(chooseText(mode, "Back"));
        QCOMPARE(d.target(), ControlMap::cueListBack(listId));
        QCOMPARE(d.mode(), ControlMap::Toggle);
        QVERIFY(chooseText(mode, "Stop the list"));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->mode, ControlMap::StopOnly);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 12u);
    QVERIFY(cm->binding(ControlMap::cueList(listId)) == nullptr);
}

/* A GO (or a Back, or a hit) learned on a fader is refused at Learn: the
   fader's every move would be a press. The emergency stop's own rule tells
   it (different values with no 0 between); a scene may still have a fader. */
void ControlMapUi_Test::goOnFaderRefused()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    ControlMap *cm = m_doc->controlMap();
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QLabel *note = d.findChild<QLabel *>("learnNote");
        // CC 10, 20, 30 arrive: a fader moving.
        for (int v : { 10, 20, 30 })
            cm->handleInput(0, 7, uchar(v));
        QVERIFY(!d.hasControl());
        QVERIFY(!ok->isEnabled());
        QVERIFY2(note->text().contains("fader") && note->text().contains("takes a button"),
                 qPrintable(note->text()));
        QVERIFY(cm->isListening());             // still waiting for a button
        // A button is taken.
        cm->handleInput(0, 188, 127);
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), 188u);
        QVERIFY(ok->isEnabled());
        QVERIFY(note->text().isEmpty());
        d.reject();
    }
    QVERIFY(cm->isEmpty());
    cm->handleInput(0, 188, 0);

    // A hit too.
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(hit));
        d.show();
        for (int v : { 10, 20, 30 })
            cm->handleInput(0, 8, uchar(v));
        QVERIFY(!d.hasControl());
        QVERIFY2(d.findChild<QLabel *>("learnNote")->text().contains("a hit fires on a press"),
                 qPrintable(d.findChild<QLabel *>("learnNote")->text()));
        d.reject();
    }

    // A scene may have a fader (a press starts it, the move is the one press).
    Scene *a = scene("Warm");
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        for (int v : { 10, 20, 30 })
            cm->handleInput(0, 9, uchar(v));
        QVERIFY(d.hasControl());
        QCOMPARE(d.channel(), 9u);
        d.reject();
    }
}

/* A latching button sends one value per press (on, then 0 at the next):
   heard at Learn, a Toggle becomes Start only, said. A mode chosen by hand
   is kept (Stop only, Momentary, a list's Stop the list), said. A momentary
   button -- let go at once, or held a while each press -- is not flagged. */
void ControlMapUi_Test::blackoutRefusesALatchingButtonOrAFader()
{
    /* Q369 review: Blackout's hold is met by a brush on a latching button
       (its "on" stays on), and every move of a fader is a press: Learn
       refuses both, says why, and goes on listening. */
    ControlMap *cm = m_doc->controlMap();
    cm->setLatchGapMs(100);
    cm->setLatchHoldMs(300);
    auto gap = qScopeGuard([cm]() { cm->setLatchGapMs(400); cm->setLatchHoldMs(1500); });
    const ControlMap::Target blackout = ControlMap::job(ControlMap::BlackoutTarget);
    {
        ControlLearnDialog d(m_doc, blackout);
        d.show();
        QLabel *note = d.findChild<QLabel *>("learnNote");
        cm->handleInput(0, 70, 127);
        QTest::qWait(350);
        cm->handleInput(0, 70, 0);
        QTest::qWait(350);
        cm->handleInput(0, 70, 127);
        QVERIFY2(note->text().contains("latching button") && note->text().contains("momentary"),
                 qPrintable(note->text()));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QVERIFY2(cm->binding(blackout) == nullptr, "Blackout was learned on a latching button");
    {
        ControlLearnDialog d(m_doc, blackout);
        d.show();
        QLabel *note = d.findChild<QLabel *>("learnNote");
        // A fader: different values with no 0 between, quickly.
        cm->handleInput(0, 71, 20);
        cm->handleInput(0, 71, 40);
        cm->handleInput(0, 71, 60);
        QVERIFY2(note->text().contains("fader or knob") && note->text().contains("Blackout"), qPrintable(note->text()));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QVERIFY2(cm->binding(blackout) == nullptr, "Blackout was learned on a fader");
    cm->handleInput(0, 71, 0);
    cm->handleInput(0, 70, 0);
}

void ControlMapUi_Test::latchingButtonSuggestsStartOnly()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setLatchGapMs(100);
    cm->setLatchHoldMs(300);
    auto gap = qScopeGuard([cm]() { cm->setLatchGapMs(400); cm->setLatchHoldMs(1500); });
    // On, 0 a press later, on a press later.
    auto latch = [cm](quint32 ch) {
        cm->handleInput(0, ch, 127);
        QTest::qWait(350);
        cm->handleInput(0, ch, 0);
        QTest::qWait(350);
        cm->handleInput(0, ch, 127);
    };
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        QLabel *note = d.findChild<QLabel *>("learnNote");
        cm->handleInput(0, 50, 127);
        QCOMPARE(d.mode(), ControlMap::Toggle);
        QTest::qWait(350);
        cm->handleInput(0, 50, 0);
        QTest::qWait(350);
        cm->handleInput(0, 50, 127);
        QCOMPARE(d.mode(), ControlMap::StartOnly);
        QVERIFY2(note->text().contains("latching button") && note->text().contains("Start only"),
                 qPrintable(note->text()));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->mode, ControlMap::StartOnly);
    QVERIFY(cm->removeBinding(ControlMap::function(a->id())));

    // Stop only and Momentary, chosen first: kept, and said.
    for (ControlMap::Mode chosen : { ControlMap::StopOnly, ControlMap::Momentary })
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        QVERIFY(chooseText(d.findChild<QComboBox *>("learnMode"),
                           ControlMap::modeName(chosen, ControlMap::FunctionTarget)));
        QCOMPARE(d.mode(), chosen);
        latch(chosen == ControlMap::StopOnly ? 52 : 53);
        QCOMPARE(d.mode(), chosen);
        const QString text = d.findChild<QLabel *>("learnNote")->text();
        QVERIFY2(text.contains("latching button") && text.contains("kept"), qPrintable(text));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QCOMPARE(cm->binding(ControlMap::function(a->id()))->mode, chosen);
        QVERIFY(cm->removeBinding(ControlMap::function(a->id())));
    }

    // A list's Stop the list: kept, never a GO.
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    {
        ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
        d.show();
        QVERIFY(chooseText(d.findChild<QComboBox *>("learnMode"), "Stop the list"));
        QCOMPARE(d.mode(), ControlMap::StopOnly);
        latch(54);
        QCOMPARE(d.mode(), ControlMap::StopOnly);
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    QCOMPARE(cm->binding(ControlMap::cueList(listId))->mode, ControlMap::StopOnly);
    QVERIFY(cm->removeBinding(ControlMap::cueList(listId)));

    // A momentary button: on and off at once, then on -- nothing said.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        cm->handleInput(0, 51, 127);
        cm->handleInput(0, 51, 0);
        QTest::qWait(150);
        cm->handleInput(0, 51, 127);
        QCOMPARE(d.mode(), ControlMap::Toggle);
        QVERIFY(!d.findChild<QLabel *>("learnNote")->text().contains("latching"));
        d.reject();
    }

    // A momentary button held a while each press (past the gap): still Toggle.
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        cm->handleInput(0, 55, 127);
        QTest::qWait(150);
        cm->handleInput(0, 55, 0);
        QTest::qWait(150);
        cm->handleInput(0, 55, 127);
        QTest::qWait(150);
        cm->handleInput(0, 55, 0);
        QCOMPARE(d.mode(), ControlMap::Toggle);
        QVERIFY(!d.findChild<QLabel *>("learnNote")->text().contains("latching"));
        d.reject();
    }
}

/* Q324: a game pad's buttons and triggers are its Run map. A single-press
   show trigger there is refused, naming what the control does on the pad in
   its own words; the pad cannot give it up. Nothing else on the pad's
   controls is asked, and a show never lists them as two jobs. */
void ControlMapUi_Test::padRunButtonRefused()
{
    Scene *a = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    const QMap<quint32, QString> roles = { { 6, "lb" }, { 7, "a" }, { 8, "b" }, { 11, "lt" }, { 12, "rt" },
                                           { 20, "dpad_up" } };
    IOPluginStub *stub = padStub(m_doc, roles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });
    QVERIFY(m_doc->programmer()->isPadUniverse(0));

    ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
    d.show();
    cm->handleInput(0, 7, 255);
    ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
    QVERIFY2(box->isRefusing() && box->text().contains("Cross on the pad: GO with L2 held")
             && box->text().contains("the pad's Run map"), qPrintable(box->text()));
    QVERIFY2(box->text().contains("without the arm and the safety"), qPrintable(box->text()));
    QVERIFY(!box->moveButton()->isVisibleTo(&d));      // the pad can't give it up
    QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
    QVERIFY(!ControlOwners::releaseAll(m_doc, box->owners()));
    {
        // Who has it, in full (UX-36): "… · can't be taken", never "can't …".
        QCoreApplication::processEvents();
        d.adjustSize();
        QCoreApplication::processEvents();
        QTreeWidget *list = d.findChild<QTreeWidget *>("assignControls");
        QTreeWidgetItem *row = list->currentItem();
        QVERIFY(row != nullptr && row->text(1).endsWith("can't be taken"));
        const int text = QFontMetrics(row->font(1)).horizontalAdvance(row->text(1));
        QVERIFY2(list->header()->sectionSize(1) > text,
                 qPrintable(QString("%1: column %2 < text %3").arg(row->text(1))
                                .arg(list->header()->sectionSize(1)).arg(text)));
    }
    box->cancelButton()->click();
    cm->handleInput(0, 7, 0);

    // The safety, the arm, the hit and a tool's button, each named.
    auto job = [this](quint32 ch) {
        const QList<ControlOwners::Owner> o = ControlOwners::owners(m_doc, 0, ch);
        return o.count() == 1 && o.first().kind == ControlOwners::Pad && !o.first().movable
               ? o.first().thing : QString();
    };
    QVERIFY2(job(11).contains("L2 on the pad: the safety"), qPrintable(job(11)));
    QVERIFY2(job(6).contains("L1 on the pad: the arm, with R1"), qPrintable(job(6)));
    QVERIFY2(job(12).contains("R2 on the pad: the armed hit (hits fire by their place)"), qPrintable(job(12)));
    QVERIFY2(job(8).contains("Circle on the pad: Back with L2 held"), qPrintable(job(8)));
    QVERIFY2(!job(20).isEmpty(), "a D-pad button is the pad's too");
    QVERIFY(job(30).isEmpty());                     // no role: not the pad's

    // The stop is refused there too; a Virtual Console input is not asked.
    ControlOwners::Owner stop;
    stop.kind = ControlOwners::EmergencyStop;
    stop.target = ControlMap::emergencyStop();
    QCOMPARE(ControlOwners::others(m_doc, 0, 7, stop).count(), 1);
    ControlOwners::Owner vc;
    vc.kind = ControlOwners::VCInput;
    QVERIFY(ControlOwners::others(m_doc, 0, 7, vc).isEmpty());
    // Not the show's: never a collision in the hub.
    QVERIFY(ControlOwners::collisions(m_doc).isEmpty());

    // An Xbox pad says it in its own words.
    stub->m_deviceKind = "xbox";
    QVERIFY2(job(7).contains("A on the pad: GO with LT held"), qPrintable(job(7)));

    // Windows runs no cues from the pad: no Run map, so no Pad owner and a
    // trigger on a pad button is not refused.
    PadRun::setPlatformForTest(PadRun::PlatformRefused);
    auto restore = qScopeGuard([]() { PadRun::setPlatformForTest(PadRun::PlatformAuto); });
    QVERIFY(job(7).isEmpty());
    QVERIFY(ControlOwners::owners(m_doc, 0, 7).isEmpty());
    QVERIFY(ControlOwners::others(m_doc, 0, 7, stop).isEmpty());
}

namespace
{
/** A show with a hit (Stab, of the production) and the pad on universe 0
 *  (its A on 7, LT on 11, RT on 12). */
struct PadShow
{
    quint32 prod = 0, list = 0, cue = 0, hit = 0;
};

PadShow padShow(Doc *doc)
{
    PadShow p;
    ShowTreeController *st = doc->showTree();
    p.prod = st->addProduction("Show");
    p.list = st->addCueList(p.prod, "Act 1");
    p.cue = st->addCue(p.list, -1, "Top");
    p.hit = st->addHit(ShowTree::HitScope::Production, p.prod, "Stab");
    return p;
}

const QMap<quint32, QString> kPadRoles = { { 6, "lb" }, { 7, "a" }, { 8, "b" }, { 11, "lt" }, { 12, "rt" } };
}

void ControlMapUi_Test::padRtTakesAHitOnly()
{
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    IOPluginStub *stub = padStub(m_doc, kPadRoles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });

    // A hit: RT pulled is the pad's RT, free, and OK takes it.
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(p.hit));
        d.show();
        cm->handleInput(0, 12, 255);
        QCOMPARE(d.universe(), ControlMap::PadUniverse);
        QCOMPARE(d.channel(), ControlMap::PadRtChannel);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(!box->isRefusing(), qPrintable(box->text()));
        QLabel *heard = d.findChild<QLabel *>("learnHeard");
        QVERIFY2(heard != nullptr && heard->text().contains("Pad RT (R2)"), qPrintable(heard->text()));
        QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QVERIFY(ok->isEnabled());
        ok->click();
        cm->handleInput(0, 12, 0);
    }
    const ControlMap::Binding *b = cm->binding(ControlMap::hit(p.hit));
    QVERIFY(b != nullptr);
    QCOMPARE(b->universe, ControlMap::PadUniverse);
    QCOMPARE(b->channel, ControlMap::PadRtChannel);
    QVERIFY(cm->bindingsOn(0, 12).isEmpty());          // never the pad's own universe
    // Its menu item says where it is.
    {
        QMenu menu;
        QAction *a = ControlLearnDialog::addTo(&menu, m_doc, ControlMap::hit(p.hit), nullptr);
        QVERIFY2(a != nullptr && a->text().contains("Pad RT (R2)"), qPrintable(a ? a->text() : QString()));
    }

    // Another pad button, for a hit too: refused, as every pad button is.
    const quint32 other = m_doc->showTree()->addHit(ShowTree::HitScope::Production, p.prod, "Swell");
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(other));
        d.show();
        cm->handleInput(0, 7, 255);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box->isRefusing() && box->text().contains("the pad's Run map"), qPrintable(box->text()));
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        box->cancelButton()->click();
        cm->handleInput(0, 7, 0);
    }
    // RT for a cue list, a cue, a scene: refused, saying RT fires hits only.
    Scene *warm = scene("Warm");
    for (const ControlMap::Target &t : { ControlMap::cueList(p.list), ControlMap::cue(p.cue),
                                         ControlMap::function(warm->id()) })
    {
        ControlLearnDialog d(m_doc, t);
        d.show();
        cm->handleInput(0, 12, 255);
        QVERIFY(d.universe() == 0 && d.channel() == 12);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(box->isRefusing() && box->text().contains("fires hits only"), qPrintable(box->text()));
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        QVERIFY(!box->moveButton()->isVisibleTo(&d));
        box->cancelButton()->click();
        cm->handleInput(0, 12, 0);
        QVERIFY(cm->binding(t) == nullptr);
    }
    // The stop: refused there too.
    ControlOwners::Owner stop;
    stop.kind = ControlOwners::EmergencyStop;
    stop.target = ControlMap::emergencyStop();
    QCOMPARE(ControlOwners::others(m_doc, 0, 12, stop).count(), 1);
    // Only the hit is on RT.
    QCOMPARE(cm->bindingsOn(ControlMap::PadUniverse, ControlMap::PadRtChannel).count(), 1);

    // A trigger on the pad's own control (a show made on Windows, a hand
    // edit): kept, never fired by one press -- no arm, no safety.
    cm->setBinding({ 0, 7, ControlMap::function(warm->id()), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    QSignalSpy fired(cm, &ControlMap::fired);
    cm->handleInput(0, 7, 255);
    cm->handleInput(0, 7, 0);
    QCOMPARE(fired.count(), 0);
    QVERIFY(cm->armedOn(0, 7).isEmpty());
    QVERIFY(cm->bindingOn(0, 7) == nullptr);
    const QString why = cm->padControlReason(*cm->binding(ControlMap::function(warm->id())));
    QVERIFY2(why.contains("game pad's control") && why.contains("never fired here"), qPrintable(why));
    // The pad gone (unpatched): still refused -- a late value must not fire it.
    m_doc->inputOutputMap()->setInputPatch(0, QString(), QString(), 0);
    stub->m_channelRoles.clear();
    QVERIFY(!cm->padControlReason(*cm->binding(ControlMap::function(warm->id()))).isEmpty());
    cm->handleInput(0, 7, 255);
    cm->handleInput(0, 7, 0);
    QCOMPARE(fired.count(), 0);

    /* The pad patched after the trigger exists (review 3, MUST): refused
       from its first press, as one made on a pad already there. */
    QVERIFY(cm->removeBinding(ControlMap::function(warm->id())));
    cm->setBinding({ 1, 7, ControlMap::function(warm->id()), ControlMap::Toggle });
    QVERIFY(cm->padControlReason(*cm->binding(ControlMap::function(warm->id()))).isEmpty());
    stub->m_channelRoles = kPadRoles;
    stub->m_deviceKind = "dualsense";
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, stub->name(), QString(), 0));
    QVERIFY(!cm->padControlReason(*cm->binding(ControlMap::function(warm->id()))).isEmpty());
    cm->handleInput(1, 7, 255);
    cm->handleInput(1, 7, 0);
    QCOMPARE(fired.count(), 0);
    QVERIFY(cm->bindingOn(1, 7) == nullptr);
    // A board that is no pad patched there instead: its control fires again.
    stub->m_channelRoles.clear();
    stub->m_deviceKind.clear();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, stub->name(), QString(), 1));
    QVERIFY(cm->padControlReason(*cm->binding(ControlMap::function(warm->id()))).isEmpty());
    QVERIFY(cm->bindingOn(1, 7) != nullptr);
    m_doc->inputOutputMap()->setInputPatch(1, QString(), QString(), 0);
    m_doc->setMode(Doc::Design);
}

void ControlMapUi_Test::padRtIsShownWithoutArming()
{
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    PadRun *run = m_doc->programmer()->padRun();
    auto off = qScopeGuard([run]() { run->setEnabled(false, false); });
    const QString arrow = QString::fromUtf8("Hit ▸ ");
    QVERIFY(!run->isArmed());

    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    QTableWidget *t = panel.table();
    auto rowOf = [t](const QString &control) {
        for (int r = 0; r < t->rowCount(); ++r)
            if (t->item(r, 0) != nullptr && t->item(r, 0)->text() == control)
                return r;
        return -1;
    };
    // The pad not running the show, nothing on RT: no line for it.
    QCOMPARE(t->rowCount(), 0);
    // The pad's Run role on: RT's default, one read-only line.
    run->setEnabled(true, false);
    int r = rowOf("Pad RT (R2)");
    QVERIFY(r >= 0);
    QVERIFY(t->isVisible());
    QCOMPARE(t->item(r, 1)->text(), QString("the armed hit at the show's place (default)"));
    QVERIFY(!(t->item(r, 1)->flags() & Qt::ItemIsSelectable));
    QVERIFY(t->cellWidget(r, 2) == nullptr && t->cellWidget(r, 3) == nullptr);   // nothing to change
    // Remove on it removes nothing.
    t->selectRow(r);
    panel.findChild<QPushButton *>("controlMapRemove")->click();
    QVERIFY(rowOf("Pad RT (R2)") >= 0);

    // The Controller Test's picture: RT says the armed hit.
    ControllerTestPanel test(m_doc);
    test.resize(1000, 700);
    test.show();
    QCoreApplication::processEvents();
    QCOMPARE(test.picture()->roleNote(GamepadRole::RightTrigger), QString("the armed hit"));
    QVERIFY2(test.picture()->nameLine(GamepadRole::RightTrigger).contains("the armed hit"),
             qPrintable(test.picture()->nameLine(GamepadRole::RightTrigger)));
    const QImage before = test.picture()->grab().toImage();

    // The hit's page: no Pad RT yet.
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QVERIFY(view.selectNode(p.hit));
    QLabel *firedBy = view.findChild<QLabel *>("stLookFiredBy");
    QVERIFY(firedBy != nullptr);
    QVERIFY2(!firedBy->text().contains("Pad RT"), qPrintable(firedBy->text()));

    // Stab on RT, everywhere: its row; the default line stays (Stab is a
    // hit of its production, so outside it RT fires the armed hit).
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(p.hit), ControlMap::Toggle });
    QCOMPARE(t->rowCount(), 2);
    QCOMPARE(t->item(0, 0)->text(), QString("Pad RT (R2)"));
    QCOMPARE(t->item(0, 1)->text(), QString("Hit: Stab"));
    QComboBox *mode = qobject_cast<QComboBox *>(t->cellWidget(0, 3));
    QVERIFY(mode != nullptr && !mode->isEnabled());      // RT acts one way
    QVERIFY2(t->item(0, 4)->text().contains("fires now"), qPrintable(t->item(0, 4)->text()));
    QCOMPARE(test.picture()->roleNote(GamepadRole::RightTrigger), arrow + "Stab");
    QVERIFY(test.picture()->nameLine(GamepadRole::RightTrigger).contains(arrow + "Stab"));
    QCoreApplication::processEvents();
    QVERIFY(test.picture()->grab().toImage() != before);   // drawn, not just held
    QTRY_VERIFY2(firedBy->text().contains("Pad RT (R2)"), qPrintable(firedBy->text()));
    // A hit armed everywhere, on RT everywhere: RT always fires it, no default line.
    const quint32 always = m_doc->showTree()->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Always");
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(always), ControlMap::Toggle },
                   true);
    QCOMPARE(t->rowCount(), 2);
    QCOMPARE(rowOf("Pad RT (R2)"), 0);
    for (int i = 0; i < t->rowCount(); ++i)
        QVERIFY(t->item(i, 1)->text() != QString("the armed hit at the show's place (default)"));
    QVERIFY(cm->removeBinding(ControlMap::hit(always)));
    QCOMPARE(t->rowCount(), 2);

    // In the cue only: its row with its place, and the default line for the rest.
    QVERIFY(cm->setPlace(ControlMap::hit(p.hit), ControlMap::inCue(p.cue)));
    QCOMPARE(t->rowCount(), 2);
    QComboBox *place = qobject_cast<QComboBox *>(t->cellWidget(0, 2));
    QVERIFY2(place != nullptr && place->currentText().contains("cue"), qPrintable(place->currentText()));
    r = rowOf("Pad RT (R2)");
    QCOMPARE(t->item(t->rowCount() - 1, 1)->text(), QString("the armed hit at the show's place (default)"));
    QCOMPARE(t->item(t->rowCount() - 1, 2)->text(), QString("Everywhere else"));
    // The cue is not live: RT fires the armed hit now, and says so.
    QCOMPARE(test.picture()->roleNote(GamepadRole::RightTrigger), QString("the armed hit"));
    QTRY_VERIFY2(firedBy->text().contains("Pad RT (R2) in cue"), qPrintable(firedBy->text()));
}

/* A hit on RT and on a board control at once (Q440): Learn keeps the other
   one, both show, and removing one leaves the other. */
void ControlMapUi_Test::rtAndABoardControlOnOneHit()
{
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    IOPluginStub *stub = padStub(m_doc, kPadRoles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });
    const ControlMap::Target hit = ControlMap::hit(p.hit);
    const quint32 key = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    auto learnRt = [&]() {
        ControlLearnDialog d(m_doc, hit);
        d.show();
        cm->handleInput(0, 12, 255);
        QCOMPARE(d.universe(), ControlMap::PadUniverse);
        ControlCollisionBox *box = d.findChild<ControlCollisionBox *>("controlCollision");
        QVERIFY2(!box->isRefusing(), qPrintable(box->text()));
        d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        cm->handleInput(0, 12, 0);
    };

    // A key first; RT assigned over it keeps the key.
    cm->setBinding({ ControlMap::KeyboardUniverse, key, hit, ControlMap::Toggle });
    learnRt();
    QCOMPARE(cm->count(), 2);
    QVERIFY(cm->bindingIn(hit, true) != nullptr);
    QVERIFY(cm->bindingIn(hit, false) != nullptr);
    QCOMPARE(cm->bindingIn(hit, false)->channel, key);

    // Both under Fired by, and a row each in the Control Map table.
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QVERIFY(view.selectNode(p.hit));
    QLabel *firedBy = view.findChild<QLabel *>("stLookFiredBy");
    QVERIFY(firedBy != nullptr);
    QTRY_VERIFY2(firedBy->text().contains("Pad RT (R2)") && firedBy->text().contains("Key"),
                 qPrintable(firedBy->text()));
    ControlMapPanel panel(m_doc);
    panel.resize(900, 400);
    panel.show();
    QTableWidget *t = panel.table();
    int rt = -1, board = -1;
    for (int r = 0; r < t->rowCount(); ++r)
    {
        const QString c = t->item(r, 0)->text();
        if (c == "Pad RT (R2)" && t->item(r, 1)->text().startsWith("Hit"))     // not RT's default line
            rt = r;
        else if (c.startsWith("Key"))
            board = r;
    }
    QVERIFY(rt >= 0 && board >= 0 && rt != board);

    // Removing the RT row leaves the key.
    t->selectRow(rt);
    panel.findChild<QPushButton *>("controlMapRemove")->click();
    QVERIFY(cm->bindingIn(hit, true) == nullptr);
    QVERIFY(cm->bindingIn(hit, false) != nullptr);
    QTRY_VERIFY2(!firedBy->text().contains("Pad RT"), qPrintable(firedBy->text()));
    // A board key assigned over RT-only keeps RT: RT again, then the key.
    learnRt();
    QCOMPARE(cm->count(), 2);
    // Remove Trigger in the dialog, with RT showing, removes RT only.
    {
        ControlLearnDialog d(m_doc, hit);
        d.show();
        cm->handleInput(0, 12, 255);
        QCOMPARE(d.universe(), ControlMap::PadUniverse);
        QPushButton *rm = d.findChild<QPushButton *>("learnRemove");
        QVERIFY(rm != nullptr);
        rm->click();
        cm->handleInput(0, 12, 0);
    }
    QVERIFY(cm->bindingIn(hit, true) == nullptr);
    QVERIFY(cm->bindingIn(hit, false) != nullptr);
    // A hit armed and in Operate: the key fires it, RT is never needed.
    QVERIFY(cm->removeBinding(hit));
    QVERIFY(cm->isEmpty());
}

/* Move It Here takes only the control asked for from a hit that is on RT and
   on a key (Q440), and its undo puts only that back; Learn refuses a place
   the hit's other control has no room at. */
void ControlMapUi_Test::moveItHereLeavesTheHitsOtherControl()
{
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target a = ControlMap::hit(p.hit);
    const quint32 other = m_doc->showTree()->addHit(ShowTree::HitScope::Production, p.prod, "Swell");
    const quint32 key = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, key, a, ControlMap::Toggle });
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, a, ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    // Another hit asks for RT: A is the one owner there, with its RT control.
    ControlOwners::Owner self;
    self.kind = ControlOwners::Trigger;
    self.target = ControlMap::hit(other);
    const QList<ControlOwners::Owner> owners = ControlOwners::others(m_doc, ControlMap::PadUniverse,
                                                                     ControlMap::PadRtChannel, self);
    QCOMPARE(owners.count(), 1);
    QCOMPARE(owners.first().universe, ControlMap::PadUniverse);
    QVERIFY(ControlOwners::canRelease(m_doc, owners.first()));
    const std::function<void()> undo = ControlOwners::releaseAllUndoable(m_doc, owners);
    QVERIFY(undo);
    QVERIFY(cm->bindingIn(a, true) == nullptr);
    QVERIFY(cm->bindingIn(a, false) != nullptr);          // the key survives
    undo();
    QVERIFY(cm->bindingIn(a, true) != nullptr);           // and only RT is put back
    QCOMPARE(cm->count(), 2);
    // The key's owner: taking the key leaves RT.
    const QList<ControlOwners::Owner> keyOwners = ControlOwners::others(m_doc, ControlMap::KeyboardUniverse, key, self);
    QCOMPARE(keyOwners.count(), 1);
    QVERIFY(ControlOwners::releaseAll(m_doc, keyOwners));
    QVERIFY(cm->bindingIn(a, false) == nullptr);
    QVERIFY(cm->bindingIn(a, true) != nullptr);
    cm->setBinding({ ControlMap::KeyboardUniverse, key, a, ControlMap::Toggle });

    // Learn: RT for A, in the list, where the key's other hit already works in the list: refused, said.
    cm->removeAll();
    cm->setBinding({ ControlMap::KeyboardUniverse, key, a, ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, key, ControlMap::hit(other), ControlMap::Toggle,
                     ControlMap::inList(p.list) });
    IOPluginStub *stub = padStub(m_doc, kPadRoles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });
    ControlLearnDialog d(m_doc, a);
    d.show();
    cm->handleInput(0, 12, 255);
    cm->handleInput(0, 12, 0);
    QCOMPARE(d.universe(), ControlMap::PadUniverse);
    QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(ok->isEnabled());                        // everywhere: the key has room
    QVERIFY2(!d.partnerNote().isEmpty(), "says the key also fires it");
    QComboBox *place = d.findChild<QComboBox *>("learnPlace");
    QVERIFY(place != nullptr);
    int inList = -1;
    for (int i = 0; i < place->count() && inList < 0; ++i)
    {
        place->setCurrentIndex(i);
        if (d.place() == ControlMap::inList(p.list))
            inList = i;
    }
    QVERIFY(inList >= 0);
    place->setCurrentIndex(inList);
    QVERIFY2(!d.partnerRefusal().isEmpty(), "key has Swell at that place");
    QVERIFY(!ok->isEnabled());
    QLabel *note = d.findChild<QLabel *>("learnNote");
    if (note != nullptr)
        QVERIFY2(note->text().contains("Swell"), qPrintable(note->text()));
}

/* With QLC_SHOT_DIR: the hit's Fired by and the Control Map table with a hit
   on a board key and on RT (Q440). Uses only setBinding, so it runs on the
   build before (RT then replaced the key) for the before shot. */
void ControlMapUi_Test::rtAndBoardShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    IOPluginStub *stub = padStub(m_doc, kPadRoles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });
    PadRun *run = m_doc->programmer()->padRun();
    run->setEnabled(true, false);
    auto off = qScopeGuard([run]() { run->setEnabled(false, false); });
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier),
                     ControlMap::hit(p.hit), ControlMap::Toggle });
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(p.hit), ControlMap::Toggle });
    const QSize sz(1280, 800);
    auto save = [&dir](QWidget *w, const QString &name) {
        QCoreApplication::processEvents();
        QVERIFY(w->grab().save(dir.absoluteFilePath(name + QStringLiteral("-1280x800.png"))));
    };
    ShowTreeView view(nullptr, m_doc);
    view.resize(sz);
    view.show();
    QCoreApplication::processEvents();
    view.tree()->expandAll();
    QVERIFY(view.selectNode(p.hit));
    save(&view, "rtboard-firedby");
    ControlSurfacesWindow *w = ControlSurfacesWindow::openControlMap(m_doc, nullptr, QStringLiteral("map"));
    QVERIFY(w != nullptr);
    w->resize(sz);
    w->show();
    save(w, "rtboard-map");
    // The UX review's ask: the Control Map at 1024x640, the rows not elided.
    w->resize(1024, 640);
    QCoreApplication::processEvents();
    QVERIFY(w->grab().save(dir.absoluteFilePath(QStringLiteral("rtboard-map-1024x640.png"))));
    w->close();
}

/* With QLC_SHOT_DIR: the pad's RT in the Learn dialog, the Control Map
   table, the Controller Test's picture and the hit's page (Q439), at three
   sizes. On a build before RT took a hit, the same screens as they were. */
void ControlMapUi_Test::padRtShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    const PadShow p = padShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    IOPluginStub *stub = padStub(m_doc, kPadRoles, "dualsense");
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    auto clear = qScopeGuard([stub]() {
        stub->m_channelRoles.clear();
        stub->m_deviceKind.clear();
    });
    PadRun *run = m_doc->programmer()->padRun();
    run->setEnabled(true, false);
    auto off = qScopeGuard([run]() { run->setEnabled(false, false); });
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    auto save = [&dir](QWidget *w, const QString &name, const QSize &sz) {
        QCoreApplication::processEvents();
        QVERIFY(w->grab().save(dir.absoluteFilePath(QString("%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height()))));
    };
    // Learn on the hit, RT pulled.
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(p.hit));
        d.show();
        cm->handleInput(0, 12, 255);
        cm->handleInput(0, 12, 0);
        d.adjustSize();
        save(&d, "padrt-learn", QSize(d.width(), d.height()));
        d.reject();
    }
#ifdef CONTROLMAP_HAS_PAD_RT
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(p.hit), ControlMap::Toggle,
                     ControlMap::inCue(p.cue) });
#endif
    ControlSurfacesWindow *w = ControlSurfacesWindow::openControlMap(m_doc, nullptr, QStringLiteral("map"));
    QVERIFY(w != nullptr);
    ControllerTestPanel test(m_doc);
    ShowTreeView view(nullptr, m_doc);
    for (const QSize &sz : sizes)
    {
        w->resize(sz);
        w->show();
        save(w, "padrt-map", sz);
        test.resize(sz);
        test.show();
        save(&test, "padrt-picture", sz);
        view.resize(sz);
        view.show();
        QCoreApplication::processEvents();
        view.tree()->expandAll();
        QVERIFY(view.selectNode(p.hit));
        save(&view, "padrt-hitpage", sz);
    }
    w->close();
}

/* A computer key the app already uses has an owner too: named, never moved. */
void ControlMapUi_Test::keyboardOwnerNamesTheShortcut()
{
    QWidget window;
    QAction *save = new QAction("&Save Show", &window);
    save->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    window.addAction(save);
    const quint32 ctrlS = ControlMap::keyChannel(Qt::Key_S, Qt::ControlModifier);
    const QList<ControlOwners::Owner> owners = ControlOwners::owners(m_doc, ControlMap::KeyboardUniverse, ctrlS);
    QCOMPARE(owners.count(), 1);
    QCOMPARE(owners.first().kind, ControlOwners::Keyboard);
    QVERIFY(!owners.first().movable);
    QCOMPARE(owners.first().thing, QString("the shortcut for Save Show"));
    const QString why = ControlOwners::refusal(m_doc, ControlMap::KeyboardUniverse, ctrlS, owners);
    QVERIFY2(why.contains("already does the shortcut for Save Show") && why.contains("choose another key"),
             qPrintable(why));
    // An edit key, and a free key.
    const quint32 del = ControlMap::keyChannel(Qt::Key_Delete, Qt::NoModifier);
    QVERIFY(ControlOwners::owners(m_doc, ControlMap::KeyboardUniverse, del).first().thing.contains("edit key"));
    QVERIFY(ControlOwners::owners(m_doc, ControlMap::KeyboardUniverse,
                                  ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier)).isEmpty());
    // A trigger is refused there; the refusal sentence the Learn shows is unchanged.
    ControlOwners::Owner self;
    self.kind = ControlOwners::Trigger;
    self.target = ControlMap::function(1);
    QCOMPARE(ControlOwners::others(m_doc, ControlMap::KeyboardUniverse, ctrlS, self).count(), 1);
    QVERIFY(KeyTriggers::refusal(ctrlS).contains("already the shortcut for Save Show"));
}

void ControlMapUi_Test::phaseFShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    ControlMap *cm = m_doc->controlMap();
    cm->setLatchGapMs(100);
    cm->setLatchHoldMs(300);
    auto gap = qScopeGuard([cm]() { cm->setLatchGapMs(400); cm->setLatchHoldMs(1500); });
    IOPluginStub *stub = nullptr;
    auto clear = qScopeGuard([&stub]() {
        if (stub != nullptr)
        {
            stub->m_channelRoles.clear();
            stub->m_deviceKind.clear();
        }
    });

    // Each window as it sits on a screen of each size.
    auto shoot = [&](const QString &name, const std::function<void(ControlLearnDialog &)> &drive,
                     const ControlMap::Target &target) {
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            QWidget screen;
            screen.resize(sz);
            screen.setAutoFillBackground(true);
            ControlLearnDialog d(m_doc, target, &screen);
            d.setWindowFlags(Qt::Widget);
            screen.show();
            d.show();
            if (!QTest::qWaitForWindowExposed(&screen))
                return false;
            drive(d);
            QCoreApplication::processEvents();
            d.adjustSize();
            d.move((sz.width() - d.width()) / 2, (sz.height() - d.height()) / 3);
            const bool ok = screen.grab().save(
                dir.absoluteFilePath(QString("%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height())));
            d.reject();
            cm->stopListening();
            if (!ok)
                return false;
        }
        return true;
    };
    // A list's Back chosen, its control heard.
    QVERIFY(shoot("learn-back", [&](ControlLearnDialog &d) {
        chooseText(d.findChild<QComboBox *>("learnMode"), "Back");
        cm->handleInput(0, 12, 127);
        cm->handleInput(0, 12, 0);
    }, ControlMap::cueList(listId)));
    // A GO on a fader: refused, said.
    QVERIFY(shoot("learn-go-fader", [&](ControlLearnDialog &) {
        for (int v : { 10, 20, 30 })
            cm->handleInput(0, 7, uchar(v));
    }, ControlMap::cueList(listId)));
    // A latching button: Start only, said.
    Scene *a = scene("Warm wash");
    QVERIFY(shoot("learn-latching", [&](ControlLearnDialog &) {
        cm->handleInput(0, 50, 127);
        QTest::qWait(350);
        cm->handleInput(0, 50, 0);
        QTest::qWait(350);
        cm->handleInput(0, 50, 127);
    }, ControlMap::function(a->id())));
    // A latching button on a Stop only chosen by hand: kept, said.
    QVERIFY(shoot("learn-latching-kept", [&](ControlLearnDialog &d) {
        chooseText(d.findChild<QComboBox *>("learnMode"), "Stop only");
        cm->handleInput(0, 56, 127);
        QTest::qWait(350);
        cm->handleInput(0, 56, 0);
        QTest::qWait(350);
        cm->handleInput(0, 56, 127);
    }, ControlMap::function(a->id())));
    // A pad's Cross: refused, named as the pad's GO.
    stub = padStub(m_doc, { { 7, "a" }, { 11, "lt" } }, "dualsense");
    QVERIFY(stub != nullptr);
    QVERIFY(shoot("learn-pad", [&](ControlLearnDialog &) {
        cm->handleInput(0, 7, 255);
        cm->handleInput(0, 7, 0);
    }, ControlMap::function(a->id())));
}

/* Phase R: the stop learned on a universe with no input: the hub's stop line
   says so, instead of the operator finding out by pressing it. */
void ControlMapUi_Test::hubSaysTheStopsDeviceIsMissing()
{
    ShowControlSyncPage page(m_doc);
    ControlSurfacesPanel *hub = page.surfaces();
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY2(hub->status("estop").contains("universe 1 has no input patched, so it stops nothing until it is back"),
             qPrintable(hub->status("estop")));
    QVERIFY(hub->statusWarns("estop"));             // amber, an open warning
    cm->removeAll();
    QCOMPARE(hub->status("estop"), QString("Emergency stop: not learned"));
    QVERIFY(!hub->statusWarns("estop"));
}

/* With QLC_SHOT_DIR: the hub with the stop's device missing at three sizes,
   and the repatch warning. */
void ControlMapUi_Test::recoveryShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Main");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::Toggle });
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    InputOutputManager mgr(nullptr, m_doc);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlPage();
        mgr.findChild<ConnectionsTree *>()->selectShowControlRow(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(dir.absoluteFilePath(QString("recovery-hub-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    // The repatch warning, over the window.
    bool shot = false;
    QTimer t;
    t.setInterval(20);
    connect(&t, &QTimer::timeout, &t, [&]() {
        for (QWidget *w : QApplication::topLevelWidgets())
        {
            QMessageBox *box = qobject_cast<QMessageBox *>(w);
            if (box == nullptr || !box->isVisible())
                continue;
            shot = box->grab().save(dir.absoluteFilePath("recovery-repatch-warning.png"));
            for (QAbstractButton *b : box->buttons())
                if (box->buttonRole(b) == QMessageBox::RejectRole)
                    b->click();
            return;
        }
    });
    t.start();
    QVERIFY(!InputDeviceNotices::confirmRepatch(&mgr, m_doc, 0, QStringLiteral("nanoKONTROL2")));
    QVERIFY(shot);
    cm->removeAll();
}

/****************************************************************************
 * Phase A: Assign to Control… (CONTROL_SURFACES_EVAL §6, §7; Q310, Q325)
 ****************************************************************************/

namespace
{
/** The row of the Assign window's list that is selected, as "control | who". */
QString selectedRow(ControlLearnDialog &d)
{
    QTreeWidget *list = d.findChild<QTreeWidget *>("assignControls");
    if (list == nullptr || list->currentItem() == nullptr)
        return QString();
    return list->currentItem()->text(0) + " | " + list->currentItem()->text(1);
}
}

/* The window is Draw the Desk's, as a list: a press or a move of a control
   selects its row and fires NOTHING -- no trigger, no widget, no master
   hears it while the window is open -- in Design and in Operate. Closed,
   presses reach the show again. */
void ControlMapUi_Test::pressSelectsFiresNothing()
{
    ShowTreeController *st = m_doc->showTree();
    st->addProduction("Show");
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    Scene *warm = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 61, "House lights");
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy heardByShow(iom, &InputOutputMap::showInputValueChanged);
    QSignalSpy fired(cm, &ControlMap::fired);
    auto pressesHeard = [&heardByShow]() {
        int n = 0;
        for (const QList<QVariant> &args : std::as_const(heardByShow))
            n += args.at(2).toUInt() > 0 ? 1 : 0;
        return n;
    };
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        const QString tag = mode == Doc::Design ? "Design" : "Operate";
        {
            ControlLearnDialog d(m_doc, ControlMap::hit(hit));
            d.show();
            heardByShow.clear();
            fired.clear();
            // The scene's control: its row selected, the scene not started.
            emit iom->inputValueChanged(0, 60, 127);
            QCOMPARE(d.selectedChannel(), 60u);
            QVERIFY2(selectedRow(d).contains("Warm"), qPrintable(tag + ": " + selectedRow(d)));
            emit iom->inputValueChanged(0, 60, 0);
            // The widget's control: selected; the widget hears no press.
            emit iom->inputValueChanged(0, 61, 127);
            QCOMPARE(d.selectedChannel(), 61u);
            QVERIFY2(selectedRow(d).contains("House lights"), qPrintable(tag + ": " + selectedRow(d)));
            emit iom->inputValueChanged(0, 61, 0);
            // A fader moving: one row, selected, nothing hears it.
            for (int v : { 10, 20, 30 })
                emit iom->inputValueChanged(0, 7, uchar(v));
            QCOMPARE(d.selectedChannel(), 7u);
            QCOMPARE(pressesHeard(), 0);
            QCOMPARE(fired.count(), 0);
            QVERIFY2(!warm->isRunning(), qPrintable(tag));
            d.reject();
        }
        cm->handleInput(0, 7, 0);
        // Closed: a press reaches the show's listeners again.
        heardByShow.clear();
        emit iom->inputValueChanged(0, 61, 127);
        emit iom->inputValueChanged(0, 61, 0);
        QCOMPARE(pressesHeard(), 1);
    }
    m_doc->setMode(Doc::Design);
}

/* Review 053-a: a fader's 0 is a position, not a release. Pulled to the
   bottom while Assign to Control… is open -- stepping down or in one jump --
   no show listener hears it (a submaster or the Grand Master fallback would
   go to 0: a live blackout). Round 2: when the window closes each control
   moved meanwhile is heard where it ended up, without moving it again, so a
   submaster is not left at its old level and a button held across the
   opening is let go. */
void ControlMapUi_Test::faderToZeroFiresNothing()
{
    const quint32 hit = m_doc->showTree()->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy heardByShow(iom, &InputOutputMap::showInputValueChanged);
    auto heardOn = [&heardByShow](quint32 channel) {
        int n = 0;
        for (const QList<QVariant> &args : std::as_const(heardByShow))
            n += args.at(1).toUInt() == channel ? 1 : 0;
        return n;
    };
    auto lastOn = [&heardByShow](quint32 channel) {
        int v = -1;
        for (const QList<QVariant> &args : std::as_const(heardByShow))
            if (args.at(1).toUInt() == channel)
                v = int(args.at(2).toUInt());
        return v;
    };
    for (Doc::Mode mode : { Doc::Operate, Doc::Design })
    {
        m_doc->setMode(mode);
        const QString tag = mode == Doc::Design ? "Design" : "Operate";
        // Up at 50, a fader at 50 and a button held: heard, before the window.
        heardByShow.clear();
        emit iom->inputValueChanged(0, 7, 50);
        emit iom->inputValueChanged(0, 9, 50);
        emit iom->inputValueChanged(0, 61, 127);
        QCOMPARE(heardOn(7), 1);
        QCOMPARE(heardOn(9), 1);
        QCOMPARE(heardOn(61), 1);
        {
            ControlLearnDialog d(m_doc, ControlMap::hit(hit));
            d.show();
            heardByShow.clear();
            // Pulled to the bottom: found in the list, nothing hears it.
            for (int v : { 40, 20, 5, 0 })
                emit iom->inputValueChanged(0, 7, uchar(v));
            QCOMPARE(d.selectedChannel(), 7u);
            QCOMPARE(heardOn(7), 0);
            // Slammed from 50 to 0 in one message: nothing either.
            emit iom->inputValueChanged(0, 9, 0);
            QCOMPARE(d.selectedChannel(), 9u);
            QVERIFY2(heardOn(9) == 0, qPrintable(tag));
            // A fader flicked up from 0 and back: nothing either.
            emit iom->inputValueChanged(0, 8, 90);
            emit iom->inputValueChanged(0, 8, 0);
            QCOMPARE(heardOn(8), 0);
            // The button held across the opening let go: not yet.
            emit iom->inputValueChanged(0, 61, 0);
            QCOMPARE(heardByShow.count(), 0);
            d.reject();
        }
        // Closed, nothing moved again: each is heard where it is now.
        QVERIFY2(lastOn(7) == 0 && heardOn(7) == 1, qPrintable(tag));
        QVERIFY2(lastOn(9) == 0 && heardOn(9) == 1, qPrintable(tag));
        QVERIFY2(lastOn(61) == 0 && heardOn(61) == 1, qPrintable(tag));
        QCOMPARE(heardOn(8), 0);       // up and down again: nothing changed
        // And when it moves, as usual.
        heardByShow.clear();
        emit iom->inputValueChanged(0, 7, 30);
        QCOMPARE(heardOn(7), 1);
        emit iom->inputValueChanged(0, 7, 0);
    }
    m_doc->setMode(Doc::Design);
}

/* Review 053-a round 2 (UX-36): a control pressed that something else has
   is bold in the list (the collision shot), and its name is never cut:
   "Universe 1 · Channe…" with room to spare in the next column. */
void ControlMapUi_Test::aTakenControlFitsItsColumn()
{
    Scene *a = scene("Warm wash");
    ControlMap *cm = m_doc->controlMap();
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 60, "House lights");
    for (bool viaIom : { false, true })
    {
        ControlLearnDialog d(m_doc, ControlMap::function(a->id()));
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        if (viaIom)
            emit m_doc->inputOutputMap()->inputValueChanged(0, 60, 127);
        cm->handleInput(0, 60, 127);
        QCoreApplication::processEvents();
        d.adjustSize();
        QCoreApplication::processEvents();
        QTreeWidget *list = d.findChild<QTreeWidget *>("assignControls");
        QVERIFY(list != nullptr);
        QTreeWidgetItem *row = list->currentItem();
        QVERIFY(row != nullptr);
        QVERIFY2(row->font(0).bold(), qPrintable(row->text(0)));
        const int text = QFontMetrics(row->font(0)).horizontalAdvance(row->text(0));
        QVERIFY2(list->columnWidth(0) > text,
                 qPrintable(QString("%1: column %2 < text %3").arg(row->text(0)).arg(list->columnWidth(0)).arg(text)));
        d.reject();
        cm->handleInput(0, 60, 0);
    }
}

/* Before anything is pressed the list shows each control with who has it:
   a trigger, a Virtual Console widget; this one's own control as this one's. */
void ControlMapUi_Test::ownerShownBeforePress()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    const quint32 cue = st->addCue(listId, -1, "Top");
    Scene *warm = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 70, ControlMap::cue(cue), ControlMap::Toggle });
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 61, "House lights");

    ControlLearnDialog d(m_doc, ControlMap::cue(cue));
    d.show();
    QTreeWidget *list = d.findChild<QTreeWidget *>("assignControls");
    QVERIFY(list != nullptr && list->isVisibleTo(&d));
    QCOMPARE(d.windowTitle(), QString("Assign to Control"));
    QTreeWidgetItem *scene60 = d.rowOf(0, 60);
    QTreeWidgetItem *vc61 = d.rowOf(0, 61);
    QTreeWidgetItem *mine = d.rowOf(0, 70);
    QVERIFY(scene60 != nullptr && vc61 != nullptr && mine != nullptr);
    QVERIFY2(scene60->text(1).contains("Scene: Warm") && scene60->text(1).contains("Control Map"),
             qPrintable(scene60->text(1)));
    QVERIFY2(vc61->text(1).contains("House lights") && vc61->text(1).contains("Virtual Console"),
             qPrintable(vc61->text(1)));
    QVERIFY2(mine->text(1).contains("(this one)"), qPrintable(mine->text(1)));
    QVERIFY(mine->font(0).bold());
    // In universe and channel order.
    QVERIFY(list->indexOfTopLevelItem(scene60) < list->indexOfTopLevelItem(vc61));
    QVERIFY(list->indexOfTopLevelItem(vc61) < list->indexOfTopLevelItem(mine));
    // A click only finds a row: the press on the device chooses.
    list->setCurrentItem(scene60);
    QCOMPARE(d.channel(), 70u);
    d.reject();
}

/* A GO (or Back) on a cue list and a hit fire on a press: a fader is refused
   in words and its row says so; the window still listens for a button. A
   scene may still have one. (Phase F's refusal, now said in the list too.) */
void ControlMapUi_Test::faderRefusedForGoAndHit()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    ControlMap *cm = m_doc->controlMap();
    for (const ControlMap::Target &t : { ControlMap::cueList(listId), ControlMap::cueListBack(listId),
                                         ControlMap::hit(hit) })
    {
        ControlLearnDialog d(m_doc, t);
        d.show();
        for (int v : { 10, 20, 30 })
            cm->handleInput(0, 7, uchar(v));
        QVERIFY(!d.hasControl());
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        QLabel *note = d.findChild<QLabel *>("learnNote");
        QVERIFY2(note->text().contains("fader") && note->text().contains("takes a button"),
                 qPrintable(note->text()));
        QVERIFY(d.rowOf(0, 7) != nullptr);
        QVERIFY2(d.rowOf(0, 7)->text(1).contains("a fader"), qPrintable(d.rowOf(0, 7)->text(1)));
        QCOMPARE(d.selectedChannel(), 7u);
        QVERIFY(cm->isListening());
        cm->handleInput(0, 188, 127);
        QVERIFY(d.hasControl());
        QCOMPARE(d.selectedChannel(), 188u);
        d.reject();
        cm->handleInput(0, 188, 0);
        cm->handleInput(0, 7, 0);
    }
    QVERIFY(cm->isEmpty());
}

/* A latching button (on at one press, off at the next) heard on a hit: the
   window suggests setting it to momentary, in the note and on its row. */
void ControlMapUi_Test::latchingButtonSuggestsMomentary()
{
    ShowTreeController *st = m_doc->showTree();
    st->addProduction("Show");
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    ControlMap *cm = m_doc->controlMap();
    cm->setLatchGapMs(100);
    cm->setLatchHoldMs(300);
    auto gap = qScopeGuard([cm]() { cm->setLatchGapMs(400); cm->setLatchHoldMs(1500); });
    ControlLearnDialog d(m_doc, ControlMap::hit(hit));
    d.show();
    cm->handleInput(0, 50, 127);
    QTest::qWait(350);
    cm->handleInput(0, 50, 0);
    QTest::qWait(350);
    cm->handleInput(0, 50, 127);
    QVERIFY(d.hasControl());
    QLabel *note = d.findChild<QLabel *>("learnNote");
    QVERIFY2(note->text().contains("latching button") && note->text().contains("momentary"),
             qPrintable(note->text()));
    QVERIFY2(d.rowOf(0, 50)->text(1).contains("latching: set it to momentary"),
             qPrintable(d.rowOf(0, 50)->text(1)));
    d.reject();
    cm->handleInput(0, 50, 0);
}

/* A phone or Companion on the Run page: the window says a Stream Deck key is
   set in Companion (no key press will ever arrive here). Gone with it. */
void ControlMapUi_Test::companionHintOnRunClient()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Act 1");
    ShowWebAccess *web = m_doc->webAccess();
    auto none = qScopeGuard([web]() { web->setRunClients(0); });
    ControlLearnDialog d(m_doc, ControlMap::cueList(listId));
    d.show();
    QLabel *hint = d.findChild<QLabel *>("learnCompanionHint");
    QVERIFY(hint != nullptr);
    QVERIFY(!hint->isVisibleTo(&d));
    web->setRunClients(1);
    QVERIFY(hint->isVisibleTo(&d));
    QVERIFY2(hint->text().contains("Companion") && hint->text().contains("Stream Deck"),
             qPrintable(hint->text()));
    web->setRunClients(0);
    QVERIFY(!hint->isVisibleTo(&d));
    d.reject();
    // Opened with a client already there: said at once.
    web->setRunClients(2);
    ControlLearnDialog d2(m_doc, ControlMap::cueList(listId));
    d2.show();
    QVERIFY(d2.findChild<QLabel *>("learnCompanionHint")->isVisibleTo(&d2));
    d2.reject();
}

/* The Control surfaces hub: "Press or move any control" names who has it --
   or that it is free -- and presses there fire as usual (it is no learn). */
void ControlMapUi_Test::pressAnyControlNamesOwners()
{
    Scene *warm = scene("Warm");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 61, "House lights");
    ControlSurfacesPanel panel(m_doc);
    panel.resize(1000, 900);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    panel.showTab(QStringLiteral("surfacesMapPage"));   // the press-any line is on the Map tab
    QLabel *line = panel.findChild<QLabel *>("surfacesPressAny");
    QVERIFY(line != nullptr && line->isVisibleTo(&panel));
    QVERIFY2(panel.pressAnyText().startsWith("Press or move any control"), qPrintable(panel.pressAnyText()));
    InputOutputMap *iom = m_doc->inputOutputMap();
    emit iom->inputValueChanged(0, 61, 127);
    QVERIFY2(panel.pressAnyText().contains("House lights") && panel.pressAnyText().contains("Virtual Console"),
             qPrintable(panel.pressAnyText()));
    emit iom->inputValueChanged(0, 61, 0);
    emit iom->inputValueChanged(0, 60, 127);
    QVERIFY2(panel.pressAnyText().contains("Scene: Warm"), qPrintable(panel.pressAnyText()));
    emit iom->inputValueChanged(0, 60, 0);
    emit iom->inputValueChanged(0, 99, 127);
    QVERIFY2(panel.pressAnyText().contains("free") && panel.pressAnyText().contains("Assign to Control…"),
             qPrintable(panel.pressAnyText()));
    emit iom->inputValueChanged(0, 99, 0);
    QVERIFY(cm->binding(ControlMap::function(warm->id())) != nullptr);
}

/* With QLC_SHOT_DIR: the Assign window (its list before a press, a press
   selecting a taken control, the Companion line) and the hub's press line,
   at three sizes (UX review). */
void ControlMapUi_Test::phaseAShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir dir(QString::fromLocal8Bit(env));
    QDir().mkpath(dir.absolutePath());
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 listId = st->addCueList(prod, "Act 1");
    const quint32 cue = st->addCue(listId, -1, "Top");
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Staff slam");
    Scene *warm = scene("Warm wash");
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 60, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 62, ControlMap::cue(cue), ControlMap::Toggle });
    cm->setBinding({ 0, 64, ControlMap::cueListBack(listId), ControlMap::Toggle });
    auto vcGone = qScopeGuard([]() { delete VirtualConsole::instance(); });
    vcButtonOn(m_doc, 61, "House lights");
    ShowWebAccess *web = m_doc->webAccess();
    auto none = qScopeGuard([web]() { web->setRunClients(0); });
    InputOutputMap *iom = m_doc->inputOutputMap();

    auto shoot = [&](const QString &name, const std::function<void(ControlLearnDialog &)> &drive,
                     const ControlMap::Target &target) {
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            QWidget screen;
            screen.resize(sz);
            screen.setAutoFillBackground(true);
            ControlLearnDialog d(m_doc, target, &screen);
            d.setWindowFlags(Qt::Widget);
            screen.show();
            d.show();
            if (!QTest::qWaitForWindowExposed(&screen))
                return false;
            drive(d);
            QCoreApplication::processEvents();
            d.adjustSize();
            d.resize(qMin(d.width(), sz.width() - 40), qMin(d.height(), sz.height() - 40));
            d.move((sz.width() - d.width()) / 2, (sz.height() - d.height()) / 3);
            const bool ok = screen.grab().save(
                dir.absoluteFilePath(QString("%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height())));
            d.reject();
            cm->stopListening();
            if (!ok)
                return false;
        }
        return true;
    };
    QVERIFY(shoot("assign-list", [](ControlLearnDialog &) {}, ControlMap::hit(hit)));
    QVERIFY(shoot("assign-press-taken", [&](ControlLearnDialog &) {
        emit iom->inputValueChanged(0, 61, 127);
        cm->handleInput(0, 61, 127);
        emit iom->inputValueChanged(0, 61, 0);
        cm->handleInput(0, 61, 0);
    }, ControlMap::hit(hit)));
    QVERIFY(shoot("assign-companion", [&](ControlLearnDialog &) { web->setRunClients(1); },
                  ControlMap::cueList(listId)));
    web->setRunClients(0);

    /* In its real host: Control ▸ Control Surfaces… (the line is under a board's map on the Boards
       tab). A board must be set up for the map, and so for the line, to show. */
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
        QVERIFY(w != nullptr);
        w->resize(qMin(sz.width() - 100, 980), qMin(sz.height() - 110, 700));
        QCoreApplication::processEvents();
        emit iom->inputValueChanged(0, 61, 127);
        emit iom->inputValueChanged(0, 61, 0);
        QCoreApplication::processEvents();
        ControlSurfacesPanel *panel = w->panel();
        QVERIFY2(panel->pressAnyText().contains("House lights"), qPrintable(panel->pressAnyText()));
        QCoreApplication::processEvents();
        QVERIFY(w->grab().save(
            dir.absoluteFilePath(QString("hub-press-any-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        w->close();
        QCoreApplication::processEvents();
    }
}
