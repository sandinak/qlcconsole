/*
  Q Light Controller Plus - Unit test
  consolejobs_test.cpp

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
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QPainter>
#include <QSettings>
#include <QLabel>
#include <QMenu>
#include <QtTest>
#include <QDir>

#include "consolejobs_test.h"
#include <QSignalSpy>
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "qlcinputsource.h"
#include "vcbutton.h"
#include "vcframe.h"
#include "consolejobsoffer.h"
#include "desksetuppanel.h"
#include "controlsurfaceboards.h"
#include "surfacemap.h"
#include "qlcinputprofile.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "virtualconsole.h"
#include "showoperate.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "qlcfile.h"
#include "doc.h"

using D = DeskRecord;
using CM = ControlMap;

namespace
{
const quint32 kBlind = 185;     // F4
const quint32 kBlackout = 187;  // F6
const quint32 kFreeKey = 136;   // SOLO 1: a key the type gives no job (LOOP is Record into Cue)

QAbstractButton *button(QMessageBox *box, const char *name)
{
    return box != nullptr ? box->findChild<QAbstractButton *>(QLatin1String(name)) : nullptr;
}
}

void ConsoleJobs_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QVERIFY(m_files.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void ConsoleJobs_Test::init()
{
    QSettings().remove(DeskRecord::settingsGroup());
    ConsoleJobsOffer::setPinAsker(nullptr);
    SurfaceMaps::setPinAsker(nullptr);
    m_doc = new Doc(this);
    new VirtualConsole(nullptr, m_doc);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../../../engine/test/iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_nameOverride = QStringLiteral("MIDI");
    m_stub->m_lineNames = QStringList() << QStringLiteral("iCON P1-M Port 1") << QStringLiteral("APC MINI");
    for (const char *f : { "iCON-P1-M.qxi", "Akai-APCMini.qxi" })
    {
        QLCInputProfile *p = QLCInputProfile::loader(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + "inputprofiles/" + f);
        QVERIFY(p != nullptr);
        if (!m_doc->inputOutputMap()->addProfile(p))
            delete p;
    }
}

void ConsoleJobs_Test::cleanup()
{
    ConsoleJobsOffer::setPinAsker(nullptr);
    SurfaceMaps::setPinAsker(nullptr);
    for (QWidget *w : QApplication::topLevelWidgets())
        if (qobject_cast<QMessageBox *>(w) != nullptr)
            w->close();
    QCoreApplication::processEvents();
    delete VirtualConsole::instance();
    if (m_stub != nullptr)
    {
        m_stub->m_nameOverride.clear();
        m_stub->m_lineNames.clear();
    }
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

void ConsoleJobs_Test::patchP1m()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0));
    QVERIFY(iom->setInputProfile(0, QStringLiteral("iCON P1-M")));
    m_doc->deskRecord()->rebind();
    QCoreApplication::processEvents();
}

void ConsoleJobs_Test::press(quint32 universe, quint32 channel)
{
    emit m_doc->inputOutputMap()->inputValueChanged(universe, channel, 127);
    QCoreApplication::processEvents();
    emit m_doc->inputOutputMap()->inputValueChanged(universe, channel, 0);
    QCoreApplication::processEvents();
}

void ConsoleJobs_Test::oldShow()
{
    patchP1m();
    QVERIFY(m_doc->deskRecord()->setJobs(QList<D::Job>()));     // a computer before S3
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(CM::Binding(0, kBlackout, CM::job(CM::BlackoutTarget)));
    cm->setBinding(CM::Binding(0, kBlind, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    m_doc->resetModified();
}

QMessageBox *ConsoleJobs_Test::openBox(const QString &name) const
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (QMessageBox *b = qobject_cast<QMessageBox *>(w))
            if (b->objectName() == name && b->isVisible())
                return b;
    return nullptr;
}

QString ConsoleJobs_Test::showPath() const
{
    return m_files.filePath(QStringLiteral("Old show.qxw"));
}

/* Q433 B: an old show that keeps console jobs asks, once open, Move / Not
   Now / Never for This Show -- never blocking (opened, not exec()ed). */
void ConsoleJobs_Test::theOfferAsksMoveNotNowOrNever()
{
    oldShow();
    QVERIFY(ConsoleJobsOffer::shouldOffer(m_doc, showPath()));
    QMessageBox *box = ConsoleJobsOffer::offer(m_doc, showPath(), nullptr);
    QVERIFY(box != nullptr);
    QVERIFY(box->isVisible());
    QVERIFY2(box->text().contains(QStringLiteral("2 console jobs")), qPrintable(box->text()));
    QVERIFY(box->text().contains(QStringLiteral("Blackout")));
    QVERIFY(box->text().contains(QStringLiteral("only when you save")));
    QCOMPARE(button(box, "consoleJobsMove")->text(), QStringLiteral("Move"));
    QCOMPARE(button(box, "consoleJobsNotNow")->text(), QStringLiteral("Not Now"));
    QCOMPARE(button(box, "consoleJobsNever")->text(), QStringLiteral("Never for This Show"));
    QCOMPARE(box->defaultButton(), qobject_cast<QPushButton *>(button(box, "consoleJobsMove")));
    box->close();
}

/* Not Now: the old rule holds (the show's job works where this computer has
   none), nothing moved, the show not modified; asked again next time. */
void ConsoleJobs_Test::notNowChangesNothing()
{
    oldShow();
    QMessageBox *box = ConsoleJobsOffer::offer(m_doc, showPath(), nullptr);
    QVERIFY(box != nullptr);
    button(box, "consoleJobsNotNow")->click();
    QCoreApplication::processEvents();
    QVERIFY(m_doc->deskRecord()->jobs().isEmpty());
    QCOMPARE(m_doc->controlMap()->showConsoleJobs().size(), 2);
    QVERIFY(!m_doc->isModified());
    press(0, kBlackout);
    QVERIFY(m_doc->inputOutputMap()->blackout());
    QVERIFY(ConsoleJobsOffer::shouldOffer(m_doc, showPath()));
}

/* Move: this computer has them on the same keys, the show not; the show is
   modified, not saved; Undo (the next window's) puts both back in one step. */
void ConsoleJobs_Test::moveIsOneUndoStep()
{
    oldShow();
    QMessageBox *box = ConsoleJobsOffer::offer(m_doc, showPath(), nullptr);
    QVERIFY(box != nullptr);
    button(box, "consoleJobsMove")->click();
    QCoreApplication::processEvents();
    D *desk = m_doc->deskRecord();
    QCOMPARE(desk->jobs().size(), 2);
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    QVERIFY(m_doc->controlMap()->showConsoleJobs().isEmpty());
    QVERIFY(m_doc->isModified());
    QVERIFY(!ConsoleJobsOffer::shouldOffer(m_doc, showPath()));    // nothing left to ask about
    press(0, kBlackout);
    QVERIFY(m_doc->inputOutputMap()->blackout());
    press(0, kBlackout);

    QMessageBox *moved = openBox(QStringLiteral("consoleJobsMoved"));
    QVERIFY(moved != nullptr);
    QVERIFY2(moved->text().contains(QStringLiteral("Moved 2 console jobs")), qPrintable(moved->text()));
    button(moved, "consoleJobsUndo")->click();
    QCoreApplication::processEvents();
    QVERIFY(desk->jobs().isEmpty());
    QCOMPARE(m_doc->controlMap()->showConsoleJobs().size(), 2);
    QVERIFY(!desk->canUndoMove());
}

void ConsoleJobs_Test::neverIsNotAskedAgain()
{
    oldShow();
    QMessageBox *box = ConsoleJobsOffer::offer(m_doc, showPath(), nullptr);
    QVERIFY(box != nullptr);
    button(box, "consoleJobsNever")->click();
    QCoreApplication::processEvents();
    QVERIFY(m_doc->deskRecord()->jobs().isEmpty());
    QCOMPARE(m_doc->controlMap()->showConsoleJobs().size(), 2);
    QVERIFY(!m_doc->isModified());
    QVERIFY(!ConsoleJobsOffer::shouldOffer(m_doc, showPath()));
    QVERIFY(ConsoleJobsOffer::offer(m_doc, showPath(), nullptr) == nullptr);
    // Another show is still asked.
    QVERIFY(ConsoleJobsOffer::shouldOffer(m_doc, m_files.filePath(QStringLiteral("Another.qxw"))));
}

/* Q436: at Student level (the show's PIN set) a move asks for it first. */
void ConsoleJobs_Test::moveAsksThePinWhereTheDeskIsLocked()
{
    oldShow();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    int asked = 0;
    ConsoleJobsOffer::setPinAsker([&asked](QWidget *, const QString &) { ++asked; return false; });
    QString summary;
    QVERIFY(!ConsoleJobsOffer::apply(m_doc, showPath(), ConsoleJobsOffer::Move, nullptr, &summary));
    QCOMPARE(asked, 1);
    QVERIFY(m_doc->deskRecord()->jobs().isEmpty());
    QCOMPARE(m_doc->controlMap()->showConsoleJobs().size(), 2);
    ConsoleJobsOffer::setPinAsker([&asked](QWidget *, const QString &) { ++asked; return true; });
    QVERIFY(ConsoleJobsOffer::apply(m_doc, showPath(), ConsoleJobsOffer::Move, nullptr, &summary));
    QCOMPARE(asked, 2);
    QCOMPARE(m_doc->deskRecord()->jobs().size(), 2);
    QVERIFY(m_doc->deskRecord()->isLocked());      // one PIN, one change
}

void ConsoleJobs_Test::noOfferWithoutConsoleJobs()
{
    patchP1m();
    QVERIFY(!ConsoleJobsOffer::shouldOffer(m_doc, showPath()));
    QVERIFY(ConsoleJobsOffer::offer(m_doc, showPath(), nullptr) == nullptr);
    // A computer key's Blackout stays the show's: nothing to move.
    m_doc->controlMap()->setBinding(CM::Binding(CM::KeyboardUniverse, CM::keyChannel(Qt::Key_B, Qt::NoModifier),
                                                CM::job(CM::BlackoutTarget)));
    QVERIFY(!ConsoleJobsOffer::shouldOffer(m_doc, showPath()));
}

/* Q432 A: the map says where each job is kept -- this computer's console
   key, the show's trigger -- in the tooltip, the table's Kept column and
   the click's menu. */
void ConsoleJobs_Test::theMapSaysWhereEachJobIsKept()
{
    patchP1m();
    m_doc->controlMap()->setBinding(CM::Binding(0, kFreeKey, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    SurfaceMaps maps(m_doc);
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    mv->refresh();
    QCOMPARE(mv->group(kBlackout), SurfaceMapView::Desk);
    QCOMPARE(mv->kept(kBlackout), QStringLiteral("this computer"));
    QCOMPARE(mv->jobText(kBlackout), QStringLiteral("Blackout"));
    QVERIFY2(mv->toolTipFor(kBlackout).contains(QStringLiteral("this computer")), qPrintable(mv->toolTipFor(kBlackout)));
    QCOMPARE(mv->group(kFreeKey), SurfaceMapView::Show);
    QCOMPARE(mv->kept(kFreeKey), QStringLiteral("this show"));
    QVERIFY2(mv->toolTipFor(kFreeKey).contains(QStringLiteral("this show")), qPrintable(mv->toolTipFor(kFreeKey)));
    SurfaceControlTable *t = maps.table(0);
    QVERIFY(t != nullptr);
    const int kept = SurfaceControlTable::columns().indexOf(QStringLiteral("Kept"));
    QVERIFY(kept >= 0);
    QCOMPARE(t->text(t->rowOfChannel(kBlackout), kept), QStringLiteral("this computer"));
    QCOMPARE(t->text(t->rowOfChannel(kFreeKey), kept), QStringLiteral("this show"));
    std::unique_ptr<QMenu> menu(maps.jobMenu(0, kBlackout));
    QVERIFY(menu != nullptr);
    QVERIFY2(menu->actions().first()->text().contains(QStringLiteral("this computer")),
             qPrintable(menu->actions().first()->text()));
}

/* A console job given on the map is this computer's by its kind (no
   question): in no show's file, in every show; one undo step. */
void ConsoleJobs_Test::aJobGivenOnTheMapIsThisComputers()
{
    patchP1m();
    SurfaceMaps maps(m_doc);
    QString why;
    QVERIFY2(maps.applyJob(0, kFreeKey, QStringLiteral("blind"), &why), qPrintable(why));
    QString job;
    QVERIFY(m_doc->deskRecord()->isDeskJobControl(0, kFreeKey, &job));
    QCOMPARE(job, QStringLiteral("blind"));
    QVERIFY(m_doc->controlMap()->bindingsOn(0, kFreeKey).isEmpty());
    QCOMPARE(maps.view(0)->kept(kFreeKey), QStringLiteral("this computer"));
    // Refused on the stop chord's RECORD and on the Shift, with the reason.
    QVERIFY(!maps.applyJob(0, 223, QStringLiteral("blind"), &why));
    QVERIFY(why.contains(QStringLiteral("stop chord")));
    QVERIFY(maps.undoLast());
    QVERIFY(!m_doc->deskRecord()->isDeskJobControl(0, kFreeKey));
    // With the show's PIN, the map asks for it (Q436).
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    int asked = 0;
    SurfaceMaps::setPinAsker([](QWidget *, const QString &) { return false; });
    QVERIFY(!maps.applyJob(0, kFreeKey, QStringLiteral("blind"), &why));
    QVERIFY(!m_doc->deskRecord()->isDeskJobControl(0, kFreeKey));
    Q_UNUSED(asked)
}

void ConsoleJobs_Test::deskRolesFoldEachBoardsKeys()
{
    patchP1m();
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::RolesOnly);
    panel.resize(900, 560);
    panel.show();
    QCoreApplication::processEvents();
    const QString id = m_doc->deskRecord()->identityOfUniverse(0);
    QToolButton *fold = panel.jobsFold(id);
    QVERIFY(fold != nullptr);
    QVERIFY2(fold->text().contains(QStringLiteral("(10)")), qPrintable(fold->text()));
    QVERIFY(!fold->isChecked());        // closed at first: the tab fits 1024x640
    fold->click();
    QCoreApplication::processEvents();
    QVERIFY(panel.jobsFold(id)->isChecked());
    QList<QPushButton *> clears;
    for (QPushButton *b : panel.consoleJobsBox()->findChildren<QPushButton *>(QStringLiteral("deskJobClear")))
        if (b->isVisibleTo(&panel))
            clears << b;
    QCOMPARE(clears.size(), 10);
    QVERIFY(panel.undoMoveButton() == nullptr);
}

/* A board with no drawing (the APC mini mk1) takes no role by itself; its
   board's Use Its GO, Back and Grand Master… gives GO and Back and leaves the slider the
   show's Virtual Console Grand Master is on, naming it. */
void ConsoleJobs_Test::aBoardWithNoDrawingOffersItsRolesAndNamesTheShowsUse()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    QVERIFY(iom->setInputProfile(1, QStringLiteral("Akai APC Mini")));
    QCoreApplication::processEvents();
    D *desk = m_doc->deskRecord();
    QVERIFY(!desk->anySet());
    VirtualConsole::instance()->restoreGrandMasterInput(1, 56);
    QVERIFY(iom->isShowGrandMasterInput(1, 56));
    QStringList notes;
    QCOMPARE(ControlSurfaceBoards::useTypeRoles(m_doc, 1, nullptr, &notes), 2);
    QCOMPARE(desk->binding(D::Go).channel, 210u);
    QCOMPARE(desk->binding(D::Back).channel, 211u);
    QVERIFY(!desk->isSet(D::GrandMaster));
    QVERIFY(!desk->isSet(D::Stop));
    QVERIFY2(notes.join('\n').contains(QStringLiteral("Grand Master")), qPrintable(notes.join('\n')));
}

/* The show's Virtual Console Grand Master input on a console key's fader:
   the key is the show's GM's, never this computer's job (review 4). */
void ConsoleJobs_Test::aConsoleKeyNeverTakesTheVirtualConsolesGrandMaster()
{
    patchP1m();
    D *desk = m_doc->deskRecord();
    QString why;
    QVERIFY2(desk->setJob(0, 513, QStringLiteral("effectSize"), &why), qPrintable(why));
    QVERIFY(desk->isDeskJobControl(0, 513));
    VirtualConsole::instance()->restoreGrandMasterInput(0, 513);
    QTRY_VERIFY(!desk->isDeskJobControl(0, 513));
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(0, 513));
    VirtualConsole::instance()->clearGrandMasterInput();
    QTRY_VERIFY(desk->isDeskJobControl(0, 513));
}

/* Re-review 3: F6 is the show's Blackout and a Virtual Console button hears
   it too. Moved, the button would go deaf (this computer's key is static):
   Move leaves the key as the show's and names the widget. */
void ConsoleJobs_Test::moveLeavesAKeyAVirtualConsoleWidgetHears()
{
    oldShow();
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setCaption(QStringLiteral("House"));
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, kBlackout)));
    QCoreApplication::processEvents();
    QString summary;
    QVERIFY(ConsoleJobsOffer::apply(m_doc, showPath(), ConsoleJobsOffer::Move, nullptr, &summary));
    D *desk = m_doc->deskRecord();
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    QVERIFY(desk->isDeskJobControl(0, kBlind));
    QVERIFY(m_doc->controlMap()->binding(CM::job(CM::BlackoutTarget)) != nullptr);
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(0, kBlackout));
    QVERIFY2(summary.contains(QStringLiteral("Kept in the show")) && summary.contains(QStringLiteral("listens to it")),
             qPrintable(summary));
    delete btn;
}

/* A board's first set-up uses the same "taken" lookup as Move: a Virtual
   Console button on the P1-M's F6 in the open show keeps F6 (no console
   job, named in the Board Log), and the button still hears it. */
void ConsoleJobs_Test::aBoardsSetUpLeavesAKeyAVirtualConsoleWidgetHears()
{
    ConsoleJobsOffer::installTakenProvider(m_doc);
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setCaption(QStringLiteral("House"));
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, kBlackout)));
    QCoreApplication::processEvents();
    patchP1m();
    D *desk = m_doc->deskRecord();
    const QString id = desk->identityOfUniverse(0);
    QCOMPARE(desk->jobsOf(id).size(), 9);              // F1-F8 but F6, LOOP, FF
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    QVERIFY(desk->isDeskJobControl(0, kBlind));
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(!iom->isStaticControl(0, kBlackout));
    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    press(0, kBlackout);
    bool f6 = false;
    for (const QList<QVariant> &a : heard)
        f6 = f6 || (a.at(0).toUInt() == 0 && a.at(1).toUInt() == kBlackout);
    QVERIFY2(f6, "the VC button's key is no longer heard by the show");
    bool named = false;
    for (const SurfaceBoardLog::Entry &e : m_doc->surfaceSetup()->boardLog()->entries(0))
        named = named || (e.text.contains(QStringLiteral("not given Blackout")) && e.text.contains(QStringLiteral("House")));
    QVERIFY2(named, "the set-up did not name the VC button that keeps F6");
    desk->setTakenProvider(nullptr);
    delete btn;
}

/* Third review 2: a show opened with a VC button on F6 and an unseen P1-M
   patched. Its patch is read first and its Virtual Console last (after
   Doc::loaded): the console keys wait for the whole show, so F6 gets no job
   and the button hears it. And a P1-M seeded before the show came (the app's
   start) gives F6 back once the show is ready, naming the button. */
void ConsoleJobs_Test::aShowOpenedWithAVcButtonOnF6KeepsIt()
{
    ConsoleJobsOffer::installTakenProvider(m_doc);
    D *desk = m_doc->deskRecord();
    // A load: the patch first, the Virtual Console after Doc::loaded.
    emit m_doc->loading();
    patchP1m();
    QVERIFY(desk->jobs().isEmpty());                    // waiting for the whole show
    emit m_doc->loaded();
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setCaption(QStringLiteral("House"));
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, kBlackout)));
    QTRY_COMPARE(desk->jobs().size(), 9);
    QVERIFY(!desk->isDeskJobControl(0, kBlackout));
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(0, kBlackout));
    delete btn;

    desk->setTakenProvider(nullptr);
}

/* Fourth review 1: a P1-M seeded before any show was ready (the app's
   start). The first show hears F6 (a VC button): F6 is off for that show,
   named, and stays this computer's -- the next show, where F6 is free, has
   it live again. */
void ConsoleJobs_Test::aBoardSeededBeforeTheFirstShowIsOffWhereTheShowHearsTheKey()
{
    ConsoleJobsOffer::installTakenProvider(m_doc);
    D *desk = m_doc->deskRecord();
    patchP1m();                                         // before any show was ready
    QCOMPARE(desk->jobs().size(), 10);
    emit m_doc->loading();
    emit m_doc->loaded();
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setCaption(QStringLiteral("House"));
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, kBlackout)));
    QTRY_VERIFY(!desk->isDeskJobControl(0, kBlackout));
    QCOMPARE(desk->jobs().size(), 10);                   // kept: this computer's
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(0, kBlackout));
    bool named = false;
    for (const SurfaceBoardLog::Entry &e : m_doc->surfaceSetup()->boardLog()->entries(0))
        named = named || (e.text.contains(QStringLiteral("off in this show")) && e.text.contains(QStringLiteral("House")));
    QVERIFY(named);
    delete btn;
    // The next show has F6 free: live again.
    emit m_doc->loading();
    emit m_doc->loaded();
    QTRY_VERIFY(desk->isDeskJobControl(0, kBlackout));
    desk->setTakenProvider(nullptr);
}

/* Fourth review 1: a key seeded while show A was open is never deleted by
   opening show B (Q309: this computer's key wins there). */
void ConsoleJobs_Test::aKeySeededDuringAShowIsNeverDeletedByTheNext()
{
    ConsoleJobsOffer::installTakenProvider(m_doc);
    D *desk = m_doc->deskRecord();
    emit m_doc->loading();
    emit m_doc->loaded();                               // show A, ready
    QTest::qWait(10);
    patchP1m();
    QCOMPARE(desk->jobs().size(), 10);
    emit m_doc->loading();                              // show B: a VC button on F6
    emit m_doc->loaded();
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    btn->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, kBlackout)));
    QTest::qWait(50);
    QCOMPARE(desk->jobs().size(), 10);
    QVERIFY(desk->isDeskJobControl(0, kBlackout));
    desk->setTakenProvider(nullptr);
    delete btn;
}

/* Re-review 4: the Boards page lists a board with no drawing, and its Use
   Its Desk Roles… follows the mode: off in Operate, on again in Design. */
void ConsoleJobs_Test::useItsDeskRolesIsOffInOperate()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    QVERIFY(iom->setInputProfile(1, QStringLiteral("Akai APC Mini")));
    QCoreApplication::processEvents();
    ControlSurfaceBoards boards(m_doc);
    boards.refresh();
    int row = -1;
    for (int i = 0; i < boards.rowCount(); ++i)
        if (boards.board(i).universe == 1)
            row = i;
    QVERIFY2(row >= 0, "the APC mini (no drawing) is not on the Boards page");
    QVERIFY(boards.typeRolesButton(row) != nullptr);
    QVERIFY(boards.typeRolesButton(row)->isEnabled());
    m_doc->setMode(Doc::Operate);
    QTRY_VERIFY(boards.typeRolesButton(row) != nullptr && !boards.typeRolesButton(row)->isEnabled());
    m_doc->setMode(Doc::Design);
    QTRY_VERIFY(boards.typeRolesButton(row) != nullptr && boards.typeRolesButton(row)->isEnabled());
}

/* The UX review's shots (QLC_SHOT_DIR): the map's this computer / this show
   and the open-time offer, at the Mac sizes 1280x800 and 1470x956. */
void ConsoleJobs_Test::shots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    oldShow();
    // This computer keeps F1-F8 (its type's), the show still keeps a Blind on Loop.
    m_doc->deskRecord()->forgetJobsSeeded(m_doc->deskRecord()->identityOfUniverse(0));
    m_doc->deskRecord()->seedDefaults();
    m_doc->controlMap()->setBinding(CM::Binding(0, kFreeKey, CM::job(CM::BlindTarget)));
    QCoreApplication::processEvents();
    for (const QSize &sz : { QSize(1280, 800), QSize(1470, 956) })
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        SurfaceMaps *maps = new SurfaceMaps(m_doc);
        scroll.setWidget(maps);
        scroll.resize(sz.width() - 200, sz.height() - 120);
        scroll.show();
        QTest::qWait(150);
        QVERIFY(scroll.grab().save(out.absoluteFilePath(QString("console-jobs-map-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        // The control table's Kept column, scrolled to it.
        if (SurfaceControlTable *t = maps->table(0))
        {
            scroll.ensureWidgetVisible(t);
            QTest::qWait(50);
            QVERIFY(scroll.grab().save(out.absoluteFilePath(QString("console-jobs-table-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
        // The tooltip's words for F6 and Loop, on a card (a tooltip can't be grabbed offscreen).
        QLabel tip;
        tip.setTextFormat(Qt::RichText);
        tip.setWordWrap(true);
        tip.setMargin(10);
        tip.setStyleSheet(QStringLiteral("background: #ffffe1; color: #000;"));
        tip.setText(maps->view(0)->toolTipFor(kBlackout) + QStringLiteral("<hr>") + maps->view(0)->toolTipFor(kFreeKey));
        tip.setFixedWidth(520);
        tip.adjustSize();
        tip.show();
        QTest::qWait(30);
        QVERIFY(tip.grab().save(out.absoluteFilePath(QString("console-jobs-tooltips-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    // The offer, over a window the size of each screen.
    for (const QSize &sz : { QSize(1280, 800), QSize(1470, 956) })
    {
        QWidget host;
        host.setObjectName(QStringLiteral("shotHost"));
        host.resize(sz.width(), sz.height() - 60);
        host.show();
        QMessageBox *box = ConsoleJobsOffer::offer(m_doc, showPath(), &host);
        QVERIFY(box != nullptr);
        QTest::qWait(100);
        const QPixmap boxPix = box->grab();
        QVERIFY(boxPix.save(out.absoluteFilePath(QString("console-jobs-offer-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        QPixmap screen = host.grab();
        {
            QPainter p(&screen);
            p.fillRect(screen.rect(), QColor(0, 0, 0, 60));
            p.drawPixmap((screen.width() - boxPix.width()) / 2, (screen.height() - boxPix.height()) / 3, boxPix);
        }
        QVERIFY(screen.save(out.absoluteFilePath(QString("console-jobs-offer-screen-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        box->close();
        QCoreApplication::processEvents();
    }
    // The window after Move, with its Undo.
    QMessageBox *moved = ConsoleJobsOffer::movedBox(m_doc, tr("Moved 2 console jobs to this computer: Blackout, Blind."),
                                                    nullptr);
    QTest::qWait(100);
    QVERIFY(moved->grab().save(out.absoluteFilePath(QStringLiteral("console-jobs-moved.png"))));
    moved->close();
    // The Desk Roles tab with the board's fold open.
    for (const QSize &sz : { QSize(1280, 800), QSize(1470, 956) })
    {
        DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::RolesOnly);
        panel.resize(qMin(980, sz.width() - 200), qMin(700, sz.height() - 110));
        panel.show();
        QCoreApplication::processEvents();
        if (QToolButton *fold = panel.jobsFold(m_doc->deskRecord()->identityOfUniverse(0)))
            fold->click();
        QTest::qWait(100);
        QVERIFY(panel.grab().save(out.absoluteFilePath(QString("console-jobs-desk-roles-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
}

QTEST_MAIN(ConsoleJobs_Test)
